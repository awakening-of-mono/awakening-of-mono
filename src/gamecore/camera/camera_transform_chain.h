#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace manager {
inline void* GetAnimObjResource(std::uint32_t refPtr);                                                  // 0x402341C8
inline void GetMotionRootIntFrame(std::uintptr_t out, std::uint32_t motionRes, std::int32_t frameIdx);  // 0x402353C0
inline float GetMotionOptionNodeNextSwitchFrameDirectResource(std::uint32_t motion, std::uint32_t optionData,
                                                              std::int32_t nodeId, std::int32_t useStartFrame,
                                                              float frame);  // 0x402344A0
inline int GetMotionDirectResourceNodeQuaternionPosFloatFrame(uint8_t* outQuat, uint8_t* outPos, uint8_t* motionRes,
                                                              uint8_t* nodeStruct, uint32_t flags,
                                                              float frame);                 // 0x40233E30
inline void GetMotionRootFloatFrame(float frameTime, uint64_t out, uint64_t motionHandle);  // 0x402357A0
inline int32_t GetMotionRootDirInfo(float* out, uint8_t* resource, float frame);            // 0x40235990
}  // namespace manager

namespace kernel {
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);  // 0x4000F9D8
inline float GetQuaternionAxisRotInfo(float* axis, const float* q);                                  // 0x40010CA8
}  // namespace kernel

namespace gamecore {
extern int DldSysUndefSymbol;
}  // link/link_globals.cpp

