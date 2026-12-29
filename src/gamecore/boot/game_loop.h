#pragma once
#include "../gamecore_cells_scalar.h"
#include "../../debug/debug_hooks_backend.h"
#include "gcmaingp_task_decl.h"
#include "../../manager/render/set_fade_layer.h"
#include "../../kernel/platform/coop_area_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include <cstdio>   // AOM-TRACE heartbeat below; remove with it
#include <cstdlib>  // AOM-TRACE heartbeat below; remove with it
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

// Trace marks for this file: src/debug/trace_marks.h (via debug_hooks_backend.h).

inline void aom_coopResolveOtherHalf();                                             // link/bridges/coop_view.h
inline void aom_coopOtherViewLayers();                                              // link/bridges/coop_view.h
inline void aom_coopOtherViewDisp();                                                // link/bridges/coop_view.h
inline void aom_coopOtherViewFade(std::int32_t fadeLayer, float fade, float bars);  // link/bridges/coop_view.h
inline void initdefaultaitask();  // boss/boss_stage_init.h (RETAIL GAMECORE 0x40194E88)
int32_t GAMEUTIL_get_boss_obj();
void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);

// __gameMode bit 4: retail sets it only through demo_title's gameModeSet(19); the frame loop runs scripts while it holds.
inline constexpr std::uint32_t kGameModeTitleMenu = 0x10u;

// Exact port of initializeGameSubsystems (RETAIL GAMECORE 0x4010AC68), unnamed FUN_4010a180:
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010A180 -- retail stack sizes, no st_layoutframetask, initdefaultaitask for st_default, common_task added
// UPGRADED: mods -- initializeGameSubsystems is hookable
inline void initializeGameSubsystems() {
    AOM_MOD_HOOK(initializeGameSubsystems);
    namespace fn = ::kernel::name_registry::fn;
    using ::kernel::name_registry::handleOf;
    // sp+0x00..0x2B is ONE 44-byte record: SetScriptAnimationGlobalBaseInfo copies 44 bytes from a0 = sp.
    uint64_t baseInfo[6];
    std::memcpy(
        baseInfo,
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::gamecore::scriptAnimGlobalBaseInfo)),
        0x2C);
    ::manager::SetScriptAnimationGlobalBaseInfo(reinterpret_cast<const uint8_t*>(baseInfo));
    ::manager::SetScriptCharDefaultScriptFunc(handleOf(fn::gamecore::st_defaultAI));
    ::manager::createBinaryMemoryInfoWindow();
    ::manager::initSortDisplayObj();
    auto task = [](int32_t entry, int32_t stack, int32_t prio, uint32_t name) {
        gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(handleOf(static_cast<uint32_t>(entry))), 0, ::kernel::rootPtn,
                          stack, 0, prio, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(name)));
    };
    task(fn::gamecore::gameLoopCameraAndFade, 0x1000, 9, cell::gamecore::strStDisp);  // "st_disp"
    task(fn::gamecore::st_gameflow, 0x2000, 1, cell::gamecore::strStGameflowTask);
    task(fn::gamecore::st_controltarget, 0x4000, 2, cell::gamecore::strStControltarget);
    initCameraSystemAndManager(7);
    task(fn::gamecore::gameLoopCameraObjectUpdate, 0x2000, 8, cell::gamecore::strStFogcolman);  // "st_fogcolman"
    initdefaultaitask();
    task(fn::gamecore::st_camfinalizer, 0x1000, 7, cell::gamecore::strStCamfinalizer);
    task(fn::gamecore::gameLoopSimpleUpdate, 0x1000, 2, cell::gamecore::strWindTask);          // "wind_task"
    task(fn::gamecore::gameLoopPlayerAndEffects, 0x2800, 8, cell::gamecore::strParticleTask);  // "particle_task"
    CreateStageManager(2);
    CreateStageBoundaryManager(8);
    task(fn::gamecore::gameLoopPathUpdate, 0x1000, 3, cell::gamecore::strBeforeobjgeo);    // "beforeobjgeo"
    task(fn::gamecore::gameMainLoop, 0x1000, 5, cell::gamecore::strAfterobjgeo);           // "afterobjgeo"
    task(fn::gamecore::nico_soundScriptStart, 0x2000, 4, cell::gamecore::strSoundscript);  // "soundscript"
    CreateBgmThread(::kernel::rootPtn);
    task(fn::gamecore::commonTaskLoop, 0x1000, 1, cell::gamecore::strCommonTask);  // "common_task"
    scrDemoInit();
    setBossPathColiGroup(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossPathColiGroup)));
    setHorsePathColiGroup(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horsePathColiGroup)));
    task(fn::gamecore::st_reloadtask, 0x2000, 1, cell::gamecore::strStReloadtask);
}

