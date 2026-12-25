#pragma once

#include "../kernel_decls.h"
#include <intrin.h>

namespace kernel {

// Exact port of iosCreatePrintMgr (PREVIEW KERNEL 0x40006200)
// UPGRADED: mods -- iosCreatePrintMgr is hookable
inline void iosCreatePrintMgr() {
    AOM_MOD_HOOK(iosCreatePrintMgr);
    /* faithful empty: 0x40006200 is `jr ra` + `nop` */
}

extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void* buf, int32_t len);

// Exact port of iosPrintfToFdOrConsole (PREVIEW KERNEL 0x40003150)
// (42 instructions, 0x40003150..0x400031F4) -- the formatter
// Name invented: not in the binary
inline int32_t iosPrintfToFdOrConsole(int32_t fd, const char* fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);  // 4000319c 'vsprintf'
    va_end(args);
    if (fd < 0) {                    // 400031a8 bgez s0
        LoaderSysPrintf("%s", buf);  // 400031b4, "%s" @0x40033D80
    } else {
        LoaderSysFWrite(fd, buf,
                        static_cast<int32_t>(std::strlen(buf)));  // 400031c8 / 400031d8
    }
    return static_cast<int32_t>(std::strlen(buf));  // 400031e0 -> v0
}

}  // namespace kernel
