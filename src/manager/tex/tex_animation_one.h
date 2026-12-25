#pragma once
#include <cstddef>
#include "../../kernel/memory/ps2_memory.h"
#include "nto_header_struct.h"

// --- isys helpers ---
// (isysGroupForFirst, isysGroupForNext, isysRequestDeleteObj declared above)

// --- Global data tables (canonical home: tex/tex_init.h) ---
extern "C" int32_t texClutEntryCount[64];   // Palette/texture animation table
extern "C" uint8_t texCsm1IndexTable[256];  // Palette index remap table

// Exact port of texAnimationOne (RETAIL MANAGER 0x4022E6B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022B0B8 -- the frame rate is 25 (PAL) or 29.97, the CLUT step needs a frame delta and wraps by its period
// UPGRADED: mods -- texAnimationOne is hookable
//   UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools,
//   so the interleaving of the one integer and the two float parameters is not decidable
//   from the code.  CHOICE: (int32_t, float, float) -- the order that call site already
//   assumes; tie-breaker is keeping the existing call site consistent.
//   Data: texClutEntryCount[psm & 0x3f] is the CLUT entry count (0x4007B490/94 HI16/LO16,
//   sect=10 PROGBITS so the decoded pair is already applied) and texCsm1IndexTable is the GS
//   CSM1 8-bit CLUT index remap; both are defined in link/link_globals.cpp.
inline float texAnimationOne(int32_t texObj, float startTime, float deltaTime) {
    AOM_MOD_HOOK(texAnimationOne, texObj, startTime, deltaTime);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    float fTime = startTime;  // 0x4007B0C4 mov.s f23,f12
    // Each use re-reads displaymode: 25.0f when it is 1 (PAL), else 0x41EFC28F (29.97f).
    auto fps = []() -> float { return ::kernel::platform::displaymode() == 1 ? 25.0f : 0x1.df851ep+4f; };
    if (deltaTime == 0.0f)
        return fTime;  // 0x4007B0C8/F4 -> 0x4007B914

    int32_t iOldFrame = (int32_t)fTime;  // 0x4007B104/08 cvt.w.s/mfc1 a0
    int32_t iBase = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<TexObject>(static_cast<uint32_t>(texObj))->ntoHeader);  // 0x4007B10C lw s3,32(v0)
    NtoHeader* nto = ::kernel::ps2mem::ps2ptr<NtoHeader>(static_cast<uint32_t>(iBase));
    int32_t iVar = iBase + static_cast<int32_t>(offsetof(NtoHeader, scroll));  // 0x4007B120 addiu s0,s3,32
    TexClutScrollParam* scroll = ::kernel::ps2mem::ps2ptr<TexClutScrollParam>(static_cast<uint32_t>(iVar));
    TexClutRecord* pw = ::kernel::ps2mem::ps2ptr<TexClutRecord>(nto->clutRecord);
    float fBias = scroll->phaseOffset;
    float fScale = scroll->phaseScale;
    int32_t iUEnable = scroll->waveBaseX;
    fTime = ps2_fadd(fTime, ps2_fmul(deltaTime, fps()));                           // 0x4007B110/130
    float fCycle = ps2_fmul(ps2_fadd(fTime, fBias), fScale);                       // 0x4007B138/144 (f22)
    int32_t iFrameDelta = (int32_t)fTime - iOldFrame;                              // 0x4007B13C/40/48 (s5)
    float fPhase = ps2_fmul(ps2_fadd(fCycle, fCycle), 0x1.921fb4p+1f);             // 0x4007B14C/50 (f21, 0x40490FDA)

    // --- U channel: 0x4007B150..0x4007B288 -------------------------------------------
    if (iUEnable == 0) {
        pw->strowX = 0;  // 0x4007B288 sh zero,0(s1)
    } else {
        uint32_t uIdx = scroll->waveBaseXHalves[0];  // 0x4007B160 lhu s2,16(s0)
        if (scroll->baseSwingX != 0) {               // 0x4007B158/5C
            float fRate = scroll->baseSwingPeriodX;  // 0x4007B164 lwc1 f12,32(s0)
            if (fRate != 0.0f) {                     // 0x4007B168/6C bc1tl
                float fCos = ::kernel::iosGetCosf(::vu0::ps2_div(fPhase, ps2_fmul(fRate, fps())));  // 0x4007B174..84
                float fV = ps2_fmul((float)scroll->baseSwingX, fCos);                               // 0x4007B18C..9C
                uint32_t uAdd = (uint32_t)(int32_t)fV;                                       // 0x4007B1A4/A8
                if (2147483648.0f <= fV)                                           // 0x4007B1A0/AC c.ole.s/bc1f
                    uAdd = (uint32_t)(int32_t)ps2_fsub(fV, 2147483648.0f) | 0x80000000u;  // 0x4007B1B4..C4
                uIdx = (uIdx + uAdd) & 0xffffu;                                    // 0x4007B1B0/C8/CC
            }
        }
        float fPeriod = ps2_fmul(scroll->wavePeriodX, fps());  // 0x4007B1D8/E4/EC mul.s f20
        if (scroll->periodSwingX != 0.0f) {             // 0x4007B1D0/D4/DC/E8
            float fRate2 = scroll->periodSwingPeriodX;  // 0x4007B1F0 lwc1 f12,56(s0)
            if (fRate2 != 0.0f) {                       // 0x4007B1F4/F8
                float fCos2 = ::kernel::iosGetCosf(::vu0::ps2_div(fPhase, ps2_fmul(fRate2, fps())));  // 0x4007B200..10
                fPeriod = ps2_fadd(fPeriod, ps2_fmul(scroll->periodSwingX, fCos2));                   // 0x4007B218..20
            }
        }
        float fCos3 = ::kernel::iosGetCosf(::vu0::ps2_div(fPhase, fPeriod));  // 0x4007B22C/30
        float fIdx = (float)(int32_t)uIdx;                                    // 0x4007B238/3C
        float fOut = ps2_fadd(ps2_fmul(fCos3, fIdx), fIdx);                   // 0x4007B248/4C
        uint32_t uOut = (uint32_t)(int32_t)fOut;                              // 0x4007B254/58
        if (2147483648.0f <= fOut)                                            // 0x4007B250/5C
            uOut = (uint32_t)(int32_t)ps2_fsub(fOut, 2147483648.0f) | 0x80000000u;  // 0x4007B264..74
        pw->strowX = (uint16_t)(uOut & kTexClutScrollWrapMask);               // 0x4007B260/78/80
    }

    // --- V channel: 0x4007B28C..0x4007B3C8 -------------------------------------------
    if (scroll->waveBaseY == 0) {
        pw->strowY = 0;  // 0x4007B294 sh zero,4(s1)
    } else {
        uint32_t uIdx = scroll->waveBaseYHalves[0];  // 0x4007B2A0 lhu s2,20(s0)
        if (scroll->baseSwingY != 0) {               // 0x4007B298/9C
            float fRate = scroll->baseSwingPeriodY;  // 0x4007B2A4 lwc1 f1,36(s0)
            if (fRate != 0.0f) {                     // 0x4007B2AC/B0 bc1tl
                float fSin = ::kernel::iosGetSinf(::vu0::ps2_div(fPhase, ps2_fmul(fRate, fps())));  // 0x4007B2B8..D0
                float fV = ps2_fmul((float)scroll->baseSwingY, fSin);                               // 0x4007B2D8..E8
                uint32_t uAdd = (uint32_t)(int32_t)fV;                                       // 0x4007B2F0/F4
                if (2147483648.0f <= fV)                                                     // 0x4007B2EC/F8
                    uAdd = (uint32_t)(int32_t)ps2_fsub(fV, 2147483648.0f) | 0x80000000u;     // 0x4007B300..10
                uIdx = (uIdx + uAdd) & 0xffffu;                                              // 0x4007B2FC/14/18
            }
        }
        float fPeriod = ps2_fmul(scroll->wavePeriodY, fps());  // 0x4007B324/30/38 mul.s f20
        if (scroll->periodSwingY != 0.0f) {             // 0x4007B31C/20/28/34
            float fRate2 = scroll->periodSwingPeriodY;  // 0x4007B33C lwc1 f12,60(s0)
            if (fRate2 != 0.0f) {                       // 0x4007B340/44
                float fSin2 = ::kernel::iosGetSinf(::vu0::ps2_div(fPhase, ps2_fmul(fRate2, fps())));  // 0x4007B34C..5C
                fPeriod = ps2_fadd(fPeriod, ps2_fmul(scroll->periodSwingY, fSin2));                   // 0x4007B364..6C
            }
        }
        float fSin3 = ::kernel::iosGetSinf(::vu0::ps2_div(fPhase, fPeriod));  // 0x4007B378/7C
        float fIdx = (float)(int32_t)uIdx;                                    // 0x4007B384/88
        float fOut = ps2_fadd(ps2_fmul(fSin3, fIdx), fIdx);                   // 0x4007B394/98
        uint32_t uOut = (uint32_t)(int32_t)fOut;                              // 0x4007B3A0/A4
        if (2147483648.0f <= fOut)                                            // 0x4007B39C/A8
            uOut = (uint32_t)(int32_t)ps2_fsub(fOut, 2147483648.0f) | 0x80000000u;  // 0x4007B3B0..C0
        pw->strowY = (uint16_t)(uOut & kTexClutScrollWrapMask);               // 0x4007B3AC/C4/C8
    }

    // --- constant U/V scroll: 0x4007B3CC..0x4007B48C ----------------------------------
    if (scroll->scrollStepX != 0) {                                             // 0x4007B3CC/D0 beql
        float fOfs = ps2_fmul((float)scroll->scrollStepX, fCycle);              // 0x4007B3D8..E8
        uint32_t uOfs = (uint32_t)(int32_t)fOfs;                                // 0x4007B3F0/F4
        if (2147483648.0f <= fOfs)                                              // 0x4007B3EC/F8 bc1fl
            uOfs = (uint32_t)(int32_t)ps2_fsub(fOfs, 2147483648.0f) | 0x80000000u;  // 0x4007B400..10
        uOfs = uOfs & kTexClutScrollWrapMask;                                   // 0x4007B418
        pw->unused_02 = (uint16_t)uOfs;                                         // 0x4007B41C sh v1,2(s1)
        pw->strowX = (uint16_t)((pw->strowX + uOfs) & kTexClutScrollWrapMask);  // 0x4007B3FC/14/20/24/28
    }
    if (scroll->scrollStepY != 0) {                                             // 0x4007B42C/30 beql
        float fOfs = ps2_fmul((float)scroll->scrollStepY, fCycle);              // 0x4007B438..48
        uint32_t uOfs = (uint32_t)(int32_t)fOfs;                                // 0x4007B450/54
        if (2147483648.0f <= fOfs)                                              // 0x4007B44C/58 bc1fl
            uOfs = (uint32_t)(int32_t)ps2_fsub(fOfs, 2147483648.0f) | 0x80000000u;  // 0x4007B460..70
        uOfs = uOfs & kTexClutScrollWrapMask;                                   // 0x4007B478
        pw->unused_06 = (uint16_t)uOfs;                                         // 0x4007B47C sh v1,6(s1)
        pw->strowY = (uint16_t)((pw->strowY + uOfs) & kTexClutScrollWrapMask);  // 0x4007B45C/74/80/84/88
    }

    // --- CLUT (palette) animation: 0x4007B490..0x4007B910 -----------------------------
    uint32_t uPsm = nto->format;  // 0x4007B48C/34 lw v0,28(s3)
    if (texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask] == 0)
        return fTime;  // 0x4007B498..AC -> 0x4007B918
    if (scroll->indexStep == 0)
        return fTime;  // 0x4007B4B0/B4 -> 0x4007B91C
    if (iFrameDelta == 0)
        return fTime;  // 4022ebbc beql s5,zero

    int32_t iWork = ::kernel::iosDlGetWorkBufId();                                     // 0x4007B4BC
    uPsm = nto->format;                                                                // 0x4007B4C4 lw a2,28(s3)
    uint32_t uLo = scroll->windowEndA;                                                 // 0x4007B4CC lw a1,64(s0)
    int32_t iDst = static_cast<int32_t>(pw->clutBuffers[1 + iWork]);                   // 0x4007B4C8/D0/D8 (+0x44)
    int32_t iSrc = static_cast<int32_t>(pw->clutBuffers[0]);                           // 0x4007B4F0 lw t3,64(s1)
    if (!(uLo < (uint32_t)texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask])) {   // 0x4007B4D4..EC sltu
        uLo = (uint32_t)(texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask] - 1);  // 0x4007B4F4
        scroll->windowEndA = uLo;                                                      // 0x4007B4F8
        uPsm = nto->format;                                                            // 0x4007B500
    }
    uint32_t uHi = scroll->windowEndB;                                                 // 0x4007B508 lw a0,68(s0)
    if (!(uHi < (uint32_t)texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask])) {   // 0x4007B504..1C sltu/bnel
        uHi = (uint32_t)(texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask] - 1);  // 0x4007B524
        scroll->windowEndB = uHi;                                                      // 0x4007B528
    }
    uint32_t uMin, uMax;
    if (uHi < uLo) {
        uMin = uHi;
        uMax = uLo;
    }  // 0x4007B530..3C
    else {
        uMin = uLo;
        uMax = uHi;
    }  // 0x4007B538/48
    int32_t iRange = (int32_t)(uMax - uMin) + 1;  // 0x4007B550/54 (t0)

    uint32_t uTick = (uint32_t)pw->scrollPhase + (uint32_t)iFrameDelta;  // 0x4007B54C/58
    pw->scrollPhase = (uint16_t)uTick;                                   // 0x4007B55C sh v0,10(s1)
    uint32_t uT16 = uTick & 0xffffu;                                     // 0x4007B560
    int32_t iPeriod = scroll->period;                                    // 4022ec64 lw a0,72(s0)
    float fBlend;
    if (iPeriod == 0 || iPeriod < (int32_t)uT16) {                      // 4022ec68/74
        pw->scrollPhase = (uint16_t)(uTick - scroll->periodHalves[0]);  // 4022ec80..90
        fBlend = 0.0f;
        pw->scrollIndex = (uint16_t)(pw->scrollIndex + scroll->indexStepHalves[0]);  // 4022ec84..a0
    } else {
        fBlend = ::vu0::ps2_div((float)(int32_t)uT16, (float)iPeriod);  // 4022eca8..c0
    }

    uPsm = nto->format;                                                // 0x4007B5AC lw a2,28(s3)
    if (texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask] > 0) {  // 0x4007B5C0/C4 blez -> 0x4007B8A8
        int32_t i = 0;                                                 // t5
        int32_t iOff = 0;                                              // t6
        const uint8_t* pSwz = &texCsm1IndexTable[0];                   // 0x4007B5E4 (t7)
        do {
            if (i < (int32_t)uMin || (int32_t)uMax < i) {  // 0x4007B5E8..F8 -> 0x4007B870
                *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(iDst + iOff)) =
                    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(iSrc + iOff));  // 0x4007B870..78
            } else if (scroll->blend != 0) {                                                  // 0x4007B600/04
                // two-index blend: 0x4007B60C..0x4007B7B8
                int32_t iA = i + (int16_t)pw->scrollIndex;  // 0x4007B608/10 lh v0,8(s1)
                int32_t iB = iA + scroll->indexStep;        // 0x4007B60C/1C
                if (iA < (int32_t)uMin) {                   // 0x4007B614/18
                    do {
                        iA += iRange;
                    } while (iA < (int32_t)uMin);  // 0x4007B620..40
                }
                while ((int32_t)uMax < iA)
                    iA -= iRange;          // 0x4007B648..68
                if (iB < (int32_t)uMin) {  // 0x4007B66C/70
                    do {
                        iB += iRange;
                    } while (iB < (int32_t)uMin);  // 0x4007B678..98
                }
                while ((int32_t)uMax < iB)
                    iB -= iRange;        // 0x4007B6A0..C0
                int32_t iDstOff = iOff;  // 0x4007B714 addu a3,t4,t6
                if ((uPsm & ::manager::kNtoFormatPsmMask) == ::manager::kGsPsmT8 ||
                    (uPsm & ::manager::kNtoFormatPsmMask) == ::manager::kGsPsmT8H) {  // 0x4007B6C4..D0 (t9=19,t8=27)
                    iA = (int32_t)texCsm1IndexTable[iA];                              // 0x4007B6E0
                    iB = (int32_t)texCsm1IndexTable[iB];                              // 0x4007B6E4
                    iDstOff = (int32_t)(*pSwz) << 2;                                  // 0x4007B6E8/F8/704
                }
                const uint8_t* pA = ::kernel::ps2mem::ps2ptr<const uint8_t>(
                    static_cast<uint32_t>(iSrc + iA * 4));  // 0x4007B6EC/F4 (a2)
                const uint8_t* pB = ::kernel::ps2mem::ps2ptr<const uint8_t>(
                    static_cast<uint32_t>(iSrc + iB * 4));  // 0x4007B6F0/FC (a1)
                uint8_t* pOut = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(iDst + iDstOff));  // (a3)
                pOut[0] = (uint8_t)(pA[0] + (int32_t)ps2_fmul((float)(int32_t)((uint32_t)pB[0] - (uint32_t)pA[0]),
                                                              fBlend));  // 0x4007B718..3C
                pOut[1] = (uint8_t)(pA[1] + (int32_t)ps2_fmul((float)(int32_t)((uint32_t)pB[1] - (uint32_t)pA[1]),
                                                              fBlend));  // 0x4007B740..64
                pOut[2] = (uint8_t)(pA[2] + (int32_t)ps2_fmul((float)(int32_t)((uint32_t)pB[2] - (uint32_t)pA[2]),
                                                              fBlend));  // 0x4007B768..8C
                pOut[3] = (uint8_t)(pA[3] + (int32_t)ps2_fmul((float)(int32_t)((uint32_t)pB[3] - (uint32_t)pA[3]),
                                                              fBlend));  // 0x4007B790..B8
            } else {
                // single-index copy: 0x4007B7C0..0x4007B868
                int32_t iA = i + (int16_t)pw->scrollIndex;  // 0x4007B608/7C0
                if (iA < (int32_t)uMin) {                   // 0x4007B7C4/C8
                    do {
                        iA += iRange;
                    } while (iA < (int32_t)uMin);  // 0x4007B7D0..F0
                }
                while ((int32_t)uMax < iA)
                    iA -= iRange;        // 0x4007B7F8..818
                int32_t iDstOff = iOff;  // 0x4007B850 addu v1,t4,t6
                if ((uPsm & ::manager::kNtoFormatPsmMask) == ::manager::kGsPsmT8 ||
                    (uPsm & ::manager::kNtoFormatPsmMask) == ::manager::kGsPsmT8H) {  // 0x4007B81C..28
                    iA = (int32_t)texCsm1IndexTable[iA];                              // 0x4007B838
                    iDstOff = (int32_t)(*pSwz) << 2;                                  // 0x4007B834/3C/44
                }
                // lwl/lwr + swl/swr pair: one unaligned 32-bit word copy.
                *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(iDst + iDstOff)) =
                    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(iSrc + iA * 4));  // 0x4007B858..68
            }
            uPsm = nto->format;  // 0x4007B87C/88
            i += 1;              // 0x4007B880
            iOff += 4;           // 0x4007B884
            pSwz += 1;           // 0x4007B8A4
        } while (i < texClutEntryCount[uPsm & ::manager::kNtoFormatPsmMask]);  // 0x4007B88C..A0
    }

    // --- wrap the CLUT base index back into [0, iRange): 0x4007B8A8..0x4007B910 -------
    uint32_t uCur = pw->scrollIndex;  // 0x4007B8A8 lhu v1,8(s1)
    if ((int32_t)(uCur << 16) < 0) {  // 0x4007B8AC/B0 bgez
        do {
            uCur += (uint32_t)iRange;
        }  // 0x4007B8B8
        while ((int32_t)(uCur << 16) < 0);  // 0x4007B8BC/CC bltz
        pw->scrollIndex = (uint16_t)uCur;  // 0x4007B8D4 sh v1,8(s1)
    }
    if (!((int32_t)(int16_t)uCur < iRange)) {  // 0x4007B8DC..E8 bnel
        do {
            uCur -= (uint32_t)iRange;
        }  // 0x4007B8F0
        while (!((int32_t)(int16_t)uCur < iRange));  // 0x4007B8F4..904
        pw->scrollIndex = (uint16_t)uCur;  // 0x4007B90C sh v1,8(s1)
    }
    pw->clutPixels = static_cast<uint32_t>(iDst);  // 0x4007B8EC/910 sw t4,12(s1)
    return fTime;                                  // 0x4007B914 mov.s f0,f23
}
