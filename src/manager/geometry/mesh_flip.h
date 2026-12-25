#pragma once
#include "../model/mesh_work_struct.h"

namespace manager {

// Exact port of meshFlip (PREVIEW MANAGER 0x4021E568)
// UPGRADED: mods -- meshFlip is hookable
// A class byte other than '#' makes work 0 (movn), and the toggle then lands in the low-RAM shadow.
inline void meshFlip(int meshObj) {
    AOM_MOD_HOOK(meshFlip, meshObj);
    const uint32_t obj = static_cast<uint32_t>(meshObj);
    const uint32_t work = (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kMeshObject)
                              ? obj + static_cast<uint32_t>(offsetof(::manager::MeshObject, mesh20))
                              : 0u;
    uint32_t* const flip = &::kernel::ps2mem::ps2ptr<::manager::MeshWork>(work)->bufferIndex;
    *flip = (*flip == 0) ? 1 : 0;
}

}  // namespace manager
