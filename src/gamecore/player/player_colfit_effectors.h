#pragma once
#include "player_common_decls.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of nico_player_colfit_SetLower (RETAIL GAMECORE 0x401909A8)
// UPGRADED: mods -- nico_player_colfit_SetLower is hookable
// BUILD: RETAIL. `nico_player_colfit_SetLower
inline void nico_player_colfit_SetLower(void* work) {
    AOM_MOD_HOOK(nico_player_colfit_SetLower, work);
    using namespace vu0;

    // GAMECORE anonymous .bss (sym_idx=4, sect=11); host storage src/link/link_globals.cpp.
    // The array BASE is .bss+0x7C90, so a PS2 addend maps in as (addend - 0x7C90).
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    // 401909A8/B0 + 401909CC: `lw v0,0x7CE4(.bss)` / `beq v0,zero` -> the whole body is gated.
    if (*reinterpret_cast<int32_t*>(bss + (0x7CE4 - kBlockBase)) == 0)
        return;

    // Frame: `addiu sp,sp,-160`; callee saves occupy sp+0x70..0x97, so sp+0x00..0x6F is local.
    alignas(16) float accumQuat[4];     // sp+0x00  the accumulating quaternion            (s2)
    alignas(16) float axisRotQuat[4];   // sp+0x10  the X-axis rotation quaternion
    alignas(16) float refDiffQuat[4];   // sp+0x20  differential quaternion, -Z -> ref dir (s0)
    alignas(16) float refDir[4];        // sp+0x30  normalized .bss+0x7CC0 reference direction
    alignas(16) float axisDiffQuat[4];  // sp+0x40  differential quaternion, axis -> +Z     (s0)
    alignas(16) float sp50[4];          // sp+0x50  node-quaternion conjugate, then the composed result
    alignas(16) float zAxis[4];         // sp+0x60  the extracted basis axis

    // 401909D8/DC (32768.0f) / 401909E8/EC/F0 (0x40490FDA = pi) / 401909E0 / 401909F8 /
    // 40190A20 / 40190A2C `cvt.w.s` (truncates) / 40190A30/34/3C (sign-extend the low 16 bits).
    const float angle = *reinterpret_cast<float*>(bss + (0x7CE0 - kBlockBase));
    const float scaled = (angle * 32768.0f) / 3.1415927410125732f;
    const int16_t rot = static_cast<int16_t>(static_cast<int32_t>(scaled));

    // 401909FC/A00/A08/A10/A24/A28 -- all `lw`, i.e. 4-byte PS2 pointer/int fields.
    uint8_t* const wk = reinterpret_cast<uint8_t*>(work);  // s3
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(wk);
    const int32_t idx = static_cast<int32_t>(ik->nodeIndex);
    const ::manager::SkeletonRec* const tbl = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(ik->skeleton);  // v1
    float* const nodeQuat =
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(tbl->nodes)[static_cast<uint32_t>(idx)].baseQuat;  // s1

    // 40190A38 KERNEL 0x4000F610 (a0 = sp+0x10, a1 = rot, a2 = XUnitVector).
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(axisRotQuat, rot, ::XUnitVector);

    // 40190A44..40190A74  q1 = IdentityQuaternion (first lqc2), q2 = sp+0x10 (second).
    store(accumQuat, quat_mul(load(axisRotQuat), load(::IdentityQuaternion)));

    // 40190A78..40190AA4  normalize the .bss+0x7CC0 reference direction into sp+0x30.
    {
        vec4f vf5 = load(bss + (0x7CC0 - kBlockBase));                    // 40190A84 lqc2
        vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // 40190A88 vmul.xyz (.w dead)
        float accw = VF00.w * vf7.x;                                      // 40190A8C vmulabc.w.x
        accw += VF00.w * vf7.y;                                           // 40190A90 vmaddabc.w.y
        vf7.w = accw + VF00.w * vf7.z;                                    // 40190A94 vmaddbc.w.z
        const float qn = vrsqrt(VF00.w, vf7.w);                           // 40190A98 vrsqrt (+9C vwaitq)
        vf5 = {vf5.x * qn, vf5.y * qn, vf5.z * qn, vf5.w};                // 40190AA0 vmulq.xyz
        store(refDir, vf5);                                               // 40190AA4 sqc2
    }

    // 40190AC0 KERNEL 0x4000DD38 (a0 = sp+0x20, a1 = ZUnitVectorInv, a2 = sp+0x30,
    // a3 = YUnitVector -- the antiparallel fallback axis).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(refDiffQuat, ::ZUnitVectorInv, refDir, ::YUnitVector);

    // 40190AC8..40190AF8  q1 = sp+0x00 (first lqc2), q2 = sp+0x20 (second).
    store(accumQuat, quat_mul(load(refDiffQuat), load(accumQuat)));

    // 40190B00..40190B0C  conjugate of the node quaternion into sp+0x50.
    {
        vec4f vf11 = load(nodeQuat);                                         // 40190B00 lqc2
        const float negOne = VF00.x - VF00.w;                                // 40190B04 vsubbc.x.w -> -1.0f
        vf11 = {vf11.x * negOne, vf11.y * negOne, vf11.z * negOne, vf11.w};  // 40190B08 vmulbc.xyz.x
        store(sp50, vf11);                                                   // 40190B0C sqc2
    }

    // 40190B10..40190B40  q1 = sp+0x50 (first lqc2), q2 = sp+0x00 (second).
    store(sp50, quat_mul(load(accumQuat), load(sp50)));

    // 40190B48..40190B80  extract one basis axis of the quaternion now at sp+0x50.
    {
        const vec4f q = load(sp50);                                         // 40190B48 lqc2 vf4
        const vec4f sq = {q.x * q.x, q.y * q.y, q.z * q.z, q.w * q.w};      // 40190B4C vmul.xyzw vf5
        const vec4f r1 = vmr32(q);                                          // 40190B50 (y,z,w,x)
        const vec4f p1 = {r1.x * q.x, r1.y * q.y, r1.z * q.z, r1.w * q.w};  // 40190B54 vmul.xyzw vf7
        const vec4f r2 = vmr32(r1);                                         // 40190B58 (z,w,x,y)
        const vec4f p2 = {r2.x * q.x, r2.y * q.y, r2.z * q.z, r2.w * q.w};  // 40190B5C vmul.xyzw vf8

        vec4f axis;
        axis.z = VF00.z - sq.x;                                     // 40190B60 vsubbc.z.x
        axis.z = axis.z - sq.y;                                     // 40190B64 vsubbc.z.y
        axis.y = p1.y + p1.w;                                       // 40190B68 vaddbc.y.w
        axis.x = p2.x - p2.y;                                       // 40190B6C vsubbc.x.y
        axis.w = VF00.w - VF00.w;                                   // 40190B70 vsub.w -> 0.0f
        const float two = VF00.w + VF00.w;                          // 40190B74 vadd.w vf5 -> 2.0f
        axis = {axis.x * two, axis.y * two, axis.z * two, axis.w};  // 40190B78 vmulbc.xyz.w
        axis.z = axis.z + VF00.w;                                   // 40190B7C vaddbc.z.w -> +1.0f
        store(zAxis, axis);                                         // 40190B80 sqc2
    }

    // 40190B94 KERNEL 0x4000DD38 (a0 = sp+0x40, a1 = sp+0x60, a2 = ZUnitVector,
    // a3 = YUnitVector -- s2 still holds it from 40190AB0).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(axisDiffQuat, zAxis, ::ZUnitVector, ::YUnitVector);

    // 40190B9C..40190BDC  q1 = the node quaternion (first lqc2), q2 = sp+0x40 (second);
    // destination is *(work+4) + index*16.
    float* const dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(ik->localQuats) + static_cast<uintptr_t>(static_cast<uint32_t>(idx) << 4)));
    store(dst, quat_mul(load(axisDiffQuat), load(nodeQuat)));
}

}  // namespace gamecore

