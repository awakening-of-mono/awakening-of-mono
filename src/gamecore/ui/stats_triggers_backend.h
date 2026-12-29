#pragma once
// Stats' triggers (PC extra, setting stats): the counts read off the game's state once a frame, and the events other
// host code reports. Player 1's only; kills and play time count once.
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_down_backend.h"
#include "../boss/coop_colossus_target_backend.h"
#include "../player/weapon/arrow_node_struct.h"
#include "../script/character_work_struct.h"
#include "achievements_hard_backend.h"
#include "boss_rush_backend.h"
#include "memory_card_work_struct.h"
#include "stats_backend.h"

namespace gamecore {
inline std::int32_t GAMEUTIL_get_character_type(std::int32_t charaObj);  // game_util/gameutil_queries.h
namespace coopDown {                                                     // link/bridges/coop_down.h
inline bool grabHeld(int player);
inline const char* modeNameOf(std::uint32_t mode);
}  // namespace coopDown
namespace stats {

namespace H = achievements::hard;
using ::kernel::ps2mem::ps2ptr;

// AOM_DIAG_STATS=1: what each count was taken from, in the log.
inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_STATS");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}
#define AOM_STATS_LOG(...)                                                                                             \
    do {                                                                                                               \
        if (::gamecore::stats::diag())                                                                                 \
            SDL_Log("[stats] " __VA_ARGS__);                                                                           \
    } while (0)

struct Watch {
    // the save's play-time count and the game clock last frame; negative: a new baseline is due
    std::int32_t playTime = -1;
    float clock = -1.0f;
    std::int32_t clears = 0;
    std::int32_t alert = 0;
    std::int32_t flowState = 0;
    bool titleWas = false;
    double sinceFlush = 0.0;
    int settle = 0;  // consecutive frames of play

    std::uint32_t player = 0;
    float hp = -1.0f;
    bool called = false;

    std::uint32_t mode = 0;
    std::uint32_t kind = 0;     // Class bits of the mode
    std::uint32_t kindWas = 0;  // of the mode before it
    bool moved = false;         // pos holds last frame's position
    float pos[3] = {};
    std::uint32_t ground = 0;  // the object stood on last frame, and the point on it
    ::manager::GeometryPointer groundPoint;
    float groundPos[4] = {};
    bool riding = false;  // last frame
    bool landed = true;
    float top = 0.0f;      // the highest point since the player last stood, held or swam
    float fell = 0.0f;     // the last landing's height, until it is known to be survived
    double fellFor = 0.0;  // seconds since it
    int hang = 0;          // the animal hung from: 1 a hawk, 2 a fish
    double climb = 0.0;    // seconds held in this climb
    double loose = 0.0;    // seconds since the hold ended
    bool climbing = false;
    bool lost = false;  // the hold ended with the grab still held and no jump
};
inline Watch& watch() {
    static Watch w;
    return w;
}

// HOST CHOICE: a step of the play-time count past this many seconds is a load, not play.
constexpr double kMaxStep = 5.0;
// HOST CHOICE: frames of unbroken play before the save's flags are read, past any restore behind the loading screen.
constexpr int kSettleFrames = 30;
constexpr double kFlushSeconds = 60.0;

constexpr int kSpecialItemIds[] = {1, 2, 3, 4, 5, 6, 7, 18, 19, 20, 22, 23, 24, 25, 26, 27};

inline PlayerWork* workOf(std::uint32_t obj) {
    const std::uint32_t w = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)))));
    return H::objOk(w) ? ps2ptr<PlayerWork>(w) : nullptr;
}

// A living colossus is in play: its row, else -1.
inline int fightRow() {
    const std::uint32_t boss = ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kBossGroup);
    if (!H::objOk(boss))
        return -1;
    const std::intptr_t work = SCRGetBossWork(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(boss)));
    if (work == 0 || !(reinterpret_cast<const BossWork*>(work)->life > 0.0f))
        return -1;
    return bossRush::activeRow();
}

inline void playTimeTick(Watch& w) {
    const std::int32_t now = vschedGameTime();
    const std::int32_t was = w.playTime;
    w.playTime = now;
    if (was < 0 || now <= was || titleMenuOpen() != 0)
        return;
    const double step = static_cast<double>(now - was) / static_cast<double>(records::playTimeRate());
    if (step > kMaxStep)
        return;
    addPlayTime(records::playMode(), step);
    if (::kernel::platform::coopOn())
        add(&Store::coopTime, step);
    w.sinceFlush += step;
}

