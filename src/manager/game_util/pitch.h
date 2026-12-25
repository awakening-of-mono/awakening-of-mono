#include "../geometry/layout_class_struct.h"
// Exact port of GAMEUTIL_is_nearly_equal_zero (PREVIEW MANAGER 0x40203860):
// UPGRADED: mods -- GAMEUTIL_is_nearly_equal_zero is hookable
inline int GAMEUTIL_is_nearly_equal_zero(float val, float epsilon) {
    AOM_MOD_HOOK(GAMEUTIL_is_nearly_equal_zero, val, epsilon);
    if (val < 0.0f)
        return (-val <= epsilon) ? 1 : 0;
    return (val <= epsilon) ? 1 : 0;
}

// Exact port of GAMEUTIL_is_nearly_equal_zero3D (PREVIEW MANAGER 0x402038a8):
// UPGRADED: mods -- GAMEUTIL_is_nearly_equal_zero3D is hookable
//   Checks all 3 components of vec[3] against epsilon (unrolled).
//   Returns 1 only if all 3 pass the nearly-zero test, 0 otherwise.
inline int GAMEUTIL_is_nearly_equal_zero3D(float epsilon, const float* vec) {
    AOM_MOD_HOOK(GAMEUTIL_is_nearly_equal_zero3D, epsilon, vec);
    float v = vec[0];
    if (v < 0.0f) {
        if (epsilon < -v)
            return 0;
        v = vec[1];
    } else {
        if (epsilon < v)
            return 0;
        v = vec[1];
    }
    if (v < 0.0f) {
        if (epsilon < -v)
            return 0;
        v = vec[2];
    } else {
        if (epsilon < v)
            return 0;
        v = vec[2];
    }
    if (v < 0.0f) {
        if (epsilon < -v)
            return 0;
    } else {
        if (epsilon < v)
            return 0;
    }
    return 1;
}

int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);  // manager:: -- game_util.h:188 includes
                                                                // this file inside namespace manager

// Exact port of isCollisionClassNotDefault (PREVIEW GAMECORE 0x40203978)
// Name invented: not in the binary
// UPGRADED: mods -- isCollisionClassNotDefault is hookable
// A ClipCollision record callback (nico_Meet2Main passes it at sp+0); only a0 is read.
inline int32_t isCollisionClassNotDefault(void* collResult, void* userArg) {
    AOM_MOD_HOOK(isCollisionClassNotDefault, collResult, userArg);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 40203988 ld
    return ((flags & ::manager::kCollisionAttrActionMask) ^ ::manager::kCollisionActGripWall) != 0 ? 1 : 0;
}

// Exact port of GAMEUTIL_is_diff_nearly_equal_zero (PREVIEW MANAGER 0x40203968):
// UPGRADED: mods -- GAMEUTIL_is_diff_nearly_equal_zero is hookable
inline int GAMEUTIL_is_diff_nearly_equal_zero(float a, float b, float epsilon) {
    AOM_MOD_HOOK(GAMEUTIL_is_diff_nearly_equal_zero, a, b, epsilon);
    float diff = a - b;
    if (diff < 0.0f) {
        return (-diff <= epsilon) ? 1 : 0;
    } else {
        return (diff <= epsilon) ? 1 : 0;
    }
}

// Exact port of GAMEUTIL_is_diff_nearly_equal_zero3D (PREVIEW MANAGER 0x402039b8):
// UPGRADED: mods -- GAMEUTIL_is_diff_nearly_equal_zero3D is hookable
//   Computes diff = vec_a - vec_b (VU0 vsub), then checks each component unrolled.
inline int GAMEUTIL_is_diff_nearly_equal_zero3D(float epsilon, const float* a, const float* b) {
    AOM_MOD_HOOK(GAMEUTIL_is_diff_nearly_equal_zero3D, epsilon, a, b);
    float diff_x = a[0] - b[0];
    float diff_y = a[1] - b[1];
    float diff_z = a[2] - b[2];

    if (diff_x < 0.0f) {
        if (epsilon < -diff_x)
            return 0;
    } else {
        if (epsilon < diff_x)
            return 0;
    }

    if (diff_y < 0.0f) {
        if (epsilon < -diff_y)
            return 0;
    } else {
        if (epsilon < diff_y)
            return 0;
    }

    if (diff_z < 0.0f) {
        if (epsilon < -diff_z)
            return 0;
    } else {
        if (epsilon < diff_z)
            return 0;
    }

    return 1;
}

// Exact port of GAMEUTIL_is_max_input (PREVIEW MANAGER 0x40204F60):
// UPGRADED: mods -- GAMEUTIL_is_max_input is hookable
inline bool GAMEUTIL_is_max_input(float x, float y) {
    AOM_MOD_HOOK(GAMEUTIL_is_max_input, x, y);
    return GAMEUTIL_MAX_INPUT_SQ < (x * x + y * y);
}

// --- Value math ---

// Exact port of GAMEUTIL_get_interp_value (PREVIEW MANAGER 0x402084D0):
// UPGRADED: mods -- GAMEUTIL_get_interp_value is hookable
inline float GAMEUTIL_get_interp_value(float a, float b, float t) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_value, a, b, t);
    float result = b;
    if (0.0f < t) {
        result = a;
        if (t < 1.0f && a != b) {
            result = t * a + (1.0f - t) * b;
        }
    }
    return result;
}

