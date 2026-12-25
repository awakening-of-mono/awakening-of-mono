#pragma once
#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion, ::ZUnitVector
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/control_def_rec_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../animation/col_2bone_ik_param_struct.h"

// Character class accessors from MANAGER
namespace manager {
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
inline void* GetAnimObjResource(std::uint32_t refPtr);
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
}
namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
inline void DivQuaternion(float* out, const float* a, const float* b);
inline void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis);
}

namespace manager {
inline int GetMotionDirectResourceNodeQuaternionPosFloatFrame(uint8_t* outQuat, uint8_t* outPos, uint8_t* motionRes,
                                                              uint8_t* nodeStruct, uint32_t flags, float frame);
inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const uint32_t* quat,
                                          const uint32_t* pos);
inline void GetPlaneFittingVector(float* out, const float* a, const float* b);
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);
}  // namespace manager
extern "C" std::int64_t character_ikcolattrfilter(std::int32_t* entry, std::int32_t param);

// Defined at global scope in gamecore/camera/camera_transform_chain.h and gamecore/animation/composite_transform.h.
float computeCameraTransformChain(void* outPos, ::manager::MotIkCtrlWork* ikCtrl, void* localPos);
void computeCompositeTransform(uintptr_t objHandle, uintptr_t geoPtrAddr, uintptr_t nodeQuatAddr, uint32_t planeAddr,
                               uintptr_t ikParamAddr);

namespace gamecore {
extern int DldSysUndefSymbol;
}  // link/link_globals.cpp

