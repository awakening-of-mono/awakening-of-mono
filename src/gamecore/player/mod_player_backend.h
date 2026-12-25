#pragma once
// The game side of the Lua `player` table,
// in main.cpp's unity build, after mod_colossus_backend.h (whose helpers it uses). No ported body changes.
//
// A value is one of four kinds. Tuning: a float of the player's tuning record (playerUniqParam, PlayerWork's
// editWorkInitData), read by the game every frame. Shot: a ScrParam record +4 that SCRSetupArrow1ByPlayer2 reads at
// each shot. Story: a game work float (max HP 11, max grip 12), which the save carries. Host: a factor the game has
// no number for, applied at the game's own step (the jump's take-off speed, the damage weight, the arrow's fall,
// the character's motion play ratio). A value a mod sets is written back each tick where the game keeps it; a value
// the game itself changes meanwhile becomes the new game value, and reset or unload puts it back.
//
// Items are the game's omake bits: owned (get) and ticked (select). Give and take go through _omakeGetFlagSet /
// _omakeGetFlagCls as the Time Attack reward does; equip through _omakeSelectFlagSet (its radio groups) and, for a mask
// or cloak, gStatLoadPlayerAccessories, as leaving the item menu does. The story's own bits are tracked for every item
// a mod touched, and gStatCheckPointSaveCore (every checkpoint and card save) copies those instead of the mod's, so a
// save never holds what a mod gave or took. A New Game or a loaded save drops what mods gave or took.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/platform/mod_player_lua_backend.h"
#include "mod_player_motions_backend.h"
#include "mod_player_rest_backend.h"