namespace manager {
extern int DldSysUndefSymbol;
extern std::uint32_t MotRootDyn_EDGEXZ, MotRootDyn_EDGEPOINT;
inline uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
std::int32_t charrootdyn_detectCharClimbableWall(std::uint32_t edgeDistance, std::uint32_t edgeHeight,
                                                 std::uint32_t minNormalYBits, std::uint32_t minPlaneDistBits,
                                                 std::uint8_t* outResult, const void* surface, int pointCount,
                                                 const void* posStart, const void* posEnd, std::int32_t* collisionDB);
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB, std::int32_t filterParam);
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);
inline void CompletePlaneD(float* plane, const float* point);
}  // namespace manager

namespace gamecore {

inline float solveTwoBoneIK(void* ikChain, void* posQuad, void* unused_a2, void* segUpper, void* segLower,
                            std::int32_t negate);

// Exact port of nico_player_edgecolfit_Shoulder (RETAIL GAMECORE 0x40190C00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40185070 -- gated on the root-dynamics mode, the hand target comes from
// a climbable-wall probe or the edge's two planes, and the arm is solved by solveTwoBoneIK
// UPGRADED: mods -- nico_player_edgecolfit_Shoulder is hookable
inline void nico_player_edgecolfit_Shoulder(uint32_t* effectorWork) {
    AOM_MOD_HOOK(nico_player_edgecolfit_Shoulder, effectorWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;
    uint8_t* const g7c90 = bss + (0x7C90 - kBlockBase);

    alignas(16) float target[4] = {};
    alignas(16) uint8_t wallRecord[0x98] = {};
    alignas(16) float armOffset[4] = {};
    alignas(16) float probePos[4] = {};
    alignas(16) float zOffset[4] = {};
    alignas(16) float yOffset[4] = {};
    alignas(16) float xPlane[4] = {};
    alignas(16)::manager::GeometryPointer geometryPointer = {};
    alignas(16) float sp140[4] = {};
    alignas(16) float edgePoint[4] = {};
    alignas(16) float edgeDir[4] = {};
    alignas(16) uint8_t clipRecord[0x50] = {};
    alignas(16) float sp1C0[4] = {};
    alignas(16) float rayFrom[4] = {};
    alignas(16) float rayTo[4] = {};
    uint8_t* const work = reinterpret_cast<uint8_t*>(effectorWork);
    const uint32_t obj = effectorWork[0];
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
    *reinterpret_cast<int32_t*>(bss + (0x7CE4 - kBlockBase)) = 0;
    if (cc->layout.hasGeometryPointer == 0)
        return;
    ::manager::GeometryPointer* const geo = reinterpret_cast<::manager::GeometryPointer*>(&cc->layout.geometryPointer);

    const uint32_t mode = static_cast<const uint32_t>(cc->animation.lastMotion);
    if (mode != 0) {
        const uint32_t ref = mode + 8;
        const uint32_t packed = *ps2ptr<uint32_t>(ref);
        const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t owner = back ? *ps2ptr<uint32_t>(ref - back) : 0u;
        uint32_t res = 0;
        if (owner != 0 && owner != static_cast<uint32_t>(::manager::DldSysUndefSymbol)) {
            res = ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ps2ptr<::kernel::SheetHeader>(owner)->type->recordSize;
        }
        if (cc->motInterpRatio < 1.0f && res != ::manager::MotRootDyn_EDGEXZ && res != ::manager::MotRootDyn_EDGEPOINT)
            return;
    }
    if (geo->state != ::manager::kGeoPtrCollisionEdge)
        return;

    const uint8_t* const quatCell = ps2ptr<uint8_t>(cc->layout.quatPtr.addr);
    const vec4f fifth = qmtc2(__builtin_bit_cast(float, 0x3E4CCCCCu));
    store(zOffset, vmulbc_xyz_x(quat_axis_z(load(quatCell)), fifth));
    store(yOffset, vmulbc_xyz_x(quat_axis_y(load(quatCell)), fifth));
    ::manager::GetGeometryPointerPosition(probePos, geo);
    store(probePos, vmove_xyz(load(probePos), vsub(load(probePos), load(zOffset))));
    store(probePos, vadd_xyz(load(probePos), load(yOffset)));

    // The quaternion's X axis; no shared spelling of this sequence exists.
    {
        const vec4f q = load(quatCell);
        const vec4f sq = vmul(q, q);
        vec4f vf6 = vmr32(q);
        const vec4f vf7 = vmul(vf6, q);
        vf6 = vmr32(vf6);
        const vec4f vf8 = vmul(vf6, q);
        vf6.x = vsubbc_z(vf7, vf7).x;
        vf6.y = vaddbc_x(VF00, vf6).y;
        vf6.x = vsubbc_y(VF00, sq).x;
        vf6.x = vsubbc_z(vf6, sq).x;
        vf6.z = vaddbc_w(vf8, vf8).z;
        vf6.w = vsub(VF00, VF00).w;
        vf6 = vmulbc_xyz_w(vf6, vadd(VF00, VF00));
        vf6.x = vaddbc_w(vf6, VF00).x;
        store(xPlane, vf6);
    }

    const float zero = 0.0f;
    uint8_t* const wallDB = ::manager::GetGeometryPointerCollisionDB(geo);
    if (::manager::charrootdyn_detectCharClimbableWall(0x3E999999u, __builtin_bit_cast(uint32_t, 0.5f),
                                                       __builtin_bit_cast(uint32_t, 0.5f),
                                                       __builtin_bit_cast(uint32_t, zero), wallRecord, wallDB, 1, g7c90,
                                                       probePos, &cc->collisionFinderCount) != 0) {
        float* const t = reinterpret_cast<float*>(wallRecord + 0x4c);
        if (!(zero <= *t))
            *t = zero;
        if (!(*t <= 1.0f))
            *t = 1.0f;
        ::manager::GetGeometryPointerPosition(target, reinterpret_cast<::manager::GeometryPointer*>(wallRecord + 0x40));
    } else {
        int32_t edge[2];
        ::manager::GetCollisionEdgePointerVertexPoint(edge, reinterpret_cast<const int32_t*>(geo));
        ::manager::CopyGeometryPointer(&geometryPointer, geo);
        const int32_t side = geometryPointer.otherSide;
        const float* const ptA = ps2ptr<float>(static_cast<uint32_t>(edge[0]));
        const float* const ptB = ps2ptr<float>(static_cast<uint32_t>(edge[1]));
        float* const sideT = &geometryPointer.t;
        bool clamped = false;
        ::manager::CompletePlaneD(xPlane, ptA);
        if (::manager::GetPointDistanceFromPlane(xPlane, reinterpret_cast<const float*>(g7c90)) < zero) {
            *sideT = side == 0 ? 1.0f : zero;
            clamped = true;
        }
        ::manager::CompletePlaneD(xPlane, ptB);
        if (zero < ::manager::GetPointDistanceFromPlane(xPlane, reinterpret_cast<const float*>(g7c90))) {
            *sideT = side == 0 ? zero : 1.0f;
            clamped = true;
        }

        // Both projections: dir = to - from (w from `to`); when |plane.xyz . dir| > 0.001 (0x3A83126E) the point is
        // from + dir * (-distance(plane, from) / dot), else `to` fitted onto the plane.
        auto onPlane = [&](float* out, float* plane, float* dirSlot, const float* from, const float* to) {
            store(dirSlot, vmove_xyz(load(to), vsub(load(to), load(from))));
            const vec4f pl = load(plane);
            const vec4f d = load(dirSlot);
            const float dot = pl.x * d.x + pl.y * d.y + pl.z * d.z;
            const float eps = __builtin_bit_cast(float, 0x3A83126Eu);
            const bool cross = dot < zero ? dot < -eps : eps < dot;
            if (cross) {
                const float k = ::vu0::ps2_div(
                    -::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(plane), from), dot);
                store(dirSlot, vmulbc_xyz_x(load(dirSlot), qmtc2(k)));
                store(out, vmove_xyz(load(from), vadd(load(from), load(dirSlot))));
            } else {
                ::manager::GetPlaneFittingPoint(reinterpret_cast<vec4f*>(out), *reinterpret_cast<const vec4f*>(plane),
                                                *reinterpret_cast<const vec4f*>(to));
            }
        };

        if (clamped) {
            ::manager::GetGeometryPointerPosition(target, &geometryPointer);
        } else {
            ::manager::CompletePlaneD(xPlane, reinterpret_cast<const float*>(g7c90));
            onPlane(target, xPlane, sp140, ptA, ptB);
        }

        store(sp140, vmove_xyz(load(ptA), vsub(load(ptA), load(ptB))));
        ::manager::CompletePlaneD(sp140, ps2ptr<float>(cc->layout.posPtr.addr));
        onPlane(edgePoint, sp140, edgeDir, ptA, ptB);

        ::manager::CharacterClass* const cc2 = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
        store(sp1C0, vmulbc_xyz_x(quat_axis_y(load(quatCell)), qmtc2(__builtin_bit_cast(float, 0x3C23D70Au))));
        store(rayFrom, vadd_xyz(load(edgePoint), load(sp1C0)));
        store(rayTo, vadd_xyz(load(target), load(sp1C0)));
        if (::manager::ClipCollisionFinderCallBack(clipRecord, rayFrom, reinterpret_cast<const int32_t*>(rayTo),
                                                   &cc2->collisionFinderCount,
                                                   reinterpret_cast<void*>(&character_ikcolattrfilter), 0) != nullptr) {
            store(target, vmove_xyz(load(clipRecord + 0x40), vsub(load(clipRecord + 0x40), load(sp1C0))));
            {
                const vec4f d = vmove_xyz(load(rayFrom), vsub(load(rayFrom), load(rayTo)));
                store(sp1C0, vmove_xyz(d, vmulq(d, vrsqrt(1.0f, dot3(d, d)))));
            }
            store(sp1C0, vmulbc_xyz_x(load(sp1C0), qmtc2(__builtin_bit_cast(float, 0x3D0F5C28u))));
            store(target, vadd_xyz(load(target), load(sp1C0)));
        }
    }

    // The upper-arm offset: .bss+0x7CA0 through the work's +0x70 frame, x and w cleared, then through +0x30.
    {
        const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(work);
        const ::kernel::Mat4* const m70 = reinterpret_cast<const ::kernel::Mat4*>(ik->matrix70);
        const ::kernel::Mat4* const m30 = reinterpret_cast<const ::kernel::Mat4*>(ik->matrix30);
        vec4f v = mat4_mul_vec4(load(m70->m[0]), load(m70->m[1]), load(m70->m[2]), load(m70->m[3]),
                                load(bss + (0x7CA0 - kBlockBase)));
        v.x = zero;
        v.w = zero;
        store(armOffset, mat4_mul_vec4(load(m30->m[0]), load(m30->m[1]), load(m30->m[2]), load(m30->m[3]), v));
        store(target, vadd_xyz(load(target), load(armOffset)));
    }
    *reinterpret_cast<float*>(bss + (0x7CE0 - kBlockBase)) =
        solveTwoBoneIK(effectorWork, target, g7c90, bss + (0x7CD0 - kBlockBase), bss + (0x7CC0 - kBlockBase), 0);
    *reinterpret_cast<int32_t*>(bss + (0x7CE4 - kBlockBase)) = 1;
}

// Exact port of colfitShoulderTarget (RETAIL GAMECORE 0x40191390), unnamed FUN_40191390
// Name invented: not in the binary
// UPGRADED: mods -- colfitShoulderTarget is hookable
// Returns whether a shoulder target was found; on 1, *out is the target point in the work's +0x70 frame.
inline int32_t colfitShoulderTarget(float* out, uint32_t* effectorWork, void* a2 /*a2, never read*/) {
    AOM_MOD_HOOK(colfitShoulderTarget, out, effectorWork, a2);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    uint8_t* const work = reinterpret_cast<uint8_t*>(effectorWork);
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(work);
    const ::kernel::Mat4* const m1 = reinterpret_cast<const ::kernel::Mat4*>(ik->matrix70);
    const ::kernel::Mat4* const m2 = reinterpret_cast<const ::kernel::Mat4*>(ik->matrix30);
    auto xform = [](const ::kernel::Mat4* m, const vec4f& v) {
        return mat4_mul_vec4(load(m->m[0]), load(m->m[1]), load(m->m[2]), load(m->m[3]), v);
    };

    alignas(16) float nodeQuat[4] = {};
    alignas(16) float localBase[4] = {};
    alignas(16) float localNodePos[4] = {};
    alignas(16) float localShoulder[4] = {};
    alignas(16) float nodePos[4] = {};
    alignas(16) float localProbe[4] = {};
    alignas(16) float probePos[4] = {};
    alignas(16) uint8_t clipRecord[0x50] = {};
    alignas(16) float shoulderOffsetZ[4] = {};
    alignas(16) float probeQuat[4] = {};
    alignas(16) float spE0[4] = {};
    alignas(16) float spF0[4] = {};
    alignas(16) float hitOffset[4] = {};
    alignas(16) float shoulderDir[4] = {};
    alignas(16) float rotQuat[4] = {};
    alignas(16) float xRotQuat[4] = {};
    const uint32_t obj = effectorWork[0];
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
    ::manager::GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos, static_cast<int>(obj),
                                                   static_cast<int32_t>(effectorWork[5]), 1);
    store(localNodePos, xform(m1, load(nodePos)));
    store(localShoulder, xform(m1, load(bss + (0x7C90 - kBlockBase))));
    store(localBase, xform(m1, load(cc->layout.rootPos)));

