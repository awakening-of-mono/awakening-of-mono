#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/motion_kind_struct.h"
#include "../geometry/script_obj_def_struct.h"

// Exact port of set_rot_radi_value_flag_double_spring_interp_cntrl (RETAIL MANAGER 0x402092C0)
// UPGRADED: mods -- set_rot_radi_value_flag_double_spring_interp_cntrl is hookable
inline void set_rot_radi_value_flag_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, int32_t flag) {
    AOM_MOD_HOOK(set_rot_radi_value_flag_double_spring_interp_cntrl, ctrl, flag);
    ctrl->valueMode = flag;
}

// Exact port of reset_double_spring_interp_cntrl (PREVIEW MANAGER 0x40209238):
// UPGRADED: mods -- reset_double_spring_interp_cntrl is hookable
//   Stores val to +0x1c and +0x18, returns pointer to +0x1c.
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl, float val) {
    AOM_MOD_HOOK(reset_double_spring_interp_cntrl, ctrl, val);
    ctrl->value = val;
    ctrl->midValue = val;
    return &ctrl->value;
}

// Exact port of set_param_double_spring_interp_common (PREVIEW MANAGER 0x402091B8):
// UPGRADED: mods -- set_param_double_spring_interp_common is hookable
//   Sets all four spring parameters in DoubleSpringInterpCntrl.
//   params[0..3] = {springK_A, maxSpeed_A, springK_B, maxSpeed_B}
inline void set_param_double_spring_interp_common(float springK_A, float maxSpeed_A, float springK_B, float maxSpeed_B,
                                                  float* params) {
    AOM_MOD_HOOK(set_param_double_spring_interp_common, springK_A, maxSpeed_A, springK_B, maxSpeed_B, params);
    params[0] = springK_A;
    params[1] = maxSpeed_A;
    params[2] = springK_B;
    params[3] = maxSpeed_B;
}

// Exact port of constructor_double_spring_interp_cntrl3D (PREVIEW MANAGER 0x402092a0):
// UPGRADED: mods -- constructor_double_spring_interp_cntrl3D is hookable
inline void constructor_double_spring_interp_cntrl3D(float threshold, float param2, DoubleSpringInterpCntrl3D& ctrl) {
    AOM_MOD_HOOK(constructor_double_spring_interp_cntrl3D, threshold, param2, ctrl);
    for (int i = 0; i < 3; i++) {
        ctrl.valueModes[i] = 0;   // +0x14, +0x18, +0x1c
        ctrl.value[i] = 0.0f;     // +0x30, +0x34, +0x38
        ctrl.midValue[i] = 0.0f;  // +0x20, +0x24, +0x28
    }
    // set_param_double_spring_interp_common (set_param_double_spring_interp_common) with literals
    // 2.0f, -1.0f, 1.0f, -1.0f written into ctrl.springParams[0..3].
    set_param_double_spring_interp_common(2.0f, -1.0f, 1.0f, -1.0f, ctrl.springParams);
    ctrl.threshold = threshold;  // +0x10
    ctrl.midValueW = param2;     // +0x2c
    ctrl.valueW = param2;        // +0x3c
}

// Forward declarations for callees that live in files game_util.h includes AFTER this one
// (game_util/extend.h), and for the one defined later in this file.
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend(float yaw1, float yaw2, float extend, int* outFlag,
                                                             int extendMode);
inline int32_t GAMEUTIL_near_to_aim_pitch_angle(float currentPitch, float speed, float aimPitch, float boundPos,
                                                float boundNeg, float* outPitch, int32_t* outDir, int32_t allowCross);

// Exact port of increaseYawExtendAngle (PREVIEW MANAGER 0x40209718)
// Name invented: not in the binary
// UPGRADED: mods -- increaseYawExtendAngle is hookable
// UNRECOVERABLE: the C order of the single GPR argument (a0 = mode) relative to the six FP
//   arguments (f12..f17) is undecidable -- PS2 EABI draws GPR and FP arguments from
//   independent pools, so any interleaving compiles to byte-identical PS2 code.  CHOICE:
//   the six floats first, then mode.  Tie-breaker: it matches every other function in this
//   family (GAMEUTIL_increase_yaw, GAMEUTIL_near_to_aim_pitch_angle,
//   GAMEUTIL_inc_or_dec_for_near_to_aim_pitch all put their GPR arguments last), and this
//   function has exactly one caller, written here in the same pass.
inline float increaseYawExtendAngle(float currentAngle, float aimAngle, float extendAngle, float speed, float maxAngle,
                                    float timeScale, int32_t mode) {
    AOM_MOD_HOOK(increaseYawExtendAngle, currentAngle, aimAngle, extendAngle, speed, maxAngle, timeScale, mode);
    float tmp = currentAngle;  // 40059768 swc1 f22,0(sp) -- the jal's delay slot
    const float zero = 0.0f;   // f20, 40059730 mtc1 zero,f20
    float acc = zero;          // f21, 4005975c mov.s f21,f20

    const float moveRadi = GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend(currentAngle, aimAngle, extendAngle, nullptr,
                                                                           (mode == 1) ? 1 : 0);

    const float delta = zero - moveRadi;  // 4005976c sub.s f0,f20,f0
    const float negZero = -zero;          // 40059778 neg.s f1,f20 (bc1f delay, always)
    float amount;                         // f20, reused
    if (zero < delta)
        amount = delta - zero;  // 40059780 (beq delay)
    else if (delta < negZero)
        amount = delta - negZero;  // 40059790 (bc1tl, taken only)
    else
        amount = zero;  // f20 keeps its 40059730 value

    if (GAMEUTIL_is_nearly_equal_zero(amount, 0.0001f) == 0) {  // 0x38d1b717
        float step = -amount;
        const float stepRef = step;
        if (0.0f <= speed) {
            step = step * (speed * timeScale);
        }
        float absStep = step;  // 400597d4 mov.s f0,f12 (bc1f delay, always)
        if (step < 0.0f)
            absStep = -step;  // 400597d8 neg.s f0,f12

        bool partial;
        if (amount < 0.0f) {                // 400597dc c.olt.s f20,f1
            partial = (stepRef < absStep);  // 400597e8 c.olt.s f2,f0 / 400597ec bc1t
        } else {
            partial = (amount < absStep);  // 40059800 c.olt.s f20,f0 / 40059804 bc1fl
        }
        if (!partial) {
            acc = acc + step;       // 400597f8 / 40059808
        } else if (step == 0.0f) {  // 40059810 c.eq.s f12,f1 / 40059814 bc1tl
            acc = acc + step;       // 40059818
        } else {
            float ratio = ::vu0::ps2_div(amount, step);  // 40059824 div.s f0,f20,f12
            if (ratio < 0.0f)
                ratio = -ratio;        // 4005982c bc1tl / 40059830 neg.s
            acc = acc + step * ratio;  // 40059834/40059838/4005983c
        }
    }

    // 40059840..40059884: clamp the accumulator into +/-(maxAngle * timeScale).
    if (0.0f < maxAngle) {                         // 40059844 c.olt.s f0,f25
        const float limit = maxAngle * timeScale;  // 40059858 (bc1f delay, always)
        if (0.0f <= acc) {                         // 40059850 c.ole.s f0,f21
            if (limit < acc)
                acc = limit;  // 4005985c / 40059860 bc1tl / 40059864
        } else {
            if (limit < -acc)
                acc = -limit;  // 40059870/40059874/40059878 bc1tl/4005987c
        }
    }

    const float newYaw = GAMEUTIL_increase_yaw(currentAngle, acc, nullptr);
    // 400598A0 jal 0x40205bf8 with a0 = sp; 400598A4 `swc1 f0,0(sp)` in the delay slot is
    // the PRECEDING call's f0, i.e. newYaw.  GAMEUTIL_is_reach_aim_yaw_angle overwrites the
    // slot on both of its paths, so the seed is dead -- reproduced anyway.
    tmp = newYaw;
    GAMEUTIL_is_reach_aim_yaw_angle(currentAngle, newYaw, aimAngle, &tmp);
    return tmp;  // 400598A8 lwc1 f0,0(sp)
}