namespace gamecore {
namespace mod_player {

using ::kernel::platform::PlayerCall;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;
namespace mh = ::kernel::platform::modhook;

// The arrow's fall in arrowProjectileUpdateLoop, units a second squared (0x41EB3333).
inline constexpr float kArrowGravity = 0x1.d66664p+3f;

enum class Src : std::uint8_t { Tuning, Shot, Story, Host };

struct ValueDef {
    const char* name;
    Src src;
    std::uint32_t off;  // Tuning: byte offset; Story: game work index
    const char* param;  // Shot: the ScrParam record's export
    float lo, hi;
    float gameDefault;  // Host: what the game does without a mod
};

// Tuning offsets: the retail record's (232 bytes) as processCharacterActionDamage, updatePowerWork,
// player_GetBoundDamageLevel and the fall-damage letter read them.
inline constexpr ValueDef kValues[] = {
    {"grip_max", Src::Story, 12, nullptr, 1.0f, 10000.0f, 0},
    {"hp_max", Src::Story, 11, nullptr, 1.0f, 10000.0f, 0},
    {"grip_drain", Src::Tuning, 0x00, nullptr, 0.0f, 100.0f, 0},
    {"grip_recover", Src::Tuning, 0x04, nullptr, 0.0f, 100.0f, 0},
    {"grip_empty_wait", Src::Tuning, 0x08, nullptr, 0.0f, 600.0f, 0},
    {"breathless_hp", Src::Tuning, 0x0C, nullptr, 0.0f, 10000.0f, 0},
    {"sword_charge_time", Src::Tuning, 0x18, nullptr, 0.01f, 600.0f, 0},
    {"bow_charge_time", Src::Tuning, 0x1C, nullptr, 0.01f, 600.0f, 0},
    {"jump_charge_time", Src::Tuning, 0x20, nullptr, 0.01f, 600.0f, 0},
    {"fall_damage_min", Src::Tuning, 0x2C, nullptr, 0.0f, 10000.0f, 0},
    {"fall_damage_max", Src::Tuning, 0x30, nullptr, 0.0f, 10000.0f, 0},
    {"hp_regen", Src::Tuning, 0x58, nullptr, 0.0f, 10000.0f, 0},
    {"hp_regen_delay", Src::Tuning, 0x5C, nullptr, 0.0f, 600.0f, 0},
    {"bow_speed", Src::Shot, 0, "ScrParam_bow_speed", 1.0f, 100000.0f, 0},
    {"bow_range", Src::Shot, 0, "ScrParam_bow_range", 0.0f, 100000.0f, 0},
    {"harpoon_speed", Src::Shot, 0, "ScrParam_harpoon_speed", 1.0f, 100000.0f, 0},
    {"harpoon_range", Src::Shot, 0, "ScrParam_harpoon_range", 0.0f, 100000.0f, 0},
    {"explosive_speed", Src::Shot, 0, "ScrParam_bombbow_speed", 1.0f, 100000.0f, 0},
    {"explosive_range", Src::Shot, 0, "ScrParam_bombbow_range", 0.0f, 100000.0f, 0},
    {"arrow_gravity", Src::Host, 0, nullptr, -1000.0f, 1000.0f, kArrowGravity},
    {"jump_height", Src::Host, 0, nullptr, 0.0f, 100.0f, 1.0f},
    {"motion_speed", Src::Host, 0, nullptr, 0.05f, 20.0f, 1.0f},
    {"run_speed", Src::Host, 0, nullptr, 0.05f, 20.0f, 1.0f},
    {"climb_speed", Src::Host, 0, nullptr, 0.05f, 20.0f, 1.0f},
    {"sword_damage", Src::Host, 0, nullptr, 0.0f, 1000.0f, 1.0f},
    {"bow_damage", Src::Host, 0, nullptr, 0.0f, 1000.0f, 1.0f},
    {"harpoon_damage", Src::Host, 0, nullptr, 0.0f, 1000.0f, 1.0f},
    {"explosive_damage", Src::Host, 0, nullptr, 0.0f, 1000.0f, 1.0f},
};
inline constexpr int kNumValues = static_cast<int>(sizeof kValues / sizeof kValues[0]);

enum class ItemKind : std::uint8_t { Mask, Cloak, Weapon, Other };
struct ItemDef {
    const char* name;
    int flag;  // the omake bit
    ItemKind kind;
    int weapon;  // SH_WeaponListDEFAULT id, 0 for none
};
// Retail item flags; 15 (bare hands), 16 (the torch) and the horse coats
// 8..14 are left out.
inline constexpr ItemDef kItems[] = {
    {"shaman_mask", 1, ItemKind::Mask, 0},
    {"strength_mask", 2, ItemKind::Mask, 0},
    {"power_mask", 3, ItemKind::Mask, 0},
    {"titans_mask", 4, ItemKind::Mask, 0},
    {"shaman_cloak", 5, ItemKind::Cloak, 0},
    {"strength_cloak", 6, ItemKind::Cloak, 0},
    {"deception_cloak", 7, ItemKind::Cloak, 0},
    {"bow", 17, ItemKind::Weapon, 4},
    {"explosive_arrow", 18, ItemKind::Weapon, 7},
    {"whistling_arrow", 19, ItemKind::Weapon, 6},
    {"harpoon", 20, ItemKind::Weapon, 5},
    {"sword", 21, ItemKind::Weapon, 1},
    {"sun_sword", 22, ItemKind::Weapon, 2},
    {"queens_sword", 23, ItemKind::Weapon, 3},
    {"cloth", 24, ItemKind::Other, 0},
    {"colossus_eye", 25, ItemKind::Other, 0},
    {"fruit_map", 26, ItemKind::Other, 0},
    {"lizard_stone", 27, ItemKind::Other, 0},
};
inline constexpr int kNumItems = static_cast<int>(sizeof kItems / sizeof kItems[0]);

// Where a memory value lives this tick, and what the game had there.
struct Track {
    std::uint32_t where = 0;  // its address (Story: index + 1); 0 while it does not exist
    float game = 0, written = 0;
    bool active = false;
};

struct ItemTrack {
    bool touched = false;
    int storyGet = 0, storySelect = 0, writtenGet = 0, writtenSelect = 0;
    std::vector<std::pair<std::string, int>> desires;  // owner, 1 give / 0 take; the last one holds
    std::vector<std::string> holders;                  // every mod that gave, took or equipped it (or its group)
};

struct MotionRatio {
    std::uint32_t obj = 0;
    float base = 1.0f, written = 1.0f;
    bool active = false;
};

struct Player {
    std::vector<std::pair<std::string, float>> sets[kNumValues];  // owner, value; the last one holds
    Track tracks[kNumValues];
    ItemTrack items[kNumItems];
    MotionRatio motion;
    bool hooked = false;
    bool accessoriesPending = false;
    bool saveSwapped = false;
    std::uint8_t savedGet[kNumItems] = {}, savedSelect[kNumItems] = {};
    float savedStory[kNumValues] = {};
    long long arrowsBent = 0;
};
inline Player& pl() {
    static Player p;
    return p;
}
inline bool diag() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_DIAG_PLAYER");
        return e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }();
    return on;
}

