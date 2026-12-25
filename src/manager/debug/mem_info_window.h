#pragma once

#include <cstdint>
#include <cstring>   // std::strlen (the reloc-named import in memInfoWindowProc)
#include <intrin.h>  // __debugbreak() -- the MIPS divide-by-zero trap in memInfoWindowProc
#include "../window/window_class_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/memory/heap_link.h"
#include "../character/script_class_header_struct.h"
#include "../nico/script_intr_context_struct.h"

// rule 4(b) seam for the script-class finish-callback word; defined in link/link_bridges.h.
extern "C" void aomcc_scriptObj_execFinishCallback(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t data);

namespace manager {

uint32_t windowGetMouseStatus();      // 0x402CF050
void createBinaryMemoryInfoWindow();  // 0x4027EEF8 -- preview body really is `jr ra; nop`

// KERNEL DATA imports, resolved BY NAME.  Each reloc's sym.addr is the +0x10-stale import
// record; the true cells are KERNEL.XFF sect 5 (base 0x40032BF0, PROGBITS -- not NOBITS):
//   rootPtn 0x40032D38 (12 bytes) / gbPtn 0x40032CA4 / mallocStartAdrs 0x40032D44.

// Section 13 NOBITS base for MANAGER: 0x4031B200
// Array at offset 0x2560 from section 13

// Exact port of calcMallocUsage (PREVIEW MANAGER 0x4027D328)
// Name invented: not in the binary
// UPGRADED: heap above 64 MB -- 24-bit header fields carry bits 24..31 in a host shadow; PS2 words unchanged
// UPGRADED: mods -- calcMallocUsage is hookable
//   Calculates malloc memory usage by traversing allocation linked lists.
//   Takes two output uint32* parameters, fills them with intermediate and final sizes.
//   Returns the difference between total allocated size and a reference sum.
inline uint32_t calcMallocUsage(uint32_t* out_final, uint32_t* out_intermediate) {
    AOM_MOD_HOOK(calcMallocUsage, out_final, out_intermediate);
    uint32_t s0, s2, s3, s1;
    uint32_t v0, v1, a0, a1, a2, a3, a4, a5, a6, a7;

    // Prologue
    s1 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out_intermediate));
    s3 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out_final));
    s0 = 0;
    s2 = 0;

    // Initialize outputs to zero
    *out_final = 0;
    *out_intermediate = 0;

    // Call iosWaitMalloc
    ::kernel::iosWaitMalloc();

    // Load rootPtn and mask to get first node pointer
    a4 = ::kernel::heaplink::lnkAddr(
        ::kernel::ps2mem::ps2ptr<::kernel::MallocPtn>(static_cast<std::uint32_t>(::kernel::rootPtn))->firstBlock);

    if (a4 != 0) {
        a7 = ::kernel::gbPtn;  // gbPtn address
        a6 = a7;               // gbPtn base

        // Loop through linked list
        while (a4 != 0) {
            // Load byte at offset 15 from current node
            v0 = ::kernel::ps2mem::ps2ptr<uint8_t>(a4)[15];
            v0 = v0 & 0x00000001;

            if (v0 != 0) {
                // Load gbPtn[0]
                v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(a6);
                v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0 - 4));

                if (a4 != v1) {
                    // Load node[0], mask, scale, add to accumulator
                    v0 = ::kernel::heaplink::lnk(::kernel::ps2mem::ps2ptr<::kernel::MallocAlloc>(a4)->size);
                    v0 = v0 << 2;
                    v0 = s0 + v0;
                    s0 = v0 + 32;
                }
            }

            // Load next pointer from node[8]
            a4 = ::kernel::heaplink::lnkAddr(::kernel::ps2mem::ps2ptr<::kernel::MallocAlloc>(a4)->nextAlloc);
        }
    }

    // Load mallocStartAdrs and add to accumulator
    v0 = ::kernel::mallocStartAdrs;  // mallocStartAdrs address
    v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(v0));
    s0 = s0 + v1;

    // Store intermediate result
    *out_intermediate = s0;

    // Second traversal starting from gbPtn
    a7 = ::kernel::gbPtn;
    v1 = *::kernel::ps2mem::ps2ptr<uint32_t>(a7);
    a4 = ::kernel::heaplink::lnkAddr(::kernel::ps2mem::ps2ptr<::kernel::MallocPtn>(v1)->firstBlock);

    if (a4 != 0) {
        while (a4 != 0) {
            v0 = ::kernel::ps2mem::ps2ptr<uint8_t>(a4)[15];
            v0 = v0 & 0x00000001;

            if (v0 != 0) {
                v0 = ::kernel::heaplink::lnk(::kernel::ps2mem::ps2ptr<::kernel::MallocAlloc>(a4)->size);
                v0 = v0 << 2;
                v0 = s0 + v0;
                s0 = v0 + 32;
            }

            a4 = ::kernel::heaplink::lnkAddr(::kernel::ps2mem::ps2ptr<::kernel::MallocAlloc>(a4)->nextAlloc);
        }
    }

    // Calculate difference
    v0 = *out_intermediate;
    v0 = s0 - v0;
    *out_final = v0;

    // Call iosSignalMalloc
    ::kernel::iosSignalMalloc();

    // Sum array values from section 13 offset 0x2560
    // MANAGER NOBITS section 13 starts at 0x4031B200
    // Array address = 0x4031B200 + 0x2560 = 0x4031D760
    a4 = 0;
    a5 = cell::manager::memInfoStats;  // Section 13 base 0x4031B200 + offset 0x2560

    // Loop: for (i = 0; i < 14; i++)
    for (uint32_t i = 0; i < 14; i++) {
        v0 = (i < 11) ? 1 : 0;  // slti v0,a4,11
        a4 = i + 1;

        if (v0 != 0) {
            v0 = *::kernel::ps2mem::ps2ptr<uint32_t>(a5);
            s2 = s2 + v0;
        }

        a5 = a5 + 4;
    }

    // Final result
    v0 = s0 - s2;
    return v0;
}

