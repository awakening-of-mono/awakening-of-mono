#pragma once
#include <cstdint>
#include <cstring>
#include "gl_state_struct.h"

namespace manager {

inline void glTransformClipVertices(uint8_t* in, uint8_t* out);  // 0x40210A18
inline void transformVertexPipeline(uint8_t* in, uint8_t* out);  // 0x402101E0

// Exact port of glFlushPrimitive (PREVIEW MANAGER 0x40210DD8), unnamed FUN_40210dd8
// Name invented: not in the binary
// UPGRADED: mods -- glFlushPrimitive is hookable
// glEnd's second half: every primitive whose last vertex was flagged by glEmitVertex is copied
// into the clip buffer at +0x4300 (rows: clip +0, position +0x180, st +0x480, colour +0x600, count
// +0x780) and clipped against the six planes into +0x4A90.
inline void glFlushPrimitive() {
    AOM_MOD_HOOK(glFlushPrimitive);
    ::manager::GlState* const s = glState();
    ::manager::GlClipBuffer* const in = &s->clipIn;
    ::manager::GlClipBuffer* const out = &s->clipOut;
    const uint32_t sel = reinterpret_cast<uint32_t&>(s->gsPrim) - 1u;
    const int32_t n = s->vertexCount;
    // Folds the four identical lq/sq quartets at 40060e98, 40060f58, 40060ffc and 40061038.
    auto row = [s, in](int32_t src, int32_t dst) {
        const ::manager::GlVertex* const v = &s->vertices[static_cast<uint32_t>(src)];
        std::memcpy(in->clipPos[dst], v->clipPos, 16);
        std::memcpy(in->pos[dst], v->pos, 16);
        std::memcpy(in->texCoord[dst], v->texCoord, 16);
        std::memcpy(in->color[dst], v->color, 16);
    };
    if (sel >= 5)
        return;
    switch (sel) {  // jump table 0x403157C0
    case ::manager::kGsPrimLine - 1:
    case ::manager::kGsPrimLineStrip - 1:
        if (n < 2)
            return;
        for (int32_t i = 1; i < n; ++i) {
            if (s->vertexClip[i] == 0)
                continue;
            for (int32_t k = i - 1, r = 0; k <= i; ++k, ++r)
                row(k, r);
            in->count = 2;
            out->count = 0;
            glTransformClipVertices(reinterpret_cast<uint8_t*>(in), reinterpret_cast<uint8_t*>(out));
        }
        return;
    case ::manager::kGsPrimTriangle - 1:
    case ::manager::kGsPrimTriangleStrip - 1:
        if (n < 3)
            return;
        for (int32_t i = 2; i < n; ++i) {
            if (s->vertexClip[i] == 0)
                continue;
            for (int32_t k = i - 2, r = 0; k <= i; ++k, ++r)
                row(k, r);
            in->count = 3;
            out->count = 0;
            transformVertexPipeline(reinterpret_cast<uint8_t*>(in), reinterpret_cast<uint8_t*>(out));
        }
        return;
    default:  // TRIANGLE_FAN: the centre, then the edge ending at i
        if (n < 3)
            return;
        for (int32_t i = 2; i < n; ++i) {
            if (s->vertexClip[i] == 0)
                continue;
            row(0, 0);
            for (int32_t k = i - 1, r = 1; k <= i; ++k, ++r)
                row(k, r);
            in->count = 3;
            out->count = 0;
            transformVertexPipeline(reinterpret_cast<uint8_t*>(in), reinterpret_cast<uint8_t*>(out));
        }
        return;
    }
}

}  // namespace manager
