#pragma once

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/ipu/ipu_backend.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2mem::ps2lowp — 64KB low-RAM shadow for the
                                             // sub-64KB read _sceMpegError performs before its
                                             // own a0==0 test (see the banner at _sceMpegError)

namespace manager {

// MPEG decoder state (replaces PS2 sceMpeg context at object+0x40)
struct MpegDecoderState {
    int32_t initialized = 0;  // +0x00
    int32_t isPlaying = 0;    // +0x04
    int32_t frameReady = 0;   // +0x08
    int32_t width = 0;        // +0x0C
    int32_t height = 0;       // +0x10
    int32_t frameCount = 0;   // +0x14
    float currentPts = 0.0f;  // +0x18
    // ... more fields as needed

    // PS2 fields we need to preserve layout for:
    int32_t bitstreamPos = 0;      // +0xC0: current bitstream position
    int32_t errorCode = 0;         // +0xFC: error/broken link flag
    int64_t pts = 0;               // +0x100: presentation timestamp
    int32_t ptsValid = 0;          // +0x108: PTS valid flag
    int32_t errorFlag = 0;         // +0x130: error flag
    int32_t frameType = 0;         // +0x160: current frame type (I/P/B)
    int32_t pictureStructure = 0;  // +0x184: picture structure
};

// Stream type mapping table (from PS2 _sceMpegType2id)
// Maps stream type index (0-9) to MPEG stream IDs
struct MpegStreamTypeEntry {
    uint64_t mask;
    uint64_t id;
};

inline void sceIpuStopDMA(uint32_t* state);  // 0x402F0AA8, defined below in this file

inline int32_t sceMpegFlush(int32_t mpegCtx) {
    if (mpegCtx == 0)
        return 0;
    const uint32_t stateWord = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
    if (stateWord == 0)
        return 0;
    MpegDecoderState* state = ::kernel::ps2mem::ps2ptr<MpegDecoderState>(stateWord);
    if (!state->isPlaying)
        return 0;
    if (!state->frameReady)
        return 1;

    // Handle error state
    if (state->errorFlag) {
        std::fprintf(stderr, "sceMpeg: flush error code=%d\n", state->errorCode);
        state->errorFlag = 0;
    }

    // Reset bitstream and frame state
    state->frameReady = 0;
    state->isPlaying = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 8)) = state->bitstreamPos;
    return 1;
}

inline int64_t _sceMpegDispatchMpegCallback(int32_t mpegCtx, int32_t* callbackTable);  // MANAGER 0x402F4738
inline void _sceMpegError(int32_t mpegCtx, int32_t message);                           // MANAGER 0x402F8E88

// Exact port of vif1DmaKickAndWait (RETAIL MANAGER 0x402F5CF8)
// Name invented: not in the binary
// The fromIPU completion handler of mpegCscStoreChunked: starts the next 1023-macroblock CSC
// chunk, or the remainder, into the next stretch of the picture. `ctx`: +0 chunks done, +4 error,
// +8 macroblocks, +0xC destination, +0x10 chunk count. The handler's closing `sync; ei` is the
// interrupt return.
inline int32_t vif1DmaKickAndWait(int32_t channel, int32_t* ctx) {
    (void)channel;
    namespace ipu = ::kernel::ipu;
    ipu::mmioWrite32(0x1000E010u, 8);
    ctx[0] += 1;
    if (ipu::mmioRead32(0x1000B020u) != 0 || (ipu::mmioRead32(0x1000B000u) & 0x100u) != 0) {
        ctx[1] = 1;
        return 0;
    }
    const int32_t last = ctx[4] - 1;
    if (ctx[0] < last) {
        ipu::mmioWrite32(0x1000B010u, static_cast<uint32_t>(ctx[3]));
        ipu::mmioWrite32(0x1000B020u, 0xFFC0u);
        ipu::mmioWrite32(0x1000B000u, 0x100);
        ipu::mmioWrite32(0x10002000u, 0x700003FFu);
        ctx[3] = static_cast<int32_t>((static_cast<uint32_t>(ctx[3]) + 0xFFC00u) & 0x0FFFFFFFu);
    } else if (ctx[0] == last) {
        ctx[2] -= (ctx[0] << 10) - ctx[0];
        ipu::mmioWrite32(0x1000B010u, static_cast<uint32_t>(ctx[3]));
        ipu::mmioWrite32(0x1000B020u, static_cast<uint32_t>(ctx[2] << 6));
        ipu::mmioWrite32(0x1000B000u, 0x100);
        ipu::mmioWrite32(0x10002000u, static_cast<uint32_t>(ctx[2]) | 0x70000000u);
    }
    return 0;
}

