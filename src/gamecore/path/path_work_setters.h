#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../ios/isys_accessors.h"
#include "../motion/reset_base_move_fields.h"
#include "../boss/worm/worm_base_move_tuning.h"
#include "../../kernel/math/vu0_intrinsics.h"  // MOVED UP from :736 -- see the note there.
#include "../../manager/character/character_class_struct.h"
#include "user_path_work_struct.h"

void init_base_move_work(std::uintptr_t charaObj, std::uint8_t* fastLegWorkBytes);
void resetAttackWork(uint64_t charaObj);

namespace gamecore {

// Exact port of setAngleStabilizeYPathWork (PREVIEW GAMECORE 0x401D9CC0):
// UPGRADED: mods -- setAngleStabilizeYPathWork is hookable
//   Store value to offset 0xec (236) - angle stabilization Y-axis flag/value
inline void setAngleStabilizeYPathWork(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setAngleStabilizeYPathWork, workRaw, value);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    work->angleStabilizeY = value;
}

// Exact port of getPathStatus (RETAIL GAMECORE 0x401F9470)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA2A8 -- user path work offsets
// UPGRADED: mods -- getPathStatus is hookable
inline int getPathStatus(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(getPathStatus, pathWork);
    int status = pathWork->userPathMode;

    if (status == kUserPathModeAttain) {
        if (pathWork->passageCount != 0 || pathWork->wayFinish != 0) {
            return 1;
        }
        return 0;
    } else if (status > kUserPathModeAttain) {
        // An always-run delay slot zeroes v0, so every status >= 2 returns 0.
        return (status == kUserPathModeRoute && pathWork->passageCount != 0) ? 1 : 0;
    } else {
        if (status == kUserPathModeNone) {
            return 1;
        }
        return 0;
    }
}

