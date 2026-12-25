#pragma once

#include "../../debug/harness/alert_show_harness.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

// (b) LetterType hook words (+0x08/+0x0C/+0x14): the damage records hold 0x402DF890/0x402DF870/0x402DF8E0; any other word is a loud reject.
namespace manager {
// Inline-latent forward decls: a signature drift becomes a loud C2733/LNK2019.
inline int32_t damageLetterDeliveryDispatch(uint8_t* obj,
                                            uint8_t* regionA);  // 0x402DF870: jalr *(regionA+0)(obj, regionA+0x10)
inline void damageLetterRegionACtor(uint8_t* regionA);          // 0x402DF890: *(regionA)=0; memset(+0x10,0x7E,0x40)
inline void damageLetterRegionBCtor(void* param);               // 0x402DF8E0
}  // namespace manager
extern "C" int32_t aomcc_letter_execLetterTypeHook(uint32_t ps2CodeWord, int32_t a0, int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::damageLetterDeliveryDispatch:
        return ::manager::damageLetterDeliveryDispatch(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a0))),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a1))));
    case fn::manager::damageLetterRegionACtor:
        ::manager::damageLetterRegionACtor(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a0))));
        return 0;
    case fn::manager::damageLetterRegionBCtor:
        ::manager::damageLetterRegionBCtor(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(a0))));
        return 0;
    default:
        ::kernel::name_registry::missingFunction("LetterType hook", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a1));
        return 0;
    }
}

// (c) Per-letter optional callback, *(damage def + 4), `jalr` with a0 = the receiving object.
namespace gamecore {
inline bool NICO_is_quake_attack_hit(void* collisionObj);                  // 0x4013E5E0
inline uint64_t NICO_is_quake_attack_hit_except_boss(void* collisionObj);  // 0x4013E610
inline uint32_t NICO_is_quake_attack_hit_only_boss(void* collisionObj);    // 0x4013E658
inline uint32_t is_LwsOrientObj(void* obj);                                // RETAIL 0x40144230
inline uint32_t NICO_is_hit_except_underwater(void* charaObj);             // RETAIL 0x40144168
inline uint32_t NICO_is_hit_except_underwater_or_boss(void* charaObj);     // RETAIL 0x401441B8
}  // namespace gamecore
extern "C" int32_t aomcc_damage_execFilterCallback(uint32_t ps2CodeAddr, int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    void* const o = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)));
    switch (::kernel::name_registry::functionOf(ps2CodeAddr)) {
    case fn::gamecore::NICO_is_quake_attack_hit:
        return ::gamecore::NICO_is_quake_attack_hit(o) ? 1 : 0;
    case fn::gamecore::NICO_is_quake_attack_hit_except_boss:
        return static_cast<int32_t>(::gamecore::NICO_is_quake_attack_hit_except_boss(o));
    case fn::gamecore::NICO_is_quake_attack_hit_only_boss:
        return static_cast<int32_t>(::gamecore::NICO_is_quake_attack_hit_only_boss(o));
    case fn::gamecore::is_LwsOrientObj:
        return static_cast<int32_t>(::gamecore::is_LwsOrientObj(o));
    case fn::gamecore::NICO_is_hit_except_underwater:
        return static_cast<int32_t>(::gamecore::NICO_is_hit_except_underwater(o));
    case fn::gamecore::NICO_is_hit_except_underwater_or_boss:
        return static_cast<int32_t>(::gamecore::NICO_is_hit_except_underwater_or_boss(o));
    default:
        ::kernel::name_registry::missingFunction("per-letter callback", ps2CodeAddr, "(obj=0x%08x)",
                                                 static_cast<unsigned>(obj));
        return 0;
    }
}

// (d) DEBUG_update_position's word at MANAGER 0x40309A8C, `jalr` with a0/a1 forwarded.
namespace gamecore {
inline void DebugGlobalMoveWith2ndController(float* outPos, const float* currentPos);  // 0x40106A48
}  // namespace gamecore
extern "C" void aomcc_debug_execUpdatePosition(std::uint32_t ps2CodeWord, float* outPos, const float* inPos) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::DebugGlobalMoveWith2ndController) {
        ::gamecore::DebugGlobalMoveWith2ndController(outPos, inPos);
        return;
    }
    ::kernel::name_registry::missingFunction("debug update-position method", ps2CodeWord);
}

namespace gamecore {
inline void arrowWaterMain(uintptr_t effectObjAddr);  // gamecore/effects/arrow_water_main.h
inline void dischargeMain(uint8_t* discharge_obj);    // gamecore/effects/discharge.h
inline void fallenLeafMain(uintptr_t effectObjAddr);  // gamecore/effects/fallen_effects.h
}
// Special-effect template update word, *(template+0x10), which updateSpecialEffectManager
// (GAMECORE 0x40122050) `jalr`s with a0 = the effect object.  The templates are NICO.DAT
// _SpecialEffect defs that the layout record hands createSpecialEffectObj.
extern "C" void aomcc_specialEffect_execUpdate(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::arrowWaterMain:  // a0
        ::gamecore::arrowWaterMain(static_cast<uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::dischargeMain:  // a0
        ::gamecore::dischargeMain(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::fallenLeafMain:  // a0
        ::gamecore::fallenLeafMain(static_cast<uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("special-effect template update", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(obj));
}

namespace gamecore {
inline int32_t getArrowWaterSize(uint8_t* obj);       // gamecore/effects/arrow_water.h
inline int getDischargeSize(uint8_t* discharge_obj);  // gamecore/effects/discharge.h
struct SpecialEffectDef;
inline int getFallenLeafSize(const SpecialEffectDef* effectDef);  // gamecore/effects/fallen_leaf_size.h
}
extern "C" std::uint32_t aomcc_specialEffect_execSizeWord(std::uint32_t ps2CodeWord, std::int32_t tmpl) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::getArrowWaterSize:  // a0
        return static_cast<std::uint32_t>(::gamecore::getArrowWaterSize(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tmpl)))));
    case fn::gamecore::getDischargeSize:  // a0
        return static_cast<std::uint32_t>(::gamecore::getDischargeSize(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tmpl)))));
    case fn::gamecore::getFallenLeafSize:  // a0
        return static_cast<std::uint32_t>(
            ::gamecore::getFallenLeafSize(reinterpret_cast<const ::gamecore::SpecialEffectDef*>(
                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tmpl)))));
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("special-effect template size", ps2CodeWord, "(tmpl=0x%08x)",
                                             static_cast<unsigned>(tmpl));
    return 0;
}
namespace gamecore {
inline void arrowWaterInit(uintptr_t effectObjAddr);  // gamecore/effects/arrow_water_main.h
inline void dischargeInit(uint8_t* discharge_obj);    // gamecore/effects/discharge.h
inline void fallenLeafInit(uintptr_t effectObjAddr);  // gamecore/effects/fallen_effects.h
}
extern "C" void aomcc_specialEffect_execInitWord(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::arrowWaterInit:  // a0
        ::gamecore::arrowWaterInit(static_cast<uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::dischargeInit:  // a0
        ::gamecore::dischargeInit(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::fallenLeafInit:  // a0
        ::gamecore::fallenLeafInit(static_cast<uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("special-effect template init", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(obj));
}

// Script-class finish callback, cls+0x4C, which execScriptGroupThreads (MANAGER 0x400CFE18) `jalr`s with
// a0 = obj, a1 = *(cls+0x50).  Its only writer, SetScriptObjFinishCallBackFunc (0x40280208),
// has no caller in preview, so the known-word set is empty.
extern "C" void aomcc_scriptObj_execFinishCallback(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t data) {
    ::kernel::name_registry::missingFunction("script-class finish callback", ps2CodeWord, "(obj=0x%08x data=0x%08x)",
                                             static_cast<unsigned>(obj), static_cast<unsigned>(data));
}

namespace manager {
inline int32_t checkCollisionBoundsProximity(int32_t obj, uint8_t* bounds, uint8_t* ioRecord);
}  // namespace manager
extern "C" int aomcc_clip_execTriCallback(std::uint32_t ps2CodeWord, std::int32_t obj, std::uintptr_t block,
                                          std::uintptr_t arg) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::checkCollisionBoundsProximity:
        return ::manager::checkCollisionBoundsProximity(obj, reinterpret_cast<uint8_t*>(block),
                                                        reinterpret_cast<uint8_t*>(arg));
    default:
        ::kernel::name_registry::missingFunction("triangle callback", ps2CodeWord, "(obj=0x%08x)",
                                                 static_cast<unsigned>(obj));
        return 0;
    }
}

namespace manager {
inline int32_t isTriangleHitDeepEnough(const float* minDepth, float depth);
}  // namespace manager
// testTriangleCollisionWithCallback's hit callback (t2), `jalr`ed with a0 = hit, a1 = obj, a2 = block,
// a3 = arg, f12 = depth. HOST CHOICE: a skipped word returns 0, the reject.
extern "C" int aomcc_clip_execTriHitCallback(std::uint32_t ps2CodeWord, const float* hit, std::int32_t obj,
                                             std::uintptr_t block, std::uintptr_t arg, float depth) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::isTriangleHitDeepEnough:
        return ::manager::isTriangleHitDeepEnough(reinterpret_cast<const float*>(arg), depth);
    default:
        ::kernel::name_registry::missingFunction("triangle hit callback", ps2CodeWord,
                                                 "(obj=0x%08x hit=%p block=0x%llx)", static_cast<unsigned>(obj),
                                                 static_cast<const void*>(hit), static_cast<unsigned long long>(block));
        return 0;
    }
}

