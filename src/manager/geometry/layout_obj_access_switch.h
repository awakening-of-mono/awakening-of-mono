#pragma once
#include "layout_class_struct.h"
#include "../camera/camera_obj_struct.h"
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/kernel.h"                // iosScaleNormalLightMatrix, iosCopyMatrix (kernel::Mat4)
#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "geometry_pointer/cloth_work_struct.h"

namespace manager {

::manager::LayoutClass*
get_camera_obj_layout_class(::manager::CameraObj* cameraObj);  // body: camera/camera_context.h:178
int32_t GetTwoWayLinkNext(int32_t linkNode);                   // tree traversal: get first/next child
int GetTwoWayLinkData(int linkNode);                           // 0x402C1440
inline int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset,
                                               const float* localOffset);
inline void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
inline void GetMatrixFromQuatPos(float* outMatrix, const float* quatPos);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
// SetClothAccessSwitch (0x402b2ff0): sets cloth-chain access flag on a work block
void SetClothAccessSwitch(uint32_t workPtr, char flag);
void SetScriptAnimationObjAccessSwitch(int32_t obj, int32_t flag);

// Exact port of SetLayoutObjAccessSwitch (RETAIL MANAGER 0x402768C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026EE30 -- layout class: cloth def table +0x184 -> +0x180
// UPGRADED: mods -- SetLayoutObjAccessSwitch is hookable
// The layout class comes from the 14-entry table at 0x40317D10 indexed by type-9.  a1 is never
// narrowed: 0x4026eec4 `lb v0,440(s0)` / 0x4026eec8 `beq v0,s1` compare the sign-extended byte
// against the whole register, and s1 itself goes to both callees and the recursion.
inline int32_t SetLayoutObjAccessSwitch(int32_t obj, int32_t flag) {
    AOM_MOD_HOOK(SetLayoutObjAccessSwitch, obj, flag);
    uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    ::manager::LayoutClass* base;
    switch (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        base = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(obj))
                    ->scriptCharacter20.character70.layout;
        break;
    case ::kernel::kLayoutObj:
        base = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(obj))->layout20;
        break;
    case ::kernel::kScriptLayoutObj:
        base = &::manager::GetScriptLayoutClass(objp)->layout70;
        break;
    case ::kernel::kSCameraObj:
        base = get_camera_obj_layout_class(dynamic_cast_to_camera_obj(objp));
        break;
    case ::kernel::kLightObj:
        base = GetLightClass(objp);
        break;
    default:
        base = nullptr;
        break;
    }
    if (base == nullptr)
        return 0;

    int8_t* const access = &base->collisionEnable;
    if (static_cast<int32_t>(*access) == flag)
        return 0;
    *access = static_cast<int8_t>(flag);
    if (base->clothDefs.addr != 0) {
        SetClothAccessSwitch(base->clothWork.addr, static_cast<char>(flag));
    }

    // 0x400beef8 addiu a0,v0,268: the link head is a 32-bit cell address.
    int32_t node = GetTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(base->childLinks)));
    while (node != 0) {
        const int32_t child = GetTwoWayLinkData(node);
        if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(child))->type ==
            ::kernel::kScriptAnimationObj) {
            ::manager::SetScriptAnimationObjAccessSwitch(child, flag);
        } else {
            SetLayoutObjAccessSwitch(child, flag);
        }
        node = GetTwoWayLinkNext(node);
    }
    return 1;
}