// Exact port of commonTaskLoop (RETAIL GAMECORE 0x4010B3A8), unnamed FUN_4010b3a8
// Name invented: not in the binary
// UPGRADED: mods -- commonTaskLoop is hookable
// The "common_task": while no boss object exists, keep the boss-interest auto flag set.
inline void commonTaskLoop() {
    AOM_MOD_HOOK(commonTaskLoop);
    do {
        if (GAMEUTIL_get_boss_obj() == 0)
            GAMEUTIL_set_auto_get_flag_boss_interest_position(1);
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopCameraAndFade (PREVIEW GAMECORE 0x4010A670)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopCameraAndFade is hookable
//   Main game loop: updates timer, processes fade, runs camera update (if not fully faded),
//   updates timer again, runs script multiple times based on flag condition.
//   Infinite loop (script task never returns).
// UPGRADED: coop -- the scene draws in the frame's view player's context, then P1's camera context returns
// UPGRADED: coop_split_render -- full split draws the other half's scene first
inline void gameLoopCameraAndFade() {
    AOM_MOD_HOOK(gameLoopCameraAndFade);
    uint8_t* camObj;
    float fadeValue;

    do {
        // sd v0,48(s1): 64-bit stamp at 0x40209030 (uRam40100240 was a phantom AND
        // truncated the stamp to 32 bits).
        gcGlobal()->dispTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        // PHASE D: position-driven terrain LOD residency/visibility cull (per frame).
        updateTerrainLodByPos();
        fadeValue = (float)getFadeValue();
        if (AOM_DBG_ON(DiagSchar)) {
            static int s_fadeLog = 0;
            static float s_lastFade = -999.0f;
            if (fadeValue != s_lastFade || s_fadeLog < 5) {
                AOM_DBG_ERR("[fade-gate] gameLoopCameraAndFade fade=%.3f -> renderer %s\n", (double)fadeValue,
                            (fadeValue != 1.0f) ? "RUNS (DispDispObjGroupModel)" : "GATED OFF (faded to black)");
                s_lastFade = fadeValue;
                ++s_fadeLog;
            }
        }
        if (fadeValue != 1.0f) {
            aom_coopOtherViewDisp();
            const ::kernel::platform::coop::DrawRoute route(::kernel::platform::coop::viewPlayer());
            const ::kernel::platform::coop::Scope coopScope(::kernel::platform::coop::viewPlayer());
            camObj = static_cast<uint8_t*>(::gamecore::get_main_cameraman_camera_obj());
            ::manager::DispDispObjGroupModel(static_cast<int32_t>(reinterpret_cast<uintptr_t>(camObj)));
        }
        ::kernel::platform::coop::closeWindow();
        // sd v0,56(s1): 64-bit stamp at 0x40209038 (uRam40100248 was a phantom, 32-bit
        // truncated).
        gcGlobal()->dispTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        while ((reinterpret_cast<uint32_t&>(::__gameMode()) & kGameModeTitleMenu) != 0) {
            ::gamecore::scrRun();
        }
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of st_defaultAI (PREVIEW GAMECORE 0x4010A4A0)
// UPGRADED: mods -- st_defaultAI is hookable
inline void st_defaultAI() {
    AOM_MOD_HOOK(st_defaultAI);
    // 4010a4b4 + 4010a4c0/c4: the sub-thread handle is forwarded straight into GetLayoutClass.
    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(::kernel::isysGetThisSubThread())));  // v0 discarded by the binary

    float last = 0.0f;                 // 4010a4bc mtc1 zero,f20
    float now = gcGlobal()->gameTime;  // 4010a4d8
    do {
        if (10.0f < now - last) {  // 4010a4e0/e4/e8
            last = now;            // 4010a4ec (taken arm only)
        }
        ::gamecore::scrRun();        // 4010a4f0
        now = gcGlobal()->gameTime;  // 4010a4fc
    } while (true);  // 4010a4f8
}

// Exact port of gameLoopSimpleUpdate (PREVIEW GAMECORE 0x4010A7D8)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopSimpleUpdate is hookable
inline void gameLoopSimpleUpdate() {
    AOM_MOD_HOOK(gameLoopSimpleUpdate);
    do {
        gcGlobal()->windTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::manager::doit_wind_manager(gcGlobal()->gameDelta);
        gcGlobal()->windTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::gamecore::scrRun();
    } while (true);
}

inline int32_t initgcchartest_check();  // boot/initgcchartest/chartest_boot_spawn.h

// Exact port of gameLoopPlayerAndEffects (RETAIL GAMECORE 0x4010B250)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010A820 -- ptclmanFrameInit at the loop head; doit_particle_manager
// takes the whistle-area test and a second time step (gcGlobalVar+0x170)
// UPGRADED: coop_split_render -- full split draws the special effects here only into this frame's half
// UPGRADED: mods -- gameLoopPlayerAndEffects is hookable
inline void gameLoopPlayerAndEffects() {
    AOM_MOD_HOOK(gameLoopPlayerAndEffects);
    do {
        ::manager::ptclmanFrameInit();
        gcGlobal()->particleTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        const int32_t player = static_cast<int32_t>(::gamecore::GAMEUTIL_get_player_obj());
        const int32_t outsideWhistleArea = ::gamecore::initgcchartest_check();
        ::manager::doit_particle_manager(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->particleColiGroup)), player,
            outsideWhistleArea, gcGlobal()->gameDelta, gcGlobal()->systemDelta);
        ::manager::disp_particle_manager();
        gcGlobal()->particleTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        {
            const ::kernel::platform::coop::DrawRoute route(::kernel::platform::coop::viewPlayer());
            updateSpecialEffectManager();
        }
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopCameraManager (PREVIEW GAMECORE 0x4010A8B8)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopCameraManager is hookable
inline void gameLoopCameraManager() {
    AOM_MOD_HOOK(gameLoopCameraManager);
    // The cells getCullingScreenSize / getScissoringScreenSize hand to the scripts (.data 0x44C / 0x4B0).
    const int32_t& cullingScreenSize = ::cullingScreenSize();
    const int32_t& scissoringScreenSize = ::scissoringScreenSize();
    do {
        gcGlobal()->cameramanTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        const float dt = gcGlobal()->gameDelta;
        void* const cameraman = get_main_cameraman();  // 0x401c5898
        // get_camera_obj is the single `lw v0,0(a0)` handle load and returns uint32_t; the
        // clip screen is `lw v0,592(a0)` and is likewise a 32-bit PS2 handle.  Rounding both
        // through uint32_t before widening.
        const uint32_t camObj = ::get_camera_obj(cameraman);  // 0x401c5298
        const uint32_t clip = static_cast<uint32_t>(::manager::get_clip_screen(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(camObj))));  // 0x402DBA58
        ::manager::set_scissor_screen_size(static_cast<int>(clip), 0, cullingScreenSize,
                                           cullingScreenSize);  // 0x402DCDA8
        ::manager::set_scissor_screen_size(static_cast<int>(clip), 1, scissoringScreenSize, scissoringScreenSize);
        ::manager::update_clip_screen(reinterpret_cast<void*>(static_cast<uintptr_t>(clip)));  // 0x402DCFC8
        doit_cameraman_manager(dt);                                                            // 0x401c57a8
        gcGlobal()->cameramanTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::gamecore::scrRun();
    } while (true);
}

extern void linkObjectHierarchy(intptr_t groupArg);

// Exact port of gameLoopPathUpdate (PREVIEW GAMECORE 0x4010A9C0)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopPathUpdate is hookable
inline void gameLoopPathUpdate() {
    AOM_MOD_HOOK(gameLoopPathUpdate);
    uint8_t* scriptGroup;

    scriptGroup =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(::manager::GetScriptPriorityGroup(4))));
    do {
        linkObjectHierarchy(reinterpret_cast<intptr_t>(scriptGroup));
        updatePathInfo();
        // sd v0,112(s1): 64-bit stamp at 0x40209070 (uRam40100280 was a phantom).
        gcGlobal()->pathTaskTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopCameraObjectUpdate (PREVIEW GAMECORE 0x4010AA58)
// Name invented: not in the binary
// UPGRADED: coop -- on P2's split frame the fog-col volumes are tested from P2's camera, into P2's area set
// UPGRADED: mods -- gameLoopCameraObjectUpdate is hookable
inline void gameLoopCameraObjectUpdate() {
    AOM_MOD_HOOK(gameLoopCameraObjectUpdate);
    uint8_t* camObj;

    ::manager::InitFogColMan();
    ::manager::CreateFogColMan(static_cast<int64_t>(::kernel::rootPtn));
    do {
        camObj =
            static_cast<uint8_t*>(::kernel::platform::coop::areaCameraObj(::gamecore::get_main_cameraman_camera_obj()));
        ::manager::ExecFogColMan(reinterpret_cast<int64_t>(camObj));
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of softClockAdvance (RETAIL GAMECORE 0x4010B5F8)
// Name invented: not in the binary
// UPGRADED: mods -- softClockAdvance is hookable
inline void softClockAdvance() {
    AOM_MOD_HOOK(softClockAdvance);
    int32_t mode = frameRateMode();  // lw v1
    uint64_t& tick = reinterpret_cast<uint64_t&>(dummyCount());
    if (mode != 2) {                                                          // beq v1,a0,0x4010ac08 NOT taken
        tick = static_cast<uint64_t>(static_cast<float>(tick) + 4999999.5f);  // sd v0,0(s0) @0x4010ac00
        return;                                                               // b 0x4010acb8 (epilogue)
    }
    // mode == 2 (0x4010ac08..0x4010acb4)
    int32_t& toggle = reinterpret_cast<int32_t&>(dummyCountFieldToggle());
    const float quantum = (toggle != 0) ? 4999999.5f : 14999999.0f;
    tick = static_cast<uint64_t>(static_cast<float>(tick) + quantum);  // sd v0,0(s0) @0x4010aca4
    toggle = (toggle == 0) ? 1 : 0;                                    // sltiu v0,v0,1; sw @0x4010acb0-b4
}

// Exact port of calculateTimingAndScaling (RETAIL GAMECORE 0x4010B738)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010ACD0 -- no +0x198 power-of-two factor; the anime clock is (game >> 8) * (+0x1A0 * 256) >> 8, not * 100 / 100
// UPGRADED: mods -- calculateTimingAndScaling is hookable
inline void calculateTimingAndScaling() {
    AOM_MOD_HOOK(calculateTimingAndScaling);
    uint8_t* const gv =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::gcGlobalVar));  // s0 = gcGlobalVar

    softClockAdvance();  // 4010b74c

    // The clock source: mode 0 the EE timer, else the soft tick.
    int64_t clockTick;
    if (frameRateMode() == 0) {                // 4010b758/5c bnel
        clockTick = ::kernel::iosGetTCount();  // 4010b764
    } else {
        clockTick = dummyCount();  // 4010b77c
    }
    const uint64_t now = static_cast<uint64_t>(clockTick);

    gcGlobal()->prevSystemTick = gcGlobal()->systemTick;                              // 4010b788 / 98
    gcGlobal()->prevGameTick = *reinterpret_cast<int64_t*>(&gcGlobal()->gameTick);    // 4010b78c / 9c
    gcGlobal()->prevAnimeTick = *reinterpret_cast<int64_t*>(&gcGlobal()->animeTick);  // 4010b790 / a0
    const int32_t pause = gcGlobal()->pauseGame;                                      // 4010b794
    *reinterpret_cast<int64_t*>(&gcGlobal()->curTick) = clockTick;                    // 4010b7a8 (delay)

    auto scale = [gv](uint32_t cell) {  // lwc1 / mul.s 256.0 / cvt.w.s, sign-extended into a1
        return static_cast<uint64_t>(
            static_cast<int64_t>(static_cast<int32_t>(*reinterpret_cast<float*>(gv + cell) * 256.0f)));
    };
    if (pause != 0) {                                        // 4010b7a4 beq a1,zero
        const uint64_t game = now * scale(0x19c);            // 4010b7c8 __muldi3
        gcGlobal()->gameTick = 0;                            // 4010b7d0
        gcGlobal()->gameTickBase = game >> 8;                // 4010b7dc
        const uint64_t game2 = now * scale(0x19c);           // 4010b7f0 __muldi3
        const uint64_t anime = (game2 >> 8) * scale(0x1a0);  // 4010b80c __muldi3
        gcGlobal()->animeTick = 0;                           // 4010b814
        gcGlobal()->animeTickBase = anime >> 8;              // 4010b820 (delay)
    } else {
        const uint64_t game = now * scale(0x19c);                          // 4010b844 __muldi3
        gcGlobal()->gameTick = (game >> 8) - gcGlobal()->gameTickBase;     // 4010b84c..64
        const uint64_t game2 = now * scale(0x19c);                         // 4010b870 __muldi3
        const uint64_t anime = (game2 >> 8) * scale(0x1a0);                // 4010b88c __muldi3
        gcGlobal()->animeTick = (anime >> 8) - gcGlobal()->animeTickBase;  // 4010b894..a0
    }

    // 4010b8a4..994: seconds history shift, raw delta, six conversions, reciprocals.
    gcGlobal()->prevGameTime = gcGlobal()->gameTime;                  // 4010b8c4
    gcGlobal()->prevAnimeTime = gcGlobal()->animeTime;                // 4010b8c8
    gcGlobal()->prevSystemTime = gcGlobal()->systemTime;              // 4010b8d8 (delay)
    gcGlobal()->systemTick = clockTick - gcGlobal()->systemTickBase;  // 4010b8b4 / d0
    gcGlobal()->gameTime = ::kernel::iosGetSecondFromTCount(          // 4010b8d4
        *reinterpret_cast<int64_t*>(&gcGlobal()->gameTick) + *reinterpret_cast<int64_t*>(&gcGlobal()->gameTickOffset));
    gcGlobal()->animeTime = ::kernel::iosGetSecondFromTCount(  // 4010b8e8
        *reinterpret_cast<int64_t*>(&gcGlobal()->animeTick) +
        *reinterpret_cast<int64_t*>(&gcGlobal()->animeTickOffset));
    gcGlobal()->systemTime = ::kernel::iosGetSecondFromTCount(  // 4010b8fc
        gcGlobal()->systemTick + gcGlobal()->systemTickOffset);
    gcGlobal()->gameDelta = ::kernel::iosGetSecondFromTCount(  // 4010b910
        *reinterpret_cast<int64_t*>(&gcGlobal()->gameTick) - gcGlobal()->prevGameTick);
    gcGlobal()->animeDelta = ::kernel::iosGetSecondFromTCount(  // 4010b924
        *reinterpret_cast<int64_t*>(&gcGlobal()->animeTick) - gcGlobal()->prevAnimeTick);
    gcGlobal()->systemDelta = ::kernel::iosGetSecondFromTCount(  // 4010b938
        gcGlobal()->systemTick - gcGlobal()->prevSystemTick);
    gcGlobal()->systemDeltaInv = ::vu0::ps2_div(1.0f, gcGlobal()->systemDelta);  // 4010b958 div.s
    gcGlobal()->gameDeltaInv = ::vu0::ps2_div(1.0f, gcGlobal()->gameDelta);      // 4010b978 div.s
    gcGlobal()->animeDeltaInv = ::vu0::ps2_div(1.0f, gcGlobal()->animeDelta);    // 4010b988 div.s
}

// Exact port of initializeTimingGlobals (PREVIEW GAMECORE 0x4010B0C8), unnamed FUN_4010b0c8 — the boot seed for
// Name invented: not in the binary
// UPGRADED: mods -- initializeTimingGlobals is hookable
inline void initializeTimingGlobals() {
    AOM_MOD_HOOK(initializeTimingGlobals);
    auto* const gv = gcGlobal();  // s0 = gcGlobalVar

    softClockAdvance();  // 0x4010ab90 -- the DB display_name is
                         // softClockAdvance_4010ab90, but the C++ identifier is softClockAdvance

    int64_t t;
    if (frameRateMode() == 0) {        // 4010b0e0 lw v0,-27752(v0)
        t = ::kernel::iosGetTCount();  // 4010b0ec jal 0x40000B78
    } else {
        t = dummyCount();  // 4010b104 ld v0,-27744(v0)
    }

    *reinterpret_cast<int64_t*>(&gv->gameTickOffset) = t;
    gv->systemTickOffset = t;
    *reinterpret_cast<int64_t*>(&gv->animeTickBase) = t;
    *reinterpret_cast<int64_t*>(&gv->gameTickBase) = t;
    gv->systemTickBase = t;
    *reinterpret_cast<int64_t*>(&gv->animeTick) = 0;
    *reinterpret_cast<int64_t*>(&gv->gameTick) = 0;
    gv->systemTick = 0;

    // a0 for the first call is still the register `t` (set at 0x4010b0f8/0x4010b10c and
    // never rewritten); the other two rebuild it in the jal delay slot from the cells above.
    gv->gameTime =                                               // 4010b140 swc1 f0,376(s0)
        ::kernel::iosGetSecondFromTCount(t);                     // 4010b130 jal
    gv->animeTime =                                              // 4010b154 swc1 f0,392(s0)
        ::kernel::iosGetSecondFromTCount(                        // 4010b144 jal
            *reinterpret_cast<int64_t*>(&gv->animeTick) +        // 4010b138 ld v0,328(s0)
            *reinterpret_cast<int64_t*>(&gv->animeTickOffset));  // 4010b13c ld a0,352(s0)
    gv->systemTime =                                             // 4010b160 swc1 f0,360(s0)
        ::kernel::iosGetSecondFromTCount(                        // 4010b158 jal
            gv->systemTick +                                     // 4010b14c ld v0,264(s0)
            gv->systemTickOffset);                               // 4010b150 ld a0,288(s0)

    calculateTimingAndScaling();
}

// Exact port of accumulateTimingAndUpdate (RETAIL GAMECORE 0x4010C2E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B178 -- no +0x198 power-of-two factor; the anime clock is (game >> 8) * (+0x1A0 * 256) >> 8, not * 100 / 100
// UPGRADED: mods -- accumulateTimingAndUpdate is hookable
inline void accumulateTimingAndUpdate() {
    AOM_MOD_HOOK(accumulateTimingAndUpdate);
    auto* const gv = gcGlobal();  // s0 = gcGlobalVar

    const int32_t gameScale = static_cast<int32_t>(gv->gameTimeScaleRatio * 256.0f);  // 4010c300..20 mul.s / cvt.w.s
    gv->animeTickOffset = gv->animeTick + gv->animeTickOffset;                        // 4010c304..18
    const uint64_t game = gv->curTick * static_cast<uint64_t>(static_cast<int64_t>(gameScale));  // 4010c324 __muldi3
    const uint64_t anime = (game >> 8) * static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(
                                             gv->currentGameAnimeTimeScaleRatio * 256.0f)));  // 4010c340 __muldi3
    gv->animeTick = 0;                                                                        // 4010c348
    gv->animeTickBase = anime >> 8;                                                           // 4010c354
}

