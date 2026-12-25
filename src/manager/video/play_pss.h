#pragma once
#include "../manager_cells_scalar.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include "../../kernel/ipu/ipu_backend.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

inline int32_t strFileRead(int32_t destBuf, int32_t bytesRequested);  // 0x402E56E0, body at :579

inline int32_t audioDecCreate(int32_t* dec, int32_t p2, int32_t p3, int32_t p4, int32_t p5);
inline int32_t audioDecIsPreset(int32_t dec);
inline void audioDecReset(int32_t* dec);
inline void loadImage(int32_t dmaChain);
inline uint32_t MovieSkipCheck();
inline uint32_t sceMpegAddCallback(uint8_t* mpegObj, int32_t index, uint32_t callback, uint32_t param);
inline uint32_t sceMpegAddStrCallback(uint8_t* mpegObj, uint32_t type, uint32_t subId, uint32_t callback,
                                      uint32_t userParam);
inline int32_t sceMpegCreate(uint8_t* mpegObj, uint8_t* buffer, int32_t size);
inline int32_t sceMpegDelete();
inline int32_t sceMpegDemuxPss(void* mpegCtx, int32_t readAddr, int32_t length);
inline int32_t sceMpegGetPicture(void* mpegCtx, uint32_t destAddr, uint32_t mode);
inline int32_t sceMpegInit();
inline int sceMpegIsEnd(uint8_t* mpegObj);
inline int32_t sceMpegReset(uint8_t* mpegObj);
inline void setLoadImageTags(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

inline int32_t sceMpegInit();
inline int32_t audioDecCreate(int32_t* dec, int32_t p2, int32_t p3, int32_t p4, int32_t p5);
inline int32_t sceMpegCreate(uint8_t* mpegObj, uint8_t* buffer, int32_t size);
inline uint32_t sceMpegAddStrCallback(uint8_t* mpegObj, uint32_t type, uint32_t subId, uint32_t callback,
                                      uint32_t userParam);
inline uint32_t sceMpegAddCallback(uint8_t* mpegObj, int32_t index, uint32_t callback, uint32_t param);
inline int32_t sceMpegDemuxPss(void* mpegCtx, int32_t readAddr, int32_t length);
inline int32_t sceMpegGetPicture(void* mpegCtx, uint32_t destAddr, uint32_t mode);
inline void setLoadImageTags(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
inline void loadImage(int32_t dmaChain);
inline int32_t audioDecIsPreset(int32_t dec);
inline int sceMpegIsEnd(uint8_t* mpegObj);
inline uint32_t MovieSkipCheck();
inline void audioDecReset(int32_t* dec);
inline int32_t sceMpegReset(uint8_t* mpegObj);
inline int32_t sceMpegDelete();
// Exact port of spriteMovieImage (RETAIL MANAGER 0x402F1238)
// UPGRADED: mods -- spriteMovieImage is hookable
// Draws the decoded movie frame from the texture area over the draw buffer, centred, in layer 27.
inline void spriteMovieImage() {
    AOM_MOD_HOOK(spriteMovieImage);
    const int32_t w = ::kernel::getDrawScreenWidth();   // s0
    const int32_t h = ::kernel::getDrawScreenHeight();  // s1
    ::kernel::iosDlPushLayer(27);
    int32_t rgba[4];  // sp+0, from sect 10 +0x6C80
    int32_t uv[4];    // sp+16, from sect 10 +0x6C90
    std::memcpy(rgba, reinterpret_cast<const void*>(&movieSpriteRgba()), 16);
    std::memcpy(uv, reinterpret_cast<const void*>(&movieSpriteUvRect()), 16);
    const int32_t x = ((-w) / 2) << 4;  // sp+32
    const int32_t y = ((-h) / 2) << 4;  // sp+36
    const int32_t sw = w << 4;          // sp+40
    const int32_t sh = h << 4;          // sp+44
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) |
                                                   (static_cast<int64_t>((w >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                    << ::kernel::gsp1::FRAME_FBW_SHIFT));  // FRAME_1
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - w / 2) << 4) | (static_cast<int64_t>((2048 - h / 2) << 4)
                                                                 << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // XYOFFSET_1
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(w - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(h - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_TEXFLUSH, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, (w == 512 && h == 448) ? 0 : 0x60);
    const int32_t tbp = ::kernel::getTextureAreaAddressTBP();
    const int32_t th = ::kernel::getTWH(448);
    const int32_t tw = ::kernel::getTWH(512);
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(tbp | ((8 << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT))) |
                        (static_cast<int64_t>(th) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                        (static_cast<int64_t>(tw) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                        (static_cast<int64_t>(0x8000) << 19));  // TEX0_1
    ::kernel::spriteTexFast(x, y, sw, sh, 0x00FFFFFF, uv, rgba, 0);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of playPss (RETAIL MANAGER 0x402F2128)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E4E00 -- the audio stream callback filters on mpegPlayStrNumber; spriteMovieImage after loadImage
// UPGRADED: mods -- playPss is hookable
inline int32_t playPss(const int32_t* pssParams) {
    AOM_MOD_HOOK(playPss, pssParams);
    // --- Callees, ABI-shaped; see the DECLARATION DEBT note above. ---
    // 0x40136580/0x4013659C/0x401365A8 align a1 up to 4 and subtract it from a2 before the
    // `slti v0,a2,6560` size test: a1 is a buffer ADDRESS, a2 its SIZE.
    // 0x402E71C0 is `jr ra` / `addiu v0,zero,1` -- no argument, returns 1. See defect (7).

    int32_t& pssAudioPresetLatched = ::pssAudioPresetLatched();                        // LO16 0xffff99f8
    int32_t& pssFrameAreaScaled = reinterpret_cast<int32_t&>(::pssFrameAreaScaled());  // LO16 0xffff99fc
    int32_t& pssMuxBytesLeft = ::pssMuxBytesLeft();                                    // LO16 0xffff9a00
    int32_t& pssImageDmaChain = ::pssImageDmaChain();                                  // LO16 0xffff9a04
    int32_t& pssAudioBufBase = ::pssAudioBufBase();                                    // LO16 0xffff9a08
    int32_t& pssAudioBufSize = reinterpret_cast<int32_t&>(::pssAudioBufSize());        // LO16 0xffff9a0c
    int32_t& pssAudioBufWrite = ::pssAudioBufWrite();                                  // LO16 0xffff9a10
    int32_t& pssAudioBufReadMark = ::pssAudioBufReadMark();                            // LO16 0xffff9a14
    int32_t& pssAudioBufRead = ::pssAudioBufRead();                                    // LO16 0xffff9a18

    int32_t& muxBuff = ::muxBuff();

    // audioDec, the sect=6 cell at 0x403144E0 (0x40134E58 / 0x4013505C / 0x401350C4 all
    // `addiu a0,s6,-21920`). Its ADDRESS is the argument, not its contents.
    const int32_t audioDecAddr = cell::manager::audioDec;

    // 0x40134E48-0x40134E50: pssImageDmaChain = pssParams[3]; sceMpegInit()
    pssImageDmaChain = pssParams[3];
    sceMpegInit();

    // 0x40134E54-0x40134E68: audioDecCreate(audioDec, p[6], p[7], p[8], p[9])
    //   a1 = lw 24(s1), a2 = lw 28(s1), a3 = lw 32(s1), t0 = lw 36(s1)
    audioDecCreate(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(audioDecAddr)), pssParams[6], pssParams[7],
                   pssParams[8], pssParams[9]);

    // 0x40134E6C: pssAudioPresetLatched = 0
    pssAudioPresetLatched = 0;

    // The decoder context lives at sp+0..sp+79 -- 80 bytes, bounded by the first saved register
    // (0x40134E04 `sd s0,80(sp)`). See defect (8).  In the low-4GB arena: the demux chain hands
    // it to _sceMpegError as a 4-byte word, which dereferences it.
    static thread_local const std::uintptr_t s_mpegCtx = ::kernel::ps2mem::createPartition(80, 0x10);
    int32_t* const mpegCtx = reinterpret_cast<int32_t*>(s_mpegCtx);

    // 0x40134E70-0x40134E7C: sceMpegCreate(mpegCtx, pssParams[0], pssParams[1])
    sceMpegCreate(reinterpret_cast<uint8_t*>(mpegCtx),
                  reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(pssParams[0]))),
                  pssParams[1]);

    // 0x40134E80-0x40134EFC: the five stream/decoder callback registrations. Every callback
    // operand is a relocated MANAGER .text address -- see defect (1) for the reloc that carries
    // each one. They are raw PS2 addresses because that is what the registrars store.
    uint8_t* const mpegObj = reinterpret_cast<uint8_t*>(mpegCtx);
    sceMpegAddStrCallback(mpegObj, 0, 0,
                          ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::movieRingBufferCopy),
                          0);  // 0x40134E94
    sceMpegAddStrCallback(
        mpegObj, 2,
        *::kernel::ps2mem::ps2ptr<const uint32_t>(
            static_cast<std::uint32_t>(cell::manager::mpegPlayStrNumber)),  // mpegPlayStrNumber
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::movieDecodeStreamTransfer),
        0);  // 402f21dc
    sceMpegAddCallback(mpegObj, 1,
                       ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::playPssNoDataCallback),
                       0);  // 0x40134EC8
    sceMpegAddCallback(
        mpegObj, 4, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::playPssBackgroundCallback),
        0);  // 0x40134EE0
    sceMpegAddCallback(mpegObj, 0,
                       ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::playPssErrorCallback),
                       0);  // 0x40134EF8

    // 0x40134F00-0x40134F44: streaming state. pssParams[4] is stored twice and pssParams[4]+16
    // twice, at four distinct cells -- that is the binary, not a transcription slip.
    pssMuxBytesLeft = 0;                   // 0x40134F04 sw zero,0(v1)
    pssAudioBufBase = pssParams[4];        // 0x40134F24
    pssAudioBufSize = pssParams[5];        // 0x40134F38
    pssAudioBufReadMark = pssParams[4];    // 0x40134F34
    pssAudioBufRead = pssParams[4] + 16;   // 0x40134F3C
    pssAudioBufWrite = pssParams[4] + 16;  // 0x40134F40

    // 0x40134F48-0x40134F90: demux until the parser consumes nothing.
    for (;;) {
        int32_t readAddr;
        if (pssMuxBytesLeft != 0) {
            // 0x40134F50-0x40134F5C: a1 = ringBuf - remaining + 0x4000
            readAddr = muxBuff - pssMuxBytesLeft + 0x4000;
        } else {
            // 0x40134F60-0x40134F70: refill, retrying while strFileRead returns 0.
            do {
                pssMuxBytesLeft = strFileRead(muxBuff, 0x4000);
            } while (pssMuxBytesLeft == 0);
            // 0x40134F74: a1 = ringBuf, NOT the offset expression above. See defect (5).
            readAddr = muxBuff;
        }
        // 0x40134F78-0x40134F80: sceMpegDemuxPss(mpegCtx, readAddr, pssMuxBytesLeft)
        const int32_t consumed = sceMpegDemuxPss(mpegCtx, readAddr, pssMuxBytesLeft);
        // 0x40134F84-0x40134F90: the subtraction is stored on BOTH paths, before the test.
        pssMuxBytesLeft -= consumed;
        if (consumed == 0) {
            break;  // 0x40134F8C bne v0,zero -> loop
        }
    }

    // 0x40134F94: enter the decode loop at its sceMpegIsEnd test, not at its top.
    bool skipped = false;  // s8 = 0 @0x40134E40
    for (;;) {
        // 0x40135090-0x40135098: if (sceMpegIsEnd(mpegCtx)) -> cleanup
        if (sceMpegIsEnd(mpegObj) != 0) {
            break;
        }

        // 0x401350A0-0x401350B0: vsync1 = getVIntrCnt(); then MovieSkipCheck().
        // The `daddu s2,v0,zero` at 0x401350B0 is the jal's DELAY SLOT, so its v0 is the
        // PREVIOUS call's return -- getVIntrCnt's -- not MovieSkipCheck's.
        const int32_t vsync1 = static_cast<int32_t>(::kernel::getVIntrCnt());  // 0x4001A2F0
        if (MovieSkipCheck() != 0) {
            // 0x401350BC: s8 = 1, then fall through to cleanup.
            skipped = true;
            break;
        }

        // 0x401350B8 (the beql's delay slot): a1 = pssParams[2], the decode destination.
        // 0x40134FC0-0x40134FC8: sceMpegGetPicture(mpegCtx, pssParams[2], 0x380)
        const int32_t picture = sceMpegGetPicture(mpegCtx, static_cast<uint32_t>(pssParams[2]), 0x380u);
        if (picture < 0) {
            // 0x40134FCC `bltz v0,0x40134FA0` -> 0x40134FA0..0x40134FB4, five nops closed by
            // `beq zero,zero,0x40134FA0`. Nothing else reaches that range and nothing leaves it.
            // UNRECOVERABLE: nothing in the image says whether the compiler emitted this spin
            // from a deliberate never-returning error path or from an empty loop in the source.
            // It is reproduced as written because the observable behaviour -- this call never
            // returns -- is the same either way, and smoothing it into a `break` would invent a
            // recovery the binary does not have.
            for (;;) {
            }
        }

        // 0x40134FD0-0x40135010: centre the decoded frame, but only when mpegCtx[2] == 0.
        if (mpegCtx[2] == 0) {
            const int32_t width = mpegCtx[0];   // 0x40134FD8 lw t0,0(sp)
            const int32_t height = mpegCtx[1];  // 0x40134FE0 lw t1,4(sp)
            // 0x40134FE8-0x40135010: (512-w) and (448-h), each halved with the
            // `srl 31 / addu / sra 1` idiom -- signed division by two, rounding toward zero.
            const int32_t offX = (512 - width + (static_cast<int32_t>(static_cast<uint32_t>(512 - width) >> 31))) >> 1;
            const int32_t offY =
                (448 - height + (static_cast<int32_t>(static_cast<uint32_t>(448 - height) >> 31))) >> 1;
            // SIX register arguments: a0, a1, a2, a3 and the still-live t0/t1. See defect (2).
            setLoadImageTags(static_cast<uint64_t>(static_cast<uint32_t>(pssImageDmaChain)),
                             static_cast<uint64_t>(static_cast<uint32_t>(pssParams[2])),
                             static_cast<uint64_t>(static_cast<uint32_t>(offX)),
                             static_cast<uint64_t>(static_cast<uint32_t>(offY)),
                             static_cast<uint64_t>(static_cast<uint32_t>(width)),
                             static_cast<uint64_t>(static_cast<uint32_t>(height)));
        }

        {
            const uint32_t kBits = 0x391E55C0u;
            float kScale;
            std::memcpy(&kScale, &kBits, sizeof(kScale));
            const float product = static_cast<float>(mpegCtx[0]) * static_cast<float>(mpegCtx[1]) * kScale;
            pssFrameAreaScaled = static_cast<int32_t>(product);
        }

        // 0x40135030 + 0x40135044: loadImage's a0 is the GLOBAL, not pssParams[3]. Defect (4).
        loadImage(pssImageDmaChain);
        spriteMovieImage();

        // 0x4013504C-0x4013506C: latch the audio decoder once it reports preset.
        if (pssAudioPresetLatched == 0) {
            const int32_t preset = audioDecIsPreset(audioDecAddr);
            if (preset == 1) {
                pssAudioPresetLatched = 1;  // 0x4013506C, the beql's delay slot
            }
        }

        // 0x40135070-0x4013507C: if this frame did not cross a vsync, wait for one.
        const int32_t vsync2 = static_cast<int32_t>(::kernel::getVIntrCnt());  // 0x4001A2F0
        if (vsync1 == vsync2) {
            ::kernel::waitVscheduler();  // 0x4001A308
        }
        // 0x40135088 `jal isysSleepSubThread` -- UNCONDITIONAL: both arms of the bne at
        // 0x40135078 converge here.
        ::kernel::isysSleepSubThread();  // 0x4001C274
    }

    // 0x401350C0-0x401350D4: cleanup.
    // 0x401350C0, a0 = audioDec cell address (`addiu a0,s6,17632`, the same form as 0x40134E58)
    audioDecReset(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(audioDecAddr)));
    sceMpegReset(mpegObj);  // 0x401350C8
    sceMpegDelete();        // 0x401350D0 -- callee reads nothing, defect (7)

    return skipped;
}