    const float zero = 0.0f;
    const float one = 1.0f;
    {
        const float* const s16 = localBase;
        const float* const s48 = localShoulder;
        const vec4f probe = {s48[0], s16[1] * zero, s16[2], one};
        store(localProbe, probe);
        store(probePos, xform(m2, probe));
    }

    float radius;
    {
        vec4f d = vmove_xyz(load(localShoulder), vsub(load(localShoulder), load(localBase)));
        d.x = zero;
        d.y = zero;
        store(shoulderOffsetZ, d);
        radius = vsqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    }

    const uint8_t* const quatCell = ps2ptr<uint8_t>(cc->layout.quatPtr.addr);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(spE0, -32768, ::ZUnitVector);
    store(probeQuat, quat_mul(load(spE0), load(quatCell)));
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(spF0, -8192, ::XUnitVector);
    store(probeQuat, quat_mul(load(spF0), load(probeQuat)));

    if (::manager::charrootdyn_getCyclicCollisionDetectZYOneWayCB(
            radius, clipRecord, reinterpret_cast<const uint8_t*>(probePos), reinterpret_cast<const uint8_t*>(probeQuat),
            4, 1, &cc->collisionFinderCount, reinterpret_cast<void*>(&character_ikcolattrfilter), 0) == 0) {
        return 0;
    }