// Exact port of vif1ChainTransferStart (RETAIL MANAGER 0x402F5E40)
// Name invented: not in the binary
// The toIPU completion handler of _sceMpegCscStoreRefImage: feeds the next 0xFFFF qwords of the
// reference picture, or the rest. `ctx`: +0 qwords left, +4 source.
inline int32_t vif1ChainTransferStart(int32_t channel, int32_t* ctx) {
    (void)channel;
    namespace ipu = ::kernel::ipu;
    ipu::mmioWrite32(0x1000E010u, 16);
    if (ctx[0] == 0)
        return 1;
    if (0xFFFFu < static_cast<uint32_t>(ctx[0])) {
        ipu::mmioWrite32(0x1000B410u, static_cast<uint32_t>(ctx[1]));
        ipu::mmioWrite32(0x1000B420u, 0xFFFFu);
        ipu::mmioWrite32(0x1000B400u, 257);
        ctx[0] -= 0xFFFF;
        ctx[1] = static_cast<int32_t>((static_cast<uint32_t>(ctx[1]) + 0xFFFF0u) & 0x0FFFFFFFu);
    } else {
        ipu::mmioWrite32(0x1000B410u, static_cast<uint32_t>(ctx[1]));
        ipu::mmioWrite32(0x1000B420u, static_cast<uint32_t>(ctx[0]));
        ipu::mmioWrite32(0x1000B400u, 257);
        ctx[0] = 0;
    }
    return 0;
}

// Exact port of mpegCscStoreChunked (RETAIL MANAGER 0x402F5660)
// Name invented: not in the binary
// CSC of a picture of 1024 or more macroblocks, 1023 per command, chained by the fromIPU interrupt.
inline void mpegCscStoreChunked(int32_t mpegObj, uint32_t dst, int32_t mbCount) {
    namespace ipu = ::kernel::ipu;
    // sp+32, in the low-4GB arena: AddDmacHandler2 keeps it as the handler's 4-byte argument.
    static thread_local const std::uintptr_t s_ctx = ::kernel::ps2mem::createPartition(5 * sizeof(int32_t), 0x10);
    int32_t* const ctx = reinterpret_cast<int32_t*>(s_ctx);
    ctx[2] = mbCount;
    ctx[3] = static_cast<int32_t>((dst + 0xFFC00u) & 0x0FFFFFFFu);
    ctx[1] = 0;
    ctx[0] = 0;
    ctx[4] = mbCount / 1023 + 1;
    while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
    }
    const int32_t id =
        AddDmacHandler2(3, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::vif1DmaKickAndWait),
                        0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(ctx)));
    ipu::mmioWrite32(0x1000E010u, 8);
    EnableDmac(3);
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000B010u, dst & 0x0FFFFFFFu);
    ipu::mmioWrite32(0x1000B020u, 0xFFC0u);
    ipu::mmioWrite32(0x1000B000u, 0x100);
    if (was != 0)
        EIntr();
    ipu::mmioWrite32(0x10002000u, 0x700003FFu);
    int32_t cb[1] = {4};
    _sceMpegDispatchMpegCallback(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegObj + 0x868)), cb);
    const int32_t error = *reinterpret_cast<volatile int32_t*>(&ctx[1]);
    while (*reinterpret_cast<volatile int32_t*>(&ctx[0]) < *reinterpret_cast<volatile int32_t*>(&ctx[4])) {
    }
    if (error != 0)
        _sceMpegError(mpegObj, static_cast<int32_t>(cell::manager::mpegErrCscHandler));
    while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
    }
    DisableDmac(3);
    RemoveDmacHandler(3, id);
}

