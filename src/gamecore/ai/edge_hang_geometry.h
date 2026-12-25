#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"

namespace gamecore {
inline float computeGripHangGeometry(::gamecore::KiteWork* kiteWork,
                                     uint8_t* block7E0);  // 0x40190590 player/grip.h
inline float AI_GetInterRatioOutCut(float value, float rangeMin, float rangeMax, float outMin,
                                    float outMax);  // 0x4018BB70

// Exact port of Kite_UpdateNearPlayerGoal (RETAIL GAMECORE 0x4019FDA8)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateNearPlayerGoal is hookable
inline void Kite_UpdateNearPlayerGoal(std::uint8_t* work, std::uint8_t* rec) {
    AOM_MOD_HOOK(Kite_UpdateNearPlayerGoal, work, rec);
    ::gamecore::KiteWork* const workObj = reinterpret_cast<::gamecore::KiteWork*>(work);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // rec is this work's own +0x7E0 block (kite_state_machine passes bytes7E0).
    ::gamecore::KiteWork* const blk =
        reinterpret_cast<::gamecore::KiteWork*>(rec - offsetof(::gamecore::KiteWork, bytes7E0));
    auto posOf = [](std::int32_t obj) {
        return ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
            ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))->posPtr.addr));
    };
    auto distXZ = [](const vec4f& a, const std::uint8_t* b) {
        vec4f d = vsub(a, load(b));
        d = vmul(d, d);
        return vsqrt(vaddbc_z(d, d).x);
    };
    auto flatDir = [workObj](float scale) {
        vec4f v = load(workObj->playerVelocity);
        v.y = 0.0f;
        return vmulbc_x(normalize3(v), qmtc2(scale));
    };
    // Shared by states 2 and 5: place +0x50 at an offset from the +0x24 object, no lower under the
    // self position than the horizontal distance, and keep its height over the object in +0x64.
    auto placeGoal = [&](float scale, float lift, const std::uint8_t* selfPos, const std::uint8_t* otherPos) {
        vec4f off = vmulbc_x(load(blk->randomDir), qmtc2(scale));
        off.y = lift;
        vec4f goal = vadd_xyz(load(otherPos), off);
        const float k = AI_GetInterRatioOutCut(blk->smoothedPlayerSpeed, 3.0f, 15.0f, 0.0f, 10.0f);
        goal = vadd_xyz(goal, flatDir(k));
        store(blk->approachGoalPos, goal);
        const float h = distXZ(load(blk->approachGoalPos), selfPos);
        float y = blk->approachGoalPos[1];
        if (h < *reinterpret_cast<const float*>(selfPos + 4) - y) {
            y = *reinterpret_cast<const float*>(selfPos + 4) - h;
            blk->approachGoalPos[1] = y;
        }
        blk->randomDir[1] = y - *reinterpret_cast<const float*>(otherPos + 4);
    };
    auto rearm = [&]() {
        const std::uint8_t* const pos = posOf(::kernel::isysGetThisSubThread());
        const float drop = blk->randomDir[1];
        blk->goalRearmTime = 0.0f;
        std::memcpy(blk->modeGoalFromPos, pos, 16);
        const float top = workObj->playerAIParam.pos[1] + drop;
        if (blk->modeGoalFromPos[1] < top)
            blk->modeGoalFromPos[1] = top;
    };

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    blk->velocityScale = computeGripHangGeometry(workObj, rec);
    const std::int32_t state = blk->subState;
    if (state == 1) {
        std::memcpy(blk->modeGoalNextPos, workObj->playerAIParam.pos, 16);
        return;
    }
    if (state == 0) {
        blk->approachDone = 1;
        return;
    }

    if (state == 2) {
        const std::uint8_t* const selfPos0 = posOf(self);
        const std::int32_t other = workObj->playerObj;
        const std::uint8_t* const selfPos = posOf(::kernel::isysGetThisSubThread());
        const std::uint8_t* const otherPos = posOf(other);
        placeGoal(2.0f, 0.0f, selfPos, otherPos);

        std::memcpy(blk->modeGoalPos, blk->approachGoalPos, 16);
        const vec4f to = load(blk->modeGoalFromPos);
        vec4f dir = vmove_xyz(to, vsub(to, load(blk->modeGoalPos)));
        dir.y = 0.0f;
        dir = vmulbc_x(normalize3(dir), qmtc2(20.0f));
        dir.y = dir.y + 5.0f;
        ::kernel::Mat4 rot;
        ::kernel::iosRotMatrixY(rot, 3.14159250f);  // 0x40490FDA
        dir = mat4_mul_vec4(load(rot.m[0]), load(rot.m[1]), load(rot.m[2]), load(rot.m[3]), dir);
        alignas(16) float far[4];  // sp+16
        store(far, vadd_xyz(load(blk->modeGoalPos), dir));
        store(blk->modeGoalNextPos, vadd_xyz(load(selfPos0), dir));

        if (blk->goalProbeDone == 0) {
            // sp+160 and sp+240, in the low-4GB arena: GetGeometryPointerCollisionDB takes them as words.
            static thread_local const std::uintptr_t s_hitA = ::kernel::ps2mem::createPartition(80, 0x10);
            static thread_local const std::uintptr_t s_hitB = ::kernel::ps2mem::createPartition(80, 0x10);
            std::uint8_t* const hitA = reinterpret_cast<std::uint8_t*>(s_hitA);
            std::uint8_t* const hitB = reinterpret_cast<std::uint8_t*>(s_hitB);
            const auto clip = [](std::uint8_t* out, float* from, float* to) {
                return ::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<std::int32_t*>(out), from, to,
                    static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
                    reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr,
                    nullptr, reinterpret_cast<std::int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc),
                    nullptr);
            };
            // UNRECOVERABLE: when the first probe hits, the second never runs, yet 0x401A0138 still
            // copies sp+304 -- stack left by earlier calls, which the binary does not fix.
            // CHOICE: the second probe buffer's previous contents (tie-breaker: same cell, same frame).
            if (clip(hitA, blk->modeGoalFromPos, blk->modeGoalPos) != 0 || clip(hitB, blk->modeGoalPos, far) != 0)
                blk->goalPathClear = 0;
            else
                blk->goalPathClear = 1;
            std::memcpy(blk->probeHitPosA, hitA + 64, 16);
            std::memcpy(blk->probeHitPosB, hitB + 64, 16);
            blk->goalProbeDone = 1;
        }

        if (5.0f < blk->goalRearmTime)
            rearm();
        return;
    }

    if (state != 5)
        return;

    const float range = distXZ(load(blk->approachGoalPos), posOf(self));
    const float lift0 = AI_GetInterRatioOutCut(range, 30.0f, 50.0f, 0.0f, 3.0f);
    ::manager::LayoutClass* const otherLayout =
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workObj->playerObj)));
    vec4f fwdSelf = quat_matrix_mul(load(workObj->playerPrevQuat), load(::ZUnitVector));
    vec4f fwdOther = quat_matrix_mul(load(ps2ptr<std::uint8_t>(otherLayout->quatPtr.addr)), load(::ZUnitVector));
    fwdSelf.y = 0.0f;
    fwdOther.y = 0.0f;
    fwdSelf = normalize3(fwdSelf);
    fwdOther = normalize3(fwdOther);
    float turn = ::kernel::iosGetACosfExact(dot3(fwdSelf, fwdOther)) * 57.2957802f;  // 0x42652EE0
    const float delta = gcGlobal()->animeDelta;
    turn = 0.0f < delta ? ps2_div(turn, delta) : 0.0f;
    AI_UpdateVelocity(turn, 100.0f, &blk->playerTurnRate);
    float lift = AI_GetInterRatioOutCut(blk->playerTurnRate, 20.0f, 90.0f, 0.0f, 5.0f);
    lift = lift * AI_GetInterRatioOutCut(range, 5.0f, 20.0f, 1.0f, 0.5f);
    const std::int32_t other = workObj->playerObj;
    const std::uint8_t* const selfPos = posOf(::kernel::isysGetThisSubThread());
    const std::uint8_t* const otherPos = posOf(other);
    lift = lift0 + lift;
    placeGoal(5.0f, lift + 2.0f, selfPos, otherPos);

    float timer = blk->goalRearmTime;
    std::memcpy(blk->modeGoalPos, blk->approachGoalPos, 16);
    if (5.0f < timer) {
        rearm();
        timer = 0.0f;
    }
    if (timer == 0.0f) {
        const float rx = ::kernel::iosGetRandom();
        blk->randomDir[0] = (rx + rx) - 1.0f;
        const float rz = ::kernel::iosGetRandom();
        blk->randomDir[2] = (rz + rz) - 1.0f;
    }
}

}  // namespace gamecore
