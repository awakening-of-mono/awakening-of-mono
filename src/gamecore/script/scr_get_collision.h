#pragma once

#include <cstdint>
#include "../../manager/character/character_class_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);

int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);

inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos, int32_t* finder);

}  // namespace manager

namespace gamecore {

// Exact port of SCRGetCollision (PREVIEW GAMECORE 0x4013D000)
// UPGRADED: mods -- SCRGetCollision is hookable
inline std::int32_t SCRGetCollision(::manager::GeometryPointer* outGeometry, void* startPos, void* endPos,
                                    void* colGroup) {
    AOM_MOD_HOOK(SCRGetCollision, outGeometry, startPos, endPos, colGroup);
    // sp+0x30 result block, in the low-4GB arena.
    static thread_local const std::uintptr_t s_result = ::kernel::ps2mem::createPartition(80, 0x10);
    unsigned char* const hitRecord = reinterpret_cast<unsigned char*>(s_result);
    uint32_t startVec[4];
    uint32_t endVec[4];

    // Copy startPos (start position) and set W=1.0
    uint64_t* p2 = reinterpret_cast<uint64_t*>(startPos);
    startVec[0] = static_cast<uint32_t>(*p2);
    startVec[1] = static_cast<uint32_t>(*p2 >> 32);
    startVec[2] = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(startPos) + 8);
    startVec[3] = 0x3f800000;  // 1.0f

    // Copy endPos (end position) and set W=1.0
    uint64_t* p3 = reinterpret_cast<uint64_t*>(endPos);
    endVec[0] = static_cast<uint32_t>(*p3);
    endVec[1] = static_cast<uint32_t>(*p3 >> 32);
    endVec[2] = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(endPos) + 8);
    endVec[3] = 0x3f800000;  // 1.0f

    // 0x4013D048 `sw zero,0(sp)` is the ninth argument (the callee reads it as 592(sp)).
    std::int32_t hit = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(startVec), reinterpret_cast<float*>(endVec),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(colGroup)),
        nullptr,    // t0 = 0
        nullptr,    // t1 = 0
        nullptr,    // t2 = 0
        nullptr,    // t3 = 0
        nullptr));  // 0(sp) = 0
    if (hit != 0 && outGeometry != nullptr) {
        ::manager::CopyGeometryPointer(outGeometry, reinterpret_cast<::manager::GeometryPointer*>(hitRecord));
    }
    return hit;
}

// t1 is a PS2 code word at every caller; these resolve it to the host body (link_bridges.h).
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);
extern "C" std::int64_t (*aomcc_clip_finderFilterFn(std::uint32_t ps2CodeWord))(std::int32_t*, std::int32_t);

