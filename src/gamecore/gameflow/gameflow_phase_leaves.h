#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../save/omake_stat_struct.h"
#include "../save/save_data.h"
#include "gameflow_state.h"
#include "../../kernel/isys/xff_import_backend.h"

// Unknown GAMECORE functions in 0x40115xxx range

extern "C" void DebugSetObjectGeometry(uint64_t obj, void* matrix, float* position);
extern "C" void adpcmGamePause(int param);
extern "C" void sndSepPauseAll(int param);

// Globals
namespace gamecore {}

static constexpr uint32_t kGripAlertSeWork_bss_0xBF0 = cell::gamecore::gripAlertSeWork;

// Exact port of initScriptAndReleaseGame (PREVIEW GAMECORE 0x40115B88)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndReleaseGame is hookable
//   Initializes script system with current thread handle, then releases game.
//   Simpler variant - just init + release with no state manipulation.
inline void initScriptAndReleaseGame() {
    AOM_MOD_HOOK(initScriptAndReleaseGame);
    uint64_t thisThread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(thisThread)));
    ::gamecore::ReleaseGame(1);
}

// Exact port of initScriptAndClearStateMode9 (PREVIEW GAMECORE 0x40115C58)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndClearStateMode9 is hookable
//   Initializes script system, clears state, sets mode to 9
inline void initScriptAndClearStateMode9() {
    AOM_MOD_HOOK(initScriptAndClearStateMode9);
    uint64_t thisThread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(thisThread)));
    ::manager::adpcmGamePause(0);  // 40115c70
    ::kernel::sndSepPauseAll(0);   // 40115c78
    // Pause state 0x40209534 (sect5+0x744) and game-state selector 0x40210670 (.bss+0xC70), both `sw`.
    pauseState() = 0;
    reinterpret_cast<uint32_t&>(::gameflowState()) = 9;
}

// Exact port of startSpriteMenuAnimAndWait (PREVIEW GAMECORE 0x40115DB8)
// Name invented: not in the binary
// UPGRADED: mods -- startSpriteMenuAnimAndWait is hookable
//   Starts sprite menu animation, waits for completion flag via polling
inline void startSpriteMenuAnimAndWait(int* doneFlag) {
    AOM_MOD_HOOK(startSpriteMenuAnimAndWait, doneFlag);
    uint64_t thisThread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(thisThread)));
    // 0x40115DDC/E0: a0 = the WORD at the sect=0 DATA import ScriptSpriteMenuObjDef_SPRITE_GAME_OVER_LAYOUT.
    // `nullptr` for the null pointer slots: bodyless all-integer overloads of this name are in scope.
    ::gamecore::_SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_GAME_OVER_LAYOUT")),
        static_cast<int>(thisThread), nullptr, doneFlag, nullptr,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::gameOverMenuAnimWork)));

    // Poll until *doneFlag becomes non-zero
    while (*doneFlag == 0) {
        ::gamecore::scrRun();
    }
}

// Exact port of setFlowPhase4 (PREVIEW GAMECORE 0x40115E38)
// Name invented: not in the binary
// The ScrIntrDef_GAME_ENDING handler: st_gameflow's state cell .bss+0xD50 = 4.
inline void setFlowPhase4() {
    ::gameflowState() = ::gamecore::kGameflowEnding;
}

// Exact port of setFlowPhase5 (PREVIEW GAMECORE 0x40115E48)
// Name invented: not in the binary
// The ScrIntrDef_JUMP_HOKORA handler: st_gameflow's state cell .bss+0xD50 = 5, st_jumphokoraflow.
inline void setFlowPhase5() {
    ::gameflowState() = ::gamecore::kGameflowShrineJump;
}

// Exact port of setFlowPhase6 (PREVIEW GAMECORE 0x40115E58)
// Name invented: not in the binary
// The ScrIntrDef_JUMP_SEKIBAN handler (registered by gameMainLoopWithFadeTick, ctx 0x40209620):
// st_gameflow's state cell .bss+0xD50 (sect-11 HI16/LO16, addend 0xD50) = 6, the seamless-retry arm.
inline void setFlowPhase6() {
    ::gameflowState() = ::gamecore::kGameflowSeamlessRetry;
}

// Exact port of setFlowPhase7 (RETAIL GAMECORE 0x40118D18)
// Name invented: not in the binary
// The ScrIntrDef_START_ACTIVE_DEMO handler: st_gameflow's state cell .bss+0xD50 = 7, st_activedemoflow.
inline void setFlowPhase7() {
    ::gameflowState() = ::gamecore::kGameflowActiveDemo;
}

// Exact port of setFlowPhase8 (RETAIL GAMECORE 0x40118E00)
// Name invented: not in the binary
// The ScrIntrDef_DEBUG_CHECKPOINT_LOAD handler: st_gameflow's state cell .bss+0xD50 = 8.
inline void setFlowPhase8() {
    ::gameflowState() = ::gamecore::kGameflowCheckpointRestart;
}

