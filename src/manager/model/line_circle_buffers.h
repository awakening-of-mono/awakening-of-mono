#pragma once

#include <cstdint>
#include <cstring>                           // std::memset
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign
#include "../../kernel/math/ios_math.h"      // kernel::iosGetSinf, kernel::iosGetCosf

namespace manager {

// Exact port of buildLineCircleScissorBuffer (PREVIEW MANAGER 0x40217E38)
// Name invented: not in the binary
// UPGRADED: mods -- buildLineCircleScissorBuffer is hookable
// UNRECOVERABLE: Argument order (int32_t typeIndex vs float). PS2 EABI uses independent
// register pools for int/float args. Chose int32_t to match the existing small siblings
// in line_disp_gif_packets.h which use the same typeIndex pattern.
inline void* buildLineCircleScissorBuffer(int32_t typeIndex) {
    AOM_MOD_HOOK(buildLineCircleScissorBuffer, typeIndex);
    // Float constants from prologue (0x40067fd4..0x40067ffc)
    const float kOne = 1.0f;                    // 0x3f80 - f24
    const float kTwelve = 12.0f;                // 0x4140 - f23
    const float kTwoPi = 0x1.921fb40000000p+2;  // 0x40c90fda - f25 (inner loop)
    const float kPi = 0x1.921fb40000000p+1;     // 0x40490fda - f26 (outer loop)

    // 0x40067e98: iosMallocAlign(rootPtn, 11200, 16)
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 11200, 16));

    // Header setup (0x40067ea0..0x40067ec8)
    *reinterpret_cast<uint32_t*>(buf + 0) = 10;  // count
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 5616));
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* const subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);

    // GIF tag constants (0x40067f1c..0x40067fbc)
    const uint64_t kGifTagBase1 = 0x1000400000008002ull;  // s4
    const uint64_t kGifTagBase2 = 0x1000400000008005ull;  // s1
    const uint64_t kGifTagBase3 = 0x000000DF00000004ull;  // t2 | v0
    const uint64_t kGifHeader = 0x000000006000015cull;    // GIF header address

    const uint32_t kConst0101 = 0x01000101u;
    const uint32_t kConst03a0 = 0x6c0103a0u;
    const uint32_t kConst8000_e = 0x6c0e8000u;  // s3 / terminator base
    const uint32_t kTerminator = 0x14000012u;   // s4
    const uint32_t kZeroTerm = 0x10000000u;

    // Process 2 subpackets (0x40067ed8..0x4006825c)
    for (int32_t pktIdx = 0; pktIdx < 2; ++pktIdx) {
        const uint32_t t0_base = static_cast<uint32_t>(typeIndex) << 7;

        // Compute GIF tag PRIM field based on typeIndex (0x40067ee8..0x40067f60)
        uint32_t primVal0 = t0_base | 66u;  // default: | 0x42
        uint32_t primVal1 = t0_base | 2u;
        if (typeIndex != 0) {
            primVal0 = primVal1;  // movn at 0x40067f00
        }

        uint32_t primVal2 = t0_base | 66u;
        if (typeIndex != 0) {
            primVal2 = primVal1;  // movn at 0x40067f48
        }

        // Build 64-bit GIF tags (dsll32 by 15 = shift by 47)
        const uint64_t gifTag0 = (static_cast<uint64_t>(primVal0) << 47) | kGifTagBase1;
        const uint64_t gifTag1 = (static_cast<uint64_t>(primVal2) << 47) | kGifTagBase2;

        // Get subpacket pointer (0x40067f14)
        uint8_t* pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[pktIdx]));

        // Write initial GIF packet header (0x40067f6c..0x40067fd4)
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;       // 0x40067f6c
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeader;     // 0x40067f98
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConst0101;    // 0x40067f78
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConst03a0;    // 0x40067f80
        *reinterpret_cast<uint64_t*>(pkt + 40) = 4ull;          // 0x40067fc0
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;             // 0x40067fc8
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;             // 0x40067fcc
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;             // 0x40067fd0
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConst8000_e;  // 0x40067f94
        *reinterpret_cast<uint32_t*>(pkt + 8) = 0x10000000u;    // 0x40067fa0
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;             // 0x40067fa8
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;             // 0x40067fb0
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;             // 0x40067fb8

        // s0 = pkt + 64 (current write position at 0x40067f9c)
        uint8_t* cursor = pkt + 64;

        // s6 = gifTag1, s5 = kGifTagBase3 (used in inner loop)
        const uint64_t tagLo = gifTag1;
        const uint64_t tagHi = kGifTagBase3;

        // Phase 1: 11 rings × 13 vertices (0x40068000..0x400680d8)
        for (int32_t ring = 0; ring < 11; ++ring) {
            // Outer angle = (ring + 1) * π / 12 (0x4006800c..0x4006801c)
            float outerAngle = ::vu0::ps2_div((static_cast<float>(ring) + kOne) * kPi, kTwelve);
            float sinOuter = ::kernel::iosGetSinf(outerAngle);  // 0x40068020, result in f21
            float cosOuter = ::kernel::iosGetCosf(outerAngle);  // 0x4006802c, result in f22

            // Write GIF tags at current position (0x40068034..0x40068040)
            *reinterpret_cast<uint64_t*>(cursor) = tagLo;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = tagHi;
            cursor += 8;

            // Inner loop: 13 vertices (0x40068048..0x400680ac)
            for (int32_t vtx = 0; vtx < 13; ++vtx) {
                // Inner angle = vtx * 2π / 12 (0x40068054..0x40068060)
                float innerAngle = ::vu0::ps2_div(static_cast<float>(vtx) * kTwoPi, kTwelve);
                float cosInner = ::kernel::iosGetCosf(innerAngle);  // 0x40068064
                float sinInner = ::kernel::iosGetSinf(innerAngle);  // 0x40068078

                // Compute vertex (0x40068070..0x40068080)
                float x = sinOuter * cosInner;  // 0x40068070: f0 = f21 * f0
                float y = sinOuter * sinInner;  // 0x40068080: f0 = f21 * f0

                float qw[4];
                qw[0] = x;
                qw[1] = cosOuter;
                qw[2] = y;
                qw[3] = kOne;
                std::memcpy(cursor, qw, 16);  // sq at 0x400680a4
                cursor += 16;
            }

            // Write terminator (0x400680b0..0x400680d4)
            *reinterpret_cast<uint32_t*>(cursor) = kTerminator;  // 0x400680b0
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;  // 0x400680b8
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;  // 0x400680c4
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = kConst8000_e;  // 0x400680d0
            cursor += 4;
        }

        // Reset constants for phase 2 (0x400680dc..0x4006812c)
        const uint64_t s5_phase2 = (static_cast<uint64_t>(primVal2) << 47) | 0x100040000000800dull;
        const uint64_t s4_phase2 = kGifTagBase3;
        const int32_t s6_const = 12;  // special case check

        // Phase 2: 12 rings × 13 vertices (0x40068130..0x40068248)
        for (int32_t ring = 0; ring < 12; ++ring) {
            // Outer angle = ring * 2π / 12 (0x40068130..0x40068154)
            // Note: phase 2 uses 2π, not π
            float outerAngle = ::vu0::ps2_div(static_cast<float>(ring) * kTwoPi, kTwelve);
            float sinOuter = ::kernel::iosGetSinf(outerAngle);  // 0x40068158
            float cosOuter = ::kernel::iosGetCosf(outerAngle);  // 0x40068164

            // Write GIF tags (0x4006816c..0x40068178)
            *reinterpret_cast<uint64_t*>(cursor) = s5_phase2;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = s4_phase2 | 4ull;
            cursor += 8;

            // Inner loop: 13 vertices (0x40068180..0x4006820c)
            for (int32_t vtx = 0; vtx < 13; ++vtx) {
                float scale;
                if (vtx == s6_const) {
                    // Special case: zero the scale when vtx == 12 (beq at 0x40068180 -> 0x400681b0)
                    scale = 0.0f;  // mtc1 zero at 0x400681b8
                } else {
                    // Inner angle = vtx * π / 12 (0x40068188..0x400681a4)
                    float innerAngle = ::vu0::ps2_div(static_cast<float>(vtx) * kPi, kTwelve);
                    scale = ::kernel::iosGetSinf(innerAngle);  // 0x402181a0
                }

                // Inner angle for cos (always computed: 0x400681bc..0x400681d0)
                float innerAngle2 = ::vu0::ps2_div(static_cast<float>(vtx) * kPi, kTwelve);
                float cosInner = ::kernel::iosGetCosf(innerAngle2);  // 0x402181d4

                // Compute vertex (0x400681c4..0x40068200)
                float x = cosOuter * scale;  // 0x400681c4
                float y = sinOuter * scale;  // 0x400681dc

                // Build quadword: [x, y, cosInner, 1.0]
                float qw[4];
                qw[0] = x;
                qw[1] = y;
                qw[2] = cosInner;
                qw[3] = kOne;
                std::memcpy(cursor, qw, 16);  // sq at 0x40068204
                cursor += 16;
            }

            // Write terminator with conditional (0x40068210..0x40068244)
            *reinterpret_cast<uint32_t*>(cursor) = 0x17000000u;  // 0x40068218
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            // xori a0,s2,0x000b at 0x40068214: if ring != 11, use s3, else use 0x10000000
            uint32_t termVal = (ring == 11) ? kZeroTerm : kConst8000_e;
            *reinterpret_cast<uint32_t*>(cursor) = termVal;  // movn at 0x40068238
            cursor += 4;
        }
    }

    return buf;
}

