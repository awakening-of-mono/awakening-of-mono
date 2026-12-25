#pragma once

#include "../kernel_decls.h"

namespace kernel {
// Host equivalent of iosPushDCWithClear (PREVIEW KERNEL 0x40012530): push + clear
inline void iosPushDCWithClear(int32_t dcId) {
    auto& sys = getDCSystem();
    if (sys.stackDepth >= DC_STACK_MAX)
        return;
    sys.stack[sys.stackDepth++] = sys.currentDC;
    sys.currentDC = dcId;
    sys.contexts[dcId].clearOnActivate = true;

    const auto& dc = sys.contexts[dcId];
    bgfx::setViewRect(static_cast<bgfx::ViewId>(dcId), static_cast<uint16_t>(dc.viewX), static_cast<uint16_t>(dc.viewY),
                      static_cast<uint16_t>(dc.viewW), static_cast<uint16_t>(dc.viewH));

    uint8_t r = (dc.clearColor >> 0) & 0xFF;
    uint8_t g = (dc.clearColor >> 8) & 0xFF;
    uint8_t b = (dc.clearColor >> 16) & 0xFF;
    uint8_t a = (dc.clearColor >> 24) & 0xFF;
    uint32_t clearRGBA = (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);

    bgfx::setViewClear(static_cast<bgfx::ViewId>(dcId), BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, clearRGBA, dc.clearDepth,
                       0);
}

}  // namespace kernel

#include "ios_dc.h"
