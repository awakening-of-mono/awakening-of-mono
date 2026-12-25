// Exact port of GAMEUTIL_increase_pitch_limit_clip (RETAIL MANAGER 0x40205518)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40205480 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_increase_pitch_limit_clip is hookable
inline float GAMEUTIL_increase_pitch_limit_clip(float pitch, float delta, float maxUp, float maxDown,
                                                int* outChanged = nullptr, bool clampToLimit = true) {
    AOM_MOD_HOOK(GAMEUTIL_increase_pitch_limit_clip, pitch, delta, maxUp, maxDown, outChanged, clampToLimit);
    bool changed = false;
    if (!GAMEUTIL_is_nearly_equal_zero(delta, GAMEUTIL_EPSILON)) {
        float up = maxUp;
        float down = maxDown;
        if (0x1.7bc89cp+0f < up)
            up = 0x1.7bc89cp+0f;  // 0x40055500 skips the down test
        else if (down < -0x1.7bc89cp+0f)
            down = -0x1.7bc89cp+0f;

        if (up < pitch) {
            if (delta < 0.0f) {
                pitch += delta;
                changed = true;
                if (pitch < up && clampToLimit)
                    pitch = up;
            }
        } else if (pitch < down) {
            if (0.0f < delta) {
                pitch += delta;
                changed = true;
                if (down < pitch && clampToLimit)
                    pitch = down;
            }
        } else {
            pitch += delta;
            if (pitch > up)
                pitch = up;
            else if (pitch < down)
                pitch = down;
            changed = true;
        }
    }
    // Final hard clamp
    if (maxUp < pitch || pitch < maxDown) {
        changed = true;
        if (maxUp < pitch)
            pitch = maxUp;
        else
            pitch = maxDown;
    }
    if (outChanged)
        *outChanged = changed;
    return pitch;
}

// --- Quaternion axis extraction ---

// Exact port of GAMEUTIL_get_xyz_axis_from_quaternion (PREVIEW MANAGER 0x40203BF0):
// UPGRADED: mods -- GAMEUTIL_get_xyz_axis_from_quaternion is hookable
// The axes are the ROWS of the textbook matrix of q: 0x40053C08 `vsubbc.x.z vf6,vf7,vf7` gives
// axisX.y = xy - wz, where the column would be xy + wz.
inline void GAMEUTIL_get_xyz_axis_from_quaternion(float* outX, float* outY, float* outZ, const float* q) {
    AOM_MOD_HOOK(GAMEUTIL_get_xyz_axis_from_quaternion, outX, outY, outZ, q);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float xx = ps2_fmul(x, x), yy = ps2_fmul(y, y), zz = ps2_fmul(z, z);
    const float yx = ps2_fmul(y, x), zy = ps2_fmul(z, y), wz = ps2_fmul(w, z), xw = ps2_fmul(x, w);
    const float zx = ps2_fmul(z, x), wy = ps2_fmul(w, y), xz = ps2_fmul(x, z), yw = ps2_fmul(y, w);

    outX[0] = ps2_fadd(ps2_fmul(ps2_fsub(ps2_fsub(0.0f, yy), zz), 2.0f), 1.0f);
    outX[1] = ps2_fmul(ps2_fsub(yx, wz), 2.0f);
    outX[2] = ps2_fmul(ps2_fadd(xz, yw), 2.0f);
    outX[3] = 0.0f;

    outY[0] = ps2_fmul(ps2_fadd(yx, wz), 2.0f);
    outY[1] = ps2_fadd(ps2_fmul(ps2_fsub(ps2_fsub(0.0f, xx), zz), 2.0f), 1.0f);
    outY[2] = ps2_fmul(ps2_fsub(zy, xw), 2.0f);
    outY[3] = 0.0f;

    outZ[0] = ps2_fmul(ps2_fsub(zx, wy), 2.0f);
    outZ[1] = ps2_fmul(ps2_fadd(zy, xw), 2.0f);
    outZ[2] = ps2_fadd(ps2_fmul(ps2_fsub(ps2_fsub(0.0f, xx), yy), 2.0f), 1.0f);
    outZ[3] = 0.0f;
}

// --- Movement/position functions ---

// Exact port of GAMEUTIL_get_move_limit_position (PREVIEW MANAGER 0x402048F0).
// UPGRADED: mods -- GAMEUTIL_get_move_limit_position is hookable
// UNRECOVERABLE: where `outVel` sits in the C parameter list.  PS2 EABI draws GPR and FP
//   arguments from INDEPENDENT pools, so a0 carries no ordering information relative to
//   f12..f15 — `f(float*,float,...)` and `f(float,...,float*)` emit byte-identical PS2 code.
//   CHOICE (a choice, not a derivation): floats first, pointer last.  Tie-breaker — there
//   are no call sites in this tree yet, and the 3D sibling
//   GAMEUTIL_get_move_limit_position3D below already leads with its float parameters.
//
// ARRIVE: with timeScale == 0, 0x4005493C `bc1tl` is taken and its delay slot `swc1 f14,0(a0)`
// stores the incoming vel unchanged; otherwise *outVel = |diff / timeScale|.
inline float GAMEUTIL_get_move_limit_position(float current, float target, float vel, float timeScale, float* outVel) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_limit_position, current, target, vel, timeScale, outVel);
    float diff = target - current;  // 400548f0  sub.s f2,f13,f12
    float step = vel * timeScale;   // 40054900  mul.s f1,f14,f15 (plain slot)
    bool arrive;
    if (diff < 0.0f) {             // 400548f8  c.olt.s f2,f0 / bc1f
        arrive = (-diff <= step);  // 40054904/08  neg.s + c.ole.s f0,f1
    } else {
        arrive = (diff <= step);  // 40054920  c.ole.s f2,f1
    }
    if (arrive) {  // 4005492c
        if (outVel) {
            if (timeScale == 0.0f) {  // 40054938  c.eq.s f15,f0 / bc1tl
                *outVel = vel;        // 40054940  (delay slot RUNS when taken)
            } else {
                float v = ::vu0::ps2_div(diff, timeScale);  // 4005494c  div.s f14,f2,f15
                if (v < 0.0f)
                    v = -v;   // 40054950/54/58  c.olt.s + bc1tl + neg.s
                *outVel = v;  // 4005495c  swc1 f14,0(a0)
            }
        }
        return target;  // 40054960/64  jr ra / mov.s f0,f13
    }
    if (outVel) {
        *outVel = vel;  // 40054968/6c  bnel + swc1 f14,0(a0)
    }
    if (0.0f < diff) {          // 40054974  c.olt.s f0,f2 / bc1f
        return current + step;  // 40054984  add.s f0,f12,f1
    }
    return current - step;  // 4005498c  sub.s f0,f12,f1
}

