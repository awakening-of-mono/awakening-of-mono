#include "../character/character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "../motion/motion_kind_struct.h"
inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass*, const float*, const float*);
inline void charrootdyn_getForceLimitMode(uint8_t*, ::manager::CharacterClass*);
inline int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset,
                                               const float* localOffset);
// 0x402AC178, reconciled against its body:
// a0 is ONE 32-byte out block (quat @+0, pos @+0x10), a1 the geometry pointer.
extern void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
inline void GetMatrixFromQuatPos(float*, const float*);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

inline void motrootdyn_parent_from_falldown(uint8_t* obj, uint8_t* charClass, int posArg);

// Exact port of motrootdyn_startxzfit_from_falldown (RETAIL MANAGER 0x40270BD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402682C0 -- the parent and quaternion fit moved into motrootdyn_parent_from_falldown
// UPGRADED: mods -- motrootdyn_startxzfit_from_falldown is hookable
// a2 is forwarded to both callees and neither reads it.
inline void motrootdyn_startxzfit_from_falldown(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_from_falldown, obj, charClass);
    motrootdyn_parent_from_falldown(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), charClass, 0);
    motrootdyn_startxzfit(obj, charClass);
}

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer*);
inline int32_t ParentLayoutObj(int32_t, ::manager::GeometryPointer*);
inline int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t*, ::manager::GeometryPointer*, float,
                                                                        float, uint8_t*, uint8_t*, uint8_t*);
void SetLayoutClassRootQuaternion(uint8_t*, const float*);
inline void charrootdyn_getLocalYGlobalXZOffsetFromParentGP(uint8_t*, uint8_t*, uint8_t*, uint8_t*,
                                                            ::manager::GeometryPointer*);
inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* cc);
inline void charrootdyn_getNoLimitMode(int32_t* out, int32_t cc);
inline void charrootdyn_getForceNoLimitMode(uint32_t* result, uint8_t* charClass);
extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord, ::manager::GeometryPointer* a0);
extern int DldSysUndefSymbol;
inline int32_t UnlinkSecureParentInfo(int32_t info);
inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*, const float*);

