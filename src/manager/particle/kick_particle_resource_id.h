#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"
#include "../model/sub_link_class_struct.h"

namespace manager {

// Exact port of KickParticleGetResourceId (PREVIEW MANAGER 0x402E1ED0)
// UPGRADED: mods -- KickParticleGetResourceId is hookable
inline uint32_t KickParticleGetResourceId(int particleHandle) {
    AOM_MOD_HOOK(KickParticleGetResourceId, particleHandle);
    const uint32_t field =
        ::kernel::ps2mem::ps2ptr<::manager::SubLinkClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSubLinkClass(particleHandle))))
            ->deleteFuncInfo;
    return *::kernel::ps2mem::ps2ptr<uint32_t>(field);
}

}  // namespace manager