// Exact port of SetClothAccessSwitch (RETAIL MANAGER 0x402C0670)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B2FF0 -- the switch is stored at +0x8 and each chain is enabled only while the system setting byte +0x7 is set
// UPGRADED: mods -- SetClothAccessSwitch is hookable
inline void SetClothAccessSwitch(uint32_t workPtr, char flag) {
    AOM_MOD_HOOK(SetClothAccessSwitch, workPtr, flag);
    ::manager::ClothWork* const work = reinterpret_cast<::manager::ClothWork*>(static_cast<uintptr_t>(workPtr));

    work->accessSwitch = flag;
    int32_t remaining = static_cast<int32_t>(work->chainCount) - 1;
    const char systemSetting = static_cast<char>(work->systemAccessSwitch);
    uint32_t entry = work->chains.addr;
    if (remaining == -1) {
        return;
    }

    for (;;) {
        bool effFlag = false;
        if (flag != 0) {
            if (static_cast<char>(::kernel::ps2mem::ps2ptr<::manager::ClothChain>(entry)->dispFlag) != 0) {
                effFlag = systemSetting != 0;
            }
        }

        int32_t node =
            ::kernel::isysGroupForFirst(static_cast<int32_t>(entry + offsetof(::manager::ClothChain, childGroup)));
        int obj = 0;
        if (node != 0) {
            obj = node;  // host isys: the cursor is the object
            for (;;) {
                SetLayoutObjAccessSwitch(obj, effFlag);
                node = ::kernel::isysGroupForNext(node);
                if (node == 0) {
                    break;
                }
                obj = node;
            }
        }
        if (obj != 0) {
            ::kernel::isysGroupForExit(obj);
        }

        entry = entry + static_cast<uint32_t>(sizeof(::manager::ClothChain));
        --remaining;
        if (remaining == -1) {
            break;
        }
    }
}

// Exact port of SetClothAccessSwitch_SystemSetting (RETAIL MANAGER 0x402C0760)
// UPGRADED: mods -- SetClothAccessSwitch_SystemSetting is hookable
inline void SetClothAccessSwitch_SystemSetting(uint32_t workPtr, char flag) {
    AOM_MOD_HOOK(SetClothAccessSwitch_SystemSetting, workPtr, flag);
    ::manager::ClothWork* const work = reinterpret_cast<::manager::ClothWork*>(static_cast<uintptr_t>(workPtr));

    work->systemAccessSwitch = static_cast<uint8_t>(flag);  // 402c0794 sb a1,7(a0)

    int32_t remaining = static_cast<int32_t>(work->chainCount) - 1;  // 402c0798/a0 lh, addiu -1
    const char gate = work->accessSwitch;                            // 402c079c lb s5,8(a0)
    uint32_t entry = work->chains.addr;                              // 402c07a4 lw s2,0(a0)
    // 402c07ac: the delay slot of a PLAIN beq -- this write-back of the byte just read happens
    // on BOTH paths, including the immediate return below.
    work->accessSwitch = gate;  // 402c07ac sb s5,8(a0)
    if (remaining == -1) {      // 402c07a8 beq s3,v1
        return;
    }

    for (;;) {
        bool effFlag = false;  // 402c07bc
        if (gate != 0) {       // 402c07b8 beq s5,zero
            const char perEntry =
                static_cast<char>(::kernel::ps2mem::ps2ptr<::manager::ClothChain>(entry)->dispFlag);  // 402c07c0
            if (perEntry != 0) {                                                                      // 402c07c8 movn
                effFlag = flag != 0;  // 402c07c4 sltu (unsigned)
            }
        }

        int32_t node = ::kernel::isysGroupForFirst(
            static_cast<int32_t>(entry + offsetof(::manager::ClothChain, childGroup)));  // 402c07cc/d0/d4
        int obj = 0;                                                                     // 402c07e0
        if (node != 0) {                                                                 // 402c07dc
            obj = node;  // 402c07e4 (host isys: cursor IS the object)
            for (;;) {
                SetLayoutObjAccessSwitch(obj, effFlag);   // 402c07e8/ec/f0
                node = ::kernel::isysGroupForNext(node);  // 402c07f4/f8/fc
                if (node == 0) {                          // 402c0804 bnel
                    break;
                }
                obj = node;  // 402c0808 (likely delay slot)
            }
        }
        if (obj != 0) {                       // 402c080c beq s1,zero
            ::kernel::isysGroupForExit(obj);  // 402c0810/14/18
        }

        entry = entry + static_cast<uint32_t>(sizeof(::manager::ClothChain));  // 402c0824 (plain delay slot)
        --remaining;                                                           // 402c081c
        if (remaining == -1) {                                                 // 402c0820 bne s3,s7(-1)
            break;
        }
    }
}