// Exact port of interpCntrlStepUpdate (RETAIL MANAGER 0x40209968)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402098D8 -- the pitch limits are +/-0x3FBDE44E (preview 0x3FBDE44C)
// UPGRADED: mods -- interpCntrlStepUpdate is hookable
// UNRECOVERABLE: same GPR/FP argument-order ambiguity as increaseYawExtendAngle, same CHOICE (floats
//   first, then mode) and same tie-breaker.
// NOTE ON THE TWO NAMED-BUT-UNREAD PARAMETERS: `deltaTimeF14` and `mode` are NOT a stubbed
//   signature.  The caller demonstrably sets both (0x400595F0 `mov.s f14,f2` and 0x400595B4
//   `daddu a0,v1,zero`), and 0x400598D8..0x40059A8C contains no read of f14 or a0.  Dropping
//   them would make the two arms' signatures disagree and invite a later pass to invent an
//   argument back; they are kept, unread, exactly as the binary has them.
inline float interpCntrlStepUpdate(float currentAngle, float aimAngle, float deltaTimeF14, float speed, float maxAngle,
                                   float timeScale, int32_t mode) {
    AOM_MOD_HOOK(interpCntrlStepUpdate, currentAngle, aimAngle, deltaTimeF14, speed, maxAngle, timeScale, mode);
    float tmp = currentAngle;  // 40059914 swc1 f25,0(sp) -- the jal's delay slot

    const float diff = GAMEUTIL_get_difference_pitch_and_pitch(currentAngle, aimAngle);

    // 40059918..40059944 -- the same three-way select as increaseYawExtendAngle, with f1 = +0.0f then
    // -0.0f (4005992c `neg.s f1,f1`, a bc1f delay slot, always runs) and f21 = +0.0f.
    const float zero = 0.0f;
    float acc = zero;
    const float delta = zero - diff;
    const float negZero = -zero;
    float amount;                     // f20
    if (acc < delta)
        amount = delta - acc;  // 40059934 (beq delay)
    else if (delta < negZero)
        amount = delta - negZero;  // 40059944
    else
        amount = zero;  // 40059940 mov.s f20,f21

    if (GAMEUTIL_is_nearly_equal_zero(amount, 0.0001f) == 0) {  // 0x38d1b717
        float step = -amount;
        const float stepRef = step;
        if (0.0f <= speed) {
            step = step * (speed * timeScale);
        }
        float absStep = step;  // 40059988 mov.s f0,f12 (bc1f delay, always)
        if (step < 0.0f)
            absStep = -step;  // 4005998c neg.s f0,f12

        bool partial;
        if (amount < 0.0f) {                // 40059990 c.olt.s f20,f1
            partial = (stepRef < absStep);  // 4005999c c.olt.s f2,f0 / 400599a0 bc1t
        } else {
            partial = (amount < absStep);  // 400599b0 c.olt.s f20,f0 / 400599b4 bc1fl
        }
        if (!partial) {
            acc = acc + step;       // 400599ac / 400599b8
        } else if (step == 0.0f) {  // 400599c0 c.eq.s f12,f1 / 400599c4 bc1tl
            acc = acc + step;       // 400599c8
        } else {
            float ratio = ::vu0::ps2_div(amount, step);  // 400599d4 div.s f0,f20,f12
            if (ratio < 0.0f)
                ratio = -ratio;        // 400599dc bc1tl / 400599e0 neg.s
            acc = acc + step * ratio;  // 400599e4/400599e8/400599ec
        }
    }

    // 400599f0..40059a2c: clamp the accumulator into +/-(maxAngle * timeScale).
    if (0.0f < maxAngle) {                         // 400599f4 c.olt.s f0,f24
        const float limit = maxAngle * timeScale;  // 40059a08 (bc1f delay, always)
        if (0.0f <= acc) {                         // 40059a00 c.ole.s f0,f21
            if (limit < acc)
                acc = limit;  // 40059a0c / 40059a10 bc1tl / 40059a14
        } else {
            if (limit < -acc)
                acc = -limit;  // 40059a20/40059a24/40059a28 bc1tl/40059a2c
        }
    }

    // 40059a5c jal 0x40205f80.  a0 = sp (40059a54), a1 = 0 (40059a58), a2 = 0 (40059a60,
    // the delay slot).  f15 = 0x3FBDE44E, f16 = 0xBFBDE44E.
    // The int result is discarded; the answer comes back through the out-param.
    GAMEUTIL_near_to_aim_pitch_angle(currentAngle, acc, aimAngle, 0x1.7bc89cp+0f, -0x1.7bc89cp+0f, &tmp, nullptr, 0);
    return tmp;  // 40059a64 lwc1 f0,0(sp)
}

// Exact port of doit_aim_angle_interp_cntrl (PREVIEW MANAGER 0x40209560)
// UPGRADED: mods -- doit_aim_angle_interp_cntrl is hookable
inline float doit_aim_angle_interp_cntrl(float aimAngle, float deltaTime, float gameTime, AimAngleInterpCntrl& ctrl,
                                         bool reset) {
    AOM_MOD_HOOK(doit_aim_angle_interp_cntrl, aimAngle, deltaTime, gameTime, ctrl, reset);
    if (reset) {                       // 4005957c beq a1,v0(=1) -> 400595f4
        ctrl.currentAngle = aimAngle;  // 400595f4 swc1 f0,12(s0)
        return ctrl.currentAngle;      // 400595f8 lwc1 f0,12(s0)
    }
    if (ctrl.speed < 0.0f) {           // 40059584 lwc1 f15,4(s0) / 4005958c c.olt.s
        ctrl.currentAngle = aimAngle;  // 40059594 (bc1tl delay slot, taken only)
        return ctrl.currentAngle;
    }
    if (ctrl.maxAngle < 0.0f) {        // 40059598 lwc1 f16,8(s0) / 4005959c c.olt.s
        ctrl.currentAngle = aimAngle;  // 400595a4 (bc1tl delay slot, taken only)
        return ctrl.currentAngle;
    }
    // 400595ac `sltiu v0,v1,2` -- an UNSIGNED compare against 2.
    if (static_cast<uint32_t>(ctrl.mode) < 2u) {
        // 400595d8 jal 0x40209718: f12 = ctrl.currentAngle (400595d0), f13 = aimAngle,
        // f14 = deltaTime (400595dc, the delay slot), f15/f16 still hold the speed and
        // maxAngle loaded above, f17 still holds gameTime, a0 = mode (400595b4).
        ctrl.currentAngle = increaseYawExtendAngle(ctrl.currentAngle, aimAngle, deltaTime, ctrl.speed, ctrl.maxAngle,
                                                   gameTime, ctrl.mode);
        return ctrl.currentAngle;  // 400595e4 store, 400595f8 reload
    }
    if (ctrl.mode == 2) {  // 400595bc beql v1,v0(=2)
        ctrl.currentAngle = interpCntrlStepUpdate(ctrl.currentAngle, aimAngle, deltaTime, ctrl.speed, ctrl.maxAngle,
                                                  gameTime, ctrl.mode);
        return ctrl.currentAngle;  // 400595f4 store, 400595f8 reload
    }
    // mode > 2: 400595c4 `beq zero,zero,0x400595fc` jumps PAST the store, returning
    // ctrl.currentAngle unchanged (400595c8 `lwc1 f0,12(s0)` in the delay slot).
    return ctrl.currentAngle;
}