// --- Signed yaw delta (shortest arc with direction) ---

// --- Nearly-equal checks for yaw and pitch ---

// Exact port of GAMEUTIL_is_nearly_equal_yaw (PREVIEW MANAGER 0x402076A0):
// UPGRADED: mods -- GAMEUTIL_is_nearly_equal_yaw is hookable
inline bool GAMEUTIL_is_nearly_equal_yaw(float yaw1, float yaw2, float epsilon) {
    AOM_MOD_HOOK(GAMEUTIL_is_nearly_equal_yaw, yaw1, yaw2, epsilon);
    float diff = yaw2 - yaw1;
    if (diff < 0.0f)
        diff = -diff;
    if (GAMEUTIL_PI < diff)
        diff = GAMEUTIL_TWO_PI - diff;
    return (diff <= epsilon);
}

// Exact port of GAMEUTIL_is_nearly_equal_pitch (PREVIEW MANAGER 0x402076F8):
// UPGRADED: mods -- GAMEUTIL_is_nearly_equal_pitch is hookable
inline bool GAMEUTIL_is_nearly_equal_pitch(float pitch1, float pitch2, float epsilon) {
    AOM_MOD_HOOK(GAMEUTIL_is_nearly_equal_pitch, pitch1, pitch2, epsilon);
    float diff = pitch2 - pitch1;
    if (diff < 0.0f)
        diff = -diff;
    return (diff <= epsilon);
}

// --- Reach aim pitch angle ---

// --- Act yaw rotation ---

// Exact port of GAMEUTIL_get_yaw_pitch_merge_dir (RETAIL MANAGER 0x402068D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40206840 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_get_yaw_pitch_merge_dir is hookable
inline void GAMEUTIL_get_yaw_pitch_merge_dir(float* outDir, const float* yawDir, const float* pitchDir) {
    AOM_MOD_HOOK(GAMEUTIL_get_yaw_pitch_merge_dir, outDir, yawDir, pitchDir);
    using namespace vu0;

    // Rotation axis = YUnitVector x yawDir (vopmula/vopmsub cross, then vsub.w -> 0).
    // YUnitVector = (0,1,0,0); load @0x40033060 (reloc names YUnitVector; see
    // op1-camera-up-reloc-trap — decoded slot is the reloc-addend trap target).
    vec4f vf5 = vec4f{0.0f, 1.0f, 0.0f, 0.0f};
    vec4f vf6 = load(yawDir);
    vec4f vf7 = cross3(vf5, vf6);  // vopmula.xyz ACC,vf5,vf6 ; vopmsub.xyz vf7,vf6,vf5
    vf7.w = 0.0f;                  // vsub.w vf7,vf7,vf7
    alignas(16) float rotationAxis[4];
    store(rotationAxis, vf7);  // sqc2 vf7,0(sp)

    // Pitch angle = acos(pitchDir.z); negate when pitchDir.y < 0.
    float angle = ::kernel::iosGetACosfExact(pitchDir[2]);  // jal ::kernel::iosGetACosfExact(f12=*(a2+8))
    if (pitchDir[1] < 0.0f) {                               // c.olt.s *(a2+4),0 -> neg.s
        angle = -angle;
    }

    if (0x1.7bc89cp+0f < angle) {  // c.olt.s f3,f2 -> f2 = f3
        angle = 0x1.7bc89cp+0f;
    } else if (angle < -0x1.7bc89cp+0f) {  // c.olt.s f2,f4 (BC1TL) -> f2 = f4
        angle = -0x1.7bc89cp+0f;
    }

    // (angle * 32768) / pi (0x47000000, 0x40490FDA), cvt.w.s, then sll/sra 16.
    const int16_t angleFixed = static_cast<int16_t>(
        ::vu0::ps2_cvt_w_s(ps2_div(ps2_fmul(angle, 32768.0f), __builtin_bit_cast(float, 0x40490FDAu))));

    alignas(16) float quatBuffer[4];  // sp+16
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuffer, angleFixed, rotationAxis);

    // sp+32: the quaternion's rotation rows, row 3 = vf0; then iosApplyRotMatrix(out, sp+32, yawDir).
    vec4f r0, r1, r2;
    quat_matrix_rows(load(quatBuffer), r0, r1, r2);
    alignas(16)::kernel::Mat4 m;
    store(&m.m[0][0], r0);
    store(&m.m[1][0], r1);
    store(&m.m[2][0], r2);
    store(&m.m[3][0], VF00);
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(outDir), m,
                                *reinterpret_cast<const ::kernel::Mat4*>(yawDir));
}