// Exact port of _sceMpegCscStoreRefImage (RETAIL MANAGER 0x402F5820)
// Colour-converts the finished reference picture into the caller's output buffer: the RAW8
// macroblocks go to the IPU by toIPU (0xFFFF qwords at a time, refilled by interrupt when larger),
// CSC writes RGB32 back by fromIPU; 1024 or more macroblocks take the chunked path.
inline void _sceMpegCscStoreRefImage(int32_t mpegObj, int32_t transferDesc) {
    namespace ipu = ::kernel::ipu;
    const int32_t* const desc =
        reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(transferDesc)));
    auto cell = [mpegObj](uint32_t off) -> int32_t& {
        return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegObj + off));
    };
    auto waitIdle = [] {
        while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
        }
    };
    const int32_t mbCount = desc[3] * desc[4];
    int32_t cb[1] = {2};
    _sceMpegDispatchMpegCallback(cell(0x868), cb);
    if ((ipu::mmioRead32(0x10002010u) & 0x4000u) != 0)
        ipu::mmioWrite32(0x10002010u, 0x40000000u);
    const bool oneCommand = mbCount < 1024;
    waitIdle();
    ipu::mmioWrite32(0x10002000u, 0);
    cell(0x828) = 1;
    cell(0x82C) = 0;
    waitIdle();
    FlushCache(0);
    // sp+32: qwords left, source. In the low-4GB arena: AddDmacHandler2 keeps it as the handler's 4-byte argument.
    static thread_local const std::uintptr_t s_feed = ::kernel::ps2mem::createPartition(2 * sizeof(int32_t), 0x10);
    int32_t* const feed = reinterpret_cast<int32_t*>(s_feed);
    feed[1] = static_cast<int32_t>(static_cast<uint32_t>(desc[0]) & 0x0FFFFFFFu);
    feed[0] = mbCount * 24;

    auto runCsc = [&] {
        const uint32_t out = static_cast<uint32_t>(cell(0xEC));
        waitIdle();
        const int32_t was = DIntr();
        ipu::mmioWrite32(0x1000B010u, out & 0x0FFFFFFFu);
        ipu::mmioWrite32(0x1000B020u, static_cast<uint32_t>(mbCount << 6));
        ipu::mmioWrite32(0x1000B000u, 0x100);
        if (was != 0)
            EIntr();
        const uint32_t cmd = static_cast<uint32_t>(mbCount) | 0x70000000u;
        ipu::mmioWrite32(0x10002000u, cmd);
        const uint32_t cls = cmd & 0xF0000000u;
        cell(0x82C) = static_cast<int32_t>(cls);
        cell(0x828) = (cls == 0x20000000u || cls == 0x30000000u || cls == 0x40000000u) ? 0 : 1;
        int32_t bg[1] = {4};
        _sceMpegDispatchMpegCallback(cell(0x868), bg);
        while ((ipu::mmioRead32(0x1000B000u) & 0x100u) != 0) {
        }
        waitIdle();
    };

    if (0xFFFFu < static_cast<uint32_t>(feed[0])) {
        const int32_t id = AddDmacHandler2(
            4, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::vif1ChainTransferStart), 0,
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(feed)));
        ipu::mmioWrite32(0x1000E010u, 16);
        EnableDmac(4);
        const int32_t was = DIntr();
        ipu::mmioWrite32(0x1000B410u, static_cast<uint32_t>(feed[1]));
        ipu::mmioWrite32(0x1000B420u, 0xFFFFu);
        ipu::mmioWrite32(0x1000B400u, 257);
        if (was != 0)
            EIntr();
        feed[1] = static_cast<int32_t>((static_cast<uint32_t>(feed[1]) + 0xFFFF0u) & 0x0FFFFFFFu);
        feed[0] -= 0xFFFF;
        if (oneCommand)
            runCsc();
        else
            mpegCscStoreChunked(mpegObj, static_cast<uint32_t>(cell(0xEC)), mbCount);
        DisableDmac(4);
        RemoveDmacHandler(4, id);
    } else {
        const int32_t was = DIntr();
        ipu::mmioWrite32(0x1000B410u, static_cast<uint32_t>(desc[0]) & 0x0FFFFFFFu);
        ipu::mmioWrite32(0x1000B420u, static_cast<uint32_t>(feed[0]));
        ipu::mmioWrite32(0x1000B400u, 257);
        if (was != 0)
            EIntr();
        feed[0] = 0;
        if (oneCommand)
            runCsc();
        else
            mpegCscStoreChunked(mpegObj, static_cast<uint32_t>(cell(0xEC)), mbCount);
    }
    cb[0] = 3;
    _sceMpegDispatchMpegCallback(cell(0x868), cb);
}

