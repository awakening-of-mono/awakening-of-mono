#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion, ::ZUnitVector
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_mode_status_struct.h"

inline float getValueInterp(float fromValue, float toValue, float total, float current);  // 0x401EE7E8

namespace manager {
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;  // sect=0 DATA import, link_globals.cpp
inline void GetMotionIntFrame(std::uint32_t out, std::uint32_t motionRes, std::int32_t animState,
                              std::uint32_t count);  // GetMotionIntFrame 0x402351C0
inline void GetCharacterClassBaseQ(float* outQ, const float* motionNodes,
                                   const ::manager::CharacterClass* charClass);  // 0x40241C08
inline void PredictMotionGeometryPotentialWithScaleElem(std::uint8_t* outQuat, std::uint8_t* outPos, std::uint8_t* obj,
                                                        std::uint8_t* motionData, float frameA,
                                                        float frameB);  // 0x40243180
}  // namespace manager

namespace gamecore {

// Exact port of characterUpdateByGuardId (RETAIL GAMECORE 0x40203B70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E4838 -- character class offsets
// UPGRADED: mods -- characterUpdateByGuardId is hookable
inline void characterUpdateByGuardId(std::uint8_t* obj) {
    AOM_MOD_HOOK(characterUpdateByGuardId, obj);
    using namespace vu0;
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(448 + 16 * 0x8000, 0x40);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const stabMtx = sp + 0x10;
    float* const moveVec = reinterpret_cast<float*>(sp + 0x50);
    float* const rayTo = reinterpret_cast<float*>(sp + 0x60);
    std::uint8_t* const sp70 = sp + 0x70;
    std::uint8_t* const sp80 = sp + 0x80;
    float* const baseEuler = reinterpret_cast<float*>(sp + 0x90);
    float& hitPosY = *reinterpret_cast<float*>(sp + 0xb4);
    std::uint8_t* const spC0 = sp + 0xc0;
    std::uint8_t* const spD0 = sp + 0xd0;
    float* const pitchQuat = reinterpret_cast<float*>(sp + 0xe0);
    float* const spF0 = reinterpret_cast<float*>(sp + 0xf0);
    std::uint8_t* const sp100 = sp + 0x100;
    std::uint8_t* const headingMtx = sp + 0x110;
    std::uint8_t* const sp1C0 = sp + 0x1c0;
    std::uint8_t* const nodes = sp1C0;

    constexpr std::int32_t kCollParams = static_cast<std::int32_t>(
        cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossColiGroup));  // gcGlobalVar+0x238
    auto* const gcg = gcGlobal();                                                         // gcGlobalVar

    BirdTmpWork* const tmp = reinterpret_cast<BirdTmpWork*>(obj);
    BirdCtrlWork* const birdCtrl = tmp->birdCtrlWork.get();