// Exact port of GAMEUTIL_act_yaw_rot (PREVIEW MANAGER 0x402069c8):
// UPGRADED: mods -- GAMEUTIL_act_yaw_rot is hookable
inline int GAMEUTIL_act_yaw_rot(float angle, float* outVec, const float* inVec) {
    AOM_MOD_HOOK(GAMEUTIL_act_yaw_rot, angle, outVec, inVec);
    const float EPSILON = 0.0001f;  // 0x38d1b717

    // Check if angle is nearly zero
    float absAngle = (angle < 0.0f) ? -angle : angle;
    bool isNearZero = (absAngle <= EPSILON);

    if (isNearZero) {
        // Copy input to output (16 bytes / 4 floats)
        outVec[0] = inVec[0];
        outVec[1] = inVec[1];
        outVec[2] = inVec[2];
        outVec[3] = inVec[3];
    } else {
        // Build Y-axis rotation matrix on stack
        kernel::Mat4 rotMatrix;
        kernel::iosRotMatrixY(rotMatrix, angle);

        // Apply rotation matrix to input vector via manual row-vector multiply
        // (kernel::iosApplyRotMatrix operates on Mat4 triples, not float arrays)
        const float* M = &rotMatrix.m[0][0];
        float ix = inVec[0], iy = inVec[1], iz = inVec[2], iw = inVec[3];
        outVec[0] = M[0] * ix + M[4] * iy + M[8] * iz + M[12] * iw;
        outVec[1] = M[1] * ix + M[5] * iy + M[9] * iz + M[13] * iw;
        outVec[2] = M[2] * ix + M[6] * iy + M[10] * iz + M[14] * iw;
        outVec[3] = M[3] * ix + M[7] * iy + M[11] * iz + M[15] * iw;
    }

    return 1;
}

// --- Quadratic formula ---

// --- Velocity by brake ---

// Exact port of GAMEUTIL_get_new_velocity_by_brake_abs (PREVIEW MANAGER 0x402047D0):
// UPGRADED: mods -- GAMEUTIL_get_new_velocity_by_brake_abs is hookable
inline float GAMEUTIL_get_new_velocity_by_brake_abs(float current, float brake, float minVel, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_new_velocity_by_brake_abs, current, brake, minVel, timeScale);
    float result = minVel;
    if (0.0f <= brake) {
        result = current - brake * timeScale;
        if (result < minVel) {
            result = minVel;
        }
    }
    return result;
}

// Exact port of GAMEUTIL_get_new_velocity_by_brake (PREVIEW MANAGER 0x40204780)
// UPGRADED: mods -- GAMEUTIL_get_new_velocity_by_brake is hookable
inline float GAMEUTIL_get_new_velocity_by_brake(float current, float brake, float minVel, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_new_velocity_by_brake, current, brake, minVel, timeScale);
    // 40054790 `mov.s f20,f12` keeps the ORIGINAL value across the call; 40054794/A0 pass its
    // magnitude. The sign test is a branch, not a fabs, so NaN keeps the binary's behaviour.
    float magnitude = current;
    if (current < 0.0f) {      // 40054794 c.olt.s f20,f21
        magnitude = -current;  // 400547A0 neg.s f12,f20
    }

    float result = GAMEUTIL_get_new_velocity_by_brake_abs(magnitude, brake, minVel, timeScale);  // 400547A4

    // 400547AC `c.ole.s f21,f20` + 400547B0 `bc1t`: negate unless 0.0f <= the ORIGINAL input.
    if (!(0.0f <= current)) {
        result = -result;  // 400547B8 neg.s f0,f1
    }
    return result;
}

// --- Velocity by diff move ---

// Exact port of GAMEUTIL_get_velocity_by_diff_move (PREVIEW MANAGER 0x40204800):
// UPGRADED: mods -- GAMEUTIL_get_velocity_by_diff_move is hookable
inline float GAMEUTIL_get_velocity_by_diff_move(float defaultVel, float pos, float target, float timeScale,
                                                bool absMode) {
    AOM_MOD_HOOK(GAMEUTIL_get_velocity_by_diff_move, defaultVel, pos, target, timeScale, absMode);
    float vel = defaultVel;
    if (timeScale != 0.0f) {
        vel = ::vu0::ps2_div((target - pos), timeScale);
        if (absMode && vel < 0.0f) {
            vel = -vel;
        }
    }
    return vel;
}

// --- Inverse move direction ---

// Exact port of GAMEUTIL_is_inverse_move_direction (PREVIEW MANAGER 0x40204B08):
// UPGRADED: mods -- GAMEUTIL_is_inverse_move_direction is hookable
inline bool GAMEUTIL_is_inverse_move_direction(const float* p0, const float* p1, const float* p2) {
    AOM_MOD_HOOK(GAMEUTIL_is_inverse_move_direction, p0, p1, p2);
    float d1x = p1[0] - p0[0], d1y = p1[1] - p0[1], d1z = p1[2] - p0[2];
    float d2x = p2[0] - p1[0], d2y = p2[1] - p1[1], d2z = p2[2] - p1[2];
    float dot = d1x * d2x + d1y * d2y + d1z * d2z;
    return (dot < 0.0f);
}

// --- Move limit position 3D ---

