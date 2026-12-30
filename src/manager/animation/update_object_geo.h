#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_obj_access_switch.h"
#include "../effects/sequence_kick_wind.h"
#include "../geometry/layout_class_struct.h"
#include "object_animation_frame_struct.h"

extern "C" void aomcc_cutscene_prop_placed(int32_t child, int32_t parent, int32_t node, const float* pos,
                                           const float* quat);  // link_bridges.h

// Wind-subsystem forward-decls (canonical: effects/wind.h)
// These match the actual MIPS call sites in updateSEGeo/updateWindGeo/updateWindBoxGeo.
#ifndef WIND_EXTERN_DECLS
#define WIND_EXTERN_DECLS

namespace manager {
struct CameraContext;
}  // Forward declaration for return type
namespace manager {
CameraContext* iosgluGetCameraContext();
}  // 0x40213570
namespace manager {
extern "C" {
int32_t kickEffect(int32_t animeNode, int32_t obj, int32_t parentObj, int32_t linkGroup, uint8_t* transform);
}
}  // namespace manager
// SetGeometryPointerNodePosState (0x402acb68)
// Guard matches update_geo_cam_vib_light_trigger.h
#ifndef SETGEOMETRYPOINTERNODE_DECL
#define SETGEOMETRYPOINTERNODE_DECL
namespace manager {
void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat1,
                                    void* quat2);  // 0x402ACB68
}  // namespace manager
#endif
#endif

#ifndef ANIM_CONST_DECLS
#define ANIM_CONST_DECLS
#endif

namespace manager {

#ifndef ULCPSG_DECL
#define ULCPSG_DECL
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);
#endif

// GetMotionNodeQuaternionPosToolCoord (0x40237548)
#ifndef GMNQPTC_DECL
#define GMNQPTC_DECL
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int nodeIdx, int32_t nameOrId, int flags);
#endif

// SetLayoutClassScaleElem (0x402704c0)
#ifndef SLCSE_DECL
#define SLCSE_DECL
void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec, int flag);
#endif

// UpdateLayoutClassSimpleGeometry (0x4026cc98)
#ifndef ULCSG_DECL
#define ULCSG_DECL
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);
#endif

// FlushCollisionWork (0x4026f478)
#ifndef FLUSH_COLLISION_WORK_DECL
#define FLUSH_COLLISION_WORK_DECL
#endif

#ifndef ENTRY_CHILD_GROUP_MANAGER_OBJ_DECL
#define ENTRY_CHILD_GROUP_MANAGER_OBJ_DECL
void EntryChildGroupManagerObj(int32_t obj, int64_t param2, int64_t param3);
#endif

uint32_t ClipPoint(const float* point, const float* clipMatrix);

#ifndef UN_ISYS_ADD_GROUP_WITH_LINK_PARAM_THUNK_DECL
#define UN_ISYS_ADD_GROUP_WITH_LINK_PARAM_THUNK_DECL
void isysAddGroupWithLinkParamThunk(int32_t obj, int32_t groupId);
#endif