// Exact port of computeCameraTransformChain (RETAIL GAMECORE 0x40137948)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40132818 -- character class +0x570/+0x574; no root dir info resets the quaternion
// UPGRADED: mods -- computeCameraTransformChain is hookable
inline float computeCameraTransformChain(void* outPos, ::manager::MotIkCtrlWork* ikCtrl, void* localPos) {
    AOM_MOD_HOOK(computeCameraTransformChain, outPos, ikCtrl, localPos);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    float* const out = static_cast<float*>(outPos);
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(ikCtrl->characterObj));
    const uint32_t node = ikCtrl->nodeIndex & ~::manager::kMotionOptionNode;
    const uint32_t motA = cc->animation.curAnimation.addr;
    const uint32_t curMotionRes = motA + 0x50u;

    void* res = ::manager::GetAnimObjResource(curMotionRes);
    const float startFrame = cc->animation.animationFrame;
    float frame = ::manager::GetMotionOptionNodeNextSwitchFrameDirectResource(
        ikCtrl->skeleton, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(res)), static_cast<int32_t>(node), 1,
        startFrame);
    if (!(0.0f <= frame))
        return -1.0f;

    const bool wrapped = frame < startFrame;
    const int32_t frames = wrapped ? ::manager::GetMotionResourceFrames(static_cast<int32_t>(curMotionRes)) : 0;

    const uint32_t quatCell = cc->layout.quatPtr.addr;
    const float xzScale = cc->rootScaleRatio;
    uint32_t next = 0;
    {
        const uint32_t tagAddr = motA + 0x64u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(tagAddr);
        const uint32_t head = tag.back() != 0 ? *ps2ptr<uint32_t>(tagAddr - tag.back()) : 0u;
        if (head != 0 && head != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            next = ps2ptr<::kernel::SheetHeader>(head)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(head)->type->recordSize;
    }
    uint32_t rootMotionRes = curMotionRes;
    if (wrapped && next != 0) {
        rootMotionRes = next + 0x50u;
        res = ::manager::GetAnimObjResource(rootMotionRes);
        frame = ::manager::GetMotionOptionNodeNextSwitchFrameDirectResource(
            ikCtrl->skeleton, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(res)), static_cast<int32_t>(node),
            1, frame);
    }

    alignas(16) vec4f nodeQuat, rootPos, m32[4], rootDelta, sp112, sp128, sp144, sp160, sp176, nextStartRoot, m208[4];
    quat_matrix_rows(load(ps2ptr<uint8_t>(quatCell)), m32[0], m32[1], m32[2]);
    m32[3] = VF00;

    const uint32_t posCell = cc->layout.posPtr.addr;
    rootPos = load(ps2ptr<uint8_t>(posCell));
    ::manager::GetMotionDirectResourceNodeQuaternionPosFloatFrame(
        reinterpret_cast<uint8_t*>(&nodeQuat), static_cast<uint8_t*>(outPos), ps2ptr<uint8_t>(ikCtrl->skeleton),
        static_cast<uint8_t*>(res), ikCtrl->nodeIndex, frame);
    ::manager::GetMotionRootFloatFrame(startFrame, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(&sp128)),
                                       curMotionRes);
    ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(&sp144), rootMotionRes, ps2_cvt_w_s(frame));

    if (wrapped) {
        ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(&sp160), curMotionRes, frames);
        ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(&nextStartRoot), rootMotionRes, 0);
        sp176 = vmove_xyz(sp144, vsub(sp144, nextStartRoot));
        sp112 = vadd_xyz(sp160, sp176);
    } else {
        sp112 = sp144;
    }

    rootDelta = vmove_xyz(sp112, vsub(sp112, sp128));
    rootDelta = vmulbc_xyz_x(rootDelta, qmtc2(xzScale));
    rootDelta = mat4_mul_vec4(m32[0], m32[1], m32[2], m32[3], rootDelta);
    rootPos = vadd_xyz(rootPos, rootDelta);

    if (::manager::GetMotionRootDirInfo(reinterpret_cast<float*>(&sp112), ps2ptr<uint8_t>(rootMotionRes), frame) != 0) {
        const float blend = cc->rootTurnScaleRatio;
        if (blend == 1.0f) {
            sp112 = VF00;
        } else {
            const float turnBlendDelta = ps2_fsub(blend, 1.0f);
            const float pi = __builtin_bit_cast(float, 0x40490FDAu);
            float ang = ::kernel::GetQuaternionAxisRotInfo(reinterpret_cast<float*>(&sp144),
                                                           reinterpret_cast<const float*>(&sp112));
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                reinterpret_cast<float*>(&sp128),
                static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(ang, turnBlendDelta), 32768.0f), pi))),
                reinterpret_cast<const float*>(&sp144));
            if (wrapped) {
                ::manager::GetMotionRootDirInfo(reinterpret_cast<float*>(&sp160), ps2ptr<uint8_t>(curMotionRes),
                                                static_cast<float>(frames));
                ang = ::kernel::GetQuaternionAxisRotInfo(reinterpret_cast<float*>(&sp144),
                                                         reinterpret_cast<const float*>(&sp160));
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                    reinterpret_cast<float*>(&sp176),
                    static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(ps2_fmul(ang, turnBlendDelta), 32768.0f), pi))),
                    reinterpret_cast<const float*>(&sp144));
                sp128 = quat_mul(sp176, sp128);
            }
            sp112 = quat_mul(sp128, sp112);
            quat_matrix_rows(sp128, m208[0], m208[1], m208[2]);
            m208[3] = VF00;
            store(out, mat4_mul_vec4(m208[0], m208[1], m208[2], m208[3], load(out)));
        }
    } else {
        sp112 = VF00;
    }

    store(out, vmulbc_xyz_x(load(out), qmtc2(cc->layout.scale[0])));
    m32[3] = rootPos;
    store(out, mat4_mul_vec4(m32[0], m32[1], m32[2], m32[3], load(out)));

    if (localPos != nullptr) {
        sp112 = quat_mul(sp112, load(ps2ptr<uint8_t>(quatCell)));
        vec4f r0, r1, r2;
        quat_matrix_rows(sp112, r0, r1, r2);
        sp128 = mat4_mul_vec4(r0, r1, r2, vmove_w(rootPos, VF00), load(localPos));
        vec4f v = vsub(load(out), sp128);
        v.x = ps2_fmul(v.x, xzScale);  // vmulbc.xz.x
        v.z = ps2_fmul(v.z, xzScale);
        store(out, vadd_xyz(sp128, v));
    }

    const float frameCount = static_cast<float>(cc->animation.curAnimation->frameRate);
    const float base = wrapped ? static_cast<float>(frames) : 0.0f;
    return ps2_div(ps2_fmul(ps2_fsub(ps2_fadd(frame, base), startFrame), 30.0f), frameCount);
}
