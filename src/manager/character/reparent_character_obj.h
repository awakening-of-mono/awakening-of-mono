#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "character_class_struct.h"

namespace manager {

// Exact port of ReparentCharacterObj (RETAIL MANAGER 0x40260AF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025B640 -- EDGEPOINT/EDGEXZ just unparent; no edge collision re-search
// UPGRADED: mods -- ReparentCharacterObj is hookable
inline int ReparentCharacterObj(uint8_t* char_obj) {
    AOM_MOD_HOOK(ReparentCharacterObj, char_obj);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) std::uint8_t clipRec[0x50] = {};
    alignas(16) float yAxis[4] = {};
    alignas(16) float pos60[4] = {};
    alignas(16) float ray70[4] = {};
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float geoYAxis[4] = {};
    alignas(16) float posA0[4] = {};
    alignas(16) float rayB0[4] = {};
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(char_obj));
    ::manager::CharacterClass* const cc = ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    const uint32_t kind = static_cast<const uint32_t>(cc->motRootDyn);

    if (kind == ::manager::MotRootDyn_XZFIT) {
        ::manager::CharacterClass* const c = ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        const int32_t boneEntry =
            static_cast<int32_t>((static_cast<uint32_t>(static_cast<int32_t>(c->characterType)) << 2) +
                                 static_cast<const uint32_t>(c->characterTypeGroups));
        const uint8_t* const pos = ps2ptr<uint8_t>(c->layout.posPtr.addr);
        {  // the quaternion's Y axis, inlined at 0x400AB6AC / 0x400AB76C / 0x400AB938
            const vec4f q = load(ps2ptr<uint8_t>(c->layout.quatPtr.addr));
            vec4f v5 = vmul(q, q);
            vec4f v6 = vmr32(q);
            const vec4f v7 = vmul(v6, q);
            v6.z = vaddbc_y(VF00, v7).z;
            v6.z = vsubbc_w(v6, v7).z;
            v6.y = vsubbc_x(VF00, v5).y;
            v6.y = vsubbc_z(v6, v5).y;
            v6.x = vaddbc_z(v7, v7).x;
            v6.w = vsub(VF00, VF00).w;
            v5.w = vadd(VF00, VF00).w;
            v6 = vmulbc_xyz_w(v6, v5);
            v6.y = vaddbc_w(v6, VF00).y;
            store(yAxis, v6);
            store(yAxis, vmulbc_xyz_x(load(yAxis), qmtc2(1.0f)));
        }
        store(pos60, vadd_xyz(load(pos), load(yAxis)));
        store(ray70, vmove_xyz(load(pos), vsub(load(pos), load(yAxis))));
        if (ClipCollisionDirect(reinterpret_cast<int32_t*>(clipRec), pos60, ray70, boneEntry) != 0) {
            ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(clipRec));
            return 1;
        }
        ForceUnparentLayoutObj(obj);
        return 0;
    }

    if (kind == ::manager::MotRootDyn_EDGEPOINT || kind == ::manager::MotRootDyn_EDGEXZ) {
        ForceUnparentLayoutObj(obj);  // 40260be0
        return 0;
    }

    if (kind == ::manager::MotRootDyn_PARENTPOINTXZFIT) {
        ::manager::CharacterClass* const c = ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        GetGeometryPointerPosition(geometryPointerPos, &c->layout.geometryPointer);
        const int32_t boneEntry =
            static_cast<int32_t>((static_cast<uint32_t>(static_cast<int32_t>(c->characterType)) << 2) +
                                 static_cast<const uint32_t>(c->characterTypeGroups));
        {  // the quaternion's Y axis, inlined at 0x400AB6AC / 0x400AB76C / 0x400AB938
            const vec4f q = load(ps2ptr<uint8_t>(c->layout.quatPtr.addr));
            vec4f v5 = vmul(q, q);
            vec4f v6 = vmr32(q);
            const vec4f v7 = vmul(v6, q);
            v6.z = vaddbc_y(VF00, v7).z;
            v6.z = vsubbc_w(v6, v7).z;
            v6.y = vsubbc_x(VF00, v5).y;
            v6.y = vsubbc_z(v6, v5).y;
            v6.x = vaddbc_z(v7, v7).x;
            v6.w = vsub(VF00, VF00).w;
            v5.w = vadd(VF00, VF00).w;
            v6 = vmulbc_xyz_w(v6, v5);
            v6.y = vaddbc_w(v6, VF00).y;
            store(geoYAxis, v6);
            store(geoYAxis, vmulbc_xyz_x(load(geoYAxis), qmtc2(1.0f)));
        }
        store(posA0, vadd_xyz(load(geometryPointerPos), load(geoYAxis)));
        store(rayB0, vmove_xyz(load(geometryPointerPos), vsub(load(geometryPointerPos), load(geoYAxis))));
        if (ClipCollisionDirect(reinterpret_cast<int32_t*>(clipRec), posA0, rayB0, boneEntry) != 0) {
            ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(clipRec));
            return 1;
        }
        ForceUnparentLayoutObj(obj);
        return 0;
    }

    ForceUnparentLayoutObj(obj);
    return 0;
}

}  // namespace manager