inline void clearTick(Watch& w) {
    const std::int32_t now = gameClearCnt();
    const bool rose = ::gameflowState() == kGameflowEnding && now > w.clears;
    w.clears = now;
    if (!rose)
        return;
    const double t = static_cast<double>(vschedGameTime()) / static_cast<double>(records::playTimeRate());
    AOM_STATS_LOG("clear in %.2f s, mode %d", t, records::playMode());
    noteFastest(records::playMode(), t);
    flush();
}

inline void deathTick(Watch& w) {
    const std::int32_t now = ::gameflowState();
    const bool rose = now == kGameflowGameOver && w.flowState != kGameflowGameOver;
    w.flowState = now;
    if (!rose)
        return;
    const int row = fightRow();
    AOM_STATS_LOG("game over, HP %.2f, colossus row %d", getPlayerHp(), row);
    // A Time Attack's end by the clock, and a partner's bleed-out, are a game over with no death of player 1's.
    if (getPlayerHp() > 0.0f)
        return;
    count(&Store::deaths);
    noteColossusDeath(row);
    flush();
}

// The kill's first frame, before the kill scene: st_boss_dead's alert flag.
inline void winTick(Watch& w) {
    const std::int32_t now = gameflowAlertDisable();
    const bool rose = now != 0 && w.alert == 0;
    w.alert = now;
    if (!rose || ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kBossGroup) == 0)
        return;
    const float hp = getPlayerHp(), max = getPlayerMaxHp();
    AOM_STATS_LOG("colossus dying, HP %.2f of %.2f", hp, max);
    if (hp > 0.0f && max > 0.0f)
        noteWin(100.0 * static_cast<double>(hp) / static_cast<double>(max));
}

inline void resistTick(double dt) {
    if (::gameflowState() == kGameflowEnding && stagemanager_checkstageAlreadyLoadRequested(222) != 0 &&
        _gameFlagChk(0x210) == 0)
        add(&Store::resistLight, dt);
}

// The save's flags, which a Time Attack and a Boss Rush replace for their while.
inline void saveFlagsTick() {
    if (!achievements::storyMode())
        return;
    noteBits(&Store::shrines, achievements::saveFlagsNow());
    std::uint32_t items = 0;
    for (const int id : kSpecialItemIds)
        if (_omakeGetFlagChk(static_cast<std::uint32_t>(id)) != 0)
            items |= 1u << id;
    noteBits(&Store::specialItems, items);
}

// Life lost since the last look; two looks a frame, so that the frame's own recovery hides none of it.
inline void hpLook(std::uint32_t obj) {
    Watch& w = watch();
    const float now = getPlayerHp();
    if (obj != 0 && obj == w.player && w.hp >= 0.0f && now < w.hp) {
        AOM_STATS_LOG("damage %.3f (HP %.3f)", w.hp - now, now);
        add(&Store::damageTaken, static_cast<double>(w.hp - now));
    }
    w.hp = now;
}

inline void callTick(Watch& w, const PlayerWork* work) {
    const bool now = work != nullptr && work->callHorse != 0;
    if (now && !w.called) {
        AOM_STATS_LOG("Agro called");
        count(&Store::agroCalls);
    }
    w.called = now;
}

