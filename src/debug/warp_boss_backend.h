#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../kernel/isys/xff_import_backend.h"
#include "../kernel/platform/settings_backend.h"
#include "../kernel/platform/coop_context_backend.h"
#include "../link/name_registry_backend.h"
#include "harness/pad_script.h"
#include "../gamecore/boss/boss_status_struct.h"

namespace gamecore {
inline void reloadStage(int64_t condition, uint32_t stageParam);
inline void reloadStageWithPlayerPos(int64_t condition, uint32_t stageParam, const float* posVec, const float* quatVec);
inline void bossStatTimeAttackJumpSekiban(std::uint32_t param);
int bossStatGetActiveBoss();
inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline void SetDefaultStageLoad(int32_t stageId);
inline uint32_t stagemanager_getSegmentVariation();  // stage/seamless_stage_accessors.h
inline void fadeOut(float duration, int wait, int releaseGame);
inline void fadeIn(float speed, int wait, int releaseGame);
inline bool fadeChkStat(uint32_t bits);
void setNowLoadingMessageDisplayFlag(int flag);
extern std::uint32_t* g_bossStatusBase;
extern int DldSysUndefSymbol;
extern std::uint8_t* const gcGlobalVar;  // link_globals.cpp
extern std::int32_t& stageChipTable;     // link_globals.cpp: the seamless grid, 0 when none
}
namespace kernel {
inline void GetQuaternionByDegEulerYXZ(float* q, float xDeg, float yDeg, float zDeg);
}
namespace gamecore {
inline void* get_main_cameraman();              // camera/cameraman_manager.h
void PauseSeamlessStageManager(int32_t pause);  // ui/time_attack.h (RETAIL 0x40124640)
void SetCharacterObjDemoMotionMode(uint32_t scaleBits, uint64_t obj, uint32_t demoMotionEntry,
                                   uint32_t quatPtr);  // link/bridges/gamecore_forwarders.h
void PauseGame(int bits);                              // boot/game_pause.h
void ReleaseGame(int bits);                            // boot/game_pause.h
inline void SetupStageManager(int32_t stageId);        // stage/stage_manager_slot_table.h
inline void SetupStageManagerWithVariationId(int32_t stageId, int32_t variationId);
inline void forceLoadSeamlessStage();             // stage/stage_chip_area_query.h
inline int32_t SeamlessStageLoadComplete();       // stage/seamless_stage_load.h
inline int getPlayerColCont2(std::uint32_t obj);  // player/get_player_col_cont2.h
inline void ColCont2_Release(char* p);            // collision/col_cont_ops.h
struct BossStatus;
inline void bossStatSekibanJumpSetHorsePos(::gamecore::BossStatus* boss);  // gameflow/boss_flow.h
inline void scrRun();                                                      // script/scr_condition.h
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* t2);  // boot/gamecore_boot.h
}
void* get_game_camera(void* cameraman);        // camera/game_camera_look_at.h
inline void reset_game_camera(char* gameCam);  // camera/game_camera.h
namespace manager {
inline void* get_main_type_camera_lws_animation();      // camera/camera_lws_animation.h
inline int* getZFogDivide();                            // render/zfog.h (RETAIL 0x402316D0)
inline void scriptIntrSignal(std::uint32_t signalRec);  // nico/script_intr_signal.h
inline void sheetMgrAllReqWait(int32_t status);         // asset/sheet_mgr_requests.h
inline int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                           int32_t (*filterCb)(void*, void*),
                                           int32_t (*preCb)(void*, void*, void*, void*, float),
                                           int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                           void* userArg);  // collision/clip_collision_direct_callback.h
}
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h
extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);
inline void get_camera_parameter_cameraman(float* posOut, float* lookAtOut, float* upOut, float* viewAngleOut,
                                           void* cameraman);  // camera/cameraman.h

namespace gamecore {
inline void aom_coopSpawnSecondPair();  // link/bridges/coop_second_pair.h
}

