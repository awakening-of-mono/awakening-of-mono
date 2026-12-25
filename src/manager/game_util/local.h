// Exact port of GAMEUTIL_doit_position_filter (PREVIEW GAMECORE 0x401098C0)
// UPGRADED: mods -- GAMEUTIL_doit_position_filter is hookable
inline int32_t GAMEUTIL_doit_position_filter(float* filterCurrent, const float* newPos, int32_t resetFlag) {
    AOM_MOD_HOOK(GAMEUTIL_doit_position_filter, filterCurrent, newPos, resetFlag);
    ::gamecore::PositionFilter* const f = reinterpret_cast<::gamecore::PositionFilter*>(filterCurrent);
    if (resetFlag == 1) {
        f->previous[0] = f->current[0];
        f->previous[1] = f->current[1];
        f->previous[2] = f->current[2];
        f->previous[3] = f->current[3];
        f->current[0] = newPos[0];
        f->current[1] = newPos[1];
        f->current[2] = newPos[2];
        f->current[3] = newPos[3];
        f->moved = 1;
        return 1;
    }
    float dx = f->current[0] - newPos[0];
    float dy = f->current[1] - newPos[1];
    float dz = f->current[2] - newPos[2];
    float distSq = dx * dx + dy * dy + dz * dz;
    float threshold = f->threshold;
    if (distSq < threshold * threshold) {
        f->moved = 0;
        return 0;
    }
    f->previous[0] = f->current[0];
    f->previous[1] = f->current[1];
    f->previous[2] = f->current[2];
    f->previous[3] = f->current[3];
    f->moved = 1;
    f->current[0] = newPos[0];
    f->current[1] = newPos[1];
    f->current[2] = newPos[2];
    f->current[3] = newPos[3];
    return 1;
}

// Exact port of GAMEUTIL_reset_collision_info (PREVIEW GAMECORE 0x40109920)
// (preview
// UPGRADED: mods -- GAMEUTIL_reset_collision_info is hookable
inline void GAMEUTIL_reset_collision_info(int32_t* collisionInfo) {
    AOM_MOD_HOOK(GAMEUTIL_reset_collision_info, collisionInfo);
    GameUtilCollisionInfo* const work = reinterpret_cast<GameUtilCollisionInfo*>(collisionInfo);

    // 0x40109938 `sw zero,0(s0)` sits in the jal's delay slot, so the status word is cleared
    // before ConstructorCollisionDynamics runs.
    collisionInfo[0] = 0;

    ConstructorCollisionDynamics(reinterpret_cast<uint64_t*>(work->collisionDynamics));

    std::memcpy(work->position, ::ZeroPoint, 16);    // 40109948 lq / 40109954 sq a0,64(s0)
    std::memcpy(work->direction, ::ZeroVector, 16);  // 40109958 lq / 4010995c sq v0,80(s0)
}

// Exact port of GAMEUTIL_act_yaw_rot_region_check (PREVIEW MANAGER 0x40202AF8).
// UPGRADED: mods -- GAMEUTIL_act_yaw_rot_region_check is hookable
// UNRECOVERABLE: GPR and FP argument registers come from independent pools on the PS2 EABI, so
//   (a0,a1,a2,a3) and (f12,f13) can interleave any way in the source and assemble identically.
//   CHOSEN: GPRs first, floats last -- the order two of this function's own callees already use
//   (GAMEUTIL_is_yaw_dir_inside_of_region, GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir).  There
//   is no call site in the tree to constrain it.
inline int32_t GAMEUTIL_act_yaw_rot_region_check(float* outDir, const float* currentDir, const float* baseDir,
                                                 int32_t doSandwichCheck, float angle, float regionAngle) {
    AOM_MOD_HOOK(GAMEUTIL_act_yaw_rot_region_check, outDir, currentDir, baseDir, doSandwichCheck, angle, regionAngle);
    alignas(16) float savedDir[4];
    std::memcpy(savedDir, currentDir, 16);  // 40052b4c lq / 40052b54 sq

    const float kEps = 0x1.a36e2ep-14f;  // 0x38d1b717 == 1.0e-4f exactly
    const bool nearZero = (angle < 0.0f) ? (-angle <= kEps) : (angle <= kEps);

    bool rotated;
    if (nearZero) {
        std::memcpy(outDir, savedDir, 16);  // 40052b8c lq / 40052b98 sq
        rotated = false;                    // 40052b90
    } else {
        ::kernel::Mat4 rotMat;
        ::kernel::iosRotMatrixY(rotMat, angle);  // 40052ba0
        // iosApplyRotMatrix (KERNEL 0x4000C940) at 40052bb4, inlined per this family's
        // convention (see GAMEUTIL_act_yaw_rot): rows 0..2 only, w from hardware vf0.
        const float* M = &rotMat.m[0][0];
        const float x = savedDir[0], y = savedDir[1], z = savedDir[2], w = savedDir[3];
        outDir[0] = M[0] * x + M[4] * y + M[8] * z;
        outDir[1] = M[1] * x + M[5] * y + M[9] * z;
        outDir[2] = M[2] * x + M[6] * y + M[10] * z;
        outDir[3] = M[3] * x + M[7] * y + M[11] * z + w;
        rotated = true;  // 40052bb8
    }
    if (!rotated)
        return rotated;  // 40052bc0

    alignas(16) float boundary1[4];                           // sp+0x10
    alignas(16) float boundary2[4];                           // sp+0x20
    const int inside = GAMEUTIL_is_yaw_dir_inside_of_region(  // 40052be0
        reinterpret_cast<uint8_t*>(boundary1), reinterpret_cast<uint8_t*>(boundary2),
        reinterpret_cast<uint8_t*>(savedDir), reinterpret_cast<uint8_t*>(const_cast<float*>(baseDir)), regionAngle);

    if (inside == 1) {
        if (GAMEUTIL_is_yaw_dir_sandwich(boundary1, savedDir, outDir) == 1) {  // 40052bf8
            std::memcpy(outDir, boundary1, 16);                                // 40052c0c / 40052cdc
            return rotated;
        }
        if (GAMEUTIL_is_yaw_dir_sandwich(boundary2, savedDir, outDir) != 1) {  // 40052c14
            return rotated;                                                    // 40052c1c, no store
        }
        std::memcpy(outDir, boundary2, 16);  // 40052c28 / 40052cdc
        return rotated;
    }

    const float d1 = GAMEUTIL_get_difference_radi_yaw_dir(savedDir, boundary1);  // 40052c30
    const float d2 = GAMEUTIL_get_difference_radi_yaw_dir(savedDir, boundary2);  // 40052c40
    alignas(16) float chosen[4];                                                 // sp+0x30, the matrix slot reused
    std::memcpy(chosen, (d1 < d2) ? boundary1 : boundary2, 16);                  // 40052c48-58

    const int32_t rotDir = GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(nullptr, savedDir, chosen, 0.0f);
    if ((rotDir == 1 && angle < 0.0f) || (rotDir == -1 && 0.0f < angle)) {  // 40052c88 / 40052ca0
        std::memcpy(outDir, savedDir, 16);                                  // 40052c90 / 40052ca8 -> 40052cdc
        return 0;                                                           // 40052cb0
    }

    if (doSandwichCheck == 0)
        return rotated;                                                 // 40052cb8, no store
    if (GAMEUTIL_is_yaw_dir_sandwich(chosen, savedDir, outDir) != 1) {  // 40052cc4
        return rotated;                                                 // 40052cd0, no store
    }
    std::memcpy(outDir, chosen, 16);  // 40052cd8 / 40052cdc
    return rotated;                   // 40052ce0
}

