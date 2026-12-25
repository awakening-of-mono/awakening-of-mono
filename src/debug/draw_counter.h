#pragma once
// draw_counter.h — per-view draw and primitive counts for the Render Stats window (host debug
// tooling). Sites report through AOM_DBG_DRAW (debug_hooks_backend.h); only standard headers, so the
// ImGui backend TU can include it directly.

#include "draw_stream_dump.h"

namespace aom::dbg {

// Per-view draws and primitives: `cur` accumulates this frame, `last` holds the frame before
// (flipped by frameTimingEndFrame after bgfx::frame()).
struct ViewDrawCounts {
    static constexpr unsigned kViews = 256;
    unsigned draws[kViews];
    unsigned long long prims[kViews];
};
struct DrawCounter {
    ViewDrawCounts cur{}, last{};
};
inline DrawCounter& drawCounter() {
    static DrawCounter c;
    return c;
}
// Primitive count from the element count, by the BGFX_STATE_PT_* field (bgfx/defines.h).
inline void noteDraw(unsigned view, unsigned long long state, unsigned elems, const char* site = nullptr) {
    if (view >= ViewDrawCounts::kViews) {
        drawDumpOther(view, state, elems, site);
        return;
    }
    unsigned prims;
    switch ((state >> 48) & 7u) {
    case 1:
        prims = elems >= 3 ? elems - 2 : 0;
        break;  // BGFX_STATE_PT_TRISTRIP
    case 2:
        prims = elems / 2;
        break;  // BGFX_STATE_PT_LINES
    case 3:
        prims = elems >= 2 ? elems - 1 : 0;
        break;  // BGFX_STATE_PT_LINESTRIP
    case 4:
        prims = elems;
        break;  // BGFX_STATE_PT_POINTS
    default:
        prims = elems / 3;
        break;  // triangle list
    }
    drawDumpOther(view, state, elems, site);
    DrawCounter& c = drawCounter();
    ++c.cur.draws[view];
    c.cur.prims[view] += prims;
}
inline void drawCounterEndFrame() {
    drawDumpEndFrame();
    DrawCounter& c = drawCounter();
    c.last = c.cur;
    c.cur = ViewDrawCounts{};
}

}  // namespace aom::dbg
