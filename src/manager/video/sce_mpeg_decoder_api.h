#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of sceMpegClearRefBuff (PREVIEW MANAGER 0x402e7538):
// UPGRADED: mods -- sceMpegClearRefBuff is hookable
inline int32_t sceMpegClearRefBuff(int32_t mpegCtx) {
    AOM_MOD_HOOK(sceMpegClearRefBuff, mpegCtx);
    int32_t decoder = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
    int32_t offsets[] = {0x1c8, 0x1d8, 0x1e8, 0x1cc, 0x1dc, 0x1ec};
    for (int32_t off : offsets) {
        int32_t ptr = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(decoder + off));
        if (ptr != 0)
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(ptr + 0x28)) = 0;
    }
    return 1;
}

inline int64_t mpegDecodePictureLoop(uint8_t* decoderState);

// Exact port of sceMpegGetPicture (PREVIEW MANAGER 0x402E7208):
// UPGRADED: mods -- sceMpegGetPicture is hookable
inline int32_t sceMpegGetPicture(void* mpeg, uint32_t buffer_addr, uint32_t mode) {
    AOM_MOD_HOOK(sceMpegGetPicture, mpeg, buffer_addr, mode);
    uint8_t* base = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137220 lw
        *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(mpeg) + 0x40)));

    // Mask buffer address to 28-bit and set DMA flag
    uint32_t masked_addr = (buffer_addr & 0x0fffffff) | 0x20000000;

    *reinterpret_cast<int32_t*>(base + 0xc4) = 1;
    *reinterpret_cast<uint32_t*>(base + 0xec) = masked_addr;
    *reinterpret_cast<uint32_t*>(base + 0xf8) = mode;
    *reinterpret_cast<int32_t*>(base + 0xf0) = 0;
    *reinterpret_cast<int32_t*>(base + 0xf4) = 0;

    return static_cast<int32_t>(mpegDecodePictureLoop(reinterpret_cast<uint8_t*>(mpeg)));
}

inline int32_t sceIpuSync(int32_t mode);  // MANAGER 0x402FE010, video/mpeg_backend.h

// Exact port of sceMpegDecoderApiInit (RETAIL MANAGER 0x402F3BD8)
// Name invented: not in the binary
// UPGRADED: mods -- sceMpegDecoderApiInit is hookable
// Stops fromIPU, toIPU and toSPR, clears their counts and resets the IPU.
inline void sceMpegDecoderApiInit(uint8_t* state) {
    AOM_MOD_HOOK(sceMpegDecoderApiInit, state);
    namespace ipu = ::kernel::ipu;
    *reinterpret_cast<int32_t*>(state + 0x828) = 1;
    *reinterpret_cast<int32_t*>(state + 0x1c0) = 0;
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B000u, 0);
    ipu::mmioWrite32(0x1000B400u, 0);
    ipu::mmioWrite32(0x1000D400u, 0);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
    ipu::mmioWrite32(0x1000B020u, 0);
    ipu::mmioWrite32(0x1000B420u, 0);
    ipu::mmioWrite32(0x1000D420u, 0);
    ipu::mmioWrite32(0x10002010u, 0x40000000u);
    sceIpuSync(0);
}

// Exact port of sceMpegReset (PREVIEW MANAGER 0x402E72A8)
// UPGRADED: mods -- sceMpegReset is hookable
inline int32_t sceMpegReset(uint8_t* mpegObj) {
    AOM_MOD_HOOK(sceMpegReset, mpegObj);
    uint8_t* state = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 401372bc lw s0,64(v0)
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    *reinterpret_cast<int32_t*>(state + 0x878) = 0;    // 401372c0
    *reinterpret_cast<int32_t*>(state + 0x000) = 0;    // 401372c8
    *reinterpret_cast<int32_t*>(state + 0x004) = 0;    // 401372cc
    *reinterpret_cast<int32_t*>(state + 0x008) = 0;    // 401372d0
    *reinterpret_cast<int32_t*>(mpegObj + 0x008) = 0;  // 401372d4 sw zero,8(v0)
    *reinterpret_cast<int32_t*>(state + 0x0c0) = 0;    // 401372d8
    *reinterpret_cast<int32_t*>(state + 0x098) = -1;   // 401372e0 (delay slot)
    sceMpegDecoderApiInit(state);                      // 401372dc
    *reinterpret_cast<int32_t*>(state + 0x858) = 0;    // 401372e4
    *reinterpret_cast<int32_t*>(state + 0x128) = 0;    // 401372ec
    // MP1 on until a sequence extension says MPEG-2.
    ::kernel::ipu::mmioWrite32(0x10002010u, (::kernel::ipu::mmioRead32(0x10002010u) & 0xFF7FFFFFu) | 0x00800000u);
    return 1;
}

