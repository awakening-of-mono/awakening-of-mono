#pragma once
#include "ik_work_decls.h"
#include "../boss/worm/worm_ik_work_struct.h"

namespace gamecore {

// Exact port of normalizeRingBufferTailTangents (RETAIL GAMECORE 0x40229490)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402064E8 -- 48-byte ring entries; the tangent is the entry's +32 vector
// UPGRADED: mods -- normalizeRingBufferTailTangents is hookable
// ring: 32 entries of {pos, axis, tangent}, +0x604 head.  Each entry's tangent is the normalised sum of the chords to
// its neighbours, divided by its dot with the forward chord.
inline void normalizeRingBufferTailTangents(WormIKRing* ring) {
    AOM_MOD_HOOK(normalizeRingBufferTailTangents, ring);
    using namespace vu0;
    auto mod32 = [](int32_t v) {
        const int32_t w = v < 0 ? v + 31 : v;
        return v - ((w >> 5) << 5);
    };
    alignas(16) uint8_t back[16];       // sp+0
    alignas(16) uint8_t fwd[16];        // sp+16
    for (int32_t i = 0; i < 32; ++i) {  // 402294b8 .. 40229640 bnel
        const int32_t base = ring->head - i;
        WormIKRingEntry* const a = &ring->entry[mod32(base + 32)];
        const WormIKRingEntry* const b = &ring->entry[mod32(base + 33)];
        const WormIKRingEntry* const c = &ring->entry[mod32(base + 63)];
        store(back, vsub(load(a->pos), load(b->pos)));  // 40229544
        store(fwd, vsub(load(c->pos), load(a->pos)));   // 40229564
        if (i == 0) {
            store(back, load(fwd));  // 40229570/78
        } else if (i == 31) {
            store(fwd, load(back));  // 40229588/8c
        }
        float* const tan = a->tangent;  // 40229598
        store(tan, vmove_xyz(load(back), vadd(load(back), load(fwd))));
        vec4f t = load(tan);
        store(tan, vmove_xyz(t, vmulq(t, vrsqrt(VF00.w, dot3(t, t)))));
        const vec4f f = load(fwd);
        store(fwd, vmove_xyz(f, vmulq(f, vrsqrt(VF00.w, dot3(f, f)))));
        const float inv = ps2_div(1.0f, dot3(load(fwd), load(tan)));  // 40229620
        t = load(tan);
        store(tan, vmove_xyz(t, vmulbc_x(t, qmtc2(inv))));
    }
}

// Exact port of pushSplineRingEntry (RETAIL GAMECORE 0x40229650)
// Name invented: not in the binary
// Appends {pos, axis} to the ring once pos has moved a segment length from the head entry, then refreshes the tangents.
inline void pushSplineRingEntry(WormIKRing* ring, const uint8_t* pos, const uint8_t* axis) {
    using namespace vu0;
    int32_t* const head = &ring->head;
    int8_t* const fill = &ring->refill;
    int8_t* const valid = ring->valid;
    if (*fill != 0) {  // 40229664
        WormIKRingEntry* e = ring->entry;
        for (int i = 0; i < 32; ++i) {  // 40229680-4022969c
            store(e->pos, load(pos));
            store(e->axis, load(axis));
            e += 1;
            valid[i] = 1;
        }
        *fill = 0;
    }
    const int32_t h = *head;
    const int32_t w = (h + 31) < 0 ? h + 62 : h + 31;
    const int32_t prev = (h + 31) - ((w >> 5) << 5);
    const vec4f d = vsub(load(ring->entry[prev].pos), load(ring->entry[h].pos));
    const float dist2 = dot3(d, d);  // 402296f8 vmul.xyz / vaddbc.x.y / .x.z
    const float seg = ring->segLength;
    if (seg * seg < dist2) {  // 40229714
        int32_t next = h + 1;
        *head = next;
        if (next == 32) {
            *head = 0;
        }
        valid[*head] = 0;  // 4022973c
    }
    store(ring->entry[*head].pos, load(pos));    // 4022975c
    store(ring->entry[*head].axis, load(axis));  // 4022977c (delay slot)
    normalizeRingBufferTailTangents(ring);       // 40229778
    ring->tail = 1;                              // 40229784
}

}  // namespace gamecore
