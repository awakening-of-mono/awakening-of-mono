#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include "character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "script_class_struct.h"
#include "control_def_rec_struct.h"
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"
#include "../../kernel/platform/settings_backend.h"  // taAnyDifficulty (UPGRADED)
#include "../../kernel/pad/control_style_backend.h"  // modernGrabSkipsParachute (UPGRADED)
#include "../../kernel/platform/coop_horse_backend.h"  // mountRefused (UPGRADED)
#ifdef AOM_DIAG_ROW37
#include <cstdio>
#endif

// ---------------------------------------------------------------------------
// Canonical in-tree decls (exact-match precedents, per callee):
// ---------------------------------------------------------------------------
namespace manager {
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
void GetGeometryPointerSurfaceAttribute(std::uint64_t* out, const ::manager::GeometryPointer* geo);
}  // namespace manager

namespace kernel {}  // namespace kernel

extern "C" {}  // extern "C"

extern int getGameClearCnt();

namespace manager {
extern int32_t DldSysUndefSymbol;
extern std::uint32_t MotRootDyn_PENDULUM;
}  // namespace manager

namespace {
// Exact port of SearchSubAnimation (RETAIL MANAGER 0x40257EB0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253328 -- character class offsets
inline std::int32_t SearchSubAnimation(::manager::CharacterClass* cc, std::int32_t key) {
    const std::int32_t count = cc->additionMotionCount;
    std::uint32_t p = static_cast<std::uint32_t>(cc->additionMotions);
    for (std::int32_t i = 0; i < count; ++i, p += 0x80) {
        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(p)->state == ::manager::kAdditionMotionFree)
            continue;
        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(p)->curAnimation == key)
            return i;
    }
    return -1;
}

