#pragma once
#if AOM_DEBUG_TOOLS
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "warp_boss_backend.h"
#include "ui/boss_panel.h"
#include "../gamecore/boss/boss_status_struct.h"

namespace aom::dbg {

// Scenes are started only through the game's own interrupts and boss-flow calls:
//   opening  ScrIntrDef_GAME_CANCEL  -> initScriptAndClearStateMode3 (RETAIL 0x40118D28): st_gameflow
//            state 3, the restart head, st_opflow (RETAIL 0x4011CE68), whose advertise loop plays OP1
//   intro    bossStatTimeAttackJumpSekiban(row) (RETAIL 0x401108F0) -> ScrIntrDef_JUMP_SEKIBAN; the
//            colossus script's SCRFuncBootBoss -> bossStatStartDemo (RETAIL 0x4010FD00) plays the boot demo
//   death    the intro jump, then SCRBossDebugDeath(boss obj) once the colossus runs -> st_boss_dead
//            (RETAIL 0x401951E0): death stage row+0x38, then ScrIntrDef_JUMP_HOKORA
//   shrine   bossStatSetDeadBoss(row) (RETAIL 0x40110588) + ScrIntrDef_JUMP_HOKORA, st_boss_dead's tail
//            (0x40195694 / 0x401956E0) -> st_jumphokoraflow (RETAIL 0x4011AA40): row+0x94 stage demo
//   ending   ScrIntrDef_GAME_ENDING -> setFlowPhase4: st_gameflow state 4, st_endingflow
enum class SceneKind { Opening, Intro, Death, Shrine, Ending };

inline const char* sceneKindName(SceneKind k) {
    switch (k) {
    case SceneKind::Opening:
        return "opening";
    case SceneKind::Intro:
        return "intro";
    case SceneKind::Death:
        return "death";
    case SceneKind::Shrine:
        return "shrine";
    case SceneKind::Ending:
        return "ending";
    }
    return "?";
}

constexpr std::uint32_t kSceneGameflowState = cell::gamecore::gameflowState;  // st_gameflow's state cell
constexpr std::uint32_t kSceneCurrentStage =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, curStage));

inline std::int32_t sceneGameflowState() {
    return *reinterpret_cast<const volatile std::int32_t*>(static_cast<std::uintptr_t>(kSceneGameflowState));
}
inline std::int32_t sceneCurrentStage() {
    return *reinterpret_cast<const volatile std::int32_t*>(static_cast<std::uintptr_t>(kSceneCurrentStage));
}

inline std::uint32_t sceneRowAddr(std::int32_t row) {
    const std::uint32_t rows = bossSheetRows();
    return (rows && row >= 0 && row < bossSheetCount())
               ? rows + static_cast<std::uint32_t>(row) * std::uint32_t{sizeof(::gamecore::BossStatus)}
               : 0u;
}
inline std::int32_t sceneShrineStage(std::int32_t row) {
    const std::uint32_t r = sceneRowAddr(row);
    ::gamecore::BossStatus* const rObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(r);
    return r ? static_cast<std::int32_t>(rObj->hokoraStage) : -1;
}
inline std::int32_t sceneDeathStage(std::int32_t row) {
    const std::uint32_t r = sceneRowAddr(row);
    return r ? static_cast<std::int32_t>(wbRd32(r + 0x38u)) : -1;
}
// The colossus whose BossStatus_<code> export points at this row, 1..16, else 0.
inline int sceneBossOfRow(std::int32_t row) {
    for (int n = 1; n <= 16; ++n)
        if (bossRowIndex(n) == row)
            return n;
    return 0;
}
// Word 0 of the stage's gcGetStageData record: its EUC-JP name.
inline const char* sceneStageName(std::int32_t stage) {
    if (stage <= 0)
        return nullptr;
    const std::uint32_t* sd = ::gamecore::gcGetStageData(stage);
    if (!::manager::dbg::ptrReadable(sd))
        return nullptr;
    const char* nm = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(sd[0]));
    return ::manager::dbg::ptrReadable(nm) ? nm : nullptr;
}