// Exact port of buildLineCircleFogBuffer (PREVIEW MANAGER 0x402182B8)
// Name invented: not in the binary
// UPGRADED: mods -- buildLineCircleFogBuffer is hookable
inline void* buildLineCircleFogBuffer(int32_t typeIndex) {
    AOM_MOD_HOOK(buildLineCircleFogBuffer, typeIndex);
    // Float constants from prologue (0x4006846c..0x4006849c)
    const float kTwoPi = 0x1.921fb40000000p+2;  // 0x40c90fda - f25
    const float kEleven = 11.0f;                // 0x4130 - f24
    const float kHalf = 0.5f;                   // 0x3f00 - f22
    const float kOne = 1.0f;                    // 0x3f80 - f23
    const float kNine = 9.0f;                   // 0x4110 - f27
    const float kNegHalf = -0.5f;               // 0xbf00 - f26

    // 0x4006831c: iosMallocAlign(rootPtn, 6048, 16)
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 6048, 16));

    // Header setup (0x40068324..0x40068354)
    *reinterpret_cast<uint32_t*>(buf + 0) = 12;  // count
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 3040));
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* const subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);

    // GIF tag constants
    const uint64_t kGifTagBase1 = 0x1000400000008002ull;
    const uint64_t kGifTagBase2 = 0x100040000000800cull;
    const uint64_t kGifTagBase3 = 0x000000DF00000004ull;
    const uint64_t kGifHeader = 0x00000000600000bbull;

    const uint32_t kConst0101 = 0x01000101u;
    const uint32_t kConst03a0 = 0x6c0103a0u;
    const uint32_t kConst8000_d = 0x6c0d8000u;  // s5
    const uint32_t kConst8000_3 = 0x6c038000u;  // s3
    const uint32_t kTerminator = 0x14000012u;   // s4

    // Process 2 subpackets (0x40068368..0x400686d4)
    for (int32_t pktIdx = 0; pktIdx < 2; ++pktIdx) {
        const uint32_t t0_base = static_cast<uint32_t>(typeIndex) << 7;

        // Compute GIF tag PRIM field based on typeIndex
        uint32_t primVal0 = t0_base | 66u;
        uint32_t primVal1 = t0_base | 2u;
        if (typeIndex != 0) {
            primVal0 = primVal1;
        }
        uint32_t primVal2 = t0_base | 66u;
        if (typeIndex != 0) {
            primVal2 = primVal1;
        }

        const uint64_t gifTag0 = (static_cast<uint64_t>(primVal0) << 47) | kGifTagBase1;
        const uint64_t gifTag1 = (static_cast<uint64_t>(primVal2) << 47) | kGifTagBase2;

        uint8_t* pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[pktIdx]));

        // Write initial GIF packet header (0x400683f4..0x40068468)
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeader;
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConst0101;
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConst03a0;
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConst8000_d;
        *reinterpret_cast<uint64_t*>(pkt + 40) = 4ull;
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 8) = 0x10000000u;
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;

        uint8_t* cursor = pkt + 64;

        const uint64_t tagLo = gifTag1;
        const uint64_t tagHi = kGifTagBase3 | 4ull;

        // Phase 1: 10 rings × 12 vertices (0x400684a0..0x40068570)
        for (int32_t ring = 0; ring < 10; ++ring) {
            // Height offset = ring / 9.0 + (-0.5) (0x400684a0..0x400684c8)
            float heightOffset = ::vu0::ps2_div(static_cast<float>(ring), kNine) + kNegHalf;

            // Write GIF tags
            *reinterpret_cast<uint64_t*>(cursor) = tagLo;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = tagHi;
            cursor += 8;

            // Inner loop: 12 vertices (0x400684d0..0x40068534)
            for (int32_t vtx = 0; vtx < 12; ++vtx) {
                // Angle = vtx * 2π / 11.0 (0x400684d0..0x400684e8)
                float angle = ::vu0::ps2_div(static_cast<float>(vtx) * kTwoPi, kEleven);
                float cosVal = ::kernel::iosGetCosf(angle) * kHalf;  // 0x402184ec + mul
                float sinVal = ::kernel::iosGetSinf(angle) * kHalf;  // 0x40218500 + mul

                // Build quadword: [cosVal, sinVal, heightOffset, 1.0]
                float qw[4];
                qw[0] = cosVal;
                qw[1] = sinVal;
                qw[2] = heightOffset;
                qw[3] = kOne;
                std::memcpy(cursor, qw, 16);
                cursor += 16;
            }

            // Write terminator (0x40068538..0x4006856c)
            *reinterpret_cast<uint32_t*>(cursor) = kTerminator;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            // xori a1,s2,0x0009: if ring != 9, use s5, else use s3
            uint32_t termVal = (ring == 9) ? kConst8000_3 : kConst8000_d;
            *reinterpret_cast<uint32_t*>(cursor) = termVal;
            cursor += 4;
        }

        // Reset for phase 2 (0x40068574..0x400685b0)
        const uint64_t s4_phase2 = (static_cast<uint64_t>(primVal2) << 47) | kGifTagBase1;
        const uint64_t s3_phase2 = kGifTagBase3 | 4ull;

        // Phase 2: 11 rings with 2 vertices each (0x400685b8..0x400686c0)
        for (int32_t ring = 0; ring < 11; ++ring) {
            // Angle = ring * 2π / 11.0 (0x400685b8..0x400685e0)
            float angle = ::vu0::ps2_div(static_cast<float>(ring) * kTwoPi, kEleven);
            float cosVal1 = ::kernel::iosGetCosf(angle) * kHalf;  // 0x402185e4
            float sinVal1 = ::kernel::iosGetSinf(angle) * kHalf;  // 0x40218600

            // Second cos/sin at same angle (0x40068624, 0x40068638)
            float cosVal2 = ::kernel::iosGetCosf(angle) * kHalf;
            float sinVal2 = ::kernel::iosGetSinf(angle) * kHalf;

            // Write GIF tags and two quadwords (0x40068674..0x40068698)
            *reinterpret_cast<uint64_t*>(cursor) = s4_phase2;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = s3_phase2;
            cursor += 8;

            // First quadword: [cosVal1, sinVal1, -0.5, 1.0]
            float qw1[4];
            qw1[0] = cosVal1;
            qw1[1] = sinVal1;
            qw1[2] = kNegHalf;
            qw1[3] = kOne;
            std::memcpy(cursor, qw1, 16);
            cursor += 16;

            // Second quadword: [cosVal2, sinVal2, 0.5, 1.0]
            float qw2[4];
            qw2[0] = cosVal2;
            qw2[1] = sinVal2;
            qw2[2] = kHalf;
            qw2[3] = kOne;
            std::memcpy(cursor, qw2, 16);
            cursor += 16;

            // Write terminator (0x4006869c..0x400686bc)
            *reinterpret_cast<uint32_t*>(cursor) = 0x17000000u;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            // xori v1,s2,0x000a: if ring != 10, use s1, else use 0x10000000
            uint32_t termVal = (ring == 10) ? 0x10000000u : kConst8000_3;
            *reinterpret_cast<uint32_t*>(cursor) = termVal;
            cursor += 4;
        }
    }

    return buf;
}

