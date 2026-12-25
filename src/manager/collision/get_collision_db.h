#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>

// link_bridges.h
extern "C" std::uint32_t aomcc_collDB_execObjFilter(std::uint32_t ps2CodeWord, std::uint32_t obj, void* userData);

namespace manager {

#ifndef AOM_COLLMGR_BODIES_IN_COLLISION_H

// Exact port of FlushCollisionFinder (RETAIL MANAGER 0x402B1150)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A48B0 -- collision finder: entries +0x8 -> +0xC, links +0xC -> +0x10
// UPGRADED: mods -- FlushCollisionFinder is hookable
inline void FlushCollisionFinder(int32_t* finder) {
    AOM_MOD_HOOK(FlushCollisionFinder, finder);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);
    int32_t count = finderObj->entryCount;
    int32_t maxCount = finderObj->capacity;
    int32_t n = (maxCount < count) ? maxCount : count;
    int32_t* entryArray = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr));
    int32_t linkBase = finderObj->twoWayLinkArray.addr;
    for (int32_t i = n - 1; i >= 0; --i) {
        if (entryArray[i * 2] != 0) {
            ::manager::DeleteTwoWayLink(linkBase + i * 0xc);
        }
    }
    finderObj->entryCount = 0;
}

// Exact port of computeMidpointAndHalfDistance (PREVIEW MANAGER 0x402A3A60)
// Name invented: not in the binary
// UPGRADED: mods -- computeMidpointAndHalfDistance is hookable
inline void computeMidpointAndHalfDistance(float* outMidpoint, float* outHalfDist, const float* p1, const float* p2) {
    AOM_MOD_HOOK(computeMidpointAndHalfDistance, outMidpoint, outHalfDist, p1, p2);
    outMidpoint[0] = p1[0] * 0.5f + p2[0] * 0.5f;
    outMidpoint[1] = p1[1] * 0.5f + p2[1] * 0.5f;
    outMidpoint[2] = p1[2] * 0.5f + p2[2] * 0.5f;
    outMidpoint[3] = p1[3] * 0.5f + p2[3] * 0.5f;
    const float dx = p1[0] - p2[0];
    const float dy = p1[1] - p2[1];
    const float dz = p1[2] - p2[2];
    *outHalfDist = ::vu0::ps2_sqrt(dx * dx + dy * dy + dz * dz) * 0.5f;
}
#endif  // AOM_COLLMGR_BODIES_IN_COLLISION_H

// 0x40291FE8, defined in collision/coll_test_sphere_capsule.h.
namespace vu0_ports {
std::int32_t collTestSphereCapsule(float radius1, float radius2, int32_t* user_param, uint8_t* collision_obj,
                                   uint8_t* vec1, uint8_t* vec2, uint8_t* pos_ref, uint32_t callback0,
                                   uint32_t callback1, uint32_t callback2, void* user_data);
}  // namespace vu0_ports

inline ScriptCharacterClass* GetScriptCharacterClass(uint8_t* obj);   // character/character_class_core.h
inline void DeleteCollisionFinder(int32_t finderPtr, int32_t index);  // collision_finder_init_release.h