inline int32_t _sceMpegDispatchMpegCbNodata(int32_t mpegCtx);  // MANAGER 0x402F47B0
inline void _sceMpegStopIpuDma();                              // MANAGER 0x402F8D20

// Exact port of _sceMpegWaitIpuIdle (RETAIL MANAGER 0x402FB2B0)
// Polls the IPU until it is idle or reports an error. A FDEC/VDEC/BDEC short of input with the toIPU
// channel drained asks for more data; every 5000 polls it asks regardless.
inline void _sceMpegWaitIpuIdle(uint8_t* mpegObj) {
    namespace ipu = ::kernel::ipu;
    auto cell = [mpegObj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    if ((ipu::mmioRead32(0x10002010u) & 0x80004000u) != 0x80000000u) {
        cell(0x82C) = 0;
        return;
    }
    int32_t polls = 0;
    do {
        const uint32_t bp = ipu::mmioRead32(0x10002020u);
        const uint32_t avail = ((bp & 0xFF00u) >> 1) + ((bp & 0x30000u) >> 9) - (bp & 0x7Fu);
        const uint32_t cmd = static_cast<uint32_t>(cell(0x82C));
        int32_t count = polls;
        if ((cmd == 0x20000000u || cmd == 0x30000000u || cmd == 0x40000000u) && avail < 32 &&
            ipu::mmioRead32(0x1000B420u) == 0) {
            _sceMpegDispatchMpegCbNodata(cell(0x868));
            if (cell(0x878) != 0) {
                _sceMpegStopIpuDma();
                cell(0x82C) = 0;
                return;
            }
            polls = 0;
            count = 0;
        }
        if (count < 5001) {
            ++polls;
        } else {
            _sceMpegDispatchMpegCbNodata(cell(0x868));
            if (cell(0x878) != 0) {
                _sceMpegStopIpuDma();
                cell(0x82C) = 0;
                return;
            }
            polls = 0;
        }
    } while ((ipu::mmioRead32(0x10002010u) & 0x80004000u) == 0x80000000u);
    cell(0x82C) = 0;
}

// Exact port of _sceMpegWaitIpuIdle64 (RETAIL MANAGER 0x402FB418)
// _sceMpegWaitIpuIdle on the IPU_CMD busy bit, returning the IPU_CMD doubleword; asks for data every
// 500 polls.
inline int64_t _sceMpegWaitIpuIdle64(int32_t mpegObj) {
    namespace ipu = ::kernel::ipu;
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj)));
    auto cell = [obj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(obj + off); };
    int64_t data = static_cast<int64_t>(ipu::mmioRead64(0x10002000u));
    if (data >= 0 || (ipu::mmioRead32(0x10002010u) & 0x4000u) != 0) {
        cell(0x82C) = 0;
        return data;
    }
    int32_t polls = 0;
    for (;;) {
        const uint32_t bp = ipu::mmioRead32(0x10002020u);
        const uint32_t avail = ((bp & 0xFF00u) >> 1) + ((bp & 0x30000u) >> 9) - (bp & 0x7Fu);
        const uint32_t cmd = static_cast<uint32_t>(cell(0x82C));
        int32_t count = polls;
        if ((cmd == 0x20000000u || cmd == 0x30000000u || cmd == 0x40000000u) && avail < 32 &&
            ipu::mmioRead32(0x1000B420u) == 0) {
            _sceMpegDispatchMpegCbNodata(cell(0x868));
            if (cell(0x878) != 0) {
                _sceMpegStopIpuDma();
                cell(0x82C) = 0;
                return data;
            }
            polls = 0;
            count = 0;
        }
        if (count < 501) {
            ++polls;
        } else {
            _sceMpegDispatchMpegCbNodata(cell(0x868));
            if (cell(0x878) != 0) {
                _sceMpegStopIpuDma();
                cell(0x82C) = 0;
                return data;
            }
            polls = 0;
        }
        data = static_cast<int64_t>(ipu::mmioRead64(0x10002000u));
        if (data >= 0 || (ipu::mmioRead32(0x10002010u) & 0x4000u) != 0)
            break;
    }
    cell(0x82C) = 0;
    return data;
}

