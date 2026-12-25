#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../render/platform_backend.h"
#include "../debug/loaded_textures.h"  // manager::registerLoadedTexture (texture inspector)
#include "../../kernel/ipu/ipu_backend.h"

namespace kernel {
inline int32_t iosEE2IopRequest(int32_t eeSrc, int32_t iopDst, int32_t size);  // 0x40000F40
inline int32_t iosEE2IopEndChk();
}  // namespace kernel

namespace manager {

int32_t mpegMalloc(int32_t size);
void mpegFree(int32_t handle);

// Exact port of MovieInit (PREVIEW MANAGER 0x402E4698)
// UPGRADED: mods -- MovieInit is hookable
inline void MovieInit(int32_t* movieWork) {
    AOM_MOD_HOOK(MovieInit, movieWork);
    constexpr uint32_t kMuxBuff = cell::manager::muxBuff;     // sect6, reloc name 'muxBuff'
    constexpr uint32_t kPcmBuf = cell::manager::moviePcmBuf;  // sect6 (PcmOutputClear's cell)
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kMuxBuff)) = mpegMalloc(0x4000);  // 401346b4/c4
    movieWork[0] = mpegMalloc(0xfe800);                                                             // 401346cc/dc
    movieWork[1] = 0xfe800;                                                                         // 401346e0
    movieWork[2] = mpegMalloc(0xe0000);                                                             // 401346e8/f4
    movieWork[3] = mpegMalloc(0x2a200);                                                             // 401346f8/708
    movieWork[4] = mpegMalloc(0x30000);                                                             // 40134704/71c
    movieWork[5] = 0x30000;                                                                         // 40134710
    movieWork[6] = mpegMalloc(0x80000);                                                             // 40134718/72c
    movieWork[7] = 0x80000;                                                                         // 40134724
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(movieWork[6])), 0,
                0x80000);                                                           // 40134734 memset
    movieWork[8] = static_cast<int32_t>(::kernel::iosAllocIopHeap(0x8000));         // 4013473c
    movieWork[9] = 0x8000;                                                          // 40134748
    int32_t pcm = mpegMalloc(0x8000);                                               // 40134750
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf)) = pcm;  // 4013475c
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(pcm)), 0,
                0x8000);  // 40134764 memset
    ::kernel::Sg2ExPcmSetSignal(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::moviePcmSignalThunk));  // 40134770 (callback thunk)
    // 40134778..401347a8 — the PcmOutputClear sequence, inline in the binary:
    pcm = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf));
    if (pcm != 0) {  // 4013477c
        std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(pcm)), 0,
                    0x8000);                                                            // 40134784 memset
        pcm = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf));  // 4013478c reload
    }
    // 4013479c `daddu a3,sp,zero` / 401347a4 `lw a0,0(sp)` pass a scratch word neither callee
    // reads -- same caller-sets-but-callee-ignores shape as Sg2ExPcmOutputCtrl below.
    ::kernel::iosEE2IopRequest(pcm, movieWork[8], 0x8000);  // 40134798
    while (::kernel::iosEE2IopEndChk() == 0) {              // 401347a0/a8 spin
    }
    ::kernel::Sg2ExPcmOutputOpen(movieWork[8], *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf)),
                                 0x4000);  // 401347b4
    ::kernel::Sg2ExPcmOutputSetVol(0, 0);  // 401347c0
    ::kernel::Sg2ExPcmOutputSetEffect(1);  // 401347c8; a0=1 in the delay slot 401347cc.
                                           // (the old "a1 = 0" was LEFTOVER from 401347c4,
                                           //  the delay slot of Sg2ExPcmOutputSetVol(0,0))
    ::kernel::Sg2ExPcmOutputCtrl(2);       // 401347d0
}

