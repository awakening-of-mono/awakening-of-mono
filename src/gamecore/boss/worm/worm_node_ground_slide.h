#pragma once
#include <cstdint>
#include <cmath>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "worm_ik_work_struct.h"
#include "../../../manager/motion/motion_ik_struct.h"

namespace gamecore {
inline std::int32_t coliJudgeNotWater(void* rec, void* userArg);
}  // namespace gamecore

namespace manager {
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);
}  // namespace manager

using aom_ccd_LeafRecFn = std::int32_t (*)(void*, void*);

static_assert(
    sizeof(static_cast<std::int64_t (*)(std::int32_t*, float*, float*, std::int32_t, std::int32_t (*)(void*, void*),
                                        std::int32_t (*)(void*, void*, void*, void*, float),
                                        std::int32_t (*)(void*, void*, void*), std::int32_t (*)(void*, void*), void*)>(
        &::manager::ClipCollisionDirectCallBack)) != 0,
    "ClipCollisionDirectCallBack: not the canonical 9-argument overload");
static_assert(
    sizeof(static_cast<std::int32_t (*)(std::uint8_t*, const float*, const float*, std::uint8_t*, std::uint8_t*, void*,
                                        std::int32_t, float, float)>(&::manager::SlideCollisionFinder4DCB)) != 0,
    "SlideCollisionFinder4DCB: not the canonical float-last overload");
static_assert(sizeof(static_cast<::manager::LayoutClass* (*)(std::uint8_t*)>(&::manager::GetLayoutClass)) != 0,
              "GetLayoutClass: not the canonical LayoutClass*(uint8_t*) body");

