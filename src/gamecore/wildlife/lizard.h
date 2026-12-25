#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/kernel.h"                // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "lizard_surface_probe_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../ai/gex_tail_work_struct.h"
#include "../ai/gex_data_struct.h"

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* obj);  // MANAGER 0x4024CBB8
std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                         std::int32_t (*filterCb)(void*, void*),
                                         std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                         std::int32_t (*sweepCb)(void*, void*, void*),
                                         std::int32_t (*recCb)(void*, void*), void* userArg);
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
inline std::uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
}
namespace gamecore {
std::uintptr_t getEditWorkInitData(std::uint32_t obj);
void* _SCRMallocAlign(void* part, int size, int align);
inline void AI_InitAnimalWork(std::uintptr_t work, std::uint32_t animalType);  // 0x4018ABC0
inline void AI_InitAnimalOptimize(std::uintptr_t work);                        // 0x4018AA40
inline int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);
inline uint32_t AI_JudgeColAttrFunc(int32_t collResult);
inline void AI_GetNegaVector(float* out, const float* in);
inline float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin, float outMax);
inline void AI_GetYRotQuaternion(float* outQuat, const float* dir);
}
// GetLayoutClass — void*(intptr_t)

inline void initAnimalWorkObject(std::uintptr_t workAddr);
inline void updateEntityCollisionProbe(void* s2);  // 0x4019EE60
inline void runBowDamageLoop(uintptr_t workAddr);  // 0x401B37E0
namespace manager {
inline int32_t SendCharaMotionSyncStartMsg(int32_t obj, int32_t syncTarget);
}
namespace gamecore {
inline void SCRSimpleExecCharaGeometry(std::uint64_t charaObj);
}