// ClipCollisionVariableXZSurfaceCB's per-object filter, its t0 argument, `jalr`ed at 0x400EF450
// with a0 = obj, a1 = t2.  The function has no caller in preview, so the known-word set is empty.
// HOST CHOICE: a skipped word returns 0, the filter's reject, so the object is skipped.
extern "C" std::int32_t aomcc_clip_execObjFilter(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t userData) {
    ::kernel::name_registry::missingFunction("clip object filter", ps2CodeWord, "(obj=0x%08x user=0x%08x)",
                                             static_cast<unsigned>(obj), static_cast<unsigned>(userData));
    return 0;
}

namespace gamecore {
inline int32_t coliJudgeNotWater(void* rec, void* userArg);  // GAMECORE 0x4022B6A8
}  // namespace gamecore
// Also collisionSegmentBspTraverse's t1 filter word, which SlideCollisionFinder4DCB forwards to it.
extern "C" std::int32_t aomcc_clip_keep4dFilter(std::uint32_t ps2CodeWord, std::int32_t record,
                                                std::uint8_t* userData) {
    std::int32_t* const rec =
        reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(record)));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::charrootdyn_slideExceptionJudgeCB:
        // userData is the PS2 word of the judge's two flag words (a low-4GB partition), or 0.
        return charrootdyn_slideExceptionJudgeCB(
                   rec, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(userData))) != 0
                   ? 1
                   : 0;
    case fn::manager::classifyCollisionSurface:
    case fn::manager::collisionSurfTypeStateFilterCB:
        return collisionSurfTypeStateFilterCB(rec, reinterpret_cast<std::int8_t*>(userData)) != 0 ? 1 : 0;
    case fn::manager::collisionSwimSurfaceCheck:
        return ::manager::collisionSwimSurfaceCheck(record);
    case fn::gamecore::coliJudgeNotWater:
        return ::gamecore::coliJudgeNotWater(rec, userData) != 0 ? 1 : 0;
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionFinderWithKeep4DSlopeLimitCB filter", ps2CodeWord);
        return 0;
    }
}
extern "C" void aomcc_clip_keep4dHit(std::uint32_t ps2CodeWord, std::int32_t record, std::int32_t result,
                                     std::uint8_t* userData) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::setCollisionSwimFlag:
    case fn::manager::collisionStateLatchCB:
        collisionStateLatchCB(record, result, reinterpret_cast<std::int8_t*>(userData));
        return;
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionFinderWithKeep4DSlopeLimitCB hit", ps2CodeWord);
        return;
    }
}
// ClipCollisionFinderWithKeepSlopeLimitCB's (MANAGER 0x402A11E0) MANAGER-side words, reaching it from
// charrootdyn_HslidecollisionCB's two sites,
// and GAMECORE's moveCtrlWallJudgeFunc word (0x401DEB2C/34). HOST CHOICE as for Keep4D above.
namespace gamecore {
inline bool moveCtrlWallJudgeFunc(void* collisionRec, const void* wallJudgeCtx);  // 0x401DFDB0
}  // namespace gamecore
extern "C" std::int32_t aomcc_clip_keepSlopeFilter(std::uint32_t ps2CodeWord, std::int32_t record,
                                                   std::uint8_t* userData) {
    std::int32_t* const rec =
        reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(record)));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::moveCtrlWallJudgeFunc:
        return ::gamecore::moveCtrlWallJudgeFunc(rec, userData) ? 1 : 0;
    case fn::manager::classifyCollisionSurface:
    case fn::manager::collisionSurfTypeStateFilterCB:
        return collisionSurfTypeStateFilterCB(rec, reinterpret_cast<std::int8_t*>(userData)) != 0 ? 1 : 0;
    case fn::manager::collisionSwimSurfaceCheck:
        return ::manager::collisionSwimSurfaceCheck(record);
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionFinderWithKeepSlopeLimitCB filter", ps2CodeWord);
        return 0;
    }
}
extern "C" void aomcc_clip_keepSlopeHit(std::uint32_t ps2CodeWord, std::int32_t record, std::int32_t result,
                                        std::uint8_t* userData) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::setCollisionSwimFlag:
    case fn::manager::collisionStateLatchCB:
        collisionStateLatchCB(record, result, reinterpret_cast<std::int8_t*>(userData));
        return;
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionFinderWithKeepSlopeLimitCB hit", ps2CodeWord);
        return;
    }
}
// charrootdyn_HslidecollisionCB's (RETAIL MANAGER 0x4025B770) stack word, `jalr`ed at 0x4025BBFC with
// a0 = out+0x20, a1 = the second hit's entry. updateCharacterPhysics passes hslideHitPairSurfaceJudge, the other
// retail callers 0. HOST CHOICE: a skipped word returns 0, so the slope classification runs.
extern "C" std::int64_t hslideHitPairSurfaceJudge(std::int32_t* entryA, std::int32_t* entryB);
extern "C" std::int32_t aomcc_hslide_execSecondHitJudge(std::uint32_t ps2CodeWord, std::int32_t* recA,
                                                        std::int32_t* recB) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::hslideHitPairSurfaceJudge)
        return hslideHitPairSurfaceJudge(recA, recB) != 0 ? 1 : 0;
    ::kernel::name_registry::missingFunction("HslidecollisionCB second-hit judge", ps2CodeWord);
    return 0;
}