inline int valueIndex(const std::string& name) {
    for (int i = 0; i < kNumValues; ++i)
        if (name == kValues[i].name)
            return i;
    return -1;
}
inline const float* overrideOf(int i) {
    const auto& s = pl().sets[i];
    return s.empty() ? nullptr : &s.back().second;
}
inline float hostValue(int i) {
    const float* o = overrideOf(i);
    return o != nullptr ? *o : kValues[i].gameDefault;
}
inline float hostNamed(const char* name) {
    return hostValue(valueIndex(name));
}
inline bool sameBits(float a, float b) {
    return std::memcmp(&a, &b, 4) == 0;
}

inline bool timeAttack() {
    return ::gstatTimeAttackMode() != 0;
}

// The player's tuning record, 0 when there is no player.
inline std::uint32_t tuningRecord() {
    const std::uint32_t p = mc::playerObj();
    if (p == 0)
        return 0;
    const auto* w = static_cast<const ::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(ps2ptr<void>(p)));
    return w != nullptr ? w->editWorkInitData.addr : 0u;
}
inline std::uint32_t shotRecord(const char* name) {
    const std::uint32_t exp = ::kernel::xff_import::resolveImport(name);
    if (exp == 0)
        return 0;
    const std::uint32_t rec = ::kernel::xff_import::rd32(exp);
    return rec == 0 || rec == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol) ? 0u : rec;
}
inline std::uint32_t whereOf(int i) {
    const ValueDef& v = kValues[i];
    switch (v.src) {
    case Src::Tuning: {
        const std::uint32_t r = tuningRecord();
        return r != 0 ? r + v.off : 0u;
    }
    case Src::Shot: {
        const std::uint32_t r = shotRecord(v.param);
        return r != 0 ? r + offsetof(::gamecore::ScrParam, value) : 0u;
    }
    case Src::Story:
        return mc::playerObj() != 0 ? v.off + 1u : 0u;
    default:
        return 0;
    }
}
inline float readAt(int i, std::uint32_t where) {
    if (kValues[i].src == Src::Story)
        return ::gamecore::_gameFWorkChk(static_cast<std::int32_t>(where - 1u));
    return *ps2ptr<float>(where);
}
inline void writeAt(int i, std::uint32_t where, float v) {
    if (kValues[i].src == Src::Story)
        ::gamecore::_gameFWorkSet(static_cast<std::int32_t>(where - 1u), v);
    else
        *ps2ptr<float>(where) = v;
}
// The value now, where the game reads it.
inline float liveValue(int i) {
    if (kValues[i].src == Src::Host)
        return hostValue(i);
    const std::uint32_t w = whereOf(i);
    return w != 0 ? readAt(i, w) : NAN;
}

// One memory value: the game's value taken whenever it differs from what was written, the override written.
inline void applyValue(int i) {
    if (kValues[i].src == Src::Host)
        return;
    Track& t = pl().tracks[i];
    const std::uint32_t where = whereOf(i);
    const float* o = overrideOf(i);
    if (where == 0) {
        t.active = false;
        t.where = 0;
        return;
    }
    const float live = readAt(i, where);
    if (where != t.where || !t.active || !sameBits(live, t.written))
        t.game = live;
    t.where = where;
    if (o != nullptr) {
        if (!sameBits(live, *o))
            writeAt(i, where, *o);
        t.written = *o;
        t.active = true;
    } else if (t.active) {
        if (sameBits(live, t.written))
            writeAt(i, where, t.game);
        t.active = false;
    }
}

// ---------------------------------------------------------------- motion play ratio (run, climb, everything)

inline bool runMode(const char* m) {
    return std::strcmp(m, "RUN") == 0;
}
inline bool climbMode(const char* m) {
    return std::strncmp(m, "GRIP", 4) == 0 || std::strncmp(m, "HANG", 4) == 0;
}
// A factor over the ratio the game keeps (SCRSetCharaMotionPlaySpeedRatioDirect's cell, which scripts and colossus
// hitches write too): a value the game writes becomes the new base.
inline void applyMotion() {
    MotionRatio& s = pl().motion;
    const std::uint32_t obj = mc::playerObj();
    if (obj != s.obj) {
        s.obj = obj;
        s.active = false;
    }
    if (obj == 0)
        return;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    if (cc == nullptr)
        return;
    const char* mode = mc::playerModeName(cc->controlMode);
    float factor = hostNamed("motion_speed");
    if (runMode(mode))
        factor *= hostNamed("run_speed");
    if (climbMode(mode))
        factor *= hostNamed("climb_speed");
    const float cur = cc->motionPlaySpeedRatio;
    if (!s.active || !sameBits(cur, s.written))
        s.base = cur;
    if (factor == 1.0f) {
        if (s.active && sameBits(cur, s.written))
            ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(ps2ptr<std::uint8_t>(obj), s.base);
        s.active = false;
        return;
    }
    const float target = s.base * factor;
    if (!sameBits(cur, target))
        ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(ps2ptr<std::uint8_t>(obj), target);
    s.written = target;
    s.active = true;
}

