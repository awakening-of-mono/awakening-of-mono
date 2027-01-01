#pragma once
// Achievements (PC extra): the triggers read off the characters, the ending and the lizard flags, polled once a frame.
#include <cstdint>

#include "../../kernel/isys/xff_import_backend.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "achievements_backend.h"
#include "../../kernel/platform/coop_horse_backend.h"

namespace gamecore {

inline int32_t GAMEUTIL_get_player_obj();
inline std::int32_t GAMEUTIL_get_horse_obj();
inline bool aom_bossRushRunning();  // ui/boss_rush_backend.h

namespace achievements {
namespace hard {

using ::kernel::ps2mem::ps2ptr;

// A ControlMode_* export, looked up each time: the export moves when the player is loaded again.
struct Mode {
    const char* name;
};
inline bool modeIs(const Mode& m, std::uint32_t value) {
    std::uint32_t addr = 0;
    return ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(m.name), addr) && addr != 0 &&
           ::kernel::xff_import::rd32(addr) == value;
}

inline bool objOk(std::uint32_t obj) {
    return obj >= 0x10000u && ::kernel::ps2mem::isMapped(obj, 16);
}
inline ::manager::CharacterClass* charaOf(std::uint32_t obj) {
    return ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(obj));
}

// A sheet's first row while its module is resident; 0 otherwise. A layout's +0x17C and a character's latest motion hold
// resolved rows, so the same pointer means the same def.
inline std::uint32_t sheetRows(const char* sheetName) {
    std::uint32_t sheet = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(sheetName), sheet) || sheet == 0 ||
        sheet == static_cast<std::uint32_t>(DldSysUndefSymbol))
        return 0;
    return ::kernel::xff_import::rd32(sheet + 0x10u);
}

// The collision def of the object a geometry pointer is on; 0 for none.
inline std::uint32_t defOfGeometry(::manager::GeometryPointer* geo) {
    const std::uint32_t obj = static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(geo));
    if (!objOk(obj))
        return 0;
    const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj));
    return lc != nullptr ? lc->collisionEntry.addr : 0u;
}

constexpr int kPlayers = 2;
inline std::uint32_t playerObj(int p) {
    return p == 0 ? static_cast<std::uint32_t>(GAMEUTIL_get_player_obj()) : ::kernel::platform::coop::playerObject(1);
}
// The horse player `p` rides, else the player's own unless another player rides it.
inline std::uint32_t horseObj(int p) {
    namespace C = ::kernel::platform::coop;
    const std::uint32_t own = p == 0 ? static_cast<std::uint32_t>(GAMEUTIL_get_horse_obj()) : C::state().horseObj[1];
    if (!C::colossusRulesOn())
        return own;
    if (const std::uint32_t horse = C::horseUnder(playerObj(p)); horse != 0)
        return horse;
    return C::riderSlot(own) < 0 ? own : 0u;
}

// Stuntman's stunts begun since the last look, one bit each: 0..7 from the player and horse control modes, 8 (quick
// start) from the horse's motion, 9 (pet Agro) from the player's.
struct StuntEyes {
    std::uint32_t player = 0, playerMode = 0, playerMotion = 0;
    std::uint32_t horse = 0, horseMode = 0, horseMotion = 0;
};
inline int stunts(StuntEyes& s, std::uint32_t player, std::uint32_t horse) {
    static Mode s_player[] = {
        {"ControlMode_PLAYER_JUMP_HORSE"},         {"ControlMode_PLAYER_RIDING_HANG"},
        {"ControlMode_PLAYER_RIDING_HANG_DOWN_L"}, {"ControlMode_PLAYER_RIDING_HANG_DOWN_R"},
        {"ControlMode_PLAYER_RIDING_STAND"},
    };
    static Mode s_horse[] = {
        {"ControlMode_HORSE_RUN_STOP"},
        {"ControlMode_HORSE_QUICK_TURN"},
        {"ControlMode_HORSE_JUMP"},
    };
    constexpr int kFirstHorseBit = 5, kQuickStartBit = 8, kPetBit = 9;
    constexpr std::uint32_t kPetRow = 579;  // SH_PHMotionKindPLAYER: Circle with no weapon, mounted and standing
    // SH_PHMotionKindHORSE: the SCRHorseDash start (motion-orient key 146), stick pulled back with the accelerate press
    constexpr std::uint32_t kQuickStartRow = 45;
    int seen = 0;
    if (objOk(player)) {
        const std::uint32_t mode = static_cast<std::uint32_t>(charaOf(player)->controlMode);
        const std::uint32_t motion =
            static_cast<std::uint32_t>(::manager::GAMEUTIL_get_motion_kind(static_cast<int>(player)));
        if (player == s.player && mode != s.playerMode)
            for (int i = 0; i < 5; ++i)
                if (modeIs(s_player[i], mode))
                    seen |= 1 << i;
        if (player == s.player && motion != s.playerMotion && motion != 0) {
            const std::uint32_t rows = sheetRows("SH_PHMotionKindPLAYER");
            if (rows != 0 && motion == rows + kPetRow * 0xDCu)
                seen |= 1 << kPetBit;
        }
        s.playerMode = mode;
        s.playerMotion = motion;
    }
    s.player = objOk(player) ? player : 0u;
    if (objOk(horse)) {
        const std::uint32_t mode = static_cast<std::uint32_t>(charaOf(horse)->controlMode);
        const std::uint32_t motion =
            static_cast<std::uint32_t>(::manager::GAMEUTIL_get_motion_kind(static_cast<int>(horse)));
        if (horse == s.horse && mode != s.horseMode)
            for (int i = 0; i < 3; ++i)
                if (modeIs(s_horse[i], mode))
                    seen |= 1 << (kFirstHorseBit + i);
        if (horse == s.horse && motion != s.horseMotion && motion != 0) {
            const std::uint32_t rows = sheetRows("SH_PHMotionKindHORSE");
            if (rows != 0 && motion == rows + kQuickStartRow * 0xDCu)
                seen |= 1 << kQuickStartBit;
        }
        s.horseMode = mode;
        s.horseMotion = motion;
    }
    s.horse = objOk(horse) ? horse : 0u;
    return seen;
}

}  // namespace hard
}  // namespace achievements

