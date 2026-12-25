#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "ai_util/animal_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../player/weapon_list_struct.h"

namespace gamecore {

// Exact port of driveEntityJudgeState5Exit (RETAIL GAMECORE 0x4019DAC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018F920 -- one argument; state 8 and state 6 exits; kite work layout
// UPGRADED: mods -- driveEntityJudgeState5Exit is hookable
inline uint32_t driveEntityJudgeState5Exit(::gamecore::KiteWork* w) {
    AOM_MOD_HOOK(driveEntityJudgeState5Exit, w);
    auto initHeight = [w]() { return w->editWorkInitData->exitHeight; };
    const int32_t state = w->animal.type;

    if (state == ::gamecore::kAnimalKiteSpecial) {
        if (static_cast<uint32_t>(w->mode - ::gamecore::kKiteModeParentedGround) < 2u)
            return 1;
        if (5.0f < w->moveStateTime)
            return 1;
        if (w->goalAIParam.dist < 15.0f)
            return 1;
        return w->goalAIParam.dY < initHeight() ? 1 : 0;
    }

    if (state == ::gamecore::kAnimalKiteAdvertise) {
        float t = w->goalSlopeSin;
        if (0.0f < t)
            t = 0.0f;
        if (w->goalLineAIParam.dY < initHeight() * (1.0f - t))
            return 1;
        return w->facingDot < 0.5f ? 1 : 0;
    }

    if (w->hasPathPoint == 0)
        return w->goalAIParam.dY < initHeight() ? 1 : 0;

    const float dist = w->curPointAIParam.dist;
    if (dist < 50.0f) {
        const vu0::vec4f d = vu0::vsub(vu0::load(w->goalNextPos), vu0::load(w->goalPos));
        const float len = vu0::vsqrt(vu0::dot3(d, d));
        if (0.5f < ::vu0::ps2_div(w->goalNextPos[1] - w->goalPos[1], len))
            return 1;
    }
    if (w->velocity[2] < 5.0f)
        return 1;
    if (w->goalLineAIParam.dY < initHeight())
        return 1;
    if (w->curPointAIParam.dY < 0.0f)
        return 1;
    if (dist < 15.0f)
        return 1;
    return w->facingDot < 0.5f ? 1 : 0;
}

inline int getSelectWeapon();                                          // player/weapon/weapon_selection.h
inline std::int32_t AI_CheckSightOn(std::uint32_t obj, float radius);  // nico/sight_on.h
inline int32_t AI_CheckDamage_Impact(int32_t unread, void* obj);       // ai/ai_util/damage_checks.h
inline int32_t AI_CheckNearArrow(uint32_t* outPos, uint8_t* checkPos, uint8_t* work);
inline int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b);  // ai/kite_ai.h

// Exact port of Kite_JudgeSurprised (RETAIL GAMECORE 0x4019DFB0)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeSurprised is hookable
inline std::int32_t Kite_JudgeSurprised(std::uintptr_t workRaw) {
    AOM_MOD_HOOK(Kite_JudgeSurprised, workRaw);
    ::gamecore::KiteWork* const work = reinterpret_cast<::gamecore::KiteWork*>(workRaw);
    if (work->surprised != 0)
        return 1;
    if (work->isLeader == 0)
        return *::kernel::ps2mem::ps2ptr<std::int32_t>(
                   static_cast<std::uint32_t>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                                                  static_cast<std::int32_t>(work->leaderWork.addr))) +
                                              0x288)) != 0
                   ? 1
                   : 0;

    std::uint8_t* const target = reinterpret_cast<std::uint8_t*>(&work->kitePathWork.layout);
    const float range = work->playerSpeed;
    const float dist = vu0::length3(vu0::vsub(vu0::load(target), vu0::load(work->playerAIParam.pos)));
    if (50.0f < range && dist < 20.0f)
        return 1;
    if (2.0f < range) {
        if (dist < 4.0f)
            return 1;
    } else if (dist < 3.0f) {
        return 1;
    }

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    if (work->checkImpact == 0 &&
        AI_CheckDamage_Impact(0, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self))) != 0)
        return 1;
    alignas(16) std::uint32_t arrowPos[4];
    if (AI_CheckNearArrow(arrowPos, target, work->surprisedArea) != 0)
        return 1;

    const int weapon = getSelectWeapon();
    if (weapon >= ::gamecore::kWeaponBareHands || weapon < ::gamecore::kWeaponBow)
        return 0;

    bool found = false;
    std::int32_t obj = 0;
    for (std::int32_t it = ::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
         it != 0; it = ::kernel::isysGroupForNext(it)) {
        obj = it;
        const std::uintptr_t other =
            ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))
                ->aiWork.addr;
        ::gamecore::KiteWork* const otherObj = reinterpret_cast<::gamecore::KiteWork*>(other);
        if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalKite)
            continue;
        if (otherObj->animal.group08 != work->animal.group08 || otherObj->animal.group04 != work->animal.group04)
            continue;
        if (otherObj->moveRequest == kKiteMoveDeath || otherObj->controlMode != kKiteCtrlDefault)
            continue;
        if (AI_CheckSightOn(static_cast<std::uint32_t>(obj), work->sightRadius) == 0)
            continue;
        found = true;
        break;
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);
    return found;
}