// Exact port of set_rot_radi_value_flag_double_spring_interp_cntrl3D (PREVIEW MANAGER 0x40209340)
// UPGRADED: mods -- set_rot_radi_value_flag_double_spring_interp_cntrl3D is hookable
// a1..a3 are stored with sw: the three flags are int words.
inline void set_rot_radi_value_flag_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, int32_t x, int32_t y,
                                                                 int32_t z) {
    AOM_MOD_HOOK(set_rot_radi_value_flag_double_spring_interp_cntrl3D, ctrl, x, y, z);
    ctrl.valueModes[0] = x;
    ctrl.valueModes[1] = y;
    ctrl.valueModes[2] = z;
}

// Exact port of reset_double_spring_interp_cntrl3D (PREVIEW MANAGER 0x40209350):
// UPGRADED: mods -- reset_double_spring_interp_cntrl3D is hookable
inline float* reset_double_spring_interp_cntrl3D(DoubleSpringInterpCntrl3D& ctrl, const float* src) {
    AOM_MOD_HOOK(reset_double_spring_interp_cntrl3D, ctrl, src);
    for (int i = 0; i < 3; i++) {
        ctrl.value[i] = src[i];
        ctrl.midValue[i] = src[i];
    }
    return ctrl.value;
}

// Exact port of is_reach_src_value_double_spring_interp_cntrl3D (PREVIEW MANAGER 0x40209470):
// UPGRADED: mods -- is_reach_src_value_double_spring_interp_cntrl3D is hookable
inline bool is_reach_src_value_double_spring_interp_cntrl3D(const DoubleSpringInterpCntrl3D& ctrl,
                                                            const float* target) {
    AOM_MOD_HOOK(is_reach_src_value_double_spring_interp_cntrl3D, ctrl, target);
    for (int i = 0; i < 3; i++) {
        float diff = GAMEUTIL_get_difference_value(ctrl.value[i], target[i], ctrl.valueModes[i]);
        if (!GAMEUTIL_is_nearly_equal_zero(diff, ctrl.threshold * 3.0f)) {
            return false;
        }
    }
    return true;
}

// Exact port of is_reach_src_value_double_spring_interp_cntrl (PREVIEW MANAGER 0x40209258):
// UPGRADED: mods -- is_reach_src_value_double_spring_interp_cntrl is hookable
//   Returns true if valueB is within epsilon*3 of target
inline bool is_reach_src_value_double_spring_interp_cntrl(float target, const DoubleSpringInterpCntrl& ctrl) {
    AOM_MOD_HOOK(is_reach_src_value_double_spring_interp_cntrl, target, ctrl);
    float diff = GAMEUTIL_get_difference_value(ctrl.value, target, ctrl.valueMode);
    return GAMEUTIL_is_nearly_equal_zero(diff, ctrl.epsilon * 3.0f);
}

// Exact port of reset_aim_angle_interp_cntrl (PREVIEW MANAGER 0x40209550):
// UPGRADED: mods -- reset_aim_angle_interp_cntrl is hookable
inline void reset_aim_angle_interp_cntrl(float angle, AimAngleInterpCntrl& ctrl) {
    AOM_MOD_HOOK(reset_aim_angle_interp_cntrl, angle, ctrl);
    ctrl.currentAngle = angle;
}

// Exact port of set_interp_param_aim_angle_interp_cntrl (PREVIEW MANAGER 0x40209610):
// UPGRADED: mods -- set_interp_param_aim_angle_interp_cntrl is hookable
inline void set_interp_param_aim_angle_interp_cntrl(float speed, float maxAngle, AimAngleInterpCntrl& ctrl) {
    AOM_MOD_HOOK(set_interp_param_aim_angle_interp_cntrl, speed, maxAngle, ctrl);
    ctrl.speed = speed;
    ctrl.maxAngle = maxAngle;
}

// Declared here, not called: extend.h defines it but is included after this file.
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);

// Exact port of GAMEUTIL_get_difference_value (PREVIEW MANAGER 0x40204ec0):
// UPGRADED: mods -- GAMEUTIL_get_difference_value is hookable
// UNRECOVERABLE: the parameter ORDER cannot be decided from the binary.  mode arrives in a0
// (GPR) while a,b arrive in f12,f13 (FP), and PS2 EABI draws the two pools independently, so
// (float,float,int) and (int,float,float) compile byte-identically.  CHOICE: keep (a, b, mode);
// tie-breaker is the existing call sites (this file x2, game_util/local.h:612) and the
// declaration at manager/game_util.h:195.
inline float GAMEUTIL_get_difference_value(float a, float b, int mode) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_value, a, b, mode);
    if (mode == 1) {
        return GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(a, b);
    }
    return b - a;
}

// Exact port of GAMEUTIL_get_increase_value (PREVIEW MANAGER 0x40204ef8):
// UPGRADED: mods -- GAMEUTIL_get_increase_value is hookable
inline float GAMEUTIL_get_increase_value(float value, float increment, int mode) {
    AOM_MOD_HOOK(GAMEUTIL_get_increase_value, value, increment, mode);
    if (mode == 1) {
        return GAMEUTIL_increase_yaw(value, increment);
    }
    return value + increment;
}

// Exact port of GAMEUTIL_get_pitch_dir (RETAIL MANAGER 0x402066D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40206648 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_get_pitch_dir is hookable
inline void GAMEUTIL_get_pitch_dir(float pitch, float* outDir) {
    AOM_MOD_HOOK(GAMEUTIL_get_pitch_dir, pitch, outDir);
    constexpr float kEpsilon = 0x1.a36e2ep-14f;  // 0x38D1B717
    constexpr float kMaxPitch = 0x1.7bc89cp+0f;  // 0x3FBDE44E
    const bool nearZero = (pitch < 0.0f) ? (-pitch <= kEpsilon) : (pitch <= kEpsilon);
    if (nearZero) {
        std::memcpy(outDir, ::ZUnitVector, 16);  // 40206738 lq / 40206740 sq
        return;
    }
    if (kMaxPitch < pitch)
        pitch = kMaxPitch;
    else if (pitch < -kMaxPitch)
        pitch = -kMaxPitch;
    alignas(16) kernel::Mat4 rot;        // sp+0x00
    kernel::iosRotMatrixX(rot, -pitch);  // 40206780
    kernel::iosApplyRotMatrix(*reinterpret_cast<kernel::Mat4*>(outDir), rot,
                              *reinterpret_cast<const kernel::Mat4*>(::ZUnitVector));  // 40206794
}

inline int32_t GetLayoutObjWorkSize(int32_t params);  // 0x4026F428 geometry/layout_obj_work_size.h

