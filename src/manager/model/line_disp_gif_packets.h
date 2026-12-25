#pragma once

#include <cstdint>
#include <cstring>                           // std::memcpy
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign
#include "../../kernel/memory/ios_malloc.h"  // ::kernel::iosMallocAlign
#include "../../kernel/math/ios_math.h"      // ::kernel::iosGetSinf, ::kernel::iosGetCosf

namespace manager {

// Exact port of lineDispAllocGifPacket_FogCol_5qw (PREVIEW MANAGER 0x40217830)
// Name invented: not in the binary
// UPGRADED: mods -- lineDispAllocGifPacket_FogCol_5qw is hookable
inline void* lineDispAllocGifPacket_FogCol_5qw(int32_t typeIndex) {
    AOM_MOD_HOOK(lineDispAllocGifPacket_FogCol_5qw, typeIndex);
    // Constants built by prologue:
    // GIFtag low-64 words. 4006785c: addiu 0xDF / dsll32 s2,s2,0 / ori 4.
    const uint64_t kGifTagS2 = 0x000000DF00000004ull;     // (0xDF << 32) | 4
    const uint64_t kGifTagS4 = 0x1000400000008002ull;     // (0x10004000 << 32) | 0x8002
    const uint64_t kGifTagS1 = 0x1000400000008005ull;     // (0x10004000 << 32) | 0x8005
    const uint64_t kGifHeaderS5 = 0x000000006000000aull;  // (0x6000 << 16) | 0x000a
    const uint32_t kHeaderCount = 4;
    const uint32_t kConstT9 = 0x01000101u;
    const uint32_t kConstT8 = 0x6c0103a0u;
    const uint32_t kConstT7 = 0x6c068000u;
    const uint32_t kConstT6 = 0x14000012u;
    const uint32_t kConstT5 = 0x10000000u;
    const uint32_t kConstT4 = 66u;
    const uint32_t kConstT3 = 2u;

    // 4006789c: iosMallocAlign(rootPtn, 384, 16)
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 384, 16));

    // 400678a4..400678dc: header setup
    *reinterpret_cast<uint32_t*>(buf + 0) = kHeaderCount;  // buf[0] = 4
    *reinterpret_cast<uint32_t*>(buf + 8) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));  // buf[8] = buf+32
    *reinterpret_cast<uint32_t*>(buf + 12) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 208));  // buf[12] = buf+208
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;                          // buf[4] = 0

    // Subpacket pointers at buf+8 and buf+12
    uint32_t* subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);

    // Template data address (0x4030f860)
    const uint8_t* const templateData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::lineDispGifTemplateFogCol5));

    // Outer loop: 2 iterations (t2 = 0, 1)
    for (int32_t subIdx = 0; subIdx < 2; ++subIdx) {
        // 40067908..40067920: compute GIF tag fields based on typeIndex
        const uint32_t typeBits = static_cast<uint32_t>(typeIndex) << 7;
        const uint32_t typeBitsCopy = static_cast<uint32_t>(typeIndex) << 7;

        uint32_t prim0Alt = typeBits | kConstT3;      // t0 | 2
        uint32_t prim1Alt = typeBitsCopy | kConstT3;  // v1 | 2
        uint32_t prim1 = typeBitsCopy | kConstT4;     // v1 | 66
        uint32_t prim0 = typeBits | kConstT4;         // t0 | 66

        // movn: if s0 != 0, use the alternate values
        if (typeIndex != 0) {
            prim1 = prim1Alt;  // v1 = a1 (v1_base | 2)
            prim0 = prim0Alt;  // a0 = v0 (t0_base | 2)
        }

        // 40067924: load subpacket pointer
        uint8_t* const pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[subIdx]));

        // 40067928..40067934: build 64-bit GIF tags
        // a0 = a0_cond << 47 | s4
        // v1 = v1_cond << 47 | s1
        const uint64_t gifTag0 = (static_cast<uint64_t>(prim0) << 47) | kGifTagS4;
        const uint64_t gifTag1 = (static_cast<uint64_t>(prim1) << 47) | kGifTagS1;

        // Write GIF packet structure
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeaderS5;   // 40067938
        *reinterpret_cast<uint32_t*>(pkt + 8) = kConstT5;       // 40067940
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;             // 40067944
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;             // 40067948
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;             // 4006794c
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConstT9;      // 40067950
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConstT8;      // 40067954
        *reinterpret_cast<uint64_t*>(pkt + 40) = kHeaderCount;  // 40067958 (s3=4)
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;             // 4006795c
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;             // 40067960
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;             // 40067964
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConstT7;      // 40067968
        *reinterpret_cast<uint64_t*>(pkt + 72) = kGifTagS2;     // 4006796c
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;       // 40067970
        *reinterpret_cast<uint64_t*>(pkt + 64) = gifTag1;       // 40067978

        // 40067980..40067998: copy 5 quadwords (80 bytes) from template
        uint8_t* dst = pkt + 80;
        const uint8_t* src = templateData;
        for (int32_t i = 0; i < 5; ++i) {  // a1 starts at 4, loops while a1 >= 0
            // lq/sq: 128-bit copy
            std::memcpy(dst, src, 16);
            src += 16;
            dst += 16;
        }

        // 4006799c..400679c0: a0 advances +4 twice before `sw t5,4(a0)`, so
        // 0x10000000 lands at +0x0c; +0x08 is the branch-delay `sw zero,0(a0)`.
        *reinterpret_cast<uint32_t*>(dst + 0x00) = kConstT6;  // 4006799c
        *reinterpret_cast<uint32_t*>(dst + 0x04) = 0;         // 400679a8
        *reinterpret_cast<uint32_t*>(dst + 0x08) = 0;         // 400679c0, delay slot
        *reinterpret_cast<uint32_t*>(dst + 0x0c) = kConstT5;  // 400679b4
    }

    // 400679c8: return buffer
    return buf;
}