// Exact port of GAMEUTIL_get_local_directionZ (RETAIL MANAGER 0x402040E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203FE8 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_local_directionZ is hookable
// Row 2 of the quaternion's matrix: 0x40204044..60 give (2(zx-wy), 2(zy+xw), 1-2(x^2+y^2), 0).
// The layout path has no null test: `lw v1,316(v0)` and `lq v0,0(v1)` read page 0 for a 0 class.
inline void GAMEUTIL_get_local_directionZ(float* outDir, int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_local_directionZ, outDir, obj);
    const float* q;
    ::manager::CharacterClass* cc = GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (cc != 0) {
        q = &cc->rootQuaternion[0];
    } else {
        ::manager::LayoutClass* layout =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        uint32_t qp = layout->quatPtr.addr;
        q = ::kernel::ps2mem::ps2ptr<const float>(qp);
    }
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    outDir[0] = (z * x - w * y) * 2.0f;
    outDir[1] = (z * y + x * w) * 2.0f;
    outDir[2] = ((0.0f - x * x) - y * y) * 2.0f + 1.0f;
    outDir[3] = 0.0f;
}

inline float GetRateInOutEllipticalSphereVolume(const float* matrix, const float* point, const float* innerRadii,
                                                const float* outerRadii);
inline float GetRateInOutCubeVolume(const float* matrix, const float* point, const float* innerRadii,
                                    const float* outerRadii);

// Exact port of GAMEUTIL_is_inside_of_region_ratio (PREVIEW MANAGER 0x40204558)
// UPGRADED: mods -- GAMEUTIL_is_inside_of_region_ratio is hookable
//
// UNRECOVERABLE: the INTERLEAVING of the parameter list.  The PS2 EABI draws GPR (a0 type,
// a1/a2/a3 pointers) and FPR (f12..f17) argument registers from independent pools, so every
// ordering that keeps the GPRs in a0..a3 order and the floats in f12..f17 order compiles to
// byte-identical PS2 code; the binary cannot decide between them.  CHOSEN, as a choice: the
// four GPRs first, then the six floats.  Tie-breaker -- it is the spelling the sibling region
// test IsInsideOfRegion (0x402AFD00, geometry/geometry_pointer/region_volume.h) already uses
// for the identical a0=type / a1=testPos / a2=center / a3=quat assignment, and the one the
// GAMEUTIL_add_local_offset_root_position call two statements above this function's only
// caller (GAMECORE computeClampedLookAtDistance 0x401C4438) already uses.
//
// regionType 2 and every value above 3 reach a MIPS `break` (0x40054698 / 0x400546F0).
inline float GAMEUTIL_is_inside_of_region_ratio(int32_t regionType, const float* testPos, const float* center,
                                                const float* quat, float innerX, float innerY, float innerZ,
                                                float outerX, float outerY, float outerZ) {
    AOM_MOD_HOOK(GAMEUTIL_is_inside_of_region_ratio, regionType, testPos, center, quat, innerX, innerY, innerZ, outerX,
                 outerY, outerZ);
    if (regionType == 0) {
        const float dx = testPos[0] - center[0];
        const float dy = testPos[1] - center[1];
        const float dz = testPos[2] - center[2];
        return 1.0f - GAMEUTIL_get_dist_ratio(vu0::vsqrt(dx * dx + dy * dy + dz * dz), innerX, outerX);
    }

    const float qx = quat[0], qy = quat[1], qz = quat[2], qw = quat[3];
    const float x2 = qx + qx, y2 = qy + qy, z2 = qz + qz;
    const float xx = qx * x2, yy = qy * y2, zz = qz * z2;
    const float xy = qx * y2, xz = qz * x2, yz = qy * z2;
    const float wx = x2 * qw, wy = y2 * qw, wz = z2 * qw;

    const float m[16] = {
        1.0f - (zz + yy), xy - wz, xz + wy,          0.0f, xy + wz,   1.0f - (xx + zz), yz - wx,   0.0f,
        xz - wy,          yz + wx, 1.0f - (yy + xx), 0.0f, center[0], center[1],        center[2], 1.0f,
    };
    const float inner[4] = {innerX, innerY, innerZ, 1.0f};
    const float outer[4] = {outerX, outerY, outerZ, 1.0f};

    if (regionType == 1) {
        return GetRateInOutEllipticalSphereVolume(m, testPos, inner, outer);
    }
    if (regionType == 2) {
        std::abort();
    }
    if (regionType == 3) {
        return GetRateInOutCubeVolume(m, testPos, inner, outer);
    }
    std::abort();
}