namespace gamecore {
inline std::int32_t checkCollisionResultFlags(std::int32_t collisionResult);  // GAMECORE 0x401070C0
}  // namespace gamecore
namespace manager {
inline std::int32_t collisionSlideExceptionCheck(std::int32_t collResult,
                                                 const std::uint8_t* cfg);  // MANAGER 0x40254A98
inline std::int32_t charrootdyn_collDBFilterLayoutClass(std::int32_t obj,
                                                        const std::uint8_t* userData);  // MANAGER 0x4025F398
inline std::int32_t charrootdyn_collDBFilterScrLwsOri(std::int32_t obj,
                                                      const std::uint8_t* userData);  // MANAGER 0x4025F3D8
inline std::int32_t charnodeparent_collDBFilterSelf(std::int32_t obj,
                                                    const std::uint8_t* userData);    // MANAGER 0x4025FFE0
inline int32_t CollisionPlaneJudgeCallbackCameraMove(void* paramPtr, void* userArg);  // MANAGER 0x4029E5E8
inline int32_t CollisionObjectJudgeCallbackExceptPluralObj(void* objPtr,
                                                           void* exceptListPtr);  // MANAGER 0x402A3260
inline bool CollisionPlaneJudgeCallbackParticle(const int32_t* param);            // MANAGER 0x4029E2C8
}  // namespace manager
// The particle emitters' ClipCollisionDirectCallBack record callback (t3 = 0x4029E2C8), adapted
// to the host callback slot's int32_t(void*, void*) shape.
extern "C" std::int32_t aom_ccdrec_CollisionPlaneJudgeCallbackParticle(void* recDB, void* /*userArg*/) {
    return ::manager::CollisionPlaneJudgeCallbackParticle(static_cast<const int32_t*>(recDB)) ? 1 : 0;
}
namespace {
inline void* aomcc_collDBP(std::uint32_t a) {
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(a));
}
}  // namespace
extern "C" std::uint32_t aomcc_collDB_execObjFilter(std::uint32_t ps2CodeWord, std::uint32_t obj, void* userData) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::CollisionObjectJudgeCallbackExceptPluralObj:
        return static_cast<std::uint32_t>(
            ::manager::CollisionObjectJudgeCallbackExceptPluralObj(aomcc_collDBP(obj), userData));
    case fn::manager::charrootdyn_collDBFilterLayoutClass:
        return static_cast<std::uint32_t>(::manager::charrootdyn_collDBFilterLayoutClass(
            static_cast<std::int32_t>(obj), static_cast<const std::uint8_t*>(userData)));
    case fn::manager::charrootdyn_collDBFilterScrLwsOri:
        return static_cast<std::uint32_t>(::manager::charrootdyn_collDBFilterScrLwsOri(
            static_cast<std::int32_t>(obj), static_cast<const std::uint8_t*>(userData)));
    case fn::manager::charnodeparent_collDBFilterSelf:
        return static_cast<std::uint32_t>(::manager::charnodeparent_collDBFilterSelf(
            static_cast<std::int32_t>(obj), static_cast<const std::uint8_t*>(userData)));
    default:
        ::kernel::name_registry::missingFunction("collision DB object filter", ps2CodeWord);
        return 0;
    }
}
extern "C" int aomcc_collDB_execGroupGate(std::uint32_t ps2CodeWord, std::uint8_t*, int, std::uint8_t*, void*) {
    ::kernel::name_registry::missingFunction("collision DB group gate", ps2CodeWord);
    return 0;
}
extern "C" int aomcc_collDB_execElemGate(std::uint32_t ps2CodeWord, std::uint8_t*, int, void*) {
    ::kernel::name_registry::missingFunction("collision DB element gate", ps2CodeWord);
    return 0;
}
extern "C" int aomcc_collDB_execPairGate(std::uint32_t ps2CodeWord, std::uint32_t pairAddr, void* userData) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::checkCollisionResultFlags:
        return ::gamecore::checkCollisionResultFlags(static_cast<std::int32_t>(pairAddr));
    case fn::manager::collisionSlideExceptionCheck:
        return ::manager::collisionSlideExceptionCheck(static_cast<std::int32_t>(pairAddr),
                                                       static_cast<const std::uint8_t*>(userData));
    case fn::manager::CollisionPlaneJudgeCallbackCameraMove:
        return ::manager::CollisionPlaneJudgeCallbackCameraMove(aomcc_collDBP(pairAddr), userData);
    default:
        ::kernel::name_registry::missingFunction("collision DB pair gate", ps2CodeWord);
        return 0;
    }
}

inline bool unagiRealColJudgeFunc(int32_t collResult);  // gamecore/boss/eel.h
namespace gamecore {
inline bool nargaRealColJudgeFunc(int32_t collResult);    // gamecore/boss/narga.h
inline bool nargaColOffsetJudgeFunc(int32_t collResult);  // gamecore/boss/narga.h
}  // namespace gamecore

