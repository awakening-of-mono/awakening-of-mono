#pragma once
#include "../../../manager/collision/collision_point_struct.h"
#include "../scr_functions_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
// Exact port of SCRFuncSetAttainMyselfPosAndGlobalY (RETAIL GAMECORE 0x40216968)
// UPGRADED: mods -- SCRFuncSetAttainMyselfPosAndGlobalY is hookable
inline void SCRFuncSetAttainMyselfPosAndGlobalY(void* obj, float globalY) {
    AOM_MOD_HOOK(SCRFuncSetAttainMyselfPosAndGlobalY, obj, globalY);
    uint8_t* const dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(obj));     // 40216980
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));  // 4021698c, a0 = s1
    // +0x134 is a 4-byte PS2 pointer field (`lw`) to the layout's position quad.
    const uint32_t* const pos =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(layout->posPtr.addr));

    uint32_t stackVec[4];  // 402169a0/a4 `lq`/`sq`, then 402169ac `swc1 f20,4(sp)`
    stackVec[0] = pos[0];
    stackVec[2] = pos[2];
    stackVec[3] = pos[3];
    std::memcpy(&stackVec[1], &globalY, sizeof(float));
    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), stackVec);  // 402169a8
}

// Exact port of SCRFuncSetAttainNearPlayerPoint (RETAIL GAMECORE 0x40216C58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5570 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainNearPlayerPoint is hookable
inline void SCRFuncSetAttainNearPlayerPoint(void* ctx, float yOffset) {
    AOM_MOD_HOOK(SCRFuncSetAttainNearPlayerPoint, ctx, yOffset);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    uint32_t* playerPos =
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(dataCtrlObj->playerLayout->posPtr.addr));

    // Copy player position
    uint32_t pos[4];
    pos[0] = playerPos[0];
    pos[1] = playerPos[1];
    pos[2] = playerPos[2];
    pos[3] = playerPos[3];

    getNearPointPosUserPathWork(
        dataCtrl, reinterpret_cast<uint8_t*>(pos),
        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(dataCtrlObj->playerLayout->posPtr.addr)), 1, -1);

    // Adjust Y coordinate
    float* posY = reinterpret_cast<float*>(&pos[1]);
    *posY += yOffset;

    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), pos);
}

// Exact port of SCRFuncSetAttainNearMyselfPoint (RETAIL GAMECORE 0x40216CD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F55E0 -- the near-point search takes a mask (1) and no area filter (-1)
// UPGRADED: mods -- SCRFuncSetAttainNearMyselfPoint is hookable
inline void SCRFuncSetAttainNearMyselfPoint(float yOffset, uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncSetAttainNearMyselfPoint, yOffset, selfObj);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
    uint32_t* objPosPtr = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(objData->posPtr.addr));

    uint32_t pos[4];
    pos[0] = objPosPtr[0];
    pos[1] = objPosPtr[1];
    pos[2] = objPosPtr[2];
    pos[3] = objPosPtr[3];

    ::manager::LayoutClass* objData2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
    getNearPointPosUserPathWork(dataCtrl, reinterpret_cast<uint8_t*>(pos),
                                reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(objData2->posPtr.addr)), 1,
                                -1);  // 40216d1c / 40216d24

    // Adjust Y coordinate
    float* posY = reinterpret_cast<float*>(&pos[1]);
    *posY += yOffset;

    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), pos);
}

inline void setAttainmentPosAndLock(intptr_t pathInfo, const void* pos);  // path/path_work_accessors.h

