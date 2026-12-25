#pragma once
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

inline void _sceMpegError(int32_t mpegCtx, int32_t message);
inline void _sceMpegError1(int32_t mpegCtx, int32_t fmt, int32_t arg);

// Exact port of _sceMpegDefaultStopDMA (PREVIEW MANAGER 0x402E7818)
// UPGRADED: mods -- _sceMpegDefaultStopDMA is hookable
inline int32_t _sceMpegDefaultStopDMA(int32_t mpegObj) {
    AOM_MOD_HOOK(_sceMpegDefaultStopDMA, mpegObj);
    const uint32_t stateBase = static_cast<uint32_t>(
        *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj) + 0x40u)));
    sceIpuStopDMA(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(stateBase + 0x68u)));
    return 1;
}

// Forward decl for _sceMpegDispatchMpegCallback (fully defined below)
int64_t _sceMpegDispatchMpegCallback(int32_t mpegCtx, int32_t* callbackTable);

// Exact port of _sceMpegErrorBdec (RETAIL MANAGER 0x402F8DC0)
// UPGRADED: mods -- _sceMpegErrorBdec is hookable
// Reports the BDEC error, resets the IPU between the stop/restart DMA callbacks and stops fromIPU.
inline void _sceMpegErrorBdec(int32_t mpegCtx) {
    AOM_MOD_HOOK(_sceMpegErrorBdec, mpegCtx);
    namespace ipu = ::kernel::ipu;
    _sceMpegError(mpegCtx, static_cast<int32_t>(cell::manager::mpegErrBdec));
    int32_t cb[1] = {2};
    _sceMpegDispatchMpegCallback(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x868)), cb);
    ipu::mmioWrite32(0x10002010u, 0x40000000u);
    cb[0] = 3;
    _sceMpegDispatchMpegCallback(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x868)), cb);
    const int32_t was = DIntr();
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) | 0x10000u);
    ipu::mmioWrite32(0x1000B000u, 0);
    ipu::mmioWrite32(0x1000F590u, ipu::mmioRead32(0x1000F520u) & 0xFFFEFFFFu);
    if (was != 0)
        EIntr();
    ipu::mmioWrite32(0x1000B020u, 0);
}

// Exact port of _sceMpegSetBrokenLink (PREVIEW MANAGER 0x402E7660):
//   Sets broken link flag in MPEG decoder state and returns old value.
//   Flag is at offset +0xfc in the decoder state object.
inline int32_t sceMpegSetBrokenLink(int32_t mpegObj, int32_t newValue) {
    int32_t* decoderState = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(  // 40137660 lw
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(mpegObj + 0x40))));
    int32_t oldValue = decoderState[0xfc / 4];
    decoderState[0xfc / 4] = newValue;
    return oldValue;
}

// Exact port of _sceMpegSetPtm (PREVIEW MANAGER 0x402E7670)
// 0x402E...

// Exact port of _sceMpegFlushBuf (RETAIL MANAGER 0x402FB710)
// UPGRADED: mods -- _sceMpegFlushBuf is hookable
// FDEC skipping `nbits` bits; the new 32-bit window comes back from IPU_CMD.
inline int32_t _sceMpegFlushBuf(int32_t mpegObj, int32_t nbits) {
    AOM_MOD_HOOK(_sceMpegFlushBuf, mpegObj, nbits);
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj)));
    auto cell = [obj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(obj + off); };
    waitIpuIdle(obj);
    const uint32_t cmd = static_cast<uint32_t>(nbits) | 0x40000000u;
    ::kernel::ipu::mmioWrite32(0x10002000u, cmd);
    const uint32_t cls = cmd & 0xF0000000u;
    cell(0x82C) = static_cast<int32_t>(cls);
    cell(0x828) = (cls == 0x20000000u || cls == 0x30000000u || cls == 0x40000000u) ? 0 : 1;
    const int32_t window = static_cast<int32_t>(_sceMpegWaitIpuIdle64(mpegObj));
    cell(0x84C) = 32;
    cell(0x848) = window;
    return window;
}