// Exact port of GAMEUTIL_get_move_radi_yaw_dir (PREVIEW MANAGER 0x40207080):
// UPGRADED: mods -- GAMEUTIL_get_move_radi_yaw_dir is hookable
inline float GAMEUTIL_get_move_radi_yaw_dir(const float* dir1, const float* dir2) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_radi_yaw_dir, dir1, dir2);
    const int32_t side =
        GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(nullptr, dir1, dir2, 0.0f);  // jal 0x40203428 400570ac
    if (side == 1) {
        const float dot = dir1[0] * dir2[0] + dir1[1] * dir2[1] + dir1[2] * dir2[2];
        return ::kernel::iosGetACosfExact(dot);  // jal 400570e8
    }
    if (side == -1) {
        const float dot = dir1[0] * dir2[0] + dir1[1] * dir2[1] + dir1[2] * dir2[2];
        return -::kernel::iosGetACosfExact(dot);  // jal 40057124, neg.s 4005712c
    }
    return 0.0f;  // mtc1 zero,f20 40057088
}

// Exact port of GAMEUTIL_get_move_radi_pitch_dir (RETAIL MANAGER 0x402071D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40207148 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_get_move_radi_pitch_dir is hookable
inline float GAMEUTIL_get_move_radi_pitch_dir(const float* dir1, const float* dir2) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_radi_pitch_dir, dir1, dir2);
    // f13/f14 are built by lui/ori + mtc1 at 402071dc..e4 and 40207204..0c: +/-0x3FBDE44E,
    // i.e. +/-85 degrees in radians, the pitch clamp the twin solver takes in f13/f14.
    const int32_t side = GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir(nullptr, dir1, dir2, 0, 0.0f, 0x1.7bc89cp+0f,
                                                                        -0x1.7bc89cp+0f);  // 40207220
    if (side == 1) {
        const float dot = dir1[0] * dir2[0] + dir1[1] * dir2[1] + dir1[2] * dir2[2];
        return ::kernel::iosGetACosfExact(dot);  // jal 400571cc
    }
    if (side == -1) {
        const float dot = dir1[0] * dir2[0] + dir1[1] * dir2[1] + dir1[2] * dir2[2];
        return -::kernel::iosGetACosfExact(dot);  // jal 4005720c, neg.s 40057214
    }
    return 0.0f;  // mtc1 zero,f20 40057160
}

// Exact port of GAMEUTIL_is_reach_aim_yaw_dir (PREVIEW MANAGER 0x40207368):
// UPGRADED: mods -- GAMEUTIL_is_reach_aim_yaw_dir is hookable
inline int32_t GAMEUTIL_is_reach_aim_yaw_dir(float* outDir, const float* upAxis, const float* currentDir,
                                             const float* aimDir) {
    AOM_MOD_HOOK(GAMEUTIL_is_reach_aim_yaw_dir, outDir, upAxis, currentDir, aimDir);
    float crossUpAim = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(upAxis), ::vu0::load(aimDir)), ::vu0::load(aimDir),
                                      ::vu0::load(upAxis))
                           .y;
    float crossUpCur = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(upAxis), ::vu0::load(currentDir)),
                                      ::vu0::load(currentDir), ::vu0::load(upAxis))
                           .y;
    bool reached = false;
    if (::vu0::ps2_fmul(crossUpAim, crossUpCur) > 0.0f) {
        float crossAimCur = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(aimDir), ::vu0::load(currentDir)),
                                           ::vu0::load(currentDir), ::vu0::load(aimDir))
                                .y;
        reached = (::vu0::ps2_fmul(crossUpCur, crossAimCur) > 0.0f);
    }
    if (reached) {
        if (outDir)
            std::memcpy(outDir, aimDir, 16);
        return 1;
    }
    if (outDir)
        std::memcpy(outDir, currentDir, 16);
    return 0;
}

// Exact port of GAMEUTIL_is_reach_aim_pitch_dir (PREVIEW MANAGER 0x40207438):
// UPGRADED: mods -- GAMEUTIL_is_reach_aim_pitch_dir is hookable
inline int32_t GAMEUTIL_is_reach_aim_pitch_dir(float* outDir, const float* rightAxis, const float* currentDir,
                                               const float* aimDir) {
    AOM_MOD_HOOK(GAMEUTIL_is_reach_aim_pitch_dir, outDir, rightAxis, currentDir, aimDir);
    const float aimP[4] = {aimDir[1], 0.0f, aimDir[2], 0.0f};          // sp+0
    const float rightP[4] = {rightAxis[1], 0.0f, rightAxis[2], 0.0f};  // sp+16
    const float curP[4] = {currentDir[1], 0.0f, currentDir[2], 0.0f};  // sp+32
    float crossRightAim =
        ::vu0::vopmsub(::vu0::vopmula(::vu0::load(rightP), ::vu0::load(aimP)), ::vu0::load(aimP), ::vu0::load(rightP))
            .y;
    float crossRightCur =
        ::vu0::vopmsub(::vu0::vopmula(::vu0::load(rightP), ::vu0::load(curP)), ::vu0::load(curP), ::vu0::load(rightP))
            .y;
    bool reached = false;
    if (::vu0::ps2_fmul(crossRightAim, crossRightCur) > 0.0f) {
        float crossAimCur =
            ::vu0::vopmsub(::vu0::vopmula(::vu0::load(aimP), ::vu0::load(curP)), ::vu0::load(curP), ::vu0::load(aimP))
                .y;
        reached = (::vu0::ps2_fmul(crossRightCur, crossAimCur) > 0.0f);
    }
    if (reached) {
        if (outDir)
            std::memcpy(outDir, aimDir, 16);
        return 1;
    }
    if (outDir)
        std::memcpy(outDir, currentDir, 16);
    return 0;
}

