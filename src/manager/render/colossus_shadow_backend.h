#pragma once
// PC enhancement (shadow_distance_fade): which shadow chains are a colossus's. The volume backend sees only
// packets, so buildLayoutSortPacket's type-4 branch names each colossus's light packet here, the same
// packet ShadowVolumeBackend walks as the model packet before the colossus's shadow mesh.

#include <cstdint>

#include "../../link/data_cells.h"

namespace manager {

struct ColossusShadowBackend {
    static constexpr int kSlots = 32;
    static constexpr uint32_t kFreshVBlanks = 8;  // a packet named this recently is still a colossus's
    uint32_t packet[kSlots] = {};
    uint32_t vblank[kSlots] = {};

    static uint32_t now() { return reinterpret_cast<const volatile uint32_t&>(vIntrCount()); }
    void note(uint32_t lightPacket) {
        const uint32_t t = now();
        int slot = 0;
        for (int i = 0; i < kSlots; ++i) {
            if (packet[i] == lightPacket) {
                slot = i;
                break;
            }
            if (t - vblank[i] > t - vblank[slot])
                slot = i;
        }
        packet[slot] = lightPacket;
        vblank[slot] = t;
    }
    bool is(uint32_t lightPacket) const {
        if (lightPacket == 0)
            return false;
        const uint32_t t = now();
        for (int i = 0; i < kSlots; ++i)
            if (packet[i] == lightPacket && t - vblank[i] <= kFreshVBlanks)
                return true;
        return false;
    }
};

inline ColossusShadowBackend& getColossusShadowBackend() {
    static ColossusShadowBackend instance;
    return instance;
}

}  // namespace manager
