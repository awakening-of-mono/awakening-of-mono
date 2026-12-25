#pragma once
#include <cstdint>
#include <cmath>

#include "../../kernel/kernel_decls.h"             // ::kernel::GetQuaternionByAxisDirZY
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../player/weapon/arrow_node_struct.h"

namespace gamecore {

// Exact port of buildMatrixFromDirection (RETAIL GAMECORE 0x40134AB0), unnamed FUN_40134ab0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012FE88 -- (obj, arrow node): the direction is the node's velocity at +0x30, not the layout's
// UPGRADED: mods -- buildMatrixFromDirection is hookable
inline void buildMatrixFromDirection(std::int32_t obj, ArrowNode* node) {
    AOM_MOD_HOOK(buildMatrixFromDirection, obj, node);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const cls =
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));

    alignas(16) float dirBuf[4];
    store(dirBuf, normalize3(load(node->velocity)));
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(ps2ptr<std::uint8_t>(cls->quatPtr.addr)), dirBuf,
                                       ::YUnitVector);

    ::kernel::Mat4* const mat = cls->nodeMatrices2.get();
    vec4f r0, r1, r2;
    quat_matrix_rows(load(ps2ptr<std::uint8_t>(cls->quatPtr.addr)), r0, r1, r2);
    store(mat->m[0], r0);
    store(mat->m[1], r1);
    store(mat->m[2], r2);
    store(mat->m[3], vmove_w(load(ps2ptr<std::uint8_t>(cls->posPtr.addr)), VF00));
}

}  // namespace gamecore