// Exact port of getAimPosFromPathManager (PREVIEW GAMECORE 0x401D9AC8):
// UPGRADED: mods -- getAimPosFromPathManager is hookable
inline bool getAimPosFromPathManager(void* pathManager, float* outPos) {
    AOM_MOD_HOOK(getAimPosFromPathManager, pathManager, outPos);
    ::gamecore::PassageWork* const result = ::gamecore::getPassageWork(pathManager, 0u);
    if (result != nullptr) {
        // Copy 16-byte vec4 (original uses lq/sq - 128-bit load/store)
        outPos[0] = result->pos[0];
        outPos[1] = result->pos[1];
        outPos[2] = result->pos[2];
        outPos[3] = result->pos[3];
        return true;
    }
    return false;
}

}  // namespace gamecore
#include "../locomotion/fast_leg_ctrl_work_create.h"
#include "../locomotion/slow_leg_ctrl_work_create.h"
namespace gamecore {

// Exact port of getPPointPasasgeNum (RETAIL GAMECORE 0x401FC740)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DD398 -- user path work offsets
// UPGRADED: mods -- getPPointPasasgeNum is hookable
inline int getPPointPasasgeNum(uint8_t* pathWorkRaw) {
    AOM_MOD_HOOK(getPPointPasasgeNum, pathWorkRaw);
    ::gamecore::UserPathWorkEx* const pathWork = reinterpret_cast<::gamecore::UserPathWorkEx*>(pathWorkRaw);
    int type = pathWork->exMode;
    if (type == ::gamecore::kUserPathExChildSubPoint) {
        return pathWork->pPointPassageNum;
    }
    return 0;
}

// Exact port of setPlayerWayColCheckPathWork (RETAIL GAMECORE 0x401F8CD0)
// UPGRADED: mods -- setPlayerWayColCheckPathWork is hookable
// RETAIL-ONLY setPlayerWayColCheckPathWork (retail 0x401f8cd0, size 0x8):
inline void setPlayerWayColCheckPathWork(::gamecore::UserPathWork* work, int value) {
    AOM_MOD_HOOK(setPlayerWayColCheckPathWork, work, value);
    work->playerWayColCheck = value;
}

// Exact port of setPathRayWideParam (RETAIL GAMECORE 0x401F95F8):
// UPGRADED: mods -- setPathRayWideParam is hookable
// UNRECOVERABLE: the ORDER of the float and int parameters is undecidable from the binary.
//   PS2 EABI draws a1 (GPR) and f12 (FP) from independent register pools, so
//   `f(work, int, float)` and `f(work, float, int)` compile to byte-identical PS2 code.  The
//   pools are NOT independent on the x64 host, so the choice is load-bearing at call sites.
//   CHOICE: (work, int, float), i.e. the order kept here.  Tie-breaker: it is the spelling of
//   the copy that survives, and there are ZERO call sites anywhere under src/ to keep
//   consistent -- so nothing is bound either way today.
//   ⚠ It disagrees with the sibling of identical PS2 shape: setSelfColAndNearMinDist
//   (0x401f8bf0) is spelled (obj, FLOAT, int) and its two call sites in
//   boss/eel.h pass it that way.  Whoever gives this function its first call site should
//   settle the two together rather than trust either spelling on its own.
inline void setPathRayWideParam(uint8_t* workRaw, int param, float floatValue) {
    AOM_MOD_HOOK(setPathRayWideParam, workRaw, param, floatValue);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    work->pathRayWide = param;
    work->pathRayWideDist = floatValue;
}

// Exact port of setSearchPointMax (RETAIL GAMECORE 0x401F95E0):
// UPGRADED: mods -- setSearchPointMax is hookable
inline void setSearchPointMax(::gamecore::UserPathWork* work, int maxValue) {
    AOM_MOD_HOOK(setSearchPointMax, work, maxValue);
    if (maxValue > 0) {
        work->searchPointMax = maxValue;  // 401f95f4  sw a1,956(a0)
    } else {
        work->searchPointMax = 896;  // 401f95ec  sw v0,956(a0)
    }
}

// Exact port of deletePassageWork (RETAIL GAMECORE 0x401F8A30)
// the passage-entry delete loop -- grounded on PREVIEW 0x401d7d30-0x401d7d98.
// UPGRADED: mods -- deletePassageWork is hookable
inline void deletePassageWork(::gamecore::UserPathWork* work, int index) {
    AOM_MOD_HOOK(deletePassageWork, work, index);
    // 401d7d30 (retail 401f8a34)
    int32_t count = work->passageCount;
    // 401d7d34: a zero count returns without touching the count field at all.
    if (count == 0)
        return;

    // 401d7d38 -- delay slot of a plain BEQ, so it always runs.
    int32_t last = count - 1;

    int32_t i = index;  // 401d7d44 'daddu a3,s5,zero'

    // 401d7d3c 'sltu v0,s5,v0' is UNSIGNED, over the 64-bit sign-extended register values, so
    // a negative index compares ABOVE last and skips the loop entirely.  The previous signed
    // `index < last` let index = -1 enter the loop and write 32 bytes BELOW the array base.
    if (static_cast<uint64_t>(static_cast<int64_t>(i)) < static_cast<uint64_t>(static_cast<int64_t>(last))) {
        // 401d7d48-401d7d50: a2 addresses the SOURCE entry, one slot above the destination.
        ::gamecore::PassageWork* src = &work->passages[1] + i;
        for (;;) {
            ::gamecore::PassageWork* dest = src - 1;  // the stores are -32(a2) .. -8(a2)

            // 401d7d58-401d7d78.  The binary issues all four 64-bit loads before all four
            // 64-bit stores; [dest,dest+32) and [src,src+32) are exactly adjacent and
            // therefore disjoint, so interleaving them here is observationally identical.
            reinterpret_cast<uint64_t*>(dest)[0] = reinterpret_cast<uint64_t*>(src)[0];
            reinterpret_cast<uint64_t*>(dest)[1] = reinterpret_cast<uint64_t*>(src)[1];
            reinterpret_cast<uint64_t*>(dest)[2] = reinterpret_cast<uint64_t*>(src)[2];
            reinterpret_cast<uint64_t*>(dest)[3] = reinterpret_cast<uint64_t*>(src)[3];

            // 401d7d7c 'sh zero,-8(a2)' -- clips the low halfword of the quad just written.
            dest->lock = 0;

            ++i;  // 401d7d5c 'addiu a3,a3,1'

            // 401d7d80-401d7d84: the count is reloaded each iteration.  Nothing in the body
            // can change it (the 20-entry array ends exactly AT work+0x380 and the highest
            // source read is entry 19), so the value is invariant -- reproduced for shape.
            count = work->passageCount;
            last = count - 1;

            ++src;  // 401d7d90 -- always-run delay slot

            // 401d7d88-401d7d8c: same UNSIGNED compare closes the loop.
            if (!(static_cast<uint64_t>(static_cast<int64_t>(i)) < static_cast<uint64_t>(static_cast<int64_t>(last)))) {
                break;
            }
        }
    }

    // 401d7d94-401d7d98
    work->passageCount = last;
}

extern "C" {
// setDataHeaderFromAreaIdx (GAMECORE 0x401d9b48): defined below, line 749
int32_t setDataHeaderFromAreaIdx(uint8_t* pathWork);
}
int32_t GetStageAreaNumberByPos(void* pos);

// Exact port of setDataHeaderFromAreaIdx (PREVIEW GAMECORE 0x401D9B48) -- the whole function is TWO
// UPGRADED: mods -- setDataHeaderFromAreaIdx is hookable
// UNRECOVERABLE: the return TYPE.  The delay slot only proves v0 == 1; int32_t vs a boolean
// "succeeded" flag is undecidable, and both call sites discard the
// result.  CHOICE: int32_t, matching the other v0-returning path predicates in this file.
extern "C" inline int32_t setDataHeaderFromAreaIdx(uint8_t* pathWork) {
    AOM_MOD_HOOK(setDataHeaderFromAreaIdx, pathWork);
    return 1;
}

// Exact port of resetUserPathWork (RETAIL GAMECORE 0x401F8AB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9B50 -- user path work offsets; two more
// UPGRADED: mods -- resetUserPathWork is hookable
// indices (+0x88, +0x8C) are reset to -1
inline void resetUserPathWork(uint8_t* param1, uint8_t* pathWork) {
    AOM_MOD_HOOK(resetUserPathWork, param1, pathWork);
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
    using namespace vu0;

    ::manager::CharacterClass* context = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(param1));

