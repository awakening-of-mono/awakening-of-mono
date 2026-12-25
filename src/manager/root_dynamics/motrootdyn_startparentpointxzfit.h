inline int setEdgePointRootQuaternion(uint8_t* charClass, uint8_t* plane);

inline int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);

inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass*, const float*, const float*);

inline void charrootdyn_getCompleteFittingYQFromYDir(float*, const void*, const float*);

inline void charrootdyn_getLimitMode(uint8_t*, uint8_t*);

inline void charrootdyn_parentpointxzfitstab(uint8_t*, uint8_t*, uint8_t*);

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);

// Exact port of OptimizeMotionOrient (RETAIL MANAGER 0x40257CC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253138 -- the motion kind fields are +0xD4/+0xD8, not +0xE4/+0xE8
// UPGRADED: mods -- OptimizeMotionOrient is hookable
inline void OptimizeMotionOrient(int32_t* listHead) {
    AOM_MOD_HOOK(OptimizeMotionOrient, listHead);
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t listAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(listHead));
    const ::kernel::ps2mem::BackRef<void> tag0 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(listAddr);
    uint32_t base = tag0.back() != 0 ? *ps2ptr<uint32_t>(listAddr - tag0.back()) : 0u;
    int32_t remaining =
        (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
    if (remaining == 0)
        return;
    base = tag0.back() != 0 ? *ps2ptr<uint32_t>(listAddr - tag0.back()) : 0u;
    uint32_t runStart = (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs : 0u;
    const uint32_t alwaysKind = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("MotionKind_ALWAYS"));
    uint32_t runKind = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(runStart);
        const uint32_t b = tag.back() != 0 ? *ps2ptr<uint32_t>(runStart - tag.back()) : 0u;
        if (b != 0 && b != undef)
            runKind = ps2ptr<::kernel::SheetHeader>(b)->dataAdrs +
                      ((*ps2ptr<uint32_t>(runStart) >> ::kernel::ps2mem::kBackRefIndexShift) &
                       ::kernel::ps2mem::kBackRefIndexMask) *
                          ps2ptr<::kernel::SheetHeader>(b)->type->recordSize;
    }
    remaining -= 2;
    uint32_t entry = runStart + 0x1Cu;
    if (remaining != -1) {
        do {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(entry);
            const uint32_t b = tag.back() != 0 ? *ps2ptr<uint32_t>(entry - tag.back()) : 0u;
            uint32_t entryKind = 0;
            if (b != 0 && b != undef)
                entryKind = ps2ptr<::kernel::SheetHeader>(b)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(b)->type->recordSize;
            if (entryKind != runKind && runKind != alwaysKind) {
                ps2ptr<::manager::MotionKind>(runKind)->shiftList = runStart;
                const int32_t words = static_cast<int32_t>((entry - 0x1Cu) - runStart) >> 2;
                ps2ptr<::manager::MotionKind>(runKind)->shiftCount =
                    static_cast<uint32_t>(words) * 0xB6DB6DB7u + 1u;  // mult (low word)
                runStart = entry;
                runKind = entryKind;
            }
            --remaining;
            entry += 0x1Cu;
        } while (remaining != -1);
    }
    if (runKind == alwaysKind)
        return;
    ps2ptr<::manager::MotionKind>(runKind)->shiftList = runStart;
    const int32_t words = static_cast<int32_t>((entry - 0x1Cu) - runStart) >> 2;
    ps2ptr<::manager::MotionKind>(runKind)->shiftCount = static_cast<uint32_t>(words) * 0xB6DB6DB7u + 1u;
}

#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_motion_request.h"
#include "../character/character_class_struct.h"

int32_t setupSingleAnimSlot(::manager::MotionChangeState* buf, ::manager::CharacterClass* animCC,
                            const ::manager::AnimationClass* snapshot, int32_t animPtr);
int32_t setupCrossfadeAnimSlot(::manager::MotionChangeState* buf, ::manager::CharacterClass* animCC,
                               const ::manager::AnimationClass* snapshot, int32_t animPtr, uint32_t matchVal);

// Exact port of PredictMotionChangeState (PREVIEW MANAGER 0x40253698)
// UPGRADED: mods -- PredictMotionChangeState is hookable
inline void PredictMotionChangeState(int32_t* out, int32_t objHandle, int32_t motionId) {
    AOM_MOD_HOOK(PredictMotionChangeState, out, objHandle, motionId);
    const uintptr_t charClass = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle))));  // 400A36B4
    ::manager::CharacterClass* const charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charClass);

    // 400A36C4..3740: eight ldl/ldr + sdl/sdr pairs, i.e. 0x40 unaligned bytes from +0x1C0.
    // The block handed on as a2 runs to sp+0x48 -- sp+0x40 and sp+0x44 are written below and
    // are NOT part of that copy.
    MotionChangeState* const state = reinterpret_cast<MotionChangeState*>(out);
    int32_t snapshot[18];
    std::memcpy(snapshot, charClassObj->animationClass, 0x40);
    snapshot[16] = motionId;            // 400A3748
    int32_t animPtr = snapshot[0];      // 400A3750
    snapshot[8] = 1;                    // 400A375C
    state->shiftFound = 0;              // 400A3764
    state->requestedMotion = motionId;  // 400A3768
    state->controlMode = 0;             // 400A376C
    snapshot[17] = 0;                   // 400A3774 delay slot

    int32_t result = ::manager::setupCrossfadeAnimSlot(
        state, charClassObj, reinterpret_cast<const ::manager::AnimationClass*>(snapshot), animPtr,
        static_cast<uint32_t>(motionId));  // 400A3770
    if (result < 0) {                      // 400A3778 bltzl
        return;
    }
    if (result != 0) {  // 400A3780 bnel
        return;
    }
    ::manager::setupSingleAnimSlot(state, charClassObj, reinterpret_cast<const ::manager::AnimationClass*>(snapshot),
                                   animPtr);  // 400A3794
}