// Exact port of waitIpuIdle (RETAIL MANAGER 0x402FB7A8)
// Name invented: not in the binary
inline void waitIpuIdle(uint8_t* mpegObj) {
    if ((::kernel::ipu::mmioRead32(0x10002010u) & 0x80004000u) == 0x80000000u)
        _sceMpegWaitIpuIdle(mpegObj);
}

// Exact port of ipuCheckDecodeReady (RETAIL MANAGER 0x402FD8D8)
// Name invented: not in the binary
// The same body as waitIpuIdle, at its own address.
inline void ipuCheckDecodeReady(uint8_t* mpegObj) {
    if ((::kernel::ipu::mmioRead32(0x10002010u) & 0x80004000u) == 0x80000000u)
        _sceMpegWaitIpuIdle(mpegObj);
}

// Exact port of _sceMpegStopIpuDma (RETAIL MANAGER 0x402F8D20)
// Stops both IPU channels with the DMAC suspended, clears their counts and resets the IPU.
inline void _sceMpegStopIpuDma() {
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B000u, 0);
    ipu::mmioWrite32(0x1000B400u, 0);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
    ipu::mmioWrite32(0x1000B020u, 0);
    ipu::mmioWrite32(0x1000B420u, 0);
    ipu::mmioWrite32(0x10002010u, 0x40000000u);
}

inline void _sceMpegError(int32_t mpegCtx, int32_t message);

// Exact port of ipuConfigureBuffers (PREVIEW MANAGER 0x402E6498)
// Name invented: not in the binary
// UPGRADED: mods -- ipuConfigureBuffers is hookable
inline void ipuConfigureBuffers(uint8_t* decoderState) {
    AOM_MOD_HOOK(ipuConfigureBuffers, decoderState);
    ::kernel::ipu::mmioWrite32(0x10002010u, (::kernel::ipu::mmioRead32(0x10002010u) & 0xFF7FFFFFu) | 0x00800000u);
    const uint32_t state = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(decoderState));
    const int32_t buffType = *reinterpret_cast<int32_t*>(decoderState + 0x87c);

    if (buffType == 0) {
        *reinterpret_cast<int32_t*>(decoderState + 0x830) = 0x70003600;
        *reinterpret_cast<int32_t*>(decoderState + 0x5a0) = 0x70000000;
        *reinterpret_cast<int32_t*>(decoderState + 0x5a4) = 0x70001800;
        *reinterpret_cast<int32_t*>(decoderState + 0x6e0) = 0x70001b00;
        *reinterpret_cast<int32_t*>(decoderState + 0x6e4) = 0x70003300;
        *reinterpret_cast<int32_t*>(decoderState + 0x820) = 0;
    } else if (buffType == 1) {
        *reinterpret_cast<uint32_t*>(decoderState + 0x830) = state + 0xe80;
        *reinterpret_cast<uint32_t*>(decoderState + 0x5a4) = ((state + 0x880) & 0x0fffffffu) | 0x30000000u;
        *reinterpret_cast<uint32_t*>(decoderState + 0x6e4) = ((state + 0xb80) & 0x0fffffffu) | 0x30000000u;
        *reinterpret_cast<int32_t*>(decoderState + 0x820) = 0;
        *reinterpret_cast<int32_t*>(decoderState + 0x5a0) = 0;
        *reinterpret_cast<int32_t*>(decoderState + 0x6e0) = 0;
    } else {
        _sceMpegError(static_cast<int32_t>(state),
                      static_cast<std::int32_t>(cell::manager::mpegErrUnknownBuffType));  // "Unknown buff type."
    }
}