// Exact port of motrootdyn_startxzfit_from_xz (RETAIL MANAGER 0x4026E3B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402685D8 -- getLimitMode under the layout entry's bits, getLocalOffsetFromParentGP, the slide/pendulum records seeded from the entry and the root offset
// UPGRADED: mods -- motrootdyn_startxzfit_from_xz is hookable
inline void motrootdyn_startxzfit_from_xz(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_from_xz, obj, charClass);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) std::uint8_t limitMode[0xC] = {};
    alignas(16) float targetCopy[4] = {};
    alignas(16) float entryTarget[4] = {};
    uint8_t* const cc = charClass;
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    uint8_t* const rootOffset = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    ::manager::GeometryPointer* const parentGeo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    auto quatPtr = [&] { return ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr); };
    auto layoutEntry = [&]() -> uint32_t {
        const uint32_t layout = ccObj->animation.curAnimation.addr;
        const uint32_t layoutKey = static_cast<uint32_t>(ccObj->animation.curAnimation->layoutRef);
        const uint32_t keyOffset = layoutKey & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t owner =
            keyOffset != 0 ? *ps2ptr<int32_t>(layout + offsetof(::manager::MotionKind, layoutRef) - keyOffset) : 0;
        if (owner == 0 || owner == DldSysUndefSymbol)
            return 0;
        const uint32_t table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr;
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs;
        return base + ((layoutKey >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          ps2ptr<::kernel::SheetType>(table)->recordSize;
    };

    charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, reinterpret_cast<const float*>(rootOffset));

    ::manager::CharacterClass* const objClass =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (objClass->hColFindInfo.linked != 0) {
        ::manager::GeometryPointer* const pendGeo = &objClass->hColFindInfo.geometryPointer;
        const float* const planeA = GetGeometryPointerSurfacePlane(&objClass->layout.geometryPointer);
        const float* const planeB = GetGeometryPointerSurfacePlane(pendGeo);
        auto dotX = [&] {
            const vec4f vf7 = vaddbc_w(VF00, VF00);
            const vec4f vf6 = vmul(load(planeA), load(planeB));
            vec4f acc = vaddbc_x(VF00, vf6);
            acc = vmaddabc_y(acc, vf7, vf6);
            return vmaddbc_z(acc, vf7, vf6).x;
        };
        float diff;
        if (ps2_fsub(dotX(), 1.0f) < 0.0f)
            diff = -ps2_fsub(dotX(), 1.0f);
        else
            diff = ps2_fsub(dotX(), 1.0f);
        if (diff < 0x1.0624dcp-10f)  // 0x3A83126E, one ulp below 0.001f
            ParentLayoutObj(obj, pendGeo);
    }

    const uint32_t entry = layoutEntry();
    charrootdyn_getLimitMode(limitMode, cc);
    if (entry != 0) {
        uint32_t entryBits = ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->limitModeFlags;
        if ((entryBits & 1u) != 0) {
            charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
            entryBits = ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->limitModeFlags;
        }
        if (((entryBits >> 1) & 1u) != 0) {
            charrootdyn_getNoLimitMode(reinterpret_cast<int32_t*>(limitMode),
                                       static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cc)));
            entryBits = ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->limitModeFlags;
        }
        if (((entryBits >> 2) & 1u) != 0) {
            const uint32_t judge = ccObj->parentPlaneDiscontinuousJudgeFunc;
            if (judge != 0 && ccObj->layout.hasGeometryPointer != 0 &&
                aomcc_avgNormal_execPlaneJudge(judge, parentGeo) == 0) {
                charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
            }
        }
    }
    const float slopeLimit = ccObj->fitSlopeLimit;
    charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(quatPtr(), parentGeo, slopeLimit, slopeLimit,
                                                             ccObj->collisionFinder, quatPtr(), limitMode);
    SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(quatPtr()));
    charrootdyn_getLocalOffsetFromParentGP(
        reinterpret_cast<float*>(rootOffset), reinterpret_cast<const float*>(quatPtr()),
        ps2ptr<const float>(ccObj->layout.posPtr.addr), reinterpret_cast<const float*>(parentGeo));

    store(ccObj->rootQuaternion, quat_mul(load(ccObj->rootQuatOffset), load(quatPtr())));
    store(ccObj->slideVector, load(::ZeroVector));

    const uint32_t entry2 = layoutEntry();
    if (entry2 != 0 && ((ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry2)->fitFlags >> 1) & 1u) != 0) {
        // The four floats are staged through sp+0x20 and sp+0x10 before the quadword store.
        std::memcpy(entryTarget, ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry2)->fitVec, 16);
        std::memcpy(targetCopy, entryTarget, 16);
        std::memcpy(ccObj->xzFitWork.fitVec, targetCopy, 16);
    } else {
        std::memset(ccObj->xzFitWork.fitVec, 0, 16);
    }
    reinterpret_cast<int32_t&>(ccObj->xzFitWork.fitProgress) = 0;
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ccObj->xzFitSecureParent)));
    std::memset(ccObj->xzFitWork.fitOffset, 0, 16);
    std::memcpy(ccObj->xzFitWork.fitOffset, rootOffset, 16);
    reinterpret_cast<int32_t&>(ccObj->xzFitWork.fitOffset[1]) = 0;
    const float zero = ccObj->xzFitWork.fitOffset[1];
    *reinterpret_cast<float*>(rootOffset) = zero;
    *reinterpret_cast<float*>(rootOffset + 8) = zero;
}

