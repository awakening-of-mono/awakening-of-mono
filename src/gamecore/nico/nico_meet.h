#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/kernel_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "buries_param_struct.h"

namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
::manager::AnimationClass* GetAnimationClass(uint8_t* obj);
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
void GetMotionMatrixOfTargetFromParent(float* outMatrices, float* outQuats, int32_t skelInfo, const float* quatArray,
                                       const float* rootPos, const float* globalScale, uint32_t targetNode);
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
int64_t ClipCollisionDirectCallBackDoubleSide(int32_t* out, float* pos, float* ray, int32_t params, int32_t dbConfig,
                                              int32_t (*filterCb)(void*, void*),
                                              int32_t (*preCb)(void*, void*, void*, void*, float),
                                              int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                              void* userArg);
inline int32_t isCollisionClassNotDefault(void* collResult, void* userArg);  // GAMECORE 0x40203978
}  // namespace manager

namespace gamecore {
extern int32_t DldSysUndefSymbol;

// Exact port of nico_Meet2Main (RETAIL GAMECORE 0x40225F88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40203170 -- the probe filter follows param+0x14 (gcGlobalVar+0x264 / +0x238), the turn limit converts by one multiply with 0x3C8EFA35; character class offsets
// UPGRADED: mods -- nico_Meet2Main is hookable
inline void nico_Meet2Main(uint32_t* work) {
    AOM_MOD_HOOK(nico_Meet2Main, work);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t obj = work[0];

    // s6 is never null-tested: an unresolved reference reads page 0.
    uint32_t param = 0;
    {
        const uint32_t ref = work[6];
        const uint32_t tag = *ps2ptr<uint32_t>(ref);
        const uint32_t lo = tag & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = lo != 0 ? *ps2ptr<uint32_t>(ref - lo) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            param = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const ::gamecore::BuriesParam* const prm = ps2ptr<const ::gamecore::BuriesParam>(param);

    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(obj))));
    const uint32_t table = cc->workModules[3];
    ::manager::AnimationClass* const anim = ps2ptr<::manager::AnimationClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(ps2ptr<uint8_t>(obj))));  // sp+0x170
    const uint32_t node = work[5];
    uint8_t* const entry = ps2ptr<uint8_t>(*ps2ptr<uint32_t>(table) + (node << 5));
    float* const ef = reinterpret_cast<float*>(entry);
    uint32_t* const ew = reinterpret_cast<uint32_t*>(entry);
    const uint32_t node64 = node << 6;
    const uint32_t toolNode = static_cast<uint32_t>(
        ps2ptr<::manager::SkeletonNode>(node64 + ps2ptr<::manager::SkeletonRec>(work[4])->nodes)->parent);  // sp+0x174
    const float dt = gcGlobal()->animeDelta;                                                        // gcGlobalVar+0x190

    bool blending = false;
    if (0.0f < ef[6]) {
        if (0.0f < prm->blendOutTime)
            ef[6] = ps2_fsub(ef[6], ps2_div(dt, prm->blendOutTime));
        else
            ef[6] = 0.0f;
        if (!(0.0f <= ef[6]))
            ef[6] = 0.0f;
        blending = 0.0f < ef[6];
    }

    const uint32_t q16 = node << 4;
    alignas(16) float blendEuler[4];
    alignas(16) float nodePos[4];
    if (blending) {
        ::kernel::GetEulerYXZFromQuaternion(blendEuler, ps2ptr<const float>(work[1] + q16));
        const float t = ef[6];
        ::kernel::GetQuaternionByEulerYXZ(ps2ptr<float>(work[1] + q16),
                                          ps2_fadd(ps2_fmul(ef[0], t), ps2_fmul(blendEuler[0], ps2_fsub(1.0f, t))),
                                          blendEuler[1], blendEuler[2]);
    }

    ::manager::GetMotionMatrixOfTargetFromParent(
        ps2ptr<float>(work[2]), ps2ptr<float>(work[3]), static_cast<int32_t>(work[4]), ps2ptr<const float>(work[1]),
        ps2ptr<const float>(work[0x2d]), ps2ptr<const float>(work[0x2e]), toolNode);
    ::manager::GetMotionMatrixOfTargetFromParent(
        ps2ptr<float>(work[2]), ps2ptr<float>(work[3]), static_cast<int32_t>(work[4]), ps2ptr<const float>(work[1]),
        ps2ptr<const float>(work[0x2d]), ps2ptr<const float>(work[0x2e]), node);

    if (ew[4] == 0) {
        ew[4] = 1;
    } else {
        alignas(16) float yAxis[4], toolQuat[4], tipPos[4], nodeQuat[4], tipOffset[4], toolPos[4], rayTo[4], rayFrom[4];
        alignas(16) uint8_t clipRecord[0x50];
        alignas(16) float hitOffset[4], localTipDir[4], invToolMtx[16], diffQuat[4], localYAxis[4], curEuler[4],
            targetEuler[4];

        ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos, ps2ptr<uint8_t>(obj), static_cast<int32_t>(node), 0);
        store(tipOffset, quat_axis_z(load(nodeQuat)));
        store(yAxis, quat_axis_y(load(nodeQuat)));

        {
            const uint32_t nodes = ps2ptr<::manager::SkeletonRec>(work[4])->nodes;
            const uint32_t own = node64 + nodes;
            const int32_t link = ps2ptr<::manager::SkeletonNode>(own)->firstChild;
            const ::manager::SkeletonNode* const seg =
                link < 0 ? ps2ptr<::manager::SkeletonNode>(own)
                         : ps2ptr<::manager::SkeletonNode>((static_cast<uint32_t>(link) << 6) + nodes);
            const vec4f v = load(seg->localOffset);
            store(tipOffset, vmulbc_xyz_x(load(tipOffset), qmtc2(vsqrt(dot3(v, v)))));
        }

        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(obj));
        store(tipOffset, vmove_xyz(load(tipOffset), vmul(load(tipOffset), load(lc->scale))));
        const float reach = vsqrt(dot3(load(tipOffset), load(tipOffset)));  // f21
        store(tipPos, vadd_xyz(load(tipOffset), load(nodePos)));
        tipPos[3] = 1.0f;

        // toolPos reuses sp+0x60 and is never read.
        ::manager::GetMotionNodeQuaternionPosToolCoord(toolQuat, toolPos, static_cast<int>(obj),
                                                       static_cast<int32_t>(toolNode), 0);

        bool hit = false;
        const uint32_t animFlags = anim->curAnimation->motionFlags;
        uint32_t probe = (animFlags >> 3) & 1u;
        if (prm->noProbeWhenFlagged != 0 && ((animFlags >> 1) & 1u) != 0)
            probe = 0;

        if (probe != 0) {
            store(rayTo, vadd_xyz(vmulbc_xyz_x(load(yAxis), qmtc2(prm->probeUp)), load(tipPos)));
            store(rayFrom, vadd_xyz(vmulbc_xyz_x(load(yAxis), qmtc2(-prm->probeDown)), load(tipPos)));
            rayTo[3] = 1.0f;
            rayFrom[3] = 1.0f;
            if (::manager::ClipCollisionDirectCallBackDoubleSide(
                    reinterpret_cast<int32_t*>(clipRecord), rayFrom,
                    rayTo,  // 40226398 a1 = sp+0x80, 40226368 a2 = sp+0x70
                    static_cast<int32_t>(
                        prm->useCharType15ColiGroup != 0
                            ? static_cast<std::uint32_t>(
                                  reinterpret_cast<std::uintptr_t>(&gcGlobal()->charType15ColiGroup))
                            : static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup))),
                    1, nullptr, static_cast<int32_t (*)(void*, void*, void*, void*, float)>(nullptr), nullptr,
                    &::manager::isCollisionClassNotDefault, nullptr) != 0) {
                hit = true;
                uint8_t* const hitPos = clipRecord + 0x40;
                store(hitOffset, vmulbc_xyz_x(load(yAxis), qmtc2(prm->probeDown)));
                store(hitPos, vadd_xyz(load(hitPos), load(hitOffset)));
                store(tipPos, vmove_xyz(load(hitPos), vsub(load(hitPos), load(nodePos))));
                const vec4f d = load(tipPos);
                store(tipPos, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
                store(tipPos, vmulbc_xyz_x(load(tipPos), qmtc2(reach)));
                store(tipPos, vadd_xyz(load(tipPos), load(nodePos)));
                tipPos[3] = 1.0f;
            }
        }

        if (hit) {
            store(localTipDir, VF00);
            store(localTipDir, vsub(load(tipPos), load(nodePos)));
            {
                const vec4f d = load(localTipDir);
                store(localTipDir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
            }
            localTipDir[3] = 1.0f;

            // 0x402036CC..0x402037B4: [rows of sp+0x30; vf0] inverted in place at sp+0xF0.
            vec4f r0, r1, r2;
            quat_matrix_rows(load(toolQuat), r0, r1, r2);
            store(invToolMtx, r0);
            store(invToolMtx + 4, r1);
            store(invToolMtx + 8, r2);
            store(invToolMtx + 12, VF00);
            {
                const vec4f t = load(invToolMtx + 12);
                vec4f negT = vmulbc_xyz_x(t, vsubbc_w(VF00, VF00));
                negT.w = vsub(negT, negT).w;
                const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};
                const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
                const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
                vec4f c3 = mat4_mul_vec4(c0, c1, c2, VF00, negT);
                c3.w = vsub(c3, c3).w;
                c3.w = vadd(c3, VF00).w;
                store(invToolMtx, c0);
                store(invToolMtx + 4, c1);
                store(invToolMtx + 8, c2);
                store(invToolMtx + 12, c3);
            }
            const vec4f m0 = load(invToolMtx), m1 = load(invToolMtx + 4), m2 = load(invToolMtx + 8),
                        m3 = load(invToolMtx + 12);
            store(localTipDir, mat4_mul_vec4(m0, m1, m2, m3, load(localTipDir)));
            store(localTipDir, vmulbc_xyz_x(load(localTipDir), qmtc2(-1.0f)));
            store(localYAxis, mat4_mul_vec4(m0, m1, m2, m3, load(yAxis)));  // never read

            ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, localTipDir, ::ZUnitVector, ::ZUnitVector);
            {
                const vec4f q = load(diffQuat);
                vec4f sq = vmul(q, q);
                sq.x = vaddbc_y(sq, sq).x;
                sq.x = vaddbc_z(sq, sq).x;
                sq.x = vaddbc_w(sq, sq).x;
                store(diffQuat, vmulq(q, vrsqrt(VF00.w, sq.x)));
            }

            const float lim = ps2_fmul(ps2_fmul(prm->turnLimitDeg, 0x1.1df46ap-6f), dt);  // 0x3C8EFA35
            ::kernel::GetEulerYXZFromQuaternion(curEuler, ps2ptr<const float>(work[1] + q16));
            ::kernel::GetEulerYXZFromQuaternion(targetEuler, diffQuat);
            float x = targetEuler[0];
            const float diff = ps2_fsub(targetEuler[0], curEuler[0]);
            if (lim < diff)
                x = ps2_fadd(curEuler[0], lim);
            else if (diff < -lim)
                x = ps2_fsub(curEuler[0], lim);
            ::kernel::GetQuaternionByEulerYXZ(ps2ptr<float>(work[1] + q16), x, curEuler[1], curEuler[2]);
            ew[5] = 1;
            ef[6] = 1.0f;
        } else {
            if (ew[5] != 0)
                ef[6] = 1.0f;
            ew[5] = 0;
        }
    }

    ::kernel::GetEulerYXZFromQuaternion(ef, ps2ptr<const float>(work[1] + q16));
}

}  // namespace gamecore
