#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../character/script_class_struct.h"
#include "collision_filter_context_struct.h"

namespace manager {

void GetCollisionDBCallBack(std::uint32_t* counterPtr, std::uint32_t listHandle, const float* inputAddr1,
                            const float* inputAddr2, float floatParam, std::uint32_t callbackFilter,
                            std::uint32_t callback0, std::uint32_t callback1, std::uint32_t callback2, void* userData);

// Exact port of charrootdyn_getCollisionDB (RETAIL MANAGER 0x40259860)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254C70 -- the filter record gains +0x20 (motion bit 16, 1 with no
// motion resource), its limits move to +0x24/+0x28, and the +0x840 clamp of +0x08 is gone
// UPGRADED: mods -- charrootdyn_getCollisionDB is hookable
inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius) {
    AOM_MOD_HOOK(charrootdyn_getCollisionDB, finder, tableEntry, obj, finderPos, prevFinderPos, curAnim, collRadius);
    using namespace vu0;
    const float f20 = collRadius;

    ::manager::CharacterClass* const charaClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (charaClass->collisionProcFlag == 0)
        return;

    // The filter record GetCollisionDBCallBack hands to both filters and the exception check.
    alignas(16) std::uint8_t ctx[0x50] = {};
    CollisionFilterContext* const fc = reinterpret_cast<CollisionFilterContext*>(ctx);
    std::uint32_t* const fl = fc->surfaceEnable;
    std::memset(ctx, 0, 0x40);
    fc->exceptObj = static_cast<std::uint32_t>(obj);

    if (curAnim != nullptr) {
        std::uint32_t bits;
        std::memcpy(&bits, curAnim + 0x68, 4);
        fl[3] = (bits >> 10) & 1;
        fl[6] = (bits >> 12) & 1;
        fl[7] = (bits >> 14) & 1;
        fl[8] = (bits >> 16) & 1;
        fl[0] = (bits >> 5) & 1;
        fl[1] = (bits >> 6) & 1;
        fl[2] = (bits >> 7) & 1;
        fl[4] = (bits >> 8) & 1;
        fl[5] = (bits >> 9) & 1;
    } else {
        fl[7] = fl[6] = fl[5] = fl[4] = fl[3] = fl[2] = fl[1] = fl[0] = 0;
        fl[8] = 1;
    }

    if ((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(charaClass->classDef)->vColProbeFlags >> 1) & 1) {
        const vec4f vel = load(charaClass->layout.velocity);
        const vec4f sq = vmul(vel, vel);
        const float lenSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(sq.x, sq.y), sq.z);
        // 0x3A83126E, one ulp below 0.001f.
        const std::uint32_t kMinBits = 0x3a83126eu;
        float kMinLenSq;
        std::memcpy(&kMinLenSq, &kMinBits, 4);

        if (kMinLenSq < lenSq) {
            const vec4f v = load(charaClass->layout.velocity);
            store(fc->moveDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
            bool storeLimit = true;
            if (fl[4] != 0) {
                const float dot = dot3(load(::YUnitVectorInv), load(fc->moveDir));
                if (dot < charaClass->collFilterDownMoveCos) {
                    fl[4] = 0;
                    storeLimit = false;
                }
            }
            if (storeLimit)
                fc->normalYCos = charaClass->collFilterNormalYCos;
            fc->facingCos = charaClass->collFilterFacingCos;
        } else {
            fl[4] = 0;
            fl[5] = 0;
        }
    }

    bool allSet = false;
    if (fl[0] && fl[1] && fl[2] && fl[3] && fl[4] && fl[5] && fl[6])
        allSet = fl[7] != 0;

    const std::uint32_t cbAddr = (static_cast<std::uint32_t>(charaClass->skeleton) != 0)
                                     ? ::kernel::name_registry::handleOf(
                                           ::kernel::name_registry::fn::manager::charrootdyn_collDBFilterLayoutClass)
                                     : ::kernel::name_registry::handleOf(
                                           ::kernel::name_registry::fn::manager::charrootdyn_collDBFilterScrLwsOri);
    const std::uint32_t errAddr =
        allSet ? 0u
               : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionSlideExceptionCheck);

    GetCollisionDBCallBack(finder, static_cast<std::uint32_t>(tableEntry), finderPos, prevFinderPos, f20, cbAddr, 0u,
                           0u, errAddr, ctx);
}

