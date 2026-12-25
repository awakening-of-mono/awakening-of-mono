#pragma once

#include <cstdint>
#include <cstring>  // std::memcpy -- texClutScrollOne's lwl/lwr + swl/swr unaligned 4-byte move
#include "../../kernel/kernel_decls.h"
#include "nto_header_struct.h"

namespace manager {

// RETAIL MANAGER .data copied from 0x40325BB0; serves the RETAIL-anchored bodies below.
inline constexpr int32_t texClutWordCount[64] = {
    0,          0,          0,          0,          0,    0, 0,    0,     0, 0,      // 0..9
    0,          0,          0,          0,          0,    0, 0,    0,     0, 0x100,  // 10..19
    0x10,       0,          0,          0,          0,    0, 0,    0x100, 0, 0,      // 20..29
    0,          0,          0,          0,          0,    0, 0x10, 0,     0, 0,      // 30..39
    0,          0,          0,          0,          0x10, 0, 0,    0,     0, 0,      // 40..49
    0,          0,          0,          0,          0,    0, 0,    0,     0, 0,      // 50..59
    0x03020100, 0x07060504, 0x13121110, 0x17161514,                                  // 60..63 -- the CSM1 byte table
};

// Exact port of texClutReset (RETAIL MANAGER 0x402304D0)
// UPGRADED: mods -- texClutReset is hookable
inline void texClutReset(intptr_t texHolder) {
    AOM_MOD_HOOK(texClutReset, texHolder);
    using ::kernel::ps2mem::ps2ptr;

    const NtoHeader* const tex =
        ps2ptr<const NtoHeader>(reinterpret_cast<const TexObject*>(texHolder)->ntoHeader);  // 402304d0
    const TexClutRecord* const desc = ps2ptr<const TexClutRecord>(tex->clutRecord);         // 402304e0
    uint32_t fmt = tex->format;                                                             // 402304e8
    uint32_t src = desc->clutBuffers[0];                                                    // 402304ec
    const uint32_t* destSlot = &desc->clutBuffers[1];                                       // 402304f0
    const int32_t* wordCount = texClutWordCount;                                            // 402304dc

    for (int32_t pass = 1; pass >= 0; --pass) {                         // 402304e4 / 4023055c
        uint32_t dest = *destSlot;                                      // 402304fc
        int32_t count = wordCount[fmt & ::manager::kNtoFormatPsmMask];  // 402304f8..40230508
        if (count > 0) {                                                // 4023050c
            int32_t i = 0;                                              // 40230510
            for (;;) {
                *ps2ptr<uint32_t>(static_cast<uint32_t>(dest + static_cast<uint32_t>(i) * 4)) = *ps2ptr<uint32_t>(
                    static_cast<uint32_t>(src + static_cast<uint32_t>(i) * 4));  // 4023052c / 40230530
                ++i;                                                             // 40230520
                fmt = tex->format;                                               // 40230534
                count = wordCount[fmt & ::manager::kNtoFormatPsmMask];           // 4023053c..40230548
                if (!(i < count))
                    break;  // 4023054c / 40230550
            }
        }
        ++destSlot;  // 40230560
    }
}

// RETAIL MANAGER .data copied from 0x40325CA0 (CSM1 index table).
inline constexpr uint8_t texCsm1Idx[256] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x08, 0x09, 0x0a,
    0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25,
    0x26, 0x27, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x38,
    0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x50, 0x51, 0x52, 0x53,
    0x54, 0x55, 0x56, 0x57, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e,
    0x5f, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x68, 0x69,
    0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x84,
    0x85, 0x86, 0x87, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f,
    0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xb0, 0xb1, 0xb2,
    0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd,
    0xbe, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xc8,
    0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3,
    0xe4, 0xe5, 0xe6, 0xe7, 0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee,
    0xef, 0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff,
};