extern "C" int64_t aomcc_mpeg_execCallback(uint32_t ps2CodeWord, uint32_t mpegCtx);  // link_bridges.h

// Exact port of _sceMpegDispatchMpegCallback (PREVIEW MANAGER 0x402E7400):
// UPGRADED: mods -- _sceMpegDispatchMpegCallback is hookable
//   Dispatches callbackTable[0] through the MPEG callback table at context+0x40.
inline int64_t _sceMpegDispatchMpegCallback(int32_t mpegCtx, int32_t* callbackTable) {
    AOM_MOD_HOOK(_sceMpegDispatchMpegCallback, mpegCtx, callbackTable);
    if (mpegCtx == 0) {
        return 0;
    }
    int32_t table = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
    if (table == 0) {
        return 0;
    }
    int32_t type = callbackTable[0];
    const uint32_t callbackAddr =
        *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(table + type * 0xc + 0xc));
    if (callbackAddr == 0) {
        return 0;
    }
    return aomcc_mpeg_execCallback(callbackAddr, static_cast<uint32_t>(mpegCtx));
}

// Exact port of _sceMpegSetPtm (PREVIEW MANAGER 0x402E7670)
// UPGRADED: mods -- _sceMpegSetPtm is hookable
inline int32_t _sceMpegSetPtm(int32_t mpegCtx, int64_t ptm) {
    AOM_MOD_HOOK(_sceMpegSetPtm, mpegCtx, ptm);
    int32_t state = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x40));
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(state + 0x108)) = 1;
    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<uint32_t>(state + 0x100)) = ptm;
    return 1;
}

// Exact port of _sceMpegAlalcInit (PREVIEW MANAGER 0x402E7758):
// UPGRADED: mods -- _sceMpegAlalcInit is hookable
inline void _sceMpegAlalcInit(int32_t allocCtx, int32_t base, int32_t limit) {
    AOM_MOD_HOOK(_sceMpegAlalcInit, allocCtx, base, limit);
    int32_t* ctx = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx));
    ctx[3] = base;
    ctx[1] = limit;
    ctx[0] = base;
    ctx[2] = base;
}

// Exact port of _sceMpegAlalcSetDynamic (PREVIEW MANAGER 0x402E7770):
// UPGRADED: mods -- _sceMpegAlalcSetDynamic is hookable
inline void _sceMpegAlalcSetDynamic(int32_t allocCtx) {
    AOM_MOD_HOOK(_sceMpegAlalcSetDynamic, allocCtx);
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx + 0xc)) =
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx + 8));
}

// Exact port of _sceMpegAlalcFree (PREVIEW MANAGER 0x402E7780):
// UPGRADED: mods -- _sceMpegAlalcFree is hookable
inline void _sceMpegAlalcFree(int32_t allocCtx) {
    AOM_MOD_HOOK(_sceMpegAlalcFree, allocCtx);
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx + 8)) =
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx + 0xc));
}

// Exact port of _sceMpegAlalcReset (PREVIEW MANAGER 0x402E7800):
// UPGRADED: mods -- _sceMpegAlalcReset is hookable
inline int32_t _sceMpegAlalcReset(int32_t allocCtx) {
    AOM_MOD_HOOK(_sceMpegAlalcReset, allocCtx);
    int32_t* ctx = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(allocCtx));
    return (ctx[0] + ctx[1]) - ctx[2];
}

// Exact port of sceMpegIsEnd (PREVIEW MANAGER 0x402e7328):
// UPGRADED: mods -- sceMpegIsEnd is hookable
inline int sceMpegIsEnd(uint8_t* mpegObj) {
    AOM_MOD_HOOK(sceMpegIsEnd, mpegObj);
    return *reinterpret_cast<int*>(static_cast<uintptr_t>(  // 40137328 lw v1,64(a0)
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));     // 40137330 lw v0,0(v1)
}

// Exact port of sceMpegIsRefBuffEmpty (PREVIEW MANAGER 0x402e7338):
// UPGRADED: mods -- sceMpegIsRefBuffEmpty is hookable
inline bool sceMpegIsRefBuffEmpty(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegIsRefBuffEmpty, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(
               static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 4)) == 0;
}