inline int32_t GetCalcNumObjWorkSize(int32_t, int32_t, int32_t, int32_t, int32_t);
// Exact port of GetLwsOrientWorkSize (RETAIL MANAGER 0x402812B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40278E98 -- passes bit 6 of the setup's +0x118 block word +0x38 to GetCalcNumObjWorkSize
// UPGRADED: mods -- GetLwsOrientWorkSize is hookable
//   LwsOrient work size calculator. Scans motion data for type 0xe marker, computes total size
//   based on element count, flags at +0x98/+0x130, and size contributions from sub-functions.
inline int GetLwsOrientWorkSize(uintptr_t orientDefAddr) {
    AOM_MOD_HOOK(GetLwsOrientWorkSize, orientDefAddr);
    ::manager::LwsOrientDef* orientDef =
        reinterpret_cast<::manager::LwsOrientDef*>(static_cast<uintptr_t>(orientDefAddr));
    const ::manager::AnimObjResource* const resource = reinterpret_cast<const ::manager::AnimObjResource*>(
        ::manager::getAnimObjResource(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            orientDef->chara.initialMotion + static_cast<int32_t>(offsetof(::manager::MotionKind, ref50))))));
    orientDef->hasOptionNode = 0;
    int nodeCount = resource->nodeCount;

    if (nodeCount > 0) {
        // 0x400C8ECC `lw a2,16(v0)`: a 4-byte table pointer.
        const ::manager::AnimObjResourceNode* table =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNode>(resource->nodeRecs);
        if (table[0].nodeType == ::manager::kAnimObjNodeOption) {
            orientDef->hasOptionNode = 1;
        } else {
            for (int nodeIndex = 1; nodeIndex < nodeCount; nodeIndex++) {
                if (table[nodeIndex].nodeType == ::manager::kAnimObjNodeOption) {
                    orientDef->hasOptionNode = 1;
                    break;
                }
            }
        }
    }

    orientDef->nodeCount = nodeCount;
    if (orientDef->hasOptionNode != 0) {
        orientDef->nodeCount = nodeCount - 1;
    }
    if (orientDef->chara.additionMotionCount != 0) {
        orientDef->chara.layout.nodeCount = nodeCount;
    }

    const int layoutWorkSize = GetLayoutObjWorkSize(static_cast<int32_t>(orientDefAddr));

    int finderWorkSize;
    const ::manager::CharacterClassDef* const charaDefRec =
        ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(orientDef->chara.classDef));
    if ((charaDefRec->collisionFlags & 1) == 0) {
        finderWorkSize = orientDef->chara.collisionFinderCapacity;
    } else {
        finderWorkSize = 0;
        if (orientDef->chara.collisionFinderCapacity != 0) {
            finderWorkSize = orientDef->chara.collisionFinderCapacity << 2;
        }
    }

    const int32_t wideMotion = static_cast<int32_t>((charaDefRec->charFlags >> 6) & 1u);  // 4028138c..a0
    int calcWorkSize = GetCalcNumObjWorkSize(nodeCount, 0, static_cast<uint32_t>(orientDef->chara.additionMotionCount),
                                             finderWorkSize, wideMotion);
    return layoutWorkSize + calcWorkSize + orientDef->nodeCount * 0x50 + 0x66;
}

constexpr int RESET_CAMERA_FLAG = 0x6c08;

// GetScriptAnimationClass — canonical in src/manager/animation/animation.h

// Exact port of GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl (PREVIEW MANAGER 0x40208FA0)
// UPGRADED: mods -- GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl is hookable
inline void GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl(int* ctrl, int flag) {
    AOM_MOD_HOOK(GAMEUTIL_set_act_interp_flag_interp_ratio_cntrl, ctrl, flag);
    reinterpret_cast<::manager::InterpRatioCntrl*>(ctrl)->actInterpFlag = flag;
}

// Exact port of GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl (PREVIEW MANAGER 0x40208FA8):
// UPGRADED: mods -- GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl is hookable
inline void GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl(int32_t* ctrl, int32_t flag) {
    AOM_MOD_HOOK(GAMEUTIL_set_act_max_zero_clip_flag_interp_ratio_cntrl, ctrl, flag);
    reinterpret_cast<::manager::InterpRatioCntrl*>(ctrl)->actMaxZeroClipFlag = flag;
}

// UNRECOVERABLE: the C ARGUMENT ORDER between the ctrl POINTER and the FLOAT
//   parameters of ALL THREE functions below cannot be recovered from any
//   disassembly.  The PS2 EABI draws GPR and FP argument registers from INDEPENDENT
//   pools, so `f(uint8_t*, float, float)` and `f(float, float, uint8_t*)` compile to
//   byte-identical code: the pointer lands in a0 and the floats in f12/f13 either
//   way.  The disassembly settles only WHICH REGISTER holds what (a0 = ctrl,
//   f12/f13 = the values) -- never the source-level order.
//   CHOICE (a choice, not a derived fact), applied uniformly: pointer FIRST.
//   ⚠ On the x64 host the pools are NOT independent, so this choice DOES change
//   generated code and every call site must agree with it.
//
//   The TIE-BREAKER is NOT the same for all three, and an earlier revision of this
//   block wrongly gave one justification for all of them.  Stated per function:
//
//   * GAMEUTIL_set_param_interp_ratio_cntrl -- ptr-first AGREES with the existing
//     majority.  Call sites already spelled ptr-first:
//       gamecore/game_util/game_main_loop.h:81
//         `(&param[7], 0.0f, 1.0f)`
//       gamecore/camera/cam_follow.h:844  `(ratioCntrl, 0.0f, 1.0f)`
//       gamecore/game_util/game_util_decls.h:73            `(float*, float, float)`
//     The lone ptr-LAST disagreer is
//       gamecore/boot/gamecore_extern_decls.h:205 (+ its call at
//       gamecore/boot/subsystem_mode_init.h:119).
//
//   * GAMEUTIL_reset_interp_value_cntrl -- ptr-first runs AGAINST every existing
//     in-tree spelling, and that is a deliberate, eyes-open decision, not an
//     oversight.  All three existing declarations are value-FIRST:
//       gamecore/camera/camera_target_visibility.h:321
//       gamecore/player/player_aiwork_getters.h:74
//       gamecore/camera/camera_aim_control.h:15
//     They lose anyway, because order is not their only defect: all three type the
//     value as `uint32_t`, which is wrong independently of the ordering question --
//     the binary passes it in f12, an FP register, so it is a float.  They are the
//     fabricated-extern family and must be re-pointed at this definition, not the
//     reverse.  Tie-breaker for choosing ptr-first regardless: it keeps this function
//     consistent with its sibling above and with every other ctrl-taking free
//     function in this file.  NONE of those three files is touched here.
//
//   * interp_ratio_cntrl_params_changed_while_running -- ptr-first, tie-breaker: it has exactly one caller
//     (GAMEUTIL_set_param_interp_ratio_cntrl, below) and matching it keeps the set
//     internally consistent.  It is MANAGER-internal, so no external site constrains
//     it.
//
//   (Not changed, and worth knowing: set_interp_param_aim_angle_interp_cntrl and
//    reset_aim_angle_interp_cntrl earlier in THIS FILE are spelled floats-FIRST.  The
//    tree is genuinely inconsistent on this axis; those keep their spelling because
//    existing call sites depend on it.)
// ===========================================================================

// Exact port of interp_ratio_cntrl_params_changed_while_running (PREVIEW MANAGER 0x40209620)
// Name invented: not in the binary
// UPGRADED: mods -- interp_ratio_cntrl_params_changed_while_running is hookable
inline int32_t interp_ratio_cntrl_params_changed_while_running(const uint8_t* ctrl, float startTime, float duration) {
    AOM_MOD_HOOK(interp_ratio_cntrl_params_changed_while_running, ctrl, startTime, duration);
    const ::manager::InterpRatioCntrl* const c = reinterpret_cast<const ::manager::InterpRatioCntrl*>(ctrl);
    if (!(0.0f < c->timer)) {
        return 0;  // timer not running
    }
    if (c->startTime != startTime) {
        return 1;  // startTime changed
    }
    if (c->duration == duration) {
        return 0;  // nothing changed
    }
    return 1;  // duration changed
}