// Exact port of allocLineDisplayGifPacket (PREVIEW MANAGER 0x402174A0)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineDisplayGifPacket is hookable
inline void* allocLineDisplayGifPacket(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineDisplayGifPacket, typeIndex);
    // Constants from prologue (slightly different arrangement than 40217830)
    const uint64_t kGifTagS3 = 0x000000DF00000004ull;
    const uint64_t kGifTagS5 = 0x1000400000008002ull;
    const uint64_t kGifTagS2 = 0x1000400000008005ull;
    const uint64_t kGifHeaderS6 = 0x000000006000000aull;
    const uint32_t kConstS1 = 0x01000101u;
    const uint32_t kConstT9 = 0x6c0103a0u;
    const uint32_t kConstT8 = 0x6c068000u;
    const uint32_t kConstT7 = 0x14000012u;
    const uint32_t kConstT6 = 0x10000000u;
    const uint32_t kConstT5 = 66u;
    const uint32_t kConstT4 = 2u;
    const uint32_t kConstS4 = 4u;

    // 40067514: iosMallocAlign(rootPtn, 384, 16)
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 384, 16));

    // Header setup (different offsets from 40217830: buf+32, buf+208)
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 208));
    *reinterpret_cast<uint32_t*>(buf + 0) = 0;  // Different: no count in [0]
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);
    const uint8_t* const templateData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::lineDispGifTemplate));

    for (int32_t subIdx = 0; subIdx < 2; ++subIdx) {
        const uint32_t typeBits = static_cast<uint32_t>(typeIndex) << 7;

        uint32_t prim0Alt = typeBits | kConstT4;  // | 2
        uint32_t prim1Alt = typeBits | kConstT4;
        uint32_t prim1 = typeBits | kConstT5;  // | 66
        uint32_t prim0 = typeBits | kConstT5;

        if (typeIndex != 0) {
            prim1 = prim1Alt;
            prim0 = prim0Alt;
        }

        uint8_t* const pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[subIdx]));

        const uint64_t gifTag0 = (static_cast<uint64_t>(prim0) << 47) | kGifTagS5;
        const uint64_t gifTag1 = (static_cast<uint64_t>(prim1) << 47) | kGifTagS2;

        *reinterpret_cast<uint64_t*>(pkt + 64) = gifTag1;
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeaderS6;
        *reinterpret_cast<uint32_t*>(pkt + 8) = kConstT6;
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConstS1;
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConstT9;
        *reinterpret_cast<uint64_t*>(pkt + 40) = kConstS4;
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConstT8;
        *reinterpret_cast<uint64_t*>(pkt + 72) = kGifTagS3;
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;

        uint8_t* dst = pkt + 80;
        const uint8_t* src = templateData;
        for (int32_t i = 0; i < 5; ++i) {
            std::memcpy(dst, src, 16);
            src += 16;
            dst += 16;
        }

        // 4006760c..40067630: a0 advances +4 twice before `sw t6,4(a0)`, so
        // 0x10000000 lands at +0x0c; +0x08 is the branch-delay `sw zero,0(a0)`.
        *reinterpret_cast<uint32_t*>(dst + 0x00) = kConstT7;
        *reinterpret_cast<uint32_t*>(dst + 0x04) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x08) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x0c) = kConstT6;
    }

    return buf;
}