// Exact port of GAMEUTIL_get_interp_value3D (PREVIEW MANAGER 0x40208518):
// UPGRADED: mods -- GAMEUTIL_get_interp_value3D is hookable
inline void GAMEUTIL_get_interp_value3D(float t, float* out, const float* a, const float* b) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_value3D, t, out, a, b);
    if (t <= 0.0f) {
        out[0] = b[0];
        out[1] = b[1];
        out[2] = b[2];
        out[3] = b[3];
        return;
    }
    if (1.0f <= t) {
        out[0] = a[0];
        out[1] = a[1];
        out[2] = a[2];
        out[3] = a[3];
        return;
    }
    if (a[0] != b[0] || a[1] != b[1] || a[2] != b[2]) {
        float omt = 1.0f - t;  // vsubbc.w.x vf8,vf0,vf7 -> vf8.w = vf0.w(1.0) - t
        // vmulabc.xyz.x ACC,vf5(=a),vf7(=t) ; vmaddbc.xyz.w vf5,vf6(=b),vf8 — both
        // dest-masked to XYZ only, so vf5.w (loaded as a[3] via lqc2 vf5,0(a1)) is
        // preserved through the lerp and stored unchanged. out[3] = a[3], NOT lerped.
        out[0] = t * a[0] + omt * b[0];
        out[1] = t * a[1] + omt * b[1];
        out[2] = t * a[2] + omt * b[2];
        out[3] = a[3];
        return;
    }
    out[0] = a[0];
    out[1] = a[1];
    out[2] = a[2];
    out[3] = a[3];
}

// Exact port of GAMEUTIL_get_dist_ratio (PREVIEW MANAGER 0x40208368)
// UPGRADED: mods -- GAMEUTIL_get_dist_ratio is hookable
inline float GAMEUTIL_get_dist_ratio(float val, float near, float far) {
    AOM_MOD_HOOK(GAMEUTIL_get_dist_ratio, val, near, far);
    float result = 0.0f;
    if (near < val) {
        result = 1.0f;
        if (val < far) {
            result = ::vu0::ps2_div((val - near), (far - near));
        }
    }
    return result;
}

// Exact port of GAMEUTIL_get_dist_ratio_by_dist_squ (PREVIEW MANAGER 0x402083A8)
// UPGRADED: mods -- GAMEUTIL_get_dist_ratio_by_dist_squ is hookable
inline float GAMEUTIL_get_dist_ratio_by_dist_squ(float valSq, float near, float far) {
    AOM_MOD_HOOK(GAMEUTIL_get_dist_ratio_by_dist_squ, valSq, near, far);
    float result = 0.0f;
    if (near * near < valSq) {
        result = 1.0f;
        if (valSq < far * far) {
            result = ::vu0::ps2_div((::vu0::ps2_sqrt(valSq) - near), (far - near));
        }
    }
    return result;
}

// --- Yaw/pitch angle math ---
// All angles are in radians. Yaw wraps at [-PI, PI].

// Exact port of GAMEUTIL_get_difference_yaw_and_yaw (PREVIEW MANAGER 0x40205608)
// 3.1415925f / 6.283185f are the binary's 0x40490FDA / 0x40C90FDA exactly; M_PI rounds 1 ULP high.
// UPGRADED: mods -- GAMEUTIL_get_difference_yaw_and_yaw is hookable
inline float GAMEUTIL_get_difference_yaw_and_yaw(float yaw1, float yaw2) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_yaw_and_yaw, yaw1, yaw2);
    float diff = yaw2 - yaw1;
    if (diff < 0.0f) {
        diff = -diff;
    }
    if (3.1415925f < diff) {
        diff = 6.283185f - diff;
    }
    return diff;
}

// Exact port of GAMEUTIL_increase_yaw (PREVIEW MANAGER 0x40204FB0)
// UPGRADED: mods -- GAMEUTIL_increase_yaw is hookable
// UNRECOVERABLE: the C argument ORDER of the GPR argument (a0 = int* outChanged) relative
//   to the FP arguments (f12 = yaw, f13 = delta) is undecidable from the disassembly --
//   PS2 EABI draws GPR and FP arguments from independent pools, so (int*, float, float)
//   and (float, float, int*) compile to byte-identical PS2 code.  CHOICE: pointer LAST,
//   `(float yaw, float delta, int* outChanged)`.  Tie-breaker: every existing call site
//   already uses that order.
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged = nullptr) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw, yaw, delta, outChanged);
    bool changed = false;  // v1 (0x40054fc8)
    float result = yaw;    // f2 <- f12 (0x40054fdc, bc1f delay slot)
    // 0x40054fc0..0x40055004: GAMEUTIL_is_nearly_equal_zero inlined by the compiler.
    if (!GAMEUTIL_is_nearly_equal_zero(delta, GAMEUTIL_EPSILON)) {
        result = normalizeAngle(yaw + delta);  // jal 0x40207880
        changed = true;
    }
    if (outChanged != nullptr)
        *outChanged = changed;  // bnel s0,zero
    return result;
}