// Borrowed Wings, River Rider: hanging from a hawk or a fish by its edge for 30 s or more, tested on release. The
// parent is latched on entering HANG2_EDGE_START; only the KITE and NAMAZU collision defs count, as on the PS3.
// Name invented: not in the binary
inline void aom_achievementsPollHang() {
    namespace H = achievements::hard;
    static H::Mode s_start{"ControlMode_PLAYER_HANG2_EDGE_START"}, s_edge{"ControlMode_PLAYER_HANG2_EDGE"};
    struct State {
        std::uint32_t obj = 0, prev = 0;
        int kind = 0;  // 0 none, 1 hawk, 2 fish
        float t0 = 0.0f;
    };
    static State s_state[H::kPlayers];
    for (int p = 0; p < H::kPlayers; ++p) {
        State& s = s_state[p];
        const std::uint32_t obj = H::playerObj(p);
        if (!H::objOk(obj)) {
            s = State{};
            continue;
        }
        ::manager::CharacterClass* const cc = H::charaOf(obj);
        const std::uint32_t mode = static_cast<std::uint32_t>(cc->controlMode);
        if (obj != s.obj) {
            s = State{};
            s.obj = obj;
            s.prev = mode;
            continue;
        }
        if (mode == s.prev)
            continue;
        const float now = gcGlobal()->gameTime;
        if (H::modeIs(s_start, mode)) {
            const std::uint32_t def = H::defOfGeometry(&cc->layout.geometryPointer);
            s.kind = 0;
            if (def != 0 && def == H::sheetRows("SH_ColObjDefKITE"))
                s.kind = 1;
            else if (def != 0 && def == H::sheetRows("SH_ColObjDefNAMAZU"))
                s.kind = 2;
            s.t0 = now;
        } else if (H::modeIs(s_edge, s.prev)) {
            if (s.kind != 0 && now - s.t0 >= 30.0f)
                achievements::unlock(s.kind == 1 ? achievements::kBorrowedWings : achievements::kRiverRider);
            s.kind = 0;
        }
        s.prev = mode;
    }
}

// Hang in There: from the fountain stage's load request to the flag that ends its loop, 60 s or more.
// Name invented: not in the binary
inline void aom_achievementsPollEnding() {
    static bool s_on = false, s_wasSet = false;
    static float s_t0 = 0.0f;
    if (::gameflowState() != 4 || stagemanager_checkstageAlreadyLoadRequested(222) == 0) {
        s_on = false;
        return;
    }
    const bool set = _gameFlagChk(0x210) != 0;
    const float now = gcGlobal()->gameTime;
    if (!s_on) {
        s_on = true;
        s_wasSet = set;
        s_t0 = now;
        return;
    }
    if (set && !s_wasSet && now - s_t0 >= 60.0f)
        achievements::unlock(achievements::kHangInThere);
    s_wasSet = set;
}