// Exact port of GAMEUTIL_near_to_aim_yaw_dir (PREVIEW MANAGER 0x40207598)
// UPGRADED: mods -- GAMEUTIL_near_to_aim_yaw_dir is hookable
// UNRECOVERABLE: the ORDER of the four GPR arguments and the one FP argument in this C
//   signature. All of a0/a1/a2/a3 and f12 are read, but PS2 EABI draws GPR and FP argument
//   registers from independent pools, so every interleaving of those five compiles to
//   byte-identical PS2 code. CHOICE (not a derived fact): the four register arguments in
//   a0..a3 order, then the float. Tie-breaker: it is the order the callee's own declaration
//   already uses (game_util/extend.h:260), and the host pools are NOT independent.
// f12 is never written anywhere in 0x40057598..0x40057698, so it is an INCOMING argument
//   forwarded untouched into the callee's `yaw` slot -- not a constant this body chooses.
inline int32_t GAMEUTIL_near_to_aim_yaw_dir(float* currentDir, int32_t p2, const float* targetDir, const float* aimDir,
                                            float yaw) {
    AOM_MOD_HOOK(GAMEUTIL_near_to_aim_yaw_dir, currentDir, p2, targetDir, aimDir, yaw);
    float savedDir[4] = {targetDir[0], targetDir[1], targetDir[2], targetDir[3]};
    int32_t rotResult =
        GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(currentDir, savedDir, aimDir, yaw);  // jal 0x40203428
    if (p2 != 0)
        *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(p2)) = rotResult;
    // The callee rotates through its a0, which IS this currentDir, so the three crosses use
    // the PRE-rotation copy in savedDir together with the POST-rotation currentDir.
    float crossCurAim = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(savedDir), ::vu0::load(aimDir)), ::vu0::load(aimDir),
                                       ::vu0::load(savedDir))
                            .y;
    float crossCurTgt = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(savedDir), ::vu0::load(currentDir)),
                                       ::vu0::load(currentDir), ::vu0::load(savedDir))
                            .y;
    bool reached = false;
    if (::vu0::ps2_fmul(crossCurAim, crossCurTgt) > 0.0f) {
        float crossAimTgt = ::vu0::vopmsub(::vu0::vopmula(::vu0::load(aimDir), ::vu0::load(currentDir)),
                                           ::vu0::load(currentDir), ::vu0::load(aimDir))
                                .y;
        reached = (::vu0::ps2_fmul(crossCurTgt, crossAimTgt) > 0.0f);
    }
    if (reached && currentDir != nullptr) {
        std::memcpy(currentDir, aimDir, 16);
    }
    return reached ? 1 : 0;
}

// Exact port of malloc_from_fast_get_partition (PREVIEW MANAGER 0x40207AF0)
// UPGRADED: mods -- malloc_from_fast_get_partition is hookable
inline void* malloc_from_fast_get_partition(int32_t size, int32_t a1 /*a1, never read*/, int32_t fallback) {
    AOM_MOD_HOOK(malloc_from_fast_get_partition, size, a1, fallback);
    // 40207af0/af8: fast-get partition handle
    int32_t fastPartition = ::fastGetMallocPartition();
    void* result = nullptr;    // 40207afc daddu a3,zero,zero
    if (fastPartition != 0) {  // 40207b1c beq v1,zero
        result = ::kernel::iosMallocAlignNoCheck(fastPartition, static_cast<size_t>(size), 0x10);
    }
    if (result == nullptr && fallback == 1) {
        result = ::kernel::iosMallocAlign(static_cast<int32_t>(::kernel::rootPtn), static_cast<size_t>(size), 0x10);
    }
    return result;  // 40207b60 daddu v0,a3,zero
}

// Exact port of GAMEUTIL_divide_yaw_pitch_dir (PREVIEW MANAGER 0x40206720):
// UPGRADED: mods -- GAMEUTIL_divide_yaw_pitch_dir is hookable
inline int32_t GAMEUTIL_divide_yaw_pitch_dir(float* outYaw, float* outPitch, const float* dir) {
    AOM_MOD_HOOK(GAMEUTIL_divide_yaw_pitch_dir, outYaw, outPitch, dir);
    if (!dir)
        return 0;
    float y = dir[1];
    if (y < -0.9998f || y > 0.9998f) {
        // Gimbal lock: set both to identity
        if (outYaw) {
            outYaw[0] = 0;
            outYaw[1] = 0;
            outYaw[2] = 1;
            outYaw[3] = 0;
        }
        if (outPitch) {
            outPitch[0] = 0;
            outPitch[1] = 0;
            outPitch[2] = 1;
            outPitch[3] = 0;
        }
        return 0;
    }
    // Normalize XZ plane direction
    float xz[4] = {dir[0], 0.0f, dir[2], dir[3]};
    float lenSq = xz[0] * xz[0] + xz[2] * xz[2];
    float invLen = vu0::vrsqrt(1.0f, lenSq);
    xz[0] *= invLen;
    xz[2] *= invLen;
    if (outYaw)
        std::memcpy(outYaw, xz, 16);
    if (outPitch) {
        outPitch[0] = 0;
        outPitch[1] = dir[1];
        // Dot product: dir · normalized_xz
        float dot = dir[0] * xz[0] + dir[1] * xz[1] + dir[2] * xz[2];
        outPitch[2] = dot;
        outPitch[3] = 0;
    }
    return 1;
}

