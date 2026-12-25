#pragma once
// bgfx::setDebug's flags (host only), kept so runtime::dlSwap can add BGFX_DEBUG_IFH for a quiet pass's frame
// and put them back.
#include <bgfx/bgfx.h>
#include <cstdint>

namespace kernel {

inline uint32_t& bgfxDebugFlags() {
    static uint32_t flags = BGFX_DEBUG_NONE;
    return flags;
}
// Never BGFX_DEBUG_TEXT: on Vulkan bgfx draws the text into the backbuffer, so a frame that draws only GS targets
// would present an undrawn image.
inline void setBgfxDebug(uint32_t flags) {
    bgfxDebugFlags() = flags;
    bgfx::setDebug(flags);
}

}  // namespace kernel