// Exact port of lineDispAllocGifPacket_Fog_4qw (PREVIEW MANAGER 0x40217668)
// Name invented: not in the binary
// UPGRADED: mods -- lineDispAllocGifPacket_Fog_4qw is hookable
inline void* lineDispAllocGifPacket_Fog_4qw(int32_t typeIndex) {
    AOM_MOD_HOOK(lineDispAllocGifPacket_Fog_4qw, typeIndex);
    const uint64_t kGifTagS3 = 0x000000DF00000004ull;
    const uint64_t kGifTagS5 = 0x1000400000008002ull;
    const uint64_t kGifTagS2 = 0x1000400000008004ull;     // Different: 8004 not 8005
    const uint64_t kGifHeaderS6 = 0x0000000060000009ull;  // Different: 0009 not 000a
    const uint32_t kConstS1 = 0x01000101u;
    const uint32_t kConstT9 = 0x6c0103a0u;
    const uint32_t kConstT8 = 0x6c058000u;  // Different: 6c05 not 6c06
    const uint32_t kConstT7 = 0x14000012u;
    const uint32_t kConstT6 = 0x10000000u;
    const uint32_t kConstT5 = 66u;
    const uint32_t kConstT4 = 2u;
    const uint32_t kConstS4 = 4u;

    // 402176dc: iosMallocAlign(rootPtn, 352, 16)  -- 0x160
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 352, 16));

    // Header: buf+32, buf+192 (not 208)
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 192));  // 0xC0
    *reinterpret_cast<uint32_t*>(buf + 0) = 0;
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);
    const uint8_t* const templateData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::lineDispGifTemplateFog4));

    for (int32_t subIdx = 0; subIdx < 2; ++subIdx) {
        const uint32_t typeBits = static_cast<uint32_t>(typeIndex) << 7;

        uint32_t prim0Alt = typeBits | kConstT4;
        uint32_t prim1Alt = typeBits | kConstT4;
        uint32_t prim1 = typeBits | kConstT5;
        uint32_t prim0 = typeBits | kConstT5;

        if (typeIndex != 0) {
            prim1 = prim1Alt;
            prim0 = prim0Alt;
        }

        uint8_t* const pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[subIdx]));

        const uint64_t gifTag0 = (static_cast<uint64_t>(prim0) << 47) | kGifTagS5;
        const uint64_t gifTag1 = (static_cast<uint64_t>(prim1) << 47) | kGifTagS2;

        *reinterpret_cast<uint64_t*>(pkt + 64) = gifTag1;
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeaderS6;
        *reinterpret_cast<uint32_t*>(pkt + 8) = kConstT6;
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConstS1;
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConstT9;
        *reinterpret_cast<uint64_t*>(pkt + 40) = kConstS4;
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConstT8;
        *reinterpret_cast<uint64_t*>(pkt + 72) = kGifTagS3;
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;

        // Copy 4 quadwords (not 5)
        uint8_t* dst = pkt + 80;
        const uint8_t* src = templateData;
        for (int32_t i = 0; i < 4; ++i) {
            std::memcpy(dst, src, 16);
            src += 16;
            dst += 16;
        }

        // 400677d4..400677f8: a0 advances +4 twice before `sw t6,4(a0)`, so
        // 0x10000000 lands at +0x0c; +0x08 is the branch-delay `sw zero,0(a0)`.
        *reinterpret_cast<uint32_t*>(dst + 0x00) = kConstT7;
        *reinterpret_cast<uint32_t*>(dst + 0x04) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x08) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x0c) = kConstT6;
    }

    return buf;
}

// Exact port of lineDispAllocGifPacket_Frame2_10qw (PREVIEW MANAGER 0x40219408)
// Name invented: not in the binary
// UPGRADED: mods -- lineDispAllocGifPacket_Frame2_10qw is hookable
inline void* lineDispAllocGifPacket_Frame2_10qw(int32_t typeIndex) {
    AOM_MOD_HOOK(lineDispAllocGifPacket_Frame2_10qw, typeIndex);
    const uint64_t kGifTagS3 = 0x000000DF00000004ull;
    const uint64_t kGifTagS4 = 0x1000400000008000ull;     // Different: 8000
    const uint64_t kGifTagS1 = 0x100040000000800aull;     // Different: 800a
    const uint64_t kGifHeaderS7 = 0x000000006000000full;  // Different: 000f
    const uint32_t kConstT9 = 0x01000101u;
    const uint32_t kConstT8 = 0x6c0103a0u;
    const uint32_t kConstT7 = 0x6c0b8000u;  // Different: 6c0b
    const uint32_t kConstT6 = 0x14000014u;  // Different: 0014 not 0012
    const uint32_t kConstT5 = 0x10000000u;
    const uint32_t kConstS2 = 68u;      // Different: 68 not 66
    const uint32_t kConstS6 = 69u;      // Different: extra constant
    const uint32_t kConstS5 = 5u;       // Different: 5 not 2
    const uint32_t kHeaderCount = 20u;  // Different: 0x14 not 4

    // 40069484: iosMallocAlign(rootPtn, 544, 16)  -- 0x220
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 544, 16));

    // Header: count=20, buf+32, buf+288 (0x120)
    *reinterpret_cast<uint32_t*>(buf + 0) = kHeaderCount;
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 288));
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);
    const uint8_t* const templateData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::lineDispGifTemplateFrame2));

    for (int32_t subIdx = 0; subIdx < 2; ++subIdx) {
        const uint32_t typeBits = static_cast<uint32_t>(typeIndex) << 7;

        // Different constants: 5/68 and 5/69 instead of 2/66
        uint32_t prim1Alt = typeBits | kConstS5;  // | 5
        uint32_t prim1 = typeBits | kConstS2;     // | 68
        uint32_t prim0Alt = typeBits | kConstS5;  // | 5 (same as a1)
        uint32_t prim0 = typeBits | kConstS6;     // | 69

        if (typeIndex != 0) {
            prim1 = prim1Alt;
            prim0 = prim0Alt;
        }

        uint8_t* const pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[subIdx]));

        const uint64_t gifTag0 = (static_cast<uint64_t>(prim0) << 47) | kGifTagS4;
        const uint64_t gifTag1 = (static_cast<uint64_t>(prim1) << 47) | kGifTagS1;

        *reinterpret_cast<uint64_t*>(pkt + 64) = gifTag1;
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeaderS7;
        *reinterpret_cast<uint32_t*>(pkt + 8) = kConstT5;
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConstT9;
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConstT8;
        *reinterpret_cast<uint64_t*>(pkt + 40) = 4ull;  // a2=4 in register
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConstT7;
        *reinterpret_cast<uint64_t*>(pkt + 72) = kGifTagS3;
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;

        // Copy 10 quadwords (0xa iterations)
        uint8_t* dst = pkt + 80;
        const uint8_t* src = templateData;
        for (int32_t i = 0; i < 10; ++i) {
            std::memcpy(dst, src, 16);
            src += 16;
            dst += 16;
        }

        // 40069584..400695a8: a0 advances +4 twice before `sw t5,4(a0)`, so
        // 0x10000000 lands at +0x0c; +0x08 is the branch-delay `sw zero,0(a0)`.
        *reinterpret_cast<uint32_t*>(dst + 0x00) = kConstT6;
        *reinterpret_cast<uint32_t*>(dst + 0x04) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x08) = 0;
        *reinterpret_cast<uint32_t*>(dst + 0x0c) = kConstT5;
    }

    return buf;
}

