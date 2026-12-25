#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ZUnitVector (KERNEL constant symbol)
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/model/mesh_work_struct.h"

namespace manager {
inline MeshWork* GetMeshClass(int32_t objPtr);  // effects/wind_emitter_dynamic_cast.h
}

namespace manager {
void transMicroCode(int32_t microcodeId);  // MANAGER 0x40290260
}