// Bits of a player control mode.
enum Class : std::uint32_t {
    kGrip = 1u << 0,  // holding on: a grip, a ledge
    kSwim = 1u << 1,
    kDive = 1u << 2,
    kEdge = 1u << 3,  // hanging from an animal by its edge
    kEdgeStart = 1u << 4,
    kJump = 1u << 5,
    kDown = 1u << 6,  // going down with Agro
    kFly = 1u << 7,   // knocked away by a blow
    kCrouch = 1u << 8,
};
struct ModeRow {
    H::Mode mode;
    std::uint32_t bits;
};
inline ModeRow* modeRows(int& n) {
    static ModeRow s_rows[] = {
        {{"ControlMode_PLAYER_GRIP1"}, kGrip},
        {{"ControlMode_PLAYER_GRIP1_ATTACK"}, kGrip},
        {{"ControlMode_PLAYER_GRIP1_ATTACK2"}, kGrip},
        {{"ControlMode_PLAYER_GRIP2"}, kGrip},
        {{"ControlMode_PLAYER_GRIP2_ATTACK"}, kGrip},
        {{"ControlMode_PLAYER_GRIP2_ATTACK2"}, kGrip},
        {{"ControlMode_PLAYER_GRIP2_Y_REVISE"}, kGrip},
        {{"ControlMode_PLAYER_GRIP2_Y_REVISE_START"}, kGrip},
        {{"ControlMode_PLAYER_WEAPON_GRIP1"}, kGrip},
        {{"ControlMode_PLAYER_WEAPON_GRIP2"}, kGrip},
        {{"ControlMode_PLAYER_WIND_LOW_GRIP"}, kGrip},
        {{"ControlMode_PLAYER_GRIP_JUMP_BEFORE"}, kGrip},
        {{"ControlMode_PLAYER_HANG"}, kGrip},
        {{"ControlMode_PLAYER_HANGUP"}, kGrip},
        {{"ControlMode_PLAYER_HANG_ATTACK"}, kGrip},
        {{"ControlMode_PLAYER_HANG_ATTACK2"}, kGrip},
        {{"ControlMode_PLAYER_DANGER_HANG"}, kGrip},
        {{"ControlMode_PLAYER_DOUBLE_HANG"}, kGrip},
        {{"ControlMode_PLAYER_HANG2_GRIP2_START"}, kGrip},
        {{"ControlMode_PLAYER_HANG2_GRIP2"}, kGrip},
        {{"ControlMode_PLAYER_CROUCH"}, kCrouch},
        {{"ControlMode_PLAYER_CROUCH_ATTACK"}, kCrouch},
        {{"ControlMode_PLAYER_CROUCH_ATTACK2"}, kCrouch},
        {{"ControlMode_PLAYER_HANG2_EDGE_START"}, kEdgeStart},
        {{"ControlMode_PLAYER_HANG2_EDGE"}, kEdge},
        {{"ControlMode_PLAYER_SWIM"}, kSwim},
        {{"ControlMode_PLAYER_SWIM_MOVE"}, kSwim},
        {{"ControlMode_PLAYER_SWIM_TIRED"}, kSwim},
        {{"ControlMode_PLAYER_SWIM_DAMAGE"}, kSwim},
        {{"ControlMode_PLAYER_SWIM_DASH"}, kSwim | kDive},
        {{"ControlMode_PLAYER_SWIM_DIVE"}, kSwim | kDive},
        {{"ControlMode_PLAYER_JUMP"}, kJump},
        {{"ControlMode_PLAYER_BACK_JUMP"}, kJump},
        {{"ControlMode_PLAYER_GRIP_JUMP"}, kJump},
        {{"ControlMode_PLAYER_RIDING_DOWN"}, kDown},
        {{"ControlMode_PLAYER_RIDING_DOWN_FALL"}, kDown},
        {{"ControlMode_PLAYER_DAMAGE_FLY"}, kFly},
        {{"ControlMode_PLAYER_DAMAGE_FLY_NO_HANG"}, kFly},
    };
    n = static_cast<int>(sizeof s_rows / sizeof s_rows[0]);
    return s_rows;
}
inline std::uint32_t modeBits(std::uint32_t mode) {
    int n = 0;
    ModeRow* const rows = modeRows(n);
    for (int i = 0; i < n; ++i)
        if (H::modeIs(rows[i].mode, mode))
            return rows[i].bits;
    return 0;
}

inline std::uint32_t geometryObject(::manager::GeometryPointer* geo) {
    return static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(geo));
}

// Standing: the layout has a parent, and it is not a hold, the water or Agro. hitGround is only the landing's frame.
inline bool grounded(const Watch& w, const ::manager::CharacterClass* cc, const PlayerWork* work) {
    return cc->layout.hasGeometryPointer != 0 && (work == nullptr || work->ridingFlag == 0) &&
           (w.kind & (kGrip | kEdge | kEdgeStart | kSwim | kJump)) == 0;
}

// HOST CHOICE: faster than this in a frame (metres a second) is a warp, not travel.
constexpr float kMaxSpeed = 80.0f;