// Exact port of collisionSlideExceptionCheck (RETAIL MANAGER 0x40259658)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254A98 -- cfg grew a +0x20 flag (floats now +0x24/+0x28);
// surface 0x6C always rejects, +0x08 gates 0x24 and +0x20 gates 0x3C
// UPGRADED: mods -- collisionSlideExceptionCheck is hookable
inline std::int32_t collisionSlideExceptionCheck(std::int32_t collResult, const std::uint8_t* cfg) {
    AOM_MOD_HOOK(collisionSlideExceptionCheck, collResult, cfg);
    const std::int64_t attr = *::kernel::ps2mem::ps2ptr<const std::int64_t>(static_cast<std::uint32_t>(
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));

    const std::int64_t typeField = attr & ::manager::kCollisionAttrEtcMask;
    if (typeField == ::manager::kCollisionEtcHorseAt)
        return 0;
    if (typeField == ::manager::kCollisionEtcHorseAt2)
        return 0;
    if (typeField == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;

    const std::int64_t surfField = attr & ::manager::kCollisionAttrActionMask;
    const CollisionFilterContext* const fc = reinterpret_cast<const CollisionFilterContext*>(cfg);

    if (fc->surfaceEnable[0] == 0 && surfField == ::manager::kCollisionActGripWall)
        return 0;
    if (fc->surfaceEnable[1] == 0 && surfField == ::manager::kCollisionActJumpWall)
        return 0;
    if (surfField == ::manager::kCollisionActBirdWall)
        return 0;
    if (fc->surfaceEnable[2] == 0 && surfField == ::manager::kCollisionActThruByRolling)
        return 0;
    if (fc->surfaceEnable[3] == 0) {
        if (typeField == ::manager::kCollisionEtcHorseOnlyStop)
            return 0;
        if (typeField == ::manager::kCollisionEtcHorseStopPasThrough)
            return 0;
    }
    if (fc->surfaceEnable[6] == 0 && surfField == ::manager::kCollisionActHorseJump)
        return 0;
    if (fc->surfaceEnable[7] == 0 && surfField == ::manager::kCollisionActNoReactionWall)
        return 0;

    if (surfField == ::manager::kCollisionActFallWall) {
        if (fc->surfaceEnable[4] == 0)
            return 0;
        const std::uint8_t* plane = GetCollisionDBPlane(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(collResult))));
        if (fc->normalYCos < *reinterpret_cast<const float*>(plane + 4))
            return 0;
    }

    if (surfField == ::manager::kCollisionActFlyWall) {
        if (fc->surfaceEnable[5] == 0)
            return 0;
        const float* plane = reinterpret_cast<const float*>(GetCollisionDBPlane(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(collResult)))));
        const float* dir = fc->moveDir;
        const float dot = plane[0] * dir[0] + plane[1] * dir[1] + plane[2] * dir[2];
        if (fc->facingCos < -dot)
            return 0;
    }
    if (surfField == ::manager::kCollisionActBirdMove && fc->surfaceEnable[8] == 0)
        return 0;

    return ((attr & ::manager::kCollisionAttrCamOptMask) ^ ::manager::kCollisionCamOptLeave) != 0 ? 1 : 0;
}

