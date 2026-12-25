#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include "worm_decls.h"
#include "worm_ik_work_struct.h"
#include "../../animation/ring_buffer_tail_tangents.h"  // pushSplineRingEntry
#include "../../math/interpolate_spline_position.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../../manager/motion/motion_ik_struct.h"

namespace gamecore {

// Exact port of ReflectIK_initWormDynamics (PREVIEW GAMECORE 0x40206238)
// independent FP pool.  UNRECOVERABLE: where the float sits in the C parameter list relative to
// the pointers cannot be decided from the code.  CHOICE: keep it first, as the previous
// signature had it, so the single call site keeps its argument order.
// UPGRADED: mods -- ReflectIK_initWormDynamics is hookable
inline void ReflectIK_initWormDynamics(float value, float* work, const float* srcA, const float* srcB,
                                       const float* srcC) {
    AOM_MOD_HOOK(ReflectIK_initWormDynamics, value, work, srcA, srcB, srcC);
    WormIKNode* const node = reinterpret_cast<WormIKNode*>(work);
    std::memcpy(node->pos, srcA, 16);
    // ZeroVector {0,0,0,0}  (reloc NAME, not the +0x10-skewed operand)
    node->unused_20[0] = 0.0f;
    node->unused_20[1] = 0.0f;
    node->unused_20[2] = 0.0f;
    node->unused_20[3] = 0.0f;
    std::memcpy(node->unused_00, srcB, 16);
    std::memcpy(node->unused_30, srcC, 16);
    node->limit = value;
}

// Exact port of initWormIKWork (RETAIL GAMECORE 0x40229798)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40206688 -- worm IK work size 0x18D0, its fields moved
// UPGRADED: mods -- initWormIKWork is hookable
// UNRECOVERABLE: the float's POSITION in the C parameter list is undecidable (independent PS2 EABI
// pools); CHOICE: appended last, which leaves the two integer parameters on a0/a1.
inline void initWormIKWork(uint32_t selfObj, uint64_t unreadA1, float initValue) {
    AOM_MOD_HOOK(initWormIKWork, selfObj, unreadA1, initValue);
    int32_t aiWork = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(selfObj))));
    uint32_t wormIKWork = (static_cast<uint32_t>(aiWork) + kWormIKWorkOffset + 3U) & 0xfffffff0U;
    WormIKWork* const worm = ::kernel::ps2mem::ps2ptr<WormIKWork>(wormIKWork);
    ::manager::CharacterClass* charWork = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(selfObj)));  // jal 0x400419e0, a0=selfObj (s0 at 0x402066d4)
    int skeleton = charWork->skeleton;     // PS2 pointer stored as int

    std::memset(worm, 0, sizeof(WormIKWork));
    worm->nodesSeeded = 0;

    const auto* kVec33040 = ::ZeroVector;
    const auto* kVec33060 = ::YUnitVector;
    for (int i = 0; i < 32; ++i) {
        ReflectIK_initWormDynamics(initValue, worm->node[i].unused_00, kVec33040, kVec33060, kVec33040);
        worm->nodeHit[i] = 0;
    }

    const ::manager::SkeletonRec* const skel =
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skeleton));
    int segmentCount = skel->nodeCount;
    worm->segmentCount = segmentCount;

    float totalLength = 0.0f;
    if (segmentCount > 0) {
        auto skeletonDataPtr = static_cast<int>(skel->nodes);
        auto* segmentVec =
            reinterpret_cast<const ::manager::SkeletonNode*>(static_cast<uintptr_t>(skeletonDataPtr))->localOffset;
        for (int i = 0; i < segmentCount; ++i) {
            const ::vu0::vec4f seg = ::vu0::load(segmentVec);
            totalLength += ::vu0::vsqrt(::vu0::dot3(seg, seg));
            segmentVec += 0x10;
        }
    }

    float avgLength = ::vu0::ps2_div(totalLength, static_cast<float>(segmentCount - 1));
    worm->boundDynamics[0] = 0x1.4p+3f;        // 0x41200000
    worm->boundDynamics[1] = -0x1.d66664p+2f;  // 0xC0EB3332
    worm->boundDynamics[2] = 0x1p-1f;          // 0x3F000000
    worm->reseedNodes = 1;
    worm->collisionDbRange = avgLength * 6.0f;

    for (int i = 0; i < 32; ++i) {
        worm->fallState[i].unused_08 = 0.0f;
        worm->fallState[i].yStep = 0.0f;
        worm->fallState[i].yVelocity = 0.0f;
        worm->fallState[i].bounceDamp = 0.0f;
    }

    worm->bankInterpSec = 2.0f;
    worm->ring.segLength = avgLength * charWork->layout.scale[0];
    worm->ring.head = 0;
    worm->ring.tail = 0;
    worm->ring.refill = 1;
}

