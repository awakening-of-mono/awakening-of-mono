#pragma once
#include <cstdint>
#include <cstring>
#include "../gamecore_cells_scalar.h"
#include "../audio/adpcm_orient_struct.h"
#include "../save/omake_stat_struct.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem — reserve() commits the globals
                                             // window holding bgmStandby's slots (0x402146B8)

// extern "C" / global-namespace leaf decls (must be at namespace/global scope, not in a function).
inline int32_t change_camera_target(char* cameraman, int32_t newTarget);  // camera/cameraman.h, 0x401C53D0
inline void reset_game_camera(char* gameCam);                             // camera/game_camera.h, 0x401CDA48
// CreateScriptAnimationSequence takes ONE pointer in a0.
namespace manager {
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);
}

namespace manager {
inline void adpcmCloseFadeSetVol(int32_t index, float vol);  // audio/adpcm_channel_control.h
}
extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

// Included at global scope (the fragment opens its own namespace) and before st_opflow()'s uses.
#include "gameflow_sheet_mgr_waits.h"
#include "../../kernel/platform/settings_backend.h"

namespace gamecore {
// bgm_script_slots: the sole definition. Its one remaining user (bgm_demo_package.h) means the sect-11 table at 0x402145B8; bgmStandby uses the real array at 0x402146B8.
// `inline` (C++17 inline variable) = COMDAT-merged, dup-safe across any TU that sees it.
inline int bgm_script_slots[3][14] = {};

// --- Exact port of PauseCamFinalizer (PREVIEW GAMECORE 0x40110078) — store the flag to the
// UPGRADED: mods -- PauseCamFinalizer is hookable
//     camera-finalizer pause cell.
//     0x40209480 is a different cell (the CheckCamFinalizerReady flag).
inline void PauseCamFinalizer(int32_t flag) {
    AOM_MOD_HOOK(PauseCamFinalizer, flag);
    // sect 5 base 0x40208DF0 + addend 0x6D0.
    camFinalizerPause() = flag;
}

inline void SetCamFinalizerGeometry(const float* pos, const float* orient) {
    std::memcpy(&gcGlobal()->cameraPos[0], pos, 16);
    std::memcpy(&gcGlobal()->cameraDir[0], orient, 16);
}

// Exact port of bgmMinPriorityForceClose (RETAIL GAMECORE 0x40130598)
// UPGRADED: mods -- bgmMinPriorityForceClose is hookable
// A full BGM table makes room: a channel already fading out (state 6) gets its fade forced; otherwise
// the lowest-priority channel below `pri` is closed and its callback runs.
inline void bgmMinPriorityForceClose(std::int32_t pri) {
    AOM_MOD_HOOK(bgmMinPriorityForceClose, pri);
    using ::kernel::ps2mem::ps2ptr;
    for (std::int32_t i = 0; i < 3; ++i) {
        BgmChannel* const c = bgmChannels() + i;
        if (c->state == ::gamecore::kBgmChannelStopping) {
            ::manager::adpcmCloseFadeSetVol(*ps2ptr<std::int32_t>(c->slot), 100.0f);
            return;
        }
    }
    std::int32_t best = pri;
    BgmChannel* victim = nullptr;
    for (std::int32_t i = 0; i < 3; ++i) {
        BgmChannel* const c = bgmChannels() + i;
        if (c->state != ::gamecore::kBgmChannelFree && c->pri < best) {
            best = c->pri;
            victim = c;
        }
    }
    if (victim == 0)
        return;
    *reinterpret_cast<std::int32_t*>(&victim->fadeTime) = 0;
    if (static_cast<std::uint32_t>(victim->state - ::gamecore::kBgmChannelStop) >= 2u) {
        ps2ptr<AdpcmOrient>(victim->attr)->retryFlags &= ~3u;
        victim->state = ::gamecore::kBgmChannelStop;
        ps2ptr<AdpcmOrient>(victim->attr)->channel = 0;
    }
    const std::uint32_t cb = victim->callback;
    if (cb != 0)
        aomcc_bgm_execSlotHook(cb, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(victim)));
}

// Exact port of bgmStandbyWithPri (RETAIL GAMECORE 0x40130D88)
// UPGRADED: mods -- bgmStandbyWithPri is hookable
inline int bgmStandbyWithPri(std::uint32_t voice, std::uint32_t attr, std::uint32_t hook, std::uint32_t hookArg,
                             std::int32_t pri) {
    AOM_MOD_HOOK(bgmStandbyWithPri, voice, attr, hook, hookArg, pri);
    ::gamecore::BgmSlot* slot = bgmSlots();
    for (int i = 0; i < 3; ++i, ++slot) {
        if (slot->state == 0) {
            std::memset(static_cast<void*>(slot), 0, sizeof(*slot));
            slot->voiceSetup = voice;
            slot->attr = attr;
            slot->hook = hook;
            slot->hookArg = hookArg;
            slot->state = 1;
            return static_cast<int>(reinterpret_cast<std::uintptr_t>(slot));
        }
    }
    bgmMinPriorityForceClose(pri);
    return 0;
}

