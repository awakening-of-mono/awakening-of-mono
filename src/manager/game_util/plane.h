// Exact port of GetLayoutDispObjNum (PREVIEW MANAGER 0x4026f130):
extern void* GetLayoutDispObjGroup();  // 0x4027e110

inline int countLayoutDispObjs() {
    int count = 0;
    int32_t lastItem = 0;

    int32_t group = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutDispObjGroup()));
    int32_t item = ::kernel::isysGroupForFirst(group);

    while (item != 0) {
        lastItem = item;  // 400bf16c lw s0,0(v0) (delay slot): folded into the host iterator
        item = ::kernel::isysGroupForNext(item);
        count++;
    }

    if (lastItem != 0) {
        ::kernel::isysGroupForExit(lastItem);
    }

    return count;
}

// Exact port of SetScriptLwsOrientObjDefaultScriptFunc (PREVIEW MANAGER 0x4028ADF0)
// UPGRADED: mods -- SetScriptLwsOrientObjDefaultScriptFunc is hookable
//   4028adf0 lui v0,0x4031 / 4028adf4 jr ra / 4028adf8 sw a0,2324(v0) -> 0x40310914.
//   0x40320324 was the RETAIL cell.
inline void SetScriptLwsOrientObjDefaultScriptFunc(int32_t funcPtr) {
    AOM_MOD_HOOK(SetScriptLwsOrientObjDefaultScriptFunc, funcPtr);
    scriptLwsOrientObjDefaultScriptFunc() = funcPtr;
}

// SetQuaternionByAxisRotateVWithNoRegularize — declared locally at each call site (signature varies by use)