// Exact port of mpeg_dma_transfer (PREVIEW MANAGER 0x402E67A0)
// Name invented: not in the binary
// UPGRADED: mods -- mpeg_dma_transfer is hookable
inline void mpeg_dma_transfer(uint8_t* decoderState, uint8_t* bitstreamData, int32_t sizeBytes) {
    AOM_MOD_HOOK(mpeg_dma_transfer, decoderState, bitstreamData, sizeBytes);
    const uint32_t tagBase = ((static_cast<uint32_t>(reinterpret_cast<uintptr_t>(decoderState)) + 0x118fu) >> 4) << 4;
    uint32_t addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bitstreamData));
    uint32_t tagPtr = tagBase;
    int32_t remaining = sizeBytes;
    while (remaining > 0) {
        const int32_t chunk = (0xfff40 < remaining) ? 0xfff40 : remaining;
        const int32_t qwc = ((chunk + 15 > -1) ? chunk + 15 : chunk + 30) >> 4;
        remaining -= chunk;
        const uint64_t id = (remaining != 0) ? 3u : 0u;  // DMAtag REF, then REFE on the last chunk
        *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(tagPtr)) =
            (static_cast<uint64_t>(addr & 0x0fffffffu) << 32) | (id << 28) | static_cast<uint32_t>(qwc);
        addr += static_cast<uint32_t>(chunk);
        tagPtr += 16;
    }
    // 402E683C..688C: FlushCache(0), DIntr, D4_TADR = tagBase & 0x0FFFFFFF, D4_QWC = 0, D4_CHCR = 0x105,
    // EIntr -- rule 4(a): the toIPU DMA kick; no IPU or DMAC on the host consumes the chain.
}

// Helper for sceMpegAddBs (0x402E67A0):
//   PS2: adds bitstream data to DMA chain, writes to VIF/GS registers.
//   PC: no-op -- no VIF/GS DMA on the host; no decoder library is linked either.
inline void sceMpegAddBsVif(uint8_t* decoderState, uint8_t* bsData, int32_t alignedSize) {
    // PS2: builds VIF DMA chain, writes to REG_GS_*, REG_VIF1_*
    // PC: no-op; no decoder is linked.
    (void)decoderState;
    (void)bsData;
    (void)alignedSize;
}

inline void sceIpuRestartDMA(uint8_t* dmaState);

// Exact port of mpegBitstreamNoop (RETAIL MANAGER 0x402F4BA0)
// Name invented: not in the binary
// Copies a decoded picture into the output buffer one macroblock row at a time through the
// scratchpad (toSPR, then fromSPR); a field picture is copied as two interleaved halves.
inline void mpegBitstreamNoop(int mpegCtx, uint32_t* bitstreamState) {
    namespace ipu = ::kernel::ipu;
    uint8_t* const state = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegCtx)));
    auto cell = [state](uint32_t off) -> int32_t { return *reinterpret_cast<int32_t*>(state + off); };
    const int32_t* const desc = reinterpret_cast<const int32_t*>(bitstreamState);
    uint32_t src = static_cast<uint32_t>(desc[0]) & 0x0FFFFFFFu;
    uint32_t dst = static_cast<uint32_t>(cell(0xEC)) & 0x0FFFFFFFu;
    int32_t rowBytes, dstStride, fields;
    const int32_t width = cell(0xF4);
    if (cell(0x184) != 3 && width != 0) {
        dstStride = (width >> 4) * 192;
        rowBytes = (desc[4] >> 1) * 384;
        fields = 2;
    } else {
        rowBytes = desc[4] * 384;
        dstStride = width != 0 ? (width >> 4) * 384 : rowBytes;
        fields = 1;
    }
    const uint32_t qwc = static_cast<uint32_t>(rowBytes >> 4);
    for (int32_t f = 0; f < fields; ++f) {
        uint32_t d = dst;
        for (int32_t row = 0; row < desc[3]; ++row) {
            int32_t was = DIntr();
            ipu::mmioWrite32(0x1000D480u, 0);
            ipu::mmioWrite32(0x1000D410u, src);
            ipu::mmioWrite32(0x1000D420u, qwc);
            ipu::mmioWrite32(0x1000D400u, 0x101);
            if (was != 0)
                EIntr();
            src += static_cast<uint32_t>(rowBytes);
            while ((ipu::mmioRead32(0x1000D400u) & 0x100u) != 0) {
            }
            was = DIntr();
            ipu::mmioWrite32(0x1000D080u, 0);
            ipu::mmioWrite32(0x1000D010u, d);
            ipu::mmioWrite32(0x1000D020u, qwc);
            ipu::mmioWrite32(0x1000D000u, 0x100);
            if (was != 0)
                EIntr();
            while ((ipu::mmioRead32(0x1000D000u) & 0x100u) != 0) {
            }
            while (ipu::mmioRead32(0x1000D020u) != 0) {
            }
            d += static_cast<uint32_t>(dstStride);
        }
        dst += static_cast<uint32_t>(cell(0xF8) * 192);
    }
}

