// Exact port of GAMEUTIL_get_parent_collision_attribute (RETAIL MANAGER 0x40203E88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203D88 -- the tail-called GetParentCharColAttr (RETAIL MANAGER 0x402473D8) reads class +0x690
// UPGRADED: mods -- GAMEUTIL_get_parent_collision_attribute is hookable
inline uint32_t GAMEUTIL_get_parent_collision_attribute(uint64_t* outAttribute, uint64_t collisionObj) {
    AOM_MOD_HOOK(GAMEUTIL_get_parent_collision_attribute, outAttribute, collisionObj);
    // A tail call to GetParentCharColAttr, inlined.
    ::manager::LayoutClass* collisionData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collisionObj)));
    bool success = false;

    if (collisionData == 0 || collisionData->hasGeometryPointer == 0) {
        *outAttribute = 0;
    } else {
        char collisionType =
            static_cast<char>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(collisionObj))->type);
        int dataOffset = 0;
        ::manager::CharacterClass* dataOffsetObj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(dataOffset));

        if (collisionType == ::kernel::kScriptCharObj || collisionType == ::kernel::kScriptLwsOrientObj) {
            dataOffset = static_cast<int>(collisionObj + 0x90);
            dataOffsetObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(dataOffset));
        }

        if (dataOffset == 0) {
            *outAttribute = 0;
        } else {
            success = true;
            *outAttribute = dataOffsetObj->parentColAttr;
        }
    }

    return success;
}

#include "../character/character_obj_collision_enable_flag.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/collision_db_header_struct.h"

// Exact port of GetCharaVCollisionStatus (RETAIL MANAGER 0x4025B1E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402560D0 -- class offsets; the motion flags moved to bits 22/23
// UPGRADED: mods -- GetCharaVCollisionStatus is hookable
inline int32_t GetCharaVCollisionStatus(uint8_t* charClass) {
    AOM_MOD_HOOK(GetCharaVCollisionStatus, charClass);
    using namespace vu0;

    alignas(16) uint8_t vcolRecord[0x50] = {};
    alignas(16) float probeDir[4] = {};
    alignas(16) float planeQuat[4] = {};
    alignas(16) float probeStart[4] = {};
    alignas(16) float charZDir[4] = {};
    alignas(16) float probeEnd[4] = {};
    alignas(16) float charPos[4] = {};
    alignas(16) float upOfs[4] = {};
    alignas(16) float fwdOfs[4] = {};
    alignas(16) float rayStart[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float rotRow0[4] = {};
    alignas(16) float rotRow1[4] = {};
    alignas(16) float rotRow2[4] = {};
    alignas(16) float rotRow3[4] = {};
    alignas(16) float worldUp[4] = {};
    alignas(16) uint64_t surfaceAttribute[2] = {};

    const uint32_t cc = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(charClass));
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    const int32_t charObj = static_cast<int32_t>(cc);
    ::manager::CharacterClass* const charObjObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charObj));
    int32_t hitResult = 0;
    const ::manager::MotionKind* const curMotion = ccObj->animation.curAnimation.get();
    const int32_t posAddr = static_cast<int32_t>(ccObj->layout.posPtr.addr);
    uint8_t* const pos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posAddr));

    if (ccObj->vColFindInfo.linked != 0) {
        ccObj->vColFindInfo.linked = 0;
        DeleteTwoWayLink(charObj + offsetof(::manager::CharacterClass, vColFindInfo.link));
    }
    if (ccObj->vColEdgeSearch.found != 0) {
        ccObj->vColEdgeSearch.found = 0;
        DeleteTwoWayLink(charObj + offsetof(::manager::CharacterClass, vColEdgeFindLink));
    }
    if (((curMotion->motionFlags >> 22) & 1) == 0)
        return 0;

    int32_t* const collDB = &charObjObj->collisionFinderCount;  // s3
    int32_t* hit;
    const uint8_t* const quat =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr)));

    if ((::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(ccObj->classDef)->vColProbeFlags & 1) != 0 &&
        ccObj->layout.hasGeometryPointer != 0) {
        const float probeHeight = ccObj->vColProbeHeight;
        uint8_t* const dir = reinterpret_cast<uint8_t*>(probeDir);
        store(dir, quat_axis_z(load(quat)));
        const float* const plane = GetGeometryPointerSurfacePlane(&charObjObj->layout.geometryPointer);
        GetPlaneFittingVector(reinterpret_cast<float*>(dir), plane, reinterpret_cast<const float*>(dir));

        vec4f vf5 = load(dir);
        // vmul.xyz, then vmulabc.w.x / vmaddabc.w.y / vmaddbc.w.z by vf0.w = 1: the xyz dot.
        const float q = vrsqrt(VF00.w, dot3(vf5, vf5));
        store(dir, vmove_xyz(vf5, vmulq(vf5, q)));
        vf5 = load(dir);
        vf5 = vmulbc_xyz_x(vf5, qmtc2(ccObj->collisionRadius));
        store(dir, vf5);

        vec4f up = load(::ZeroPoint);
        up.y = probeHeight;
        store(upOfs, up);
        vec4f rows[3];
        quat_matrix_rows(load(quat), rows[0], rows[1], rows[2]);
        const vec4f vf18 = vmove_w(load(pos), VF00);
        store(probeStart, mat4_mul_vec4(rows[0], rows[1], rows[2], vf18, load(upOfs)));
        store(probeEnd, vadd_xyz(load(probeStart), load(dir)));
        hit = ClipCollisionFinder(vcolRecord, probeStart, probeEnd, collDB);
    } else {
        const float probeHeight = ccObj->vColProbeHeight;
        vec4f rows[3];
        quat_matrix_rows(load(quat), rows[0], rows[1], rows[2]);
        store(rotRow0, rows[0]);
        store(rotRow1, rows[1]);
        store(rotRow2, rows[2]);
        store(rotRow3, vmove_w(load(pos), VF00));

        vec4f fwd = load(::ZeroPoint);
        fwd.z = ccObj->collisionRadius;
        store(fwdOfs, fwd);
        const vec4f m[3] = {load(rotRow0), load(rotRow1), load(rotRow2)};
        store(rayEnd, mat4_mul_vec4(m[0], m[1], m[2], load(rotRow3), load(fwdOfs)));

        vec4f up = load(::ZeroVector);
        up.y = probeHeight;
        store(worldUp, up);
        store(worldUp, mat4_mul_vec4(m[0], m[1], m[2], load(rotRow3), load(worldUp)));
        store(rayEnd, vadd_xyz(load(rayEnd), load(worldUp)));
        store(rayStart, vadd_xyz(load(::kernel::ps2mem::ps2ptr<uint8_t>(
                                     static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.prevPosPtr.addr)))),
                                 load(worldUp)));
        hit = ClipCollisionFinder(vcolRecord, rayStart, rayEnd, collDB);
    }

    hitResult = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(hit)));
    if (hitResult == 0)
        return 0;

    const vec4f d = vsub(load(vcolRecord + 0x40), load(pos));
    const vec4f dd = vmul(d, d);                                    // vmul.xz
    const float vColDistance = vsqrt(::vu0::ps2_fadd(dd.x, dd.z));  // vaddbc.x.z

    if (ccObj->vColFindInfo.linked != 0) {
        ccObj->vColFindInfo.linked = 0;
        DeleteTwoWayLink(charObj + offsetof(::manager::CharacterClass, vColFindInfo.link));
    }
    AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(vcolRecord)))))
                 ->vColLinks)),
        charObj + offsetof(::manager::CharacterClass, vColFindInfo.link));
    CopyGeometryPointer(&charObjObj->vColFindInfo.geometryPointer,
                        reinterpret_cast<::manager::GeometryPointer*>(vcolRecord));
    ccObj->vColFindInfo.linked = 1;
    GetGeometryPointerSurfaceAttribute(surfaceAttribute,
                                       reinterpret_cast<const ::manager::GeometryPointer*>(vcolRecord));
    ccObj->vColPlaneAttr = surfaceAttribute[0];
    // 0x402564A4 also loads a1 = ZeroVector; neither 0x402AC700 nor its tail callee reads it.
    const float slope = GetGeometryPointerSurfaceSlopeDegree(reinterpret_cast<::manager::GeometryPointer*>(vcolRecord));
    ccObj->vColDistance = vColDistance;
    ccObj->vColPlaneSlopeDegree = slope;
    GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion(
        reinterpret_cast<uint8_t*>(planeQuat), reinterpret_cast<const ::manager::GeometryPointer*>(vcolRecord));
    store(charZDir, quat_axis_z(load(quat)));
    ccObj->vColTurnYAngle = GetTurnYAngleFromGlobalDir(planeQuat, charZDir);

    if (((curMotion->motionFlags >> 23) & 1) == 0)
        return hitResult;

    const uint32_t edgeSearchAddr = cc + offsetof(::manager::CharacterClass, vColEdgeSearch);
    std::memcpy(charPos, pos, 16);
    const float d70 = ccObj->collisionRadius;
    ccObj->vColEdgeSearch.upperPlaneSlope = 0.0f;
    ccObj->vColEdgeSearch.edgeHeight = d70;
    ccObj->vColEdgeSearch.edgeDistance = 100.0f;
    ccObj->vColEdgeSearch.found = 0;
    ccObj->vColEdgeSearch.hasUpperPlane = 0;
    uint32_t upperPlaneSlopeBits;
    std::memcpy(&upperPlaneSlopeBits, &ccObj->vColEdgeSearch.upperPlaneSlope,
                sizeof(upperPlaneSlopeBits));  // lwc1 f13,140(s1)
    int32_t edgeHit =
        testCollisionIntersection(0x3F000000u, upperPlaneSlopeBits, ::kernel::ps2mem::ps2ptr<uint8_t>(edgeSearchAddr),
                                  vcolRecord, 1, charPos, reinterpret_cast<float*>(pos), collDB);
    if (edgeHit == 0) {
        int32_t* const alt = findNearbyCollisionSurface(reinterpret_cast<const int32_t*>(vcolRecord), collDB);
        if (alt != nullptr) {
            edgeHit = testCollisionIntersection(0x3F000000u, 0u, ::kernel::ps2mem::ps2ptr<uint8_t>(edgeSearchAddr),
                                                reinterpret_cast<uint8_t*>(alt), 1, charPos,
                                                reinterpret_cast<float*>(pos), collDB);
        }
        if (edgeHit == 0)
            return hitResult;
    }

    AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(vcolRecord)))))
                 ->vColLinks)),
        charObj + offsetof(::manager::CharacterClass, vColEdgeFindLink));
    ccObj->vColDistance = ccObj->vColEdgeSearch.edgeDistance;
    // Both arms of the binary's 0.1 < edgeHeight test clear edgeEffectiveHeight (one through s1 + 0x98, s1 = cc + 0xE50).
    ccObj->vColEdgeSearch.edgeEffectiveHeight = 0.0f;
    return hitResult;
}

