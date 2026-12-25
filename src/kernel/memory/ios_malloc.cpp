// test_kernel's home of the callback pointer (the game's is link_globals.cpp). It includes no allocator body:
// test_kernel.cpp's unit defines those, and a second unit including them would define them twice.
#include "../kernel_decls.h"  // ios::g_memoryDebugCallback

namespace ios {

// Global debug callback pointer (PS2 address 0x40032ca8)
void (*g_memoryDebugCallback)(void*) = nullptr;

}  // namespace ios