    store(spE0, xform(m1, load(clipRecord + 0x40)));
    {
        const vec4f d = vsub(load(spE0), load(localProbe));
        store(hitOffset, d);
        store(spF0, vmove_xyz(d, vmulq(d, vrsqrt(1.0f, dot3(d, d)))));
    }
    {
        const vec4f d = vsub(load(localShoulder), load(localProbe));
        store(shoulderDir, vmove_xyz(d, vmulq(d, vrsqrt(1.0f, dot3(d, d)))));
    }
    const float hitY = spF0[1];
    const float shoulderY = shoulderDir[1];
    if (shoulderY < hitY) {
        std::memcpy(out, clipRecord + 0x40, 16);
        return 1;
    }
    if (!(hitY <= zero)) {
        return 0;
    }

    const float raw = ::vu0::ps2_div(::vu0::ps2_fmul(::kernel::iosGetASinfExact(shoulderY), 32768.0f), 3.1415925f);
    const int16_t angle = static_cast<int16_t>(::vu0::ps2_cvt_w_s(raw));
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(xRotQuat, angle, ::XUnitVector);
    store(rotQuat, quat_mul(load(xRotQuat), load(quatCell)));
    hitOffset[3] = one;
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(rotQuat), r0, r1, r2);
        store(out, mat4_mul_vec4(r0, r1, r2, vmove_w(load(probePos), VF00), load(hitOffset)));
    }
    return 1;
}

