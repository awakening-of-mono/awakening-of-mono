#pragma once

#include "../nico/sight_on.h"
#include "../ios/isys_accessors.h"
#include "../../kernel/math/vec.h"
#include "../../kernel/math/ios_math.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/isys_backend.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp (sub-64KB low-RAM shadow for 0x49F0/0x49F4)

#include <cstdint>
#include <cstring>
#include <cmath>
#include <ctime>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {}  // namespace gamecore
namespace manager {
void GAMEUTIL_reset_interp_ratio_cntrl(int32_t* ctrl);
void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration);
}  // namespace manager
namespace gamecore {
inline void GAMEUTIL_get_camera_target_look_at_position(float* lookAtOut, uint32_t targetObj);
extern uint64_t g_swordFlareHitPlaneAttribute;
extern std::int32_t& stageChipCountX;              // Chip grid width
extern std::int32_t& stageChipCountZ;              // Chip grid height
extern float& stageChipSizeX;                     // Chip X size
extern float& stageChipSizeZ;                     // Chip Z size
extern float& stageOriginWorldX;                     // Chip X offset
extern float& stageOriginWorldZ;                     // Chip Z offset
extern std::int32_t& stageAreaCellsX;              // Stage X cell count per block
extern std::int32_t& stageAreaCellsZ;              // Stage Z cell count per block
extern std::int32_t& stageAreaCountX;              // Total stage areas in X (width)
extern std::int32_t& stageAreaCountZ;              // Total stage areas in Z (height)
extern std::int32_t& stageChipTable;              // Stage grid data base address (0x402097F0)
}  // namespace gamecore