// The head tangent the binary keeps in .bss (0x22030): HeadBase writes it, Head pushes it into the ring.
alignas(16) inline float gWormHeadTangent_bss22030[4] = {0.0f, 0.0f, 0.0f, 0.0f};

// Exact port of nico_calcWormGenealogicalNodeHeadBase (RETAIL GAMECORE 0x40229D80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40206BB8 -- the turn rate follows the layout's speed, a slerp toward GetQuaternionByAxisDirZX(+0xA10) while the +0xA00 flag is set
// UPGRADED: mods -- nico_calcWormGenealogicalNodeHeadBase is hookable
inline void nico_calcWormGenealogicalNodeHeadBase(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeHeadBase, obj);
    using namespace vu0;

    // `lwc1 fN,-14720(v0)` with v0 = 0x40230000: gcGlobalVar+0x190.
    const float frameSec = gcGlobal()->animeDelta;

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    alignas(16) float sp50[4];
    float sp60;
    float sp64;

    uint8_t* const charObj =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->characterObj);  // s0
    void* aiWork = GetSCRCharaAIWorkPtr(charObj);  // 40229dbc

    int32_t* const nodeIndex = reinterpret_cast<int32_t*>(wormGenealogicalNodeIndex);  // s5
    *nodeIndex = 0;                                                                    // 40229dc8

    WormIKWork* const ikWork = reinterpret_cast<WormIKWork*>(
        (reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~static_cast<uintptr_t>(0xF));

    // 40229dd4-40229df0: the `sq v0,16(s1)` is the delay slot of a plain beq, so it runs on both arms.
    const int nodeIdx = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex;
    const ::kernel::Mat4* nodeRec = &::kernel::ps2mem::ps2ptr<::kernel::Mat4>(
        reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->matrices)[nodeIdx];
    const int8_t gate = ikWork->nodesSeeded;
    store(ikWork->node[0].pos, load(nodeRec->m[3]));

    if (gate == 0) {
        // 4022a200-4022a208
        store(ikWork->attainXVector, VF00);
        ikWork->attainXVectorFlag = 0;
    } else {
        // 40229df4-40229e40: normalise (rec+0x10) - (rec+0x60) into sp+0.
        {
            const WormIKNode* rec = &ikWork->node[*nodeIndex];
            vec4f vf5 = load(rec->pos);
            vf5 = vmove_xyz(vf5, vsub(vf5, load(rec[1].pos)));
            vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, dot3(vf5, vf5))));
            store(sp0, vf5);
        }

        const float f21 = 0.0f;              // 40229e48
        if (f21 <= ikWork->bankInterpSec) {  // 40229e4c c.ole.s / bc1fl
            // 40229e58-40229ef4: a turn rate from the layout's speed.
            ::manager::LayoutClass* layout = ::manager::GetLayoutClass(charObj);
            float f20 = ikWork->bankInterpSec;
            const vec4f vel = load(layout->velocity);
            const float speed = vsqrt(dot3(vel, vel));  // 40229e80 vsqrt / cfc2 vc22
            uint8_t* motionRec =
                ::kernel::ps2mem::ps2ptr<uint8_t>(::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(
                                                      reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->skeleton)
                                                      ->nodes) +
                nodeIdx * 64 + 0x10;
            const vec4f seg = load(motionRec);
            const float segLen = vsqrt(dot3(seg, seg));  // 40229ebc
            float rate = ps2_div(segLen * layout->scale[2],
                                 speed);  // 40229ed4/ee0
            if (!(f21 < speed)) {         // 40229ed0/ee4
                rate = f20 * 10.0f;       // 40229ef4
            }

            // 40229efc-40229f44: the node quaternion's z axis into sp+16.
            const float* quatCell = ikWork->nodeQuat[*nodeIndex];
            store(sp10, quat_axis_z(load(quatCell)));

            if (f20 < rate) {  // 40229f48 c.olt.s / bc1tl
                f20 = rate;
            }

            if (ikWork->attainXVectorFlag != 0) {  // 40229f54/f58
                // 40229f60-4022a008: slerp toward the frame built on the +0xA10 axis.
                f20 = ::manager::getRatioFromInterp(f20, frameSec);
                ::kernel::GetQuaternionByAxisDirZX(sp20, sp10,
                                                   ikWork->attainXVector);  // 40229f7c
                float* q = ikWork->nodeQuat[*nodeIndex];
                store(sp30, load(q));
                const vec4f q0 = load(sp20);
                sp60 = dot4(q0, load(sp30));
                int32_t dotBits;
                std::memcpy(&dotBits, &sp60, 4);
                if (dotBits < 0) {  // 40229fc8 bgez on the stored word
                    store(sp30, vmulbc_x(load(sp30), qmtc2(-1.0f)));
                }
                const vec4f t = qmtc2(f20);
                const vec4f vf8 = vmove_w(VF00, vsubbc_x(VF00, t));  // vsubbc.w.x vf8,vf0,vf7
                store(q, vmaddbc_w(vmulabc_x(q0, t), load(sp30), vf8));
                const vec4f n = load(q);  // 4022a16c-4022a18c
                store(q, vmulq(n, vrsqrt(VF00.w, dot4(n, n))));
            } else {
                // 4022a018-4022a058: |dot(z axis, YUnitVector)| against 0x3F7AE147.
                const float dot = dot3(load(sp10), load(::YUnitVector));
                if (0.97999996f < std::fabs(dot)) {
                    // 4022a060-4022a0b8: Euler arm.
                    ::kernel::GetEulerYXZFromQuaternion(sp30, ikWork->nodeQuat[*nodeIndex]);
                    const float blended = getValueInterp(sp30[2], f21, f20, frameSec);
                    float* outQuat = ikWork->nodeQuat[*nodeIndex];
                    const float e0 = sp30[0];
                    const float e1 = sp30[1];
                    sp30[2] = blended;
                    ::kernel::GetQuaternionByEulerYXZ(outQuat, e0, e1, blended);  // 4022a0ac
                } else {
                    // 4022a0c0-4022a18c: slerp toward GetQuaternionByAxisDirZY(z axis, YUnitVector).
                    f20 = ::manager::getRatioFromInterp(f20, frameSec);
                    ::kernel::GetQuaternionByAxisDirZY(sp40, sp10, ::YUnitVector);
                    float* q = ikWork->nodeQuat[*nodeIndex];
                    store(sp50, load(q));
                    const vec4f q0 = load(sp40);
                    sp64 = dot4(q0, load(sp50));
                    int32_t dotBits;
                    std::memcpy(&dotBits, &sp64, 4);
                    if (dotBits < 0) {  // 4022a128
                        store(sp50, vmulbc_x(load(sp50), qmtc2(-1.0f)));
                    }
                    const vec4f t = qmtc2(f20);
                    const vec4f vf8 = vmove_w(VF00, vsubbc_x(VF00, t));
                    store(q, vmaddbc_w(vmulabc_x(q0, t), load(sp50), vf8));
                    const vec4f n = load(q);
                    store(q, vmulq(n, vrsqrt(VF00.w, dot4(n, n))));
                }
            }
        }

        // 4022a194-4022a1f4: the y axis into the .bss tangent, then the node's world quaternion.
        store(gWormHeadTangent_bss22030, quat_axis_y(load(ikWork->nodeQuat[*nodeIndex])));
        uint8_t* target =
            ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats) +
            nodeIdx * 16;
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(target), sp0, gWormHeadTangent_bss22030);
        ikWork->attainXVectorFlag = 0;  // 4022a1fc (delay slot)
    }

    // 4022a20c-4022a284: the shared tail.
    const int idx3 = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex;
    uint8_t* srcBase =
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats);
    store(ikWork->nodeQuat[*nodeIndex], load(srcBase + idx3 * 16));  // 4022a230 sq a0,2592(v1)

    float* finalQuat = ikWork->nodeQuat[*nodeIndex];
    const vec4f f14 = load(finalQuat);
    store(finalQuat, vmulq(f14, vrsqrt(VF00.w, dot4(f14, f14))));

    // 4022a268-4022a284 tail call, register order a0,a1,a2,a3,t0,t1,t2.
    ::manager::GetMotionMatrixOfTargetFromRoot(
        ::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->matrices),
        ::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->quats),
        static_cast<int32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->skeleton),
        ::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->localQuats),
        ::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->rootTrans),
        ::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->scale),
        static_cast<uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex));
}