inline int32_t sheetFsGetDirectFileSize(int32_t index);
inline int32_t mpegMalloc(int32_t size);
// The PSS stream context at MANAGER .bss 0x40341C70: +0 file, +4 size, +8 file position, +0xC ring
// base, +0x10 read offset, +0x18 bytes buffered, +0x1C semaphore, +0x20 run, +0x24 chunks loaded,
// +0x28 thread done; the thread id is at 0x40341C9C.
inline void sheetMgrDirectFileLoad(int32_t fileIndex, int32_t byteOffset, void* destBuffer, int32_t size,
                                   int32_t status);  // asset/sheet_mgr_requests.h
inline void mpegFree(int32_t handle);

// Exact port of movieStreamRingAdvance (RETAIL MANAGER 0x402F25C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E5298 -- a 2 MB ring
// strFileOpen's streaming thread: fills the ring from the file one chunk at a time, padding with zeros
// past the end, until strFileClose clears +0x20.
inline void movieStreamRingAdvance() {
    constexpr std::uintptr_t kCtx = cell::manager::strFileCtx;
    auto cell = [](std::uintptr_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(kCtx + off); };
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);  // sp+0, the load's status word
    int32_t chunk = 0;                                                    // s2
    bool loading = false;                                                 // s3
    bool run = true;                                                      // s4
    do {
        ::kernel::iosWaitSema(cell(0x1C));
        if (!loading) {
            const int32_t avail = cell(0x18);
            if (avail <= 0x1FFFFF) {
                const int32_t rd = cell(0x10);
                int32_t wr = rd + avail;
                if (wr > 0x1FFFFF) {
                    wr -= 0x200000;
                    chunk = rd - wr;
                } else {
                    chunk = 0x200000 - wr;
                }
                const int32_t room = chunk;  // s0
                if (chunk + cell(0x08) >= cell(0x04))
                    chunk = cell(0x04) - cell(0x08);
                if (chunk > 0) {
                    loading = true;
                    sheetMgrDirectFileLoad(
                        cell(0x00), cell(0x08),
                        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(cell(0x0C) + wr))), chunk,
                        static_cast<int32_t>(s_status));  // 402f2694
                } else if (room != 0) {
                    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(cell(0x0C) + wr)), 0,
                                static_cast<size_t>(room));  // 402f26b8: zeros past the end of the file
                    cell(0x08) += room;
                    cell(0x18) += room;
                }
            }
            if (!loading && cell(0x20) == 0)
                run = false;                                       // 402f26e4
        } else if (static_cast<uint32_t>(status - 0xDEAF) < 2u) {  // 402f26f8..708: 0xDEAF or 0xDEB0
            loading = false;
            cell(0x08) += chunk;
            cell(0x18) += chunk;
            cell(0x24) += 1;
        }
        ::kernel::iosSignalSema(cell(0x1C));
        ::kernel::waitVscheduler();
    } while (run);
    mpegFree(cell(0x0C));
    ::kernel::iosDeleteSema(cell(0x1C));
    cell(0x28) = 1;
    ::kernel::iosDeleteThread(0);
}

