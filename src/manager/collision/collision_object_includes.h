extern void GetGeometryPointerPosition(float* out,
                                       ::manager::GeometryPointer* geo);  // vector copy/transform at 0x402abc88

extern int32_t transformCollisionPoint(float* outPoint, const int32_t* entry, const float* refParam,
                                       int32_t useCurrent);

int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

#include "judge_volume_object_by_label.h"
#include "init_col_obj_resource.h"
#include "object_manager_work_size.h"
