#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../boot/gamecore_data.h"
#include "../math/move_angle_quaternion.h"
#include "nth_parent_node_id.h"
#include "gaze_head_ik_rate_limits.h"
#include "nth_parent_node_world_quat_pos.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/animation/gaze_ik_work_struct.h"
#include "plural_bone_ik_param_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../../manager/character/control_def_rec_struct.h"

namespace gamecore {

extern int32_t DldSysUndefSymbol;

// Exact port of nico_gazeHeadIK4 (RETAIL GAMECORE 0x40226D30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40203F30 -- root quats re-aimed on the body up axis, Exact quat ops
// UPGRADED: mods -- nico_gazeHeadIK4 is hookable
inline void nico_gazeHeadIK4(uint8_t* param) {
    AOM_MOD_HOOK(nico_gazeHeadIK4, param);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    const float& frameStep = gcGlobal()->animeDelta;

    alignas(16) float yDir[4] = {};
    alignas(16) float worldPos[4] = {};
    alignas(16) float targetQuat[4] = {};
    alignas(16) float relQuat[4] = {};
    alignas(16) float bodyQuat[4] = {};
    alignas(16) float worldQuat[4] = {};
    alignas(16) float turnRefQuat[4] = {};
    alignas(16) float ccYAxis[4] = {};
    alignas(16) float layoutYAxis[4] = {};
    alignas(16) float exchWorldQuat[4] = {};
    alignas(16) float exchCcQuat[4] = {};
    alignas(16) float nextWorldPos[4] = {};
    alignas(16) float rootZAxis[4] = {};
    alignas(16) float ccZAxis[4] = {};
    alignas(16) float optionQuat[4] = {};
    alignas(16) float optionPos[4] = {};
    alignas(16) float blendCcQuat[4] = {};
    alignas(16) float restRootZAxis[4] = {};
    alignas(16) float restWorldZAxis[4] = {};
    alignas(16) float worldZAxis[4] = {};
    alignas(16) float restWorldQuat[4] = {};
    alignas(16) float bodyZAxis[4] = {};
    alignas(16) float gzQuatZAxis[4] = {};
    alignas(16) float localYDir[4] = {};
    alignas(16) float negGazeDir[4] = {};
    alignas(16) float toTargetQuat[4] = {};
    alignas(16) float layoutRow0[4] = {};
    alignas(16) float targetZAxis[4] = {};
    alignas(16) float moveQuat[4] = {};
    alignas(16) float prevMoveQuat[4] = {};
    alignas(16) float stepQuat[4] = {};
    alignas(16) float layoutRow1[4] = {};
    alignas(16) float identityCopy[4] = {};
    alignas(16) float snappedZAxis[4] = {};
    alignas(16) float layoutRow2[4] = {};
    alignas(16) float relQuatCopy[4] = {};
    alignas(16) float returnZAxis[4] = {};
    alignas(16) float layoutRow3[4] = {};
    float snappedTurn = {};
    float snappedPitch = {};
    float turnAngle = {};
    float pitchAngle = {};
    vec4f vf4{}, vf5{}, vf6{}, vf7{}, vf8{}, vf9{}, vf10{}, vf11{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
    vec4f vf24{}, vf25{}, vf26{}, vf28{}, vf29{}, acc{};
    float q = 0.0f;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const auto axisY = [&](void* dst, const void* src) {
        vf4 = load(src);
        vf5 = vmul(vf4, vf4);
        vf6 = vmr32(vf4);
        vf7 = vmul(vf6, vf4);
        vf6.z = vaddbc_y(VF00, vf7).z;
        vf6.z = vsubbc_w(vf6, vf7).z;
        vf6.y = vsubbc_x(VF00, vf5).y;
        vf6.y = vsubbc_z(vf6, vf5).y;
        vf6.x = vaddbc_z(vf7, vf7).x;
        vf6.w = vsub(VF00, VF00).w;
        vf5.w = vadd(VF00, VF00).w;
        vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
        vf6.y = vaddbc_w(vf6, VF00).y;
        store(dst, vf6);
    };
    const auto axisZ = [&](void* dst, const void* src) {
        vf4 = load(src);
        vf5 = vmul(vf4, vf4);
        vf6 = vmr32(vf4);
        vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vf8 = vmul(vf6, vf4);
        vf6.z = vsubbc_x(VF00, vf5).z;
        vf6.z = vsubbc_y(vf6, vf5).z;
        vf6.y = vaddbc_w(vf7, vf7).y;
        vf6.x = vsubbc_y(vf8, vf8).x;
        vf6.w = vsub(VF00, VF00).w;
        vf5.w = vadd(VF00, VF00).w;
        vf6 = vmove_xyz(vf6, vmulbc_w(vf6, vf5));
        vf6.z = vaddbc_w(vf6, VF00).z;
        store(dst, vf6);
    };
    const auto normalize = [&](void* p) {
        vf14 = load(p);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        q = vrsqrt(VF00.w, vf15.x);
        vf15 = vmulq(vf14, q);
        store(p, vf15);
    };
    const auto dot4 = [&](const void* a, const void* b) {
        vf14 = load(a);
        vf15 = load(b);
        vf15 = vmul(vf14, vf15);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        return vf15.x;
    };
    const auto qmul = [&](void* dst, const void* first, const void* second) {
        vf11 = load(first);
        vf12 = load(second);
        vf13 = quat_mul(vf12, vf11);
        store(dst, vf13);
    };
    // dot(a, b) < 0 negates b in memory; dst = a * w + b * (1 - w).
    const auto blend = [&](void* dst, const void* a, void* b, float w) {
        const float d = dot4(a, b);
        int32_t dotBits;
        std::memcpy(&dotBits, &d, 4);
        if (dotBits < 0) {
            vf5 = load(b);
            vf6 = qmtc2(-1.0f);
            vf5 = vmulbc_x(vf5, vf6);
            store(b, vf5);
        }
        vf7 = qmtc2(w);
        vf5 = load(a);
        vf6 = load(b);
        vf8.w = vsubbc_x(VF00, vf7).w;
        acc = vmulbc_x(vf5, vf7);
        vf9 = vmaddbc_w(acc, vf6, vf8);
        store(dst, vf9);
    };
    const auto decay = [&](float& gzWeight, float steps) {
        float weight = gzWeight;
        if (0.0f < weight) {
            weight = weight - ps2_div(frameStep, steps);
            gzWeight = weight;
        }
        if (!(0.0f <= weight))
            weight = 0.0f;
        gzWeight = weight;
        return weight;
    };

    const int32_t charObj = static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->characterObj);

    const uint32_t ref1 = reinterpret_cast<::manager::MotIkCtrlWork*>(param)->typeParameterRef;
    const ::kernel::ps2mem::BackRef<void> tag1 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref1);
    const uint32_t base1 = tag1.back() != 0 ? *ps2ptr<uint32_t>(ref1 - tag1.back()) : 0u;
    uint32_t def = 0;
    if (base1 != 0 && base1 != undef)
        def = ps2ptr<::kernel::SheetHeader>(base1)->dataAdrs +
              tag1.index() * ps2ptr<::kernel::SheetHeader>(base1)->type->recordSize;

