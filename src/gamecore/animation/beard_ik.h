#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "beard_ik_work_node_struct.h"

#ifndef beard_ik_unresolved_DECLARED
#define beard_ik_unresolved_DECLARED
// nico_BeardNext's MANAGER imports, by R_MIPS_26 NAME: GetCharacterClass @0x40202220/0x4020261c,
// GetLayoutClass @0x402024ec/0x402025f4/0x4020260c.
#endif

namespace gamecore {}  // exit namespace gamecore
namespace manager {
int GetLayoutParentObj(uint8_t* layoutClassPtr);
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
inline ::manager::AnimationClass* GetAnimationClass(uint8_t* obj);
}
namespace gamecore {

inline float adjustAnglePI(float angle);  // 0x401EE5F0

}  // exit namespace gamecore
namespace manager {
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);
void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos, uint8_t* rot);
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}
namespace gamecore {

// KERNEL functions — re-declared below (guarded) so beard_ik.h compiles standalone.
}  // exit namespace gamecore
namespace kernel {
int GetLimitationQuaternion(float* out, const float* q,
                            float maxAngle);  // KERNEL 0x400108F0, 0 = copied through / 1 = clamped
inline void SetQuaternionByAxisRotateV(float* q, int16_t angle, const float* axis);  // KERNEL 0x4000F990
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);       // KERNEL 0x4000DC80
inline void DivQuaternion(float* out, const float* a, const float* b);               // KERNEL 0x4000FA40
}
namespace gamecore {

// Exact port of beardResolveCollisionHit (RETAIL GAMECORE 0x40225DC0)
// Name invented: not in the binary
#ifndef UN_BEARDRESOLVECOLLISIONHIT_DECLARED
#define UN_BEARDRESOLVECOLLISIONHIT_DECLARED
static inline void beardResolveCollisionHit(float rayLength, float segLength,
                                            uint8_t* solvedPos,  // in/out quad: delta source, then the rebuilt position
                                            uint8_t* hitRecord,  // collision record; only its +0x40 quad is touched
                                            uint8_t* dir,        // read-only direction quad
                                            uint8_t* nodePos,    // read-only anchor quad
                                            uint8_t* childPos,   // read-only reference position quad
                                            uint8_t* /*t1*/, uint8_t* /*t2*/) {
    using namespace ::vu0;

    beardHitFlag() = 1;
    uint8_t* gScratch = reinterpret_cast<uint8_t*>(beardScratch());

    uint8_t stack_0x00[16];  // sp+0   (frame is 32 bytes: addiu sp,sp,-32)
    uint8_t stack_0x10[16];  // sp+16  (v1 = addiu v1,sp,16)

    store(gScratch, vmove_xyz(load(solvedPos), vsub(load(solvedPos), load(childPos))));  // 40202ff8..3004

    // Each length: vmul.xyz squares, then the .w-lane dot vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z.
    vec4f vf5 = load(gScratch);
    vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(stack_0x10, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // 40203020..302c

    // 40203030..4020304c: vf7.x = 1; ACC.x = vf0.x + p.x; += vf7.x * p.y; vf6.x = ACC + vf7.x * p.z.
    vf5 = load(stack_0x10);
    vec4f vf6 = load(dir);
    vf7 = vaddbc_w(VF00, VF00);
    vf6 = vmove_xyz(vf6, vmul(vf5, vf6));
    acc = vaddabc_x(VF00, vf6);
    acc = vmaddabc_y(acc, vf7, vf6);
    float f0 = vmaddbc_z(acc, vf7, vf6).x;

    vf7 = load(gScratch);
    vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    float f1 = vsqrt(vf7.w);  // 40203068 vsqrt; cfc2 v0,vc22

    f0 = -std::fabs(f0);  // abs.s then neg.s
    f1 = ps2_fmul(f1, f0);
    store(gScratch, vmulbc_xyz_x(load(dir), qmtc2(f1)));  // 40203090

    f0 = 1.0f;
    *reinterpret_cast<float*>(gScratch + 12) = f0;  // 402030a4

    store(stack_0x00, vmulbc_xyz_x(load(dir), qmtc2(rayLength)));  // 402030b0

    // a1 is ADVANCED by 0x40 and the store goes back to the advanced pointer.
    uint8_t* rec40 = hitRecord + 0x40;
    store(rec40, vadd_xyz(load(rec40), load(stack_0x00)));                       // 402030c4
    store(solvedPos, vmove_xyz(load(rec40), vsub(load(rec40), load(nodePos))));  // 402030d4

    vf5 = load(solvedPos);
    vf7 = vmove_xyz(vf7, vmul(vf5, vf5));
    acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(solvedPos, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));  // 402030f0..30fc
    store(solvedPos, vmulbc_xyz_x(load(solvedPos), qmtc2(segLength)));    // 4020310c
    store(solvedPos, vadd_xyz(load(solvedPos), load(nodePos)));           // 4020311c

    *reinterpret_cast<float*>(solvedPos + 12) = f0;  // swc1 f0,12(a0) -- f0 still 1.0f
}

#endif

// Exact port of nico_BeardTop (RETAIL GAMECORE 0x40224E98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402020D0 -- character class offsets
// UPGRADED: mods -- nico_BeardTop is hookable
inline void nico_BeardTop(uint8_t* beardWork) {
    AOM_MOD_HOOK(nico_BeardTop, beardWork);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
        ps2ptr<uint8_t>(static_cast<uint32_t>(*reinterpret_cast<uint32_t*>(beardWork))));  // 402020e0/e4
    ::gamecore::BeardIkWorkNode* const mainWork = ps2ptr<::gamecore::BeardIkWorkNode>(cc->workModules[0]);

