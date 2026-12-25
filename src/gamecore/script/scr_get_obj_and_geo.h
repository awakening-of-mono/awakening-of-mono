#pragma once
#include "../../kernel/isys/isys_obj_struct.h"
#include "../nico/nico_script_funcs_decls.h"
#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Exact port of SCRGetFirstObj (PREVIEW GAMECORE 0x4013C3A0):
// UPGRADED: mods -- SCRGetFirstObj is hookable
inline uint64_t SCRGetFirstObj(uint32_t listAddr) {
    AOM_MOD_HOOK(SCRGetFirstObj, listAddr);
    extern uint64_t GAMEUTIL_get_first_obj(uint32_t listAddr);
    return GAMEUTIL_get_first_obj(listAddr);
}

// Exact port of SCRGetTargetObjXZDirOnMyCtrlGeo (RETAIL GAMECORE 0x40142260)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C570 -- character class offsets
// UPGRADED: mods -- SCRGetTargetObjXZDirOnMyCtrlGeo is hookable
inline void SCRGetTargetObjXZDirOnMyCtrlGeo(float* outDir, uint32_t myObjId, uint32_t targetObjId) {
    AOM_MOD_HOOK(SCRGetTargetObjXZDirOnMyCtrlGeo, outDir, myObjId, targetObjId);
    using namespace vu0;

    // GetLayoutClass and GetCharacterClass declared at namespace scope above.

    // Get geometry for both objects
    ::manager::LayoutClass* targetGeom = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<intptr_t>(targetObjId))));
    // lw s1,308(v0) - load the POINTER from geom+0x134, then lqc2 vf5,0(s1) - dereference it
    vec4f* s1_targetPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(targetGeom->posPtr.addr));  // +308

    ::manager::CharacterClass* myGeom = ::manager::GetCharacterClass(
        reinterpret_cast<uint8_t*>(reinterpret_cast<void*>(static_cast<uintptr_t>(myObjId))));
    // lw v1,308(v0) - load the POINTER from geom+0x134, then lqc2 vf6,0(v1) - dereference it
    vec4f* myPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(myGeom->layout.posPtr.addr));  // +308

    // VU0: Compute direction vector (target - my)
    vec4f vf5_targetPos = load(s1_targetPos);
    vec4f vf6_myPos = load(myPos);
    vec4f vf7_dir = vsub(vf5_targetPos, vf6_myPos);
    store(outDir, vf7_dir);

    // Rows of the class quaternion (sp+16), row 3 = vf0; then
    // inverts it in place -- 3x3 transposed (pextlw/pcpyld), translation -row3 through it, w forced to 1.
    vec4f r0, r1, r2;
    quat_matrix_rows(load(myGeom->rootQuaternion), r0, r1, r2);
    vec4f negT = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));
    negT.w = vsub(negT, negT).w;
    const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
    inv3.w = vsub(inv3, inv3).w;
    inv3.w = vadd(inv3, VF00).w;

    store(outDir, mat4_mul_vec4(inv0, inv1, inv2, inv3, load(outDir)));  // 4013c6ac..d0
    *reinterpret_cast<uint32_t*>(outDir + 1) = 0;                        // 4013c6d4

    vec4f v = load(outDir);
    const float invLen = ps2_div(1.0f, vsqrt(dot3(v, v)));  // 4013c6d8..70c
    store(outDir, vmulbc_xyz_x(v, qmtc2(invLen)));          // 4013c714..720
}

// Exact port of SCRGetGetGeometryPointerLegalParentObj (PREVIEW GAMECORE 0x4013D540):
// UPGRADED: mods -- SCRGetGetGeometryPointerLegalParentObj is hookable
inline int SCRGetGetGeometryPointerLegalParentObj(::manager::GeometryPointer* geometry) {
    AOM_MOD_HOOK(SCRGetGetGeometryPointerLegalParentObj, geometry);
    std::int32_t obj = ::manager::GetGeometryPointerObject(geometry);
    std::int32_t legalObj = obj;
    if (obj != 0) {
        if (static_cast<char>(
                ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(static_cast<int>(obj)))->type) !=
            '\n') {
            return static_cast<int>(obj);
        }
        ::manager::LayoutClass* layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<intptr_t>(obj))))));
        if (layout->hasGeometryPointer != 0) {
            legalObj = ::manager::GetGeometryPointerObject(&layout->geometryPointer);
            // 4013d590 `lbu v1,8(a0)` has no null test -- unlike the first fetch at 4013d558,
            // which the binary does guard with `beq s0,zero`. A parent link that resolves to 0
            // reads low RAM here, so neither 13 nor 22 matches and the original object is kept.
            char parentType = static_cast<char>(
                ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(static_cast<int>(legalObj)))->type);
            if ((parentType != '\r') && (parentType != '\x16')) {
                return static_cast<int>(obj);
            }
        }
    }
    return static_cast<int>(legalObj);
}
}  // namespace gamecore