// Exact port of SCRFuncSetAttainMyselfFrontPos (RETAIL GAMECORE 0x40216AC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F53E0 -- the target goes through setAttainmentPosAndLock
// UPGRADED: mods -- SCRFuncSetAttainMyselfFrontPos is hookable
inline void SCRFuncSetAttainMyselfFrontPos(uint8_t* scriptContext, float distance) {
    AOM_MOD_HOOK(SCRFuncSetAttainMyselfFrontPos, scriptContext, distance);
    using namespace vu0;

    // Get player state from external function (0x001fad70)
    uint8_t* playerState =
        reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(scriptContext)));

    ::manager::LayoutClass* objPtr = ::manager::GetLayoutClass(scriptContext);

    // Load quaternion from object+0x13c
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objPtr->quatPtr.addr));
    vec4f vf4 = load(quatPtr);

    // Quaternion-to-forward-direction conversion using VU0 operations
    // This converts a quaternion rotation to a forward direction vector
    vec4f vf5 = vmul(vf4, vf4);  // vf5 = vf4 * vf4 (squared components)
    vec4f vf6 = vmr32(vf4);      // vf6 = rotate(vf4) â†’ (y,z,w,x)
    vec4f vf7 = vmul(vf6, vf4);  // vf7 = vf6 * vf4
    vf6 = vmr32(vf6);            // vf6 = rotate again â†’ (z,w,x,y)
    vec4f vf8 = vmul(vf6, vf4);  // vf8 = vf6 * vf4

    // Build forward direction from quaternion components
    // vsubbc.z.x vf6,vf0,vf5 â†’ vf6.z = 0.0 - vf5.x
    vf6.z = 0.0f - vf5.x;
    // vsubbc.z.y vf6,vf6,vf5 â†’ vf6.z = vf6.z - vf5.y
    vf6.z = vf6.z - vf5.y;
    // vaddbc.y.w vf6,vf7,vf7 â†’ vf6.y = vf7.y + vf7.w
    vf6.y = vf7.y + vf7.w;
    // vsubbc.x.y vf6,vf8,vf8 â†’ vf6.x = vf8.x - vf8.y
    vf6.x = vf8.x - vf8.y;
    // vsub.w vf6,vf0,vf0 â†’ vf6.w = 0.0 - 0.0
    vf6.w = 0.0f;

    // vadd.w vf5,vf0,vf0 â†’ vf5.w = 0.0 + 0.0 (used as 1.0 reference below)
    vf5.w = 1.0f;  // Actually vf0.w = 1.0

    // vmulbc.xyz.w vf6,vf6,vf5 â†’ vf6.xyz = vf6.xyz * vf5.w (scale by 2 implicitly)
    // Actually this multiplies by vf5.w which is 1.0, but the quaternion formula needs *2
    // The assembly is computing: direction = 2 * (quaternion cross products)
    vf6.x = vf6.x * 2.0f;
    vf6.y = vf6.y * 2.0f;
    vf6.z = vf6.z * 2.0f;

    // vaddbc.z.w vf6,vf6,vf0 â†’ vf6.z = vf6.z + vf0.w (add 1.0 to z component)
    vf6.z = vf6.z + 1.0f;

    // Store direction to stack (sqc2 vf6,0(sp))
    vec4f direction = vf6;

    // Clear y component: sw zero,4(sp)
    direction.y = 0.0f;

    // Reload for normalization
    vec4f vf5_dir = direction;

    // Normalize the direction vector
    // vmul.xyz vf7,vf5,vf5 â†’ vf7.xyz = vf5.xyz * vf5.xyz
    vec4f vf7_sq = vmul(vf5_dir, vf5_dir);

    float lengthSq = vf7_sq.x + vf7_sq.y + vf7_sq.z;

    // vrsqrt Q,vf0w,vf7w â†’ Q = 1.0 / sqrt(lengthSq)
    float invLength = ::vu0::vrsqrt(1.0f, lengthSq);

    // vmulq.xyz vf5,vf5,Q â†’ vf5.xyz = vf5.xyz * Q
    vf5_dir.x = vf5_dir.x * invLength;
    vf5_dir.y = vf5_dir.y * invLength;
    vf5_dir.z = vf5_dir.z * invLength;

    // Store normalized direction
    direction = vf5_dir;

    // Scale by distance parameter (f20)
    // qmtc2 v1,vf6 (load distance scalar)
    // vmulbc.xyz.x vf5,vf5,vf6 â†’ vf5.xyz = vf5.xyz * distance
    direction.x = direction.x * distance;
    direction.y = direction.y * distance;
    direction.z = direction.z * distance;

    // Load object position from offset 0x134
    uint8_t* objPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objPtr->posPtr.addr));
    vec4f objPos = load(objPosPtr);

    // Add direction to position: vadd.xyz vf5,vf5,vf6
    direction.x = direction.x + objPos.x;
    direction.y = direction.y + objPos.y;
    direction.z = direction.z + objPos.z;
    direction.w = 1.0f;  // Set w to 1.0 (swc1 f0,12(sp))

    ::gamecore::setAttainmentPosAndLock(reinterpret_cast<intptr_t>(playerState),
                                        static_cast<const void*>(&direction));  // 40216b94
}

