#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {
inline int AI_CheckNormZero(const float* v);                                          // 0x4018BE70
inline std::int32_t Kite_CmpPathPoint(const std::int32_t* a, const std::int32_t* b);  // 0x4019BE28
inline std::int32_t AI_CheckDamage_Impact(std::int32_t, void* obj);                   // 0x4018C3F0
inline std::int32_t AI_CheckNearArrow(std::uint32_t* outPos, std::uint8_t* checkPos,
                                      std::uint8_t* work);  // 0x4018AC10
}

inline int AI_CheckInAnimalLayout(const float* layout, const float* pos);  // ai/ai_util/animal_ai_setup.h
namespace gamecore {
inline int32_t AI_CheckHorseParent(int32_t objHandle);  // horse/horse_parent_checks.h
}  // namespace gamecore

// Exact port of Kite_JudgeNearPlayerOnFoot (RETAIL GAMECORE 0x4019EED0)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeNearPlayerOnFoot is hookable
inline std::int32_t Kite_JudgeNearPlayerOnFoot(::gamecore::KiteWork* work, const float* rec) {
    AOM_MOD_HOOK(Kite_JudgeNearPlayerOnFoot, work, rec);
    const ::gamecore::KiteWork* const blk = reinterpret_cast<const ::gamecore::KiteWork*>(
        reinterpret_cast<const std::uint8_t*>(rec) - offsetof(::gamecore::KiteWork, bytes7E0));
    const float speedRatio = vu0::ps2_div(work->playerAIParam.dY, work->playerAIParam.dist);
    if (work->mode != ::gamecore::kKiteModeNearPlayer)
        return 0;
    if (3.0f < work->playerSpeed)
        return 0;
    if (work->playerAIParam.dirXZDot < 0.173648089f)  // 0x3E31D0CE
        return 0;
    if (speedRatio < 0.173648089f || 0.70710665f < speedRatio)  // 0x3F3504F1
        return 0;
    if (AI_CheckInAnimalLayout(blk->layout810.pos, &work->playerAIParam.pos[0]) == 0)
        return 0;
    if (work->playerAIParam.distXZ < 20.0f)
        return 0;
    if (blk->approachTime < blk->circleTime * 0.5f)
        return 0;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    ::manager::CharacterClass* const chara = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    bool facing = false;
    if (layout->hasGeometryPointer != 0) {
        if (chara->waterIn != 0)
            return 0;
        const float x = work->playerVelocity[0];
        const float y = work->playerVelocity[1];
        const float z = work->playerVelocity[2];
        const float ay = y < 0.0f ? -y : y;
        const float ax = x < 0.0f ? -x : x;
        const float az = z < 0.0f ? -z : z;
        facing = !(ax < ay && az < ay);
    }
    return facing;
}

// Exact port of Kite_JudgeNearPlayerOnHorse (RETAIL GAMECORE 0x4019F090)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeNearPlayerOnHorse is hookable
inline std::int32_t Kite_JudgeNearPlayerOnHorse(::gamecore::KiteWork* work, const float* rec) {
    AOM_MOD_HOOK(Kite_JudgeNearPlayerOnHorse, work, rec);
    const ::gamecore::KiteWork* const blk = reinterpret_cast<const ::gamecore::KiteWork*>(
        reinterpret_cast<const std::uint8_t*>(rec) - offsetof(::gamecore::KiteWork, bytes7E0));
    if (::gamecore::AI_CheckHorseParent(work->playerObj) == 0)
        return 0;
    if (blk->smoothedPlayerSpeed <= 7.0f)
        return 0;
    if (AI_CheckInAnimalLayout(blk->layout810.pos, &work->playerAIParam.pos[0]) == 0)
        return 0;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    ::manager::CharacterClass* const chara = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    bool facing = false;
    if (layout->hasGeometryPointer != 0) {
        if (chara->waterIn != 0)
            return 0;
        const float x = work->playerVelocity[0];
        const float y = work->playerVelocity[1];
        const float z = work->playerVelocity[2];
        const float ay = y < 0.0f ? -y : y;
        const float ax = x < 0.0f ? -x : x;
        const float az = z < 0.0f ? -z : z;
        facing = !(ax < ay && az < ay);
    }
    return facing;
}

// Exact port of Kite_JudgeLeaveNearPlayerOnHorse (RETAIL GAMECORE 0x4019F1C8)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeLeaveNearPlayerOnHorse is hookable
inline std::int32_t Kite_JudgeLeaveNearPlayerOnHorse(::gamecore::KiteWork* work, const float* rec) {
    AOM_MOD_HOOK(Kite_JudgeLeaveNearPlayerOnHorse, work, rec);
    const ::gamecore::KiteWork* const blk = reinterpret_cast<const ::gamecore::KiteWork*>(
        reinterpret_cast<const std::uint8_t*>(rec) - offsetof(::gamecore::KiteWork, bytes7E0));
    if (::gamecore::AI_CheckHorseParent(work->playerObj) == 0)
        return 1;
    if (blk->smoothedPlayerSpeed < 6.0f)
        return 1;
    if (AI_CheckInAnimalLayout(blk->layout810.pos, &work->playerAIParam.pos[0]) == 0)
        return 1;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    ::manager::CharacterClass* const chara = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(work->playerObj)));
    bool facing = false;
    if (layout->hasGeometryPointer != 0) {
        if (chara->waterIn != 0)
            return 1;
        const float x = work->playerVelocity[0];
        const float y = work->playerVelocity[1];
        const float z = work->playerVelocity[2];
        const float ay = y < 0.0f ? -y : y;
        const float ax = x < 0.0f ? -x : x;
        const float az = z < 0.0f ? -z : z;
        facing = !(ax < ay && az < ay);
    }
    return !facing;
}

