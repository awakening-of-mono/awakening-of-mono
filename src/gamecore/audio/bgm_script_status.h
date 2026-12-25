#pragma once

#include <cstdint>
#include "../../kernel/kernel.h"
#include "../ios/isys_accessors.h"
#include "../../kernel/memory/ps2_memory.h"
#include "adpcm_orient_struct.h"

namespace gamecore {

// Exact port of bgmEnvTickProckMask (PREVIEW GAMECORE 0x4012C750):
// UPGRADED: mods -- bgmEnvTickProckMask is hookable
inline void bgmEnvTickProckMask(uint32_t mask) {
    AOM_MOD_HOOK(bgmEnvTickProckMask, mask);
    g_bgmEnvTickProckMask = mask;
}

extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

// Exact port of bgmScriptSetStatus (RETAIL GAMECORE 0x40130408)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C438 -- 0x40-byte channels, the callback at +0x30
// UPGRADED: mods -- bgmScriptSetStatus is hookable
inline void bgmScriptSetStatus(int status) {
    AOM_MOD_HOOK(bgmScriptSetStatus, status);
    using ::kernel::ps2mem::ps2ptr;
    bgmScriptStatus() = status;  // the bne's delay slot: stored before the test
    if (status != 1)
        return;
    BgmChannel* chan = bgmChannels();
    for (uint32_t n = 0; n < 3; ++n, ++chan) {
        const int32_t state = chan->state;
        if (state == ::gamecore::kBgmChannelFree)
            continue;
        if (static_cast<uint32_t>(state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(chan->attr)->retryFlags &= ~3u;
            chan->state = ::gamecore::kBgmChannelStop;
            ps2ptr<AdpcmOrient>(chan->attr)->channel = 0;
        }
        const uint32_t cb = chan->callback;
        if (cb != 0)
            aomcc_bgm_execSlotHook(cb, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(chan)));
    }
}

// Exact port of bgmScriptTickProc (RETAIL GAMECORE 0x40130690)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C5C8 -- clears the two SCRGetFirstObj caches first
// UPGRADED: mods -- bgmScriptTickProc is hookable
inline void bgmScriptTickProc() {
    AOM_MOD_HOOK(bgmScriptTickProc);
    cachedHorseObjValid() = 0;
    cachedBossObjValid() = 0;
    ::processAnimControlEntities();
    if (bgmMinPriority() < 3)
        envBgmAttributeDispatch();
}

}  // namespace gamecore
