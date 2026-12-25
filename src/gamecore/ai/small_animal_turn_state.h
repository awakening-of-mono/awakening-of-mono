#pragma once
#include "animal_ai_decls.h"
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../player/player_start.h"                // player_start_re::importedRecordField
#include "../../kernel/math/ios_math_constants.h"  // ZUnitVector, ZUnitVectorInv
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
inline int32_t AI_CheckHorseParent(int32_t objHandle);  // horse/horse_parent_checks.h
}

inline void computeQuatDirectionAndDispatch(std::uintptr_t gexWork, std::uintptr_t dirAddr, int32_t turnMode,
                                            float turnSpeed);  // 0x4019D900, global scope

// Exact port of updateSmallAnimalTurnState (RETAIL GAMECORE 0x401AEDB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019DA88 -- +0x1A0 = 40 and a dash speed into +0x200, the turn taken
// from the perpendicular foot on the target's forward line, distance bands 5 and 10, cells +0x10
// UPGRADED: mods -- updateSmallAnimalTurnState is hookable
inline void updateSmallAnimalTurnState(std::uintptr_t gexAddr) {
    AOM_MOD_HOOK(updateSmallAnimalTurnState, gexAddr);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const std::uintptr_t current = ::kernel::isysGetThisSubThread();
    const std::uintptr_t work = gexAddr;
    ::gamecore::GexWork* const workObj = reinterpret_cast<::gamecore::GexWork*>(work);
    const std::int32_t target = static_cast<std::int32_t>(static_cast<std::uint32_t>(workObj->playerObj));

    workObj->motion = ::gamecore::kGexMotionDash;
    const float dash =
        ::gamecore::AI_CheckHorseParent(target) != 0
            ? ::gamecore::AI_GetInterRatioOutCut(workObj->playerSpeed, 0.0f, 1.0f, 1.0f, 0x1.199998p+0f)
            : ::gamecore::AI_GetInterRatioOutCut(workObj->playerSpeed, 3.0f, 10.0f, 1.0f, 0x1.199998p+0f);
    if (workObj->motionSpeedRatio < dash)
        workObj->motionSpeedRatio = dash;

    ::manager::LayoutClass* const tgtLayoutObj =
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(target)));
    std::uint8_t* const tgtLayout = reinterpret_cast<uint8_t*>(tgtLayoutObj);
    std::uint8_t* const ownLayout = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(current))));
    auto posOf = [](std::uint8_t* layout) {
        return ps2ptr<float>(reinterpret_cast<::manager::LayoutClass*>(layout)->posPtr.addr);
    };

    alignas(16) float dir[4];     // sp+0
    alignas(16) float lineA[4];   // sp+16
    alignas(16) float lineB[4];   // sp+32
    alignas(16) float foot[4];    // sp+48
    alignas(16) float localD[4];  // sp+64
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(ps2ptr<float>(tgtLayoutObj->quatPtr.addr)), r0, r1, r2);
        store(lineB, mat4_mul_vec4(r0, r1, r2, VF00, load(::ZUnitVector)));
    }
    store(lineB, vadd_xyz(load(posOf(tgtLayout)), load(lineB)));
    std::memcpy(lineA, posOf(tgtLayout), 16);
    ::gamecore::AI_GetHitPosPerpendicular(foot, posOf(ownLayout), lineA, lineB, 0);
    store(dir, vmove_xyz(load(foot), vsub(load(foot), load(posOf(ownLayout)))));
    const float dist = vsqrt(dot3(load(dir), load(dir)));
    if (0x1.a36e2ep-14f < dist)  // 0x38D1B717
        store(dir, vmulbc_x(load(dir), qmtc2(::vu0::ps2_div(1.0f, dist))));
    else
        std::memcpy(dir, ::ZUnitVector, 16);
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(workObj->invQuat), r0, r1, r2);
        store(localD, mat4_mul_vec4(r0, r1, r2, VF00, load(dir)));
    }
    localD[1] = 0.0f;
    {
        const vec4f v = load(localD);
        store(localD, vmove_xyz(v, vmulq(v, vrsqrt(1.0f, dot3(v, v)))));
    }
    float side = dot3(load(::ZUnitVectorInv), load(localD));  // f21
    if (dist < 0x1.999998p-4f)                                // 0x3DCCCCCC
        side = -1.0f;

    auto pickTurn = [&](float r) {
        if (workObj->turnRerollPeriod < workObj->turnRerollTimer) {
            workObj->turn = r < 0.5f ? 6u : (r < 1.0f ? 7u : 5u);
            reinterpret_cast<std::uint32_t&>(workObj->turnRerollPeriod) = 0;
            reinterpret_cast<std::uint32_t&>(workObj->turnRerollTimer) = 0;
        }
    };
    auto turnHalf = [&] {
        pickTurn(::kernel::iosGetRandom());
        ::computeQuatDirectionAndDispatch(work, reinterpret_cast<std::uintptr_t>(dir), 13, 1.0f);
    };
    auto turnBySide = [&] {
        pickTurn(::kernel::iosGetRandom());
        ::computeQuatDirectionAndDispatch(work, reinterpret_cast<std::uintptr_t>(dir), 13,
                                          ps2_fmul(ps2_fadd(side, 1.0f), 0.5f));
    };

    if (::gamecore::AI_CheckHorseParent(target) != 0 && 3.0f < workObj->playerSpeed) {
        if (-0.5f < workObj->playerAIParam.dirDot)
            turnHalf();
        else
            turnBySide();
        return;
    }
    const float range = workObj->playerAIParam.dist;
    if (range < 5.0f) {
        if (0.5f < side || -0.5f < side)
            turnHalf();
        else
            turnBySide();
        return;
    }
    if (range < 10.0f) {
        if (!(0.0f <= side)) {
            workObj->turnRerollPeriod = 0.0f;
            workObj->turn = ::gamecore::kGexTurnNone;
            workObj->turnInput = 0.0f;
            return;
        }
        turnHalf();
        return;
    }

    const float seed = ::kernel::iosGetRandom();
    const float r = ::kernel::iosGetRandom();
    if (workObj->turnRerollPeriod < workObj->turnRerollTimer) {
        workObj->turn = r < 0x1.999998p-3f ? 6u : (r < 0x1.999998p-2f ? 7u : 5u);  // 0x3E4CCCCC, 0x3ECCCCCC
        workObj->turnRerollPeriod = seed;
        reinterpret_cast<std::uint32_t&>(workObj->turnRerollTimer) = 0;
    }
    const std::uint32_t turn = static_cast<std::uint32_t>(workObj->turn);
    if (turn == ::gamecore::kGexTurnL) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        const float in = ps2_fmul(workObj->speedRate, -0.25f);
        workObj->turnInput = in;
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), in);
    } else if (turn == ::gamecore::kGexTurnR) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        const float in = ps2_fmul(workObj->speedRate, 0.25f);
        workObj->turnInput = in;
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), in);
    } else if (turn == ::gamecore::kGexTurnNone) {
        reinterpret_cast<std::uint32_t&>(workObj->turnInput) = 0;
    }
}