// HOST CHOICE: slower than this on foot or afloat (metres a second) is the body's sway, not travel.
constexpr double kSway = 0.3;

inline void addTravel(double Store::* field, double metres, double dt) {
    if (metres > kSway * dt)
        add(field, metres);
}

// Distance, less what the ground under the feet moved.
inline void moveTick(Watch& w, ::manager::CharacterClass* cc, const PlayerWork* work, const float* pos, double dt) {
    const bool stood = grounded(w, cc, work);
    const std::uint32_t ground = stood ? geometryObject(&cc->layout.geometryPointer) : 0u;
    float d[3] = {pos[0] - w.pos[0], pos[1] - w.pos[1], pos[2] - w.pos[2]};
    const float raw = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const bool jumped = !w.moved || raw > kMaxSpeed * std::max(static_cast<float>(dt), 1.0f / 60.0f);
    if (jumped && w.moved)
        AOM_STATS_LOG("position jump of %.1f", raw);
    if (!jumped && dt > 0.0) {
        if (work != nullptr && work->ridingFlag != 0) {
            add(&Store::distAgro, raw);
        } else if ((w.kind & kSwim) != 0) {
            // On the surface the body bobs up and down where it floats.
            addTravel(&Store::distSwim, (w.kind & kDive) != 0 ? raw : std::sqrt(d[0] * d[0] + d[2] * d[2]), dt);
        } else if (stood) {
            if (ground != 0 && ground == w.ground) {
                float now[4];
                ::manager::GetGeometryPointerPosition(now, &w.groundPoint);
                for (int i = 0; i < 3; ++i)
                    d[i] -= now[i] - w.groundPos[i];
            }
            addTravel(&Store::distFoot, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), dt);
        } else if ((w.kind & kJump) != 0) {
            add(&Store::distFoot, std::sqrt(d[0] * d[0] + d[2] * d[2]));
        }
    }
    if (jumped)
        w.top = pos[1];
    w.moved = true;
    std::copy(pos, pos + 3, w.pos);
    w.ground = ground;
    if (ground != 0) {
        w.groundPoint = cc->layout.geometryPointer;
        ::manager::GetGeometryPointerPosition(w.groundPos, &w.groundPoint);
    }
}

// HOST CHOICE: a fall is survived when life is left this many seconds after it; the landing's damage comes some frames in.
constexpr double kSurvived = 1.0;

// From the top of the arc to the landing. A hold, the saddle and a warp start it again.
inline void fallTick(Watch& w, const ::manager::CharacterClass* cc, const PlayerWork* work, const float* pos,
                     double dt) {
    const bool held =
        (work != nullptr && work->ridingFlag != 0) || (w.kind & (kGrip | kEdge | kEdgeStart | kSwim)) != 0;
    const bool hit = cc->hitGround != 0 || cc->hitWaterSurface != 0;
    const bool down = hit || grounded(w, cc, work);
    w.top = std::max(w.top, pos[1]);
    if (hit && !w.landed && w.top - pos[1] > w.fell) {
        w.fell = w.top - pos[1];
        w.fellFor = 0.0;
        AOM_STATS_LOG("landed: %.2f, game's %.2f, HP %.2f", w.fell, cc->fallDistance, getPlayerHp());
    }
    if (down || held)
        w.top = pos[1];
    w.landed = down || held;
    if (w.fell <= 0.0f)
        return;
    w.fellFor += dt;
    if (getPlayerHp() <= 0.0f) {
        w.fell = 0.0f;
    } else if (w.fellFor >= kSurvived) {
        raise(&Store::highestFall, w.fell);
        w.fell = 0.0f;
    }
}

inline void hangTick(Watch& w, ::manager::CharacterClass* cc, double dt, bool edge) {
    if (edge && (w.kind & kEdgeStart) != 0) {
        const std::uint32_t def = H::defOfGeometry(&cc->layout.geometryPointer);
        w.hang = def == 0                                    ? 0
                 : def == H::sheetRows("SH_ColObjDefKITE")   ? 1
                 : def == H::sheetRows("SH_ColObjDefNAMAZU") ? 2
                                                             : 0;
        AOM_STATS_LOG("hanging from %d", w.hang);
    }
    if ((w.kind & (kEdge | kEdgeStart)) == 0)
        w.hang = 0;
    if (w.hang != 0)
        add(w.hang == 1 ? &Store::rideHawk : &Store::rideFish, dt);
}