// Exact port of sceMpegSetDecodeMode (PREVIEW MANAGER 0x402e7348):
// UPGRADED: mods -- sceMpegSetDecodeMode is hookable
inline void sceMpegSetDecodeMode(int mpegCtx, int mode1, int mode2, int mode3) {
    AOM_MOD_HOOK(sceMpegSetDecodeMode, mpegCtx, mode1, mode2, mode3);
    int internal = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40));
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xa8)) = mode1;
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xac)) = mode2;
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xb0)) = mode3;
}

// Exact port of sceMpegGetDecodeMode (PREVIEW MANAGER 0x402e7360):
// UPGRADED: mods -- sceMpegGetDecodeMode is hookable
inline void sceMpegGetDecodeMode(int mpegCtx, int* mode1, int* mode2, int* mode3) {
    AOM_MOD_HOOK(sceMpegGetDecodeMode, mpegCtx, mode1, mode2, mode3);
    int internal = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40));
    *mode1 = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xa8));
    *mode2 = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xac));
    *mode3 = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0xb0));
}

// Exact port of sceMpegGetBuffType (PREVIEW MANAGER 0x402e73f0):
// UPGRADED: mods -- sceMpegGetBuffType is hookable
inline int sceMpegGetBuffType(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegGetBuffType, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(
        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 0x87c));
}

// Exact port of sceMpegSetDefaultPtsGap (PREVIEW MANAGER 0x402e75e0):
// UPGRADED: mods -- sceMpegSetDefaultPtsGap is hookable
inline int sceMpegSetDefaultPtsGap(int mpegCtx, int64_t gap) {
    AOM_MOD_HOOK(sceMpegSetDefaultPtsGap, mpegCtx, gap);
    int internal = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40));
    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<uint32_t>(internal + 0x90)) = gap;
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0x8c)) = 1;
    return 1;
}

// Exact port of sceMpegResetDefaultPtsGap (PREVIEW MANAGER 0x402E75F8):
// UPGRADED: mods -- sceMpegResetDefaultPtsGap is hookable
inline int sceMpegResetDefaultPtsGap(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegResetDefaultPtsGap, mpegCtx);
    int internal = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40));
    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<uint32_t>(internal + 0x90)) = 0;
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(internal + 0x8c)) = 0;
    return 1;
}

// Exact port of sceMpegSetImageBuff (PREVIEW MANAGER 0x402e7610):
// UPGRADED: mods -- sceMpegSetImageBuff is hookable
inline int sceMpegSetImageBuff(int mpegCtx, int imageBuff) {
    AOM_MOD_HOOK(sceMpegSetImageBuff, mpegCtx, imageBuff);
    *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(
        *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 0xec)) = imageBuff;
    return 1;
}

// Exact port of sceMpegDispWidth (PREVIEW MANAGER 0x402e7620):
// UPGRADED: mods -- sceMpegDispWidth is hookable
inline int sceMpegDispWidth(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegDispWidth, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(
        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 0xe0));
}

// Exact port of sceMpegDispHeight (PREVIEW MANAGER 0x402e7630):
// UPGRADED: mods -- sceMpegDispHeight is hookable
inline int sceMpegDispHeight(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegDispHeight, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(
        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 0xe4));
}

// Exact port of sceMpegDispCenterOffX (PREVIEW MANAGER 0x402e7640):
// UPGRADED: mods -- sceMpegDispCenterOffX is hookable
inline int sceMpegDispCenterOffX(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegDispCenterOffX, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 200;
}

// Exact port of sceMpegDispCenterOffY (PREVIEW MANAGER 0x402e7650):
// UPGRADED: mods -- sceMpegDispCenterOffY is hookable
inline int sceMpegDispCenterOffY(int mpegCtx) {
    AOM_MOD_HOOK(sceMpegDispCenterOffY, mpegCtx);
    return *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(mpegCtx + 0x40)) + 200;
}

// Exact port of sceMpegDelete (PREVIEW MANAGER 0x402E71C0):
// UPGRADED: mods -- sceMpegDelete is hookable
inline int32_t sceMpegDelete() {
    AOM_MOD_HOOK(sceMpegDelete);
    return 1;
}

