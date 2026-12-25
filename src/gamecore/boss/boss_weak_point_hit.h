#pragma once

#include "boss_common_decls.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "boss_chara_work_struct.h"
#include "weak_point_hit_record_struct.h"

namespace gamecore {
// Exact port of bossWeakPointHitDetection (RETAIL GAMECORE 0x401C08E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ABBB8 -- the reach test runs after the cone test, the half-angle is taken in radians by a pi/180 multiply, and the trigger kind comes from five exact attribute values
// UPGRADED: mods -- bossWeakPointHitDetection is hookable
inline void bossWeakPointHitDetection(uintptr_t collisionDB, uint8_t (*hitRecord)[16]) {
    AOM_MOD_HOOK(bossWeakPointHitDetection, collisionDB, hitRecord);
    using namespace vu0;

    const uintptr_t obj = static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));  // gcGlobalVar+0x2B8
    if (CheckSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)) == 0)
        return;

    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(collisionDB));
    const uint64_t attr = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));

    // Normal mode skips the hard-only points (bit 56); hard mode skips every other point.
    const bool hardOnly = (attr & ::manager::kCollisionAttrHardOnly) != 0;
    if (getGameHardMode() != 0 ? !hardOnly : hardOnly)
        return;

    const uint64_t weak = attr & ::manager::kCollisionAttrWeakMask;
    const uint64_t trig = attr & ::manager::kCollisionAttrEtcMask;
    float scale = 1.0f;  // f20
    intptr_t index;      // s4
    if (weak != 0) {
        index = SCRGetBossWeakPointIndexFromColAttr(static_cast<int64_t>(weak), reinterpret_cast<void*>(obj));
        const uintptr_t bossWork = static_cast<uintptr_t>(SCRGetBossWork(reinterpret_cast<const char*>(obj)));
        float ratio = GetBossPartsDamagePerParts(reinterpret_cast<void*>(bossWork), index);
        if (0.0f < ratio) {
            const float floorVal = *reinterpret_cast<const float*>(BOSS_DAMAGE_FLOOR_A4C0);
            ratio = floorVal + (1.0f - floorVal) * ratio;
        }
        scale = ratio < 0.0f ? 0.0f : (1.0f < ratio ? 1.0f : ratio);
        if (scale == 0.0f)
            return;
    } else {
        if (trig == 0)
            return;
        int32_t trigKind;
        if (trig == (0xD800ULL << 20))
            trigKind = 0;
        else if (trig == (0xE000ULL << 20))
            trigKind = 1;
        else if (trig == (0xE800ULL << 20))
            trigKind = 2;
        else if (trig == (0xF000ULL << 20))
            trigKind = 3;
        else if (trig == (0xF800ULL << 20))
            trigKind = 4;
        else
            trigKind = -1;  // iosLocalPrintf("break at function getWeakIndexTrigger(...:%d)", 684): unresolved import
        index = SCRGetBossWeakPointIndexFromColAttr(static_cast<int64_t>(trig), reinterpret_cast<void*>(obj));
        if (chkBossTrigTurnOff(trigKind) != 0)
            return;
    }
    if (index == -1)
        return;

    const float weakPointAngle =
        static_cast<float>(SCRGetBossWeakPointAngleFromIndex(reinterpret_cast<void*>(obj), static_cast<int>(index)));

    // sp+0x00 the surface boundary, sp+0x10 its offset from the ray origin, sp+0x20 that direction.
    alignas(16) float boundary[4];
    ::manager::GetCollisionDBSurfBoundary(boundary, reinterpret_cast<const int32_t*>(collisionDB));
    const vec4f bnd = load(boundary);
    const vec4f origin = load(reinterpret_cast<WeakPointHitRecord*>(hitRecord)->origin);
    const vec4f diff = vmove_xyz(bnd, vsub(bnd, origin));
    const vec4f dir = normalize3(diff);
    const vec4f refDir = load(reinterpret_cast<WeakPointHitRecord*>(hitRecord)->refDir);
    const float dot = dot3(dir, refDir);  // f21, compared raw below

    const float angleFloor = *reinterpret_cast<const float*>(BOSS_ANGLE_FLOOR_A4B8);
    const float clamped = dot < 0.0f ? 0.0f : (1.0f < dot ? 1.0f : dot);
    const float above = clamped - angleFloor;
    const float aboveClamped = above < 0.0f ? 0.0f : (1.0f < above ? 1.0f : above);
    const float norm = aboveClamped / (1.0f - angleFloor);
    const float coneScale = norm < 0.0f ? 0.0f : (1.0f < norm ? 1.0f : norm);
    // The store is the jal's delay slot: it lands before iosGetCosf runs.
    *reinterpret_cast<float*>(BOSS_HIT_RESULT_A4D0) =
        scale * *reinterpret_cast<const float*>(BOSS_DAMAGE_SCALE_A4B0) * coneScale;
    const float cosHalf = static_cast<float>(
        (static_cast<float (*)(float)>(iosGetCosf))((weakPointAngle * 0.5f) * 0x1.1df46ap-6f));  // 0x3C8EFA35, pi/180
    if (!(cosHalf <= dot))
        return;
    if (dot < reinterpret_cast<WeakPointHitRecord*>(hitRecord)->bestDot)
        return;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->bestDot = dot;

    const float reach = reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitDist;
    alignas(16) float rayEnd[4];  // sp+0x80
    store(rayEnd, vadd(origin, vmulbc_x(refDir, qmtc2(reach))));

    const vec4f full = vsub(bnd, origin);
    if (reach < vsqrt(dot3(full, full)))
        return;

    // sp+0x30..0x7F, in the low-4GB arena: CopyGeometryPointer takes it as a 4-byte word.
    static thread_local const std::uintptr_t s_rayResult = ::kernel::ps2mem::createPartition(80, 0x10);
    uint8_t* const rayResult = reinterpret_cast<uint8_t*>(s_rayResult);
    if (::manager::ClipCollisionDBDoubleSide(rayResult, hitRecord, rayEnd, reinterpret_cast<void*>(collisionDB)) == 0)
        return;
    void* const plane = ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(collisionDB));
    const vec4f sq = vmul(diff, diff);
    const float sqDist = detail_vu0::vuAdd(detail_vu0::vuAdd(sq.x, sq.y), sq.z);
    const float planeDot = dot3(load(plane), refDir);

    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitFlag = 1;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitDist = sqDist;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->planeDot = planeDot;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->scale = scale;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->attr = attr;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->partIndex = static_cast<int32_t>(index);

    int32_t kind = -1;  // s1
    if (weak != 0) {
        kind = static_cast<int32_t>(static_cast<int64_t>(weak >> 54) - 1);
    } else if (trig != 0) {
        int32_t trigKind;
        if (trig == (0xD800ULL << 20))
            trigKind = 0;
        else if (trig == (0xE000ULL << 20))
            trigKind = 1;
        else if (trig == (0xE800ULL << 20))
            trigKind = 2;
        else if (trig == (0xF000ULL << 20))
            trigKind = 3;
        else if (trig == (0xF800ULL << 20))
            trigKind = 4;
        else
            trigKind = -1;  // iosLocalPrintf(getWeakIndexTrigger, 684)
        kind = trigKind + 3;
    }  // else iosLocalPrintf("break at function getWeakIndex(...:%d)", 702)
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->kind = kind;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->isTrigger = (kind < 3) ? 0u : 1u;

    const uintptr_t partData = reinterpret_cast<uintptr_t>(
        SCRGetBossPartsDamageFromIndex(reinterpret_cast<void*>(obj), static_cast<int32_t>(index)));
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->lightRangeScale =
        reinterpret_cast<const BossPartsDamage*>(partData)->lightRangeScale;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->lightIntensityScale =
        reinterpret_cast<const BossPartsDamage*>(partData)->lightIntensityScale;
    ::manager::CopyGeometryPointer(&reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitGeom,
                                   reinterpret_cast<::manager::GeometryPointer*>(rayResult));
    // +0x90: the collision data's first two words, copied inline.
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->collisionWords[0] =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(collisionDB))[0];
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->collisionWords[1] =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(collisionDB))[1];
}