// Exact port of GAMEUTIL_get_move_limit_position3D (PREVIEW MANAGER 0x40204990):
// UPGRADED: mods -- GAMEUTIL_get_move_limit_position3D is hookable
inline int GAMEUTIL_get_move_limit_position3D(float vel, float timeScale, float* outPos, float* outVel,
                                              const float* start, const float* target) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_limit_position3D, vel, timeScale, outPos, outVel, start, target);
    using namespace ::vu0;
    alignas(16) float startCopy[4];  // sp+0: lq/sq of *start
    std::memcpy(startCopy, start, 16);
    const vec4f delta = vmove_xyz(load(target), vsub(load(target), load(startCopy)));  // sp+16, vsub.xyz
    const float distSq = dot3(delta, delta);         // vmul.xyz, vaddbc.x.y, vaddbc.x.z: (x + y) + z
    const float maxDist = ps2_fmul(vel, timeScale);  // f2

    if (distSq <= ps2_fmul(maxDist, maxDist)) {  // 0x402049d0 c.ole.s
        std::memcpy(outPos, target, 16);
        if (outVel) {
            if (timeScale == 0.0f) {
                *outVel = vel;
            } else {
                const vec4f d = vsub(load(startCopy), load(outPos));
                *outVel = ps2_div(vsqrt(dot3(d, d)), timeScale);  // 0x40204a14 vsqrt; div.s
            }
        }
        return 0;
    }
    // 0x40204a40 sqrt.s, div.s; vmulbc.xyz.x; vadd.xyz keeps start's w.
    const float scale = ps2_div(maxDist, ::vu0::ps2_sqrt(distSq));
    store(outPos, vadd_xyz(load(startCopy), vmulbc_xyz_x(delta, qmtc2(scale))));
    if (outVel)
        *outVel = vel;
    return 1;
}

// --- Between yaw check ---

// Exact port of GAMEUTIL_is_between_yaw_and_yaw (PREVIEW MANAGER 0x40205840)
// UPGRADED: mods -- GAMEUTIL_is_between_yaw_and_yaw is hookable
//   1 when testYaw lies on the shorter arc between yaw1 and yaw2 (v0 = sltiu / sltu, 0 or 1).
inline int GAMEUTIL_is_between_yaw_and_yaw(float testYaw, float yaw1, float yaw2) {
    AOM_MOD_HOOK(GAMEUTIL_is_between_yaw_and_yaw, testYaw, yaw1, yaw2);
    float diff = yaw1 - yaw2;
    bool wrapped = false;
    if (diff < 0.0f) {
        if (diff < -GAMEUTIL_PI)
            wrapped = true;
    } else {
        if (GAMEUTIL_PI < diff)
            wrapped = true;
    }
    // Check if testYaw is outside [yaw1, yaw2] (or [yaw2, yaw1])
    if ((testYaw < yaw1 || yaw2 < testYaw) && (testYaw < yaw2 || yaw1 < testYaw)) {
        return wrapped;
    }
    return wrapped ? 0 : 1;
}

// Exact port of GAMEUTIL_is_between_yaw_and_yaw_extend_abs (PREVIEW MANAGER 0x402058d0):
// UPGRADED: mods -- GAMEUTIL_is_between_yaw_and_yaw_extend_abs is hookable
//   Tests if testYaw is between bound1 and bound2, or between bound1 and bound3.
//   Returns 1 if within either range, 0 otherwise.
//   Uses PI wrapping logic for each boundary pair.
inline int GAMEUTIL_is_between_yaw_and_yaw_extend_abs(float testYaw, float bound1, float bound2, float bound3) {
    AOM_MOD_HOOK(GAMEUTIL_is_between_yaw_and_yaw_extend_abs, testYaw, bound1, bound2, bound3);
    // First check: testYaw between bound1 and bound2
    float diff1 = bound1 - bound2;
    bool wrapped1 = false;
    if (diff1 < 0.0f) {
        if (diff1 < -GAMEUTIL_PI)
            wrapped1 = true;
    } else {
        if (GAMEUTIL_PI < diff1)
            wrapped1 = true;
    }

    // Check if testYaw is in [bound1, bound2] range
    bool inRange1;
    if (bound1 <= testYaw) {
        if (testYaw <= bound2) {
            inRange1 = !wrapped1;
        } else {
            inRange1 = wrapped1;
        }
    } else {
        if (bound2 <= testYaw) {
            if (testYaw <= bound1) {
                inRange1 = !wrapped1;
            } else {
                inRange1 = wrapped1;
            }
        } else {
            inRange1 = wrapped1;
        }
    }

    if (inRange1)
        return 1;

    // Second check: testYaw between bound1 and bound3
    float diff2 = bound1 - bound3;
    bool wrapped2 = false;
    if (diff2 < 0.0f) {
        if (diff2 < -GAMEUTIL_PI)
            wrapped2 = true;
    } else {
        if (GAMEUTIL_PI < diff2)
            wrapped2 = true;
    }

    // Check if testYaw is in [bound1, bound3] range
    bool inRange2;
    if (bound1 <= testYaw) {
        if (testYaw <= bound3) {
            inRange2 = !wrapped2;
        } else {
            inRange2 = wrapped2;
        }
    } else {
        if (bound3 <= testYaw) {
            if (testYaw <= bound1) {
                inRange2 = !wrapped2;
            } else {
                inRange2 = wrapped2;
            }
        } else {
            inRange2 = wrapped2;
        }
    }

    return inRange2 ? 1 : 0;
}

