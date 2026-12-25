#pragma once

std::int32_t ClipCollisionDB(std::uint8_t* outResult, const float* pointA, const float* pointB,
                             std::int32_t* surfaceRef);  // 0x40296C58

// Exact port of ClipCollisionDBDoubleSide (PREVIEW MANAGER 0x402A0970):
// UPGRADED: mods -- ClipCollisionDBDoubleSide is hookable
//   Tests ray collision in both forward and reverse directions.
//   Returns 1 if either direction hits, 0 if both miss.
inline uint32_t ClipCollisionDBDoubleSide(void* result, const void* rayStart, const void* rayEnd, void* collDB) {
    AOM_MOD_HOOK(ClipCollisionDBDoubleSide, result, rayStart, rayEnd, collDB);
    // Test forward direction (rayStart -> rayEnd)
    int64_t hitForward =
        ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(result), static_cast<const float*>(rayStart),
                                   static_cast<const float*>(rayEnd), static_cast<int32_t*>(collDB));
    if (hitForward != 0) {
        return 1;
    }

    // Test reverse direction (rayEnd -> rayStart)
    int64_t hitReverse =
        ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(result), static_cast<const float*>(rayEnd),
                                   static_cast<const float*>(rayStart), static_cast<int32_t*>(collDB));
    if (hitReverse != 0) {
        return 1;
    }

    return 0;
}

uint32_t collisionMultiDepSurfBoundary(float scaleLimit, uint8_t* hitOutA, uint8_t* outB,  // 0x40299028
                                       uint8_t* basis, uint8_t* rayDesc, uint8_t* entry, uint8_t* keyDB);

// Exact port of ClipCollisionFinderWithKeep_VWallOnly (RETAIL MANAGER 0x402AD468)
// UPGRADED: mods -- ClipCollisionFinderWithKeep_VWallOnly is hookable
// UNRECOVERABLE: the position of the float argument relative to the four integer arguments.
// PS2 EABI draws GPR and FP argument registers from independent pools, so any interleaving
// of (a0,a1,a2,a3) with f12 compiles to byte-identical PS2 code.  CHOICE: float first,
// tie-breaker = the rest of this family already spells it that way -- collisionMultiDepSurfBoundary itself
// (collision_multi_dep_surf_boundary.h) and the collisionSegmentBspTraverse lane (collision_segment_bsp_traverse.h) are
// both float-first, and the declaration this body replaces was float-first too.  There are
// no call sites in the tree to contradict it (retail-only function; nothing calls it).
inline uint32_t ClipCollisionFinderWithKeep_VWallOnly(float scaleLimit, uint32_t* outResult, const uint32_t* endPos,
                                                      const uint32_t* startPos, uint8_t* finder) {
    AOM_MOD_HOOK(ClipCollisionFinderWithKeep_VWallOnly, scaleLimit, outResult, endPos, startPos, finder);
    outResult[0] = startPos[0];
    outResult[1] = startPos[1];
    outResult[2] = startPos[2];
    outResult[3] = startPos[3];

    const ::manager::CollisionEdgeLinkDB* const finderDB =
        reinterpret_cast<const ::manager::CollisionEdgeLinkDB*>(finder);
    const int32_t count = finderDB->entryCount;
    if (count == 0) {
        return 0;  // 402ad4b0
    }

    alignas(16) uint8_t work[16] = {};
    alignas(16) uint8_t keepBuf[16] = {};
    alignas(16) uint8_t hitBuf[80] = {};

    std::memcpy(work, endPos, 16);  // 402ad4cc sq v0,0(sp)

    uint8_t* entry = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(finderDB->entries.addr));

    int32_t i = count - 1;
    if (i == -1) {
        return 0;  // 402ad4c8 (dead: count != 0 here)
    }

    uint32_t lastCode = 0;  // s5
    do {
        const uint32_t code = collisionMultiDepSurfBoundary(scaleLimit, hitBuf, keepBuf, work,
                                                            reinterpret_cast<uint8_t*>(outResult), entry, finder);
        if (code != 0) {                               // 402ad504
            if (code == 5 || code == 6) {              // 402ad508/0c/10
                std::memcpy(work, hitBuf + 0x40, 16);  // 402ad518
            }
            std::memcpy(outResult, hitBuf + 0x40, 16);  // 402ad524
            std::memcpy(outResult + 4, keepBuf, 16);    // 402ad528
            outResult[8] = static_cast<uint32_t>(
                reinterpret_cast<const ::manager::CollisionEdgeLinkEntry*>(entry)->layoutObj);  // 402ad52c/30
            outResult[9] = static_cast<uint32_t>(
                reinterpret_cast<const ::manager::CollisionEdgeLinkEntry*>(entry)->packedSurface);  // 402ad534/38
            lastCode = code;                                                                        // 402ad520
        }
        entry += 0x14;  // 402ad544
        i -= 1;         // 402ad53c
    } while (i != -1);  // 402ad540

    return lastCode;  // 402ad548
}
