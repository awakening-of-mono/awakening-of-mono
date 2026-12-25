#pragma once

// Forward declarations for updateLWSTriggerGeo and kickLWS
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* addr1,
                                    void* addr2);
bool CheckLegalCollisionGP(
    const ::manager::GeometryPointer* collDB);
uint32_t rand();                                // canonical: util/libc_compat.h:20 -- 64-bit LCG, upper 31 bits
void setFadeColor(int32_t mode);                // canonical: manager/render/camera_blur_params.h:196
void* CreateScriptAnimationSequence(uint8_t* structPtr);
const float* GetGeometryPointerSurfacePlane(
    ::manager::GeometryPointer* obj);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* obj);  // Get matrix from layout
int32_t PlayScriptAnimationSequence(int32_t lwsObj, int32_t flags, int32_t a2,
                                    int32_t a3);  // Returns -1; disasm 0x400d1570

extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData,
                                          int32_t frameIdx);  // canonical: manager/animation/anim_keyframe_decode.h:41