// Exact port of GAMEUTIL_is_between_yaw_and_yaw_extend_rel (PREVIEW MANAGER 0x40202100):
// UPGRADED: mods -- GAMEUTIL_is_between_yaw_and_yaw_extend_rel is hookable
inline int GAMEUTIL_is_between_yaw_and_yaw_extend_rel(float testYaw, float bound1, float relBound2, float relBound3) {
    AOM_MOD_HOOK(GAMEUTIL_is_between_yaw_and_yaw_extend_rel, testYaw, bound1, relBound2, relBound3);
    constexpr float NEAR_ZERO = 0.0001f;  // 0x38d1b717

    // Compute absolute bound2 from relative offset
    float absBound2;
    bool needWrap2 = false;
    if (relBound2 < 0.0f) {
        if (-relBound2 > NEAR_ZERO)
            needWrap2 = true;
    } else {
        if (relBound2 > NEAR_ZERO)
            needWrap2 = true;
    }
    if (needWrap2) {
        absBound2 = normalizeAngle(bound1 + relBound2);
    } else {
        absBound2 = bound1;
    }

    // Compute absolute bound3 from relative offset
    float absBound3;
    bool needWrap3 = false;
    if (relBound3 < 0.0f) {
        if (-relBound3 > NEAR_ZERO)
            needWrap3 = true;
    } else {
        if (relBound3 > NEAR_ZERO)
            needWrap3 = true;
    }
    if (needWrap3) {
        absBound3 = normalizeAngle(bound1 + relBound3);
    } else {
        absBound3 = bound1;
    }

    return GAMEUTIL_is_between_yaw_and_yaw_extend_abs(testYaw, bound1, absBound2, absBound3);
}

// --- Interpolation with power curve ---

// Exact port of GAMEUTIL_get_interp_value_ratio_pow (RETAIL MANAGER 0x40208650)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402085C0 -- the same logic at the retail address, through powf
// UPGRADED: mods -- GAMEUTIL_get_interp_value_ratio_pow is hookable
inline float GAMEUTIL_get_interp_value_ratio_pow(float a, float b, float t, float power) {
    AOM_MOD_HOOK(GAMEUTIL_get_interp_value_ratio_pow, a, b, t, power);
    float ratio = ::kernel::powf(t, power);
    float result = b;
    if (0.0f < ratio) {
        result = a;
        if (ratio < 1.0f && a != b) {
            result = ratio * a + (1.0f - ratio) * b;
        }
    }
    return result;
}

// --- Spring interpolation 3D ---

// Exact port of GAMEUTIL_get_spring_interpolate_offset3D (PREVIEW MANAGER 0x40208ae0):
// UPGRADED: mods -- GAMEUTIL_get_spring_interpolate_offset3D is hookable
inline void GAMEUTIL_get_spring_interpolate_offset3D(float springK, float maxSpeed, float epsilon, float timeScale,
                                                     float* outOffset, const float* current, const float* target) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_interpolate_offset3D, springK, maxSpeed, epsilon, timeScale, outOffset, current,
                 target);
    using namespace ::vu0;
    // sp+0: vsub.xyz keeps target's w; 0x40208b40 vsqrt Q,vf7w over the vmulabc.w dot.
    const vec4f delta = vmove_xyz(load(target), vsub(load(target), load(current)));
    const float dist = vsqrt(dot3(delta, delta));  // f23

    if (GAMEUTIL_is_nearly_equal_zero(dist, epsilon)) {  // 0x40208ca0: *out = ZeroVector
        outOffset[0] = 0.0f;
        outOffset[1] = 0.0f;
        outOffset[2] = 0.0f;
        outOffset[3] = 0.0f;
        return;
    }

    // 0x40208b64..0x40208c34: the scalar spring toward 0 from -dist, dead zone 0.
    const float negDist = ps2_fsub(0.0f, dist);
    float offset = 0.0f;  // f21
    float excess;
    if (offset < negDist)
        excess = ps2_fsub(negDist, offset);
    else if (negDist < -0.0f)
        excess = ps2_fsub(negDist, -0.0f);
    else
        excess = offset;
    if (!GAMEUTIL_is_nearly_equal_zero(excess, epsilon)) {
        float step = -excess;
        const float negExcess = step;
        if (0.0f <= springK)
            step = ps2_fmul(step, ps2_fmul(springK, timeScale));
        const float absStep = (step < 0.0f) ? -step : step;
        const bool over = (excess < 0.0f) ? (negExcess < absStep) : (excess < absStep);
        if (over && step != 0.0f) {
            float r = ps2_div(excess, step);
            if (r < 0.0f)
                r = -r;
            step = ps2_fmul(step, r);
        }
        offset = ps2_fadd(offset, step);
    }

    // 0x40208c38: clamp to maxSpeed * timeScale.
    if (0.0f < maxSpeed) {
        const float maxDelta = ps2_fmul(maxSpeed, timeScale);
        if (0.0f <= offset) {
            if (maxDelta < offset)
                offset = maxDelta;
        } else if (maxDelta < -offset) {
            offset = -maxDelta;
        }
    }

    // 0x40208c80 div.s; vmulbc.xyz.x; w cleared by sw zero,12(s0).
    store(outOffset, vmulbc_xyz_x(delta, qmtc2(ps2_div(offset, dist))));
    outOffset[3] = 0.0f;
}