extern void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

int32_t charrootdyn_getCyclicCollisionDetectZY(uint8_t* out_hit, uint8_t* motion_data, uint8_t* quat_ptr, int32_t count,
                                               uint8_t* collDB, float arcRadius);

#include "motrootdyn_startedgepoint_from_pendulum.h"

void computeCameraTransform(std::uint8_t* out, float radiusX, float radiusY, float radiusZ, std::uint8_t* plane,
                            std::uint8_t* hitRecords, std::uint8_t* hitResults, std::uint8_t* charClass,
                            std::int32_t noUpFlip, std::int32_t otherSide, std::int32_t rawEdgeQuat);

inline std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
inline void GetCollisionEdgePointerVertexPoint(int32_t* outBuf, const int32_t* edge);
// Exact port of charrootdyn_edgepointstab (RETAIL MANAGER 0x402686D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402630B0 -- a1 receives the edge plane; t3 and the two stack words
// select the edge-direction arm, the half turn and the unblended quaternion
// UPGRADED: mods -- charrootdyn_edgepointstab is hookable
inline uint32_t charrootdyn_edgepointstab(uint8_t* out, uint8_t* plane, uint8_t* hitRecords, uint8_t* hitResults,
                                          uint8_t* charClass, int32_t noUpFlip, int32_t otherSide, int32_t useEdgeDir,
                                          int32_t halfTurn, int32_t rawEdgeQuat, float radiusX, float radiusY,
                                          float radiusZ) {
    AOM_MOD_HOOK(charrootdyn_edgepointstab, out, plane, hitRecords, hitResults, charClass, noUpFlip, otherSide,
                 useEdgeDir, halfTurn, rawEdgeQuat, radiusX, radiusY, radiusZ);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    uint8_t* const edge = reinterpret_cast<uint8_t*>(&charClassObj->layout.geometryPointer);
    if (charClassObj->layout.geometryPointer.state != ::manager::kGeoPtrCollisionEdge)
        return 0;

    if (plane != nullptr)
        std::memcpy(plane, GetCollisionDBPlane(edge), 16);

    alignas(16) float sp0[4] = {};
    alignas(16) float edgeDir[4] = {};
    alignas(16) std::uint32_t edgeVerts[2] = {};
    if (useEdgeDir == 0) {
        computeCameraTransform(out, radiusX, radiusY, radiusZ, plane, hitRecords, hitResults, charClass, noUpFlip,
                               otherSide, rawEdgeQuat);
    } else {
        GetCollisionEdgePointerVertexPoint(reinterpret_cast<int32_t*>(edgeVerts),
                                           reinterpret_cast<const int32_t*>(edge));
        const vec4f edgeEnd = load(::kernel::ps2mem::ps2ptr<uint8_t>(edgeVerts[1]));
        const vec4f edgeStart = load(::kernel::ps2mem::ps2ptr<uint8_t>(edgeVerts[0]));
        store(edgeDir, vmove_xyz(edgeEnd, vsub(edgeEnd, edgeStart)));
        const vec4f dir = load(edgeDir);
        const vec4f yAx = load(::YUnitVector);
        vec4f c = vopmsub(vopmula(dir, yAx), yAx, dir);
        c.w = c.w - c.w;
        store(sp0, c);
        const vec4f v = load(sp0);
        store(sp0, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(out), sp0, ::YUnitVector);
    }

    if (halfTurn != 0) {
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(sp0, -32768, ::YUnitVector);
        store(out, quat_mul(load(sp0), load(out)));
    }
    return 1;
}

inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*, const float*);
// Exact port of motrootdyn_startedgepoint (RETAIL MANAGER 0x402689C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402632B8 -- class offsets; the collision DB copy is inlined
// UPGRADED: mods -- motrootdyn_startedgepoint is hookable
inline void motrootdyn_startedgepoint(int32_t obj_id, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startedgepoint, obj_id, charClass);
    uint8_t* const ccBytes = charClass;
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccBytes);
    auto refitOffset = [&]() {
        charrootdyn_getLocalOffsetFromParentGP(
            &cc->motionInterpRootOfs[0],
            reinterpret_cast<const float*>(static_cast<uintptr_t>(cc->layout.quatPtr.addr)),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(cc->layout.posPtr.addr)),
            reinterpret_cast<const float*>(&cc->layout.geometryPointer));
    };

    if (cc->vColFindInfo.linked != 0 && cc->vColEdgeSearch.found != 0) {
        (void)::manager::ParentLayoutObj(obj_id, &cc->vColEdgeSearch.geometryPointer);
        (void)setEdgePointRootQuaternion(ccBytes, nullptr);
        refitOffset();
        if (cc->vColEdgeSearch.hasUpperPlane != 0) {
            cc->parentEdgeSearch.hasUpperPlane = 1;
            std::memcpy(&cc->parentEdgeSearch.upperPlaneHit, &cc->vColEdgeSearch.upperPlaneHit, 4);
            std::memcpy(&cc->parentEdgeSearch.upperPlaneSurface, &cc->vColEdgeSearch.upperPlaneSurface, 4);
        } else {
            cc->parentEdgeSearch.hasUpperPlane = 0;
        }
    } else if (cc->parentEdgeSearch.found != 0) {
        (void)::manager::ParentLayoutObj(obj_id, &cc->parentEdgeSearch.geometryPointer);
        (void)setEdgePointRootQuaternion(ccBytes, nullptr);
        refitOffset();
    }

    ::manager::GeoDynamics* const geoDyn = cc->layout.geoDynamics.get();
    geoDyn->unused_8D = 0;
    geoDyn->lastHasGeometryPointer = 0;
}