// Exact port of motrootdyn_changehcol_from_xz (RETAIL MANAGER 0x40270960)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269370 -- character class offsets
// UPGRADED: mods -- motrootdyn_changehcol_from_xz is hookable
inline void motrootdyn_changehcol_from_xz(int32_t obj) {
    AOM_MOD_HOOK(motrootdyn_changehcol_from_xz, obj);
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));  // 400b9384
    if (cc->hColFindInfo.linked == 0)
        return;                                                                // 400b938c/94
    const uintptr_t hcolGeo = reinterpret_cast<uintptr_t>(&cc->hColFindInfo);  // 400b9390 (s1)

    const float* pa = GetGeometryPointerSurfacePlane(&cc->layout.geometryPointer);  // 400b9398/9c (s0)
    const float* pb = GetGeometryPointerSurfacePlane(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(hcolGeo));  // 400b93a4/a8 (v1)

    // 400b93b4..400b93d4 -- lqc2 both planes, xyz dot, read lane x.
    float dot = pa[0] * pb[0] + pa[1] * pb[1] + pa[2] * pb[2];
    float diff = dot - 1.0f;  // 400b93d8..e4

    float mag;
    if (diff < 0.0f) {  // 400b93e8/ec c.olt.s/bc1f
        // 400b93f4..400b9420: the dot is recomputed, then negated.
        float dot2 = pa[0] * pb[0] + pa[1] * pb[1] + pa[2] * pb[2];
        mag = -(dot2 - 1.0f);  // 400b9418/1c/20 neg.s
    } else {
        // 400b9428..400b944c: the dot is recomputed, kept as-is.
        float dot3 = pa[0] * pb[0] + pa[1] * pb[1] + pa[2] * pb[2];
        mag = dot3 - 1.0f;  // 400b944c
    }

    if (mag < 0x1.0624dcp-10f) {  // 400b9450..60 (0x3A83126E)
        ParentLayoutObj(obj, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(hcolGeo));  // 400b9468..7c tail j
    }
}

// Exact port of motrootdyn_startxzfit_common (RETAIL MANAGER 0x40270A90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402694A0 -- class offsets; the secure-parent target from the layout entry,
// and the parent record and pendulum work are reset
// UPGRADED: mods -- motrootdyn_startxzfit_common is hookable
inline void motrootdyn_startxzfit_common(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_common, charClass);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const vec4f quat = load(ps2ptr<uint8_t>(charClass->layout.quatPtr.addr));
    store(charClass->rootQuaternion, quat_mul(load(charClass->rootQuatOffset), quat));
    store(charClass->slideVector, load(::ZeroVector));

    const uint32_t layout = charClass->animation.curAnimation.addr;
    const uint32_t layoutKey = static_cast<uint32_t>(charClass->animation.curAnimation->layoutRef);
    const uint32_t keyOffset = layoutKey & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t owner =
        keyOffset != 0 ? *ps2ptr<int32_t>(layout + offsetof(::manager::MotionKind, layoutRef) - keyOffset) : 0;
    uint32_t entry = 0;
    if (owner != 0 && owner != DldSysUndefSymbol) {
        const uint32_t table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr;
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs;
        entry = base + ((layoutKey >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                           ps2ptr<::kernel::SheetType>(table)->recordSize;
    }
    if (entry != 0 && ((ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitFlags >> 1) & 1u) != 0) {
        std::memcpy(charClass->xzFitWork.fitVec, ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitVec, 16);
    } else {
        std::memset(charClass->xzFitWork.fitVec, 0, 16);
    }
    reinterpret_cast<int32_t&>(charClass->xzFitWork.fitProgress) = 0;
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&charClass->xzFitSecureParent)));
    std::memset(charClass->xzFitWork.fitOffset, 0, 16);
}

extern int32_t* charrootdyn_findLocalYGeometryPoint(uint8_t*, uint8_t*, uint8_t*, uint8_t*, float);
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp);