// Exact port of GAMEUTIL_get_spring_interpolate_value3D_extend (PREVIEW MANAGER 0x40207C98)
// UPGRADED: mods -- GAMEUTIL_get_spring_interpolate_value3D_extend is hookable
inline void GAMEUTIL_get_spring_interpolate_value3D_extend(float* out, float* current, const float* target,
                                                           const int* modeArr, float springK, float springRange,
                                                           float threshold, float K) {
    AOM_MOD_HOOK(GAMEUTIL_get_spring_interpolate_value3D_extend, out, current, target, modeArr, springK, springRange,
                 threshold, K);
    // diff[k] = target[k] - current[k] (per axis; mode==1 -> yaw arc) — 0x40057cf4..d2c
    float diff[3];
    for (int k = 0; k < 3; k++) {
        diff[k] = GAMEUTIL_get_difference_value(current[k], target[k], modeArr[k]);
    }

    // dist = |diff| — VU0 vsub(ZeroVector)/vmul/dot/vsqrt at 0x40057d48..d78.
    const ::vu0::vec4f dv = ::vu0::vsub(::vu0::vec4f{diff[0], diff[1], diff[2], 0.0f}, ::vu0::vec4f{});
    float dist = ::vu0::vsqrt(::vu0::dot3(dv, dv));  // 0x40207d6c vsqrt Q,vf7w

    float displacement[3] = {0.0f, 0.0f, 0.0f};

    // is_nearly_equal_zero(dist, threshold): within tolerance -> zero step (0x40057d80..d88, BNEL).
    if (GAMEUTIL_is_nearly_equal_zero(dist, threshold) == 0) {
        // negErr = 0 - dist; accum starts 0 (0x40057d90..dbc).
        float negErr = -dist;
        float accum = 0.0f;

        // Second tolerance gate on the negated error (0x40057dc0..dcc).
        if (GAMEUTIL_is_nearly_equal_zero(negErr, threshold) == 0) {
            // step = -negErr = dist; savedErr captured before the springK scale (0x40057dd4..de4).
            float step = -negErr;   // f12
            float savedErr = step;  // f2

            // if (springK >= 0) step *= springK*K (0x40057ddc..dec).
            if (0.0f <= springK) {
                step = step * (springK * K);
            }

            // absStep = |step| (0x40057df0..dfc).
            float absStep = (step < 0.0f) ? -step : step;

            // Overshoot decision (0x40057e00..e5c).
            bool applyDirect;
            if (negErr < 0.0f) {  // dist > 0
                applyDirect = !(savedErr < absStep);
            } else {  // dist == 0
                applyDirect = !(negErr < absStep);
            }

            if (applyDirect) {
                accum = accum + step;  // 0x40057e1c / e28
            } else {
                if (step == 0.0f) {  // 0x40057e30..e38 (BC1TL)
                    accum = accum + step;
                } else {
                    float ratio = ::vu0::ps2_div(negErr, step);  // 0x40057e44
                    if (ratio < 0.0f)
                        ratio = -ratio;    // 0x40057e48..e50 (BC1TL)
                    step = step * ratio;   // 0x40057e54
                    accum = accum + step;  // 0x40057e5c
                }
            }
        }

        // Range clamp, only when springRange > 0 (0x40057e60..ea0, BC1TL upper/lower).
        if (0.0f < springRange) {
            float limit = springRange * K;
            if (0.0f <= accum) {
                if (limit < accum)
                    accum = limit;
            } else {
                float mag = -accum;
                if (limit < mag)
                    accum = -limit;
            }
        }

        // displacement = diff * (accum / dist) — VU0 vmulbc at 0x40057ea8..ebc.
        float frac = ::vu0::ps2_div(accum, dist);
        displacement[0] = diff[0] * frac;
        displacement[1] = diff[1] * frac;
        displacement[2] = diff[2] * frac;
    }

    // out[k] = get_increase_value(current[k], displacement[k], mode[k]) (0x40057ecc..f04).
    for (int k = 0; k < 3; k++) {
        out[k] = GAMEUTIL_get_increase_value(current[k], displacement[k], modeArr[k]);
    }
    // out[3] = current[3] (0x40057f0c..f14).
    out[3] = current[3];
}

// Exact port of get_fast_get_malloc_partition (PREVIEW MANAGER 0x40207A48)
// UPGRADED: mods -- get_fast_get_malloc_partition is hookable
inline int32_t get_fast_get_malloc_partition() {
    AOM_MOD_HOOK(get_fast_get_malloc_partition);
    return ::fastGetMallocPartition();
}

int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