// Exact port of allocLineObjectSinCosPacket (PREVIEW MANAGER 0x402179F0)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectSinCosPacket is hookable
// static function (MANAGER 0x402179F0, image 0x400679F0, 141 insns).
inline int32_t allocLineObjectSinCosPacket(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectSinCosPacket, typeIndex);
    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 1280, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 40067a6c-40067a80: header setup
    hdr[0] = 6;                                     // count
    hdr[1] = 0;                                     // pad
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;   // subpacket 0
    hdr[3] = static_cast<uint32_t>(base) + 0x290u;  // subpacket 1

    // s4 = typeIndex << 7 (dsll s4,v0,7)
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    // s5 = 0x10000000 (lui s5,0x1000)
    // s8 = 0xDF00000000000004 (lui 223 ; dsll32 0 ; ori 4)
    const uint32_t s5val = 0x10000000u;
    const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF) << 32) | 0x04u;

    // Two-pass loop (s7 = 0..1)
    uint32_t* ptrBase = &hdr[2];  // s3 = base + 8
    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        // 40067a8c-40067abc: GIF tag setup for subpacket
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x60000026ull;
        *reinterpret_cast<uint32_t*>(sub + 0x08) = s5val;
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;

        // 40067abc-40067ad8: typeIndex conditional (movn)
        // If typeIndex == 0: v0 = 0x42, else v0 = 0x02
        const uint32_t primBits = (typeIndex == 0) ? 0x42u : 0x02u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;

        // 40067ad4-40067b34: Build 64-bit values with conditional bits
        // v0 = s4 | v0cond ; v0 = v0 << 47 ; various ORs
        const uint64_t shifted = (typeBits | static_cast<uint64_t>(primBits)) << 47;
        const uint64_t base64_8002 = (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE |
                                     ::kernel::gsp1::GIFTAG_EOP | 2ull;
        // 40067aec/af0/af4/af8: the same four instructions with ori 0x8021 (NLOOP=0x21).
        const uint64_t base64_8021 = (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE |
                                     ::kernel::gsp1::GIFTAG_EOP | 33ull;

        *reinterpret_cast<uint64_t*>(sub + 0x20) = shifted | base64_8002;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c228000u;
        *reinterpret_cast<uint64_t*>(sub + 0x40) = shifted | base64_8021;

        // 40067b1c-40067b34: More setup
        uint8_t* ptr = sub + 0x50;  // s0 = a2 + 80
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;
        *reinterpret_cast<uint32_t*>(sub + 0x30) = s5val;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint64_t*>(sub + 0x48) = gifTagRegs;

        constexpr float kTwoPi = 0x1.921fb4p+2f;  // 0x40c90fda = 6.28318548f
        constexpr float kInv32 = 0x1.0p-5f;       // 0x3d000000 = 0.03125f = 1/32
        constexpr float kOne = 1.0f;

        for (int32_t step = 0; step < 33; ++step) {  // slti a0,s1,33 at 40067b84
            // f20 = (float)s1 * f23 * f22 = s1 * 2*pi / 32
            float angle = static_cast<float>(step) * kTwoPi * kInv32;
            float cosVal = ::kernel::iosGetCosf(angle);
            float sinVal = ::kernel::iosGetSinf(angle);

            // Build quadword: {cosVal, sinVal, 0, 1.0f}
            // The delay slot at 40067b7c stores cosf result to sp+16,
            // then 40067b80 stores sinf result to sp+20.
            float qw[4];
            qw[0] = cosVal;
            qw[1] = sinVal;
            qw[2] = 0.0f;
            qw[3] = kOne;

            // 40067ba0-40067ba4: lq/sq (copy 16 bytes)
            *reinterpret_cast<float*>(ptr + 0x00) = qw[0];
            *reinterpret_cast<float*>(ptr + 0x04) = qw[1];
            *reinterpret_cast<float*>(ptr + 0x08) = qw[2];
            *reinterpret_cast<float*>(ptr + 0x0c) = qw[3];
            ptr += 0x10;
        }

        // 40067bb0-40067bdc: Trailer
        *reinterpret_cast<uint32_t*>(ptr) = 0x14000012u;
        ptr += 4;
        *reinterpret_cast<uint32_t*>(ptr) = 0u;
        ptr += 4;
        *reinterpret_cast<uint32_t*>(ptr + 4) = s5val;
        *reinterpret_cast<uint32_t*>(ptr) = 0u;
    }

    return base;
}

