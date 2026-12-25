#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include <new>
#include "../../kernel/math/vu0_intrinsics.h"
#include "build_node_local_matrix.h"  // buildNodeLocalMatrix + shared callee decls
#include "../character/character_class_struct.h"
#include "../motion/motion_ik_struct.h"
#include "root_fit_node_param_struct.h"

namespace kernel {}  // namespace kernel

namespace manager {
extern int32_t DldSysUndefSymbol;
void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param, std::uint8_t* pos,
                     std::uint8_t* rot);  // 0x402333e8
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int nodeIdx, std::int32_t nameOrId,
                                         int flags);  // 0x40237548
inline void GetPlaneFittingPoint(vu0::vec4f* out, const vu0::vec4f& plane,
                                 const vu0::vec4f& point);                       // 0x402ae2e0
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);     // 0x402ac700 (1-arg canonical)
inline float GetPointDistanceFromPlane(const float* plane, const float* point);  // 0x402ae0a0
inline std::int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos,
                                         std::int32_t* finder);  // 0x402a0af8
}  // namespace manager

namespace manager {
namespace rootfit_siblings_detail {

// GetCharSuspension1D — exact port of GetCharSuspension1D (0x40242c28, reloc2
inline float GetCharSuspension1D(float target, float current, float center, float travel, float baseGain,
                                 float dropGain, float riseGain, float damping, float* a0vel, float sp0,
                                 float sp8) {                     // 0x40242c28
    float delta = target - current;
    const bool below = (delta < 0.0f);
    const float kBlend = 1.0f - baseGain;
    delta = delta * 30.0f;
    float k = below ? (dropGain * kBlend) : (riseGain * kBlend);
    k = baseGain + k;
    *a0vel = *a0vel + delta * k;                                  // add.s + swc1 0(a0)
    const float v = *a0vel * damping;
    float newPos = current + v * sp0;
    *a0vel = v;
    const float rel = newPos - center;
    if (rel < 0.0f) {
        if (travel < -rel) {
            newPos = -travel + center;
            *a0vel = (newPos - current) * sp8 * damping;          // sub.s ; mul.s ; mul.s ; swc1
        }
    } else {
        if (travel < rel) {            // c.olt.s f3,f1
            newPos = travel + center;  // add.s f15,f3,f14
            *a0vel = (newPos - current) * sp8 * damping;
        }
    }
    return newPos;  // mov.s f0,f15
}

}  // namespace rootfit_siblings_detail
}  // namespace manager