// Exact port of charrootdyn_collDBFilterLayoutClass (PREVIEW MANAGER 0x4025F398), unnamed FUN_4025f398
// Name invented: not in the binary
// UPGRADED: mods -- charrootdyn_collDBFilterLayoutClass is hookable
inline std::int32_t charrootdyn_collDBFilterLayoutClass(std::int32_t obj, const std::uint8_t* userData) {
    AOM_MOD_HOOK(charrootdyn_collDBFilterLayoutClass, obj, userData);
    std::int32_t except;
    std::memcpy(&except, &reinterpret_cast<const CollisionFilterContext*>(userData)->exceptObj, 4);
    if (obj == except)
        return 0;
    // GetLayoutClass's default arm returns 0, so this read can land in page 0.
    ::manager::LayoutClass* const cls =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    return (static_cast<std::int32_t>(cls->aliasTarget.addr) != except) ? 1 : 0;
}

// Exact port of charrootdyn_collDBFilterScrLwsOri (RETAIL MANAGER 0x40264AB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F3D8 -- LWS class tail +0xE0
// UPGRADED: mods -- charrootdyn_collDBFilterScrLwsOri is hookable
inline std::int32_t charrootdyn_collDBFilterScrLwsOri(std::int32_t obj, const std::uint8_t* userData) {
    AOM_MOD_HOOK(charrootdyn_collDBFilterScrLwsOri, obj, userData);
    using ::kernel::ps2mem::ps2ptr;
    if (obj == static_cast<std::int32_t>(reinterpret_cast<const CollisionFilterContext*>(userData)->exceptObj))
        return 0;
    // Each arm walks the class's table (count at *(cls+p_1118)+0x30, base *(cls+p_1120),
    // stride 0x50) for an entry whose first word is the other object.
    const ::manager::ScriptLwsOriClass* const cls =
        GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
    if (cls != nullptr) {
        const std::int32_t match = static_cast<std::int32_t>(
            reinterpret_cast<const CollisionFilterContext*>(userData)->exceptObj);  // re-read 0x4025F42C
        const std::int32_t n = static_cast<std::int32_t>(
            ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<const std::uint32_t>(cls->definfo))->nodeCount);
        std::uint32_t e = static_cast<const std::uint32_t>(cls->nodeTrsArray);
        for (std::int32_t i = 0; i < n; ++i, e += 0x50u)
            if (*ps2ptr<std::int32_t>(e) == match)
                return 0;
        return 1;
    }
    const ::manager::ScriptLwsOriClass* const other = GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
        static_cast<std::int32_t>(reinterpret_cast<const CollisionFilterContext*>(userData)->exceptObj))));
    if (other == nullptr)
        return 1;
    const std::int32_t n = static_cast<std::int32_t>(
        ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<const std::uint32_t>(other->definfo))->nodeCount);
    std::uint32_t e = static_cast<const std::uint32_t>(other->nodeTrsArray);
    for (std::int32_t i = 0; i < n; ++i, e += 0x50u)
        if (*ps2ptr<std::int32_t>(e) == obj)
            return 0;
    return 1;
}