// HOST CHOICE: a hold taken again within this many seconds is the same climb, and nothing was thrown off.
constexpr double kRegrip = 1.0;

inline void climbTick(Watch& w, const ::manager::CharacterClass* cc, const PlayerWork* work, double dt) {
    const bool on = (cc->parentColAttr & ::manager::kCollisionAttrBoss) != 0 &&
                    ((w.kind & kGrip) != 0 || ((w.kind & kCrouch) != 0 && coopDown::grabHeld(0)));
    if (on) {
        if (!w.climbing)
            w.climb = 0.0;
        w.climbing = true;
        w.loose = 0.0;
        w.lost = false;
        w.climb += dt;
        add(&Store::climbTime, dt);
        raise(&Store::longestClimb, w.climb);
        return;
    }
    if (!w.climbing)
        return;
    if (w.loose == 0.0) {
        w.lost = (w.kind & kJump) == 0 && !grounded(w, cc, work) && coopDown::grabHeld(0);
        AOM_STATS_LOG("hold ended after %.2f s, mode %s, grab %d, ground %d", w.climb, coopDown::modeNameOf(w.mode),
                      coopDown::grabHeld(0) ? 1 : 0, grounded(w, cc, work) ? 1 : 0);
    }
    w.loose += dt;
    if (w.loose < kRegrip)
        return;
    w.climbing = false;
    if (w.lost) {
        AOM_STATS_LOG("thrown off");
        count(&Store::thrownOff);
    }
}

inline void playerTick(Watch& w, std::uint32_t player, const PlayerWork* work, double dt) {
    ::manager::CharacterClass* const cc = H::charaOf(player);
    float pos[3];
    if (cc == nullptr || !coopObjPos(player, pos))
        return;
    const std::uint32_t mode = static_cast<std::uint32_t>(cc->controlMode);
    const bool edge = mode != w.mode;
    if (edge) {
        w.kindWas = w.kind;
        w.kind = modeBits(mode);
        AOM_STATS_LOG("mode %s -> %s, grab %d, ground %d, parent boss %d, riding %d, y %.2f",
                      coopDown::modeNameOf(w.mode), coopDown::modeNameOf(mode), coopDown::grabHeld(0) ? 1 : 0,
                      grounded(w, cc, work) ? 1 : 0, (cc->parentColAttr & ::manager::kCollisionAttrBoss) != 0 ? 1 : 0,
                      work != nullptr ? work->ridingFlag : 0, pos[1]);
        if (w.kind != 0 || w.kindWas != 0)
            AOM_STATS_LOG("  water %d, %.2f deep, grip %.2f", cc->waterIn, cc->waterIntrusion, getPlayerGrip());
        w.mode = mode;
        // Off Agro against his will: she goes down under him, or a blow knocks him out of the saddle.
        if (((w.kind & kDown) != 0 && (w.kindWas & kDown) == 0) || ((w.kind & kFly) != 0 && w.riding)) {
            AOM_STATS_LOG("fell from Agro");
            count(&Store::agroFalls);
        }
    }
    w.riding = work != nullptr && work->ridingFlag != 0;
    moveTick(w, cc, work, pos, dt);
    fallTick(w, cc, work, pos, dt);
    hangTick(w, cc, dt, edge);
    climbTick(w, cc, work, dt);
    if ((w.kind & kDive) != 0)
        add(&Store::underwater, dt);
}

