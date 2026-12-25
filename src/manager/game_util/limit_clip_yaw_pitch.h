#pragma once

// Exact port of GAMEUTIL_get_limit_clip_yaw_abs (PREVIEW MANAGER 0x402052b0):
// UPGRADED: mods -- GAMEUTIL_get_limit_clip_yaw_abs is hookable
//   Returns appropriate limit (posLimit or negLimit) if currentYaw is outside
//   the angular range between targetYaw and the limits. Sets *outClipped = 1 if
//   a limit was applied, 0 otherwise.
// UNRECOVERABLE: the C argument ORDER of the GPR argument (a0 = int* outClipped)
//   relative to the FP arguments (f12..f15 = currentYaw, targetYaw, posLimit,
//   negLimit) is undecidable from the disassembly -- PS2 EABI draws GPR and FP
//   arguments from independent pools, so (int*, float x4) and (float x4, int*)
//   compile to byte-identical PS2 code.  CHOICE: pointer LAST.  Tie-breaker: the
//   three other spellings in the tree already put it last -- the global forwarder
//   at gamecore/camera/game_camera_look_at.h:378 and its two call sites
//   in gamecore/player/player_sight_on_yaw_pitch.h.  (gamecore/boss/narga.h held
//   the int-FIRST order until 2026-09-07; it now calls this one.)
inline float GAMEUTIL_get_limit_clip_yaw_abs(float currentYaw, float targetYaw, float posLimit, float negLimit,
                                             int* outClipped) {
    AOM_MOD_HOOK(GAMEUTIL_get_limit_clip_yaw_abs, currentYaw, targetYaw, posLimit, negLimit, outClipped);
    bool clipped = false;
    float result = currentYaw;

    if (GAMEUTIL_is_between_yaw_and_yaw_extend_abs(currentYaw, targetYaw, posLimit, negLimit) == 0) {  // 400552e4
        float signedDiff = GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(targetYaw, currentYaw);            // 400552f8

        // Select limit based on direction
        if (signedDiff >= 0.0f) {
            result = posLimit;
        } else {
            result = negLimit;
        }
        clipped = true;
    }

    if (outClipped != nullptr) {
        *outClipped = clipped;
    }
    return result;
}

// Exact port of GAMEUTIL_get_limit_clip_yaw_rel (PREVIEW MANAGER 0x40201de8):
// UPGRADED: mods -- GAMEUTIL_get_limit_clip_yaw_rel is hookable
inline float GAMEUTIL_get_limit_clip_yaw_rel(float currentYaw, float targetYaw, float posLimitRel, float negLimitRel,
                                             int* outClipped) {
    AOM_MOD_HOOK(GAMEUTIL_get_limit_clip_yaw_rel, currentYaw, targetYaw, posLimitRel, negLimitRel, outClipped);
    constexpr float NEAR_ZERO = 0.0001f;  // 0x38d1b717

    // Resolve absolute posLimit from relative offset.
    float posLimit = targetYaw;
    bool needWrapPos = (posLimitRel < 0.0f) ? (-posLimitRel > NEAR_ZERO) : (posLimitRel > NEAR_ZERO);
    if (needWrapPos) {
        posLimit = normalizeAngle(targetYaw + posLimitRel);
    }

    // Resolve absolute negLimit from relative offset.
    float negLimit = targetYaw;
    bool needWrapNeg = (negLimitRel < 0.0f) ? (-negLimitRel > NEAR_ZERO) : (negLimitRel > NEAR_ZERO);
    if (needWrapNeg) {
        negLimit = normalizeAngle(targetYaw + negLimitRel);
    }

    return GAMEUTIL_get_limit_clip_yaw_abs(currentYaw, targetYaw, posLimit, negLimit, outClipped);
}

inline int GAMEUTIL_act_pitch_rot(float pitch, float maxPitch, float minPitch, float* out, const float* in,
                                  int clampCheck);

// Exact port of GAMEUTIL_act_pitch_rot_limit_clip (RETAIL MANAGER 0x40203320)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203220 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_act_pitch_rot_limit_clip is hookable
// a1 and a2 are forwarded untouched to GAMEUTIL_act_pitch_rot, so this takes its whole argument list.
inline int GAMEUTIL_act_pitch_rot_limit_clip(float pitch, float maxPitch, float minPitch, float* out, const float* in,
                                             int clampCheck) {
    AOM_MOD_HOOK(GAMEUTIL_act_pitch_rot_limit_clip, pitch, maxPitch, minPitch, out, in, clampCheck);
    constexpr float kPitchLimit = 0x1.7bc89cp+0f;                                               // 0x3FBDE44E
    constexpr float kEpsilon = 0x1.a36e2ep-14f;                                                 // 0x38D1B717
    const int result = GAMEUTIL_act_pitch_rot(pitch, maxPitch, minPitch, out, in, clampCheck);  // 40203344

    float cur = ::kernel::iosGetACosfExact(out[2]);  // 40203354
    if (out[1] < 0.0f)
        cur = -cur;
    if (kPitchLimit < cur)
        cur = kPitchLimit;
    else if (cur < -kPitchLimit)
        cur = -kPitchLimit;

    float limit;
    if (maxPitch < cur)  // 402033a0
        limit = maxPitch;
    else if (cur < minPitch)  // 40203430
        limit = minPitch;
    else
        return result;

    if ((limit < 0.0f) ? (-limit <= kEpsilon) : (limit <= kEpsilon)) {
        std::memcpy(out, ::ZUnitVector, 16);  // 40203498 lq / 402034a0 sq
        return 1;
    }
    if (kPitchLimit < limit)
        limit = kPitchLimit;
    else if (limit < -kPitchLimit)
        limit = -kPitchLimit;
    alignas(16)::kernel::Mat4 rot;         // sp+0x00
    ::kernel::iosRotMatrixX(rot, -limit);  // 402034e0
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(out), rot,
                                *reinterpret_cast<const ::kernel::Mat4*>(::ZUnitVector));  // 402034f4
    return 1;
}