// Exact port of GAMEUTIL_get_interp_yaw (PREVIEW MANAGER 0x402064D0):
// UPGRADED: mods -- GAMEUTIL_get_interp_yaw is hookable
inline float GAMEUTIL_get_interp_yaw(float yaw1, float yaw2, float t) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_yaw, yaw1, yaw2, t);
    float result = yaw1;
    if (0.0f < t) {
        result = yaw2;
        if (t < 1.0f) {
            float diff = yaw2 - yaw1;
            if (diff < 0.0f)
                diff = -diff;
            bool dir = (yaw1 <= yaw2);
            if (GAMEUTIL_PI < diff) {
                dir = !dir;
                diff = GAMEUTIL_TWO_PI - diff;
            }
            if (!dir)
                diff = -diff;
            float delta = t * diff;
            result = yaw1;
            if (!GAMEUTIL_is_nearly_equal_zero(delta, GAMEUTIL_EPSILON)) {
                result = normalizeAngle(yaw1 + delta);  // jal 0x40207910
            }
        }
    }
    return result;
}

// Forward declaration of the in-module callee (defined later in this file at
// 0x40205840 == reloc2 0x40055840); needed because this function is defined above it.
inline int GAMEUTIL_is_between_yaw_and_yaw(float testYaw, float yaw1, float yaw2);

// Exact port of GAMEUTIL_get_difference_yaw_and_yaw_extend (RETAIL MANAGER 0x402056E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40205650 -- the final wrap test and subtraction use PI/2PI 0x40490FDA/0x40C90FDA
// UPGRADED: mods -- GAMEUTIL_get_difference_yaw_and_yaw_extend is hookable
inline float GAMEUTIL_get_difference_yaw_and_yaw_extend(float yaw1, float yaw2, float refYaw, int32_t* outFlag,
                                                        int32_t mode) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_yaw_and_yaw_extend, yaw1, yaw2, refYaw, outFlag, mode);
    bool flag = true;  // s0 = 1

    // Base shortest-arc magnitude |yaw2 - yaw1|, wrapped into [0, PI].
    float diff = yaw2 - yaw1;  // sub.s f1,f23,f20
    if (diff < 0.0f)
        diff = -diff;                   // c.olt.s f1,0 ; bc1f ; neg -> abs
    if (GAMEUTIL_PI < diff)             // c.olt.s f24(0x40490fda),f1 ; bc1f
        diff = GAMEUTIL_TWO_PI - diff;  // sub.s f1,0x40c90fda,f1
    float base = diff;                  // f22 = f1  (mov.s in bne delay slot)

    if (mode == 1) {                                                 // bne a1,s0(=1) -> exit
        if (!GAMEUTIL_is_between_yaw_and_yaw(refYaw, yaw1, yaw2)) {  // jal 0x40205840 ; bne v0,0 -> exit
            // Shortest-arc distances from refYaw to each endpoint.
            float d1 = refYaw - yaw1;  // sub.s f12,f21,f20
            if (d1 < 0.0f)
                d1 = -d1;                   // abs (bc1tl 0x400556f0)
            float d2 = refYaw - yaw2;       // sub.s f13,f21,f23 (delay slot, always)
            if (GAMEUTIL_PI < d1)           // c.olt.s f24,f12 ; bc1f
                d1 = GAMEUTIL_TWO_PI - d1;  // sub.s f12,0x40c90fda,f12
            if (d2 < 0.0f)
                d2 = -d2;                   // abs (bc1tl 0x40055718)
            if (GAMEUTIL_PI < d2)           // c.olt.s f24,f13 ; bc1f
                d2 = GAMEUTIL_TWO_PI - d2;  // sub.s f13,0x40c90fda,f13
            if (d2 < d1)
                d1 = d2;  // c.olt.s f13,f12 ; bc1tl mov -> min

            float sum = base + d1;              // add.s f0,f22,f12
            if (GAMEUTIL_PI < sum) {            // 402057e4 c.olt.s f24,f0 ; bc1f -> exit
                flag = false;                   // s0 = 0
                base = GAMEUTIL_TWO_PI - base;  // 402057f4 0x40c90fda, sub.s f22,f0,f22
            }
        }
    }

    if (outFlag != nullptr)
        *outFlag = flag;  // bnel s1,0 : sw s0,0(s1)
    return base;          // mov.s f0,f22
}

// Exact port of GAMEUTIL_is_reach_aim_yaw_angle (PREVIEW MANAGER 0x40205bf8):
// UPGRADED: mods -- GAMEUTIL_is_reach_aim_yaw_angle is hookable