// Exact port of updateObjectGeo (RETAIL MANAGER 0x402898A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402815A8 -- t2 collision latch argument, ClipPoint visibility test
// UPGRADED: player_character -- a prop stuck in a converted character's body tells the arms where it is
// UPGRADED: mods -- updateObjectGeo is hookable
inline void updateObjectGeo(int32_t stackParam1, int32_t obj1, int32_t layoutIndexOrPtr, uint8_t* layoutBase,
                            float deltaTime, int32_t collisionLatch) {
    AOM_MOD_HOOK(updateObjectGeo, stackParam1, obj1, layoutIndexOrPtr, layoutBase, deltaTime, collisionLatch);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float nodeMatrix[16];
    alignas(16) float nodeQuat[4];
    alignas(16) float nodePos[4];
    alignas(16) float scale[4];
    float* nodeMatrixRow0 = nodeMatrix;
    float* nodeMatrixRow3 = nodeMatrix + 12;
    float* stack96 = scale;

    const float f20 = deltaTime;
    const int32_t parentObj = obj1;
    int32_t nodeIndex = layoutIndexOrPtr;
    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(layoutBase);

    ::manager::LayoutClass* parentClass = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
    ::manager::LayoutClass* const childLc =
        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(stackParam1)));
    uint8_t* childLcBytes = reinterpret_cast<uint8_t*>(childLc);

    SetLayoutObjAccessSwitch(static_cast<int>(stackParam1), static_cast<char>(parentClass->collisionEnable));
    UpdateLayoutClassPastSimpleGeometry(childLc);

    uint8_t* quatOut = ps2ptr<uint8_t>(childLc->quatPtr.addr);
    uint8_t* posOut = ps2ptr<uint8_t>(childLc->posPtr.addr);
    ::manager::LayoutClass* parentLc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));

    uint8_t* baseQuat = nullptr;
    float* matrixSrc = nullptr;
    if (nodeIndex < 0 || (nodeIndex > 0 && (nodeIndex & ::manager::kMotionOptionNode) != 0)) {
        baseQuat = reinterpret_cast<uint8_t*>(nodeQuat);
        GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos, static_cast<int>(parentObj), nodeIndex, 1);
        matrixSrc = nodeMatrixRow0;

        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(baseQuat), vf14, vf15, vf16);
        store(nodeMatrixRow0, vf14);
        store(nodeMatrixRow0 + 4, vf15);
        store(nodeMatrixRow0 + 8, vf16);

        vec4f vf4 = load(nodePos);
        vf4 = vmove_w(vf4, VF00);
        store(nodeMatrixRow3, vf4);
    } else {
        uint8_t* array1 = ps2ptr<uint8_t>(parentLc->nodeMatrices4.addr);
        uint8_t* array2 = ps2ptr<uint8_t>(parentLc->nodeQuats.addr);
        matrixSrc = reinterpret_cast<float*>(array1 + (nodeIndex << 6));
        baseQuat = array2 + (nodeIndex << 4);
    }

    vec4f vf11 = load(baseQuat);
    vec4f vf12 = load(frame->rotate);
    store(quatOut, quat_mul(vf12, vf11));

    vec4f vf14_n = load(quatOut);
    vec4f vf15_n = vmul(vf14_n, vf14_n);
    vf15_n.x = vaddbc_y(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_z(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_w(vf15_n, vf15_n).x;
    const float Q = vrsqrt(VF00.w, vf15_n.x);
    store(quatOut, vmulq(vf14_n, Q));

    vec4f vf8 = load(frame->translate);
    vec4f acc = vmulabc_x(load(matrixSrc + 0), vf8);
    acc = vmaddabc_y(acc, load(matrixSrc + 4), vf8);
    acc = vmaddabc_z(acc, load(matrixSrc + 8), vf8);
    store(posOut, vmaddbc_w(acc, load(matrixSrc + 12), vf8));
    aomcc_cutscene_prop_placed(stackParam1, parentObj, nodeIndex, reinterpret_cast<const float*>(posOut),
                               reinterpret_cast<const float*>(quatOut));

    ::manager::LayoutClass* scaleSource = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
    vec4f vf5 = load(scaleSource->scale);
    vf5 = vmul(vf5, load(frame->scale));
    store(stack96, vf5);
    SetLayoutClassScaleElem(childLc, scale, 1);
    UpdateLayoutClassSimpleGeometry(childLcBytes, f20);

    const uint32_t field144 = childLc->dispBlock.addr;
    if (field144 != 0) {
        ps2ptr<::manager::DispModelClass>(field144)->transparency = frame->layout.dissolve;
    }

    if (childLc->collisionData.addr != 0) {
        if (collisionLatch != 0) {
            childLc->collisionActive = 1;
        } else {
            const float val30 = frame->layout.dissolve;
            if (static_cast<int8_t>(childLc->collisionActive) != 0) {
                if (val30 > 0.0f) {
                    childLc->collisionActive = 0;
                    EntryChildGroupManagerObj(
                        parentObj,
                        static_cast<int64_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(childLc->childLinks))),
                        static_cast<int64_t>(reinterpret_cast<intptr_t>(&isysAddGroupWithLinkParamThunk)));
                }
            } else if (val30 == 0.0f) {
                childLc->collisionActive = 1;
            }
        }
        ::manager::FlushCollisionWork(stackParam1);
    } else {
        std::memcpy(childLc->velocity, ::ZeroVector, 16);
    }

    const uint8_t byte38 = static_cast<uint8_t>(frame->layout.cameraAttachMode);
    childLc->cameraAttachMode = byte38;
    if (byte38 != 0) {
        const int8_t prevMode = static_cast<int8_t>(childLc->billboard);
        store(childLc->rootPos, load(frame->translate));
        float* rootX = &childLc->rootPos[0];
        float* rootZ = &childLc->rootPos[2];
        *rootX = -*rootX;
        *rootZ = -*rootZ;
        store(childLc->rootQuat, load(frame->rotate));

        const CameraContext* context = iosgluGetCameraContext();
        const uint32_t point = parentClass->posPtr.addr;
        const uint32_t clipped = ClipPoint(ps2ptr<float>(point), context->matrix5A0);
        // Retail compares with 2 (40289bc4) although every retail writer of billboard stores 0 or 1.
        const bool access = !(prevMode == 2 && clipped != 0);
        SetLayoutObjAccessSwitch(static_cast<int>(stackParam1), static_cast<char>(access));
    }

    const uint8_t byte34 = static_cast<uint8_t>(frame->layout.billboard);
    childLc->billboard = byte34;
    if (byte34 != 0) {
        store(childLc->rootQuat, load(frame->rotate));
    }
}