void GetCollisionDBCallBack(uint32_t* counterPtr, uint32_t listHandle, const float* inputAddr1, const float* inputAddr2,
                            float floatParam, uint32_t callbackFilter, uint32_t callback0, uint32_t callback1,
                            uint32_t callback2, void* userData);

// UNRECOVERABLE: floatParam's POSITION among the parameters. PS2 EABI draws GPR and FP
//   argument registers from independent pools, so f12 could sit at any index and the PS2 code
//   is byte-identical either way. CHOICE: index 5, immediately after the four GPR
//   pass-throughs, because that is where GetCollisionDBCallBack -- the only consumer of the
//   value -- already spells it. This function has no call site to keep consistent.
// Exact port of charrootdyn_getCollisionDBwithFunc (RETAIL MANAGER 0x40261560)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025BE38 -- the record gains +0x20 (motion bit 16, 1 with no motion)
// UPGRADED: mods -- charrootdyn_getCollisionDBwithFunc is hookable
inline void charrootdyn_getCollisionDBwithFunc(uint32_t* counterPtr, uint32_t listHandle, uint32_t inputAddr1,
                                               uint32_t inputAddr2, float floatParam, int32_t motionResource,
                                               uint32_t callbackFilter, uint32_t flagsOut) {
    AOM_MOD_HOOK(charrootdyn_getCollisionDBwithFunc, counterPtr, listHandle, inputAddr1, inputAddr2, floatParam,
                 motionResource, callbackFilter, flagsOut);
    uint32_t* flags8 = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(flagsOut));
    if (motionResource == 0) {
        for (int32_t i = 0; i < 8; i++)
            flags8[i] = 0;
        flags8[8] = 1;
    } else {
        uint32_t flags =
            ::kernel::ps2mem::ps2ptr<const ::manager::MotionKind>(static_cast<uint32_t>(motionResource))->motionFlags;
        flags8[0] = (flags >> 5) & 1;
        flags8[1] = (flags >> 6) & 1;
        flags8[2] = (flags >> 7) & 1;
        flags8[3] = (flags >> 10) & 1;
        flags8[4] = (flags >> 8) & 1;
        flags8[5] = (flags >> 9) & 1;
        flags8[6] = (flags >> 12) & 1;
        flags8[7] = (flags >> 14) & 1;
        flags8[8] = (flags >> 16) & 1;
    }

    bool skipException = false;
    if (flags8[0] && flags8[1] && flags8[2] && flags8[3] && flags8[4] && flags8[5] && flags8[6]) {
        skipException = flags8[7] != 0;
    }
    uint32_t exceptionHandler =
        skipException
            ? 0u
            : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionSlideExceptionCheck);

    GetCollisionDBCallBack(counterPtr, listHandle, reinterpret_cast<const float*>(static_cast<uintptr_t>(inputAddr1)),
                           reinterpret_cast<const float*>(static_cast<uintptr_t>(inputAddr2)), floatParam,
                           callbackFilter, 0u, 0u, exceptionHandler,
                           reinterpret_cast<void*>(static_cast<uintptr_t>(flagsOut)));
}