// Exact port of texClutScrollOne (RETAIL MANAGER 0x4022E190)
// UPGRADED: mods -- texClutScrollOne is hookable
// UNRECOVERABLE: whether a0 is a parameter.  a0 is never read in the body, and its one possible
// consumer (the jal above) reads no arguments, so the disassembly cannot decide between "an
// unused first parameter" and "not a parameter at all".  This is not the usual
// forwarded-argument blind spot -- the forward is real but vacuous.  There are also ZERO call
// sites to settle it from: a `jal 0x4022E190` word appears nowhere in either the retail MANAGER
// or the retail GAMECORE image, so it is reached only through the NICO script / a function
// table.  CHOICE: keep a0 as an unnamed first parameter -- tie-breaker: a future caller ported
// from the binary will set a0..a3/t0/t1 in that order, and dropping a0 would silently shift
// every later argument one slot left, which is the more damaging of the two mistakes.
//
// The wrap loops' branch-likely delay slots are the loop bodies: nullified on exit, so the index
// is NOT stepped one time too many.
inline int32_t texClutScrollOne(int32_t a0 /*a0 -- see UNRECOVERABLE above*/, int32_t texHeader, int32_t params,
                                int32_t state, int32_t step, int32_t gate) {
    AOM_MOD_HOOK(texClutScrollOne, a0, texHeader, params, state, step, gate);
    using ::kernel::ps2mem::ps2ptr;

    const NtoHeader* const hdr = ps2ptr<const NtoHeader>(static_cast<uint32_t>(texHeader));
    TexClutScrollParam* const par = ps2ptr<TexClutScrollParam>(static_cast<uint32_t>(params));
    TexClutRecord* const st = ps2ptr<TexClutRecord>(static_cast<uint32_t>(state));
    const int32_t* const wordCount = texClutWordCount;  // 4022e1c8
    const uint8_t* const csm1 = texCsm1Idx;             // 4022e344

    uint32_t fmt = hdr->format;  // 4022e1cc
    if (wordCount[fmt & ::manager::kNtoFormatPsmMask] == 0)
        return 0;  // 4022e1e0
    if (par->indexStep == 0)
        return 0;  // 4022e1ec beql
    if (step == 0)
        return 0;  // 4022e1f4 beql

    const int32_t workBufId = ::kernel::iosDlGetWorkBufId();  // 4022e1fc

    fmt = hdr->format;                                                                     // 4022e204
    uint32_t endA = par->windowEndA;                                                       // 4022e20c
    const uint32_t dst = st->clutBuffers[1 + workBufId];                                   // 4022e218
    if (!(endA < static_cast<uint32_t>(wordCount[fmt & ::manager::kNtoFormatPsmMask]))) {  // 4022e228 sltu
        endA = static_cast<uint32_t>(wordCount[fmt & ::manager::kNtoFormatPsmMask] - 1);   // 4022e234
        par->windowEndA = endA;                                                            // 4022e238
        fmt = hdr->format;                                                                 // 4022e240
    }
    const uint32_t src = st->clutBuffers[0];  // 4022e230 (delay slot)

    uint32_t endB = par->windowEndB;                                                       // 4022e248
    if (!(endB < static_cast<uint32_t>(wordCount[fmt & ::manager::kNtoFormatPsmMask]))) {  // 4022e258 bnel
        endB = static_cast<uint32_t>(wordCount[fmt & ::manager::kNtoFormatPsmMask] - 1);   // 4022e264
        par->windowEndB = endB;                                                            // 4022e268
    }

    // 4022e270-4022e28c: lo = min, hi = max, both UNSIGNED comparisons.
    const int32_t lo = static_cast<int32_t>((endB < endA) ? endB : endA);
    const int32_t hi = static_cast<int32_t>((endB < endA) ? endA : endB);

    // 4022e28c-4022e2a4: advance the 16-bit phase accumulator by `step`.
    const int32_t accum = static_cast<int32_t>(st->scrollPhase) + step;  // 4022e28c/94
    st->scrollPhase = static_cast<uint16_t>(accum);                      // 4022e298
    const int32_t span = (hi - lo) + 1;                                  // 4022e290/2a4
    const int32_t threshold = par->period;                               // 4022e29c

    float frac;
    // 4022e2a0/ac/b0: no threshold, or the phase has passed it -> step the palette index.
    if (threshold == 0 || threshold < static_cast<int32_t>(accum & 0xffff)) {
        const int32_t newAccum = accum - static_cast<int32_t>(par->periodHalves[0]);  // 4022e2b8/c0
        frac = 0.0f;                                                                  // 4022e2c4 mtc1 zero,f1
        st->scrollPhase = static_cast<uint16_t>(newAccum);                            // 4022e2c8
        const int32_t newIdx =
            static_cast<int32_t>(st->scrollIndex) + static_cast<int32_t>(par->indexStepHalves[0]);  // 4022e2bc/cc/d0
        st->scrollIndex = static_cast<uint16_t>(newIdx);  // 4022e2d8 (delay slot)
        if (gate != 0) {                                  // 4022e2d4
            const int32_t sIdx = static_cast<int32_t>(static_cast<int16_t>(newIdx));
            if (sIdx < 0)
                return 1;  // 4022e2e4 bltzl
            if (!(sIdx < span))
                return 1;  // 4022e2ec/f0/f8
        }
    } else {
        frac = ::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(accum & 0xffff)),  // 4022e300/04
                              static_cast<float>(threshold));                            // 4022e308/0c/18
    }

    fmt = hdr->format;                                              // 4022e31c / 4022e2f4
    int32_t count = wordCount[fmt & ::manager::kNtoFormatPsmMask];  // 4022e320-30

    if (count > 0) {  // 4022e334 blez
        // The three-way body: out-of-window straight copy, in-window blend, in-window copy.
        for (int32_t i = 0;;) {
            const uint32_t byteOfs = static_cast<uint32_t>(i) * 4u;  // t6
            if (i < lo || hi < i) {                                  // 4022e358 / 4022e364
                *ps2ptr<uint32_t>(static_cast<uint32_t>(dst + byteOfs)) =
                    *ps2ptr<uint32_t>(static_cast<uint32_t>(src + byteOfs));  // 4022e5e0-e8
            } else {
                const int32_t base = static_cast<int16_t>(st->scrollIndex);  // 4022e378 lh
                const int32_t psm = static_cast<int32_t>(fmt & ::manager::kNtoFormatPsmMask);
                if (par->blend != 0) {  // 4022e370/74
                    // 4022e37c-4022e430: two indices, each wrapped into [lo, hi] by +/- span.
                    int32_t ia = i + base;             // 4022e380
                    int32_t ib = ia + par->indexStep;  // 4022e38c (delay slot)
                    while (ia < lo)
                        ia += span;  // 4022e384..4022e3b0
                    while (hi < ia)
                        ia -= span;  // 4022e3c0..4022e3d8
                    while (ib < lo)
                        ib += span;  // 4022e3dc..4022e408
                    while (hi < ib)
                        ib -= span;  // 4022e418..4022e430
                    uint32_t from, to, out;
                    if (psm == 19 || psm == 27) {                           // 4022e438 / 4022e440
                        from = src + static_cast<uint32_t>(csm1[ia]) * 4u;  // 4022e464
                        to = src + static_cast<uint32_t>(csm1[ib]) * 4u;    // 4022e46c
                        out = dst + static_cast<uint32_t>(csm1[i]) * 4u;    // 4022e474
                    } else {
                        from = src + static_cast<uint32_t>(ia) * 4u;  // 4022e47c
                        to = src + static_cast<uint32_t>(ib) * 4u;    // 4022e480
                        out = dst + byteOfs;                          // 4022e484
                    }
                    // 4022e488-4022e528: the same six instructions four times, one per byte.
                    for (uint32_t k = 0; k < 4; ++k) {
                        const int32_t a = static_cast<int32_t>(*ps2ptr<uint8_t>(static_cast<uint32_t>(from + k)));
                        const int32_t b = static_cast<int32_t>(*ps2ptr<uint8_t>(static_cast<uint32_t>(to + k)));
                        const int32_t d = b - a;                                               // subu v0,v0,v1
                        const int32_t m = static_cast<int32_t>(
                            ::vu0::ps2_fmul(static_cast<float>(d), frac));  // cvt.s.w/mul.s/cvt.w.s
                        *ps2ptr<uint8_t>(static_cast<uint32_t>(out + k)) = static_cast<uint8_t>(a + m);  // sb
                    }
                } else {
                    // 4022e530-4022e5d8: one index, wrapped the same way, then a 4-byte move.
                    int32_t ia = i + base;  // 4022e530
                    while (ia < lo)
                        ia += span;  // 4022e534..4022e560
                    while (hi < ia)
                        ia -= span;  // 4022e570..4022e588
                    uint32_t from, out;
                    if (psm == 19 || psm == 27) {                           // 4022e590 / 4022e598
                        out = dst + static_cast<uint32_t>(csm1[i]) * 4u;    // 4022e5b4
                        from = src + static_cast<uint32_t>(csm1[ia]) * 4u;  // 4022e5bc
                    } else {
                        out = dst + byteOfs;                          // 4022e5c0
                        from = src + static_cast<uint32_t>(ia) * 4u;  // 4022e5c4
                    }
                    // lwl/lwr + swl/swr: an UNALIGNED 32-bit move, which on the host is a plain
                    // 4-byte copy (memcpy, not a uint32 deref -- the PS2 pair exists precisely
                    // because the address need not be 4-aligned).
                    std::memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(out)),
                                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(from)), 4);
                }
            }
            fmt = hdr->format;                                      // 4022e5ec
            ++i;                                                    // 4022e5f0
            count = wordCount[fmt & ::manager::kNtoFormatPsmMask];  // 4022e5fc-608
            if (!(i < count))
                break;  // 4022e60c/10
        }
    }

    // 4022e618-4022e680: bring the palette index back into [0, span) and publish the buffer.
    int32_t idx = static_cast<int32_t>(st->scrollIndex);
    if (static_cast<int16_t>(idx) < 0) {  // 4022e620 bgez
        do {
            idx += span;
        } while (static_cast<int16_t>(idx) < 0);  // 4022e628-4022e640
        st->scrollIndex = static_cast<uint16_t>(idx);  // 4022e644
    }
    if (!(static_cast<int32_t>(static_cast<int16_t>(idx)) < span)) {  // 4022e64c-58 bnel
        do {
            idx -= span;
        }  // 4022e660
        while (!(static_cast<int32_t>(static_cast<int16_t>(idx)) < span));  // 4022e664-78
        st->scrollIndex = static_cast<uint16_t>(idx);  // 4022e67c
    }
    st->clutPixels = dst;  // 4022e65c / 4022e680

    return 0;  // 4022e684
}

}  // namespace manager