namespace aom::dbg {

struct BossName {
    const char* code;
    const char* shortName;
    const char* fanName;
};
inline const BossName* bossNames() {
    static const BossName k[16] = {
        {"MINOTOUR", "valus", "I Valus"},       {"MAMMOTH", "quadratus", "II Quadratus"},
        {"KNIGHT", "gaius", "III Gaius"},       {"KIRIN", "phaedra", "IV Phaedra"},
        {"BIRD", "avion", "V Avion"},           {"MINOTOUR_B", "barba", "VI Barba"},
        {"EEL", "hydrus", "VII Hydrus"},        {"YAMORI_B", "kuromori", "VIII Kuromori"},
        {"TORTOISE", "basaran", "IX Basaran"},  {"NARGA", "dirge", "X Dirge"},
        {"LEO", "celosia", "XI Celosia"},       {"POSEIDON", "pelagia", "XII Pelagia"},
        {"SNAKE_C", "phalanx", "XIII Phalanx"}, {"CERBERUS", "cenobia", "XIV Cenobia"},
        {"MINOTOUR_C", "argus", "XV Argus"},    {"EVIS", "malus", "XVI Malus"},
    };
    return k;
}

inline uint32_t wbRd32(uint32_t a) {
    return ::kernel::xff_import::rd32(a);
}

// SH_BossStatusDEFAULT behind the DldSysUndefSymbol guard, as bossStatSrhSheetAliveBoss reads it.
inline uint32_t bossSheetBase() {
    const uint32_t imp = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::g_bossStatusBase));
    const uint32_t marker = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    return (imp == marker) ? 0u : imp;
}
inline int32_t bossSheetCount() {
    const uint32_t b = bossSheetBase();
    return b ? static_cast<int32_t>(wbRd32(b + 0x0cu)) : 0;
}
inline uint32_t bossSheetRows() {
    const uint32_t b = bossSheetBase();
    return b ? wbRd32(b + 0x10u) : 0u;
}

// The row of BossStatus_<code>, or 0: one deref of the export, as st_jumphokoraflow's
// `lw v0,0(s1)` at 0x40117918 reads BossStatus_POSEIDON.
inline uint32_t bossExportOf(const char* code) {
    char nm[64];
    std::snprintf(nm, sizeof nm, "BossStatus_%s", code);
    uint32_t a = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(nm), a))
        return 0;
    return a;
}
inline uint32_t bossRecordOf(const char* code) {
    const uint32_t e = bossExportOf(code);
    return e ? wbRd32(e) : 0u;
}
// Sheet row index of a boss (the Time Attack index), or -1.
inline int32_t bossRowIndex(int n /*1..16*/) {
    if (n < 1 || n > 16)
        return -1;
    const uint32_t rec = bossRecordOf(bossNames()[n - 1].code);
    const uint32_t rows = bossSheetRows();
    const int32_t cnt = bossSheetCount();
    if (!rec || !rows || rec < rows || (rec - rows) % std::uint32_t{sizeof(::gamecore::BossStatus)})
        return -1;
    const int32_t i = static_cast<int32_t>((rec - rows) / std::uint32_t{sizeof(::gamecore::BossStatus)});
    return (i < cnt) ? i : -1;
}
// "1".."16" or a short/code name -> 1..16, else 0.
inline int parseBoss(const char* s) {
    if (!s || !*s)
        return 0;
    char* end = nullptr;
    const long v = std::strtol(s, &end, 10);
    if (end && *end == '\0')
        return (v >= 1 && v <= 16) ? static_cast<int>(v) : 0;
    for (int i = 0; i < 16; ++i)
        if (SDL_strcasecmp(s, bossNames()[i].shortName) == 0 || SDL_strcasecmp(s, bossNames()[i].code) == 0)
            return i + 1;
    return 0;
}

struct WarpTarget {
    int32_t area = -1;
    int32_t variation = -1;  // the seamless stage variation the point stands in, -1 for none
    float off[4] = {0, 0, 0, 1};
    float quat[4] = {0, 0, 0, 1};
};
inline const char* const* warpNames(int& n) {
    static const char* k[17] = {"shrine"};
    for (int i = 0; i < 16; ++i)
        k[i + 1] = bossNames()[i].shortName;
    n = 17;
    return k;
}
inline bool resolveWarp(const char* s, WarpTarget& t) {
    if (!s)
        return false;
    if (SDL_strcasecmp(s, "shrine") == 0) {
        t.area = 45;  // world (-300.0, 11.3, -278.0)
        t.off[0] = 0.0f;
        t.off[1] = 11.3f;
        t.off[2] = 22.0f;
        return true;
    }
    for (int n = 1; n <= 16; ++n) {
        if (SDL_strcasecmp(s, bossNames()[n - 1].shortName) != 0)
            continue;
        const uint32_t r = bossRecordOf(bossNames()[n - 1].code);
        ::gamecore::BossStatus* const rObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(r);
        if (!r || bossRowIndex(n) < 0)
            return false;
        const ::gamecore::BossStatus* const row = rObj;
        // Retail row: area +0x51, restart point (x, y, z, yaw) at +0x54 (retail 0x4010FAE8 builds the
        // euler (0, yaw, 0) where preview checkpointSaveWithSeamlessArea read a full euler at +0x54).
        t.area = row->area;
        // seamlessStageRetryRestart loads the point with SetupStageManagerWithVariationId(1, row +0x52); in
        // another variation the ground there can be missing (VIII's floor in 2), so requestWarpBoss reloads it.
        t.variation = row->secondArea;
        t.off[0] = -row->restartPoint[0];
        t.off[1] = row->restartPoint[1];
        t.off[2] = -row->restartPoint[2];
        ::kernel::GetQuaternionByDegEulerYXZ(t.quat, 0.0f, -row->restartPoint[3], 0.0f);
        return true;
    }
    return false;
}

