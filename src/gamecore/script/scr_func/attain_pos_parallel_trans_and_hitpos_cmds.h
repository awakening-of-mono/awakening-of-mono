#pragma once
#include "scr_func_decls.h"
#include <cstdint>
#include "../../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr
#include "../scr_data_ctrl_work_struct.h"

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
}

namespace gamecore {

void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);

int GetDebugDispType();

inline int GetDebugDispType();
inline void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
// Exact port of SCRFuncSetAttainForParallelTrans (RETAIL GAMECORE 0x40218D10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7390 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainForParallelTrans is hookable
inline void SCRFuncSetAttainForParallelTrans(uint32_t obj, float scale1, float scale2) {
    AOM_MOD_HOOK(SCRFuncSetAttainForParallelTrans, obj, scale1, scale2);
#include "../../../kernel/math/vu0_intrinsics.h"
    using namespace vu0;

    // getSCRDataCtrlWork declared at namespace scope (int return); cast to uint8_t* here
    // GetGeometryPointerSurfacePlane declared at namespace scope above (void* return)
    // setAttainmentPosAndDir declared at namespace scope above

    // Stack frame (192 bytes)
    // In the low-4GB arena: 0x402AC758 takes sp as a word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(192, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_sp);
    uint8_t* s0_dirNorm = sp + 80;         // Normalized direction vector
    uint8_t* s1_scaledDir = sp + 96;       // Scaled direction (scale2)
    uint8_t* a5_scaledDir1 = sp + 112;     // Scaled direction (scale1)
    uint8_t* a6_scaledDir_neg = sp + 128;  // Scaled direction (-1.0)
    uint8_t* sp_work = sp;                 // Work area at sp+0
    uint8_t* sp_result = sp + 64;          // Result at sp+64

    // Get work structures
    uint8_t* s2_work = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)))));
    ::gamecore::SCRDataCtrlWork* const s2_workObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(s2_work);
    uint8_t* geom = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));

    // Get positions
    ::manager::LayoutClass* targetPos = s2_workObj->playerLayout.get();
    uint8_t* pos1 = geom + 0x134;  // +308
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* pos2 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetPos->posPtr.addr));

    // Compute path parameters
    uint8_t* worldParams = reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup);  // reloc 0x401f73d4 -> gcGlobalVar
    int result = static_cast<int>(::manager::ClipCollisionDirect(
        reinterpret_cast<int32_t*>(sp_work), reinterpret_cast<float*>(pos1), reinterpret_cast<float*>(pos2),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(worldParams))));
    if (result == 0) {
        return;
    }

    // Get result direction
    const float* pathResult =
        ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(sp_work));
    vec4f direction = load(pathResult);
    store(s0_dirNorm, direction);
    *reinterpret_cast<uint32_t*>(s0_dirNorm + 4) = 0;  // Zero out Y component

    // VU0: Normalize direction (3D, XZ plane only)
    vec4f vf5 = load(s0_dirNorm);
    vec4f vf7 = vmul(vf5, vf5);  // Square components

    // Dot product using accumulator pattern
    vec4f ACC = vmulabc_x(VF00, vf7);  // ACC = vf0 * vf7.x
    ACC = vmaddabc_y(ACC, VF00, vf7);  // ACC += vf0 * vf7.y
    vf7 = vmaddbc_z(ACC, VF00, vf7);   // vf7 = ACC + vf0 * vf7.z

    // Normalize: vf5 = vf5 * rsqrt(vf7.w)
    float invLen = ::vu0::vrsqrt(1.0f, vf7.w);
    vf5.x *= invLen;
    vf5.y *= invLen;
    vf5.z *= invLen;
    store(s0_dirNorm, vf5);

    // Scale by scale1 and add to target position
    vf5 = load(s0_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{scale1, 0, 0, 0});  // Scale by scale1
    store(a5_scaledDir1, vf5);

    // Add target position
    vec4f targetPosVec = load(pos2);
    vf5 = load(a5_scaledDir1);
    vf5 = vadd_xyz(vf5, targetPosVec);
    store(a5_scaledDir1, vf5);

    // Set W component to 1.0
    *reinterpret_cast<float*>(a5_scaledDir1 + 12) = 1.0f;

    // Check path again with new position
    result = static_cast<int>(::manager::ClipCollisionDirect(
        reinterpret_cast<int32_t*>(sp_work), reinterpret_cast<float*>(a5_scaledDir1), reinterpret_cast<float*>(pos2),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(worldParams))));
    if (result == 0) {
        return;
    }

    // Scale by scale2 and add to sp+64
    vf5 = load(s0_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{scale2, 0, 0, 0});  // Scale by scale2
    store(s1_scaledDir, vf5);

    // Add sp+64 result
    vec4f base = load(sp_result);
    vf5 = load(s1_scaledDir);
    vf5 = vadd_xyz(vf5, base);
    store(s1_scaledDir, vf5);

    // Set W component to 1.0
    *reinterpret_cast<float*>(s1_scaledDir + 12) = 1.0f;

    // Scale by -1.0
    vf5 = load(s0_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{-1.0f, 0, 0, 0});
    store(a6_scaledDir_neg, vf5);

    // Call path function
    setAttainmentPosAndDir(reinterpret_cast<intptr_t>(s2_work), s1_scaledDir, a6_scaledDir_neg);
    *reinterpret_cast<float*>(a6_scaledDir_neg + 12) = 1.0f;

    // Check mode
    int mode = GetDebugDispType();
    if (mode != 3) {
        return;
    }

    // Debug visualization calls
    glLoadIdentity();
    glColor4f(0.0f, 1.0f, 1.0f, 1.0f);
    glDisable(1);
    DebugDispRadiusIndicator(s1_scaledDir, 2.0f, 1.0f, 1.0f, 1.0f);
    glEnable(1);
}

