#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The debug-print context at the cell printfContext: kInit fills it and opens the gate, kColor sets the
// colour, every kPrintf reads it. No sizeof assert: nothing allocates it by its size.
struct KPrintfState {        // guess
    std::int32_t ready;      // kInit sets it last; kPrintf returns while it is 0  // guess
    std::int32_t fontSlot;   // guess
    std::int32_t fontBoard;  // getFontBoard's cell; kPrintfDrawText draws the board under the text while set
    std::uint8_t pad0C[0x4];
    std::uint32_t colorTable1[16];  // guess
    std::uint32_t colorTable2[16];  // guess
    float color[4];                 // guess
    std::int32_t colorAlpha;        // guess
};
static_assert(offsetof(KPrintfState, ready) == 0x0);
static_assert(offsetof(KPrintfState, fontSlot) == 0x4);
static_assert(offsetof(KPrintfState, fontBoard) == 0x8);
static_assert(offsetof(KPrintfState, pad0C) == 0xC);
static_assert(offsetof(KPrintfState, colorTable1) == 0x10);
static_assert(offsetof(KPrintfState, colorTable2) == 0x50);
static_assert(offsetof(KPrintfState, color) == 0x90);
static_assert(offsetof(KPrintfState, colorAlpha) == 0xA0);

// The text context iosInitKPrintfContext fills and kprintfContext draws with: the pen, its start, the clip
// rectangle, the colour, and the display-list layer kprintfContext pushes.
struct KPrintfContext {
    float x, y;
    float startX, startY;
    float clipMinX, clipMinY;
    float clipMaxX, clipMaxY;
    float colorR, colorG, colorB, colorA;
    std::uint32_t alpha;
    std::uint32_t dynamics;
    std::uint32_t dlLayer;
    float scale;
};
static_assert(offsetof(KPrintfContext, colorR) == 0x20);
static_assert(offsetof(KPrintfContext, alpha) == 0x30);
static_assert(offsetof(KPrintfContext, dlLayer) == 0x38);
static_assert(sizeof(KPrintfContext) == 0x40);

}  // namespace manager