// Exact port of GAMEUTIL_get_spring_interpolate_value3D (PREVIEW MANAGER 0x40208cd8):
// UPGRADED: mods -- GAMEUTIL_get_spring_interpolate_value3D is hookable
inline void GAMEUTIL_get_spring_interpolate_value3D(float springK, float maxSpeed, float epsilon, float timeScale,
                                                    float* outPos, const float* current, const float* target) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_interpolate_value3D, springK, maxSpeed, epsilon, timeScale, outPos, current,
                 target);
    float offset[4];
    GAMEUTIL_get_spring_interpolate_offset3D(springK, maxSpeed, epsilon, timeScale, offset, current, target);
    outPos[0] = current[0] + offset[0];
    outPos[1] = current[1] + offset[1];
    outPos[2] = current[2] + offset[2];
    outPos[3] = current[3];  // 0x40208f54 vadd.xyz keeps current's w
}

// --- Velocity-limited position ---

// Exact port of GAMEUTIL_get_vel_limit_position (PREVIEW MANAGER 0x40204a90):
// UPGRADED: mods -- GAMEUTIL_get_vel_limit_position is hookable
inline float GAMEUTIL_get_vel_limit_position(float current, float target, float maxVel, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_vel_limit_position, current, target, maxVel, timeScale);
    if (maxVel < 0.0f)
        return target;
    float diff = target - current;
    float maxDist = maxVel * timeScale;
    float absDiff = diff;
    if (absDiff < 0.0f)
        absDiff = -absDiff;
    if (absDiff <= maxDist)
        return target;
    if (diff < 0.0f)
        return current - maxDist;
    return current + maxDist;
}

// --- Divide vector into axis components ---

// Exact port of GAMEUTIL_get_divide_vector_value (PREVIEW MANAGER 0x40204C80):
inline void getDivideVectorValue(float* outX, float* outY, float* outZ, const float* input, const float* axisX,
                                 const float* axisY, const float* axisZ) {
    if (outX) {
        *outX = input[0] * axisX[0] + input[1] * axisX[1] + input[2] * axisX[2];
    }
    if (outY) {
        *outY = input[0] * axisY[0] + input[1] * axisY[1] + input[2] * axisY[2];
    }
    if (outZ) {
        *outZ = input[0] * axisZ[0] + input[1] * axisZ[1] + input[2] * axisZ[2];
    }
}

// --- Coordinate conversion ---

// Exact port of GAMEUTIL_convert_from_lw_to_game_coord (PREVIEW MANAGER 0x40204F90):
// UPGRADED: mods -- GAMEUTIL_convert_from_lw_to_game_coord is hookable
extern "C" inline void GAMEUTIL_convert_from_lw_to_game_coord(float* pos) {
    AOM_MOD_HOOK(GAMEUTIL_convert_from_lw_to_game_coord, pos);
    pos[0] = -pos[0];
    pos[2] = -pos[2];
}

// --- Cross position coefficient (parametric line-sphere intersection) ---

// Exact port of GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor (RETAIL MANAGER 0x40203C00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203B00 -- the same body at the retail address
// UPGRADED: mods -- GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor is hookable
// UNRECOVERABLE: where `dist` sits in the C parameter list.  PS2 EABI draws GPR and FP
//   arguments from INDEPENDENT pools, so f12 carries no ordering information relative to
//   a0..a3/t0 — `f(float,float*,...)` and `f(float*,...,float)` emit byte-identical PS2 code.
//   CHOICE (a choice, not a derivation): `dist` first.  Tie-breaker — the sole call site,
//   gamecore/camera/camera_angles_from_offset.h:405, already passes it first.
//
// SHAPE.  Ray/sphere: with d = to-from and f = from-origin, solve
//   a t^2 + b t + (c - dist^2) = 0,  a = sum d*d,  b = sum 2*d*f,  c = sum f*f
// over the 3 components (40053B2C `slti v0,t1,3`; the accumulate at 40053B60 is a PLAIN
// delay slot, so all three run).  40053B90 `addiu v0,1` is likewise a plain delay slot —
// v0 = 1 always, and only the disc < 0 fallthrough at 40053B94 zeroes it.
//   outT1 = larger root, outT2 = smaller root (the compare-and-swap at 40053BCC..40053BE0).
//   Returns discriminant >= 0.
// ⚠ 40053B98 `sqrt.s f3,f3` runs UNCONDITIONALLY, before the sign of the discriminant is
//   consumed, and the R5900 FPU's SQRT.S computes sqrt(|ft|) — it has no NaN.  Host
//   `std::sqrt(negative)` would return NaN instead, and the roots are NOT dead on that path:
//   the only caller DISCARDS v0 (camera/camera_angles_from_offset.h notes 0x401bdb0c
//   reloads sp+48 without testing it), so a NaN would propagate into the camera lerp.
//   std::fabs reproduces the hardware; same idiom as gamecore/boss/bird/update_bird_ctrl_work.h.
inline bool GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor(float dist, float* outT1, float* outT2,
                                                                     const float* origin, const float* from,
                                                                     const float* to) {
    AOM_MOD_HOOK(GAMEUTIL_get_cross_position_coefficient_t_by_dist_factor, dist, outT1, outT2, origin, from, to);
    float a = 0.0f, b = 0.0f, c = 0.0f;
    for (int i = 0; i < 3; i++) {
        float d = to[i] - from[i];      // 40053B3C  f0 = t0[i] - a3[i]
        float f = from[i] - origin[i];  // 40053B40  f1 = a3[i] - a2[i]
        c += f * f;                     // 40053B48/54
        a += d * d;                     // 40053B4C/58
        b += (d + d) * f;               // 40053B44/50/60
    }
    float discriminant = b * b - a * 4.0f * (c - dist * dist);  // 40053B64..B84
    float sqrtD = ::vu0::ps2_sqrt(std::fabs(discriminant));     // 40053B98 sqrt.s (R5900: |ft|)
    float twoA = a + a;                                         // 40053BA0
    *outT1 = ::vu0::ps2_div((sqrtD - b), twoA);
    *outT2 = ::vu0::ps2_div((-b - sqrtD), twoA);
    if (*outT1 < *outT2) {
        float tmp = *outT1;
        *outT1 = *outT2;
        *outT2 = tmp;
    }
    return (0.0f <= discriminant);
}

