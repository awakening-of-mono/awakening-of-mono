#ifndef AOM_PLAYER_CAMSPACE_OFFSET_BIND_RE_H
#define AOM_PLAYER_CAMSPACE_OFFSET_BIND_RE_H

#include <cstdint>

#include "camera_space_axis.h"
#include "../../manager/math/vu0_using_decls.h"

namespace manager {
inline int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                            int32_t space, const float* axisX, const float* axisY,
                                                            const float* axisZ);
}

#endif  // AOM_PLAYER_CAMSPACE_OFFSET_BIND_RE_H