// Exact port of rebaseGameTimeScale (RETAIL GAMECORE 0x4010BB58)
// Name invented: not in the binary
// UPGRADED: mods -- rebaseGameTimeScale is hookable
// The common tail of PauseGame, ChangeGameTimeScale and ChangeGameTimeScaleRatio: folds the
// scaled game delta into +0x140 and re-stamps both scaled clocks at the current +0x19C/+0x1A0.
inline void rebaseGameTimeScale() {
    AOM_MOD_HOOK(rebaseGameTimeScale);
    auto* const gv = gcGlobal();  // s0 = gcGlobalVar

    const int32_t gameScale = static_cast<int32_t>(gv->gameTimeScaleRatio * 256.0f);               // 4010bb78..98
    gv->gameTickOffset = gv->gameTick + gv->gameTickOffset;                                        // 4010bb7c..90
    const uint64_t game = gv->curTick * static_cast<uint64_t>(static_cast<int64_t>(gameScale));    // 4010bb9c __muldi3
    gv->gameTick = 0;                                                                              // 4010bba4
    const int32_t gameScale2 = static_cast<int32_t>(gv->gameTimeScaleRatio * 256.0f);              // 4010bba8..d0
    gv->gameTickBase = game >> 8;                                                                  // 4010bbbc
    gv->animeTickOffset = gv->animeTick + gv->animeTickOffset;                                     // 4010bbb0..c8
    const uint64_t game2 = gv->curTick * static_cast<uint64_t>(static_cast<int64_t>(gameScale2));  // 4010bbd4 __muldi3
    const uint64_t anime = (game2 >> 8) * static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(
                                              gv->currentGameAnimeTimeScaleRatio * 256.0f)));  // 4010bbf0 __muldi3
    gv->animeTick = 0;                                                                         // 4010bbf8
    gv->animeTickBase = anime >> 8;                                                            // 4010bc04
}

