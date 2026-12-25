#pragma once

#include <cstdint>
#include <cstring>
#include "../gamecore_cells_scalar.h"

namespace gamecore {

inline void bgmPlay(float vol, char* bgmWork);  // audio/bgm_play.h, 0x4012CF98

void bgmStop(void* bgmWork, std::int32_t* callback, float fadeTime);  // 0x4012cfb0 (canonical bgm_play.h)

// Exact port of bgmAutoStart (RETAIL GAMECORE 0x40130CB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012CDB0 -- 0x34-byte slots, hook +0x2C, its argument +0x30
// UPGRADED: mods -- bgmAutoStart is hookable
inline std::uint32_t bgmAutoStart(std::uint32_t voiceSetup, std::uint32_t attr, std::uint64_t hook,
                                  std::uint32_t hookArg) {
    AOM_MOD_HOOK(bgmAutoStart, voiceSetup, attr, hook, hookArg);
    BgmSlot* slot = bgmSlots();
    for (int n = 0; n < 3; ++n, ++slot) {
        if (slot->state == kBgmSlotFree) {
            std::memset(slot, 0, sizeof(BgmSlot));
            slot->voiceSetup = voiceSetup;
            slot->attr = attr | kBgmSlotAttrAutoPlay;
            slot->hook = static_cast<std::uint32_t>(hook);
            slot->hookArg = hookArg;
            slot->state = kBgmSlotOpenRequest;
            slot->playVol = 100.0f;
            return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(slot));
        }
    }
    return 0;
}

}  // namespace gamecore