    if (::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE !=
        ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr)->curMotionRootDyn) {  // 0x401E4874
        const vec4f v = load(ps2ptr<std::uint8_t>(tmp->base.layoutClass.addr) + 0x30);         // 0x401E4EC8
        birdCtrl->moveSpeed = vu0::vsqrt((v.x * v.x + v.y * v.y) + v.z * v.z);
        return;
    }

    std::uint8_t* const o18 = ps2ptr<std::uint8_t>(tmp->base.layoutClass.addr);  // t0, 0x401E488C

    if (ps2ptr<::manager::AnimationClass>(tmp->base.animationClass.addr)->curAnimation.addr ==
        birdCtrl->landingMotion.addr) {  // 0x401E4888
        std::uint8_t* const s3 = sp70;
        std::memcpy(rayTo, ps2ptr<std::uint8_t>(reinterpret_cast<::manager::LayoutClass*>(o18)->posPtr.addr), 16);
        rayTo[1] = rayTo[1] - (birdCtrl->landingRootFirst[1] + birdCtrl->landingRootFirst[1]);

        float moveYScale = 1.0f;
        if (::manager::ClipCollisionDirect(reinterpret_cast<std::int32_t*>(s3),
                                           ps2ptr<float>(reinterpret_cast<::manager::LayoutClass*>(o18)->posPtr.addr),
                                           rayTo,
                                           kCollParams) != 0) {  // 0x401E48CC
            const float landingY = hitPosY + birdCtrl->landingRootLast[1];
            std::uint8_t* const tgt = ps2ptr<std::uint8_t>(tmp->base.animationClass.addr);
            moveYScale =
                *reinterpret_cast<float*>(
                    ps2ptr<std::uint8_t>(
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr) +
                    4) -
                landingY;
            ::manager::PredictMotionGeometryPotentialWithScaleElem(
                spD0, spC0, ps2ptr<std::uint8_t>(tmp->base.object.addr),
                ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::AnimationClass*>(tgt)->curAnimation.addr),
                reinterpret_cast<const ::manager::AnimationClass*>(tgt)->pastAnimationFrame, -1.0f);
            moveYScale = std::fabs(vu0::vdiv(moveYScale, *reinterpret_cast<float*>(spC0 + 0x4)));  // 0x401E4924/28
        }

        ::kernel::GetStabYRotQuaternion(
            reinterpret_cast<float*>(sp),
            ps2ptr<float>(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr));
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(sp), r0, r1, r2);
            store(stabMtx, r0);
            store(stabMtx + 16, r1);
            store(stabMtx + 32, r2);
            store(stabMtx + 48, VF00);
        }
        std::memcpy(moveVec, ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr)->motionBasicVelocity, 16);
        moveVec[1] = moveVec[1] * moveYScale;
        store(moveVec,
              mat4_mul_vec4(load(stabMtx), load(stabMtx + 16), load(stabMtx + 32), load(stabMtx + 48), load(moveVec)));
        {
            float* const pos = ps2ptr<float>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr);
            store(pos, vadd_xyz(load(pos), load(moveVec)));
        }

        std::uint8_t* const tgt = ps2ptr<std::uint8_t>(tmp->base.animationClass.addr);
        const std::int32_t frame = static_cast<std::int32_t>(
            reinterpret_cast<const ::manager::AnimationClass*>(tgt)->animationFrame);  // cvt.w.s
        const std::int16_t count =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->nbNodes;
        ::manager::GetMotionIntFrame(static_cast<u32>(reinterpret_cast<std::uintptr_t>(nodes)),
                                     reinterpret_cast<const ::manager::AnimationClass*>(tgt)->curAnimation.addr +
                                         offsetof(::manager::MotionKind, resource50),
                                     frame,
                                     static_cast<u32>(static_cast<std::int32_t>(count)));  // 0x401E4A40
        ::manager::GetCharacterClassBaseQ(reinterpret_cast<float*>(s3), reinterpret_cast<const float*>(nodes),
                                          ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr));
        ::kernel::GetEulerYXZFromQuaternion(reinterpret_cast<float*>(sp80), reinterpret_cast<const float*>(sp));
        ::kernel::GetEulerYXZFromQuaternion(baseEuler, reinterpret_cast<const float*>(s3));
        ::kernel::GetQuaternionByEulerYXZ(
            ps2ptr<float>(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr),
            baseEuler[0], *reinterpret_cast<float*>(sp80 + 0x4), 0.0f);
        return;
    }

    std::memcpy(sp70, ps2ptr<std::uint8_t>(reinterpret_cast<::manager::LayoutClass*>(o18)->posPtr.addr),
                16);  // 0x401E4AA8
    *reinterpret_cast<float*>(sp70 + 0x4) = *reinterpret_cast<float*>(sp70 + 0x4) - birdCtrl->landingRootFirst[1];

    std::uint8_t* const s0 = sp100;
    float pitch;
    if (::manager::ClipCollisionDirect(reinterpret_cast<std::int32_t*>(sp80),
                                       ps2ptr<float>(reinterpret_cast<::manager::LayoutClass*>(o18)->posPtr.addr),
                                       reinterpret_cast<float*>(sp70), kCollParams) != 0) {  // 0x401E4AC0
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ps2ptr<std::uint8_t>(tmp->base.object.addr),
            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        pitch = tmp->forwardPitch;  // 0x401E4AE8
    } else {
        pitch = 0.0f;
        if (tmp->forwardPitch < std::fabs(birdCtrl->landingPitchLimit))
            pitch = birdCtrl->landingPitch;  // 0x401E4B00/04
        ::kernel::GetQuaternionByEulerYXZ(pitchQuat, pitch, 0.0f, 0.0f);

        std::memcpy(spF0, birdCtrl->rotQuat, 16);
        const float t = tmp->rollInterpRatio;
        if ((__builtin_bit_cast(u32, dot4(load(pitchQuat), load(spF0))) & 0x80000000u) != 0u)
            store(spF0, vmulbc_x(load(spF0), qmtc2(-1.0f)));
        store(birdCtrl->rotQuat, vmaddbc_w(vmulabc_x(load(pitchQuat), qmtc2(t)), load(spF0), vsubbc_x(VF00, qmtc2(t))));
        {
            const vec4f vf14 = load(birdCtrl->rotQuat);
            store(birdCtrl->rotQuat, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
        }
        {
            const vec4f vf14 = load(birdCtrl->rotQuat);
            store(birdCtrl->rotQuat, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
        }

        std::memcpy(s0, ::IdentityQuaternion, 16);  // 0x401E4BEC
        const float dt = gcg->animeDelta;
        if ((__builtin_bit_cast(u32, dot4(load(birdCtrl->rotQuat), load(s0))) & 0x80000000u) != 0u)
            store(s0, vmulbc_x(load(s0), qmtc2(-1.0f)));
        store(spD0, vmaddbc_w(vmulabc_x(load(birdCtrl->rotQuat), qmtc2(dt)), load(s0), vsubbc_x(VF00, qmtc2(dt))));
        {
            const vec4f vf14 = load(spD0);
            store(spD0, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
        }

        {
            float* const q = ps2ptr<float>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr);
            store(q, quat_mul(load(spD0), load(tmp->orientQuat)));
        }
        const float v = ::getValueInterp(birdCtrl->roll, 0.0f, birdCtrl->rotInterpTime,
                                         gcg->animeDelta);  // 0x401E4CEC
        birdCtrl->roll = v;
        ::kernel::GetQuaternionByEulerYXZ(spF0, 0.0f, 0.0f, -v);
        {
            float* const q = ps2ptr<float>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr);
            store(q, quat_mul(load(spF0), load(q)));
        }
        std::memcpy(birdCtrl->lastQuat,
                    ps2ptr<std::uint8_t>(
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->quatPtr.addr),
                    16);
        pitch = tmp->forwardPitch;
    }

    if (0.0f <= pitch) {  // 0x401E4D60
        const float sn = ::kernel::iosGetSinf(pitch);
        const float newSpeed =
            birdCtrl->moveSpeed + ((-sn * birdCtrl->landingGravityAccel) - tmp->dragAccel) * gcg->animeDelta;
        birdCtrl->moveSpeed = newSpeed;
        if (newSpeed < 0.0f) {
            birdCtrl->moveSpeed = 0.0f;
        } else if (birdCtrl->landingSpeed < newSpeed) {
            birdCtrl->moveSpeed = birdCtrl->landingSpeed;
        }
    }

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(birdCtrl->lastQuat), r0, r1, r2);
        store(headingMtx, r0);
        store(headingMtx + 16, r1);
        store(headingMtx + 32, r2);
        store(headingMtx + 48, VF00);
    }
    const float k = birdCtrl->moveSpeed * gcg->animeDelta;
    const vec4f z = load(::ZUnitVector);  // 0x401E4E58
    store(s0, {z.x * k, z.y * k, z.z * k, z.w});
    store(s0, mat4_mul_vec4(load(headingMtx), load(headingMtx + 16), load(headingMtx + 32), load(headingMtx + 48),
                            load(s0)));
    {
        float* const pos =
            ps2ptr<float>(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(tmp->base.layoutClass.addr)->posPtr.addr);
        store(pos, vadd_xyz(load(pos), load(s0)));
    }
}

}  // namespace gamecore