// Exact port of SCRFuncSetAttainNowPlayerPos (RETAIL GAMECORE 0x40216890)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F51E8 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainNowPlayerPos is hookable
//   Sets attainment to current player position with Y offset
inline void SCRFuncSetAttainNowPlayerPos(void* ctx, float yOffset) {
    AOM_MOD_HOOK(SCRFuncSetAttainNowPlayerPos, ctx, yOffset);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    // Get player position pointer from the target holder â†’ +0x134
    const uint32_t* playerPosPtr =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(dataCtrlObj->playerLayout->posPtr.addr));

    // Copy 16-byte position to stack (lq/sq instruction).  Spelled as the four words the sibling
    // functions in this file use; `__builtin_memcpy` is a GCC/Clang builtin with no MSVC
    // spelling, which is what the C3861 here was.
    uint32_t pos[4];
    pos[0] = playerPosPtr[0];
    pos[1] = playerPosPtr[1];
    pos[2] = playerPosPtr[2];
    pos[3] = playerPosPtr[3];

    // Add Y offset to pos[1]
    float* posY = reinterpret_cast<float*>(&pos[1]);
    *posY += yOffset;

    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), pos);
}

// Exact port of SCRFuncSetAttainPlayerPosAndGlobalY (RETAIL GAMECORE 0x402169C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F52E0 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainPlayerPosAndGlobalY is hookable
//   Sets attainment to current player X/Z/W, but replaces Y with globalY.
inline void SCRFuncSetAttainPlayerPosAndGlobalY(void* ctx, float globalY) {
    AOM_MOD_HOOK(SCRFuncSetAttainPlayerPosAndGlobalY, ctx, globalY);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    // Get player position pointer from the target holder â†’ +0x134
    uint32_t* playerPosPtr =
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(dataCtrlObj->playerLayout->posPtr.addr));

    // Copy X/Z/W from player, but replace Y with globalY parameter
    uint32_t pos[4];
    pos[0] = playerPosPtr[0];
    pos[2] = playerPosPtr[2];
    pos[3] = playerPosPtr[3];
    *reinterpret_cast<float*>(&pos[1]) = globalY;  // Replace Y with parameter

    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), pos);
}

// Exact port of SCRFuncSetAttainLostPlayerPos (RETAIL GAMECORE 0x402168E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5238 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainLostPlayerPos is hookable
//   Sets attainment to "lost player position" (the perception work head) with Y offset.
inline void SCRFuncSetAttainLostPlayerPos(void* ctx, float yOffset) {
    AOM_MOD_HOOK(SCRFuncSetAttainLostPlayerPos, ctx, yOffset);
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    uint32_t pos[4];
    pos[0] = reinterpret_cast<uint32_t&>(dataCtrlObj->lastPlayerPos[0]);
    pos[2] = reinterpret_cast<uint32_t&>(dataCtrlObj->lastPlayerPos[2]);
    pos[3] = reinterpret_cast<uint32_t&>(dataCtrlObj->lastPlayerPos[3]);

    // Add Y offset
    float lostY = dataCtrlObj->lastPlayerPos[1];
    *reinterpret_cast<float*>(&pos[1]) = lostY + yOffset;

    setAttainmentPos(reinterpret_cast<std::intptr_t>(dataCtrl), pos);
}

// Exact port of SCRFuncSetAttainPointPosForLanding (RETAIL GAMECORE 0x40216BE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5500 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainPointPosForLanding is hookable
//   Sets attainment to event point position (for landing sequences)
//   Only active when state is 2 or 4
inline void SCRFuncSetAttainPointPosForLanding(uint64_t selfObj, uint64_t eventId) {
    AOM_MOD_HOOK(SCRFuncSetAttainPointPosForLanding, selfObj, eventId);
    uint8_t* scrWork = reinterpret_cast<uint8_t*>(
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    ::gamecore::SCRDataCtrlWork* const scrWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);
    const int32_t state = scrWorkObj->ctrlType;

    if (state == 2 || state == 4) {
        uint8_t pos[16];
        const int32_t scrWorkHandle = static_cast<int>(reinterpret_cast<std::uintptr_t>(scrWork));
        std::int32_t result = getPointPosFromEvent(scrWorkHandle, static_cast<std::int16_t>(eventId), pos);
        if (result != 0) {
            setAttainmentPos(reinterpret_cast<std::intptr_t>(scrWork), pos);
        }
    }
}

extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