    const int32_t initValue = -1;

    pathWorkObj->passageCount = 0;
    pathWorkObj->attainUpdate = 0;
    pathWorkObj->attainDirOn = 0;
    pathWorkObj->attainLock = 0;
    pathWorkObj->routePointIdx = initValue;
    pathWorkObj->routeAreaIdx = initValue;
    pathWorkObj->entryPointIdx = initValue;
    pathWorkObj->entryAreaIdx = initValue;

    int32_t allocated = pathWorkObj->attainLinked;
    if (allocated != 0) {
        pathWorkObj->attainLinked = 0;
        (void)::manager::DeleteTwoWayLink(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&pathWorkObj->attainLink))));
    }

    const float pi = 0x1.921fb40000000p+1;  // 0x40490fda
    pathWorkObj->attainRad = pi;

    pathWorkObj->prevUserPathMode = initValue;
    pathWorkObj->attainObj = 0;
    pathWorkObj->wayFinish = 0;
    pathWorkObj->wayForRoute = 0;
    pathWorkObj->tempAttain = 0;
    pathWorkObj->nearPointIdx = initValue;
    pathWorkObj->nearAreaIdx = initValue;
    pathWorkObj->lastPassagePointIdx = initValue;
    pathWorkObj->lastPassageAreaIdx = initValue;
    pathWorkObj->nowPassagePointIdx = initValue;
    pathWorkObj->nowPassageAreaIdx = initValue;
    pathWorkObj->attainMode = 0;
    pathWorkObj->userPathMode = initValue;

    // Copy position from entity context to pathWork (vec4, 16 bytes)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* contextPos = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(context->layout.posPtr.addr));
    vec4f pos = load(contextPos);
    store(pathWorkObj->pos, pos);
    store(pathWorkObj->prevPos, pos);

    uint8_t* contextQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(context->layout.quatPtr.addr));
    vec4f quat = load(contextQuat);

    // Quaternion to Euler conversion using VU0 operations
    // vmul.xyzw vf5, vf4, vf4  → square all components
    vec4f vf5;
    vf5.x = quat.x * quat.x;
    vf5.y = quat.y * quat.y;
    vf5.z = quat.z * quat.z;
    vf5.w = quat.w * quat.w;

    // vmr32.xyzw vf6, vf4 → rotate components (xyzw → yzwx)
    vec4f vf6 = vmr32(quat);

    // vmul.xyzw vf7, vf6, vf4
    vec4f vf7;
    vf7.x = vf6.x * quat.x;
    vf7.y = vf6.y * quat.y;
    vf7.z = vf6.z * quat.z;
    vf7.w = vf6.w * quat.w;

    // vmr32.xyzw vf6, vf6
    vf6 = vmr32(vf6);

    // vmul.xyzw vf8, vf6, vf4
    vec4f vf8;
    vf8.x = vf6.x * quat.x;
    vf8.y = vf6.y * quat.y;
    vf8.z = vf6.z * quat.z;
    vf8.w = vf6.w * quat.w;

    // Build the forward(Z) direction (vf6 output):
    // vsubbc.z.x vf6, vf0, vf5  → vf6.z = vf0.z - vf5.x
    vf6.z = VF00.z - vf5.x;

    // vsubbc.z.y vf6, vf6, vf5  → vf6.z = vf6.z - vf5.y
    vf6.z = vf6.z - vf5.y;

    // vaddbc.y.w vf6, vf7, vf7  → vf6.y = vf7.y + vf7.w
    vf6.y = vf7.y + vf7.w;

    // vsubbc.x.y vf6, vf8, vf8  → vf6.x = vf8.x - vf8.y
    vf6.x = vf8.x - vf8.y;

    // vsub.w vf6, vf0, vf0  → vf6.w = 1 - 1 = 0
    vf6.w = VF00.w - VF00.w;

    // vadd.w vf5, vf0, vf0  → vf5.w = 1 + 1 = 2
    vf5.w = VF00.w + VF00.w;

    // vmulbc.xyz.w vf6, vf6, vf5  → vf6.xyz *= vf5.w (= 2); .w is NOT written
    vf6.x *= vf5.w;
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;

    // vaddbc.z.w vf6, vf6, vf0  → vf6.z += vf0.w = 1.0
    vf6.z += VF00.w;

    // Store the direction to pathWork+0x20
    store(pathWorkObj->frontDir, vf6);

    // The same v0 goes to both cells with `sw`: integer stores.
    int32_t areaNumber = GetStageAreaNumberByPos(contextPos);
    pathWorkObj->prevStageArea = areaNumber;
    pathWorkObj->stageArea = areaNumber;

    setDataHeaderFromAreaIdx(pathWork);
}

}  // namespace gamecore

#include "../boss/worm/worm_ctrl_work_create.h"
#include "../script/attack_work_create.h"

#include "../script/scr_condition.h"
#include "path_work_accessors.h"
#include "user_path_ex_mode.h"
#include "../motion/land_motion_offset.h"
#include "../locomotion/fast_leg_ctrl_work_setters.h"
#include "../animation/gaze_ctrl_work_setters.h"
#include "../locomotion/slow_leg_ctrl_work_setters.h"

#include "../horse/horse_common.h"

#include "../boss/bird.h"
// === end transitional wrapper ===