// Exact port of _SCRGetCollisionTwoBoneRay (RETAIL GAMECORE 0x40141930)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013BE00 -- character class offsets
// UPGRADED: mods -- _SCRGetCollisionTwoBoneRay is hookable
//   Tests collision between two bones using 4 ray segments (motion-interpolated positions).
//   Returns true if any ray intersects collision geometry, writes result to outResult.
//   The 4 rays test: lastPos1→currentPos1, lastPos2→currentPos2, lastPos1→currentPos2, lastPos2→currentPos1.
inline bool _SCRGetCollisionTwoBoneRay(
    ::manager::GeometryPointer* outResult,  // a0: output buffer (64-byte geometry pointer), or nullptr
    int32_t nodeId1,                        // a1: first bone/node ID
    int32_t nodeId2,                        // a2: second bone/node ID
    int32_t collisionCtx,                   // a3: collision context (0 = use ClipCollisionFinder path)
    int32_t charObjHandle,                  // t0: character object handle
    void* callbackOrFilter,                 // t1: record callback (DirectCallBack) or filter (FinderCallBack)
    void* userArgOrParam)                   // t2: user argument (DirectCallBack) or filter param (FinderCallBack)
{
    AOM_MOD_HOOK(_SCRGetCollisionTwoBoneRay, outResult, nodeId1, nodeId2, collisionCtx, charObjHandle, callbackOrFilter,
                 userArgOrParam);
    const std::uint32_t cbWord = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callbackOrFilter));
    // Get character class from object handle
    ::manager::CharacterClass* charClass = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObjHandle))));

    // Get current position for node2 first (return early if fails)
    alignas(16) float currentPos2[4];
    int64_t result = ::manager::GetCharacterClassMotionInterpNodePosition(currentPos2, charClass, nodeId2);
    if (result == 0) {
        return false;
    }

    // Get current position for node1
    alignas(16) float currentPos1[4];
    ::manager::GetCharacterClassMotionInterpNodePosition(currentPos1, charClass, nodeId1);

    // Get last positions for both nodes.  lastPos1 / lastPos2 and the ray result block live in
    // the low-4GB arena: the finders take them as 4-byte words.
    static thread_local const std::uintptr_t s_rays = ::kernel::ps2mem::createPartition(0x70, 0x10);
    float* const lastPos1 = reinterpret_cast<float*>(s_rays);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(lastPos1, charClass, nodeId1);

    float* const lastPos2 = reinterpret_cast<float*>(s_rays + 0x10);
    ::manager::GetCharacterClassMotionInterpNodeLastPosition(lastPos2, charClass, nodeId2);

    bool hitFlag = false;

    if (collisionCtx != 0) {
        // Use ClipCollisionDirectCallBack (full collision with callbacks)
        uint8_t* const rayResult = reinterpret_cast<uint8_t*>(s_rays + 0x20);

        // Test ray 1: lastPos1 → currentPos1
        alignas(16) float rayStart1[4] = {lastPos1[0], lastPos1[1], lastPos1[2], 1.0f};
        alignas(16) float rayEnd1[4] = {currentPos1[0], currentPos1[1], currentPos1[2], 1.0f};

        int64_t hit = ::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(rayResult), rayStart1, rayEnd1,
                                                             collisionCtx,
                                                             nullptr,                      // t0 = 0
                                                             nullptr,                      // t1 = 0
                                                             nullptr,                      // t2 = 0
                                                             aomcc_clip_ccdRecFn(cbWord),  // t3 = s1
                                                             userArgOrParam);              // 0(sp) = s2

        if (hit != 0) {
            if (outResult != nullptr) {
                ::manager::CopyGeometryPointer(outResult, reinterpret_cast<::manager::GeometryPointer*>(rayResult));
            }
            return true;
        }

        // Test ray 2: lastPos2 → currentPos2
        alignas(16) float rayStart2[4] = {lastPos2[0], lastPos2[1], lastPos2[2], 1.0f};
        alignas(16) float rayEnd2[4] = {currentPos2[0], currentPos2[1], currentPos2[2], 1.0f};

        // probe 2: 0x4013BF58 -- a0 = sp+224, a1 = sp+192 (lastPos2), a2 = sp+208
        //          (currentPos2); 0x4013BF20 / 0x4013BF28 / 0x4013BF30.
        hit = ::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(rayResult), rayStart2, rayEnd2,
                                                     collisionCtx, nullptr, nullptr, nullptr,
                                                     aomcc_clip_ccdRecFn(cbWord),  // t3 = s1
                                                     userArgOrParam);              // 0(sp) = s2

        if (hit != 0) {
            if (outResult != nullptr) {
                ::manager::CopyGeometryPointer(outResult, reinterpret_cast<::manager::GeometryPointer*>(rayResult));
            }
            return true;
        }

        // Test ray 3: lastPos1 → currentPos2
        alignas(16) float rayStart3[4] = {lastPos1[0], lastPos1[1], lastPos1[2], 1.0f};
        alignas(16) float rayEnd3[4] = {currentPos2[0], currentPos2[1], currentPos2[2], 1.0f};

        // probe 3: 0x4013BFC4 -- a0 = sp+336, a1 = sp+304 (lastPos1), a2 = sp+320
        //          (currentPos2); 0x4013BF8C / 0x4013BF94 / 0x4013BF9C.
        hit = ::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(rayResult), rayStart3, rayEnd3,
                                                     collisionCtx, nullptr, nullptr, nullptr,
                                                     aomcc_clip_ccdRecFn(cbWord),  // t3 = s1
                                                     userArgOrParam);              // 0(sp) = s2

        if (hit != 0) {
            if (outResult != nullptr) {
                ::manager::CopyGeometryPointer(outResult, reinterpret_cast<::manager::GeometryPointer*>(rayResult));
            }
            return true;
        }

        // Test ray 4: lastPos2 → currentPos1
        alignas(16) float rayStart4[4] = {lastPos2[0], lastPos2[1], lastPos2[2], 1.0f};
        alignas(16) float rayEnd4[4] = {currentPos1[0], currentPos1[1], currentPos1[2], 1.0f};

        // probe 4: 0x4013C030 -- a0 = sp+448, a1 = sp+416 (lastPos2), a2 = sp+432
        //          (currentPos1); 0x4013C008 / 0x4013C00C / 0x4013C010.  sp+448..sp+527
        //          is 0x50 bytes, the gap up to the hit latch at sp+528.
        hit = ::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(rayResult), rayStart4, rayEnd4,
                                                     collisionCtx, nullptr, nullptr, nullptr,
                                                     aomcc_clip_ccdRecFn(cbWord),  // t3 = s1
                                                     userArgOrParam);              // 0(sp) = s2

        if (hit != 0) {
            if (outResult != nullptr) {
                ::manager::CopyGeometryPointer(outResult, reinterpret_cast<::manager::GeometryPointer*>(rayResult));
            }
            hitFlag = true;
        }
    } else {
        // Use ClipCollisionFinder path (simpler, no DirectCallBack overhead)
        int collisionDB = static_cast<int>(
            reinterpret_cast<std::uintptr_t>(reinterpret_cast<uint8_t*>(&charClass->collisionFinderCount)));
        uint8_t* const rayResult = reinterpret_cast<uint8_t*>(s_rays + 0x20);

        if (callbackOrFilter == nullptr) {
            // Simple ClipCollisionFinder mode (no filter callback), MANAGER 0x402A0AF8.
            // Return is `int32_t*`, narrowed to `long` the same way
            // _SCRGetCollisionTwoBoneRay3D narrows ClipCollisionFinderCallBack's result.
            std::int32_t hit = static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(
                ::manager::ClipCollisionFinder(rayResult, lastPos1, reinterpret_cast<const int32_t*>(currentPos1),
                                               ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)))));

            if (hit == 0) {
                hit = static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(::manager::ClipCollisionFinder(
                    rayResult, lastPos2, reinterpret_cast<const int32_t*>(currentPos2),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)))));
            }

            if (hit == 0) {
                hit = static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(::manager::ClipCollisionFinder(
                    rayResult, lastPos1, reinterpret_cast<const int32_t*>(currentPos2),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)))));
            }

            if (hit == 0) {
                hit = static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(::manager::ClipCollisionFinder(
                    rayResult, lastPos2, reinterpret_cast<const int32_t*>(currentPos1),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)))));
            }

            if (hit != 0) {
                hitFlag = true;
            }
        } else {
            // ClipCollisionFinderCallBack mode: the filter word resolves to its host body.
            int32_t* hit = ::manager::ClipCollisionFinderCallBack(
                rayResult, lastPos1, reinterpret_cast<const int32_t*>(currentPos1),
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)),
                reinterpret_cast<void*>(aomcc_clip_finderFilterFn(cbWord)),
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(userArgOrParam)));

            if (hit == 0) {
                hit = ::manager::ClipCollisionFinderCallBack(
                    rayResult, lastPos2, reinterpret_cast<const int32_t*>(currentPos2),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)),
                    reinterpret_cast<void*>(aomcc_clip_finderFilterFn(cbWord)),
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(userArgOrParam)));
            }

            if (hit == 0) {
                hit = ::manager::ClipCollisionFinderCallBack(
                    rayResult, lastPos1, reinterpret_cast<const int32_t*>(currentPos2),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)),
                    reinterpret_cast<void*>(aomcc_clip_finderFilterFn(cbWord)),
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(userArgOrParam)));
            }

            if (hit == 0) {
                hit = ::manager::ClipCollisionFinderCallBack(
                    rayResult, lastPos2, reinterpret_cast<const int32_t*>(currentPos1),
                    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(collisionDB)),
                    reinterpret_cast<void*>(aomcc_clip_finderFilterFn(cbWord)),
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(userArgOrParam)));
            }

            if (hit != 0) {
                hitFlag = true;
            }
        }

        if (hitFlag && outResult != nullptr) {
            ::manager::CopyGeometryPointer(outResult, reinterpret_cast<::manager::GeometryPointer*>(rayResult));
        }
    }

    return hitFlag;
}