// --- Vector velocity by diff move 3D ---

// Exact port of GAMEUTIL_get_vector_velocity_by_diff_move3D (PREVIEW MANAGER 0x40204890)
// `vsub.xyz` / `vmulbc.xyz.x` leave w as target.w (vf5 was loaded from a3).
// UPGRADED: mods -- GAMEUTIL_get_vector_velocity_by_diff_move3D is hookable
inline void GAMEUTIL_get_vector_velocity_by_diff_move3D(float timeScale, float* outVel, const float* defaultVel,
                                                        const float* current, const float* target) {
    AOM_MOD_HOOK(GAMEUTIL_get_vector_velocity_by_diff_move3D, timeScale, outVel, defaultVel, current, target);
    if (0.0f < timeScale) {
        float inv = ::vu0::ps2_div(1.0f, timeScale);
        float tw = target[3];
        outVel[0] = (target[0] - current[0]) * inv;
        outVel[1] = (target[1] - current[1]) * inv;
        outVel[2] = (target[2] - current[2]) * inv;
        outVel[3] = tw;
    } else {
        outVel[0] = defaultVel[0];
        outVel[1] = defaultVel[1];
        outVel[2] = defaultVel[2];
        outVel[3] = defaultVel[3];
    }
}

// --- Inside-of-region pitch ---

// Exact port of GAMEUTIL_is_inside_of_region_pitch (RETAIL MANAGER 0x40202300)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40202200 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_is_inside_of_region_pitch is hookable
inline int GAMEUTIL_is_inside_of_region_pitch(float testPitch, float centerPitch, float regionSize, float* outHigh,
                                              float* outLow) {
    AOM_MOD_HOOK(GAMEUTIL_is_inside_of_region_pitch, testPitch, centerPitch, regionSize, outHigh, outLow);
    float halfRegion = regionSize * 0.5f;
    float negHalf = -halfRegion;

    // Compute high bound
    float high = centerPitch;
    if (!GAMEUTIL_is_nearly_equal_zero(halfRegion, GAMEUTIL_EPSILON)) {
        if (0x1.7bc89cp+0f < centerPitch) {
            if (halfRegion < 0.0f)  // 0x402023c8 c.olt.s half,0; bc1tl
                high = centerPitch + halfRegion;
        } else if (centerPitch < -0x1.7bc89cp+0f) {
            if (0.0f < halfRegion)  // 0x402023e8
                high = centerPitch + halfRegion;
        } else {
            high = centerPitch + halfRegion;
            if (0x1.7bc89cp+0f < high)
                high = 0x1.7bc89cp+0f;
            else if (high < -0x1.7bc89cp+0f)
                high = -0x1.7bc89cp+0f;
        }
    }

    // Compute low bound
    float low = centerPitch;
    if (!GAMEUTIL_is_nearly_equal_zero(negHalf, GAMEUTIL_EPSILON)) {
        if (0x1.7bc89cp+0f < centerPitch) {
            if (negHalf < 0.0f)
                low = centerPitch + negHalf;
        } else if (centerPitch < -0x1.7bc89cp+0f) {
            if (negHalf > 0.0f)
                low = centerPitch + negHalf;
        } else {
            low = centerPitch + negHalf;
            if (0x1.7bc89cp+0f < low)
                low = 0x1.7bc89cp+0f;
            else if (low < -0x1.7bc89cp+0f)
                low = -0x1.7bc89cp+0f;
        }
    }

    if (outHigh)
        *outHigh = high;
    if (outLow)
        *outLow = low;

    // Test if testPitch is inside [low, high]
    if ((testPitch < high || low < testPitch) && (testPitch < low || high < testPitch)) {
        return 0;
    }
    return 1;
}

// --- Scalar spring interpolation offset (building block) ---

// Exact port of GAMEUTIL_get_spring_interpolate_offset (PREVIEW MANAGER 0x402087E0)
// UPGRADED: mods -- GAMEUTIL_get_spring_interpolate_offset is hookable
inline float GAMEUTIL_get_spring_interpolate_offset(float springK, float maxSpeed, float current, float target,
                                                    float epsilon, float timeScale) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_interpolate_offset, springK, maxSpeed, current, target, epsilon, timeScale);
    const float dist = ::vu0::ps2_fsub(current, target);
    // Dead zone 0 around the signed distance (the binary keeps the sign).
    float excess;
    if (0.0f < dist)
        excess = ::vu0::ps2_fsub(dist, 0.0f);
    else if (dist < -0.0f)
        excess = ::vu0::ps2_fsub(dist, -0.0f);
    else
        excess = 0.0f;
    float offset = 0.0f;
    if (!GAMEUTIL_is_nearly_equal_zero(excess, epsilon)) {
        float step = -excess;
        const float negExcess = step;
        if (0.0f <= springK)
            step = ::vu0::ps2_fmul(step, ::vu0::ps2_fmul(springK, timeScale));
        const float absStep = (step < 0.0f) ? -step : step;
        const bool over = (excess < 0.0f) ? (negExcess < absStep) : (excess < absStep);
        if (over && step != 0.0f) {
            float r = ::vu0::ps2_div(excess, step);
            if (r < 0.0f)
                r = -r;
            step = ::vu0::ps2_fmul(step, r);
        }
        offset = ::vu0::ps2_fadd(offset, step);
    }
    if (0.0f < maxSpeed) {
        const float maxDelta = ::vu0::ps2_fmul(maxSpeed, timeScale);
        if (0.0f <= offset) {
            if (maxDelta < offset)
                offset = maxDelta;
        } else if (maxDelta < -offset) {
            offset = -maxDelta;
        }
    }
    return offset;
}