// Exact port of xzfitStartFromGeometryPoint (RETAIL MANAGER 0x4026E788)
// Name invented: not in the binary
// UPGRADED: mods -- xzfitStartFromGeometryPoint is hookable
inline void xzfitStartFromGeometryPoint(int32_t obj, uint8_t* cc, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(xzfitStartFromGeometryPoint, obj, cc, geo);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float targetCopy[4] = {};
    alignas(16) float entryTarget[4] = {};
    alignas(16) float invWorldMat[16] = {};
    alignas(16) float worldMat[16] = {};
    alignas(16) float gpPoint[4] = {};
    alignas(16) float planeOfs[4] = {};
    uint8_t* const parentRecord = reinterpret_cast<uint8_t*>(&ccObj->xzFitWork.fitVec[0]);

    xzfitParentToLocalYPoint(obj, cc);
    uint8_t* quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    store(ccObj->rootQuaternion, quat_mul(load(ccObj->rootQuatOffset), load(quat)));
    store(ccObj->slideVector, load(::ZeroVector));

    const uint32_t layout = ccObj->animation.curAnimation.addr;
    const uint32_t layoutKey = static_cast<uint32_t>(ccObj->animation.curAnimation->layoutRef);
    const uint32_t keyOffset = layoutKey & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t owner =
        keyOffset != 0 ? *ps2ptr<int32_t>(layout + offsetof(::manager::MotionKind, layoutRef) - keyOffset) : 0;
    uint32_t entry = 0;
    if (owner != 0 && owner != DldSysUndefSymbol) {
        const uint32_t table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->type.addr;
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(owner))->dataAdrs;
        entry = base + ((layoutKey >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                           ps2ptr<::kernel::SheetType>(table)->recordSize;
    }
    if (entry != 0 && ((ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitFlags >> 1) & 1u) != 0) {
        // The four floats are staged through sp+0x10 and sp+0x00 before the quadword store.
        std::memcpy(entryTarget, ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitVec, 16);
        std::memcpy(targetCopy, entryTarget, 16);
        std::memcpy(parentRecord, targetCopy, 16);
    } else {
        std::memset(parentRecord, 0, 16);
    }
    reinterpret_cast<int32_t&>(ccObj->xzFitWork.fitProgress) = 0;
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ccObj->xzFitSecureParent)));
    std::memset(ccObj->xzFitWork.fitOffset, 0, 16);

    // sp+0x60: the character's world matrix (quaternion rows, position row with w = 1).
    quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(worldMat, r0);
        store(&worldMat[4], r1);
        store(&worldMat[8], r2);
        store(&worldMat[12], vmove_w(load(ps2ptr<uint8_t>(ccObj->layout.posPtr.addr)), VF00));
    }
    // sp+0x20: its rigid inverse -- the transposed rotation and the rotated, negated translation.
    {
        const vec4f m0 = load(worldMat);
        const vec4f m1 = load(&worldMat[4]);
        const vec4f m2 = load(&worldMat[8]);
        vec4f negT = vmulbc_xyz_x(load(&worldMat[12]), vsubbc_w(VF00, VF00));
        negT.w = 0.0f;
        const vec4f t0 = {m0.x, m1.x, m2.x, 0.0f};
        const vec4f t1 = {m0.y, m1.y, m2.y, 0.0f};
        const vec4f t2 = {m0.z, m1.z, m2.z, 0.0f};
        vec4f acc = vmulabc_x(t0, negT);
        acc = vmaddabc_y(acc, t1, negT);
        acc = vmaddabc_z(acc, t2, negT);
        vec4f t3 = vmaddbc_w(acc, VF00, negT);
        t3.w = 1.0f;
        store(invWorldMat, t0);
        store(&invWorldMat[4], t1);
        store(&invWorldMat[8], t2);
        store(&invWorldMat[12], t3);
    }

    store(planeOfs, vmulbc_xyz_x(load(GetGeometryPointerSurfacePlane(geo)),
                                 qmtc2(0x1.999998p-4f)));  // 0x3DCCCCCC
    GetGeometryPointerPosition(gpPoint, geo);
    store(gpPoint, vadd_xyz(load(gpPoint), load(planeOfs)));
    {
        const vec4f v = load(gpPoint);
        vec4f acc = vmulabc_x(load(invWorldMat), v);
        acc = vmaddabc_y(acc, load(&invWorldMat[4]), v);
        acc = vmaddabc_z(acc, load(&invWorldMat[8]), v);
        store(parentRecord, vmaddbc_w(acc, load(&invWorldMat[12]), v));
    }
    ccObj->xzFitWork.fitVec[3] = 0x1.999998p-5f;  // 0x3D4CCCCC
    const int32_t info = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ccObj->xzFitSecureParent));
    UnlinkSecureParentInfo(info);
    LinkSecureParentInfoByGP(info, geo);
}

inline void charrootdyn_getLimitMode(uint8_t*, uint8_t*);