namespace gamecore {

// Exact port of lizard_waist (RETAIL GAMECORE 0x401B3158)
// UPGRADED: mods -- lizard_waist is hookable
// Empty function — no operation.
inline void lizard_waist() {
    AOM_MOD_HOOK(lizard_waist);
    // nop
}

// Exact port of lizard_head (RETAIL GAMECORE 0x401B3130)
// UPGRADED: mods -- lizard_head is hookable
// Empty function — no operation.
inline void lizard_head() {
    AOM_MOD_HOOK(lizard_head);
    // nop
}

// Exact port of lizard_berry (RETAIL GAMECORE 0x401B3180)
// UPGRADED: mods -- lizard_berry is hookable
// Empty function — no operation.
inline void lizard_berry() {
    AOM_MOD_HOOK(lizard_berry);
    // nop
}

// Exact port of lizardProbeBodySurface (RETAIL GAMECORE 0x401B1AB8)
// Name invented: not in the binary
// UPGRADED: mods -- lizardProbeBodySurface is hookable
// Probes for the surface under a body node: first along the bone, then along -w+80, then along w+96.
// work (the caller's frame): +0/+4 neighbour node indices, +8 result state, +16/+32/+48 the three node
// positions, +64..+128 the local frame. Returns 0 (no surface), 1 (bone hit) or 2 (side hit).
inline int32_t lizardProbeBodySurface(const uint32_t* node, uint8_t* hitPos, uint8_t* hitNormal,
                                      LizardSurfaceProbe* w) {
    AOM_MOD_HOOK(lizardProbeBodySurface, node, hitPos, hitNormal, w);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) uint8_t clipRecord[0x50];
    alignas(16) float childToNode[4];
    alignas(16) float nodeToParent[4];
    alignas(16) float localBoneDir[4];
    alignas(16) float invQuat[4];
    alignas(16) float rayFrom[4];
    alignas(16) float rayTo[4];
    alignas(16) float boneOffset[4];
    alignas(16) float boneDir[4];
    alignas(16) float sideFrom[4];
    alignas(16) float sideTo[4];
    alignas(16) float hitInvQuat[4];
    alignas(16) float localNormal[4];
    auto sub_xyz = [](vec4f a, vec4f b) { return vmove_xyz(a, vsub(a, b)); };
    auto conj = [](vec4f q) { return vmulbc_xyz_x(q, qmtc2(-1.0f)); };
    auto clip = [&clipRecord](float* from, float* to) {
        return ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(clipRecord), from, to,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)) /* gcGlobalVar+0x230 */,
            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
            reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);
    };
    auto plane = [&clipRecord]() {
        return load(::manager::GetCollisionDBPlane(
            ::manager::GetGeometryPointerCollisionDB(reinterpret_cast<::manager::GeometryPointer*>(clipRecord))));
    };

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(node[0]));
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(node);
    const ::manager::SkeletonNode* const nodeRec =
        &ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(ik->skeleton)->nodes)[node[5]];
    const uint32_t a = static_cast<uint32_t>(nodeRec->parent);
    const uint32_t b = static_cast<uint32_t>(nodeRec->firstChild);
    w->parentIndex = a;
    w->childIndex = b;
    std::memcpy(w->parentPos, ps2ptr<::kernel::Mat4>(ik->matrices)[a].m[3], 16);
    std::memcpy(w->nodePos, ps2ptr<::kernel::Mat4>(ik->matrices)[node[5]].m[3], 16);
    std::memcpy(w->childPos, ps2ptr<::kernel::Mat4>(ik->matrices)[b].m[3], 16);
    const uint8_t* const quat = ps2ptr<uint8_t>(layout->quatPtr.addr);

    store(childToNode, normalize3(sub_xyz(load(w->nodePos), load(w->childPos))));
    store(nodeToParent, normalize3(sub_xyz(load(w->parentPos), load(w->nodePos))));
    store(w->frameZ, normalize3(sub_xyz(load(w->parentPos), load(w->childPos))));
    store(invQuat, conj(load(quat)));
    store(localBoneDir, quat_matrix_mul(load(invQuat), load(w->frameZ)));  // 401b1c58..ccc
    store(w->frameX, normalize3(cross3(load(::YUnitVector), load(localBoneDir))));
    store(w->frameX, quat_matrix_mul(load(quat), load(w->frameX)));  // 401b1d18..d8c
    store(w->frameY, cross3(load(w->frameZ), load(w->frameX)));
    ::kernel::GetQuaternionByAxisDirZY(w->frameQuat, w->frameZ,
                                       w->frameY);  // 401b1dc0
    store(w->invFrameQuat, conj(load(w->frameQuat)));
    w->hitKind = 0;

    constexpr float kSkin = 0x1.999998p-5f;  // 0x3D4CCCCC
    const vec4f bone = vsub(load(w->childPos), load(w->parentPos));
    const float reach = ps2_fadd(vsqrt(dot3(bone, bone)), kSkin);
    store(boneDir, normalize3(sub_xyz(load(w->childPos), load(w->parentPos))));
    store(boneOffset, vmulbc_x(load(boneDir), qmtc2(reach)));
    std::memcpy(rayFrom, w->parentPos, 16);
    store(rayTo, vadd_xyz(load(w->parentPos), load(boneOffset)));
    if (clip(rayFrom, rayTo) != 0) {  // 401b1ebc
        std::memcpy(hitPos, clipRecord + 0x40, 16);
        const vec4f d = vsub(load(w->parentPos), load(hitPos));
        if (kSkin < vsqrt(dot3(d, d))) {
            store(boneOffset, vmulbc_x(load(boneDir), qmtc2(-kSkin)));
            store(hitPos, vadd_xyz(load(hitPos), load(boneOffset)));
        }
        store(hitNormal, plane());
        reinterpret_cast<float*>(hitNormal)[3] = 0.0f;
        w->hitKind = 1;
        return 1;
    }

    std::memcpy(sideFrom, w->childPos, 16);  // 401b1f50
    ::gamecore::AI_GetNegaVector(sideTo, w->frameY);
    store(sideTo, vmulbc_x(load(sideTo), qmtc2(0x1.999998p-3f)));  // 0x3E4CCCCC
    store(sideTo, vadd_xyz(load(sideFrom), load(sideTo)));
    if (clip(sideFrom, sideTo) != 0) {  // 401b1fc4
        std::memcpy(hitPos, clipRecord + 0x40, 16);
        store(hitNormal, plane());
        reinterpret_cast<float*>(hitNormal)[3] = 0.0f;
        store(hitInvQuat, conj(load(ps2ptr<uint8_t>(layout->quatPtr.addr))));
        store(localNormal, quat_matrix_mul(load(hitInvQuat), load(hitNormal)));
        if (0x1.f838b6p-1f < localNormal[1]) {  // 0x3F7C1C5B: nearly straight up
            return 0;
        }
        w->hitKind = 2;
        return 2;
    }

    std::memcpy(sideFrom, sideTo, 16);                                // 401b20c0
    store(sideTo, vmulbc_x(load(w->frameZ), qmtc2(0x1.333332p-2f)));  // 0x3E999999
    store(sideTo, vadd_xyz(load(sideFrom), load(sideTo)));
    if (clip(sideFrom, sideTo) == 0) {  // 401b211c
        w->hitKind = 0;
        return 0;
    }
    std::memcpy(hitPos, clipRecord + 0x40, 16);
    store(hitNormal, plane());
    reinterpret_cast<float*>(hitNormal)[3] = 0.0f;
    w->hitKind = 2;
    return 2;
}

