// Exact port of charrootdyn_isParentToEdge (PREVIEW MANAGER 0x4025eeb0):
// UPGRADED: mods -- charrootdyn_isParentToEdge is hookable
inline bool charrootdyn_isParentToEdge(const ::manager::CharacterClass* layoutClass) {
    AOM_MOD_HOOK(charrootdyn_isParentToEdge, layoutClass);
    int parentFlag;
    std::memcpy(&parentFlag, &layoutClass->layout.hasGeometryPointer, sizeof(int));
    if (parentFlag == 0)
        return false;
    int geomState;
    std::memcpy(&geomState, &layoutClass->layout.geometryPointer.state, sizeof(int));
    return geomState == 4;
}

// Exact port of charrootdyn_updateCharacterClassParentGeometry (RETAIL MANAGER 0x402646F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025EF98 -- character class offsets
// UPGRADED: mods -- charrootdyn_updateCharacterClassParentGeometry is hookable
inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                              const float* posOffset, const float* localOffset) {
    AOM_MOD_HOOK(charrootdyn_updateCharacterClassParentGeometry, charClass, posOffset, localOffset);
    using namespace vu0;

    int32_t updated = UpdateLayoutClassParentGeometry((&charClass->layout), posOffset, localOffset);

    // 0x400aefac-0x400aefbc: no update and no force flag -> return the callee's result.
    if (updated == 0) {
        const int8_t forceUpdate = charClass->demoCutFinishFlag;
        if (forceUpdate == 0) {
            return updated;
        }
    }

    // ---- tail (0x400aefc0-0x400af07c) ----
    // prev pos := cur pos (lq 0(*(cc+0x134)) ; sq 0(*(cc+0x138))).
    const int32_t curPosPtr = static_cast<int32_t>(charClass->layout.posPtr.addr);
    const int32_t prevPosPtr = static_cast<int32_t>(charClass->layout.prevPosPtr.addr);
    const uint8_t* curPos = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(curPosPtr));
    uint8_t* prevPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(prevPosPtr));
    std::memcpy(prevPos, curPos, 16);

    const int32_t quatPtr = static_cast<int32_t>(charClass->layout.quatPtr.addr);
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(quatPtr))), vf14, vf15,
                     vf16);  // 0x4025efd8..f034

    // row3 = (cur pos .xyz, 1.0) (0x400af044-0x400af04c: lqc2 vf4,0(a0); vmove.w vf4,vf0).
    vec4f vf4 = load(curPos);
    vf4 = vmove_w(vf4, VF00);

    vec4f vf8 = load(charClass->regularColFinderPos);
    vec4f acc = vmulabc_x(vf14, vf8);                                    // vmulabc.xyzw.x ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);                                    // vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);                                    // vmaddabc.xyzw.z ACC,vf16,vf8
    store(charClass->prevCollisionFinderPos, vmaddbc_w(acc, vf4, vf8));  // vmaddbc.xyzw.w vf10,vf17,vf8
    return 1;                                                            // addiu v0,zero,1 (0x400af07c)
}