namespace gamecore {

// Defined in gamecore/animation/character_ikcolsearch.h, which is not included here.
uint32_t character_ikcolsearch(float rangeStart, float rangeEnd, uint64_t rayCtx, int32_t searchMode,
                               const float* basePos, const float* axis, const float* rootPos, const float* localToWorld,
                               const float* worldToLocal, uintptr_t directClip, uint32_t collDB);

// Exact port of refineLegRayByRotation (RETAIL GAMECORE 0x401380A8)
// Name invented: not in the binary
// UPGRADED: mods -- refineLegRayByRotation is hookable
// The caller's t1 / t2 are never read. out2 is written twice; the second store copies out.
inline int refineLegRayByRotation(vu0::vec4f* out, vu0::vec4f* out2, const vu0::vec4f* from, const vu0::vec4f* to,
                                  const vu0::vec4f* dir, int flags, uint32_t collisionType, float scaleOut,
                                  float scaleOff) {
    AOM_MOD_HOOK(refineLegRayByRotation, out, out2, from, to, dir, flags, collisionType, scaleOut, scaleOff);
    using namespace vu0;
    const vec4f off = vmulbc_xyz_x(load(dir), qmtc2(scaleOff));
    alignas(16) vec4f p0 = vadd_xyz(load(from), off);
    alignas(16) vec4f p1 = vadd_xyz(load(to), off);
    vec4f d = vmove_xyz(p1, vsub(p1, p0));
    alignas(16) const vec4f axis = normalize3(vopmsub(vopmula(d, load(dir)), load(dir), d));

    // sp+160: the 80-byte collision result buffer.
    static thread_local const std::uintptr_t s_rayBuf = ::kernel::ps2mem::createPartition(80, 0x10);
    uint8_t* const rayBuf = reinterpret_cast<uint8_t*>(s_rayBuf);

    // Five halving steps from a quarter turn: a hit adds the step, a miss subtracts it.
    const auto search = [&](vec4f arm, vec4f axisIn, vec4f* origin) -> int16_t {
        alignas(16) const vec4f rotAxis = axisIn;
        int16_t angle = 8192;
        int32_t step = 8192;
        for (int i = 4; i != -1; --i) {
            alignas(16) float q[4];
            ::kernel::SetQuaternionByAxisRotateV(q, angle, reinterpret_cast<const float*>(&rotAxis));
            vec4f r0, r1, r2;
            quat_matrix_rows(load(q), r0, r1, r2);
            alignas(16) vec4f probe = mat4_mul_vec4(r0, r1, r2, vmove_w(*origin, VF00), arm);
            step >>= 1;
            const bool hit =
                flags != 0 ? ::manager::ClipCollisionDirectCallBack(
                                 reinterpret_cast<int32_t*>(rayBuf), reinterpret_cast<float*>(origin),
                                 reinterpret_cast<float*>(&probe), static_cast<int32_t>(collisionType), nullptr,
                                 nullptr, nullptr,
                                 reinterpret_cast<int32_t (*)(void*, void*)>(&character_ikcolattrfilter), nullptr) != 0
                           : ::manager::ClipCollisionFinderCallBack(rayBuf, reinterpret_cast<const float*>(origin),
                                                                    reinterpret_cast<const int32_t*>(&probe),
                                                                    ::kernel::ps2mem::ps2ptr<int32_t>(collisionType),
                                                                    reinterpret_cast<void*>(&character_ikcolattrfilter),
                                                                    0) != nullptr;
            angle = static_cast<int16_t>(hit ? angle + step : angle - step);
        }
        return angle;
    };

    const vec4f negOne = qmtc2(-1.0f);
    const int16_t angle1 = search(vec4f{d.x, d.y, d.z, 1.0f}, vmulbc_xyz_x(axis, negOne), &p0);
    const vec4f negD = vmulbc_xyz_x(d, negOne);
    const int16_t angle2 = search(vec4f{negD.x, negD.y, negD.z, 1.0f}, axis, &p1);

    d.w = 1.0f;
    alignas(16) float q[4];
    vec4f r0, r1, r2;
    ::kernel::SetQuaternionByAxisRotateV(q, static_cast<int16_t>(-angle1), reinterpret_cast<const float*>(&axis));
    quat_matrix_rows(load(q), r0, r1, r2);
    store(out, mat4_mul_vec4(r0, r1, r2, vmove_w(load(from), VF00), d));
    const vec4f back = vmulbc_xyz_x(d, negOne);
    ::kernel::SetQuaternionByAxisRotateV(q, angle2, reinterpret_cast<const float*>(&axis));
    quat_matrix_rows(load(q), r0, r1, r2);
    store(out2, mat4_mul_vec4(r0, r1, r2, vmove_w(load(to), VF00), back));
    store(out, vadd_xyz(load(out), vmulbc_xyz_x(load(dir), qmtc2(scaleOut))));
    *out2 = *out;
    return 1;
}

// Exact port of entityPerFrameUpdate (RETAIL GAMECORE 0x40138650)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401331D0 -- leg parameter block fields +4; the 0x80000 path keeps a per-leg 0x50 block (cc+0x32C) and state byte (cc+0x330) and blends with a Hermite curve
// UPGRADED: mods -- entityPerFrameUpdate is hookable
inline void entityPerFrameUpdate(::manager::MotIkCtrlWork* entity, int mode, uint32_t* collider,
                                 const vu0::vec4f* unread, const vu0::vec4f* posIn, int settleOk) {
    AOM_MOD_HOOK(entityPerFrameUpdate, entity, mode, collider, unread, posIn, settleOk);
    // a3 is never read; the input vector is t0.
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t uAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(collider));
    uint8_t* const u = ps2ptr<uint8_t>(uAddr);
    const uint32_t* const uw = reinterpret_cast<const uint32_t*>(u);
    const float* const uf = reinterpret_cast<const float*>(u);
    const float* const frameTime = &gcGlobal()->gameDelta;