inline int GAMEUTIL_is_reach_aim_yaw_angle(float startYaw, float currentYaw, float aimYaw, float* out) {
    AOM_MOD_HOOK(GAMEUTIL_is_reach_aim_yaw_angle, startYaw, currentYaw, aimYaw, out);
    int v0, v1;

    // 0x..bf8-c44: wrap flag  v0 = (|startYaw - currentYaw| > PI)
    float diff = startYaw - currentYaw;      // bf8 sub.s f1,f12,f13
    if (diff < 0.0f) {                       // c00 c.olt.s f1,0 / c04 bc1f
        v0 = (diff < -GAMEUTIL_PI) ? 1 : 0;  // c18 c.olt.s / c1c bc1tl (v0=1 only if taken)
    } else {
        v0 = (GAMEUTIL_PI < diff) ? 1 : 0;  // c3c c.olt.s / c40 bc1tl
    }

    // 0x..c48-c80: is aimYaw inside the swept arc?  -> v1, and v0 forced to 1
    if (startYaw <= aimYaw) {
        if (aimYaw <= currentYaw) {
            v1 = (v0 == 0) ? 1 : 0;
            v0 = 1;
        } else {
            v1 = (v0 != 0) ? 1 : 0;      // c68 sltu v1,zero,v0
            if (aimYaw <= startYaw) {    // c6c c.ole.s f14,f12 / c70 bc1fl
                v1 = (v0 == 0) ? 1 : 0;  // c78 sltiu v1,v0,1
                v0 = 1;                  // c7c
            } else {
                v0 = 1;  // c74 (bc1fl delay, taken)
            }
        }
    } else {
        if (currentYaw <= aimYaw) {  // c60 c.ole.s f13,f14 / c64 bc1f
            v1 = (v0 != 0) ? 1 : 0;  // c68 sltu v1,zero,v0 (dead: startYaw>aimYaw => c6c not taken)
            v1 = (v0 == 0) ? 1 : 0;  // c78 sltiu v1,v0,1
            v0 = 1;                  // c7c
        } else {
            v1 = (v0 != 0) ? 1 : 0;  // c68 sltu v1,zero,v0
            v0 = 1;                  // c7c
        }
    }

    bool reached;
    if (v1 == v0) {  // c80 beq v1,v0 -> d14
        reached = true;
    } else {
        // 0x..c88-d0c: near-zero remaining test (GAMEUTIL_is_nearly_equal_zero inlined)
        float r = aimYaw - currentYaw;  // c88 sub.s f1,f14,f13
        if (r < 0.0f)
            r = -r;  // c90 c.olt.s / c94 bc1tl / c98 neg.s
        if (GAMEUTIL_PI < r)
            r = GAMEUTIL_TWO_PI - r;                                      // ca8 c.olt.s / cac bc1f / cc0 sub.s
        v1 = GAMEUTIL_is_nearly_equal_zero(r, GAMEUTIL_EPSILON) ? 1 : 0;  // cc4-d04 (r<0 ? -r<=eps : r<=eps)
        v0 = 1;                                                           // d08 addiu v0,1
        reached = v1 == v0;                                               // d0c bne v1,v0 -> d28
    }

    if (reached) {  // d14
        if (out)
            *out = aimYaw;  // d18 swc1 f14,0(a0) (bnel a0,zero)
        return 1;           // d20 addiu v0,1
    }
    if (out)
        *out = currentYaw;  // d2c swc1 f13,0(a0) (bnel a0,zero)
    return 0;               // d34 v0=0
}

// Exact port of GAMEUTIL_is_reach_aim_pitch_angle (PREVIEW MANAGER 0x40205D38)
// UPGRADED: mods -- GAMEUTIL_is_reach_aim_pitch_angle is hookable
inline int GAMEUTIL_is_reach_aim_pitch_angle(float startPitch, float currentPitch, float aimPitch, float* outPitch) {
    AOM_MOD_HOOK(GAMEUTIL_is_reach_aim_pitch_angle, startPitch, currentPitch, aimPitch, outPitch);
    bool reached;
    if ((startPitch <= aimPitch && aimPitch <= currentPitch) || (currentPitch <= aimPitch && aimPitch <= startPitch)) {
        reached = true;  // 40055d74 beq v1,v0 -> 40055ddc
    } else {
        float remain = aimPitch - currentPitch;  // 40055d7c sub.s f0,f14,f13
        if (remain < 0.0f) {                     // 40055d84 c.olt.s / d88 bc1tl
            remain = -remain;                    // 40055d8c neg.s (delay, if taken)
        }
        if (remain < 0.0f) {  // 40055d90 c.olt.s vs 0.0 / da0 bc1f
            // Dead mirror arm (remain is already non-negative); kept as the binary has it.
            remain = -remain;             // 40055da8 neg.s
            reached = remain <= 0.0001f;  // 40055dac c.ole.s / db0 bc1tl
        } else {
            reached = remain <= 0.0001f;  // 40055dc0 c.ole.s / dc4 bc1fl / dcc
        }
    }
    if (reached) {  // 40055dd4 bne v1,v0
        if (outPitch)
            *outPitch = aimPitch;  // 40055ddc bnel a0,zero / de0 swc1
        return 1;                  // 40055de8 addiu v0,zero,1
    }
    if (outPitch)
        *outPitch = currentPitch;  // 40055df0 bnel a0,zero / df4 swc1
    return 0;                      // 40055dfc daddu v0,zero,zero
}

// Exact port of GAMEUTIL_get_yaw_by_direction (PREVIEW MANAGER 0x40206320):
// UPGRADED: mods -- GAMEUTIL_get_yaw_by_direction is hookable
inline float GAMEUTIL_get_yaw_by_direction(const float* dir) {
    AOM_MOD_HOOK(GAMEUTIL_get_yaw_by_direction, dir);
    float yaw = ::kernel::iosGetACosfExact(dir[2]);
    if (dir[0] < 0.0f)
        yaw = -yaw;
    return yaw;
}

