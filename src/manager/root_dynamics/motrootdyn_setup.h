#pragma once
#include "../geometry/layout_class_struct.h"
#include "../camera/camera_obj_struct.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/libm.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"

namespace manager {

extern ::manager::LayoutClass* get_camera_obj_layout_class(::manager::CameraObj* obj);
extern void CopyGeometryPointer(::manager::GeometryPointer*, ::manager::GeometryPointer*);

}  // namespace manager

#include "../geometry/layout_class_geometry_includes.h"
