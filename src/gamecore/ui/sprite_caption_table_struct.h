#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A record of the sprite_caption_table sheet (_SSpriteCaptionTable, 0x18): one timed caption line that
// st_dispcaptiontable shows between startTime and endTime, fading in and out (negative fades mean 0.25 s).
struct SSpriteCaptionTable {
    ::kernel::ps2mem::BackRef<void> captions;  // guess
    std::uint8_t pad04[0x1];
    std::uint8_t priority;  // guess
    std::uint16_t yOffset;  // pixels the line is drawn above the screen centre  // guess
    float startTime;  // guess
    float endTime;    // guess
    float fadeIn;     // guess
    float fadeOut;    // guess
};
static_assert(offsetof(SSpriteCaptionTable, captions) == 0x0);
static_assert(offsetof(SSpriteCaptionTable, priority) == 0x5);
static_assert(offsetof(SSpriteCaptionTable, yOffset) == 0x6);
static_assert(offsetof(SSpriteCaptionTable, startTime) == 0x8);
static_assert(offsetof(SSpriteCaptionTable, endTime) == 0xC);
static_assert(offsetof(SSpriteCaptionTable, fadeIn) == 0x10);
static_assert(offsetof(SSpriteCaptionTable, fadeOut) == 0x14);
static_assert(sizeof(SSpriteCaptionTable) == 0x18);

}  // namespace gamecore