// ---------------------------------------------------------------- host hooks

// processSubObjectPair opens an arrow's flight frame, before its move: last frame's fall (kArrowGravity) is corrected
// to the mod's, so the velocity the move uses carries the mod's fall.
inline bool hookArrowFrame(mh::Frame& f) {
    const float g = hostNamed("arrow_gravity");
    if (sameBits(g, kArrowGravity))
        return false;
    auto* const n = static_cast<::gamecore::ArrowNode*>(mh::addrToHost(static_cast<std::uint64_t>(f.args[0].i)));
    if (n == nullptr || n->state != ::gamecore::kArrowStateFlight || n->dropping == 0 || n->inWater != 0)
        return false;
    n->velocity[1] += (kArrowGravity - g) * gcGlobal()->gameDelta;
    ++pl().arrowsBent;
    return false;
}

// After calcDamageClassWeightOutput: the weight a hit takes off a weak point, by damage kind.
inline bool hookDamageWeight(mh::Frame& f) {
    const int kind = static_cast<int>(f.args[2].i);
    const char* name = kind == 0 || kind == 5 ? "sword_damage"
                       : kind == 1            ? "bow_damage"
                       : kind == 2            ? "harpoon_damage"
                       : kind == 4            ? "explosive_damage"
                                              : nullptr;
    if (name == nullptr)
        return false;
    const float k = hostNamed(name);
    if (k != 1.0f)
        f.ret.f *= static_cast<double>(k);
    return false;
}

// After calcJumpTakeoffVelocity for the player: the upward speed times sqrt(jump_height), so the rise is that many times
// the game's (v^2 / 2g).
inline bool hookJump(mh::Frame& f) {
    const float k = hostNamed("jump_height");
    if (k == 1.0f)
        return false;
    const std::uint32_t obj = static_cast<std::uint32_t>(f.args[1].i);
    if (obj == 0 || obj != mc::playerObj())
        return false;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
    if (cc == nullptr || !(cc->layout.velocity[1] > 0.0f))
        return false;
    const float before = cc->layout.velocity[1];
    cc->layout.velocity[1] = before * std::sqrt(k);
    if (diag())
        std::fprintf(stderr, "[player] jump take-off vy %.3f -> %.3f\n", before, cc->layout.velocity[1]);
    return false;
}

// ---------------------------------------------------------------- items