    const uint32_t handle = entity->characterObj;
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(handle));
    const uint32_t optionNode = entity->nodeIndex & ~::manager::kMotionOptionNode;
    ::manager::MotionIkInfo* const ikInfo =
        ps2ptr<::manager::MotionIkInfo>(static_cast<const uint32_t>(cc->ikInfos) + 0xD0u * optionNode);
    const int8_t* const tri = ps2ptr<int8_t>(static_cast<const uint32_t>(cc->optionNodeParentInfos) + 3u * optionNode);
    float* const tB0 = reinterpret_cast<float*>(&ikInfo->settleTime);
    float* const tB4 = reinterpret_cast<float*>(&ikInfo->angleFadeTime);
    float* const tB8 = reinterpret_cast<float*>(&ikInfo->settleTimeRate);
    float* const ctr = reinterpret_cast<float*>(&ikInfo->landingWobbleTime);
    float* const angle = reinterpret_cast<float*>(&ikInfo->angle);
    int8_t* const settled = reinterpret_cast<int8_t*>(&ikInfo->settled);
    int8_t* const grounded = reinterpret_cast<int8_t*>(&ikInfo->grounded);
    int8_t* const legState = ps2ptr<int8_t>(cc->legIkStates + optionNode);

    uint32_t res = 0;
    {
        const uint32_t tag = uw[15];
        const uint32_t head =
            (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                ? *ps2ptr<uint32_t>(uAddr + static_cast<uint32_t>(offsetof(::gamecore::Col2BoneIKParam, motionRef)) -
                                    (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                : 0u;
        if (head != 0 && head != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            res = ps2ptr<::kernel::SheetHeader>(head)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ps2ptr<::kernel::SheetHeader>(head)->type->recordSize;
    }

    alignas(16) vec4f sp16{}, nodeQuat, legPos, optionQuat, optionPos, sp96, sp112, sp128{}, sp144{};
    ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(&optionQuat, &optionPos, cc,
                                                             static_cast<std::int32_t>(optionNode), 0);

    legPos = load(posIn);
    nodeQuat = legPos;
    ::manager::GetMotionNodeQuaternionPosToolCoord(
        reinterpret_cast<float*>(&sp96), reinterpret_cast<float*>(&sp112), static_cast<int>(handle),
        ps2ptr<::manager::SkeletonOptionNode>(ps2ptr<::manager::SkeletonRec>(entity->skeleton)->ikNodes)[optionNode]
            .parentId,
        1);

    const vec4f rotSrc = (uw[0] & ::gamecore::kCol2BoneIkBaseQuat) != 0
                             ? load(ps2ptr<::manager::SkeletonOptionNode>(
                                        ps2ptr<::manager::SkeletonRec>(entity->skeleton)->ikNodes)[optionNode]
                                        .baseQuat)
                             : optionQuat;
    nodeQuat = quat_mul(rotSrc, sp96);

    if (res != 0) {
        void* const resource = ::manager::GetAnimObjResource(
            uAddr + static_cast<uint32_t>(offsetof(::gamecore::Col2BoneIKParam, motionRef)));
        if (::manager::GetMotionDirectResourceNodeQuaternionPosFloatFrame(
                reinterpret_cast<uint8_t*>(&sp128), reinterpret_cast<uint8_t*>(&sp16),
                ps2ptr<uint8_t>(entity->skeleton), static_cast<uint8_t*>(resource), entity->nodeIndex, 0.0f) != 0) {
            sp16 = vmulbc_xyz_x(sp16, qmtc2(cc->layout.scale[0]));
            vec4f r0, r1, r2;
            quat_matrix_rows(load(cc->rootQuaternion), r0, r1, r2);
            sp144 = mat4_mul_vec4(r0, r1, r2, vmove_w(load(cc->layout.rootPos), VF00), sp16);
            legPos = vsub(legPos, sp144);
            const float k = cc->rootScaleRatio;
            legPos.x = ps2_fmul(legPos.x, k);  // vmulbc.xz.x: y and w kept
            legPos.z = ps2_fmul(legPos.z, k);
            legPos = vadd_xyz(sp144, legPos);
        }
    }

    const uint8_t* const m70 = reinterpret_cast<const uint8_t*>(entity->matrix70);
    sp128 = mat4_mul_vec4(load(m70), load(m70 + 16), load(m70 + 32), load(m70 + 48), legPos);

    // sp+160..+255: character_ikcolsearch's hit buffer (hit point at +64).
    static thread_local const std::uintptr_t s_hitBuf = ::kernel::ps2mem::createPartition(96, 0x10);
    uint8_t* const hitBuf = reinterpret_cast<uint8_t*>(s_hitBuf);
    void* const resPos = res != 0 ? static_cast<void*>(&sp16) : nullptr;

    const uint32_t blkBase = static_cast<const uint32_t>(cc->legIkBlocks);
    if ((uw[0] & ::gamecore::kCol2BoneIkLegBlock) == 0 || blkBase == 0) {
        *legState = -1;
    } else {
        ::manager::LegIkBlock* const blk = ps2ptr<::manager::LegIkBlock>(blkBase + 0x50u * optionNode);
        float* const blkLift = &blk->lift;
        const int8_t st = *legState;
        if (st < 0) {
            *reinterpret_cast<vec4f*>(blk->legPos) = legPos;
            if (*settled != 0)
                *legState = 0;
        } else {
            if (st != 0 && tri[1] == 0) {
                const uint32_t w0 = uw[0];
                const int32_t sgn = static_cast<int32_t>(w0 << 15) >> 31;
                const uint32_t colType =
                    sgn != 0
                        ? static_cast<const uint32_t>(cc->characterTypeGroups) +
                              (static_cast<uint32_t>(static_cast<int32_t>(*reinterpret_cast<const int16_t*>(u))) << 2)
                        : static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(cc->collisionFinder));
                const float lift = computeCameraTransformChain(blk->groundHit, entity, resPos);
                *blkLift = lift;
                if (0.0f < lift) {
                    const vec4f leg = *reinterpret_cast<const vec4f*>(ikInfo->legPos);
                    *reinterpret_cast<vec4f*>(blk->legPos) = leg;
                    legPos = leg;
                    if (character_ikcolsearch(uf[3], -uf[4], static_cast<uint64_t>(s_hitBuf),
                                              static_cast<int32_t>(uw[2]), blk->groundHit, entity->fallbackAxis,
                                              &cc->layout.rootPos[0], entity->matrix30[0], entity->matrix70[0],
                                              static_cast<uintptr_t>(static_cast<intptr_t>(sgn)), colType) != 0) {
                        *reinterpret_cast<vec4f*>(blk->groundHit) = *reinterpret_cast<const vec4f*>(hitBuf + 64);
                        refineLegRayByRotation(
                            reinterpret_cast<vec4f*>(blk->curveCtrlStart), reinterpret_cast<vec4f*>(blk->curveCtrlEnd),
                            reinterpret_cast<const vec4f*>(blk->legPos), reinterpret_cast<const vec4f*>(blk->groundHit),
                            reinterpret_cast<const vec4f*>(entity->fallbackAxis), sgn, colType, uf[1],
                            __builtin_bit_cast(float, 0x3D4CCCCCu));
                    }
                }
            } else {
                sp144 = *reinterpret_cast<const vec4f*>(blk->groundHit);
                sp144.y = ps2_fsub(sp144.y, __builtin_bit_cast(float, 0x3DCCCCCCu));
                if (tri[1] != 0) {
                    legPos = sp144;
                } else {
                    const float r = ps2_div(computeCameraTransformChain(hitBuf, entity, resPos), *blkLift);
                    const float t = (1.0f <= r) ? 0.0f : ps2_fsub(1.0f, r);
                    const float t2 = ps2_fmul(t, t);
                    const float t3 = ps2_fmul(t, t2);
                    const float c = ps2_fsub(ps2_fadd(t3, t3), ps2_fmul(t2, 3.0f));
                    const float h00 = ps2_fadd(c, 1.0f);
                    const float h01 = -c;
                    const float h10 = ps2_fadd(ps2_fsub(t3, ps2_fadd(t2, t2)), t);
                    const float h11 = ps2_fsub(t3, t2);
                    const vec4f b0 = load(blk->legPos), b16 = load(blk->curveCtrlStart), b32 = load(blk->curveCtrlEnd);
                    const vec4f b48 = load(blk->groundHit);
                    legPos = vmulbc_x(b0, qmtc2(h00));
                    legPos = vadd_xyz(legPos, vmulbc_x(b48, qmtc2(h01)));
                    legPos = vadd_xyz(legPos, vmulbc_x(vmove_xyz(b16, vsub(b16, b0)), qmtc2(h10)));
                    legPos = vadd_xyz(legPos, vmulbc_x(vmove_xyz(b48, vsub(b48, b32)), qmtc2(h11)));
                    legPos.w = 1.0f;
                }
            }
            *legState = tri[1];
        }
    }

    const int32_t bit18 = static_cast<int32_t>(uw[0] << 13) >> 31;
    float drop = cc->suspensionRootDelta;
    if (uw[2] != 0)
        drop = 0.0f;
    else if (0.0f <= drop)
        drop = 0.0f;
    store(hitBuf + 80, vmulbc_x(load(entity->fallbackAxis), qmtc2(sp128.y)));

    const uint32_t w0 = uw[0];
    const uint32_t stackArg =
        (w0 & ::gamecore::kCol2BoneIkTypeGroupSearch) != 0
            ? static_cast<const uint32_t>(cc->characterTypeGroups) +
                  (static_cast<uint32_t>(static_cast<int32_t>(*reinterpret_cast<const int16_t*>(u))) << 2)
            : static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(cc->collisionFinder));
    const uint32_t hit = character_ikcolsearch(
        uf[3], ps2_fsub(drop, uf[4]), static_cast<uint64_t>(s_hitBuf), static_cast<int32_t>(uw[2]),
        reinterpret_cast<const float*>(&legPos), entity->fallbackAxis, &cc->layout.rootPos[0], entity->matrix30[0],
        entity->matrix70[0], static_cast<uintptr_t>(static_cast<intptr_t>(static_cast<int32_t>(w0 << 15) >> 31)),
        stackArg);

    if (hit == 0) {
        sp144 = legPos;
        *grounded = 0;
    } else {
        const float* const plane =
            ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(hitBuf));
        int32_t landed = bit18;

        // Inverse of the entity+0x70 rigid matrix: transposed rotation, translation -R^T t.
        const vec4f r0 = load(m70), r1 = load(m70 + 16), r2 = load(m70 + 32);
        const vec4f negT = vmulbc_xyz_x(load(m70 + 48), vsubbc_w(VF00, VF00));
        const vec4f i0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f i1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f i2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f i3 = mat4_mul_vec4(i0, i1, i2, VF00, vec4f{negT.x, negT.y, negT.z, 0.0f});
        i3.w = 1.0f;

        const vec4f b272 = mat4_mul_vec4(load(m70), load(m70 + 16), load(m70 + 32), load(m70 + 48), load(hitBuf + 64));
        vec4f b288 =
            mat4_mul_vec4(load(m70), load(m70 + 16), load(m70 + 32), load(m70 + 48), load(ikInfo->easedHitPos));
        float t = 1.0f;
        if (!(uf[6] <= 0.0f))
            t = ps2_div(*frameTime, uf[6]);
        if (!(t <= 1.0f))
            t = 1.0f;
        const float mt = ps2_fsub(1.0f, t);
        b288 = {b272.x, ps2_fadd(ps2_fmul(b272.y, t), ps2_fmul(b288.y, mt)), b272.z, b272.w};
        store(ikInfo->easedHitPos, mat4_mul_vec4(i0, i1, i2, i3, b288));

        const vec4f hitPos = load(hitBuf + 64);
        const vec4f b368 = mat4_mul_vec4(load(m70), load(m70 + 16), load(m70 + 32), load(m70 + 48), legPos);
        const vec4f b384 = mat4_mul_vec4(load(m70), load(m70 + 16), load(m70 + 32), load(m70 + 48), hitPos);
        if (b368.y < ps2_fsub(b384.y, drop)) {
            sp144 = hitPos;
            landed = 1;
        } else {
            sp144 = legPos;
        }
        store(ikInfo->plane, load(plane));

        if (landed != 0 && *settled == 0 && tri[1] != 0 && cc->motInterpRatio == 1.0f &&
            (uf[7] == 0.0f || *tB0 == 0.0f) && settleOk != 0) {
            *settled = 1;
            ::manager::SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(ikInfo),
                                                     reinterpret_cast<const uint32_t*>(::IdentityQuaternion),
                                                     reinterpret_cast<const uint32_t*>(&sp144));
            alignas(16) vec4f zDir = quat_axis_z(nodeQuat);
            alignas(16) float dirZYQuat[4];
            alignas(16) float geoQuat[4];
            ::kernel::GetQuaternionByAxisDirZY(dirZYQuat, reinterpret_cast<const float*>(&zDir), ikInfo->plane);
            ::manager::GetGeometryPointerQuaternion(geoQuat, reinterpret_cast<::manager::GeometryPointer*>(ikInfo));
            ::kernel::DivQuaternion(ikInfo->settleQuatOffset, dirZYQuat, geoQuat);
            store(ikInfo->legPos, sp144);
            *tB0 = uf[7];
            *tB8 = 1.0f;
            if (cc->layout.collisionEnable != 0 && cc->animation.pastAnimationFrame != 0.0f) {
                *ctr = 0.0f;
                const uint32_t tag = uw[16];
                const uint32_t head =
                    (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                        ? *ps2ptr<uint32_t>(uAddr +
                                            static_cast<uint32_t>(offsetof(::gamecore::Col2BoneIKParam, effectRef)) -
                                            (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                        : 0u;
                uint32_t res2 = 0;
                if (head != 0 && head != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                    res2 = ps2ptr<::kernel::SheetHeader>(head)->dataAdrs +
                           ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                               ps2ptr<::kernel::SheetHeader>(head)->type->recordSize;
                if (res2 != 0)
                    computeCompositeTransform(
                        static_cast<uintptr_t>(handle), s_hitBuf, reinterpret_cast<uintptr_t>(&nodeQuat),
                        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(plane)), static_cast<uintptr_t>(uAddr));
            }
        }
        *grounded = 1;
    }

    bool holdTimer = false;
    if (*settled != 0 && tri[1] != 0) {
        const float lim = uf[7];
        if ((lim == 0.0f || *tB0 == lim) && cc->motRootDyn != 0) {
            *tB4 = lim;
            holdTimer = true;
        }
    }
    if (!holdTimer) {
        const float v = ps2_fsub(*tB4, *frameTime);
        *tB4 = (0.0f <= v) ? v : 0.0f;
        if (*tB4 == 0.0f)
            *angle = 0.0f;
        else
            *angle = ps2_fmul(*angle, ps2_div(*tB4, uf[7]));
    }

    if (*settled == 0) {
        store(ikInfo->legPos, sp144);
    } else {
        const float lim = uf[7];
        bool track = false;
        if (tri[1] != 0 && (lim == 0.0f || *tB0 == lim))
            track = cc->motRootDyn != 0;
        if (!track) {
            float v = ps2_fsub(*tB0, ps2_fmul(*frameTime, *tB8));
            if (!(0.0f <= v))
                v = 0.0f;
            if (!(v <= lim))
                v = lim;
            *tB0 = v;
            if (v == 0.0f) {
                *settled = 0;
                store(ikInfo->legPos, sp144);
            } else {
                const float r = ps2_div(v, uf[7]);
                const float mr = ps2_fsub(1.0f, r);
                const vec4f p = load(ikInfo->legPos);
                store(ikInfo->legPos, vec4f{ps2_fadd(ps2_fmul(p.x, r), ps2_fmul(sp144.x, mr)),
                                            ps2_fadd(ps2_fmul(p.y, r), ps2_fmul(sp144.y, mr)),
                                            ps2_fadd(ps2_fmul(p.z, r), ps2_fmul(sp144.z, mr)), p.w});
            }
        } else {
            ::manager::GetGeometryPointerPosition(ikInfo->legPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(ikInfo));
            alignas(16) float geoQuat[4];
            ::manager::GetGeometryPointerQuaternion(geoQuat, reinterpret_cast<::manager::GeometryPointer*>(ikInfo));
            const vec4f q416 = quat_mul(load(ikInfo->settleQuatOffset), load(geoQuat));
            alignas(16) vec4f a448 = quat_axis_z(q416);
            const vec4f a464 = quat_axis_z(nodeQuat);
            alignas(16) vec4f a496 = quat_axis_y(nodeQuat);
            ::manager::GetPlaneFittingVector(reinterpret_cast<float*>(&a448), reinterpret_cast<const float*>(&a496),
                                             reinterpret_cast<const float*>(&a448));
            a448 = normalize3(a448);
            vec4f c480 = vopmsub(vopmula(a448, a464), a464, a448);
            c480.w = 0.0f;
            const float sign = (0.0f <= dot3(c480, a496)) ? -1.0f : 1.0f;
            const float limit = ps2_fmul(uf[10], __builtin_bit_cast(float, 0x3C8EFA35u));
            if (::kernel::iosGetACosfExact(dot3(a448, a464)) <= limit)
                *angle = ps2_fmul(sign, ::kernel::iosGetACosfExact(dot3(a448, a464)));
            else
                *angle = ps2_fmul(sign, limit);
            if (0.0f < uf[8]) {
                const vec4f d = vsub(load(ikInfo->legPos), sp144);
                const float dist = vsqrt(dot3(d, d));
                const float floorDist = __builtin_bit_cast(float, 0x3A83126Eu);
                const float dd = (dist <= floorDist) ? floorDist : dist;
                *tB8 = (uf[8] < dd) ? 1.0f : ps2_div(uf[8], dd);
            }
        }
    }

    vec4f* const outPos = reinterpret_cast<vec4f*>(::nicoIkLegTargetPos());
    vec4f* const rotCur = reinterpret_cast<vec4f*>(ikInfo->currentQuat);
    if (mode != 0) {
        store(outPos, load(ikInfo->legPos));
    } else {
        const vec4f q416 = quat_mul(nodeQuat, load(rotCur));
        if ((uw[0] & ::gamecore::kCol2BoneIkBaseQuat) != 0) {
            const vec4f ax = vmulbc_xyz_x(quat_axis_y(q416), qmtc2(vsqrt(dot3(optionPos, optionPos))));
            store(outPos, vadd_xyz(load(ikInfo->legPos), ax));
        } else {
            const vec4f q448 = quat_mul(vmulbc_xyz_x(optionQuat, vsubbc_w(VF00, VF00)), q416);
            vec4f qr0, qr1, qr2;
            quat_matrix_rows(q448, qr0, qr1, qr2);
            const vec4f off = mat4_mul_vec4(qr0, qr1, qr2, VF00, optionPos);
            const vec4f p = load(ikInfo->legPos);
            store(outPos, vec4f{ps2_fsub(p.x, off.x), ps2_fsub(p.y, off.y), ps2_fsub(p.z, off.z), p.w});
        }
    }

    *ctr = ps2_fadd(*ctr, *frameTime);
    if (*ctr < uf[12]) {
        const float s = ::kernel::iosGetSinf(ps2_fmul(*ctr, ps2_fmul(uf[14], 3.1415925f)));
        float amp = ps2_fmul(ps2_fmul(ps2_fmul(s, uf[13]), ps2_fsub(uf[12], *ctr)), ps2_div(1.0f, uf[12]));
        if (amp < 0.0f)
            amp = -amp;
        sp16 = vmulbc_xyz_x(load(entity->fallbackAxis), qmtc2(amp));
        store(outPos, vadd_xyz(load(outPos), sp16));
    }

    {
        const uint32_t node = static_cast<uint32_t>(
            ps2ptr<::manager::SkeletonOptionNode>(ps2ptr<::manager::SkeletonRec>(entity->skeleton)->ikNodes)[optionNode]
                .parentId);
        store(ikInfo->childNodeQuat, load(ps2ptr<uint8_t>((node << 4) + entity->quats)));
    }

    const float* target = ::IdentityQuaternion;
    if (*grounded != 0) {
        ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(&sp96), ikInfo->plane,
                                                            entity->fallbackAxis, ::ZUnitVector);
        target = reinterpret_cast<const float*>(&sp96);
    }
    if (0.0f < uf[5]) {
        float t = ps2_div(*frameTime, uf[5]);
        if (!(t <= 1.0f))
            t = 1.0f;
        const vec4f tq = load(target);
        sp112 = load(rotCur);
        if (static_cast<std::int32_t>(__builtin_bit_cast(std::uint32_t, dot4(tq, sp112))) < 0)
            sp112 = vmulbc_x(sp112, qmtc2(-1.0f));
        const vec4f l = vmaddbc_w(vmulabc_x(tq, qmtc2(t)), sp112, vmove_w(VF00, vsubbc_x(VF00, qmtc2(t))));
        store(rotCur, vmulq(l, vrsqrt(VF00.w, dot4(l, l))));
    } else {
        store(rotCur, load(target));
    }

    store(::nicoIkLegPos(), load(::ZeroPoint));
    ::nicoIkLegBlendAngle() = *angle;
}

}  // namespace gamecore