// Exact port of SCRFuncSetAttainPlayerGroundPos (RETAIL GAMECORE 0x40216A10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F5328 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainPlayerGroundPos is hookable
// a3 = gcGlobalVar+0x2AC and t3 = playerPlaneJudgeFunc (0x40171018), both by relocation.  On a hit
// the attainment point is the clip result's +0x40 quad (sp+0x50) with y raised by 1.5.
inline void SCRFuncSetAttainPlayerGroundPos(void* ctx, float heightOffset) {
    AOM_MOD_HOOK(SCRFuncSetAttainPlayerGroundPos, ctx, heightOffset);
    uint8_t* scrWork = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(ctx));
    ::gamecore::SCRDataCtrlWork* const scrWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);

    alignas(16) uint8_t clipOut[0x50];  // sp+0x10
    alignas(16) float target[4];        // sp+0x60
    std::memcpy(target, ::kernel::ps2mem::ps2ptr<uint8_t>(scrWorkObj->playerLayout->posPtr.addr), 16);
    target[1] = target[1] - heightOffset;

    const std::int32_t collision = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(clipOut),
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(scrWorkObj->playerLayout->posPtr.addr)), target,
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerPlaneJudgeFunc)),
        nullptr));

    if (collision == 0) {
        setAttainmentPos(reinterpret_cast<std::intptr_t>(scrWork),
                         ::kernel::ps2mem::ps2ptr<uint8_t>(scrWorkObj->playerLayout->posPtr.addr));
    } else {
        float* hit = reinterpret_cast<::manager::CollisionPoint*>(clipOut)->hitPoint;
        hit[1] += 1.5f;
        setAttainmentPos(reinterpret_cast<std::intptr_t>(scrWork), hit);
    }
}