// Exact port of MovieExit (PREVIEW MANAGER 0x402E47F0)
// UPGRADED: mods -- MovieExit is hookable
inline void MovieExit(int32_t* movieWork) {
    AOM_MOD_HOOK(MovieExit, movieWork);
    constexpr uint32_t kMuxBuff = cell::manager::muxBuff;                               // sect6, reloc name 'muxBuff'
    constexpr uint32_t kPcmBuf = cell::manager::moviePcmBuf;                            // sect6 (PcmOutputClear's cell)
    ::kernel::Sg2ExPcmSetSignal(0);                                                     // 40134804 (a0 = 0)
    ::kernel::Sg2ExPcmOutputClose();                                                    // 4013480c
    mpegFree(movieWork[0]);                                                             // 40134814/18
    mpegFree(movieWork[2]);                                                             // 40134820 (lw a0,8(s0))
    mpegFree(movieWork[3]);                                                             // 40134828/2c
    mpegFree(movieWork[4]);                                                             // 40134830/34
    mpegFree(movieWork[6]);                                                             // 40134838/3c
    ::kernel::iosFreeIopHeap(movieWork[8]);                                             // 40134848 (lw a0,32(s0))
    mpegFree(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf)));  // 40134850/54
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf)) = 0;        // 40134858
    mpegFree(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kMuxBuff)));  // 4013485c/60
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kMuxBuff)) = 0;        // 40134864
}

}  // namespace manager
// Exact port of buildLoadImageGifPackets (RETAIL MANAGER 0x402F1438)
// Name invented: not in the binary
// Builds the DMA chain that uploads a decoded picture to the texture area: a BITBLTBUF/TRXREG header,
// then per 16x16 block (columns outer, rows inner) TRXPOS/TRXDIR and an IMAGE transfer that REFs
// 64 qwords of the picture, advancing the source by `blockStride`; EOP on the last block, then RET.
extern "C" inline void buildLoadImageGifPackets(uint64_t packet, uint64_t picture, int32_t blockStride, uint64_t offX,
                                                uint64_t offY, uint64_t width, uint64_t height) {
    const int32_t rows = static_cast<int32_t>(height) >> 4;
    const int32_t cols = static_cast<int32_t>(width) >> 4;
    uint32_t src = static_cast<uint32_t>(picture);
    const uint64_t tbp = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::getTextureAreaAddressTBP()));
    uint8_t* q = ::kernel::ipu::eeMirrorPtr((static_cast<uint32_t>(packet) & 0x0FFFFFFFu) | 0x20000000u);
    auto put = [&q](uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3) {
        const uint32_t w[4] = {w0, w1, w2, w3};
        std::memcpy(q, w, 16);
        q += 16;
    };
    put(0x10000003u, 0, 0x13000000u, 0x50000003u);                                    // cnt 3 | FLUSHA, DIRECT 3
    put(2, 0x10000000u, 14, 0);                                                       // GIFtag NLOOP 2, A+D
    put(0, static_cast<uint32_t>(((tbp << 32) | (0x8000ull << 36)) >> 32), 0x50, 0);  // BITBLTBUF DBW 8
    put(16, 16, 0x52, 0);                                                             // TRXREG 16x16
    uint32_t x = static_cast<uint32_t>(offX);
    for (int32_t c = 0; c < cols; ++c, x += 16) {
        uint32_t y = static_cast<uint32_t>(offY);
        for (int32_t r = 0; r < rows; ++r, y += 16) {
            const uint32_t eop = (c == cols - 1 && r == rows - 1) ? 0x8000u : 0u;
            put(0x10000004u, 0, 0, 0x50000004u);  // cnt 4 | NOP, DIRECT 4
            put(2, 0x10000000u, 14, 0);
            put(0, x | (y << 16), 0x51, 0);  // TRXPOS
            put(0, 0, 0x53, 0);              // TRXDIR host -> local
            put(eop | 0x40u, 0x08000000u, 0, 0);
            put(0x30000040u, src & 0x0FFFFFF0u, 0, 0x50000040u);  // ref 64 | DIRECT 64
            src += static_cast<uint32_t>(blockStride);
        }
    }
    put(0x60000000u, 0, 0, 0);  // ret
}
namespace manager {

// Exact port of setLoadImageTags (PREVIEW MANAGER 0x402E43C0):
// UPGRADED: mods -- setLoadImageTags is hookable
inline void setLoadImageTags(uint64_t packet, uint64_t picture, uint64_t offX, uint64_t offY, uint64_t width,
                             uint64_t height) {
    AOM_MOD_HOOK(setLoadImageTags, packet, picture, offX, offY, width, height);
    buildLoadImageGifPackets(packet, picture, 0x400, offX, offY, width, height);
}

// Exact port of setLoadImageTagsTile (PREVIEW MANAGER 0x402E43F8)
// UPGRADED: mods -- setLoadImageTagsTile is hookable
inline void setLoadImageTagsTile(uint64_t packet, uint64_t picture, uint64_t offX, uint64_t offY, uint64_t width,
                                 uint64_t height) {
    AOM_MOD_HOOK(setLoadImageTagsTile, packet, picture, offX, offY, width, height);
    buildLoadImageGifPackets(packet, picture, 0, offX, offY, width, height);
}

// Exact port of EE_MixBufClear (RETAIL MANAGER 0x402F1BA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E4880 -- the PCM buffer cell moved to 0x403231E0
// UPGRADED: mods -- EE_MixBufClear is hookable
inline bool EE_MixBufClear() {
    AOM_MOD_HOOK(EE_MixBufClear);
    const int32_t bufPtr = reinterpret_cast<int32_t&>(moviePcmBuf());
    if (bufPtr != 0) {
        std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bufPtr)), 0, 0x8000);
        return true;
    }
    return false;
}