// Seamless area holding a world (x, z): the inverse of YattsukeGetSeamlessAreaCenter's 600-unit
// grid (x = 2700 - (a%10)*600, z = (a/10)*600 - 2700).
inline int32_t areaOfWorld(float x, float z) {
    int cx = static_cast<int>(std::floor((2700.0f - x) / 600.0f + 0.5f));
    int cz = static_cast<int>(std::floor((z + 2700.0f) / 600.0f + 0.5f));
    cx = cx < 0 ? 0 : (cx > 9 ? 9 : cx);
    cz = cz < 0 ? 0 : (cz > 9 ? 9 : cz);
    return cz * 10 + cx;
}

// Request cells shared with startStageTick: idle when st_reloadtask's request reads -1 and a
// stage has landed.
inline bool reloadIdle() {
    return reinterpret_cast<const volatile int32_t&>(stageReloadRequest()) == -1 &&
           *reinterpret_cast<const volatile int32_t*>(&gcGlobal()->curStage) >= 0;
}
inline uint32_t playerObj() {
    return static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
}
inline bool playerPos(float out[3]) {
    const uint32_t obj = playerObj();
    const int32_t lc = obj ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                 ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                           : 0;
    const uint32_t pp = lc ? wbRd32(static_cast<uint32_t>(lc) + 0x134u) : 0u;
    if (!pp)
        return false;
    const float* p = reinterpret_cast<const float*>(static_cast<uintptr_t>(pp));
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    return true;
}

// "pos x y z area N | cam eye x y z dir x y z": the player, and the main cameraman's camera through
// get_camera_parameter_cameraman (camera object +0x1E0 eye, +0x1F0 direction).
inline bool formatPosLine(char* out, size_t n) {
    float p[3];
    if (!playerPos(p))
        return false;
    int w = std::snprintf(out, n, "pos %.2f %.2f %.2f area %d", p[0], p[1], p[2], areaOfWorld(p[0], p[2]));
    void* const cm = ::gamecore::get_main_cameraman();
    if (cm && *static_cast<const uint32_t*>(cm) && w > 0 && static_cast<size_t>(w) < n) {
        alignas(16) float eye[4], dir[4], up[4];
        float fov = 0;
        ::get_camera_parameter_cameraman(eye, dir, up, &fov, cm);
        std::snprintf(out + w, n - static_cast<size_t>(w), " | cam eye %.2f %.2f %.2f dir %.4f %.4f %.4f", eye[0],
                      eye[1], eye[2], dir[0], dir[1], dir[2]);
    }
    return true;
}
// The position of a formatPosLine line, or of "x y z" / "x,y,z".
inline bool parsePosLine(const char* s, float xyz[3]) {
    if (!s)
        return false;
    while (*s == ' ' || *s == '\t')
        ++s;
    if (SDL_strncasecmp(s, "pos", 3) == 0)
        s += 3;
    float v[3];
    if (std::sscanf(s, " %f%*[ ,]%f%*[ ,]%f", &v[0], &v[1], &v[2]) != 3)
        return false;
    std::memcpy(xyz, v, sizeof v);
    return true;
}