// Exact port of updateInterpControlRatio (PREVIEW MANAGER 0x40209668)
// Name invented: not in the binary
inline void updateInterpControlRatio(uint8_t* ctrl, int32_t changed) {
    ::manager::InterpRatioCntrl* const c = reinterpret_cast<::manager::InterpRatioCntrl*>(ctrl);
    if (changed != 1) {
        return;  // 0x4005966c
    }
    const float ratio = c->ratio;  // 0x40059674
    if (ratio <= 0.0f) {           // 0x4005967c
        const float timer = c->timer;
        const float startTime = c->startTime;
        if (startTime < timer) {   // 0x40059690
            c->timer = startTime;  // 0x400596a0
        }
        return;
    }
    if (1.0f <= ratio) {                        // 0x400596b0
        c->timer = c->startTime + c->duration;  // 0x400596c4/cc
        return;
    }
    // 0 < ratio < 1.0 -- f3/f0/f2/f1 below
    const float startTime = c->startTime;        // f3, 0x400596b8
    const float duration = c->duration;          // f0, 0x400596d4
    const float endTime = startTime + duration;  // f2, 0x400596e0
    float out = startTime;                       // f1, 0x400596d8
    if (ratio <= 0.0f) {                         // 0x400596d0
        c->timer = out;                          // 0x4005970c
        return;
    }
    out = endTime;        // 0x400596ec
    if (1.0f <= ratio) {  // 0x400596e4
        c->timer = out;   // 0x4005970c
        return;
    }
    if (endTime == startTime) {  // 0x400596f0
        c->timer = out;          // 0x400596f8
        return;
    }
    out = ratio * endTime + (1.0f - ratio) * startTime;  // 0x400596fc..08
    c->timer = out;                                      // 0x4005970c
}

// Exact port of GAMEUTIL_set_param_interp_ratio_cntrl (PREVIEW MANAGER 0x40208FB0):
// UPGRADED: mods -- GAMEUTIL_set_param_interp_ratio_cntrl is hookable
inline void GAMEUTIL_set_param_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration) {
    AOM_MOD_HOOK(GAMEUTIL_set_param_interp_ratio_cntrl, ctrl, start, duration);
    if (start < 0.0f) {  // 0x40058fc0 / 0x40058fdc
        start = 0.0f;
    }
    const int32_t changed = interp_ratio_cntrl_params_changed_while_running(ctrl, start, duration);  // 0x40058fe0
    ::manager::InterpRatioCntrl* const c = reinterpret_cast<::manager::InterpRatioCntrl*>(ctrl);
    c->startTime = start;                     // 0x40058ff0
    c->duration = duration;                   // 0x40058ff8
    c->extendScale = 1.0f;                    // 0x40059000
    updateInterpControlRatio(ctrl, changed);  // 0x40059014 (tail)
}

inline float GAMEUTIL_get_interp_value_interp_value_cntrl(const uint8_t* ctrl);

// Exact port of GAMEUTIL_reset_interp_value_cntrl (PREVIEW MANAGER 0x402090D0):
// UPGRADED: mods -- GAMEUTIL_reset_interp_value_cntrl is hookable
inline float GAMEUTIL_reset_interp_value_cntrl(uint8_t* work, float val) {
    AOM_MOD_HOOK(GAMEUTIL_reset_interp_value_cntrl, work, val);
    ::manager::InterpValueCntrl* const value = reinterpret_cast<::manager::InterpValueCntrl*>(work);
    value->prevValue = val;                                     // 0x400590dc  prevValue
    value->hopeValue = val;                                     // 0x400590e4  hopeValue
    value->currentValue = val;                                  // 0x400590e8  currentValue
    return GAMEUTIL_get_interp_value_interp_value_cntrl(work);  // 0x400590ec tail call
}

// Exact port of GAMEUTIL_set_param_extend_interp_ratio_cntrl (PREVIEW MANAGER 0x40209020):
// UPGRADED: mods -- GAMEUTIL_set_param_extend_interp_ratio_cntrl is hookable
// UNRECOVERABLE: same GPR/FP argument-order ambiguity as the sibling above -- the
// pointer and three floats can interleave any way.  CHOICE: pointer first, matching the
// sibling and every other ctrl-taking free function in this file.
inline void GAMEUTIL_set_param_extend_interp_ratio_cntrl(uint8_t* ctrl, float start, float duration, float negScale) {
    AOM_MOD_HOOK(GAMEUTIL_set_param_extend_interp_ratio_cntrl, ctrl, start, duration, negScale);
    if (start < 0.0f) {  // 0x40059034 / 0x40059058
        start = 0.0f;
    }
    const int32_t changed = interp_ratio_cntrl_params_changed_while_running(ctrl, start, duration);  // 0x4005905c
    ::manager::InterpRatioCntrl* const c = reinterpret_cast<::manager::InterpRatioCntrl*>(ctrl);
    c->startTime = start;                                     // 0x40059070
    c->duration = duration;                                   // 0x40059078
    if (0.0f < duration && 0.0f < negScale) {                 // 0x40059068, 0x4005907c
        c->extendScale = ::vu0::ps2_div(duration, negScale);  // 0x40059090/98
    } else {
        c->extendScale = 1.0f;  // 0x400590a0/a8
    }
    updateInterpControlRatio(ctrl, changed);  // 0x400590c4 (tail)
}

// GAMEUTIL_get_parent_object(int32_t) — canonical (uint64_t return, 0x4020c1a0 / 0x40203da0) at line ~9210

// GetGeometryPointerSurfacePlane (0x402AC758): nothing in this file calls it, and the
// uint8_t*(uint8_t*) declaration that stood here named no entity -- the only bodies are the
// int32_t / std::intptr_t pair.

// Exact port of GetColLightDebugSts (PREVIEW MANAGER 0x40273B50)
// UPGRADED: mods -- GetColLightDebugSts is hookable
inline int32_t GetColLightDebugSts() {
    AOM_MOD_HOOK(GetColLightDebugSts);
    return colLightDebugSts();
}

// check_free_camera_region — canonical in src/manager/camera/camera_region.h

// Exact port of GAMEUTIL_get_local_quaternion (RETAIL MANAGER 0x40203F60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203E60 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_local_quaternion is hookable
inline void GAMEUTIL_get_local_quaternion(float* outQuat, int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_local_quaternion, outQuat, obj);
    const float* quat;

    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40053e78 jal
    if (charClass != 0) {  // 40053e80 beq v0,zero
        quat = &charClass->rootQuaternion[0];
    } else {
        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40053e90 jal
        const int32_t quatPtr = static_cast<const int32_t>(layoutClass->quatPtr.addr);  // 40053e98 lw v1,316
        quat = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(quatPtr));   // 40053e9c lq v0,0(v1)
    }

    outQuat[0] = quat[0];  // 40053ea0 sq v0,0(s1)
    outQuat[1] = quat[1];
    outQuat[2] = quat[2];
    outQuat[3] = quat[3];
}