// Exact port of Kite_JudgeLeavePathPoint (RETAIL GAMECORE 0x4019E6C8)
// Name invented: not in the binary
// UPGRADED: mods -- Kite_JudgeLeavePathPoint is hookable
inline std::int32_t Kite_JudgeLeavePathPoint(std::uintptr_t workRaw) {
    AOM_MOD_HOOK(Kite_JudgeLeavePathPoint, workRaw);
    ::gamecore::KiteWork* const work = reinterpret_cast<::gamecore::KiteWork*>(workRaw);
    auto pp = [](std::uintptr_t a) { return reinterpret_cast<const std::int32_t*>(a); };

    if (work->isLeader == 0) {
        if (work->leaderObj == 0)
            return 0;
        const std::uintptr_t leader = static_cast<std::uint32_t>(static_cast<std::int32_t>(work->leaderWork.addr));
        ::gamecore::KiteWork* const leaderObj = reinterpret_cast<::gamecore::KiteWork*>(leader);
        if (leader == 0 || work->prevRequest == kKiteMoveLand || work->controlMode == kKiteCtrlLanding ||
            work->moveRequest == kKiteMoveLand)
            return 0;
        if (Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&leaderObj->prevPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&work->curPathPoint))) != 0) {
            if (work->controlMode != kKiteCtrlDefault)
                return 1;
            if (leaderObj->eventCheck.endedThisFrame != 0)
                reinterpret_cast<std::int32_t&>(work->rerollTimers[3]) = 0;
            return work->rerollPeriods[3] < work->rerollTimers[3] ? 1 : 0;
        }
        if (work->controlMode != kKiteCtrlDefault)
            return 0;
        if (Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&leaderObj->curPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&work->curPathPoint))) != 0)
            return 0;
        if (Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&leaderObj->nextPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&work->curPathPoint))) != 0)
            return 0;
        return Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&leaderObj->pendingNextPathPoint)),
                                 pp(reinterpret_cast<uintptr_t>(&work->curPathPoint))) == 0
                   ? 1
                   : 0;
    }

    if (work->controlMode != kKiteCtrlDefault)
        return 0;

    std::int32_t state = 1;
    std::int32_t obj = 0;
    for (std::int32_t it = ::kernel::isysGroupForFirst(
             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
         it != 0; it = ::kernel::isysGroupForNext(it)) {
        obj = it;
        const std::uintptr_t other =
            ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))
                ->aiWork.addr;
        ::gamecore::KiteWork* const otherObj = reinterpret_cast<::gamecore::KiteWork*>(other);
        if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalKite)
            continue;
        const std::int32_t group = otherObj->animal.group08;
        if (group != work->animal.group08 || otherObj->animal.group04 != work->animal.group04 || group == -1)
            continue;
        if (otherObj->moveRequest == kKiteMoveDeath)
            continue;
        if (Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&work->nextPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&otherObj->curPathPoint))) != 0 ||
            Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&work->pendingNextPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&otherObj->curPathPoint))) != 0) {
            state = -1;
            continue;
        }
        if (work->mode != otherObj->mode)
            state = 0;
        if (Kite_CmpPathPoint(pp(reinterpret_cast<uintptr_t>(&work->curPathPoint)),
                              pp(reinterpret_cast<uintptr_t>(&otherObj->curPathPoint))) == 0)
            state = 0;
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);

    std::uint8_t* const target = reinterpret_cast<std::uint8_t*>(&work->curPathPoint);
    ::gamecore::KiteEditWorkInitData* init = work->editWorkInitData.get();
    const float range = work->playerSpeed;
    const float dist = vu0::length3(vu0::vsub(vu0::load(target), vu0::load(work->playerAIParam.pos)));
    bool near = false;
    if (10.0f < range && dist < init->playerFastDist) {
        near = true;
    } else if (2.0f < range) {
        near = dist < init->playerRunDist;
    } else if (dist < init->playerSlowDist) {
        near = true;
    }
    if (!near && work->mode == ::gamecore::kKiteModeRest && work->randomGoalOnFloor == 0)
        near = work->playerAIParam.dist < 50.0f;
    if (near)
        return 1;

    const std::int32_t self = ::kernel::isysGetThisSubThread();
    if (work->checkImpact == 0 &&
        AI_CheckDamage_Impact(0, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self))) != 0)
        return 1;
    alignas(16) std::uint32_t arrowPos[4];
    if (AI_CheckNearArrow(arrowPos, target, work->surprisedArea) != 0)
        return 1;
    if (state == -1)
        return 1;

    const int weapon = getSelectWeapon();
    if (weapon < ::gamecore::kWeaponBareHands && weapon >= ::gamecore::kWeaponBow) {
        bool found = false;
        std::int32_t seen = 0;
        for (std::int32_t it = ::kernel::isysGroupForFirst(
                 static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));
             it != 0; it = ::kernel::isysGroupForNext(it)) {
            seen = it;
            const std::uintptr_t other = ::manager::GetScriptCharacterClass(
                                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(seen)))
                                             ->aiWork.addr;
            ::gamecore::KiteWork* const otherObj = reinterpret_cast<::gamecore::KiteWork*>(other);
            if (other == 0 || otherObj->animal.type != ::gamecore::kAnimalKite)
                continue;
            if (otherObj->animal.group08 != work->animal.group08 || otherObj->animal.group04 != work->animal.group04)
                continue;
            if (otherObj->moveRequest == kKiteMoveDeath || otherObj->controlMode != kKiteCtrlDefault)
                continue;
            if (AI_CheckSightOn(static_cast<std::uint32_t>(seen), work->sightRadius) == 0)
                continue;
            found = true;
            break;
        }
        if (seen != 0)
            ::kernel::isysGroupForExit(seen);
        if (found)
            return 1;
    }

    if (work->modeTimer < work->modeDuration)
        return 0;
    return state != 0 ? 1 : 0;
}