// Stage select / Data reload / Warp requests, posted with the game's own loading screen.
// st_reloadtask performs a request without any fade-out or "Now Loading" (preview 0x40119440 and
// e3demo 0x4011FD90 alike); the game's own stage reload, st_gameflow's state-3 arm, wraps it in
// fadeOut(1.0, ..) + setNowLoadingMessageDisplayFlag(1) (0x401155B0/B8) and clears the message at
// its loop head (0x40114D08). The host cannot block, so the fade-out wait is polled from here
// (fadeChkStat(2), the bit fadeTickProc sets when a fade-out ends) and the request is posted only
// when st_reloadtask is idle, so a second pick never rewrites the request cells mid-load.
struct StageLoadRequest {
    int phase = 0;  // 0 idle, 1 waiting for st_reloadtask, 2 fading out, 3 loading
    bool withPos = false, setDefault = false;
    int32_t stage = 0, area = -1;
    float pos[4] = {0, 0, 0, 1}, quat[4] = {0, 0, 0, 1};
};
inline StageLoadRequest& stageLoadRequest() {
    static StageLoadRequest r;
    return r;
}
// HOST CHOICE: DBGCORE's st_loadstage loads any stage with reloadStage alone. The game's own demo
// flows (st_opflow, st_endingflow, st_menupause, mapScript) hold the seamless stream with
// PauseSeamlessStageManager(1) while a demo stage is resident and release it on the way back;
// without that the stream keeps loading chips from the stage-1 tables the teardown unloaded. A demo
// stage's effect can also leave the Z-fog divide at 0 (fs effect +0x5C), which the next
// setFogParamDefault turns back on, and zFog divides by it (div/break at 0x4023156C). The stage
// select does as those flows do, and puts back the divide the field had before the next load.
struct DemoStageWrap {
    bool paused = false;
    int32_t fogDivide = 0;
};
inline DemoStageWrap& demoStageWrap() {
    static DemoStageWrap w;
    return w;
}
inline void demoStageWrapBeforeLoad(int32_t stage) {
    DemoStageWrap& w = demoStageWrap();
    const bool seamless = ::gamecore::stageChipTable != 0;
    if (w.paused) {
        // A demo ends by handing its characters back with SetCharacterObjDemoMotionMode(.., 0, 0)
        // (demo_battle, demo_end); the stage select cuts the demo short, so it hands them back here,
        // before the teardown frees the demo's motion data they still point at.
        for (const uint32_t group : {0x2B0u, 0x2B4u}) {  // gcGlobalVar player / horse groups
            const uint64_t obj = ::gamecore::SCRGetFirstObj(
                static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::gcGlobalVar + group)));
            if (obj != 0)
                ::gamecore::SetCharacterObjDemoMotionMode(0u, obj, 0u, 0u);
        }
        int32_t* const divide = ::manager::getZFogDivide();
        if (*divide == 0) {
            *divide = w.fogDivide;
            SDL_Log("[stage-load] Z-fog divide 0 -> %d (the field's)", w.fogDivide);
        }
    } else if (stage != 1 && seamless) {
        w.fogDivide = *::manager::getZFogDivide();
        ::gamecore::PauseSeamlessStageManager(1);
        w.paused = true;
        SDL_Log("[stage-load] demo stage %d: PauseSeamlessStageManager(1)", stage);
    }
}
inline void demoStageWrapAfterLoad(int32_t stage) {
    DemoStageWrap& w = demoStageWrap();
    if (w.paused && stage == 1) {
        ::gamecore::PauseSeamlessStageManager(0);
        w.paused = false;
        SDL_Log("[stage-load] back on stage 1: PauseSeamlessStageManager(0)");
    }
}
struct VariationWarp {
    bool running = false;
    uint32_t row = 0;
    int32_t variation = -1;
    alignas(16) float pos[4] = {0, 0, 0, 1};
    alignas(16) float quat[4] = {0, 0, 0, 1};
};
inline VariationWarp& variationWarp() {
    static VariationWarp w;
    return w;
}
inline bool stageLoadQueue(const StageLoadRequest& in) {
    StageLoadRequest& r = stageLoadRequest();
    if (variationWarp().running) {
        SDL_Log("[stage-load] stage %d area %d refused: a variation warp is loading", in.stage, in.area);
        return false;
    }
    if (r.phase == 3) {
        SDL_Log("[stage-load] stage %d area %d refused: the previous request is still loading", in.stage, in.area);
        return false;
    }
    const int phase = r.phase ? r.phase : 1;
    r = in;
    r.phase = phase;
    return true;
}
// STAGESELECT / RELOADUPDATE: reloadStage(stage, area), preceded by SetDefaultStageLoad(area) for a
// seamless pick, as DBGCORE 0x3ec8 does (0x3e58, Data reload, does not).
inline bool requestStageLoad(int32_t stage, int32_t area, bool setDefault) {
    StageLoadRequest q;
    q.stage = stage;
    q.area = area;
    q.setDefault = setDefault;
    return stageLoadQueue(q);
}
// PC option stage_select_ground: a seamless area pick lands Wander on the ground instead of at the
// area origin's height 0. Off: reloadStage's ZeroPoint, as DBGCORE.
inline bool stageSelectGround() {
    static bool on = false;
    static std::uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        const char* e = ::kernel::platform::setting("AOM_STAGE_SELECT_GROUND");
        on = e != nullptr && *e != '\0' && std::strcmp(e, "0") != 0;
    }
    return on;
}
inline int& groundDropFrames() {
    static int n = 0;
    return n;
}
// The ground query of SCRFuncSetAttainPlayerGroundPos (RETAIL 0x40216A10): ClipCollisionDirectCallBack
// over gcGlobalVar+0x230 with playerPlaneJudgeFunc, the hit at the result's +0x40, raised 1.5. The
// segment runs down through Wander's x, z from above any terrain, so the first standable surface from
// the top is taken (a roof over a floor wins). Retried each frame while the area's collision streams in.
inline void groundDropTick() {
    int& n = groundDropFrames();
    if (n <= 0)
        return;
    --n;
    const uint32_t obj = playerObj();
    const uint32_t lc = obj ? static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
                                  ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj))))
                            : 0u;
    const uint32_t pp = lc ? wbRd32(lc + 0x134u) : 0u;
    const uint32_t qp = lc ? wbRd32(lc + 0x13Cu) : 0u;
    if (!pp || !qp)
        return;
    alignas(16) float pos[4], quat[4];
    std::memcpy(pos, ::kernel::ps2mem::ps2ptr<const float>(pp), 16);
    std::memcpy(quat, ::kernel::ps2mem::ps2ptr<const float>(qp), 16);
    alignas(16) float from[4] = {pos[0], 4000.0f, pos[2], 1.0f};
    alignas(16) float to[4] = {pos[0], -4000.0f, pos[2], 1.0f};
    alignas(16) int32_t clip[0x50 / 4] = {};
    const int64_t hit = ::manager::ClipCollisionDirectCallBack(
        clip, from, to, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), nullptr,
        nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFunc)),
        nullptr);
    if (hit == 0)
        return;
    float* const g = reinterpret_cast<float*>(clip + 0x40 / 4);
    pos[1] = g[1] + 1.5f;
    DebugSetObjectGeometry(obj, quat, pos);
    SDL_Log("[stage-load] ground at y %.2f under (%.2f, %.2f): Wander placed at y %.2f", g[1], pos[0], pos[2], pos[1]);
    n = 0;
}
// Co-op: player 2 and horse 2 follow the warp. A warp target can be a ledge: player 2 lands on player 1's
// spot, and the co-op push-apart separates them.
inline void coopFollowWarp() {
    ::gamecore::aom_coopSpawnSecondPair();
    if (const uint32_t p2 = ::kernel::platform::coop::playerObject(1); p2 != 0) {
        float p[3];
        if (playerPos(p)) {
            alignas(16) float pos[4] = {p[0] + 0.6f, p[1] + 0.3f, p[2], 1.0f};
            alignas(16) float quat[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            DebugSetObjectGeometry(p2, quat, pos);
            SDL_Log("[warp] co-op player 2 placed at (%.2f, %.2f, %.2f)", pos[0], pos[1], pos[2]);
        }
    }
}
inline void stageLoadTick() {
    groundDropTick();
    StageLoadRequest& r = stageLoadRequest();
    const int32_t req = reinterpret_cast<const volatile int32_t&>(stageReloadRequest());
    if (r.phase == 1 && reloadIdle()) {
        ::gamecore::fadeOut(1.0f, 0, 0);
        ::gamecore::setNowLoadingMessageDisplayFlag(1);
        r.phase = 2;
    } else if (r.phase == 2 && ::gamecore::fadeChkStat(2)) {
        demoStageWrapBeforeLoad(r.stage);
        if (r.withPos) {
            ::gamecore::reloadStageWithPlayerPos(1, static_cast<uint32_t>(r.area), r.pos, r.quat);
            SDL_Log("[warp] area %d offset (%.2f, %.2f, %.2f)", r.area, r.pos[0], r.pos[1], r.pos[2]);
        } else {
            if (r.setDefault)
                ::gamecore::SetDefaultStageLoad(r.area);
            // HOST CHOICE: preview demo_battle (0x401586C4) takes its demo index from
            // jumphokoraGetDemoInfo's pair 0x402143C0/C4, which only gameFlowLoadStageBgmAndFade
            // writes (0x401175DC/E4: the stage it loads, then its 5th argument) before loading a
            // demo stage. e3demo's demo_battle read it from the object instead (0x40157F14), so
            // DBGCORE's stage select never wrote it. The pair the game's own loader would post
            // for this stage is written here, so a boss demo stage reads its own record.
            uint32_t* const demoInfo = &jumpHokoraDemoInfo();
            demoInfo[0] = static_cast<uint32_t>(r.stage);
            demoInfo[1] = 0;
            ::gamecore::reloadStage(r.stage, static_cast<uint32_t>(r.area));
            SDL_Log("[stage-load] reloadStage(%d, %d)", r.stage, r.area);
        }
        r.phase = 3;
    } else if (r.phase == 3 && (req == -1 || ::gamecore::fadeChkStat(4))) {
        // fadeChkStat(4): st_reloadtask's own fadeIn (0x4011978C) has started. Its seamless re-seat
        // and its stage-1 rebuild fade nothing in, so the host fades back in there.
        const bool fadedIn = ::gamecore::fadeChkStat(4);
        ::gamecore::setNowLoadingMessageDisplayFlag(0);
        if (!fadedIn)
            ::gamecore::fadeIn(1.0f, 0, 0);
        const int32_t landed = *reinterpret_cast<const volatile int32_t*>(&gcGlobal()->curStage);
        SDL_Log("[stage-load] done (stage %d, fade-in by %s)", landed, fadedIn ? "st_reloadtask" : "host");
        demoStageWrapAfterLoad(landed);
        coopFollowWarp();
        if (r.setDefault && landed == 1 && stageSelectGround())
            groundDropFrames() = 600;
        r.phase = 0;
    }
}

// A warp reloads stage segments, which the game itself does only in gameplay. Under a demo or a camera
// cut, the cut chained from a record of an unloaded segment then boots the freed record
// (initCameraFromHandle -> boot_camera_lws_animation).
inline bool warpInGameplay() {
    return wbRd32(cell::gamecore::gameflowState) == 0 && (wbRd32(cell::gamecore::__gameMode) & 1u) == 0 &&
           ::manager::get_main_type_camera_lws_animation() == nullptr;
}

// Teleport: same stage (1, the seamless world), area-local offset.
inline void requestWarpArea(const WarpTarget& t) {
    if (!warpInGameplay()) {
        SDL_Log("[warp] area %d: not in gameplay (a demo or a camera cut) -- refused", t.area);
        return;
    }
    StageLoadRequest q;
    q.withPos = true;
    q.stage = 1;
    q.area = t.area;
    std::memcpy(q.pos, t.off, sizeof q.pos);
    std::memcpy(q.quat, t.quat, sizeof q.quat);
    stageLoadQueue(q);
}
inline void requestWarpWorld(float x, float y, float z) {
    const int32_t a = areaOfWorld(x, z);
    float c[4];
    ::gamecore::YattsukeGetSeamlessAreaCenter(c, a);
    WarpTarget t;
    t.area = a;
    t.off[0] = x - c[0];
    t.off[1] = y - c[1];
    t.off[2] = z - c[2];
    SDL_Log("[warp] world (%.2f, %.2f, %.2f) -> area %d", x, y, z, a);
    requestWarpArea(t);
}
inline bool requestBoss(int n) {
    const int32_t idx = bossRowIndex(n);
    if (idx < 0) {
        SDL_Log("[boss-select] boss %d (%s): no SH_BossStatusDEFAULT row (sheet count %d) -- refused", n,
                (n >= 1 && n <= 16) ? bossNames()[n - 1].code : "?", bossSheetCount());
        return false;
    }
    SDL_Log("[boss-select] boss %d %s -> row %d: bossStatTimeAttackJumpSekiban", n, bossNames()[n - 1].fanName, idx);
    ::gamecore::bossStatTimeAttackJumpSekiban(static_cast<uint32_t>(idx));
    return true;
}

// A teleport into another stage variation, run as a script task (the steps yield). It is the stage half
// of seamlessStageRetryRestart for the target's row instead of the active one: paused and faded out,
// SetupStageManager(-1) unloads every segment, the player (contacts released) and the horse go to the
// row's restart points, then SetupStageManagerWithVariationId(1, row +0x52) and forceLoadSeamlessStage.
// None of its boss half runs (no restart BGM flag, no gameflowBootBossWait, no backStage checkpoint),
// so boss progress is untouched. The release mirrors st_gameflow's loop head after state 6.
inline void variationWarpEntry(void*) {
    VariationWarp& w = variationWarp();
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const int32_t* const status = reinterpret_cast<const int32_t*>(s_status);
    SDL_Log("[warp] variation %u -> %d: stage reload", ::gamecore::stagemanager_getSegmentVariation(), w.variation);
    ::gamecore::PauseGame(1);
    ::gamecore::fadeOut(0.4f, 1, 0);
    ::gamecore::setNowLoadingMessageDisplayFlag(1);
    ::gamecore::SetupStageManager(-1);
    if (const uint32_t obj = playerObj(); obj != 0) {
        ::gamecore::ColCont2_Release(
            ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(::gamecore::getPlayerColCont2(obj))));
        DebugSetObjectGeometry(obj, w.quat, w.pos);
    }
    ::gamecore::bossStatSekibanJumpSetHorsePos(::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(w.row));
    ::reset_game_camera(static_cast<char*>(::get_game_camera(::gamecore::get_main_cameraman())));
    ::gamecore::scrRun();
    ::gamecore::SetupStageManagerWithVariationId(1, w.variation);
    ::gamecore::forceLoadSeamlessStage();
    ::gamecore::scrRun();
    ::manager::sheetMgrAllReqWait(static_cast<int32_t>(s_status));
    while (1u < static_cast<uint32_t>(status[0]) - 0xDEAFu)
        ::gamecore::scrRun();
    int spins = 0;
    while (::gamecore::SeamlessStageLoadComplete() == 0 && ++spins < 1800)
        ::gamecore::scrRun();
    ::gamecore::ReleaseGame(1);
    ::gamecore::forceLoadSeamlessStage();
    coopFollowWarp();
    ::gamecore::setNowLoadingMessageDisplayFlag(0);
    ::gamecore::fadeIn(1.0f, 1, 0);
    float p[3] = {0, 0, 0};
    playerPos(p);
    SDL_Log("[warp] variation %u in (%d spins), player (%.2f, %.2f, %.2f)",
            ::gamecore::stagemanager_getSegmentVariation(), spins, p[0], p[1], p[2]);
    w.running = false;
}
inline bool requestVariationWarp(const WarpTarget& t, uint32_t row) {
    VariationWarp& w = variationWarp();
    if (w.running || stageLoadRequest().phase != 0 || !reloadIdle() || !playerObj() || !warpInGameplay())
        return false;
    float c[4];
    ::gamecore::YattsukeGetSeamlessAreaCenter(c, t.area);
    w.pos[0] = c[0] + t.off[0];
    w.pos[1] = c[1] + t.off[1];
    w.pos[2] = c[2] + t.off[2];
    w.pos[3] = 1.0f;
    std::memcpy(w.quat, t.quat, sizeof w.quat);
    w.row = row;
    w.variation = t.variation;
    w.running = true;
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&variationWarpEntry), nullptr,
                                  static_cast<int>(::kernel::rootPtn), 0x10000, 0, 8, nullptr);
    return true;
}

