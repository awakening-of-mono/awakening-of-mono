#pragma once

#include <cstdint>
#include <cmath>

#include "attain_pos_and_motion_property_xz.h"
#include "move_angle_quaternion.h"

// Bring gamecore::getTurnAndPitchFromDir (0x401edf00) into the enclosing (non-namespaced)
// scope so that callers in this TU can use it unqualified.
using gamecore::getTurnAndPitchFromDir;

namespace gamecore {}  // namespace gamecore