// Exact port of _sceMpegPeepBit (RETAIL MANAGER 0x402FB680)
// UPGRADED: mods -- _sceMpegPeepBit is hookable
// The top `nbits` bits of the 32-bit window, refilled by a FDEC first when it holds fewer.
inline int32_t _sceMpegPeepBit(int32_t mpegObj, int32_t nbits) {
    AOM_MOD_HOOK(_sceMpegPeepBit, mpegObj, nbits);
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj)));
    auto cell = [obj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(obj + off); };
    if (cell(0x828) != 0 || cell(0x84C) < nbits) {
        waitIpuIdle(obj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x40000000u);
        cell(0x828) = 0;
        cell(0x82C) = static_cast<int32_t>(0x40000000u);
        cell(0x848) = static_cast<int32_t>(_sceMpegWaitIpuIdle64(mpegObj));
        cell(0x84C) = 32;
    }
    const uint32_t window = static_cast<uint32_t>(cell(0x848));
    return static_cast<int32_t>(window >> ((0u - static_cast<uint32_t>(nbits)) & 31u));
}

// The callees whose bodies arrive later in the TU or in another header, all namespace-scope and
// `inline` to match their definitions (variant C/E of the declaration-identity table).
inline void _sceMpegStopIpuDma();                                              // MANAGER 0x402EB9E8, below
inline int32_t _sceMpegDispatchMpegCbNodata(int32_t mpegCtx);                  // MANAGER 0x402E7478
inline int32_t mpegDecodeSliceMacroblocks(uint8_t* mpegObj, int32_t mbCount);  // MANAGER 0x402ECFB8
inline void mpegMotionCompensate(uint8_t* base, int32_t frameIdx);             // MANAGER 0x402ECB58

// Exact port of _sceMpegPictureData0 (RETAIL MANAGER 0x402FA0A8)
// UPGRADED: mods -- _sceMpegPictureData0 is hookable
// Decodes the picture's slices, then waits out the last macroblock's fromIPU transfer (feeding toIPU
// as it runs dry), re-reads the bit window and runs the motion compensation of the final macroblock.
extern "C" inline int32_t _sceMpegPictureData0(uint8_t* mpegObj) {
    AOM_MOD_HOOK(_sceMpegPictureData0, mpegObj);
    namespace ipu = ::kernel::ipu;
    const int32_t objAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mpegObj));
    auto cell = [mpegObj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };

    cell(0x820) = 0;
    int32_t mbCount = cell(0x13C) * cell(0x140);
    cell(0x824) = 0;
    if ((cell(0x184) ^ 3) != 0)
        mbCount >>= 1;
    int32_t status;
    do {
        status = mpegDecodeSliceMacroblocks(mpegObj, mbCount);
    } while (status == 1 || status == 3);

    int32_t ok = 1;
    waitIpuIdle(mpegObj);
    waitIpuIdle(mpegObj);
    const int32_t v = [&]() -> int32_t {
        if (ipu::mmioRead32(0x1000B020u) != 0 && (ipu::mmioRead32(0x10002010u) & 0x4000u) == 0) {
            for (;;) {
                if (ipu::mmioRead32(0x1000B420u) == 0 && (ipu::mmioRead32(0x1000B400u) & 0x100u) == 0)
                    _sceMpegDispatchMpegCbNodata(cell(0x868));
                if (cell(0x878) != 0) {
                    _sceMpegStopIpuDma();
                    return 0;
                }
                if (ipu::mmioRead32(0x1000B020u) == 0 || (ipu::mmioRead32(0x10002010u) & 0x4000u) != 0)
                    break;
            }
        }
        {
            const uint32_t bp = ipu::mmioRead32(0x10002020u);
            const int64_t top = static_cast<int64_t>(ipu::mmioRead64(0x10002030u));
            cell(0x848) = static_cast<int32_t>(top);
            int32_t bitsLeft;
            if (top >= 0)
                bitsLeft = 32;
            else
                bitsLeft = (bp & 31u) != 0 ? 32 - static_cast<int32_t>(bp & 31u) : 0;
            cell(0x84C) = bitsLeft;
        }
        if ((ipu::mmioRead32(0x10002010u) & 0x4000u) != 0) {
            _sceMpegErrorBdec(objAddr);
            ok = 0;
        }
        return ok;
    }();

    if (v == 0) {
        if (cell(0x878) != 0)
            return 4;
        status = 2;
    }
    const int32_t result = (static_cast<uint32_t>(status) < 1u) ? 1 : 0;
    const int32_t statusMinus1 = status - 1;
    while (((ipu::mmioRead32(0x1000D400u) >> 8) & 1u) != 0) {
    }
    if (status == 0)
        mpegMotionCompensate(mpegObj, cell(0x820) == 0 ? 1 : 0);
    if (static_cast<uint32_t>(statusMinus1) < 2u)
        _sceMpegError(objAddr, static_cast<int32_t>(cell::manager::mpegErrSkipToNextPicture));
    return result;
}