// Exact port of motrootdyn_startxzfit_from_edgepoint (RETAIL MANAGER 0x40270C20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269608 -- the fit runs in xzfitStartFromGeometryPoint on a copy of the parent geometry pointer
// UPGRADED: mods -- motrootdyn_startxzfit_from_edgepoint is hookable
inline void motrootdyn_startxzfit_from_edgepoint(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_from_edgepoint, obj, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    alignas(16)::manager::GeometryPointer geo;
    CopyGeometryPointer(&geo, &charClassObj->layout.geometryPointer);
    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->motionInterpRootOfs[0]);
    xzfitStartFromGeometryPoint(obj, charClass, &geo);
}

inline void charrootdyn_parentpointxzfitstab(uint8_t*, uint8_t*, uint8_t*);

// Exact port of motrootdyn_startxzfit_from_parentpointxzfit (RETAIL MANAGER 0x40270C90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40269758 -- the fit runs in xzfitStartFromGeometryPoint on a copy of the parent geometry pointer
// UPGRADED: mods -- motrootdyn_startxzfit_from_parentpointxzfit is hookable
inline void motrootdyn_startxzfit_from_parentpointxzfit(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit_from_parentpointxzfit, obj, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    alignas(16)::manager::GeometryPointer geo;
    CopyGeometryPointer(&geo, &charClassObj->layout.geometryPointer);
    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->motionInterpRootOfs[0]);
    charrootdyn_parentpointxzfitstab(
        charClass, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charClassObj->animation.lastMotion)), 0);
    xzfitStartFromGeometryPoint(obj, charClass, &geo);
}

// Exact port of GetLwsOrientInitMotionPtr (RETAIL MANAGER 0x40281B38)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40279758 -- the orient's init-motion pointer moved from +0x84 to +0x7C
// UPGRADED: mods -- GetLwsOrientInitMotionPtr is hookable
inline int32_t GetLwsOrientInitMotionPtr(int32_t orient) {
    AOM_MOD_HOOK(GetLwsOrientInitMotionPtr, orient);
    int32_t motionData =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterObjDef>(static_cast<std::uint32_t>(orient))->initialMotion;
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(getAnimObjResource(reinterpret_cast<uint32_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(motionData + offsetof(::manager::MotionKind, ref50)))))));
}

// Canonical cross-file symbols used by loadCdMotionFile (namespace-scope decls; their
// headers cannot be included here without cycle risk):
void sheetFileRead(uint32_t* handlePtr, uint64_t param2,
                   int32_t bytesToRead);    // 0x402D5EE8
int sheetFileGetDataAdrs(int sheetHandle);  // 0x402D5F58
extern int32_t objectManagerResourceInfo;   // 0x403106B0 — link/link_globals.cpp
inline void sheetWait();