// Exact port of GetCollisionDBCallBack (RETAIL MANAGER 0x402ABE20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F9D8 -- with a rely number (finder+8 >= 0) a script character that adds more entries than it is rolled back
// UPGRADED: mods -- GetCollisionDBCallBack is hookable
// a2/a3 are dereferenced, so they are pointer-width; t0..t3 are PS2 code words (t0 dispatched
// here, t1..t3 inside collTestSphereCapsule) and the stack argument is a pointer passed on to them.
inline void GetCollisionDBCallBack(uint32_t* counterPtr, uint32_t listHandle, const float* inputAddr1,
                                   const float* inputAddr2, float floatParam, uint32_t callbackFilter,
                                   uint32_t callback0, uint32_t callback1, uint32_t callback2, void* userData) {
    AOM_MOD_HOOK(GetCollisionDBCallBack, counterPtr, listHandle, inputAddr1, inputAddr2, floatParam, callbackFilter,
                 callback0, callback1, callback2, userData);
    FlushCollisionFinder(reinterpret_cast<int32_t*>(counterPtr));
    const int32_t rely = static_cast<int32_t>(counterPtr[2]);  // sp+56

    alignas(16) uint8_t midpointBuf[16];  // sp+0x10
    float halfDist = 0.0f;                // sp+0x20
    computeMidpointAndHalfDistance(reinterpret_cast<float*>(midpointBuf), &halfDist, inputAddr1, inputAddr2);

    auto test = [&](uint32_t obj) -> int32_t {
        return ::manager::vu0_ports::collTestSphereCapsule(floatParam, halfDist, reinterpret_cast<int32_t*>(counterPtr),
                                                           reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)),
                                                           reinterpret_cast<uint8_t*>(const_cast<float*>(inputAddr1)),
                                                           reinterpret_cast<uint8_t*>(const_cast<float*>(inputAddr2)),
                                                           midpointBuf, callback0, callback1, callback2, userData);
    };

    if (rely < 0) {
        uint32_t node = static_cast<uint32_t>(::kernel::isysGroupForFirst(static_cast<int32_t>(listHandle)));
        uint32_t obj = 0;  // s1
        while (node != 0) {
            const bool under = static_cast<int32_t>(counterPtr[0]) < static_cast<int32_t>(counterPtr[1]);
            obj = node;  // the delay-slot `lw s1,0(s0)`: the host isysGroupFor* return the object itself
            if (!under)
                break;
            if (callbackFilter == 0u || aomcc_collDB_execObjFilter(callbackFilter, obj, userData) != 0)
                test(obj);
            node = static_cast<uint32_t>(::kernel::isysGroupForNext(static_cast<int32_t>(node)));
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(static_cast<int32_t>(obj));
        return;
    }

    uint32_t node = static_cast<uint32_t>(::kernel::isysGroupForFirst(static_cast<int32_t>(listHandle)));
    uint32_t obj = 0;  // s7
    while (node != 0) {
        obj = node;
        if (callbackFilter == 0u || aomcc_collDB_execObjFilter(callbackFilter, obj, userData) != 0) {
            const int32_t before = static_cast<int32_t>(counterPtr[0]) < static_cast<int32_t>(counterPtr[1])
                                       ? static_cast<int32_t>(counterPtr[0])
                                       : -1;  // s6
            const int32_t added = test(obj);
            if (rely < added && GetScriptCharacterClass(
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj))) != nullptr) {
                const int32_t limit = static_cast<int32_t>(counterPtr[1]) < static_cast<int32_t>(counterPtr[0])
                                          ? static_cast<int32_t>(counterPtr[1])
                                          : static_cast<int32_t>(counterPtr[0]);
                if (added > 0 && before < limit) {
                    int32_t idx = before;
                    int32_t n = 0;
                    do {
                        DeleteCollisionFinder(static_cast<int32_t>(reinterpret_cast<uintptr_t>(counterPtr)), idx);
                        ++idx;
                        ++n;
                    } while (n < added && idx < limit);
                }
                counterPtr[0] = static_cast<uint32_t>(before);
            }
        }
        node = static_cast<uint32_t>(::kernel::isysGroupForNext(static_cast<int32_t>(node)));
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(static_cast<int32_t>(obj));
}