// Forward declarations needed by _sceMpegSliceA0 and sceMpegGetPicture below
// (definitions follow later in this file)
// Binary-verified: waitIpuBitPointer takes 1 arg (a0 read at 0x40140758)
inline void waitIpuBitPointer(void* mpegCtx);
inline int32_t mpegDiscardBits32(int32_t* decoderState);  // MANAGER 0x402F0740, a tail-call thunk
inline int64_t mpegDecodePictureLoop(uint8_t* decoderState);
inline int32_t _sceMpegNextBit(uint8_t* mpegObj, int32_t count);  // MANAGER 0x402EE268
inline int32_t _sceMpegMbAddressIncrement(uint8_t* mpegObj);      // MANAGER 0x402EDE08
inline void mpegParseSequenceHeader(uint8_t* mpegObj);            // MANAGER 0x402EFAF0
inline void mpegParseGopHeader(uint8_t* mpegObj);                 // MANAGER 0x402EFDA0
inline void mpegParsePictureHeader(uint8_t* mpegObj);             // MANAGER 0x402EFE40
inline int32_t mpegDispatchVideoControl(uint8_t* mpegObj, int32_t rangeStart,
                                        int32_t rangeEnd);  // MANAGER 0x402E74F0
int32_t _sceMpegFlush(int32_t mpegCtx);                     // MANAGER 0x402E81D8

// Exact port of _sceMpegSliceA0 (RETAIL MANAGER 0x402FC968)
// UPGRADED: mods -- _sceMpegSliceA0 is hookable
inline int32_t _sceMpegSliceA0(int32_t mpegCtx, int32_t unusedMbCount, int32_t* mbAddrOut, int32_t* mbLeftOut,
                               int32_t* mvOut) {
    AOM_MOD_HOOK(_sceMpegSliceA0, mpegCtx, unusedMbCount, mbAddrOut, mbLeftOut, mvOut);
    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegCtx)));

    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 300)) = 0;  // 402EF664

    waitIpuBitPointer(reinterpret_cast<void*>(static_cast<uintptr_t>(mpegCtx)));

    // 402EF670 jumps straight to the peek, so the discard runs only on re-entry.
    int32_t startPrefix;
    for (;;) {
        startPrefix = _sceMpegPeepBit(mpegCtx, 24);  // 402EF684/0688
        if (startPrefix == 1) {                      // 402EF68C
            break;
        }
        if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x878)) != 0) {  // 402EF694/0698
            break;
        }
        _sceMpegFlushBuf(mpegCtx, 8);  // 402EF678/067C
    }

    const uint32_t startCode = static_cast<uint32_t>(_sceMpegPeepBit(mpegCtx, 32));  // 402EF6A0/06A4

    // 402EF6AC `addiu v0,s2,-257` + 402EF6B0 `sltiu v0,v0,175` -- slice_start_code 0x101..0x1AF.
    if (startCode - 0x101u < 0xAFu) {  // 402EF6B4
        mpegDiscardBits32(
            reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegCtx))));  // 402EF6D4

        // quantiser_scale_code, 5 bits.
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x1c4)) =
            _sceMpegNextBit(obj, 5);  // 402EF6E0/06E4/06E8

        if (_sceMpegNextBit(obj, 1) != 0) {         // 402EF6F0/06F8
            _sceMpegNextBit(obj, 1);                // 402EF700 (result unused)
            _sceMpegFlushBuf(mpegCtx, 7);           // 402EF70C/0710
            while (_sceMpegNextBit(obj, 1) != 0) {  // 402EF72C/0734
                _sceMpegFlushBuf(mpegCtx, 8);       // 402EF720/0724
            }
        }

        const int32_t mbAddrInc = _sceMpegMbAddressIncrement(obj);  // 402EF73C
        *mbLeftOut = mbAddrInc;                                     // 402EF748

        if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 300)) == 0) {  // 402EF74C/0750
            // 402EF770/0774 (s2 & 0xFF) - 1, 402EF77C mult, 402EF784/0788 + mbAddrInc - 1.
            const int32_t sliceIndex = static_cast<int32_t>(startCode & 0xFFu) - 1;
            const int32_t mbRowWidth = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x13c));
            *mbAddrOut = sliceIndex * mbRowWidth + mbAddrInc - 1;                            // 402EF78C
            *mbLeftOut = 1;                                                                  // 402EF790
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0x1c0)) = 1;  // 402EF794

            for (int i = 0; i < 8; i++) {  // 402EF798..07B4
                mvOut[i] = 0;
            }
            return 0;  // 402EF780
        } else {
            _sceMpegError(mpegCtx, static_cast<std::int32_t>(cell::manager::mpegErrSliceA0));  // 402EF75C/0760
            return 1;                                                                          // 402EF768
        }
    } else {
        _sceMpegError1(mpegCtx, static_cast<std::int32_t>(cell::manager::mpegErrSliceStartCode),
                       static_cast<int32_t>(startCode));  // 402EF6C4
        return 2;                                         // 402EF6D0
    }
}