inline float solveTwoBoneIK(void* ikChain, void* posQuad, void* unused_a2, void* segUpper, void* segLower,
                            std::int32_t negate);

// Exact port of nico_player_colfit_Shoulder (RETAIL GAMECORE 0x40191A28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401854D0 -- the target search moved into colfitShoulderTarget and
// the arm is solved by solveTwoBoneIK into the colfit .bss block
// UPGRADED: mods -- nico_player_colfit_Shoulder is hookable
inline void nico_player_colfit_Shoulder(uint32_t* effectorWork) {
    AOM_MOD_HOOK(nico_player_colfit_Shoulder, effectorWork);
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    alignas(16) float target[4];
    const int32_t found = colfitShoulderTarget(target, effectorWork, bss + (0x7C90 - kBlockBase));
    *reinterpret_cast<int32_t*>(bss + (0x7CE4 - kBlockBase)) = found;
    if (found != 0) {
        *reinterpret_cast<float*>(bss + (0x7CE0 - kBlockBase)) =
            solveTwoBoneIK(effectorWork, target, bss + (0x7C90 - kBlockBase), bss + (0x7CD0 - kBlockBase),
                           bss + (0x7CC0 - kBlockBase), 0);
    }
}

// Exact port of nico_player_edgecolfit_HandEffector (RETAIL GAMECORE 0x401918A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40185960 -- two tool-coordinate fetches (.bss+0x7C90 flags 1, +0x7CA0
// flags 0) and the scaled effector-bone vector at .bss+0x7CB0
// UPGRADED: mods -- nico_player_edgecolfit_HandEffector is hookable
inline void nico_player_edgecolfit_HandEffector(uint32_t* effectorWork) {
    AOM_MOD_HOOK(nico_player_edgecolfit_HandEffector, effectorWork);
    using namespace vu0;
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    const uint32_t obj = effectorWork[0];
    alignas(16) float quat[4];
    ::manager::GetMotionNodeQuaternionPosToolCoord(quat, reinterpret_cast<float*>(bss + (0x7C90 - kBlockBase)),
                                                   static_cast<int>(obj), static_cast<int32_t>(effectorWork[5]), 1);
    ::manager::GetMotionNodeQuaternionPosToolCoord(quat, reinterpret_cast<float*>(bss + (0x7CA0 - kBlockBase)),
                                                   static_cast<int>(obj), static_cast<int32_t>(effectorWork[5]), 0);

    const uint32_t masked = effectorWork[5] & ~::manager::kMotionOptionNode;
    const uint32_t work = effectorWork[4];
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const uint32_t boneBase = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(work)->ikNodes;
    const vec4f bone = load(::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(boneBase)[masked].localOffset);
    const vec4f scale = load(layout->scale);
    // vmul.xyz: w keeps the bone vector's.
    store(bss + (0x7CB0 - kBlockBase), vec4f{bone.x * scale.x, bone.y * scale.y, bone.z * scale.z, bone.w});
}