// Exact port of GetCollisionDB (RETAIL MANAGER 0x4029E300)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029FC58 -- with a rely number (finder+8 >= 0) a script character that adds more entries than it is rolled back
// UPGRADED: mods -- GetCollisionDB is hookable
//   UNRECOVERABLE: the source ORDER of the float relative to the integer
//   arguments.  PS2 EABI draws GPRs (a0..t0) and FPRs (f12) from independent
//   pools, so (a0,a1,a2,f12,a3,t0) and (a0,a1,a2,a3,t0,f12) compile to
//   byte-identical code and the disassembly cannot separate them.  CHOICE:
//   float in slot 4, i.e. (a0, a1, a2, f12, a3, t0).  Tie-breaker = the two
//   existing in-tree call shapes, in gamecore/boss/guard_objects.h, which already
//   spell it `(void*, void*, void*, float, void*, void*)`.
inline void GetCollisionDB(int32_t* finder,       // a0
                           uint32_t groupHandle,  // a1
                           uint32_t a2 /*a2: never read*/,
                           float radius1,  // f12
                           uint32_t vec1,  // a3
                           uint32_t vec2) {
    AOM_MOD_HOOK(GetCollisionDB, finder, groupHandle, a2, radius1, vec1, vec2);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);  // t0
    FlushCollisionFinder(finder);
    const int32_t rely = finderObj->relyNumber;  // s8

    alignas(16) uint8_t midpointBuf[16];  // sp+0x10
    float halfDist = 0.0f;                // sp+0x20, zeroed by `sw zero,32(sp)`
    computeMidpointAndHalfDistance(reinterpret_cast<float*>(midpointBuf), &halfDist,
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec1)),
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec2)));

    // CollisionObjectNotEqual(obj, 0) (0x402B0598) is `obj != 0`; its address test never fails.
    auto test = [&](int32_t obj) -> int32_t {
        return vu0_ports::collTestSphereCapsule(
            radius1, halfDist, finder, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec1)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec2)), midpointBuf, 0u, 0u, 0u, nullptr);
    };

    if (rely < 0) {
        int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
        int32_t obj = 0;  // s1
        while (node != 0) {
            const bool under = finderObj->entryCount < finderObj->capacity;
            obj = node;  // the delay-slot `lw s1,0(s0)`: the host isysGroupFor* return the object itself
            if (!under)
                break;
            if (obj != 0)
                test(obj);
            node = ::kernel::isysGroupForNext(node);
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(obj);
        return;
    }

    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
    int32_t obj = 0;  // s7
    while (node != 0) {
        obj = node;
        if (obj != 0) {
            const int32_t before = finderObj->entryCount < finderObj->capacity ? finderObj->entryCount : -1;  // s6
            const int32_t added = test(obj);
            if (rely < added &&
                GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) != nullptr) {
                const int32_t limit =
                    finderObj->capacity < finderObj->entryCount ? finderObj->capacity : finderObj->entryCount;
                if (added > 0 && before < limit) {
                    int32_t idx = before;
                    int32_t n = 0;
                    do {
                        DeleteCollisionFinder(static_cast<int32_t>(reinterpret_cast<uintptr_t>(finder)), idx);
                        ++idx;
                        ++n;
                    } while (n < added && idx < limit);
                }
                finderObj->entryCount = before;
            }
        }
        node = ::kernel::isysGroupForNext(node);
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);
}

// Exact port of AddCollisionDB (RETAIL MANAGER 0x4029E088)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029FD80 -- with a rely number (finder+8 >= 0) a script character that adds more entries than it is rolled back
// UPGRADED: mods -- AddCollisionDB is hookable
inline void AddCollisionDB(int32_t* finder,       // a0
                           uint32_t groupHandle,  // a1
                           uint32_t exceptObj,    // a2 (s8)
                           float radius1,         // f12
                           uint32_t vec1,         // a3
                           uint32_t vec2) {
    AOM_MOD_HOOK(AddCollisionDB, finder, groupHandle, exceptObj, radius1, vec1, vec2);
    ::manager::CollisionFinder* const finderObj = reinterpret_cast<::manager::CollisionFinder*>(finder);  // t0
    const int32_t rely = finderObj->relyNumber;                                                           // sp+0x2C

    alignas(16) uint8_t midpointBuf[16];  // sp+0x10
    float halfDist = 0.0f;                // sp+0x20
    computeMidpointAndHalfDistance(reinterpret_cast<float*>(midpointBuf), &halfDist,
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec1)),
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec2)));

    // CollisionObjectNotEqual(obj, exceptObj) (0x402B0598) is `obj != exceptObj`.
    auto test = [&](int32_t obj) -> int32_t {
        return vu0_ports::collTestSphereCapsule(
            radius1, halfDist, finder, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec1)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec2)), midpointBuf, 0u, 0u, 0u,
            reinterpret_cast<void*>(static_cast<uintptr_t>(exceptObj)));
    };

    if (rely < 0) {
        int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
        int32_t obj = 0;  // s1
        while (node != 0) {
            const bool under = finderObj->entryCount < finderObj->capacity;
            obj = node;
            if (!under)
                break;
            if (obj != static_cast<int32_t>(exceptObj))
                test(obj);
            node = ::kernel::isysGroupForNext(node);
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(obj);
        return;
    }

    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
    int32_t obj = 0;  // s7
    while (node != 0) {
        obj = node;
        if (obj != static_cast<int32_t>(exceptObj)) {
            const int32_t before = finderObj->entryCount < finderObj->capacity ? finderObj->entryCount : -1;  // s6
            const int32_t added = test(obj);
            if (rely < added &&
                GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) != nullptr) {
                const int32_t limit =
                    finderObj->capacity < finderObj->entryCount ? finderObj->capacity : finderObj->entryCount;
                if (added > 0 && before < limit) {
                    int32_t idx = before;
                    int32_t n = 0;
                    do {
                        DeleteCollisionFinder(static_cast<int32_t>(reinterpret_cast<uintptr_t>(finder)), idx);
                        ++idx;
                        ++n;
                    } while (n < added && idx < limit);
                }
                finderObj->entryCount = before;
            }
        }
        node = ::kernel::isysGroupForNext(node);
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);
}