// Exact port of GAMEUTIL_get_answer_of_2jihouteishiki (PREVIEW MANAGER 0x40203A80):
// UPGRADED: mods -- GAMEUTIL_get_answer_of_2jihouteishiki is hookable
//   Solves quadratic equation ax² + bx + c = 0.
//   Returns 1 if real roots exist, 0 if discriminant < 0.
//   Stores roots in *outRoot1 and *outRoot2 with outRoot1 >= outRoot2.
inline int GAMEUTIL_get_answer_of_2jihouteishiki(float a, float b, float c, float* outRoot1, float* outRoot2) {
    AOM_MOD_HOOK(GAMEUTIL_get_answer_of_2jihouteishiki, a, b, c, outRoot1, outRoot2);
    float discriminant = (b * b) - (4.0f * a * c);
    bool hasRoots = !(discriminant < 0.0f);
    float sqrtD = ::vu0::ps2_sqrtf(discriminant);
    float twoA = a + a;

    float root1 = ::vu0::ps2_div((sqrtD - b), twoA);
    float root2 = ::vu0::ps2_div((-b - sqrtD), twoA);
    *outRoot1 = root1;
    *outRoot2 = root2;

    if (*outRoot1 < *outRoot2) {
        float temp = *outRoot1;
        *outRoot1 = *outRoot2;
        *outRoot2 = temp;
    }

    return hasRoots;
}

// Exact port of GAMEUTIL_check_parent_flag (PREVIEW MANAGER 0x40203d50):
// UPGRADED: mods -- GAMEUTIL_check_parent_flag is hookable
inline int GAMEUTIL_check_parent_flag(int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_check_parent_flag, obj);
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (layoutClass == 0 || layoutClass->hasGeometryPointer == 0) {
        return 0;
    }
    return 1;
}

inline void GetMotionNodePos(float* outPos, int32_t nameOrId, int32_t nodeIdx, int32_t flags);  // 0x402375C0

// Exact port of GAMEUTIL_get_node_posi_by_id (PREVIEW MANAGER 0x402043C0)
// UPGRADED: mods -- GAMEUTIL_get_node_posi_by_id is hookable
inline int GAMEUTIL_get_node_posi_by_id(float* outPos, int objPtr, int nodeId) {
    AOM_MOD_HOOK(GAMEUTIL_get_node_posi_by_id, outPos, objPtr, nodeId);
    if (objPtr == 0)
        return 0;  // 400543d8
    if (nodeId == -1) {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objPtr)));  // 400543ec
        const uint32_t posPtr = lc->posPtr.addr;  // 400543f4 lw v1,308(v0)
        std::memcpy(outPos, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posPtr)), 16);
    } else {
        GetMotionNodePos(outPos, objPtr, nodeId, 1);  // 40054408, a3 = 1
    }
    return 1;
}

// Forward declarations for particle system (C++ namespace manager functions — no extern "C")
extern void texTransRequest(int32_t texture_handle, int32_t param2, int32_t param3);

// Exact port of get_particle_effect (PREVIEW MANAGER 0x402BA040)
// Name invented: not in the binary
// UPGRADED: mods -- get_particle_effect is hookable
//   Identity function — returns particle pointer as-is (effect embedded at +0).
inline void* get_particle_effect(void* particle_ptr) {
    AOM_MOD_HOOK(get_particle_effect, particle_ptr);
    return particle_ptr;
}

// Exact port of get_particle_state (PREVIEW MANAGER 0x402BB6F8)
// Name invented: not in the binary
// UPGRADED: mods -- get_particle_state is hookable
//   Checks particle state flags to determine return code.
//   Returns 2 if both conditions are false, otherwise returns 1 or 2.
//   Checks: +0x34 == 1 (active flag?) and +0xdc != 0 (secondary flag?)
inline int32_t get_particle_state(int32_t particleObj) {
    AOM_MOD_HOOK(get_particle_state, particleObj);
    int32_t result = 2;
    ParticleEffectLod* const obj = ::kernel::ps2mem::ps2ptr<ParticleEffectLod>(static_cast<std::uint32_t>(particleObj));
    if (obj->matrixSelect == 1) {
        result = 1;
        if (obj->polygonScaled != 0) {
            result = 2;
        }
    }
    return result;
}

// Exact port of cleanupCallbackData (PREVIEW MANAGER 0x402C04E8)
// Name invented: not in the binary
// Byte-identical copies at 0x402C0538 and 0x402C0588.
// +0xF4 is a 4-byte PS2 code word, run through the wind-emitter stop seam with a0 = +0xF8.
extern "C" void aomcc_wind_execStopCallback(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h
inline void cleanupCallbackData(int32_t objPtr) {
    ::manager::WindEmitter* const obj = ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<uint32_t>(objPtr));
    if (obj->stopCallbackEnabled == 1) {
        const uint32_t callback = obj->stopCallback;
        if (callback != 0)
            aomcc_wind_execStopCallback(callback, obj->stopCallbackArg);
    }
    obj->stopCallbackArg = 0;
    obj->stopCallback = 0;
}

// Exact port of GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl (PREVIEW MANAGER 0x40208f78):
// UPGRADED: mods -- GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl is hookable
inline void GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl(uint8_t* cntrl) {
    AOM_MOD_HOOK(GAMEUTIL_forward_timer_still_one_ratio_time_interp_ratio_cntrl, cntrl);
    ::manager::InterpRatioCntrl* const c = reinterpret_cast<::manager::InterpRatioCntrl*>(cntrl);
    c->timer = c->startTime + c->duration;
}

// Exact port of GAMEUTIL_get_direction_by_yaw (PREVIEW MANAGER 0x402061A0)
// UPGRADED: mods -- GAMEUTIL_get_direction_by_yaw is hookable
inline void GAMEUTIL_get_direction_by_yaw(float yaw, float* outDir) {
    AOM_MOD_HOOK(GAMEUTIL_get_direction_by_yaw, yaw, outDir);
    alignas(16) kernel::Mat4 rot;     // sp+0x00
    kernel::iosRotMatrixY(rot, yaw);  // 0x400561B0
    kernel::iosApplyRotMatrix(*reinterpret_cast<kernel::Mat4*>(outDir), rot,
                              *reinterpret_cast<const kernel::Mat4*>(::ZUnitVector));  // 0x400561C4
}

// Exact port of GAMEUTIL_get_offset_position_by_option_space (PREVIEW MANAGER 0x40204080)
// UPGRADED: mods -- GAMEUTIL_get_offset_position_by_option_space is hookable
//   The three axis quads are staged to sp+0/16/32 (0x40054168..0x400541A0) and the STAGED copies
//   are passed to 0x402AFB20, which is observable when outPos aliases a caller axis.
inline int32_t GAMEUTIL_get_offset_position_by_option_space(float* outPos, const float* pos, const float* offset,
                                                            int32_t space, const float* axisX, const float* axisY,
                                                            const float* axisZ) {
    AOM_MOD_HOOK(GAMEUTIL_get_offset_position_by_option_space, outPos, pos, offset, space, axisX, axisY, axisZ);
    constexpr float epsilon = 0x1.0624dcp-10f;
    bool isZero = true;
    for (int i = 0; i < 3; ++i) {
        float v = offset[i];
        if (v < 0.0f)
            v = -v;
        if (v > epsilon) {
            isZero = false;
            break;
        }
    }

    if (isZero) {
        // Offset is zero, just copy position
        outPos[0] = pos[0];
        outPos[1] = pos[1];
        outPos[2] = pos[2];
        outPos[3] = pos[3];
        return 0;
    }

    alignas(16) float staged[3][4];
    if (space == 1) {
        std::memcpy(staged[0], axisX, 16);
        std::memcpy(staged[1], axisY, 16);
        std::memcpy(staged[2], axisZ, 16);
    } else {
        // LO16 relocs at 0x40204180/84/88 NAME XUnitVector/YUnitVector/ZUnitVector; the decoded
        // 0x40033050/60/70 are the +0x10-stale import operands.
        std::memcpy(staged[0], ::XUnitVector, 16);
        std::memcpy(staged[1], ::YUnitVector, 16);
        std::memcpy(staged[2], ::ZUnitVector, 16);
    }
    GetOffsetPositionAxis(outPos, pos, offset, staged[0], staged[1], staged[2]);
    return 1;
}

