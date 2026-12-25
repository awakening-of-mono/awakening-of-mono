#pragma once

int32_t sePlaySystemSound(int32_t soundId);

// Exact port of changeVolumeDirect (PREVIEW MANAGER 0x402E4138)
// UPGRADED: mods -- changeVolumeDirect is hookable
inline void changeVolumeDirect(int32_t channel) {
    AOM_MOD_HOOK(changeVolumeDirect, channel);
    ::kernel::Sg2ExPcmOutputSetVol(channel, channel);
}