// Exact port of GAMEUTIL_get_pitch_matrix (PREVIEW MANAGER 0x402060A0)
// UPGRADED: mods -- GAMEUTIL_get_pitch_matrix is hookable
inline void GAMEUTIL_get_pitch_matrix(uint8_t* outMatrix, const float* directionVec, float angleRadians) {
    AOM_MOD_HOOK(GAMEUTIL_get_pitch_matrix, outMatrix, directionVec, angleRadians);
    using namespace vu0;

    vec4f vf5 = vec4f{0.0f, 1.0f, 0.0f, 0.0f};
    vec4f vf6 = load(directionVec);  // 400560c0 lqc2 vf6,0(a1)

    vec4f vf7 = cross3(vf5, vf6);
    vf7.w = 0.0f;  // 400560cc vsub.w vf7,vf7,vf7

    alignas(16) float rotationAxis[4];
    store(rotationAxis, vf7);  // 400560d0 sqc2 vf7,0(sp)

    const float kRotScale = 32768.0f;  // 0x47000000
    const float kPi = 3.1415925f;      // 0x40490fda
    float angleScaled = ::vu0::ps2_div((angleRadians * kRotScale), kPi);

    int32_t angleWord = static_cast<int32_t>(angleScaled);
    int16_t angleFixed = static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(angleWord) & 0xffffu));

    alignas(16) float quatBuffer[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuffer, angleFixed, rotationAxis);

    vec4f vf12 = {VF00.x + VF00.w, VF00.y + VF00.w, VF00.z + VF00.w, 0.0f};  // 40056118
    vec4f vf11 = load(quatBuffer);                                           // 4005611c
    vec4f vf14 = {0.0f, 0.0f, 0.0f, 0.0f};  // 40056120 vmr32.w vf14,vf0 -> .w = vf0.x = 0
    vec4f vf15 = {0.0f, 0.0f, 0.0f, 0.0f};  // 40056124
    vec4f vf16 = {0.0f, 0.0f, 0.0f, 0.0f};  // 40056128
    vec4f ACC = vopmula(vf11, vf12);        // 4005612c
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};   // 40056130
    vec4f vf10 = {ACC.x + vf11.x * vf12.x, ACC.y + vf11.y * vf12.y, ACC.z + vf11.z * vf12.z,
                  0.0f};                                                     // 40056134 (ACC deliberately REUSED)
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};  // 40056138
    ACC = vopmula(vf11, vf10);                                               // 4005613c
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};      // 40056140
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};      // 40056144
    ACC = vopmula(vf13, vf12);                                                                       // 40056148
    vec4f vf17 = {ACC.x + vf13.x * vf12.x, ACC.y + vf13.y * vf12.y, ACC.z + vf13.z * vf12.z, 0.0f};  // 4005614c
    ACC = vopmula(vf15, vf12);                                                                       // 40056150
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};                                                            // 40056154
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};                              // 40056158
    vf17 = vmove_yz(vf17, vf14);                                                                     // 4005615c
    vf14 = vmove_y(vf14, vf16);                                                                      // 40056160
    vf16 = vmove_y(vf16, vf15);                                                                      // 40056164
    vf15 = vmove_y(vf15, vf17);                                                                      // 40056168
    vf14 = vmove_z(vf14, vf15);                                                                      // 4005616c
    vf15 = vmove_z(vf15, vf16);                                                                      // 40056170
    vf16 = vmove_z(vf16, vf17);                                                                      // 40056174

    // 40056178/7c/80: sqc2 vf14/vf15/vf16 to s1+0/+16/+32
    store(outMatrix + 0, vf14);
    store(outMatrix + 16, vf15);
    store(outMatrix + 32, vf16);

    store(outMatrix + 48, VF00);
}

// --- Velocity functions ---

// Exact port of GAMEUTIL_get_new_velocity (PREVIEW MANAGER 0x40204700):
// UPGRADED: mods -- GAMEUTIL_get_new_velocity is hookable
inline float GAMEUTIL_get_new_velocity(float target, float current, float accel, float maxVel, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_new_velocity, target, current, accel, maxVel, timeScale);
    float diff = target - current;
    // Current above target (and not nearly equal) does not accelerate.
    if (!(diff < 0.0f) || GAMEUTIL_is_nearly_equal_zero(diff, GAMEUTIL_VEL_EPSILON)) {  // 0x402047b0: 0x3C23D70A
        current = target + accel * timeScale;
    }
    if (maxVel < current)
        current = maxVel;
    return current;
}

// --- Vector normalization ---

// Exact port of GAMEUTIL_check_and_get_normalize_vector (PREVIEW MANAGER 0x40204ba8):
// Exact port of GAMEUTIL_check_and_get_normalize_vector (PREVIEW MANAGER 0x40204BA8):
// UPGRADED: mods -- GAMEUTIL_check_and_get_normalize_vector is hookable
inline int GAMEUTIL_check_and_get_normalize_vector(float* out, float* outLen, const float* in) {
    AOM_MOD_HOOK(GAMEUTIL_check_and_get_normalize_vector, out, outLen, in);
    using namespace vu0;

    // lqc2 vf7,0(a2) — load input vector
    vec4f vf7 = load(in);
    float len = vsqrt(dot3(vf7, vf7));  // 0x40204bbc vsqrt Q,vf7w over the vmulabc.w dot

    // swc1 f1,0(a1) — store length if pointer not null
    if (outLen) {
        *outLen = len;
    }

    constexpr float EPSILON = 0.0001f;
    if (std::abs(len) <= EPSILON) {
        return 0;  // Too small to normalize
    }

    // div.s f0,f0,f1 — invLen = 1.0 / len
    float invLen = ::vu0::ps2_div(1.0f, len);

    // lqc2 vf5,0(a2) — reload input vector
    vec4f vf5 = load(in);

    // qmtc2 v0,vf6 — broadcast invLen to vf6
    // vmulbc.xyz.x vf5,vf5,vf6 — vf5.xyz = vf5.xyz * vf6.x (broadcast)
    vf5 = vmulbc_xyz_x(vf5, qmtc2(invLen));

    // sqc2 vf5,0(a0) — store normalized vector
    store(out, vf5);

    return 1;
}