// Exact port of strFileOpen (RETAIL MANAGER 0x402F28D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E55A8 -- a 2 MB ring buffer
// UPGRADED: mods -- strFileOpen is hookable
inline uint64_t strFileOpen(uint32_t fileId) {
    AOM_MOD_HOOK(strFileOpen, fileId);
    constexpr std::uintptr_t kCtx = cell::manager::strFileCtx;
    auto cell = [](std::uintptr_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(kCtx + off); };
    const int32_t size = sheetFsGetDirectFileSize(static_cast<int32_t>(fileId));  // s2
    cell(0x00) = static_cast<int32_t>(fileId);
    cell(0x20) = 1;
    cell(0x04) = size;
    cell(0x08) = 0;
    cell(0x0C) = mpegMalloc(0x200000);  // 402f2900 lui a0,0x20
    cell(0x10) = 0;
    cell(0x14) = 0;
    cell(0x18) = 0;
    cell(0x1C) = static_cast<int32_t>(::kernel::iosCreateSema(1, 1));
    cell(0x24) = 0;
    cell(0x28) = 0;
    const int32_t threadId = ::kernel::iosCreateThread(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::movieStreamRingAdvance),
        cell::manager::strFileThreadStack, 0x1000, 0x2C);  // 402f2960
    // 402f2978 `sw v0` sits in the delay slot of iosStartThread: it stores iosCreateThread's return.
    strFileThreadId() = threadId;
    ::kernel::iosStartThread(threadId, 0);
    while (cell(0x24) == 0)  // the first chunk
        ::kernel::isysSleepSubThread();
    return static_cast<uint64_t>(static_cast<int64_t>(size));
}