// Warp to colossus n's restart point. The active colossus goes through the game's own sekiban jump,
// ScrIntrDef_JUMP_SEKIBAN alone (st_gameflow state 6, seamlessStageRetryRestart), as a Game Over retry
// does: a paused reload of the seamless stage with the row's variation, the player restarted, and the
// boss boot that plays its intro. The row, alive flags and max HP / grip stay as they are (no
// bossStatTimeAttackJumpSekiban). Any other colossus has no fight to boot: the area teleport, or the
// variation warp when its point stands in another variation.
inline bool requestWarpBoss(int n) {
    WarpTarget t;
    if (n < 1 || n > 16 || !resolveWarp(bossNames()[n - 1].shortName, t))
        return false;
    const uint32_t row = bossRecordOf(bossNames()[n - 1].code);
    const bool active = row != 0 && row == static_cast<uint32_t>(::gamecore::bossStatGetActiveBoss());
    const bool otherVariation =
        t.variation >= 0 && static_cast<uint32_t>(t.variation) != ::gamecore::stagemanager_getSegmentVariation();
    // st_gameflow reads its state cell only in the gameplay loop, outside a demo; the variation warp also
    // needs it there (a stage reload under a demo or a game over would race that flow's own).
    if (!warpInGameplay()) {
        SDL_Log("[warp] %s: not in gameplay -- refused", bossNames()[n - 1].fanName);
        return false;
    }
    if (active) {
        SDL_Log("[warp] %s is the active colossus: ScrIntrDef_JUMP_SEKIBAN to its restart point",
                bossNames()[n - 1].fanName);
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_JUMP_SEKIBAN")));
        return true;
    }
    if (otherVariation) {
        if (!requestVariationWarp(t, row)) {
            SDL_Log("[warp] %s: a stage load is in progress -- refused", bossNames()[n - 1].fanName);
            return false;
        }
        return true;
    }
    requestWarpArea(t);
    return true;
}

