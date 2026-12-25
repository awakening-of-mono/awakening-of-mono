#pragma once
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace manager {
struct CameraContext;
CameraContext* iosgluGetCameraContext();                                                    // 0x40213570
float GetScreenRadius(const CameraContext* ctx, const float* point, float boundingRadius);  // 0x402D9958
}  // namespace manager

namespace gamecore {

inline void kiteUpdateAIParamBlocks(::gamecore::KiteMinoWork* work);      // 0x4019A2B0
inline void aiModeChangeSeedRandomTimer(::gamecore::KiteMinoWork* work);  // 0x401997B8
inline void aiComputeMotionParams(::gamecore::KiteMinoWork* aiWork,
                                  const ::gamecore::SmallAnimalAIParam* motionParams);  // 0x40199C50
inline void aiSimplifiedMotionCompute(::gamecore::KiteMinoWork* aiWork,
                                      const ::gamecore::SmallAnimalAIParam* motionParams);  // 0x40199ED8
inline void aiMinoKiteMotionCompute(::gamecore::KiteMinoWork* aiWork,
                                    const ::gamecore::SmallAnimalAIParam* motionParams);  // 0x4019A0C8
inline int32_t AI_CheckViewInCameraClipVolume(void* outQuad, const float* point);         // 0x4018C508

}  // namespace gamecore

inline std::uint32_t workStateDispatch7(std::uintptr_t workAddr);          // 0x401993F8
inline void dispatchStateByTriggerConstant(void* obj);                     // 0x401996A8
inline void computeTargetDirectionScalar(::gamecore::KiteMinoWork* work);  // 0x40199900

namespace gamecore {

inline void AI_GetYRotQuaternion(float* outQuat, const float* dir);  // 0x4018AE70

// Exact port of buildChainedRotationQuaternion (PREVIEW GAMECORE 0x401990A8)
// Name invented: not in the binary
// UPGRADED: mods -- buildChainedRotationQuaternion is hookable
inline int32_t buildChainedRotationQuaternion(int32_t workAddr, float turn, float pitchAngle, float f21) {
    AOM_MOD_HOOK(buildChainedRotationQuaternion, workAddr, turn, pitchAngle, f21);
    using namespace vu0;
    using detail_vu0::bitsToFloat;
    ::gamecore::KiteMinoWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::KiteMinoWork>(static_cast<uint32_t>(workAddr));
    ::manager::LayoutClass* const s5 = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));

    if (turn < -4.0f) {
        turn = -4.0f;
    } else if (4.0f < turn) {
        turn = 4.0f;
    }
    // 4019915c..a4: the bank is the NEGATED turn times pi/4 (0x3F490FDA), clamped to 0x3F8CBE4B.
    const float bankLimit = bitsToFloat(0x3F8CBE4Bu);
    f21 = ::vu0::ps2_fmul(::vu0::ps2_fmul(-turn, bitsToFloat(0x3F490FDAu)), f21);
    if (bankLimit < f21) {
        f21 = bankLimit;
    } else if (f21 < -bankLimit) {
        f21 = -bankLimit;
    }
    float turnDeg = ::vu0::ps2_fmul(::vu0::ps2_fmul(turn, work->editWorkInitData->turnSpeed), gcGlobal()->animeDelta);
    if (turnDeg < -170.0f) {
        turnDeg = -170.0f;
    } else if (170.0f < turnDeg) {
        turnDeg = 170.0f;
    }
    const float pi = bitsToFloat(0x40490FDAu);

    alignas(16) float yaw[4];   // sp+0x00
    alignas(16) float bank[4];  // sp+0x10
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        yaw, static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(turnDeg, 32768.0f), 180.0f))),
        ::YUnitVector);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
        bank, static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(f21, 32768.0f), pi))),
        ::ZUnitVector);

    // Each product below is the 4019xxxx vmul/vopmula block: Hamilton(vf12, vf11).
    alignas(16) float heading[4];  // sp+0x20
    store(heading, quat_mul(load(work->quat), load(yaw)));
    alignas(16) float level[4];  // sp+0x30
    ::gamecore::AI_GetYRotQuaternion(level, heading);

    if (pitchAngle == 0.0f) {
        store(heading, load(bank));
    } else {
        alignas(16) float pitch[4];  // sp+0x40
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
            pitch,
            static_cast<std::int16_t>(::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(pitchAngle, 32768.0f), pi))),
            ::XUnitVector);
        store(heading, quat_mul(load(bank), load(pitch)));
    }
    store(heading, quat_mul(load(heading), load(level)));

    store(work->quat, load(heading));
    store(reinterpret_cast<float*>(static_cast<uintptr_t>(s5->quatPtr.addr)),
          load(heading));  // 401993c0 lw a0,316(s5) / 401993e8 sq v1,0(a0)
    return 1;
}