// Exact port of GAMEUTIL_is_yaw_dir_inside_of_region (PREVIEW MANAGER 0x40206c18):
// UPGRADED: mods -- GAMEUTIL_is_yaw_dir_inside_of_region is hookable
//   Angle-based rotation check with cross product validation
inline int GAMEUTIL_is_yaw_dir_inside_of_region(uint8_t* out1, uint8_t* out2, uint8_t* ref_vec, uint8_t* base_vec,
                                                float angle) {
    AOM_MOD_HOOK(GAMEUTIL_is_yaw_dir_inside_of_region, out1, out2, ref_vec, base_vec, angle);
    using namespace vu0;

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float spA0[4];
    alignas(16) float spB0[4];
    alignas(16) float spC0[4];

    // Compute half angle
    float f20_half = angle * 0.5f;                    // 0x3f00
    constexpr float epsilon = 0x1.a36e2e0000000p-14;  // 0x38d1b717

    // Range check 1
    float f21_abs = -f20_half;
    bool v3_check1;
    if (f20_half < 0.0f) {
        v3_check1 = f21_abs <= epsilon;
    } else {
        v3_check1 = f20_half <= epsilon;
    }

    // If in range, copy base_vec to sp0
    if (v3_check1) {
        vec4f base = load(base_vec);
        store(sp0, base);
    } else {
        // Build Y-rotation matrix and apply to base_vec
        kernel::Mat4 ymat1;
        kernel::iosRotMatrixY(ymat1, f20_half);
        {
            const float* M = &ymat1.m[0][0];
            const float* iv = reinterpret_cast<const float*>(base_vec);
            float* ov = sp0;
            ov[0] = M[0] * iv[0] + M[4] * iv[1] + M[8] * iv[2] + M[12] * iv[3];
            ov[1] = M[1] * iv[0] + M[5] * iv[1] + M[9] * iv[2] + M[13] * iv[3];
            ov[2] = M[2] * iv[0] + M[6] * iv[1] + M[10] * iv[2] + M[14] * iv[3];
            ov[3] = M[3] * iv[0] + M[7] * iv[1] + M[11] * iv[2] + M[15] * iv[3];
        }
    }

    // Range check 2 (same logic with f21_abs)
    bool v3_check2;
    if (f21_abs < 0.0f) {
        v3_check2 = f20_half <= epsilon;
    } else {
        v3_check2 = f21_abs <= epsilon;
    }

    // If in range, copy base_vec to sp10
    if (v3_check2) {
        vec4f base = load(base_vec);
        store(sp10, base);
    } else {
        // Build Y-rotation matrix and apply to base_vec
        kernel::Mat4 ymat2;
        kernel::iosRotMatrixY(ymat2, f21_abs);
        {
            const float* M = &ymat2.m[0][0];
            const float* iv = reinterpret_cast<const float*>(base_vec);
            float* ov = sp10;
            ov[0] = M[0] * iv[0] + M[4] * iv[1] + M[8] * iv[2] + M[12] * iv[3];
            ov[1] = M[1] * iv[0] + M[5] * iv[1] + M[9] * iv[2] + M[13] * iv[3];
            ov[2] = M[2] * iv[0] + M[6] * iv[1] + M[10] * iv[2] + M[14] * iv[3];
            ov[3] = M[3] * iv[0] + M[7] * iv[1] + M[11] * iv[2] + M[15] * iv[3];
        }
    }

    // Copy results to output pointers
    if (out1 != nullptr) {
        vec4f result1 = load(sp0);
        store(out1, result1);
    }

    if (out2 != nullptr) {
        vec4f result2 = load(sp10);
        store(out2, result2);
    }

    // VU0: Cross product validation
    // First cross: sp0 × ref_vec → spA0
    vec4f vf5_a = load(sp0);
    vec4f vf6_ref = load(ref_vec);
    vec4f acc1 = vopmula(vf5_a, vf6_ref);
    vec4f vf7_cross1 = vopmsub(acc1, vf6_ref, vf5_a);
    // vsub vf7,vf7,vf7 — self-subtract, zeros result (but preserved for storage)
    store(spA0, vf7_cross1);

    // Second cross: sp0 × sp10 → spB0
    vec4f vf5_b = load(sp0);
    vec4f vf6_c = load(sp10);
    vec4f acc2 = vopmula(vf5_b, vf6_c);
    vec4f vf7_cross2 = vopmsub(acc2, vf6_c, vf5_b);
    store(spB0, vf7_cross2);

    // Check sign of cross product components
    float y1 = spA0[1];  // cross1.y
    float y2 = spB0[1];  // cross2.y
    float product1 = y1 * y2;

    bool inside = false;

    if (product1 > 0.0f) {
        // Third cross: ref_vec × sp10 → spC0
        vec4f vf5_ref = load(ref_vec);
        vec4f vf6_d = load(sp10);
        vec4f acc3 = vopmula(vf5_ref, vf6_d);
        vec4f vf7_cross3 = vopmsub(acc3, vf6_d, vf5_ref);
        store(spC0, vf7_cross3);

        float y2_again = spB0[1];
        float y3 = spC0[1];
        float product2 = y2_again * y3;

        inside = product2 > 0.0f;
    }

    return inside;
}

// Exact port of GetPlaneFittingPointForUnnormalizedPlane (PREVIEW MANAGER 0x402ae348)
// UPGRADED: mods -- GetPlaneFittingPointForUnnormalizedPlane is hookable
//   out = v2 + v1 * (-(dot3(v1,v2) + v1.w) / lensq3(v1)); out.w = v2.w (both VU0 ops are .xyz).
inline void GetPlaneFittingPointForUnnormalizedPlane(float* output, const float* plane, const float* point) {
    AOM_MOD_HOOK(GetPlaneFittingPointForUnnormalizedPlane, output, plane, point);
    using namespace vu0;
    // The GetPointDistanceFromPlane (0x402AE0A0) chain at 0x400fe358..0x400fe368 and the lensq3
    // at 0x400fe378..0x400fe37c, VU0-rounded, so the point lands where the binary puts it.
    const float dot_plus_w = ps2_fadd(
        ps2_fadd(ps2_fadd(ps2_fmul(plane[0], point[0]), ps2_fmul(plane[1], point[1])), ps2_fmul(plane[2], point[2])),
        plane[3]);
    const float length_sq =
        ps2_fadd(ps2_fadd(ps2_fmul(plane[0], plane[0]), ps2_fmul(plane[1], plane[1])), ps2_fmul(plane[2], plane[2]));
    const float scale = -(::vu0::ps2_div(dot_plus_w, length_sq));  // div.s ; neg.s
    // vmulbc.xyz.x then vadd.xyz vf5(v2),vf6(scaled): out.w is v2[3] exactly.
    const float x = ps2_fadd(point[0], ps2_fmul(plane[0], scale));
    const float y = ps2_fadd(point[1], ps2_fmul(plane[1], scale));
    const float z = ps2_fadd(point[2], ps2_fmul(plane[2], scale));
    const float w = point[3];
    output[0] = x;
    output[1] = y;
    output[2] = z;
    output[3] = w;
}