// Exact port of initGcGlobalVarGroups (RETAIL GAMECORE 0x4010BC18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B260 -- a third tail group head, gcGlobalVar+0x304
// UPGRADED: mods -- initGcGlobalVarGroups is hookable
inline void initGcGlobalVarGroups() {
    AOM_MOD_HOOK(initGcGlobalVarGroups);
    auto* const gv = gcGlobal();  // gcGlobalVar

    for (int32_t a = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->charTypeColiGroup0)),
                 n = 17;
         n >= 0; --n, a += 4) {
        ::kernel::isysInitGroup(a);
    }

    gv->bootTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
    {
        uint8_t* q = reinterpret_cast<uint8_t*>(&gv->frameTaskStartTick);
        for (int32_t n = 14; n >= 0; --n, q += 16) {
            const uint64_t v = gv->bootTick;          // ld v0,0(v1)
            *reinterpret_cast<uint64_t*>(q + 0) = v;  // sd v0,0(a0)
            *reinterpret_cast<uint64_t*>(q + 8) = v;  // sd v0,8(a0)
        }
    }

    // 0x4010b2d4..0x4010b308 — timing scale cells.  at = 0x3F800000 -> f0 = 1.0f (lui/mtc1).
    gv->currentGameAnimeTimeScaleRatio = 1.0f;  // swc1 f0,416(s0)
    *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell::gamecore::gpfinishctr)) = 0;  // gpfinishctr
    gv->gameTimeScaleRatio = 1.0f;
    gv->pauseGame = 0;
    gv->gameTimeScale = 0;
    gv->frameCount = 0;
    initializeTimingGlobals();

    // 0x4010b30c..0x4010b34c.  v0 = -1 is staged at 0x4010b310 and stored in the delay slot of
    // the first jal, so both scalar stores land BEFORE any group init.
    gv->pauseAI = 0;    // sw zero,780(s0)
    gv->curStage = -1;  // sw v0,776(s0)
    // Six explicit group heads.  The binary's issue order is 624,628,632,640,644,636 — the +636
    // head really is last, out of address order (delay-slot scheduling), and that order is kept.
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        &gcGlobal()->loadObjGroup)));  // 4010bcc4 addiu a0,s0,624 (character-control group)
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)));  // 4010bcdc addiu a0,s0,628
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptAnimationObjGroup)));  // 4010bce4 addiu a0,s0,632
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)));  // 4010bcec addiu a0,s0,640
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->scriptObjGroup)));  // 4010bcf4 addiu a0,s0,644
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->lwsorientObjGroup)));  // 4010bcfc addiu a0,s0,636
    ::manager::InitObjectManagerResourceInfo(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->objectManagerResourceInfo)));

    // 8 group heads, gcGlobalVar+0x288 .. +0x2A4, stride 4.
    // s2 = s0+648 was staged back at 0x4010bca4 and s1 = 7 at 0x4010bcac, both before the
    // initializeTimingGlobals call (s1/s2 are callee-saved, so they survive it).
    for (int32_t a = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->sdClassGroup0)), n = 7;
         n >= 0; --n, a += 4) {
        ::kernel::isysInitGroup(a);
    }

    // 0x4010b36c..0x4010b390 — 4 group heads, gcGlobalVar+0x2EC .. +0x2F8, stride 4.
    // 4010b38c is bgezl (branch-LIKELY): its delay slot only re-stages a0, which nothing reads
    // after the loop, so nullifying it on the not-taken pass is unobservable.
    for (int32_t a = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup0)), n = 3;
         n >= 0; --n, a += 4) {
        ::kernel::isysInitGroup(a);
    }

    // 0x4010bd4c..0x4010bd7c -- the last three heads; the third (s0+8, staged at 0x4010bd64 before
    // the `ld` block restores s0) is a TAIL call, `j` at 0x4010bd78.
    ::kernel::isysInitGroup(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->eventScriptGroup)));
    ::kernel::isysInitGroup(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->specialEffectGroup)));
    ::kernel::isysInitGroup(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossRockGroup)));
}