inline bool inGroup(void* group, std::uint32_t obj) {
    std::int32_t last = 0;
    bool found = false;
    for (std::int32_t o =
             ::kernel::isysGroupForFirst(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(group)));
         o != 0 && !found; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        found = static_cast<std::uint32_t>(o) == obj;
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    return found;
}
inline bool isAnimal(std::uint32_t obj) {
    const std::int32_t type = GAMEUTIL_get_character_type(static_cast<std::int32_t>(obj));
    return type == ::manager::kCharacterTypeWildlife || type == ::manager::kCharacterTypeHorse;
}
// What a shot landed on: 0 nothing that counts, 1 a colossus, stone and armour too, 2 an animal, 3 a fruit. The object hit
// can be a part of it, so the parents are climbed as SendCharaAttackMsg climbs them.
inline int targetKind(ArrowNode* node) {
    if ((nico_GetGeometryPointerAttr(&node->geometryPointer) & ::manager::kCollisionAttrBoss) != 0)
        return 1;
    std::uint32_t obj = geometryObject(&node->geometryPointer);
    for (int depth = 0; obj != 0 && depth < 8; ++depth) {
        if (::kernel::platform::coop::isColossus(obj))
            return 1;
        if (isAnimal(obj))
            return 2;
        if (inGroup(&gcGlobal()->fruitObjGroup, obj))
            return 3;
        const std::uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type;
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj));
        if (lc == nullptr || lc->hasGeometryPointer == 0 ||
            (type != 0x0A && type != 0x0B && type != 0x0D && type != 0x16))
            return 0;
        obj = geometryObject(&lc->geometryPointer);
    }
    return 0;
}

// The arrows and harpoons in play. A node stays in the list for seconds after its hit, so a look a frame misses none.
struct Shot {
    std::uint32_t node = 0, obj = 0;
    float age = 0.0f;
    bool done = false;  // its hit or miss is known
};
inline void shotTick() {
    static Shot s_was[25], s_now[25];
    static int s_count = 0;
    const ArrowNodeList* const list = arrowActiveList();
    if (list->count == 0) {
        s_count = 0;
        return;
    }
    int n = 0;
    for (std::uint32_t at = list->head.addr; at != 0 && n < 25; ++n) {
        ArrowNode* const node = ps2ptr<ArrowNode>(at);
        Shot shot;
        for (int i = 0; i < s_count; ++i)
            if (s_was[i].node == at && s_was[i].obj == node->layoutObj && node->age >= s_was[i].age)
                shot = s_was[i];
        const bool harpoon = node->kind == kArrowKindHarpoon;
        if (shot.node == 0) {
            shot.node = at;
            shot.obj = node->layoutObj;
            shot.done = ::kernel::platform::coop::playerOfObject(node->layoutObj) != 0;
            if (!shot.done) {
                count(harpoon ? &Store::harpoonsThrown : &Store::arrowsFired);
                AOM_STATS_LOG("shot: kind %d", node->kind);
            }
        }
        shot.age = node->age;
        if (!shot.done && node->hitKind >= 0) {
            shot.done = true;
            const int target = targetKind(node);
            AOM_STATS_LOG("shot lands: kind %d, state %d, hitKind %d, attr 0x%llx, object 0x%x def 0x%x -> %d",
                          node->kind, node->state, node->hitKind,
                          static_cast<unsigned long long>(nico_GetGeometryPointerAttr(&node->geometryPointer)),
                          geometryObject(&node->geometryPointer), H::defOfGeometry(&node->geometryPointer), target);
            if (target != 0)
                count(harpoon ? &Store::harpoonsHit : &Store::arrowsHit);
        }
        s_now[n] = shot;
        at = node->next.addr;
    }
    std::copy(s_now, s_now + n, s_was);
    s_count = n;
}

// Agro stops short and jumps with an empty saddle too: her own four count only while she is ridden.
inline void stuntTick(std::uint32_t player, const PlayerWork* work) {
    constexpr int kHorseBits = 0xF << 5;
    static achievements::hard::StuntEyes s_eyes;
    int n = achievements::hard::stunts(s_eyes, player, H::horseObj(0));
    if (work == nullptr || work->ridingFlag == 0)
        n &= ~kHorseBits;
    if (n != 0)
        for (int i = 0; i < 10; ++i)
            if ((n >> i & 1) != 0) {
                AOM_STATS_LOG("stunt %d", i);
                count(&Store::stunts);
            }
}

}  // namespace stats

