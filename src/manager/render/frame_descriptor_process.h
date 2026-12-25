#pragma once

#include <cstdint>
#include <cstdio>  // std::snprintf -- the host equivalent of the sceSnprintf import below
#include "../mpeg/mpeg_work_rec_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

inline void _sceMpegError(int32_t mpegCtx, int32_t message);
inline void mpegBitstreamNoop(int mpegCtx, uint32_t* bitstreamState);
inline void _sceMpegCscStoreRefImage(int32_t mpegObj, int32_t transferDesc);

// Exact port of frameDescriptorProcess (PREVIEW MANAGER 0x402E7AF8)
// Name invented: not in the binary
// UPGRADED: mods -- frameDescriptorProcess is hookable
inline void frameDescriptorProcess(int64_t mpegCtx, int64_t frameRecAddr) {
    AOM_MOD_HOOK(frameDescriptorProcess, mpegCtx, frameRecAddr);
    namespace pm = ::kernel::ps2mem;
    bool bufferFits;
    int64_t flagsBit5;
    // Low-4GB arena: errMsg goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_errMsg = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 256, 0x10);
    uint8_t* const errMsg = reinterpret_cast<uint8_t*>(s_errMsg);

    MpegWorkRec19A0* const work = pm::ps2ptr<MpegWorkRec19A0>(static_cast<std::uint32_t>(mpegCtx));
    // work->word868 is the sceMpeg record: +0x10 pts, +0x18 dts, +0x20 flags.
    int32_t mpegRec = work->word868;
    int64_t* const ptsOut = pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x10));
    uint64_t* const dtsOut = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x18));
    uint64_t* const flagsOut = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x20));
    MpegFrameRec68* const frame = pm::ps2ptr<MpegFrameRec68>(static_cast<std::uint32_t>(frameRecAddr));

    if (work->word8C == 0) {
        *ptsOut = frame->dword18;
    } else {
        const int64_t framePts = frame->dword18;
        if (framePts < 0) {
            if (work->word98 < 0) {
                *ptsOut = framePts;
            } else {
                const uint32_t oddProducts = work->word9C;
                const uint64_t stepCount = (uint64_t)(int32_t)work->dwordA0;
                const uint64_t period = work->dword90;
                const uint64_t stepCountOdd = stepCount & 1;
                // 0x402E7B88 `jal __muldi3`, a0 = ld obj+0x90, a1 = sext32(ld obj+0xa0).
                const int64_t periodTimesSteps = static_cast<int64_t>(period) * static_cast<int64_t>(stepCount);
                *pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x10)) =
                    (int64_t)(int32_t)(work->word98 + (int32_t)((uint64_t)(periodTimesSteps << 0x1f) >> 0x20) +
                                       ((uint32_t)stepCountOdd & oddProducts & 1 & (uint32_t)period & 1));
                mpegRec = work->word868;
                if ((stepCountOdd & work->dword90) != 0) {
                    work->word9C = work->word9C + 1;
                }
            }
        } else {
            *ptsOut = framePts;
        }
    }

    if (work->word108 == 2) {
        if (work->dword100 < 0) {
            flagsBit5 = (int64_t)frame->word40;
        } else {
            *ptsOut = work->dword100;
            work->word108 = 0;
            work->dword100 = -1;
            flagsBit5 = (int64_t)frame->word40;
        }
    } else {
        flagsBit5 = (int64_t)frame->word40;
    }

    const int32_t flagsBit6 = frame->word3C;
    const int32_t flagsBit8 = frame->word34;
    const int32_t flagsLow = frame->word2C;
    const int32_t flagsBit7 = frame->word38;
    const int32_t flagsBit3 = frame->word30;
    *dtsOut = frame->dword20;
    *flagsOut = (int64_t)flagsBit8 << 8 | (int64_t)flagsLow | flagsBit5 << 5 | (int64_t)flagsBit6 << 6 |
                (int64_t)flagsBit7 << 7 | (int64_t)flagsBit3 << 3;
    const int64_t flags = *pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x20));
    work->word98 = *pm::ps2ptr<uint32_t>(static_cast<uint32_t>(mpegRec + 0x10));
    const uint32_t codingEntry =
        *pm::ps2ptr<uint32_t>(static_cast<uint32_t>(((uint32_t)((uint64_t)(flags << 0x1b) >> 0x20) & 0xf) * 4 +
                                                    static_cast<std::int32_t>(cell::manager::mpegPictureCodingTable)));
    work->wordE0 = frame->word5C;
    work->dwordA0 = (uint64_t)codingEntry;
    work->wordE4 = frame->word60;
    work->wordC8 = frame->word44;
    work->wordCC = frame->word48;
    work->wordD0 = frame->word4C;
    work->wordD4 = frame->word50;
    work->wordD8 = frame->word54;
    work->wordDC = frame->word58;

    if (work->wordF4 == 0) {
        bufferFits = frame->word0C * frame->word10 <= work->wordF8;
    } else {
        bufferFits = false;
        if (frame->word04 <= work->wordF0) {
            bufferFits = frame->word08 <= work->wordF4;
        }
    }

    if (!bufferFits) {
        std::snprintf(reinterpret_cast<char*>(errMsg), 0x100,
                      pm::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mpegErrBufferTooSmall)),
                      static_cast<uint32_t>(frame->word04), static_cast<uint32_t>(frame->word08));
        _sceMpegError(static_cast<int32_t>(mpegCtx), static_cast<int32_t>(reinterpret_cast<uintptr_t>(errMsg)));
        return;
    }

    if (frame->word28 == 1) {
        if (work->wordC4 == 0) {
            mpegBitstreamNoop(static_cast<int>(mpegCtx),
                              reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(frameRecAddr)));
        } else {
            // 40137d4c `daddu a1,s3,zero` sits in the delay slot of the `beq` at 40137d48, so it
            // runs on BOTH arms: a1 = frameRecAddr for this call as well as for the sibling above.
            _sceMpegCscStoreRefImage(static_cast<int32_t>(mpegCtx), static_cast<int32_t>(frameRecAddr));
        }
        if (work->word08 != 2) {
            work->word08 = 2;
            work->wordC0 = work->word128;
        }
        work->word834 = 1;
    }
}