// Ready for a new scene: st_gameflow in its per-frame loop with a player, no stage request pending.
inline bool sceneReady() {
    return sceneGameflowState() == 0 && reloadIdle() && playerObj() != 0 && stageLoadRequest().phase == 0;
}
// The title's attract player passes sceneReady, but st_gameflow is inside st_opflow there and reads its state cell
// only in the gameplay loop: an interrupt raised then is never acted on.
inline bool sceneStartable() {
    return sceneReady() && (wbRd32(cell::gamecore::__gameMode) & 1u) == 0;
}

struct SceneRequest {
    int phase = 0;  // 0 idle, 1 waiting for sceneReady, 2 death: waiting for the colossus
    SceneKind kind = SceneKind::Opening;
    std::int32_t row = -1;
    long frames = 0, firedAt = -1, killWaitFrom = -1;
    std::int32_t lastState = -999, lastStage = -999, lastMode = -1;
};
inline SceneRequest& sceneRequest() {
    static SceneRequest r;
    return r;
}

inline bool sceneGuardActive();

inline bool sceneQueue(SceneKind kind, std::int32_t row) {
    SceneRequest& r = sceneRequest();
    if (r.phase != 0 || sceneGuardActive()) {
        SDL_Log("[scene-select] %s %d refused: %s %d is still pending", sceneKindName(kind), row, sceneKindName(r.kind),
                r.row);
        return false;
    }
    if ((kind == SceneKind::Intro || kind == SceneKind::Death || kind == SceneKind::Shrine) && !sceneRowAddr(row)) {
        SDL_Log("[scene-select] %s: no SH_BossStatusDEFAULT row %d (count %d)", sceneKindName(kind), row,
                bossSheetCount());
        return false;
    }
    r.kind = kind;
    r.row = row;
    r.phase = 1;
    r.killWaitFrom = -1;
    return true;
}

inline void sceneSignal(const char* def) {
    ::manager::scriptIntrSignal(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(def)));
}

// Progress guard for the death, shrine and ending routes. The snapshot is the six blocks the game's own
// checkpoint copies (gameFlagCheckPointSave, RETAIL 0x40114B78: game flags, game work incl. the float
// work max HP / grip and boss index, three stat blocks, and the block holding the hot-start word and the
// clear count) plus the cells these routes write outside them:
//   0x4022C978 dead boss (bossStatSetDeadBoss 0x40110588, processEntityGameFlags 0x40110250)
//   0x4023426C / 0x40234208 jump count / active row (bossStatTimeAttackJumpSekiban 0x401108F0)
//   0x4022C970 / 0x4022C974 bossStatGetActiveBoss's row cache (0x401106D0)
//   0x4022CCF4 playerEnableDeath (st_boss_dead 0x401956A0)
//   0x40320BC0 the card's game-clear flag (mcSetGameClearFlag, MANAGER)
// The save prompt (bootMemoryCardSaveScript, busy cell 0x4022D620) is declined through pad 0:
// "Would you like to save?" down + cross, then "Continue game without saving?" up + cross.
struct SceneBlock {
    std::uint32_t addr, size;
};
inline const SceneBlock* sceneGuardBlocks(int& n) {
    static constexpr SceneBlock k[] = {{cell::gamecore::gameFlags, 0x50u},    {cell::gamecore::gameWork, 0x68u},
                                       {cell::gamecore::fruitsFlags, 0x190u}, {cell::gamecore::tailsFlags, 0x320u},
                                       {cell::gamecore::gexsFlags, 0x320u},   {cell::gamecore::omakeStat, 0x70u}};
    n = static_cast<int>(sizeof k / sizeof k[0]);
    return k;
}
inline const std::uint32_t* sceneGuardCells(int& n) {
    static constexpr std::uint32_t k[] = {cell::gamecore::deadBoss,
                                          cell::gamecore::bossStatusRowIndex,
                                          cell::gamecore::activeBossStatusRow,
                                          cell::gamecore::activeBossCachedIdx,
                                          cell::gamecore::activeBossCachedRow,
                                          cell::gamecore::playerEnableDeath,
                                          cell::manager::mcGameClearFlag};
    n = static_cast<int>(sizeof k / sizeof k[0]);
    return k;
}
constexpr std::uint32_t kSceneGuardBytes = 0x50u + 0x68u + 0x190u + 0x320u + 0x320u + 0x70u;
constexpr std::uint32_t kSceneMcBusy = cell::gamecore::mcLoadScriptBusy;
constexpr std::uint32_t kSceneOptBackup = cell::gamecore::sceneOptBackup;  // written at every st_opflow entry

