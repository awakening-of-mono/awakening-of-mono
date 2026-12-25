#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of iosConvertStringEUCtoID (PREVIEW KERNEL 0x4001B3C0):
// UPGRADED: mods -- iosConvertStringEUCtoID is hookable
inline int32_t iosConvertStringEUCtoID(uint16_t eucCode) {
    AOM_MOD_HOOK(iosConvertStringEUCtoID, eucCode);
    uint8_t hi = (eucCode >> 8) - 0x80;
    uint8_t lo = (eucCode & 0xFF) - 0x80;
    return 94 * (hi - 0x21) + (lo - 0x21);
}

// Exact port of iosConvertStringEUCtoSJIS (PREVIEW KERNEL 0x4001B2F0):
// UPGRADED: mods -- iosConvertStringEUCtoSJIS is hookable
inline void iosConvertStringEUCtoSJIS(char* dst, const char* src) {
    AOM_MOD_HOOK(iosConvertStringEUCtoSJIS, dst, src);
    while (*src) {
        uint8_t c = static_cast<uint8_t>(*src);
        if (c >= 0xA1 && src[1]) {
            uint8_t hi = c - 0x80;
            uint8_t lo = static_cast<uint8_t>(src[1]) - 0x80;
            // JIS to SJIS conversion
            if (hi & 1)
                lo += (lo < 0x60) ? 0x1F : 0x20;
            else
                lo += 0x7E;
            hi = ((hi - 1) >> 1) + ((hi < 0x5F) ? 0x81 : 0xC1);
            *dst++ = static_cast<char>(hi);
            *dst++ = static_cast<char>(lo);
            src += 2;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

// Exact port of iosConvertStringSJIStoEUC (PREVIEW KERNEL 0x4001B1B0):
// UPGRADED: mods -- iosConvertStringSJIStoEUC is hookable
inline void iosConvertStringSJIStoEUC(char* dst, const char* src) {
    AOM_MOD_HOOK(iosConvertStringSJIStoEUC, dst, src);
    while (*src) {
        uint8_t c = static_cast<uint8_t>(*src);
        if ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xEF)) {
            uint8_t hi = c;
            uint8_t lo = static_cast<uint8_t>(src[1]);
            // SJIS to JIS conversion
            hi -= (hi >= 0xE0) ? 0xC1 : 0x81;
            hi = hi * 2 + 1;
            if (lo >= 0x9F) {
                hi++;
                lo -= 0x7E;
            } else {
                lo -= (lo >= 0x7F) ? 0x20 : 0x1F;
            }
            *dst++ = static_cast<char>(hi + 0x80);
            *dst++ = static_cast<char>(lo + 0x80);
            src += 2;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

}  // namespace kernel