// Exact port of lizardOrientBodyPart (RETAIL GAMECORE 0x401B2190)
// Name invented: not in the binary
// UPGRADED: mods -- lizardOrientBodyPart is hookable
// IK node callback of lizard_chest / lizard_tail (f12 0.7 / 0.5): fits the node and its parent to the
// surface lizardProbeBodySurface finds, solving the two-bone triangle with the law of cosines.
inline int32_t lizardOrientBodyPart(uint32_t* node, float scale) {
    AOM_MOD_HOOK(lizardOrientBodyPart, node, scale);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) LizardSurfaceProbe probe;
    alignas(16) uint8_t hitPos[0x10];
    alignas(16) float localHit[4];
    alignas(16) uint8_t hitNormal[0x10];
    alignas(16) float surfaceTangent[4];
    alignas(16) float reachDir[4];
    alignas(16) float targetPos[4];
    alignas(16) float invDirZYQuat[4];
    alignas(16) float dirZYQuat[4];
    alignas(16) float axis[4];
    alignas(16) float yDir[4];
    alignas(16) float zDir[4];
    alignas(16) float parentPos[4];
    alignas(16) float nodePos[4];
    alignas(16) float childPos[4];
    alignas(16) float sp160[4];
    alignas(16) float sp170[4];
    alignas(16) float diffQuat[4];
    alignas(16) float sp190[4];
    alignas(16) float sp1A0[4];
    alignas(16) float sp1B0[4];
    alignas(16) float targetDir[4];
    alignas(16) float localTargetDir[4];
    alignas(16) float parentYaw[4];
    alignas(16) float nodeYaw[4];
    alignas(16) float nodeWorldQuat[4];
    alignas(16) float invParentQuat[4];
    auto sub_xyz = [](vec4f a, vec4f b) { return vmove_xyz(a, vsub(a, b)); };
    auto dist = [](vec4f a, vec4f b) {
        const vec4f d = vsub(a, b);
        return vsqrt(dot3(d, d));
    };
    auto conj = [](vec4f q) { return vmulbc_xyz_x(q, qmtc2(-1.0f)); };
    auto qmul = [](const void* vf11, const void* vf12) { return quat_mul(load(vf12), load(vf11)); };
    // 401b26cc..2780 / 401b28ec..299c: the positive root of t^2 + p t - q = 0, or -1.
    auto root = [](float lenA, float lenB, float cosAB) {
        const float p = ps2_fmul(ps2_fmul(lenB, -2.0f), cosAB);
        const float disc =
            ps2_fsub(ps2_fmul(p, p), ps2_fmul(ps2_fsub(ps2_fmul(lenB, lenB), ps2_fmul(lenA, lenA)), 4.0f));
        float hi = 0.0f, lo = 0.0f;
        if (!(disc < 0.0f)) {
            const float s = ps2_sqrtf(disc);
            hi = ps2_div(ps2_fsub(s, p), 2.0f);
            lo = ps2_div(ps2_fsub(-p, s), 2.0f);
        }
        float t = -1.0f;
        if (!(disc < 0x1.0624dcp-10f)) {  // 0x3A83126E
            const float m = lo < hi ? hi : lo;
            if (!(m <= 0.0f)) {
                t = m;
            }
        }
        return t;
    };

    ::manager::GetLayoutClass(ps2ptr<uint8_t>(node[0]));
    const ::manager::MotIkCtrlWork* const ik = reinterpret_cast<const ::manager::MotIkCtrlWork*>(node);
    const ::manager::SkeletonNode* const nodeRec =
        &ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(ik->skeleton)->nodes)[node[5]];
    const uint32_t parent = static_cast<uint32_t>(nodeRec->parent);
    const uint32_t child = static_cast<uint32_t>(nodeRec->firstChild);
    std::memcpy(parentPos, ps2ptr<::kernel::Mat4>(ik->matrices)[parent].m[3], 16);
    std::memcpy(nodePos, ps2ptr<::kernel::Mat4>(ik->matrices)[node[5]].m[3], 16);
    std::memcpy(childPos, ps2ptr<::kernel::Mat4>(ik->matrices)[child].m[3], 16);
    if (lizardProbeBodySurface(node, hitPos, hitNormal, &probe) == 0) {
        return 0;
    }
    const int32_t state = probe.hitKind;
    store(surfaceTangent, normalize3(cross3(load(hitNormal), load(probe.frameX))));
    if (state == 2) {  // 401b22b0: slide the hit along the surface to the bone's height
        ::gamecore::AI_GetNegaVector(sp160, surfaceTangent);
        store(localHit, sub_xyz(load(hitPos), load(parentPos)));
        store(localHit, quat_matrix_mul(load(probe.invFrameQuat), load(localHit)));
        store(sp170, quat_matrix_mul(load(probe.invFrameQuat), load(sp160)));
        const float up = sp170[1];
        if (!(0x1.63a19cp-3f < up)) {  // 0x3E31D0CE
            return 0;
        }
        float k = ps2_div(localHit[1], up);
        if (k < 0.0f) {
            k = -k;
        }
        store(sp170, vmulbc_x(load(sp170), qmtc2(k)));
        store(localHit, vadd_xyz(load(localHit), load(sp170)));
        store(hitPos, quat_matrix_mul(load(probe.frameQuat), load(localHit)));
        store(hitPos, vadd_xyz(load(parentPos), load(hitPos)));
    }
    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, reinterpret_cast<const float*>(hitNormal),
                                                        probe.frameY,
                                                        probe.frameX);  // 401b24e8
    store(reachDir, quat_matrix_mul(load(diffQuat), load(probe.frameZ)));
    ::gamecore::AI_GetNegaVector(reachDir, reachDir);
    std::memcpy(zDir, probe.frameZ, 16);
    if (state == 1) {
        store(axis, cross3(load(reachDir), load(probe.frameZ)));
    } else {
        store(axis, cross3(load(probe.frameZ), load(reachDir)));
    }
    store(axis, normalize3(load(axis)));
    store(yDir, cross3(load(zDir), load(axis)));
    ::kernel::GetQuaternionByAxisDirZY(dirZYQuat, zDir,
                                       yDir);  // 401b2620
    store(invDirZYQuat, conj(load(dirZYQuat)));

    if (state == 1) {  // 401b264c: the knee on the surface normal, blended toward the hit
        const float cosA = dot3(load(reachDir), load(zDir));
        const float upper = dist(load(parentPos), load(childPos));  // f23
        const float lower = dist(load(parentPos), load(hitPos));    // f22
        const float t = root(upper, lower, cosA);                   // f24
        if (t < 0.0f) {
            return 0;
        }
        float blend = 1.0f;               // f21
        if (!(cosA < -0x1.6a09e2p-1f)) {  // 0xBF3504F1
            if (cosA < 0.0f) {
                blend = ::gamecore::AI_GetInterRatioOutCut(cosA, -0x1.6a09e2p-1f, 0.0f, 1.0f, scale);
            } else if (cosA < 0x1.6a09e2p-1f) {
                blend = ::gamecore::AI_GetInterRatioOutCut(cosA, 0.0f, 0x1.6a09e2p-1f, scale, 1.0f);
            }
        }
        const float rest = ps2_fsub(1.0f, blend);
        const float reachRatio = ::gamecore::AI_GetInterRatioOutCut(lower, 0.0f, upper, 1.0f, scale);
        const float len = ps2_fmul(t, ps2_fadd(blend, ps2_fmul(rest, reachRatio)));
        store(targetPos, vmulbc_x(load(reachDir), qmtc2(len)));
        store(targetPos, vadd_xyz(load(hitPos), load(targetPos)));
    } else if (state == 2) {  // 401b2858
        float cosA = dot3(load(reachDir), load(zDir));
        if (0.0f < localHit[2]) {
            cosA = -cosA;
        }
        const float upper = dist(load(parentPos), load(childPos));  // f6
        const float lower = dist(load(parentPos), load(hitPos));    // f12
        const float t = root(upper, lower, cosA);                   // f2
        if (t < 0.0f) {
            return 0;
        }
        store(targetPos, vmulbc_x(load(reachDir), qmtc2(t)));
        store(targetPos, vadd_xyz(load(hitPos), load(targetPos)));
        store(sp1A0, sub_xyz(load(targetPos), load(parentPos)));
        store(sp1B0, normalize3(load(sp1A0)));
        const float knee = ps2_fmul(upper, 0x1.666666p-1f);  // 0x3F333333
        float shrink;                                        // f20
        if (knee < lower) {
            shrink = ::gamecore::AI_GetInterRatioOutCut(lower, knee, upper, 0x1.ccccccp-1f, 1.0f);  // 0x3F666666
        } else {
            shrink = ::gamecore::AI_GetInterRatioOutCut(lower, 0.0f, knee, 1.0f, 0x1.ccccccp-1f);
        }
        if (0.0f < localHit[2]) {
            shrink = 1.0f;
        }
        const float bend = ::kernel::iosGetACosfExact(-dot3(load(sp1B0), load(zDir)));
        const float tilt =
            ::gamecore::AI_GetInterRatioOutCut(bend, 0.0f, 0x1.921fb4p+0f, 0.0f, 0x1.921fb4p-1f);  // pi/2, pi/4
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularizeRadian(sp190, axis, -tilt);            // 401b2af4
        store(sp1A0, quat_matrix_mul(load(sp190), load(sp1A0)));
        store(sp1A0, vmulbc_x(load(sp1A0), qmtc2(shrink)));
        store(targetPos, vadd_xyz(load(parentPos), load(sp1A0)));
    }

    // 401b2bbc: the current node position projected onto the local plane through the parent.
    store(sp190, sub_xyz(load(nodePos), load(parentPos)));
    store(sp190, quat_matrix_mul(load(invDirZYQuat), load(sp190)));
    sp190[0] = 0.0f;
    store(sp190, quat_matrix_mul(load(dirZYQuat), load(sp190)));
    store(sp190, vadd_xyz(load(parentPos), load(sp190)));
    store(targetDir, normalize3(sub_xyz(load(targetPos), load(parentPos))));
    store(localTargetDir, quat_matrix_mul(load(invDirZYQuat), load(targetDir)));

    const float a = dist(load(parentPos), load(sp190));      // f20
    const float b = dist(load(childPos), load(sp190));       // f21
    const float c = dist(load(parentPos), load(targetPos));  // f12
    const float cc = ps2_fmul(c, c);                         // f25
    const float aa = ps2_fmul(a, a);                         // f24
    const float bb = ps2_fmul(b, b);                         // f23
    float angA = ::kernel::iosGetACosfExact(ps2_div(ps2_fsub(ps2_fadd(cc, aa), bb), ps2_fmul(ps2_fadd(c, c), a)));
    if (localTargetDir[1] < 0.0f) {
        angA = -angA;
    }
    float angB =
        ps2_fadd(::kernel::iosGetACosfExact(ps2_div(ps2_fsub(ps2_fadd(aa, bb), cc), ps2_fmul(ps2_fadd(a, a), b))),
                 -0x1.921fb4p+1f);  // 0xC0490FDA
    if (localTargetDir[1] < 0.0f) {
        angB = -angB;
    }
    const float base = ps2_fadd(::kernel::iosGetATan2fExact(-localTargetDir[1], -localTargetDir[2]), angA);  // 401b2ee0
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularizeRadian(sp1A0, ::XUnitVector, base);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularizeRadian(sp1B0, ::XUnitVector, ps2_fadd(base, angB));

    // 401b2f0c: compose with the yaw of the current local rotations and write both nodes back.
    const uint32_t parentOff = parent << 4;
    store(parentYaw, qmul(invDirZYQuat, ps2ptr<uint8_t>(node[3] + parentOff)));
    store(nodeYaw, qmul(invDirZYQuat, ps2ptr<uint8_t>(node[3] + (node[5] << 4))));
    ::gamecore::AI_GetYRotQuaternion(parentYaw, parentYaw);
    ::gamecore::AI_GetYRotQuaternion(nodeYaw, nodeYaw);
    store(sp1A0, qmul(sp1A0, parentYaw));
    store(sp1B0, qmul(sp1B0, nodeYaw));
    uint8_t* const outParent = ps2ptr<uint8_t>(node[1] + parentOff);
    uint8_t* const outNode = ps2ptr<uint8_t>(node[1] + (node[5] << 4));
    store(outParent, qmul(dirZYQuat, sp1A0));
    store(invParentQuat, conj(load(outParent)));
    store(nodeWorldQuat, qmul(dirZYQuat, sp1B0));
    store(outNode, qmul(invParentQuat, nodeWorldQuat));
    return 1;
}