// Exact port of nico_restartWormGenealogicalNodeFromOtherIK (RETAIL GAMECORE 0x4022A2B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40206F58 -- 48-byte ring entries that also carry each node's y axis
// UPGRADED: mods -- nico_restartWormGenealogicalNodeFromOtherIK is hookable
inline int32_t nico_restartWormGenealogicalNodeFromOtherIK(uint32_t obj_ptr) {
    AOM_MOD_HOOK(nico_restartWormGenealogicalNodeFromOtherIK, obj_ptr);
    using namespace vu0;

    const uint32_t obj =
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(obj_ptr));  // 4022a2c4 lw a0,0(a0)
    const auto work_base =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj))));
    WormIKWork* const work = ::kernel::ps2mem::ps2ptr<WormIKWork>((work_base + kWormIKWorkOffset + 3) & ~0xfu);  // t5

    WormIKRing* const ring = &work->ring;  // t0
    int32_t* const ringIdx = &ring->head;
    int8_t* const ringFill = &ring->refill;
    int8_t* const ringValid = ring->valid;     // t3 + 0x600
    const float* src = work->attainXVector;    // t1: the slot above node[31].pos, then -80 bytes each pass
    const float* quat = work->prevNodePos[0];  // t2: from vecC20[0] down, -16 bytes each pass
    alignas(16) uint8_t axis[16];              // sp+0

    for (int pass = 31; pass >= 0; --pass) {  // 4022a2f0 .. 4022a42c bgez t6
        store(axis, quat_axis_y(load(quat)));

        if (*ringFill != 0) {  // 4022a328
            WormIKRingEntry* e = ring->entry;
            for (int i = 31; i >= 0; --i) {  // 4022a348-4022a364
                store(e->pos, load(src));
                store(e->axis, load(axis));
                e += 1;
                ringValid[31 - i] = 1;
            }
            *ringFill = 0;  // 4022a36c
        }

        // 4022a370-4022a3d0: the squared distance from the previous entry, which nothing reads.
        int32_t idx = *ringIdx;
        idx = idx + 1;  // 4022a3d4 .. 4022a3e4 movz
        if ((idx ^ 32) == 0) {
            idx = 0;
        }
        quat -= 4;  // 4022a3e0
        *ringIdx = idx;
        ringValid[idx] = 0;  // 4022a3f0 sb zero,1536(idx + t0 + 13)

        store(ring->entry[*ringIdx].pos, load(src));  // 4022a3f4-4022a410
        src -= 20;
        store(ring->entry[*ringIdx].axis, load(axis));  // 4022a414-4022a430
    }

    work->nodesSeeded = 1;  // 4022a43c
    return 1;
}