// Exact port of motrootdyn_parent_from_falldown (RETAIL MANAGER 0x4026E0D0)
// UPGRADED: mods -- motrootdyn_parent_from_falldown is hookable
inline void motrootdyn_parent_from_falldown(uint8_t* obj, uint8_t* charClass, int posArg) {
    AOM_MOD_HOOK(motrootdyn_parent_from_falldown, obj, charClass, posArg);
    using namespace vu0;
    // `obj` (a0) and `posArg` (a2) are the two parameters the binary never reads -- see the
    // ARITY note above.  They are kept, named and unread, because the call site passes them.

    const uint32_t cc = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(charClass));  // 4026e0e0 s3
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);

    // 4026e0d8 s1 = 0, then the three-way geometry-slot select at 4026e0f4..4026e124.
    uint32_t geo = 0;                                                                  // 4026e0d8
    if (ccObj->hColFindInfo.linked != 0) {                                             // 4026e0f4/f8
        geo = cc + offsetof(::manager::CharacterClass, hColFindInfo);                  // 4026e104
    } else if (ccObj->layout.hasGeometryPointer != 0) {                                // 4026e108/0c
        geo = cc + offsetof(::manager::CharacterClass, layout.geometryPointer);        // 4026e118
    } else if (ccObj->vColFindInfo.linked != 0) {                                      // 4026e110 (beql delay slot)
        geo = cc + offsetof(::manager::CharacterClass, vColFindInfo.geometryPointer);  // 4026e120/24 movn
    }
    if (geo == 0) {  // 4026e128
        return;      // -> 4026e3a0
    }

    UpdateLayoutClassParentGeometry((&ccObj->layout), 0,
                                    0);  // 4026e0e8/130/34

    alignas(16) float quatPos[8];                                                                   // sp+0x40
    GetGeometryPointerQuatPos(quatPos, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geo));  // 4026e138/3c/40/44
    alignas(16) float mtx[16];                                                                      // sp+0x00
    GetMatrixFromQuatPos(mtx, quatPos);                                                             // 4026e148/4c/50

    // 4026e154..4026e1a8: (charClass+0xA80).xyz with w = 1, through that matrix, stored to
    // *(vec4*)*(charClass+0x134).
    const float* const localOff = ccObj->fallDownLandingOffset;                        // 4026e154
    alignas(16) float slot60[4] = {localOff[0], localOff[1], localOff[2], 1.0f};       // 4026e158..80
    float* const outPos = ::kernel::ps2mem::ps2ptr<float>(ccObj->layout.posPtr.addr);  // 4026e170 lw
    {
        const vec4f v = load(slot60);
        const vec4f r0 = load(&mtx[0]);
        const vec4f r1 = load(&mtx[4]);
        const vec4f r2 = load(&mtx[8]);
        const vec4f r3 = load(&mtx[12]);
        store(outPos, mat4_mul_vec4(r0, r1, r2, r3, v));  // 4026e198..a8
    }

    const float* const planePtr =
        GetGeometryPointerSurfacePlane(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geo));  // 4026e1ac/b0/b4

    const float* const rootQuat = ::kernel::ps2mem::ps2ptr<const float>(ccObj->layout.quatPtr.addr);  // 4026e1b8 lw

    // 4026e1c0..4026e200 -> sp+0x70: ROW 0 of R(rootQuat), i.e. the X axis.
    alignas(16) float slot70[4];
    {
        const vec4f q = load(rootQuat);  // 4026e1c0 lqc2 vf4
        const vec4f qq = vmul(q, q);     // 4026e1c4 vf5 = (x2, y2, z2, w2)
        const vec4f m1 = vmr32(q);       // 4026e1c8 vf6 = (y, z, w, x)
        const vec4f p1 = vmul(m1, q);    // 4026e1cc vf7 = (yx, zy, wz, xw)
        const vec4f m2 = vmr32(m1);      // 4026e1d0 vf6 = (z, w, x, y)
        const vec4f p2 = vmul(m2, q);    // 4026e1d4 vf8 = (zx, wy, xz, yw)
        using detail_vu0::vuAdd;
        using detail_vu0::vuMul;
        using detail_vu0::vuSub;
        float lx = vuSub(p1.x, p1.z);         // 4026e1d8 vsubbc.x.z vf6,vf7,vf7
        const float ly = vuAdd(0.0f, lx);     // 4026e1dc vaddbc.y.x vf6,vf0,vf6  (vf0.y = 0)
        lx = vuSub(vuSub(0.0f, qq.y), qq.z);  // 4026e1e0/e4 vsubbc.x.y, vsubbc.x.z
        const float lz = vuAdd(p2.z, p2.w);   // 4026e1e8 vaddbc.z.w vf6,vf8,vf8
        // 4026e1f0..200: w -> 0, xyz *= 2, x += vf0.w
        store(slot70, vec4f{vuAdd(vuMul(lx, 2.0f), 1.0f), vuMul(ly, 2.0f), vuMul(lz, 2.0f), 0.0f});
    }

    // 4026e204..4026e23c -> sp+0x60 (the offset slot, reused): normalize(cross(Xaxis, plane)).
    {
        const vec4f ax = load(slot70);                                    // 4026e204 lqc2 vf5
        const vec4f pl = load(planePtr);                                  // 4026e208 lqc2 vf6
        const vec4f acc = vopmula(ax, pl);                                // 4026e20c vopmula.xyz ACC,vf5,vf6
        vec4f cr = vopmsub(acc, pl, ax);                                  // 4026e210 vopmsub.xyz vf7,vf6,vf5
        cr.w = 0.0f;                                                      // 4026e214 vsub.w vf7,vf7,vf7
        store(slot60, cr);                                                // 4026e218
        const vec4f v = load(slot60);                                     // 4026e21c
        store(slot60, vmove_xyz(v, vmulq(v, vrsqrt(1.0f, dot3(v, v)))));  // 4026e220..3c
    }

    // 4026e244..4026e280 -> sp+0x90: ROW 2 of R(rootQuat), i.e. the Z axis.
    alignas(16) float slot90[4];
    {
        store(slot90, quat_axis_z(load(rootQuat)));  // 4026e244..80
    }

    // 4026e284..4026e290: shortest-arc quaternion from the normalized cross onto the Z axis,
    // with the X axis as the antiparallel fallback rotation axis.
    alignas(16) float slot80[4];
    ::kernel::GetDifferencialQuaternionWithNoRegularize(slot80, slot60, slot90, slot70);  // 4026e28c

    // 4026e294..4026e2c8: slot80 = quat_mul(rootQuat, slot80).  See the VU0 note above for why
    // the ROOT quaternion (vf12, the second operand loaded) is the FIRST argument.
    {
        const vec4f a = load(slot80);    // 4026e298 lqc2 vf11
        const vec4f b = load(rootQuat);  // 4026e294/9c lqc2 vf12
        store(slot80, quat_mul(b, a));   // 4026e2a0..c8
    }

    alignas(16) float slotA0[4];
    {
        store(slotA0, quat_axis_y(load(slot80)));  // 4026e2d0..304
    }

    // 4026e308..4026e348: if the new Y axis points against the surface plane, correct by a
    // half-turn about X.  The dot is xyz only -- 4026e310 builds vf7.x = vf0.x + vf0.w = 1 and
    // the three accumulate steps broadcast that 1 across the .x lane.
    {
        const vec4f yAxis = load(slotA0);   // 4026e308 lqc2 vf5
        const vec4f pl = load(planePtr);    // 4026e30c lqc2 vf6
        const float dot = dot3(yAxis, pl);  // 4026e314..24
        if (dot < 0.0f) {                   // 4026e340 c.olt.s f1,f0 ; 4026e348 bc1f
            alignas(16) float slotB0[4];    // sp+0xB0
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(slotB0, static_cast<int16_t>(-32768),
                                                                 ::XUnitVector);  // 4026e338/3c/50 (a1 = 0x8000)
            const vec4f a = load(slot80);                                         // 4026e34c/5c lqc2 vf11
            const vec4f b = load(slotB0);                                         // 4026e358/60 lqc2 vf12
            store(slot80, quat_mul(b, a));                                        // 4026e364..8c (sqc2 to s1 = sp+0x80)
        }
    }

    SetLayoutClassRootQuaternion(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cc)),
                                 slot80);  // 4026e390/94/98
}

}  // namespace manager