// Exact port of AddCollisionDBCallBack (RETAIL MANAGER 0x402AC0A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029FB20 -- with a rely number (finder+8 >= 0) a script character that adds more entries than it is rolled back
// UPGRADED: mods -- AddCollisionDBCallBack is hookable
inline void AddCollisionDBCallBack(int32_t* finder,       // a0
                                   uint32_t groupHandle,  // a1
                                   uint32_t vec1,         // a2
                                   float radius1,         // f12
                                   uint32_t vec2,         // a3
                                   // PS2 code words: filterCb `jalr ra,s8`; cb0/cb1/cb2 dispatched
                                   // inside collTestSphereCapsule.
                                   uint32_t filterCb,  // t0
                                   uint32_t cb0,       // t1
                                   uint32_t cb1,       // t2
                                   uint32_t cb2,       // t3
                                   void* cbArg) {
    AOM_MOD_HOOK(AddCollisionDBCallBack, finder, groupHandle, vec1, radius1, vec2, filterCb, cb0, cb1, cb2, cbArg);
    ::manager::CollisionFinder* const finderObj =
        reinterpret_cast<::manager::CollisionFinder*>(finder);  // stack[0] (sp+0xA0)
    const int32_t rely = finderObj->relyNumber;                 // sp+0x38

    alignas(16) uint8_t midpointBuf[16];  // sp+0x10
    float halfDist = 0.0f;                // sp+0x20
    computeMidpointAndHalfDistance(reinterpret_cast<float*>(midpointBuf), &halfDist,
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec1)),
                                   ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(vec2)));

    auto test = [&](int32_t obj) -> int32_t {
        return vu0_ports::collTestSphereCapsule(
            radius1, halfDist, finder, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec1)),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(vec2)), midpointBuf, cb0, cb1, cb2, cbArg);
    };
    auto accept = [&](int32_t obj) -> bool {
        return filterCb == 0u || aomcc_collDB_execObjFilter(filterCb, static_cast<uint32_t>(obj), cbArg) != 0;
    };

    if (rely < 0) {
        int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
        int32_t obj = 0;  // s1
        while (node != 0) {
            const bool under = finderObj->entryCount < finderObj->capacity;
            obj = node;
            if (!under)
                break;
            if (accept(obj))
                test(obj);
            node = ::kernel::isysGroupForNext(node);
        }
        if (obj != 0)
            ::kernel::isysGroupForExit(obj);
        return;
    }

    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(groupHandle));
    int32_t obj = 0;  // s7
    while (node != 0) {
        obj = node;
        if (accept(obj)) {
            const int32_t before = finderObj->entryCount < finderObj->capacity ? finderObj->entryCount : -1;  // s6
            const int32_t added = test(obj);
            if (rely < added &&
                GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) != nullptr) {
                const int32_t limit =
                    finderObj->capacity < finderObj->entryCount ? finderObj->capacity : finderObj->entryCount;
                if (added > 0 && before < limit) {
                    int32_t idx = before;
                    int32_t n = 0;
                    do {
                        DeleteCollisionFinder(static_cast<int32_t>(reinterpret_cast<uintptr_t>(finder)), idx);
                        ++idx;
                        ++n;
                    } while (n < added && idx < limit);
                }
                finderObj->entryCount = before;
            }
        }
        node = ::kernel::isysGroupForNext(node);
    }
    if (obj != 0)
        ::kernel::isysGroupForExit(obj);
}

}  // namespace manager