inline int32_t _sceMpegFlushBuf(int32_t mpegObj, int32_t nbits);  // MANAGER 0x402FB710

// Exact port of waitIpuBitPointer (RETAIL MANAGER 0x402FDA78)
// Name invented: not in the binary
// Byte-aligns the IPU bit pointer.
inline void waitIpuBitPointer(void* mpegCtx) {
    uint8_t* const obj = static_cast<uint8_t*>(mpegCtx);
    ipuCheckDecodeReady(obj);
    const uint32_t skip = (0u - (::kernel::ipu::mmioRead32(0x10002020u) & 7u)) & 7u;
    if (skip != 0)
        _sceMpegFlushBuf(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), static_cast<int32_t>(skip));
}

inline void ipuSetFromIpuDmaChcr(uint32_t chcr);    // MANAGER 0x402FDCE8, mpeg/ipu_set_to_ipu_dma_chcr.h
inline void ipuSetToIpuDmaChcr(uint32_t chcr);      // MANAGER 0x402FDD60
inline void ipuSetToIpuDmaChcrCopy(uint32_t chcr);  // MANAGER 0x402FE078

// Exact port of sceIpuRestartDMA (RETAIL MANAGER 0x402FDEC0)
// Re-feeds the bits the IPU still held when sceIpuStopDMA ran: BCLR to the saved bit pointer, then
// toIPU rewound by the saved FIFO + internal-buffer quadwords.
inline void sceIpuRestartDMA(uint8_t* dmaState) {
    namespace ipu = ::kernel::ipu;
    const uint32_t* const env = reinterpret_cast<const uint32_t*>(dmaState);
    const uint32_t bp = env[7];
    const uint32_t held = ((bp >> 16) & 3u) + ((bp >> 8) & 0xFu);
    const uint32_t qwc = env[2] + held;
    const uint32_t madr = env[0] - (held << 4);
    if (env[4] != 0 && env[5] != 0) {
        ipu::mmioWrite32(0x1000B010u, env[4]);
        ipu::mmioWrite32(0x1000B020u, env[5]);
        ipuSetFromIpuDmaChcr(env[6] | 0x100u);
    }
    while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
    }
    ipu::mmioWrite32(0x10002000u, bp & 0x7Fu);
    while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
    }
    if (madr != 0 && qwc != 0) {
        ipu::mmioWrite32(0x1000B410u, madr);
        ipu::mmioWrite32(0x1000B430u, env[1]);
        ipu::mmioWrite32(0x1000B420u, qwc);
        ipuSetToIpuDmaChcr(env[3] | 0x100u);
    }
}

}  // namespace manager