// Exact port of approachAnimeTimeScale (RETAIL GAMECORE 0x4010BA50)
// Name invented: not in the binary
// UPGRADED: mods -- approachAnimeTimeScale is hookable
// Steps +0x1A0 toward +0x1A8 by +0x1A4 * frame seconds, clamped at the target, then re-stamps the
// scaled clocks as accumulateTimingAndUpdate does (inline here).
inline void approachAnimeTimeScale() {
    AOM_MOD_HOOK(approachAnimeTimeScale);
    auto* const gv = gcGlobal();  // gcGlobalVar

    float& current = gv->currentGameAnimeTimeScaleRatio;     // 4010ba70
    float& velocity = gv->gameAnimeTimeScaleSpeed;           // 4010ba80
    const float target = gv->targetGameAnimeTimeScaleRatio;  // 4010ba6c
    const float diff = target - current;                     // 4010ba74
    if (diff == 0.0f) {                                      // 4010ba78/7c
        velocity = 0.0f;                                     // 4010ba88 (delay)
        return;
    }

    float next = current + velocity * gv->gameDelta;  // 4010ba90..a0
    if (0.0f < diff) {                                // 4010ba94
        if (velocity <= 0.0f || target < next)        // 4010baa4 / 4010bab0
            next = target;
    } else {
        if (0.0f <= velocity || next < target)  // 4010bac0 / 4010bacc
            next = target;
    }

    const int32_t gameScale = static_cast<int32_t>(gv->gameTimeScaleRatio * 256.0f);             // 4010bae8..0c
    current = next;                                                                              // 4010bb00
    gv->animeTickOffset = gv->animeTick + gv->animeTickOffset;                                   // 4010baec..bb04
    const uint64_t game = gv->curTick * static_cast<uint64_t>(static_cast<int64_t>(gameScale));  // 4010bb10 __muldi3
    const uint64_t anime = (game >> 8) * static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(
                                             gv->currentGameAnimeTimeScaleRatio * 256.0f)));  // 4010bb2c __muldi3
    gv->animeTick = 0;                                                                        // 4010bb34
    gv->animeTickBase = anime >> 8;                                                           // 4010bb3c
}

}  // namespace gamecore
namespace manager {
inline void graphFrameBufferReInitialize();  // render/graph_frame_buffer_reinitialize.h
}  // namespace manager
namespace gamecore {

// Exact port of reinitNicoEntityWithTimer (RETAIL GAMECORE 0x4010C168)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010B8D8 -- the time-scale approach moves into approachAnimeTimeScale; tail-calls graphFrameBufferReInitialize
// UPGRADED: mods -- reinitNicoEntityWithTimer is hookable
inline void reinitNicoEntityWithTimer() {
    AOM_MOD_HOOK(reinitNicoEntityWithTimer);
    auto* const gv = gcGlobal();  // s0 = gcGlobalVar

    gv->frameTaskStartTick = gv->frameBeginTick;                                              // 4010c17c / 84 (delay)
    gv->frameBeginTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());  // 4010c180 / 8c (delay)
    calculateTimingAndScaling();                                                              // 4010c188
    ::manager::FlushPadHistory();                                                             // 4010c190
    approachAnimeTimeScale();                                                                 // 4010c198
    ::manager::graphFrameBufferReInitialize();                                                // 4010c1a8 j
}