// Exact port of sceMpegAddCallback (PREVIEW MANAGER 0x402E7380), from
// UPGRADED: mods -- sceMpegAddCallback is hookable
inline uint32_t sceMpegAddCallback(uint8_t* mpegObj, int32_t index, uint32_t callback, uint32_t param) {
    AOM_MOD_HOOK(sceMpegAddCallback, mpegObj, index, callback, param);
    uint8_t* base = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137384 lw t0,64(a0)
        *reinterpret_cast<uint32_t*>(mpegObj + 0x40)));
    uint8_t* entry = base + index * 12;
    uint32_t old = *reinterpret_cast<uint32_t*>(entry + 0xc);
    *reinterpret_cast<uint32_t*>(entry + 0xc) = callback;
    *reinterpret_cast<uint32_t*>(entry + 0x10) = param;
    // 401373b0 `sw v1,20(t0)` — 4 bytes, value = caller's gp (host has no gp; see above).
    *reinterpret_cast<uint32_t*>(entry + 0x14) = 0;
    return old;
}

// Exact port of _sceMpegDefaultRestartDMA (PREVIEW MANAGER 0x402e7840):
// UPGRADED: mods -- _sceMpegDefaultRestartDMA is hookable
//   Calls sceIpuRestartDMA with obj[0x40]+0x68, returns 1.
inline int _sceMpegDefaultRestartDMA(uint8_t* obj) {
    AOM_MOD_HOOK(_sceMpegDefaultRestartDMA, obj);
    uint8_t* field40 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137848 lw a0,64(a0)
        *reinterpret_cast<uint32_t*>(obj + 0x40)));
    sceIpuRestartDMA(field40 + 0x68);
    return 1;
}