// The Garden: the first time a player's ground, the vertical collision result, is on HOME_GARDEN's collision def. The
// ending's garden has END_HOME_GARDEN* defs.
// Name invented: not in the binary
inline void aom_achievementsPollGarden() {
    namespace H = achievements::hard;
    static std::uint32_t s_ground[H::kPlayers] = {};
    for (int p = 0; p < H::kPlayers; ++p) {
        const std::uint32_t obj = H::playerObj(p);
        if (!H::objOk(obj)) {
            s_ground[p] = 0;
            continue;
        }
        ::manager::CharacterClass* const cc = H::charaOf(obj);
        const std::uint32_t ground =
            cc->vColFindInfo.linked != 0
                ? static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&cc->vColFindInfo.geometryPointer))
                : 0u;
        if (ground == s_ground[p])
            continue;
        s_ground[p] = ground;
        if (ground == 0 || ::gameflowState() == 4)
            continue;
        const std::uint32_t def = H::defOfGeometry(&cc->vColFindInfo.geometryPointer);
        if (def != 0 && def == H::sheetRows("SH_ColObjDefHOME_GARDEN"))
            achievements::unlock(achievements::kTheGarden);
    }
}

// Name invented: not in the binary
inline void aom_achievementsPollStunts() {
    namespace H = achievements::hard;
    static H::StuntEyes s_eyes[H::kPlayers];
    for (int p = 0; p < H::kPlayers; ++p)
        if (const int seen = H::stunts(s_eyes[p], H::playerObj(p), H::horseObj(p)); seen != 0)
            for (int i = 0; i < 10; ++i)
                if ((seen >> i & 1) != 0)
                    achievements::noteStunt(i);
}

// White Tail Hunter: the last listed lizard killed in play. A load replaces the whole table, so only one bit
// appearing between two contiguous frames counts.
// Name invented: not in the binary
inline void aom_achievementsPollLizards() {
    static constexpr struct {
        std::int16_t area, id;
    } kPoints[] = {
#include "lizard_points.inc"
    };
    constexpr int kCount = static_cast<int>(sizeof kPoints / sizeof kPoints[0]);
    static int s_prev = -1;
    static std::int32_t s_prevTime = 0;
    const std::int32_t now = vschedGameTime();
    const bool contiguous = now >= s_prevTime && now - s_prevTime < 600;
    s_prevTime = now;
    const std::uint32_t player = achievements::hard::playerObj(0);
    if (!achievements::hard::objOk(player)) {
        s_prev = -1;
        return;
    }
    int set = 0;
    for (const auto& pt : kPoints)
        set += gexsFlagChk(pt.area, pt.id) != 0 ? 1 : 0;
    if (s_prev >= 0 && contiguous && set == kCount && s_prev == kCount - 1)
        achievements::unlock(achievements::kWhiteTailHunter);
    s_prev = set;
}

// Bullseye: a lizard whose tail an arrow took gets up and dashes off. The tail-shot states end in Dash once the tail is
// off, or in Death when the lizard is killed first.
// Name invented: not in the binary
inline void aom_achievementsPollTailShot() {
    namespace H = achievements::hard;
    constexpr int kNodes = 20;
    static std::uint32_t s_shot[2][kNodes] = {};  // the lizard seen in a tail-shot state, by pool and node
    if (achievements::earned(achievements::kBullseye))
        return;
    const std::uint32_t pools[2] = {cell::gamecore::smallObjPoolA, cell::gamecore::smallObjPoolB};
    for (int p = 0; p < 2; ++p) {
        const SmallManager* const mgr = H::ps2ptr<SmallManager>(pools[p]);
        for (int i = 0; i < kNodes; ++i) {
            const std::uint32_t was = s_shot[p][i];
            s_shot[p][i] = 0;
            const std::uint32_t obj = i < mgr->nodeCount ? static_cast<std::uint32_t>(mgr->nodes250[i].obj) : 0u;
            if (!H::objOk(obj))
                continue;
            const std::uint32_t work = ::manager::GetScriptCharacterClass(H::ps2ptr<std::uint8_t>(obj))->aiWork.addr;
            if (!H::objOk(work) || H::ps2ptr<AnimalWork>(work)->type != kAnimalLizard)
                continue;
            const GexWork* const gex = H::ps2ptr<GexWork>(work);
            if (gex->state == kGexStateTailShot || gex->state == kGexStateTailShotSlope)
                s_shot[p][i] = obj;
            else if (was == obj && gex->state == kGexStateDash && gex->gexCommon.tailDetached != 0 &&
                     gex->deathStarted == 0)
                achievements::unlock(achievements::kBullseye);
        }
    }
}

// runtime::frameBegin, after aom_achievementsTick.
// Name invented: not in the binary
inline void aom_achievementsHardTick() {
    if (!achievements::recording() || ::gstatTimeAttackMode() != 0 || aom_bossRushRunning())
        return;
    aom_achievementsPollHang();
    aom_achievementsPollEnding();
    aom_achievementsPollGarden();
    aom_achievementsPollStunts();
    aom_achievementsPollLizards();
    aom_achievementsPollTailShot();
}

}  // namespace gamecore