// Exact port of driveEntityJudgeState0Exit (RETAIL GAMECORE 0x4019E228)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4018FD20 -- kite work layout
// UPGRADED: mods -- driveEntityJudgeState0Exit is hookable
inline uint32_t driveEntityJudgeState0Exit(::gamecore::KiteWork* w) {
    AOM_MOD_HOOK(driveEntityJudgeState0Exit, w);
    if (w->surprised == 0)
        return 0;
    const int32_t mode = w->mode;
    if (mode != ::gamecore::kKiteModeLand2 && mode != ::gamecore::kKiteModeLand4 && mode != ::gamecore::kKiteModeRest &&
        mode != ::gamecore::kKiteModeLand6)
        return 1;
    if (w->isLeader != 0)
        return 0;

    const float range = w->playerSpeed;
    const vu0::vec4f d = vu0::vsub(vu0::load(w->curPathPoint.pos), vu0::load(w->playerAIParam.pos));
    const float dist = vu0::vsqrt(vu0::dot3(d, d));

    if (10.0f < range && dist < w->editWorkInitData->playerFastDist)
        return 1;
    if (2.0f < range && dist < w->editWorkInitData->playerRunDist)
        return 1;
    if (range <= 2.0f && dist < w->editWorkInitData->playerSlowDist)
        return 1;
    if (mode != ::gamecore::kKiteModeRest)
        return 0;
    if (w->randomGoalOnFloor != 0)
        return 0;
    return w->playerAIParam.dist < 50.0f ? 1 : 0;
}

}  // namespace gamecore