// Exact port of evalCharaCtrlConditionRow (RETAIL MANAGER 0x4024CF20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40248830 -- 130-entry table: new kinds 0x35/0x52/0x5C/0x64 shift the rest, clear count tests >=; character class offsets
// UPGRADED: ta_any_difficulty -- the clear-count condition (only the idols' Time Attack rows use it) passes in any game
// UPGRADED: control_style -- in Modern the parachute's key fails after a Grab condition: Action alone opens it
// UPGRADED: coop -- a mount row's horse condition fails on a horse with no place for the player, as with no horse there
inline bool evalCharaCtrlConditionRow(std::int32_t obj, ::manager::CharacterClass* cObj, std::int32_t def,
                                      std::uint32_t row) {
    const std::uint32_t c = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cObj));
    const ::manager::CharaControlInput* const dRec =
        ::kernel::ps2mem::ps2ptr<const ::manager::CharaControlInput>(static_cast<std::uint32_t>(def));
    const ::manager::ControlDef* const rowRec = ::kernel::ps2mem::ps2ptr<const ::manager::ControlDef>(row);

    const float fLo = rowRec->lowerLimit;
    const float fHi = rowRec->upperLimit;
    const float fLo2 = fLo * fLo;
    const float fHi2 = fHi * fHi;

    const bool lo10k = (fLo < -10000.0f);
    const bool hi10k = (fHi < -10000.0f);
    const bool lo180 = (fLo < -180.0f);
    const bool hi180 = (fHi < -180.0f);
    const bool lo0 = (fLo < 0.0f);
    const bool hi0 = (fHi < 0.0f);

    std::int32_t aux;
    {
        using ::kernel::ps2mem::ps2ptr;
        const std::uint32_t ref = row + static_cast<std::uint32_t>(offsetof(::manager::ControlDef, auxRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        aux = (base != 0 && base != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
                  ? static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                  : 0;
    }

    const std::int64_t mask64 = rowRec->mask;
    const std::int64_t cmp64 = rowRec->compareValue;
    const std::int32_t invert = rowRec->invert;

    bool notApplicable = false;
    std::int32_t res = 0;

    switch (static_cast<std::uint32_t>(rowRec->conditionKind)) {
    case ::manager::kCtrlCondParentPlaneSlope: {
        if (cObj->layout.hasGeometryPointer == 0)
            break;
        const float v = cObj->parentPlaneSlopeDegree;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondParentPlaneSlopeAverage: {
        if (cObj->layout.hasGeometryPointer == 0)
            break;
        const float v = cObj->parentPlaneSlopeAverage;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondParentPlaneTurnYAngle: {
        if (cObj->layout.hasGeometryPointer == 0)
            break;
        const float v = cObj->parentPlaneTurnYAngle;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondSlopeUpwardAngleAverage: {
        if (cObj->layout.hasGeometryPointer == 0)
            break;
        const float v = cObj->slopeUpwardAngleAverage;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondParentColAttr:
        if (cObj->layout.hasGeometryPointer != 0 &&
            ::kernel::platform::coop::mountRefused(obj, cObj, def, row, &cObj->layout.geometryPointer,
                                                   &evalCharaCtrlConditionRow))
            break;
        res = (((cmp64) < 0) ? ((((static_cast<std::int64_t>(cObj->parentColAttr)) & (mask64)) != 0) ? 1 : 0)
                             : ((((static_cast<std::int64_t>(cObj->parentColAttr)) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    case ::manager::kCtrlCondParentUpperPlaneAttr: {
        if (cObj->parentEdgeSearch.hasUpperPlane == 0)
            break;
        res = (((cmp64) < 0) ? ((((cObj->parentEdgeSearch.upperPlaneAttr) & (mask64)) != 0) ? 1 : 0)
                             : ((((cObj->parentEdgeSearch.upperPlaneAttr) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }
    case ::manager::kCtrlCondVColPlaneAttr: {
        if (cObj->vColFindInfo.linked == 0)
            break;
        if (::kernel::platform::coop::mountRefused(obj, cObj, def, row, &cObj->vColFindInfo.geometryPointer,
                                                   &evalCharaCtrlConditionRow))
            break;
        res = (((cmp64) < 0) ? ((((cObj->vColPlaneAttr) & (mask64)) != 0) ? 1 : 0)
                             : ((((cObj->vColPlaneAttr) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }
    case ::manager::kCtrlCondHColAttr: {
        if (cObj->hColFindInfo.linked == 0)
            break;
        if (::kernel::platform::coop::mountRefused(obj, cObj, def, row, &cObj->hColFindInfo.geometryPointer,
                                                   &evalCharaCtrlConditionRow))
            break;
        std::uint64_t attr[2];
        ::manager::GetGeometryPointerSurfaceAttribute(attr, &cObj->hColFindInfo.geometryPointer);
        res = (((cmp64) < 0) ? ((((static_cast<std::int64_t>(attr[0])) & (mask64)) != 0) ? 1 : 0)
                             : ((((static_cast<std::int64_t>(attr[0])) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }
    case ::manager::kCtrlCondLostGround: {
        if (static_cast<std::int32_t>(cObj->lostGround) == 0)
            break;
        if (mask64 < 0) {
            res = 1;
            break;
        }
        res =
            (((cmp64) < 0) ? ((((static_cast<std::int64_t>(cObj->lastParentColAttr)) & (mask64)) != 0) ? 1 : 0)
                           : ((((static_cast<std::int64_t>(cObj->lastParentColAttr)) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }
    case ::manager::kCtrlCondControlledTargetAttr: {
        if (static_cast<std::int32_t>(static_cast<std::int8_t>(cObj->hasControlledTarget)) == 0)
            break;
        std::uint64_t attr[2];
        ::manager::GetGeometryPointerSurfaceAttribute(attr, &cObj->controlledTargetGeometryPointer);
        res = (((cmp64) < 0) ? ((((static_cast<std::int64_t>(attr[0])) & (mask64)) != 0) ? 1 : 0)
                             : ((((static_cast<std::int64_t>(attr[0])) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }
    case ::manager::kCtrlCondDamageSurfaceAttr: {
        if (dRec->weaponDamaged == 0)
            break;
        std::uint64_t attr[2];
        ::manager::GetGeometryPointerSurfaceAttribute(attr, &cObj->damage.hitGeometryPointer);
        res = (((cmp64) < 0) ? ((((static_cast<std::int64_t>(attr[0])) & (mask64)) != 0) ? 1 : 0)
                             : ((((static_cast<std::int64_t>(attr[0])) & (mask64)) == (cmp64)) ? 1 : 0));
        break;
    }

    case ::manager::kCtrlCondGroundVelocityDeltaDirX: {
        const float v = dRec->groundVelocityDeltaDirX;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDeltaDirY: {
        const float v = dRec->groundVelocityDeltaDirY;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDeltaDirZ: {
        const float v = dRec->groundVelocityDeltaDirZ;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDirX: {
        const float v = dRec->groundVelocityDirX;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDirY: {
        const float v = dRec->groundVelocityDirY;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDirZ: {
        const float v = dRec->groundVelocityDirZ;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGroundVelocityDeltaLen: {
        const float v = cObj->layout.geoDynamics->groundVelocityDeltaLen;
        res = (((lo10k) || (fLo < v)) ? (((hi10k) || (v < fHi)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondGroundSpeed: {
        const float v = dRec->groundSpeedSq;
        res = (((lo10k) || (fLo2 <= v)) ? (((hi10k) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondWindOnPlane: {
        const float v = cObj->windOnPlaneSq;
        res = (((lo10k) || (fLo2 <= v)) ? (((hi10k) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondGroundVelocityHeading: {
        const float v = dRec->groundVelocityHeading;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalGroundVelocityX: {
        const float v = dRec->localGroundVelocityX;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalGroundVelocityY: {
        const float v = dRec->localGroundVelocityY;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalGroundVelocityZ: {
        const float v = dRec->localGroundVelocityZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondWindHeading: {
        const float v = dRec->windHeading;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondNegLocalWindX: {
        const float v = dRec->negLocalWindX;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondNegLocalWindY: {
        const float v = dRec->negLocalWindY;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondNegLocalWindZ: {
        const float v = dRec->negLocalWindZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondParentPlaneUpwardEdgeSlope: {
        if (cObj->parentEdgeSearch.found == 0)
            break;
        const float v = cObj->parentEdgeSearch.edgeSlope;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondParentPlaneUpperPlaneSlope: {
        if (cObj->parentEdgeSearch.hasUpperPlane == 0)
            break;
        const float v = cObj->parentEdgeSearch.upperPlaneSlope;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondParentEdgeEffectiveHeight: {
        if (cObj->layout.hasGeometryPointer == 0)
            break;
        if (cObj->parentEdgeSearch.found == 0)
            break;
        const float v = cObj->parentEdgeSearch.edgeEffectiveHeight;
        res = (((lo180) || (fLo2 <= v)) ? (((hi180) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondParentEdgeSide: {
        if (cObj->parentEdgeSearch.found == 0) {
            notApplicable = true;
            break;
        }
        const std::int32_t t = cObj->parentEdgeSearch.edgeSide;
        notApplicable = t == 0;
        res = (0 < t) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondEdgeHeight: {
        if (cObj->vColEdgeSearch.found == 0)
            break;
        const float v = cObj->vColEdgeSearch.edgeHeight;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondUpperPlaneSlope: {
        if (cObj->vColEdgeSearch.hasUpperPlane == 0)
            break;
        const float v = cObj->vColEdgeSearch.upperPlaneSlope;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondEdgeEffectiveHeight: {
        if (cObj->vColEdgeSearch.found == 0)
            break;
        const float v = cObj->vColEdgeSearch.edgeEffectiveHeight;
        res = (((lo180) || (fLo2 <= v)) ? (((hi180) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondEdgeLost:
        res = (static_cast<std::int32_t>(cObj->edgeLost) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondNotClimbableWallA:
        res = (static_cast<std::int32_t>(cObj->climbableWallA) == 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondNotClimbableWallB:
        res = (static_cast<std::int32_t>(cObj->climbableWallB) == 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondSlideCornerHit:
        res = static_cast<std::int32_t>(cObj->slideCornerHit);
        break;
    case ::manager::kCtrlCondPendulumStepDone:
        res = (static_cast<std::int32_t>(cObj->pendulumStepDone) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondLandingSurfaceHit:
        res = (static_cast<std::int32_t>(cObj->landingSurfaceHit) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondHasControlledTarget:
        res = (static_cast<std::int32_t>(static_cast<std::int8_t>(cObj->hasControlledTarget)) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondLandingCancelled:
        res = (static_cast<std::int32_t>(cObj->landingCancelled) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondLostParent:
        res = (static_cast<std::int32_t>(cObj->lostParent) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondAreaExist:
        res = (static_cast<std::int32_t>(static_cast<std::int8_t>(cObj->areaExist)) != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondHColFound:
        res = (cObj->hColFindInfo.linked != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondChainFound:
        res = (cObj->chainFindInfo.linked != 0) ? 1 : 0;
        break;

    case ::manager::kCtrlCondVColDistance: {
        if (cObj->vColFindInfo.linked == 0)
            break;
        const float v = cObj->vColDistance;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondVColTurnYAngle: {
        if (cObj->vColFindInfo.linked == 0)
            break;
        const float v = cObj->vColTurnYAngle;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondVColPlaneSlope: {
        if (cObj->vColFindInfo.linked == 0)
            break;
        const float v = cObj->vColPlaneSlopeDegree;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondHColSlope: {
        if (cObj->hColFindInfo.linked == 0)
            break;
        const float v = ::manager::GetGeometryPointerSurfaceSlopeDegree(&cObj->hColFindInfo.geometryPointer);
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalLandingVelocityX: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->localLandingVelocityX;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalLandingVelocityY: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->localLandingVelocityY;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLocalLandingVelocityZ: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->localLandingVelocityZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondLandingSpeed: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->landingSpeedSq;
        res = (((lo0) || (fLo2 <= v)) ? (((hi0) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondNipPlaneDistance: {
        if (cObj->nipPlaneFindFlag == 0)
            break;
        const float v = cObj->nipPlaneDistanceSq;
        res = (((lo0) || (fLo2 <= v)) ? (((hi0) || (v <= fHi2)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondNipPlaneSlope: {
        if (cObj->nipPlaneFindFlag == 0)
            break;
        const float v = cObj->nipPlaneSlope;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondFallDownDamage: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = cObj->fallDownDamage;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondDownAngleXZ: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->downAngleXZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondDownAngleYZ: {
        if (static_cast<std::int32_t>(cObj->hitGround) == 0)
            break;
        const float v = dRec->downAngleYZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondFallDistance: {
        const float v = cObj->fallDistance;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondWaterSurfaceDamage: {
        if (static_cast<std::int32_t>(cObj->hitWaterSurface) == 0)
            break;
        const float v = cObj->fallDownDamage;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondWaterDepth: {
        if (static_cast<std::int32_t>(cObj->waterIn) == 0)
            break;
        const float v = cObj->waterDepth;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondTiltAngle: {
        const float v = dRec->tiltAngle;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondDamageAngleXZ: {
        if (dRec->weaponDamaged == 0 && dRec->damageSheetType == -1)
            break;
        const float v = dRec->damageAngleXZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondDamageAngleYZ: {
        if (dRec->weaponDamaged == 0 && dRec->damageSheetType == -1)
            break;
        const float v = dRec->damageAngleYZ;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondVColControlMode: {
        if (cObj->vColFindInfo.linked == 0)
            break;
        const std::int32_t o = ::manager::GetGeometryPointerObject(&cObj->vColFindInfo.geometryPointer);
        ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(o))))));
        res = (static_cast<std::int32_t>(cc2->controlMode) == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondHColControlMode: {
        if (cObj->hColFindInfo.linked == 0)
            break;
        const std::int32_t o = ::manager::GetGeometryPointerObject(&cObj->hColFindInfo.geometryPointer);
        ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(o))))));
        res = (static_cast<std::int32_t>(cc2->controlMode) == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondControlMode:
        res = (static_cast<std::int32_t>(cObj->controlMode) == aux) ? 1 : 0;
        break;
    case ::manager::kCtrlCondScriptSwitch: {
        res = (cObj->scriptSwitches[static_cast<std::int32_t>(mask64)] == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondScriptCtrlKey: {
        const std::int32_t bitn = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(aux))->statusBit);
        const std::int64_t m1c0 = dRec->scriptCtrlStatus;
#ifdef AOM_DIAG_ROW37
        {
            static int n37 = 0;
            if (n37++ < 16) {
                const std::uint32_t aop = rowRec->auxRef;
                const std::uint32_t abk = aop & ::kernel::ps2mem::kBackRefOffsetMask;
                const std::uint32_t aslot =
                    (row + static_cast<std::uint32_t>(offsetof(::manager::ControlDef, auxRef))) - abk;
                std::fprintf(stderr,
                             "[row37] aux=0x%08x bitn(*aux+4)=%d mask(d+0x1c0)=0x%016llx "
                             "bit=0x%016llx -> %s  invert=%d | auxRec word0=0x%08x hash=0x%08x type=%d\n",
                             static_cast<std::uint32_t>(aux), bitn, (unsigned long long)m1c0,
                             (unsigned long long)(1LL << (bitn & 63)), (m1c0 & (1LL << (bitn & 63))) ? "PASS" : "FAIL",
                             invert,
                             abk ? static_cast<std::uint32_t>(
                                       *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(aslot)))
                                 : 0u,
                             abk ? static_cast<std::uint32_t>(
                                       *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(aslot + 4)))
                                 : 0u,
                             abk ? *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(aslot + 8)) : 0);
                std::fflush(stderr);
            }
        }
#endif
        if ((m1c0 & (1LL << (bitn & 63))) == 0)  // dsllv masks the shift to 6 bits
            break;
        {
            const std::int32_t first =
                ::kernel::ps2mem::ps2ptr<const ::manager::ControlDef>(row - 0x30u)->conditionKind;
            if ((first == ::manager::kCtrlCondButtonBit0 || first == ::manager::kCtrlCondGrabHeldTime) &&
                ::kernel::bindings::modernGrabSkipsParachute(static_cast<std::uint32_t>(obj),
                                                             static_cast<std::uint32_t>(bitn)))
                break;
        }
        res = 1;
        break;
    }
    case ::manager::kCtrlCondOutsideScriptCtrlKey: {
        const std::int32_t bitn = static_cast<std::int32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(aux))->statusBit);
        if ((dRec->outsideScriptCtrlStatus & (1LL << (bitn & 63))) == 0)
            break;
        res = 1;
        break;
    }
    case ::manager::kCtrlCondPlayerControlled: {
        if (obj != cObj->controlledTarget) {
            res = 1;
            break;
        }
        if (dRec->playerControlled == 0)
            break;
        res = 1;
        break;
    }
    case ::manager::kCtrlCondControlTargetControlMode: {
        ::manager::CharacterClass* const cc1 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
        const std::int32_t owner = cc1->controlTarget;
        if (owner == obj) {
            notApplicable = true;
            break;
        }
        const std::int32_t cc2 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)))));
        ::manager::CharacterClass* const cc2Obj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc2));
        if (cc2 == 0) {
            notApplicable = true;
            break;
        }
        res = (static_cast<std::int32_t>(cc2Obj->controlMode) == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondControlledTargetControlMode: {
        const std::int32_t o = cObj->controlledTarget;
        if (o == 0)
            break;
        ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(o))))));
        res = (static_cast<std::int32_t>(cc2->controlMode) == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondCurAnimation:
        res = (static_cast<std::int32_t>(cObj->animation.curAnimation.addr) == aux) ? 1 : 0;
        break;
    case ::manager::kCtrlCondSubAnimation:
        res = (SearchSubAnimation(cObj, aux) >= 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondControlTargetAnimation: {
        ::manager::CharacterClass* const cc1 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
        const std::int32_t owner = cc1->controlTarget;
        if (owner == obj) {
            notApplicable = true;
            break;
        }
        const std::int32_t cc2 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)))));
        ::manager::CharacterClass* const cc2Obj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc2));
        if (cc2 == 0) {
            notApplicable = true;
            break;
        }
        res = (static_cast<std::int32_t>(cc2Obj->animation.curAnimation.addr) == aux) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondDamageSheetType:
        res = (static_cast<std::int64_t>(dRec->damageSheetType) == mask64) ? 1 : 0;
        break;
    case ::manager::kCtrlCondGameClearCount:
        res = (::getGameClearCnt() < static_cast<std::int32_t>(mask64)) ? 0 : 1;
        if (::kernel::platform::taAnyDifficulty())
            res = 1;
        break;
    case ::manager::kCtrlCondPendulumPastEdge:
        if (cObj->motRootDyn != static_cast<std::int32_t>(::manager::MotRootDyn_PENDULUM))
            break;
        res = (cObj->pendulumPastEdge != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondWaterIntrusion: {
        if (cObj->waterIn == 0)
            break;
        const float v = cObj->waterIntrusion;
        res = (((lo10k) || (fLo <= v)) ? (((hi10k) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondDamageWeaponClass: {
        if (dRec->weaponDamaged == 0)
            break;
        const std::int32_t st = cObj->damage.weaponType;
        if (mask64 == 0)
            res = (st == 5 || st == 0) ? 1 : 0;
        else if (mask64 == 1)
            res = (st == 1 || st == 3 || st == 2 || st == 4) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondSlideBlocked:
        res = cObj->slideBlocked;
        break;

    case ::manager::kCtrlCondDamageWeaponType: {
        if (dRec->weaponDamaged == 0)
            break;
        const std::int32_t st = cObj->damage.weaponType;
        if (mask64 == 1) {
            if (st == 1) {
                res = 1;
                break;
            }
            res = (st == 3) ? 1 : 0;
            break;
        }
        if (mask64 != 0) {
            res = (mask64 == static_cast<std::int64_t>(st)) ? 1 : 0;
            break;
        }
        if (st == 5 || st == 0 || st == 2) {
            res = 1;
            break;
        }
        res = (st == 4) ? 1 : 0;
        break;
    }

    case ::manager::kCtrlCondStickLength: {
        const float v = dRec->stickLengthSq;
        res = (((lo0) || (fLo2 < v)) ? (((hi0) || (v <= fHi2)) ? 1 : 0) : 0);
        if (AOM_DBG_ON(DiagWalk)) {
            static int s_w3f = 0;
            if (s_w3f < 6) {
                ++s_w3f;
                std::fprintf(stderr, "[ccd-3f] speed2=%.4f fLo=%.4f fHi=%.4f res=%d invert=%d ret=%d\n", (double)v,
                             (double)fLo, (double)fHi, (int)res, (int)invert,
                             (int)((invert != 0) ? (res != 0 ? 1 : 0) : (res == 0 ? 1 : 0)));
            }
        }
        break;
    }
    case ::manager::kCtrlCondTurnYAngle: {
        if (dRec->turnYAngleValid == 0) {
            res = 1;
            break;
        }
        const float v = dRec->turnYAngle;
        res = (((lo180) || (fLo <= v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondStickX: {
        const float v = dRec->stickX;
        res = (((lo180) || (fLo < v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondStickY: {
        const float v = dRec->stickY;
        res = (((lo180) || (fLo < v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondStickStableFrames: {
        const float v = static_cast<float>(dRec->stickStableFrames);
        res = (((lo180) || (fLo < v)) ? (((hi180) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondJumpPressed:
        res = (dRec->jumpPressed != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondJumpHeldTime: {
        if (dRec->jumpHeld == 0)
            break;
        const float v = dRec->jumpHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondJumpReleased: {
        if (dRec->jumpReleased == 0)
            break;
        const float v = dRec->jumpReleasedHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondHorseCallPressed:
        res = (dRec->horseCallPressed != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondHorseCallHeldTime: {
        if (dRec->horseCallHeld == 0)
            break;
        const float v = dRec->horseCallHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondHorseCallReleased: {
        if (dRec->horseCallReleased == 0)
            break;
        const float v = dRec->horseCallReleasedHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondL3Pressed:
        res = (dRec->l3Pressed != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondL3HeldTime: {
        if (dRec->l3Held == 0)
            break;
        const float v = dRec->l3HeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondL3Released: {
        if (dRec->l3Released == 0)
            break;
        const float v = dRec->l3ReleasedHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondR3Pressed:
        res = (dRec->r3Pressed != 0) ? 1 : 0;
        break;
    case ::manager::kCtrlCondR3HeldTime: {
        if (dRec->r3Held == 0)
            break;
        const float v = dRec->r3HeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondR3Released: {
        if (dRec->r3Released == 0)
            break;
        const float v = dRec->r3ReleasedHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }
    case ::manager::kCtrlCondGrabHeldTime: {
        if (dRec->grabHeld == 0)
            break;
        const float v = dRec->grabHeldTime;
        res = (((lo0) || (fLo < v)) ? (((hi0) || (v <= fHi)) ? 1 : 0) : 0);
        break;
    }

    case ::manager::kCtrlCondButtonBit3:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (3)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit4:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (4)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit1:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (1)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit2:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (2)) & 1u);
        break;
    case ::manager::kCtrlCondDead:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (9)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit10:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (10)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit11:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (11)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit12:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (12)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit13:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (13)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit14:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (14)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit15:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (15)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit16:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (16)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit17:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (17)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit5:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (5)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit6:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (6)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit7:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (7)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit8:
        res = static_cast<std::int32_t>((static_cast<std::uint64_t>(dRec->buttonFlags) >> (8)) & 1u);
        break;
    case ::manager::kCtrlCondButtonBit0:
        res = static_cast<std::int32_t>(dRec->buttonFlags) & 1;
        break;

    case ::manager::kCtrlCondMotionSpeedAtMax: {
        if (static_cast<std::int32_t>(cObj->variablePlayback) == 0)
            break;
        const float t = cObj->animation.motionSpeed;
        if (cObj->motionMaximumSpeed <= t) {
            res = 1;
            break;
        }
        if (static_cast<std::int32_t>(cObj->speedAtMaxArmed) == 0)
            break;
        res = (cObj->speedAtMaxThreshold <= t) ? 1 : 0;
        break;
    }
    case ::manager::kCtrlCondMotionSpeedAtMin: {
        if (static_cast<std::int32_t>(cObj->variablePlayback) == 0)
            break;
        const float t = cObj->animation.motionSpeed;
        if (t <= cObj->motionMinimumSpeed) {
            res = 1;
            break;
        }
        if (static_cast<std::int32_t>(cObj->speedAtMinArmed) == 0)
            break;
        res = (t <= cObj->speedAtMinThreshold) ? 1 : 0;
        break;
    }

    case ::manager::kCtrlCondRelationAttr: {
        std::int32_t node = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(c + static_cast<int>(offsetof(::manager::CharacterClass, ctrlRelationInfos))));
        std::int32_t curObj = 0;
        while (node != 0) {
            curObj = node;  // lw s8,0(s0): the host group iterator already yields the member object
            std::int32_t cand = 0;
            ::manager::LayoutClass* candObj =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(cand));
            ::manager::ScriptLwsOriClass* const lws = ::manager::GetScrLwsOriClass(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(curObj)));
            if (lws != nullptr) {
                const std::uint32_t hdr = static_cast<std::uint32_t>(lws->definfo);
                std::uint32_t arr = static_cast<std::uint32_t>(lws->nodeTrsArray);
                for (std::int32_t i = 0;
                     i < ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientDefinfo>(hdr)->nodeCount;
                     ++i, arr += 0x50) {
                    const std::int32_t e = ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriNodeTrs>(arr)->object;
                    if (e != 0 && ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(e + 0x20))
                                          ->hasGeometryPointer != 0) {
                        cand = e + 0x20;
                        candObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(cand));
                        break;
                    }
                }
            } else {
                cand = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)))));
                candObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(cand));
                if (candObj->hasGeometryPointer == 0) {
                    cand = 0;
                    candObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(cand));
                }
            }
            if (cand == 0) {
                node = ::kernel::isysGroupForNext(node);
                continue;
            }
            bool match = false;
            ::manager::LayoutClass* const lcCur =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)))));
            if (lcCur->hasGeometryPointer != 0) {
                ::manager::ScriptLwsOriClass* const lwsObj = ::manager::GetScrLwsOriClass(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
                const std::int32_t gpObj = ::manager::GetGeometryPointerObject(&lcCur->geometryPointer);
                if (lwsObj != nullptr) {
                    uint8_t* const lcTarget = reinterpret_cast<uint8_t*>(
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(gpObj))));
                    const std::uint32_t hdr = static_cast<std::uint32_t>(lwsObj->definfo);
                    std::uint32_t arr = static_cast<std::uint32_t>(lwsObj->nodeTrsArray);
                    for (std::int32_t i = 0;
                         i < ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientDefinfo>(hdr)->nodeCount;
                         ++i, arr += 0x50) {
                        const std::int32_t e = ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriNodeTrs>(arr)->object;
                        if (e != 0 && e + 0x20 == static_cast<int32_t>(reinterpret_cast<uintptr_t>(lcTarget))) {
                            match = true;
                            break;
                        }
                    }
                } else {
                    match = gpObj == obj;
                }
            }
            if (match) {
                std::uint64_t attr[2];
                ::manager::GetGeometryPointerSurfaceAttribute(attr, &candObj->geometryPointer);
                res = (((cmp64) < 0) ? ((((static_cast<std::int64_t>(attr[0])) & (mask64)) != 0) ? 1 : 0)
                                     : ((((static_cast<std::int64_t>(attr[0])) & (mask64)) == (cmp64)) ? 1 : 0));
            } else {
                notApplicable = true;
            }
            break;
        }
        if (curObj != 0) {
            ::kernel::isysGroupForExit(curObj);
        }
        break;
    }

    default:
        break;
    }

    if (notApplicable)
        return false;
    return (invert != 0) ? res != 0 : res == 0;
}

}  // namespace (file-local helpers)

// Exact port of CheckControlDef (PREVIEW MANAGER 0x4024C8C8)
// UPGRADED: mods -- CheckControlDef is hookable
extern "C" std::int32_t CheckControlDef(std::int32_t obj, std::int32_t cc, std::int32_t def, std::int32_t childRef) {
    AOM_MOD_HOOK(CheckControlDef, obj, cc, def, childRef);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t ref = static_cast<std::uint32_t>(childRef);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    std::uint32_t row = (base != 0 && base != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
                            ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                            : 0u;
    if (ps2ptr<::manager::ControlDef>(row)->conditionKind == ::manager::kCtrlCondEnd)
        return 1;
    for (;;) {
        const std::uint32_t cur = row;
        row += 0x30u;
        if (evalCharaCtrlConditionRow(obj, ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc)), def,
                                      cur) == 0)  // jal 0x40248830
            return 0;
        if (ps2ptr<::manager::ControlDef>(row)->conditionKind == ::manager::kCtrlCondEnd)
            return 1;
    }
}