// Exact port of memInfoWindowProc (PREVIEW MANAGER 0x4027D4B0)
// Name invented: not in the binary
// UPGRADED: mods -- memInfoWindowProc is hookable
inline void memInfoWindowProc(int32_t a0 /*node -- a0 is never read*/, int32_t win) {
    AOM_MOD_HOOK(memInfoWindowProc, a0, win);
    ::manager::WindowClass* const w = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<uint32_t>(win));

    uint32_t* const stats = &memInfoStats();
    const uint32_t* const deltas = reinterpret_cast<const uint32_t*>(&::binarySizeTable());
    uint32_t* const totals = &memInfoTotals();
    uint32_t* const filter = &memoryInfoMode();
    uint32_t* const shortNames = &memoryInfoLightSw();
    const uint32_t* const thresholds =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::manager::memInfoThresholds));

    const uint32_t mouse = windowGetMouseStatus();  // 400cd4e8 (s4)
    int32_t widest = 0;                             // 400cd4ec (s3)

    for (int32_t i = 13; i >= 0; --i)
        stats[i] = 0;                                                           // 400cd4f4..400cd518
    static constexpr int32_t kSlot[12] = {0, 1, 2, 3, 4, 6, 6, 8, 5, 9, 6, 7};  // 0x403188D0
    for (int32_t i = 0; i < 12; ++i)
        stats[kSlot[i]] += deltas[i];  // 400cd520..400cd690

    stats[10] = static_cast<uint32_t>(::kernel::GetExecModuleSize());  // 400cd694/9c
    stats[11] = calcMallocUsage(&stats[12], &stats[13]);            // 400cd6a0..ac

    // 400cd6ac..e4: gbPtn -> the live partition; the word 4 bytes below it points at the
    // block header whose low 24 bits, scaled by 4, are the bytes in use.
    const uint32_t ptn = *reinterpret_cast<const uint32_t*>(  // 400cd6c0
        static_cast<uintptr_t>(::kernel::gbPtn));             // gbPtn true cell
    const uint32_t blk = *::kernel::ps2mem::ps2ptr<const uint32_t>(  // 400cd6cc
        static_cast<std::uint32_t>(ptn - 4));
    const uint32_t used = (*::kernel::ps2mem::ps2ptr<const uint32_t>(  // 400cd6d0/d4/d8
                               static_cast<std::uint32_t>(blk)) &
                           0x00FFFFFFu)
                          << 2;
    totals[12] = used;                // 400cd6e0
    totals[13] = 0x02000000u - used;  // 400cd6dc/e4

    uint64_t* const flags = &w->flags;
    if (((*flags >> 3) & 1) != 0) {              // 400cd6e8..f8 (focused)
        if (static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(mouse)->pressed[1])  // 400cd700
            != 0) {
            const uint32_t next = *filter + 1;  // 400cd710/14
            *filter = next;                     // 400cd720 (delay, always)
            if (next >= 4u)
                *filter = 0;                 // 400cd718/1c/24
            createBinaryMemoryInfoWindow();  // 400cd728
        }
        if (static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::manager::USBMouseState>(mouse)->pressed[0])  // 400cd730
            != 0) {
            *shortNames ^= 1u;  // 400cd73c..48
        }
    }

    int32_t lines = 0;                     // 400cd778 (s0)
    for (int32_t i = 0; i < 14; ++i) {     // 400cd774..40cd80c
        const uint32_t amount = stats[i];  // 400cd788
        const uint32_t total = totals[i];  // 400cd78c
        if (total == 0)
            __debugbreak();                            // 400cd79c/a0 (beql + break)
        const uint32_t pct = (amount * 100u) / total;  // 400cd794..400cd7c4
        if (pct < thresholds[*filter])
            continue;                                               // 400cd7a8..cc
        const uint32_t label =
            (*shortNames != 0 ? memInfoPartitionShortNames() : memInfoPartitionNames())[i];  // 400cd7d4..e4
        const int32_t len = static_cast<int32_t>(std::strlen(                                // 400cd7e8
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(label))));
        ++lines;  // 400cd7f8
        if (widest < len)
            widest = len;  // 400cd7f0/fc (slt+movn)
    }

    // 400cd810..28: flags bit 5 = (lines > 0).
    *flags = (*flags & ~static_cast<uint64_t>(0x20)) | (static_cast<uint64_t>(lines > 0 ? 1 : 0) << 5);

    // 400cd82c..90.  Only the long-name arm truncates through cvt.w.s/cvt.s.w.
    if (*shortNames != 0) {
        w->rect[2] =  // 400cd838..5c
            static_cast<float>(widest) * 7.5f + 40.0f;
    } else {
        w->rect[2] = static_cast<float>(  // 400cd860..90
            static_cast<int32_t>(static_cast<float>(widest) * 7.5f + 152.0f));
    }
    const float grown = w->rect[2] + 64.0f;  // 400cd894/9c/b4
    w->rect[3] =                             // 400cd898..c4
        static_cast<float>(lines * 16 + 2);
    w->rect[2] = grown;  // 400cd8c8
}

