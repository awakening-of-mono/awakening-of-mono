#pragma once

// Forward declarations for external functions called by fittingwithrot
void GetMotionNodeBasePos(float* out, const uint8_t* skelData, const float* matrix, int32_t arg3);
void GetMotionNodeParentBaseQuaternion(float* out, const uint8_t* skelData, const float* matrix, int32_t flags);

void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec,
                             int flag);  // canonical: geometry/layout_class_scale_elem.h:44