namespace gamecore {
inline std::int32_t AI_CheckPathPoint(std::int32_t objHandle, const std::uint8_t* point, float radius,
                                      float height);  // path/ai_path_work_update.h
}  // namespace gamecore

// Exact port of Kite_UpdateNearPlayerState (RETAIL GAMECORE 0x4019F588)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_UpdateNearPlayerState is hookable
inline void Kite_UpdateNearPlayerState(::gamecore::KiteWork* work, float* rec) {
    AOM_MOD_HOOK(Kite_UpdateNearPlayerState, work, rec);
    // rec is work's own +0x7E0 block (kite_state_machine passes bytes7E0).
    ::gamecore::KiteWork* const blk = reinterpret_cast<::gamecore::KiteWork*>(reinterpret_cast<std::uint8_t*>(rec) -
                                                                              offsetof(::gamecore::KiteWork, bytes7E0));
    const std::uint8_t* const pointA = reinterpret_cast<const std::uint8_t*>(blk->approachGoalPos);
    const std::uint8_t* const pointB = reinterpret_cast<const std::uint8_t*>(blk->modeGoalPos);
    switch (blk->subState) {
    case ::gamecore::kKiteNearCircle: {
        if (Kite_JudgeNearPlayerOnFoot(work, rec) != 0) {
            blk->subState = ::gamecore::kKiteNearOnFoot;
            return;
        }
        if (Kite_JudgeNearPlayerOnHorse(work, rec) != 0) {
            blk->subState = ::gamecore::kKiteNearOnHorse;
            return;
        }
        const float* const anchor = &work->kitePathWork.specialLayout.pos[0];
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        const float* const pos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layout->posPtr.addr));
        const auto distXZ2 = [](const float* a, const float* b) {
            vu0::vec4f d = vu0::vsub(vu0::load(a), vu0::load(b));
            d = vu0::vmul(d, d);
            return vu0::vaddbc_z(d, d).x;
        };
        const float selfToAnchor = distXZ2(pos, anchor);
        const float recToAnchor = distXZ2(blk->layout810.pos, anchor);
        const float selfToRec = vu0::vsqrt(distXZ2(pos, blk->layout810.pos));
        bool leave = true;
        if (AI_CheckInAnimalLayout(blk->layout810.pos, &work->playerAIParam.pos[0]) != 0) {
            if (AI_CheckInAnimalLayout(anchor, pos) != 0)
                leave = false;
            else if (!(recToAnchor < selfToAnchor))
                leave = 100.0f < blk->layout810.radius - selfToRec;
        }
        if (leave || blk->circleTime < blk->approachTime)
            blk->approachDone = 1;
        return;
    }
    case ::gamecore::kKiteNearOnFoot:
        if (::gamecore::AI_CheckPathPoint(::kernel::isysGetThisSubThread(), pointA, 3.0f, 100.0f) != 0) {
            blk->subState = ::gamecore::kKiteNearLeave;
            return;
        }
        if (Kite_JudgeNearPlayerOnHorse(work, rec) != 0) {
            blk->subState = ::gamecore::kKiteNearOnHorse;
            return;
        }
        if (3.0f < blk->smoothedPlayerSpeed || blk->goalPathClear == 0)
            blk->subState = ::gamecore::kKiteNearLeave;
        return;
    case ::gamecore::kKiteNearLeave:
        if (::gamecore::AI_CheckPathPoint(::kernel::isysGetThisSubThread(), pointB, 5.0f, 100.0f) != 0)
            blk->subState = ::gamecore::kKiteNearLeaveHorse;
        return;
    case ::gamecore::kKiteNearOnHorse:
        if (Kite_JudgeLeaveNearPlayerOnHorse(work, rec) != 0)
            blk->subState = ::gamecore::kKiteNearLeaveHorse;
        return;
    case ::gamecore::kKiteNearLeaveHorse:
        if (5.0f < blk->approachTime && Kite_JudgeNearPlayerOnHorse(work, rec) != 0) {
            blk->subState = ::gamecore::kKiteNearOnHorse;
            return;
        }
        if (::gamecore::AI_CheckPathPoint(::kernel::isysGetThisSubThread(), pointB, 5.0f, 100.0f) != 0) {
            blk->subState = ::gamecore::kKiteNearDone;
            blk->approachDone = 1;
        }
        return;
    default:
        return;
    }
}

