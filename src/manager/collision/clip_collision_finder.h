#include "collision_point_struct.h"
#include "../character/character_class_struct.h"
// Exact port of ClipCollisionFinderFarPlaneWithKeep (RETAIL MANAGER 0x402ADBA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1848 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinderFarPlaneWithKeep is hookable
//   UNRECOVERABLE: the C position of the f12 argument. PS2 EABI draws GPR and FP argument
//   registers from independent pools, so f12-first and f12-last compile to identical PS2 code.
//   CHOICE: f12 stays in the leading slot on THIS function (no call site to disagree with it);
//   the worker takes it trailing, because that is where the body that exists puts it.
inline int ClipCollisionFinderFarPlaneWithKeep(float limit, int32_t outHit, uint64_t* endPos, uint64_t bestVec,
                                               int* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderFarPlaneWithKeep, limit, outHit, endPos, bestVec, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    bool hit = false;
    int entriesLeft = *finder;
    if (finderObj->capacity < *finder) {
        entriesLeft = finderObj->capacity;
    }
    int* entry = ::kernel::ps2mem::ps2ptr<int>(finderObj->entryArray.addr);

    if (entriesLeft != 0) {
        uint64_t endXY = *endPos;
        uint32_t endZ = *reinterpret_cast<uint32_t*>(endPos + 1);
        uint32_t endW = *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(endPos) + 0xc);
        entriesLeft = entriesLeft - 1;

        uint32_t* record = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(outHit));
        *record = static_cast<uint32_t>(endXY);
        record[1] = static_cast<uint32_t>(endXY >> 32);
        record[2] = endZ;
        record[3] = endW;

        if (entriesLeft != -1) {
            alignas(16) float sp0[4];
            alignas(16)::manager::CollisionPoint sp10;
            do {
                if (*entry != 0) {
                    // jal 0x402a4290: a0=sp+16, a1=sp, a2=s2(outHit), a3=s5(bestVec),
                    // t0=s0(entry), f12=f20(limit).
                    uint32_t clipped = dynclose_re_xz_adapters_detail::checkStateAndCopyVector(
                        reinterpret_cast<uint8_t*>(&sp10), reinterpret_cast<uint8_t*>(sp0),
                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(outHit)),
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bestVec)),
                        reinterpret_cast<const uint8_t*>(entry), limit);
                    if (clipped != 0) {
                        hit = true;
                        *record = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[0]);
                        record[1] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[1]);
                        record[2] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[2]);
                        record[3] = *reinterpret_cast<uint32_t*>(&sp10.hitPoint[3]);
                        record[4] = *reinterpret_cast<uint32_t*>(&sp0[0]);
                        record[5] = *reinterpret_cast<uint32_t*>(&sp0[1]);
                        record[6] = *reinterpret_cast<uint32_t*>(&sp0[2]);
                        record[7] = *reinterpret_cast<uint32_t*>(&sp0[3]);
                        // 400f18f4/f8 sw v1,0(s3) and 400f18fc/1900 sw v0,4(s3), s3 = s2+32
                        record[8] = *entry;
                        record[9] = entry[1];
                    }
                }
                entriesLeft = entriesLeft - 1;
                entry = entry + 2;
            } while (entriesLeft != -1);
        }

        if (hit) {
            return 1;
        }
    }
    return 0;
}

inline int32_t UnlinkSecureParentInfo(int32_t info);
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp);
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);

// Exact port of charrootdyn_getChainStatus (RETAIL MANAGER 0x4025AEB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40255E30 -- keeps the nearest unblocked chain within the cloth radius
// and secure-parents to it through +0xDA0 instead of linking the first hit
// UPGRADED: mods -- charrootdyn_getChainStatus is hookable
inline void charrootdyn_getChainStatus(std::int32_t charaObj) {
    AOM_MOD_HOOK(charrootdyn_getChainStatus, charaObj);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::manager::CharacterClass* const cc = GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj)));
    const float radius = ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(cc->classDef)->chainDetectRadius;
    if (!(0.0f < radius))
        return;

    // Low-4GB arena: CheckClothChainDetect takes its output buffer as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(0xE0, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_stack);
    std::memset(sp, 0, 0xE0);
    std::uint8_t* const chainGeoPointer = sp + 0x40;
    std::uint8_t* const rayCtx = sp + 0x90;

    float best = ::vu0::ps2_fmul(radius, radius);
    bool found = false;
    int32_t obj = 0;
    for (int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(static_cast<const uint32_t>(cc->chainGroup)));
         node != 0; node = ::kernel::isysGroupForNext(node)) {
        obj = node;
        if (obj == charaObj)
            continue;
        const ::manager::CharacterClass* const other = GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (other != nullptr && other->clothUpdateDisable != 0)
            continue;
        if (CheckClothChainDetect(radius, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(chainGeoPointer)), obj,
                                  static_cast<const int32_t>(cc->layout.posPtr.addr)) == 0)
            continue;
        GetGeometryPointerPosition(reinterpret_cast<::manager::CollisionPoint*>(chainGeoPointer)->hitPoint,
                                   reinterpret_cast<::manager::GeometryPointer*>(chainGeoPointer));
        const vec4f d = vsub(load(chainGeoPointer + 0x40), load(ps2ptr<uint8_t>(cc->layout.posPtr.addr)));
        const vec4f dd = vmul(d, d);
        const float distSq = ::vu0::ps2_fadd(::vu0::ps2_fadd(dd.x, dd.y), dd.z);
        if (!(distSq < best))
            continue;
        if (ClipCollisionFinderCallBack(rayCtx, reinterpret_cast<const float*>(chainGeoPointer),
                                        reinterpret_cast<const int32_t*>(
                                            reinterpret_cast<::manager::CollisionPoint*>(chainGeoPointer)->hitPoint),
                                        &cc->collisionFinderCount,
                                        reinterpret_cast<void*>(&::charrootdyn_slideExceptionJudgeCB), 0) != nullptr)
            continue;
        best = distSq;
        CopyGeometryPointer(reinterpret_cast<::manager::GeometryPointer*>(sp),
                            reinterpret_cast<::manager::GeometryPointer*>(chainGeoPointer));
        found = true;
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);

    if (found) {
        const int32_t info = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&cc->chainFindInfo));
        (void)UnlinkSecureParentInfo(info);
        (void)LinkSecureParentInfoByGP(info, reinterpret_cast<::manager::GeometryPointer*>(sp));
    }
}