// Exact port of rootFitSiblingEdgeHandler (RETAIL MANAGER 0x40265A38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40260528 -- node bytes +0x20 (ground ray) and +0x21 (vertical shift) gate the two passes
// UPGRADED: mods -- rootFitSiblingEdgeHandler is hookable
extern "C" void rootFitSiblingEdgeHandler(std::uint8_t* pointBuf, std::int32_t srcObj, const std::uint8_t* fitFrame,
                                          std::int32_t optionNode, float deltaTime, float invDeltaTime) {  // 0x40260528
    AOM_MOD_HOOK(rootFitSiblingEdgeHandler, pointBuf, srcObj, fitFrame, optionNode, deltaTime, invDeltaTime);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using manager::rootfit_siblings_detail::GetCharSuspension1D;

    const float f23 = deltaTime;                 // mov.s f23,f12
    const float f24 = invDeltaTime;              // mov.s f24,f13
    const std::uint8_t* const plane = fitFrame;  // plane (HOST: the dispatcher's s8 frame)
    const std::uint32_t nodeParamAddr = static_cast<std::uint32_t>(optionNode);  // option node (param block)
    const ::manager::RootFitNodeParam* const nodeParam = ps2ptr<const ::manager::RootFitNodeParam>(nodeParamAddr);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(srcObj)));  // jal 0x002419e0

    // The s8 frame vec area (s8+0x00..0x13f), in the low-4GB arena: ClipCollisionFinder takes s8+0xb0 as a 32-bit word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x140, 0x10);
    std::uint8_t* const frame = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const rootMat0 = reinterpret_cast<float*>(frame + 0x10);
    float* const rootMat1 = reinterpret_cast<float*>(frame + 0x20);
    float* const rootMat2 = reinterpret_cast<float*>(frame + 0x30);
    float* const rootMat3 = reinterpret_cast<float*>(frame + 0x40);
    float* const invRootMat0 = reinterpret_cast<float*>(frame + 0x50);
    float* const invRootMat1 = reinterpret_cast<float*>(frame + 0x60);
    float* const invRootMat2 = reinterpret_cast<float*>(frame + 0x70);
    float* const invRootMat3 = reinterpret_cast<float*>(frame + 0x80);
    float* const origRoot = reinterpret_cast<float*>(frame + 0x90);
    float* const nodeQuat = reinterpret_cast<float*>(frame + 0xa0);
    std::uint8_t* const clipHit = frame + 0xb0;
    std::uint8_t* const normalOfs = frame + 0xb0;
    float* const newRoot = reinterpret_cast<float*>(frame + 0xc0);
    float* const localNewRoot = reinterpret_cast<float*>(frame + 0xc0);
    float* const localRoot = reinterpret_cast<float*>(frame + 0xd0);
    float* const localOrigRoot = reinterpret_cast<float*>(frame + 0xd0);
    float* const suspendedRoot = reinterpret_cast<float*>(frame + 0xe0);
    float* const hitPos = reinterpret_cast<float*>(frame + 0xf0);
    float* const localPrevRoot = reinterpret_cast<float*>(frame + 0xf0);
    std::uint8_t* const rayFrom = frame + 0x100;
    std::uint8_t* const rayTo = frame + 0x110;
    float* const fromOfs = reinterpret_cast<float*>(frame + 0x120);
    float* const toOfs = reinterpret_cast<float*>(frame + 0x130);

    // --- [0x059c..0x0618] M1 = quat rows + translation row (w=1) at s8+0x10 ---
    {
        vec4f r0, r1, r2;
        vu0::quat_rows(load(ps2ptr<std::uint8_t>(cc->layout.quatPtr.addr)), r0, r1,
                       r2);  // vf11 = *(*(s1+0x13c))
        store(rootMat0, r0);
        store(rootMat1, r1);
        store(rootMat2, r2);
        vec4f r3 = load(cc->layout.rootPos);  // lqc2 vf4,0(s1+0x40)
        r3.w = VF00.w;                        // vmove.w vf4,vf0 -> 1.0f
        store(rootMat3, r3);

        // --- [0x061c..0x0694] TRANSPOSE -> M2 (inverse) at s8+0x50 ---
        const vec4f vf24 = load(rootMat3);                                    // lqc2 vf24,48(s8+0x10)
        const float vf25x = VF00.x - VF00.w;                                  // vsubbc.x.w vf25,vf0,vf0 -> -1.0f
        vec4f vf28 = {vf24.x * vf25x, vf24.y * vf25x, vf24.z * vf25x, 0.0f};  // vmulbc.xyz.x (w fresh=0)
        vf28.w = vf28.w - vf28.w;                                             // vsub.w vf28,vf28,vf28 -> 0
        // pextlw/pextuw/pcpyld/pcpyud with t3 = qmfc2(vf0) = {0,0,0,1}:
        const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};  // pcpyld t0 -> col0 (w = vf0.x = 0)
        const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};  // pcpyud t1 -> col1
        const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};  // pcpyld t2 -> col2
        vec4f vf29 = vmulabc_x(c0, vf28);             // vmulabc.xyzw.x ACC,vf24,vf28
        vf29 = vmaddabc_y(vf29, c1, vf28);            // vmaddabc.xyzw.y
        vf29 = vmaddabc_z(vf29, c2, vf28);            // vmaddabc.xyzw.z
        vf29 = vmaddbc_w(vf29, VF00, vf28);           // vmaddbc.xyzw.w vf29,vf0,vf28
        vf29.w = vf29.w - vf29.w;                     // vsub.w -> 0
        vf29.w = vf29.w + VF00.w;                     // vadd.w -> 1
        store(invRootMat0, c0);
        store(invRootMat1, c1);
        store(invRootMat2, c2);
        store(invRootMat3, vf29);
    }

    // --- [0x0698..0x06c0] save original root row + GetMotionMatrix ---
    std::memcpy(origRoot, cc->layout.rootPos,
                16);  // lq/sq *(s1+0x40) -> s8+0x90
    std::uint8_t* const ccRootPos = reinterpret_cast<std::uint8_t*>(&cc->layout.rootPos[0]);  // s8[0x148]
    manager::GetMotionMatrix(static_cast<std::int32_t>(cc->layout.nodeMatrices2.addr),
                             static_cast<std::int32_t>(cc->layout.nodeQuats.addr), cc->skeleton,
                             static_cast<std::int32_t>(cc->snapNodeQuaternions),
                             reinterpret_cast<std::uint8_t*>(&cc->layout.rootPos[0]),
                             reinterpret_cast<std::uint8_t*>(&cc->layout.scale[0]));  // t0/t1 (PS2 cc cells)

    // --- [0x06c4..0x0768] packed-ref resolves (count + node) ---
    const std::int32_t SENT = ::manager::DldSysUndefSymbol;  // DldSysUndefSymbol sentinel
    const std::uint32_t op = nodeParam->fitNodes.word;       // lw a2,0(s4)
    const std::uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::int32_t parent = (back != 0) ? *ps2ptr<std::int32_t>(nodeParamAddr - back) : 0;
    const ::kernel::SheetHeader* const parentSheet =
        ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(parent));
    std::int32_t cnt;  // s8[0x14c]
    if (parent == 0 || parent == SENT)
        cnt = 0;
    else
        cnt = static_cast<std::int32_t>(parentSheet->count);
    std::int32_t node;  // s8[0x150]
    if (parent == 0 || parent == SENT)
        node = 0;
    else
        node = static_cast<std::int32_t>(parentSheet->dataAdrs) +
               static_cast<std::int32_t>((op >> ::kernel::ps2mem::kBackRefIndexShift) &
                                         ::kernel::ps2mem::kBackRefIndexMask) *
                   static_cast<std::int32_t>(parentSheet->type->recordSize);

    // --- [0x076c..0x07c8] scalars + dynamic allocas ---
    const float scaleX = cc->layout.scale[0];
    const float probeLen = nodeParam->probeLength * scaleX;
    float normalShift = 0.0f;
    std::uint8_t* allocA = nullptr;
    std::uint8_t* allocB = nullptr;
    std::uint8_t* allocC = nullptr;                          // s8[0x168] ((cnt*4+15)&~15)
    if (cnt > 0) {
        allocA = static_cast<std::uint8_t*>(::operator new(static_cast<std::size_t>(cnt) * 16));
        allocB = static_cast<std::uint8_t*>(::operator new(static_cast<std::size_t>(cnt) * 16));
        allocC = static_cast<std::uint8_t*>(::operator new(static_cast<std::size_t>((cnt * 4 + 15) & ~15)));
    }

    // --- [0x07cc..0x098c] MAIN per-bone loop (blez a3 skips when cnt <= 0) ---
    if (cnt > 0) {
        const float negProbeLen = -probeLen;                              // neg.s f22,f21
        std::int32_t* const finder = &cc->collisionFinderCount;           // s8[0x16c]
        std::int32_t listCursor = node;                                   // s8[0x154], += 8 per iter
        std::int32_t* flagCur = reinterpret_cast<std::int32_t*>(allocC);  // s2 (HOST alloca cursor)
        for (std::int32_t idx = 0; idx < cnt; ++idx) {                    // s8[0x158]
            const std::int32_t boneOffset = idx << 4;                     // sll s5,idx,4
            // a0 is the ADDRESS of the packed ref (`lw a2,0(a0)` at 0x400ce448).
            const std::int32_t focus = manager::GetSkeletonFocusNode(
                ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(listCursor)));  // jal 0x0027e438
            std::uint8_t* const boneOut = allocA + boneOffset;                   // addu s0,allocA,s5 (HOST)
            bool toolCoord = true;
            if (focus > 0 && (focus & ::manager::kMotionOptionNode) != 0) {  // blez / and 0x10000
                const std::int32_t ikIndex =
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(focus) & ~::manager::kMotionOptionNode);
                const ::manager::MotionIkInfo* const rec = ps2ptr<const ::manager::MotionIkInfo>(
                    static_cast<std::uint32_t>(cc->ikInfos + ikIndex * 0xd0));  // 13*16 stride (sll/addu chain)
                if (rec->settled != 0) {                                        // lb v1,196(a0)
                    std::memcpy(boneOut, rec->legPos, 16);                      // lq v0,80(a0) ; sq v0,0(s0)
                    toolCoord = false;
                }
            }
            if (toolCoord) {  // jal 0x00237548
                manager::GetMotionNodeQuaternionPosToolCoord(nodeQuat, reinterpret_cast<float*>(boneOut),
                                                             static_cast<int>(srcObj), focus,
                                                             1);  // a2=*(s8+0x144), a3=focus, t0=1
            }
            manager::GetPlaneFittingPoint(reinterpret_cast<vu0::vec4f*>(boneOut),  // jal 0x002ae2e0 (in place)
                                          *reinterpret_cast<const vu0::vec4f*>(plane),
                                          *reinterpret_cast<const vu0::vec4f*>(boneOut));
            *flagCur = 0;
            const std::int32_t* hit = nullptr;
            if (nodeParam->probeEnable != 0) {
                store(fromOfs, vmulbc_xyz_x(load(plane), qmtc2(probeLen)));
                store(toOfs, vmulbc_xyz_x(load(plane), qmtc2(negProbeLen)));
                store(rayFrom, vadd_xyz(load(boneOut), load(fromOfs)));  // ray from
                store(rayTo, vadd_xyz(load(boneOut), load(toOfs)));      // ray to
                hit = ::manager::ClipCollisionFinder(clipHit, rayFrom, rayTo, finder);
            }
            if (hit != 0) {
                // jal 0x002ac700 — binary a1 = 0x40033070 (dead arg; 0x402ac700 reads only *(a0+0x30))
                const float slope = manager::GetGeometryPointerSurfaceSlopeDegree(
                    reinterpret_cast<::manager::GeometryPointer*>(clipHit));
                if (slope < nodeParam->maxSlopeDeg) {                         // c.olt.s f0,f1
                    const float dist = ::manager::GetPointDistanceFromPlane(  // jal 0x002ae0a0
                        reinterpret_cast<const float*>(plane), hitPos);
                    *flagCur = 1;                                  // sw 1,0(s2)
                    std::memcpy(allocB + boneOffset, hitPos, 16);  // sq hit quad (bc1t delay — always)
                    if (!(normalShift <= dist))
                        normalShift = dist;  // c.ole.s ; keep min
                }
            }
            ++flagCur;        // addiu s2,s2,4
            listCursor += 8;  // addiu a0,a0,8
        }
    }

    // --- [0x0990..0x0a08] root offset along the plane normal ---
    normalShift = normalShift + nodeParam->rootOffset;                // add.s f20,f20,*(s4+4)
    store(normalOfs, vmulbc_xyz_x(load(plane), qmtc2(normalShift)));  // plane.xyz * f20
    store(newRoot, vadd_xyz(load(ccRootPos), load(normalOfs)));       // *(s1+0x40) + offset
    store(localRoot, mat4_mul_vec4(load(invRootMat0), load(invRootMat1), load(invRootMat2), load(invRootMat3),
                                   load(newRoot)));  // M2 * s8[0xc0]
    localRoot[1] -= cc->motionInterpRootOfs[1];

    // --- [0x0a0c..0x0b1c] suspension / direct write branch ---
    if (cc->rootFitApplied == 0) {
        cc->suspensionVelocity = 0.0f;
        store(cc->suspensionRootPos, mat4_mul_vec4(load(rootMat0), load(rootMat1), load(rootMat2), load(rootMat3),
                                                   load(localRoot)));  // M1 * s8[0xd0]
        std::memcpy(ccRootPos, newRoot, 16);                           // *(s1+0x40) = s8[0xc0]
    } else {
        std::memcpy(suspendedRoot, localRoot, 16);  // sq v1,224(s8) (delay-slot quad)
        store(localPrevRoot, mat4_mul_vec4(load(invRootMat0), load(invRootMat1), load(invRootMat2), load(invRootMat3),
                                           load(cc->suspensionRootPos)));
        const float suspendedY = GetCharSuspension1D(  // jal 0x00242c28
            /*f12*/ localRoot[1],
            /*f13*/ localPrevRoot[1],
            /*f14*/ localRoot[1],  // mov.s f14,f12
            /*f15*/ nodeParam->suspensionTravel,
            /*f16*/ 0.0f,  // mtc1 zero,f16
            /*f17*/ nodeParam->suspensionDropGain,
            /*f18*/ nodeParam->suspensionRiseGain,
            /*f19*/ nodeParam->suspensionDamping,
            /*a0 */ &cc->suspensionVelocity,
            /*sp0*/ f23, /*sp8*/ f24);
        suspendedRoot[1] = suspendedY;  // swc1 f0,228(s8)
        cc->suspensionRootDelta = localRoot[1] - localPrevRoot[1];
        suspendedRoot[1] += cc->motionInterpRootOfs[1];  // add.s + swc1
        store(ccRootPos, mat4_mul_vec4(load(rootMat0), load(rootMat1), load(rootMat2), load(rootMat3),
                                       load(suspendedRoot)));  // *(s1+0x40) = M1 * s8[0xe0]
    }

    // --- [0x0b20..0x0c80] per-bone Y blend + fitted output (only when a0 != 0) ---
    if (pointBuf != nullptr) {
        store(localOrigRoot, mat4_mul_vec4(load(invRootMat0), load(invRootMat1), load(invRootMat2), load(invRootMat3),
                                           load(origRoot)));  // M2 * original root row
        store(localNewRoot, mat4_mul_vec4(load(invRootMat0), load(invRootMat1), load(invRootMat2), load(invRootMat3),
                                          load(ccRootPos)));  // M2 * new root row
        const float dY = localNewRoot[1] -                    // sub.s f1,f2,f0
                         localOrigRoot[1];
        if (nodeParam->applyNodeFit == 0) {
            for (std::int32_t i = 0; i < cnt; ++i)
                std::memcpy(allocB + i * 16, allocA + i * 16, 16);
        } else if (cnt > 0) {
            std::uint8_t* boneY = allocA + 4;  // &A[0].y (HOST alloca)
            const std::int32_t* fl = reinterpret_cast<const std::int32_t*>(allocC);
            std::uint8_t* bo = allocB;
            for (std::int32_t i = 0; i < cnt; ++i) {
                *reinterpret_cast<float*>(boneY) += dY;  // A[i].y += dY
                if (*fl == 0)                            // no hit recorded:
                    std::memcpy(bo, boneY - 4, 16);      //   B[i] = A[i] (lq -4(v1))
                ++fl;
                boneY += 16;
                bo += 16;
            }
        }
        const float fA = localNewRoot[1] - cc->motionInterpRootOfs[1];  // sub.s
        const float fB = cc->layout.invScale[1];                        // lwc1 f1,164(s1)
        const vec4f m0 = load(invRootMat0), m1 = load(invRootMat1);     // M2 rows -> vf4..vf7
        const vec4f m2 = load(invRootMat2), m3 = load(invRootMat3);
        std::uint32_t lp = static_cast<std::uint32_t>(node);  // a0 = s8[0x150] (list base)
        const std::uint8_t* bp = allocB;                      // a1 = s8[0x164] (HOST alloca)
        for (std::int32_t k = cnt - 1; k != -1; --k) {        // beql cnt-1,-1 skip
            std::uint8_t* const outAdr =
                pointBuf + ((ps2ptr<::manager::MotRootHeightAdjustNodeDef>(lp)->outputFocus.word >> 14) &
                            0xfff0u);                           // node idx * 16
            vec4f v = mat4_mul_vec4(m0, m1, m2, m3, load(bp));  // M2 * B[k]
            v.y = v.y - fA;                                     // vsubbc.y.x vf1,vf1,vf8
            v.y = v.y * fB;                                     // vmulbc.y.x vf1,vf1,vf9
            store(outAdr, v);                                   // sqc2 vf1,0(v0)
            lp += 8;
            bp += 16;  // addiu a0,8 ; addiu a1,16
        }
    }

    if (allocA)
        ::operator delete(allocA);  // lw sp,348(s8) (alloca unwind)
    if (allocB)
        ::operator delete(allocB);
    if (allocC)
        ::operator delete(allocC);
}