// Exact port of checkBossWeakPointHit (RETAIL GAMECORE 0x401C1180)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AC460 -- the trigger kind comes from five exact attribute values; the collision data's first two words are copied inline
// UPGRADED: mods -- checkBossWeakPointHit is hookable
inline void checkBossWeakPointHit(uintptr_t collisionDB, uint8_t (*hitRecord)[16]) {
    AOM_MOD_HOOK(checkBossWeakPointHit, collisionDB, hitRecord);
    using namespace vu0;

    const uintptr_t obj = static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));  // gcGlobalVar+0x2B8
    if (CheckSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)) == 0)
        return;

    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(::kernel::ps2mem::ps2ptr<std::uint8_t>(collisionDB));
    const uint64_t attr = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));

    const bool hardOnly = (attr & ::manager::kCollisionAttrHardOnly) != 0;
    if (getGameHardMode() != 0 ? !hardOnly : hardOnly)
        return;

    const uint64_t weak = attr & ::manager::kCollisionAttrWeakMask;
    const uint64_t trig = attr & ::manager::kCollisionAttrEtcMask;
    float scale = 1.0f;  // f20
    intptr_t index;      // s3
    if (weak != 0) {
        index = SCRGetBossWeakPointIndexFromColAttr(static_cast<int64_t>(weak), reinterpret_cast<void*>(obj));
        const uintptr_t bossWork = static_cast<uintptr_t>(SCRGetBossWork(reinterpret_cast<const char*>(obj)));
        float ratio = GetBossPartsDamagePerParts(reinterpret_cast<void*>(bossWork), index);
        if (0.0f < ratio) {
            const float floorVal = *reinterpret_cast<const float*>(BOSS_DAMAGE_FLOOR_A4C0);
            ratio = floorVal + (1.0f - floorVal) * ratio;
        }
        scale = ratio < 0.0f ? 0.0f : (1.0f < ratio ? 1.0f : ratio);
        if (scale == 0.0f)
            return;
    } else {
        if (trig == 0)
            return;
        int32_t trigKind;
        if (trig == (0xD800ULL << 20))
            trigKind = 0;
        else if (trig == (0xE000ULL << 20))
            trigKind = 1;
        else if (trig == (0xE800ULL << 20))
            trigKind = 2;
        else if (trig == (0xF000ULL << 20))
            trigKind = 3;
        else if (trig == (0xF800ULL << 20))
            trigKind = 4;
        else
            trigKind = -1;  // iosLocalPrintf("break at function getWeakIndexTrigger(...:%d)", 684): unresolved import
        index = SCRGetBossWeakPointIndexFromColAttr(static_cast<int64_t>(trig), reinterpret_cast<void*>(obj));
        if (chkBossTrigTurnOff(trigKind) != 0)
            return;
    }
    if (index == -1)
        return;

    alignas(16) float boundary[4];  // sp+0x00
    ::manager::GetCollisionDBSurfBoundary(boundary, reinterpret_cast<const int32_t*>(collisionDB));
    boundary[3] = 1.0f;
    const vec4f diff = vsub(load(boundary), load(reinterpret_cast<WeakPointHitRecord*>(hitRecord)->origin));
    const float dist = vsqrt(dot3(diff, diff));
    if (!(dist < reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitDist))
        return;

    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitFlag = 1;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitDist = dist;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->scale = scale;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->planeDot = 0.0f;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->attr = attr;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->partIndex = static_cast<int32_t>(index);

    int32_t kind = -1;  // s1
    if (weak != 0) {
        kind = static_cast<int32_t>(static_cast<int64_t>(weak >> 54) - 1);
    } else if (trig != 0) {
        int32_t trigKind;
        if (trig == (0xD800ULL << 20))
            trigKind = 0;
        else if (trig == (0xE000ULL << 20))
            trigKind = 1;
        else if (trig == (0xE800ULL << 20))
            trigKind = 2;
        else if (trig == (0xF000ULL << 20))
            trigKind = 3;
        else if (trig == (0xF800ULL << 20))
            trigKind = 4;
        else
            trigKind = -1;  // iosLocalPrintf(getWeakIndexTrigger, 684)
        kind = trigKind + 3;
    }  // else iosLocalPrintf("break at function getWeakIndex(...:%d)", 702)
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->kind = kind;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->isTrigger = (kind < 3) ? 0u : 1u;

    const uintptr_t partData = reinterpret_cast<uintptr_t>(
        SCRGetBossPartsDamageFromIndex(reinterpret_cast<void*>(obj), static_cast<int32_t>(index)));
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->lightRangeScale =
        reinterpret_cast<const BossPartsDamage*>(partData)->lightRangeScale;
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->lightIntensityScale =
        reinterpret_cast<const BossPartsDamage*>(partData)->lightIntensityScale;
    ::manager::GetGeometryPointerWithCollisionDBDataGlobalPoint(
        &reinterpret_cast<WeakPointHitRecord*>(hitRecord)->hitGeom, reinterpret_cast<const int32_t*>(collisionDB),
        boundary);
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->collisionWords[0] =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(collisionDB))[0];
    reinterpret_cast<WeakPointHitRecord*>(hitRecord)->collisionWords[1] =
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(collisionDB))[1];
}

}  // namespace gamecore
