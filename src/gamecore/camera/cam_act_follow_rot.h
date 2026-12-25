#pragma once

#include "camera_decls.h"

namespace gamecore {
struct CameraFollowRot;
void computeCameraVectorRotation(uint8_t* out_vec, ::gamecore::CameraFollowRot* output_struct, uint8_t* matrix,
                                 ::gamecore::CameraControlBlock* camera_struct);

}  // namespace gamecore
