#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"

namespace manager {
uint8_t* GetCollisionDBPlane(uint8_t* collResult);
}

#include "chara_action_side_limit.h"

// Exact port of evaluateCharacterActionState (RETAIL GAMECORE 0x401B6770)
// Name invented: not in the binary
// UPGRADED: mods -- evaluateCharacterActionState is hookable
// Cases follow the jump table at 0x40232740, indexed by *(+0x158) - 1.
inline void evaluateCharacterActionState(void* namazuWork) {
    AOM_MOD_HOOK(evaluateCharacterActionState, namazuWork);
    ::gamecore::NamazuWork* const s0 = reinterpret_cast<::gamecore::NamazuWork*>(namazuWork);

    const auto setState = [s0](int32_t v) { s0->mode = v; };
    const auto moveFlagC = [s0]() { return s0->editWorkInitData->heightControlFlag; };
    const float k10 = 10.0f;
    const float k5 = 5.0f;
    const float k08 = __builtin_bit_cast(float, 0x3F4CCCCCu);
    const float k0707 = __builtin_bit_cast(float, 0x3F3504F1u);
    const float k099 = __builtin_bit_cast(float, 0x3F7D70A3u);
    const float k09 = __builtin_bit_cast(float, 0x3F666666u);
    const float k7071 = __builtin_bit_cast(float, 0x3F3504F3u);
    // (B0 < 10 && 1 < A0) || B0 < 5
    const auto nearSlow = [&]() {
        const float b0 = s0->playerAIParam.dist;
        if (b0 < k10 && 1.0f < s0->playerSpeed)
            return true;
        return b0 < k5;
    };
    // within +-0.99 on +0x1F4
    const auto f4Within = [&]() {
        const float hitPlaneY = s0->hitPlane[1];
        if (hitPlaneY < 0.0f)
            return !(hitPlaneY < -k099);
        return !(k099 < hitPlaneY);
    };
    const auto f4Beyond = [&]() {
        const float hitPlaneY = s0->hitPlane[1];
        if (hitPlaneY < 0.0f)
            return hitPlaneY <= -k7071;
        return k7071 <= hitPlaneY;
    };
    const auto flag244Active = [&]() { return s0->colHit != 0 && 0.0f < s0->localHitDir[0]; };
    // 0x401b69f0 / 0x401b6db8 block, after a GetThisSubThread call.
    const auto settleTest = [&]() {
        ::kernel::isysGetThisSubThread();
        const float b0 = s0->playerAIParam.dist;
        if (b0 < k5) {
            if (1.0f < s0->playerSpeed)
                return false;
            return k09 <= s0->playerAIParam.dirDot;
        }
        if (b0 < k10)
            return -0.5f <= s0->playerAIParam.dirDot;
        return false;
    };

    ::kernel::isysGetThisSubThread();
    const uint32_t idx = static_cast<uint32_t>(s0->moveState - 1);
    if (idx >= 14)
        return;

    switch (idx) {
    case ::gamecore::kNamazuMoveSwim - 1:  // 0x401b68b8
        if (!(s0->areaAIParam.distXZ <= ::vu0::ps2_fmul(s0->layout.radius, k08)) &&
            !(k0707 <= s0->areaAIParam.dirXZDot)) {
            setState(::gamecore::kNamazuMoveReturn);
            return;
        }
        if (nearSlow()) {
            if (flag244Active()) {
                setState(f4Within() ? ::gamecore::kNamazuMoveWallTurnNear : ::gamecore::kNamazuMovePlaneRotStart);
                return;
            }
            setState(settleTest() ? ::gamecore::kNamazuMoveWatch
                                  : ::gamecore::kNamazuMoveFlee);  // 0x401b6a6c beql: 7 when the test fails
            return;
        }
        if (flag244Active()) {  // 0x401b6a80
            if (f4Within()) {
                setState(::gamecore::kNamazuMoveWallTurn);
                return;
            }
            if (moveFlagC() != 0)
                setState(::gamecore::kNamazuMovePlaneRotStart);
            return;
        }
        if (moveFlagC() != 0) {  // 0x401b6b20
            if (::gamecore::charaActionCheckSideLimit(s0, &s0->areaAIParam) != 0) {
                setState(::gamecore::kNamazuMovePlaneRotStart);
                return;
            }
        }
        if (!(s0->moveStateDuration < s0->moveStateTime))
            return;
        if (!(s0->areaAIParam.distXZ <= ::vu0::ps2_fmul(s0->layout.radius, k08)))
            return;
        if (s0->actTimeLimit < s0->actTime && s0->playerParented == 0) {
            setState(::gamecore::kNamazuMoveBrake);
            return;
        }
        if (moveFlagC() != 0)  // 0x401b6ba8
            setState(::gamecore::kNamazuMovePlaneRotStart);
        return;
    case ::gamecore::kNamazuMoveReturn - 1:  // 0x401b6bc0
        setState(::gamecore::kNamazuMoveSwim);
        return;
    case ::gamecore::kNamazuMoveRest - 1:  // 0x401b67b0
        if (nearSlow()) {
            setState(::gamecore::kNamazuMoveFlee);
            return;
        }
        if (s0->moveStateDuration < s0->moveStateTime)
            setState(::gamecore::kNamazuMoveSwim);
        return;
    case ::gamecore::kNamazuMoveBrake - 1: {  // 0x401b6820
        if (nearSlow()) {
            setState(::gamecore::kNamazuMoveFlee);
            return;
        }
        const float f260 = s0->speedScale;
        if (s0->motionSpeedRatio <= f260) {
            const float v14 = s0->editWorkInitData->swimBasicVelocity;
            if (s0->velocity[0] <= ::vu0::ps2_fmul(v14, f260))
                setState(::gamecore::kNamazuMoveRest);
        }
        return;
    }
    case 4:  // 0x401b7014
        return;
    case ::gamecore::kNamazuMoveWatch - 1:  // 0x401b6bc8
        setState(k10 <= s0->playerAIParam.dist ? ::gamecore::kNamazuMoveSwim : ::gamecore::kNamazuMoveFlee);
        return;
    case ::gamecore::kNamazuMoveFlee - 1:  // 0x401b6bf8
        if (!(s0->areaAIParam.distXZ <= ::vu0::ps2_fmul(s0->layout.radius, k08)) &&
            !(k0707 <= s0->areaAIParam.dirXZDot)) {
            setState(::gamecore::kNamazuMoveWatch);
            return;
        }
        if (k10 <= s0->playerAIParam.dist) {
            if (!flag244Active()) {
                setState(::gamecore::kNamazuMoveSwim);
                return;
            }
            if (f4Within()) {
                setState(::gamecore::kNamazuMoveWallTurn);
                return;
            }
            if (moveFlagC() != 0)
                setState(::gamecore::kNamazuMovePlaneRotStart);
            return;
        }
        if (flag244Active()) {  // 0x401b6d18
            if (f4Within()) {
                setState(::gamecore::kNamazuMoveWallTurnNear);
                return;
            }
            if (moveFlagC() != 0)
                setState(::gamecore::kNamazuMovePlaneRotStart);
            return;
        }
        if (settleTest())  // 0x401b6db8: a failed test leaves the state alone
            setState(::gamecore::kNamazuMoveWatch);
        return;
    case ::gamecore::kNamazuMoveWallTurn - 1:      // 0x401b6e48
    case ::gamecore::kNamazuMoveWallTurnNear - 1:  // 0x401b6e50
    case ::gamecore::kNamazuMovePlaneRotEnd - 1:   // 0x401b6fe8
        setState(::gamecore::kNamazuMoveSwim);
        return;
    case ::gamecore::kNamazuMovePlaneRotStart - 1:  // 0x401b6e58
    case ::gamecore::kNamazuMoveUpDownReverse - 1:  // 0x401b6ff0
        setState(::gamecore::kNamazuMoveUpDown);
        return;
    case ::gamecore::kNamazuMoveUpDown - 1: {  // 0x401b6e60
        const bool has244 = s0->colHit != 0;
        bool hit;
        if (has244)
            hit = f4Beyond() && s0->localHitVec[1] < 0.0f;
        else
            hit = ::vu0::ps2_fadd(s0->areaAIParam.dY, s0->layout.halfHeight) <= 0.0f;
        if (hit && s0->planeRotState == ::gamecore::kNamazuPlaneRotUp) {
            setState(::gamecore::kNamazuMoveUpDownReverse);
            return;
        }
        if (has244)
            hit = f4Beyond() && 0.0f < s0->localHitVec[1];
        else
            hit = 0.0f <= ::vu0::ps2_fsub(s0->areaAIParam.dY, s0->layout.halfHeight);
        if (hit && s0->planeRotState == ::gamecore::kNamazuPlaneRotDown) {
            setState(::gamecore::kNamazuMovePlaneRotEnd);
            return;
        }
        if (s0->moveStateDuration < s0->moveStateTime)
            setState(::gamecore::kNamazuMovePlaneRotEnd);
        return;
    }
    case ::gamecore::kNamazuMoveDamage - 1:  // 0x401b6ff8
        if (s0->moveStateDuration < s0->moveStateTime)
            setState(::gamecore::kNamazuMoveDead);
        return;
    default:
        return;
    }
}