extern void setRootQuaternionDispatcher(int32_t obj, const float* quat);

// Exact port of GAMEUTIL_act_axis_rot_root_quaternion (PREVIEW MANAGER 0x40204D70):
// UPGRADED: mods -- GAMEUTIL_act_axis_rot_root_quaternion is hookable
inline void GAMEUTIL_act_axis_rot_root_quaternion(int32_t obj, const float* axis, float angle) {
    AOM_MOD_HOOK(GAMEUTIL_act_axis_rot_root_quaternion, obj, axis, angle);
    using namespace vu0;

    // Get layout class from object
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // Convert angle to fixed-point (negated)
    constexpr float SCALE = 32768.0f / 3.1415927f;
    float scaled = angle * SCALE;
    int16_t fixedAngle = -static_cast<int16_t>(static_cast<int>(scaled));

    // Build axis-angle quaternion on stack
    float axisQuat[4];
    kernel::SetQuaternionByAxisRotate(axisQuat, axis[0], axis[1], axis[2], fixedAngle);

    // Load current quaternion from layout class
    int32_t quatPtr = static_cast<int32_t>(layoutClass->quatPtr.addr);
    const float* currentQuatPtr = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(quatPtr));

    // VU0 quaternion multiply: vf11 * vf12
    vec4f vf11 = load(currentQuatPtr);
    vec4f vf12 = load(axisQuat);

    vec4f vf13 = quat_mul(vf12, vf11);

    float result[4];
    store(result, vf13);  // 40054e20 sqc2 vf13,0(a1)

    setRootQuaternionDispatcher(obj, result);  // 40054e24 jal 0x40207800
}

// --- Spring/damping functions ---
// Exact port of GAMEUTIL_get_spring_damp_offset (PREVIEW MANAGER 0x40208640)
// UPGRADED: mods -- GAMEUTIL_get_spring_damp_offset is hookable
//   f13 is the target and f14 the dead-zone width: 0x4020864C `sub.s f15,f15,f13` and
//   0x4020865C `mul.s f12,f14,f0` (f0 = 0.5).  The ninth float (timeScale) is the stack word.
inline float GAMEUTIL_get_spring_damp_offset(float springK, float target, float deadzone, float current, float velocity,
                                             float velScale, float maxSpeed, float epsilon, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_damp_offset, springK, target, deadzone, current, velocity, velScale, maxSpeed,
                 epsilon, timeScale);
    float diff = current - target;
    float halfDZ = deadzone * 0.5f;
    float offset = 0.0f;

    float dist;
    if (halfDZ < diff) {
        dist = diff - halfDZ;
    } else if (diff < -halfDZ) {
        dist = diff - (-halfDZ);
    } else {
        dist = 0.0f;
    }

    if (!GAMEUTIL_is_nearly_equal_zero(dist, epsilon)) {
        float force = -dist;
        float springForce = force;
        if (0.0f <= springK) {
            springForce = force * (springK * timeScale);  // 0x402086DC then 0x402086E0
        }
        float absSF = (springForce < 0.0f) ? -springForce : springForce;
        float absDist = (dist < 0.0f) ? -dist : dist;

        if (absSF <= absDist) {
            offset += springForce;
        } else {
            if (springForce == 0.0f) {
                offset += springForce;
            } else {
                float ratio = ::vu0::ps2_div(dist, springForce);
                if (ratio < 0.0f)
                    ratio = -ratio;
                offset += springForce * ratio;
            }
        }
    }

    // Add external velocity
    if (velocity != 0.0f) {
        offset += velocity * velScale * timeScale;
    }

    // Clamp to max speed
    float result = offset;
    if (0.0f < maxSpeed) {
        float maxDelta = maxSpeed * timeScale;
        if (0.0f <= offset) {
            if (offset > maxDelta)
                result = maxDelta;
        } else {
            if (-offset > maxDelta)
                result = -maxDelta;
        }
    }

    return result;
}

// Exact port of GAMEUTIL_get_cos_ratio (PREVIEW MANAGER 0x402083F8)
// UPGRADED: mods -- GAMEUTIL_get_cos_ratio is hookable
// The entry is the `c.ole.s f13,f14` scheduled before the prologue, not 0x402083FC.
inline float GAMEUTIL_get_cos_ratio(float power, float val, float near, float far) {
    AOM_MOD_HOOK(GAMEUTIL_get_cos_ratio, power, val, near, far);
    float ratio;
    if (val <= near)
        ratio = 0.0f;  // 0x402083F8
    else if (far <= val)
        ratio = 1.0f;  // 0x40208418
    else
        ratio = ::vu0::ps2_div((val - near), (far - near));
    if (power == 1.0f || !(0.0f < ratio) || !(ratio < 1.0f))
        return ratio;
    if (ratio <= 0.5f)
        return ::kernel::powf(ratio + ratio, power) * 0.5f;  // 0x40208488
    float t = ratio - 0.5f;
    t = t + t;
    return (1.0f - ::kernel::powf(1.0f - t, power)) * 0.5f + 0.5f;  // 0x402084A0
}