// Exact port of rootFitSiblingFinalStep (RETAIL MANAGER 0x40266548)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40261000 -- character class offsets
// UPGRADED: mods -- rootFitSiblingFinalStep is hookable
extern "C" void rootFitSiblingFinalStep(std::uint8_t* outBuf, std::uint8_t* a1Raw, std::int32_t nodeList,
                                        std::int32_t nodeCount, const std::uint8_t* fitMatrix) {
    AOM_MOD_HOOK(rootFitSiblingFinalStep, outBuf, a1Raw, nodeList, nodeCount, fitMatrix);
    ::manager::CharacterClass* const a1 = reinterpret_cast<::manager::CharacterClass*>(a1Raw);  // 0x40261000
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    if (nodeCount == 0)
        return;  // beq a3,zero -> epilogue

    ::manager::CharacterClass* const chara = a1;                                                  // char-class ctx
    const std::int32_t fkQuats = chara->fkNodeQuaternions;                                        // FK quat array
    const std::int32_t skel = chara->skeleton;                                                    // sp[0x120]
    const std::uint8_t* const cc40 = reinterpret_cast<std::uint8_t*>(&chara->layout.rootPos[0]);  // sp[0x128]/sp[0x12c]
    const std::uint8_t* const cc90 = reinterpret_cast<std::uint8_t*>(&chara->layout.scale[0]);  // sp[0x130] (scale row)
    const std::int32_t SENT = ::manager::DldSysUndefSymbol;  // DldSysUndefSymbol sentinel
    const std::uint8_t* const skelP = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(skel));
    std::uint8_t* const fkQuat = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(fkQuats));

    std::uint8_t* outP = outBuf;                                 // sp[0x110] (HOST alloca base)
    std::uint32_t listP = static_cast<std::uint32_t>(nodeList);  // sp[0x114]
    std::int32_t counter = nodeCount - 1;                        // sp[0x118]

    alignas(16) float focusPos[4];
    alignas(16) float targetPos[4];
    alignas(16) float focusOfs[4];
    alignas(16) float localQuat30[4];
    alignas(16) float localPos40[4];
    alignas(16) float baseQuat50[4];
    alignas(16) float basePos60[4];
    alignas(16) float baseQuat70[4];
    alignas(16) float focusQuat[4];
    alignas(16) float nodeWorldPos[4];
    alignas(16) float dirToOut[4];
    alignas(16) float residual[4];
    alignas(16) float dirToTarget[4];
    alignas(16) float diffQuat[4];
    alignas(16) float conjBindQuat[4];
    alignas(16) float baseQuatC0[4];
    alignas(16) float localQuatD0[4];
    alignas(16) float localPosE0[4];
    alignas(16) float baseQuatF0[4];
    alignas(16) float basePos100[4];

    do {
        // --- [0x1070..0x10d0] resolve packed node ref at (listP+4) ---
        const std::uint32_t refPtr = listP + 4u;  // addiu v1,v0,4
        const std::uint32_t op = *ps2ptr<std::uint32_t>(refPtr);
        const std::uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::int32_t par = (back != 0) ? *ps2ptr<std::int32_t>(refPtr - back) : 0;
        std::int32_t limitNodeAddr;
        if (par == 0 || par == SENT)
            limitNodeAddr = 0;
        else
            limitNodeAddr =
                static_cast<std::int32_t>(
                    ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(par))->dataAdrs) +
                static_cast<std::int32_t>((op >> ::kernel::ps2mem::kBackRefIndexShift) &
                                          ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<std::int32_t>(
                        ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(par))->type->recordSize);

        // --- [0x10d4..0x110c] focus pair ---
        // a0 is the ADDRESS of the packed ref (0x400ce448 `lw a2,0(a0)`).
        ::manager::PoseExpressionFKLimitNodeDef* const limitNode =
            ps2ptr<::manager::PoseExpressionFKLimitNodeDef>(static_cast<std::uint32_t>(limitNodeAddr));
        const std::int32_t baseFocusNode =
            manager::GetSkeletonFocusNode(reinterpret_cast<std::uint32_t*>(&limitNode->baseFocus));  // jal (a0=s0)
        const std::int32_t foc4 =
            manager::GetSkeletonFocusNode(reinterpret_cast<std::uint32_t*>(&limitNode->optionFocus));  // jal (a0=s0+4)
        const std::int32_t masked =
            static_cast<std::int32_t>(static_cast<std::uint32_t>(foc4) & ~::manager::kMotionOptionNode);  // sp[0x124]

        // --- [0x1108..0x113c] base point sp[0] ---
        manager::GetMotionNodeBasePos(focusOfs, skelP, reinterpret_cast<const float*>(fkQuat), baseFocusNode);
        {
            const vec4f v = load(focusOfs);
            store(focusOfs, vmove_xyz(v, vmul(v, load(cc90))));  // vmul.xyz
        }
        store(focusPos, vadd_xyz(load(cc40), load(focusOfs)));  // vadd.xyz -> sp[0]

        // --- [0x1140..0x1180] parent id + local quat/pos ---
        const std::int32_t parentIdA = static_cast<std::int32_t>(
            manager::GetMotionOptionNodeParentId(skel, masked));  // GetMotionOptionNodeParentId
        manager::GetCharacterClassOptionNodeLocalQuaternionPos(localQuat30, localPos40, chara, masked, 1);

        // --- [0x1184..0x1354] FIRST quat-matrix chain -> sp+0x10 ---
        {
            vec4f r0, r1, r2, vf8, vf18;
            if (parentIdA < 0) {  // bgezl s2 not taken (delay annulled)
                const vec4f v = load(localPos40);
                store(localPos40, vmove_xyz(v, vmul(v, load(cc90))));  // vmul.xyz sp+0x40
                vf8 = load(localPos40);
                vf18 = load(cc40);
                vf18.w = VF00.w;                                         // vmove.w vf18,vf0 -> 1.0f
                vu0::quat_rows(load(::IdentityQuaternion), r0, r1, r2);  // identity-quat block
            } else {                                                     // bgezl taken -> 0x1218
                manager::GetMotionNodeBaseQuaternion(baseQuat50, skelP, reinterpret_cast<const float*>(fkQuat),
                                                     parentIdA);
                manager::GetMotionNodeBasePos(basePos60, skelP, reinterpret_cast<const float*>(fkQuat), parentIdA);
                vf8 = load(localPos40);  // lqc2 vf8,0(sp+0x40)
                vf18 = load(basePos60);
                vf18.w = VF00.w;  // vmove.w -> 1.0f
                vu0::quat_rows(load(baseQuat50), r0, r1, r2);
                store(targetPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));  // 0x12b4 -> *(s0=sp+0x10)
                const vec4f v = load(targetPos);
                store(targetPos, vmove_xyz(v, vmul(v, load(cc90))));  // vmul.xyz
                vf8 = load(targetPos);
                vf18 = load(cc40);
                vf18.w = VF00.w;  // vmove.w -> 1.0f
                vu0::quat_rows(load(::IdentityQuaternion), r0, r1, r2);
            }
            store(targetPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));  // SHARED 0x1344
        }

        // --- [0x1358..0x136c] focus base quaternion ---
        manager::GetMotionNodeBaseQuaternion(baseQuat70, skelP, reinterpret_cast<const float*>(fkQuat), baseFocusNode);

        // --- [0x1370..0x13e4] two normalized directions ---
        {
            const vec4f a = load(outP);
            store(dirToOut, vmove_xyz(a, vsub(a, load(focusPos))));  // vsub.xyz (out[i] - base)
            const vec4f v = load(dirToOut);
            store(dirToOut, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));  // vrsqrt + vmulq.xyz
        }
        {
            const vec4f a = load(targetPos);
            store(dirToTarget, vmove_xyz(a, vsub(a, load(focusPos))));  // vsub.xyz (target - base)
            const vec4f v = load(dirToTarget);
            store(dirToTarget, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));  // vrsqrt + vmulq.xyz
        }

        // --- [0x13e8..0x1400] differential quaternion (KERNEL 0x4000fec8) ---
        //     binary a3 = 0x40033070 = ZUnitVector (reloc-confirmed) — the antiparallel
        //     fallback axis, now passed faithfully (the disasm reads a3 @0x4000ff90).
        kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, dirToOut, dirToTarget, ::ZUnitVector);

        // --- [0x1404..0x1440] sp+0x80 = diff * baseQ(focus) ---
        store(focusQuat, quat_mul(load(baseQuat70), load(diffQuat)));

        // --- [0x1444..0x1480] conj of the bind quat *(skelBlock + s6*64 + 0x38) ---
        manager::GetMotionNodeBaseQuaternion(
            baseQuatC0, skelP, reinterpret_cast<const float*>(fkQuat),
            ps2ptr<const ::manager::SkeletonNode>(
                ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(skel))->nodes)[baseFocusNode]
                .parent);  // lw a3,56((s6<<6)+*(skel+8))
        {
            const vec4f q = load(baseQuatC0);
            const float vf5x = VF00.x - VF00.w;                                   // vsubbc.x.w vf5,vf0,vf0 -> -1.0f
            store(conjBindQuat, vec4f{q.x * vf5x, q.y * vf5x, q.z * vf5x, q.w});  // vmulbc.xyz.x
        }
        // --- [0x1484..0x14c4] FK quat slot write ---
        store(fkQuat + (baseFocusNode << 4),  // sll v0,s6,4 ; addu v0,s7
              quat_mul(load(focusQuat), load(conjBindQuat)));

        // --- [0x14c8..0x16dc] SECOND quat-matrix chain -> sp+0x80 ---
        const std::int32_t parentIdB = static_cast<std::int32_t>(
            manager::GetMotionOptionNodeParentId(skel, masked));  // GetMotionOptionNodeParentId
        manager::GetCharacterClassOptionNodeLocalQuaternionPos(localQuatD0, localPosE0, chara, masked, 1);
        {
            vec4f r0, r1, r2, vf8, vf18;
            if (parentIdB < 0) {  // bgezl s2 not taken
                const vec4f v = load(localPosE0);
                store(localPosE0, vmove_xyz(v, vmul(v, load(cc90))));
                vf8 = load(localPosE0);
                vf18 = load(cc40);
                vf18.w = VF00.w;  // 1.0f
                vu0::quat_rows(load(::IdentityQuaternion), r0, r1, r2);
            } else {  // bgezl taken -> 0x15a0
                manager::GetMotionNodeBaseQuaternion(baseQuatF0, skelP, reinterpret_cast<const float*>(fkQuat),
                                                     parentIdB);
                manager::GetMotionNodeBasePos(basePos100, skelP, reinterpret_cast<const float*>(fkQuat), parentIdB);
                vf8 = load(localPosE0);
                vf18 = load(basePos100);
                vf18.w = VF00.w;  // 1.0f
                vu0::quat_rows(load(baseQuatF0), r0, r1, r2);
                store(nodeWorldPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));  // 0x163c -> *(s0=sp+0x80)
                const vec4f v = load(nodeWorldPos);
                store(nodeWorldPos, vmove_xyz(v, vmul(v, load(cc90))));
                vf8 = load(nodeWorldPos);
                vf18 = load(cc40);
                vf18.w = VF00.w;  // 1.0f
                vu0::quat_rows(load(::IdentityQuaternion), r0, r1, r2);
            }
            store(nodeWorldPos, mat4_mul_vec4(r0, r1, r2, vf18, vf8));  // SHARED 0x16cc
        }

        // --- [0x16e0..0x1724] residual through the basis matrix ---
        {
            const vec4f a = load(outP);
            store(residual, vmove_xyz(a, vsub(a, load(nodeWorldPos))));  // vsub.xyz
        }
        reinterpret_cast<std::int32_t&>(residual[3]) = 0;  // sw zero,156(sp) -> w = +0.0f
        store(residual,
              mat4_mul_vec4(load(fitMatrix), load(fitMatrix + 0x10), load(fitMatrix + 0x20), load(fitMatrix + 0x30),
                            load(residual)));  // basisMat(t0) * residual

        // --- [0x1728..0x174c] per-bone Y scalar write ---
        *(ps2ptr<float>(static_cast<std::uint32_t>(chara->expressionLocalHeightDiffs)) + masked) =
            residual[1];  // lwc1 f0,148(sp) (= residual.y)

        // --- [0x1750..0x1768] advance ---
        listP += 8;
        outP += 0x10;
        --counter;
    } while (counter != -1);
}
