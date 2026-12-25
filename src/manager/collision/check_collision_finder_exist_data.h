#pragma once

// Exact port of CheckCollisionFinderExistData (RETAIL MANAGER 0x402B1620)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4C20 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- CheckCollisionFinderExistData is hookable
inline int32_t CheckCollisionFinderExistData(const int32_t* finder, int32_t startIdx, uint32_t target) {
    AOM_MOD_HOOK(CheckCollisionFinderExistData, finder, startIdx, target);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    int32_t maxCount = finderObj->capacity;
    if (maxCount < count)
        count = maxCount;
    int32_t dataBase = finderObj->entryArray.addr;
    for (int32_t i = startIdx; i < count; i++) {
        uint32_t attr;
        std::memcpy(&attr, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(dataBase)) + i * 8 + 4,
                    sizeof(uint32_t));
        if ((attr & ::manager::kCollisionSurfIndexMask) == target)
            return 1;
    }
    return 0;
}