// Exact port of dashTowardHeading (RETAIL GAMECORE 0x401AF770)
// Name invented: not in the binary
inline void dashTowardHeading(std::uintptr_t gexAddr) {
    using namespace vu0;
    const std::uintptr_t work = gexAddr;
    ::gamecore::GexWork* const workObj = reinterpret_cast<::gamecore::GexWork*>(work);
    const std::int32_t target = workObj->playerObj;

    workObj->motion = ::gamecore::kGexMotionDash;
    alignas(16) float dir[4];
    std::memcpy(dir, workObj->aiParamB0.quat, 16);
    dir[1] = 0.0f;
    const float dash =
        ::gamecore::AI_CheckHorseParent(target) != 0
            ? ::gamecore::AI_GetInterRatioOutCut(workObj->playerSpeed, 0.0f, 1.0f, 1.0f, 0x1.199998p+0f)
            : ::gamecore::AI_GetInterRatioOutCut(workObj->playerSpeed, 3.0f, 10.0f, 1.0f, 0x1.199998p+0f);
    if (workObj->motionSpeedRatio < dash)
        workObj->motionSpeedRatio = dash;
    float f12 = 0.0f;
    if (::gamecore::AI_CheckNormZero(dir) != 0) {
        const vec4f v = load(dir);
        store(dir, vmove_xyz(v, vmulq(v, vrsqrt(1.0f, dot3(v, v)))));
        f12 = ps2_fmul(ps2_fadd(dir[2], 1.0f), 0.5f);
    }
    ::computeQuatDirectionAndDispatch(work, reinterpret_cast<std::uintptr_t>(&workObj->aiParamB0.dir[0]), 12, f12);
}

