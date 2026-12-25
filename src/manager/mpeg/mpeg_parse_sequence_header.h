#pragma once
#include <cstdint>

#include "../../kernel/ipu/ipu_backend.h"

namespace manager {

inline int32_t _sceMpegNextBit(uint8_t* mpegObj, int32_t count);
inline void _sceMpegError(int32_t mpegCtx, int32_t message);
inline int64_t _sceMpegDispatchMpegCallback(int32_t mpegCtx, int32_t* callbackTable);

// Exact port of mpegParseSequenceHeader (RETAIL MANAGER 0x402FCE20)
// Name invented: not in the binary
// UPGRADED: mods -- mpegParseSequenceHeader is hookable
// The quantiser matrices: the stream's own (SETIQ straight from the bitstream), or the library's
// default at 0x40323700 / 0x40323740 fed to the IPU by a 4-qword toIPU DMA around a stopped stream.
inline void mpegParseSequenceHeader(uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegParseSequenceHeader, mpegObj);
    namespace ipu = ::kernel::ipu;
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj));
    auto cell = [mpegObj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    int32_t cb[1];  // sp+0, the callback index the dispatcher reads

    cell(0xE8) = 0;
    uint32_t v = static_cast<uint32_t>(_sceMpegNextBit(mpegObj, 32));
    const uint32_t vertical = (v >> 8) & 0x0FFFu;
    cell(0x134) = static_cast<int32_t>(v >> 20);
    cell(0x138) = static_cast<int32_t>(vertical);
    if (!(static_cast<int32_t>(vertical) < 2801))
        _sceMpegError(obj, static_cast<int32_t>(cell::manager::mpegErrVerticalSize));

    v = static_cast<uint32_t>(_sceMpegNextBit(mpegObj, 30));
    cell(0x144) = static_cast<int32_t>(v >> 12);
    cell(0x148) = static_cast<int32_t>((v >> 1) & 0x03FFu);

    v = static_cast<uint32_t>(_sceMpegNextBit(mpegObj, 1));
    cell(0x850) = static_cast<int32_t>(v);
    if (v != 0) {
        ipuCheckDecodeReady(mpegObj);
        ipu::mmioWrite32(0x10002000u, 0x50000000u);
        cell(0x82C) = 0x50000000;
        cell(0x828) = 1;
        ipuCheckDecodeReady(mpegObj);
    } else {
        cb[0] = 2;
        _sceMpegDispatchMpegCallback(cell(0x868), cb);
        ipuCheckDecodeReady(mpegObj);
        ipu::mmioWrite32(0x10002000u, 0);
        ipuCheckDecodeReady(mpegObj);
        const int32_t was = DIntr();
        ipu::mmioWrite32(0x1000B410u, cell::manager::mpegDefaultIntraQuantMatrix & 0x0FFFFFFFu);
        ipu::mmioWrite32(0x1000B420u, 4);
        ipu::mmioWrite32(0x1000B400u, 0x101);
        if (was != 0)
            EIntr();
        ipu::mmioWrite32(0x10002000u, 0x50000000u);
        cell(0x82C) = 0x50000000;
        cell(0x828) = 1;
        ipuCheckDecodeReady(mpegObj);
        cb[0] = 3;
        _sceMpegDispatchMpegCallback(cell(0x868), cb);
    }

    v = static_cast<uint32_t>(_sceMpegNextBit(mpegObj, 1));
    cell(0x854) = static_cast<int32_t>(v);
    if (v != 0) {
        ipuCheckDecodeReady(mpegObj);
        ipu::mmioWrite32(0x10002000u, 0x58000000u);
        cell(0x82C) = 0x50000000;
        cell(0x828) = 1;
        ipuCheckDecodeReady(mpegObj);
    } else {
        cb[0] = 2;
        _sceMpegDispatchMpegCallback(cell(0x868), cb);
        ipuCheckDecodeReady(mpegObj);
        ipu::mmioWrite32(0x10002000u, 0);
        ipuCheckDecodeReady(mpegObj);
        const int32_t was = DIntr();
        ipu::mmioWrite32(0x1000B410u, cell::manager::mpegDefaultNonIntraQuantMatrix & 0x0FFFFFFFu);
        ipu::mmioWrite32(0x1000B420u, 4);
        ipu::mmioWrite32(0x1000B400u, 0x101);
        if (was != 0)
            EIntr();
        ipu::mmioWrite32(0x10002000u, 0x58000000u);
        cell(0x82C) = 0x50000000;
        cell(0x828) = 1;
        ipuCheckDecodeReady(mpegObj);
        cb[0] = 3;
        _sceMpegDispatchMpegCallback(cell(0x868), cb);
    }

    mpegParseExtensions(obj);
    mpegAllocFrameBuffers(static_cast<uint32_t>(cell(0x868)));
}

}  // namespace manager