// Exact port of initScriptAndClearStateMode3 (RETAIL GAMECORE 0x40118D28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40115E78 -- no longer resumes ADPCM and sequenced sound
// UPGRADED: mods -- initScriptAndClearStateMode3 is hookable
inline void initScriptAndClearStateMode3() {
    AOM_MOD_HOOK(initScriptAndClearStateMode3);
    uint64_t thisThread = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(thisThread)));
    pauseState() = 0;
    reinterpret_cast<uint32_t&>(::gameflowState()) = ::gamecore::kGameflowStageReload;
}

// Exact port of getFirstObjAndCallWithOffsets (PREVIEW GAMECORE 0x40115F80)
// Name invented: not in the binary
// UPGRADED: mods -- getFirstObjAndCallWithOffsets is hookable
// the real entry; no exported symbol
inline void getFirstObjAndCallWithOffsets() {
    AOM_MOD_HOOK(getFirstObjAndCallWithOffsets);
    lowGripSeHandle() = static_cast<uint32_t>(::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_grip_alert")))));

    uint64_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));

    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<uintptr_t>(kGripAlertSeWork_bss_0xBF0)),
        static_cast<int32_t>(playerObj), 0, const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));

    lowGripVoiceHandle() = static_cast<uint32_t>(::manager::sePlay3D(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_grip_alert_vo"))),
        kGripAlertSeWork_bss_0xBF0, 0u, 0u));
}

// Exact port of callFuncWithGlobalInput (PREVIEW GAMECORE 0x40115F50)
// Name invented: not in the binary
// UPGRADED: mods -- callFuncWithGlobalInput is hookable
// the real entry
inline void callFuncWithGlobalInput() {
    AOM_MOD_HOOK(callFuncWithGlobalInput);
    lowHpSeHandle() = static_cast<uint32_t>(::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_hp_alert")))));
}

namespace manager {
inline int32_t sePlay(int32_t soundID);                                   // audio/se_request.h
inline void sheetMgrGetClock(int32_t segmentIndex, uint32_t statusAddr);  // asset/sheet_fs_init.h
inline int* getFogUnderWater();                                           // sprite/sprite_object.h
}  // namespace manager
namespace kernel {
inline void soundSetRevMode(int32_t clear, int32_t mask);  // sound/sg2_seq.h
}
namespace gamecore {
extern std::int32_t DldSysUndefSymbol;
inline void setPlayerStatusSwitch(uint32_t statusSwitch);  // player/player_status_sprites.h
}

// Exact port of updateUnderwaterAmbience (RETAIL GAMECORE 0x40118E10)
// Name invented: not in the binary
// UPGRADED: mods -- updateUnderwaterAmbience is hookable
// 0x4022CBCC (sect 5 + 0x93C) holds the looping in-water SE handle.
inline void updateUnderwaterAmbience() {
    AOM_MOD_HOOK(updateUnderwaterAmbience);
    const int32_t underWater = *::manager::getFogUnderWater();  // 40118e38
    uint32_t& handle = underwaterSeHandle();
    if (handle == 0) {
        if (underWater == 0) {
            ::kernel::soundSetRevMode(1, 2);  // 40118eb4 tail
            return;
        }
        const uint32_t se = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_in_water_muddy1"));
        if (se != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))  // 40118e50
            handle = static_cast<uint32_t>(::manager::sePlay(static_cast<int32_t>(se)));
    } else if (underWater == 0) {
        ::manager::seStop(static_cast<int32_t>(handle));  // 40118e70
        handle = 0;
    }
    ::kernel::soundSetRevMode(underWater == 0 ? 1 : 0, 2);  // 40118e94 / 40118eb4
}