inline int itemIndex(const PlayerCall& c) {
    for (int i = 0; i < kNumItems; ++i)
        if (c.hasValue ? kItems[i].flag == static_cast<int>(c.value) : c.name == kItems[i].name)
            return i;
    return -1;
}
inline int liveGet(int i) {
    return ::gamecore::_omakeGetFlagChk(static_cast<std::uint32_t>(kItems[i].flag)) != 0 ? 1 : 0;
}
inline int liveSelect(int i) {
    return ::gamecore::_omakeSelectFlagChk(kItems[i].flag) != 0 ? 1 : 0;
}
inline void rawBit(std::uint8_t* bits, int flag, int on) {
    std::uint8_t& b = bits[flag >> 3];
    b = static_cast<std::uint8_t>(on ? (b | (1u << (flag & 7))) : (b & ~(1u << (flag & 7))));
}
inline bool held(int i) {
    return kItems[i].weapon != 0 && ::gamecore::getSelectWeapon() == kItems[i].weapon;
}
inline bool worn(int i) {
    return kItems[i].kind == ItemKind::Mask || kItems[i].kind == ItemKind::Cloak;
}
// What the game changed since the last write is the story's.
inline void reconcile(int i) {
    ItemTrack& t = pl().items[i];
    if (!t.touched)
        return;
    const int g = liveGet(i), s = liveSelect(i);
    if (g != t.writtenGet)
        t.storyGet = g;
    if (s != t.writtenSelect)
        t.storySelect = s;
    t.writtenGet = g;
    t.writtenSelect = s;
}
inline void touch(int i, const std::string& owner) {
    ItemTrack& t = pl().items[i];
    if (std::find(t.holders.begin(), t.holders.end(), owner) == t.holders.end())
        t.holders.push_back(owner);
    if (t.touched)
        return;
    t.touched = true;
    t.storyGet = t.writtenGet = liveGet(i);
    t.storySelect = t.writtenSelect = liveSelect(i);
}
inline void noteWritten() {
    for (int i = 0; i < kNumItems; ++i)
        if (pl().items[i].touched) {
            pl().items[i].writtenGet = liveGet(i);
            pl().items[i].writtenSelect = liveSelect(i);
        }
}
inline void reloadAccessories() {
    Player& p = pl();
    if (p.accessoriesPending || mc::playerObj() == 0)
        return;
    p.accessoriesPending = true;
    mc::host().jobs.push_back([]() {
        pl().accessoriesPending = false;
        if (mc::playerObj() == 0 || timeAttack())
            return;
        ::gamecore::gStatLoadPlayerAccessories();
        if (diag())
            std::fprintf(stderr, "[player] accessories reloaded\n");
    });
    mc::startService();
}
// The radio group an item's select belongs to (_omakeSelectFlagSet's tables), every member touched.
inline void touchGroup(int i, const std::string& owner) {
    const int f = kItems[i].flag;
    const int lo = f <= 4 ? 1 : f <= 7 ? 5 : 0, hi = f <= 4 ? 4 : f <= 7 ? 7 : -1;
    for (int k = 0; k < kNumItems; ++k)
        if (k == i || (kItems[k].flag >= lo && kItems[k].flag <= hi))
            touch(k, owner);
}

// Each tick outside Time Attack: a give or take in force holds through whatever the game restored.
inline void enforceItems() {
    if (timeAttack() || mc::playerObj() == 0)
        return;
    bool reload = false;
    for (int i = 0; i < kNumItems; ++i) {
        ItemTrack& t = pl().items[i];
        if (!t.touched)
            continue;
        reconcile(i);
        if (t.desires.empty())
            continue;
        const int want = t.desires.back().second;
        if (want == 1 && liveGet(i) == 0) {
            ::gamecore::_omakeGetFlagSet(kItems[i].flag);
        } else if (want == 0) {
            if (liveGet(i) != 0)
                ::_omakeGetFlagCls(kItems[i].flag);
            if (liveSelect(i) != 0 && !held(i)) {
                ::gamecore::_omakeSelectFlagCls(kItems[i].flag);
                reload = reload || worn(i);
            }
        }
    }
    noteWritten();
    if (reload)
        reloadAccessories();
}

// The story's bits back for the touched items no mod holds any more (all of them with `all`).
inline void restoreItems(bool all) {
    bool reload = false;
    std::uint8_t* const get = ::omakeGetFlags();
    std::uint8_t* const sel = ::omakeSelectFlags();
    for (int i = 0; i < kNumItems; ++i) {
        ItemTrack& t = pl().items[i];
        if (!t.touched || (!all && !t.holders.empty()))
            continue;
        reconcile(i);
        if (!timeAttack()) {
            const int s = t.storyGet != 0 ? t.storySelect : 0;
            if (worn(i) && liveSelect(i) != s)
                reload = true;
            rawBit(get, kItems[i].flag, t.storyGet);
            rawBit(sel, kItems[i].flag, s);
        }
        t = ItemTrack{};
    }
    if (reload)
        reloadAccessories();
}

