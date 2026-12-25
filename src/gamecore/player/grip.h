#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "../gamestat/game_flags.h"
#include "../../link/canonical_decls.h"  // ::gamecore::GetSCRCharaAIWorkPtr(void*) — 0x401872F0
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../script/character_work_struct.h"

namespace gamecore {

float _gameFWorkChk(int32_t index);
void _gameFWorkSet(int32_t index, float value);
void startGaugeMaxAddEffect();

// Exact port of addPlayerMaxGrip (RETAIL GAMECORE 0x4011EC20)
// UPGRADED: mods -- addPlayerMaxGrip is hookable
// Adds to max grip (work slot 12), clamps to range [100.0, 700.0], and triggers update if value increased.
inline void addPlayerMaxGrip(float amount) {
    AOM_MOD_HOOK(addPlayerMaxGrip, amount);
    // Get current base max grip from work slot 12
    float currentMax = _gameFWorkChk(12);

    // Add amount
    float newMax = currentMax + amount;

    // Clamp to [100.0, 700.0]
    if (newMax > 700.0f) {  // 0x442f0000
        newMax = 700.0f;
    } else if (newMax < 100.0f) {  // 0x42c80000
        newMax = 100.0f;
    }

    // Set new max grip (work slot 12)
    ::gamecore::_gameFWorkSet(12, newMax);

    // If amount was positive, trigger post-grip-change update
    if (amount > 0.0f) {
        startGaugeMaxAddEffect();
    }
}

// Exact port of computeGripHangGeometry (RETAIL GAMECORE 0x4019F300)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40190590 -- kite work layout; the distance term is scaled by the facing dot; ramp 1..10 -> 0..3
// UPGRADED: mods -- computeGripHangGeometry is hookable
inline float computeGripHangGeometry(::gamecore::KiteWork* kiteWork, uint8_t* block7E0) {
    AOM_MOD_HOOK(computeGripHangGeometry, kiteWork, block7E0);
    using namespace vu0;

    float f26 = 1.0f;

    uint32_t animalType = static_cast<uint32_t>(kiteWork->animal.type);
    if (animalType != 8) {
        return f26;
    }

    const ::gamecore::KiteWork* const blk =
        reinterpret_cast<const ::gamecore::KiteWork*>(block7E0 - offsetof(::gamecore::KiteWork, bytes7E0));
    uint32_t subState = static_cast<uint32_t>(blk->subState);
    if (subState != 5) {
        return f26;
    }

    const int32_t charState = ::kernel::isysGetThisSubThread();  // s0
    ::manager::LayoutClass* const gripLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kiteWork->playerObj)));  // s1
    ::manager::LayoutClass* const threadLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charState)));  // v0

    const int32_t worldPosAddr = static_cast<int32_t>(threadLayout->posPtr.addr);
    vec4f worldPos = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(worldPosAddr)));
    vec4f goalPos = load(blk->approachGoalPos);

    // Calculate XZ distance (Y component ignored)
    vec4f diff = vsub(worldPos, goalPos);
    vec4f diffSq = vmul(diff, diff);  // Only .xz used
    diffSq.x = diffSq.x + diffSq.z;   // Horizontal distance squared
    float horizontalDist = vsqrt(diffSq.x);

    const int32_t quatAddr = static_cast<int32_t>(gripLayout->quatPtr.addr);
    vec4f quat = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(quatAddr)));

    vec4f refVec = load(::ZUnitVector);

    vec4f vf12 = vaddbc_w(VF00, VF00);

    vec4f vf14 = {VF00.y, VF00.z, VF00.w, VF00.x};
    vf14.w = 0.0f;
    vec4f vf15 = vf14;
    vec4f vf16 = vf14;

    vec4f acc = vopmula(quat, vf12);

    // 4019066c 4bc002e9  vmadd.xyz vf11,vf0,vf0 -- vf11.xyz = ACC.xyz + 0*0, and vf11.w is
    //   NOT written, so it still carries the quaternion's w.  Note vf11.xyz is now
    //   (q.y, q.z, q.x), the cyclic rotation vopmula produces -- NOT the quaternion's xyz.
    vec4f vf11 = {acc.x, acc.y, acc.z, quat.w};

    vec4f vf10 = vmadd(acc, vf11, vf12);

    vec4f vf13 = vmul(vf11, vf10);

    acc = vopmula(vf11, vf10);

    vec4f temp = vmaddbc_w(acc, vf10, vf11);
    vf15.x = temp.x;
    vf15.y = temp.y;
    vf15.z = temp.z;

    temp = vmsubbc_w(acc, vf10, vf11);
    vf16.x = temp.x;
    vf16.y = temp.y;
    vf16.z = temp.z;

    acc = vopmula(vf13, vf12);
    vec4f vf17 = vmadd(acc, vf13, vf12);

    acc = vopmula(vf15, vf12);
    vf15 = {acc.x, acc.y, acc.z, vf15.w};

    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    // Shuffle components using vmove operations (building rotation matrix columns)
    vec4f vf17_copy = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17_copy);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17_copy);

    // Matrix-vector multiply: transform refVec by the rotation matrix
    acc = vmulabc_x(vf14, refVec);
    acc = vmaddabc_y(acc, vf15, refVec);
    acc = vmaddabc_z(acc, vf16, refVec);
    vec4f vf10_result = vmaddbc_w(acc, VF00, refVec);

    // Store result to stack temporary (sp+0)
    uint8_t tempBuf[16];
    store(tempBuf, vf10_result);

    // Clear tempBuf+4 (W component)
    *reinterpret_cast<uint32_t*>(tempBuf + 4) = 0;

    // Normalize the vector
    vec4f vf5 = load(tempBuf);
    vec4f vf7 = vmul(vf5, vf5);
    // Horizontal sum for length squared
    float lenSq = vf7.x + vf7.y + vf7.z;
    float invLen = vrsqrt(VF00.w, lenSq);
    vf5 = vmulq(vf5, invLen);
    store(tempBuf, vf5);

    vf5 = load(tempBuf);
    vec4f vf6 = load(kiteWork->forwardFlat);

    // Compute dot product (only .x component used)
    vec4f vf7_ones = vaddbc_w(VF00, VF00);  // (1,1,1,1)
    vec4f dotVec = vmul(vf5, vf6);
    float dotProd = dotVec.x + dotVec.y + dotVec.z;  // Horizontal sum

    float f3 = dotProd;
    float f2 = 0.0f;

    float f12;
    if (f2 < f3) {
        vec4f vf7_dir = load(kiteWork->velocity);
        vec4f lenSqVec = vmul(vf7_dir, vf7_dir);
        float lenSqVal = lenSqVec.x + lenSqVec.y + lenSqVec.z;
        float vecLen = vsqrt(lenSqVal);

        float playerSpeed = blk->smoothedPlayerSpeed;

        f12 = f3 * (playerSpeed - vecLen);
    } else {
        f12 = 0.0f;
    }

    float f23 = 0.0f;
    float f24 = 1.0f;

    float val1 = ::gamecore::AI_GetInterRatioOutCut(f12, f23, 2.0f, f23, f24);
    float f25 = val1;

    float scaleFactor = kiteWork->playerAIParam.dirXZDot;
    f12 = f3 * horizontalDist * scaleFactor;

    if (f12 < f23) {
        f12 = f23;
    }

    float val2 = ::gamecore::AI_GetInterRatioOutCut(f12, f24, 10.0f, f23, 3.0f);

    float playerSpeed2 = blk->smoothedPlayerSpeed;
    float val3 = ::gamecore::AI_GetInterRatioOutCut(playerSpeed2, 5.0f, 10.0f, f23, f24);

    float finalValue = f26 + f25 + val2 * val3;

    return finalValue;
}

// Exact port of nico_playeGripholdOn (RETAIL GAMECORE 0x4017B2A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401720F8 -- character work offsets
// UPGRADED: mods -- nico_playeGripholdOn is hookable
inline void nico_playeGripholdOn(void* obj) {
    AOM_MOD_HOOK(nico_playeGripholdOn, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    if (aiWork == nullptr)
        return;  // low-memory guard, see above
    aiWork->gripHold = 1;
}

// Exact port of nico_playeGripholdOff (RETAIL GAMECORE 0x4017B2C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172120 -- character work offsets
// UPGRADED: mods -- nico_playeGripholdOff is hookable
inline void nico_playeGripholdOff(void* obj) {
    AOM_MOD_HOOK(nico_playeGripholdOff, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    if (aiWork == nullptr)
        return;  // low-memory guard, see nico_playeGripholdOn
    aiWork->gripHold = 0;
}

}  // namespace gamecore

#include "player_status_sprites.h"
#include "../motion/chk_motion_list.h"

#include "player_common.h"
// === end transitional wrapper ===