// Exact port of _sceMpegNextHeader (RETAIL MANAGER 0x402FD918)
// UPGRADED: mods -- _sceMpegNextHeader is hookable
inline int64_t _sceMpegNextHeader(int32_t* decoderState) {
    AOM_MOD_HOOK(_sceMpegNextHeader, decoderState);
    uint8_t* const obj = reinterpret_cast<uint8_t*>(decoderState);
    const int32_t objAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));

    for (;;) {
        if (*reinterpret_cast<int32_t*>(obj + 2168) != 0) {  // 402F062C/0630
            return -1;                                       // 402F0634 delay slot
        }
        waitIpuBitPointer(obj);

        // 402F0644 jumps straight to the peek, so the discard below runs only on re-entry.
        for (;;) {
            if (_sceMpegPeepBit(objAddr, 24) == 1) {  // 402F065C/0664
                break;
            }
            if (*reinterpret_cast<int32_t*>(obj + 2168) != 0) {  // 402F066C/0670
                break;                                           // falls into the 32-bit read too
            }
            _sceMpegFlushBuf(objAddr, 8);  // 402F0650/0654
        }

        const int32_t code = _sceMpegNextBit(obj, 32);  // 402F0678/067C
        if (code == 435) {                              // 402F0684
            mpegParseSequenceHeader(obj);               // 402F06BC
            continue;                                   // 402F06C4
        }
        // 402F0688 `sltiu v0,v1,436` -- an UNSIGNED compare, computed in the delay slot above.
        if (static_cast<uint32_t>(code) < 436u) {  // 402F068C
            if (code != 256) {                     // 402F0694
                continue;                          // 402F069C
            }
            mpegParsePictureHeader(obj);  // 402F06DC

            // 0x402F06EC/06F0/06F8 fill the caller-visible block at sp+0/+16/+8 -- sp+4 and
            // sp+20 are left as they were, so this array is deliberately NOT initialised.
            alignas(8) uint8_t frame[24];
            *reinterpret_cast<int32_t*>(frame + 0) = 5;                            // 402F06EC sw s6,0(sp)
            *reinterpret_cast<int64_t*>(frame + 16) = -1;                          // 402F06F0 sd s2,16(sp)
            *reinterpret_cast<int64_t*>(frame + 8) = -1;                           // 402F06F8 sd s2,8(sp), delay slot
            _sceMpegDispatchMpegCallback(*reinterpret_cast<int32_t*>(obj + 2152),  // 402F06E4
                                         reinterpret_cast<int32_t*>(frame));       // 402F06E8/06F4
            *reinterpret_cast<int64_t*>(obj + 2112) = *reinterpret_cast<int64_t*>(frame + 16);  // 402F06FC/0704
            *reinterpret_cast<int64_t*>(obj + 2104) = *reinterpret_cast<int64_t*>(frame + 8);   // 402F0700/0708
            return *reinterpret_cast<int32_t*>(obj + 352);                                      // 402F070C
        }
        if (code == 439) {  // 402F06A4
            return 0;       // 402F06A8
        }
        if (code == 440) {            // 402F06AC
            mpegParseGopHeader(obj);  // 402F06CC
        }
        // 402F06B4 / 402F06D4 -- both arms re-enter at 0x402F0630.
    }
}

// Exact port of mpegDecodePictureLoop (PREVIEW MANAGER 0x402E6968)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDecodePictureLoop is hookable
inline int64_t mpegDecodePictureLoop(uint8_t* decoderState) {
    AOM_MOD_HOOK(mpegDecodePictureLoop, decoderState);
    const uint32_t decoderAddr =  // 40136988/8c lw s0,64(s1)
        *reinterpret_cast<const uint32_t*>(decoderState + 0x40);

    // 40136990/94/98/9c -- picture buffer must be 64-byte aligned; the check clears +0x0
    // unconditionally (delay slot) regardless of which way the branch goes.
    const int32_t pictureBufAddr = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xEC);
    const bool misaligned = (pictureBufAddr & 0x3F) != 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x0) = 0;
    if (misaligned) {
        // a2 is never rewritten between the andi at 40136994 and this call, so it is
        // forwarded (not dead): "image buffer needs to be aligned to 64byte boundary(0x%08x)".
        _sceMpegError1(static_cast<int32_t>(decoderAddr),
                       static_cast<std::int32_t>(cell::manager::mpegErrImageBufAlign), pictureBufAddr);  // 401369a8
        return -1;                                                                                       // 401369b4
    }

    if (*::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x878) != 0) {  // 401369b8/bc
        std::fprintf(stderr, "%s",                                       // 401369c4 jal scePrintf
                     "Need to re-setup libipu since sceMpegGetPicture was aborted\n");
        return -1;  // 401369d0
    }
    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x834) = 0;  // 401369e4

    int32_t code = 1;        // s2
    int32_t lastResult = 0;  // s3
    int32_t v0 = -1;         // mirrors register v0 across the loop head / sentinel check

    for (;;) {  // 401369f0
        if (lastResult != v0) {
            bool refetch;
            do {  // 401369f8
                v0 = static_cast<int32_t>(_sceMpegNextHeader(::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr)));
                code = v0;       // 40136a00
                if (code < 0) {  // 40136a04
                    return -1;   // 40136a08
                }
                refetch = false;
                if (code != 0) {                                                                        // 40136a0c
                    const int32_t kind = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x184);       // 40136a14
                    const int32_t targetKind = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xE8);  // 40136a18
                    if (kind != targetKind) {                                                           // 40136a1c
                        refetch = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x858) != 0;         // 40136a24/28
                    }
                }
            } while (refetch);
        }

        // 40136a30 -- code < 5 is the same expression every predecessor above already computed
        // in its own delay slot; recomputing it here is equivalent (code is unchanged since).
        if (static_cast<uint32_t>(code) < 5u) {
            switch (code) {  // 40136a38..48 jr a0
            case 0:
                _sceMpegFlush(static_cast<int32_t>(  // 40136a50
                    reinterpret_cast<intptr_t>(decoderState)));
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x0) = 1;  // 40136a60
                break;
            case 1: {
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xBC) = 0;  // 40136a64
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB8) = 0;  // 40136a6c
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB4) = 0;  // 40136a74
                const int32_t rangeEnd =
                    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xA8);        // 40136a7c, before call
                lastResult = mpegDispatchVideoControl(decoderState, 0, rangeEnd);  // 40136a78/84
                // +0xB4 reloaded AFTER the call (40136a80 lw v1,180(s0)), not reused from above --
                // the callee is handed decoderState, not the sub-pointer, but re-derives the same one.
                const int32_t counter = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB4);
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB4) = counter + 1;  // 40136a88/90
                break;
            }
            case 2: {
                const int32_t rangeStart =
                    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB8);  // 40136a94, before call
                const int32_t rangeEnd =
                    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xAC);                 // 40136aa0, before call
                lastResult = mpegDispatchVideoControl(decoderState, rangeStart, rangeEnd);  // 40136a9c/a8
                const int32_t counter = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB8);  // 40136aa4, after call
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB8) = counter + 1;            // 40136aac/b4
                break;
            }
            case 3:
            case 4: {
                const int32_t rangeStart =
                    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xBC);  // 40136ab8, before call
                const int32_t rangeEnd =
                    *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xB0);                 // 40136ac4, before call
                lastResult = mpegDispatchVideoControl(decoderState, rangeStart, rangeEnd);  // 40136ac0/cc
                const int32_t counter = *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xBC);  // 40136ac8, after call
                *::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0xBC) = counter + 1;            // 40136ad0/d4
                break;
            }
            default:
                break;
            }
        }

        // 40136ad8 -- loop-continue check, also the case-body fallthrough target.
        if (*::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x878) != 0) {  // 40136adc
            std::fprintf(stderr, "%s", "sceMpegGetPicture is aborted\n");    // 401369d4 jal scePrintf
            return -1;                                                       // 401369dc
        }
        if (*::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x834) != 0) {  // 40136ae8
            return 1;                                                        // 40136aec
        }
        if (*::kernel::ps2mem::ps2ptr<int32_t>(decoderAddr + 0x0) != 0) {  // 40136af4
            return 1;                                                      // 40136afc
        }
        v0 = -1;  // 40136af8
    }
}