// Exact port of allocLineObjectTemplatePacket12 (PREVIEW MANAGER 0x40217C28)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectTemplatePacket12 is hookable
// static function (MANAGER 0x40217C28, image 0x40067C28, 131 insns).
inline int32_t allocLineObjectTemplatePacket12(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectTemplatePacket12, typeIndex);
    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 1696, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 40067c9c-40067cc4: Header setup
    hdr[0] = 8;                                     // count
    hdr[1] = 0;                                     // pad
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;   // sub0
    hdr[3] = static_cast<uint32_t>(base) + 0x360u;  // sub1

    const uint64_t gifTagBase =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 2ull;
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    uint32_t* ptrBase = &hdr[2];  // t6 = base + 8

    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        // 40067ce0-40067cf8: Build conditional reg64
        // v0 = t9 | s5 (2), v1 = t9 | s6 (0x42), movn v1,v0,s0
        // If typeIndex != 0: v1 = (typeBits | ::kernel::gsp1::P_LINESTRIP), else v1 = (typeBits | ::kernel::gsp1::P_LINESTRIP | ::kernel::gsp1::PRIM_ABE)
        const uint64_t condBits = (typeIndex != 0)
                                      ? (typeBits | ::kernel::gsp1::P_LINESTRIP)
                                      : (typeBits | ::kernel::gsp1::P_LINESTRIP | ::kernel::gsp1::PRIM_ABE);
        const uint64_t gifTag = (condBits << 47) | gifTagBase;

        // 40067cfc-40067d70: Subpacket header (64 bytes at offsets 0x00-0x3c)
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint64_t*>(sub + 0x20) = gifTag;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x60000033ull;  // GIF tag
        *reinterpret_cast<uint32_t*>(sub + 0x08) = 0x10000000u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;
        *reinterpret_cast<uint32_t*>(sub + 0x30) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c038000u;

        uint8_t* dst = sub + 0x40;  // a2 = sub + 64
        // 40067d80-40067d84: Template source from reloc truetarget 0x4030F8B0
        // WIRING GAP: This reads from PS2 .rodata
        const uint8_t* src = ::kernel::ps2mem::ps2ptr<const uint8_t>(
            static_cast<std::uint32_t>(cell::manager::lineObjectTemplatePacket12));

        // t4 = (0xdf00 << 24) | s3 = 0xDF00_00000004
        const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF00) << 24) | 4ull;
        // t5 = reg64 (same as above)
        const uint64_t segGifTag = gifTag;

        // 40067d88-40067dec: Inner loop, 12 iterations
        for (int32_t seg = 0; seg < 12; ++seg) {
            *reinterpret_cast<uint64_t*>(dst) = segGifTag;
            dst += 8;

            *reinterpret_cast<uint64_t*>(dst) = gifTagRegs;
            dst += 8;

            // 40067d98: xor v1,t0,t8 where t8=11: v1=0 when t0==11
            // 40067da4-40067da8: movn a0,t2,v1: if v1!=0, a0=t2 (0x6c038000)
            // Initial a0=t7=0x10000000
            const uint32_t trailer = (seg == 11) ? 0x10000000u : 0x6c038000u;

            *reinterpret_cast<uint64_t*>(dst + 0x00) = *reinterpret_cast<const uint64_t*>(src + 0x00);
            *reinterpret_cast<uint64_t*>(dst + 0x08) = *reinterpret_cast<const uint64_t*>(src + 0x08);
            dst += 16;

            *reinterpret_cast<uint64_t*>(dst + 0x00) = *reinterpret_cast<const uint64_t*>(src + 0x10);
            *reinterpret_cast<uint64_t*>(dst + 0x08) = *reinterpret_cast<const uint64_t*>(src + 0x18);
            dst += 16;
            src += 32;  // a3 += 32

            // 40067dc8-40067dec: Trailer (16 bytes)
            *reinterpret_cast<uint32_t*>(dst) = 0x14000012u;  // t3
            dst += 4;
            *reinterpret_cast<uint32_t*>(dst) = 0u;
            dst += 4;
            *reinterpret_cast<uint32_t*>(dst) = 0u;
            dst += 4;
            *reinterpret_cast<uint32_t*>(dst) = trailer;
            dst += 4;
        }
    }

    return base;
}

