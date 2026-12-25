#pragma once

#include "../../ios/isys_accessors.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptObj);

extern std::int32_t execCondition(uint64_t obj, uint64_t conditionList);
}  // namespace gamecore