// Exact port of collisionSwimSurfaceCheck (PREVIEW MANAGER 0x40266AF0)
// Name invented: not in the binary
// UPGRADED: mods -- collisionSwimSurfaceCheck is hookable
inline std::int32_t collisionSwimSurfaceCheck(std::int32_t collResult) {
    AOM_MOD_HOOK(collisionSwimSurfaceCheck, collResult);
    const std::int64_t attr = *::kernel::ps2mem::ps2ptr<const std::int64_t>(static_cast<std::uint32_t>(
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    // 0x400b6b14 `andi v1,v1,0x7c00` + `addiu a2,zero,15360` -- the low-16 surface code.
    if ((attr & ::manager::kCollisionAttrMaterialMask) == ::manager::kCollisionMaterialWaterLow)
        return 0;
    // 0x400b6b10/0x400b6b20 -- bits 26..30 compared against 0x14000000.
    return ((attr & ::manager::kCollisionAttrActionMask) ^ ::manager::kCollisionActOnehandEdge) != 0 ? 1 : 0;
}

// Exact port of isCollisionAttrTypeNot16 (PREVIEW MANAGER 0x40289C20)
// Name invented: not in the binary
// UPGRADED: mods -- isCollisionAttrTypeNot16 is hookable
inline std::int32_t isCollisionAttrTypeNot16(std::int32_t collResult) {
    AOM_MOD_HOOK(isCollisionAttrTypeNot16, collResult);
    const std::int64_t attr = *::kernel::ps2mem::ps2ptr<const std::int64_t>(static_cast<std::uint32_t>(
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    // 0x400d9c34 `ori 0xf800` + `dsll 20` = 0xF80000000; 0x8000 << 20 = 0x800000000.
    return ((attr & ::manager::kCollisionAttrEtcMask) ^ ::manager::kCollisionEtcIkAndEffThrough) != 0 ? 1 : 0;
}

// Exact port of collisionJudgeAttrCheck (PREVIEW MANAGER 0x402A3AB8)
// Name invented: not in the binary
// UPGRADED: mods -- collisionJudgeAttrCheck is hookable
inline std::int32_t collisionJudgeAttrCheck(std::int32_t collResult) {
    AOM_MOD_HOOK(collisionJudgeAttrCheck, collResult);
    const std::int64_t attr = *::kernel::ps2mem::ps2ptr<const std::int64_t>(static_cast<std::uint32_t>(
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    // 0x400f3acc `ori 0xf800` + `dsll 20` = 0xF80000000; 0xa000 << 18 = 0x280000000.
    return ((attr & ::manager::kCollisionAttrEtcMask) ^ ::manager::kCollisionEtcCameraOnlyStop) != 0 ? 1 : 0;
}

// Exact port of collisionRejectListLong (RETAIL MANAGER 0x402EDF28), unnamed FUN_402edf28
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DF798 -- two more rejected surface types, 0x6C000000 and 0x24000000
// UPGRADED: mods -- collisionRejectListLong is hookable
inline std::int32_t collisionRejectListLong(std::int32_t collResult) {
    AOM_MOD_HOOK(collisionRejectListLong, collResult);
    const std::int64_t attr = *::kernel::ps2mem::ps2ptr<const std::int64_t>(static_cast<std::uint32_t>(
        GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)))));
    const std::int64_t typeField = attr & ::manager::kCollisionAttrEtcMask;     // ori 0xf800, dsll 20
    const std::int64_t surfField = attr & ::manager::kCollisionAttrActionMask;  // lui 0x7c00

    if (typeField == ::manager::kCollisionEtcHorseAt)
        return 0;  // ori 0xc000, dsll 18
    if (typeField == ::manager::kCollisionEtcHorseAt2)
        return 0;  // ori 0xa000, dsll 19
    if (typeField == ::manager::kCollisionEtcCameraOnlyStop)
        return 0;  // ori 0xa000, dsll 18
    if (typeField == ::manager::kCollisionEtcHorseOnlyStop)
        return 0;  // ori 0x8000, dsll 18
    if (typeField == ::manager::kCollisionEtcHorseStopPasThrough)
        return 0;  // ori 0xb800, dsll 20
    if (typeField == ::manager::kCollisionEtcArrowThrough)
        return 0;  // ori 0xe000, dsll 18
    if (typeField == ::manager::kCollisionEtcIkAndEffThrough)
        return 0;  // ori 0x8000, dsll 20
    if (typeField == ::manager::kCollisionEtcExplodeThrough)
        return 0;  // ori 0x8000, dsll 17

    if (surfField == ::manager::kCollisionActGripWall)
        return 0;  // lui 0x3000
    if (surfField == ::manager::kCollisionActJumpWall)
        return 0;  // lui 0x3400
    if (surfField == ::manager::kCollisionActBirdWall)
        return 0;  // lui 0x6c00
    if (surfField == ::manager::kCollisionActThruByRolling)
        return 0;  // lui 0x2400
    if (surfField == ::manager::kCollisionActFallWall)
        return 0;  // lui 0x6400
    if (surfField == ::manager::kCollisionActFlyWall)
        return 0;  // lui 0x6800 (bne -> falls into the zero)
    return 1;
}

}  // namespace manager
