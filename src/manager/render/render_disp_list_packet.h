#pragma once
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "gl_state_struct.h"

namespace manager {

// Exact port of renderDispListPacket (RETAIL MANAGER 0x402122C0), unnamed FUN_402114d0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402114D0 -- the vertices-per-primitive table is retail .rodata 0x40324FD0; the clip window comes from getDrawScreenWidth/Height
// UPGRADED: mods -- renderDispListPacket is hookable
// The screen-space vertex of glVertex2f/glVertex2fv: a0 = the vertex's clip slot (+0x1F0 + i*64),
// a1 = position, a2 = st, a3 = colour. Writes RGBAQ, ST or UV, and XYZF2/XYZF3 into the open packet.
inline int32_t renderDispListPacket(uint8_t* clipPos, uint8_t* pos, uint8_t* texCoord, uint8_t* color) {
    AOM_MOD_HOOK(renderDispListPacket, clipPos, pos, texCoord, color);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    ::manager::GlState* const s = glState();
    uint32_t* const cursor = reinterpret_cast<uint32_t*>(&s->packetCursor);
    alignas(16) std::int32_t sp10[4];
    alignas(16) std::int32_t sp20[4];
    alignas(16) std::uint32_t sp30[4];

    const vec4f vf24 = load(texCoord);
    const vec4i vf23 = vftoi4(load(pos));
    const vec4i vf25 = vftoi0(load(color));
    store(sp30, vf24);
    store_i(clipPos, vf23);
    store_i(sp10, vf23);
    store_i(sp20, vf25);

    const uint64_t rgbaq = static_cast<uint64_t>(static_cast<int64_t>(vf25.x)) |
                           (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT) |
                           static_cast<uint64_t>(static_cast<int64_t>(vf25.z) * 65536) |
                           static_cast<uint64_t>(static_cast<int64_t>(vf25.y) * 256) |
                           static_cast<uint64_t>(static_cast<int64_t>(vf25.w) * 16777216);
    const int32_t x = static_cast<int32_t>(static_cast<uint32_t>(vf23.x) + 0x8000u);  // 4021157c
    const int32_t y = static_cast<int32_t>(static_cast<uint32_t>(vf23.y) + 0x8000u);  // 40211578

    uint32_t p = *cursor;
    *ps2ptr<uint64_t>(p) = rgbaq;
    *cursor = p + 8;
    *ps2ptr<uint64_t>(p + 8) = 1;  // RGBAQ
    *cursor = p + 16;

    if (s->texture != 0) {
        const int32_t fst = s->fixedTexCoord;
        if (fst == 0) {
            const uint64_t st = static_cast<uint64_t>(sp30[0]) | (static_cast<uint64_t>(sp30[1]) << 32);
            p = *cursor;
            *ps2ptr<uint64_t>(p) = st;
            *cursor = p + 8;
            *ps2ptr<uint64_t>(p + 8) = 2;  // ST
            *cursor = p + 16;
        } else if (fst == 1) {
            ::kernel::iosFTOI4Vector(reinterpret_cast<int32_t*>(sp30), reinterpret_cast<const float*>(texCoord));
            const uint64_t uv = static_cast<uint64_t>(sp30[0]) | (static_cast<uint64_t>(sp30[1]) << 16);
            p = *cursor;
            *ps2ptr<uint64_t>(p) = uv;
            *cursor = p + 8;
            *ps2ptr<uint64_t>(p + 8) = 3;  // UV
            *cursor = p + 16;
        }
    }

    const int32_t w = ::kernel::getDrawScreenWidth();   // 40212430
    const int32_t h = ::kernel::getDrawScreenHeight();  // 40212438
    bool outside;
    if (x < ((2016 - w) << 4))
        outside = true;
    else if (y < ((2016 - h) << 4))
        outside = true;
    else if (!(x < ((w + 2080) << 4)))
        outside = true;
    else
        outside = !(y < ((h + 2080) << 4));
    if (outside) {
        // 402116b0..c4: an off-screen vertex restarts the no-kick run of the GS primitive.
        const uint32_t prim = reinterpret_cast<uint32_t&>(s->gsPrim);
        s->noKickCount = glPrimVertexCount()[prim];
    }
    uint64_t reg = 4;  // XYZF2
    const int32_t noKick = s->noKickCount;
    if (noKick > 0) {
        s->noKickCount = noKick - 1;
        reg = 12;  // XYZF3
    }
    // 402116f4..748: Z is forced to 0xFFFFFF; F is the fog byte at +0x60.
    const uint64_t xyzf = static_cast<uint64_t>(static_cast<int64_t>(x)) | (static_cast<uint64_t>(s->fogFactor) << 56) |
                          static_cast<uint64_t>(static_cast<int64_t>(y) * 65536) | 0x00FFFFFF00000000ull;
    p = *cursor;
    *ps2ptr<uint64_t>(p) = xyzf;
    *cursor = p + 8;
    *ps2ptr<uint64_t>(p + 8) = reg;
    *cursor = p + 16;
    return 0;
}

}  // namespace manager