// Exact port of allocLineObjectCubePacket (PREVIEW MANAGER 0x40218B78)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectCubePacket is hookable
// static function (PREVIEW MANAGER 0x40218B78, image 0x40068B78,
inline int32_t allocLineObjectCubePacket(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectCubePacket, typeIndex);
    constexpr float one = 1.0f;              // 0x3f800000
    constexpr float negSide = -0.79999995f;  // 0xbf4ccccc = neg.s f1,f2 (40068b94)
    constexpr float side = 0.79999995f;      // 0x3f4ccccc (40068b78-80)
    constexpr float height = 2.0f;           // 0x40000000

    // Build template on stack (160 bytes = 10 quadwords)
    // Exact order from swc1/sw stores at 40068c0c-40068cb0
    float stackTemplate[40];
    // Qword 0: sp+0x00..0x0c
    stackTemplate[0] = side;
    stackTemplate[1] = 0.0f;
    stackTemplate[2] = negSide;
    stackTemplate[3] = one;
    // Qword 1: sp+0x10..0x1c
    stackTemplate[4] = 0.0f;
    stackTemplate[5] = height;
    stackTemplate[6] = 0.0f;
    stackTemplate[7] = one;
    // Qword 2: sp+0x20..0x2c
    stackTemplate[8] = negSide;
    stackTemplate[9] = 0.0f;
    stackTemplate[10] = negSide;
    stackTemplate[11] = one;
    // Qword 3: sp+0x30..0x3c
    stackTemplate[12] = negSide;
    stackTemplate[13] = 0.0f;
    stackTemplate[14] = side;
    stackTemplate[15] = one;
    // Qword 4: sp+0x40..0x4c
    stackTemplate[16] = 0.0f;
    stackTemplate[17] = height;
    stackTemplate[18] = 0.0f;
    stackTemplate[19] = one;
    // Qword 5: sp+0x50..0x5c
    stackTemplate[20] = side;
    stackTemplate[21] = 0.0f;
    stackTemplate[22] = side;
    stackTemplate[23] = one;
    // Qword 6: sp+0x60..0x6c
    stackTemplate[24] = negSide;
    stackTemplate[25] = 0.0f;
    stackTemplate[26] = side;
    stackTemplate[27] = one;
    // Qword 7: sp+0x70..0x7c
    stackTemplate[28] = negSide;
    stackTemplate[29] = 0.0f;
    stackTemplate[30] = negSide;
    stackTemplate[31] = one;
    // Qword 8: sp+0x80..0x8c
    stackTemplate[32] = side;
    stackTemplate[33] = 0.0f;
    stackTemplate[34] = negSide;
    stackTemplate[35] = one;
    // Qword 9: sp+0x90..0x9c
    stackTemplate[36] = side;
    stackTemplate[37] = 0.0f;
    stackTemplate[38] = side;
    stackTemplate[39] = one;

    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 544, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 40068cb8-40068cec: Header setup
    hdr[0] = 16;                                    // count
    hdr[1] = 0;                                     // pad
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;   // sub0
    hdr[3] = static_cast<uint32_t>(base) + 0x120u;  // sub1 (288)

    // Constants from prologue
    const uint64_t gifTag1Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 10ull;
    const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF) << 32) | 0x04ull;
    const uint64_t gifTag0Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 2ull;
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    uint32_t* ptrBase = &hdr[2];

    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        // Conditional: if typeIndex != 0: use 2, else 0x42
        const uint64_t prim = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_LINESTRIP)
                                               : (typeBits | ::kernel::gsp1::P_LINESTRIP | ::kernel::gsp1::PRIM_ABE);
        const uint64_t gifTag1 = (prim << 47) | gifTag1Base;
        const uint64_t gifTag0 = (prim << 47) | gifTag0Base;

        // 40068d3c-40068d78: Subpacket header
        *reinterpret_cast<uint64_t*>(sub + 0x40) = gifTag1;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x6000000full;  // s6 = GIF tag
        *reinterpret_cast<uint32_t*>(sub + 0x08) = 0x10000000u;    // t6
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;  // s1
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;  // t9
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;         // s4
        *reinterpret_cast<uint32_t*>(sub + 0x30) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c0b8000u;  // t8
        *reinterpret_cast<uint64_t*>(sub + 0x48) = gifTagRegs;
        *reinterpret_cast<uint64_t*>(sub + 0x20) = gifTag0;

        // 40068d7c-40068d98: Copy 10 quadwords from stack template
        uint8_t* dst = sub + 0x50;
        const float* src = stackTemplate;

        for (int32_t i = 0; i < 10; ++i) {
            *reinterpret_cast<float*>(dst + 0x00) = src[0];
            *reinterpret_cast<float*>(dst + 0x04) = src[1];
            *reinterpret_cast<float*>(dst + 0x08) = src[2];
            *reinterpret_cast<float*>(dst + 0x0c) = src[3];
            src += 4;
            dst += 16;
        }

        // 40068d9c-40068dc0: Trailer
        *reinterpret_cast<uint32_t*>(dst) = 0x14000012u;  // t7
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst) = 0u;
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst + 4) = 0x10000000u;  // t6
        *reinterpret_cast<uint32_t*>(dst) = 0u;
    }

    return base;
}