// Exact port of chooseTurnAnimation (RETAIL GAMECORE 0x401AF4F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019DE58 -- gated on the bounds box and +0xFC, +0x1A0 = 41, cells +0x10, the turn rate kept at +0x204
// UPGRADED: mods -- chooseTurnAnimation is hookable
//   Chooses a turn state from random samples and work thresholds, then either dispatches the
//   quaternion turn helper (states 6 and 7 outside the box) or issues a direct turn input.
inline void chooseTurnAnimation(std::uintptr_t gexAddr) {
    AOM_MOD_HOOK(chooseTurnAnimation, gexAddr);
    const std::uintptr_t current = ::kernel::isysGetThisSubThread();
    ::gamecore::GexWork* const work = reinterpret_cast<::gamecore::GexWork*>(gexAddr);
    work->motion = ::gamecore::kGexMotionGoF;

    bool inside = false;
    if (work->aiParamB0.distXZ < work->layout.radius && work->aiParamB0.dY < work->layout.halfHeight &&
        -work->layout.halfHeight < work->aiParamB0.dY)
        inside = true;

    if (!inside && work->aiParamB0.dirDot < 0.0f) {
        const float* const limit =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(work->editWorkInitData.addr));
        const float delay = ::kernel::iosGetRandom();
        const float threshold = limit[2];
        const float choice = ::kernel::iosGetRandom();
        if (work->turnRerollPeriod < work->turnRerollTimer) {
            std::uint32_t pick;
            if (choice < threshold)
                pick = 6;
            else
                pick = (choice < threshold + threshold) ? 7u : 5u;
            work->turn = pick;
            work->turnRerollPeriod = delay;
            reinterpret_cast<std::uint32_t&>(work->turnRerollTimer) = 0;
        }
        if (static_cast<std::uint32_t>(work->turn) - 6u < 2u)
            ::computeQuatDirectionAndDispatch(gexAddr, reinterpret_cast<std::uintptr_t>(&work->aiParamB0.dir[0]), 0x0c,
                                              0.25f);  // tail j 0x401AEBC8
        return;
    }

    const float delay = ::kernel::iosGetRandom() * 0.5f;
    const float choice = ::kernel::iosGetRandom();
    if (work->turnRerollPeriod < work->turnRerollTimer) {
        std::uint32_t pick;
        if (choice < 0x1.999998p-3f)  // 0x3E4CCCCC
            pick = 6;
        else
            pick = (choice < 0x1.999998p-2f) ? 7u : 5u;  // 0x3ECCCCCC
        work->turn = pick;
        work->turnRerollPeriod = delay;
        reinterpret_cast<std::uint32_t&>(work->turnRerollTimer) = 0;
    }
    const std::uint32_t state = static_cast<std::uint32_t>(work->turn);
    if (state == ::gamecore::kGexTurnL) {
        work->turnInput = work->speedRate * -0.25f;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), -work->turnInput);  // neg.s
    } else if (static_cast<std::int32_t>(state) < 7) {
        if (state == ::gamecore::kGexTurnNone)
            work->turnInput = 0.0f;
    } else if (state == ::gamecore::kGexTurnR) {
        work->turnInput = work->speedRate * 0.25f;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), work->turnInput);
    }
}

// Exact port of refreshTurnState (RETAIL GAMECORE 0x401AF890)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019E0A8 -- work +0x10 from +0x18C, the turn rate is kept at +0x204, +0x1A0 = 41, and the right turn is +0.25
// UPGRADED: mods -- refreshTurnState is hookable
//   Refreshes turn state from random samples when the timer expires and issues
//   direct turn input for states 6 and 7.
inline void refreshTurnState(std::uintptr_t gexAddr) {
    AOM_MOD_HOOK(refreshTurnState, gexAddr);
    ::gamecore::GexWork* const gex = reinterpret_cast<::gamecore::GexWork*>(gexAddr);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    float delay = ::kernel::iosGetRandom() + 1.0f;
    float choice = ::kernel::iosGetRandom();

    if (gex->turnRerollPeriod < gex->turnRerollTimer) {
        std::uint32_t pick;
        if (choice < 0x1.999998p-3f)  // 0x3E4CCCCC
            pick = 6;
        else
            pick = (choice < 0x1.999998p-2f) ? 7u : 5u;  // 0x3ECCCCCC
        gex->turn = pick;
        gex->turnRerollPeriod = delay;
        reinterpret_cast<std::uint32_t&>(gex->turnRerollTimer) = 0;
    }
    const std::uint32_t state = static_cast<std::uint32_t>(gex->turn);
    gex->motion = ::gamecore::kGexMotionGoF;

    float* const turnRate = &gex->turnInput;
    if (state == 6) {
        *turnRate = gex->speedRate * -0.25f;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), *turnRate);
    } else if (static_cast<std::int32_t>(state) < 7) {
        if (state == 5)
            *turnRate = 0.0f;
    } else if (state == 7) {
        *turnRate = gex->speedRate * 0.25f;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(current),
            ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                             offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(current), *turnRate);
    }
}