struct SceneGuard {
    bool active = false;
    SceneKind kind = SceneKind::Death;
    std::uint8_t blocks[kSceneGuardBytes];
    std::uint32_t cells[8];
    bool sawFlow = false;
    long quiet = 0;
    std::uint32_t optBackup = 0;
    int declined = 0;
    long busyAt = -1;
    bool busyPrev = false;
};
inline SceneGuard& sceneGuard() {
    static SceneGuard g;
    return g;
}
inline bool sceneGuardActive() {
    return sceneGuard().active;
}

inline void sceneGuardRead(std::uint8_t* blocks, std::uint32_t* cells) {
    int nb = 0, nc = 0;
    const SceneBlock* b = sceneGuardBlocks(nb);
    for (int i = 0; i < nb; ++i) {
        std::memcpy(blocks, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(b[i].addr)), b[i].size);
        blocks += b[i].size;
    }
    const std::uint32_t* c = sceneGuardCells(nc);
    for (int i = 0; i < nc; ++i)
        cells[i] = wbRd32(c[i]);
}

// Logs every flag, game-work word, stat byte run and cell that differs between the snapshot and now.
inline int sceneGuardDiff(const char* tag) {
    const SceneGuard& g = sceneGuard();
    std::uint8_t now[kSceneGuardBytes];
    std::uint32_t cells[8];
    sceneGuardRead(now, cells);
    int nb = 0, nc = 0, diffs = 0;
    const SceneBlock* b = sceneGuardBlocks(nb);
    std::uint32_t off = 0;
    for (int i = 0; i < nb; ++i) {
        for (std::uint32_t k = 0; k < b[i].size; ++k) {
            const std::uint8_t was = g.blocks[off + k], is = now[off + k];
            if (was == is)
                continue;
            if (i == 0) {
                for (int bit = 0; bit < 8; ++bit)
                    if (((was ^ is) >> bit) & 1u) {
                        SDL_Log("[scene-guard] %s flag %u: %u -> %u", tag, k * 8u + static_cast<unsigned>(bit),
                                (was >> bit) & 1u, (is >> bit) & 1u);
                        ++diffs;
                    }
            } else if (i == 1 || i == 5) {
                const std::uint32_t w = k & ~3u;
                std::uint32_t a, c;
                std::memcpy(&a, g.blocks + off + w, 4);
                std::memcpy(&c, now + off + w, 4);
                float fa, fc;
                std::memcpy(&fa, &a, 4);
                std::memcpy(&fc, &c, 4);
                SDL_Log("[scene-guard] %s 0x%08x (%s word %u): 0x%08x -> 0x%08x (int %d -> %d, float %.2f -> %.2f)",
                        tag, b[i].addr + w, i == 1 ? "game work" : "clear block", w / 4u, a, c, static_cast<int>(a),
                        static_cast<int>(c), fa, fc);
                ++diffs;
                k = w + 3u;
            } else {
                SDL_Log("[scene-guard] %s 0x%08x: 0x%02x -> 0x%02x", tag, b[i].addr + k, was, is);
                ++diffs;
            }
        }
        off += b[i].size;
    }
    const std::uint32_t* c = sceneGuardCells(nc);
    for (int i = 0; i < nc; ++i)
        if (g.cells[i] != cells[i]) {
            SDL_Log("[scene-guard] %s cell 0x%08x: 0x%08x -> 0x%08x", tag, c[i], g.cells[i], cells[i]);
            ++diffs;
        }
    SDL_Log("[scene-guard] %s: %d difference(s) from the snapshot", tag, diffs);
    return diffs;
}