namespace gamecore {
inline uint32_t pathJudgeFunc(int32_t collResult);                                    // GAMECORE 0x401DB438
inline uint32_t playerPlaneJudgeFunc(int32_t collResult);                             // GAMECORE 0x40171018
inline bool AtkThreeRayJudgeFuncCallBack(int32_t collResult);                         // GAMECORE 0x401FE400
inline bool MinoAWallThroughCallBack(int32_t collResult);                             // GAMECORE 0x401694C0
inline bool MinoBWallThroughCallBack(int32_t collResult, const uint64_t* maskValue);  // RETAIL GAMECORE 0x40168E10
inline bool WallThroughCallBack(int32_t collResult, const uint64_t* maskValue);       // RETAIL GAMECORE 0x4016A0C8
inline bool minoBRealColJudgeFunc(int32_t collResult);                                // RETAIL GAMECORE 0x40168D80
}  // namespace gamecore
namespace manager {
inline bool CollisionPlaneJudgeCallbackCameraLeave(const int32_t* param);              // MANAGER 0x4029E9C8
inline std::int32_t collisionRejectListLong(std::int32_t collResult);                  // MANAGER 0x402DF798
inline bool CollisionObjectJudgeCallbackExceptOneObj(int32_t obj, int32_t exceptObj);  // MANAGER 0x402A31A8
inline int32_t CollisionPlaneJudgeCallbackArrow(const int32_t* param);                 // MANAGER 0x4029E3F8
}  // namespace manager
inline bool check_flags_equal(void* collisionDB, const uint64_t* maskAndValue);    // GAMECORE 0x401F8048
inline bool isValidCollisionSurface(int32_t collResult);                           // GAMECORE 0x40184EA0
inline int32_t checkNoTarget(int32_t objHandle);                                   // GAMECORE 0x401B8AA8
inline uint32_t collisionObjectJudgeExceptOneObj(uint32_t obj, uint32_t userArg);  // GAMECORE 0x401AF3D8
inline uint32_t checkCharacterAttackAttr(int32_t collResult);                      // GAMECORE 0x401C4118
namespace gamecore {
inline int32_t rejectSameObjFilter(void* obj, void* excludeObj);          // GAMECORE 0x40140CE8
inline int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);                     // GAMECORE 0x4019A188
inline std::int32_t isHorseWithCheck(void* objPtr, void* exceptListPtr);  // GAMECORE 0x401D65A0
}  // namespace gamecore
namespace manager {
inline int32_t CollisionObjectJudgeCallbackExceptDescendPluralObj(void* objPtr,
                                                                  void* exceptListPtr);  // MANAGER 0x402AFAB0
inline int32_t clipCollDirectExceptFilter(void* obj, void* exceptObj);                   // MANAGER 0x402B8F18
}  // namespace manager
inline uint32_t isProjectileCollisionTargetExcluded(uint32_t obj);  // GAMECORE 0x4016B6A8
namespace {
inline std::int32_t aomcc_ccdWord(const void* p) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)));
}
}  // namespace
extern "C" std::int32_t (*aomcc_clip_ccdFilterFn(std::uint32_t ps2CodeWord))(void*, void*) {
    if (ps2CodeWord == 0u)
        return nullptr;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::checkNoTarget:
        return [](void* obj, void*) -> std::int32_t { return ::checkNoTarget(aomcc_ccdWord(obj)); };
    case fn::manager::
        CollisionObjectJudgeCallbackExceptOneObj:  // CollisionObjectJudgeCallbackExceptOneObj (sightApplyBaseYaw 0x40163708)
        return [](void* obj, void* user) -> std::int32_t {
            return ::manager::CollisionObjectJudgeCallbackExceptOneObj(aomcc_ccdWord(obj), aomcc_ccdWord(user)) ? 1 : 0;
        };
    case fn::gamecore::collisionObjectJudgeExceptOneObj:  // computeScalarLerpNormalizeChain's t0 (0x401ACE14)
        return [](void* obj, void* user) -> std::int32_t {
            return static_cast<std::int32_t>(::collisionObjectJudgeExceptOneObj(
                static_cast<std::uint32_t>(aomcc_ccdWord(obj)), static_cast<std::uint32_t>(aomcc_ccdWord(user))));
        };
    case fn::gamecore::isNotEqual:
        return [](void* obj, void* user) -> std::int32_t { return ::gamecore::rejectSameObjFilter(obj, user); };
    case fn::gamecore::isProjectileCollisionTargetExcluded:
        return [](void* obj, void*) -> std::int32_t {
            return static_cast<std::int32_t>(
                ::isProjectileCollisionTargetExcluded(static_cast<std::uint32_t>(aomcc_ccdWord(obj))));
        };
    case fn::gamecore::AI_JudgeNotCharaObjFunc:
        return [](void* obj, void*) -> std::int32_t {
            return ::gamecore::AI_JudgeNotCharaObjFunc(static_cast<std::uint32_t>(aomcc_ccdWord(obj)));
        };
    case fn::gamecore::isHorseWithCheck:
        return [](void* obj, void* user) -> std::int32_t { return ::gamecore::isHorseWithCheck(obj, user); };
    case fn::manager::CollisionObjectJudgeCallbackExceptPluralObj:
        return [](void* obj, void* user) -> std::int32_t {
            return ::manager::CollisionObjectJudgeCallbackExceptPluralObj(obj, user);
        };
    case fn::manager::CollisionObjectJudgeCallbackExceptDescendPluralObj:
        return [](void* obj, void* user) -> std::int32_t {
            return ::manager::CollisionObjectJudgeCallbackExceptDescendPluralObj(obj, user);
        };
    case fn::manager::clipCollDirectExceptFilter:
        return [](void* obj, void* user) -> std::int32_t { return ::manager::clipCollDirectExceptFilter(obj, user); };
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionDirectCallBack filter", ps2CodeWord);
        return [](void*, void*) -> std::int32_t { return 0; };
    }
}
extern "C" std::int32_t (*aomcc_clip_ccdObjPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*, void*, float) {
    if (ps2CodeWord == 0u)
        return nullptr;
    ::kernel::name_registry::missingFunction("ClipCollisionDirectCallBack pre", ps2CodeWord);
    return [](void*, void*, void*, void*, float) -> std::int32_t { return 0; };
}
extern "C" std::int32_t (*aomcc_clip_ccdLeafPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*) {
    if (ps2CodeWord == 0u)
        return nullptr;
    ::kernel::name_registry::missingFunction("ClipCollisionDirectCallBack sweep", ps2CodeWord);
    return [](void*, void*, void*) -> std::int32_t { return 0; };
}
inline uint32_t checkCollisionTypeFilter(int32_t collResult);  // 0x40200B70, global scope
namespace gamecore {
inline uint32_t weaponRayJudgeFunc(int32_t collResult);         // game_util/collision_judge_funcs.h
inline uint32_t playerPlaneJudgeFuncCameraFilter(void* param);  // game_util/collision_judge_funcs.h
}
inline uint32_t checkStateForActionFlags(int32_t collResult);                                // GAMECORE 0x40107DE8
inline uint32_t arrowFilter(int32_t collResult);                                             // GAMECORE 0x40134538
extern "C" std::int64_t character_ikcolattrfilter(std::int32_t* entry, std::int32_t param);  // GAMECORE 0x4013B4F0
inline uint64_t getCollisionAttrBit46(int32_t collResult);                                   // GAMECORE 0x4013B748
inline uint32_t projectileHitFilter(int32_t collResult);                                     // GAMECORE 0x4016B7C8
inline bool check_flags_at_least(void* collisionDB, const uint64_t* maskAndThreshold);       // GAMECORE 0x40219F48
namespace gamecore {
inline int32_t isCollisionValidBasic(int32_t collResult);                          // GAMECORE 0x4015A900
inline int32_t isCollisionValidMovement(int32_t collResult);                       // GAMECORE 0x4015A988
inline int32_t slideJudgeFuncCallBack(int32_t collResult);                         // GAMECORE 0x401930E0
inline uint32_t AI_JudgeColAttrFunc(int32_t collResult);                           // GAMECORE 0x4019A1A8
inline int32_t isCollisionTypeNotSpecific(void* rec, void* userArg);               // GAMECORE 0x40208060
extern "C" inline std::int64_t isJumpEdgeAttr(std::int32_t* entry, std::int32_t);  // GAMECORE 0x4020B510
}  // namespace gamecore
namespace manager {
inline int32_t CollisionPlaneJudgeCallbackCameraVisibility(void* paramPtr, void* userArg);  // MANAGER 0x402AABD8
}  // namespace manager
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*) {
    if (ps2CodeWord == 0u)
        return nullptr;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::pathJudgeFunc:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::gamecore::pathJudgeFunc(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::playerPlaneJudgeFunc:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::gamecore::playerPlaneJudgeFunc(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::playerPlaneJudgeFuncCameraFilter:  // player_collision_check_direct_water_surface_plus's t3
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::gamecore::playerPlaneJudgeFuncCameraFilter(rec));
        };
    case fn::gamecore::AtkThreeRayJudgeFuncCallBack:
        return [](void* rec, void*) -> std::int32_t {
            return ::gamecore::AtkThreeRayJudgeFuncCallBack(aomcc_ccdWord(rec)) ? 1 : 0;
        };
    case fn::gamecore::MinoAWallThroughCallBack:  // SCRFuncMinoASetTemporaryTarget's t3
        return [](void* rec, void*) -> std::int32_t {
            return ::gamecore::MinoAWallThroughCallBack(aomcc_ccdWord(rec)) ? 1 : 0;
        };
    case fn::gamecore::MinoBWallThroughCallBack:  // SCRFuncMinoBSetTemporaryTarget's t3, user = {mask, value}
        return [](void* rec, void* user) -> std::int32_t {
            return ::gamecore::MinoBWallThroughCallBack(aomcc_ccdWord(rec), static_cast<const uint64_t*>(user)) ? 1 : 0;
        };
    case fn::gamecore::WallThroughCallBack:  // minotaur C's target and bridge rays' t3, user = {mask, value}
        return [](void* rec, void* user) -> std::int32_t {
            return ::gamecore::WallThroughCallBack(aomcc_ccdWord(rec), static_cast<const uint64_t*>(user)) ? 1 : 0;
        };
    case fn::gamecore::minoBRealColJudgeFunc:  // nico_BossMinotaurStart's real judge function (user path work +0x3C54)
        return [](void* rec, void*) -> std::int32_t {
            return ::gamecore::minoBRealColJudgeFunc(aomcc_ccdWord(rec)) ? 1 : 0;
        };
    case fn::gamecore::unagiRealColJudgeFunc:  // nico_unagiBossStart's real judge function (user path work +0x10)
        return [](void* rec, void*) -> std::int32_t { return ::unagiRealColJudgeFunc(aomcc_ccdWord(rec)) ? 1 : 0; };
    case fn::gamecore::nargaRealColJudgeFunc:  // nico_nargaBossStart's real judge function (user path work +0x10)
        return [](void* rec, void*) -> std::int32_t {
            return ::gamecore::nargaRealColJudgeFunc(aomcc_ccdWord(rec)) ? 1 : 0;
        };
    case fn::gamecore::nargaColOffsetJudgeFunc:  // nico_nargaBossStart's col-offset judge (worm ctrl work +0xF0)
        return [](void* rec, void*) -> std::int32_t {
            return ::gamecore::nargaColOffsetJudgeFunc(aomcc_ccdWord(rec)) ? 1 : 0;
        };
    case fn::gamecore::check_flags_equal:
        return [](void* rec, void* user) -> std::int32_t {
            return ::check_flags_equal(rec, static_cast<const uint64_t*>(user)) ? 1 : 0;
        };
    case fn::manager::CollisionPlaneJudgeCallbackCameraLeave:
        return [](void* rec, void*) -> std::int32_t {
            return ::manager::CollisionPlaneJudgeCallbackCameraLeave(static_cast<const int32_t*>(rec)) ? 1 : 0;
        };
    case fn::manager::collisionRejectListLong:
        return [](void* rec, void*) -> std::int32_t { return ::manager::collisionRejectListLong(aomcc_ccdWord(rec)); };
    case fn::manager::isCollisionAttrTypeNot16:  // placeLayoutOnCollisionSurface's t3 (0x402822E4)
        return [](void* rec, void*) -> std::int32_t { return ::manager::isCollisionAttrTypeNot16(aomcc_ccdWord(rec)); };
    case fn::gamecore::isValidCollisionSurface:  // checkTwoBoneCollisionRay's t1 through _SCRGetCollisionTwoBoneRay3D
        return [](void* rec, void*) -> std::int32_t { return ::isValidCollisionSurface(aomcc_ccdWord(rec)) ? 1 : 0; };
    case fn::manager::
        CollisionPlaneJudgeCallbackArrow:  // CollisionPlaneJudgeCallbackArrow (sightApplyBaseYaw 0x4016370C)
        return [](void* rec, void*) -> std::int32_t {
            return ::manager::CollisionPlaneJudgeCallbackArrow(static_cast<const int32_t*>(rec));
        };
    case fn::gamecore::checkCollisionTypeFilter:  // perceptionExec / perceptionExec2's t0 (0x40200B70)
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::checkCollisionTypeFilter(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::checkCharacterAttackAttr:  // computeScalarLerpNormalizeChain's t3 (0x401c1b50)
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::checkCharacterAttackAttr(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::weaponRayJudgeFunc:  // the retail weapon two-bone rays' t1
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::gamecore::weaponRayJudgeFunc(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::checkStateForActionFlags:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::checkStateForActionFlags(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::arrowFilter:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::arrowFilter(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::character_ikcolattrfilter:
        return [](void* rec, void* user) -> std::int32_t {
            return ::character_ikcolattrfilter(static_cast<std::int32_t*>(rec), aomcc_ccdWord(user)) != 0 ? 1 : 0;
        };
    case fn::gamecore::getCollisionAttrBit46:  // bit 46: the caller's beq tests all 64 bits
        return
            [](void* rec, void*) -> std::int32_t { return ::getCollisionAttrBit46(aomcc_ccdWord(rec)) != 0 ? 1 : 0; };
    case fn::gamecore::isCollisionValidBasic:
        return [](void* rec, void*) -> std::int32_t { return ::gamecore::isCollisionValidBasic(aomcc_ccdWord(rec)); };
    case fn::gamecore::isCollisionValidMovement:
        return
            [](void* rec, void*) -> std::int32_t { return ::gamecore::isCollisionValidMovement(aomcc_ccdWord(rec)); };
    case fn::gamecore::projectileHitFilter:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::projectileHitFilter(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::slideJudgeFuncCallBack:
        return [](void* rec, void*) -> std::int32_t { return ::gamecore::slideJudgeFuncCallBack(aomcc_ccdWord(rec)); };
    case fn::gamecore::AI_JudgeColAttrFunc:
        return [](void* rec, void*) -> std::int32_t {
            return static_cast<std::int32_t>(::gamecore::AI_JudgeColAttrFunc(aomcc_ccdWord(rec)));
        };
    case fn::gamecore::moveCtrlWallJudgeFunc:
        return
            [](void* rec, void* user) -> std::int32_t { return ::gamecore::moveCtrlWallJudgeFunc(rec, user) ? 1 : 0; };
    case fn::gamecore::isCollisionTypeNotSpecific:
        return [](void* rec, void* user) -> std::int32_t { return ::gamecore::isCollisionTypeNotSpecific(rec, user); };
    case fn::gamecore::isJumpEdgeAttr:
        return [](void* rec, void* user) -> std::int32_t {
            return ::gamecore::isJumpEdgeAttr(static_cast<std::int32_t*>(rec), aomcc_ccdWord(user)) != 0 ? 1 : 0;
        };
    case fn::gamecore::check_flags_at_least:
        return [](void* rec, void* user) -> std::int32_t {
            return ::check_flags_at_least(rec, static_cast<const uint64_t*>(user)) ? 1 : 0;
        };
    case fn::gamecore::coliJudgeNotWater:
        return
            [](void* rec, void* user) -> std::int32_t { return ::gamecore::coliJudgeNotWater(rec, user) != 0 ? 1 : 0; };
    case fn::manager::CollisionPlaneJudgeCallbackParticle:
        return [](void* rec, void*) -> std::int32_t {
            return ::manager::CollisionPlaneJudgeCallbackParticle(static_cast<const int32_t*>(rec)) ? 1 : 0;
        };
    case fn::manager::CollisionPlaneJudgeCallbackCameraMove:
        return [](void* rec, void* user) -> std::int32_t {
            return ::manager::CollisionPlaneJudgeCallbackCameraMove(rec, user);
        };
    case fn::manager::CollisionPlaneJudgeCallbackCameraVisibility:
        return [](void* rec, void* user) -> std::int32_t {
            return ::manager::CollisionPlaneJudgeCallbackCameraVisibility(rec, user);
        };
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionDirectCallBack record", ps2CodeWord);
        return [](void*, void*) -> std::int32_t { return 0; };
    }
}

namespace gamecore {
inline void bossWeakPointHitDetection(uintptr_t collisionDB, uint8_t (*hitRecord)[16]);  // 0x401ABBB8
inline void checkBossWeakPointHit(uintptr_t collisionDB, uint8_t (*hitRecord)[16]);      // 0x401AC460
}  // namespace gamecore
extern "C" void aomcc_collGroup_execCallback(std::uint32_t ps2CodeWord, std::int32_t entry, std::int32_t param) {
    const std::uintptr_t e = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(entry));
    auto* const buf =
        reinterpret_cast<std::uint8_t (*)[16]>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(param)));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::bossWeakPointHitDetection:
        ::gamecore::bossWeakPointHitDetection(e, buf);
        return;
    case fn::gamecore::checkBossWeakPointHit:
        ::gamecore::checkBossWeakPointHit(e, buf);
        return;
    default:
        ::kernel::name_registry::missingFunction("GetCollisionDBGroupCallBack", ps2CodeWord);
        return;
    }
}

// ClipCollisionFinderCallBack (MANAGER 0x402A09F0) filter word, `jalr`ed with a0 = the 8-byte
// entry, a1 = the caller's argument.  _SCRGetCollisionTwoBoneRay3D forwards its t1 here.
// HOST CHOICE: a skipped word resolves to a stub returning 0, the reject.
extern "C" std::int64_t (*aomcc_clip_finderFilterFn(std::uint32_t ps2CodeWord))(std::int32_t*, std::int32_t) {
    if (ps2CodeWord == 0u)
        return nullptr;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::isValidCollisionSurface:
        return [](std::int32_t* entry, std::int32_t) -> std::int64_t {
            return ::isValidCollisionSurface(aomcc_ccdWord(entry)) ? 1 : 0;
        };
    default:
        ::kernel::name_registry::missingFunction("ClipCollisionFinderCallBack filter", ps2CodeWord);
        return [](std::int32_t*, std::int32_t) -> std::int64_t { return 0; };
    }
}