// runtime::frameBegin, after aom_achievementsHardTick.
// Name invented: not in the binary
inline void aom_statsTick() {
    using namespace stats;
    Watch& w = watch();
    if (!recording()) {
        w = Watch{};
        return;
    }
    const float clock = gcGlobal()->gameTime;
    const double step = w.clock >= 0.0f ? static_cast<double>(clock - w.clock) : 0.0;
    const double dt = step > 0.0 && step < kMaxStep ? step : 0.0;
    w.clock = clock;
    playTimeTick(w);
    clearTick(w);
    deathTick(w);
    winTick(w);
    resistTick(dt);

    const bool title = titleMenuOpen() != 0;
    if ((title && !w.titleWas) || w.sinceFlush >= kFlushSeconds) {
        flush();
        w.sinceFlush = 0.0;
    }
    w.titleWas = title;

    const std::uint32_t player = H::playerObj(0);
    if (title || ::gameflowState() != kGameflowPlay || !H::objOk(player) || !bossRush::stageIdle()) {
        w.settle = 0;
        w.player = 0;
        w.hp = -1.0f;
        return;
    }
    if (player != w.player) {
        w.settle = 0;
        w.player = player;
        w.hp = -1.0f;
        w.called = false;
        w.moved = false;
        w.mode = w.kind = 0;
        w.climbing = w.riding = false;
        w.fell = 0.0f;
    }
    hpLook(player);
    const PlayerWork* const work = workOf(player);
    callTick(w, work);
    if (records::playHeld()) {
        w.moved = false;
        return;
    }
    shotTick();
    stuntTick(player, work);
    playerTick(w, player, work, dt);
    if (++w.settle >= kSettleFrames && w.settle % kSettleFrames == 0)
        saveFlagsTick();
}

// aom_coopDownTick, in processCharacterActionDamage after the frame's damage and before its recovery.
// Name invented: not in the binary
inline void aom_statsAfterDamage(std::uint32_t obj) {
    if (stats::recording() && ::gameflowState() == kGameflowPlay && ::kernel::platform::coop::activePlayer() == 0)
        stats::hpLook(obj);
}

// st_boss_dead's last decision (aom_bossRushAfterKill): every kill, with the mode it was made in.
// Name invented: not in the binary
inline void aom_statsColossusKilled() {
    using namespace stats;
    if (!recording())
        return;
    const int row = bossRush::rowOf(deadBoss());
    const int kind = aom_bossRushRunning()          ? kRush
                     : ::gstatKaisouMode() != 0     ? kReminiscence
                     : ::gstatTimeAttackMode() != 0 ? kTimeAttack
                                                    : kStory;
    AOM_STATS_LOG("kill: row %d, kind %d, time attack %d, reminiscence %d", row, kind, ::gstatTimeAttackMode(),
                  ::gstatKaisouMode());
    noteKill(row, kind);
    if (::kernel::platform::coopOn())
        count(&Store::coopKills);
    flush();
}

// A New Game or a card load: the play-time count and the save's flags are another play's.
// Name invented: not in the binary
inline void aom_statsNewPlay() {
    stats::flush();
    stats::watch() = stats::Watch{};
}

// coopSaveMenuEnd: the save menu is over; it was opened by a prayer when it has a save-point record. saver is the
// praying player in co-op, -1 with one player.
// Name invented: not in the binary
inline void aom_statsSaveMenuEnd(int saver) {
    if (saver > 0 || ::gameflowState() == kGameflowEnding ||
        ::kernel::ps2mem::ps2ptr<MemoryCardWork>(cell::gamecore::mcWork)->savePointRecord == 0)
        return;
    AOM_STATS_LOG("prayer at a save point");
    stats::count(&stats::Store::prayers);
}

// updateAttackPowerDecay: a strike of `hit` on a part of `pointLife`, its damage now `after`; a sigil goes out when
// nothing is left of it, as the boss's pre-process has it.
// Name invented: not in the binary
inline void aom_statsStrike(int kind, float hit, float after, float pointLife, bool sigil, float bossLife) {
    using namespace stats;
    if (!recording() || !(hit > 0.0f) || ::kernel::platform::coop::activePlayer() != 0)
        return;
    AOM_STATS_LOG("strike: kind %d, hit %.3f, point %.3f of %.3f, sigil %d, colossus %.3f", kind, hit, after, pointLife,
                  sigil ? 1 : 0, bossLife);
    if (kind == ::manager::kDamageWeaponSword || kind == ::manager::kDamageWeaponDive) {
        count(&Store::stabs);
        if (bossLife > 0.0f)
            raise(&Store::strongestStab, std::min(100.0, 100.0 * static_cast<double>(hit / bossLife)));
    }
    if (sigil && !(pointLife - after > 0.0f) && pointLife - (after - hit) > 0.0f)
        count(&Store::sigils);
}

}  // namespace gamecore
