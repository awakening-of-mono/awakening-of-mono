inline void GetMotionNodeGeoToolCoord(float*, float*, float*, int32_t, int, int);
// Exact port of GetGeometryPointerScale (PREVIEW MANAGER 0x402AC818):
// UPGRADED: mods -- GetGeometryPointerScale is hookable
inline void GetGeometryPointerScale(float* outScale, const ::manager::GeometryPointer* geomPtr) {
    AOM_MOD_HOOK(GetGeometryPointerScale, outScale, geomPtr);
    int32_t geomType = geomPtr->state;  // +0x30: geometry type

    if (geomType == 1) {
        float scratchQuat[4];
        float scratchPos[4];
        GetMotionNodeGeoToolCoord(scratchQuat, scratchPos, outScale, geomPtr->object, geomPtr->parentNodeId, 1);
    } else {
        outScale[0] = 1.0f;
        outScale[1] = 1.0f;
        outScale[2] = 1.0f;
        outScale[3] = 1.0f;
    }
}

// Exact port of ClipPoint (PREVIEW MANAGER 0x402AD2C0)
// UPGRADED: mods -- ClipPoint is hookable
inline uint32_t ClipPoint(const float* point, const float* clipMatrix) {
    AOM_MOD_HOOK(ClipPoint, point, clipMatrix);
    using namespace vu0;
    vec4f p = load(point);
    vec4f r0 = load(clipMatrix), r1 = load(clipMatrix + 4);
    vec4f r2 = load(clipMatrix + 8), r3 = load(clipMatrix + 12);
    // mat4*vec4: vmulabc.x/vmaddabc.y/vmaddabc.z/vmaddbc.w(vf0)
    vec4f result;
    result.x = r0.x * p.x + r1.x * p.y + r2.x * p.z + r3.x;
    result.y = r0.y * p.x + r1.y * p.y + r2.y * p.z + r3.y;
    result.z = r0.z * p.x + r1.z * p.y + r2.z * p.z + r3.z;
    result.w = r0.w * p.x + r1.w * p.y + r2.w * p.z + r3.w;
    uint32_t flags = 0;
    float w = std::fabs(result.w);
    if (result.x > w)
        flags |= 0x01;
    if (result.x < -w)
        flags |= 0x02;
    if (result.y > w)
        flags |= 0x04;
    if (result.y < -w)
        flags |= 0x08;
    if (result.z > w)
        flags |= 0x10;
    if (result.z < -w)
        flags |= 0x20;
    return flags & 0x3F;
}

