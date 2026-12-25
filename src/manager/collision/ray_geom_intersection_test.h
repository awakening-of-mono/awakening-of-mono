#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../motion/motion_resource_time.h"

namespace manager {

// Canonical, and spelled at NAMESPACE scope on purpose: as a block-scope `extern` inside
// rayGeomIntersectionTest this named ::transformCollisionPoint, a phantom, because the
// signature it carried matched no visible manager declaration.
int32_t transformCollisionPoint(float* outPoint, const int32_t* entry, const float* refParam, int32_t useCurrent);

inline uint64_t testSegmentGeometryIntersection(float, int32_t*, int32_t*, const float*, const float*, uint64_t);
inline std::uint32_t collConstraintSolver4D(float scale, std::uint32_t* out, std::uint32_t* outPlane,
                                            const float* point, const float* startPos, const std::uint32_t* state,
                                            const std::int32_t* entry);  // coll_constraint_solver.h
// Exact port of rayGeomIntersectionTest (RETAIL MANAGER 0x402B0A40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A41B0 -- the miss path runs collConstraintSolver4D with the caller's a2 as its start
// UPGRADED: mods -- rayGeomIntersectionTest is hookable
//   UNRECOVERABLE: the C position of the f12 argument.  The PS2 EABI draws GPR and FP argument
//   registers from independent pools, and BOTH pools are non-empty here (a0,a1,a2,a3,t0 and
//   f12), so `f(float,ptr,...)` and `f(ptr,...,float,...)` compile to byte-identical PS2 code.
//   CHOICE: leading slot.  Tie-breaker: two of the three host declarations and both of the
//   call sites that already agree with the binary spell it float-first
//   (clip_collision_finder_far_plane_4d.h), as do the two sibling workers this body
//   calls.
//   ⚠ segStart is a FORWARDED register, not a dead argument: nothing between 0x400F41B0 and the
//   jal at 0x400F41EC writes a2, so the caller's a2 reaches transformCollisionPoint unchanged.
//   Substituting nullptr here would be wrong.
//   The name is host-assigned: 0x402A41B0 is a real entry (`addiu sp,sp,-96`, the preceding
//   function returns at 0x400F41A8) but appears in none of the six XFF symbol tables.
inline int32_t rayGeomIntersectionTest(float margin, uint8_t* outHit, uint8_t* outPlane, uint8_t* segStart,
                                       uint8_t* segEnd, const int32_t* entry) {
    AOM_MOD_HOOK(rayGeomIntersectionTest, margin, outHit, outPlane, segStart, segEnd, entry);
    // Low-4GB arena: stackBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 16, 0x10);
    uint8_t* const stackBuf = reinterpret_cast<uint8_t*>(s_stackBuf);
    alignas(16) uint8_t stackOut[16];  // sp+0x10

    // 400f41dc a0=sp ; 400f41d4 a1=s1(=t0) ; a2 unwritten, forwarded ; 400f41d8 a3=1
    transformCollisionPoint(reinterpret_cast<float*>(stackBuf), entry, reinterpret_cast<const float*>(segStart), 1);

    std::memcpy(stackOut, segEnd, 16);

    // t0 is the entry POINTER (0x400E7330 lw v1,4(t0) / lw a0,0(t0)); the float-first body
    // takes those two words by value.
    uint64_t entryVal;
    std::memcpy(&entryVal, entry, sizeof(entryVal));

    int32_t result = static_cast<int32_t>(testSegmentGeometryIntersection(
        margin, reinterpret_cast<int32_t*>(outHit), reinterpret_cast<int32_t*>(outPlane),
        reinterpret_cast<const float*>(stackBuf), reinterpret_cast<const float*>(stackOut), entryVal));

    bool hit = false;                              // 400f4240, the always-run delay slot
    if (result == 1) {                             // 400f423c bne v1,s1 (s1 = 1)
        std::memcpy(stackOut, outHit + 0x40, 16);  // 400f4244 lq v0,64(s4) / 400f424c sq
        hit = true;                                // 400f4248
    }

    if (result == 0) {
        // a0/a1 as above, a2 = sp, a3 = the caller's a2, t0 = sp+0x10, t1 = the entry pointer.
        if (collConstraintSolver4D(margin, reinterpret_cast<std::uint32_t*>(outHit),
                                   reinterpret_cast<std::uint32_t*>(outPlane), reinterpret_cast<const float*>(stackBuf),
                                   reinterpret_cast<const float*>(segStart),
                                   reinterpret_cast<const std::uint32_t*>(stackOut), entry) != 0) {
            hit = true;  // movn s0,s1,v0
        }
    }

    return hit;  // 400f4264 daddu v0,s0,zero
}

}  // namespace manager

#include "collision_db.h"
// === end transitional wrapper ===