// Exact port of getPartitionByName (PREVIEW MANAGER 0x40207C00)
// UPGRADED: mods -- getPartitionByName is hookable
inline uint32_t getPartitionByName(const char* name) {
    AOM_MOD_HOOK(getPartitionByName, name);
    // Load partition config pointer from global at 0x40309db4
    int32_t configBaseI = reinterpret_cast<int32_t&>(managerPartitionConf());
    uint32_t* configBase = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(configBaseI));
    if (configBaseI == 0) {
        return ::kernel::rootPtn;  // &rootPtn (0x40057c74/78 — see the note above)
    }

    int count = static_cast<int>(
        reinterpret_cast<const ::kernel::SheetHeader*>(static_cast<std::uintptr_t>(configBaseI))->count);
    if (count < 2) {
        return ::kernel::rootPtn;  // only 1 entry, return &rootPtn (see the note above)
    }

    // Search partition entries (starting at index 1, skip first)
    const ::manager::PartitionConf* entries =
        ::kernel::ps2mem::ps2ptr<const ::manager::PartitionConf>(static_cast<std::uint32_t>(  // 40057c30 lw s0,16(a0)
            reinterpret_cast<const ::kernel::SheetHeader*>(configBase)->dataAdrs));
    for (int i = 1; i < count; ++i) {
        const ::manager::PartitionConf* entry = entries + i;
        const char* entryName = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(entry->name));

        if (::manager::strcmp(entryName, name) == 0) {
            return static_cast<uint32_t>(entry->partition);
        }
    }

    // Not found, return &rootPtn (see the note above)
    return ::kernel::rootPtn;
}

// Exact port of entrymanager (PREVIEW MANAGER 0x40207B78):
// UPGRADED: mods -- entrymanager is hookable
inline void entrymanager() {
    AOM_MOD_HOOK(entrymanager);
    // Empty: jr ra; nop
}

// Exact port of constructor_double_spring_interp_cntrl (PREVIEW MANAGER 0x402091D0)
// UPGRADED: mods -- constructor_double_spring_interp_cntrl is hookable
inline void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl) {
    AOM_MOD_HOOK(constructor_double_spring_interp_cntrl, epsilon, ctrl);
    ctrl[5] = 0.0f;  // 400591f4 sw zero,20(s0)
    ctrl[7] = 0.0f;  // 40059200 sw zero,28(s0)
    ctrl[6] = 0.0f;  // 40059210 sw zero,24(s0)  -- the jal's delay slot, so it lands first

    set_param_double_spring_interp_common(2.0f, -1.0f, 1.0f, -1.0f, ctrl);

    ctrl[4] = epsilon;  // 40059214 swc1 f20,16(s0)  (f20 = the incoming f12)
}

// Exact port of constructor_aim_angle_interp_cntrl (RETAIL MANAGER 0x402095B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40209528 -- the angle word is 0x3FC90FDA, not 0x3FC90FD9
// UPGRADED: mods -- constructor_aim_angle_interp_cntrl is hookable
inline void constructor_aim_angle_interp_cntrl(int32_t* ctrl, int32_t param2) {
    AOM_MOD_HOOK(constructor_aim_angle_interp_cntrl, ctrl, param2);
    ctrl[0] = param2;
    ctrl[1] = 0x40800000;  // 4.0f
    ctrl[2] = 0x3FC90FDA;  // PI/2
    ctrl[3] = 0;
}

// Exact port of initmanagerPartitionConf (PREVIEW MANAGER 0x40207B80)
// UPGRADED: mods -- initmanagerPartitionConf is hookable
inline void initmanagerPartitionConf(int32_t config) {
    AOM_MOD_HOOK(initmanagerPartitionConf, config);
    const uint32_t cfg = static_cast<uint32_t>(config);
    const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(cfg);
    uint32_t entry = sheet->dataAdrs;                             // 40207bac
    reinterpret_cast<int32_t&>(managerPartitionConf()) = config;  // 40207bb0
    ::kernel::ps2mem::ps2ptr<::manager::PartitionConf>(entry)->partition =
        static_cast<int32_t>(::kernel::rootPtn);                           // 40207bb8 (delay slot)
    for (int32_t i = 1; i < static_cast<int32_t>(sheet->count); ++i) {     // 40207bd4 re-reads the count
        entry += static_cast<uint32_t>(sizeof(::manager::PartitionConf));  // 40207be0 (bne delay slot)
        ::manager::PartitionConf* const row = ::kernel::ps2mem::ps2ptr<::manager::PartitionConf>(entry);
        row->partition = static_cast<int32_t>(::kernel::iosCreatePartition(  // 40207bc8
            ::kernel::rootPtn, static_cast<size_t>(row->size)));
    }
}

// Exact port of setDefaultMenuControlButton (RETAIL MANAGER 0x402994C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F3E8 -- the default is MenuControlButtonContext_control_europe
// UPGRADED: mods -- setDefaultMenuControlButton is hookable
// The source is a data import (HI16/LO16, sym.sect 0) exported by the root segment's
// SH_MenuControlButtonContextDEFAULT module; the destination is .data 0x40320328.  a0 is never read.
inline void setDefaultMenuControlButton() {
    AOM_MOD_HOOK(setDefaultMenuControlButton);
    menuControlButtonMap() =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MenuControlButtonContext_control_europe"));
}