// Exact port of _SCRGetCollisionTwoBoneRay3D (RETAIL GAMECORE 0x40142DA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013D128 -- character class offsets
// UPGRADED: mods -- _SCRGetCollisionTwoBoneRay3D is hookable
// a0 out, a1/a2 node ids, a3 filter object, t0 obj, t1 callback word, t2 its argument.
// The 240-byte frame lives in the low-4GB arena: every slot goes out as a 4-byte word.
inline bool _SCRGetCollisionTwoBoneRay3D(std::uint32_t out, std::int32_t node1, std::int32_t node2,
                                         std::int32_t filterObj, std::int32_t obj, std::uint32_t cbWord,
                                         std::int32_t cbParam) {
    AOM_MOD_HOOK(_SCRGetCollisionTwoBoneRay3D, out, node1, node2, filterObj, obj, cbWord, cbParam);
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(240, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::int32_t& cbParamSlot = *reinterpret_cast<std::int32_t*>(sp);
    std::uint8_t* const node1Pos = sp + 0x10;
    std::uint8_t* const node2Pos = sp + 0x20;
    std::uint8_t* const sp30 = sp + 0x30;
    float* const rayTo = reinterpret_cast<float*>(sp + 0x40);
    std::uint8_t* const clipRecord = sp + 0x50;

    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (::manager::GetCharacterClassMotionInterpNodePosition(reinterpret_cast<float*>(node2Pos), cc, node2) == 0) {
        return false;
    }
    bool hit = false;
    ::manager::GetCharacterClassMotionInterpNodePosition(reinterpret_cast<float*>(node1Pos), cc, node1);

    if (filterObj != 0) {
        std::memcpy(sp30, node1Pos, 16);
        std::memcpy(rayTo, node2Pos, 16);
        cbParamSlot = cbParam;
        rayTo[3] = 1.0f;
        *reinterpret_cast<float*>(sp30 + 0xc) = 1.0f;
        const std::int64_t r = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(clipRecord), reinterpret_cast<float*>(sp30), rayTo, filterObj, nullptr,
            nullptr, nullptr, aomcc_clip_ccdRecFn(cbWord),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cbParam))));
        if (r == 0)
            return false;
        if (out != 0) {
            ::manager::CopyGeometryPointer(
                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(out)),
                reinterpret_cast<::manager::GeometryPointer*>(clipRecord));
        }
        return true;
    }

    std::int32_t* const collDB = &cc->collisionFinderCount;
    if (cbWord != 0) {
        hit = ::manager::ClipCollisionFinderCallBack(
                  sp30, reinterpret_cast<const float*>(node1Pos), reinterpret_cast<const std::int32_t*>(node2Pos),
                  collDB, reinterpret_cast<void*>(aomcc_clip_finderFilterFn(cbWord)), cbParam) != nullptr;
    } else {
        hit = ::manager::ClipCollisionFinder(sp30, node1Pos, node2Pos, collDB) != nullptr;
    }
    if (hit) {
        // 0x4013D268: no null test on this arm, so out = 0 copies into page 0.
        ::manager::CopyGeometryPointer(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(out),
                                       reinterpret_cast<::manager::GeometryPointer*>(sp30));
    }
    return hit;
}