// Exact port of mpegDiscardBits32 (PREVIEW MANAGER 0x402F0740)
// Name invented: not in the binary
// UPGRADED: mods -- mpegDiscardBits32 is hookable
// a two-word THUNK, NOT rule 4(a).
inline int32_t mpegDiscardBits32(int32_t* decoderState) {
    AOM_MOD_HOOK(mpegDiscardBits32, decoderState);
    return _sceMpegFlushBuf(static_cast<int32_t>(reinterpret_cast<uintptr_t>(decoderState)), 32);
}

void frameDescriptorProcess(int64_t mpegCtx, int64_t frameRecAddr);
void frameRenderStateSetup(int64_t mpegCtx, int64_t fieldRecA, int64_t fieldRecB);
// _sceMpegError's real ABI is `_sceMpegError(int32_t mpegCtx, int32_t message)`, forward-declared
// at line 70 in this same namespace and defined at 0x402EBB50 further down this file.  Do not
// re-declare it as `(int64_t, uint32_t)`: that shape resolves to no definition in the tree.

// Exact port of _sceMpegFlush (PREVIEW MANAGER 0x402E81D8)
// UPGRADED: mods -- _sceMpegFlush is hookable
inline int32_t _sceMpegFlush(int32_t mpegObj) {
    AOM_MOD_HOOK(_sceMpegFlush, mpegObj);
    // 401381f8, in the delay slot of the first early-exit branch, so it always runs.
    int32_t returnReg = 0;

    const int32_t ctx =
        *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj) + 0x40u));
    const uintptr_t ctxp = static_cast<uintptr_t>(static_cast<uint32_t>(ctx));
    const uintptr_t objp = static_cast<uintptr_t>(static_cast<uint32_t>(mpegObj));

    // 401381f0 / 401381fc -- both early exits return a0, which is still 0.
    if (*reinterpret_cast<const int32_t*>(ctxp + 0x04u) != 0 && *reinterpret_cast<const int32_t*>(ctxp + 0x08u) != 0) {
        int32_t bitPos;  // v0 at 0x40138268 -- reloaded on every one of the three arms

        if (*reinterpret_cast<const int32_t*>(ctxp + 0x130u) != 0) {
            _sceMpegError(ctx, static_cast<int32_t>(cell::manager::mpegErrSecondFieldMissing));
            bitPos = *reinterpret_cast<const int32_t*>(ctxp + 0x128u);  // 40138228
        } else if (*reinterpret_cast<const int32_t*>(ctxp + 0x184u) == 3) {
            frameDescriptorProcess(static_cast<int64_t>(ctx),
                                   static_cast<int64_t>(*reinterpret_cast<const int32_t*>(ctxp + 0x1CCu)));
            bitPos = *reinterpret_cast<const int32_t*>(ctxp + 0x128u);  // 40138250
        } else {
            frameRenderStateSetup(static_cast<int64_t>(ctx),
                                  static_cast<int64_t>(*reinterpret_cast<const int32_t*>(ctxp + 0x1DCu)),
                                  static_cast<int64_t>(*reinterpret_cast<const int32_t*>(ctxp + 0x1ECu)));
            bitPos = *reinterpret_cast<const int32_t*>(ctxp + 0x128u);  // 40138264
        }

        returnReg = 1;                                                 // 40138268
        *reinterpret_cast<int32_t*>(ctxp + 0x130u) = 0;                // 40138270
        *reinterpret_cast<int32_t*>(objp + 0x08u) =                    // 40138278
            bitPos - *reinterpret_cast<const int32_t*>(ctxp + 0xC0u);  // 4013826c/40138274
        *reinterpret_cast<int32_t*>(ctxp + 0x04u) = 0;                 // 4013827c
    }

    return returnReg;  // 40138284 / 40138290
}