inline void sceneGuardBegin(SceneKind kind) {
    SceneGuard& g = sceneGuard();
    sceneGuardRead(g.blocks, g.cells);
    g.active = true;
    g.kind = kind;
    g.sawFlow = false;
    g.quiet = 0;
    g.optBackup = wbRd32(kSceneOptBackup);
    g.declined = 0;
    g.busyAt = -1;
    g.busyPrev = false;
    std::uint32_t w[26];
    std::memcpy(w, g.blocks + 0x50u, sizeof w);
    float hp, grip;
    std::memcpy(&hp, &w[11], 4);
    std::memcpy(&grip, &w[12], 4);
    SDL_Log("[scene-guard] snapshot (%s): work 8 = %d, max HP %.2f, max grip %.2f, clear count %d, dead boss 0x%08x, "
            "card clear flag %u",
            sceneKindName(kind), static_cast<int>(w[8]), hp, grip,
            static_cast<int>(wbRd32(cell::gamecore::gameClearCnt)), g.cells[0], g.cells[6]);
}

inline void sceneGuardRestore() {
    SceneGuard& g = sceneGuard();
    sceneGuardDiff("after");
    int nb = 0, nc = 0;
    const SceneBlock* b = sceneGuardBlocks(nb);
    std::uint32_t off = 0;
    for (int i = 0; i < nb; ++i) {
        std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(b[i].addr)), g.blocks + off, b[i].size);
        off += b[i].size;
    }
    const std::uint32_t* c = sceneGuardCells(nc);
    for (int i = 0; i < nc; ++i)
        *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(c[i])) = g.cells[i];
    sceneGuardDiff("restored");
    g.active = false;
}

inline void scenePress(std::uint16_t bit, const char* name, long frame) {
    padInjectBits() = bit;
    padInjectTicks() = 2;
    SDL_Log("[scene-guard] save prompt: %s (frame %ld)", name, frame);
}

// Once per frame while a guarded route runs.
inline void sceneGuardTick(long frame) {
    SceneGuard& g = sceneGuard();
    if (!g.active)
        return;
    const bool busy = wbRd32(kSceneMcBusy) != 0;
    if (busy && !g.busyPrev) {
        g.busyAt = frame;
        SDL_Log("[scene-guard] save prompt opened (bootMemoryCardSaveScript) frame %ld", frame);
    }
    if (!busy && g.busyPrev) {
        ++g.declined;
        SDL_Log("[scene-guard] save prompt closed frame %ld", frame);
    }
    g.busyPrev = busy;
    if (busy && g.busyAt >= 0) {
        namespace PB = ::kernel::PadButton;
        const long d = frame - g.busyAt;
        if (d == 150)
            scenePress(PB::DOWN, "down (No)", frame);
        else if (d == 210)
            scenePress(PB::CROSS, "cross", frame);
        else if (d == 330)
            scenePress(PB::UP, "up (Yes, continue without saving)", frame);
        else if (d == 390)
            scenePress(PB::CROSS, "cross", frame);
        else if (d == 900)
            SDL_Log("[scene-guard] save prompt still open after the decline sequence -- left to the player");
    }
    const std::int32_t st = sceneGameflowState();
    if (g.kind == SceneKind::Ending) {
        if (st == 4)
            g.sawFlow = true;
        if (g.sawFlow && wbRd32(kSceneOptBackup) != g.optBackup) {
            SDL_Log("[scene-guard] ending: back at the title (st_opflow entered)");
            sceneGuardRestore();
        }
        return;
    }
    if (st == 5)
        g.sawFlow = true;
    const bool demo = (wbRd32(cell::gamecore::__gameMode) & 1u) != 0;
    g.quiet = (g.sawFlow && st == 0 && !demo && !busy && reloadIdle()) ? g.quiet + 1 : 0;
    if (g.quiet == 60) {
        SDL_Log("[scene-guard] %s: back in gameplay", sceneKindName(g.kind));
        sceneGuardRestore();
    }
}