// decodeAnimKeyframeQuat forward declared earlier (before interpolateQuaternionKeyframes)

// namespace manager continues below — closing brace moved after post-8164 functions

// Exact port of GetPlaneTopDir (RETAIL MANAGER 0x402BB6D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AE440 -- degrees are acos * 57.29578, no longer acos * 180 / pi
// UPGRADED: mods -- GetPlaneTopDir is hookable
inline void GetPlaneTopDir(float* outVec, const float* inputVec) {
    AOM_MOD_HOOK(GetPlaneTopDir, outVec, inputVec);
    using namespace vu0;

    float angle = 0.0f;
    const float y = inputVec[1];
    if (!(1.0f <= y)) {
        if (y <= -1.0f) {
            angle = 180.0f;
        } else {
            angle = ::kernel::iosGetACosfExact(y) * __builtin_bit_cast(float, 0x42652EE0u);
        }
    }

    if (angle == 0.0f) {
        std::memcpy(outVec, ::ZUnitVector, 16);
        return;
    }

    const vec4f yUnit = load(::YUnitVector);
    vec4f c1 = cross3(load(inputVec), yUnit);
    c1.w = 0.0f;
    vec4f c2 = cross3(c1, load(inputVec));
    c2.w = 0.0f;

    const float lenSq = (c2.x * c2.x + c2.y * c2.y) + c2.z * c2.z;
    const float q = vrsqrt(1.0f, lenSq);
    c2.x *= q;
    c2.y *= q;
    c2.z *= q;
    store(outVec, c2);
}

// Forward declarations for updateCharacterQuaternionState
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);
inline int32_t GetCollisionDBCurrentPointOnLastPlane(float* outPoint, const int32_t* collisionDB,
                                                     const float* currentPoint);
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* a0);
// GetGeometryPointerSurfacePlane (0x402AC758).
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
// SetLayoutClassRootQuaternion

// Forward declarations for charrootdyn_restoreposition
// DeleteTwoWayLink — canonical inline int DeleteTwoWayLink(int32_t* node) at line ~7243 above; no separate forward decl needed