// Exact port of minoKiteFrameBody (RETAIL GAMECORE 0x401AAC28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019A648 -- character class offsets
// UPGRADED: mods -- minoKiteFrameBody is hookable
// The frame loop of the birds that ride the minotaur colossi. It never returns: the binary has no `jr ra`.
inline void minoKiteFrameBody(std::uint8_t* work) {
    AOM_MOD_HOOK(minoKiteFrameBody, work);
    ::gamecore::KiteMinoWork* const workObj = reinterpret_cast<::gamecore::KiteMinoWork*>(work);
    using namespace vu0;
    using detail_vu0::bitsToFloat;
    const float* const frameDelta = &gcGlobal()->animeDelta;  // gcGlobalVar+0x190

    const std::int32_t self = ::kernel::isysGetThisSubThread();  // s4
    void* const selfp = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self)));

    for (;;) {
        while (1.0f <= *frameDelta) {
            ::nico::scrRunM(1);
        }
        {
            const std::int32_t obj = ::kernel::isysGetThisSubThread();
            void* const objp = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
            ::manager::CharaCtrlResetAllScriptCtrlStatus(objp);
            ::gamecore::SCRCharaTurnDirectInput(static_cast<std::uint8_t*>(objp), 0.0f);
        }
        kiteUpdateAIParamBlocks(workObj);
        ::workStateDispatch7(reinterpret_cast<std::uintptr_t>(work));
        ::dispatchStateByTriggerConstant(work);
        aiModeChangeSeedRandomTimer(workObj);  // a1 = 0 at 4019a730; the body reads only a0

        // 4019a734: jump table 0x4020E5B0 on +0x25C; each arm leaves the script request at +0x26C.
        switch (static_cast<std::uint32_t>(workObj->state)) {
        case kMinoKiteStateWait:
            if (workObj->requestState == kMinoKiteStateTakeoff) {
                workObj->scriptRequest = kMinoKiteRequestJump;
            }
            break;
        case kMinoKiteStateTakeoff: {
            ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
            float delta = *frameDelta;
            if (delta == 0.0f) {
                delta = bitsToFloat(0x3CF5C28Fu);  // 0.03
            }
            const float inv = ::vu0::ps2_div(1.0f, delta);
            store(reinterpret_cast<std::uint8_t*>(&workObj->localVelocity[0]),
                  vmulbc_x(load(cc->motionBasicVelocity), vec4f{inv, 0.0f, 0.0f, 0.0f}));
            workObj->scriptRequest = kMinoKiteRequestFlapWing;
            store(workObj->partnerAvoidOffset, load(::ZeroVector));
            workObj->motionSpeedRatio = 1.0f;
            ::gamecore::AI_UpdateVelocity(0.0f, 1.0f, &workObj->turn);
            break;
        }
        case kMinoKiteStateFly:
            aiComputeMotionParams(workObj, workObj->targetAIParam.get());
            ::gamecore::AI_UpdateVelocity(workObj->targetTurn, 0.5f, &workObj->turn);
            ::computeTargetDirectionScalar(workObj);  // a1 = work+0x160 at 4019a848; the body reads only a0
            workObj->scriptRequest =
                (workObj->requestState == kMinoKiteStateSurf || workObj->requestState == kMinoKiteStateRise)
                    ? kMinoKiteRequestGlide
                    : kMinoKiteRequestFly;
            break;
        case kMinoKiteStateSurf:
            aiSimplifiedMotionCompute(workObj, workObj->targetAIParam.get());
            ::gamecore::AI_UpdateVelocity(workObj->targetTurn, 0.5f, &workObj->turn);
            ::computeTargetDirectionScalar(workObj);
            workObj->scriptRequest =
                (workObj->requestState == kMinoKiteStateFly || workObj->requestState == kMinoKiteStateBossDeath)
                    ? kMinoKiteRequestFly
                    : kMinoKiteRequestGlide;
            break;
        case kMinoKiteStateRise:
            aiMinoKiteMotionCompute(workObj, workObj->targetAIParam.get());
            ::gamecore::AI_UpdateVelocity(workObj->targetTurn, 0.5f, &workObj->turn);
            ::computeTargetDirectionScalar(workObj);
            workObj->scriptRequest =
                (workObj->requestState == kMinoKiteStateFly || workObj->requestState == kMinoKiteStateBossDeath)
                    ? kMinoKiteRequestFly
                    : kMinoKiteRequestGlide;
            break;
        case kMinoKiteStateBossDeath:
        case kMinoKiteStateBossDeathArrived:
            aiComputeMotionParams(workObj, workObj->targetAIParam.get());
            ::gamecore::AI_UpdateVelocity(workObj->targetTurn, 0.5f, &workObj->turn);
            workObj->scriptRequest = kMinoKiteRequestFly;
            break;
        default:
            workObj->scriptRequest = kMinoKiteRequestFly;
            break;
        }

        // 4019a960: jump table 0x4020E5D0 on +0x26C - 7.
        switch (workObj->scriptRequest) {
        case kMinoKiteRequestJump:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRJump",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kMinoKiteRequestFlapWing:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRFlapWing",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kMinoKiteRequestFly:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRFly",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kMinoKiteRequestGlide:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGlide",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        case kMinoKiteRequestStop:
            ::manager::CharaCtrlSetScriptCtrlStatus(
                selfp, ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                                 offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            break;
        default:
            break;
        }

        // 4019a9f4..aa94: off-screen and too-small birds skip their motion update.
        {
            const std::int32_t obj = ::kernel::isysGetThisSubThread();
            ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
            ::manager::LayoutClass* const layout =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            alignas(16) std::uint8_t clip[16];  // sp+0x00
            const std::int32_t inView =
                AI_CheckViewInCameraClipVolume(clip, ::kernel::ps2mem::ps2ptr<const float>(layout->posPtr.addr));
            workObj->optimize.active = inView;
            if (inView == 0) {
                cc->screenSmall = 1;
            } else {
                const float radius =
                    ::manager::GetScreenRadius(::manager::iosgluGetCameraContext(),
                                               ::kernel::ps2mem::ps2ptr<const float>(layout->posPtr.addr), 1.0f);
                cc->screenSmall = radius < 30.0f ? 1 : 0;  // 0x41F00000
            }
            cc->isFar = 1;
            float speed = workObj->motionSpeedRatio;
            const float minSpeed = bitsToFloat(0x3DCCCCCCu);
            if (speed < minSpeed) {
                speed = minSpeed;
            }
            ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(selfp, speed);
        }

        // 4019aa9c..ab18: the wing angle maps +0x2CC from [+0x28, +0x2C] onto [+0x38, +0x3C].
        {
            const ::gamecore::KiteMinoEditWorkInitData* src = workObj->editWorkInitData.get();
            const float lo = src->wingAngleMin, hi = src->wingAngleMax;
            float wing = ::vu0::ps2_div((workObj->forwardSpeedRatio - src->forwardRatioMin) * (hi - lo),
                                        src->forwardRatioMax - src->forwardRatioMin) +
                         lo;
            if (wing < lo) {
                wing = lo;
            }
            if (hi < wing) {
                wing = hi;
            }
            workObj->wingAngle = wing;
            buildChainedRotationQuaternion(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(work)),
                                           (workObj->turn + workObj->partnerAvoidTurn) * wing, workObj->pitch, 2.0f);
        }

        // 4019ab1c..adbc: move by the turned local velocity, clamped, plus the turned basic velocity.
        {
            ::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
            const float* const basicVel = &cc->motionBasicVelocity[0];  // s3
            ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
            vec4f r0, r1, r2;
            quat_matrix_rows(load(workObj->invQuat), r0, r1, r2);                                    // 4019ab48
            const vec4f local = mat4_mul_vec4(r0, r1, r2, VF00, load(workObj->partnerAvoidOffset));  // sp+0x10
            const vec4f base = load(workObj->localVelocity);
            vec4f step = {detail_vu0::vuAdd(base.x, local.x), detail_vu0::vuAdd(base.y, local.y),
                          detail_vu0::vuAdd(base.z, local.z), base.w};  // sp+0x20
            if (step.x < 0.0f ? step.x < -1.0f : 1.0f < step.x) {
                step.x = step.x < 0.0f ? -1.0f : 1.0f;
            }
            if (step.z < 0.0f) {
                step.z = 0.0f;
            }
            if (12.0f < step.z) {  // 0x41400000
                step.z = 12.0f;
            }
            quat_matrix_rows(load(workObj->quat), r0, r1, r2);  // 4019ac74
            step = mat4_mul_vec4(r0, r1, r2, VF00, step);
            quat_matrix_rows(load(workObj->quat), r0, r1, r2);                    // 4019acfc
            const vec4f drift = mat4_mul_vec4(r0, r1, r2, VF00, load(basicVel));  // sp+0x30
            step = vmulbc_x(step, vec4f{*frameDelta, 0.0f, 0.0f, 0.0f});
            step = {detail_vu0::vuAdd(step.x, drift.x), detail_vu0::vuAdd(step.y, drift.y),
                    detail_vu0::vuAdd(step.z, drift.z), step.w};
            float* const p = ::kernel::ps2mem::ps2ptr<float>(layout->posPtr.addr);
            const vec4f cur = load(p);
            store(p, vec4f{detail_vu0::vuAdd(cur.x, step.x), detail_vu0::vuAdd(cur.y, step.y),
                           detail_vu0::vuAdd(cur.z, step.z), cur.w});
        }

        workObj->prevControlMode = workObj->controlMode;
        workObj->prevState = workObj->state;
        workObj->prevRequestState = workObj->requestState;
        workObj->stateTime = workObj->stateTime + *frameDelta;
        workObj->pitchRerollElapsed = workObj->pitchRerollElapsed + *frameDelta;
        workObj->unused_modeElapsed = workObj->unused_modeElapsed + *frameDelta;
        workObj->speedRerollElapsed = workObj->speedRerollElapsed + *frameDelta;
        ::kernel::isysGetThisSubThread();
        ::nico::scrRunM(1);
    }
}

}  // namespace gamecore