// Exact port of lizard_chest (RETAIL GAMECORE 0x401B3138)
// UPGRADED: mods -- lizard_chest is hookable
inline int32_t lizard_chest(std::uint32_t* node) {
    AOM_MOD_HOOK(lizard_chest, node);
    return lizardOrientBodyPart(node, 0.7f);
}

// Exact port of lizard_tail (RETAIL GAMECORE 0x401B3160)
// UPGRADED: mods -- lizard_tail is hookable
inline int32_t lizard_tail(std::uint32_t* node) {
    AOM_MOD_HOOK(lizard_tail, node);
    return lizardOrientBodyPart(node, 0.5f);
}

}  // namespace gamecore

// Exact port of nico_SmallLizardStart (RETAIL GAMECORE 0x401B1628)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019FB80 -- a 0x243 partition and a 0x210 animal work (preview 0x223 / 0x1F0); container tail offsets
// UPGRADED: mods -- nico_SmallLizardStart is hookable
inline void nico_SmallLizardStart() {
    AOM_MOD_HOOK(nico_SmallLizardStart);
    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    std::uintptr_t handle =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x243)));

    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t animalWork =
        reinterpret_cast<std::uintptr_t>(::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(handle), 0x210, 0x10));
    ::gamecore::GexWork* const animalWorkObj = reinterpret_cast<::gamecore::GexWork*>(animalWork);
    objWork->aiWork.addr = static_cast<std::uint32_t>(animalWork);  // 401b16a0

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));

    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t regionInfo = static_cast<uint32_t>(
        ::gamecore::getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->editWorkDef));
    animalWorkObj->editWorkInitData.addr = regionInfo;

    while (true) {
        std::uintptr_t firstObj = static_cast<std::uintptr_t>(::gamecore::SCRGetFirstObj(static_cast<uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));  // gcGlobalVar+0x2B0, the player group
        animalWorkObj->playerObj = static_cast<std::uint32_t>(firstObj);    // 4019fc2c sw v0,68(s2)
        if (firstObj != 0)
            break;
        ::gamecore::scrRun();
    }

    ::gamecore::AI_InitAnimalWork(animalWork, ::gamecore::kAnimalLizard);  // 4019fc34, a0 = s2 (4019fc38), a1 = 2
    ::initAnimalWorkObject(animalWork);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::updateEntityCollisionProbe),
                                reinterpret_cast<void*>(animalWork));  // 4019fc60 j isysJumpSubThread(0x4019EE60)
}