// Exact port of charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit (PREVIEW MANAGER 0x4025D620)
// (0x4025d620 / reloc 0x400ad620..0x400ad7c8).
// UPGRADED: mods -- charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit is hookable
//   UNRECOVERABLE: where the two float parameters sit RELATIVE to the six pointer
//   parameters.  The PS2 EABI draws GPR and FP arguments from independent pools, so
//   (a0,a1,a2,a3,f12,f13,t0,t1) and any other interleaving compile to byte-identical
//   code.  CHOSEN: floats at positions 5-6, as written below.  Tie-breaker: it is what
//   every existing call site already passes.  The host x64 pools are NOT independent,
//   so every call site must keep agreeing with this order.
inline int charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit(uint8_t* outPlane,                   // a0
                                                                       uint8_t* outDiff,                    // a1
                                                                       ::manager::GeometryPointer* geomPt,  // a2
                                                                       uint8_t* collisionDB,                // a3
                                                                       float radiusXY,                      // f12
                                                                       float radiusZ,                       // f13
                                                                       uint8_t* srcQuat,                    // t0
                                                                       uint8_t* dirParams                   // t1
) {
    AOM_MOD_HOOK(charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit, outPlane, outDiff, geomPt, collisionDB,
                 radiusXY, radiusZ, srcQuat, dirParams);
    using namespace vu0;

    alignas(16) float sp0[4];
    alignas(16) float sp10[4][4];
    alignas(16) float sp50[4];

    // 400ad674 GetGeometryPointerPosition(a0=sp+0, a1=s0)
    GetGeometryPointerPosition(sp0, geomPt);

    // 400ad67c GetGeometryPointerSurfacePlane(a0=s0) -> v0
    const float* result_ptr = GetGeometryPointerSurfacePlane(geomPt);

    int result = getAverageNormal(reinterpret_cast<float*>(outPlane),  // a0 float* outNormal
                                  reinterpret_cast<uint8_t*>(sp10),    // a1 uint8_t* directionPtr
                                  srcQuat,                             // a2 uint8_t* centerPos
                                  radiusXY,                            // f12
                                  radiusXY,                            // f13 = f12
                                  radiusZ,                             // f14
                                  reinterpret_cast<uint8_t*>(sp0),     // a3 uint8_t* geomPtr
                                  collisionDB,                         // t0 uint8_t* param7 (the collision
                                                                       //    DB; forwarded verbatim to a2 of
                                                                       //    0x40257180.  The old int32_t
                                                                       //    narrowing truncated it.)
                                  dirParams,                           // t1 uint8_t* dirParams
                                  const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(result_ptr)));  // t2 plane
    int s1_result = result;

    // 400ad6b4/400ad6c0 `lq v0,16(sp)` / `sq v0,80(sp)` -- full 16-byte copy, so
    // lane w of sp+0x50 comes from sp+0x10 and is never rewritten below.
    vec4f initial = load(sp10[0]);
    store(sp50, initial);

    vec4f accum = initial;
    for (int i = 0; i < 3; i++) {
        vec4f next = load(sp10[1 + i]);
        accum.x += next.x;  // vadd.xyz vf5,vf5,vf6
        accum.y += next.y;
        accum.z += next.z;
    }
    store(sp50, accum);

    vec4f avg = load(sp50);
    avg.x = avg.x * 0.25f;
    avg.y = avg.y * 0.25f;
    avg.z = avg.z * 0.25f;
    store(sp50, avg);

    // 400ad710 CompletePlaneD(a0=s5, a1=sp+0x50) -- a1 still holds sp+80.
    CompletePlaneD(reinterpret_cast<float*>(outPlane), sp50);

    // 400ad71c GetPointDistanceFromPlane(a0=s5, a1=sp+0); 400ad728 `c.olt.s f1,f0`
    // with f1=0 and 400ad72c `bc1f` -> the fall-through (ZeroVector + early return)
    // is taken when 0 < dist.
    float check0 = GetPointDistanceFromPlane(reinterpret_cast<const float*>(outPlane), sp0);
    if (check0 > 0.0f) {
        // 400ad734/38 = KERNEL import 'ZeroVector'; `sq v1,0(s6)`.
        vec4f constant = load(::ZeroVector);
        store(outDiff, constant);
        return s1_result;
    }

    for (int cornerIdx = 0; cornerIdx < 4; cornerIdx++) {
        float* vec_ptr = sp10[cornerIdx];

        float check = GetPointDistanceFromPlane(reinterpret_cast<const float*>(outPlane),
                                                reinterpret_cast<const float*>(vec_ptr));
        // 400ad768 `c.olt.s f1,f0` (f1=0) + 400ad76c `bc1f` SKIPS the call when
        // NOT(0 < dist).
        // DEFECT 3 (fixed): the predicate was inverted (`check <= 0.0f`).
        if (check > 0.0f) {
            CompletePlaneD(reinterpret_cast<float*>(outPlane), reinterpret_cast<const float*>(vec_ptr));
        }
    }

    // 400ad790 GetPlaneFittingDiffVector(a0=s6, a1=s5, a2=sp+0); 400ad798 v0 = s1.
    GetPlaneFittingDiffVector(reinterpret_cast<float*>(outDiff), reinterpret_cast<const float*>(outPlane), sp0);

    return s1_result;
}

// Forward declarations for particleProcessLoop