// Exact port of strFileClose (RETAIL MANAGER 0x402F29C0)
// UPGRADED: mods -- strFileClose is hookable
inline int32_t strFileClose() {
    AOM_MOD_HOOK(strFileClose);
    strFileRunning() = 0;          // +0x20
    while (strFileStopped() == 0)  // +0x28
        ::kernel::isysSleepSubThread();
    return 1;
}

// Exact port of playPssVideoControl (RETAIL MANAGER 0x402F2798)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E5468 -- the ring buffer is 2 MB
// UPGRADED: mods -- playPssVideoControl is hookable
inline int32_t playPssVideoControl(int32_t destBuf, int32_t bytesRequested) {
    AOM_MOD_HOOK(playPssVideoControl, destBuf, bytesRequested);
    constexpr std::uintptr_t kCtx = cell::manager::strFileCtx;  // MANAGER .bss (sect13 base 0x4031B200) + 0x19A20
    auto rd = [](std::uintptr_t a) -> int32_t { return *reinterpret_cast<int32_t*>(a); };
    auto wr = [](std::uintptr_t a, int32_t v) { *reinterpret_cast<int32_t*>(a) = v; };

    if (bytesRequested <= 0)
        return bytesRequested;  // 401354a0 blez

    int32_t remaining = bytesRequested;  // s4
    int32_t totalCopied = 0;             // s6

    for (;;) {
        ::kernel::iosWaitSema(rd(kCtx + 0x1c));  // jal WaitSema
        int32_t avail = rd(kCtx + 0x18);
        int32_t chunk = (avail < bytesRequested) ? avail : bytesRequested;  // min(avail, bytesRequested)
        avail -= chunk;
        remaining -= chunk;
        wr(kCtx + 0x18, avail);  // ALWAYS (blez delay slot)

        if (chunk > 0) {
            int32_t want = chunk;
            while (want > 0) {
                int32_t offset = rd(kCtx + 0x10);
                int32_t take = want;
                if (offset + want > 0x1FFFFF)
                    take = 0x200000 - offset;  // clamp to buffer end
                int32_t ringBase = rd(kCtx + 0xc);
                std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(destBuf + totalCopied)),
                            ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(ringBase + offset)),
                            static_cast<size_t>(take));
                totalCopied += take;
                want -= take;
                int32_t newOffset = offset + take;
                if (newOffset > 0x1FFFFF)
                    newOffset = 0;  // wrap
                wr(kCtx + 0x10, newOffset);
            }
        }

        ::kernel::iosSignalSema(rd(kCtx + 0x1c));  // jal SignalSema
        if (remaining == 0)
            return bytesRequested;
        ::kernel::isysSleepSubThread();  // jal isysSleepSubThread
        if (remaining <= 0)
            return bytesRequested;  // bgtz not taken -> fallthrough
    }
}

// Exact port of strFileRead (PREVIEW MANAGER 0x402E56E0):
// UPGRADED: mods -- strFileRead is hookable
inline int32_t strFileRead(int32_t destBuf, int32_t bytesRequested) {
    AOM_MOD_HOOK(strFileRead, destBuf, bytesRequested);
    return playPssVideoControl(destBuf, bytesRequested);
}

// Exact port of playPssNoDataCallback (RETAIL MANAGER 0x402F1F68)
// Name invented: not in the binary
// UPGRADED: mods -- playPssNoDataCallback is hookable
inline int32_t playPssNoDataCallback(void* mpegCtx) {
    AOM_MOD_HOOK(playPssNoDataCallback, mpegCtx);
    int32_t& remaining = ::pssMuxBytesLeft();
    const int32_t& ringBase = ::pssAudioBufBase();
    const int32_t& ringSize = reinterpret_cast<int32_t&>(::pssAudioBufSize());
    const int32_t& writePos = ::pssAudioBufWrite();
    int32_t& dmaStart = ::pssAudioBufReadMark();
    int32_t& readPos = ::pssAudioBufRead();
    const int32_t& muxBuff = ::muxBuff();

    int32_t space = writePos - readPos;
    dmaStart = readPos;  // 0x40134C8C, the bgez delay slot
    if (space < 0)
        space += ringSize;
    if (space < 4096) {
        for (;;) {
            int32_t readAddr;
            if (remaining != 0) {
                readAddr = muxBuff - remaining + 0x4000;
            } else {
                do {
                    remaining = strFileRead(muxBuff, 0x4000);
                } while (remaining == 0);
                readAddr = muxBuff;
            }
            const int32_t consumed = sceMpegDemuxPss(mpegCtx, readAddr, remaining);
            remaining -= consumed;  // 0x40134D10, the beq delay slot
            if (consumed == 0) {
                space += 15;  // 0x40134CA4
                break;
            }
            space = writePos - readPos;
            if (space < 0)
                space += ringSize;
            if (space >= 4096)
                break;
        }
    }

    int32_t size = space & -16;
    if (!(size < 4097))
        size = 4096;  // 0x40134D58 movz
    const int32_t start = dmaStart;
    const uint32_t end = static_cast<uint32_t>(ringBase + ringSize);
    int32_t next = start + size;
    if (end < static_cast<uint32_t>(next)) {
        size = static_cast<int32_t>(end) - start;
        next = start + size;
    }
    // 402f20d8..e0: the toIPU kick of the next stretch of the video ring.
    ::kernel::ipu::mmioWrite32(0x1000B420u, static_cast<uint32_t>((size < 0 ? size + 15 : size) >> 4));
    ::kernel::ipu::mmioWrite32(0x1000B410u, static_cast<uint32_t>(start));
    ::kernel::ipu::mmioWrite32(0x1000B400u, 257);
    readPos = next;  // 0x40134DC0, the bne delay slot
    if (!(static_cast<uint32_t>(next) < end))
        readPos = next - ringSize;
    return 1;
}