namespace gamecore {
inline void clearBossBgmSlots(std::int32_t obj);    // GAMECORE 0x4012C7A8
inline void clearEnvBgmSlot(std::int32_t obj);      // GAMECORE 0x4012C840
inline void clearScriptBgmSlots(std::int32_t obj);  // GAMECORE 0x4012C880
inline void nopBgmCallback(std::int32_t obj);       // GAMECORE 0x4012C918
}  // namespace gamecore
extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::clearBossBgmSlots:
        ::gamecore::clearBossBgmSlots(slot);
        return;
    case fn::gamecore::clearEnvBgmSlot:
        ::gamecore::clearEnvBgmSlot(slot);
        return;
    case fn::gamecore::clearScriptBgmSlots:
        ::gamecore::clearScriptBgmSlots(slot);
        return;
    case fn::gamecore::nopBgmCallback:
        ::gamecore::nopBgmCallback(slot);
        return;
    default:
        ::kernel::name_registry::missingFunction("BGM standby-slot hook", ps2CodeWord, "(slot=0x%08x)",
                                                 static_cast<unsigned>(slot));
        return;
    }
}

// The word setScrDemoMangerFinishCallback stores at GAMECORE .data 0x4022E550, `jalr`'d by
// scrDemoManagerFiber with a0 = the word at 0x4022E554.
namespace gamecore {
inline void stopFinishedDemoBgm(void* bgmWork);  // GAMECORE 0x40118D60
}  // namespace gamecore
extern "C" void aomcc_scrDemoMgr_execFinishCallback(std::uint32_t ps2CodeWord, std::uint32_t param) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::stopFinishedDemoBgm:
        ::gamecore::stopFinishedDemoBgm(::kernel::ps2mem::ps2ptr<void>(param));
        return;
    default:
        ::kernel::name_registry::missingFunction("scr demo manager finish callback", ps2CodeWord, "(param=0x%08x)",
                                                 static_cast<unsigned>(param));
        return;
    }
}