// Exact port of updateWindGeo (PREVIEW MANAGER 0x402824E8):
// UPGRADED: mods -- updateWindGeo is hookable
inline void updateWindGeo(int32_t windClass, int32_t obj, int32_t windFlags, uint8_t* windData, int32_t param5,
                          int32_t param6) {
    AOM_MOD_HOOK(updateWindGeo, windClass, obj, windFlags, windData, param5, param6);
    using namespace vu0;

    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(windData);
    // Stack frame (208 bytes).  Slot names follow the disassembly's sp-relative offsets.
    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 208, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    float* const quat = reinterpret_cast<float*>(stack + 0x10);
    std::uint8_t* const sp20 = stack + 0x20;
    float* const sp30 = reinterpret_cast<float*>(stack + 0x30);
    float* const nodeMatrixRow3 = reinterpret_cast<float*>(stack + 0x40);
    float* const sp50 = reinterpret_cast<float*>(stack + 0x50);
    float* const sp60 = reinterpret_cast<float*>(stack + 0x60);
    float* stackVec = reinterpret_cast<float*>(stack);  // sp+0x00 — scaled emitter vector
    float* stack16 = quat;                              // sp+0x10 — s1 after the branch
    float* nodeQuat = sp50;                             // sp+0x50 — s0 on the ALT path
    float* nodePos = sp60;                              // sp+0x60 — position out of 0x40237548

    // 0x40282528 `jal GetLayoutClass` (a0 = windClass, spilled to sp+112 in the delay slot).
    // s3 is the LAYOUT CLASS, not the object handle: every +0x134/+0x13c/+0x158/+0x40 access
    // below is relative to it.
    ::manager::LayoutClass* windLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(windClass)));

    const float* objScale = ::All1Vector;
    if (obj != 0) {
        ::manager::LayoutClass* objLc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40282540
        if (objLc != 0) {                 // 0x4028254c movn
            objScale = &objLc->scale[0];  // 0x40282548
        }
    }

    // 0x40282550-0x40282560: `vmul.xyz vf5,vf5,vf6` — dest == fs, so .w keeps
    // windData[0x10].w; the sqc2 then writes all four lanes to sp+0.
    vec4f vf5 = load(frame->translate);
    vec4f vf6 = load(objScale);
    vf5 = vmove_xyz(vf5, vmul(vf5, vf6));
    store(stackVec, vf5);

    // 0x40282568 / 0x40282570: 4-byte PS2 pointer fields off the LAYOUT CLASS.
    float* windQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));
    float* windPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->posPtr.addr));

    // 0x4028256c `jal GetLayoutClass` (a0 = obj) -> v1: base of the +0x15c matrix array and
    // the +0x154 quaternion array.  These are indexed off the OBJECT's layout class, which is
    // a different resolver result from s3 above.
    ::manager::LayoutClass* nodeOwner =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    const float* frameRot = frame->rotate;  // 0x4028257c (delay slot)

    float* nodeMatrix;   // matrix (4x vec4) consumed by the transform at 0x402826b8
    float* nodeQuatSrc;  // quaternion consumed at 0x4028265c
    if (windFlags < 0 || (windFlags & ::manager::kMotionOptionNode) != 0) {
        // ---- ALT (0x402825b8-0x40282658) ----
        nodeQuatSrc = nodeQuat;  // addiu s0,sp,80
        GetMotionNodeQuaternionPosToolCoord(nodeQuatSrc, nodePos, static_cast<int>(obj), windFlags, 1);  // 0x402825d0
        nodeMatrix = stack16;  // 0x402825dc/e0: a0 = v0 = sp+16
        // 0x402825e4-0x4028264c: quaternion -> 3x3 basis, rows 0..2, at sp+16.
        {
            ::vu0::vec4f r0, r1, r2;
            ::vu0::quat_matrix_rows(::vu0::load(nodeQuatSrc), r0, r1, r2);
            ::vu0::store(stack16, r0);
            ::vu0::store(stack16 + 4, r1);
            ::vu0::store(stack16 + 8, r2);
        }
        vec4f vf4 = load(nodePos);
        vf4 = vmove_w(vf4, VF00);
        store(nodeMatrixRow3, vf4);
    } else {
        // ---- STD (0x4028259c-0x402825b4) ----
        nodeMatrix = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(nodeOwner->nodeMatrices4.addr) +
                                       (static_cast<uintptr_t>(static_cast<uint32_t>(windFlags)) << 6)));
        nodeQuatSrc = reinterpret_cast<float*>(static_cast<uintptr_t>(nodeOwner->nodeQuats.addr) +
                                               (static_cast<uintptr_t>(static_cast<uint32_t>(windFlags)) << 4));
    }

    // 0x4028265c: quaternion multiply s0 * windData[0x20] -> s2
    vec4f vf11 = load(nodeQuatSrc);
    vec4f vf12 = load(frameRot);

    vec4f vf13 = quat_mul(vf12, vf11);
    store(windQuat, vf13);

    // Normalize the quaternion result at s2
    vec4f vf14_n = load(windQuat);
    vec4f vf15_n = vmul(vf14_n, vf14_n);
    vf15_n.x = vaddbc_y(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_z(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_w(vf15_n, vf15_n).x;
    float Q = vrsqrt(VF00.w, vf15_n.x);
    vf15_n = vmulq(vf14_n, Q);
    store(windQuat, vf15_n);

    // 0x402826b4-0x402826d8: matrix (a0, selected above) * sp+0 → s8
    vec4f vf8 = load(stackVec);
    vec4f vf14_m = load(nodeMatrix + 0);
    vec4f vf15_m = load(nodeMatrix + 4);
    vec4f vf16_m = load(nodeMatrix + 8);
    vec4f vf17_m = load(nodeMatrix + 12);

    vec4f acc = vmulabc_x(vf14_m, vf8);
    acc = vmaddabc_y(acc, vf15_m, vf8);
    acc = vmaddabc_z(acc, vf16_m, vf8);
    vec4f vf10 = vmaddbc_w(acc, vf17_m, vf8);
    store(windPos, vf10);

    // Call KERNEL SetQuaternionByAxisRotateVWithNoRegularize to build quaternion at stack+16
    // Sig: (float* q, int16_t angle, const float* axis)
    // XUnitVector = (1,0,0,0); reloc-trap fix (decoded 0x40033050 = wrong slot), see op1-camera-up-reloc-trap
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, static_cast<int16_t>(-32768), ::XUnitVector);

    // 0x402826f0 (delay slot) / 0x402826f4: second quaternion multiply, *(s3+0x13c) * sp+16
    float* windQuatReload = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));
    vf11 = load(windQuatReload);
    vf12 = load(stack16);

    vf13 = quat_mul(vf12, vf11);
    store(windQuatReload, vf13);

    // 0x40282728-0x4028273c: windData[0x30] * s6 (xyz mask, dest == fs) stored at s3+0x40.
    vec4f vf5_2 = load(frame->scale);
    vec4f vf6_2 = load(objScale);
    vf5_2 = vmove_xyz(vf5_2, vmul(vf5_2, vf6_2));
    store(windLayout->rootPos, vf5_2);

    // 0x40282740-0x40282748: second quat-to-matrix operands, all off the layout class s3.
    float* windPosReload = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->posPtr.addr));
    float* basisOut = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->nodeMatrices2.addr));
    float* basisQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));

    // 0x4028274c-0x402827ac: rows 0..2 of the basis at v1_ptr.
    {
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(basisQuat), r0, r1, r2);
        ::vu0::store(basisOut, r0);
        ::vu0::store(basisOut + 4, r1);
        ::vu0::store(basisOut + 8, r2);
    }
    // 0x402827b8-0x402827c0: row 3 = *(s3+0x134) with .w := vf0.w = 1.
    vec4f vf4_row3 = load(windPosReload);
    vf4_row3 = vmove_w(vf4_row3, VF00);
    store(basisOut + 12, vf4_row3);

    // Wind-emitter kick.  param6 is tested as an integer, and windData+0x40 is a SIGNED BYTE.
    if (param6 == 0 && frame->wind.kick != 0) {
        // 0x402827dc `jal GetLayoutClass` with a0 = sp+112 = the windClass argument as it
        // came in (NOT s3, which was resolved from the same handle back at 0x40282528 —
        // the binary re-resolves it here).  Reloc @0x402827dc names GetLayoutClass.
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(windClass)));

        int32_t* kickArgs = reinterpret_cast<int32_t*>(sp20);
        kickArgs[0] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->collisionEnable));  // 0x402827e8/f4  addiu v1,v0,440 ; sw v1,0(s0)
        kickArgs[1] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[2]));  // 0x402827f8/820 addiu t2,v0,72  ; sw t2,36(sp)
        kickArgs[2] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[0]));  // 0x402827fc/814 addiu t1,v0,64  ; sw t1,40(sp)
        kickArgs[3] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[1]));  // 0x40282808/818 addiu v0,v0,68  ; sw v0,44(sp)

        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sp30), windClass, 0,
                                       const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));

        // 0x40282824/28/2c jal SequenceKickWind(a0 = sp+116 = param5, a1 = s0 = sp+32)
        SequenceKickWind(param5, static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp20)));
    }
}