// --- Scalar spring interpolation with rotation support ---

// Exact port of GAMEUTIL_get_spring_interpolate_value_extend (PREVIEW MANAGER 0x40208948):
// UPGRADED: mods -- GAMEUTIL_get_spring_interpolate_value_extend is hookable
// UNRECOVERABLE: where `mode` (a0) sits among the float parameters (f12..f17). PS2 EABI draws the
//   GPR and FP pools independently, so the binary cannot order them. CHOICE: last, as in
//   GAMEUTIL_get_difference_value; tie-breaker: that sibling, since no host caller exists.
inline float GAMEUTIL_get_spring_interpolate_value_extend(float springK, float maxSpeed, float current, float target,
                                                          float epsilon, float timeScale, int mode) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_interpolate_value_extend, springK, maxSpeed, current, target, epsilon, timeScale,
                 mode);
    const float dist = ::vu0::ps2_fsub(0.0f, GAMEUTIL_get_difference_value(current, target, mode));
    // Dead zone 0 around the signed distance (the binary keeps the sign).
    float excess;
    if (0.0f < dist)
        excess = ::vu0::ps2_fsub(dist, 0.0f);
    else if (dist < -0.0f)
        excess = ::vu0::ps2_fsub(dist, -0.0f);
    else
        excess = 0.0f;
    float offset = 0.0f;
    if (!GAMEUTIL_is_nearly_equal_zero(excess, epsilon)) {
        float step = -excess;
        const float negExcess = step;
        if (0.0f <= springK)
            step = ::vu0::ps2_fmul(step, ::vu0::ps2_fmul(springK, timeScale));
        const float absStep = (step < 0.0f) ? -step : step;
        const bool over = (excess < 0.0f) ? (negExcess < absStep) : (excess < absStep);
        if (over && step != 0.0f) {
            float r = ::vu0::ps2_div(excess, step);
            if (r < 0.0f)
                r = -r;
            step = ::vu0::ps2_fmul(step, r);
        }
        offset = ::vu0::ps2_fadd(offset, step);
    }
    if (0.0f < maxSpeed) {
        const float maxDelta = ::vu0::ps2_fmul(maxSpeed, timeScale);
        if (0.0f <= offset) {
            if (maxDelta < offset)
                offset = maxDelta;
        } else if (maxDelta < -offset) {
            offset = -maxDelta;
        }
    }
    return GAMEUTIL_get_increase_value(current, offset, mode);  // j 0x40204f90
}

// --- Direction vector angular difference ---

// Exact port of GAMEUTIL_get_difference_radi_pitch_dir (RETAIL MANAGER 0x402070D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40207040 -- the VU0 dot product into iosGetACosfExact
// UPGRADED: mods -- GAMEUTIL_get_difference_radi_pitch_dir is hookable
inline float GAMEUTIL_get_difference_radi_pitch_dir(const float* dir1, const float* dir2) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_radi_pitch_dir, dir1, dir2);
    return ::kernel::iosGetACosfExact(::vu0::dot3(::vu0::load(dir1), ::vu0::load(dir2)));
}

// Exact port of GAMEUTIL_get_difference_radi_yaw_dir (RETAIL MANAGER 0x40207098)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40207008 -- the VU0 dot product into iosGetACosfExact
// UPGRADED: mods -- GAMEUTIL_get_difference_radi_yaw_dir is hookable
inline float GAMEUTIL_get_difference_radi_yaw_dir(const float* dir1, const float* dir2) {
    AOM_MOD_HOOK(GAMEUTIL_get_difference_radi_yaw_dir, dir1, dir2);
    return ::kernel::iosGetACosfExact(::vu0::dot3(::vu0::load(dir1), ::vu0::load(dir2)));
}

// --- Turn limit interpolation ---

// --- Inside check (sphere proximity test) ---

// InsideCheckMethod: method[0] = type, method[4..7] = reference quaternion
// Type 0 = world space (direct), Type != 0 = local space (transform by quat first)
struct InsideCheckMethod {
    int32_t type = 0;       // +0x00: 0 = world, nonzero = local
    int32_t pad[3] = {};    // +0x04..+0x0c: padding
    float refQuat[4] = {};  // +0x10: reference quaternion for local transform
};

// Exact port of GAMEUTIL_set_inside_check_method (PREVIEW MANAGER 0x40207728):
// UPGRADED: mods -- GAMEUTIL_set_inside_check_method is hookable
inline void GAMEUTIL_set_inside_check_method(InsideCheckMethod& m, int type, const float* quat) {
    AOM_MOD_HOOK(GAMEUTIL_set_inside_check_method, m, type, quat);
    m.type = type;
    m.refQuat[0] = quat[0];
    m.refQuat[1] = quat[1];
    m.refQuat[2] = quat[2];
    m.refQuat[3] = quat[3];
}