// Exact port of validateHangPointGeometry (RETAIL GAMECORE 0x4019E370)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018FE68 -- kite work layout; peers in state 18 (was 17) are skipped
// UPGRADED: mods -- validateHangPointGeometry is hookable
inline std::int32_t validateHangPointGeometry(::gamecore::KiteWork* kite) {
    AOM_MOD_HOOK(validateHangPointGeometry, kite);
    using namespace vu0;
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    vec4f up = {0.0f, (kite->circleSide < 0) ? -1.0f : 1.0f, 0.0f, 0.0f};
    alignas(16) float goalDir[4];
    store(goalDir, vsub(load(kite->goalNextPos), load(kite->goalPos)));
    goalDir[1] = 0.0f;
    if (::gamecore::AI_CheckNormZero(goalDir) != 0) {
        {
            const vec4f v = load(goalDir);
            store(goalDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
        }
        const vec4f d = load(goalDir);
        up = {up.y * d.z - up.z * d.y, up.z * d.x - up.x * d.z, up.x * d.y - up.y * d.x, 0.0f};
        if (dot3(load(kite->forwardFlat), up) <= 0.0f)
            return 0;
    }
    if (kite->isLeader == 0) {
        if (::gamecore::Kite_CmpPathPoint(
                reinterpret_cast<const std::int32_t*>(
                    &::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                         static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->leaderWork.addr)))
                         ->curPathPoint),
                reinterpret_cast<const std::int32_t*>(&kite->curPathPoint)) != 0)
            return 0;
        if (::gamecore::Kite_CmpPathPoint(
                reinterpret_cast<const std::int32_t*>(
                    &::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                         static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->leaderWork.addr)))
                         ->curPathPoint),
                reinterpret_cast<const std::int32_t*>(&kite->curPathPoint)) == 0)
            return 1;
        return (::kernel::ps2mem::ps2ptr<const ::gamecore::KiteWork>(
                    static_cast<std::uint32_t>(static_cast<std::int32_t>(kite->leaderWork.addr)))
                    ->mode == ::gamecore::kKiteModeCircle)
                   ? 0
                   : 1;
    }
    if (::gamecore::AI_CheckNormZero(goalDir) != 0) {
        ::manager::LayoutClass* const lay =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        vec4f toSelf = vsub(load(::kernel::ps2mem::ps2ptr<const void>(lay->posPtr.addr)), load(kite->goalPos));
        toSelf.y = 0.0f;
        toSelf = vmove_xyz(toSelf, vmulq(toSelf, vrsqrt(VF00.w, dot3(toSelf, toSelf))));
        if (0.0f < dot3(load(goalDir), toSelf))
            return 0;
        if (0.0f <= dot3(up, toSelf))
            return 0;
    }
    if (kite->modeTimer < kite->modeDuration)
        return 0;

    // Grade this hop against every kite of the same pair (+4/+8) not in state 18: s4 = -1 when one
    // disagrees on +0x640/+0x660, 0 when one shares the +0x600 point or differs in +0x274.
    std::int32_t hangOk = 1;
    std::uint32_t lastNode = 0;
    for (std::uint32_t node = static_cast<std::uint32_t>(::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup))));
         node != 0; node = static_cast<std::uint32_t>(::kernel::isysGroupForNext(static_cast<std::int32_t>(node)))) {
        lastNode = node;
        const ::manager::ScriptCharacterClass* const cc =
            ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastNode)));
        const std::uint32_t peerAddr = cc->aiWork.addr;
        ::gamecore::KiteWork* const peerAddrObj = ::kernel::ps2mem::ps2ptr<::gamecore::KiteWork>(peerAddr);
        if (peerAddr == 0)
            continue;
        const ::gamecore::KiteWork* const peer = peerAddrObj;
        if (peer->animal.type != ::gamecore::kAnimalKite || peer->animal.group08 != kite->animal.group08 ||
            peer->animal.group04 != kite->animal.group04 || peer->animal.group08 == -1 ||
            peer->moveRequest == ::gamecore::kKiteMoveDeath)
            continue;
        if (::gamecore::Kite_CmpPathPoint(reinterpret_cast<const std::int32_t*>(&kite->nextPathPoint),
                                          reinterpret_cast<const std::int32_t*>(&peer->curPathPoint)) != 0) {
            hangOk = -1;
            continue;
        }
        if (::gamecore::Kite_CmpPathPoint(reinterpret_cast<const std::int32_t*>(&kite->pendingNextPathPoint),
                                          reinterpret_cast<const std::int32_t*>(&peer->curPathPoint)) != 0) {
            hangOk = -1;
            continue;
        }
        if ((kite->mode ^ peer->mode) != 0)
            hangOk = 0;
        if (::gamecore::Kite_CmpPathPoint(reinterpret_cast<const std::int32_t*>(&kite->curPathPoint),
                                          reinterpret_cast<const std::int32_t*>(&peer->curPathPoint)) == 0)
            hangOk = 0;
    }
    if (lastNode != 0)
        ::kernel::isysGroupForExit(static_cast<std::int32_t>(lastNode));
    return (hangOk != 0) ? 1 : 0;
}