// Exact port of movieRingBufferCopy (RETAIL MANAGER 0x402F1E20)
// Name invented: not in the binary
// playPss's video stream callback: appends the demuxed packet to the video ring that the no-data
// callback feeds to the IPU, or refuses it (0) while the ring lacks room.
inline int32_t movieRingBufferCopy(int32_t unusedMpegCtx, int32_t* packet) {
    namespace ipu = ::kernel::ipu;
    const int32_t& ringBase = ::pssAudioBufBase();
    const int32_t& ringSize = reinterpret_cast<int32_t&>(::pssAudioBufSize());
    int32_t& writePos = ::pssAudioBufWrite();
    const int32_t& dmaStart = ::pssAudioBufReadMark();
    const int32_t& readPos = ::pssAudioBufRead();
    auto src = [](int32_t a) {
        return reinterpret_cast<const void*>(static_cast<uintptr_t>(static_cast<uint32_t>(a)));
    };
    auto dst = [](int32_t a) { return ipu::eeMirrorPtr((static_cast<uint32_t>(a) & 0x0FFFFFFFu) | 0x20000000u); };
    int32_t room = dmaStart - writePos;
    if (room < 0)
        room += ringSize;
    if (room == 0 && dmaStart == readPos)
        room = ringSize;
    if (static_cast<uint32_t>(room) < static_cast<uint32_t>(packet[3]))
        return 0;
    const int32_t over = writePos - ringBase + packet[3] - ringSize;
    if (over > 0) {
        std::memcpy(dst(writePos), src(packet[2]), static_cast<size_t>(packet[3] - over));
        std::memcpy(dst(ringBase), src(packet[2] + (packet[3] - over)), static_cast<size_t>(over));
        writePos = ringBase + over;
    } else {
        std::memcpy(dst(writePos), src(packet[2]), static_cast<size_t>(packet[3]));
        writePos = writePos + packet[3];
    }
    return 1;
}

// Exact port of movieDecodeStreamTransfer (RETAIL MANAGER 0x402F24A0)
// Name invented: not in the binary
// playPss's audio stream callback: drops the packet's 4-byte header (and, on the first packet, the
// 40-byte stream header too) and appends the PCM to audioDec's ring.
inline int32_t movieDecodeStreamTransfer(int32_t unusedMpegCtx, int32_t* packet) {
    int32_t* const dec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::audioDec));
    auto at = [](int32_t a) { return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))); };
    ::kernel::iosWaitSema(dec[8]);
    const int32_t len = packet[3];
    const int32_t data = packet[2];
    packet[3] = len - 4;
    packet[2] = data + 4;
    if (dec[4] == 0) {
        packet[2] = data + 44;
        packet[3] = len - 44;
    }
    const int32_t room = dec[3] - dec[2];
    int32_t write;
    if (static_cast<uint32_t>(packet[3]) < static_cast<uint32_t>(room)) {
        std::memcpy(at(dec[1] + dec[2]), at(packet[2]), static_cast<size_t>(packet[3]));
        write = dec[2] + packet[3];
    } else {
        std::memcpy(at(dec[1] + dec[2]), at(packet[2]), static_cast<size_t>(room));
        std::memcpy(at(dec[1]), at(packet[2] + room), static_cast<size_t>(packet[3] - room));
        write = packet[3] - room;
    }
    dec[2] = write;
    dec[4] = dec[4] + packet[3];
    ::kernel::iosSignalSema(dec[8]);
    return 1;
}

// Exact port of DebugPrintMpgHeader (PREVIEW MANAGER 0x402E5110):
// UPGRADED: mods -- DebugPrintMpgHeader is hookable
inline void DebugPrintMpgHeader(const void* mpgHeader) {
    AOM_MOD_HOOK(DebugPrintMpgHeader, mpgHeader);
    const auto* header = static_cast<const uint8_t*>(mpgHeader);
    uint32_t srcAddr = 0;
    std::memcpy(&srcAddr, header + 8, sizeof(srcAddr));

    const volatile uint8_t* src = ::kernel::ps2mem::ps2ptr<const volatile uint8_t>(static_cast<std::uint32_t>(srcAddr));
    volatile uint8_t scratch[40];
    for (int i = 0; i < 40; ++i) {
        scratch[i] = src[i];
    }
}

// Exact port of playPssBackgroundCallback (PREVIEW MANAGER 0x402E5270)
// Name invented: not in the binary
// UPGRADED: mods -- playPssBackgroundCallback is hookable
// playPss's background callback (sceMpegAddCallback index 4): `jr ra` / `addiu v0,zero,1`.
inline int32_t playPssBackgroundCallback() {
    AOM_MOD_HOOK(playPssBackgroundCallback);
    return 1;
}

// Exact port of playPssErrorCallback (PREVIEW MANAGER 0x402E5278)
// Name invented: not in the binary
// UPGRADED: mods -- playPssErrorCallback is hookable
// playPss's error callback (sceMpegAddCallback index 0): five `nop`s and
// `beq zero,zero,0x40135278`.  It never returns, like playPss's own spin at 0x40134FA0.
inline void playPssErrorCallback() {
    AOM_MOD_HOOK(playPssErrorCallback);
    for (;;) {
    }
}