// Exact port of motrootdyn_startparentpointxzfit_from_pendulum (RETAIL MANAGER 0x4026A108)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40264A40 -- character class offsets
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_from_pendulum is hookable
inline void motrootdyn_startparentpointxzfit_from_pendulum(int32_t obj, uint8_t* charClassBytes, uint8_t* params) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_from_pendulum, obj, charClassBytes, params);
    int32_t charClass = static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClassBytes));
    ::manager::CharacterClass* const charClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClass));

    // Load quaternion pointer at +0x13c
    int32_t quatPtr = static_cast<int32_t>(charClassObj->layout.quatPtr.addr);

    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->parentLocalOffset[0]);

    // Call GetGeometryPointerSurfacePlane: normalize quaternion at +0xc0
    const float* normalizedResult =
        GetGeometryPointerSurfacePlane(&reinterpret_cast<::manager::LayoutClass*>(charClassBytes)->geometryPointer);

    // Call charrootdyn_getCompleteFittingYQFromYDir: apply transformation (quat, normalized, quat)
    charrootdyn_getCompleteFittingYQFromYDir(
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quatPtr))), normalizedResult,
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quatPtr))));

    // Call charrootdyn_parentpointxzfitstab: delegate to standard xzfit
    charrootdyn_parentpointxzfitstab(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charClass)),
                                     ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                                         static_cast<int32_t>(charClassObj->animation.curAnimation.addr))),
                                     params);
}

extern "C" int32_t aomcc_charRootDyn_execGpChangeJudge(uint32_t ps2CodeWord, int32_t obj,
                                                       ::manager::GeometryPointer* gp);  // link_bridges.h