namespace manager {

// Exact port of sceIpuStopDMA (RETAIL MANAGER 0x402FDDD8)
// Stops toIPU, waits for the output FIFO to drain, stops fromIPU and saves both channels and the
// IPU's bit pointer for sceIpuRestartDMA.
inline void sceIpuStopDMA(uint32_t* state) {
    namespace ipu = ::kernel::ipu;
    ipuSetToIpuDmaChcr(1);
    state[0] = ipu::mmioRead32(0x1000B410u);
    state[1] = ipu::mmioRead32(0x1000B430u);
    state[2] = ipu::mmioRead32(0x1000B420u);
    state[3] = ipu::mmioRead32(0x1000B400u);
    while ((ipu::mmioRead32(0x10002010u) & 0xF0u) != 0) {
    }
    ipuSetFromIpuDmaChcr(0);
    state[4] = ipu::mmioRead32(0x1000B010u);
    state[5] = ipu::mmioRead32(0x1000B020u);
    state[6] = ipu::mmioRead32(0x1000B000u);
    state[7] = ipu::mmioRead32(0x10002020u);
    state[8] = ipu::mmioRead32(0x10002010u);
}

// Exact port of sceIpuSync (RETAIL MANAGER 0x402FE010)
inline int32_t sceIpuSync(int32_t mode) {
    if (mode == 0) {
        while (static_cast<int32_t>(::kernel::ipu::mmioRead32(0x10002010u)) < 0) {
        }
        return 0;
    }
    if (mode == 1)
        return static_cast<int32_t>(::kernel::ipu::mmioRead32(0x10002010u) >> 31);
    return 0;
}

// Exact port of sceIpuInit (RETAIL MANAGER 0x402FE0F0)
// Resets the IPU and loads the library's default intra/non-intra matrices, VQ CLUT and thresholds
// through the IPUin FIFO.
inline void sceIpuInit() {
    namespace ipu = ::kernel::ipu;
    auto waitIdle = [] {
        while (static_cast<int32_t>(ipu::mmioRead32(0x10002010u)) < 0) {
        }
    };
    auto push = [](uint32_t src) {
        ipu::mmioWrite128(0x10007010u, reinterpret_cast<const void*>(static_cast<uintptr_t>(src)));
    };
    ipuSetToIpuDmaChcrCopy(1);
    ipu::mmioWrite32(0x10002010u, 0x40000000u);
    waitIdle();
    ipu::mmioWrite32(0x10002000u, 0);
    waitIdle();
    push(cell::manager::ipuInitIntraQuantMatrix);
    push(cell::manager::ipuInitIntraQuantMatrixQ1);
    push(cell::manager::ipuInitIntraQuantMatrixQ2);
    push(cell::manager::ipuInitIntraQuantMatrixQ3);
    push(cell::manager::ipuInitNonIntraQuantQword);
    push(cell::manager::ipuInitNonIntraQuantQword);
    push(cell::manager::ipuInitNonIntraQuantQword);
    push(cell::manager::ipuInitNonIntraQuantQword);
    ipu::mmioWrite32(0x10002000u, 0x50000000u);
    waitIdle();
    ipu::mmioWrite32(0x10002000u, 0x58000000u);
    waitIdle();
    push(cell::manager::ipuInitVqClut);
    push(cell::manager::ipuInitVqClutQ1);
    ipu::mmioWrite32(0x10002000u, 0x60000000u);
    waitIdle();
    ipu::mmioWrite32(0x10002000u, 0x90000000u);
    waitIdle();
    ipu::mmioWrite32(0x10002010u, 0x40000000u);
    waitIdle();
    ipu::mmioWrite32(0x10002000u, 0);
    waitIdle();
}

// Exact port of sceMpegInit (RETAIL MANAGER 0x402F4448)
inline int32_t sceMpegInit() {
    namespace ipu = ::kernel::ipu;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B000u, ipu::mmioRead32(0x1000B000u) & 0xFFFFFEFFu);
    ipu::mmioWrite32(0x1000B400u, ipu::mmioRead32(0x1000B400u) & 0xFFFFFEFFu);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
    ipu::mmioWrite32(0x1000B020u, 0);
    ipu::mmioWrite32(0x1000B420u, 0);
    sceIpuInit();
    return 1;
}

}  // namespace manager (continued from above)

#include "../mpeg/sce_mpeg_core.h"
#include "mpeg_start.h"

#include "../../kernel/math/libm.h"
#include "sce_mpeg_decoder_api.h"
#include "sce_mpeg_demux_pss.h"
// === end transitional wrapper ===
