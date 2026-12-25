#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../player/player_start.h"             // player_start_re::resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../animation/pin_attack_ik_work_node_struct.h"
#include "../animation/col_2bone_attack_ik_param_struct.h"

extern "C" {
int32_t GetMotionResourceFrames(int32_t param);
}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace manager {
int32_t GetJudgeVolumeClassObjectGroupById(uint8_t* vol, int id);

int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                 const float* position);
}  // namespace manager

namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
}  // namespace kernel

// getCollisionAttrBit46 — GAMECORE 0x401360C8, ported at player/volume_clipped_target_pos.h (global scope).
// It is the t3 (record) callback this file's call site installs; declared rather than
// included so the collision query below names the real body instead of a raw address.
uint64_t getCollisionAttrBit46(int32_t collResult);

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}

namespace gamecore {

// Exact port of spatialTargetTransform (RETAIL GAMECORE 0x40139B08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40134610 -- character class offsets
// UPGRADED: mods -- spatialTargetTransform is hookable
inline void spatialTargetTransform(const vu0::vec4f* nodeQuat, vu0::vec4f* ioTargetPos, uint32_t* ikCtrlWords) {
    AOM_MOD_HOOK(spatialTargetTransform, nodeQuat, ioTargetPos, ikCtrlWords);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = ikCtrlWords[6];
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const uint32_t refBase = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const uint32_t offsetStack = (refBase != 0 && refBase != static_cast<uint32_t>(gamecore::DldSysUndefSymbol))
                                     ? ps2ptr<::kernel::SheetHeader>(refBase)->dataAdrs +
                                           tag.index() * ps2ptr<::kernel::SheetHeader>(refBase)->type->recordSize
                                     : 0u;

    // Phase 2: State lookup and config entry
    uint32_t objId = ikCtrlWords[0];
    ::manager::CharacterClass* statePtr =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));

    uint8_t* configEntry = nullptr;
    const uint32_t pinAttackIk = player_start_re::resolveImport("CharIkTypeDef_PINATTACKIK");           // 401346c8/cc
    if (pinAttackIk != 0) {                                                                             // 401346d0
        if (statePtr->workModuleDefs[1] == static_cast<int32_t>(player_start_re::rd32(pinAttackIk))) {  // 401346d8/dc
            uint8_t* baseEntry =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(statePtr->workModules[1]));
            uint32_t entryMask = ikCtrlWords[5] & ~::manager::kMotionOptionNode;
            configEntry = baseEntry + (entryMask * 64);
        }
    }

    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(const_cast<vu0::vec4f*>(nodeQuat)),
                                                   reinterpret_cast<float*>(const_cast<vu0::vec4f*>(ioTargetPos)),
                                                   static_cast<int>(objId), static_cast<int32_t>(ikCtrlWords[5]), 1);

    if (configEntry == nullptr)
        return;

    uint8_t* const ikMatrix = reinterpret_cast<uint8_t*>(ikCtrlWords) + 0x70;
    ::gamecore::PinAttackIkWorkNode* const node = reinterpret_cast<::gamecore::PinAttackIkWorkNode*>(configEntry);
    uint8_t* const footVelBytes = reinterpret_cast<uint8_t*>(node->footVel);
    ::manager::CharacterClass* const objChara =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));  // 40134720

    // 40134734..7a4 (sp+16): inverse of the row matrix at ikMatrix -- 3x3 transposed (pextlw/pcpyld, vf0 as
    // the 4th row), translation -row3 through it, w forced to 1.
    vec4f inv[4];
    {
        const vec4f m0 = load(ikMatrix), m1 = load(ikMatrix + 0x10), m2 = load(ikMatrix + 0x20);
        vec4f negT = vmulbc_xyz_x(load(ikMatrix + 0x30), vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        inv[0] = {m0.x, m1.x, m2.x, VF00.x};
        inv[1] = {m0.y, m1.y, m2.y, VF00.y};
        inv[2] = {m0.z, m1.z, m2.z, VF00.z};
        inv[3] = mat4_mul_vec4(inv[0], inv[1], inv[2], VF00, negT);
        inv[3].w = vsub(inv[3], inv[3]).w;
        inv[3].w = vadd(inv[3], VF00).w;
    }

    const vec4f transformedPos =
        mat4_mul_vec4(load(ikMatrix), load(ikMatrix + 0x10), load(ikMatrix + 0x20), load(ikMatrix + 0x30),
                      load(ioTargetPos));  // sp+96, 401347b0..7d4

    alignas(16) float target[4];  // sp+224
    target[0] = ps2ptr<::gamecore::Col2BoneAttackIKParam>(offsetStack)->targetOffset[0];
    target[1] = ps2ptr<::gamecore::Col2BoneAttackIKParam>(offsetStack)->targetOffset[1];
    target[2] = ps2ptr<::gamecore::Col2BoneAttackIKParam>(offsetStack)->targetOffset[2];
    target[3] = 0.0f;                         // 401347f0 sw zero,236(sp)
    const vec4f offsetTarget = load(target);  // sp+208

    // UNRECOVERABLE: sp+240 is written only by the judge-volume walk, so on the searchFlag < 0 path the
    // collision query below reads an unwritten stack quadword as its start point. Choice: zero, the host
    // stack having no PS2 contents to reproduce.
    alignas(16) uint8_t judgeRec[96] = {};                                     // sp+240
    alignas(16) uint8_t judgeTmp[96];                                          // sp+336
    alignas(16) float nearest[4];                                              // sp+432
    uint8_t* const fallbackSrc = reinterpret_cast<uint8_t*>(node->targetPos);  // s2
    const int32_t searchFlag = node->judgeVolumeId;
    if (searchFlag < 0) {
        store(target, load(fallbackSrc));  // 40134814/1c
    } else {
        float minDist = 0.0f;  // f20
        bool first = true;     // s7
        int32_t elemData = 0;  // s6
        int32_t elem = ::kernel::isysGroupForFirst(::manager::GetJudgeVolumeClassObjectGroupById(
            objChara->judgeVolumeClass, searchFlag));  // 40134824 / 40134834
        while (elem != 0) {
            elemData = elem;  // the host walk returns the object where 401348ec loads it from the node
            if (::manager::ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(
                    reinterpret_cast<int32_t*>(judgeTmp), elemData, reinterpret_cast<const float*>(fallbackSrc)) != 0) {
                store(target, load(fallbackSrc));     // 40134904/10
                std::memcpy(judgeRec, judgeTmp, 96);  // 40134918..44
                break;
            }
            const float dist =
                ::manager::ClipJudgeVolumeInfo(nearest, judgeTmp, reinterpret_cast<const float*>(fallbackSrc));
            bool take = false;
            if (first) {
                first = false;
                take = true;
            } else if (dist < minDist) {  // 40134870 c.olt.s f0,f20
                take = true;
            }
            if (take) {
                minDist = dist;
                store(target, load(nearest));         // 40134888/94
                std::memcpy(judgeRec, judgeTmp, 96);  // 401348a0..cc
            }
            elem = ::kernel::isysGroupForNext(elem);  // 401348d8
        }
        if (elemData != 0) {
            ::kernel::isysGroupForExit(elemData);  // 40134954
        }
    }

    if (node->clipToCollision != 0) {  // 4013495c
        const int32_t colParam = objChara->characterTypeGroups + static_cast<int32_t>(objChara->characterType) * 4;
        alignas(16) uint8_t rayBuf[0x50];  // sp+448
        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(rayBuf), reinterpret_cast<float*>(judgeRec), target, colParam, nullptr, nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&::getCollisionAttrBit46),
            nullptr);  // 40134998
        if (hit != 0) {
            store(target, load(rayBuf + 0x40));  // 401349a4/a8
        }
    }

    // 401349b4..a68: offset rotated by the quaternion rows, plus the target
    vec4f r0, r1, r2;
    quat_matrix_rows(load(nodeQuat), r0, r1, r2);
    const vec4f aimLocal = vadd_xyz(load(target), mat4_mul_vec4(r0, r1, r2, VF00, offsetTarget));  // sp+128
    const vec4f aim = mat4_mul_vec4(load(ikMatrix), load(ikMatrix + 0x10), load(ikMatrix + 0x20), load(ikMatrix + 0x30),
                                    aimLocal);  // sp+80
    const vec4f entryTransformed =
        mat4_mul_vec4(load(ikMatrix), load(ikMatrix + 0x10), load(ikMatrix + 0x20), load(ikMatrix + 0x30),
                      load(configEntry));  // sp+112

    const int32_t frames = ::manager::GetMotionResourceFrames(
        static_cast<int32_t>(objChara->animation.curAnimation.addr) +
        static_cast<int32_t>(offsetof(::manager::MotionKind, resource50)));  // 40134acc
    const float scale = gcGlobal()->animeDelta;                              // 40134afc
    const float t = ::vu0::ps2_div(ps2_fsub(static_cast<float>(frames), objChara->animation.animationFrame),
                                   ps2_fmul(objChara->motionFrameStep, 30.0f));  // 40134b0c div.s

    vec4f moved = vadd_xyz(entryTransformed, vmulbc_xyz_x(load(footVelBytes), qmtc2(t)));  // sp+336, 40134b14..34
    moved.y = aim.y;                                                                       // 40134b44
    vec4f d = vmove_xyz(aim, vsub(aim, moved));                                            // sp+368, 40134b50
    float len = ps2_sqrtf(ps2_fadd(ps2_fmul(d.x, d.x), ps2_fmul(d.z, d.z)));               // 40134b58..70
    d.y = 0.0f;                                                                            // 40134b64
    const float maxLen = ps2ptr<::gamecore::Col2BoneAttackIKParam>(offsetStack)->maxStepLen;
    if (!(len <= maxLen)) {  // 40134b7c c.ole.s; bc1fl takes the mov.s only when the test fails
        len = maxLen;
    }
    d = vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d))));  // 40134b88..a8
    d = vmulbc_xyz_x(d, qmtc2(len));                         // 40134bb8
    d = vmulbc_xyz_x(d, qmtc2(scale));                       // 40134bcc

    {
        float* const acc = reinterpret_cast<float*>(footVelBytes);
        const float ax = acc[0];
        node->footVel[1] = 0.0f;     // 40134be4
        acc[0] = ps2_fadd(ax, d.x);  // 40134bf0
        const float az = acc[2];
        node->footVel[3] = 0.0f;     // 40134bf8
        acc[2] = ps2_fadd(az, d.z);  // 40134c00
    }
    const vec4f accScaled = vmulbc_x(load(footVelBytes), qmtc2(gcGlobal()->animeDelta));  // 40134c14

    const vec4f finalPos = {ps2_fadd(entryTransformed.x, accScaled.x), transformedPos.y,
                            ps2_fadd(entryTransformed.z, accScaled.z), 1.0f};     // sp+80, 40134c1c..50
    store(ioTargetPos, mat4_mul_vec4(inv[0], inv[1], inv[2], inv[3], finalPos));  // 40134c58..7c
    store(configEntry, load(ioTargetPos));                                        // 40134c80/84

    const float linkVal = ps2ptr<::gamecore::Col2BoneAttackIKParam>(offsetStack)->blendTime;  // 40134c8c
    node->blendTime = linkVal;
    node->blendTimer = linkVal;
}

}  // namespace gamecore