// Exact port of charrootdyn_getCollisionAttribute (PREVIEW MANAGER 0x4025DFC0)
// UPGRADED: mods -- charrootdyn_getCollisionAttribute is hookable
inline uint64_t charrootdyn_getCollisionAttribute(const uint8_t* geomPtr) {
    AOM_MOD_HOOK(charrootdyn_getCollisionAttribute, geomPtr);
    uint64_t result[2] = {};
    GetGeometryPointerSurfaceAttribute(result, reinterpret_cast<const ::manager::GeometryPointer*>(geomPtr));
    return result[0];
}

inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
// Exact port of charrootdyn_getCyclicCollisionDetectZYOneWayCB (RETAIL MANAGER 0x40263B50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E5B8 -- a new t0 argument reverses each ray (previous point to new)
// UPGRADED: mods -- charrootdyn_getCyclicCollisionDetectZYOneWayCB is hookable
// UNRECOVERABLE: where `radius` sits in the parameter list.  PS2 EABI fills the GPR argument pool (a0-a3,t0-t3 here)
// and the FP pool (f12 here) independently, so any spelling of `radius` assembles the same. CHOICE: `radius` FIRST --
// tie-breaker is the one call site (gamecore/player/player_colfit_effectors.h), which passes it first.
inline int32_t charrootdyn_getCyclicCollisionDetectZYOneWayCB(float radius, uint8_t* rayCtx, const uint8_t* posData,
                                                              const uint8_t* quatData, int32_t count, int32_t reverse,
                                                              int32_t* collDB, void* filterCB, int32_t filterParam) {
    AOM_MOD_HOOK(charrootdyn_getCyclicCollisionDetectZYOneWayCB, radius, rayCtx, posData, quatData, count, reverse,
                 collDB, filterCB, filterParam);
    using namespace vu0;

    // 4025E5C8/4025E630/4025E638: the sweep starts at -pi/4, mirrored when radius < 0.
    const float theta0 = (radius < 0.0f) ? (3.1415925f * 0.25f) : -(3.1415925f * 0.25f);

    const float invCount = ::vu0::ps2_div(1.0f, static_cast<float>(count));  // 4025E68C div.s f22,f20,f1

    // 4025E658-4025E6D4: the theta0 offset vector, at sp+16.
    alignas(16) float inVec0[4];
    {
        const int16_t a16 = static_cast<int16_t>(
            ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(theta0, 32768.0f), 3.1415925f)));  // 4025E674..4025E6A8
        inVec0[0] = 0.0f;                                                    // 4025E680 sw zero,16(sp)
        inVec0[1] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableSin(a16));  // 4025E6AC/B8/C0
        inVec0[2] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableCos(a16));  // 4025E6BC/C4/D4
        inVec0[3] = 1.0f;                                                    // 4025E6C8 swc1 f20,28(sp)
    }

    alignas(16) float prev[4];  // sp+0
    {                           // 4025E6DC-4025E754
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quatData), r0, r1, r2);
        store(prev, mat4_mul_vec4(r0, r1, r2, vmove_w(load(posData), VF00), load(inVec0)));
    }

    if (count <= 0)
        return 0;  // 4025E758 blez s5

    alignas(16) float inVec[4];     // sp+48 (s7)
    alignas(16) float cur[4] = {};  // sp+32 (s6)

    for (int32_t i = 0; i < count; ++i) {  // a0 = i, s1 = i+1
        // 4025E798-4025E7DC: the step angle, in the PS2 16-bit circle unit.  The subtraction
        // sits in the delay slot of the sign test, so it runs on both paths.
        float ang = ::vu0::ps2_fmul(::vu0::ps2_fmul(static_cast<float>(i + 1), 3.1415925f), invCount);  // 4025E7A8/AC
        ang = ::vu0::ps2_fsub(ang, 3.1415925f * 0.25f);  // 4025E7B4, f26 = 0x3F490FDA
        if (radius < 0.0f)
            ang = -ang;  // 4025E79C/B0/B8
        const int16_t a16 = static_cast<int16_t>(
            ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(ang, 32768.0f), 3.1415925f)));  // 4025E7BC..4025E7DC

        inVec[0] = 0.0f;                                                    // 4025E7C0 sw zero,48(sp)
        inVec[1] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableSin(a16));  // 4025E7E0/EC/F4
        inVec[2] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableCos(a16));  // 4025E7F0/7F8/804
        inVec[3] = 1.0f;                                                    // 4025E7FC swc1 f23,60(sp)

        {  // 4025E80C-4025E884
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatData), r0, r1, r2);
            store(cur, mat4_mul_vec4(r0, r1, r2, vmove_w(load(posData), VF00), load(inVec)));
        }

        // reverse == 0: a1 = the NEW point, a2 = the previous one; reverse != 0 swaps them.
        const float* const from = reverse != 0 ? prev : cur;
        const float* const to = reverse != 0 ? cur : prev;
        if (ClipCollisionFinderCallBack(rayCtx, from, reinterpret_cast<const int32_t*>(to), collDB, filterCB,
                                        filterParam) != nullptr) {
            return 1;
        }

        std::memcpy(prev, cur, 16);  // 4025E8B0/BC lq/sq
    }

    return 0;  // 4025E8C0
}

inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);
// Exact port of charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB (RETAIL MANAGER 0x40264020)
// UPGRADED: mods -- charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB is hookable
// RETAIL MANAGER
// 0x40264020.  RETAIL-ONLY: no such symbol in
// UNRECOVERABLE: the GPR-vs-FPR argument ORDER.  PS2 EABI draws a0..t0 and f12..f13 from
// independent pools, so any interleaving of the five integer and two float parameters compiles
// to identical PS2 code.  CHOICE: the five GPR arguments in a0,a1,a2,a3,t0 order followed by the
// two FP arguments in f12,f13 order -- tie-breaker: the one-way sibling directly above uses the
// same GPR-block-then-float layout, and this function is retail-only with no call site in the
// tree to constrain it.
inline int32_t charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB(uint8_t* rayCtx, const uint8_t* posData,
                                                                     const uint8_t* quatData, int32_t count,
                                                                     int32_t* collDB, float radius, float angleSpan) {
    AOM_MOD_HOOK(charrootdyn_getCyclicCollisionDetectZYOneWayComplexCB, rayCtx, posData, quatData, count, collDB,
                 radius, angleSpan);
    using namespace vu0;

    const float invCount = ::vu0::ps2_div(1.0f, static_cast<float>(count));  // 40264074 div.s f22,f20,f0

    // sp+32: the theta = 0 offset vector.  a0 = 0 for both table lookups (40264048 / 402640a4).
    alignas(16) float inVec0[4];                                       // sp+32
    inVec0[0] = 0.0f;                                                  // 4026409c sw zero,32(sp)
    inVec0[1] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableSin(0));  // 40264098/a0/ac
    inVec0[2] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableCos(0));  // 402640a8/b0/c0
    inVec0[3] = 1.0f;                                                  // 402640b4 swc1 f20,44(sp)

    // 40264140 sqc2 vf10,0(v1) then 40264144/50 lq/sq: BOTH chains start at the same point.
    alignas(16) std::uint8_t rays[0x60] = {};
    float* const prevPlus = reinterpret_cast<float*>(rays);        // sp+0
    float* const prevMinus = reinterpret_cast<float*>(rays + 16);  // sp+16
    {                                                              // 402640C4-40264140
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quatData), r0, r1, r2);
        store(prevPlus, mat4_mul_vec4(r0, r1, r2, vmove_w(load(posData), VF00), load(inVec0)));
    }
    std::memcpy(prevMinus, prevPlus, 16);

    if (count <= 0)
        return 0;  // 4026414c blez s8

    float* const inVec = reinterpret_cast<float*>(rays + 80);     // sp+80 (s4)
    float* const curPlus = reinterpret_cast<float*>(rays + 48);   // sp+48 (s6)
    float* const curMinus = reinterpret_cast<float*>(rays + 64);  // sp+64

    for (int32_t i = 0; i < count; ++i) {  // a1 = i, s3 = i+1
        // 40264160-402641B8: the step angle, in the PS2 16-bit circle unit.
        float ang =
            ::vu0::ps2_fmul(::vu0::ps2_fmul(angleSpan, static_cast<float>(i + 1)), invCount);  // 40264174 / 4026417c
        if (radius < 0.0f)
            ang = -ang;  // 40264170/78/80
        const int16_t a16 = static_cast<int16_t>(
            ::vu0::ps2_cvt_w_s(::vu0::ps2_div(::vu0::ps2_fmul(ang, 32768.0f), 3.1415925f)));  // 40264184..b8

        inVec[0] = 0.0f;                                                    // 4026419c swc1 f3,80(sp)
        inVec[1] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableSin(a16));  // 402641bc/c8/d0
        inVec[2] = ::vu0::ps2_fmul(radius, ::kernel::iosGetTableCos(a16));  // 402641cc/d4/e8
        inVec[3] = 1.0f;                                                    // 402641e4

        // +theta ray: (a1 = the NEW point, a2 = the previous one).
        {  // 402641EC-40264268
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatData), r0, r1, r2);
            store(curPlus, mat4_mul_vec4(r0, r1, r2, vmove_w(load(posData), VF00), load(inVec)));
        }
        if (ClipCollisionFinderCallBack(  // 40264290
                rayCtx, curPlus, reinterpret_cast<const int32_t*>(prevPlus), collDB,
                reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(&::collisionSurfTypeExclude30CB)), 0) != nullptr) {
            return 1;  // 40264298 -> 4026435c
        }

        // 402642A0/A4: mirror the offset by negating only its Y lane, then rebuild.
        inVec[1] = -inVec[1];
        {  // 402642A8-40264328
            vec4f r0, r1, r2;
            quat_matrix_rows(load(quatData), r0, r1, r2);
            store(curMinus, mat4_mul_vec4(r0, r1, r2, vmove_w(load(posData), VF00), load(inVec)));
        }

        // -theta ray: the operands are the other way round (a1 = previous, a2 = the NEW point).
        if (ClipCollisionFinderCallBack(  // 40264344
                rayCtx, prevMinus, reinterpret_cast<const int32_t*>(curMinus), collDB,
                reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(&::collisionSurfTypeExclude30CB)), 0) != nullptr) {
            return 1;  // 40264350 -> 4026435c
        }

        std::memcpy(prevPlus, curPlus, 16);    // 40264360/68 lq/sq
        std::memcpy(prevMinus, curMinus, 16);  // 40264364/70 lq/sq
    }

    return 0;  // 40264374
}

// Exact port of CheckCollisionColClass (PREVIEW MANAGER 0x4026B6D8):
// UPGRADED: mods -- CheckCollisionColClass is hookable
// No caller in the retail images; the second argument is a FogColClass: the function sits in the fog-col-man unit
// and repeats ExecFogColMan's inlined volume test field for field.
inline bool CheckCollisionColClass(const float* point, ::manager::FogColClass* colClass) {
    AOM_MOD_HOOK(CheckCollisionColClass, point, colClass);
    float matrixBuf[16];

    ::kernel::GetInverseMatrixFromQuaternionPos(matrixBuf, colClass->quaternion, colClass->position);

    uint32_t flags = colClass->flags;
    float overlapRatio;

    if ((flags & 1) != 0) {
        overlapRatio = GetRateInOutEllipticalSphereVolumeWithInverseMatrix(matrixBuf, point, colClass->inRange,
                                                                           colClass->outRange);
    } else if ((flags & 2) != 0) {
        overlapRatio = GetRateInOutCubeVolumeWithInverseMatrix(matrixBuf, point, colClass->inRange, colClass->outRange);
    } else {
        return false;
    }

    colClass->rate = overlapRatio;
    return overlapRatio >= 0.0f;
}

int32_t FlushCollisionWorkByWorkStruct(int32_t workStruct, int32_t count, int32_t param3,
                                       int32_t param4);  // 0x4029F290

