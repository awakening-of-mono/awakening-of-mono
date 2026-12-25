#pragma once
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t*, const std::uint8_t*, const std::uint8_t*,
                                                    const std::uint8_t*);

namespace manager {

std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB, std::int32_t filterParam);

// Exact port of charrootdyn_getLandingSurface (PREVIEW MANAGER 0x4025c5d0):
// UPGRADED: mods -- charrootdyn_getLandingSurface is hookable
inline int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart,
                                         const float* pos, float negInput) {
    AOM_MOD_HOOK(charrootdyn_getLandingSurface, result, collDB, rayStart, pos, negInput);
    // 0x400ac5e4-0x400ac604
    alignas(16) std::uint8_t testPos[16];
    std::memcpy(testPos, pos, 16);                       // lq v0,0(a3); sq v0,0(sp)
    *reinterpret_cast<float*>(testPos + 4) += negInput;  // f0=sp[4]; f0+=f12; sw

    // a1 is the ray start itself (0x4025C5EC `daddu a1,a2,zero`).
    const std::int32_t* r = ::manager::ClipCollisionFinderCallBack(
        result, rayStart, reinterpret_cast<const std::int32_t*>(testPos), collDB,
        reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB),  // t0 = callback (0x4025C618)
        0);                                                           // t1 = 0
    return (r != nullptr) ? 1 : 0;                                    // sltu v0,zero,v0
}

// Exact port of charrootdyn_getWaterStatus (RETAIL MANAGER 0x40261E70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C718 -- class offsets; the one depth float is split in three
// UPGRADED: mods -- charrootdyn_getWaterStatus is hookable
inline std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPosF, float zero,
                                               std::int32_t waterEntry, std::int32_t* collDB, const float* posF) {
    AOM_MOD_HOOK(charrootdyn_getWaterStatus, charClass, outPosF, zero, waterEntry, collDB, posF);
    std::uint8_t* const outPos = reinterpret_cast<std::uint8_t*>(outPosF);
    const std::uint8_t* const pos = reinterpret_cast<const std::uint8_t*>(posF);

    std::int32_t surfIdx = charClass->characterType;
    std::int32_t surfDB = charClass->characterTypeGroups + surfIdx * 4;

    alignas(16) float testPos[4] = {};                   // sp+0
    alignas(16)::manager::CollisionPoint surfRes = {};   // sp+16
    alignas(16)::manager::CollisionPoint clipRes = {};   // sp+96
    alignas(16) float testPos2[4] = {};                  // sp+176
    alignas(16)::manager::CollisionPoint depthRes = {};  // sp+192
    alignas(16) float testPos3[4] = {};                  // sp+272

    // 0x400ac74c-0x400ac780: surface test (result block spans sp+16..sp+96)
    std::memcpy(testPos, pos, 16);
    testPos[1] += zero;
    {
        if (::CheckUnderVariableXZSurface(
                reinterpret_cast<std::uint8_t*>(&surfRes), pos, reinterpret_cast<const std::uint8_t*>(testPos),
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(surfDB)))) ==
            0) {
            // v0==0 -> v1=0 -> beq v1,zero,0x400ac864: falls into the shared exit,
            // which returns lb(cc+0x35E) WITHOUT storing to it on this path.
            return charClass->waterIn;
        }
    }

    // 0x400ac78c-0x400ac7e0: clip-vs-surface decision, keep surface candidate
    bool keep;
    {
        std::memcpy(testPos2, pos, 16);
        testPos2[1] += zero;
        // a1 is the ray start itself (0x4025C7A0 `daddu a1,s3,zero`).
        const std::int32_t* hc = ::manager::ClipCollisionFinderCallBack(
            reinterpret_cast<std::uint8_t*>(&clipRes), reinterpret_cast<const float*>(pos),
            reinterpret_cast<const std::int32_t*>(testPos2), &charClass->collisionFinderCount,
            reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB), 0);
        float clipY = clipRes.hitPoint[1];  // sp+164 = clipRes+68
        float surfY = surfRes.hitPoint[1];  // sp+84  = surfRes+68
        if (hc != nullptr && surfY < clipY) {
            keep = false;  // bc1t -> v1=0
        } else {
            keep = true;  // v1=1: lq sp+80 (surfRes+0x40); sq 0(outPos)
            std::memcpy(outPos, surfRes.hitPoint, 16);
        }
    }

    if (!keep)
        return charClass->waterIn;

    // 0x400ac7f4-0x400ac860: depth probe from kept surface, write water status
    std::memcpy(testPos3, outPos, 16);
    testPos3[1] += zero + zero;
    const std::int32_t* hd = ::manager::ClipCollisionFinderCallBack(
        reinterpret_cast<std::uint8_t*>(&depthRes), reinterpret_cast<const float*>(outPos),
        reinterpret_cast<const std::int32_t*>(testPos3), collDB,
        reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB), 0);
    if (hd != nullptr) {
        const float clip2Y = depthRes.hitPoint[1];  // sp+260 = depthRes+68
        charClass->waterDepth = *reinterpret_cast<float*>(outPos + 4) - clip2Y;
    } else {
        charClass->waterDepth = -zero + -zero;
    }
    charClass->waterIn = 1;
    charClass->waterSurfaceY = *reinterpret_cast<float*>(outPos + 4);
    charClass->waterIntrusion =
        *reinterpret_cast<float*>(outPos + 4) - (*reinterpret_cast<const float*>(pos + 4) + zero);
    return charClass->waterIn;
}

}  // namespace manager