inline void sceneFire(SceneRequest& r) {
    const std::int32_t row = r.row;
    if (r.kind == SceneKind::Death || r.kind == SceneKind::Shrine || r.kind == SceneKind::Ending)
        sceneGuardBegin(r.kind);
    switch (r.kind) {
    case SceneKind::Opening:
        SDL_Log("[scene-select] opening: ScrIntrDef_GAME_CANCEL (stage %d)", sceneCurrentStage());
        sceneSignal("ScrIntrDef_GAME_CANCEL");
        r.phase = 0;
        break;
    case SceneKind::Ending:
        SDL_Log("[scene-select] ending: ScrIntrDef_GAME_ENDING (stage %d)", sceneCurrentStage());
        ::gamecore::achievements::taint("scene select: ending");
        sceneSignal("ScrIntrDef_GAME_ENDING");
        r.phase = 0;
        break;
    case SceneKind::Shrine: {
        const std::uint32_t addr = sceneRowAddr(row);
        SDL_Log("[scene-select] shrine: row %d (0x%08x) shrine stage %d, bossStatSetDeadBoss + ScrIntrDef_JUMP_HOKORA",
                row, addr, sceneShrineStage(row));
        ::gamecore::bossStatSetDeadBoss(static_cast<long>(addr));
        sceneSignal("ScrIntrDef_JUMP_HOKORA");
        r.phase = 0;
        break;
    }
    case SceneKind::Intro:
    case SceneKind::Death:
        SDL_Log("[scene-select] %s: row %d, bossStatTimeAttackJumpSekiban (death stage %d)", sceneKindName(r.kind), row,
                sceneDeathStage(row));
        ::gamecore::bossStatTimeAttackJumpSekiban(static_cast<std::uint32_t>(row));
        r.phase = r.kind == SceneKind::Death ? 2 : 0;
        break;
    }
    r.firedAt = r.frames;
}

// Death: SCRBossDebugDeath once the jumped-to colossus is this row's and alive, and the boot demo is
// over (__gameMode bit 0 clear, the bit st_boss_dead waits on at 0x40195460).
inline void sceneDeathTick(SceneRequest& r) {
    namespace B = ::manager::boss_panel_detail;
    const B::State s = B::read();
    const bool demo = (wbRd32(cell::gamecore::__gameMode) & 1u) != 0;
    if (s.rowIndex != r.row || !B::canKill(s) || demo || sceneGameflowState() != 0 || !reloadIdle()) {
        r.killWaitFrom = -1;
        if (r.frames - r.firedAt > 30000) {
            SDL_Log("[scene-select] death: row %d: no killable colossus after 30000 frames (obj 0x%08x work 0x%08x "
                    "row %d) -- given up",
                    r.row, s.obj, s.work, s.rowIndex);
            if (sceneGuard().active)
                sceneGuardRestore();
            r.phase = 0;
        }
        return;
    }
    if (r.killWaitFrom < 0)
        r.killWaitFrom = r.frames;
    if (r.frames - r.killWaitFrom < 120)
        return;
    SDL_Log("[scene-select] death: row %d SCRBossDebugDeath(0x%08x) life %.2f", r.row, s.obj, s.life);
    B::kill(s);
    r.phase = 0;
}