// Exact port of FlushCollisionWork (RETAIL MANAGER 0x40277288)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026F478 -- layout class: collision data at +0x184, a pending retry at +0x174
// UPGRADED: mods -- FlushCollisionWork is hookable
inline int32_t FlushCollisionWork(int32_t obj) {
    AOM_MOD_HOOK(FlushCollisionWork, obj);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 400bf480-400bf4f8

    const uint32_t collLink = lc->collisionData.addr;
    if (collLink == 0) {
        return 0;
    }
    const int32_t work = static_cast<int32_t>(lc->collisionWork);
    if (work < 0) {
        return 0;  // 0x4027731C: the retry script still owns the slot
    }

    ::manager::CollisionDbHeader* const desc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(collLink)->header20.get();  // 400bf508
    return FlushCollisionWorkByWorkStruct(work, desc->groupCount, desc->multiDepSurfaceCount,
                                          desc->multiDepVertexCount);
}

// Exact port of GetLayoutClassCollisionBoundaryInfo (RETAIL MANAGER 0x40278558)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270740 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetLayoutClassCollisionBoundaryInfo is hookable
inline int GetLayoutClassCollisionBoundaryInfo(float* out, int32_t lcRaw) {
    AOM_MOD_HOOK(GetLayoutClassCollisionBoundaryInfo, out, lcRaw);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lcRaw));
    int32_t collLink = static_cast<int32_t>(lc->collisionData.addr);
    if (collLink != 0) {
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        const float* pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));
        out[0] = pos[0];
        out[1] = pos[1];
        out[2] = pos[2];
        out[3] = pos[3];
        ::manager::CollisionDbHeader* collInfo =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<std::uint32_t>(collLink))
                ->header20.get();
        out[3] = collInfo->boundRadius * lc->scale[0];
        return 0;
    }
    out[0] = 0;
    out[1] = 0;
    out[2] = 0;
    out[3] = 0;
    return -1;
}

// Exact port of GetLayoutObjCollisionEnableFlag (PREVIEW MANAGER 0x40270830):
// UPGRADED: mods -- GetLayoutObjCollisionEnableFlag is hookable
inline int32_t GetLayoutObjCollisionEnableFlag(int32_t obj) {
    AOM_MOD_HOOK(GetLayoutObjCollisionEnableFlag, obj);
    uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    ::manager::LayoutClass* layoutClass;

    switch (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        layoutClass = &reinterpret_cast<::manager::ScriptCharObj*>(objp)->scriptCharacter20.character70.layout;
        break;
    case ::kernel::kLayoutObj:
        layoutClass = &reinterpret_cast<::manager::LayoutObj*>(objp)->layout20;
        break;
    case ::kernel::kScriptLayoutObj:
        layoutClass = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            reinterpret_cast<uint8_t*>(&::manager::GetScriptLayoutClass(objp)->layout70)));
        break;
    case ::kernel::kSCameraObj:
        layoutClass = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(get_camera_obj_layout_class(dynamic_cast_to_camera_obj(objp))));
        break;
    case ::kernel::kLightObj:
        layoutClass =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(GetLightClass(objp)));
        break;
    default:
        layoutClass = nullptr;  // 400c08b0 daddu v0,zero,zero
        break;
    }

    // 400c08b4 `lb v0,443(v0)` runs for a 0 class too: the PS2 reads low RAM.
    return static_cast<int32_t>(static_cast<const int8_t>(layoutClass->collisionActive));
}

// Exact port of SetLayoutClassCollisionWorkAdr (PREVIEW MANAGER 0x402708c8):
// UPGRADED: mods -- SetLayoutClassCollisionWorkAdr is hookable
inline void SetLayoutClassCollisionWorkAdr(::manager::LayoutClass* layoutClass, int workAdr) {
    AOM_MOD_HOOK(SetLayoutClassCollisionWorkAdr, layoutClass, workAdr);
    layoutClass->collisionWork = workAdr;
}