// Exact port of motrootdyn_startparentpointxzfit_internal (PREVIEW MANAGER 0x40264270)
// Name invented: not in the binary
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_internal is hookable
// PREVIEW body, kept on purpose: retail never calls it. All four retail callers tail-jump to
// motrootdyn_startparentpointxzfit_internalRetail (RETAIL MANAGER 0x40269A70), and its CharacterClass offsets
// are the preview layout: +0xA7C (lw) and +0xA80 (lb) are the gp-change judge func and flag, retail +0xA8C/+0xA90.
inline void motrootdyn_startparentpointxzfit_internal(int32_t obj_id, const float* target_pos) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_internal, obj_id, target_pos);
    using namespace vu0;

    // Stack frame: 384 bytes (-0x180)
    // In the low-4GB arena: frame slots go out as 4-byte words.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * (384), 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    uint8_t* sp = stack;
    ::manager::GeometryPointer* geometryPointer = reinterpret_cast<::manager::GeometryPointer*>(stack + 48);  // 0x30
    uint8_t* limitMode = stack + 128;                                                                         // 0x80
    uint8_t* detectPos = stack + 144;                                                                         // 0x90
    uint8_t* localOfs = stack + 160;                                                                          // 0xa0
    uint8_t* rotatedOfs = stack + 176;                                                                        // 0xb0
    uint8_t* retryRecord = stack + 192;                                                                       // 0xc0

    // Get character class (jal 0x002419e0 at 0x402642ac)
    ::manager::CharacterClass* cc = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id)));   // character class
    uint8_t* s1 = reinterpret_cast<uint8_t*>(&cc->slopeUpwardAngleAverage);  // +1728
    ::manager::CharacterClass* s1Obj = reinterpret_cast<::manager::CharacterClass*>(s1);

    charrootdyn_updateCharacterClassParentGeometry(cc, ::ZeroPoint, reinterpret_cast<const float*>(s1));

    uint8_t* rootQuat = ::kernel::ps2mem::ps2ptr<uint8_t>(  // 400b430c lw s3,316(s0)
        cc->layout.quatPtr.addr);                           // quaternion ptr
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* rootPos =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cc->layout.posPtr.addr));  // position ptr   (0x400b4314)
    float clipRadius = cc->turnSpeedScale;                                           // 0x400b42dc lwc1 f12,980(s0)

    int result = ClipCollisionFinderWithKeep4D(
        sp, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cc->layout.prevPosPtr.addr)), rootPos, clipRadius,
        reinterpret_cast<uint8_t*>(&cc->syncAddRootPosDelta[0]));

    // If result is non-zero, store sp[0] to position (0x400b42e8-0x400b42f4; v1 is *(s0+0x134)
    // reloaded at 0x400b42f0).
    if (result != 0) {
        vec4f v0 = load(sp);
        store(rootPos, v0);
    }

    vec4f vf5 = load(target_pos);                                   // 0x400b42f8 lqc2 vf5,0(s2)  (s2 still = a1_in)
    vec4f vf6 = load(s1);                                           // 0x400b42fc lqc2 vf6,0(s1)  (s1 = cc+0x6c0)
    vf5 = vec4f{vsub(vf5, vf6).x, vf5.y, vsub(vf5, vf6).z, vf5.w};  // vsub.xz
    store(sp, vf5);                                                 // 0x400b4304 sqc2 vf5,0(sp)

    // Get character class again (jal 0x002419e0 at 0x400b4310, a0 = s7 = obj_id).
    // s2/s3 are NOT re-read from this result — see the note at their initialisation.
    s1 = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id))));
    s1Obj = reinterpret_cast<::manager::CharacterClass*>(s1);
    ::manager::GeometryPointer* ccGeoPtr = reinterpret_cast<::manager::GeometryPointer*>(
        &s1Obj->layout.geometryPointer);  // +192  (0x400b4328 addiu s6,s1,192)

    // Copy data (jal 0x0025e0e8 at 0x40264324)
    charrootdyn_getLimitMode(limitMode, s1);

    // Copy more data (jal 0x002abc88 at 0x40264330)
    GetGeometryPointerPosition(reinterpret_cast<float*>(detectPos), ccGeoPtr);

    // Clear rotatedOfs (memset equivalent, 0x40264338-0x40264344)
    std::memset(rotatedOfs, 0, 16);

    // Copy first component from sp[0] to rotatedOfs[0] (0x4026434c-0x4026435c)
    *reinterpret_cast<float*>(rotatedOfs) = *reinterpret_cast<float*>(sp);

    // Copy rotatedOfs to localOfs (0x40264364-0x4026436c)
    vec4f temp = load(rotatedOfs);
    store(localOfs, temp);

    vec4f vf8 = load(localOfs);  // 0x400b4370 lqc2 vf8,0(v1)   v1 = sp+0xa0
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(rootQuat), vf14, vf15, vf16);  // 0x40264374..643e4
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    store(rotatedOfs, vmaddbc_w(acc, VF00, vf8));

    // Compute delta (0x400b43e8-0x400b43fc).  0x400b43f8 raw 0x4bc6296c = vsub.xyz, so the
    // w lane of sp+144 survives.
    vec4f vf5_144 = load(detectPos);
    vec4f vf6_176 = load(rotatedOfs);
    vf5_144 = vmove_xyz(vf5_144, vsub(vf5_144, vf6_176));
    store(detectPos, vf5_144);

    // === COLLISION LOOP (0x400b4400-0x400b44dc) ===

    // 0x400b4410 `addiu s0,t1,1728` REASSIGNS s0 to cc+0x6c0 (t1 = s1 = the character class);
    // the early-exit tail at 0x400b4550 passes THAT, not the first GetCharacterClass result.
    uint8_t* parentLocalOfs = reinterpret_cast<uint8_t*>(&s1Obj->slopeUpwardAngleAverage);
    uint8_t* collFinder = reinterpret_cast<uint8_t*>(&s1Obj->syncAddRootPosDelta[0]);  // 0x400b4408 t0 / 0x400b4470 s5

    // Get height from sp[8] and negate it (0x400b4404-0x400b4414)
    float probeHeight = *reinterpret_cast<float*>(sp + 8);  // height
    probeHeight = -probeHeight;

    int32_t hitResult = charrootdyn_getCyclicCollisionDetectZY(reinterpret_cast<uint8_t*>(geometryPointer), detectPos,
                                                               rootQuat, 4, collFinder, probeHeight);

    if (hitResult == 0) {
        if (s1Obj->layout.hasGeometryPointer == 0) {
            return;
        }
        // 0x400b4538-0x400b4560
        const float* result_ptr = GetGeometryPointerSurfacePlane(ccGeoPtr);
        charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(rootQuat), result_ptr,
                                                 reinterpret_cast<const float*>(rootQuat));
        charrootdyn_getLocalOffsetFromParentGP(
            reinterpret_cast<float*>(parentLocalOfs), reinterpret_cast<const float*>(rootQuat),
            reinterpret_cast<const float*>(rootPos), reinterpret_cast<const float*>(ccGeoPtr));
        return;
    }

    // hitResult != 0 -> 0x400b4428
    int32_t gpChangeJudge = *reinterpret_cast<int32_t*>(s1 + 0xa7c);  // lw s2,2684(s1)

    // 0x400b442c raw 0x52400032 = BEQL s2,zero,0x400b44f8 (straight to finalize).
    if (gpChangeJudge != 0) {
        // Call callback function (0x400b4438 jalr ra,s2; a0 = s7, a1 = sp+48)
        int cb_result =
            aomcc_charRootDyn_execGpChangeJudge(static_cast<uint32_t>(gpChangeJudge), obj_id, geometryPointer);

        // 0x400b4440 raw 0x5440002d = BNEL v0,zero,0x400b44f8 — non-zero also goes straight
        // to finalize.
        if (cb_result == 0) {
            // Iterative height adjustment loop (0x400b4448-0x400b44dc)
            float half = 0.5f;               // 0x400b4448 lui at,0x3f00
            probeHeight *= half;             // 0x400b445c mul.s f20,f20,f0
            float heightStep = probeHeight;  // 0x400b4468 (delay slot, always)
            float stepScale = half;          // 0x400b446c mov.s f22,f0

            int retriesLeft = *reinterpret_cast<int8_t*>(s1 + 0xa80) - 1;
            bool foundAny = false;

            while (retriesLeft != -1) {  // 0x400b4464 beq / 0x400b44d8 bne
                // 0x400b4490: a0=sp+192, a1=sp+144, a2=s3, a3=4, t0=s5, f12=f20
                int32_t test_hit = charrootdyn_getCyclicCollisionDetectZY(retryRecord, detectPos, rootQuat, 4,
                                                                          collFinder, probeHeight);

                // 0x400b44a4 `mul.s f21,f21,f22` is the delay slot of the plain `beq` at
                // 0x400b44a0, so it runs on EVERY iteration, before either arm.
                heightStep *= stepScale;

                if (test_hit != 0) {
                    int test_result = aomcc_charRootDyn_execGpChangeJudge(  // 0x400b44a8 jalr ra,s2
                        static_cast<uint32_t>(gpChangeJudge), obj_id,
                        reinterpret_cast<::manager::GeometryPointer*>(retryRecord));
                    if (test_result != 0) {
                        probeHeight += heightStep;  // 0x400b44bc add.s
                        CopyGeometryPointer(
                            geometryPointer,
                            reinterpret_cast<::manager::GeometryPointer*>(retryRecord));  // 0x400b44c0 jal 0x402ac6b8
                        foundAny = true;                                                  // 0x400b44c4 s4 = 1
                    } else {
                        probeHeight -= heightStep;  // 0x400b44d0 sub.s
                    }
                } else {
                    probeHeight -= heightStep;  // 0x400b44d0 sub.s
                }

                retriesLeft--;  // 0x400b44cc / 0x400b44d4
            }

            if (!foundAny) {
                CopyGeometryPointer(geometryPointer,
                                    ccGeoPtr);  // 0x400b44ec, a0=sp+48, a1=s6
            }
        }
    }

    (void)::manager::ParentLayoutObj(obj_id, geometryPointer);
    const float* result_geom = GetGeometryPointerSurfacePlane(geometryPointer);
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(rootQuat), result_geom,
                                             reinterpret_cast<const float*>(rootQuat));
    charrootdyn_parentpointxzfitstab(
        s1,  // 400b451c lw a1,448(a0), a0 = s1
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->animation.curAnimation.addr)), sp);
}