// Exact port of gameMainLoopWithFadeTick (RETAIL GAMECORE 0x40116940)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40114300 -- 14 interrupts (no GAME_OVER); a sheet clock request every 300 frames; HUD switch, underwater SE
// UPGRADED: mods -- gameMainLoopWithFadeTick is hookable
inline void gameMainLoopWithFadeTick(std::int32_t work) {
    AOM_MOD_HOOK(gameMainLoopWithFadeTick, work);
    const uint64_t self = ::kernel::isysGetThisSubThread();                      // 40116988
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(self)));  // 40116998

    static const char* const kScrIntrDef[14] = {
        "ScrIntrDef_SYSTEM_PAUSE",
        "ScrIntrDef_SYSTEM_CONTINUE",
        "ScrIntrDef_DEMO_PAUSE",
        "ScrIntrDef_DEMO_CONTINUE",
        "ScrIntrDef_MENU_PAUSE",
        "ScrIntrDef_MENU_CONTINUE",
        "ScrIntrDef_GAME_ENDING",
        "ScrIntrDef_JUMP_HOKORA",
        "ScrIntrDef_JUMP_SEKIBAN",
        "ScrIntrDef_START_ACTIVE_DEMO",
        "ScrIntrDef_DEBUG_CHECKPOINT_LOAD",
        "ScrIntrDef_GAME_CANCEL",
        "ScrIntrDef_TIMEATTACK_MENU_START",
        "ScrIntrDef_TIMEATTACK_RETRY",
    };
    for (int i = 0; i < 14; ++i) {
        ::manager::scriptIntrEntryChildThread(
            reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(kScrIntrDef[i])))),
            static_cast<int32_t>(self), &::timeAttackScrIntrContexts()[i], work);
    }

    constexpr uint32_t kHpSeHandle = cell::gamecore::lowHpSeHandle;
    constexpr uint32_t kLowHpFlag = cell::gamecore::lowHpFlag;
    constexpr uint32_t kGripSeHandle = cell::gamecore::lowGripSeHandle;
    constexpr uint32_t kGripVoHandle = cell::gamecore::lowGripVoiceHandle;
    constexpr uint32_t kLowGripFlag = cell::gamecore::lowGripFlag;
    constexpr uint32_t kAlertNest = cell::gamecore::alertNest;
    constexpr uint32_t kIosClock = cell::kernel::iosClock;  // KERNEL iosClock, the reloc's import NAME
    // sp+0: the sheet request's status word, a 32-bit PS2 address the servicer writes.
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    int32_t& status = *reinterpret_cast<int32_t*>(s_status);
    int32_t clockState = 0;  // s2
    int32_t countdown = 0;   // s3

    for (;;) {
        if (clockState == 0) {  // 40116b28
            ::manager::sheetMgrGetClock(static_cast<int32_t>(kIosClock), static_cast<uint32_t>(s_status));
            clockState = 1;
        } else if (clockState == 1) {
            if (static_cast<uint32_t>(status - 0xDEAF) < 2u) {  // 40116b58: 0xDEAF / 0xDEB0
                countdown = 300;
                clockState = 2;
            }
        } else {
            --countdown;  // 40116b3c
            if (countdown < 0)
                clockState = 0;
        }

        ::gamecore::fadeTickProc();  // 40116b80
        ::gamecore::setPlayerStatusSwitch(*::kernel::ps2mem::ps2ptr<std::uint32_t>(kAlertNest) == 0 ? 1u : 0u);

        const uint32_t hpHandle = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kHpSeHandle);  // 40116ba0
        const uint32_t lowHp = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kLowHpFlag);      // 40116ba8
        if (hpHandle != 0) {
            if (lowHp == 0) {
                ::manager::seStop(static_cast<int32_t>(hpHandle));          // 40116bd0
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(kHpSeHandle) = 0;  // 40116bd8
            }
        } else if (lowHp != 0) {
            callFuncWithGlobalInput();  // 40116bb4
        }

        const uint32_t gripHandle = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kGripSeHandle);  // 40116be4
        const uint32_t lowGrip = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kLowGripFlag);      // 40116bec
        if (gripHandle != 0) {
            if (lowGrip == 0) {
                ::manager::seStop(static_cast<int32_t>(gripHandle));                                // 40116c10
                const uint32_t voHandle = *::kernel::ps2mem::ps2ptr<std::uint32_t>(kGripVoHandle);  // 40116c18
                if (voHandle != 0)
                    ::manager::seStop(static_cast<int32_t>(voHandle));  // 40116c24
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(kGripSeHandle) = 0;
                *::kernel::ps2mem::ps2ptr<std::uint32_t>(kGripVoHandle) = 0;
            }
        } else if (lowGrip != 0) {
            getFirstObjAndCallWithOffsets();  // 40116bf8
        }

        updateUnderwaterAmbience();  // 40116c34
        ::gamecore::scrRun();        // 40116c3c
    }
}

inline uint32_t getClearGameHotStartFlag() {
    const uint64_t gameFlags =  // retail 40115ec4 ld v0,0xc58(v1)
        *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<std::uint32_t>(cell::gamecore::omakeStat));
    return static_cast<uint32_t>((gameFlags >> ::gamecore::kOmakeStatHotStartShift) & 1u);
}

namespace gamecore {
inline void gameModeSet(int bits);      // 0x40116108
inline void timeAttackInScriptBegin();  // 0x401B0878
inline void ReplayInScriptBegin();      // gameflow/replay_scripts.h
}  // namespace gamecore

// Exact port of timeAttackMenuStartThread (RETAIL GAMECORE 0x40118B00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40115C00 -- with the replay flag 0x4022CBD4 set it enters ReplayInScriptBegin
// UPGRADED: mods -- timeAttackMenuStartThread is hookable
// The ScrIntrDef_TIMEATTACK_MENU_START handler.
inline void timeAttackMenuStartThread() {
    AOM_MOD_HOOK(timeAttackMenuStartThread);
    const uint64_t self = ::kernel::isysGetThisSubThread();
    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<uintptr_t>(self)));
    ::gamecore::gameModeSet(1);
    pauseState() = 1;  // 40118b30 (jal delay slot)
    ::manager::adpcmGamePause(1);
    ::kernel::sndSepPauseAll(1);
    ::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_pause"))));
    if (gameflowStartMenuKaisou() != 0) {   // 40118b4c
        ::gamecore::ReplayInScriptBegin();  // 40118b60 tail `j`
        return;
    }
    ::gamecore::timeAttackInScriptBegin();  // 40118b58 tail `j`
}

#include "../boss/boss_common.h"
// === end transitional wrapper ===