// Exact port of updateFrameTimersAndCounters (PREVIEW GAMECORE 0x4010B9A8)
// Name invented: not in the binary
// UPGRADED: coop_split_render -- full split resolves the other half's texture requests too
// UPGRADED: mods -- updateFrameTimersAndCounters is hookable
inline void updateFrameTimersAndCounters() {
    AOM_MOD_HOOK(updateFrameTimersAndCounters);
    // s0 for the whole body: gcGlobalVar, from the relocation's own symbol base (sym#449).

    // 4010b9b4 jal texTransResolve -- the FIRST of the five calls, so it is issued first.  Its
    // delay slot (4010b9b8 `lui s0,0x4021`) writes s0, a SAVED register, so that word is the
    // gcGlobalVar setup above and NOT an argument to this call; the callee takes none.
    ::manager::texTransResolve();
    aom_coopResolveOtherHalf();

    gcGlobal()->frameTaskEndTick = static_cast<std::uint64_t>(::kernel::platform::iosGetTCountExtension());

    gcGlobal()->usedPacketBufferSize = ::kernel::iosUsedPacketBufferSize();

    gcGlobal()->ptclCounter = ::manager::ptclCounterGet();

    ::manager::ptclCounterInit();

    ++gcGlobal()->frameCount;
}

// Exact port of gameLoopRenderAndPath (PREVIEW GAMECORE 0x4010BCD0)
// Name invented: not in the binary
// UPGRADED: coop_split_render -- full split sets up the other half's DL layers too
// UPGRADED: mods -- gameLoopRenderAndPath is hookable
inline void gameLoopRenderAndPath() {
    AOM_MOD_HOOK(gameLoopRenderAndPath);
    do {
        gcGlobal()->gpFrameInitTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        {
            const ::kernel::platform::coop::DrawRoute route(::kernel::platform::coop::viewPlayer());
            ::manager::graphFrameInit(gcGlobal()->gameDelta);
        }
        aom_coopOtherViewLayers();
        ::manager::InitLayoutObjMatrix(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(*reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame))));
        gcGlobal()->gpFrameInitTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopFadeControl (RETAIL GAMECORE 0x4010C5D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BD20 -- setFadeLayer(fade.layer) before fadeScreen; the demo bar draws on layer 27
// UPGRADED: coop_split_render -- full split draws the other half's fade and post passes after
// UPGRADED: mods -- gameLoopFadeControl is hookable
inline void gameLoopFadeControl() {
    AOM_MOD_HOOK(gameLoopFadeControl);
    auto* fp1 = screenFadeParam();
    auto* fp2 = demoBarFadeParam();

    do {
        {
            const ::kernel::platform::coop::DrawRoute route(::kernel::platform::coop::viewPlayer());
            calcFadeParam(*fp1);
            ::manager::setFadeLayer(fp1->layer);
            ::manager::fadeScreen(fp1->currentValue);
            calcFadeParam(*fp2);
            ::manager::drawDemoBar(fp2->currentValue, 27, 64);  // 4010c610 a0 = 27, not fp2->layer
            ::manager::graphFrameFinish();
        }
        aom_coopOtherViewFade(fp1->layer, fp1->currentValue, fp2->currentValue);
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopFrameTiming (PREVIEW GAMECORE 0x4010bd80), unnamed FUN_4010bd80:
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopFrameTiming is hookable
//   Game loop with timing: initializes drawStart and uRam401002f8 to 0, then loops storing
//   previous timer in uRam401002f0, getting new timer, calling windowDraw,
//   getting another timer, running script, storing final timer in uRam401002f8.
inline void gameLoopFrameTiming() {
    AOM_MOD_HOOK(gameLoopFrameTiming);
    auto& frameTimerPrev = gcGlobal()->windowTaskStartTick;
    auto& frameTimerLast = gcGlobal()->windowTaskEndTick;

    uint64_t drawEnd;
    uint64_t drawStart;

    drawStart = 0;
    frameTimerLast = 0;
    do {
        frameTimerPrev = drawStart;
        drawStart = ::kernel::platform::iosGetTCountExtension();
        ::manager::windowDraw();
        drawEnd = ::kernel::platform::iosGetTCountExtension();
        ::gamecore::scrRun();
        frameTimerLast = drawEnd;
    } while (true);
}

// Exact port of gameLoopObjectUpdate (PREVIEW GAMECORE 0x4010BDD0)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopObjectUpdate is hookable
inline void gameLoopObjectUpdate() {
    AOM_MOD_HOOK(gameLoopObjectUpdate);
    ::manager::InitLightColMan();
    ::manager::CreateLightColMan(static_cast<int64_t>(::kernel::rootPtn));
    do {
        ::manager::TaskExecLightColMan();
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of gameLoopCollisionUpdate (PREVIEW GAMECORE 0x4010BE48)
// Name invented: not in the binary
// UPGRADED: mods -- gameLoopCollisionUpdate is hookable
//   Simple game loop: runs script once before entering infinite loop that calls
//   usbdevFrameInit then runs script.
inline void gameLoopCollisionUpdate() {
    AOM_MOD_HOOK(gameLoopCollisionUpdate);
    ::gamecore::scrRun();
    do {
        ::manager::usbdevFrameInit();  // 4010be58, reloc name
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of getDummyCount (PREVIEW GAMECORE 0x4010B880)
// leaf, no frame.
// UPGRADED: mods -- getDummyCount is hookable
inline int64_t getDummyCount() {
    AOM_MOD_HOOK(getDummyCount);
    return dummyCount();
}

extern std::int32_t& gScriptDispObjGroupHead;  // GAMECORE .bss 0x4020FA00 (link_globals.cpp)

// Exact port of AddDefaultAIGroup (PREVIEW GAMECORE 0x4010AA98).
// UPGRADED: mods -- AddDefaultAIGroup is hookable

inline void AddDefaultAIGroup(std::int32_t obj) {
    AOM_MOD_HOOK(AddDefaultAIGroup, obj);
    const std::int32_t groupKey = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gScriptDispObjGroupHead));
    ::kernel::isysAddGroupWithLinkParam(obj, groupKey, 0, 0);  // 0x4010aab4 j 0x40018ad0
}

}  // namespace gamecore