// [boss-select] one dump of every sheet row: the fields the boss flow reads.
inline void dumpBossSheet() {
    const uint32_t rows = bossSheetRows();
    const int32_t cnt = bossSheetCount();
    SDL_Log("[boss-select] SH_BossStatusDEFAULT base=0x%08x count=%d rows=0x%08x", bossSheetBase(), cnt, rows);
    for (int n = 1; n <= 16; ++n) {
        const uint32_t rec = bossRecordOf(bossNames()[n - 1].code);
        SDL_Log("[boss-select] %-10s export=0x%08x rec=0x%08x row=%d", bossNames()[n - 1].code,
                bossExportOf(bossNames()[n - 1].code), rec, bossRowIndex(n));
    }
    for (int32_t i = 0; rows && i < cnt && i < 32; ++i) {
        const uint32_t r = rows + static_cast<uint32_t>(i) * std::uint32_t{sizeof(::gamecore::BossStatus)};
        char hex[sizeof(::gamecore::BossStatus) * 2 + 1];
        for (uint32_t k = 0; k < sizeof(::gamecore::BossStatus); k += 4)
            std::snprintf(hex + k * 2, 9, "%08x", wbRd32(r + k));
        SDL_Log("[boss-select] row %d @0x%08x %s", i, r, hex);
    }
}