// Exact port of SCRFuncSetAttainHitPosByWayCollision (RETAIL GAMECORE 0x40218ED8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F7558 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainHitPosByWayCollision is hookable
// UNRECOVERABLE: whether the float precedes or follows the three GPR arguments of
// getHitPosWayCollision.  The pools are independent on PS2, so the disassembly cannot
// say.  CHOICE 2026-09-11: the BODY's order, float LAST -- see the tie-breaker at
// scr_func_decls.h.  (The earlier choice here, "keep it first, every site then agrees",
// was written without the body, which puts it last.)
inline void SCRFuncSetAttainHitPosByWayCollision(void* ctx, float scaleFactor) {
    AOM_MOD_HOOK(SCRFuncSetAttainHitPosByWayCollision, ctx, scaleFactor);
    uintptr_t ctrlAddr = reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlAddr);
    uint32_t targetPos = ctrl->playerLayout->posPtr.addr;
    uint8_t hitPos[16];
    // 401f757c a0 = ctrlWork, 401f7574 a1 = sp, 401f7588 `lw a2,308(v0)`, 401f7580 f12.
    int hit = getHitPosWayCollision(static_cast<uint32_t>(ctrlAddr), hitPos,
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(targetPos), scaleFactor);
    if (hit != 0) {
        setAttainmentPos(static_cast<std::intptr_t>(ctrlAddr), hitPos);
    }
}

// Exact port of SCRFuncSetAttainPointPosForEventID (RETAIL GAMECORE 0x40218F38)
// UPGRADED: mods -- SCRFuncSetAttainPointPosForEventID is hookable
inline void SCRFuncSetAttainPointPosForEventID(uint64_t selfObj, uint64_t eventId) {
    AOM_MOD_HOOK(SCRFuncSetAttainPointPosForEventID, selfObj, eventId);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    uint8_t pointPos[16];
    std::int32_t found = getPointPosFromEvent(static_cast<int>(ctrlWork), static_cast<std::int16_t>(eventId), pointPos);
    if (found != 0) {
        setAttainmentPos(static_cast<std::intptr_t>(ctrlWork), pointPos);
    }
}
}  // namespace gamecore
