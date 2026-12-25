#include "../character/character_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
inline int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);

// Spelled to match their one definition each; see the retired block-scope copies in
// motrootdyn_startxzfit below.
inline int charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit(uint8_t*, uint8_t*, ::manager::GeometryPointer*,
                                                                       uint8_t*, float, float, uint8_t*,
                                                                       uint8_t*);  // plane.h:976, 0x4025D620
inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*,
                                                   const float*);  // charrootdyn_offset.h:416, 0x4025CCF8

void charrootdyn_getRegularColFinderPosition(float* out, uint8_t* charClass, const float* quat, const float* pos);

void ForceUnparentLayoutObj(int32_t obj);

inline int32_t charrootdyn_clipNoStopCollisionFinder(uint8_t* out, const float* start, const int32_t* end,
                                                     int32_t* collDB);

inline void motrootdyn_setupPendulumWork(int32_t obj, uint8_t* charClass, const float* params);

// Exact port of motrootdyn_startpendulum_with_VCOL (RETAIL MANAGER 0x4026BF80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40264B88 -- the pendulum work setup moved into motrootdyn_setupPendulumWork
// UPGRADED: mods -- motrootdyn_startpendulum_with_VCOL is hookable
inline void motrootdyn_startpendulum_with_VCOL(int32_t obj, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startpendulum_with_VCOL, obj, charClass, params);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    if (charClassObj->vColFindInfo.linked != 0) {
        ::manager::ParentLayoutObj(obj, &charClassObj->vColFindInfo.geometryPointer);
        motrootdyn_setupPendulumWork(obj, charClass, params);
        reinterpret_cast<int32_t&>(charClassObj->motionInterpRootOfs[0]) = 0;
        return;
    }
    motrootdyn_startparentpointxzfit(obj, charClass, params);
    motrootdyn_setupPendulumWork(obj, charClass, params);
}

// Exact port of motrootdyn_startpendulum_nochange_parent (RETAIL MANAGER 0x4026BEB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40266378 -- the pendulum work setup moved into motrootdyn_setupPendulumWork
// UPGRADED: mods -- motrootdyn_startpendulum_nochange_parent is hookable
inline void motrootdyn_startpendulum_nochange_parent(int32_t obj, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startpendulum_nochange_parent, obj, charClass, params);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    motrootdyn_setupPendulumWork(obj, charClass, params);
    reinterpret_cast<int32_t&>(charClassObj->motionInterpRootOfs[0]) = 0;
}

// Exact port of motrootdyn_startswim (RETAIL MANAGER 0x4026C5B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40266AB8 -- character class offsets
// UPGRADED: mods -- motrootdyn_startswim is hookable
inline void motrootdyn_startswim(int32_t param1, uint8_t* objRaw) {
    AOM_MOD_HOOK(motrootdyn_startswim, param1, objRaw);
    ::manager::CharacterClass* const obj = reinterpret_cast<::manager::CharacterClass*>(objRaw);
    ForceUnparentLayoutObj(param1);

    // Load float at offset 0x34 (52)
    float value = obj->layout.velocity[1];

    obj->swimWork.verticalVelocity = value * 0.5f;
}

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

void charrootdyn_getForceNoLimitMode(uint32_t*, uint8_t*);

float GetPointDistanceFromPlane(const float*, const float*);

inline void charrootdyn_getLimitMode(uint8_t* out, uint8_t* cc);
inline void charrootdyn_getNoLimitMode(int32_t* out, int32_t cc);
extern "C" int32_t aomcc_avgNormal_execPlaneJudge(uint32_t ps2CodeWord, ::manager::GeometryPointer* a0);
extern int DldSysUndefSymbol;
inline void SetCharacterClassRootQuaternion(uint8_t* charClass, const float* quat);
inline int32_t UnlinkSecureParentInfo(int32_t info);

inline int32_t* charrootdyn_findLocalYGeometryPoint(uint8_t*, uint8_t*, uint8_t*, uint8_t*, float);
inline int32_t charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(uint8_t*, ::manager::GeometryPointer*, float,
                                                                        float, uint8_t*, uint8_t*, uint8_t*);
void SetLayoutClassRootQuaternion(uint8_t*, const float*);
inline void charrootdyn_getLocalYGlobalXZOffsetFromParentGP(uint8_t*, uint8_t*, uint8_t*, uint8_t*,
                                                            ::manager::GeometryPointer*);