// Exact port of clipVectorPlaneVolume (RETAIL MANAGER 0x402F2A24)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E56F4 -- returns 2 for a projected point, 1 for a crossing
// UPGRADED: mods -- clipVectorPlaneVolume is hookable
inline int clipVectorPlaneVolume(float* outPoint, float* outPlane, const float* segA, const float* segB,
                                 const float* triOrigin, const float* sideRef, const float* edge1, const float* edge2) {
    AOM_MOD_HOOK(clipVectorPlaneVolume, outPoint, outPlane, segA, segB, triOrigin, sideRef, edge1, edge2);
    using namespace vu0;

    // 0x401356f4-0x40135708
    const vec4f vf26 = load(segA);
    const vec4f vf27 = load(segB);
    const vec4f vf28 = load(triOrigin);
    const vec4f vf29 = load(sideRef);
    const vec4f vf30 = load(edge1);
    const vec4f vf31 = load(edge2);

    // 0x4013570c-0x40135714: vf24.xyz = cross(vf31, vf30) ; vf24.w = 0
    vec4f vf24 = vopmsub(vopmula(vf31, vf30), vf30, vf31);
    vf24.w = vf24.w - vf24.w;

    // 0x40135718-0x40135728: vf24.w = vf2.w - dot3(vf24, vf28), with vf2.w = vf0.w - vf0.w = 0.
    // Every dot3 below is VU0-rounded ((x + y) + z), the sum GetPointDistanceFromPlane
    // (0x402AE0A0) forms, so a point on a plane built here reads exactly 0 against it.
    auto dot3r = [](const vec4f& a, const vec4f& b) -> float {
        return ps2_fadd(ps2_fadd(ps2_fmul(a.x, b.x), ps2_fmul(a.y, b.y)), ps2_fmul(a.z, b.z));
    };
    {
        const float dot = dot3r(vf24, vf28);
        const float vf2w = VF00.w - VF00.w;  // vsubbc.xyzw.w vf2,vf0,vf0 (.w lane)
        vf24.w = ps2_fsub(vf2w, dot);        // vsubbc.w.x vf24,vf2,vf1
    }

    // 0x40135748-0x40135758: plane24 distance of segB (the vf23.x multiplier is 1.0).
    const float distB = ps2_fadd(dot3r(vf24, vf27), vf24.w);
    // 0x40135764-0x4013576c: c.ole.s f0,f2 -> reject when 0.0 <= f2.
    if (0.0f <= distB) {
        return 0;  // 0x4013591c
    }

    // 0x40135774-0x40135784: plane24 distance of segA.
    const float distA = ps2_fadd(dot3r(vf24, vf26), vf24.w);

    vec4f vf22;
    int result = 1;
    if (!(distA < 0.0f)) {
        // ---- crossing branch (0x4013579c) --------------------------------------------------
        const float distDelta = ps2_fsub(distB, distA);  // 0x4013579c sub.s f5,f2,f1
        const float absDelta = std::fabs(distDelta);     // 0x401357a0 abs.s f4,f5
        if (absDelta < 0.0005000000237487257f) {         // 0x401357b0 c.olt.s f4,0x3a03126f
            return 0;
        }
        const float t = ::vu0::ps2_div(distB, distDelta);  // 0x401357bc div.s f2,f2,f5
        const float oneMinusT = VF00.w - t;                // 0x401357c8 vsubbc.w.x vf2,vf0,vf1
        vf22.x = vf26.x * t + vf27.x * oneMinusT;
        vf22.y = vf26.y * t + vf27.y * oneMinusT;
        vf22.z = vf26.z * t + vf27.z * oneMinusT;
        vf22.w = 0.0f;  // .w is only set at 0x40135908
    } else {
        // ---- projection branch (0x401357d8) ------------------------------------------------
        vec4f vf25 = vf24;
        vf25.w = ps2_fsub(VF00.w - VF00.w, dot3r(vf25, vf29));
        const float projDist = ps2_fadd(dot3r(vf25, vf26), vf25.w);
        if (projDist < 0.0f) {
            return 0;
        }
        // 0x40135800-0x40135814: no guard — dot3(vf24,vf24) then div.s f2,f1,f3.
        const float nSq = dot3r(vf24, vf24);
        const float s = ::vu0::ps2_div(distA, nSq);
        vf22.x = vf26.x - vf24.x * s;
        vf22.y = vf26.y - vf24.y * s;
        vf22.z = vf26.z - vf24.z * s;
        vf22.w = 0.0f;
        result = 2;
    }

    const vec4f vf7 = {vf22.x - vf28.x, vf22.y - vf28.y, vf22.z - vf28.z, 0.0f};

    // 0x4013582c-0x40135834: the shared reject threshold.
    constexpr float REJECT = -1.9999999494757503e-05f;  // 0xb7a7c5ac

    // 0x40135838-0x40135840: vf8 = cross(vf30, vf31), w = 0
    vec4f vf8 = vopmsub(vopmula(vf30, vf31), vf31, vf30);
    vf8.w = vf8.w - vf8.w;

    // 0x40135844-0x4013584c: vf9 = cross(vf8, vf31), w = 0
    {
        vec4f vf9 = vopmsub(vopmula(vf8, vf31), vf31, vf8);
        vf9.w = vf9.w - vf9.w;
        // 0x40135854-0x40135888: u = dot3(vf9,vf7) / dot3(vf9,vf30)
        const float num = dot3r(vf9, vf7);
        const float den = dot3r(vf9, vf30);
        const float u = ::vu0::ps2_div(num, den);
        if (u < REJECT) {  // 0x4013588c c.olt.s f4,f0
            return 0;
        }
        // 0x40135898-0x401358a0: vf9 = cross(vf8, vf30), w = 0
        vec4f vf9b = vopmsub(vopmula(vf8, vf30), vf30, vf8);
        vf9b.w = vf9b.w - vf9b.w;
        // 0x401358a4-0x401358dc: v = dot3(vf9b,vf7) / dot3(vf9b,vf31)
        const float num2 = dot3r(vf9b, vf7);
        const float den2 = dot3r(vf9b, vf31);
        const float v = ::vu0::ps2_div(num2, den2);
        if (v < REJECT) {  // 0x401358e0 c.olt.s f2,f0
            return 0;
        }
        // 0x401358ec-0x40135900: reject when 1.0000200f < u + v
        if (1.0000200271606445f < ps2_fadd(v, u)) {  // add.s f2,f2,f4 ; c.olt.s f3,f2
            return 0;
        }
    }

    vf22.w = VF00.w;
    store(outPoint, vf22);  // 0x4013590c sqc2 vf22,0(a0)
    store(outPlane, vf24);  // 0x40135910 sqc2 vf24,0(a1) — normal.xyz + offset in .w
    return result;
}