// "opening" | "ending" | "intro:<row>" | "death:<row>" | "shrine:<row>"; <row> is the
// SH_BossStatusDEFAULT row or a colossus name / number as --boss takes it.
inline bool sceneParse(const char* s, SceneKind& kind, std::int32_t& row) {
    row = -1;
    if (!s)
        return false;
    if (SDL_strcasecmp(s, "opening") == 0) {
        kind = SceneKind::Opening;
        return true;
    }
    if (SDL_strcasecmp(s, "ending") == 0) {
        kind = SceneKind::Ending;
        return true;
    }
    const char* c = std::strchr(s, ':');
    if (!c)
        return false;
    const std::size_t n = static_cast<std::size_t>(c - s);
    if (n == 5 && SDL_strncasecmp(s, "intro", 5) == 0)
        kind = SceneKind::Intro;
    else if (n == 5 && SDL_strncasecmp(s, "death", 5) == 0)
        kind = SceneKind::Death;
    else if (n == 6 && SDL_strncasecmp(s, "shrine", 6) == 0)
        kind = SceneKind::Shrine;
    else
        return false;
    char* end = nullptr;
    const long v = std::strtol(c + 1, &end, 10);
    if (end && end != c + 1 && *end == '\0') {
        row = static_cast<std::int32_t>(v);
        return true;
    }
    const int boss = parseBoss(c + 1);
    row = boss ? bossRowIndex(boss) : -1;
    return row >= 0;
}

// Once per frame: the AOM_SCENE_SELECT hook (fires the first ready frame at or after AOM_SCENE_SELECT_AFTER, default
// 3300; with AOM_SCENE_SELECT_FORCE=1 at that frame, whatever is on screen), the pending request, and a log of the flow
// it starts.
inline void sceneSelectTick() {
    SceneRequest& r = sceneRequest();
    ++r.frames;
    static int armed = -1;
    static long after = 3300;
    static SceneKind envKind = SceneKind::Opening;
    static std::int32_t envRow = -1;
    static const bool force = std::getenv("AOM_SCENE_SELECT_FORCE") != nullptr;
    if (armed < 0) {
        armed = 0;
        const char* e = std::getenv("AOM_SCENE_SELECT");
        if (const char* a = std::getenv("AOM_SCENE_SELECT_AFTER"))
            after = std::atol(a);
        if (e) {
            if (sceneParse(e, envKind, envRow))
                armed = 1;
            else
                SDL_Log("[scene-select] unknown scene '%s' (opening | ending | intro:<row> | death:<row> | "
                        "shrine:<row>)",
                        e);
        }
    }
    if (armed == 1 && r.frames >= after && r.phase == 0 && sceneReady() && !sceneStartable()) {
        static bool logged = false;
        if (!logged)
            SDL_Log("[scene-select] AOM_SCENE_SELECT waiting at frame %ld: __gameMode bit 0 set (title or demo)",
                    r.frames);
        logged = true;
    }
    if (armed == 1 && r.frames >= after && r.phase == 0 && (force || sceneStartable()) && bossSheetCount() > 0) {
        armed = 0;
        SDL_Log("[scene-select] AOM_SCENE_SELECT %s %d at frame %ld", sceneKindName(envKind), envRow, r.frames);
        sceneQueue(envKind, envRow);
    }
    if (r.phase == 1 && (force || sceneStartable()))
        sceneFire(r);
    else if (r.phase == 2)
        sceneDeathTick(r);
    sceneGuardTick(r.frames);
    if (r.firedAt >= 0) {
        const std::int32_t st = sceneGameflowState(), stage = sceneCurrentStage();
        const std::int32_t mode = static_cast<std::int32_t>(wbRd32(cell::gamecore::__gameMode) & 1u);
        if (st != r.lastState || stage != r.lastStage || mode != r.lastMode) {
            SDL_Log("[scene-select] +%ld gameflow state %d stage %d gameMode bit0 %d", r.frames - r.firedAt, st, stage,
                    mode);
            r.lastState = st;
            r.lastStage = stage;
            r.lastMode = mode;
        }
    }
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