// Exact port of charrootdyn_getEdgeEffectivityCheckRayPosition (PREVIEW MANAGER 0x4025F1C8):
// UPGRADED: mods -- charrootdyn_getEdgeEffectivityCheckRayPosition is hookable
inline void charrootdyn_getEdgeEffectivityCheckRayPosition(void* out1, void* out2, void* out3, const void* midpoint,
                                                           const void* offsetDir, const void* position,
                                                           const void* upVec, float radius) {
    AOM_MOD_HOOK(charrootdyn_getEdgeEffectivityCheckRayPosition, out1, out2, out3, midpoint, offsetDir, position, upVec,
                 radius);
    using namespace vu0;

    float temp[4];

    // Section 1: out1 = position + normalize(midpoint + offsetDir) * radius
    vec4f vf5 = vadd_xyz(load(midpoint), load(offsetDir));
    store(out1, vf5);

    vf5 = load(out1);
    vec4f vf7 = vmul(vf5, vf5);
    vec4f acc = vmulabc_x(VF00, vf7);
    acc = vmaddabc_y(acc, VF00, vf7);
    vf7.w = vmaddbc_z(acc, VF00, vf7).w;
    vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));  // 0x4025f1f4 vrsqrt / f1fc vmulq.xyz

    vf5 = vmulbc_x(vf5, qmtc2(radius));
    store(out1, vf5);

    vf5 = vadd_xyz(load(position), load(out1));
    store(out1, vf5);

    // Section 2: out2 = position + cross(midpoint, upVec) * radius + midpoint * radius
    vec4f vf_a = load(midpoint);
    vec4f vf_b = load(upVec);
    acc = vopmula(vf_a, vf_b);
    vf7 = vopmsub(acc, vf_b, vf_a);
    vf7.w = 0.0f;
    store(out2, vf7);

    vf5 = load(out2);
    vf5 = vmulbc_x(vf5, qmtc2(radius));
    store(out2, vf5);

    vf_a = load(midpoint);
    vf_a = vmulbc_x(vf_a, qmtc2(radius));
    store(temp, vf_a);

    vf5 = vadd_xyz(load(out2), load(temp));
    store(out2, vf5);

    vf5 = vadd_xyz(load(position), load(out2));
    store(out2, vf5);

    // Section 3: out3 = position + cross(upVec, offsetDir) * radius + offsetDir * radius
    vf_a = load(upVec);
    vf_b = load(offsetDir);
    acc = vopmula(vf_a, vf_b);
    vf7 = vopmsub(acc, vf_b, vf_a);
    vf7.w = 0.0f;
    store(out3, vf7);

    vf5 = load(out3);
    vf5 = vmulbc_x(vf5, qmtc2(radius));
    store(out3, vf5);

    vf_a = load(offsetDir);
    vf_a = vmulbc_x(vf_a, qmtc2(radius));
    store(temp, vf_a);

    vf5 = vadd_xyz(load(out3), load(temp));
    store(out3, vf5);

    vf5 = vadd_xyz(load(position), load(out3));
    store(out3, vf5);
}

// ClipCollisionFinder (0x402A0AF8)
int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder);

// Exact port of charrootdyn_findGlobalYGeometryPoint (PREVIEW MANAGER 0x4025D040):
// UPGRADED: mods -- charrootdyn_findGlobalYGeometryPoint is hookable
// UNRECOVERABLE: where `yOffset` (f12) sits among the GPR arguments.  PS2 EABI draws GPR and FP
//   arguments from independent pools, so every interleaving of the two compiles to the same
//   words.  Kept FIRST -- the existing spelling.  Tie-breaker only: no host call site exists, and
//   a jal scan of all three preview images finds no caller of 0x4025D040 either.
// a1 is a real parameter that the body never reads (0x400AD044 overwrites it before any use),
// but it cannot be dropped: a3 IS read, and EABI only reaches a3 with a0..a2 occupied.
inline void charrootdyn_findGlobalYGeometryPoint(float yOffset, void* rayCtx, int32_t a1Unused, const float* srcPos,
                                                 int32_t* collDB) {
    AOM_MOD_HOOK(charrootdyn_findGlobalYGeometryPoint, yOffset, rayCtx, a1Unused, srcPos, collDB);
    float offsetPos[4];
    std::memcpy(offsetPos, srcPos, 16);                      // 400ad050/54 lq/sq
    offsetPos[1] += yOffset;                                 // 400ad058-64
    ClipCollisionFinder(rayCtx, srcPos, offsetPos, collDB);  // 400ad060
}

