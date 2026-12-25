#pragma once
// Namespace-scope declarations of the callees SequenceKickCameraVibration (0x402E1C50,
// camera/camera_vibration_sequence.h) declares at block scope; included early so the
// block-scope externs there bind the later inline definitions.
namespace manager {

extern int32_t boot_camera_lws_animation(float, int32_t, int32_t, int32_t, int32_t, int32_t);  // 0x402DA680

extern int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);  // 0x4028FD20

extern void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                        int64_t infoSize);  // 0x4028FCA8

}  // namespace manager