// Exact port of DebugDispCollisionFinder (RETAIL MANAGER 0x402A90E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029CE50 -- collision finder: entries +0x8 -> +0xC; layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- DebugDispCollisionFinder is hookable
inline void DebugDispCollisionFinder(int* finder, int64_t drawMode, uint32_t drawFlag) {
    AOM_MOD_HOOK(DebugDispCollisionFinder, finder, drawMode, drawFlag);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    using namespace vu0;
    // (collGetVertexPoints3Full/Comp
    //  are forward-declared in the file-scope block above)

    // Get min of two counts
    int count = finderObj->entryCount;
    if (finderObj->capacity < count) {
        count = finderObj->capacity;
    }

    triangleDispSetup();
    // 0x400ECEBC jal [R_MIPS_26 'trianglePolyColor'] -- a0 = 1 (0x400ECEB0), and
    // 0x400ECEA8 `lui at,0xbf80` + `mtc1 at,f12` + three `mov.s` put -1.0f in f12..f15.
    // 0xBF800000 was the FLOAT BIT PATTERN, not four uint32 colour words.
    trianglePolyColor(1, -1.0f, -1.0f, -1.0f, -1.0f);

    // Draw collision points if mode < 2
    if (drawMode < 2 && count > 0) {
        uint32_t invertMode = static_cast<uint32_t>(drawMode) ^ 1;

        for (int i = 0; i < count; i++) {
            int* collisionEntry = ::kernel::ps2mem::ps2ptr<int>(
                static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(finderObj->entryArray.addr)) +
                                           static_cast<uintptr_t>(i * 8)));
            if (collisionEntry[0] == 0)
                continue;

            uint32_t triIndex = static_cast<uint32_t>(collisionEntry[1]) & ::manager::kCollisionSurfIndexMask;
            uint32_t meshIndex = (static_cast<uint32_t>(collisionEntry[1]) >> ::manager::kCollisionSurfGroupShift) &
                                 ::manager::kCollisionSurfGroupMask;

            static thread_local const std::uintptr_t s_outPtrs = ::kernel::ps2mem::createPartition(24, 0x10);
            int32_t* const outPtrs = reinterpret_cast<int32_t*>(s_outPtrs);
            std::memset(outPtrs, 0, 24);
            ::manager::LayoutClass* geoData =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collisionEntry[0])));

            if ((static_cast<uint32_t>(collisionEntry[1]) & ::manager::kCollisionSurfInGroup) == 0) {
                // Static geometry path (collGetVertexPoints3Full)
                ::manager::LayoutClass* geoStruct = geoData;
                ::manager::CollisionDbHeader* rootPtr =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(geoStruct->collisionData.addr)
                        ->header20.get();
                collGetVertexPoints3Full(
                    outPtrs, 0,
                    static_cast<int32_t>(geoStruct->collisionWork) +
                        static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geoStruct->collisionWork)->groups,
                    geoStruct->nodeMatrices4.addr, static_cast<int32_t>(rootPtr->groups.addr),
                    rootPtr->vertexGroupLists.addr,
                    static_cast<int32_t>(rootPtr->cornerSurfaces.addr) +
                        rootPtr->groups.get()[meshIndex].multiDepSurfaceSlots.get()[triIndex] * 0x40);
            } else {
                // Dynamic geometry path (collGetVertexPoints3Comp)
                collGetVertexPoints3Comp(outPtrs, 0, geoData, meshIndex, triIndex);
            }

            // Compute center point: (v0 + v1 + v2) — triangle centroid
            // VU0: lqc2 v0=*outPtrs[0], lqc2 v1=*outPtrs[1], vadd temp=v0+v1, lqc2 v2=*outPtrs[2], vadd center=temp+v2
            vec4f vv0 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(outPtrs[0])));
            vec4f vv1 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(outPtrs[1])));
            vec4f vv2 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(outPtrs[2])));
            vec4f center = vadd(vadd(vv0, vv1), vv2);

            float centerPoint[4];
            std::memcpy(centerPoint, &center, 12);
            centerPoint[3] = 1.0f;

            // Check distance to all other collision points
            bool collided = false;
            for (int j = 0; j < count; j++) {
                if (i == j)
                    continue;

                int* otherEntry = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(
                    static_cast<uintptr_t>(static_cast<uint32_t>(finderObj->entryArray.addr)) +
                    static_cast<uintptr_t>(j * 8)));
                if (otherEntry[0] == 0)
                    continue;

                uint32_t otherTri = static_cast<uint32_t>(otherEntry[1]) & ::manager::kCollisionSurfIndexMask;
                uint32_t otherMesh = (static_cast<uint32_t>(otherEntry[1]) >> ::manager::kCollisionSurfGroupShift) &
                                     ::manager::kCollisionSurfGroupMask;

                // Skip if same triangle or same object
                if ((static_cast<uint32_t>(collisionEntry[1]) & ::manager::kCollisionSurfIndexMask) == otherTri &&
                    collisionEntry[0] == otherEntry[0]) {
                    continue;
                }

                // Get other geometry point
                // The fetchers write 4-byte vertex words and take the block as one, so it is an
                // int32 block in the low-4GB arena (void* slots paired two words per read).
                static thread_local const std::uintptr_t s_otherPtrs = ::kernel::ps2mem::createPartition(24, 0x10);
                int32_t* const otherPtrs = reinterpret_cast<int32_t*>(s_otherPtrs);
                std::memset(otherPtrs, 0, 24);
                ::manager::LayoutClass* otherGeo =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(otherEntry[0])));

                if ((static_cast<uint32_t>(otherEntry[1]) & ::manager::kCollisionSurfInGroup) == 0) {
                    ::manager::LayoutClass* geoStruct = otherGeo;
                    ::manager::CollisionDbHeader* rootPtr =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(geoStruct->collisionData.addr)
                            ->header20.get();
                    collGetVertexPoints3Full(
                        otherPtrs, 0,
                        static_cast<int32_t>(geoStruct->collisionWork) +
                            static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geoStruct->collisionWork)->groups,
                        geoStruct->nodeMatrices4.addr, static_cast<int32_t>(rootPtr->groups.addr),
                        rootPtr->vertexGroupLists.addr,
                        static_cast<int32_t>(rootPtr->cornerSurfaces.addr) +
                            rootPtr->groups.get()[otherMesh].multiDepSurfaceSlots.get()[otherTri] * 0x40);
                } else {
                    collGetVertexPoints3Comp(otherPtrs, 0, otherGeo, otherMesh, otherTri);
                }

                // Compute other center
                vec4f ov0 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(otherPtrs[0])));
                vec4f ov1 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(otherPtrs[1])));
                vec4f ov2 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(otherPtrs[2])));
                vec4f otherCenter = vadd(vadd(ov0, ov1), ov2);

                float otherPoint[4];
                std::memcpy(otherPoint, &otherCenter, 12);
                otherPoint[3] = 1.0f;

                // Compute distance using VU0: sqrt((p1-p2)^2 dot xyz)
                // VU0: vsub diff=p1-p2, vmul sq=diff*diff, horizontal add x+y+z, vsqrt
                vec4f vp1, vp2;
                std::memcpy(&vp1, centerPoint, 16);
                std::memcpy(&vp2, otherPoint, 16);
                vec4f diff = vsub(vp1, vp2);
                vec4f sq = vmul(diff, diff);
                float distance = vu0::vsqrt(sq.x + sq.y + sq.z);

                if (distance < 0.1f) {
                    collided = true;
                    int drawCount = drawMode != 0 ? count : -1;
                    // Red color (collision detected) — debugDispCollisionRecord
                    // Ghidra: (0x3f000000, 0, 0x3f800000, 0x3f800000, 0, 0x3f000000, ptr, drawFlag, cnt)
                    // 9 args in Ghidra vs 10-param signature; pad with 0.0f for arg 7
                    debugDispCollisionRecord(
                        0.5f, 0.0f, 1.0f, 1.0f, 0.0f, 0.5f, 0.0f,
                        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
                            static_cast<uint32_t>(finderObj->entryArray.addr) + static_cast<uint32_t>(i * 8))),
                        static_cast<uint32_t>(drawFlag), drawCount);
                    break;
                }
            }

            if (!collided) {
                int drawCount = invertMode == 0 ? count : -1;
                // Green color (no collision) — debugDispCollisionRecord
                // Ghidra: (0x3e4ccccc, 0x3f199999, 1.0, 1.0, 0x3ecccccc, 0, 0x3dcccccc, ptr, drawFlag, cnt)
                debugDispCollisionRecord(
                    0.2f, 0.45f, 1.0f, 1.0f, 0.4f, 0.0f, 0.1f,
                    reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
                        static_cast<uint32_t>(finderObj->entryArray.addr) + static_cast<uint32_t>(i * 8))),
                    static_cast<uint32_t>(drawFlag), drawCount);
            }
        }
    }

    // Draw collision edges if mode < 3
    if (drawMode >= 3)
        return;

    // Set up rendering state
    glColor4f(0.0f, 1.0f, 0.0f, 1.0f);
    glLoadMatrixf(::UnitMatrix);  // LO16 UnitMatrix at 0x4029D274
    ::kernel::iosDlPushLayer(0x17);
    glBegin(2);
    glBlendFunc(5, 6);
    glZOffset(1.01f);
    glEnd();
    glBegin(8);
    glBlendFunc(5, 6);
    glEnd();
    glEnable(7);

    for (int i = 0; i < count; i++) {
        if (*::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(finderObj->entryArray.addr + i * 8)) == 0)
            continue;

        int32_t collisionData[16];
        // GetCollisionDBEdgeInfo(out, collResult): fills 3 edge entries from current collision result
        GetCollisionDBEdgeInfo(collisionData, finderObj->entryArray.addr + i * 8);

        for (int edgeIdx = 0; edgeIdx < 3; edgeIdx++) {
            // Edge validity flag: stored at collisionData[edgeIdx*4 + 3]
            // (Ghidra 0xf4 offset was relative to frame base, not array base;
            //  the flags and data are interleaved in the 16-entry output buffer)
            int32_t* edgeData = &collisionData[edgeIdx * 4 + 3];

            if (*edgeData != 0) {
                int32_t* edgeInfo = &collisionData[edgeIdx * 4];
                int axis = edgeInfo[2];
                uint32_t meshIdx =
                    (edgeInfo[1] >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
                uint32_t triIdx = edgeInfo[1] & ::manager::kCollisionSurfIndexMask;

                ::manager::LayoutClass* geoData =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])));
                // The fetchers write 4-byte vertex words and take the block as one, so it is an
                // int32 block in the low-4GB arena (void* slots paired two words per read).
                static thread_local const std::uintptr_t s_edgePtrs = ::kernel::ps2mem::createPartition(16, 0x10);
                int32_t* const edgePtrs = reinterpret_cast<int32_t*>(s_edgePtrs);

                if ((edgeInfo[1] & ::manager::kCollisionSurfInGroup) == 0) {
                    ::manager::LayoutClass* geoStruct = geoData;
                    ::manager::CollisionDbHeader* rootPtr =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(geoStruct->collisionData.addr)
                            ->header20.get();
                    collGetVertexPoints3Full(
                        edgePtrs, 0,
                        static_cast<int>(geoStruct->collisionWork) +
                            static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geoStruct->collisionWork)->groups,
                        geoStruct->nodeMatrices4.addr, static_cast<int>(rootPtr->groups.addr),
                        rootPtr->vertexGroupLists.addr,
                        static_cast<int>(rootPtr->cornerSurfaces.addr) +
                            rootPtr->groups.get()[meshIdx].multiDepSurfaceSlots.get()[triIdx] * 0x40);
                } else {
                    collGetVertexPoints3Comp(edgePtrs, 0, geoData, meshIdx, triIdx);
                }

                // Draw edge line
                static const int axisLookup[] = {0, 1, 2, 0};  // triEdgeNextVertex
                void* edgeStart =
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(edgePtrs[axis])));
                void* edgeEnd =
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(edgePtrs[axisLookup[axis]])));

                glBegin(1);
                glVertex3fv(static_cast<const float*>(edgeStart));
                glVertex3fv(static_cast<const float*>(edgeEnd));
                glEnd();
            }

            // Draw alternate colored edge
            bool overlap = GetCollisionEdgePointerOtherSideDBData(collisionData, &collisionData[edgeIdx * 4]);
            if (!overlap) {
                int32_t* edgeInfo = &collisionData[edgeIdx * 4];
                int axis = edgeInfo[2];
                uint32_t meshIdx = static_cast<uint32_t>(edgeInfo[1] >> ::manager::kCollisionSurfGroupShift) &
                                   ::manager::kCollisionSurfGroupMask;
                uint32_t triIdx = static_cast<uint32_t>(edgeInfo[1]) & ::manager::kCollisionSurfIndexMask;

                ::manager::LayoutClass* geoData =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(edgeInfo[0])));
                // The fetchers write 4-byte vertex words and take the block as one, so it is an
                // int32 block in the low-4GB arena (void* slots paired two words per read).
                static thread_local const std::uintptr_t s_altPtrs = ::kernel::ps2mem::createPartition(16, 0x10);
                int32_t* const altPtrs = reinterpret_cast<int32_t*>(s_altPtrs);

                if ((edgeInfo[1] & ::manager::kCollisionSurfInGroup) == 0) {
                    ::manager::LayoutClass* geoStruct = geoData;
                    ::manager::CollisionDbHeader* rootPtr =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(geoStruct->collisionData.addr)
                            ->header20.get();
                    collGetVertexPoints3Full(
                        altPtrs, 0,
                        static_cast<int>(geoStruct->collisionWork) +
                            static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(geoStruct->collisionWork)->groups,
                        geoStruct->nodeMatrices4.addr, static_cast<int>(rootPtr->groups.addr),
                        rootPtr->vertexGroupLists.addr,
                        static_cast<int>(rootPtr->cornerSurfaces.addr) +
                            rootPtr->groups.get()[meshIdx].multiDepSurfaceSlots.get()[triIdx] * 0x40);
                } else {
                    collGetVertexPoints3Comp(altPtrs, 0, geoData, meshIdx, triIdx);
                }

                static const int axisLookup[] = {0, 1, 2, 0};
                void* edgeStart = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(altPtrs[axis])));
                void* edgeEnd =
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(altPtrs[axisLookup[axis]])));

                // Red or yellow color depending on edge state
                if (*edgeData == 0) {
                    glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
                } else {
                    glColor4f(1.0f, 1.0f, 0.0f, 1.0f);
                }

                glBegin(1);
                glVertex3fv(static_cast<const float*>(edgeStart));
                glVertex3fv(static_cast<const float*>(edgeEnd));
                glEnd();
                glColor4f(0.0f, 1.0f, 0.0f, 1.0f);
            }
        }
    }

    glBegin(8);
    glZOffset(1.0f);
    glEnable(8);
    glBlendFunc(5, 6);
    glEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of iasmCalcCollisionMultiDepSurfBoundarySub (PREVIEW MANAGER 0x402A3910):
