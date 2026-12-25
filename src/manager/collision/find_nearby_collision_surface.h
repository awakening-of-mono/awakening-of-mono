#pragma once
// Pure body fragment - namespace / includes provided by collision_and_character/character_collision.h.

// Exact port of findNearbyCollisionSurface (RETAIL MANAGER 0x4025A5A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40255810 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- findNearbyCollisionSurface is hookable
//   surface: the reference surface {id, flags}; finder: the list {count, limit, entries}.
//   Returns the FIRST entry, walking forward from entry 0, whose bounds differ from the
//   reference's by less than 0.1 on w, x, y and z; nullptr if none or if surface[1] >= 0.
inline int32_t* findNearbyCollisionSurface(const int32_t* surface, int32_t* finder) {
    AOM_MOD_HOOK(findNearbyCollisionSurface, surface, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    using namespace vu0;

    if (surface[1] >= 0) {  // 400a5844 bgez
        return nullptr;
    }

    int32_t* entry = reinterpret_cast<int32_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(finderObj->entryArray.addr)));  // s2 = *(a2+8)
    const int32_t targetId = surface[0];                                             // s4
    int32_t remaining =
        (finderObj->capacity < finderObj->entryCount) ? finderObj->capacity : finderObj->entryCount;  // slt/movn

    alignas(16) float targetBound[4];
    GetCollisionDBSurfBoundary(targetBound, surface);  // 400a5868

    const float kNear = 0x1.999998p-4f;      // 0x3DCCCCCC
    const float kNegNear = -0x1.999998p-4f;  // 0xBDCCCCCC
    // Folds the four identical compare copies at 400a58cc, 400a5910, 400a5940 and 400a5970.
    auto inRange = [&](float d) { return (d < 0.0f) ? (kNegNear < d) : (d < kNear); };

    for (; remaining != 0; --remaining, entry += 2) {  // 400a59ac bne s1,-1 / s2 += 8
        if (entry[0] == 0 || entry[0] == targetId) {
            continue;
        }
        alignas(16) float entryBound[4];
        GetCollisionDBSurfBoundary(entryBound, entry);          // 400a58b8
        if (!inRange(ps2_fsub(entryBound[3], targetBound[3])))  // sub.s
            continue;
        vec4f diff = vsub(load(entryBound), load(targetBound));  // 400a5904
        if (!inRange(diff.x))
            continue;
        if (!inRange(diff.y))
            continue;
        if (!inRange(diff.z))
            continue;
        return entry;  // 400a59b8 v0 = s2
    }
    return nullptr;
}