inline void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);
inline int GetDebugDispType();
inline void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
// Exact port of SCRFuncSetAttainForPreParallelTrans (RETAIL GAMECORE 0x40218B28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F71A8 -- script control work offsets
// UPGRADED: mods -- SCRFuncSetAttainForPreParallelTrans is hookable
inline void SCRFuncSetAttainForPreParallelTrans(uint32_t obj, float scale1, float scale2) {
    AOM_MOD_HOOK(SCRFuncSetAttainForPreParallelTrans, obj, scale1, scale2);
#include "../../../kernel/math/vu0_intrinsics.h"
    using namespace vu0;

    // GetGeometryPointerSurfacePlane (MANAGER 0x402AC758) is NOT redeclared: the block-scope
    // `extern uint8_t*(uint8_t*)` that stood here named no entity.  Root-qualified below.

    // Stack frame (208 bytes = 0xd0), in the low-4GB arena: 0x402AC758 takes sp as a word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(208, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_sp);
    uint8_t* s1_dirNorm = sp + 80;  // Normalized direction vector (sp+0x50)
    uint8_t* s0_point1 = sp + 112;  // Point1: source + dir*(-scale1) (sp+0x70)
    uint8_t* point2 = sp + 96;      // Point2: result + dir*scale2 (sp+0x60)
    uint8_t* point3 = sp + 128;     // Point3: dir * -1.0 (sp+0x80)
    uint8_t* sp_work = sp;          // Work area at sp+0
    uint8_t* sp_result = sp + 64;   // Result at sp+0x40

    // Get work structures (jal 0x001fad70, jal 0x0006f1a0)
    uint8_t* s3_work = reinterpret_cast<uint8_t*>(
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    ::gamecore::SCRDataCtrlWork* const s3_workObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(s3_work);
    ::manager::LayoutClass* geom =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // Get positions
    ::manager::LayoutClass* target_obj = s3_workObj->playerLayout.get();
    uint8_t* source_pos = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(geom->posPtr.addr));
    uint8_t* target_pos = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(target_obj->posPtr.addr));

    // Compute path parameters (jal 0x000a9270)
    uint8_t* worldParams = reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup);  // reloc 0x401f71f4 -> gcGlobalVar
    int result = static_cast<int>(::manager::ClipCollisionDirect(
        reinterpret_cast<int32_t*>(sp_work), reinterpret_cast<float*>(source_pos), reinterpret_cast<float*>(target_pos),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(worldParams))));
    if (result == 0) {
        return;  // Early exit if path invalid
    }

    // Get result direction (jal 0x000ac758)
    const float* pathResult =
        ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(sp_work));
    vec4f direction = load(pathResult);
    store(s1_dirNorm, direction);
    *reinterpret_cast<uint32_t*>(s1_dirNorm + 4) = 0;  // Zero out Y component (afa00054)

    // VU0: Normalize direction (vmul.xyz, vmulabc/vmaddabc chain, vrsqrt, vmulq)
    vec4f vf5 = load(s1_dirNorm);
    vec4f vf7 = vmul(vf5, vf5);  // vf7 = vf5Â²

    // Dot product: sum(vf7.xyz) into vf7.w
    vec4f ACC = vmulabc_x(VF00, vf7);  // ACC.w = 1.0 * vf7.x
    ACC = vmaddabc_y(ACC, VF00, vf7);  // ACC.w += vf7.y
    vf7 = vmaddbc_z(ACC, VF00, vf7);   // vf7.w = ACC.w + vf7.z

    // Normalize: vf5 *= 1/sqrt(vf7.w)
    float invLen = ::vu0::vrsqrt(1.0f, vf7.w);
    vf5.x *= invLen;
    vf5.y *= invLen;
    vf5.z *= invLen;
    store(s1_dirNorm, vf5);

    // Point1: source_pos + (normalized_dir * -scale1)
    float neg_scale1 = -scale1;  // 4600a007: neg.s f0,f20
    vf5 = load(s1_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{neg_scale1, 0, 0, 0});  // vmulbc.xyz.x
    store(s0_point1, vf5);

    // Add source position (jal 0x0006f1a0 to reload, then vadd.xyz)
    geom = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    vec4f source_vec = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(geom->posPtr.addr)));
    vf5 = load(s0_point1);
    vf5 = vadd_xyz(vf5, source_vec);  // vadd.xyz
    store(s0_point1, vf5);
    *reinterpret_cast<float*>(s0_point1 + 12) = 1.0f;  // Set W=1.0

    // Check path again with point1 (jal 0x000a9270)
    geom = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    result = static_cast<int>(::manager::ClipCollisionDirect(
        reinterpret_cast<int32_t*>(sp_work), reinterpret_cast<float*>(static_cast<uintptr_t>(geom->posPtr.addr)),
        reinterpret_cast<float*>(s0_point1), static_cast<int32_t>(reinterpret_cast<uintptr_t>(worldParams))));
    if (result == 0) {
        return;  // Early exit if path invalid
    }

    // Point2: sp_result + (normalized_dir * scale2)
    vf5 = load(s1_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{scale2, 0, 0, 0});
    store(point2, vf5);

    vec4f result_vec = load(sp_result);
    vf5 = load(point2);
    vf5 = vadd_xyz(vf5, result_vec);  // vadd.xyz
    store(point2, vf5);
    *reinterpret_cast<float*>(point2 + 12) = 1.0f;  // Set W=1.0

    // Point3: normalized_dir * -1.0
    vf5 = load(s1_dirNorm);
    vf5 = vmulbc_x(vf5, vec4f{-1.0f, 0, 0, 0});
    store(point3, vf5);
    *reinterpret_cast<float*>(point3 + 12) = 1.0f;  // Set W=1.0

    // Call path setup function (jal 0x001d9fe8)
    setAttainmentPosAndDir(reinterpret_cast<intptr_t>(s3_work), point2, point3);

    // Check mode for debug visualization (jal 0x0013c368)
    int mode = GetDebugDispType();
    if (mode != 3) {
        return;  // Skip debug if not mode 3
    }

    // Debug visualization calls (same pattern as parallel version)
    glLoadIdentity();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);  // White color
    glDisable(1);
    DebugDispRadiusIndicator(point2, 2.0f, 1.0f, 1.0f, 1.0f);
    glEnable(1);
}

// Exact port of SCRFuncSetAttainRange (RETAIL GAMECORE 0x40219D00)
// UPGRADED: mods -- SCRFuncSetAttainRange is hookable
// The range reference is t3, the eighth integer argument: 40219d10 `daddu s0,t3,zero` in the jal's delay slot.
inline void SCRFuncSetAttainRange(void* selfObj, uint32_t* rangeRef) {
    AOM_MOD_HOOK(SCRFuncSetAttainRange, selfObj, rangeRef);
    void* entity = getSCRDataCtrlWork(selfObj);
    setSCRAttainRange(reinterpret_cast<uint64_t>(entity), rangeRef);  // 40219d24 tail `j`
}

}  // namespace gamecore
