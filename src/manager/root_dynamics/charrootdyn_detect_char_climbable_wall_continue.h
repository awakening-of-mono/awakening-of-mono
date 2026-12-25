#pragma once
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// ---- forward-decls of the (already-ported) callees by their EXACT in-TU sig ----

int32_t testCollisionIntersection(uint32_t param1, uint32_t param2, uint8_t* param3, uint8_t* param4, int32_t param5,
                                  float* posStart, float* posEnd, int32_t* collDB);

// findNearbyCollisionSurface (0x40255810)
int32_t* findNearbyCollisionSurface(const int32_t* surface, int32_t* finder);

// Exact port of charrootdyn_detectCharClimbableWallContinue (PREVIEW MANAGER 0x4025C300)
// UPGRADED: mods -- charrootdyn_detectCharClimbableWallContinue is hookable
inline int32_t charrootdyn_detectCharClimbableWallContinue(int32_t wallWork, int32_t edgeRecord, int32_t a2,
                                                           int32_t posStart, int32_t posEnd, int32_t collFinder,
                                                           float f12, float f13) {
    AOM_MOD_HOOK(charrootdyn_detectCharClimbableWallContinue, wallWork, edgeRecord, a2, posStart, posEnd, collFinder,
                 f12, f13);
    const float f20 = f12;
    const float f21 = f13;

    // Re-express f12/f13 as the IEEE bit-patterns the repro form expects.
    uint32_t f12bits;
    std::memcpy(&f12bits, &f12, sizeof(uint32_t));
    uint32_t f13bits;
    std::memcpy(&f13bits, &f13, sizeof(uint32_t));

    // 0x400ac348: first testCollisionIntersection — incoming regs passed through.
    int32_t hit = testCollisionIntersection(
        f12bits, f13bits,
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(wallWork)),                 // a0  (search-context base)
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeRecord)),               // a1  (surface ptr)
        a2,                                                                                 // a2  (edge count source)
        reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(posStart))),  // a3 (posStart)
        reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(posEnd))),    // t0 (posEnd)
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collFinder)));              // t1  (collDB)

    if (hit != 0) {
        return hit;
    }

    int32_t* alt =
        findNearbyCollisionSurface(::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(edgeRecord)),
                                   ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collFinder)));

    if (alt == nullptr) {
        return hit;
    }

    // 0x400ac38c: second testCollisionIntersection with the alternative surface.
    uint32_t f20bits;
    std::memcpy(&f20bits, &f20, sizeof(uint32_t));
    uint32_t f21bits;
    std::memcpy(&f21bits, &f21, sizeof(uint32_t));
    hit = testCollisionIntersection(
        f20bits, f21bits,
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(wallWork)),  // a0 = s6 (original a0)
        reinterpret_cast<uint8_t*>(alt),                                     // a1 = v0 (alternative surface)
        a2,                                                                  // a2 = s2
        reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(posStart))),  // a3 = s4
        reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(posEnd))),    // t0 = s5
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collFinder)));              // t1 = s3

    // 0x400ac398: return s1
    return hit;
}

}  // namespace manager