// Exact port of updateQuaternionMatrix (RETAIL GAMECORE 0x401B63E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A22C8 -- character class offsets
// UPGRADED: mods -- updateQuaternionMatrix is hookable
inline void updateQuaternionMatrix(::gamecore::NamazuWork* namazu) {
    AOM_MOD_HOOK(updateQuaternionMatrix, namazu);
    using namespace vu0;

    uint8_t* thisThread = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(::kernel::isysGetThisSubThread()));
    ::manager::CharacterClass* selfChara = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(thisThread)));
    // ::manager::GetLayoutClass is `int32_t(int32_t)` (link/link_bridges.h) — it takes and
    // returns a 4-byte PS2 handle, not a host pointer, so a0/v0 round-trip through uint32_t.
    ::manager::LayoutClass* selfLayout = ::manager::GetLayoutClass(thisThread);

    // Threshold f1 = (*(s1+0x24c) - *(s1+0x1a4) - *(s1+0x60)) + *((*(s1+0x64))+8)
    float f1 = namazu->swimDepth;
    float f0 = namazu->waterSurfaceY;
    float meanScale = namazu->meanScale;
    f0 = f0 - f1;
    // 401a2310 `lw v0,100(s1)`; +0x64 is `lw` at all eight accesses in 0x401A22C8..0x401A2E5F.
    ::gamecore::NamazuEditWorkInitData* v0p = namazu->editWorkInitData.get();
    int32_t inWater = namazu->inWater;
    f1 = v0p->waterSurfOfs;
    f0 = f0 - meanScale;
    f1 = f0 + f1;

    int32_t setFlag;  // v0 reaching the shared L_240c test (= *(int*)(s1+0x244))
    if (inWater != 0) {
        // v1 != 0 (fall-through): compare f1 against *((*(a2+0x134))+4)
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        const float* cmpPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
        float thr = cmpPos[1];
        if (f1 <= thr) {
            const ::vu0::vec4f YUnitVector = ::vu0::load(::YUnitVector);
            vec4f vf10 = quat_matrix_mul(load(namazu->invQuat), YUnitVector);
            store(namazu->localHitVec, vf10);  // sqc2 vf10,0(a1)

            namazu->colHit = 1;
            store(namazu->localHitDir, load(namazu->localHitVec));  // lq/sq copy +0x1c0 -> +0x1d0
            float y24c = namazu->waterSurfaceY;
            // 0x400330b0 reloc symbol = YUnitVectorInv = (0,-1,0,0) (same reloc trap).
            const ::vu0::vec4f YUnitVectorInv = ::vu0::load(::YUnitVectorInv);
            store(namazu->hitPlane, YUnitVectorInv);  // lq/sq const -> +0x1f0

            uint8_t* p1 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
            float px = *reinterpret_cast<float*>(p1 + 0);
            namazu->hitPos[1] = y24c;  // swc1 f1,+0x1e4
            namazu->hitPos[0] = px;    // swc1 f0,+0x1e0
            uint8_t* p2 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
            float pz = *reinterpret_cast<float*>(p2 + 8);
            namazu->hitPos[2] = pz;  // swc1 f0,+0x1e8
            return;                  // beq zero,zero -> epilogue
        }
        // f1 > thr: the bc1f delay slot loaded v0 = *(s1+0x244); flow reaches L_240c.
        setFlag = namazu->colHit;
    } else {
        // v1 == 0 (L_2408): v0 = *(s1+0x244); flow reaches L_240c.
        setFlag = namazu->colHit;
    }

    // L_240c (shared by both paths above)
    if (setFlag == 0)
        return;

    // --- Block D: orient toward the class target point - (*(a2+0x134)) ---
    vec4f vf5 = load(selfChara->keepColHitPos);
    uint8_t* tgt = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    vec4f vf6 = load(tgt);
    vec4f vf7 = vsub(vf5, vf6);  // vsub.xyzw vf7,vf5,vf6
    uint8_t stackBuf[16];
    store(stackBuf, vf7);        // sqc2 vf7,0(sp)
    vec4f vf8 = load(stackBuf);  // lqc2 vf8,0(sp)

    vec4f vf10 = quat_matrix_mul(load(namazu->invQuat), vf8);
    store(namazu->localHitVec, vf10);  // sqc2 vf10,0(a0)

    // Normalize xyz of the transformed vector (w preserved) -> +0x1d0
    vec4f n = load(namazu->localHitVec);
    vec4f nsq = vmul(n, n);                // vmul.xyz vf7,vf5,vf5
    float lenSq = nsq.x + nsq.y + nsq.z;   // vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z
    float Q = vrsqrt(VF00.w, lenSq);       // vrsqrt Q,vf0w,vf7w
    n = {n.x * Q, n.y * Q, n.z * Q, n.w};  // vmulq.xyz vf5,vf5,Q
    store(namazu->localHitDir, n);         // sqc2 vf5,0(v1)

    // GetCollisionDBPlane(class plane result) -> ptr; copy *(ptr) -> +0x1f0, the target point -> +0x1e0
    uint8_t* plane = ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(&selfChara->keepColHitObject));
    store(namazu->hitPlane, load(plane));  // lq/sq *(v0) -> +0x1f0
    store(namazu->hitPos, load(selfChara->keepColHitPos));
}