// Exact port of GAMEUTIL_add_local_offset_root_position (RETAIL MANAGER 0x402042E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402041E0 -- the quaternion (class +0x470) is fetched once for all three rows
// UPGRADED: mods -- GAMEUTIL_add_local_offset_root_position is hookable
inline void GAMEUTIL_add_local_offset_root_position(uint8_t* obj, uint8_t* param2, float offsetX, float offsetY,
                                                    float offsetZ) {
    AOM_MOD_HOOK(GAMEUTIL_add_local_offset_root_position, obj, param2, offsetX, offsetY, offsetZ);
    using namespace vu0;

    // 0x40054214/18/1c swc1 f12/f13/f14,0/4/8(sp) ; 0x40054224 sw zero,12(sp)
    const vec4f inputVec = {offsetX, offsetY, offsetZ, 0.0f};

    const int32_t objHandle = static_cast<int32_t>(reinterpret_cast<uintptr_t>(param2));

    // 0x40054220..48: the quaternion is fetched once into sp+64 (s1); each basis row re-reads it.
    alignas(16) float quat[4];
    {
        const uint32_t charClass = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));
        uint32_t src;
        if (charClass != 0) {  // 0x40054228 beq v0,zero,<layout path>
            src = charClass + static_cast<int>(offsetof(::manager::CharacterClass, rootQuaternion));
        } else {
            ::manager::LayoutClass* const layoutClass = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // 0x40054238
            src = layoutClass->quatPtr.addr;                                                 // 0x40054240 lw v1,316(v0)
        }
        std::memcpy(quat, ::kernel::ps2mem::ps2ptr<const uint8_t>(src), 16);  // 0x40054248 sq v0,0(s1)
    }

    // === X basis (row 0) — 0x4005424c-0x4005428c, stored to s4 = sp+0x10 ===================
    alignas(16) float axisX[4];
    {
        vec4f vf4 = load(quat);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vec4f vf8 = vmul(vf6, vf4);
        vf6.x = ::vu0::ps2_fsub(vf7.x, vf7.z);    // 0x40054264 4b073986 vsubbc.x.z vf6,vf7,vf7
        vf6.y = ::vu0::ps2_fadd(VF00.y, vf6.x);   // 0x40054268 4a860180 vaddbc.y.x vf6,vf0,vf6
        vf6.x = ::vu0::ps2_fsub(VF00.x, vf5.y);   // 0x4005426c 4b050185 vsubbc.x.y vf6,vf0,vf5
        vf6.x = ::vu0::ps2_fsub(vf6.x, vf5.z);    // 0x40054270 4b053186 vsubbc.x.z vf6,vf6,vf5
        vf6.z = ::vu0::ps2_fadd(vf8.z, vf8.w);    // 0x40054274 4a484183 vaddbc.z.w vf6,vf8,vf8
        vf6.w = ::vu0::ps2_fsub(vf6.w, vf6.w);    // 0x40054278 4a2631ac vsub.w vf6,vf6,vf6
        vf6.w = ::vu0::ps2_fsub(VF00.w, VF00.w);  // 0x4005427c 4a2001ac vsub.w vf6,vf0,vf0
        vf5.w = ::vu0::ps2_fadd(VF00.w, VF00.w);  // 0x40054280 4a200168 vadd.w vf5,vf0,vf0 -> 2.0f
        vf6.x = ::vu0::ps2_fmul(vf6.x, vf5.w);    // 0x40054284 4bc5319b vmulbc.xyz.w vf6,vf6,vf5
        vf6.y = ::vu0::ps2_fmul(vf6.y, vf5.w);
        vf6.z = ::vu0::ps2_fmul(vf6.z, vf5.w);
        vf6.x = ::vu0::ps2_fadd(vf6.x, VF00.w);  // 0x40054288 4b003183 vaddbc.x.w vf6,vf6,vf0
        store(axisX, vf6);                       // 0x4005428c sqc2 vf6,0(s4)
    }

    // === Y basis (row 1) — 0x400542c4-0x400542f8, stored to s3 = sp+0x20 ===================
    // This block has NO second vmr32 and NO vf8: only vf5, vmr32(vf4) and vf7 are computed.
    alignas(16) float axisY[4];
    {
        vec4f vf4 = load(quat);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6.z = ::vu0::ps2_fadd(VF00.z, vf7.y);   // 0x400542d4 4a470181 vaddbc.z.y vf6,vf0,vf7
        vf6.z = ::vu0::ps2_fsub(vf6.z, vf7.w);    // 0x400542d8 4a473187 vsubbc.z.w vf6,vf6,vf7
        vf6.y = ::vu0::ps2_fsub(VF00.y, vf5.x);   // 0x400542dc 4a850184 vsubbc.y.x vf6,vf0,vf5
        vf6.y = ::vu0::ps2_fsub(vf6.y, vf5.z);    // 0x400542e0 4a853186 vsubbc.y.z vf6,vf6,vf5
        vf6.x = ::vu0::ps2_fadd(vf7.x, vf7.z);    // 0x400542e4 4b073982 vaddbc.x.z vf6,vf7,vf7
        vf6.w = ::vu0::ps2_fsub(VF00.w, VF00.w);  // 0x400542e8 4a2001ac vsub.w vf6,vf0,vf0
        vf5.w = ::vu0::ps2_fadd(VF00.w, VF00.w);  // 0x400542ec 4a200168 vadd.w vf5,vf0,vf0 -> 2.0f
        vf6.x = ::vu0::ps2_fmul(vf6.x, vf5.w);    // 0x400542f0 4bc5319b vmulbc.xyz.w vf6,vf6,vf5
        vf6.y = ::vu0::ps2_fmul(vf6.y, vf5.w);
        vf6.z = ::vu0::ps2_fmul(vf6.z, vf5.w);
        vf6.y = ::vu0::ps2_fadd(vf6.y, VF00.w);  // 0x400542f4 4a803183 vaddbc.y.w vf6,vf6,vf0
        store(axisY, vf6);                       // 0x400542f8 sqc2 vf6,0(s3)
    }

    // === Z basis (row 2) — 0x40054334-0x4005436c, stored to s2 = sp+0x30 ===================
    alignas(16) float axisZ[4];
    {
        vec4f vf4 = load(quat);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vec4f vf8 = vmul(vf6, vf4);
        vf6.z = ::vu0::ps2_fsub(VF00.z, vf5.x);   // 0x4005434c 4a450184 vsubbc.z.x vf6,vf0,vf5
        vf6.z = ::vu0::ps2_fsub(vf6.z, vf5.y);    // 0x40054350 4a453185 vsubbc.z.y vf6,vf6,vf5
        vf6.y = ::vu0::ps2_fadd(vf7.y, vf7.w);    // 0x40054354 4a873983 vaddbc.y.w vf6,vf7,vf7
        vf6.x = ::vu0::ps2_fsub(vf8.x, vf8.y);    // 0x40054358 4b084185 vsubbc.x.y vf6,vf8,vf8
        vf6.w = ::vu0::ps2_fsub(VF00.w, VF00.w);  // 0x4005435c 4a2001ac vsub.w vf6,vf0,vf0
        vf5.w = ::vu0::ps2_fadd(VF00.w, VF00.w);  // 0x40054360 4a200168 vadd.w vf5,vf0,vf0 -> 2.0f
        vf6.x = ::vu0::ps2_fmul(vf6.x, vf5.w);    // 0x40054364 4bc5319b vmulbc.xyz.w vf6,vf6,vf5
        vf6.y = ::vu0::ps2_fmul(vf6.y, vf5.w);
        vf6.z = ::vu0::ps2_fmul(vf6.z, vf5.w);
        vf6.z = ::vu0::ps2_fadd(vf6.z, VF00.w);  // 0x40054368 4a403183 vaddbc.z.w vf6,vf6,vf0
        store(axisZ, vf6);                       // 0x4005436c sqc2 vf6,0(s2)
    }

    ::manager::LayoutClass* const layoutClassF =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // 0x40054370
    const uint32_t posPtr = layoutClassF->posPtr.addr;                               // 0x4005437c lw a1,308(v0)
    GAMEUTIL_get_offset_position_by_option_space(                                    // 0x40054390 jal 0x40204080
        reinterpret_cast<float*>(obj), ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(posPtr)),
        reinterpret_cast<const float*>(&inputVec),
        1,  // 0x4005438c addiu a3,zero,1
        axisX, axisY, axisZ);
}

}  // namespace manager