// Exact port of charrootdyn_getInterpVector (PREVIEW MANAGER 0x4025C0B8):
// UPGRADED: mods -- charrootdyn_getInterpVector is hookable
inline void charrootdyn_getInterpVector(float t, vu0::vec4f* out, const vu0::vec4f& a, const vu0::vec4f& b) {
    AOM_MOD_HOOK(charrootdyn_getInterpVector, t, out, a, b);
    if (t >= 1.0f) {
        *out = a;
    } else {
        float oneMinusT = 1.0f - t;
        out->x = a.x * t + b.x * oneMinusT;
        out->y = a.y * t + b.y * oneMinusT;
        out->z = a.z * t + b.z * oneMinusT;
    }
    out->w = 0.0f;
}

// Exact port of charrootdyn_getInterpPoint (PREVIEW MANAGER 0x4025C100)
// UPGRADED: mods -- charrootdyn_getInterpPoint is hookable
inline void charrootdyn_getInterpPoint(float* output, const float* a, const float* b, float t) {
    AOM_MOD_HOOK(charrootdyn_getInterpPoint, output, a, b, t);
    using namespace vu0;
    if (t >= 1.0f) {
        std::memcpy(output, a, 16);
        output[3] = 1.0f;
        return;
    }
    vec4f vf7 = qmtc2(t);
    vec4f vf8 = qmtc2(1.0f - t);
    vec4f vf5 = load(a);
    vec4f vf6 = load(b);
    vec4f vf9 = vadd(vmulbc_x(vf5, vf7), vmulbc_x(vf6, vf8));
    store(output, vf9);
    output[3] = 1.0f;
}

// Exact port of charrootdyn_setEdgeUpperPlaneInfoFlag (RETAIL MANAGER 0x402632E8)
// UPGRADED: mods -- charrootdyn_setEdgeUpperPlaneInfoFlag is hookable
inline void charrootdyn_setEdgeUpperPlaneInfoFlag(int32_t ccRaw) {
    AOM_MOD_HOOK(charrootdyn_setEdgeUpperPlaneInfoFlag, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    reinterpret_cast<int32_t&>(cc->layout.prevPos[0]) = 1;
}

// Exact port of charrootdyn_resetEdgeUpperPlaneInfoFlag (RETAIL MANAGER 0x402632F8)
// UPGRADED: mods -- charrootdyn_resetEdgeUpperPlaneInfoFlag is hookable
inline void charrootdyn_resetEdgeUpperPlaneInfoFlag(int32_t ccRaw) {
    AOM_MOD_HOOK(charrootdyn_resetEdgeUpperPlaneInfoFlag, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    reinterpret_cast<int32_t&>(cc->layout.prevPos[0]) = 0;
}

// Exact port of charrootdyn_getForceLimitMode (RETAIL MANAGER 0x40263820)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E0A8 -- character class offsets, 0x3FC90FDA
// UPGRADED: mods -- charrootdyn_getForceLimitMode is hookable
inline void charrootdyn_getForceLimitMode(uint8_t* out, ::manager::CharacterClass* cc) {
    AOM_MOD_HOOK(charrootdyn_getForceLimitMode, out, cc);
    int32_t* o = reinterpret_cast<int32_t*>(out);
    o[0] = 2;
    o[1] = 0x3FC90FDA;  // PI/2 as raw float bits, exactly as the lui/ori pair builds it
    o[2] = static_cast<int32_t>(cc->parentPlaneDiscontinuousJudgeFunc);
}

// Exact port of charrootdyn_getLimitMode (RETAIL MANAGER 0x40263878)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E0E8 -- a clear flag gives mode 3 with no judge word; class offsets
// UPGRADED: mods -- charrootdyn_getLimitMode is hookable
inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* ccRaw) {
    AOM_MOD_HOOK(charrootdyn_getLimitMode, out, ccRaw);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    int32_t* o = reinterpret_cast<int32_t*>(out);
    if (cc->slopeLimitEnable != 0) {
        o[0] = 1;
        o[1] = reinterpret_cast<int32_t&>(cc->slopeLimitAngle);
        o[2] = static_cast<int32_t>(cc->parentPlaneDiscontinuousJudgeFunc);
    } else {
        o[2] = 0;
        o[1] = 0;
        o[0] = 3;
    }
}

// Exact port of charrootdyn_getNoLimitMode (RETAIL MANAGER 0x40263848)
// UPGRADED: mods -- charrootdyn_getNoLimitMode is hookable
inline void charrootdyn_getNoLimitMode(int32_t* out, int32_t ccRaw) {
    AOM_MOD_HOOK(charrootdyn_getNoLimitMode, out, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    out[0] = 0;
    out[1] = 0;
    out[2] = static_cast<int32_t>(cc->parentPlaneDiscontinuousJudgeFunc);
}

// Exact port of EnableCharacterObjMotionRootRotDynamics (RETAIL MANAGER 0x40264468)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025ED08 -- character class offsets
// UPGRADED: mods -- EnableCharacterObjMotionRootRotDynamics is hookable
inline void EnableCharacterObjMotionRootRotDynamics(int32_t charObj) {
    AOM_MOD_HOOK(EnableCharacterObjMotionRootRotDynamics, charObj);
    ::manager::CharacterClass* cc = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))));  // 0x4025ED10
    ::manager::CharacterClass* ccb = cc;
    ccb->rootRotDynamicsEnable = ccb->rootRotStatusValid;  // copy enable flag
    // A 0 node writes absolute 0x40..0x58 on the PS2: the low-RAM shadow on host.
    ::manager::GeoDynamics* node = ccb->layout.geoDynamics.get();
    // Four ld/sd pairs, each load then its store, as the binary orders them.
    std::memcpy(node->groundRotAxis, &ccb->rootRotStatus.axis[0],
                8);  // 4025ed1c / 4025ed28
    std::memcpy(&node->groundRotAxis[2], &ccb->rootRotStatus.axis[2],
                8);  // 4025ed30 / 4025ed34
    std::memcpy(node->groundRotSpeed, &ccb->rootRotStatus.angle,
                8);  // 4025ed38 / 4025ed3c
    std::memcpy(&node->groundRotSpeed[2], &ccb->rootRotStatus.rotSpeed,
                8);  // 4025ed40 / 4025ed44
}