    beardNodeCounter() = 0;

    const ::manager::MotIkCtrlWork* const bw = reinterpret_cast<const ::manager::MotIkCtrlWork*>(beardWork);
    const uint32_t bwIdx = static_cast<uint32_t>(bw->nodeIndex);
    if (mainWork->initialized == 0) {
        store(mainWork->velocity, VF00);
        mainWork->initialized = 1;
    } else {
        const vec4f src = load(ps2ptr<::kernel::Mat4>(bw->matrices)[bwIdx].m[3]);
        store(mainWork->velocity, vmove_xyz(src, vsub(src, load(mainWork->pos))));  // 40202124 vsub.xyz
        store(mainWork->velocity, vmulbc_xyz_x(load(mainWork->velocity),
                                               qmtc2(gcGlobal()->animeDeltaInv)));  // gcGlobalVar+0x194
    }

    store(mainWork->pos, load(ps2ptr<::kernel::Mat4>(bw->matrices)[bwIdx].m[3]));  // 40202178 lq 48(v1)
    store(mainWork->quat, load(&ps2ptr<vec4f>(bw->quats)[bwIdx]));
    store(mainWork->localQuat, load(&ps2ptr<vec4f>(bw->localQuats)[bwIdx]));

    beardHitFlag() = 0;
    beardNodeCounter() = beardNodeCounter() + 1;
}

// Exact port of beardRayFilter (RETAIL GAMECORE 0x40225F10)
// Name invented: not in the binary
inline int32_t beardRayFilter(int32_t collResult) {
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attrAdr));
    return (flags & ::manager::kCollisionAttrActionMask) != ::manager::kCollisionActFallWall ? 1 : 0;
}

