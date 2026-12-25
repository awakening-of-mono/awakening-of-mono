#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"

namespace manager {
namespace vu0_ports {

using ::vu0::vec4f;
using ::vu0::load;
using ::vu0::store;
using ::vu0::vadd_xyz;
using ::vu0::vmulbc_xyz_x;

}  // namespace vu0_ports
}  // namespace manager