// Exact port of xzfitParentToLocalYPoint (RETAIL MANAGER 0x4026DA88)
// Name invented: not in the binary
// UPGRADED: mods -- xzfitParentToLocalYPoint is hookable
inline void xzfitParentToLocalYPoint(int32_t obj, uint8_t* cc) {
    AOM_MOD_HOOK(xzfitParentToLocalYPoint, obj, cc);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    using ::kernel::ps2mem::ps2ptr;

    // The 176-byte frame's locals in the low-4GB arena: ParentLayoutObj takes the hit record as a word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    ::manager::GeometryPointer* const parentGeo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    uint8_t* const collFinder = ccObj->collisionFinder;
    uint8_t* const pos = ps2ptr<uint8_t>(ccObj->layout.posPtr.addr);
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);

    if (charrootdyn_findLocalYGeometryPoint(sp, quat, pos, collFinder, ccObj->collisionRadius) == nullptr)
        return;
    ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(sp));
    const float slopeLimit = ccObj->fitSlopeLimit;

    const uint32_t layout = ccObj->animation.curAnimation.addr;
    const uint32_t layoutKey = static_cast<uint32_t>(ps2ptr<::manager::MotionKind>(layout)->layoutRef);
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

    uint8_t* const limitMode = sp + 0x50;
    charrootdyn_getLimitMode(limitMode, cc);
    if (entry != 0) {
        uint32_t entryBits = *ps2ptr<uint32_t>(entry);
        if ((entryBits & 1u) != 0) {
            charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
            entryBits = *ps2ptr<uint32_t>(entry);
        }
        if (((entryBits >> 1) & 1u) != 0) {
            charrootdyn_getNoLimitMode(reinterpret_cast<int32_t*>(limitMode),
                                       static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cc)));
            entryBits = *ps2ptr<uint32_t>(entry);
        }
        if (((entryBits >> 2) & 1u) != 0) {
            const uint32_t judge = ccObj->parentPlaneDiscontinuousJudgeFunc;
            if (judge != 0 && ccObj->layout.hasGeometryPointer != 0 &&
                aomcc_avgNormal_execPlaneJudge(judge, parentGeo) == 0) {
                charrootdyn_getForceNoLimitMode(reinterpret_cast<uint32_t*>(limitMode), cc);
            }
        }
    }
    charrootdyn_getCompleteFittingYQFromStabGPWithSlopeLimit(quat, parentGeo, slopeLimit, slopeLimit, collFinder, quat,
                                                             limitMode);
    SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(quat));
    charrootdyn_getLocalYGlobalXZOffsetFromParentGP(reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]),
                                                    reinterpret_cast<uint8_t*>(&ccObj->rootGlobalXZOffset[0]), quat,
                                                    pos, parentGeo);
}

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer*);
inline void charrootdyn_getCompleteFittingYQFromYDir(float*, const void*, const float*);
inline float GetPointDistanceFromPlane(const float*, const float*);
// Exact port of motrootdyn_startxzfit (RETAIL MANAGER 0x4026DC60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267EB0 -- class offsets; the ground-point arm is xzfitParentToLocalYPoint; pendulum arm takes getNoLimitMode; the layout entry seeds the slide/pendulum records
// UPGRADED: mods -- motrootdyn_startxzfit is hookable
inline void motrootdyn_startxzfit(int32_t obj_id, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startxzfit, obj_id, charClass);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // The 256-byte frame's locals, sp+0x00..0xB0, at the binary's offsets.
    alignas(16) float fitPlane[4] = {};
    alignas(16) float sp10[4] = {};
    alignas(16) std::uint8_t limitMode[0xC] = {};
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float probeEnd[4] = {};
    alignas(16) float vcolGeoPos[4] = {};
    alignas(16) float upAxis[4] = {};
    alignas(16) float toPos[4] = {};
    alignas(16) std::uint8_t clipRecord[0x50] = {};
    alignas(16) float conjQuat[4] = {};
    alignas(16) float stagedTarget[4] = {};
    alignas(16) float entryTarget[4] = {};
    uint8_t* const cc = charClass;
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    ::manager::GeometryPointer* const parentGeo =
        reinterpret_cast<::manager::GeometryPointer*>(&ccObj->layout.geometryPointer);
    uint8_t* const collFinder = ccObj->collisionFinder;
    uint8_t* const rootOffset = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    auto posWord = [&] { return ccObj->layout.posPtr.addr; };

    if (ccObj->hColFindInfo.linked != 0) {
        ParentLayoutObj(obj_id, &ccObj->hColFindInfo.geometryPointer);
        charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat),
                                                 GetGeometryPointerSurfacePlane(parentGeo),
                                                 reinterpret_cast<const float*>(quat));
        const float slopeLimit = ccObj->fitSlopeLimit;
        charrootdyn_getNoLimitMode(reinterpret_cast<int32_t*>(limitMode),
                                   static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cc)));
        charrootdyn_getCompleteFittingPlaneFromStabGPWithSlopeLimit(
            reinterpret_cast<uint8_t*>(fitPlane), reinterpret_cast<uint8_t*>(sp10), parentGeo, collFinder, slopeLimit,
            slopeLimit, quat, limitMode);
        charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat), fitPlane,
                                                 reinterpret_cast<const float*>(quat));
        SetCharacterClassRootQuaternion(cc, reinterpret_cast<const float*>(quat));
        charrootdyn_getLocalOffsetFromParentGP(reinterpret_cast<float*>(rootOffset),
                                               reinterpret_cast<const float*>(quat), ps2ptr<const float>(posWord()),
                                               reinterpret_cast<const float*>(parentGeo));
    } else if (ccObj->layout.hasGeometryPointer != 0) {
        GetGeometryPointerPosition(geometryPointerPos, parentGeo);
        store(ps2ptr<uint8_t>(posWord()), vadd_xyz(load(geometryPointerPos), load(rootOffset)));
        const float planeDist =
            GetPointDistanceFromPlane(GetGeometryPointerSurfacePlane(parentGeo), ps2ptr<const float>(posWord()));
        ccObj->motionInterpRootOfs[1] = planeDist;
        ccObj->motionInterpRootOfs[2] = 0.0f;
        *reinterpret_cast<float*>(rootOffset) = 0.0f;
        {
            const vec4f q = load(quat);
            const vec4f vf5 = vmul(q, q);
            const vec4f vf7 = vmul(vmr32(q), q);
            vec4f vf6 = VF00;
            vf6.z = vf7.y;
            vf6.z -= vf7.w;
            vf6.y = -vf5.x;
            vf6.y -= vf5.z;
            vf6.x = vf7.x + vf7.z;
            vf6.w = 0.0f;
            vf6.x *= 2.0f;
            vf6.y *= 2.0f;
            vf6.z *= 2.0f;
            vf6.y += 1.0f;
            store(upAxis, vf6);
        }
        {
            const vec4f p = load(ps2ptr<uint8_t>(posWord()));
            store(probeEnd, vmove_xyz(p, vsub(p, load(upAxis))));
        }
        if (charrootdyn_clipNoStopCollisionFinder(clipRecord, ps2ptr<const float>(posWord()),
                                                  reinterpret_cast<const int32_t*>(probeEnd),
                                                  reinterpret_cast<int32_t*>(collFinder)) != 0) {
            CopyGeometryPointer(parentGeo, reinterpret_cast<::manager::GeometryPointer*>(clipRecord));
        }
    } else if (ccObj->vColFindInfo.linked != 0) {
        ::manager::GeometryPointer* const parentXzGeo = &ccObj->vColFindInfo.geometryPointer;
        GetGeometryPointerPosition(vcolGeoPos, parentXzGeo);
        store(toPos, vsub(load(ps2ptr<uint8_t>(posWord())), load(vcolGeoPos)));
        charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat),
                                                 GetGeometryPointerSurfacePlane(parentXzGeo),
                                                 reinterpret_cast<const float*>(quat));
        store(conjQuat, vmulbc_xyz_x(load(quat), vsubbc_w(VF00, VF00)));
        {
            const vec4f v = load(toPos);
            vec4f r0, r1, r2;
            quat_matrix_rows(load(conjQuat), r0, r1, r2);
            vec4f acc = vmulabc_x(r0, v);
            acc = vmaddabc_y(acc, r1, v);
            acc = vmaddabc_z(acc, r2, v);
            store(rootOffset, vmaddbc_w(acc, VF00, v));
        }
        float y = *reinterpret_cast<float*>(rootOffset + 4);
        *reinterpret_cast<int32_t*>(rootOffset + 12) = 0;
        if (!(0x1.999998p-4f < y))  // 0x3DCCCCCC
            y = 0x1.999998p-4f;
        *reinterpret_cast<float*>(rootOffset + 4) = y;
        ParentLayoutObj(obj_id, parentXzGeo);
    } else {
        uint8_t* const colFinderPos = reinterpret_cast<uint8_t*>(&ccObj->collisionFinderPos[0]);
        charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(colFinderPos), cc,
                                                reinterpret_cast<const float*>(quat), ps2ptr<const float>(posWord()));
        const uint32_t layout = ccObj->animation.curAnimation.addr;
        charrootdyn_getCollisionDB(reinterpret_cast<uint32_t*>(collFinder),
                                   ccObj->characterTypeGroups + ccObj->characterType * 4, obj_id,
                                   reinterpret_cast<const float*>(colFinderPos), &ccObj->prevCollisionFinderPos[0],
                                   layout != 0 ? ps2ptr<const std::uint8_t>(layout) : nullptr, ccObj->collisionRadius);
        xzfitParentToLocalYPoint(obj_id, cc);
    }

    uint8_t* const quatNow = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    store(ccObj->rootQuaternion, quat_mul(load(ccObj->rootQuatOffset), load(quatNow)));
    store(ccObj->slideVector, load(::ZeroVector));

    const uint32_t layout = ccObj->animation.curAnimation.addr;
    const uint32_t layoutKey = static_cast<uint32_t>(ps2ptr<::manager::MotionKind>(layout)->layoutRef);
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
        // The four floats are staged through sp+0x70 and sp+0x60 before the quadword store.
        std::memcpy(entryTarget, ps2ptr<::manager::MotRootDynXzFitSetupParam>(entry)->fitVec, 16);
        std::memcpy(stagedTarget, entryTarget, 16);
        std::memcpy(ccObj->xzFitWork.fitVec, stagedTarget, 16);
    } else {
        std::memset(ccObj->xzFitWork.fitVec, 0, 16);
    }
    reinterpret_cast<int32_t&>(ccObj->xzFitWork.fitProgress) = 0;
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&ccObj->xzFitSecureParent)));
    std::memset(ccObj->xzFitWork.fitOffset, 0, 16);
}