// Note: offset-based accessor at 0x40289da0 uses offset 0x9f18
constexpr int DEB_PC_WIN_SW_OFFSET = 0x9f18;

// Note: offset-based accessor at 0x40289db0 uses offset 0x9f1c
constexpr int DEB_PC_WIN_TYPE_OFFSET = 0x9f1c;

// Note: the parameterized GetDebPcWinCategory(const uint8_t*) above maps to
// a different function at 0x40289dc0 (offset-based accessor).

constexpr int MODEL_OBJ_GROUP_OFFSET = 0x04;

// Exact port of GetResetCameraFlagForDisplay (PREVIEW MANAGER 0x40273060)
// UPGRADED: mods -- GetResetCameraFlagForDisplay is hookable
//   40273060 lui v1,0x4031 / 40273064 jr ra / 40273068 lw v0,1672(v1) (delay slot)
//   -> *(int32_t*)0x40310688, the same cell SetCameraResetSw (0x40272D78) writes.
//   0x40320098 was the RETAIL cell.
inline int32_t GetResetCameraFlagForDisplay() {
    AOM_MOD_HOOK(GetResetCameraFlagForDisplay);
    return ::cameraResetSw();
}

constexpr int LAYOUT_DISP_OBJ_GROUP_OFFSET = 0x10;

constexpr int LAYOUT_OBJ_GROUP_OFFSET = 0x0c;

// Exact port of GAMEUTIL_is_inside_of_region_yaw (PREVIEW MANAGER 0x40205a40):
// UPGRADED: mods -- GAMEUTIL_is_inside_of_region_yaw is hookable
inline bool GAMEUTIL_is_inside_of_region_yaw(float yaw, float centerYaw, float fullWidth, float* outMax,
                                             float* outMin) {
    AOM_MOD_HOOK(GAMEUTIL_is_inside_of_region_yaw, yaw, centerYaw, fullWidth, outMax, outMin);
    constexpr float EPSILON = 0.0001f;
    float halfWidth = fullWidth * 0.5f;
    bool halfNearZero = (halfWidth < 0.0f) ? (-halfWidth <= EPSILON) : (halfWidth <= EPSILON);
    float negHalf = -halfWidth;

    float maxYaw = centerYaw;
    if (!halfNearZero) {
        maxYaw = GAMEUTIL_increase_yaw(centerYaw, halfWidth);
    }

    bool negNearZero = (negHalf < 0.0f) ? (halfWidth <= EPSILON) : (negHalf <= EPSILON);
    float minYaw = centerYaw;
    if (!negNearZero) {
        minYaw = GAMEUTIL_increase_yaw(centerYaw, negHalf);
    }

    if (outMax)
        *outMax = maxYaw;
    if (outMin)
        *outMin = minYaw;

    float diff = maxYaw - minYaw;
    bool wrapped = false;
    if (diff < 0.0f) {
        if (diff < -3.1415925f)
            wrapped = true;
    } else {
        if (diff > 3.1415925f)
            wrapped = true;
    }

    if (yaw < maxYaw || minYaw < yaw) {
        if (minYaw <= yaw && yaw <= maxYaw) {
            return !wrapped;
        }
    } else {
        return !wrapped;
    }
    return wrapped;
}

// Exact port of GAMEUTIL_increase_yaw_limit (PREVIEW MANAGER 0x40205040):
// UPGRADED: mods -- GAMEUTIL_increase_yaw_limit is hookable
inline float GAMEUTIL_increase_yaw_limit(float yaw, float increment, float limitA, float limitB, int* outClipped) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw_limit, yaw, increment, limitA, limitB, outClipped);
    return GAMEUTIL_increase_yaw_limit_extend(yaw, increment, limitA, limitB, reinterpret_cast<uint32_t*>(outClipped),
                                              1, 1, 0);
}

// Exact port of GAMEUTIL_increase_yaw_limit_clip_extend (PREVIEW MANAGER 0x402051c8):
// UPGRADED: mods -- GAMEUTIL_increase_yaw_limit_clip_extend is hookable
inline float GAMEUTIL_increase_yaw_limit_clip_extend(int p1, uint32_t p2, uint32_t p3, int p4, float baseYaw,
                                                     float offsetYaw, float maxYaw, float minYaw) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw_limit_clip_extend, p1, p2, p3, p4, baseYaw, offsetYaw, maxYaw, minYaw);
    uint32_t moved = 0;
    float newYaw = GAMEUTIL_increase_yaw_limit_extend(baseYaw, offsetYaw, maxYaw, minYaw, &moved,
                                                      static_cast<int32_t>(p2), static_cast<int32_t>(p3), p4);

    float result = newYaw;
    if (!GAMEUTIL_is_between_yaw_and_yaw(newYaw, maxYaw, minYaw)) {
        float distA = GAMEUTIL_get_difference_yaw_and_yaw(newYaw, maxYaw);
        float distB = GAMEUTIL_get_difference_yaw_and_yaw(newYaw, minYaw);
        if (distA <= distB) {
            if (p2 == 1) {
                moved = p2;
                result = maxYaw;
            }
        } else {
            if (p3 == 1) {
                moved = p3;
                result = minYaw;
            }
        }
    }
    if (p1 != 0) {
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(p1)) = static_cast<int32_t>(moved);
    }
    return result;
}

// Exact port of GAMEUTIL_increase_yaw_limit_clip (PREVIEW MANAGER 0x402051A8)
// UPGRADED: mods -- GAMEUTIL_increase_yaw_limit_clip is hookable
inline float GAMEUTIL_increase_yaw_limit_clip(int p1, int p4, float yaw, float increment, float limitA, float limitB) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw_limit_clip, p1, p4, yaw, increment, limitA, limitB);
    return GAMEUTIL_increase_yaw_limit_clip_extend(p1, 1, 1, p4, yaw, increment, limitA, limitB);
}

// Forward declaration — canonical in src/manager/lighting/ambient_distant_light.h
int GetAmbientLightClass(int objPtr);

// Exact port of CreateAmbientLightObj (PREVIEW MANAGER 0x40276960):
// UPGRADED: mods -- CreateAmbientLightObj is hookable
inline void* CreateAmbientLightObj(int allocator, int dataSize, const uint32_t* params) {
    AOM_MOD_HOOK(CreateAmbientLightObj, allocator, dataSize, params);
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        allocator, ::kernel::kAmbientLightObj, 0x28, dataSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ambientLightObjDestructorNop), 0x10))));
    if (obj != nullptr) {
        int classPtr = GetAmbientLightClass(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));
        if (classPtr != 0) {
            uint32_t* dst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(classPtr));
            dst[0] = params[0];
            dst[1] = params[1];
            dst[2] = params[2];
        }
    }
    return obj;
}

// Exact port of ambientLightObjDestructorNop (PREVIEW MANAGER 0x40276A78), unnamed FUN_40276a78, the destructor CreateAmbientLightObj
// Name invented: not in the binary
// passes to _isysCreateObj (t0). The whole body is `jr ra / nop` (image 0x400C6A78).
inline void ambientLightObjDestructorNop(int32_t /*obj*/) {}