// --list: both tables, before the engine starts (boss rows need the sheet, so only names here).
inline void printWarpBossLists() {
    std::printf("Bosses (--boss <n|name>):\n");
    for (int i = 0; i < 16; ++i)
        std::printf("  %2d  %-10s %-14s BossStatus_%s\n", i + 1, bossNames()[i].shortName, bossNames()[i].fanName,
                    bossNames()[i].code);
    std::printf("Warps (--warp <name> | --warp x,y,z):\n"
                "  shrine       Shrine of Worship, world (-300.0, 11.3, -278.0)\n");
    for (int i = 0; i < 16; ++i)
        std::printf("  %-12s %s's restart point (SH_BossStatusDEFAULT row, read at run time)\n",
                    bossNames()[i].shortName, bossNames()[i].fanName);
    std::fflush(stdout);
}

// CLI driver, once per render frame (from startStageTick). AOM_BOSS / AOM_WARP fire
// once, the first idle frame at or after AOM_WARP_AFTER (default 600). AOM_BOSS_SKIP_INTRO=<n>: n
// frames after a boss jump, pad 0 presses Start, the game's own skip of the colossus intro.
inline void warpBossTick() {
    stageLoadTick();
    static int armed = -1;
    static int boss = 0;
    static const char* warp = nullptr;
    static bool haveXYZ = false;
    static float xyz[3] = {0, 0, 0};
    static long after = 600, frames = 0, fired = -1;
    if (armed < 0) {
        armed = 0;
        const char* b = std::getenv("AOM_BOSS");
        const char* w = std::getenv("AOM_WARP");
        const char* a = std::getenv("AOM_WARP_AFTER");
        if (a)
            after = std::atol(a);
        if (b) {
            boss = parseBoss(b);
            if (!boss)
                SDL_Log("[boss-select] unknown boss '%s'", b);
        }
        if (w) {
            int nn = 0;
            const char* const* names = warpNames(nn);
            for (int i = 0; i < nn; ++i)
                if (SDL_strcasecmp(w, names[i]) == 0)
                    warp = names[i];
            if (!warp)
                haveXYZ = std::sscanf(w, "%f,%f,%f", &xyz[0], &xyz[1], &xyz[2]) == 3;
            if (!warp && !haveXYZ)
                SDL_Log("[warp] unknown warp '%s' (--list)", w);
        }
        armed = (boss || warp || haveXYZ) ? 1 : 0;
    }
    ++frames;
    static const long copyTest = std::getenv("AOM_WARP_COPY_TEST") ? std::atol(std::getenv("AOM_WARP_COPY_TEST")) : -1;
    if (frames == copyTest) {
        char line[192];
        float back[3] = {0, 0, 0};
        const bool ok = formatPosLine(line, sizeof line);
        const bool parsed = ok && parsePosLine(line, back);
        SDL_Log("[warp-copy] frame %ld \"%s\" -> paste %d (%.2f, %.2f, %.2f)", frames, ok ? line : "", parsed ? 1 : 0,
                back[0], back[1], back[2]);
    }
    static const long skipIntro =
        std::getenv("AOM_BOSS_SKIP_INTRO") ? std::atol(std::getenv("AOM_BOSS_SKIP_INTRO")) : -1;
    if (fired >= 0 && boss && skipIntro > 0 && frames - fired == skipIntro) {
        padInjectBits() = ::kernel::PadButton::START;
        padInjectTicks() = 4;
        SDL_Log("[boss-select] frame %ld: Start (skip the intro)", frames);
    }
    if (fired >= 0) {
        const long d = frames - fired;
        if (d > 0 && d % 150 == 0 && d <= 3000) {
            float p[3];
            if (playerPos(p))
                SDL_Log("[warp-pos] +%ld player=(%.2f, %.2f, %.2f) area=%d stage=%d", d, p[0], p[1], p[2],
                        areaOfWorld(p[0], p[2]), *reinterpret_cast<const volatile int32_t*>(&gcGlobal()->curStage));
        }
    }
    if (armed != 1 || frames < after || !reloadIdle() || !playerObj() || !warpInGameplay())
        return;
    armed = 0;
    fired = frames;
    float p[3];
    if (playerPos(p))
        SDL_Log("[warp-pos] +0 player=(%.2f, %.2f, %.2f) frame %ld", p[0], p[1], p[2], frames);
    if (boss) {
        dumpBossSheet();
        requestBoss(boss);
        // AOM_WARP_AFTER_BOSS=<frame>: with AOM_WARP also set, that warp follows the boss jump at that frame
        // (the jump leaves every earlier colossus dead, so their arenas hold the remains).
        if (const char* wb = std::getenv("AOM_WARP_AFTER_BOSS"); wb && (warp || haveXYZ)) {
            boss = 0;
            after = std::atol(wb);
            armed = 1;
            fired = -1;
        }
    } else if (warp) {
        WarpTarget t;
        if (const int n = parseBoss(warp))
            requestWarpBoss(n);
        else if (resolveWarp(warp, t))
            requestWarpArea(t);
        else
            SDL_Log("[warp] '%s' has no SH_BossStatusDEFAULT row -- refused", warp);
    } else
        requestWarpWorld(xyz[0], xyz[1], xyz[2]);
}

}  // namespace aom::dbg