// Exact port of nico_player_colfit_HandEffector (RETAIL GAMECORE 0x40191968)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401859A0 -- two tool-coordinate fetches (.bss+0x7CA0 flags 0, +0x7C90
// flags 1) and the scaled effector-bone vector at .bss+0x7CB0
// UPGRADED: mods -- nico_player_colfit_HandEffector is hookable
inline void nico_player_colfit_HandEffector(uint32_t* effectorWork) {
    AOM_MOD_HOOK(nico_player_colfit_HandEffector, effectorWork);
    using namespace vu0;
    extern uint32_t gPlayerColfitBlock[];
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;

    const uint32_t obj = effectorWork[0];
    alignas(16) float quat[4];
    ::manager::GetMotionNodeQuaternionPosToolCoord(quat, reinterpret_cast<float*>(bss + (0x7CA0 - kBlockBase)),
                                                   static_cast<int>(obj), static_cast<int32_t>(effectorWork[5]), 0);
    ::manager::GetMotionNodeQuaternionPosToolCoord(quat, reinterpret_cast<float*>(bss + (0x7C90 - kBlockBase)),
                                                   static_cast<int>(obj), static_cast<int32_t>(effectorWork[5]), 1);

    const uint32_t masked = effectorWork[5] & ~::manager::kMotionOptionNode;
    const uint32_t work = effectorWork[4];
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const uint32_t boneBase = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(work)->ikNodes;
    const vec4f bone = load(::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(boneBase)[masked].localOffset);
    const vec4f scale = load(layout->scale);
    // vmul.xyz: w keeps the bone vector's.
    store(bss + (0x7CB0 - kBlockBase), vec4f{bone.x * scale.x, bone.y * scale.y, bone.z * scale.z, bone.w});
}

}  // namespace gamecore