// Exact port of loadCdMotionFile (RETAIL MANAGER 0x402870E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027F078 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdMotionFile is hookable
// Data cells are the PREVIEW counterparts: group base 0x403106B0, motion byte total 0x4031D730,
// message 0x403186D8.
inline int32_t loadCdMotionFile(int32_t sheetHandle, int32_t a1 /*param2: a1 is never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdMotionFile, sheetHandle, a1, size);
    // rootPtn is the reloc NAME on the HI16/LO16 pair 0x402870E4/0x402870FC.
    const int32_t kRootPtn = static_cast<int32_t>(::kernel::rootPtn);
    int32_t buf;
    for (;;) {
        buf = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 40287124
        if (buf != 0)
            break;                                   // 40287130
        ::kernel::vschedSetNextFrameForceGarbage();  // 40287110
        sheetWait();                                 // 40287118
    }
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);
    const int32_t obj = ::kernel::isysCreateModuleObjExisted(buf, 0, kRootPtn, 1, 0, 1, kRootPtn);
    if (obj != 0) {
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo, 0, 0);
        if ((::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(obj))->flags &
             ::kernel::kIsysModPrelinked) == 0) {
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errObjmanRelocFailed)));
        }
    }
    const int32_t da = sheetFileGetDataAdrs(static_cast<int>(sheetHandle));
    // sect13 (NOBITS) + 0x2530 = 0x4031D730 — the motion byte total.  Same totals struct
    // the NMO/NSO loaders credit at +0x14 / +0x18 (asset/load_cd_files.h).
    if (obj != 0) {
        ::binarySizeTable() += size;
    }
    ::kernel::ps2mem::ps2ptr<::manager::AnimObjDef>(static_cast<uint32_t>(da))->moduleObj = static_cast<uint32_t>(obj);
    return obj;
}

// Canonical cross-file symbols used by unloadCdMotionFile (namespace-scope decls; their
// headers cannot be included here without cycle risk):
int sheetFileGetDataAdrs(int sheetHandle);            // 0x402D5F58
uint32_t sheetFileGetSize(const uint8_t* sheetFile);  // 0x402D5F88 (`jr ra / lw v0,0x10(a0)`)

// Exact port of unloadCdMotionFile (RETAIL MANAGER 0x402871F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027F168 -- the loaded-size counter is .bss (s13 0x4032AAC0) + 0x25D0
// = 0x4032D090 (preview s13 0x4031B200 + 0x2530)
// UPGRADED: mods -- unloadCdMotionFile is hookable
inline void unloadCdMotionFile(uint32_t sheetHandle, uint32_t a1 /*param2: dead, a1 never read*/, uint32_t obj) {
    AOM_MOD_HOOK(unloadCdMotionFile, sheetHandle, a1, obj);
    ::manager::AnimObjDef* const da = ::kernel::ps2mem::ps2ptr<::manager::AnimObjDef>(
        static_cast<uint32_t>(sheetFileGetDataAdrs(static_cast<int>(sheetHandle))));
    if (da->moduleObj == 0)
        return;
    da->moduleObj = 0;
    const uint32_t size =
        sheetFileGetSize(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(sheetHandle)));
    ::binarySizeTable() -= static_cast<int32_t>(size);
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));
}

int32_t GetGeometryPointerObjectParentNodeId(::manager::GeometryPointer* geoPtr);  // 0x402ac908
int GetObjectAnimationParentNodeId(int animObjPtr, int nodeIndex);                 // 0x402378d8
struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float, float, ::manager::ObjectAnimationFrame*, const ::manager::AnimObjResource*,
                                      int);  // 0x40232a78
void gsDrawVolumeDispatcher(void*, int32_t, void*, void*, int32_t, void*, int32_t, void*, float, float, int32_t);