// Exact port of updateWindBoxGeo (RETAIL MANAGER 0x4028AB20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40282860 -- the copied +0x44 scale is divided by half of +0x40 and by windData+0x54
// UPGRADED: mods -- updateWindBoxGeo is hookable
inline void updateWindBoxGeo(int32_t windClass, int32_t obj, int32_t windFlags, uint8_t* windData, int32_t param5,
                             int32_t param6) {
    AOM_MOD_HOOK(updateWindBoxGeo, windClass, obj, windFlags, windData, param5, param6);
    using namespace vu0;

    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(windData);
    // Stack frame (208 bytes).  Slot names follow the disassembly's sp-relative offsets.
    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 208, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    float* const quat = reinterpret_cast<float*>(stack + 0x10);
    std::uint8_t* const sp20 = stack + 0x20;
    float* const sp30 = reinterpret_cast<float*>(stack + 0x30);
    float* const nodeMatrixRow3 = reinterpret_cast<float*>(stack + 0x40);
    float* const sp50 = reinterpret_cast<float*>(stack + 0x50);
    float* const sp60 = reinterpret_cast<float*>(stack + 0x60);
    float* stackVec = reinterpret_cast<float*>(stack);  // sp+0x00 — scaled box vector
    float* stack16 = quat;                              // sp+0x10 — s2 after the branch
    float* nodeQuat = sp50;                             // sp+0x50 — s0 on the ALT path
    float* nodePos = sp60;                              // sp+0x60 — position out of 0x40237548

    // 0x402828a4 `jal GetLayoutClass` (a0 = windClass, spilled to sp+112 in the delay slot).
    // s1 is the LAYOUT CLASS; +0x134/+0x13c/+0x158/+0x90/+0x40 all hang off it.
    ::manager::LayoutClass* windLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(windClass)));

    const float* objScale = ::All1Vector;
    if (obj != 0) {
        ::manager::LayoutClass* objLc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x402828bc
        if (objLc != 0) {                 // 0x402828c8 movn
            objScale = &objLc->scale[0];  // 0x402828c4
        }
    }

    // 0x402828cc-0x402828d8: `vmul.xyz vf5,vf5,vf6` — dest == fs, so .w keeps
    // windData[0x10].w; the sqc2 writes all four lanes to sp+0.
    vec4f vf5 = load(frame->translate);
    vec4f vf6 = load(objScale);
    vf5 = vmove_xyz(vf5, vmul(vf5, vf6));
    store(stackVec, vf5);

    // 0x402828e0 / 0x402828e8: 4-byte PS2 pointer fields off the LAYOUT CLASS.
    float* windQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));
    float* windPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->posPtr.addr));

    // 0x402828e4 `jal GetLayoutClass` (a0 = obj) -> v1 (0x402828f4, delay slot of the bltz):
    // base of the +0x15c matrix array and the +0x154 quaternion array.
    ::manager::LayoutClass* nodeOwner =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    float* nodeMatrix;   // matrix (4x vec4) consumed by the transform at 0x40282a30
    float* nodeQuatSrc;  // quaternion consumed at 0x402829d4
    if (windFlags < 0 || (windFlags & ::manager::kMotionOptionNode) != 0) {
        // ---- ALT (0x40282930-0x402829d0) ----
        nodeQuatSrc = nodeQuat;  // addiu s0,sp,80
        GetMotionNodeQuaternionPosToolCoord(nodeQuatSrc, nodePos, static_cast<int>(obj), windFlags, 1);  // 0x40282948
        nodeMatrix = stack16;  // 0x40282954/58: a0 = v0 = sp+16
        // 0x4028295c-0x402829c4: quaternion -> 3x3 basis, rows 0..2, at sp+16.
        {
            ::vu0::vec4f r0, r1, r2;
            ::vu0::quat_matrix_rows(::vu0::load(nodeQuatSrc), r0, r1, r2);
            ::vu0::store(stack16, r0);
            ::vu0::store(stack16 + 4, r1);
            ::vu0::store(stack16 + 8, r2);
        }
        // 0x402829c8-0x402829d0: row 3 is the POSITION at sp+96 with .w := vf0.w = 1.
        vec4f vf4 = load(nodePos);
        vf4 = vmove_w(vf4, VF00);
        store(nodeMatrixRow3, vf4);
    } else {
        // ---- STD (0x40282914-0x4028292c) ----
        nodeMatrix = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(nodeOwner->nodeMatrices4.addr) +
                                       (static_cast<uintptr_t>(static_cast<uint32_t>(windFlags)) << 6)));
        nodeQuatSrc = reinterpret_cast<float*>(static_cast<uintptr_t>(nodeOwner->nodeQuats.addr) +
                                               (static_cast<uintptr_t>(static_cast<uint32_t>(windFlags)) << 4));
    }

    // 0x402829d4: quaternion multiply s0 * windData[0x20] -> s3
    vec4f vf11 = load(nodeQuatSrc);
    vec4f vf12 = load(frame->rotate);

    vec4f vf13 = quat_mul(vf12, vf11);
    store(windQuat, vf13);

    // 0x40282a08-0x40282a28: normalize the quaternion at s3
    vec4f vf14_n = load(windQuat);
    vec4f vf15_n = vmul(vf14_n, vf14_n);
    vf15_n.x = vaddbc_y(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_z(vf15_n, vf15_n).x;
    vf15_n.x = vaddbc_w(vf15_n, vf15_n).x;
    float Q = vrsqrt(VF00.w, vf15_n.x);
    vf15_n = vmulq(vf14_n, Q);
    store(windQuat, vf15_n);

    // 0x40282a2c-0x40282a50: matrix (a0, selected above) * sp+0 → s7
    vec4f vf8 = load(stackVec);
    vec4f vf14_m = load(nodeMatrix + 0);
    vec4f vf15_m = load(nodeMatrix + 4);
    vec4f vf16_m = load(nodeMatrix + 8);
    vec4f vf17_m = load(nodeMatrix + 12);

    vec4f acc = vmulabc_x(vf14_m, vf8);
    acc = vmaddabc_y(acc, vf15_m, vf8);
    acc = vmaddabc_z(acc, vf16_m, vf8);
    vec4f vf10 = vmaddbc_w(acc, vf17_m, vf8);
    store(windPos, vf10);

    // 0x40282a54-0x40282a64: KERNEL SetQuaternionByAxisRotateVWithNoRegularize(sp+16, -32768,
    // XUnitVector).  XUnitVector = (1,0,0,0); reloc-trap fix (decoded 0x40033050 = wrong slot,
    // that is YUnitVector), see op1-camera-up-reloc-trap.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, static_cast<int16_t>(-32768), ::XUnitVector);

    // 0x40282a68 (delay slot) / 0x40282a6c: second quaternion multiply, *(s1+0x13c) * sp+16
    float* windQuatReload = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));
    vf11 = load(windQuatReload);
    vf12 = load(stack16);

    vf13 = quat_mul(vf12, vf11);
    store(windQuatReload, vf13);

    // BOX-SPECIFIC, 0x40282aa0-0x40282ab4: windData[0x50] (= s5+0x40) * s6, xyz mask,
    // stored at LAYOUT CLASS +0x90.
    uint8_t* boxScale = reinterpret_cast<uint8_t*>(&windLayout->scale[0]);  // 0x40282aa0 addiu v0,s1,144
    vec4f vf5_box = load(frame->wind.boxExtent);                            // 0x40282aa4/a8
    vec4f vf6_box = load(objScale);
    vf5_box = vmove_xyz(vf5_box, vmul(vf5_box, vf6_box));  // vmul.xyz, dest == fs
    store(boxScale, vf5_box);

    // 0x40282ab8-0x40282ad0: `lui at,0x4000` = 2.0f, round-tripped through f0 and qmtc2 into
    // vf6, then `vmulbc.xyz.x vf5,vf5,vf6` — only vf6.x is read, and .w of vf5 survives.
    vec4f vf5_load = load(boxScale);
    const float two = 2.0f;  // 0x40000000
    vf5_load = vmulbc_xyz_x(vf5_load, qmtc2(two));
    store(boxScale, vf5_load);

    // 0x40282ad4-0x40282adc: `lq a0,32(s5)` / `sq a0,64(s1)` — s5 is windData+0x10, so the
    // source is windData+0x30 (NOT +0x20), and the destination is LAYOUT CLASS +0x40.
    vec4f vf_copy = load(frame->scale);
    store(windLayout->rootPos, vf_copy);
    {  // 4028ad98..addc
        float* const sc = &windLayout->rootPos[0];
        const float half = ::vu0::ps2_fmul(sc[0], 0.5f);
        sc[1] = ::vu0::ps2_div(sc[1], half);
        sc[1] = ::vu0::ps2_div(sc[1], frame->wind.boxExtent[1]);
    }

    // 0x40282ad8/0x40282ae0/0x40282ae4: operands of the second quat-to-matrix, all off s1.
    float* windPosReload = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->posPtr.addr));
    float* basisOut = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->nodeMatrices2.addr));
    float* basisQuat = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(windLayout->quatPtr.addr));

    // 0x40282ae8-0x40282b50: rows 0..2 of the basis at v1_ptr.
    {
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(basisQuat), r0, r1, r2);
        ::vu0::store(basisOut, r0);
        ::vu0::store(basisOut + 4, r1);
        ::vu0::store(basisOut + 8, r2);
    }
    // 0x40282b54-0x40282b5c: row 3 = *(s1+0x134) with .w := vf0.w = 1.
    vec4f vf4_row3 = load(windPosReload);
    vf4_row3 = vmove_w(vf4_row3, VF00);
    store(basisOut + 12, vf4_row3);

    if (param6 == 0 && frame->wind.kick != 0) {
        // 0x40282b78 `jal GetLayoutClass` with a0 = sp+112 = the windClass argument as it came
        // in (the binary re-resolves it here rather than reusing s1).
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(windClass)));

        int32_t* kickArgs = reinterpret_cast<int32_t*>(sp20);
        kickArgs[0] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->collisionEnable));  // 0x40282b84/b90 addiu v1,v0,440 ; sw v1,0(s0)
        kickArgs[1] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[2]));  // 0x40282b94/bbc addiu t2,v0,72  ; sw t2,36(sp)
        kickArgs[2] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[0]));  // 0x40282b98/bb0 addiu t1,v0,64  ; sw t1,40(sp)
        kickArgs[3] = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(&lc->rootPos[1]));  // 0x40282ba4/bb4 addiu v0,v0,68  ; sw v0,44(sp)

        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sp30), windClass, 0,
                                       const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));

        // 0x40282bc0/c4/c8 jal SequenceKickWindBox(a0 = sp+116 = param5, a1 = s0 = sp+32)
        SequenceKickWindBox(param5, static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp20)));
    }
}