// Exact port of nico_BeardNext (RETAIL GAMECORE 0x40224F98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x402021D0 -- the two rays filter through beardRayFilter unless animation state bit 8 is set; limits by one multiply by pi/180
// UPGRADED: mods -- nico_BeardNext is hookable
inline void nico_BeardNext(uint8_t* param1) {
    AOM_MOD_HOOK(nico_BeardNext, param1);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    using ::manager::GetLayoutClass;
    const ::manager::MotIkCtrlWork* const w = reinterpret_cast<const ::manager::MotIkCtrlWork*>(param1);
    const uint32_t wIdx = static_cast<uint32_t>(w->nodeIndex);
    const ::manager::SkeletonNode* const skelNodes =
        ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(w->skeleton)->nodes);
    constexpr float kPi = 0x1.921fb4p+1f;        // 0x40490FDA
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    constexpr float k32768 = 32768.0f;
    auto* const gc = gcGlobal();  // gcGlobalVar
    uint32_t* const counter = &beardNodeCounter();
    uint32_t* const hitFlag = &beardHitFlag();
    alignas(16) float downVec[4];
    alignas(16) float solvedPos[4];
    alignas(16) float pullStep[4];
    alignas(16) float dropStep[4];
    alignas(16) float moveStep[4];
    alignas(16) float childStep[4];
    alignas(16) float segDir[4];
    alignas(16) float yDir[4];
    alignas(16) float dirZYQuat[4];
    alignas(16) float rayFrom[4];
    alignas(16) float rayTo[4];
    alignas(16) float negYAxis[4];
    alignas(16) uint8_t spD0_0[0x50];
    alignas(16) float spD0_1[4];
    alignas(16) float spE0[4];
    alignas(16) float spF0[4];
    alignas(16) float sp100[4];
    alignas(16) uint8_t hitRecord[0x50];
    vec4f vf5, vf7, vf14, vf15, acc;

    uint8_t* const obj = ps2ptr<uint8_t>(w->characterObj);  // sp+0x170
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(obj);
    ::gamecore::BeardIkWorkNode* const work = ps2ptr<::gamecore::BeardIkWorkNode>(cc->workModules[0]);
    const ::gamecore::BeardResourceRec* res;  // sp+0x174
    {
        extern int32_t DldSysUndefSymbol;
        const uint32_t ref = w->typeParameterRef;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        res = ps2ptr<::gamecore::BeardResourceRec>((base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                                                       ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                             tag.index() *
                                                                 ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                                       : 0u);
    }
    std::memcpy(downVec, reinterpret_cast<const void*>(&beardDownVec()),
                16);  // 4020229c/a4 ld; 402022ac/b4 sd
    ::gamecore::BeardIkWorkNode* const s3Node = work + *counter;
    ::gamecore::BeardIkWorkNode* const prevNode = s3Node - 1;  // sp+0x178
    uint8_t* const nodePos = reinterpret_cast<uint8_t*>(s3Node);
    uint8_t* const childPos = reinterpret_cast<uint8_t*>(s3Node + 1);
    const float resF4 = res->pullScale;  // lw a3,4(v1): moved by qmtc2
    const float childVelScale = res->childVelScale;
    const float turnSpeedDeg = res->turnSpeedDeg;

    if (s3Node->initialized != 0) {
        const float* const bonePos = ps2ptr<::kernel::Mat4>(w->matrices)[wIdx].m[3];
        store(s3Node->velocity, vmove_xyz(load(bonePos), vsub(load(bonePos), load(nodePos))));  // 40202300 vsub.xyz
        store(s3Node->velocity, vmulbc_xyz_x(load(s3Node->velocity), qmtc2(gc->animeDeltaInv)));
        s3Node->velocity[3] = 1.0f;                                            // f22
        store(nodePos, load(ps2ptr<::kernel::Mat4>(w->matrices)[wIdx].m[3]));  // 40202348 lq 48(v1)

        store(pullStep, vsub(load(nodePos), load(childPos)));  // 40202358 vsub.xyzw
        vf5 = load(pullStep);
        vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
        acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7.w = vmaddbc_z(acc, VF00, vf7).w;
        store(pullStep, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
        store(pullStep, vmulbc_xyz_x(load(pullStep), qmtc2(resF4)));
        store(dropStep, vmulbc_xyz_x(load(downVec), qmtc2(resF4)));
        store(moveStep, vadd_xyz(load(pullStep), load(dropStep)));
        store(childStep, vmulbc_xyz_x(load(s3Node[1].velocity), qmtc2(childVelScale)));
        store(moveStep, vadd_xyz(load(moveStep), load(childStep)));
        store(moveStep, vmulbc_xyz_x(load(moveStep), qmtc2(gc->animeDelta)));
        if (*hitFlag != 0)
            store(moveStep, vadd_xyz(load(moveStep), load(beardScratch())));
        store(solvedPos, vadd_xyz(load(moveStep), load(childPos)));
        *hitFlag = 0;

        // 0x40202444..0x40202680: the first collision probe, one object (the layout parent).
        float rayLength = res->parentRayLength;
        float segLen;
        if (rayLength != 0.0f) {
            store(segDir, vsub(load(solvedPos), load(nodePos)));  // 40202470 vsub.xyzw
            vf5 = load(segDir);
            vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(segDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
            vf7 = load(skelNodes[wIdx].localOffset);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(solvedPos, vmulbc_xyz_x(load(segDir), qmtc2(vsqrt(vf7.w))));
            store(solvedPos, vmove_xyz(load(solvedPos), vmul(load(solvedPos), load(GetLayoutClass(obj)->scale))));
            vf7 = load(solvedPos);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            segLen = vsqrt(vf7.w);  // cfc2 v0,vc22
            store(solvedPos, vadd_xyz(load(solvedPos), load(nodePos)));
            store(negYAxis, quat_axis_y(load(s3Node->quat)));  // 40202544..2578
            store(negYAxis, vmulbc_xyz_x(load(negYAxis), qmtc2(-1.0f)));
            store(rayFrom, vmulbc_xyz_x(load(negYAxis), qmtc2(3.0f)));
            store(rayFrom, vadd_xyz(load(rayFrom), load(solvedPos)));
            store(rayTo, vmulbc_xyz_x(load(negYAxis), qmtc2(-rayLength)));
            store(rayTo, vadd_xyz(load(rayTo), load(solvedPos)));
            rayTo[3] = 1.0f;
            rayFrom[3] = 1.0f;
            int64_t hit = 0;  // s8
            if (::manager::GetLayoutParentObj(reinterpret_cast<uint8_t*>(GetLayoutClass(obj))) != 0) {
                const int parent = ::manager::GetLayoutParentObj(reinterpret_cast<uint8_t*>(GetLayoutClass(obj)));
                ::manager::CharacterClass* const pcc =
                    ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
                hit = ::manager::ClipCollisionDirectCallBackOneObj(
                    spD0_0, rayFrom, rayTo,
                    static_cast<unsigned long long>(static_cast<std::uint32_t>(pcc->collisionObjs[1])), 0, 0, 0,
                    0);  // 40202640
            }
            if (hit != 0)
                beardResolveCollisionHit(rayLength, segLen, reinterpret_cast<uint8_t*>(solvedPos), spD0_0,
                                         reinterpret_cast<uint8_t*>(negYAxis), nodePos, childPos,
                                         reinterpret_cast<uint8_t*>(rayFrom), reinterpret_cast<uint8_t*>(rayTo));
        }

        // 0x40202684..0x402029c8: two probes against the world (gcGlobalVar+0x2B4).
        rayLength = res->worldRayLength;
        const float worldRayLen = rayLength;  // 40202698 mov.s, delay slot
        if (rayLength != 0.0f) {
            // 40225468..494: sp+0x17C is the ray record filter, null while animation state bit 8 is set.
            int32_t (*const rayFilter)(void*, void*) =
                ((::manager::GetAnimationClass(obj)->curAnimation->motionFlags >> 8) & 1u) == 0
                    ? reinterpret_cast<int32_t (*)(void*, void*)>(&beardRayFilter)
                    : nullptr;
            store(segDir, vsub(load(solvedPos), load(nodePos)));  // 402026ac vsub.xyzw
            vf5 = load(segDir);
            vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(segDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
            vf7 = load(skelNodes[wIdx].localOffset);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(solvedPos, vmulbc_xyz_x(load(segDir), qmtc2(vsqrt(vf7.w))));
            store(solvedPos, vmove_xyz(load(solvedPos), vmul(load(solvedPos), load(GetLayoutClass(obj)->scale))));
            vf7 = load(solvedPos);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            segLen = vsqrt(vf7.w);  // cfc2 v0,vc22
            store(solvedPos, vadd_xyz(load(solvedPos), load(nodePos)));
            store(spF0, quat_axis_y(load(s3Node->quat)));  // 40202780..27b4
            store(spD0_1, vmulbc_xyz_x(load(spF0), qmtc2(3.0f)));
            store(spD0_1, vadd_xyz(load(spD0_1), load(solvedPos)));
            store(spE0, vmulbc_xyz_x(load(spF0), qmtc2(-rayLength)));
            store(spE0, vadd_xyz(load(spE0), load(solvedPos)));
            spD0_1[3] = 1.0f;
            spE0[3] = 1.0f;
            const int32_t worldColl = static_cast<int32_t>(
                reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup));  // gcGlobalVar+0x238
            if (::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(hitRecord), spD0_1, spE0, worldColl,
                                                       nullptr, nullptr, nullptr, rayFilter, nullptr) != 0)  // 40202844
                beardResolveCollisionHit(rayLength, segLen, reinterpret_cast<uint8_t*>(solvedPos), hitRecord,
                                         reinterpret_cast<uint8_t*>(spF0), nodePos, childPos,
                                         reinterpret_cast<uint8_t*>(spD0_1), reinterpret_cast<uint8_t*>(spE0));

            store(segDir, vsub(load(solvedPos), load(nodePos)));  // 40202880 vsub.xyzw
            vf5 = load(segDir);
            vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(segDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
            vf7 = load(skelNodes[wIdx].localOffset);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            store(solvedPos, vmulbc_xyz_x(load(segDir), qmtc2(vsqrt(vf7.w))));
            store(solvedPos, vmove_xyz(load(solvedPos), vmul(load(solvedPos), load(GetLayoutClass(obj)->scale))));
            float probeLen;
            vf7 = load(solvedPos);
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
            probeLen = vsqrt(vf7.w);  // cfc2 v0,vc22
            store(solvedPos, vadd_xyz(load(solvedPos), load(nodePos)));
            store(spE0, vmulbc_xyz_x(load(segDir), qmtc2(worldRayLen)));
            store(spE0, vadd_xyz(load(spE0), load(solvedPos)));
            spE0[3] = 1.0f;
            if (::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(hitRecord),
                                                       reinterpret_cast<float*>(nodePos), spE0, worldColl, nullptr,
                                                       nullptr, nullptr, rayFilter, nullptr) != 0)  // 40202998
                beardResolveCollisionHit(rayLength, probeLen, reinterpret_cast<uint8_t*>(solvedPos), hitRecord,
                                         reinterpret_cast<uint8_t*>(spF0), nodePos, childPos, nodePos,
                                         reinterpret_cast<uint8_t*>(spE0));
        }

        // 0x402029cc..0x40202d64: aim the joint at the solved point, then clamp it.
        store(segDir, vsub(load(solvedPos), load(nodePos)));  // 402029d4 vsub.xyzw
        vf5 = load(segDir);
        vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
        acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7.w = vmaddbc_z(acc, VF00, vf7).w;
        store(segDir, vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
        store(segDir, vmulbc_xyz_x(load(segDir), qmtc2(-1.0f)));
        segDir[3] = 1.0f;
        store(yDir, quat_axis_y(load(prevNode->quat)));  // 40202a34..2a68
        ::kernel::GetQuaternionByAxisDirZY(dirZYQuat, segDir, yDir);
        vec4f* const q = &ps2ptr<vec4f>(w->localQuats)[wIdx];
        ::kernel::DivQuaternion(reinterpret_cast<float*>(q), dirZYQuat,
                                reinterpret_cast<const float*>(prevNode->quat));  // 40202a90
        vf14 = load(q);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(q, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202abc
        {
            const float a =
                (static_cast<float (*)(float)>(::kernel::iosGetACosfExact))(q->w);  // 402258f4 lwc1 f12,12(v1)
            const float adj = adjustAnglePI(ps2_fadd(a, a));
            ::kernel::SetQuaternionByAxisRotateV(reinterpret_cast<float*>(q),
                                                 static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(adj, k32768), kPi))),
                                                 reinterpret_cast<const float*>(q));
        }
        vf14 = load(q);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(q, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202b5c
        ::kernel::DivQuaternion(sp100, reinterpret_cast<const float*>(q),
                                reinterpret_cast<const float*>(s3Node->localQuat));  // 40202b88
        vf14 = load(sp100);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(sp100, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202ba4
        {
            const float a = (static_cast<float (*)(float)>(::kernel::iosGetACosfExact))(sp100[3]);
            const float adj = adjustAnglePI(ps2_fadd(a, a));
            ::kernel::SetQuaternionByAxisRotateV(
                sp100, static_cast<int16_t>(ps2_cvt_w_s(ps2_div(ps2_fmul(adj, k32768), kPi))), sp100);
        }
        vf14 = load(q);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(q, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202c14
        {
            const float lim = ps2_fmul(turnSpeedDeg, kDegToRad);  // 40225a3c
            ::kernel::GetLimitationQuaternion(sp100, sp100, ps2_fmul(ps2_fadd(lim, lim), gc->animeDelta));
        }
        store(q, quat_mul(load(sp100), load(s3Node->localQuat)));  // 40202c6c..2c9c
        vf14 = load(q);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(q, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202cc4
        {
            const float lim = ps2_fmul(res->maxAngleDeg, kDegToRad);
            if (::kernel::GetLimitationQuaternion(reinterpret_cast<float*>(q), reinterpret_cast<const float*>(q),
                                                  ps2_fadd(lim, lim)) != 0)  // 40202d00
                store(s3Node->unused_30, VF00);
        }
        vf14 = load(q);
        vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(q, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 40202d38
        ::manager::GetMotionMatrix(static_cast<int32_t>(w->matrices), static_cast<int32_t>(w->quats),
                                   static_cast<int32_t>(w->skeleton), static_cast<int32_t>(w->localQuats),
                                   ps2ptr<uint8_t>(w->rootTrans), ps2ptr<uint8_t>(w->scale));
    } else {
        store(s3Node->velocity, VF00);  // 40202d74
        store(nodePos, load(ps2ptr<::kernel::Mat4>(w->matrices)[wIdx].m[3]));
        store(s3Node->unused_30, VF00);
        s3Node->initialized = 1;
    }

    store(s3Node->quat, load(&ps2ptr<vec4f>(w->quats)[wIdx]));            // 40202dc0
    store(s3Node->localQuat, load(&ps2ptr<vec4f>(w->localQuats)[wIdx]));  // 40202de8
    *counter = *counter + 1;
}

// Exact port of nico_BeardLast (RETAIL GAMECORE 0x40225C10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40202E30 -- character class offsets
// UPGRADED: mods -- nico_BeardLast is hookable
inline void nico_BeardLast(uint32_t* ikCtrlWork) {
    AOM_MOD_HOOK(nico_BeardLast, ikCtrlWork);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;

    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikCtrlWork);
    const uint32_t obj = ik->characterObj;  // 40202e50 lw s3,0(s1)
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
    const uint32_t workBase = cc->workModules[0];

    nico_BeardNext(reinterpret_cast<uint8_t*>(ikCtrlWork));  // 40202e60 jal 0x402021d0

    ::gamecore::BeardIkWorkNode* const work = ps2ptr<::gamecore::BeardIkWorkNode>(workBase) + beardNodeCounter();

    alignas(16) float tipPos[4];
    alignas(16) float nodeQuat[4];
    alignas(16) float nodePos[4];
    ::manager::GetMotionNodeQuaternionPos(nodeQuat, nodePos, ps2ptr<uint8_t>(obj), ik->nodeIndex,
                                          1);  // 40202e98

    store(tipPos, quat_axis_z(load(nodeQuat)));  // 40202ea0..2ed8

    vec4f vf7 = load(ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(ik->skeleton)->nodes)[ik->nodeIndex]
                         .localOffset);
    vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    store(tipPos, vmulbc_xyz_x(load(tipPos), qmtc2(vsqrt(vf7.w))));  // 40202f08 vsqrt; 2f24 vmulbc.xyz.x

    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(obj));
    store(tipPos, vmove_xyz(load(tipPos), vmul(load(tipPos), load(lc->scale))));  // 40202f40 vmul.xyz
    store(tipPos, vadd_xyz(load(tipPos), load(nodePos)));                         // 40202f50 vadd.xyz

    if (work->initialized == 0) {
        store(work->velocity, VF00);  // 40202fa8
        work->initialized = 1;
    } else {
        store(work->velocity, vmove_xyz(load(tipPos), vsub(load(tipPos), load(work->pos))));  // 40202f70 vsub.xyz
        store(work->velocity, vmulbc_xyz_x(load(work->velocity), qmtc2(gcGlobal()->animeDeltaInv)));
        work->velocity[3] = 1.0f;
    }
    std::memcpy(work->pos, tipPos, 16);  // 40202fb4 lq / 2fbc sq
}

// Exact port of initBeardIKWork (RETAIL GAMECORE 0x40225F50)
// UPGRADED: mods -- initBeardIKWork is hookable
inline void initBeardIKWork(uint64_t charaObj, uint64_t initParam, uint8_t* ikWork) {
    AOM_MOD_HOOK(initBeardIKWork, charaObj, initParam, ikWork);
    ::gamecore::BeardIkWorkNode* node = reinterpret_cast<::gamecore::BeardIkWorkNode*>(ikWork) + 9;
    int count = 9;  // Loop counts down from 9 to 0 (10 iterations total)

    do {
        count--;
        node->initialized = 0;
        --node;
    } while (count >= 0);
}

// Exact port of nico_BeardTest (PREVIEW GAMECORE 0x40203168)
// UPGRADED: mods -- nico_BeardTest is hookable
inline void nico_BeardTest() {
    AOM_MOD_HOOK(nico_BeardTest);
    // Faithful: the binary is `jr ra` + `nop` and does nothing.  Not a stub -- see above.
}

}  // namespace gamecore
