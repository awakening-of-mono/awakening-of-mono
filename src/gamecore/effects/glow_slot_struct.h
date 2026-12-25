#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

struct GlowEmitter {
    std::int32_t emitterId;  // guess
    std::int32_t emitter;    // guess
    std::int32_t state;      // guess
    std::int32_t owner;      // guess
};

static_assert(offsetof(GlowEmitter, emitterId) == 0x00);
static_assert(offsetof(GlowEmitter, emitter) == 0x04);
static_assert(offsetof(GlowEmitter, state) == 0x08);
static_assert(offsetof(GlowEmitter, owner) == 0x0C);
static_assert(sizeof(GlowEmitter) == 0x10);

// glowSlots: 8 records, stride 0x78 (init_weakpoint_effect 0x4014DAEC).
struct GlowSlot {
    std::int32_t effectType;  // guess
    std::uint32_t state;      // guess
    std::uint32_t slotIndex;  // guess
    std::uint32_t active;     // guess
    float strength;           // guess
    float curStrength;        // interpolateTextureBlend eases it toward strength  // guess
    float updateTime;  // guess
    GlowEmitter emitter1C[4];
    GlowEmitter hitEmitter;  // guess
    std::uint32_t lightLws;  // guess
    float lightRangeScale;   // guess
    float lightIntensityScale;  // guess
};

static_assert(offsetof(GlowSlot, effectType) == 0x00);
static_assert(offsetof(GlowSlot, state) == 0x04);
static_assert(offsetof(GlowSlot, slotIndex) == 0x08);
static_assert(offsetof(GlowSlot, active) == 0x0C);
static_assert(offsetof(GlowSlot, strength) == 0x10);
static_assert(offsetof(GlowSlot, curStrength) == 0x14);
static_assert(offsetof(GlowSlot, updateTime) == 0x18);
static_assert(offsetof(GlowSlot, emitter1C) == 0x1C);
static_assert(offsetof(GlowSlot, hitEmitter) == 0x5C);
static_assert(offsetof(GlowSlot, lightLws) == 0x6C);
static_assert(offsetof(GlowSlot, lightRangeScale) == 0x70);
static_assert(offsetof(GlowSlot, lightIntensityScale) == 0x74);
static_assert(sizeof(GlowSlot) == 0x78);

}  // namespace gamecore
