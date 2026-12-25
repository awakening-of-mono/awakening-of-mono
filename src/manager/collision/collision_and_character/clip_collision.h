extern void SetGeometryPointerGlobalState(::manager::GeometryPointer*, const uint32_t*, const uint32_t*);
extern int32_t DeleteTwoWayLink(int32_t);
extern void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
void ForceUnparentLayoutObj(int32_t obj);
#include "../clip_collision_finder.h"         // ClipCollision* finders + char root-dynamics collision
#include "../../math/move_vector_on_wv.h"     // VU0 quaternion/matrix/direction math
#include "../../geometry/layout_obj_count.h"  // layout-object management
