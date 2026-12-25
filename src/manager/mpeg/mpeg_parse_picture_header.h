#pragma once
#include <cstdint>

namespace manager {

inline int32_t _sceMpegNextBit(uint8_t* mpegObj, int32_t count);
inline int32_t _sceMpegFlushBuf(int32_t mpegObj, int32_t ipuCmd);
inline void mpegParseExtensions(int32_t mpegObj);

// Exact port of mpegParsePictureHeader (RETAIL MANAGER 0x402FD170)
// Name invented: not in the binary
// UPGRADED: mods -- mpegParsePictureHeader is hookable
inline void mpegParsePictureHeader(uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegParsePictureHeader, mpegObj);
    auto W = [&](int32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj));

    const int32_t temporalRef = _sceMpegNextBit(mpegObj, 10);
    W(352) = _sceMpegNextBit(mpegObj, 3);
    _sceMpegNextBit(mpegObj, 16);
    if (static_cast<uint32_t>(W(352) - 2) < 2u) {
        W(356) = _sceMpegNextBit(mpegObj, 1);
        W(360) = _sceMpegNextBit(mpegObj, 3);
    }
    if (W(352) == 3) {
        W(364) = _sceMpegNextBit(mpegObj, 1);
        W(368) = _sceMpegNextBit(mpegObj, 3);
    }
    // 0x402FD210 jal 0x402FD910, a one-word `j _sceMpegFlushBuf`.
    while (_sceMpegNextBit(mpegObj, 1) != 0)
        _sceMpegFlushBuf(obj, 8);
    mpegParseExtensions(obj);

    int32_t wrapped = 0;
    int32_t prev = 0;
    if (W(352) != 3 && temporalRef != 0) {
        if (temporalRef >= 0) {
            W(2148) = 0;
        } else {
            wrapped = W(2148) == 0 ? 1 : 0;
            W(2148) = 0;
        }
        prev = temporalRef;
    }
    const int32_t frame = W(2140) + temporalRef;
    W(444) = frame;
    if (wrapped != 0 && !(prev < temporalRef))
        W(444) = frame + 1024;
    if (W(2144) < W(444))
        W(2144) = W(444);
}

}  // namespace manager