// The option setter table, RETAIL GAMECORE .data 0x4022D788, and getter table 0x4022D750: twelve
// R_MIPS_32 .text words each, `jalr`'d by optionWorkWriteToSetters / optionWorkReadFromGetters
// (roles).
inline void setOptionBrightness(int32_t param);  // ui/option_accessors.h
inline void setOptionScreenOffsetX(int32_t param);
inline void setOptionScreenOffsetY(int32_t param);
inline void setOptionScreenWide(int32_t param);
inline void setOptionProgressive(int32_t param);
inline void setOptionVibration(int32_t param);
inline void setOptionFreeModeRevUD(int32_t param);
inline void setOptionFreeModeRevLR(int32_t param);
inline void setOptionFreeModeVelRatio(int32_t param);
inline void setOptionSightOnRevUD(int32_t param);
inline void setOptionSightOnRevLR(int32_t param);
namespace gamecore {
inline void setOptionSoundMode(int32_t soundMode);  // ui/option.h
}  // namespace gamecore
extern "C" void aomcc_optionSetter_exec(std::uint32_t ps2CodeWord, std::int32_t value) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::setOptionBrightness:
        ::setOptionBrightness(value);
        return;
    case fn::gamecore::setOptionScreenOffsetX:
        ::setOptionScreenOffsetX(value);
        return;
    case fn::gamecore::setOptionScreenOffsetY:
        ::setOptionScreenOffsetY(value);
        return;
    case fn::gamecore::setOptionScreenWide:
        ::setOptionScreenWide(value);
        return;
    case fn::gamecore::setOptionProgressive:
        ::setOptionProgressive(value);
        return;
    case fn::gamecore::setOptionSoundMode:
        ::gamecore::setOptionSoundMode(value);
        return;
    case fn::gamecore::setOptionVibration:
        ::setOptionVibration(value);
        return;
    case fn::gamecore::setOptionFreeModeRevUD:
        ::setOptionFreeModeRevUD(value);
        return;
    case fn::gamecore::setOptionFreeModeRevLR:
        ::setOptionFreeModeRevLR(value);
        return;
    case fn::gamecore::setOptionFreeModeVelRatio:
        ::setOptionFreeModeVelRatio(value);
        return;
    case fn::gamecore::setOptionSightOnRevUD:
        ::setOptionSightOnRevUD(value);
        return;
    case fn::gamecore::setOptionSightOnRevLR:
        ::setOptionSightOnRevLR(value);
        return;
    default:
        ::kernel::name_registry::missingFunction("option setter", ps2CodeWord, "(value=%d)", static_cast<int>(value));
        return;
    }
}