// Exact port of dispMemInfoWindowDraw (PREVIEW MANAGER 0x4027D8F0)
// Name invented: not in the binary
// UPGRADED: mods -- dispMemInfoWindowDraw is hookable
inline void dispMemInfoWindowDraw(int32_t a0 /*node -- a0 is never read*/, int32_t win) {
    AOM_MOD_HOOK(dispMemInfoWindowDraw, a0, win);
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(win));
    ::manager::WindowClass* const wObj = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(w);

    const uint32_t* const stats = &memInfoStats();
    const uint32_t* const totals = &memInfoTotals();
    const uint32_t* const filter = &memoryInfoMode();
    const uint32_t* const shortNames = &memoryInfoLightSw();
    const uint32_t* const thresholds =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::manager::memInfoThresholds));

    const float boxW = wObj->rect[2];  // 400cd950
    // 0x1.1BFFFEp+5f is the raw constant 0x420DFFFF (35.4999962), one ulp band below 35.5.
    const int32_t col = (*shortNames != 0) ? static_cast<int32_t>((boxW - 0x1.1BFFFEp+5f) - 64.0f)  // 400cd954..78
                                           : static_cast<int32_t>((boxW - 152.0f) - 64.0f);         // 400cd980..9c

    const int64_t* const hdr = &memInfoHeaderRgba();
    wObj->bgColorRG = static_cast<uint64_t>(hdr[0]);  // 400cd9b0/c4
    wObj->bgColorBA = static_cast<uint64_t>(hdr[1]);  // 400cd9d4/ec

    char buf[512];                         // sp+0
    int32_t y = 2;                         // sp+516
    for (int32_t i = 0; i < 14; ++i) {     // sp+512, 400ce098
        const uint32_t amount = stats[i];  // 400cd9f8
        const uint32_t total = totals[i];  // 400cda04
        if (total == 0)
            __debugbreak();                                                   // 400cda10/14
        const uint32_t pct = (amount * 100u) / total;                         // 400cda08..54
        const float ox = -wObj->clientRect[2] * 0.5f;                         // 400cda24..50
        const float oy = -wObj->clientRect[3] * 0.5f;                         // 400cda2c..60
        if (pct < thresholds[*filter])
            continue;  // 400cda1c..5c

        int32_t band = 0;            // 400cda7c
        if (pct >= thresholds[3]) {  // 400cda70..84
            band = 3;
        } else {
            for (int32_t k = 2; k >= 0; --k) {  // 400cda88..b0
                if (pct >= thresholds[k]) {
                    band = k;
                    break;
                }
            }
        }
        uint8_t* const row = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(cell::manager::memInfoBandColors + static_cast<uint32_t>(band) * 32u));

        if (*shortNames != 0) {                                   // 400cdab8/bc
            const float fy = static_cast<float>(y);               // 400cdac4/c8
            windowFontColor(reinterpret_cast<uint8_t*>(w), row);  // 400cdad8
            windowPrintf(
                reinterpret_cast<uint8_t*>(w),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtStr)), 2.0f,
                fy,
                reinterpret_cast<const char*>(static_cast<uintptr_t>(memInfoPartitionShortNames()[i])));  // 400cdb04
            windowPrintf(
                reinterpret_cast<uint8_t*>(w),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtPercent)),
                static_cast<float>(col), fy, pct);  // 400cdb20
            if (total < amount) {   // 400cdb34/38
                const float over = ((static_cast<float>(amount) - static_cast<float>(total)) * (1.0f / 1024.0f)) *
                                   (1.0f / 1024.0f);  // 400cdb40..b4
                ::kernel::iosSPrintf(
                    buf,
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtPercent)),
                    pct);                                                      // 400cdbb0
                const uint32_t len = static_cast<uint32_t>(std::strlen(buf));  // 400cdbb8
                windowPrintf(
                    reinterpret_cast<uint8_t*>(w),
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtMB)),
                    static_cast<float>(static_cast<uint32_t>(col) + len * 7u), fy,
                    static_cast<double>(over));  // 400cdbc0..c18
            }
        } else {
            const float fy = static_cast<float>(y);      // 400cdc28/2c
            ::glDisable(0);                              // 400cdc30
            ::glEnable(3);                               // 400cdc38
            glBegin(7);                                  // 400cdc40
            const float fcol = static_cast<float>(col);  // 400cdc4c/50
            glBlendFunc(5, 6);                           // 400cdc54
            ::glColor4f(0.5f, 0.5f, 1.0f, 0.5f);         // 400cdc70
            const float bx = ox + fcol;                  // 400cdc80
            const float by = oy + fy;                    // 400cdc68
            glVertex2f(bx, by + 5.0f);                   // 400cdc90
            glVertex2f(bx + 152.0f, by + 15.0f);         // 400cdcac
            ::glEnd();                                   // 400cdcb4
            glBegin(7);                                  // 400cdcbc
            glBlendFunc(5, 6);                           // 400cdcc8
            const uint32_t* const rgb = reinterpret_cast<const uint32_t*>(row);
            ::glColor4f(static_cast<float>(rgb[0]) * (1.0f / 128.0f), static_cast<float>(rgb[1]) * (1.0f / 128.0f),
                        static_cast<float>(rgb[2]) * (1.0f / 128.0f),
                        0.7f);                                            // 400cdcd0..da4
            glVertex2f(bx, by + 5.0f);                                    // 400cddb8
            const int32_t barW = static_cast<int32_t>(pct * 152u) / 100;  // 400cddc0..f0
            glVertex2f(bx + static_cast<float>(barW), by + 15.0f);        // 400cddfc
            ::glEnd();                                                    // 400cde04
            ::glDisable(3);                                               // 400cde0c
            windowFontColor(reinterpret_cast<uint8_t*>(w), row);          // 400cde1c
            windowPrintf(
                reinterpret_cast<uint8_t*>(w),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtStr)), 4.0f,
                fy,
                reinterpret_cast<const char*>(static_cast<uintptr_t>(memInfoPartitionNames()[i])));  // 400cde44
            const double amountMB = static_cast<double>((static_cast<float>(amount) * (1.0f / 1024.0f)) *
                                                        (1.0f / 1024.0f));  // 400cde4c..8c
            const double totalMB =
                static_cast<double>((static_cast<float>(total) * (1.0f / 1024.0f)) * (1.0f / 1024.0f));  // 400cde94..cc
            windowPrintf(
                reinterpret_cast<uint8_t*>(w),
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtUsage)), fcol,
                fy, amountMB, totalMB, pct);  // 400cdee8
            if (total < amount) {        // 400cdefc/f00
                const float over = ((static_cast<float>(amount) - static_cast<float>(total)) * (1.0f / 1024.0f)) *
                                   (1.0f / 1024.0f);  // 400cdf08..7c
                ::kernel::iosSPrintf(
                    buf,
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtUsage)),
                    amountMB, totalMB, pct);                                   // 400cdf80..400ce008
                const uint32_t len = static_cast<uint32_t>(std::strlen(buf));  // 400ce010
                windowPrintf(
                    reinterpret_cast<uint8_t*>(w),
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::memInfoFmtMB)),
                    static_cast<float>(static_cast<uint32_t>(col) + len * 7u), fy,
                    static_cast<double>(over));  // 400ce018..70
            }
        }
        y += 16;  // 400ce07c/80
    }
}

