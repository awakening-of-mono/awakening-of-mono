#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "nmo_model_header_struct.h"

namespace manager {

// Exact port of modelNameByHeader (RETAIL MANAGER 0x4021E3A0)
// UPGRADED: mods -- modelNameByHeader is hookable
inline int32_t modelNameByHeader(intptr_t header) {
    AOM_MOD_HOOK(modelNameByHeader, header);
    return reinterpret_cast<const ::manager::NmoModelHeader*>(header)->name;
}

}  // namespace manager