// Exact port of nico_calcWormGenealogicalNodeNextBase (RETAIL GAMECORE 0x4022A448)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40207068 -- the spline sample also returns a direction, which steers the node
// UPGRADED: mods -- nico_calcWormGenealogicalNodeNextBase is hookable
inline void nico_calcWormGenealogicalNodeNextBase(uint8_t* params) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeNextBase, params);
    uint32_t* p = reinterpret_cast<uint32_t*>(params);
    const uint32_t obj = p[0];
    const uint32_t aiWork =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj))));
    const uint32_t workBase = (aiWork + kWormIKWorkOffset + 3) & ~0xfu;
    WormIKWork* const work = ::kernel::ps2mem::ps2ptr<WormIKWork>(workBase);
    const int32_t* const nodeIndex = reinterpret_cast<const int32_t*>(wormGenealogicalNodeIndex);

    if (work->nodesSeeded == 0) {
        // 4022a658-4022a6a8
        const int32_t g = *nodeIndex;
        ::vu0::store(work->node[g].pos, ::vu0::load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(p[2])[p[5]].m[3]));
        ::vu0::store(work->nodeQuat[*nodeIndex], ::vu0::load(&::kernel::ps2mem::ps2ptr<::vu0::vec4f>(p[3])[p[5]]));
        return;
    }

    // 4022a490-4022a4c8: the length of the node's segment.
    const ::vu0::vec4f seg = ::vu0::load(::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
                                             ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(p[4])->nodes)[p[5]]
                                             .localOffset);
    const float length = ::vu0::vsqrt(::vu0::dot3(seg, seg));

    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const float scale = layout->scale[2];

    alignas(16) uint8_t outPos[16];  // sp+0
    alignas(16) uint8_t outDir[16];  // sp+16
    const int32_t g0 = *nodeIndex;
    const int result =
        ::interpolateSplinePosition(outPos, outDir, &work->ring, reinterpret_cast<const uint8_t*>(work->node[g0].pos),
                                    length * scale);  // 4022a508

    const int32_t g = *nodeIndex;
    WormIKNode* const rec = &work->node[g];
    ::kernel::Mat4* const nodeMats = reinterpret_cast<::kernel::Mat4*>(static_cast<uintptr_t>(p[2]));
    uint8_t* const toPos = reinterpret_cast<uint8_t*>(nodeMats[p[5]].m[3]);
    uint8_t* const quat = reinterpret_cast<uint8_t*>(work->nodeQuat[g - 1]);
    uint8_t* const recPos = reinterpret_cast<uint8_t*>(rec->pos);
    uint8_t* const prevPos = reinterpret_cast<uint8_t*>(rec[-1].pos);
    if (result != 0) {
        ::interpSplinePosition(recPos, params, prevPos, toPos, quat, outPos, 180.0f, outDir);  // 4022a560
    } else {
        ::interpSplinePosition(recPos, params, prevPos, toPos, quat, reinterpret_cast<uint8_t*>(rec[1].pos), rec->limit,
                               nullptr);  // 4022a5b8
    }

    // 4022a5c4-4022a64c: the node quaternion = bone * (block+0xA10), renormalised.
    const int32_t g2 = *nodeIndex;
    const float* q1 = work->nodeQuat[g2 - 1];
    const float* q2 = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(p[5] * 0x10 + p[1]));
    float* resultQuat = work->nodeQuat[g2];
    ::vu0::store(resultQuat, ::vu0::quat_mul(::vu0::load(q2), ::vu0::load(q1)));
    const ::vu0::vec4f r = ::vu0::load(work->nodeQuat[*nodeIndex]);
    ::vu0::store(work->nodeQuat[*nodeIndex], ::vu0::vmulq(r, ::vu0::vrsqrt(::vu0::VF00.w, ::vu0::dot4(r, r))));
}