// gStatCheckPointSaveCore copies the live bits and game work into the checkpoint image: the story's go in, then the
// mod's come back. Not inside Time Attack, whose own snapshots are of its own block.
inline bool hookSaveBefore(mh::Frame&) {
    Player& p = pl();
    p.saveSwapped = false;
    if (timeAttack())
        return false;
    std::uint8_t* const get = ::omakeGetFlags();
    std::uint8_t* const sel = ::omakeSelectFlags();
    for (int i = 0; i < kNumItems; ++i) {
        ItemTrack& t = p.items[i];
        if (!t.touched)
            continue;
        reconcile(i);
        p.savedGet[i] = static_cast<std::uint8_t>(liveGet(i));
        p.savedSelect[i] = static_cast<std::uint8_t>(liveSelect(i));
        rawBit(get, kItems[i].flag, t.storyGet);
        rawBit(sel, kItems[i].flag, t.storyGet != 0 ? t.storySelect : 0);
    }
    for (int i = 0; i < kNumValues; ++i) {
        Track& t = p.tracks[i];
        if (kValues[i].src != Src::Story || !t.active || t.where == 0)
            continue;
        p.savedStory[i] = readAt(i, t.where);
        writeAt(i, t.where, t.game);
    }
    p.saveSwapped = true;
    return false;
}
inline bool hookSaveAfter(mh::Frame&) {
    Player& p = pl();
    if (!p.saveSwapped)
        return false;
    p.saveSwapped = false;
    std::uint8_t* const get = ::omakeGetFlags();
    std::uint8_t* const sel = ::omakeSelectFlags();
    int n = 0;
    for (int i = 0; i < kNumItems; ++i) {
        if (!p.items[i].touched)
            continue;
        rawBit(get, kItems[i].flag, p.savedGet[i]);
        rawBit(sel, kItems[i].flag, p.savedSelect[i]);
        ++n;
    }
    for (int i = 0; i < kNumValues; ++i) {
        const Track& t = p.tracks[i];
        if (kValues[i].src != Src::Story || !t.active || t.where == 0)
            continue;
        writeAt(i, t.where, p.savedStory[i]);
        ++n;
    }
    if (diag() && n > 0)
        std::fprintf(stderr, "[player] checkpoint save: %d mod item(s) or value(s) kept out\n", n);
    return false;
}

// After gStatCheckPointLoad or omakeStatInit wrote the whole omake block (a load, a restart, a New Game): what it
// holds is the story's, even where it equals what a mod wrote. Not inside Time Attack.
inline bool hookStoryWritten(mh::Frame&) {
    if (timeAttack())
        return false;
    for (int i = 0; i < kNumItems; ++i) {
        ItemTrack& t = pl().items[i];
        if (!t.touched)
            continue;
        t.storyGet = t.writtenGet = liveGet(i);
        t.storySelect = t.writtenSelect = liveSelect(i);
    }
    return false;
}

inline void hook() {
    Player& p = pl();
    if (p.hooked)
        return;
    using ::kernel::platform::modHooksSetHost;
    using ::kernel::platform::modHooksSetHostAfter;
    p.hooked = modHooksSetHost("processSubObjectPair", &hookArrowFrame) &&
               modHooksSetHostAfter("calcDamageClassWeightOutput", &hookDamageWeight) &&
               modHooksSetHostAfter("calcJumpTakeoffVelocity", &hookJump) &&
               modHooksSetHost("gStatCheckPointSaveCore", &hookSaveBefore) &&
               modHooksSetHostAfter("gStatCheckPointSaveCore", &hookSaveAfter) &&
               modHooksSetHostAfter("gStatCheckPointLoad", &hookStoryWritten) &&
               modHooksSetHostAfter("omakeStatInit", &hookStoryWritten);
    if (!p.hooked)
        std::fprintf(stderr, "[player] a function the player table needs is not hookable in this exe\n");
}

inline void tick() {
    for (int i = 0; i < kNumValues; ++i)
        applyValue(i);
    applyMotion();
    enforceItems();
}

// ---------------------------------------------------------------- the dispatch from Lua

inline bool setValue(PlayerCall& c) {
    const int i = valueIndex(c.name);
    if (i < 0) {
        c.err = "no value '" + c.name + "' (player.get lists them)";
        return false;
    }
    const ValueDef& v = kValues[i];
    if (!(c.value >= v.lo && c.value <= v.hi)) {
        char b[160];
        std::snprintf(b, sizeof b, "'%s' is %g to %g", v.name, static_cast<double>(v.lo), static_cast<double>(v.hi));
        c.err = b;
        return false;
    }
    hook();
    if (!pl().hooked) {
        c.err = "the player's functions are not hookable in this exe";
        return false;
    }
    auto& s = pl().sets[i];
    s.erase(std::remove_if(s.begin(), s.end(), [&](const auto& e) { return e.first == c.owner; }), s.end());
    s.emplace_back(c.owner, static_cast<float>(c.value));
    applyValue(i);
    if (diag())
        std::fprintf(stderr, "[player] %s/%s = %g (game %g)\n", c.owner.c_str(), v.name, c.value,
                     static_cast<double>(pl().tracks[i].game));
    return true;
}