// Exact port of wormNodeGroundSlide (RETAIL GAMECORE 0x4022AAA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40207790 -- work block +0x20 past 0xC00, 464-byte frame, 0x78-byte slide record, 4DCB callback as a code word
// UPGRADED: mods -- wormNodeGroundSlide is hookable
inline void wormNodeGroundSlide(std::uint8_t* nodeQuadArg, std::uint8_t* obj, std::uint8_t* scriptObj,
                                std::uint8_t* workRaw, std::uint8_t* nodesRaw, std::uint8_t* charClassRaw,
                                std::int32_t modeFlag) {
    AOM_MOD_HOOK(wormNodeGroundSlide, nodeQuadArg, obj, scriptObj, workRaw, nodesRaw, charClassRaw, modeFlag);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    ::gamecore::WormIKWork* const work = reinterpret_cast<::gamecore::WormIKWork*>(workRaw);
    ::gamecore::WormIKWork* const nodes = reinterpret_cast<::gamecore::WormIKWork*>(nodesRaw);
    using namespace vu0;

    // nodeQuadArg (a0) and modeFlag (t2) are named and left unread: the binary writes both
    // registers before any read (0x4022AADC `addiu a0,sp,64` and 0x4022AB04 `daddu t2,zero,zero`).
    // They are kept in the signature because both call sites set them, with different values.

    const float* const gcDelta = &gcGlobal()->animeDelta;
    const float* const gcDelta2 = &gcGlobal()->animeDeltaInv;
    constexpr std::int32_t GC_COLL_PARAMS = static_cast<std::int32_t>(
        cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, bossColiGroup));  // gcGlobalVar+0x238

    std::int32_t* const counter = reinterpret_cast<std::int32_t*>(wormGenealogicalNodeIndex);

    static thread_local const std::uintptr_t s_fr16 =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 16, 0x10);
    std::uint8_t* const fr16 = reinterpret_cast<std::uint8_t*>(s_fr16);
    // Low-4GB arena: fr32 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_fr32 =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 16, 0x10);
    std::uint8_t* const fr32 = reinterpret_cast<std::uint8_t*>(s_fr32);
    alignas(16) std::uint8_t fr48[16];    // sp+0x30
    alignas(16) std::uint8_t fr64[0x50];  // sp+0x40
    alignas(16) std::uint8_t fr144[80];   // sp+0x90
    alignas(16) std::uint8_t fr80[0x80];  // sp+0xE0: SlideCollisionFinder4DCB's record [0xE0,0x158)

    // ---- raise the node position and probe straight down --------------
    const std::int32_t idx0 = *counter;
    float* const nodePos0 = nodes->node[idx0 + 1].pos;
    ::gamecore::WormIKFallState* const fall = &work->fallState[idx0];
    store(fr48, load(nodePos0));
    *reinterpret_cast<float*>((fr48 + 4)) = *reinterpret_cast<float*>((fr48 + 4)) + 100.0f;
    const float animDt = *gcDelta;

    const std::int64_t hit0 =
        ::manager::ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(fr64),  // a0 = sp+0x40
                                               reinterpret_cast<float*>(fr48),         // a1 = sp+0x30
                                               nodePos0,                               // a2
                                               GC_COLL_PARAMS,                         // a3
                                               nullptr, nullptr, nullptr,              // t0/t1/t2 = 0
                                               &gamecore::coliJudgeNotWater,           // t3
                                               nullptr);                               // sp+0 = 0

    const std::int32_t idxS0 = *counter;
    const std::int8_t flagA = work->anyNodeHit;
    const std::int32_t flagB = work->nodeHit[idxS0];

    bool enterFall = false;

    if (flagA == 0) {
        // ---- step node[idx].y toward node[idx].prevY ------------------
        const ::gamecore::WormIKNode* const n = &nodes->node[idxS0];
        const float prev = n->pos[1];
        const float cur = n[1].pos[1];
        const float diff = cur - prev;
        const float step = *gcDelta * 0x1.399998p+3f;  // 0x411CCCCC, one ulp below 9.8f
        float out;
        if (diff < 0.0f) {
            out = (step < -diff) ? (cur + step) : prev;
        } else {
            out = (step < diff) ? (cur - step) : prev;
        }
        nodes->node[*counter + 1].pos[1] = out;
    } else if (hit0 == 0) {
        if (flagB != 0) {
            enterFall = true;
        } else {
            const float k = work->boundDynamics[1] * animDt;
            nodes->node[idxS0 + 1].pos[1] += k;
        }
    }

    if (!enterFall) {
        enterFall = (work->nodeHit[*counter] != 0);
    }

    if (enterFall) {
        // ---- the per-node fall/settle integrator ----------------------
        const float dt = *gcDelta;
        const float base = work->boundDynamics[1];
        const float fallStep = base * dt;
        float velAdd = fallStep;
        if (hit0 != 0) {
            velAdd = 0.0f;
            fall->yVelocity = 0.0f;
            fall->yStep = 0.0f;
        }
        if (fall->bouncesLeft > 0) {
            float newVel = fall->yVelocity * dt;
            fall->yStep = fall->yStep * dt;
            fall->unused_08 = fall->unused_08 * dt;
            newVel = newVel + velAdd;
            fall->yVelocity = newVel;
            if (newVel < fallStep) {
                fall->yVelocity = fallStep;
            }
            fall->yVelocity = fall->yVelocity * 0x1.fae146p-1f;  // 0x3F7D70A3, one ulp below 0.99f
        } else {
            const float dampedStep = fallStep * fall->bounceDamp;
            fall->yVelocity = 0.0f;
            fall->unused_08 = 0.0f;
            fall->yStep = dampedStep;
        }
        if (hit0 == 0) {
            nodes->node[*counter + 1].pos[1] += fall->yStep;
        }
    }

    // ---- clamp the node's travel to a scaled bone length ---------------
    {
        const ::gamecore::WormIKNode* const n = &nodes->node[*counter];
        const vec4f d = vsub(load(n[1].pos), load(n->pos));
        store(fr64, d);

        std::uint8_t* const holder =
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->skeleton);
        const std::int32_t boneIdx = reinterpret_cast<const ::manager::MotIkCtrlWork*>(obj)->nodeIndex;
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(scriptObj)))));
        std::uint8_t* const scaleQ = reinterpret_cast<std::uint8_t*>(&layout->scale[0]);
        std::uint8_t* const bone =
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<const ::manager::SkeletonRec*>(holder)->nodes) +
            boneIdx * 64 + 16;

        const vec4f b = load(bone);
        const vec4f s = load(scaleQ);
        const vec4f scaled = {b.x * s.x, b.y * s.y, b.z * s.z, b.w};
        store(fr48, scaled);
        const float boneLen = vsqrt(dot3(load(fr48), load(fr48)));
        const float nodeLen = vsqrt(dot3(load(fr64), load(fr64)));

        const float limit = boneLen + (nodeLen - boneLen) * 0x1.333332p-3f;  // 0x3E199999
        if (nodeLen < limit) {
            const float k = ::vu0::ps2_div(nodeLen, limit);
            const vec4f bc = {k, k, k, k};
            store(fr64, vmulbc_xyz_x(load(fr64), bc));
            ::gamecore::WormIKNode* const n2 = &nodes->node[*counter];
            store(n2[1].pos, vadd_xyz(load(n2->pos), load(fr64)));
        }
    }

    // ---- the every-sixth-node collision-DB refresh ---------------------
    const std::int32_t idx1 = *counter;
    const ::gamecore::WormIKNode* const nodeQ = &nodes->node[idx1];
    store(fr16, load(nodeQ[1].pos));
    store(fr32, load(work->prevNodePos[idx1 + 1]));
    if (idx1 % 6 == 0) {
        const std::int32_t k = charClass->characterType;
        const std::uint32_t layout =
            static_cast<std::uint32_t>(static_cast<std::int32_t>(charClass->animation.curAnimation.addr));
        ::manager::charrootdyn_getCollisionDB(
            reinterpret_cast<std::uint32_t*>(&charClass->collisionFinderCount),            // a0
            charClass->characterTypeGroups + k * 4,                                        // a1
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(scriptObj)),        // a2
            nodeQ->pos,                                                                    // a3
            work->prevNodePos[idx1],                                                       // t0
            layout != 0 ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(layout) : nullptr,  // t1
            work->collisionDbRange);                                                       // f12
    }

    // ---- the second probe, from the body quad to the node quad ---------
    const std::int64_t hit1 =
        ::manager::ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(fr144),  // a0 = sp+0x90
                                               reinterpret_cast<float*>(fr32),          // a1 = sp+0x20
                                               reinterpret_cast<float*>(fr16),          // a2 = sp+0x10
                                               GC_COLL_PARAMS,                          // a3
                                               nullptr, nullptr, nullptr,               // t0/t1/t2 = 0
                                               &gamecore::coliJudgeNotWater,            // t3
                                               nullptr);                                // sp+0 = 0

    if (hit1 != 0) {
        work->nodeHit[*counter] = 1;
        work->anyNodeHit = 1;
    } else if (hit0 != 0) {
        work->nodeHit[*counter] = 1;
        work->anyNodeHit = 1;
        work->nodeSettled[*counter] = 1;
    }

    if (work->nodeHit[*counter] != 0) {
        if (hit0 == 0) {
            // ---- slide the node out of the surface ---------------------
            const std::int32_t slid = ::manager::SlideCollisionFinder4DCB(
                fr80,                                                               // a0 = sp+0xE0
                reinterpret_cast<const float*>(fr32),                               // a1 = sp+0x20
                reinterpret_cast<const float*>(fr16),                               // a2 = sp+0x10
                reinterpret_cast<std::uint8_t*>(&charClass->collisionFinderCount),  // a3
                nullptr,                                                            // t0
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::coliJudgeNotWater))),  // t1
                0,                                                                // t2
                0.02f,                                                            // f12
                0.01f);                                                           // f13

            if (slid != 0) {
                work->nodeSlid[*counter] = 1;
                store(nodes->node[*counter + 1].pos, load(fr80));
                work->unused_E20[*counter] *= 0.75f;
                if (flagB == 0) {
                    // ---- seed the settle state ---------------------------
                    const std::int32_t i = *counter;
                    float upFactor = *reinterpret_cast<float*>((fr80 + 0x14));
                    if (upFactor < 0.0f)
                        upFactor = 0.0f;
                    const float damp = work->boundDynamics[2];
                    const float accel = work->boundDynamics[0];
                    const float nodeY = nodes->node[i + 1].pos[1];
                    const float initVel = (accel * *gcDelta) * upFactor;
                    fall->settleY = nodeY;
                    fall->yStep = 0.0f;
                    fall->bounceDamp = damp;
                    fall->bouncesLeft = 6;
                    fall->unused_08 = 0.0f;
                    fall->bounceAccel = accel;
                    fall->yVelocity = initVel;
                    work->unused_E20[*counter] = 0.95f;
                } else {
                    // ---- advance the settle state ------------------------
                    const std::int32_t i = *counter;
                    float upFactor = *reinterpret_cast<float*>((fr80 + 0x14));
                    if (upFactor < 0.0f)
                        upFactor = 0.0f;
                    const float settleY = fall->settleY;
                    const float dt = *gcDelta;
                    const float heightAboveSettle = nodes->node[i + 1].pos[1] - settleY;
                    const float damp = fall->bounceDamp;
                    float acc = fall->bounceAccel * dt;
                    fall->yStep = 0.0f;
                    fall->bouncesLeft = fall->bouncesLeft - 1;
                    fall->unused_08 = 0.0f;
                    acc = acc + heightAboveSettle;
                    fall->bounceDamp = damp * damp;
                    acc = acc * damp;
                    acc = acc * upFactor;
                    fall->yVelocity = acc;
                }
            } else {
                work->nodeSlid[*counter] = 0;
            }

            // ---- near-enough flag against the body quad ----------------
            const std::int32_t i = *counter;
            const vec4f d = vsub(load(nodes->node[i + 1].pos), load(work->prevNodePos[i + 1]));
            const float dist = vsqrt(dot3(d, d)) * *gcDelta2;
            work->nodeSettled[i] = static_cast<std::int8_t>((dist < 0x1.999998p-2f) ? 1 : 0);
        }

        // ---- the fall-state tail (also the 0x4022AF80 shortcut's landing) --------------------
        const float yVel = fall->yVelocity;
        const float frameScale = *gcDelta2;
        const float sum = (fall->yStep + yVel) * frameScale;
        fall->yVelocity = yVel * frameScale;
        fall->unused_08 = sum;
        fall->yStep = sum;
    }

    // ---- publish the node quad into the body quad ----------------------
    const std::int32_t iEnd = *counter;
    store(work->prevNodePos[iEnd + 1], load(nodes->node[iEnd + 1].pos));
}