// Exact port of frameRenderStateSetup (PREVIEW MANAGER 0x402E7DB8)
// Name invented: not in the binary
// UPGRADED: mods -- frameRenderStateSetup is hookable
inline void frameRenderStateSetup(int64_t mpegCtx, int64_t fieldRecA, int64_t fieldRecB) {
    AOM_MOD_HOOK(frameRenderStateSetup, mpegCtx, fieldRecA, fieldRecB);
    namespace pm = ::kernel::ps2mem;
    bool bufferFits;
    int64_t flagsBit5, flags2Bit5;
    // Low-4GB arena: errMsg goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_errMsg = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 256, 0x10);
    uint8_t* const errMsg = reinterpret_cast<uint8_t*>(s_errMsg);
    int32_t fieldFlag;

    MpegWorkRec19A0* const work = pm::ps2ptr<MpegWorkRec19A0>(static_cast<std::uint32_t>(mpegCtx));
    fieldFlag = 0;
    uint64_t firstRec = fieldRecB;
    uint64_t secondRec = fieldRecA;

    if (work->word184 == 2) {
        fieldFlag = 0x40;
        firstRec = fieldRecA;
        secondRec = fieldRecB;
    }

    // work->word868 is the sceMpeg record: +0x10 pts, +0x18 dts, +0x20 flags; +0x28.. the second field's.
    int32_t mpegRec = work->word868;
    int32_t fillPts = work->word8C;
    uint64_t* const dtsOut = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x18));
    uint64_t* const flagsOut = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x20));
    int64_t* const ptsOut = pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x10));
    MpegFrameRec68* const frame = pm::ps2ptr<MpegFrameRec68>(static_cast<std::uint32_t>(firstRec));

    if (fillPts == 0) {
        *ptsOut = frame->dword18;
    } else {
        const int64_t framePts = frame->dword18;
        if (framePts < 0) {
            if (work->word98 < 0) {
                *ptsOut = framePts;
            } else {
                const uint32_t oddProducts = work->word9C;
                const uint64_t stepCount = (uint64_t)(int32_t)work->dwordA0;
                const uint64_t period = work->dword90;
                const uint64_t stepCountOdd = stepCount & 1;
                // 0x402E7E84 `jal __muldi3`, a0 = ld obj+0x90, a1 = sext32(ld obj+0xa0).
                const int64_t periodTimesSteps = static_cast<int64_t>(period) * static_cast<int64_t>(stepCount);
                *pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x10)) =
                    (int64_t)(int32_t)(work->word98 + (int32_t)((uint64_t)(periodTimesSteps << 0x1f) >> 0x20) +
                                       ((uint32_t)stepCountOdd & oddProducts & 1 & (uint32_t)period & 1));
                mpegRec = work->word868;
                if ((stepCountOdd & work->dword90) == 0) {
                    fillPts = work->word8C;
                } else {
                    fillPts = work->word8C;
                    work->word9C = work->word9C + 1;
                }
            }
        } else {
            *ptsOut = framePts;
        }
    }

    if (work->word108 == 2) {
        if (work->dword100 < 0) {
            flagsBit5 = (int64_t)frame->word40;
        } else {
            *ptsOut = work->dword100;
            work->word108 = 0;
            work->dword100 = -1;
            flagsBit5 = (int64_t)frame->word40;
        }
    } else {
        flagsBit5 = (int64_t)frame->word40;
    }

    const int32_t flagsBit6 = frame->word3C;
    int64_t* const pts2Out = pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x28));
    const int32_t flagsBit7 = frame->word38;
    const int32_t flagsBit3 = frame->word30;
    const int32_t flagsBit8 = frame->word34;
    const int32_t flagsLow = frame->word2C;
    uint64_t* const dts2Out = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x30));
    *dtsOut = frame->dword20;
    uint64_t* const flags2Out = pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x38));
    *flagsOut = (int64_t)flagsBit8 << 8 | (int64_t)flagsLow | flagsBit5 << 5 | (int64_t)flagsBit6 << 6 |
                (int64_t)flagsBit7 << 7 | (int64_t)flagsBit3 << 3;
    const int32_t firstPts = *pm::ps2ptr<int32_t>(static_cast<uint32_t>(mpegRec + 0x10));
    work->dwordA0 = 1;
    work->word98 = firstPts;
    MpegFrameRec68* const frame2 = pm::ps2ptr<MpegFrameRec68>(static_cast<std::uint32_t>(secondRec));

    if (fillPts == 0) {
        *pts2Out = frame2->dword18;
    } else {
        const int64_t frame2Pts = frame2->dword18;
        if (frame2Pts < 0) {
            if (firstPts < 0) {
                *pts2Out = frame2Pts;
            } else {
                *pm::ps2ptr<int64_t>(static_cast<uint32_t>(mpegRec + 0x28)) =
                    (int64_t)(int32_t)(firstPts + (work->word9C & 1 & (uint32_t)work->dword90 & 1) +
                                       (int32_t)((uint64_t)(work->dword90 << 0x1f) >> 0x20));
                mpegRec = work->word868;
                if ((work->dword90 & 1) != 0) {
                    work->word9C = work->word9C + 1;
                }
            }
        } else {
            *pts2Out = frame2Pts;
        }
    }

    if (work->word108 == 2) {
        if (work->dword100 < 0) {
            flags2Bit5 = (int64_t)frame2->word40;
        } else {
            *pts2Out = work->dword100;
            work->word108 = 0;
            work->dword100 = -1;
            flags2Bit5 = (int64_t)frame2->word40;
        }
    } else {
        flags2Bit5 = (int64_t)frame2->word40;
    }

    const int32_t flags2Bit6 = frame2->word3C;
    const int32_t flags2Bit8 = frame2->word34;
    const int32_t flags2Low = frame2->word2C;
    const int32_t flags2Bit7 = frame2->word38;
    const int32_t flags2Bit3 = frame2->word30;
    *dts2Out = frame2->dword20;
    const int32_t heightLimit = work->wordF4;
    *flags2Out = (int64_t)flags2Bit8 << 8 | (int64_t)flags2Low | flags2Bit5 << 5 | (int64_t)flags2Bit6 << 6 |
                 (int64_t)flags2Bit7 << 7 | (int64_t)flags2Bit3 << 3;
    const uint32_t secondPts = *pm::ps2ptr<uint32_t>(static_cast<uint32_t>(mpegRec + 0x28));
    work->dwordA0 = 1;
    work->word98 = secondPts;
    const uint64_t flags = *pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x20));
    const uint64_t flags2 = *pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x38));
    work->wordE0 = frame->word5C;
    *pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x20)) = flags | (int64_t)fieldFlag;
    const uint32_t frameWord60 = frame->word60;
    *pm::ps2ptr<uint64_t>(static_cast<uint32_t>(mpegRec + 0x38)) = flags2 | (int64_t)fieldFlag;
    work->wordE4 = frameWord60;
    work->wordC8 = frame->word44;
    work->wordCC = frame2->word48;
    work->wordD4 = frame->word50;
    work->wordD8 = frame2->word54;
    MpegFrameRec68* const recA = pm::ps2ptr<MpegFrameRec68>(static_cast<uint32_t>((int32_t)fieldRecA));

    if (heightLimit == 0) {
        bufferFits = recA->word0C * recA->word10 <= work->wordF8;
    } else {
        bufferFits = false;
        if (recA->word04 <= work->wordF0) {
            bufferFits = recA->word08 <= heightLimit;
        }
    }

    if (!bufferFits) {
        // Same format string as the sibling above; see the note there.
        // 0x402E7E8C `jal sceSnprintf` (R_MIPS_26 sect=0 runtime-linked import) -> std::snprintf.
        std::snprintf(reinterpret_cast<char*>(errMsg), 0x100,
                      pm::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mpegErrBufferTooSmall)),
                      static_cast<uint32_t>(recA->word04), static_cast<uint32_t>(recA->word08));
        _sceMpegError(static_cast<int32_t>(mpegCtx), static_cast<int32_t>(reinterpret_cast<uintptr_t>(errMsg)));
        return;
    }

    if ((recA->word28 == 1) && (pm::ps2ptr<MpegFrameRec68>(static_cast<uint32_t>((int32_t)fieldRecB))->word28 == 1)) {
        recA->word10 = recA->word10 << 1;
        if (work->wordC4 == 0) {
            mpegBitstreamNoop(static_cast<int>(mpegCtx),
                              reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(fieldRecA)));
        } else {
            _sceMpegCscStoreRefImage(static_cast<int32_t>(mpegCtx), static_cast<int32_t>(fieldRecA));
        }
        recA->word10 = recA->word10 >> 1;
        if (work->word08 != 2) {
            work->word08 = 2;
            work->wordC0 = work->word128;
        }
        work->word834 = 1;
    }
}

}  // namespace manager

#include "particle_sprite_includes.h"
// === end transitional wrapper ===