// Exact port of ExecMotionSyncAnimation (RETAIL MANAGER 0x4028FCA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402879D8 -- character class, script-anim class offsets
// UPGRADED: mods -- ExecMotionSyncAnimation is hookable
inline int ExecMotionSyncAnimation(void* parentObj, void* syncData, float blendWeight, float timeDelta) {
    AOM_MOD_HOOK(ExecMotionSyncAnimation, parentObj, syncData, blendWeight, timeDelta);
    using namespace vu0;

    // c.eq.s f20,0 ; bc1t epilogue  — return 0 if blend == 0 (f12 path)
    if (blendWeight == 0.0f) {
        return 0;
    }

    int32_t param4 = static_cast<int32_t>(static_cast<uint32_t>(  // a1 saved @sp+112 (uStack_80)
        reinterpret_cast<uintptr_t>(syncData)));

    // handle = GetDamageClass(); ResetDamageClass(handle); CheckLetter(parentObj, CheckDamageLetter)
    uint8_t* handle = reinterpret_cast<uint8_t*>(::manager::GetDamageClass(static_cast<uint8_t*>(parentObj)));
    ::ResetDamageClass(handle);
    ::CheckLetter(parentObj,
                  reinterpret_cast<void (*)(void*, void*)>(static_cast<uintptr_t>(
                      ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CheckDamageLetter))));

    uintptr_t parent = reinterpret_cast<uintptr_t>(parentObj);
    if (reinterpret_cast<const ::kernel::IsysObj*>(parent)->type != ::kernel::kScriptAnimationObj) {
        return 0;  // s3 = 0 -> *(0x194) low-RAM gate reads 0 -> v0=0 epilogue
    }
    ::manager::ScriptAnimationClass* const wps =
        &reinterpret_cast<::manager::ScriptAnimationObj*>(parent)->scriptAnimation20;
    ::manager::LayoutClass* lc = &wps->scriptLayout.layout70;

    const ::manager::AnimationDefClass* const animDef = reinterpret_cast<const ::manager::AnimationDefClass*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(wps->animDefClass)));
    int32_t animResource = wps->resource;  // scriptData handle (used by frame eval)

    // lw v0,0x124(s1) ; beq v0,zero,epilogue   (gate: lc+0x124 == wp+0x194 — the
    // same field nico_parentSync tests as objData+0x124)
    if (lc->hasGeometryPointer == 0) {
        return 0;
    }

    // motionBase = GetGeometryPointerObject(wp+0x130) ; nodeCount = GetGeometryPointerObjectParentNodeId(wp+0x130)
    int32_t motionBase = GetGeometryPointerObject(&lc->geometryPointer);
    int32_t nodeCount = GetGeometryPointerObjectParentNodeId(&lc->geometryPointer);

    // anbData = (*(int*)(wp+0x350) < 0) ? GetAnimationClass(motionBase)
    //                                   : *(int*)(GetCharacterClass(motionBase)+0x308) + (idx<<7) + 4
    int32_t anbIndex = wps->motSyncSlotId;
    uintptr_t anbData;
    if (anbIndex < 0) {
        anbData = reinterpret_cast<uintptr_t>(
            GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motionBase))));
    } else {
        ::manager::CharacterClass* const cc =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motionBase)))));
        anbData = static_cast<uint32_t>(cc->additionMotions + (anbIndex << 7) + 4);
    }

    // parentNodeId = -1 ; nodeOwner = 0
    int32_t parentNodeId = -1;
    int32_t nodeOwner = 0;

    // if (iStack_74 > 0) { GetMotionNodeQuaternionPos(...) ; VU0 quat->matrix ; parentNodeId=0 ; nodeOwner=parentObj }
    if (nodeCount > 0) {
        float* quatDst = reinterpret_cast<float*>(static_cast<uintptr_t>(lc->quatPtr.addr));
        float* posDst = reinterpret_cast<float*>(static_cast<uintptr_t>(lc->posPtr.addr));
        GetMotionNodeQuaternionPos(
            quatDst, posDst, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionBase))),
            nodeCount, 1);

        float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(lc->nodeMatrices2.addr));
        const float* srcQuat = quatDst;
        const float* srcPos = posDst;

        const vec4f vf0 = {0.0f, 0.0f, 0.0f, 1.0f};  // VU0 const reg I = (0,0,0,1)
        vec4f vf12 = vf0;                            // vaddbc.xyz.w vf12,vf0,vf0 -> .xyz += vf0.w
        vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};
        vec4f vf11 = {srcQuat[0], srcQuat[1], srcQuat[2], srcQuat[3]};  // lqc2 vf11,0(v1)
        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;                       // vmr32.w vfN,vf0 -> .w = vf0.x = 0
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};

        // vopmula.xyz ACC,vf11,vf12 ; vmadd.xyz vf11,vf0,vf0 ; vmadd.xyz vf10,vf11,vf12
        vec4f acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }
        // vf10.w is never read downstream (only .xyz feed later ops); 0 is don't-care.
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }

        // vmul.xyz vf13,vf11,vf10 ; vopmula.xyz ACC,vf11,vf10
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }
        acc = vopmula(vf11, vf10);
        // vmaddbc.xyz.w vf15,vf10,vf11 ; vmsubbc.xyz.w vf16,vf10,vf11   (bc = .w of vf11)
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }

        // vopmula.xyz ACC,vf13,vf12 ; vmadd.xyz vf17,vf13,vf12
        acc = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }
        // vopmula.xyz ACC,vf15,vf12 ; vmadd.xyz vf15,vf0,vf0
        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        // vsub.xyz vf14,vf12,vf17
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }

        // field-permute block (build the 3 matrix rows):
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        // sqc2 vf14,0(v0) ; vf15,16(v0) ; vf16,32(v0)
        dst[0] = vf14.x;
        dst[1] = vf14.y;
        dst[2] = vf14.z;
        dst[3] = vf14.w;
        dst[4] = vf15.x;
        dst[5] = vf15.y;
        dst[6] = vf15.z;
        dst[7] = vf15.w;
        dst[8] = vf16.x;
        dst[9] = vf16.y;
        dst[10] = vf16.z;
        dst[11] = vf16.w;
        // lqc2 vf4,0(a0) ; vmove.w vf4,vf0 ; sqc2 vf4,48(v0)   (4th row = pos, w := vf0.w=1)
        vec4f vf4 = {srcPos[0], srcPos[1], srcPos[2], srcPos[3]};
        vf4 = vmove_w(vf4, vf0);
        dst[12] = vf4.x;
        dst[13] = vf4.y;
        dst[14] = vf4.z;
        dst[15] = vf4.w;

        parentNodeId = 0;
        nodeOwner = static_cast<int32_t>(static_cast<uint32_t>(parent));  // = parentObj
    }

    // *(wp+0x2e8) = *(anbData+8) ; loopCount = *animDef - 1 ; syncEntry = *(wp+0x338)
    ::manager::AnimationClass* const timeWork = &wps->animation2E0;
    float currentTime =
        ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(static_cast<uint32_t>(anbData))->animationFrame;
    timeWork->animationFrame = currentTime;

    // lw s0,0(v1) — with a null sync array PS2 reads low-RAM 0 (host-equiv guard;
    // real 0x0d objects have the array wired at char INIT).
    int32_t loopCount = (animDef != nullptr ? static_cast<int32_t>(animDef->elementCount) : 0) - 1;
    const ::manager::ScriptAnimationChildEntry* syncEntry =
        ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationChildEntry>(static_cast<uint32_t>(wps->entryObjs));
    if (loopCount != -1) {
        int32_t i = 0;        // entry index
        int32_t nodeOff = 0;  // i*0xc into animDef[6]
        do {
            int32_t childNode = syncEntry->childObj;
            if (childNode != 0) {
                if (nodeCount < 0) {
                    parentNodeId = static_cast<int32_t>(GetObjectAnimationParentNodeId(animResource, i));
                    nodeOwner = motionBase;
                }
                // GetObjectAnimationFloatFrame(*(wp+0x2e8), *(wp+0x2ec), &buf, animResource, i)
                // buf (96 bytes). PS2-addressable: the apply entry hands buf+0x10 to
                // updateParticleGeo as a 4-byte word.
                static thread_local const std::uintptr_t s_buf = ::kernel::ps2mem::createPartition(96, 0x10);
                float* const buf = reinterpret_cast<float*>(s_buf);
                GetObjectAnimationFloatFrame(timeWork->animationFrame, timeWork->pastAnimationFrame,
                                             reinterpret_cast<::manager::ObjectAnimationFrame*>(buf),
                                             reinterpret_cast<const ::manager::AnimObjResource*>(
                                                 static_cast<uintptr_t>(static_cast<uint32_t>(animResource))),
                                             i);
                int32_t nodeData = static_cast<int32_t>(animDef->elements) + nodeOff;
                gsDrawVolumeDispatcher(
                    static_cast<void*>(wps),  // a0  = wp
                    childNode,                // a1  = childNode
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionBase))),  // a2
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(nodeOwner))),   // a3
                    parentNodeId,                                                                        // a4=t0
                    reinterpret_cast<void*>(buf),                                     // a5=t1 (buffer)
                    param4,                                                           // a6=t2 (orig a1)
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(nodeData)),  // a7=t3 (nodeData)
                    blendWeight,                                                      // f12
                    timeDelta,                                                        // f13
                    static_cast<int32_t>(syncEntry->partObj));  // stk0: `lw v0,4(s2)` (0x400d7bf0) = the entry's 2nd
                                                                // word.  MISPORT FIX (2026-07-07): the old port passed
                                                                // a constant 0 ("prev gsDraw result") — the binary
                                                                // stores the sync-entry pair's second word.
            }
            loopCount -= 1;
            nodeOff += 0xc;
            i += 1;
            ++syncEntry;  // 8-byte stride
        } while (loopCount != -1);
    }

    // *(wp+0x2ec) = *(wp+0x2e8)
    timeWork->pastAnimationFrame = timeWork->animationFrame;
    return 0;
}