constexpr int AMBIENT_LIGHT_OBJ_GROUP_OFFSET = 0x14;

inline int32_t GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(float currentYaw, float speed, float targetYaw, float* outYaw);

// Exact port of GAMEUTIL_near_to_aim_yaw_angle (PREVIEW MANAGER 0x40205e00):
// UPGRADED: mods -- GAMEUTIL_near_to_aim_yaw_angle is hookable
// UNRECOVERABLE: the C order of the two GPR arguments (a0 = float* outYaw, a1 = int32_t* outDir)
//   relative to the three FP arguments (f12 = currentYaw, f13 = speed, f14 = aimYaw) is
//   undecidable -- PS2 EABI draws GPR and FP arguments from independent pools, so every
//   interleaving compiles to byte-identical PS2 code.  CHOICE: the three floats first, then the
//   GPR arguments in a0/a1 order.  Tie-breaker: that is the order this body already had, it is
//   the order the PITCH twin below settled on, and there are no call sites in the tree whose
//   order would have to be preserved instead.
inline int GAMEUTIL_near_to_aim_yaw_angle(float currentYaw, float speed, float aimYaw, float* outYaw, int* outDir) {
    AOM_MOD_HOOK(GAMEUTIL_near_to_aim_yaw_angle, currentYaw, speed, aimYaw, outYaw, outDir);
    const int32_t direction = GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(currentYaw, speed, aimYaw, outYaw);
    if (outDir != nullptr)
        *outDir = direction;  // 40055e2c bnel s0,zero / 40055e30 sw

    const float stepped = *outYaw;  // 40055e34 lwc1 f3,0(s1)

    // 40055e3c..40055e84
    const float diff = currentYaw - stepped;
    bool wrapped;
    if (diff < 0.0f)
        wrapped = (diff < -3.1415925f);
    else
        wrapped = (3.1415925f < diff);

    // 40055e88..40055ebc
    const bool inRange =
        ((currentYaw <= aimYaw) && (aimYaw <= stepped)) || ((stepped <= aimYaw) && (aimYaw <= currentYaw));
    const bool between = inRange ? !wrapped : wrapped;

    if (between) {
        *outYaw = aimYaw;  // 40055ec4, beql delay slot
        return 1;          // 40055f5c
    }

    float diff2 = aimYaw - stepped;  // 40055ec8 sub.s f1,f21,f3
    if (diff2 < 0.0f)
        diff2 = -diff2;  // 40055ed4 bc1tl / neg.s
    if (3.1415925f < diff2)
        diff2 = 6.283185f - diff2;  // 40055ee8 c.olt.s f0,f1 / 40055f00 sub.s
    constexpr float EPSILON = 0.0001f;
    bool nearZero;
    if (diff2 < 0.0f)
        nearZero = (-diff2 <= EPSILON);  // 40055f1c..40055f30
    else
        nearZero = (diff2 <= EPSILON);  // 40055f38..40055f44
    if (!nearZero) {
        *outYaw = stepped;  // 40055f50, bnel delay slot
        return 0;           // 40055f60
    }
    *outYaw = aimYaw;  // 40055f54
    return 1;          // 40055f5c
}

// Forward declaration of the in-module callee at MANAGER 0x40202660 == relocated2
// 0x40052660 (GAMEUTIL_inc_or_dec_for_near_to_aim_pitch).  Its body lives in
// game_util/near_to_aim_pitch.h, which game_util.h includes AFTER this file.
inline int32_t GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(float currentPitch, float speed, float targetPitch,
                                                         float boundPos, float boundNeg, float* outPitch,
                                                         int32_t allowCross);

// Exact port of GAMEUTIL_near_to_aim_pitch_angle (PREVIEW MANAGER 0x40205F80)
// UPGRADED: mods -- GAMEUTIL_near_to_aim_pitch_angle is hookable
// UNRECOVERABLE: the C order of the three GPR arguments (a0 = float* outPitch,
//   a1 = int32_t* outDir, a2 = int32_t allowCross) relative to the five FP arguments
//   (f12 = currentPitch, f13 = speed, f14 = aimPitch, f15 = boundPos, f16 = boundNeg) is
//   undecidable from the disassembly -- PS2 EABI draws GPR and FP arguments from
//   independent pools, so every interleaving compiles to byte-identical PS2 code.
//   CHOICE: the five floats first, then the GPR arguments in a0/a1/a2 order.
//   Tie-breaker: that is exactly the shape already chosen for this function's own callee,
//   GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(f12..f16, a0, a1) in game_util/near_to_aim_pitch.h,
//   whose five FP arguments this function forwards unchanged -- and there are no
//   pre-existing call sites whose order would have to be preserved instead.
// Return type: v0 is explicitly assigned 0 or 1 immediately before every `jr ra` path
//   (40056064 / 40056068), so the result is an int, not a leaked exit value.  Note that
//   the only caller in the preview image, the file-local interpCntrlStepUpdate (jal at 0x40059a5c),
//   DISCARDS v0 and takes its own result from the out-param instead
//   (0x40059a64 `lwc1 f0,0(sp)`).
inline int32_t GAMEUTIL_near_to_aim_pitch_angle(float currentPitch, float speed, float aimPitch, float boundPos,
                                                float boundNeg, float* outPitch, int32_t* outDir, int32_t allowCross) {
    AOM_MOD_HOOK(GAMEUTIL_near_to_aim_pitch_angle, currentPitch, speed, aimPitch, boundPos, boundNeg, outPitch, outDir,
                 allowCross);
    const int32_t direction = GAMEUTIL_inc_or_dec_for_near_to_aim_pitch(currentPitch, speed, aimPitch, boundPos,
                                                                        boundNeg, outPitch, allowCross);
    if (outDir != nullptr)
        *outDir = direction;  // 40055fb0 bnel s0,zero

    const float stepped = *outPitch;  // 40055fc0 lwc1 f1,0(s1)

    // 40055fb8..40055ff4 -- aimPitch lies between the old pitch and the stepped pitch,
    // i.e. the step reached or overshot the aim.
    const bool reached =
        ((currentPitch <= aimPitch) && (aimPitch <= stepped)) || ((stepped <= aimPitch) && (aimPitch <= currentPitch));
    if (reached) {
        *outPitch = aimPitch;  // 40055ff8, beql delay slot
        return 1;              // 40056060 / 40056064
    }

    float diff = aimPitch - stepped;  // 40055ffc sub.s f0,f20,f1
    if (diff < 0.0f)
        diff = -diff;  // 40056008 bc1tl / neg.s
    bool nearZero;
    if (diff < 0.0f)
        nearZero = (-diff <= 0.0001f);  // 40056028..40056038
    else
        nearZero = (diff <= 0.0001f);  // 40056040..4005604c
    if (!nearZero) {
        *outPitch = stepped;  // 40056058, bnel delay slot
        return 0;             // 40056068
    }
    *outPitch = aimPitch;  // 4005605c
    return 1;              // 40056064
}

// Exact port of GAMEUTIL_is_between_value (PREVIEW MANAGER 0x40204f30):
// UPGRADED: mods -- GAMEUTIL_is_between_value is hookable
inline bool GAMEUTIL_is_between_value(float value, float min, float max, int mode) {
    AOM_MOD_HOOK(GAMEUTIL_is_between_value, value, min, max, mode);
    if (mode == 1) {
        return GAMEUTIL_is_between_yaw_and_yaw(value, min, max);
    }
    return (min <= value && value <= max) || (max <= value && value <= min);
}