// Exact port of sceMpegAddBs (PREVIEW MANAGER 0x402e71c8):
// UPGRADED: mods -- sceMpegAddBs is hookable
inline int32_t sceMpegAddBs(uint8_t* mpegObj, uint8_t* bitstreamData, int32_t sizeBytes) {
    AOM_MOD_HOOK(sceMpegAddBs, mpegObj, bitstreamData, sizeBytes);
    // Load decoder state pointer from mpegObj+0x40
    uint8_t* decoderState = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 401371e4 lw
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));

    // Round size up: add 19, align to 16-byte boundary
    int32_t sizePlus19 = sizeBytes + 19;
    int32_t sizePlus34 = sizeBytes + 34;

    // Select the smaller rounded size (clamp to avoid overflow)
    int32_t adjustedSize;
    if (sizePlus19 > -1) {
        adjustedSize = sizePlus19;
    } else {
        adjustedSize = sizePlus34;
    }

    // Align to 16-byte boundary: (size >> 4) << 4
    int32_t alignedSize = (adjustedSize >> 4) << 4;

    // Transfer bitstream to IPU
    mpeg_dma_transfer(decoderState, bitstreamData, alignedSize);

    return 1;  // success
}

inline int64_t mpegDecodePictureLoop(uint8_t* decoderState);

// Exact port of sceMpegGetPictureRAW8 (PREVIEW MANAGER 0x402E7250)
// UPGRADED: mods -- sceMpegGetPictureRAW8 is hookable
inline int32_t sceMpegGetPictureRAW8(uint8_t* mpegObj, uint32_t destBufferAddr, int32_t bufferSize) {
    AOM_MOD_HOOK(sceMpegGetPictureRAW8, mpegObj, destBufferAddr, bufferSize);
    uint8_t* state = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    *reinterpret_cast<int32_t*>(state + 0xf8) = bufferSize;
    *reinterpret_cast<uint32_t*>(state + 0xec) = (destBufferAddr & 0x0fffffff) | 0x20000000;
    *reinterpret_cast<int32_t*>(state + 0xf0) = 0;
    *reinterpret_cast<int32_t*>(state + 0xc4) = 0;
    *reinterpret_cast<int32_t*>(state + 0xf4) = 0;
    return static_cast<int32_t>(mpegDecodePictureLoop(mpegObj));
}

// Exact port of sceMpegGetPictureAbort (PREVIEW MANAGER 0x402e7298):
// UPGRADED: mods -- sceMpegGetPictureAbort is hookable
inline void sceMpegGetPictureAbort(uint8_t* mpegObj) {
    AOM_MOD_HOOK(sceMpegGetPictureAbort, mpegObj);
    // Same mpegObj+0x40 field as sceMpegGetPictureRAW8 above (`lw a3,64(a0)`, 4 bytes); was
    // read through an int32_t** (8 bytes).
    int32_t* decoderState =
        reinterpret_cast<int32_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    int32_t* abortFlag = reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(decoderState) + 0x878);
    *abortFlag = 1;
}

// Exact port of sceMpegSetBuffType (PREVIEW MANAGER 0x402e73b8):
// UPGRADED: mods -- sceMpegSetBuffType is hookable
inline int32_t sceMpegSetBuffType(uint8_t* mpegObj, int32_t buffType) {
    AOM_MOD_HOOK(sceMpegSetBuffType, mpegObj, buffType);
    // Load decoder state pointer from mpegObj+0x40
    uint8_t* decoderState = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 401373c8 lw
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));

    // Validate buffer type (must be 0 or 1)
    if (buffType >= 2) {
        return -1;
    }

    // Store buffer type in decoder state at +0x87c
    *reinterpret_cast<int32_t*>(decoderState + 0x87c) = buffType;

    // Configure IPU hardware and buffer addresses
    ipuConfigureBuffers(decoderState);

    return 1;  // success
}

// Exact port of sceMpegGetPictureRAW8xy (PREVIEW MANAGER 0x402E7590)
// UPGRADED: mods -- sceMpegGetPictureRAW8xy is hookable
inline int32_t sceMpegGetPictureRAW8xy(uint8_t* mpegObj, uint32_t destBufferAddr, int32_t blocksX, int32_t blocksY) {
    AOM_MOD_HOOK(sceMpegGetPictureRAW8xy, mpegObj, destBufferAddr, blocksX, blocksY);
    const int32_t product = blocksX * blocksY;                           // 4013759c mult t0,a2,a3
    uint8_t* state = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 401375ac lw v1,64(a0)
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    *reinterpret_cast<int32_t*>(state + 0xf4) = blocksY << 4;
    *reinterpret_cast<uint32_t*>(state + 0xec) = (destBufferAddr & 0x0fffffff) | 0x20000000;
    *reinterpret_cast<int32_t*>(state + 0xf8) = product;
    *reinterpret_cast<int32_t*>(state + 0xf0) = blocksX << 4;
    *reinterpret_cast<int32_t*>(state + 0xc4) = 0;
    return static_cast<int32_t>(mpegDecodePictureLoop(mpegObj));
}