// UPGRADED: mods -- iasmCalcCollisionMultiDepSurfBoundarySub is hookable
inline void iasmCalcCollisionMultiDepSurfBoundarySub(float* out, const float* p1, const float* p2, const float* p3,
                                                     float scalar) {
    AOM_MOD_HOOK(iasmCalcCollisionMultiDepSurfBoundarySub, out, p1, p2, p3, scalar);
    using namespace vu0;

    vec4f vf4 = load(p1);  // 400f3910 lqc2 vf4,0(a1)
    vec4f vf5 = load(p2);  // 400f3914 lqc2 vf5,0(a2)
    vec4f vf6 = load(p3);  // 400f3918 lqc2 vf6,0(a3)
    vec4f vf8 = qmtc2(scalar);

    vec4f vf7 = vadd_xyz(vf4, vf5);
    vf7 = vadd_xyz(vf7, vf6);
    vf7 = vmulbc_xyz_x(vf7, vf8);

    vf4.x = vf4.x - vf7.x;
    vf4.y = vf4.y - vf7.y;
    vf4.z = vf4.z - vf7.z;
    vf4.x = vf4.x * vf4.x;
    vf4.y = vf4.y * vf4.y;
    vf4.z = vf4.z * vf4.z;
    vf4.x = vf4.x + vf4.y;  // 400f3938 0x4b042101 vaddbc.x.y — dest .x ONLY
    vf4.x = vf4.x + vf4.z;  // 400f393c 0x4b042102 vaddbc.x.z — dest .x ONLY

    vf5.x = vf5.x - vf7.x;
    vf5.y = vf5.y - vf7.y;
    vf5.z = vf5.z - vf7.z;
    vf5.x = vf5.x * vf5.x;
    vf5.y = vf5.y * vf5.y;
    vf5.z = vf5.z * vf5.z;
    vf5.x = vf5.x + vf5.y;
    vf5.x = vf5.x + vf5.z;

    // 400f3950 0x4b052210 vmaxbc.x.x vf8,vf4,vf5 — dest .x ONLY
    vf8.x = (vf4.x > vf5.x) ? vf4.x : vf5.x;

    vf6.x = vf6.x - vf7.x;
    vf6.y = vf6.y - vf7.y;
    vf6.z = vf6.z - vf7.z;
    vf6.x = vf6.x * vf6.x;
    vf6.y = vf6.y * vf6.y;
    vf6.z = vf6.z * vf6.z;
    vf6.x = vf6.x + vf6.y;
    vf6.x = vf6.x + vf6.z;

    // 400f3964 0x4b064210 vmaxbc.x.x vf8,vf8,vf6 — dest .x ONLY
    vf8.x = (vf8.x > vf6.x) ? vf8.x : vf6.x;

    // 400f3968 0x4a2801d8 vmulbc.w.x vf7,vf0,vf8 — dest 0001 = W ONLY; vf0.w = 1.0f.
    vf7.w = VF00.w * vf8.x;
    store(out, vf7);  // 400f396c sqc2 vf7,0(a0)
}

