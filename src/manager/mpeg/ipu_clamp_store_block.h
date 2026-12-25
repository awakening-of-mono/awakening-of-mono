#pragma once

#include <cstdint>

#include "../../kernel/math/ee_intrinsics.h"

namespace manager {

// Exact port of ipuAddClampBlock (RETAIL MANAGER 0x402FB8A8), unnamed FUN_402ee578, 58 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuAddClampBlock is hookable
inline void ipuAddClampBlock(std::uint32_t dst, std::uint32_t srcA, std::uint32_t srcB) {
    AOM_MOD_HOOK(ipuAddClampBlock, dst, srcA, srcB);
    ee::Reg128 clamp;  // 402EE57C..402EE584
    clamp.ud[0] = 0x00FF00FF00FF00FFull;
    clamp.ud[1] = 0x00FF00FF00FF00FFull;
    const ee::Reg128 z{};

    std::int32_t rowsLeft = 24;  // 402EE578
    do {
        ee::Reg128 t0 = ee::lq(srcB + 0);    // 402EE588
        rowsLeft -= 4;                       // 402EE58C
        ee::Reg128 t1 = ee::lq(srcB + 16);   // 402EE590
        ee::Reg128 t2 = ee::lq(srcB + 32);   // 402EE594
        ee::Reg128 t3 = ee::lq(srcB + 48);   // 402EE598
        ee::Reg128 t4 = ee::lq(srcB + 64);   // 402EE59C
        ee::Reg128 t5 = ee::lq(srcB + 80);   // 402EE5A0
        ee::Reg128 t6 = ee::lq(srcB + 96);   // 402EE5A4
        ee::Reg128 t7 = ee::lq(srcB + 112);  // 402EE5A8

        t0 = ee::paddh(t0, ee::lq(srcA + 0));     // 402EE5AC/B0
        t0 = ee::pmaxh(ee::pminh(t0, clamp), z);  // 402EE5B8/BC
        t1 = ee::paddh(t1, ee::lq(srcA + 16));    // 402EE5B4/C0
        t1 = ee::pmaxh(ee::pminh(t1, clamp), z);  // 402EE5C8/CC
        t1 = ee::ppacb(t1, t0);                   // 402EE5D0

        t2 = ee::paddh(t2, ee::lq(srcA + 32));    // 402EE5C4/D4
        t2 = ee::pmaxh(ee::pminh(t2, clamp), z);  // 402EE5D8/E0
        t3 = ee::paddh(t3, ee::lq(srcA + 48));    // 402EE5DC/E4
        t3 = ee::pmaxh(ee::pminh(t3, clamp), z);  // 402EE5EC/F0
        t3 = ee::ppacb(t3, t2);                   // 402EE5F4

        t4 = ee::paddh(t4, ee::lq(srcA + 64));    // 402EE5E8/F8
        t4 = ee::pmaxh(ee::pminh(t4, clamp), z);  // 402EE600/04
        t5 = ee::paddh(t5, ee::lq(srcA + 80));    // 402EE5FC/08
        t5 = ee::pmaxh(ee::pminh(t5, clamp), z);  // 402EE610/14
        t5 = ee::ppacb(t5, t4);                   // 402EE618

        t6 = ee::paddh(t6, ee::lq(srcA + 96));    // 402EE60C/1C
        t6 = ee::pmaxh(ee::pminh(t6, clamp), z);  // 402EE624/28
        ee::sq(dst + 0, t1);                      // 402EE62C
        t7 = ee::paddh(t7, ee::lq(srcA + 112));   // 402EE620/30
        t7 = ee::pmaxh(ee::pminh(t7, clamp), z);  // 402EE634/38
        t7 = ee::ppacb(t7, t6);                   // 402EE63C

        ee::sq(dst + 16, t3);  // 402EE640
        ee::sq(dst + 32, t5);  // 402EE644
        ee::sq(dst + 48, t7);  // 402EE648
        srcA += 128;           // 402EE64C
        dst += 64;             // 402EE650
        srcB += 128;           // 402EE658 (delay slot)
    } while (rowsLeft != 0);  // 402EE654
}

// Exact port of ipuClampStoreBlock (RETAIL MANAGER 0x402FB998), unnamed FUN_402ee668, 47 instructions.
// Name invented: not in the binary
// UPGRADED: mods -- ipuClampStoreBlock is hookable
inline void ipuClampStoreBlock(std::uint32_t dst, std::uint32_t src) {
    AOM_MOD_HOOK(ipuClampStoreBlock, dst, src);
    ee::Reg128 clamp;  // 402EE66C..402EE674
    clamp.ud[0] = 0x00FF00FF00FF00FFull;
    clamp.ud[1] = 0x00FF00FF00FF00FFull;
    const ee::Reg128 z{};

    std::int32_t rowsLeft = 24;  // 402EE668
    do {
        ee::Reg128 t0 = ee::lq(src + 0);       // 402EE678
        rowsLeft -= 4;                         // 402EE67C
        const std::uint32_t rowSrc = src;      // 402EE680
        src += 128;                            // 402EE684
        ee::Reg128 t1 = ee::lq(rowSrc + 16);   // 402EE688
        ee::Reg128 t2 = ee::lq(rowSrc + 32);   // 402EE68C
        ee::Reg128 t3 = ee::lq(rowSrc + 48);   // 402EE690
        ee::Reg128 t4 = ee::lq(rowSrc + 64);   // 402EE694
        ee::Reg128 t5 = ee::lq(rowSrc + 80);   // 402EE698
        ee::Reg128 t6 = ee::lq(rowSrc + 96);   // 402EE69C
        ee::Reg128 t7 = ee::lq(rowSrc + 112);  // 402EE6A0

        t0 = ee::pmaxh(ee::pminh(t0, clamp), z);  // 402EE6A4/A8
        t1 = ee::pmaxh(ee::pminh(t1, clamp), z);  // 402EE6AC/B0
        t1 = ee::ppacb(t1, t0);                   // 402EE6B4
        t2 = ee::pmaxh(ee::pminh(t2, clamp), z);  // 402EE6B8/BC
        t3 = ee::pmaxh(ee::pminh(t3, clamp), z);  // 402EE6C0/C4
        t3 = ee::ppacb(t3, t2);                   // 402EE6C8
        t4 = ee::pmaxh(ee::pminh(t4, clamp), z);  // 402EE6CC/D0
        t5 = ee::pmaxh(ee::pminh(t5, clamp), z);  // 402EE6D4/D8
        t5 = ee::ppacb(t5, t4);                   // 402EE6DC
        t6 = ee::pmaxh(ee::pminh(t6, clamp), z);  // 402EE6E0/E4
        t7 = ee::pmaxh(ee::pminh(t7, clamp), z);  // 402EE6E8/EC
        t7 = ee::ppacb(t7, t6);                   // 402EE6F0

        ee::sq(dst + 0, t1);   // 402EE6F4
        ee::sq(dst + 16, t3);  // 402EE6F8
        ee::sq(dst + 32, t5);  // 402EE6FC
        ee::sq(dst + 48, t7);  // 402EE700
        dst += 64;             // 402EE708 (delay slot)
    } while (rowsLeft != 0);  // 402EE704
}

}  // namespace manager