// Exact port of buildLineCirclePositionBuffer (PREVIEW MANAGER 0x40218730)
// Name invented: not in the binary
// UPGRADED: mods -- buildLineCirclePositionBuffer is hookable
inline void* buildLineCirclePositionBuffer(int32_t typeIndex) {
    AOM_MOD_HOOK(buildLineCirclePositionBuffer, typeIndex);
    // Float constants from prologue (0x400688e0..0x40068908)
    const float kTwoPi = 0x1.921fb40000000p+2;  // 0x40c90fda - f26
    const float kTwelve = 12.0f;                // 0x4140 - f25
    const float kHalf = 0.5f;                   // 0x3f00 - f24
    const float kOne = 1.0f;                    // 0x3f80 - f23
    const float kTen = 10.0f;                   // 0x4120 - f27

    // 0x40068794: iosMallocAlign(rootPtn, 6976, 16)
    uint8_t* const buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 6976, 16));

    // Header setup (0x4006879c..0x400687c4)
    *reinterpret_cast<uint32_t*>(buf + 0) = 14;  // count
    *reinterpret_cast<uint32_t*>(buf + 8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 32));
    *reinterpret_cast<uint32_t*>(buf + 12) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf + 3504));
    *reinterpret_cast<uint32_t*>(buf + 4) = 0;

    uint32_t* const subpktPtrs = reinterpret_cast<uint32_t*>(buf + 8);

    // GIF tag constants
    const uint64_t kGifTagBase1 = 0x1000400000008002ull;
    const uint64_t kGifTagBase2 = 0x100040000000800dull;
    const uint64_t kGifTagBase3 = 0x000000DF00000004ull;
    const uint64_t kGifHeader = 0x00000000600000d8ull;

    const uint32_t kConst0101 = 0x01000101u;
    const uint32_t kConst03a0 = 0x6c0103a0u;
    const uint32_t kConst8000_e = 0x6c0e8000u;  // s5
    const uint32_t kConst8000_3 = 0x6c038000u;  // s3
    const uint32_t kTerminator = 0x14000012u;   // s4

    // Process 2 subpackets (0x400687d8..0x40068b1c)
    for (int32_t pktIdx = 0; pktIdx < 2; ++pktIdx) {
        const uint32_t t0_base = static_cast<uint32_t>(typeIndex) << 7;

        // Compute GIF tag PRIM field based on typeIndex
        uint32_t primVal0 = t0_base | 66u;
        uint32_t primVal1 = t0_base | 2u;
        if (typeIndex != 0) {
            primVal0 = primVal1;
        }
        uint32_t primVal2 = t0_base | 66u;
        if (typeIndex != 0) {
            primVal2 = primVal1;
        }

        const uint64_t gifTag0 = (static_cast<uint64_t>(primVal0) << 47) | kGifTagBase1;
        const uint64_t gifTag1 = (static_cast<uint64_t>(primVal2) << 47) | kGifTagBase2;

        uint8_t* pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(subpktPtrs[pktIdx]));

        // Write initial GIF packet header (0x40068858..0x400688dc)
        *reinterpret_cast<uint32_t*>(pkt + 24) = kConst0101;
        *reinterpret_cast<uint64_t*>(pkt + 32) = gifTag0;
        *reinterpret_cast<uint32_t*>(pkt + 28) = kConst03a0;
        *reinterpret_cast<uint32_t*>(pkt + 60) = kConst8000_e;
        *reinterpret_cast<uint64_t*>(pkt + 0) = kGifHeader;
        *reinterpret_cast<uint32_t*>(pkt + 8) = 0x10000000u;
        *reinterpret_cast<uint32_t*>(pkt + 12) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 16) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 20) = 0;
        *reinterpret_cast<uint64_t*>(pkt + 40) = 4ull;
        *reinterpret_cast<uint32_t*>(pkt + 48) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 52) = 0;
        *reinterpret_cast<uint32_t*>(pkt + 56) = 0;

        uint8_t* cursor = pkt + 64;

        const uint64_t tagLo = gifTag1;
        const uint64_t tagHi = kGifTagBase3 | 4ull;

        // Phase 1: 11 rings × 13 vertices (0x40068910..0x400689dc)
        for (int32_t ring = 0; ring < 11; ++ring) {
            // Height ratio = ring / 10.0; radius = ratio * 0.5 (0x40068910..0x40068944)
            float heightRatio = ::vu0::ps2_div(static_cast<float>(ring), kTen);
            float radius = heightRatio * kHalf;

            // Write GIF tags
            *reinterpret_cast<uint64_t*>(cursor) = tagLo;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = tagHi;
            cursor += 8;

            // Inner loop: 13 vertices (0x40068938..0x400689a0)
            for (int32_t vtx = 0; vtx < 13; ++vtx) {
                // Angle = vtx * 2π / 12.0 (0x40068938..0x40068954)
                float angle = ::vu0::ps2_div(static_cast<float>(vtx) * kTwoPi, kTwelve);
                float cosVal = ::kernel::iosGetCosf(angle);  // 0x40218958
                float sinVal = ::kernel::iosGetSinf(angle);  // 0x40218968

                // Compute vertex: [radius * cosVal, radius * sinVal, heightRatio, 1.0]
                float x = radius * cosVal;  // 0x40068964
                float y = radius * sinVal;  // 0x40068970

                float qw[4];
                qw[0] = x;
                qw[1] = y;
                qw[2] = heightRatio;
                qw[3] = kOne;
                std::memcpy(cursor, qw, 16);
                cursor += 16;
            }

            // Write terminator (0x400689a4..0x400689d8)
            *reinterpret_cast<uint32_t*>(cursor) = kTerminator;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            // xori a1,s2,0x000a: if ring != 10, use s5, else use s3
            uint32_t termVal = (ring == 10) ? kConst8000_3 : kConst8000_e;
            *reinterpret_cast<uint32_t*>(cursor) = termVal;
            cursor += 4;
        }

        // Reset for phase 2 (0x400689e0..0x40068a3c)
        const uint64_t s4_phase2 = (static_cast<uint64_t>(primVal2) << 47) | kGifTagBase1;
        const uint64_t s3_phase2 = kGifTagBase3 | 4ull;

        // Phase 2: 12 rings with 2 vertices each (0x40068a40..0x40068b08)
        for (int32_t ring = 0; ring < 12; ++ring) {
            // Clear 16 bytes temp buffer (0x40068a48..0x40068a58)
            // jal memset at 0x40068a54 with a0=sp+16, a1=0, a2=16
            alignas(16) float tempQw[4] = {0.0f, 0.0f, 0.0f, 0.0f};

            // Angle = ring * 2π / 12.0 (0x40068a5c..0x40068a6c)
            float angle = ::vu0::ps2_div(static_cast<float>(ring) * kTwoPi, kTwelve);
            float cosVal = ::kernel::iosGetCosf(angle) * kHalf;  // 0x40218a70
            float sinVal = ::kernel::iosGetSinf(angle) * kHalf;  // 0x40218a80

            // Build first quadword (from memset + stores at 0x40068a60..0x40068a90)
            // The memset zeros it, then specific values are stored
            tempQw[2] = kOne;  // swc1 f21,28(sp) at 0x40068a60
            tempQw[3] = kOne;  // swc1 f21,28(sp) position

            // Build and write quadwords
            float qw1[4];
            qw1[0] = cosVal;
            qw1[1] = sinVal;
            qw1[2] = kOne;
            qw1[3] = kOne;

            float qw2[4];
            qw2[0] = cosVal;
            qw2[1] = sinVal;
            qw2[2] = kOne;
            qw2[3] = kOne;

            // Write GIF tags and quadwords (0x40068abc..0x40068ae0)
            *reinterpret_cast<uint64_t*>(cursor) = s4_phase2;
            cursor += 8;
            *reinterpret_cast<uint64_t*>(cursor) = s3_phase2;
            cursor += 8;
            std::memcpy(cursor, qw1, 16);  // lq/sq at 0x40068acc..0x40068ad0
            cursor += 16;
            std::memcpy(cursor, qw2, 16);  // lq/sq at 0x40068ad8..0x40068adc
            cursor += 16;

            // Write terminator (0x40068ae4..0x40068b04)
            *reinterpret_cast<uint32_t*>(cursor) = 0x17000000u;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            *reinterpret_cast<uint32_t*>(cursor) = 0;
            cursor += 4;
            // xori v0,s2,0x000b: if ring != 11, use s1, else use s6 (0x10000000)
            uint32_t termVal = (ring == 11) ? 0x10000000u : kConst8000_3;
            *reinterpret_cast<uint32_t*>(cursor) = termVal;
            cursor += 4;
        }
    }

    return buf;
}

}  // namespace manager