inline int resetOwner(const std::string& owner, int only) {
    int n = 0;
    for (int i = 0; i < kNumValues; ++i) {
        if (only >= 0 && i != only)
            continue;
        auto& s = pl().sets[i];
        const std::size_t before = s.size();
        s.erase(std::remove_if(s.begin(), s.end(), [&](const auto& e) { return e.first == owner; }), s.end());
        if (s.size() != before) {
            ++n;
            applyValue(i);
        }
    }
    applyMotion();
    return n;
}

// An owner's gives, takes and equips dropped (one item's, or all with only < 0), the story's bits back where no mod
// holds them any more; the count dropped.
inline int releaseItems(const std::string& owner, int only) {
    int n = 0;
    for (int i = 0; i < kNumItems; ++i) {
        ItemTrack& t = pl().items[i];
        if (only >= 0 && i != only)
            continue;
        const std::size_t before = t.holders.size();
        t.desires.erase(
            std::remove_if(t.desires.begin(), t.desires.end(), [&](const auto& e) { return e.first == owner; }),
            t.desires.end());
        t.holders.erase(std::remove(t.holders.begin(), t.holders.end(), owner), t.holders.end());
        if (t.holders.size() != before)
            ++n;
    }
    if (n > 0)
        restoreItems(false);
    return n;
}

inline bool itemOp(PlayerCall& c) {
    const int i = itemIndex(c);
    if (i < 0) {
        c.err = "no item " + (c.hasValue ? std::to_string(static_cast<long long>(c.value)) : "'" + c.name + "'") +
                " (player.items lists them)";
        return false;
    }
    if (mc::playerObj() == 0) {
        c.err = "no player in play";
        return false;
    }
    if (timeAttack()) {
        c.err = "not during a Time Attack";
        return false;
    }
    hook();
    if (!pl().hooked) {
        c.err = "the save is not hookable in this exe";
        return false;
    }
    for (int k = 0; k < kNumItems; ++k)
        reconcile(k);
    ItemTrack& t = pl().items[i];
    const ItemDef& d = kItems[i];
    if (c.op == "give" || c.op == "take") {
        const bool want = c.op == "give";
        if (!want && liveSelect(i) != 0 && held(i)) {
            c.err = std::string(d.name) + " is in the player's hand";
            return false;
        }
        touch(i, c.owner);
        t.desires.erase(
            std::remove_if(t.desires.begin(), t.desires.end(), [&](const auto& e) { return e.first == c.owner; }),
            t.desires.end());
        t.desires.emplace_back(c.owner, want);
        enforceItems();
        if (diag())
            std::fprintf(stderr, "[player] %s %s %s (flag %d): get %d select %d, story get %d\n", c.owner.c_str(),
                         c.op.c_str(), d.name, d.flag, liveGet(i), liveSelect(i), t.storyGet);
        return true;
    }
    // equip: the item menu's tick
    if (liveGet(i) == 0) {
        c.err = std::string(d.name) + " is not owned (player.give)";
        return false;
    }
    touchGroup(i, c.owner);
    bool changed = false;
    if (c.on) {
        changed = liveSelect(i) == 0;
        ::gamecore::_omakeSelectFlagSet(d.flag);
    } else if (liveSelect(i) != 0) {
        if (held(i)) {
            c.err = std::string(d.name) + " is in the player's hand";
            return false;
        }
        ::gamecore::_omakeSelectFlagCls(d.flag);
        changed = true;
    }
    noteWritten();
    if (changed && worn(i))
        reloadAccessories();
    if (diag())
        std::fprintf(stderr, "[player] %s equip %s %d: select %d\n", c.owner.c_str(), d.name, c.on ? 1 : 0,
                     liveSelect(i));
    return true;
}