// Exact port of moviePcmDoubleBufferPump (PREVIEW MANAGER 0x402E4468)
// Name invented: not in the binary
// UPGRADED: mods -- moviePcmDoubleBufferPump is hookable
inline void moviePcmDoubleBufferPump() {
    AOM_MOD_HOOK(moviePcmDoubleBufferPump);
    constexpr uint32_t kAudioDec = cell::manager::audioDec;     // sect6, reloc name 'audioDec' (addend 0)
    constexpr uint32_t kPcmBuf = cell::manager::moviePcmBuf;    // sect6 +0xA6D0 (MovieInit's cell)
    constexpr uint32_t kLipPrev = cell::manager::movieLipPrev;  // sect6 +0xA6D4

    int32_t* const dec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kAudioDec));
    if (!(0x0003ffff < dec[4])) {  // 4013447c..88 slt/beq (+0x10)
        return;
    }
    const int32_t lip = ::kernel::Sg2ExPcmOutputGetLipFrame();  // 40134490 (a2)
    const int32_t consumed = dec[7];                            // 40134498 (+0x1C, a0)
    const int32_t ringSize = dec[3];                            // 401344a0 (+0x0C, v0)
    if (ringSize == 0) {
        return;  // 401344a8/ac `beql v0,zero` + `break`: the EE takes the trap and never
                 // returns, which the host cannot do and `% 0` is UB -- see the same guard in
                 // gamecore/stage/stage_area_queries.h.
    }
    const int32_t rem = consumed % ringSize;  // 401344a4 div + 401344c0 mfhi

    int32_t* const lipPrev = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kLipPrev));
    if ((dec[4] - consumed) < 16384) {  // 401344b8..c4 (+0x10 - +0x1C)
        *lipPrev = lip;                 // 40134680/84
        return;
    }
    const uint8_t* const src =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(dec[1] + rem));  // 401344c8 (+0x04 + rem)

    const int32_t pcmBuf = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kPcmBuf));
    uint8_t* dst;
    if (lip * 2 < 16384) {           // 401344cc..d4
        if (*lipPrev * 2 < 16384) {  // 401345a8..b4 bnel
            *lipPrev = lip;          // 401345b8 (taken delay slot)
            return;
        }
        dst = reinterpret_cast<uint8_t*>(  // 401345c4/c8
                  static_cast<uintptr_t>(static_cast<uint32_t>(pcmBuf))) +
              16384;
    } else {
        if (!(*lipPrev * 2 < 16384)) {  // 401344dc..e8 beql
            *lipPrev = lip;             // 401344ec (taken delay slot)
            return;
        }
        dst = reinterpret_cast<uint8_t*>(  // 401344f4
            static_cast<uintptr_t>(static_cast<uint32_t>(pcmBuf)));
    }
    // 4013450c..4013459c and 401345dc..40134668: 512 iterations of 32 bytes, aligned or not.
    std::memcpy(dst, src, 16384);
    dec[7] = dec[7] + 16384;  // 4013466c/70/78 (+0x1C reloaded)
    *lipPrev = lip;           // 40134684
}

}  // namespace manager
// iosWaitSema / iosSignalSema are in namespace kernel (thread_backend.h).
namespace kernel {
void iosWaitSema(int32_t semaId);
void iosSignalSema(int32_t semaId);
}
namespace manager {

// Exact port of pcm_tickprocsub (PREVIEW MANAGER 0x402E48B8):
// UPGRADED: mods -- pcm_tickprocsub is hookable
inline void pcm_tickprocsub() {
    AOM_MOD_HOOK(pcm_tickprocsub);
    // 401348c0/c8 `lui s0,0x4031` + `addiu s0,s0,17632` = 0x403144E0, reloc name 'audioDec'
    // (sect6 0x40309A80 + 0xAA60); both semaphore loads are `lw a0,32(s0)`, i.e. +0x20.
    int32_t* const audioDec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::audioDec));
    kernel::iosWaitSema(audioDec[8]);
    moviePcmDoubleBufferPump();
    kernel::iosSignalSema(audioDec[8]);
}

// Exact port of moviePcmSignalThunk (PREVIEW MANAGER 0x402E48F0), unnamed FUN_402e48f0:
// Name invented: not in the binary
inline int32_t moviePcmSignalThunk(int32_t sel, int32_t eeAddr, int32_t iopAddr, int32_t size) {
    if (sel != 0)
        return 0;                                       // 401348f4 bne a0,zero
    ::kernel::iosEE2IopRequest(eeAddr, iopAddr, size);  // 40134908 jal
    while (::kernel::iosEE2IopEndChk() == 0) {          // 40134910/18 spin
    }
    return 0;  // 40134924 daddu v0,zero
}

}  // namespace manager