    const ::kernel::ps2mem::BackRef<void> tag2 = ps2ptr<PluralBoneIKParam2>(def)->subParamRef;
    const uint32_t base2 =
        tag2.back() != 0
            ? *ps2ptr<uint32_t>(def + static_cast<uint32_t>(offsetof(PluralBoneIKParam2, subParamRef)) - tag2.back())
            : 0u;
    uint32_t limits = 0;
    if (base2 != 0 && base2 != undef)
        limits = ps2ptr<::kernel::SheetHeader>(base2)->dataAdrs +
                 tag2.index() * ps2ptr<::kernel::SheetHeader>(base2)->type->recordSize;

    const ::kernel::ps2mem::BackRef<void> tag3 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(def);
    const uint32_t base3 = tag3.back() != 0 ? *ps2ptr<uint32_t>(def - tag3.back()) : 0u;
    uint32_t angleLimits = 0;
    if (base3 != 0 && base3 != undef)
        angleLimits = ps2ptr<::kernel::SheetHeader>(base3)->dataAdrs +
                      tag3.index() * ps2ptr<::kernel::SheetHeader>(base3)->type->recordSize;

    bool snapped = false;
    const uint32_t cc = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    ::manager::LayoutClass* const layout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))));

    const uint32_t gazeWorkAddr = ccObj->workModules[0];
    const int32_t rootNode = reinterpret_cast<::manager::MotIkCtrlWork*>(param)->nodeIndex;
    int32_t active;
    if ((ccObj->animation.curAnimation->motionFlags & 1u) == 0) {
        active = 0;
    } else {
        const int32_t count = ccObj->additionMotionCount;
        uint32_t entry = static_cast<uint32_t>(ccObj->additionMotions);
        active = 1;
        for (int32_t i = 0; i < count;) {
            const uint32_t sub = static_cast<uint32_t>(ps2ptr<::manager::AdditionMotion>(entry)->curAnimation);
            ++i;
            if (sub != 0 && ps2ptr<::manager::AdditionMotion>(entry)->state != ::manager::kAdditionMotionFree &&
                (ps2ptr<::manager::MotionKind>(sub)->motionFlags & 1u) == 0) {
                active = 0;
                break;
            }
            entry += 128u;
        }
    }

    if (gazeWorkAddr == 0 || rootNode < 0 ||
        static_cast<int32_t>(static_cast<uint32_t>(rootNode) & ~::manager::kMotionOptionNode) < 0)
        return;
    ::manager::GazeIKWork* const gz = ps2ptr<::manager::GazeIKWork>(gazeWorkAddr);
    uint8_t* const ccQuat = reinterpret_cast<uint8_t*>(&ccObj->interpRootQuat[0]);

    if (gz->subParam != 0)
        limits = gz->subParam;
    ::manager::GetMotionMatrix(
        static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->matrices),
        static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->quats),
        static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->skeleton),
        static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->localQuats),
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->rootTrans),
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->scale));
    axisY(ccYAxis, ccQuat);
    axisY(layoutYAxis, ps2ptr<uint8_t>(layout->quatPtr.addr));
    ::kernel::GetDifferencialQuaternionWithNoRegularize(turnRefQuat, layoutYAxis, ccYAxis, ::ZUnitVector);
    qmul(turnRefQuat, turnRefQuat, ccQuat);
    normalize(turnRefQuat);
    ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(turnRefQuat),
                                    reinterpret_cast<const uint8_t*>(turnRefQuat));
    uint8_t* const ccBodyQuat = reinterpret_cast<uint8_t*>(&ccObj->gazeRootQuat[0]);
    axisY(yDir, ccBodyQuat);

    const uint32_t def4 = ps2ptr<PluralBoneIKParam2>(def)->depth;
    if (getNthParentNodeWorldQuatAndPos(reinterpret_cast<uint8_t*>(worldQuat), reinterpret_cast<uint8_t*>(worldPos),
                                        static_cast<int32_t>(def4), param) == 0)
        return;
    for (int32_t depth = static_cast<int32_t>(ps2ptr<PluralBoneIKParam2>(def)->depth) - 1; depth >= 0; --depth) {
        const int32_t node = static_cast<int32_t>(getNthParentNodeId(static_cast<uint32_t>(depth), param));
        if (node < 0)
            return;
        const int32_t nodeObj = static_cast<int32_t>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->characterObj);
        ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(exchWorldQuat),
                                        reinterpret_cast<const uint8_t*>(worldQuat));
        axisZ(nextWorldPos, exchWorldQuat);
        if (node <= 0 || (node & ::manager::kMotionOptionNode) == 0) {
            const float* const bone =
                ps2ptr<::manager::SkeletonNode>(
                    ps2ptr<::manager::SkeletonRec>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->skeleton)
                        ->nodes)[static_cast<uint32_t>(node)]
                    .localOffset;
            vf7 = load(bone);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc.w = vmulbc_x(VF00, vf7).w;
            acc.w = vmaddbc_y(acc, VF00, vf7).w;
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            q = vsqrt(vf7.w);
            vf5 = load(nextWorldPos);
            vf6 = qmtc2(q);
            vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
            store(nextWorldPos, vf5);
            const float* const scale =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeObj)))->scale;
            vf5 = load(nextWorldPos);
            vf6 = load(scale);
            vf5 = vmove_xyz(vf5, vmul(vf5, vf6));
            store(nextWorldPos, vf5);
            vf5 = load(nextWorldPos);
            vf6 = load(worldPos);
            vf5 = vmove_xyz(vf5, vadd(vf5, vf6));
            store(nextWorldPos, vf5);
        } else {
            std::memcpy(nextWorldPos, worldPos, 16);
        }
        std::memcpy(worldPos, nextWorldPos, 16);
        worldPos[3] = 1.0f;
        uint8_t* nodeQuat;
        if (node > 0 && (node & ::manager::kMotionOptionNode) != 0) {
            ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(optionQuat, optionPos, ccObj,
                                                                     node & static_cast<int32_t>(0xFFFEFFFFu), 1);
            nodeQuat = reinterpret_cast<uint8_t*>(optionQuat);
        } else {
            nodeQuat = reinterpret_cast<uint8_t*>(
                ps2ptr<::manager::SkeletonNode>(
                    ps2ptr<::manager::SkeletonRec>(reinterpret_cast<::manager::MotIkCtrlWork*>(param)->skeleton)
                        ->nodes)[static_cast<uint32_t>(node)]
                    .baseQuat);
        }
        qmul(worldQuat, worldQuat, nodeQuat);
        normalize(worldQuat);
    }

    uint8_t* const gzRoot = reinterpret_cast<uint8_t*>(gz->rootQuat);
    if (gz->execRootQuat != 0) {
        ::manager::ExchangeLWQuaternion(
            reinterpret_cast<uint8_t*>(exchCcQuat),
            reinterpret_cast<uint8_t*>(&ps2ptr<::manager::CharacterClass>(
                                            reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)))))
                                            ->interpRootQuat[0]));
        axisY(yDir, exchCcQuat);
        if (gz->lastExecRootQuat == 0)
            gz->rootQuatWeight = 1.0f;
        const float weight = decay(gz->rootQuatWeight, ps2ptr<PluralBoneIKSubParam>(limits)->returnSteps);
        if (0.0f < weight) {
            axisZ(rootZAxis, gzRoot);
            ::kernel::GetQuaternionByAxisDirZYExact(reinterpret_cast<float*>(gzRoot), rootZAxis, yDir);
            axisZ(ccZAxis, exchCcQuat);
            ::kernel::GetQuaternionByAxisDirZYExact(exchCcQuat, ccZAxis, yDir);
            std::memcpy(blendCcQuat, exchCcQuat, 16);
            blend(worldQuat, gzRoot, blendCcQuat, gz->rootQuatWeight);
            normalize(worldQuat);
            axisZ(worldZAxis, worldQuat);
            ::kernel::GetQuaternionByAxisDirZYExact(worldQuat, worldZAxis, yDir);
        } else {
            std::memcpy(worldQuat, exchCcQuat, 16);
        }
        gz->lastExecRootQuat = 1;
    } else {
        if (gz->lastExecRootQuat != 0)
            gz->rootQuatWeight = 1.0f;
        const float weight = decay(gz->rootQuatWeight, ps2ptr<PluralBoneIKSubParam>(limits)->returnSteps);
        if (0.0f < weight) {
            axisZ(restRootZAxis, gzRoot);
            ::kernel::GetQuaternionByAxisDirZYExact(reinterpret_cast<float*>(gzRoot), restRootZAxis, yDir);
            axisZ(restWorldZAxis, worldQuat);
            ::kernel::GetQuaternionByAxisDirZYExact(worldQuat, restWorldZAxis, yDir);
            std::memcpy(restWorldQuat, worldQuat, 16);
            blend(worldQuat, gzRoot, restWorldQuat, gz->rootQuatWeight);
            normalize(worldQuat);
        }
        gz->lastExecRootQuat = 0;
        axisZ(worldZAxis, worldQuat);
        ::kernel::GetQuaternionByAxisDirZYExact(worldQuat, worldZAxis, yDir);
    }

    std::memcpy(gzRoot, worldQuat, 16);
    ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(bodyQuat), ccBodyQuat);
    axisZ(bodyZAxis, bodyQuat);
    ::kernel::GetQuaternionByAxisDirZYExact(bodyQuat, bodyZAxis, yDir);
    {
        uint8_t* const layoutQuat = ps2ptr<uint8_t>(layout->quatPtr.addr);
        vf12 = vmove_xyz(vf12, vaddbc_w(VF00, VF00));
        vf11 = load(layoutQuat);
        vf14.w = vmr32(VF00).w;
        vf15.w = vmr32(VF00).w;
        vf16.w = vmr32(VF00).w;
        acc = vmove_xyz(acc, vopmula(vf11, vf12));
        vf11 = vmove_xyz(vf11, vmadd(acc, VF00, VF00));
        vf10 = vmove_xyz(vf10, vmadd(acc, vf11, vf12));
        vf13 = vmove_xyz(vf13, vmul(vf11, vf10));
        acc = vmove_xyz(acc, vopmula(vf11, vf10));
        vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));
        vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));
        acc = vmove_xyz(acc, vopmula(vf13, vf12));
        vf17 = vmove_xyz(vf17, vmadd(acc, vf13, vf12));
        acc = vmove_xyz(acc, vopmula(vf15, vf12));
        vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));
        vf14 = vmove_xyz(vf14, vsub(vf12, vf17));
        {
            const vec4f t = vf14;
            vf17.y = t.y;
            vf17.z = t.z;
        }
        vf14.y = vf16.y;
        vf16.y = vf15.y;
        vf15.y = vf17.y;
        vf14.z = vf15.z;
        vf15.z = vf16.z;
        vf16.z = vf17.z;
        store(layoutRow0, vf14);
        store(layoutRow1, vf15);
        store(layoutRow2, vf16);
    }
    store(layoutRow3, VF00);
    vf24 = load(layoutRow3);
    vf25.x = vsubbc_w(VF00, VF00).x;
    vf28 = vmove_xyz(vf28, vmulbc_x(vf24, vf25));
    vf28.w = vsub(vf28, vf28).w;
    {
        const vec4i t0 = load_i(layoutRow0);
        const vec4i t1 = load_i(layoutRow1);
        const vec4i t2 = load_i(layoutRow2);
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        const vec4i t4 = pextlw(t1, t0);
        const vec4i t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2);
        const vec4i t7 = pextuw(t3, t2);
        const vec4i c0 = pcpyld(t6, t4);
        const vec4i c1 = pcpyud(t4, t6);
        const vec4i c2 = pcpyld(t7, t5);
        std::memcpy(&vf24, &c0, 16);
        std::memcpy(&vf25, &c1, 16);
        std::memcpy(&vf26, &c2, 16);
    }
    acc = vmulbc_x(vf24, vf28);
    acc = vmaddbc_y(acc, vf25, vf28);
    acc = vmaddbc_z(acc, vf26, vf28);
    vf29 = vmaddbc_w(acc, VF00, vf28);
    vf29.w = vsub(vf29, vf29).w;
    vf29.w = vadd(vf29, VF00).w;
    store(layoutRow0, vf24);
    store(layoutRow1, vf25);
    store(layoutRow2, vf26);
    store(layoutRow3, vf29);
    vf8 = load(yDir);
    vf14 = load(layoutRow0);
    vf15 = load(layoutRow1);
    vf16 = load(layoutRow2);
    vf17 = load(layoutRow3);
    acc = vmulbc_x(vf14, vf8);
    acc = vmaddbc_y(acc, vf15, vf8);
    acc = vmaddbc_z(acc, vf16, vf8);
    vf10 = vmaddbc_w(acc, vf17, vf8);
    store(localYDir, vf10);
    const bool facingFront = 0.0f <= localYDir[1];
    uint8_t* const gzQuat = reinterpret_cast<uint8_t*>(gz->gazeQuat);
    axisZ(gzQuatZAxis, gzQuat);
    ::kernel::GetQuaternionByAxisDirZYExact(reinterpret_cast<float*>(gzQuat), gzQuatZAxis, yDir);

    if (gz->exec == 0 || active == 0 || !(gz->returnWeight == 0.0f)) {
        gz->outOfRangeTime = 0.0f;
    } else {
        const int32_t mode = gz->gazeMode;
        if (mode == 1) {
            vf5 = load(gz->gazeDir);
            vf6 = qmtc2(-1.0f);
            vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
            store(negGazeDir, vf5);
            negGazeDir[3] = 1.0f;
            ::kernel::GetQuaternionByAxisDirZYExact(targetQuat, negGazeDir, yDir);
            gz->outOfRangeTime = 0.0f;
            snapped = true;
        } else if (mode == 2) {
            gz->outOfRangeTime = 0.0f;
            snapped = true;
            std::memcpy(targetQuat, worldQuat, 16);
        } else {
            vf5 = load(gz->targetPos);
            vf6 = load(worldPos);
            vf7 = vsub(vf5, vf6);
            store(targetZAxis, vf7);
            vf5 = load(targetZAxis);
            vf7 = vmove_xyz(vf7, vmul(vf5, vf5));
            acc.w = vmulbc_x(VF00, vf7).w;
            acc.w = vmaddbc_y(acc, VF00, vf7).w;
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            q = vrsqrt(VF00.w, vf7.w);
            vf5 = vmove_xyz(vf5, vmulq(vf5, q));
            store(targetZAxis, vf5);
            vf6 = qmtc2(-1.0f);
            vf5 = load(targetZAxis);
            vf5 = vmove_xyz(vf5, vmulbc_x(vf5, vf6));
            store(targetZAxis, vf5);
            ::kernel::GetQuaternionByAxisDirZYExact(targetQuat, targetZAxis, yDir);
            const float turn = ::manager::GetTurnYAngleFromGlobalDir(turnRefQuat, targetZAxis);
            if (std::fabs(turn) <= gz->goingAngle) {
                gz->outOfRangeTime = 0.0f;
                snapped = true;
            } else if (gz->gazeExecuted == 0) {
                gz->outOfRangeTime = 0.0f;
            } else {
                const float held = gz->outOfRangeTime + frameStep;
                gz->outOfRangeTime = held;
                if (!(ps2ptr<PluralBoneIKSubParam>(limits)->holdTime <= held))
                    snapped = true;
            }
        }
    }

    const GazeAddChannelDef* const al = ps2ptr<GazeAddChannelDef>(angleLimits);
    const PluralBoneIKSubParam* const lim = ps2ptr<PluralBoneIKSubParam>(limits);
    uint8_t* const gzDelta = reinterpret_cast<uint8_t*>(gz->localGazeQuat);
    uint8_t* const gzMove = reinterpret_cast<uint8_t*>(gz->moveQuat);
    if (snapped && gz->returnWeight == 0.0f) {
        ::kernel::DivQuaternion(relQuat, reinterpret_cast<const float*>(gzQuat), worldQuat);
        normalize(relQuat);
        constexpr float kSlack = 0x1.028f5cp+0f;  // 0x3F8147AE
        adjustQuaternionYXZForLimit2(relQuat, relQuat, al->limitYNeg * kDegToRad * kSlack,
                                     al->limitYPos * kDegToRad * kSlack, al->limitXNeg * kDegToRad * kSlack,
                                     al->limitXPos * kDegToRad * kSlack);
        qmul(gzQuat, worldQuat, relQuat);
        normalize(gzQuat);
        ::kernel::DivQuaternion(relQuat, targetQuat, worldQuat);
        normalize(relQuat);
        adjustQuaternionYXZForLimit2(
            relQuat, relQuat, al->limitYNeg * kDegToRad * gz->limitRatioY, al->limitYPos * kDegToRad * gz->limitRatioY,
            al->limitXNeg * kDegToRad * gz->limitRatioXNeg, al->limitXPos * kDegToRad * gz->limitRatioXPos);
        qmul(targetQuat, worldQuat, relQuat);
        normalize(targetQuat);
        const float blendRatio = ::manager::getRatioFromInterp(lim->blendRate, frameStep);
        const float cosRange = ::kernel::iosGetCosf(lim->onTargetAngle * kDegToRad);
        ::kernel::DivQuaternion(toTargetQuat, targetQuat, reinterpret_cast<const float*>(gzQuat));
        normalize(toTargetQuat);
        float angle = ::kernel::iosGetACosfExact(toTargetQuat[3]);
        angle = adjustAnglePI(angle + angle);
        ::kernel::SetQuaternionByAxisRotateVExact(toTargetQuat, toTargetQuat, angle);
        normalize(toTargetQuat);
        uint8_t* const identity = reinterpret_cast<uint8_t*>(const_cast<float*>(::IdentityQuaternion));
        const float cosToTarget = dot4(identity, toTargetQuat);
        if (cosToTarget < cosRange || gz->moveLimited != 0) {
            calcMoveQuaternion(lim->blendRate, moveQuat, reinterpret_cast<float*>(identity),
                               reinterpret_cast<float*>(gzMove));
            normalize(moveQuat);
            if (0x1.ffb026p-1f <= dot4(moveQuat, toTargetQuat)) {  // 0x3F7FD813
                store(toTargetQuat, VF00);
                gz->moveLimited = 0;
            } else {
                const float idDotTarget = dot4(identity, toTargetQuat);
                if (dot4(identity, moveQuat) < idDotTarget) {
                    store(toTargetQuat, VF00);
                } else {
                    float frame;
                    std::memcpy(&frame, &::chkTime2Int[0], 4);
                    float doubled = lim->turnSpeed * kDegToRad * frame;
                    doubled = doubled + doubled;
                    if (cosToTarget < ::kernel::iosGetCosf(doubled))
                        GetAdjustQuaternion(lim->turnSpeed * kDegToRad, toTargetQuat, toTargetQuat);
                    else
                        ::kernel::GetLimitationQuaternion(toTargetQuat, toTargetQuat, lim->turnSpeed * kDegToRad);
                }
                gz->moveLimited = 1;
            }
        } else {
            store(toTargetQuat, VF00);
            gz->moveLimited = 0;
        }

        std::memcpy(prevMoveQuat, gzMove, 16);
        blend(gzMove, toTargetQuat, prevMoveQuat, blendRatio);
        normalize(gzMove);
        normalize(gzMove);
        std::memcpy(identityCopy, identity, 16);
        blend(stepQuat, gzMove, identityCopy, frameStep);
        normalize(stepQuat);
        qmul(gzQuat, gzQuat, stepQuat);
        normalize(gzQuat);
        ::kernel::DivQuaternion(reinterpret_cast<float*>(gzDelta), reinterpret_cast<const float*>(gzQuat), worldQuat);
        normalize(gzDelta);
        axisZ(snappedZAxis, gzDelta);
        getTurnAndPitchFromDir(snappedZAxis, &snappedTurn, &snappedPitch);
        applyGazeHeadIkRateLimits(static_cast<int32_t>(cc), param, facingFront, snappedTurn, snappedPitch);
        gz->gazeExecuted = 1;
    } else {
        store(gzMove, VF00);
        gz->moveLimited = 0;
        if (active == 0) {
            store(relQuat, VF00);
            std::memcpy(targetQuat, worldQuat, 16);
        } else {
            ::kernel::DivQuaternion(relQuat, bodyQuat, worldQuat);
            normalize(relQuat);
            adjustQuaternionYXZForLimit2(relQuat, relQuat, al->limitYNeg * kDegToRad * gz->limitRatioY,
                                         al->limitYPos * kDegToRad * gz->limitRatioY,
                                         al->limitXNeg * kDegToRad * gz->limitRatioXNeg,
                                         al->limitXPos * kDegToRad * gz->limitRatioXPos);
            qmul(targetQuat, worldQuat, relQuat);
            normalize(targetQuat);
        }
        if (gz->gazeExecuted != 0 || gz->lastActive != active) {
            const float angle = std::fabs(::kernel::iosGetACosfExact(dot4(relQuat, gzDelta)));
            gz->returnWeight = 1.0f;
            const float steps = ps2_div(angle, lim->turnSpeed * kDegToRad);
            gz->returnSteps = steps;
            if (steps < lim->returnSteps)
                gz->returnSteps = lim->returnSteps;
        }
        bool blended = false;
        if (0.0f < gz->returnWeight) {
            const float steps = gz->returnSteps;
            float weight;
            if (0.0f < steps) {
                gz->returnWeight = gz->returnWeight - ps2_div(frameStep, steps);
            } else {
                gz->returnWeight = 0.0f;
            }
            weight = gz->returnWeight;
            if (!(0.0f <= weight))
                weight = 0.0f;
            gz->returnWeight = weight;
            if (0.0f < weight) {
                std::memcpy(relQuatCopy, relQuat, 16);
                blend(gzDelta, gzDelta, relQuatCopy, weight);
                normalize(gzDelta);
                qmul(gzQuat, worldQuat, gzDelta);
                normalize(gzQuat);
                blended = true;
            }
        }
        if (!blended) {
            std::memcpy(gzDelta, relQuat, 16);
            std::memcpy(gzQuat, targetQuat, 16);
        }
        axisZ(returnZAxis, gzDelta);
        getTurnAndPitchFromDir(returnZAxis, &turnAngle, &pitchAngle);
        applyGazeHeadIkRateLimits(static_cast<int32_t>(cc), param, facingFront, turnAngle, pitchAngle);
        gz->gazeExecuted = 0;
    }
    gz->lastActive = active;
}

}  // namespace gamecore