inline void seSetKeyOnOff(int32_t handle, int32_t onOff);

// Exact port of seSetKeyOnOffThunk (PREVIEW MANAGER 0x40289C60), unnamed FUN_40289c60
// Name invented: not in the binary
// UPGRADED: mods -- seSetKeyOnOffThunk is hookable
// Six instructions, and it touches no argument register: `sd ra,0(sp)` then `ld ra,0(sp)` with
// nothing between them, so the save/restore pair is a no-op the binary really performs.
inline void seSetKeyOnOffThunk(int32_t handle, int32_t onOff) {
    AOM_MOD_HOOK(seSetKeyOnOffThunk, handle, onOff);
    seSetKeyOnOff(handle, onOff);  // 400d9c6c tail `j 0x402e1ff0`, reloc names seSetKeyOnOff
}

// Exact port of updateSEGeo (PREVIEW MANAGER 0x40282C00):
// UPGRADED: mods -- updateSEGeo is hookable
inline void updateSEGeo(int32_t linkGroup, int32_t layoutObj, int32_t effectObj, int32_t nodeOwner, int32_t nodeIdx,
                        uint8_t* frameTranslate, int32_t animeNode, int32_t infinitePart) {
    AOM_MOD_HOOK(updateSEGeo, linkGroup, layoutObj, effectObj, nodeOwner, nodeIdx, frameTranslate, animeNode,
                 infinitePart);
    using namespace vu0;

    // Stack frame (288 bytes = 0x120)
    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 288, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    float* const sp10 = reinterpret_cast<float*>(stack + 0x10);
    float* const sp20 = reinterpret_cast<float*>(stack + 0x20);
    float* const sp30 = reinterpret_cast<float*>(stack + 0x30);
    float* const sp40 = reinterpret_cast<float*>(stack + 0x40);
    float* const sp50 = reinterpret_cast<float*>(stack + 0x50);
    float* const sp60 = reinterpret_cast<float*>(stack + 0x60);
    float* const spA0 = reinterpret_cast<float*>(stack + 0xa0);
    float* const spB0 = reinterpret_cast<float*>(stack + 0xb0);
    std::uint8_t* const spC0 = stack + 0xc0;
    float* nodeMatrix = reinterpret_cast<float*>(stack);  // 0x00: matrix row 0
    float* stack16 = sp10;                                // 0x10: matrix row 1
    float* stack32 = sp20;                                // 0x20: matrix row 2
    float* nodeMatrixRow3 = sp30;                         // 0x30: matrix row 3
    float* nodePos = sp40;                                // 0x40: POSITION out of 0x40237548
    float* nodeQuat = sp50;                               // 0x50: QUATERNION out of 0x40237548
    float* geoPointer = sp60;                             // 0x60: transform result
    float* kickQuat = spA0;                               // 0xa0: quat temp
    float* xFlipQuat = spB0;                              // 0xb0: rotation vec
    uint8_t* savedLinkGroup = spC0;                       // 0xc0: linkGroup saved

    // Store linkGroup at stack+0xc0
    *reinterpret_cast<int32_t*>(savedLinkGroup) = linkGroup;

    ::manager::LayoutClass* s1_ptr =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)));
    ::manager::LayoutClass* v1_ptr =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeOwner)));

    // Load s4 = *(s1_ptr + 0x134) — output pointer 1
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* s4_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1_ptr->posPtr.addr));

    float* matrixBase;
    if (nodeIdx > 0 && (nodeIdx & ::manager::kMotionOptionNode) == 0) {
        // ---- STD (0x400d2c7c-0x400d2c88) ----
        // `lw v1,348(v1)` is a 4-byte PS2 pointer field; `sll v0,s0,6` shifts nodeIdx raw
        // (the 0x10000 bit is known clear on this arm, so the old `& ~0x10000` was a no-op).
        matrixBase = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(v1_ptr->nodeMatrices4.addr) +
                                       (static_cast<uintptr_t>(static_cast<uint32_t>(nodeIdx)) << 6)));
    } else {
        GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos, static_cast<int>(nodeOwner), nodeIdx, 1);
        matrixBase = nodeMatrix;  // 0x400d2c94/0x400d2cac
        // 0x400d2cb8-0x400d2d20: quaternion -> 3x3 basis, rows 0..2, at sp+0.
        {
            ::vu0::vec4f r0, r1, r2;
            ::vu0::quat_matrix_rows(::vu0::load(nodeQuat), r0, r1, r2);
            ::vu0::store(nodeMatrix, r0);
            ::vu0::store(nodeMatrix + 4, r1);
            ::vu0::store(nodeMatrix + 8, r2);
        }
        vec4f vf4_row3 = load(nodePos);
        vf4_row3 = vmove_w(vf4_row3, VF00);
        store(nodeMatrixRow3, vf4_row3);
    }
    // transform_phase:
    // PHASE 3: Transform frameTranslate by matrix → s4_ptr
    vec4f vf8 = load(frameTranslate);
    vec4f vf14 = load(matrixBase + 0);
    vec4f vf15 = load(matrixBase + 4);
    vec4f vf16 = load(matrixBase + 8);
    vec4f vf17 = load(matrixBase + 12);

    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    vec4f vf10 = vmaddbc_w(acc, vf17, vf8);
    store(s4_ptr, vf10);

    // PHASE 4: Second quat-to-matrix (0x400d2d58-0x400d2dd8).
    // 0x400d2d58/5c/60 are `lw` — 4-byte PS2 pointer fields; the old `*(uint8_t**)` spelling
    // read 8 bytes and carried the neighbouring field in the upper word.
    uint8_t* v0_158 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1_ptr->nodeMatrices2.addr));
    uint8_t* v1_13c = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1_ptr->quatPtr.addr));
    uint8_t* a0_134 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1_ptr->posPtr.addr));

    // 0x400d2d64-0x400d2dcc: rows 0..2 of the basis at v0_158.
    {
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(reinterpret_cast<const float*>(v1_13c)), r0, r1, r2);
        ::vu0::store(reinterpret_cast<float*>(v0_158), r0);
        ::vu0::store(reinterpret_cast<float*>(v0_158) + 4, r1);
        ::vu0::store(reinterpret_cast<float*>(v0_158) + 8, r2);
    }

    vec4f vf4 = load(a0_134);
    vf4 = vmove_w(vf4, VF00);
    store(v0_158 + 48, vf4);

    // PHASE 5: Conditional path
    bool do_rotation_path = false;
    if (infinitePart == 0) {
        int8_t byte_val = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(
                              frameTranslate - offsetof(::manager::ObjectAnimationFrame, translate))
                              ->se.kick;
        if (byte_val == 0) {
            return;  // Epilogue
        }
        // Rotation path at 0x40282e50
        do_rotation_path = true;
    } else {
        // Byte-check path (infinitePart != 0)
        const ::manager::ObjectAnimationFrame* const frame = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(
            frameTranslate - offsetof(::manager::ObjectAnimationFrame, translate));
        int8_t b0 = frame->se.kick;
        int8_t b1 = frame->se.keyOnOff;
        int8_t b2 = frame->se.applyToChildren;

        if (b0 != 0) {
            if (b2 != 0) {
                // Call 0x402c13c8(s1+0x10c, 0x40289c60, b1)
                ScanAllTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(s1_ptr->childLinks)),
                                  &seSetKeyOnOffThunk, static_cast<int32_t>(b1));
            } else {
                // Call 0x402c13c8(s1+0x10c, 0x40289c60, 1)
                ScanAllTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(s1_ptr->childLinks)),
                                  &seSetKeyOnOffThunk, 1);
            }
            return;
        } else if (b2 != 0) {
            // Call 0x402c13c8(s1+0x10c, 0x40289c60, 0)
            ScanAllTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(s1_ptr->childLinks)),
                              &seSetKeyOnOffThunk, 0);
        }
        return;
    }

    if (do_rotation_path) {
        // rotation_path: Call KERNEL SetQuaternionByAxisRotateVWithNoRegularize at stack+0xb0
        // XUnitVector = (1,0,0,0); reloc-trap fix (decoded 0x40033050 = wrong slot), see op1-camera-up-reloc-trap
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(xFlipQuat, static_cast<int16_t>(-32768), ::XUnitVector);

        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<const void>(
            static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)));  // s1 = IdentityQuaternion
        vec4f vf12 = load(xFlipQuat);

        vec4f vf13 = quat_mul(vf12, vf11);
        store(kickQuat, vf13);

        SetGeometryPointerNodePosState(
            reinterpret_cast<::manager::GeometryPointer*>(geoPointer), layoutObj, 0, reinterpret_cast<void*>(kickQuat),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));

        // Call 0x40288b18(animeNode, linkGroup, effectObj, nodeOwner, stack+0x60)
        int32_t linkGroupLoaded = *reinterpret_cast<int32_t*>(savedLinkGroup);
        // 400d2ed0-ee4: a0=s7 (animeNode), a1=s8 (effectObj, set from a2 in the 400d2c50 delay slot),
        // a2=s3 (nodeOwner), a3=lw 192(sp) (linkGroup), t0=sp+96.  Arguments 2-4 were rotated
        // by one here; register order read straight off the image.
        kickEffect(animeNode, effectObj, nodeOwner, linkGroupLoaded, reinterpret_cast<uint8_t*>(geoPointer));
    }
}

}  // namespace manager

#include "../collision/clip_finder.h"
#include "../geometry/geometry_pointer.h"

#include "animation.h"
#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