// Exact port of SCRGetCollisionCallBack (PREVIEW GAMECORE 0x4013D090):
// UPGRADED: mods -- SCRGetCollisionCallBack is hookable
inline std::int32_t SCRGetCollisionCallBack(::manager::GeometryPointer* resultDest, uint64_t* startPos,
                                            uint64_t* endPos, void* colGroup, void* judgeFunc, void* judgeArg) {
    AOM_MOD_HOOK(SCRGetCollisionCallBack, resultDest, startPos, endPos, colGroup, judgeFunc, judgeArg);
    alignas(16) uint32_t startVec[4];
    startVec[0] = static_cast<uint32_t>(*startPos);
    startVec[1] = static_cast<uint32_t>((*startPos) >> 0x20);
    startVec[2] = *reinterpret_cast<uint32_t*>(startPos + 1);
    startVec[3] = 0x3f800000;  // 1.0f

    // Build end vector (x,y,z,w=1.0) -- the quad at sp+32 (0x4013D0D4 / 0x4013D0E4 /
    // 0x4013D0EC), same reasoning.
    alignas(16) uint32_t endVec[4];
    endVec[0] = static_cast<uint32_t>(*endPos);
    endVec[1] = static_cast<uint32_t>((*endPos) >> 0x20);
    endVec[2] = *reinterpret_cast<uint32_t*>(endPos + 1);
    endVec[3] = 0x3f800000;  // 1.0f

    // sp+48 .. sp+127, the 0x50-byte gap up to `sd s0,128(sp)`.  Low-4GB arena: CopyGeometryPointer
    // takes it as a 4-byte word.
    static thread_local const std::uintptr_t s_hitRecord = ::kernel::ps2mem::createPartition(80, 0x10);
    uint8_t* const hitRecord = reinterpret_cast<uint8_t*>(s_hitRecord);
    std::int32_t hit = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(startVec), reinterpret_cast<float*>(endVec),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(colGroup)),
        nullptr,                                                 // t0 = 0
        nullptr,                                                 // t1 = 0
        nullptr,                                                 // t2 = 0
        reinterpret_cast<int32_t (*)(void*, void*)>(judgeFunc),  // t3 = incoming t0
        judgeArg));                                              // 0(sp) = incoming t1

    if ((hit != 0) && (resultDest != nullptr)) {
        ::manager::CopyGeometryPointer(resultDest, reinterpret_cast<::manager::GeometryPointer*>(hitRecord));
    }

    return hit;
}

}  // namespace gamecore