// Exact port of charrootdyn_getCompleteFittingYQFromYDir (RETAIL MANAGER 0x40262620)
// UPGRADED: mods -- charrootdyn_getCompleteFittingYQFromYDir is hookable
inline void charrootdyn_getCompleteFittingYQFromYDir(float* out, const void* unused, const float* ydir) {
    AOM_MOD_HOOK(charrootdyn_getCompleteFittingYQFromYDir, out, unused, ydir);
    using namespace vu0;
    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];

    store(sp0, quat_axis_y(load(ydir)));   // 0x4025ce84..ceb8
    store(sp10, quat_axis_z(load(ydir)));  // 0x4025cec0..cef8

    // --- Differential quaternion (KERNEL 0x4000FEC8, 4-arg): helper(out, in1, Yaxis, fallback=Zaxis). ---
    ::kernel::GetDifferencialQuaternionWithNoRegularize(sp20, reinterpret_cast<const float*>(unused), sp0, sp10);

    store(out, quat_mul(load(ydir), load(sp20)));  // 0x4025cf0c..cf3c

    vec4f nrm = load(out);
    vec4f nsq = vmul(nrm, nrm);
    nsq.x = vaddbc_y(nsq, nsq).x;
    nsq.x = vaddbc_z(nsq, nsq).x;
    nsq.x = vaddbc_w(nsq, nsq).x;
    store(out, vmulq(nrm, vrsqrt(VF00.w, nsq.x)));
}

}  // namespace manager

#include "charrootdyn_chainhang_freefall.h"

#include "../character/character_class.h"
#include "../collision/collision_db.h"
#include "../character/character_class_struct.h"
// === end transitional wrapper ===