// Exact port of _sceMpegError (PREVIEW MANAGER 0x402EBB50):
// UPGRADED: mods -- _sceMpegError is hookable
inline void _sceMpegError(int32_t mpegCtx, int32_t message) {
    AOM_MOD_HOOK(_sceMpegError, mpegCtx, message);
    // 4013bb58 `lw v1,2152(a0)` — unconditional, precedes the a0==0 test; route sub-64KB
    // through the low-RAM shadow so mpegCtx==0 reads benign zero instead of faulting.
    const uint32_t ctxHandlerAddr = static_cast<uint32_t>(mpegCtx) + 0x868u;
    int32_t callbackCtx = *::kernel::ps2mem::ps2ptr<int32_t>(ctxHandlerAddr);
    if (callbackCtx != 0 && mpegCtx != 0 &&
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(mpegCtx + 0xc)) != 0) {
        // 4013bb78 `sw a1,4(sp)` / 4013bb7c `sw zero,0(sp)` — a two-word packet {0, message};
        // the dispatcher reads word 0 as the callback index (40137420 `lw v1,0(a1)`).
        int32_t packet[2];
        packet[0] = 0;
        packet[1] = message;
        _sceMpegDispatchMpegCallback(callbackCtx, packet);
    } else {
        // 4013bb90 `jal fixedStringPrintfWrapper` / 4013bb94 `daddu a0,a1,zero`, which is
        // `scePrintf("[MPEG ERROR]%s\n", message)` — format string verbatim from 0x4031ae80.
        std::fprintf(stderr, "[MPEG ERROR]%s\n", ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(message)));
    }
}

// Exact port of _sceMpegError1 (PREVIEW MANAGER 0x402EBBA8):
// UPGRADED: mods -- _sceMpegError1 is hookable
inline void _sceMpegError1(int32_t mpegCtx, int32_t fmt, int32_t arg) {
    AOM_MOD_HOOK(_sceMpegError1, mpegCtx, fmt, arg);
    static thread_local const std::uintptr_t s_buffer = ::kernel::ps2mem::createPartition(256, 0x10);
    char* const buffer = reinterpret_cast<char*>(s_buffer);
    std::snprintf(buffer, 256, ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(fmt)), arg);
    _sceMpegError(mpegCtx, static_cast<int32_t>(reinterpret_cast<intptr_t>(buffer)));
}

}  // namespace manager