// Exact port of bgmStandby (RETAIL GAMECORE 0x40130E70)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012CE88 -- 0x34-byte slots; a full table force-closes below 100
// UPGRADED: mods -- bgmStandby is hookable
inline int bgmStandby(std::uint32_t voiceSetup, std::uint32_t attr, std::uint32_t hook, std::uint32_t hookArg) {
    AOM_MOD_HOOK(bgmStandby, voiceSetup, attr, hook, hookArg);
    ::gamecore::BgmSlot* slot = bgmSlots();
    for (int i = 0; i < 3; ++i, ++slot) {
        if (slot->state == 0) {
            std::memset(static_cast<void*>(slot), 0, sizeof(*slot));
            slot->voiceSetup = voiceSetup;
            slot->attr = attr;
            slot->hook = hook;
            slot->hookArg = hookArg;
            slot->state = 1;
            return static_cast<int>(reinterpret_cast<std::uintptr_t>(slot));
        }
    }
    bgmMinPriorityForceClose(100);
    return 0;
}

// Exact port of _SCRSetupLWS (RETAIL GAMECORE 0x40142898)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CD28 -- script-anim sequence block offsets
// UPGRADED: mods -- _SCRSetupLWS is hookable
inline std::uint64_t _SCRSetupLWS(std::uint32_t animDef, std::uint32_t geoPointer, std::uint32_t offsetPosPtr,
                                  std::uint32_t quatPtr, std::uint32_t parentObj) {
    AOM_MOD_HOOK(_SCRSetupLWS, animDef, geoPointer, offsetPosPtr, quatPtr, parentObj);
    alignas(16) std::uint32_t desc[11];
    desc[0] = animDef;
    desc[1] = ::kernel::rootPtn;
    desc[2] = geoPointer;
    desc[3] = offsetPosPtr;
    desc[4] = quatPtr;
    desc[5] = 0;
    desc[6] = parentObj;
    desc[7] = 0;
    desc[8] = 0;
    desc[9] = 1;
    desc[10] = 0xFFFFFFFFu;

    void* result = ::manager::CreateScriptAnimationSequence(reinterpret_cast<std::uint8_t*>(desc));
    return reinterpret_cast<std::uint64_t>(result);
}

inline void _omakeSelectFlagSet(int flagId);
// omakeStatInit and gStatGetOmakeStatAdrs are defined here, ahead of st_opflow's body, because its
// only odr-use is a block-scope `extern` that MSVC does not bind to a later inline COMDAT.
// Exact port of omakeStatInit (PREVIEW GAMECORE 0x40112810): the 0x70-byte block at kGcBss+0xB80;
// UPGRADED: skins -- an ICO save on the card sets no ICO mark (GET and SELECT 10); the mark is earned in play
// each unlock bit is followed by _omakeSelectFlagSet (0x401126e8) with a0 = 0xf/0x15/0x11/0xa.
// UPGRADED: mods -- omakeStatInit is hookable
inline void omakeStatInit(std::int32_t param1, const void* initData, std::uint32_t stateValue) {
    AOM_MOD_HOOK(omakeStatInit, param1, initData, stateValue);
    std::uint8_t* const state =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::omakeStat));
    if (initData == nullptr) {
        std::memset(static_cast<void*>(state), 0, 0x70u);  // 4011284c
        state[0x03] |= 0x80;
        _omakeSelectFlagSet(0xf);  // 40112864
        state[0x04] |= 0x20;
        _omakeSelectFlagSet(0x15);  // 40112878
        state[0x04] |= 0x02;
        _omakeSelectFlagSet(0x11);  // 4011288c
        reinterpret_cast<OmakeStat*>(state)->gameHardMode =
            static_cast<std::int32_t>(stateValue);  // 40112898 (delay slot)
        if (param1 != 0) {
            reinterpret_cast<OmakeStat*>(state)->gameDataExistIcoData = 1;
            if (!::kernel::platform::skins()) {
                state[0x03] |= 0x04;
                _omakeSelectFlagSet(10);  // 401128cc tail j
            }
        }
    } else {
        std::memcpy(state, initData, 0x70);  // 401128e8 loop (0x60) + 16-byte tail
    }
}

// Exact port of gStatGetOmakeStatAdrs (PREVIEW GAMECORE 0x40116BE8)
// UPGRADED: mods -- gStatGetOmakeStatAdrs is hookable
// RETAIL twin: 0x40119AF8.
inline std::uintptr_t gStatGetOmakeStatAdrs() {
    AOM_MOD_HOOK(gStatGetOmakeStatAdrs);
    return reinterpret_cast<std::uintptr_t>(&::checkpointSaveImage()->omakeStat);
}

}  // namespace gamecore