// Exact port of sceMpegCreate (RETAIL MANAGER 0x402F38A0)
// UPGRADED: mods -- sceMpegCreate is hookable
// Lays the decoder state out in the caller's work buffer (state, then the allocator heap at +6560),
// installs the default stop/restart-DMA callbacks, configures the IPU buffers and resets.
inline int32_t sceMpegCreate(uint8_t* mpegObj, uint8_t* buffer, int32_t size) {
    AOM_MOD_HOOK(sceMpegCreate, mpegObj, buffer, size);
    std::memset(buffer, 0, static_cast<size_t>(size));
    const uint32_t buf = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buffer));
    const uint32_t state = ((buf + 3u) >> 2) << 2;
    const int32_t avail = size - static_cast<int32_t>(state - buf);
    if (avail < 6560) {
        _sceMpegError(static_cast<int32_t>(state), static_cast<int32_t>(cell::manager::mpegErrWorkAreaTooSmall));
        return 0;
    }
    uint8_t* const s = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(state));
    auto w = [s](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(s + off); };
    auto m = [mpegObj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    auto d = [](uint8_t* p, uint32_t off) -> int64_t& { return *reinterpret_cast<int64_t*>(p + off); };
    const int32_t heap = static_cast<int32_t>(state + 280u);
    m(0x40) = static_cast<int32_t>(state);
    _sceMpegAlalcInit(heap, static_cast<int32_t>(state + 6560u), avail - 6560);
    m(0) = 0;
    m(4) = 0;
    m(8) = 0;
    d(mpegObj, 16) = -1;
    d(mpegObj, 24) = -1;
    d(mpegObj, 32) = 0;
    d(mpegObj, 40) = -1;
    d(mpegObj, 48) = -1;
    d(mpegObj, 56) = 0;
    for (uint32_t off = 200; off <= 252; off += 4)
        w(off) = 0;
    w(264) = 0;
    w(12) = 0;
    w(24) = 0;
    w(60) = 0;
    w(72) = 0;
    w(84) = 0;
    d(s, 256) = -1;
    namespace nr = ::kernel::name_registry;
    w(36) = static_cast<int32_t>(nr::handleOf(nr::fn::manager::_sceMpegDefaultStopDMA));
    w(48) = static_cast<int32_t>(nr::handleOf(nr::fn::manager::_sceMpegDefaultRestartDMA));
    const int32_t table = _sceMpegAlalcAlloc(static_cast<int32_t>(state), heap, 2048, 8);
    w(100) = 0;
    w(268) = 0;
    w(272) = 0;
    w(276) = 0;
    w(140) = 0;
    d(s, 144) = 0;
    w(152) = -1;
    d(s, 160) = 0;
    w(156) = 0;
    w(192) = 0;
    w(168) = -1;
    w(172) = -1;
    w(176) = -1;
    w(2152) = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj));
    w(96) = table;
    w(196) = 1;
    ipuConfigureBuffers(s);
    sceMpegReset(mpegObj);
    sceMpegClearRefBuff(static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj)));
    w(456) = static_cast<int32_t>(state + 504u);
    w(460) = static_cast<int32_t>(state + 608u);
    w(468) = static_cast<int32_t>(state + 712u);
    w(472) = static_cast<int32_t>(state + 816u);
    w(476) = static_cast<int32_t>(state + 920u);
    w(484) = static_cast<int32_t>(state + 1024u);
    w(488) = static_cast<int32_t>(state + 1128u);
    w(492) = static_cast<int32_t>(state + 1232u);
    w(500) = static_cast<int32_t>(state + 1336u);
    _sceMpegAlalcSetDynamic(heap);
    w(2144) = -1;
    w(2140) = 0;
    w(2148) = 0;
    const int32_t misalign = static_cast<int32_t>(state & 0x3Cu);
    if (misalign != 0) {
        _sceMpegError1(static_cast<int32_t>(state), static_cast<int32_t>(cell::manager::mpegErrAlignment), misalign);
        return 0;
    }
    return 1;
}

}  // namespace manager