void motrootdyn_changehcol_from_xz(int32_t);

inline void motrootdyn_startparentpointxzfit_internalRetail(int32_t obj_id, const float* target_pos,
                                                            ::manager::GeometryPointer* copySrcOverride);

// Exact port of motrootdyn_startparentpointxzfit_from_xz (RETAIL MANAGER 0x4026A288)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40264AD8 -- the quaternion fit moved into the retail worker 0x40269A70, reached by a tail jump with a2 = 0
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_from_xz is hookable
inline void motrootdyn_startparentpointxzfit_from_xz(int32_t obj_id, uint8_t* charClassRaw, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_from_xz, obj_id, charClassRaw, params);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    charrootdyn_updateCharacterClassParentGeometry(charClass, ::ZeroPoint, &charClass->motionInterpRootOfs[0]);
    motrootdyn_changehcol_from_xz(obj_id);
    motrootdyn_startparentpointxzfit_internalRetail(obj_id, params, nullptr);
}

// Exact port of motrootdyn_setupPendulumWork (RETAIL MANAGER 0x4026A2E0), unnamed FUN_4026a2e0
// Name invented: not in the binary
// UPGRADED: mods -- motrootdyn_setupPendulumWork is hookable
inline void motrootdyn_setupPendulumWork(int32_t obj, uint8_t* charClassRaw, const float* params) {
    AOM_MOD_HOOK(motrootdyn_setupPendulumWork, obj, charClassRaw, params);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t layout = charClass->animation.curAnimation.addr;
    const uint32_t layoutKey = static_cast<uint32_t>(ps2ptr<::manager::MotionKind>(layout)->layoutRef);
    const uint32_t keyOffset = layoutKey & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t owner =
        keyOffset != 0 ? *ps2ptr<int32_t>(layout + offsetof(::manager::MotionKind, layoutRef) - keyOffset) : 0;
    uint32_t limitRec = 0;
    if (owner != 0 && owner != DldSysUndefSymbol) {
        const uint32_t table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr;
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs;
        limitRec = base + ((layoutKey >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                              ps2ptr<::kernel::SheetType>(table)->recordSize;
    }
    if (limitRec == 0) {
        limitRec = static_cast<const uint32_t>(charClass->defaultParentFitParams);
    }
    float limit = params[1];
    const float floorLimit = ps2ptr<::manager::MotRootDynPendulumSetupParam>(limitRec)->minSuspension;
    if (!(floorLimit < limit)) {
        limit = floorLimit;
    }

    const vec4f quat = load(ps2ptr<uint8_t>(charClass->layout.quatPtr.addr));
    store(charClass->pendulumWork.up, quat_axis_y(quat));

    uint8_t* const dir = reinterpret_cast<uint8_t*>(&charClass->layout.velocity[0]);
    {
        const vec4f v = load(dir);
        float lenSq = v.x * v.x;
        lenSq = lenSq + v.y * v.y;
        lenSq = lenSq + v.z * v.z;
        if (1.0f < lenSq) {
            const float invLen = ::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq));
            store(dir, vmulbc_xyz_x(load(dir), qmtc2(invLen)));
        }
    }

    store(charClass->pendulumWork.tipVelocity, load(dir));
    store(charClass->pendulumWork.tip, load(ps2ptr<uint8_t>(charClass->layout.prevPosPtr.addr)));
    alignas(16) float geoPos[4];
    GetGeometryPointerPosition(geoPos, &charClass->layout.geometryPointer);
    store(charClass->pendulumWork.midVelocity, load(dir));
    store(charClass->pendulumWork.mid, load(charClass->pendulumWork.tip));
    store(charClass->pendulumWork.rootVelocity, load(dir));

    // vmaddbc.xyz.w writes xyz only: w keeps geoPos[3].
    const vec4f half = qmtc2(0.5f);
    const float rest = VF00.w - half.x;
    const vec4f g = load(geoPos);
    const vec4f prev = load(charClass->pendulumWork.tip);
    const vec4f acc = vmulabc_x(g, half);
    store(reinterpret_cast<uint8_t*>(&charClass->pendulumWork.root[0]),
          vec4f{acc.x + prev.x * rest, acc.y + prev.y * rest, acc.z + prev.z * rest, g.w});

    charClass->pendulumSuspension = limit;
    charClass->pendulumSlideHit = 1;
    reinterpret_cast<int32_t&>(charClass->pendulumWork.gpFollowRatio) = 0;
    charClass->pendulumSuspensionVelocity = 0.0f;
}

inline void motrootdyn_parent_from_falldown(uint8_t* obj, uint8_t* charClass, int posArg);
inline void motrootdyn_startparentpointxzfit_internalRetail(int32_t obj_id, const float* target_pos,
                                                            ::manager::GeometryPointer* copySrcOverride);

inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*, const float*);
// Exact port of motrootdyn_startparentpointxzfit_from_falldown (RETAIL MANAGER 0x4026A1A8)
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_from_falldown is hookable
inline void motrootdyn_startparentpointxzfit_from_falldown(int32_t obj_id, uint8_t* charClass,
                                                           const float* target_pos) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_from_falldown, obj_id, charClass, target_pos);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    // 4026a1cc.  PS2 addresses are 32-bit, so routing obj_id / target_pos through the declared
    // uint8_t*/int parameter types is lossless in the 1:1 memory model.
    motrootdyn_parent_from_falldown(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id)), charClass,
                                    static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target_pos))));

    int32_t rootPosAddr;                           // the third arg below
    if (charClassObj->hColFindInfo.linked != 0) {  // 4026a1d4/4026a1dc
        (void)::manager::ParentLayoutObj(obj_id,   // 4026a1e4
                                         &charClassObj->hColFindInfo.geometryPointer);
        rootPosAddr = static_cast<int32_t>(charClassObj->layout.posPtr.addr);  // 4026a1f0
    } else if (charClassObj->layout.hasGeometryPointer != 0) {                 // 4026a1f8/4026a1fc
        rootPosAddr = static_cast<int32_t>(charClassObj->layout.posPtr.addr);  // 4026a200
    } else if (charClassObj->vColFindInfo.linked == 0) {                       // 4026a204/4026a208
        rootPosAddr = static_cast<int32_t>(charClassObj->layout.posPtr.addr);  // 4026a20c
    } else {
        (void)::manager::ParentLayoutObj(obj_id,  // 4026a214
                                         &charClassObj->vColFindInfo.geometryPointer);
        rootPosAddr = static_cast<int32_t>(charClassObj->layout.posPtr.addr);  // 4026a21c
    }

    // Same correction as the three sites above; see the note at the 0x400b32FC site.
    charrootdyn_getLocalOffsetFromParentGP(&charClassObj->motionInterpRootOfs[0],  // 4026a22c
                                           reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                                               static_cast<int32_t>(charClassObj->layout.quatPtr.addr)))),
                                           reinterpret_cast<const float*>(static_cast<uintptr_t>(
                                               static_cast<uint32_t>(rootPosAddr))),  // 4026a220/4026a228
                                           reinterpret_cast<const float*>(&charClassObj->layout.geometryPointer));

    // 4026a250 `j 0x40269a70` tail jump: a0 = s1 = obj_id (4026a230), a1 = s3 = the incoming
    // target_pos (4026a234, saved at 4026a1d0), a2 = 0 (4026a240).  See the banner -- this used
    // to call the PREVIEW helper from a RETAIL body.
    motrootdyn_startparentpointxzfit_internalRetail(obj_id, target_pos, nullptr);
}