// Exact port of CalcCollisionMultiDepSurfBoundary (RETAIL MANAGER 0x402B0308)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3978 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- CalcCollisionMultiDepSurfBoundary is hookable
inline void CalcCollisionMultiDepSurfBoundary(float* out, int32_t layoutClassRaw, int32_t vertSurfIdx) {
    AOM_MOD_HOOK(CalcCollisionMultiDepSurfBoundary, out, layoutClassRaw, vertSurfIdx);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutClassRaw));
    ::manager::CollisionDbHeader* const collInfo =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(layoutClass->collisionData.addr)->header20.get();
    const int32_t skelBase = static_cast<int32_t>(layoutClass->collisionWork);

    // The fetchers write 4-byte vertex words and take the block as one, so it is an
    // int32 block in the low-4GB arena (void* slots paired two words per read).
    static thread_local const std::uintptr_t s_outPtrs = ::kernel::ps2mem::createPartition(16, 0x10);
    int32_t* const outPtrs = reinterpret_cast<int32_t*>(s_outPtrs);  // sp+0..sp+15
    std::memset(outPtrs, 0, 16);
    collGetVertexPoints3Full(outPtrs,          // 400f3990 a0 = sp
                             0,                // 400f3994 a1 = 0
                             skelBase + 0x28,  // 400f39a8 a2 = t0+40
                             ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(layoutClass->collisionWork)
                                 ->groups,  // 400f39ac a3 = *(t0+36)
                             layoutClass->nodeMatrices4.addr, static_cast<int32_t>(collInfo->groups.addr),
                             collInfo->vertexGroupLists.addr,
                             static_cast<int32_t>(collInfo->cornerSurfaces.addr) +  //              + (idx<<6)
                                 (vertSurfIdx << 6));

    const uint32_t kThirdBits = 0x3EAAAAAAu;
    float third;
    std::memcpy(&third, &kThirdBits, sizeof(third));

    // 400f39d4/d8/dc lw a0,0(sp) / lw v1,4(sp) / lw v0,8(sp) — three vertex POINTERS
    iasmCalcCollisionMultiDepSurfBoundarySub(
        out,
        reinterpret_cast<const float*>(reinterpret_cast<void*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(outPtrs[0])))),  // 400f39e0 lqc2 vf4,0(a0)
        reinterpret_cast<const float*>(reinterpret_cast<void*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(outPtrs[1])))),  // 400f39e4 lqc2 vf5,0(v1)
        reinterpret_cast<const float*>(reinterpret_cast<void*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(outPtrs[2])))),  // 400f39e8 lqc2 vf6,0(v0)
        third);                                                           // 400f39ec/f0 mfc1/qmtc2 -> vf8
}

// Exact port of GetCollisionDBNextSurfLinkComp (RETAIL MANAGER 0x402B05A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3D18 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBNextSurfLinkComp is hookable
inline int32_t GetCollisionDBNextSurfLinkComp(int32_t collResult) {
    AOM_MOD_HOOK(GetCollisionDBNextSurfLinkComp, collResult);
    int32_t* cr = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collResult));
    uint32_t packed = static_cast<uint32_t>(cr[1]);
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cr[0])));
    ::manager::CollisionDbHeader* collInfo =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
    return static_cast<int32_t>(
               collInfo->groups
                   .get()[(packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask]
                   .surfaces.addr) +
           (packed & ::manager::kCollisionSurfIndexMask) * 0x14 + 8;
}

// Exact port of GetCollisionDBNextSurfLink (RETAIL MANAGER 0x402B0620)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A3D90 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- GetCollisionDBNextSurfLink is hookable
inline int32_t GetCollisionDBNextSurfLink(int32_t collResult) {
    AOM_MOD_HOOK(GetCollisionDBNextSurfLink, collResult);
    int32_t* cr = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(collResult));
    uint32_t packed = static_cast<uint32_t>(cr[1]);
    uint32_t surfIdx = packed & ::manager::kCollisionSurfIndexMask;
    uint32_t groupIdx = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cr[0])));
    ::manager::CollisionDbHeader* collInfo =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
    const ::manager::CollisionDbGroup* const group = &collInfo->groups.get()[groupIdx];
    if (static_cast<int32_t>(packed) < 0) {
        // Compressed surface data
        return static_cast<int32_t>(group->surfaces.addr) + surfIdx * 0x34 + 0x0C;
    } else {
        // Full surface data
        return static_cast<int32_t>(collInfo->cornerSurfaces.addr) + group->multiDepSurfaceSlots.get()[surfIdx] * 0x40 +
               0x18;
    }
}