// UNRECOVERABLE: the source-level ORDER of this function's (float*, const float*, float) triple.
//   PS2 EABI draws integer and FP arguments from independent pools, so `(out, dir, limit)` and
//   `(limit, out, dir)` both compile to a0 / a1 / f12 and the disassembly cannot distinguish them.
//   CHOICE, made as a choice: the existing `(maxAngle, outQuat, direction)` spelling is KEPT.
//   Tie-breaker — there are still no call sites, so nothing constrains it, and CLAUDE.md rule 8
//   prefers not to churn a signature no caller depends on. Counter-evidence worth recording: every
//   other out-parameter math function nearby (GetPlaneReflectionVector 0x402ae5f0,
//   GetCrossPositionPlaneLine 0x402ae808, CheckCubeVolume* 0x402b0168/0x402b01f8) puts the out
//   pointer FIRST, so the first real call site should be treated as authority to swap.
// NAME RESOLVED 2026-08-14 — the `_v2` suffix is gone. The preview MANAGER XFF symbol table
//   contains exactly one `GetYRotLimitQuaternionFromDir` and it is 0x402AF160, i.e. THIS body.
//   The rival copy that held the unsuffixed name was anchored on 0x402a2bf8,
//   which is not an entry at all: 0x400f2bf8 is `jr ra`, the last instruction of
//   GetCollisionEdgePositionWithS (0x402A2A98), and 0x402A2C00 is the next symbol. That copy
//   was a second port of THIS function with two invented function-pointer parameters and is now
//   collapsed to a tombstone; nothing called either one.
//   UNRECOVERABLE: the source-level ORDER of the (float, ptr, ptr) triple. PS2 EE EABI draws
//   integer and FP argument registers from separate pools, so a0=out quat, a1=direction and
//   f12=angle limit compile identically for any C ordering. CHOICE: keep the existing
//   (maxAngle, outQuat, direction) order — it is what this body already had and there are no
//   call sites to reconcile.
// Exact port of GetYRotLimitQuaternionFromDir (PREVIEW MANAGER 0x402AF160):
// UPGRADED: mods -- GetYRotLimitQuaternionFromDir is hookable
//   Computes a Y-axis rotation quaternion limited by maxAngle from a direction vector.
//   Assembly: atan2(dir.x, dir.z) → clamp to ±maxAngle → rotunits → quaternion → multiply.
//   VU0: quaternion multiply using vopmula/vopmsub pattern for cross product.
inline float GetYRotLimitQuaternionFromDir(float maxAngle, float* outQuat, const float* direction) {
    AOM_MOD_HOOK(GetYRotLimitQuaternionFromDir, maxAngle, outQuat, direction);
    float angle = ::kernel::iosGetATan2fExact(direction[0], direction[2]);

    // Take absolute value
    float absAngle = (angle < 0.0f) ? -angle : angle;

    // Clamp to maxAngle
    float clampedAngle = angle;
    if (maxAngle < absAngle) {
        clampedAngle = (angle < 0.0f) ? -maxAngle : maxAngle;
    }

    // Convert to rotunits: (angle * 32768) / PI, then negate
    const float PI = 3.1415925f;
    int32_t rotunits = static_cast<int32_t>(::vu0::ps2_div((clampedAngle * 32768.0f), PI));
    rotunits = (-rotunits * 0x10000) >> 16;  // sign extend 16-bit

    alignas(16) float tempQuat[4];
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(tempQuat, static_cast<int16_t>(rotunits), ::YUnitVector);

    // VU0 quaternion multiply: identity (0,0,0,1) * tempQuat
    // Load identity from 0x40033000 (global identity quaternion)
    using namespace vu0;
    vec4f identQ = {0.0f, 0.0f, 0.0f, 1.0f};  // vf11 from 0x40033000
    vec4f tempQ = load(tempQuat);             // vf12

    vec4f vf13 = vmul(identQ, tempQ);  // 400ff234 vmul.xyzw vf13,vf11,vf12 (dest really is xyzw)
    vf13.x = vf13.x + vf13.y;
    vf13.x = vf13.x + vf13.z;
    vf13.w = vf13.w - vf13.x;

    vec4f vf14 = vmulbc_w(tempQ, identQ);  // tempQ.w * identQ.xyz
    vec4f vf15 = vmulbc_w(identQ, tempQ);  // identQ.w * tempQ.xyz

    // Cross product using vopmula/vopmsub
    vec4f vf16;
    vf16.x = tempQ.y * identQ.z - tempQ.z * identQ.y;
    vf16.y = tempQ.z * identQ.x - tempQ.x * identQ.z;
    vf16.z = tempQ.x * identQ.y - tempQ.y * identQ.x;
    vf16.w = 0.0f;

    vec4f result = vadd(vf14, vf15);
    result = vadd(result, vf16);
    result.w = vf13.w;

    store(outQuat, result);
    return clampedAngle;
}

// Exact port of GetDistanceSquareXZ (PREVIEW MANAGER 0x402AFAC8):
// UPGRADED: mods -- GetDistanceSquareXZ is hookable
inline float GetDistanceSquareXZ(const vu0::vec4f& a, const vu0::vec4f& b) {
    AOM_MOD_HOOK(GetDistanceSquareXZ, a, b);
    float dx = a.x - b.x, dz = a.z - b.z;
    return dx * dx + dz * dz;
}