// Exact port of updateTimersAndBounds (RETAIL GAMECORE 0x401B0680)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019ECC8 -- the motion-kind pair moves to +0x190 / +0x198, +0x208 takes +0x1CC, and +0x150 copies the player's position
// UPGRADED: mods -- updateTimersAndBounds is hookable
inline void updateTimersAndBounds(std::uintptr_t gexAddr) {
    AOM_MOD_HOOK(updateTimersAndBounds, gexAddr);
    ::gamecore::GexWork* work = reinterpret_cast<::gamecore::GexWork*>(gexAddr);
    ::manager::LayoutClass* const player = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(work->playerObj)));  // s2
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* primary =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
    current = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* secondary =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)))));

    bool descriptor_ok = false;
    if (static_cast<std::uint32_t>(secondary->hasGeometryPointer) != 0) {
        const int32_t desc = ::manager::GetCollisionDBAttributeAdr(
            reinterpret_cast<const std::uint8_t*>(&secondary->geometryPointer));  // 0x402A0860, arity 1
        std::uint64_t bits = *::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(desc));
        descriptor_ok = ((bits & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcAnimalNotEnter);
    }

    if (descriptor_ok) {
        work->onAttrGroundTime = work->onAttrGroundTime + gcGlobal()->animeDelta;
    } else {
        reinterpret_cast<std::uint32_t&>(work->onAttrGroundTime) = 0;
        const std::uint32_t* transform = ::kernel::ps2mem::ps2ptr<const std::uint32_t>(primary->posPtr.addr);
        reinterpret_cast<std::uint32_t&>(work->lastClearPos[0]) = transform[0];
        reinterpret_cast<std::uint32_t&>(work->lastClearPos[1]) = transform[1];
        reinterpret_cast<std::uint32_t&>(work->lastClearPos[2]) = transform[2];
        reinterpret_cast<std::uint32_t&>(work->lastClearPos[3]) = transform[3];
    }

    float limit_x = work->aiParamB0.distXZ;
    float pos_x = work->layout.radius;
    float limit_y = work->aiParamB0.dY;
    float pos_y = work->layout.halfHeight;
    bool inside = false;
    if (limit_x < pos_x && limit_y < pos_y && -pos_y < limit_y) {
        inside = true;
    }

    if (inside) {
        reinterpret_cast<std::uint32_t&>(work->outOfBoundsTime) = 0;
    } else if (static_cast<std::uint32_t>(primary->hasGeometryPointer) != 0) {
        work->outOfBoundsTime = work->outOfBoundsTime + gcGlobal()->animeDelta;
    } else {
        reinterpret_cast<std::uint32_t&>(work->outOfBoundsTime) = 0;
    }

    work->turnRerollTimer = work->turnRerollTimer + gcGlobal()->animeDelta;
    work->stateTime = work->stateTime + gcGlobal()->animeDelta;
    work->prevState = static_cast<std::uint32_t>(work->state);
    work->prevTurn = static_cast<std::uint32_t>(work->turn);
    reinterpret_cast<std::uint32_t&>(work->prevPlayerSpeed) = reinterpret_cast<std::uint32_t&>(work->playerSpeed);
    reinterpret_cast<std::uint32_t&>(work->prevPlayerDist) = reinterpret_cast<std::uint32_t&>(work->playerAIParam.dist);
    work->unused_208 = static_cast<std::uint32_t>(work->gexCommon.tailDetached);
    std::memcpy(reinterpret_cast<void*>(&work->playerPrevPos[0]),
                ::kernel::ps2mem::ps2ptr<const std::uint8_t>(player->posPtr.addr), 16);

    limit_x = work->aiParamB0.distXZ;
    pos_x = work->layout.radius;
    limit_y = work->aiParamB0.dY;
    pos_y = work->layout.halfHeight;
    inside = false;
    if (limit_x < pos_x && limit_y < pos_y && -pos_y < limit_y) {
        inside = true;
    }
    work->wasInBounds = inside ? 1u : 0u;
}