#include "../asset/sheet_fs.h"
#include "../character/character_obj.h"
#include "../collision/clip_finder.h"
#include "../debug/debug_camera_and_ray.h"
#include "../geometry/geometry_pointer.h"
#include "../model/model.h"
#include "../root_dynamics/root_dynamics_motion.h"
#include "../camera/clip_screen.h"
#include "../render/gl_state.h"
#include "../audio/adpcm_channel_control.h"
#include "../character/chara_ctrl_messages.h"
#include <cstdint>
#include "../collision/collision_db.h"
#include "../animation/neck_turn.h"
#include "../nico/get_script_lws_orient_definfo.h"
#include "../lighting/game_light.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../debug/excel_auto_mod_file.h"
#include "../effects/boss_effect.h"
#include "../render/screen_overlay_draw.h"
#include "../render/bg_color_lock.h"
#include "../render/fog_target_params.h"
#include "../render/camera_blur_params.h"
#include "../render/kprintf_context.h"
#include "../render/screen_effects_includes.h"
#include "../render/zfog.h"
#include "../animation/pqs_anim_frame.h"
#include <cstdint>
#include "../motion/motion_includes.h"
#include "../animation/get_size_gaze_ik_work.h"
#include "../root_dynamics/root_fitting_ik_switch_accessors.h"
#include "../root_dynamics/root_dynamics_mode_handlers.h"
#include "../root_dynamics/reset_expression_local_height_diff.h"
#include "../lighting/fog_col_man.h"
#include "../geometry/get_layout_root_matrix.h"
#include "../lighting/light_col_man.h"
#include "../lighting/ambient_distant_light.h"
#include "../geometry/script_layout.h"
#include "../geometry/sort_list.h"
#include "../model/sub_link_obj.h"
#include "../collision/col_multi_dep_vtx_info_vertex_normal.h"
#include "../collision/obj_filter.h"
#include "../particle/particle_effect.h"
#include "../effects/wind_includes.h"
#include "../camera/camera_region.h"
#include "../camera/camera_vibration_sequence.h"
#include "../ai/point_data.h"
#include "../lighting/light_param.h"
#include "../demo/lws_demo_orient_manager_obj.h"
#include "../render/obj_resource_includes.h"
#include "../collision/flush_request_view_interval_clip.h"
#include "../model/init_load_obj_edit_work.h"
#include "../asset/load_cd_files.h"
#include "../particle/npe_file_load.h"
#include "../save/memory_card.h"
#include "../model/mesh_includes.h"
#include "../model/model_init_dispatch.h"
#include "../demo/demo_motion_orient.h"
#include "../demo/child_group_manager_obj.h"
#include "../audio/pcm_output_clear.h"
#include "../animation/get_turn_limit_interp.h"
#include "../video/sce_mpeg_decoder_api.h"
#include "../video/sce_mpeg_demux_pss.h"
#include "../audio/se_bd_file.h"
#include "../nico/exec_script.h"
#include "../geometry/update_layout_geo.h"
#include "../video/movie_init.h"
#include "../input/pad_history.h"
#include "../render/particle_sprite_includes.h"
#include "../video/play_pss.h"
#include "../sprite/sprite_draw_uv_st.h"
#include "../tex/tex_object.h"
#include "../tex/tex_trans.h"
#include "../tex/tex_scale_clut.h"
#include "../camera/update_geo_cam_vib_light_trigger.h"

#include "../../gamecore/horse/horse_common.h"
#include "../animation/animation.h"
#include "../asset/sheet_fs_init.h"
#include "../character/character_class.h"
#include "../collision/collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "../motion/motion_includes.h"
#include "../render/particle_sprite_includes.h"
#include "../window/window.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
// === end transitional wrapper ===