// --- Pitch angle math ---
// Pitch has a hard limit of ~85 degrees (1.4835296 radians).
// Unlike yaw, pitch does NOT wrap — it's clamped to [-maxPitch, +maxPitch].

// Exact port of GAMEUTIL_get_difference_pitch_and_pitch (PREVIEW MANAGER 0x402057B0)
// UPGRADED: mods -- GAMEUTIL_get_difference_pitch_and_pitch is hookable
// UNRECOVERABLE: nothing here -- both arguments are FP (f12, f13) and there are no GPR
//   arguments, so the order is fixed by the register numbers.
inline float GAMEUTIL_get_difference_pitch_and_pitch(float pitch1, float pitch2) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_pitch_and_pitch, pitch1, pitch2);
    float diff = pitch2 - pitch1;
    if (diff < 0.0f)
        diff = -diff;
    return diff;
}

// Exact port of GAMEUTIL_increase_pitch (RETAIL MANAGER 0x402053E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40205348 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_increase_pitch is hookable
// Retail moves this function to 0x402053E0; retail 0x40205348 is GAMEUTIL_get_limit_clip_yaw_abs.
// a0 = int* outChanged (nullable), a1 = clampToLimit, f12 = pitch, f13 = delta, f14 = maxUp,
// f15 = maxDown; returns f0.
// UNRECOVERABLE: the GPR/FP interleaving.  PS2 EABI draws a0/a1 and f12..f15 from independent
//   pools, so the binary cannot order the two pools against each other.  The order WITHIN each
//   pool is preserved.  Tie-breaker: the order every host call site already uses.
// clampToLimit gates only the two out-of-range arms (`beq a1,zero` @0x402053fc, @0x4020543c);
// the in-range arm clamps unconditionally.  outChanged is "the pitch moved", not "was clamped".
inline float GAMEUTIL_increase_pitch(float pitch, float delta, float maxUp, float maxDown, int32_t* outChanged,
                                     int32_t clampToLimit) {
    AOM_MOD_HOOK(GAMEUTIL_increase_pitch, pitch, delta, maxUp, maxDown, outChanged, clampToLimit);
    bool changed = false;
    if (!GAMEUTIL_is_nearly_equal_zero(delta, GAMEUTIL_EPSILON)) {
        float up = maxUp;
        float down = maxDown;
        if (0x1.7bc89cp+0f < up)
            up = 0x1.7bc89cp+0f;  // 0x40205448: clamping up skips the down clamp
        else if (down < -0x1.7bc89cp+0f)
            down = -0x1.7bc89cp+0f;

        if (up < pitch) {
            // Above upper limit, only allow moving down
            if (delta < 0.0f) {
                pitch += delta;
                changed = true;
                if (pitch < up && clampToLimit)
                    pitch = up;
            }
        } else if (pitch < down) {
            // Below lower limit, only allow moving up
            if (0.0f < delta) {
                pitch += delta;
                changed = true;
                if (down < pitch && clampToLimit)
                    pitch = down;
            }
        } else {
            // Within limits, add delta and clamp
            pitch += delta;
            if (pitch > up)
                pitch = up;
            else if (pitch < down)
                pitch = down;
            changed = true;
        }
    }
    if (outChanged)
        *outChanged = changed;
    return pitch;
}

// Exact port of GAMEUTIL_get_interp_pitch (RETAIL MANAGER 0x40202AB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402029B8 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_get_interp_pitch is hookable
inline float GAMEUTIL_get_interp_pitch(float pitch1, float pitch2, float t) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_pitch, pitch1, pitch2, t);
    float result = pitch1;
    if (0.0f < t) {
        result = pitch2;
        if (t < 1.0f) {
            float delta = t * (pitch2 - pitch1);
            result = pitch1;
            if (!GAMEUTIL_is_nearly_equal_zero(delta, GAMEUTIL_EPSILON)) {
                if (0x1.7bc89cp+0f < pitch1) {
                    if (delta >= 0.0f)
                        return pitch1;
                } else if (pitch1 < -0x1.7bc89cp+0f) {
                    if (delta <= 0.0f)
                        return pitch1;
                } else {
                    pitch1 += delta;
                    if (0x1.7bc89cp+0f < pitch1)
                        return 0x1.7bc89cp+0f;
                    if (pitch1 < -0x1.7bc89cp+0f)
                        return -0x1.7bc89cp+0f;
                    return pitch1;
                }
                result = pitch1 + delta;
            }
        }
    }
    return result;
}

// --- Yaw/pitch direction validity check ---

