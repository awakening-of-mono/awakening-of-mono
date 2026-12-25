#pragma once
#include "entity_judge_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace gamecore {
float AI_GetVelocity2(float accelA, float accelB, float vel0, float time);
}

// Exact port of applyQuatRotationLerp (PREVIEW GAMECORE 0x4018D798)
// Name invented: not in the binary
// UPGRADED: mods -- applyQuatRotationLerp is hookable
inline void applyQuatRotationLerp(::gamecore::BatWork* obj) {
    AOM_MOD_HOOK(applyQuatRotationLerp, obj);
    using namespace vu0;

    // 4018d7b4 c.ole.s / bc1fl: the turn is applied while +0x1BC <= +0x1B8.
    if (obj->stateTime <= obj->stateDuration) {
        ::manager::LayoutClass* const selfLayout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        const float velResult = ::gamecore::AI_GetVelocity2(obj->turnAccelA, obj->turnAccelB, 0.0f, obj->stateTime);
        const float timeScale = gcGlobal()->animeDelta;  // gcGlobalVar+0x190
        const float turn = ::vu0::ps2_div(::vu0::ps2_fmul(::vu0::ps2_fmul(velResult, timeScale), 32768.0f),
                                          3.1415925f);  // 0x47000000, 0x40490FDA
        alignas(16) float stack_quat[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stack_quat, static_cast<int16_t>(::vu0::ps2_cvt_w_s(turn)),
                                                             &obj->turnAxis[0]);
        float* const target = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(selfLayout->quatPtr.addr));
        store(target, quat_mul(load(target), load(stack_quat)));  // Hamilton(vf12 = target, vf11 = turn)
    }

    // Update angle fields with lerp operations (always executed)
    ::gamecore::BatEditWorkInitData* linked2 = obj->editWorkInitData.get();
    uint8_t* angles = reinterpret_cast<uint8_t*>(&obj->velocity[0]);
    float f12_a = obj->targetVelocity[0];
    float f13_a = linked2->flyAccel;
    ::gamecore::AI_UpdateVelocity(f12_a, f13_a, reinterpret_cast<float*>(angles));

    linked2 = obj->editWorkInitData.get();
    f12_a = obj->targetVelocity[1];
    angles = reinterpret_cast<uint8_t*>(&obj->velocity[1]);
    f13_a = linked2->flyAccel;
    ::gamecore::AI_UpdateVelocity(f12_a, f13_a, reinterpret_cast<float*>(angles));

    linked2 = obj->editWorkInitData.get();
    f12_a = obj->targetVelocity[2];
    angles = reinterpret_cast<uint8_t*>(&obj->velocity[2]);
    f13_a = linked2->flyAccel;
    ::gamecore::AI_UpdateVelocity(f12_a, f13_a, reinterpret_cast<float*>(angles));

    reinterpret_cast<uint32_t&>(obj->turnRate) = 0;  // sw zero, 564(s1)
}

namespace manager {
float ViewIntervalClip(uint32_t charObj, int32_t targetObj, float v);
int64_t ExecScriptLwsOrientClass(float frame, int32_t lwsObj, int32_t cameraObj, float invFrame,
                                 const float* orientVec);
}

// Exact port of __execScrLwsOri (RETAIL GAMECORE 0x401947A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401874F0 -- a negative clip interval falls back to gcGlobalVar+0x190
// UPGRADED: mods -- __execScrLwsOri is hookable
// Executes script LWS orientation calculation.
// Calls ViewIntervalClip with camera object and the gcGlobalVar+0x188 param,
// then divides 1.0 by the result and tail calls ExecScriptLwsOrientClass.
inline void __execScrLwsOri(void* lwsOriObj) {
    AOM_MOD_HOOK(__execScrLwsOri, lwsOriObj);
    void* cameraObj = reinterpret_cast<void*>(::gamecore::get_main_cameraman_camera_obj());
    float param = gcGlobal()->animeTime;

    // charObj/targetObj are EE addresses widened through uint32/int32, matching the canonical signature.
    float result = ::manager::ViewIntervalClip(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lwsOriObj)),
                                               static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraObj)), param);
    if (result < 0.0f)
        result = gcGlobal()->animeDelta;  // 0x401947EC bc1tl

    cameraObj = reinterpret_cast<void*>(::gamecore::get_main_cameraman_camera_obj());
    float invResult = ::vu0::ps2_div(1.0f, result);

    void* offsetPtr = reinterpret_cast<void*>(&gcGlobal()->frameCameraPos[0]);
    ::manager::ExecScriptLwsOrientClass(result, static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsOriObj)),
                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraObj)), invResult,
                                        reinterpret_cast<const float*>(offsetPtr));
}
