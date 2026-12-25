#pragma once
#include <cstdint>

namespace manager {

inline int32_t _sceMpegNextBit(uint8_t* mpegObj, int32_t count);
inline void mpegParseExtensions(int32_t mpegObj);

// Exact port of mpegParseGopHeader (RETAIL MANAGER 0x402FD0D0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegParseGopHeader is hookable
inline void mpegParseGopHeader(uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegParseGopHeader, mpegObj);
    auto W = [&](int32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    W(252) = 0;
    W(2148) = 1;
    W(2140) = W(2144) + 1;
    _sceMpegNextBit(mpegObj, 1);
    _sceMpegNextBit(mpegObj, 5);
    _sceMpegNextBit(mpegObj, 6);
    _sceMpegNextBit(mpegObj, 1);
    _sceMpegNextBit(mpegObj, 6);
    _sceMpegNextBit(mpegObj, 6);
    W(436) = _sceMpegNextBit(mpegObj, 1);
    W(440) = _sceMpegNextBit(mpegObj, 1);
    mpegParseExtensions(static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj)));
}

}  // namespace manager