inline bool dispatch(PlayerCall& c) {
    const std::string& op = c.op;
    if (op == "tick") {
        if (pl().hooked)
            tick();
        ::gamecore::mod_player_motions::tick();
        ::gamecore::mod_player_rest::tick();
        return true;
    }
    if (op == "rest_spot")
        return ::gamecore::mod_player_rest::spotOp(c);
    if (op == "resting") {
        ::gamecore::mod_player_rest::resting(c);
        return true;
    }
    if (op == "motions")
        return ::gamecore::mod_player_motions::start(c);
    if (op == "motions_off") {
        c.out.push_back(::gamecore::mod_player_motions::stop(c.owner) ? 1 : 0);
        return true;
    }
    if (op == "motion_state") {
        ::gamecore::mod_player_motions::state(c);
        return true;
    }
    if (op == "set")
        return setValue(c);
    if (op == "reset") {
        if (c.name.empty()) {
            c.out.push_back(resetOwner(c.owner, -1) + releaseItems(c.owner, -1));
            return true;
        }
        if (const int v = valueIndex(c.name); v >= 0) {
            c.out.push_back(resetOwner(c.owner, v));
            return true;
        }
        const int it = itemIndex(c);
        if (it < 0) {
            c.err = "no value or item '" + c.name + "'";
            return false;
        }
        c.out.push_back(releaseItems(c.owner, it));
        return true;
    }
    if (op == "get") {
        for (int i = 0; i < kNumValues; ++i) {
            c.outNames.emplace_back(kValues[i].name);
            c.out.push_back(liveValue(i));
        }
        const std::uint32_t p = mc::playerObj();
        if (p != 0) {
            c.outNames.emplace_back("hp");
            c.out.push_back(::gamecore::getPlayerHp());
            c.outNames.emplace_back("grip");
            c.out.push_back(::gamecore::getPlayerGrip());
            const ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p));
            c.outStr = mc::playerModeName(cc->controlMode);
            c.outStr2 = ::gamecore::mod_player_rest::motionAnim(cc->animation.curAnimation.addr);
        }
        return true;
    }
    if (op == "arrows") {
        std::uint32_t node = *ps2ptr<std::uint32_t>(cell::gamecore::arrowActiveHead);
        for (int guard = 0; node != 0 && guard < 64; ++guard) {
            const auto* n = ps2ptr<const ::gamecore::ArrowNode>(node);
            float pos[3] = {NAN, NAN, NAN};
            mc::posOf(n->layoutObj, pos);
            const char* kind = n->kind == ::gamecore::kArrowKindBow        ? "bow"
                               : n->kind == ::gamecore::kArrowKindHarpoon  ? "harpoon"
                               : n->kind == ::gamecore::kArrowKindSoundBow ? "whistling"
                               : n->kind == ::gamecore::kArrowKindBombBow  ? "explosive"
                                                                           : "?";
            c.outNames.emplace_back(kind);
            for (double v :
                 {static_cast<double>(n->kind), static_cast<double>(n->state), static_cast<double>(pos[0]),
                  static_cast<double>(pos[1]), static_cast<double>(pos[2]), static_cast<double>(n->velocity[0]),
                  static_cast<double>(n->velocity[1]), static_cast<double>(n->velocity[2]), static_cast<double>(n->age),
                  static_cast<double>(n->straightTime * n->powerRatio), static_cast<double>(n->powerRatio),
                  static_cast<double>(n->dropping), static_cast<double>(n->inWater)})
                c.out.push_back(v);
            node = n->next.addr;
        }
        return true;
    }
    if (op == "items") {
        const bool inPlay = mc::playerObj() != 0;
        for (int i = 0; i < kNumItems; ++i) {
            const ItemTrack& t = pl().items[i];
            c.out.push_back(kItems[i].flag);
            c.out.push_back(inPlay ? liveGet(i) : 0);
            c.out.push_back(inPlay ? liveSelect(i) : 0);
            c.out.push_back(inPlay && held(i) ? 1 : 0);
            c.outNames.emplace_back(kItems[i].name);
            c.outNames.emplace_back(kItems[i].kind == ItemKind::Mask     ? "mask"
                                    : kItems[i].kind == ItemKind::Cloak  ? "cloak"
                                    : kItems[i].kind == ItemKind::Weapon ? "weapon"
                                                                         : "other");
            c.outNames.emplace_back(t.desires.empty() ? std::string() : t.desires.back().first);
        }
        return true;
    }
    if (op == "give" || op == "take" || op == "equip")
        return itemOp(c);
    if (op == "forget") {
        resetOwner(c.owner, -1);
        releaseItems(c.owner, -1);
        ::gamecore::mod_player_motions::stop(c.owner);
        ::gamecore::mod_player_rest::forget(c.owner);
        return true;
    }
    if (op == "story") {
        bool any = false;
        for (const auto& t : pl().items)
            any = any || t.touched;
        if (any) {
            restoreItems(true);
            if (diag())
                std::fprintf(stderr, "[player] new story: the items mods gave or took are dropped\n");
        }
        return true;
    }
    c.err = "unknown operation " + op;
    return false;
}

}  // namespace mod_player
}  // namespace gamecore