// Exact port of qsort (RETAIL MANAGER 0x402F2C60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E5928 -- the binary's own 4.4BSD qsort, not the host libc's
// UPGRADED: mods -- qsort is hookable
// swaptype is 0 for one 8-byte long, 1 for whole longs, 2 for bytes (0x402F2C9C..CB8, re-derived per pass).
inline void qsort(void* base, size_t num, size_t size, int (*compare)(const void*, const void*)) {
    AOM_MOD_HOOK(qsort, base, num, size, compare);
    using std::uint32_t;
    unsigned char* a = static_cast<unsigned char*>(base);
    uint32_t n = static_cast<uint32_t>(num);
    const uint32_t es = static_cast<uint32_t>(size);
    auto swapfunc = [](unsigned char* x, unsigned char* y, uint32_t bytes, int type) {
        if (type <= 1) {
            for (uint32_t i = bytes / 8; i > 0; --i, x += 8, y += 8) {
                std::uint64_t t;
                std::memcpy(&t, x, 8);
                std::memcpy(x, y, 8);
                std::memcpy(y, &t, 8);
            }
        } else {
            for (uint32_t i = bytes; i > 0; --i, ++x, ++y) {
                const unsigned char t = *x;
                *x = *y;
                *y = t;
            }
        }
    };
    auto med3 = [compare](unsigned char* p, unsigned char* q, unsigned char* r) {
        return compare(p, q) < 0 ? (compare(q, r) < 0 ? q : (compare(p, r) < 0 ? r : p))
                                 : (compare(q, r) > 0 ? q : (compare(p, r) < 0 ? p : r));
    };
    for (;;) {
        const int swaptype = ((reinterpret_cast<std::uintptr_t>(a) & 7) != 0 || (es & 7) != 0) ? 2 : (es == 8 ? 0 : 1);
        auto swap = [&](unsigned char* x, unsigned char* y) { swapfunc(x, y, swaptype == 0 ? 8u : es, swaptype); };
        int swapCnt = 0;
        if (n < 7) {
            for (unsigned char* pm = a + es; pm < a + n * es; pm += es)
                for (unsigned char* pl = pm; pl > a && compare(pl - es, pl) > 0; pl -= es)
                    swap(pl, pl - es);
            return;
        }
        unsigned char* pm = a + (n / 2) * es;
        if (n > 7) {
            unsigned char* pl = a;
            unsigned char* pn = a + (n - 1) * es;
            if (n > 40) {
                const uint32_t d = (n / 8) * es;
                pl = med3(pl, pl + d, pl + 2 * d);
                pm = med3(pm - d, pm, pm + d);
                pn = med3(pn - 2 * d, pn - d, pn);
            }
            pm = med3(pl, pm, pn);
        }
        swap(a, pm);
        unsigned char* pa = a + es;
        unsigned char* pb = pa;
        unsigned char* pc = a + (n - 1) * es;
        unsigned char* pd = pc;
        for (;;) {
            int r;
            while (pb <= pc && (r = compare(pb, a)) <= 0) {
                if (r == 0) {
                    swapCnt = 1;
                    swap(pa, pb);
                    pa += es;
                }
                pb += es;
            }
            while (pb <= pc && (r = compare(pc, a)) >= 0) {
                if (r == 0) {
                    swapCnt = 1;
                    swap(pc, pd);
                    pd -= es;
                }
                pc -= es;
            }
            if (pb > pc)
                break;
            swap(pb, pc);
            swapCnt = 1;
            pb += es;
            pc -= es;
        }
        if (swapCnt == 0) {
            for (unsigned char* q = a + es; q < a + n * es; q += es)
                for (unsigned char* pl = q; pl > a && compare(pl - es, pl) > 0; pl -= es)
                    swap(pl, pl - es);
            return;
        }
        unsigned char* const pn = a + n * es;
        std::int32_t r = std::min<std::int32_t>(static_cast<std::int32_t>(pa - a), static_cast<std::int32_t>(pb - pa));
        if (r > 0)
            swapfunc(a, pb - r, static_cast<uint32_t>(r), swaptype);
        r = std::min<std::int32_t>(static_cast<std::int32_t>(pd - pc),
                                   static_cast<std::int32_t>(pn - pd) - static_cast<std::int32_t>(es));
        if (r > 0)
            swapfunc(pb, pn - r, static_cast<uint32_t>(r), swaptype);
        if (static_cast<uint32_t>(pb - pa) > es)
            qsort(a, static_cast<uint32_t>(pb - pa) / es, es, compare);
        if (static_cast<uint32_t>(pd - pc) > es) {
            a = pn - (pd - pc);
            n = static_cast<uint32_t>(pd - pc) / es;
            continue;
        }
        return;
    }
}

inline void MovieExit(int32_t* movieWork);
inline void MovieInit(int32_t* movieWork);

inline void MovieInit(int32_t* movieWork);
inline void MovieExit(int32_t* movieWork);
// Exact port of moviePlayScriptEntry (RETAIL MANAGER 0x402F1D98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E4A78 -- clears mpegPlayStrNumber (0x403231F0) on exit
// mpegStart's script object: one whole movie, then mpegChkPlaying's state goes to -1.
inline void moviePlayScriptEntry() {
    int32_t* const movieWork = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::movieWork));
    int32_t& mpegMovieId = ::mpegMovieId();
    int32_t& mpegPlayState = ::mpegPlayState();
    MovieInit(movieWork);
    strFileOpen(static_cast<uint32_t>(mpegMovieId));
    mpegPlayState = 1;
    playPss(movieWork);
    strFileClose();
    MovieExit(movieWork);
    mpegPlayState = -1;
    mpegMovieId = -1;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::mpegPlayStrNumber)) = 0;
}

