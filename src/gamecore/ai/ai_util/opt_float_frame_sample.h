#pragma once
#include "ai_util_vector_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "animal_work_struct.h"

namespace manager {
struct CameraContext;
CameraContext* iosgluGetCameraContext();                                                    // 0x40213570
float GetScreenRadius(const CameraContext* ctx, const float* point, float boundingRadius);  // 0x402D9958
uint8_t* get_transform_matrix_set(uint8_t* camObj);                                         // 0x402DBA60
uint8_t* get_WVC_matrix(uint8_t* obj);                                                      // 0x402DD560
}  // namespace manager

namespace gamecore {

extern void* get_main_cameraman_camera_obj();  // 0x401C58B8

// Exact port of AI_CheckViewInCameraClipVolume (PREVIEW GAMECORE 0x4018C508):
// UPGRADED: mods -- AI_CheckViewInCameraClipVolume is hookable
inline int32_t AI_CheckViewInCameraClipVolume(void* outQuad, const float* point) {
    AOM_MOD_HOOK(AI_CheckViewInCameraClipVolume, outQuad, point);
    using namespace vu0;

    // 0x4018C51C..0x4018C530: cam -> transform matrix set -> World-View-Clip matrix
    void* cameraObj = get_main_cameraman_camera_obj();
    uint8_t* matrixSet = ::manager::get_transform_matrix_set(static_cast<uint8_t*>(cameraObj));
    uint8_t* wvc = ::manager::get_WVC_matrix(matrixSet);

    // 0x4018C534..0x4018C554: vf10 = WVC * point
    vec4f vf8 = load(point);  // lqc2 vf8,0(s0)
    vec4f vf14 = load(wvc + 0x00);
    vec4f vf15 = load(wvc + 0x10);
    vec4f vf16 = load(wvc + 0x20);
    vec4f vf17 = load(wvc + 0x30);
    vec4f acc = vmulabc_x(vf14, vf8);        // vmulabc.xyzw.x  ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);        // vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);        // vmaddabc.xyzw.z ACC,vf16,vf8
    vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // vmaddbc.xyzw.w  vf10,vf17,vf8

    // 0x4018C558..0x4018C574: 1/w in scalar COP1
    uint8_t slot[16];                                    // the 16 bytes at 0(sp)
    store(slot, vf10);
    float clipW = *reinterpret_cast<float*>(slot + 12);  // clip.w
    float f2 = 1.0f;
    float f0 = ::vu0::ps2_div(f2, clipW);

    // 0x4018C578..0x4018C584: broadcast the reciprocal through vf6.x and scale all lanes.
    // `qmtc2 v0,vf6` moves the whole 128-bit GPR, but only vf6.x is consumed by the .x
    // broadcast that follows, and it holds the bit pattern `mfc1 v0,f0` just produced.
    vec4f vf5 = load(slot);  // lqc2 vf5,0(sp)
    vec4f vf6 = {f0, 0.0f, 0.0f, 0.0f};
    vf5 = vmulbc_x(vf5, vf6);  // vmulbc.xyzw.x vf5,vf5,vf6
    store(slot, vf5);          // sqc2 vf5,0(sp)

    // 0x4018C588..0x4018C594
    f0 = *reinterpret_cast<float*>(slot + 0);  // x/w
    float f3 = -1.0f;
    *reinterpret_cast<float*>(slot + 12) = clipW;  // restore the true w

    // 0x4018C59C `lq v0,0(sp)` + its ALWAYS-RUN delay slot 0x4018C5A4 `sq v0,0(s1)`:
    // the caller's quad is written whatever the tests below decide.
    store(outQuad, load(slot));

    if (!(f3 <= f0))
        return 0;  // c.ole.s f3,f0 ; bc1f -> v0 = 0
    if (!(f0 <= f2))
        return 0;  // c.ole.s f0,f2 ; bc1f -> v0 = 0

    f0 = *reinterpret_cast<float*>(slot + 4);  // lwc1 f0,4(sp)  = y/w
    if (!(f3 <= f0))
        return 0;  // c.ole.s f3,f0 ; bc1f
    if (!(f0 <= f2))
        return 0;  // c.ole.s f0,f2 ; bc1f

    f0 = 0.0f;  // mtc1 zero,f0
    if (f0 < clipW)
        return 1;  // c.olt.s f0,f1 ; bc1t + delay v0 = 1
    return 0;      // 0x4018C5E0 daddu v0,zero,zero
}

// Exact port of AI_OptFloatFrameSample (RETAIL GAMECORE 0x40198558)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018AA60 -- also writes the retail-only byte +0x52B, the inverse of +0x53A
// UPGRADED: mods -- AI_OptFloatFrameSample is hookable
inline int32_t AI_OptFloatFrameSample(int32_t obj, void* out) {
    AOM_MOD_HOOK(AI_OptFloatFrameSample, obj, out);
    ::manager::CharacterClass* charClass = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    uint8_t clipQuad[16];
    const float* point = ::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr);
    int32_t inVolume = AI_CheckViewInCameraClipVolume(clipQuad, point);
    *reinterpret_cast<int32_t*>(out) = inVolume;

    bool pass = false;
    if (inVolume != 0) {
        ::manager::CameraContext* cam = ::manager::iosgluGetCameraContext();
        const float* point2 = ::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr);
        float radius = ::manager::GetScreenRadius(cam, point2, 1.0f);

        float limit = static_cast<AnimalOptimize*>(out)->distance;
        static_cast<AnimalOptimize*>(out)->screenRadius = radius;
        pass = !(radius < limit);
    }

    if (pass) {
        charClass->screenSmall = 0;
        charClass->motionInterpEnable = 1;
        return 1;
    }
    charClass->motionInterpEnable = 0;
    charClass->screenSmall = 1;
    return 0;
}

}  // namespace gamecore
