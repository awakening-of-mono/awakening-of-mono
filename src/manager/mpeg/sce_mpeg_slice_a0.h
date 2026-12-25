#pragma once

#include <cstdint>
#include <cstring>

namespace manager {

inline void waitIpuBitPointer(void* mpegCtx);                                     // MANAGER 0x402FDA78
inline int32_t mpegDiscardBits32(int32_t* decoderState);                          // MANAGER 0x402FDA70
inline int32_t _sceMpegFlushBuf(int32_t mpegObj, int32_t nbits);                     // MANAGER 0x402FB710
inline int32_t _sceMpegPeepBit(int32_t mpegObj, int32_t nbits);                      // MANAGER 0x402FB680
inline int32_t _sceMpegNextBit(uint8_t* mpegObj, int32_t count);                     // MANAGER 0x402FB598
extern "C" void aomcc_mpeg_execExtensionHandler(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

// Exact port of mpegParseExtensions (RETAIL MANAGER 0x402FD708)
// Name invented: not in the binary
// UPGRADED: mods -- mpegParseExtensions is hookable
// Runs every extension (0x1B5) and user data (0x1B2) block at the bit pointer: an extension's 4-bit id
// (clamped to 0..10) picks its handler from the eleven code words at 0x4032AA58.
inline void mpegParseExtensions(int32_t mpegObj) {
    AOM_MOD_HOOK(mpegParseExtensions, mpegObj);
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj)));
    auto aborted = [obj]() { return *reinterpret_cast<int32_t*>(obj + 0x878) != 0; };
    auto nextStartCode = [&]() {
        waitIpuBitPointer(obj);
        while (_sceMpegPeepBit(mpegObj, 24) != 1 && !aborted())
            _sceMpegFlushBuf(mpegObj, 8);
    };
    uint32_t handlers[11];
    std::memcpy(handlers, reinterpret_cast<const void*>(static_cast<uintptr_t>(cell::manager::mpegSliceHandlerTable)), sizeof(handlers));

    nextStartCode();
    for (;;) {
        const int32_t code = _sceMpegPeepBit(mpegObj, 32);
        if (code == 0x1B5) {
            mpegDiscardBits32(reinterpret_cast<int32_t*>(obj));
            uint32_t id = static_cast<uint32_t>(_sceMpegNextBit(obj, 4));
            if (10u < id)
                id = 0;
            aomcc_mpeg_execExtensionHandler(handlers[id], mpegObj);
        } else if (code == 0x1B2) {
            mpegDiscardBits32(reinterpret_cast<int32_t*>(obj));
        } else {
            return;
        }
        nextStartCode();
    }
}

}  // namespace manager