inline int32_t getOptionBrightness();  // ui/option_accessors.h
inline int32_t getOptionScreenOffsetX();
inline int32_t getOptionScreenOffsetY();
inline int32_t getOptionScreenWide();
inline int32_t getOptionProgressive();
inline int32_t getOptionSoundMode();
inline int32_t getOptionVibration();
inline int32_t getOptionFreeModeRevUD();
inline int32_t getOptionFreeModeRevLR();
inline int32_t getOptionFreeModeVelRatio();
inline int32_t getOptionSightOnRevUD();
inline int32_t getOptionSightOnRevLR();
extern "C" std::int32_t aomcc_optionGetter_exec(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::getOptionBrightness:
        return ::getOptionBrightness();
    case fn::gamecore::getOptionScreenOffsetX:
        return ::getOptionScreenOffsetX();
    case fn::gamecore::getOptionScreenOffsetY:
        return ::getOptionScreenOffsetY();
    case fn::gamecore::getOptionScreenWide:
        return ::getOptionScreenWide();
    case fn::gamecore::getOptionProgressive:
        return ::getOptionProgressive();
    case fn::gamecore::getOptionSoundMode:
        return ::getOptionSoundMode();
    case fn::gamecore::getOptionVibration:
        return ::getOptionVibration();
    case fn::gamecore::getOptionFreeModeRevUD:
        return ::getOptionFreeModeRevUD();
    case fn::gamecore::getOptionFreeModeRevLR:
        return ::getOptionFreeModeRevLR();
    case fn::gamecore::getOptionFreeModeVelRatio:
        return ::getOptionFreeModeVelRatio();
    case fn::gamecore::getOptionSightOnRevUD:
        return ::getOptionSightOnRevUD();
    case fn::gamecore::getOptionSightOnRevLR:
        return ::getOptionSightOnRevLR();
    default:
        ::kernel::name_registry::missingFunction("option getter", ps2CodeWord);
        // Host choice: a skipped word stores 0 into the option work word.
        return 0;
    }
}

// The memory-card load check, RETAIL GAMECORE .bss 0x4023BB00: the word bootMemoryCardLoadScriptNoBlock
// stores from its a1, `jalr`'d by the card-I/O child (0x401633BC) with no argument.
namespace gamecore {
inline int32_t opflowCompareOptionData();  // RETAIL 0x4011DCE0, save/title_load_status_callback.h
}  // namespace gamecore
extern "C" std::int32_t aomcc_mcLoadCheck_exec(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::opflowCompareOptionData:
        return ::gamecore::opflowCompareOptionData();
    default:
        ::kernel::name_registry::missingFunction("memory-card load check", ps2CodeWord);
        // Host choice: nonzero, so a missing check never loads the card's option data.
        return 1;
    }
}

// The line-object create table, MANAGER .data 0x4030FB40: 26 R_MIPS_32 .text words that
// lineObjectInit (0x4021A528) `jalr`s with a0 = slot & 1, storing v0 at 0x4031BFF0 + 4*slot.
// Thirteen words, each in two slots; every one has a ported body.
namespace manager {
inline void* allocLineDisplayGifPacket(int32_t typeIndex);
inline void* lineDispAllocGifPacket_Fog_4qw(int32_t typeIndex);
inline void* lineDispAllocGifPacket_FogCol_5qw(int32_t typeIndex);
inline int32_t allocLineObjectSinCosPacket(int32_t typeIndex);
inline int32_t allocLineObjectTemplatePacket12(int32_t typeIndex);
inline void* buildLineCircleScissorBuffer(int32_t typeIndex);
inline void* buildLineCircleFogBuffer(int32_t typeIndex);
inline void* buildLineCirclePositionBuffer(int32_t typeIndex);
inline int32_t allocLineObjectCubePacket(int32_t typeIndex);
inline int32_t allocLineObjectTrianglePacket(int32_t typeIndex);
inline int32_t allocLineObjectTemplatePacket4(int32_t typeIndex);
inline int32_t allocLineObjectTemplatePacket3(int32_t typeIndex);
inline void* lineDispAllocGifPacket_Frame2_10qw(int32_t typeIndex);
}  // namespace manager
extern "C" std::uint32_t aomcc_lineObject_execCreate(std::uint32_t ps2CodeWord, std::int32_t typeIndex) {
    auto w = [](const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)); };
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::allocLineDisplayGifPacket:
        return w(::manager::allocLineDisplayGifPacket(typeIndex));
    case fn::manager::lineDispAllocGifPacket_Fog_4qw:
        return w(::manager::lineDispAllocGifPacket_Fog_4qw(typeIndex));
    case fn::manager::lineDispAllocGifPacket_FogCol_5qw:
        return w(::manager::lineDispAllocGifPacket_FogCol_5qw(typeIndex));
    case fn::manager::allocLineObjectSinCosPacket:
        return static_cast<std::uint32_t>(::manager::allocLineObjectSinCosPacket(typeIndex));
    case fn::manager::allocLineObjectTemplatePacket12:
        return static_cast<std::uint32_t>(::manager::allocLineObjectTemplatePacket12(typeIndex));
    case fn::manager::buildLineCircleScissorBuffer:
        return w(::manager::buildLineCircleScissorBuffer(typeIndex));
    case fn::manager::buildLineCircleFogBuffer:
        return w(::manager::buildLineCircleFogBuffer(typeIndex));
    case fn::manager::buildLineCirclePositionBuffer:
        return w(::manager::buildLineCirclePositionBuffer(typeIndex));
    case fn::manager::allocLineObjectCubePacket:
        return static_cast<std::uint32_t>(::manager::allocLineObjectCubePacket(typeIndex));
    case fn::manager::allocLineObjectTrianglePacket:
        return static_cast<std::uint32_t>(::manager::allocLineObjectTrianglePacket(typeIndex));
    case fn::manager::allocLineObjectTemplatePacket4:
        return static_cast<std::uint32_t>(::manager::allocLineObjectTemplatePacket4(typeIndex));
    case fn::manager::allocLineObjectTemplatePacket3:
        return static_cast<std::uint32_t>(::manager::allocLineObjectTemplatePacket3(typeIndex));
    case fn::manager::lineDispAllocGifPacket_Frame2_10qw:
        return w(::manager::lineDispAllocGifPacket_Frame2_10qw(typeIndex));
    default:
        ::kernel::name_registry::missingFunction("line-object create", ps2CodeWord, "(typeIndex=%d)",
                                                 static_cast<int>(typeIndex));
        // Host choice: a skipped word stores 0 into its 0x4031BFF0 cell.
        return 0;
    }
}