// Exact port of allocLineObjectTrianglePacket (PREVIEW MANAGER 0x40218DF0)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectTrianglePacket is hookable
// static function (MANAGER 0x40218DF0, image 0x40068DF0, 154 insns).
inline int32_t allocLineObjectTrianglePacket(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectTrianglePacket, typeIndex);
    // Float constants (all properly initialized in prologue)
    constexpr float one = 1.0f;              // 0x3f800000
    constexpr float negHalf = -0.5f;         // 0xbf000000
    constexpr float height = 2.0f;           // 0x40000000
    constexpr float negSin60 = -0.8660254f;  // 0xbf5db3d7 = -sqrt(3)/2
    constexpr float sin60 = 0.8660254f;      // 0x3f5db3d7 = +sqrt(3)/2

    // Build template on stack (128 bytes = 8 quadwords)
    // Exact order from sw/swc1 stores at 40068e94-40068f18
    float stackTemplate[32];
    // Qword 0: sp+0x00..0x0c
    stackTemplate[0] = 0.0f;
    stackTemplate[1] = 0.0f;
    stackTemplate[2] = one;
    stackTemplate[3] = one;
    // Qword 1: sp+0x10..0x1c
    stackTemplate[4] = negSin60;
    stackTemplate[5] = 0.0f;
    stackTemplate[6] = negHalf;
    stackTemplate[7] = one;
    // Qword 2: sp+0x20..0x2c
    stackTemplate[8] = 0.0f;
    stackTemplate[9] = height;
    stackTemplate[10] = 0.0f;
    stackTemplate[11] = one;
    // Qword 3: sp+0x30..0x3c
    stackTemplate[12] = 0.0f;
    stackTemplate[13] = 0.0f;
    stackTemplate[14] = one;
    stackTemplate[15] = one;
    // Qword 4: sp+0x40..0x4c
    stackTemplate[16] = sin60;
    stackTemplate[17] = 0.0f;
    stackTemplate[18] = negHalf;
    stackTemplate[19] = one;
    // Qword 5: sp+0x50..0x5c
    stackTemplate[20] = 0.0f;
    stackTemplate[21] = height;
    stackTemplate[22] = 0.0f;
    stackTemplate[23] = one;
    // Qword 6: sp+0x60..0x6c
    stackTemplate[24] = negSin60;
    stackTemplate[25] = 0.0f;
    stackTemplate[26] = negHalf;
    stackTemplate[27] = one;
    // Qword 7: sp+0x70..0x7c
    stackTemplate[28] = sin60;
    stackTemplate[29] = negHalf;
    stackTemplate[30] = one;
    stackTemplate[31] = 0.0f;

    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 480, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 40068f1c-40068f54: Header setup
    hdr[0] = 18;                                    // count
    hdr[1] = 0;                                     // pad
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;   // sub0
    hdr[3] = static_cast<uint32_t>(base) + 0x100u;  // sub1 (256)

    // Constants from prologue
    const uint64_t gifTag1Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 8ull;
    const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF) << 32) | 0x04ull;
    const uint64_t gifTag0Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 2ull;
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    uint32_t* ptrBase = &hdr[2];

    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        // Conditional: if typeIndex != 0: use 2, else 0x42
        const uint64_t prim = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_LINESTRIP)
                                               : (typeBits | ::kernel::gsp1::P_LINESTRIP | ::kernel::gsp1::PRIM_ABE);
        const uint64_t gifTag1 = (prim << 47) | gifTag1Base;
        const uint64_t gifTag0 = (prim << 47) | gifTag0Base;

        // 40068fa4-40068fe0: Subpacket header
        *reinterpret_cast<uint64_t*>(sub + 0x40) = gifTag1;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x6000000dull;  // s6 = GIF tag
        *reinterpret_cast<uint32_t*>(sub + 0x08) = 0x10000000u;    // t6
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;  // s1
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;  // t9
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;         // s4
        *reinterpret_cast<uint32_t*>(sub + 0x30) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c098000u;  // t8
        *reinterpret_cast<uint64_t*>(sub + 0x48) = gifTagRegs;
        *reinterpret_cast<uint64_t*>(sub + 0x20) = gifTag0;

        // 40068fe4-40069000: Copy 8 quadwords from stack template
        uint8_t* dst = sub + 0x50;
        const float* src = stackTemplate;

        for (int32_t i = 0; i < 8; ++i) {
            *reinterpret_cast<float*>(dst + 0x00) = src[0];
            *reinterpret_cast<float*>(dst + 0x04) = src[1];
            *reinterpret_cast<float*>(dst + 0x08) = src[2];
            *reinterpret_cast<float*>(dst + 0x0c) = src[3];
            src += 4;
            dst += 16;
        }

        // 40069004-40069028: Trailer
        *reinterpret_cast<uint32_t*>(dst) = 0x14000012u;  // t7
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst) = 0u;
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst + 4) = 0x10000000u;  // t6
        *reinterpret_cast<uint32_t*>(dst) = 0u;
    }

    return base;
}

// Exact port of allocLineObjectTemplatePacket4 (PREVIEW MANAGER 0x40219058)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectTemplatePacket4 is hookable
// static function (MANAGER 0x40219058, image 0x40069058, 118 insns).
inline int32_t allocLineObjectTemplatePacket4(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectTemplatePacket4, typeIndex);
    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 352, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 400690e0-40069114: Header setup
    hdr[0] = 20;                                   // count
    hdr[1] = 0;                                    // pad
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;  // sub0
    hdr[3] = static_cast<uint32_t>(base) + 0xC0u;  // sub1 (192)

    const uint64_t gifTag1Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 4ull;
    const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF) << 32) | 0x04ull;
    const uint64_t gifTag0Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP;
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    uint32_t* ptrBase = &hdr[2];

    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        const uint64_t prim1 = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_TRISTRIP)
                                                : (typeBits | ::kernel::gsp1::P_TRISTRIP | ::kernel::gsp1::PRIM_ABE);
        const uint64_t prim0 = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_TRIFAN)
                                                : (typeBits | ::kernel::gsp1::P_TRIFAN | ::kernel::gsp1::PRIM_ABE);
        const uint64_t gifTag1 = (prim1 << 47) | gifTag1Base;
        const uint64_t gifTag0 = (prim0 << 47) | gifTag0Base;

        // 4006916c-400691ac: Subpacket header
        *reinterpret_cast<uint64_t*>(sub + 0x40) = gifTag1;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x60000009ull;  // s7 = GIF tag
        *reinterpret_cast<uint32_t*>(sub + 0x08) = 0x10000000u;    // t5
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;  // t9
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;  // t8
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;         // a2
        *reinterpret_cast<uint32_t*>(sub + 0x30) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c058000u;  // t7
        *reinterpret_cast<uint64_t*>(sub + 0x48) = gifTagRegs;
        *reinterpret_cast<uint64_t*>(sub + 0x20) = gifTag0;

        // 400691b0-400691d0: Copy 4 quadwords from template
        uint8_t* dst = sub + 0x50;
        // WIRING GAP: This reads from PS2 .rodata 0x4030FA30
        const uint8_t* src = ::kernel::ps2mem::ps2ptr<const uint8_t>(
            static_cast<std::uint32_t>(cell::manager::lineObjectTemplatePacket4));  // s8

        for (int32_t i = 0; i < 4; ++i) {
            // lq/sq copy
            *reinterpret_cast<uint64_t*>(dst + 0x00) = *reinterpret_cast<const uint64_t*>(src + 0x00);
            *reinterpret_cast<uint64_t*>(dst + 0x08) = *reinterpret_cast<const uint64_t*>(src + 0x08);
            src += 16;
            dst += 16;
        }

        // 400691d4-400691f8: Trailer
        *reinterpret_cast<uint32_t*>(dst) = 0x14000014u;  // t6
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst) = 0u;
        dst += 4;
        *reinterpret_cast<uint32_t*>(dst + 4) = 0x10000000u;  // t5
        *reinterpret_cast<uint32_t*>(dst) = 0u;
    }

    return base;
}

