#pragma once
// CheckUnderVariableXZSurface at FILE scope: an `extern "C"` linkage specification is illegal
// inside a function body (C2598), which is where the import-offset resolution first put it.
extern "C" int64_t CheckUnderVariableXZSurface(uint8_t* out, const uint8_t* p1, const uint8_t* p2,
                                               const uint8_t* worldP);
// Cloth Simulation — GAMECORE **preview** (phase 1).
// The per-frame NICO thread that drives the layout-class cloth/wind simulation.

#include <cstdint>
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"

namespace gamecore {

// Exact port of nico_clothdrive (PREVIEW GAMECORE 0x4010A708)
// UPGRADED: mods -- nico_clothdrive is hookable
//   UNRECOVERABLE: the PS2 EABI draws GPR (a0/a1/a2) and FPR (f12/f13) argument registers from
//   INDEPENDENT pools, so the binary cannot say where the floats sit in the C parameter list for
//   UpdateLayoutClassSimpleGeometry (a0 + f12) or GetClothDynamics (a0/a1/a2 + f12/f13).  The
//   CHOICE made here is the tree's existing one — `(int32_t lc, float timeScale)` and
//   `(int32_t obj, float dt, float p2, int32_t, int32_t)` — because those are the canonical
//   in-TU definitions that every other
//   call site already agrees with.  Tie-breaker: call-site consistency, not new evidence.
[[noreturn]] inline void nico_clothdrive() {
    AOM_MOD_HOOK(nico_clothdrive);
    const std::int32_t subThread = ::kernel::isysGetThisSubThread();  // s2

    ::manager::LayoutClass* const layoutClassObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread)));  // s0
    uint8_t* const layoutClass = reinterpret_cast<uint8_t*>(layoutClassObj);

    const float* const windVector = &layoutClassObj->velocity[0];  // s3

    for (;;) {
        const std::int32_t active = layoutClassObj->hasGeometryPointer;

        if (active != 0) {
            ::manager::UpdateLayoutClassPastSimpleGeometry(layoutClassObj);

            ::manager::UpdateLayoutClassParentGeometry(layoutClassObj, 0, 0);

            ::manager::UpdateLayoutClassSimpleGeometry(layoutClass,
                                                       gcGlobal()->gameDeltaInv);  // +388
        }

        ::manager::GetLayoutClassWindGeometry(layoutClassObj, windVector);

        ::manager::GetClothDynamics(subThread,
                                    gcGlobal()->gameDelta,     // +384
                                    gcGlobal()->gameDeltaInv,  // +388
                                    1, 0);

        ::gamecore::scrRun();

        // 4010a7a0 beq zero,zero,0x4010a748 (unconditional back-branch to the beq, not to the
        // lw) with 4010a7a4 lw v0,292(s0) in its delay slot — a rotated loop whose head is the
        // re-load above.  No `jr ra` anywhere in the function.
    }
}

// Exact port of nico_individualClothOverSurfDetectFunc (RETAIL GAMECORE 0x4010B1D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010A7A8 -- the same 12 instructions at the retail address
// UPGRADED: mods -- nico_individualClothOverSurfDetectFunc is hookable
inline int nico_individualClothOverSurfDetectFunc(void* p_a, void* p_b) {
    AOM_MOD_HOOK(nico_individualClothOverSurfDetectFunc, p_a, p_b);
    uint32_t strandAddr = static_cast<uint32_t>(static_cast<const ::manager::ClothChain*>(p_a)->strands);
    void* pos = reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(strandAddr)->curPositions)));

    alignas(16) uint8_t outBuf[80];  // sp local scratch; discarded, never read back
    int64_t result =
        ::CheckUnderVariableXZSurface(outBuf, reinterpret_cast<const uint8_t*>(pos),
                                      reinterpret_cast<const uint8_t*>(pos), reinterpret_cast<const uint8_t*>(p_b));

    // Return inverted result (sltiu v0,v0,1 inverts the comparison)
    return (result == 0) ? 1 : 0;
}

}  // namespace gamecore