// Exact port of motrootdyn_startparentpointxzfit_internalRetail (RETAIL MANAGER 0x40269A70), unnamed FUN_40269a70
// Name invented: not in the binary
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_internalRetail is hookable
inline void motrootdyn_startparentpointxzfit_internalRetail(int32_t obj_id, const float* target_pos,
                                                            ::manager::GeometryPointer* copySrcOverride) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_internalRetail, obj_id, target_pos, copySrcOverride);
    using namespace vu0;

    // Stack frame: 400 bytes (0x40269a70 addiu sp,sp,-400).  16-byte aligned because sqc2/lqc2
    // land on sp+0 / sp+0xa0 / sp+0xb0 / sp+0x90 and PS2 sp is quad-aligned.
    // In the low-4GB arena: frame slots go out as 4-byte words.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * (400), 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    uint8_t* sp = stack;
    ::manager::GeometryPointer* geometryPointer = reinterpret_cast<::manager::GeometryPointer*>(stack + 48);  // 0x30
    uint8_t* limitMode = stack + 128;                                                                         // 0x80
    uint8_t* detectPos = stack + 144;                                                                         // 0x90
    uint8_t* localOfs = stack + 160;                                                                          // 0xa0
    uint8_t* rotatedOfs = stack + 176;                                                                        // 0xb0
    uint8_t* retryRecord = stack + 192;                                                                       // 0xc0
    // sp+0x110 (272) is the third argument's spill slot (0x40269a8c sw / 0x40269cd8 lw).  It is
    // written once and read once, with nothing in between touching it, so on the host the
    // parameter IS that storage; no separate 4-byte cell is modelled.

    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id)));
    uint8_t* rootOfs = reinterpret_cast<uint8_t*>(&cc->motionInterpRootOfs[0]);  // 0x40269ac0 addiu s1,s0,1744
    ::manager::CharacterClass* s1Obj = reinterpret_cast<::manager::CharacterClass*>(rootOfs);

    // 0x40269acc charrootdyn_updateCharacterClassParentGeometry(s0, ZeroPoint, s1) -- a1 is a
    // POINTER to the whole 16-byte constant.
    charrootdyn_updateCharacterClassParentGeometry(cc, ::ZeroPoint, reinterpret_cast<const float*>(rootOfs));

    // 0x40269ad4-0x40269ae8: a1 = *(s0+0x138), a2 = *(s0+0x134), a0 = sp, f12 = *(s0+0x3e4),
    // a3 = s0+0xe20.  +0x134/+0x138 are `lw` -- 4-byte PS2 pointer fields; an 8-byte host read
    // would carry the neighbouring field in its upper word.
    float clipRadius = cc->collisionSphereRadius;
    int result = ClipCollisionFinderWithKeep4D(
        sp, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cc->layout.prevPosPtr.addr)),
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cc->layout.posPtr.addr)), clipRadius, cc->collisionFinder);

    // 0x40269aec-0x40269af8.  0x40269af4 RELOADS *(s0+0x134) into v1; the store is to that
    // reloaded pointer, not to the a2 the call consumed.
    if (result != 0) {
        vec4f quad = load(sp);
        store(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(cc->layout.posPtr.addr)), quad);
    }

    // 0x40269afc-0x40269b08.  0x40269b04 raw 0x4b46296c: dest field bits[24:21] = 1010, so
    // `vsub.xz` -- only x and z are written; y and w keep what came from target_pos.
    vec4f vf5 = load(target_pos);                                   // 0x40269afc lqc2 vf5,0(s2)  (s2 still = a1_in)
    vec4f vf6 = load(rootOfs);                                      // 0x40269b00 lqc2 vf6,0(s1)  (s1 = cc+0x6d0)
    vf5 = vec4f{vsub(vf5, vf6).x, vf5.y, vsub(vf5, vf6).z, vf5.w};  // vsub.xz
    store(sp, vf5);                                                 // 0x40269b08 sqc2 vf5,0(sp)

    // 0x40269b14 `lw s2,316(s0)` is the DELAY SLOT of the 0x40269b10 jal, so it reads s0 = the
    // FIRST GetCharacterClass result and executes before the second call returns.
    uint8_t* rootQuat =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cc->layout.quatPtr.addr));  // quaternion ptr
    rootOfs = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj_id))));
    s1Obj = reinterpret_cast<::manager::CharacterClass*>(rootOfs);          // 0x40269b10
    ::manager::GeometryPointer* ccGeoPtr = &s1Obj->layout.geometryPointer;  // 0x40269b28 addiu s7,s1,192

    charrootdyn_getLimitMode(limitMode, rootOfs);                               // 0x40269b24
    GetGeometryPointerPosition(reinterpret_cast<float*>(detectPos), ccGeoPtr);  // 0x40269b30
    std::memset(rotatedOfs, 0, 16);  // 0x40269b40 jal memset (a0=sp+176,a1=0,a2=16)

    // 0x40269b48-0x40269b64, byte moves in binary order.  After the memset the whole
    // sp+176..191 quad is zero, so sp+160..175 ends up (sp[0].x, 0, 0, 0).
    float offsetX = *reinterpret_cast<float*>(sp);
    uint64_t rotatedHi = *reinterpret_cast<uint64_t*>(rotatedOfs + 8);
    *reinterpret_cast<float*>(rotatedOfs) = offsetX;
    *reinterpret_cast<uint64_t*>(localOfs + 8) = rotatedHi;
    uint64_t rotatedLo = *reinterpret_cast<uint64_t*>(rotatedOfs);
    *reinterpret_cast<uint64_t*>(localOfs) = rotatedLo;

    // === VU0 QUATERNION-TO-MATRIX CONVERSION (0x40269b68-0x40269bdc) ===
    vec4f vf8 = load(localOfs);  // 0x40269b68 lqc2 vf8,0(a0)   a0 = sp+0xa0
    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(rootQuat), vf14, vf15, vf16);  // 0x40269b6c..69bdc
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    store(rotatedOfs, vmaddbc_w(acc, VF00, vf8));

    // 0x40269be0-0x40269bf4.  0x40269bf0 raw 0x4bc6296c = vsub.xyz, so sp+144's w survives.
    vec4f vf5_144 = load(detectPos);
    vec4f vf6_176 = load(rotatedOfs);
    vf5_144 = vmove_xyz(vf5_144, vsub(vf5_144, vf6_176));
    store(detectPos, vf5_144);

    // === COLLISION SWEEP (0x40269bf8-0x40269c18) ===
    uint8_t* collFinder = s1Obj->collisionFinder;            // 0x40269c00 addiu s4,s1,3616
    float probeHeight = -*reinterpret_cast<float*>(sp + 8);  // 0x40269bfc lwc1 f0,8(sp) / 0x40269c0c neg.s
    int32_t hitResult = charrootdyn_getCyclicCollisionDetectZY(reinterpret_cast<uint8_t*>(geometryPointer), detectPos,
                                                               rootQuat, 4, collFinder, probeHeight);

    // 0x40269c1c raw 0x50400042 = BEQL v0,zero,0x40269d28 -- branch-LIKELY, so its delay slot
    // `lw v0,292(s1)` runs ONLY on the taken arm; that is the value 0x40269d28 tests.
    if (hitResult == 0) {
        // 0x40269d28 `beq v0,zero,0x40269d5c` (PLAIN in retail; preview 0x40264530 was a beql).
        if (s1Obj->layout.hasGeometryPointer != 0) {
            const float* plane = GetGeometryPointerSurfacePlane(ccGeoPtr);  // 0x40269d30/0x40269d34
            charrootdyn_getCompleteFittingYQFromYDir(
                reinterpret_cast<float*>(rootQuat), plane,
                reinterpret_cast<const float*>(rootQuat));  // 0x40269d38-0x40269d44
            // 0x40269d48-0x40269d54.  `lw a1,448(a0)` is a 4-byte PS2 pointer field.
            charrootdyn_parentpointxzfitstab(
                rootOfs, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->animation.curAnimation.addr)), sp);
        }
        return;
    }

    // hitResult != 0 -> 0x40269c24
    int32_t gpChangeJudge = s1Obj->parentPointXZFitGpChangeJudgeFunc;  // 0x40269c24 lw s3,2700(s1)

    // 0x40269c28 `beq s3,zero,0x40269d04` -- a null callback skips straight to the finalize
    // pair, doing NO CopyGeometryPointer.
    if (gpChangeJudge != 0) {
        int cb_result = aomcc_charRootDyn_execGpChangeJudge(static_cast<uint32_t>(gpChangeJudge), obj_id,
                                                            geometryPointer);  // 0x40269c30 jalr ra,s3 (a1=sp+48)

        // 0x40269c38 `bne v0,zero,0x40269d08` -- a non-zero callback also skips to finalize.
        if (cb_result == 0) {
            float half = 0.5f;                                          // 0x40269c40 lui at,0x3f00
            int32_t retriesLeft = s1Obj->parentPointXZFitGpChangeFlag;  // 0x40269c4c lb
            bool foundAny = false;                                      // 0x40269c50
            probeHeight *= half;                                        // 0x40269c54 mul.s f20,f20,f0
            retriesLeft -= 1;                                           // 0x40269c58
            float heightStep = probeHeight;                             // 0x40269c60 (delay slot, always)
            // 0x40269c64 `mov.s f22,f0` sits on the NOT-taken arm of 0x40269c5c, i.e. it runs
            // only when the loop is entered.  f22 is read nowhere else, so hoisting it above
            // the test is observationally identical.
            float stepScale = half;

            while (retriesLeft != -1) {  // 0x40269c5c beq / 0x40269cc8 bne
                // 0x40269c6c-0x40269c84: a0=sp+192, a1=sp+144, a2=s2, a3=4, t0=s4, f12=f20.
                int32_t test_hit = charrootdyn_getCyclicCollisionDetectZY(retryRecord, detectPos, rootQuat, 4,
                                                                          collFinder, probeHeight);

                // 0x40269c94 `mul.s f21,f21,f22` is the delay slot of the PLAIN beq at
                // 0x40269c90, so it runs on EVERY iteration before either arm.
                heightStep *= stepScale;

                if (test_hit != 0) {  // 0x40269c90 beq v0,zero
                    int test_result =
                        aomcc_charRootDyn_execGpChangeJudge(static_cast<uint32_t>(gpChangeJudge), obj_id,
                                                            reinterpret_cast<::manager::GeometryPointer*>(
                                                                retryRecord));  // 0x40269c88/0x40269c8c/0x40269c98
                    if (test_result != 0) {                                     // 0x40269ca0 beq v0,zero
                        probeHeight += heightStep;                              // 0x40269cac add.s
                        CopyGeometryPointer(geometryPointer,
                                            reinterpret_cast<::manager::GeometryPointer*>(retryRecord));  // 0x40269cb0
                        foundAny = true;                                                                  // 0x40269cb4
                        retriesLeft -= 1;                                                                 // 0x40269cbc
                    } else {
                        probeHeight -= heightStep;  // 0x40269cc0 sub.s
                        retriesLeft -= 1;           // 0x40269cc4
                    }
                } else {
                    probeHeight -= heightStep;  // 0x40269cc0 sub.s
                    retriesLeft -= 1;           // 0x40269cc4
                }
            }

            // 0x40269cd0 `bne s5,zero,0x40269d08`.
            if (!foundAny) {
                // *** THE RETAIL-ONLY THIRD ARGUMENT ***  0x40269cd8 `lw v0,272(sp)` reloads the
                // spilled a2; 0x40269cdc `beq v0,zero,0x40269cf8` picks the source.  Preview
                // 0x402644e8 has only the s6 (= this build's s7) arm.
                if (copySrcOverride != nullptr) {
                    CopyGeometryPointer(geometryPointer,
                                        copySrcOverride);  // 0x40269ce4/0x40269ce8
                } else {
                    CopyGeometryPointer(geometryPointer,
                                        ccGeoPtr);  // 0x40269cf8-0x40269d00
                }
            }
        }
    }

    // Finalize (0x40269d04-0x40269d1c).  Every path reaching 0x40269d08 has a0 = s6 = obj_id
    // (0x40269c2c / 0x40269c3c / 0x40269cd4 / 0x40269cf0 / 0x40269d04) and the jal's own delay
    // slot 0x40269d0c sets a1 = sp+48.
    (void)::manager::ParentLayoutObj(obj_id, geometryPointer);
    // 0x40269d10-0x40269d1c.  `lw a1,448(a0)` -- 4-byte PS2 pointer field.  Retail goes straight
    // here from ParentLayoutObj; preview interposed GetGeometryPointerSurfacePlane +
    // charrootdyn_getCompleteFittingYQFromYDir.
    charrootdyn_parentpointxzfitstab(
        rootOfs, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->animation.curAnimation.addr)), sp);
}

// Exact port of motrootdyn_startparentpointxzfit_from_xzfit (RETAIL MANAGER 0x4026A258)
// UPGRADED: mods -- motrootdyn_startparentpointxzfit_from_xzfit is hookable
inline void motrootdyn_startparentpointxzfit_from_xzfit(int32_t obj_id, uint8_t* charClassRaw,
                                                        const float* target_pos) {
    AOM_MOD_HOOK(motrootdyn_startparentpointxzfit_from_xzfit, obj_id, charClassRaw, target_pos);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    // 4026a268/4026a26c/4026a270/4026a278: a2 defaults to 0 and `movn` overwrites it with
    // charClass + 0xac0 only when *(charClass + 0xb0c) is non-zero.  `lw` -- a 4-byte field.
    uint8_t* copySrcOverride = (charClass->xzFitSecureParent.linked != 0)
                                   ? reinterpret_cast<uint8_t*>(&charClass->xzFitSecureParent)
                                   : nullptr;

    // 4026a27c tail jump into the unnamed retail helper, with a1 = the incoming a2.
    motrootdyn_startparentpointxzfit_internalRetail(obj_id, target_pos,
                                                    reinterpret_cast<::manager::GeometryPointer*>(copySrcOverride));
}
