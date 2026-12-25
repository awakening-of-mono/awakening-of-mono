#pragma once

#include <cstdint>
#include <cstring>  // std::memcpy — bit-reinterpret cell graphFrameDelta (int storage) as float arg
#include <cstdarg>  // std::va_list — kPrintf/kPrintfAsSprite are variadic in the binary
#include <cstdio>   // std::vsnprintf — the `vsprintf` import kPrintf calls at 0x40214B78
// Host equivalent of the GS rasterizer that kPrintf tail-calls. Included HERE, at namespace
#include "kprintf_backend.h"
#include "kprintf_context_struct.h"

namespace manager {

// Forward declarations for functions defined in sibling headers that create circular
// include dependencies (gl_state.h → platform_backend.h → this file cycle):
inline void glReset();
inline void resetMicroCodeManager();
void windowSetMouseStatus();          // (cross-cycle fwd-decl)
inline void kInit();

#include "graph_frame_init.h"
#include "kprintf_text.h"

}  // namespace manager