// Sprite-menu class POST and DRAW words: spriteMenuSetupLayers stores 0x40295358 / 0x40299638 at
// cls+0x24 / +0x28.
namespace manager {
inline void spriteMenuPost(std::uint32_t obj, std::uint32_t flags, std::uint32_t eventCb, std::uint32_t work,
                           float dt);           // RETAIL MANAGER 0x40295358, sprite/sprite_menu_retail_engine.h
inline void spriteMenuDraw(std::uint32_t obj);  // RETAIL MANAGER 0x40299638, same file
}  // namespace manager
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::spriteMenuPost) {
        ::manager::spriteMenuPost(self, flags, eventCb, work, deltaTime);
        return;
    }
    ::kernel::name_registry::missingFunction("sprite-menu class POST", ps2CodeWord, "(self=0x%08x)",
                                             static_cast<unsigned>(self));
}
namespace gamecore {
inline void player_life_anim(uint8_t* playerObj);
}
namespace gamecore {
inline void boss_life_anim(void* bossLifeObj);
}
extern "C" void aomcc_spriteMenu_execPartAnimCb(std::uint32_t ps2CodeWord, std::uint32_t entry,
                                                std::uint32_t /*layerAnim*/) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::player_life_anim) {
        ::gamecore::player_life_anim(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(entry)));
        return;
    }
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::boss_life_anim) {  // reads a0 only
        ::gamecore::boss_life_anim(reinterpret_cast<void*>(static_cast<std::uintptr_t>(entry)));
        return;
    }
    ::kernel::name_registry::missingFunction("sprite-menu part anim", ps2CodeWord, "(entry=0x%08x)",
                                             static_cast<unsigned>(entry));
}
// Auto fit: a sprite menu (title, pause, options, save/load, alerts, popups) keeps the 4:3-centred
// place (SpriteBackend::autofitExempt); only the gameplay HUD spreads to the window's sides, with it the
// one menu a gauge's thread draws (aom_hudElementNow): the Time Attack countdown.
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::spriteMenuDraw) {
        const int exempt = aom_hudElementNow() < 0 ? 1 : 0;
        ::manager::getSpriteBackend().autofitExempt += exempt;
        ::aom::dbg::alertShowTick(self);
        ::manager::menuui::AlertRedraw alerts;
        ::manager::menuui::alertRedrawBegin(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(self)->type == ::kernel::kScriptSpriteMenuObj
                ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                      &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(self)->spriteMenu90))
                : 0u,
            alerts);
        ::manager::spriteMenuDraw(self);
        ::manager::menuui::alertRedrawEnd(alerts);
        ::manager::getSpriteBackend().autofitExempt -= exempt;
        return;
    }
    ::kernel::name_registry::missingFunction("sprite-menu class DRAW", ps2CodeWord, "(self=0x%08x)",
                                             static_cast<unsigned>(self));
}
namespace manager {
inline void spriteDrawSpriteUV2(uint8_t* spriteObj, const float* rect, float colorScale, float fade);  // 0x40229AE0
inline void spriteDrawSpriteST2(uint8_t* spriteObj, const float* rect, float colorScale, float fade);  // 0x40229E78
}  // namespace manager
// The GAMECORE HUD chain tables' +0xC words (R_MIPS_32 imports of spriteDrawSpriteUV2 / ST2), jalr'ed by
// smallManagerLayoutUpdate and updateNodeChainSprings with a2 = the entry's +0x14, which neither reads.
extern "C" void aomcc_sprite_execRectDraw(std::uint32_t ps2CodeWord, std::uintptr_t spriteObj, const float* rect,
                                          std::uint32_t /*a2*/, float colorScale, float fade) {
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t f = ::kernel::name_registry::functionOf(ps2CodeWord);
    if (f == fn::manager::spriteDrawSpriteUV2) {
        ::manager::spriteDrawSpriteUV2(reinterpret_cast<uint8_t*>(spriteObj), rect, colorScale, fade);
        return;
    }
    if (f == fn::manager::spriteDrawSpriteST2) {
        ::manager::spriteDrawSpriteST2(reinterpret_cast<uint8_t*>(spriteObj), rect, colorScale, fade);
        return;
    }
    ::kernel::name_registry::missingFunction("HUD chain draw", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(spriteObj));
}
// Script-sprite render block +0x54 (preview +0x4C), `jalr`ed by the type-14 scripts with a1 = -1, which
// the retail body never reads. Its only producer is InitSpriteObj, which stores dispSpriteObj.
namespace manager {
inline void dispSpriteObj(int32_t obj);
}  // RETAIL 0x40299D80
extern "C" void aomcc_spriteClass_execDisp(std::uint32_t ps2CodeWord, std::uint32_t self, std::int32_t layerFilter) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::dispSpriteObj) {
        ::manager::dispSpriteObj(static_cast<std::int32_t>(self));
        return;
    }
    ::kernel::name_registry::missingFunction("script-sprite class disp", ps2CodeWord, "(self=0x%08x)",
                                             static_cast<unsigned>(self));
}

// ClipCollisionDirectCallBackOneObj's leaf-record judge when checkAIPickupCollision passes
// GAMECORE 0x401B3000 as t2 (manager/collision/clip_collision_direct_callback_one_obj.h resolves the word).
inline bool isPickupCollisionAttr(int32_t collResult);  // gamecore/player/sword_line_change_threshold.h
extern "C" std::int32_t aomcc_collision_isPickupCollisionAttr(std::int32_t collResult) {
    return ::isPickupCollisionAttr(collResult) ? 1 : 0;
}

extern "C" void aomcc_scriptAnim_execSubObjCallback(std::uint32_t ps2CodeWord, std::int32_t subObj,
                                                    std::int32_t param) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::checkAIPickupCollision) {
        ::checkAIPickupCollision(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(subObj))),
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(param))));
        return;
    }
    ::kernel::name_registry::missingFunction("script-animation sub-object callback", ps2CodeWord,
                                             "(subObj=0x%08x param=0x%08x)", static_cast<unsigned>(subObj),
                                             static_cast<unsigned>(param));
}