// Exact port of GAMEUTIL_is_yaw_pitch_get_direction (PREVIEW MANAGER 0x40206470)
// UPGRADED: mods -- GAMEUTIL_is_yaw_pitch_get_direction is hookable
inline int32_t GAMEUTIL_is_yaw_pitch_get_direction(const float* dir) {
    AOM_MOD_HOOK(GAMEUTIL_is_yaw_pitch_get_direction, dir);
    float y = dir[1];  // 40056470 lwc1 f1,4(a0)
    if (y < 0.0f) {    // 40056478 c.olt.s f1,f0 (f0 = 0.0f) / 4005647c bc1f
        if (y < -0.9999f)
            return 0;  // 40056490 c.ole.s f0,f1 / 40056494 bc1t -> return 1
    } else {
        if (0.9999f < y)
            return 0;  // 400564b4 c.ole.s f1,f0 / 400564b8 bc1fl -> v0 = 0
    }
    return 1;  // 400564c0 jr ra / 400564c4 addiu v0,zero,1
}

// Exact port of GAMEUTIL_get_yaw_pitch_by_direction (PREVIEW MANAGER 0x40206368)
// UPGRADED: mods -- GAMEUTIL_get_yaw_pitch_by_direction is hookable
inline int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw_out, float* pitch_out, const float* dir) {
    AOM_MOD_HOOK(GAMEUTIL_get_yaw_pitch_by_direction, yaw_out, pitch_out, dir);
    using namespace vu0;

    // Build normalized XZ vector: {dir.x, 0, dir.z, 0}
    vec4f xz_vec;
    xz_vec.x = dir[0];  // X
    xz_vec.y = 0.0f;    // Y = 0
    xz_vec.z = dir[2];  // Z
    xz_vec.w = 0.0f;    // W = 0

    float lenSq = xz_vec.x * xz_vec.x + xz_vec.y * xz_vec.y + xz_vec.z * xz_vec.z;
    float rsqrt_result = vu0::vrsqrt(1.0f, lenSq);
    // 400563d0 `vmulq.xyz vf5,vf5,Q` — dest mask is .xyz ONLY; vf5.w keeps the 0 written at
    // 400563a0/400563b0, it is NOT scaled by Q.
    vec4f normalized_xz;
    normalized_xz.x = xz_vec.x * rsqrt_result;
    normalized_xz.y = xz_vec.y * rsqrt_result;
    normalized_xz.z = xz_vec.z * rsqrt_result;
    normalized_xz.w = xz_vec.w;

    // Compute yaw = acos(normalized_xz.z)
    float yaw = kernel::iosGetACosfExact(normalized_xz.z);

    // If normalized_xz.x < 0, negate yaw
    if (normalized_xz.x < 0.0f) {
        yaw = -yaw;
    }
    *yaw_out = yaw;

    // Compute pitch = acos(dot(normalized_xz, dir))
    vec4f dir_vec;
    dir_vec.x = dir[0];
    dir_vec.y = dir[1];
    dir_vec.z = dir[2];
    dir_vec.w = dir[3];

    vec4f dot_vec = vmul(normalized_xz, dir_vec);
    float dot_result = dot_vec.x + dot_vec.y + dot_vec.z;

    float pitch = kernel::iosGetACosfExact(dot_result);

    // If dir.y < 0, negate pitch
    if (dir[1] < 0.0f) {
        pitch = -pitch;
    }
    *pitch_out = pitch;

    // 4005643c `daddu a0,s0,zero` (an always-run bc1f delay slot) then 40056448
    // `jal 0x40206470`, and NOTHING touches v0 between that call and `jr ra` at 40056464 --
    // so this function's return value IS the validation result.  It is not ignored.
    return GAMEUTIL_is_yaw_pitch_get_direction(dir);
}

// --- Pitch move radi / between pitch ---

// Exact port of GAMEUTIL_get_move_radi_from_pitch1_to_pitch2 (PREVIEW MANAGER 0x40205838):
// UPGRADED: mods -- GAMEUTIL_get_move_radi_from_pitch1_to_pitch2 is hookable
inline float GAMEUTIL_get_move_radi_from_pitch1_to_pitch2(float pitch1, float pitch2) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_radi_from_pitch1_to_pitch2, pitch1, pitch2);
    return pitch2 - pitch1;
}

// Exact port of GAMEUTIL_is_between_pitch_and_pitch (PREVIEW MANAGER 0x40205A00):
// UPGRADED: mods -- GAMEUTIL_is_between_pitch_and_pitch is hookable
inline int GAMEUTIL_is_between_pitch_and_pitch(float testPitch, float pitch1, float pitch2) {
    AOM_MOD_HOOK(GAMEUTIL_is_between_pitch_and_pitch, testPitch, pitch1, pitch2);
    if ((testPitch < pitch1 || pitch2 < testPitch) && (testPitch < pitch2 || pitch1 < testPitch)) {
        return 0;
    }
    return 1;
}

// --- Get pitch radi from direction vector ---

// Exact port of GAMEUTIL_get_pitch_radi (RETAIL MANAGER 0x40206658)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402065C8 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_get_pitch_radi is hookable
inline float GAMEUTIL_get_pitch_radi(const float* dir) {
    AOM_MOD_HOOK(GAMEUTIL_get_pitch_radi, dir);
    float pitch = ::kernel::iosGetACosfExact(dir[2]);
    if (dir[1] < 0.0f)
        pitch = -pitch;
    if (0x1.7bc89cp+0f < pitch)
        pitch = 0x1.7bc89cp+0f;
    else if (pitch < -0x1.7bc89cp+0f)
        pitch = -0x1.7bc89cp+0f;
    return pitch;
}

// --- Increase pitch with limit clip ---