// Exact port of allocLineObjectTemplatePacket3 (PREVIEW MANAGER 0x40219230)
// Name invented: not in the binary
// UPGRADED: mods -- allocLineObjectTemplatePacket3 is hookable
// static function (PREVIEW MANAGER 0x40219230, image 0x40069230,
inline int32_t allocLineObjectTemplatePacket3(int32_t typeIndex) {
    AOM_MOD_HOOK(allocLineObjectTemplatePacket3, typeIndex);
    // 400692ac: iosMallocAlign(rootPtn, 320, 16). 320 = 0x20 header + 2 * 0x90.
    void* const buf = ::kernel::iosMallocAlign(::kernel::rootPtn, 320, 16);
    const int32_t base = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(buf));
    uint32_t* const hdr = reinterpret_cast<uint32_t*>(buf);

    // 400692c4-400692ec
    hdr[0] = 0;
    hdr[1] = 0;
    hdr[2] = static_cast<uint32_t>(base) + 0x20u;  // sub0
    hdr[3] = static_cast<uint32_t>(base) + 0xB0u;  // sub1 (176)

    const uint64_t gifTag1Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 3ull;
    const uint64_t gifTagRegs = (static_cast<uint64_t>(0xDF) << 32) | 0x04ull;
    const uint64_t gifTag0Base =
        (1ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP | 2ull;
    const uint64_t typeBits = static_cast<uint64_t>(typeIndex) << 7;

    uint32_t* ptrBase = &hdr[2];

    for (int subIdx = 0; subIdx < 2; ++subIdx) {
        uint8_t* const sub = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(ptrBase[subIdx]));

        // 40069314-40069340: movn v1,a1,s0 / movn a0,v0,s0
        const uint64_t prim1 = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_TRISTRIP)
                                                : (typeBits | ::kernel::gsp1::P_TRISTRIP | ::kernel::gsp1::PRIM_ABE);
        const uint64_t prim0 = (typeIndex != 0) ? (typeBits | ::kernel::gsp1::P_TRIFAN)
                                                : (typeBits | ::kernel::gsp1::P_TRIFAN | ::kernel::gsp1::PRIM_ABE);
        const uint64_t gifTag1 = (prim1 << 47) | gifTag1Base;
        const uint64_t gifTag0 = (prim0 << 47) | gifTag0Base;

        // 40069344-40069384, in binary store order
        *reinterpret_cast<uint64_t*>(sub + 0x40) = gifTag1;
        *reinterpret_cast<uint64_t*>(sub + 0x00) = 0x60000008ull;  // s7 = GIF tag
        *reinterpret_cast<uint32_t*>(sub + 0x08) = 0x10000000u;    // t5
        *reinterpret_cast<uint32_t*>(sub + 0x0c) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x10) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x14) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x18) = 0x01000101u;  // t9
        *reinterpret_cast<uint32_t*>(sub + 0x1c) = 0x6c0103a0u;  // t8
        *reinterpret_cast<uint64_t*>(sub + 0x28) = 4ull;         // a2
        *reinterpret_cast<uint32_t*>(sub + 0x30) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x34) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x38) = 0u;
        *reinterpret_cast<uint32_t*>(sub + 0x3c) = 0x6c048000u;  // t7
        *reinterpret_cast<uint64_t*>(sub + 0x48) = gifTagRegs;
        *reinterpret_cast<uint64_t*>(sub + 0x20) = gifTag0;

        // 40069390-400693a8: 3 quadwords from reloc truetarget 0x4030FA70.
        // WIRING GAP: reads PS2 .rodata directly, as the siblings do.
        uint8_t* dst = sub + 0x50;
        const uint8_t* src = ::kernel::ps2mem::ps2ptr<const uint8_t>(
            static_cast<std::uint32_t>(cell::manager::lineObjectTemplatePacket3));  // s8

        for (int32_t i = 0; i < 3; ++i) {
            *reinterpret_cast<uint64_t*>(dst + 0x00) = *reinterpret_cast<const uint64_t*>(src + 0x00);
            *reinterpret_cast<uint64_t*>(dst + 0x08) = *reinterpret_cast<const uint64_t*>(src + 0x08);
            src += 16;
            dst += 16;
        }

        // 400693ac-400693d0
        *reinterpret_cast<uint32_t*>(dst + 0x00) = 0x14000014u;  // t6
        *reinterpret_cast<uint32_t*>(dst + 0x04) = 0u;
        *reinterpret_cast<uint32_t*>(dst + 0x08) = 0u;
        *reinterpret_cast<uint32_t*>(dst + 0x0c) = 0x10000000u;  // t5
    }

    return base;
}

}  // namespace manager