// Exact port of nico_SmallLizardTailStart (RETAIL GAMECORE 0x401B39A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A0198 -- a 0x80 tail work: attach state, base point, landing slots; jumps to the retail tail loop
// UPGRADED: mods -- nico_SmallLizardTailStart is hookable
inline void nico_SmallLizardTailStart() {
    AOM_MOD_HOOK(nico_SmallLizardTailStart);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s2
    const std::uintptr_t ptn =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0xB3)));
    ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(self))->ownedMemory = static_cast<uint32_t>(ptn);
    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));
    ::manager::ScriptCharacterClass* const sc = ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(self));
    uint8_t* const work = static_cast<uint8_t*>(::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(ptn), 0x80, 0x10));
    ::gamecore::GexTailWork* const tail = reinterpret_cast<::gamecore::GexTailWork*>(work);
    sc->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(self));              // s0
    uint8_t* const cc = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(ps2ptr<uint8_t>(self)));  // s3
    tail->state = ::gamecore::kGexTailLoose;
    if (static_cast<const uint32_t>(layout->hasGeometryPointer) == 0) {  // 401b3a48
        tail->ownerObj = 0;
        tail->nextState = ::gamecore::kGexTailLoose;
        std::memcpy(tail->rayBase, ps2ptr<uint8_t>(layout->posPtr.addr), 16);
    } else {
        const uint32_t geo = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&layout->geometryPointer));
        tail->ownerObj = geo;
        if (geo != 0) {
            ::manager::SendCharaMotionSyncStartMsg(static_cast<int32_t>(self), static_cast<int32_t>(geo));
        }
        ::gamecore::SCRSimpleExecCharaGeometry(static_cast<std::uint64_t>(self));
        ::manager::LayoutClass* const geoLayout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(tail->ownerObj));
        tail->nextState = ::gamecore::kGexTailAttached;
        std::memcpy(tail->rayBase, ps2ptr<uint8_t>(geoLayout->posPtr.addr), 16);
    }
    cc[0x536] = 0;  // 401b3aa8 sb
    ::gamecore::AI_InitAnimalWork(reinterpret_cast<std::uintptr_t>(work), ::gamecore::kAnimalLizardTail);
    ::gamecore::AI_InitAnimalOptimize(reinterpret_cast<std::uintptr_t>(&tail->optimize));

    // 401b3ac0..b44: the tail-length float from the geometry object's record.
    ::manager::LayoutClass* const lay2 =
        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    const uint32_t geo2 = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&lay2->geometryPointer));
    if (geo2 != 0) {
        const uint32_t ref =
            reinterpret_cast<const ::manager::ScriptClassHeader*>(::manager::GetScriptClass(ps2ptr<uint8_t>(geo2)))
                ->scriptDataRef;
        const uint32_t word = *ps2ptr<uint32_t>(ref);
        const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t base = off != 0 ? *ps2ptr<uint32_t>(ref - off) : 0u;
        const uint32_t rec = (base == 0 || base == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                                 ? 0u
                                 : ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
        if (rec != 0) {
            tail->optimize.distance = ps2ptr<const ::gamecore::SmallAnimalData>(rec)->optimizeDistance;
        }
    }
    tail->landed = 0;
    std::memcpy(tail->landPos, ps2ptr<uint8_t>(layout->posPtr.addr), 16);
    std::memcpy(tail->landNormal, ::YUnitVector, 16);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::runBowDamageLoop),
                                reinterpret_cast<void*>(work));  // 401b3b84
}
