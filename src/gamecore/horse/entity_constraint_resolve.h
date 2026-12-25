#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../player/weapon/arrow_thrust.h"      // gamecore::copySubObjectData
#include "../player/weapon/arrow_node_struct.h"

namespace manager {
uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag);
}

// Exact port of resolveEntityConstraint (RETAIL GAMECORE 0x40133FD0), unnamed FUN_40133fd0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012F6A8 -- one layout object at +0x94 follows the hit geometry pointer, set 0.5 back along its Z axis
// UPGRADED: mods -- resolveEntityConstraint is hookable
inline void resolveEntityConstraint(::gamecore::ArrowNode* node) {
    AOM_MOD_HOOK(resolveEntityConstraint, node);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    auto LC = [&](uint32_t obj) { return ::manager::GetLayoutClass(ps2ptr<uint8_t>(obj)); };
    ::manager::GeometryPointer* const geo = &node->geometryPointer;
    ::manager::LayoutClass* const lc0 = LC(node->layoutObj);

    // 40134058..4013421c / 40134234..401343e8: the same block twice, the first also parents the object.
    auto follow = [&](bool parent) {
        ::manager::UpdateLayoutClassPastGeometry(LC(node->layoutObj));
        ::manager::LayoutClass* const lc = LC(node->layoutObj);
        float* const q = lc->quatPtr.get();
        ::manager::GetGeometryPointerQuaternion(q, geo);
        std::memcpy(node->hitGeoQuat, q, 16);
        ::manager::GetGeometryPointerPosition(lc->posPtr.get(), geo);
        store(q, quat_mul(load(node->hitLocalQuat), load(q)));
        {
            const vec4f v = load(q);
            vec4f s = vmul(v, v);
            s.x = vaddbc_y(s, s).x;
            s.x = vaddbc_z(s, s).x;
            s.x = vaddbc_w(s, s).x;
            store(q, vmulq(v, vrsqrt(VF00.w, s.x)));
        }
        // 4013413c: both arms of the weapon-kind test (+0x48 == 5) scale by -0.5.
        const vec4f back = vmulbc_xyz_x(quat_axis_z(load(q)), qmtc2(-0.5f));
        float* const pos = lc->posPtr.get();
        store(pos, vadd_xyz(load(pos), back));
        if (parent)
            ::manager::ParentLayoutObj(static_cast<std::int32_t>(node->layoutObj), geo);

        ::kernel::Mat4* const mat = lc0->nodeMatrices2.get();
        vec4f r0, r1, r2;
        quat_matrix_rows(load(lc0->quatPtr.get()), r0, r1, r2);
        store(mat->m[0], r0);
        store(mat->m[1], r1);
        store(mat->m[2], r2);
        store(mat->m[3], vmove_w(load(lc0->posPtr.get()), VF00));
        ::gamecore::copySubObjectData(node);
    };

    if (node->lws != 0) {
        if (LC(node->lws)->hasGeometryPointer != 0) {
            if (node->lwsEnded != 0) {
                ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<uint8_t>(node->layoutObj), 1);
                const uint32_t lws = node->lws;
                if (lws != 0 && node->lwsEnded == 0)
                    ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(lws));
                node->lws = 0;
                node->lwsEnded = 0;
            }
            follow(true);
            return;
        }
    } else if (LC(node->layoutObj)->hasGeometryPointer != 0) {
        follow(false);
        return;
    }

    // 4013448c: neither moved.
    ::gamecore::processSubObjectPair(node);
    ::gamecore::copySubObjectData(node);
}