// Exact port of nico_calcWormGenealogicalNodeNext (RETAIL GAMECORE 0x4022B708)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402083D8 -- worm IK work fields +0x20
// UPGRADED: mods -- nico_calcWormGenealogicalNodeNext is hookable
inline void nico_calcWormGenealogicalNodeNext(uint8_t* params) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeNext, params);
    uint32_t* p = reinterpret_cast<uint32_t*>(params);
    uint32_t obj = p[0];  // 4022b71c lw a0,0(s0)
    uint32_t aiWork = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(obj))))));  // 4022b718
    uint32_t workBase = (aiWork + kWormIKWorkOffset + 3) & ~0xfu;
    WormIKWork* const work = ::kernel::ps2mem::ps2ptr<WormIKWork>(workBase);

    nico_calcWormGenealogicalNodeNextBase(params);  // 4022b72c, a0 = params

    // 4022b734 `lb v1,4763(s0)` runs AFTER the call returns, so it sees whatever the Base left.
    if (work->reseedNodes != 0) {                                                          // 4022b740 beq
        int32_t globalIdx = *reinterpret_cast<const int32_t*>(wormGenealogicalNodeIndex);  // 4022b748
        // 0x4022B74C reads the quad before v0 is re-used as the node pointer.
        std::memcpy(work->prevNodePos[globalIdx], work->node[globalIdx].pos, 16);  // 4022b770 / 4022b77c
        std::memcpy(work->node[globalIdx].unused_20, ::ZeroVector, 16);            // 4022b778
        work->nodeHit[globalIdx] = 0;                                              // 4022b780
        work->nodeSlid[globalIdx] = 0;                                             // 4022b784
        work->nodeSettled[globalIdx] = 0;                                          // 4022b788
    }
    // 4022b78c..4022b7a0 -- OUTSIDE the branch: the `beq` above targets 0x4022B78C, so the
    // counter is bumped on both paths.
    *reinterpret_cast<int32_t*>(wormGenealogicalNodeIndex) =
        *reinterpret_cast<const int32_t*>(wormGenealogicalNodeIndex) + 1;  // 4022b79c/4022b7a0
}