// Exact port of mpegSetupBlockDescriptors (PREVIEW MANAGER 0x402EC6D0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSetupBlockDescriptors is hookable
// 290 instructions, leaf.  Fills the two 28-byte macroblock descriptors of the current
// plane (+72 and +184) and latches a kernel address into the plane header.
inline void mpegSetupBlockDescriptors(uint8_t* base,       // a0
                                      const int32_t* src,  // a1: 0x4013c794 `lw a3,16(a1)`, 0x4013c7a0 `lw t1,0(a1)`
                                      int32_t offsetX,     // a2
                                      int32_t offsetY,     // a3
                                      int32_t blockX,      // t0
                                      int32_t blockW,      // t1
                                      int32_t adjX,        // t2
                                      int32_t blockY,      // t3
                                      int32_t sizeX,       // callee sp+176 (caller sp+0)
                                      int32_t sizeY,       // callee sp+184 (caller sp+8)
                                      int32_t shift,       // callee sp+192 (caller sp+16)
                                      int32_t lutIdx       // callee sp+200 (caller sp+24)
) {
    AOM_MOD_HOOK(mpegSetupBlockDescriptors, base, src, offsetX, offsetY, blockX, blockW, adjX, blockY, sizeX, sizeY,
                 shift, lutIdx);
    const int32_t frameIdx = *reinterpret_cast<int32_t*>(base + 2080);  // +0x820
    const int32_t bufBase = *reinterpret_cast<int32_t*>(base + 2096);   // +0x830
    const int32_t planeIdx = *reinterpret_cast<int32_t*>(base + 1740 + frameIdx * 320);

    uint8_t* const planeRow = base + frameIdx * 320 + 1440;
    uint8_t* const mb16 = planeRow + planeIdx * 28 + 72;
    uint8_t* const mb8 = planeRow + planeIdx * 28 + 184;
    uint8_t* const planePtr = base + planeIdx * 4 + frameIdx * 320;

    int32_t pixY = (shift != 0) ? ((sizeY >> 1) << 1) : (sizeY >> 1);
    pixY += blockY + blockX + offsetX;
    const int32_t pixX = (sizeX >> 1) + adjX;

    const int32_t srcStride = src[4];
    const int32_t srcBase = src[0];

    const int32_t blk16X = pixX >> 4;
    const int32_t blk16Y = pixY >> 4;
    const int32_t coord16 = blk16X * srcStride + blk16Y;
    const int32_t row16 = srcBase + coord16 * 384;
    const int32_t row16Next = srcBase + (coord16 + srcStride) * 384;
    const int32_t subX = pixX - (blk16X << 4);
    const int32_t subY = pixY - (blk16Y << 4);

    *reinterpret_cast<int32_t*>(mb16 + 4) = subX;
    *reinterpret_cast<int32_t*>(planePtr + 1448) = row16;      // +0x5a8
    *reinterpret_cast<int32_t*>(planePtr + 1464) = row16Next;  // +0x5b8
    *reinterpret_cast<int32_t*>(mb16 + 0) = bufBase + ((offsetY + blockX) << 5);

    if ((sizeY & 1) != 0) {
        if (subY + (blockW << shift) < 16) {
            *reinterpret_cast<int32_t*>(mb16 + 8) = blockW;
            *reinterpret_cast<int32_t*>(mb16 + 12) = 0;
        } else {
            const int32_t lim = (16 >> shift) - (subY >> shift) - 1;
            *reinterpret_cast<int32_t*>(mb16 + 8) = lim;
            *reinterpret_cast<int32_t*>(mb16 + 12) = blockW - lim;
        }
    } else {
        if (subY + (blockW << shift) < 17) {
            *reinterpret_cast<int32_t*>(mb16 + 8) = blockW;
            *reinterpret_cast<int32_t*>(mb16 + 12) = 0;
        } else {
            const int32_t lim = (16 >> shift) - (subY >> shift);
            *reinterpret_cast<int32_t*>(mb16 + 8) = lim;
            *reinterpret_cast<int32_t*>(mb16 + 12) = blockW - lim;
        }
    }

    // base+2172 is re-read at 0x4013ca40; `texRow` is latched under the FIRST read
    // (0x4013c890) and consumed under the second, so the two are deliberately separate.
    int32_t texRow;
    if (*reinterpret_cast<int32_t*>(base + 2172) == 0) {  // +0x87c
        const int32_t frameIdx2 = *reinterpret_cast<int32_t*>(base + 2080);
        texRow = *reinterpret_cast<int32_t*>(base + frameIdx2 * 320 + 1440) + planeIdx * 1536;
        *reinterpret_cast<int32_t*>(mb16 + 20) = texRow + (subY << 4);
        *reinterpret_cast<int32_t*>(mb16 + 24) = texRow + (subY << 4) + 768;
    } else {
        texRow = row16;
        *reinterpret_cast<int32_t*>(mb16 + 20) = row16 + (subY << 4);
        *reinterpret_cast<int32_t*>(mb16 + 24) = row16Next + (subY << 4);
    }
    *reinterpret_cast<int32_t*>(mb16 + 16) = 16 << shift;

    const int32_t key1 = (lutIdx << 2) | ((sizeX & 1) << 1) | (sizeY & 1);

    const int32_t biasX = sizeX + static_cast<int32_t>(static_cast<uint32_t>(sizeX) >> 31);
    const int32_t biasY = sizeY + static_cast<int32_t>(static_cast<uint32_t>(sizeY) >> 31);
    const int32_t halfX = biasX >> 1;  // == sizeX / 2
    const int32_t halfY = biasY >> 1;  // == sizeY / 2
    // NOT sizeX/4: the binary reuses the /2 rounding bias for a >>2 (0x4013c900/0x4013c91c).
    const int32_t quartX = biasX >> 2;
    const int32_t quartY = biasY >> 2;

    const int32_t pix8X = quartX + (adjX >> 1);
    int32_t pix8Y = (shift != 0) ? (quartY << 1) : quartY;
    pix8Y += (blockY >> 1) + (blockX >> 1) + offsetX;

    const int32_t blk8X = pix8X >> 3;
    const int32_t blk8Y = pix8Y >> 3;
    const int32_t sub8X = pix8X - (blk8X << 3);
    const int32_t sub8Y = pix8Y - (blk8Y << 3);
    const int32_t halfW = blockW >> 1;

    *reinterpret_cast<int32_t*>(mb8 + 4) = sub8X;
    *reinterpret_cast<int32_t*>(mb8 + 0) = bufBase + (((offsetY + (blockX >> 1)) << 4) + 512);

    if ((halfY & 1) != 0) {
        if (sub8Y + (halfW << shift) < 8) {
            *reinterpret_cast<int32_t*>(mb8 + 8) = halfW;
            *reinterpret_cast<int32_t*>(mb8 + 12) = 0;
        } else {
            const int32_t lim = (8 >> shift) - (sub8Y >> shift) - 1;
            *reinterpret_cast<int32_t*>(mb8 + 8) = lim;
            *reinterpret_cast<int32_t*>(mb8 + 12) = halfW - lim;
        }
    } else {
        if (sub8Y + (halfW << shift) < 9) {
            *reinterpret_cast<int32_t*>(mb8 + 8) = halfW;
            *reinterpret_cast<int32_t*>(mb8 + 12) = 0;
        } else {
            const int32_t lim = (8 >> shift) - (sub8Y >> shift);
            *reinterpret_cast<int32_t*>(mb8 + 8) = lim;
            *reinterpret_cast<int32_t*>(mb8 + 12) = halfW - lim;
        }
    }

    const int32_t deltaOff = (((blk8X - blk16X) << 1) + (blk8Y - blk16Y)) * 384;
    const int32_t off8 = (sub8Y << 3) + 256;

    if (*reinterpret_cast<int32_t*>(base + 2172) == 0) {
        *reinterpret_cast<int32_t*>(mb8 + 20) = texRow + deltaOff + off8;
        *reinterpret_cast<int32_t*>(mb8 + 24) = texRow + deltaOff + (sub8Y << 3) + 1024;
    } else {
        // 0x4013ca7c is an UNSIGNED compare (sltiu), and only the +20 lane is rebased.
        if (static_cast<uint32_t>(deltaOff + off8) < 769u) {
            *reinterpret_cast<int32_t*>(mb8 + 20) = row16 + deltaOff + off8;
        } else {
            *reinterpret_cast<int32_t*>(mb8 + 20) = row16Next + deltaOff + off8 - 768;
        }
        *reinterpret_cast<int32_t*>(mb8 + 24) = row16Next + deltaOff + off8;
    }
    *reinterpret_cast<int32_t*>(mb8 + 16) = 8 << shift;

    const int32_t key2 = (lutIdx << 2) | ((halfX & 1) << 1) | (halfY & 1);

    const int32_t* const predLut16 =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::mpegPredLut16));
    const int32_t* const predLut8 =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::mpegPredLut8));

    // 0x4013cadc re-reads base+2080, so the three tail accesses address the plane through a
    // FRESH frameIdx (with the planeIdx*4 latched at 0x4013c7b4), not the entry copy.
    const int32_t frameIdxT = *reinterpret_cast<int32_t*>(base + 2080);
    int32_t* const planeSlot = reinterpret_cast<int32_t*>(base + 1740 + frameIdxT * 320);
    uint8_t* const planePtrT = base + planeIdx * 4 + frameIdxT * 320;

    *reinterpret_cast<int32_t*>(planePtrT + 1480) = predLut16[key1];  // +0x5c8
    *planeSlot = *planeSlot + 1;
    *reinterpret_cast<int32_t*>(planePtrT + 1496) = predLut8[key2];  // +0x5d8
}

}  // namespace manager
