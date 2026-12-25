#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/ios_matrix.h"  // kernel::Mat4 + iosCopyMatrix (0x4000C918),
                                           // called directly by ptclmanBuildEnvPacket

namespace manager {
struct CameraContext;
}
namespace manager {
CameraContext* iosgluGetCameraContext();
}

namespace manager {

float getFogFactor0();
float getFogFactor1();

// Particle frame double buffer: toggle cell 0x4030FBC0, pointer cell 0x4030FBC4, and the two
// 0x120-byte halves at sect-13 + 0xE80 = 0x4031C080.  0x4030FBC4 holds an ADDRESS: its image
// word 0xE80 carries an R_MIPS_32 against sect 13, so it loads as 0x4031C080.
constexpr uintptr_t kPtclmanFrameToggleCell = cell::manager::ptclmanFrameToggleCell;
constexpr uintptr_t kPtclmanFrameBufferCell = cell::manager::ptclmanFrameBufferCell;
constexpr uint32_t kPtclmanFrameBuffer = cell::manager::ptclmanFrameBuffer;

#ifndef PARTICLE_MANAGER_STATE_DEFINED
#define PARTICLE_MANAGER_STATE_DEFINED
struct ParticleManagerState {
    int32_t packetPtr;   // +0x00  path-1 DMA packet base (iosGetPacketPtrPath1's result)
    int32_t entryIndex;  // +0x04  entry index; ptclmanGet returns packetPtr + entryIndex*0x10
    // +0x08  the microcode-7 mode ptclmanBuildEnvPacket stores; ptclmanBuildVtxPacket reads it.
    // MUST stay identical to the copy in particle/particle.h: both sit behind the same
    // PARTICLE_MANAGER_STATE_DEFINED guard.
    int32_t primMode;
};
#endif  // PARTICLE_MANAGER_STATE_DEFINED
extern ParticleManagerState g_ptclmanState;

// Exact port of ptclmanBuildEnvPacket (RETAIL MANAGER 0x4021F1F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021DC10 -- the second fog word is getFogFactor1() alone; $f12 is never read
// UPGRADED: mods -- ptclmanBuildEnvPacket is hookable
inline void ptclmanBuildEnvPacket(float fogScale /*fogScale: unread by the retail body*/, const void* lightColor,
                                  int texState, const void* matrixPtr, const void* lightPtr, const void* extraPtr) {
    AOM_MOD_HOOK(ptclmanBuildEnvPacket, fogScale, lightColor, texState, matrixPtr, lightPtr, extraPtr);
    int32_t* pkt = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(g_ptclmanState.packetPtr)) +
                                   static_cast<uintptr_t>(g_ptclmanState.entryIndex) * 0x10));
    g_ptclmanState.primMode = texState;  // ptclmanBuildVtxPacket's selector
    pkt[0x18] = texState;
    pkt[0] = 0x30000012;
    pkt[2] = 0x13000000;
    pkt[3] = 0x6c120000;
    pkt[4] = 0x1000000b;
    pkt[7] = 0x6c0a0012;
    // The frame-buffer pointer cell, masked 0x0FFFFFFF (DMAtag ADDR).
    pkt[1] = static_cast<int32_t>(*reinterpret_cast<uint32_t*>(kPtclmanFrameBufferCell) & 0x0FFFFFFFu);
    pkt[5] = 0;
    pkt[6] = 0;
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(pkt + 8),
                            *reinterpret_cast<const ::kernel::Mat4*>(matrixPtr));
    static const float kOneOneOneOne[4] = {1.0f, 1.0f, 1.0f, 1.0f};  // 0x4031F580
    std::memcpy(&pkt[0x1c], kOneOneOneOne, 16);
    std::memcpy(&pkt[0x20], lightColor, 16);
    float fogF0 = getFogFactor0();
    std::memcpy(&pkt[0x24], &fogF0, 4);
    float fogF1 = getFogFactor1();
    std::memcpy(&pkt[0x27], &fogF1, 4);
    if (lightPtr != nullptr)
        std::memcpy(&pkt[0x28], lightPtr, 16);
    if (extraPtr != nullptr)
        std::memcpy(&pkt[0x2c], extraPtr, 16);
    pkt[0x33] = 0x1000101;
    pkt[0x30] = 0x15000000;
    pkt[0x31] = 0x3000028;
    pkt[0x32] = 0x200018c;
    g_ptclmanState.entryIndex += 0xd;
}

// Exact port of ptclCounterInit (PREVIEW MANAGER 0x4021DE68)
// UPGRADED: mods -- ptclCounterInit is hookable
inline void ptclCounterInit() {
    AOM_MOD_HOOK(ptclCounterInit);
}

// Exact port of ptclmanPut (PREVIEW MANAGER 0x4021DD98)
// UPGRADED: mods -- ptclmanPut is hookable
inline void ptclmanPut(int32_t delta) {
    AOM_MOD_HOOK(ptclmanPut, delta);
    int32_t* cell = reinterpret_cast<int32_t*>(&g_ptclmanState);
    cell[1] += delta;  // lw v0,4(v1) / addu / sw v0,4(v1)
}

// Exact port of ptclmanFrameInit (RETAIL MANAGER 0x4021F380)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021DDB0 -- camera context matrices at +0x4A0, +0x660, +0x5A0
// UPGRADED: mods -- ptclmanFrameInit is hookable
inline void ptclmanFrameInit() {
    AOM_MOD_HOOK(ptclmanFrameInit);
    CameraContext* ctx = iosgluGetCameraContext();

    uint32_t* toggle = reinterpret_cast<uint32_t*>(kPtclmanFrameToggleCell);
    uint32_t* bufCell = reinterpret_cast<uint32_t*>(kPtclmanFrameBufferCell);
    *toggle ^= 1u;
    *bufCell = kPtclmanFrameBuffer + *toggle * 0x120u;
    ::kernel::Mat4* const frameMats = ::kernel::ps2mem::ps2ptr<::kernel::Mat4>(*bufCell);
    ::kernel::iosCopyMatrix(frameMats[0], *reinterpret_cast<const ::kernel::Mat4*>(ctx->viewMatrix));
    ::kernel::iosCopyMatrix(frameMats[1], *reinterpret_cast<const ::kernel::Mat4*>(ctx->matrix4A0));
    ::kernel::iosCopyMatrix(frameMats[2], *reinterpret_cast<const ::kernel::Mat4*>(ctx->matrix660));
    ::kernel::iosCopyMatrix(frameMats[3], *reinterpret_cast<const ::kernel::Mat4*>(ctx->matrix5A0));
    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(*bufCell) + 0x100, ctx->position, 16);  // lq/sq
    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(*bufCell) + 0x110, ctx->direction, 16);
}

// Exact port of ptclCounterGet (PREVIEW MANAGER 0x4021DE70):
int32_t ptclCounterGet();  // canonical inline def in particle.h (3-way dup removed)

// Exact port of ptclmanGet (PREVIEW MANAGER 0x4021DD78)
// UPGRADED: mods -- ptclmanGet is hookable
inline uint8_t* ptclmanGet() {
    AOM_MOD_HOOK(ptclmanGet);
    const int32_t* cell = reinterpret_cast<const int32_t*>(&g_ptclmanState);
    const int32_t index = cell[1];  // 4006dd80 lw v0,4(v1)
    const int32_t base = cell[0];   // 4006dd84 lw a0,0(v1)
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(base)) +
                                      (static_cast<uint32_t>(index) << 4));  // sll v0,v0,4 / addu v0,a0,v0
}

}  // namespace manager