// Exact port of nico_calcWormGenealogicalNodeHead (RETAIL GAMECORE 0x4022A6D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402072D8 -- the ring push moved into pushSplineRingEntry and carries the head tangent
// UPGRADED: mods -- nico_calcWormGenealogicalNodeHead is hookable
inline void nico_calcWormGenealogicalNodeHead(uint8_t* params) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeHead, params);
    using namespace vu0;
    const uint32_t* p = reinterpret_cast<const uint32_t*>(params);

    void* aiWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<uint8_t>(p[0]));  // 4022a6e4
    WormIKWork* const work =
        reinterpret_cast<WormIKWork*>((reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~uintptr_t(0xF));
    int32_t* const nodeIndex = reinterpret_cast<int32_t*>(wormGenealogicalNodeIndex);

    if (work->nodesSeeded != 0) {                       // 4022a6fc beql
        nico_calcWormGenealogicalNodeHeadBase(params);  // 4022a704
        pushSplineRingEntry(&work->ring, reinterpret_cast<const uint8_t*>(work->node[1].pos),
                            reinterpret_cast<const uint8_t*>(gWormHeadTangent_bss22030));  // 4022a718
    } else {
        // 4022a728-4022a768
        *nodeIndex = 0;
        store(work->node[0].pos, load(::kernel::ps2mem::ps2ptr<::kernel::Mat4>(p[2])[p[5]].m[3]));
        store(work->nodeQuat[*nodeIndex], load(&::kernel::ps2mem::ps2ptr<::vu0::vec4f>(p[3])[p[5]]));
    }

    if (work->reseedNodes != 0) {  // 4022a76c
        // 4022a778-4022a7e4: restart the node and clear the 32 bank records.
        const int32_t g = *nodeIndex;
        WormIKNode* const rec = &work->node[g];
        const vec4f pos = load(rec->pos);
        store(rec->unused_20, load(::ZeroVector));  // 4022a7b0
        store(work->prevNodePos[g], pos);
        work->nodeHit[g] = 0;
        work->nodeSlid[g] = 0;
        work->nodeSettled[g] = 0;
        for (int i = 0; i < 32; ++i) {
            work->fallState[i].unused_08 = 0.0f;
            work->fallState[i].yStep = 0.0f;
            work->fallState[i].yVelocity = 0.0f;
            work->fallState[i].bounceDamp = 0.0f;
        }
        work->anyNodeHit = 0;  // 4022a7e4
    }

    *nodeIndex = *nodeIndex + 1;  // 4022a7e8-4022a800
}