// Exact port of ClipCollisionFinder (RETAIL MANAGER 0x402ACF60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A0AF8 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- ClipCollisionFinder is hookable
inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinder, outHit, startPos, endPos, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    uint8_t* outBuf = reinterpret_cast<uint8_t*>(outHit);

    // Get min of two counts
    int count = finderObj->entryCount;
    if (finderObj->capacity < finderObj->entryCount) {
        count = finderObj->capacity;
    }

    if (count == 0) {
        return nullptr;
    }

    // Copy end position to stack buffer
    uint32_t stackBuf[4];
    const uint64_t* src = reinterpret_cast<const uint64_t*>(endPos);
    stackBuf[0] = static_cast<uint32_t>(src[0]);
    stackBuf[1] = static_cast<uint32_t>(src[0] >> 32);
    stackBuf[2] = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(endPos) + 8);
    stackBuf[3] = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(endPos) + 0xc);

    int32_t* hitEntry = nullptr;  // result
    int32_t* entry = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr));
    int lastIndex = count - 1;

    // Iterate over surface list
    for (int i = 0; i < count; i++) {
        if (*entry != 0) {
            int64_t hit = ::manager::ClipCollisionDB(
                reinterpret_cast<std::uint8_t*>(outHit), reinterpret_cast<const float*>(startPos),
                reinterpret_cast<const float*>(stackBuf), const_cast<std::int32_t*>(entry));
            if (hit != 0) {
                // Hit found — update stack buffer and result pointer
                const uint32_t* hitBuf = reinterpret_cast<uint32_t*>(outHit);
                const uint64_t* hitVec = reinterpret_cast<const uint64_t*>(
                    reinterpret_cast<const ::manager::CollisionPoint*>(hitBuf)->hitPoint);
                stackBuf[0] = static_cast<uint32_t>(*hitVec);
                stackBuf[1] = static_cast<uint32_t>(*hitVec >> 32);
                stackBuf[2] = hitBuf[0x12];
                stackBuf[3] = hitBuf[0x13];
                hitEntry = entry;
            }
        }
        entry += 2;  // Each entry is 8 bytes (2 ints)
    }

    // Copy result back to output buffer if hit found
    if (hitEntry != nullptr) {
        int32_t* outInt = reinterpret_cast<int32_t*>(outHit);
        outInt[0] = hitEntry[0];
        outInt[1] = hitEntry[1];
    }

    return hitEntry;
}

// Exact port of charrootdyn_detectCharClimbableWall (PREVIEW MANAGER 0x4025C218)
// UPGRADED: mods -- charrootdyn_detectCharClimbableWall is hookable
inline int32_t charrootdyn_detectCharClimbableWall(uint32_t edgeDistance, uint32_t edgeHeight, uint32_t minNormalYBits,
                                                   uint32_t minPlaneDistBits, uint8_t* outResult, const void* surface,
                                                   int pointCount, const void* posStart, const void* posEnd,
                                                   int32_t* collisionDB) {
    AOM_MOD_HOOK(charrootdyn_detectCharClimbableWall, edgeDistance, edgeHeight, minNormalYBits, minPlaneDistBits,
                 outResult, surface, pointCount, posStart, posEnd, collisionDB);
    // Initialize search parameters in outResult structure
    ::manager::EdgeSearchResult* const resultObj = reinterpret_cast<::manager::EdgeSearchResult*>(outResult);
    std::memcpy(&resultObj->edgeHeight, &edgeHeight, 4);
    std::memcpy(&resultObj->edgeDistance, &edgeDistance, 4);
    resultObj->found = 0;
    resultObj->hasUpperPlane = 0;
    resultObj->upperPlaneSlope = 0.0f;

    // Call testCollisionIntersection for climbable wall search
    uint8_t* const ctx = outResult;
    int32_t* const collDB = collisionDB;
    int32_t result = testCollisionIntersection(minNormalYBits, minPlaneDistBits, ctx,
                                               static_cast<uint8_t*>(const_cast<void*>(surface)), pointCount,
                                               reinterpret_cast<float*>(const_cast<void*>(posStart)),
                                               reinterpret_cast<float*>(const_cast<void*>(posEnd)), collDB);

    if (result == 0) {
        // No result — try alternative surface via findNearbyCollisionSurface
        int32_t* altSurface = findNearbyCollisionSurface(reinterpret_cast<const int32_t*>(surface), collDB);

        if (altSurface != nullptr) {
            // Retry with alternative surface
            result =
                testCollisionIntersection(minNormalYBits, minPlaneDistBits, ctx, reinterpret_cast<uint8_t*>(altSurface),
                                          pointCount, reinterpret_cast<float*>(const_cast<void*>(posStart)),
                                          reinterpret_cast<float*>(const_cast<void*>(posEnd)), collDB);
        }
    }

    return result;
}