// Exact port of execScriptGroupThreads (PREVIEW MANAGER 0x4027FD50)
// Name invented: not in the binary
// UPGRADED: mods -- execScriptGroupThreads is hookable
inline void execScriptGroupThreads(uint32_t group) {
    AOM_MOD_HOOK(execScriptGroupThreads, group);
    uint32_t s0, s1, s2, s3, s4;
    uint32_t v0, v1, a0, a1, a4, a5;
    uint32_t ra;
    ::manager::ScriptClassHeader* cls;

    // Prologue - get first object in group
    a1 = 0;
    s2 = 0;

    v0 = static_cast<uint32_t>(::kernel::isysGroupForFirst(static_cast<std::int32_t>(group)));
    s3 = v0;

    if (s3 != 0) {
        s4 = 2;

        do {
            // 400cfd84 / 400cfe50 lw s2,0(s3): node->obj, folded into the host iterator
            s2 = s3;

            v0 = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2)))));
            s1 = v0;
            cls = ::kernel::ps2mem::ps2ptr<::manager::ScriptClassHeader>(s1);

            v0 = cls->intrSignal;
            if (v0 != 0) {
                a0 = s2;

                cls->threadState = 0;

                v0 = static_cast<uint32_t>(cls->intrSignalParam);
                a5 = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::ScriptIntrContext>(v0)->threadEntry);
                ::kernel::isysInitSubThreadExecEnv(static_cast<std::int32_t>(s2), static_cast<std::int32_t>(a5));

                cls->intrSignal = 0;
            }

            v0 = cls->threadState;
            v1 = 1;

            if (v0 == v1) {
                // State == 1: wakeup
                v0 = static_cast<uint32_t>(::kernel::isysWakeupSubThread(static_cast<std::int32_t>(s2)));
                s0 = v0;
            } else {
                if (v0 != 0) {
                    // State != 0 and != 1: discard letters
                    ::kernel::isysLetterObjDiscardLetterAll(static_cast<std::int32_t>(s2));
                    s0 = 0;
                } else {
                    // State == 0: start thread
                    cls->threadState = static_cast<uint8_t>(v1);

                    a5 = static_cast<uint32_t>(cls->argument);
                    v0 = static_cast<uint32_t>(
                        ::kernel::isysStartSubThread(static_cast<std::int32_t>(s2), static_cast<std::int32_t>(a5)));
                    s0 = v0;
                }
            }
            if (s0 != 0) {
                a0 = s3;

                v0 = cls->finishCallback;
                if (v0 != 0) {
                    // 400cfe14/18: jalr the cls+0x4C code word, a0 = obj, a1 = cls+0x50
                    a5 = cls->finishCallbackArg;
                    aomcc_scriptObj_execFinishCallback(v0, static_cast<std::int32_t>(s2),
                                                       static_cast<std::int32_t>(a5));
                }

                v0 = cls->keepAfterThreadEnd;
                v0 = v0 & 0x00000001;
                v0 = v0 & 0x000000FF;

                // 400cfe30 `sb s4,40(s1)` is the plain delay slot of the bne at 400cfe2c: state = 2 on
                // both arms.
                cls->threadState = static_cast<uint8_t>(s4);
                if (v0 == 0) {
                    ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(s2));
                }
            }

            v0 = static_cast<uint32_t>(::kernel::isysGroupForNext(static_cast<std::int32_t>(s3)));
            s3 = v0;

        } while (s3 != 0);
    }
    if (s2 != 0) {
        ::kernel::isysGroupForExit(static_cast<std::int32_t>(s2));
        return;
    }

    return;
}

}  // namespace manager