// Exact port of nico_calcWormGenealogicalNodeTailBase (RETAIL GAMECORE 0x4022A810)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402074F8 -- worm IK work fields +0x20
// UPGRADED: mods -- nico_calcWormGenealogicalNodeTailBase is hookable
inline void nico_calcWormGenealogicalNodeTailBase(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeTailBase, obj);
    using namespace vu0;

    uint8_t* const charObj = ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(obj));
    void* aiWork = GetSCRCharaAIWorkPtr(charObj);
    WormIKWork* const ikWork = reinterpret_cast<WormIKWork*>(
        (reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~static_cast<uintptr_t>(0xF));
    uint8_t* const layout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(charObj));  // 4022a848
    ::manager::LayoutClass* const layoutObj = reinterpret_cast<::manager::LayoutClass*>(layout);
    int32_t* const nodeIndex = reinterpret_cast<int32_t*>(wormGenealogicalNodeIndex);

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    alignas(16) float sp50[4];
    *reinterpret_cast<uint64_t*>(sp40) = kWormTailNegZPoint[0];
    *reinterpret_cast<uint64_t*>(&sp40[2]) = kWormTailNegZPoint[1];

    {
        const int32_t i = *nodeIndex;
        vec4f r0, r1, r2;
        quat_matrix_rows(load(ikWork->nodeQuat[i]), r0, r1, r2);  // 4022a89c-4022a8f8
        store(sp0, r0);
        store(sp10, r1);
        store(sp20, r2);
        store(sp30, vmove_w(load(ikWork->node[i].pos), VF00));  // 4022a90c
    }
    {
        const int32_t i = *nodeIndex;
        const vec4f v = load(sp40);
        vec4f acc = vmulabc_x(load(sp0), v);
        acc = vmaddabc_y(acc, load(sp10), v);
        acc = vmaddabc_z(acc, load(sp20), v);
        store(ikWork->node[i + 1].pos, vmaddbc_w(acc, load(sp30), v));  // 4022a95c
        store(ikWork->nodeQuat[i + 1], VF00);                           // 4022a970
    }

    void* aiWork2 = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(obj)));
    WormIKWork* const ikWorkRefetched = reinterpret_cast<WormIKWork*>(
        (reinterpret_cast<uintptr_t>(aiWork2) + kWormIKWorkOffset + 3) & ~static_cast<uintptr_t>(0xF));
    nico_calcWormGenealogicalNodeNextBase(obj);  // 4022a988

    if (ikWorkRefetched->reseedNodes != 0) {  // 4022a990
        const int32_t g = *nodeIndex;
        WormIKNode* const rec = &ikWorkRefetched->node[g];
        const vec4f pos = load(rec->pos);
        store(rec->unused_20, load(::ZeroVector));  // 4022a9dc
        store(ikWorkRefetched->prevNodePos[g], pos);
        ikWorkRefetched->nodeHit[g] = 0;
        ikWorkRefetched->nodeSlid[g] = 0;
        ikWorkRefetched->nodeSettled[g] = 0;
    }
    *nodeIndex = *nodeIndex + 1;  // 4022a9f8

    auto quatOf = [layoutObj] { return ::kernel::ps2mem::ps2ptr<uint8_t>(layoutObj->quatPtr.addr); };
    if (ikWork->nodesSeeded == 0) {  // 4022a9fc
        uint8_t* const dir = reinterpret_cast<uint8_t*>(sp50);
        store(dir, vsub(load(ikWork->node[0].pos), load(ikWork->node[1].pos)));
        const vec4f d = load(dir);
        store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
        *reinterpret_cast<float*>(dir + 12) = 1.0f;  // 4022aa50
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(quatOf()), reinterpret_cast<const float*>(dir),
                                           reinterpret_cast<const float*>(::YUnitVector));  // 4022aa54
    }
    uint8_t* const quat = quatOf();  // 4022aa5c
    const vec4f q = load(quat);
    store(quat, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));
}
// Exact port of nico_calcWormGenealogicalNodeTail (RETAIL GAMECORE 0x4022B7B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208480 -- worm IK work fields +0x20
// UPGRADED: mods -- nico_calcWormGenealogicalNodeTail is hookable
inline void nico_calcWormGenealogicalNodeTail(uint8_t* obj) {
    AOM_MOD_HOOK(nico_calcWormGenealogicalNodeTail, obj);
    using namespace vu0;

    void* aiWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(obj)));
    WormIKWork* const ikWork = reinterpret_cast<WormIKWork*>(
        (reinterpret_cast<uintptr_t>(aiWork) + kWormIKWorkOffset + 3) & ~static_cast<uintptr_t>(0xF));
    int32_t* const nodeIndex = reinterpret_cast<int32_t*>(wormGenealogicalNodeIndex);

    const int8_t gate = ikWork->reseedNodes;  // 4022b7e0, read before the call
    nico_calcWormGenealogicalNodeTailBase(obj);
    ikWork->reseedNodes = 0;  // 4022b7f8
    if (gate == 0) {
        return;
    }

    const int32_t g = *nodeIndex;
    WormIKNode* const rec = &ikWork->node[g];
    const vec4f pos = load(rec->pos);
    store(rec->unused_20, load(::ZeroVector));  // 4022b82c
    store(ikWork->prevNodePos[g], pos);
    ikWork->nodeHit[g] = 0;
    ikWork->nodeSlid[g] = 0;
    ikWork->nodeSettled[g] = 0;
    ikWork->nodesSeeded = 1;
    ikWork->allSettled = 0;
    ikWork->segmentCount = *nodeIndex;  // 4022b850
}

}  // namespace gamecore
