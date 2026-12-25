#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/quaternion.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../path/coop_path_backend.h"
#include "../../manager/character/character_class_struct.h"

// Forward declarations for missing functions
namespace manager {

uint8_t* getDeadPointData(uint8_t* data, int index);
}

// Finds dead body position and quaternion by searching proximity entries
// and building rotation from quaternion angle array.
// Heavy VU0: distance checks, quaternion-to-matrix (vmr32 chain), dot products.

extern "C" {}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
uint32_t getPathColiGroupByType(int pathType);
inline uint32_t pathJudgeFunc(int32_t collResult);  // game_util/collision_judge_funcs.h
}  // namespace gamecore

namespace gamecore {

// Exact port of isNotDeadPointOwner (RETAIL GAMECORE 0x401FBCD0)
// Name invented: not in the binary
// UPGRADED: mods -- isNotDeadPointOwner is hookable
//   The collision filter: 1 unless the object is the one at +0x5B0 of the class in .bss 0x40255EAC
//   (the player's character class, cached there by updatePathInfo).
// UPGRADED: coop -- the player is the one whose horse casts the ray
inline int32_t isNotDeadPointOwner(void* obj, void* userArg) {
    AOM_MOD_HOOK(isNotDeadPointOwner, obj, userArg);
    const uint32_t rec = ::gamecore::coopPathPlayerCharaClass();
    const uint32_t owner =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(rec)->collisionObjs[0]);
    return owner != static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(obj)) ? 1 : 0;
}

// Exact port of getDeadPointFilter (RETAIL GAMECORE 0x401FBA08)
// Name invented: not in the binary
//   isNotDeadPointOwner while the path work is in mode 1 (+0x3C50) and either +0x398 is clear, the
//   0x40255EAC record is absent, or its +0x5B0 owner is unset; otherwise no filter.
// UPGRADED: coop -- the player is the one whose horse casts the ray
inline int32_t (*getDeadPointFilter(std::uintptr_t work))(void*, void*) {
    if (reinterpret_cast<const ::gamecore::UserPathWork*>(work)->areaIdx != 1)
        return nullptr;
    if (reinterpret_cast<const ::gamecore::UserPathWork*>(work)->playerWayColCheck != 0) {
        const uint32_t rec = ::gamecore::coopPathPlayerCharaClass();
        if (rec != 0 && static_cast<uint32_t>(
                            ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(rec)->collisionObjs[0]) != 0)
            return nullptr;
    }
    return &isNotDeadPointOwner;
}

// Exact port of clipDeadPointRay (RETAIL GAMECORE 0x401FB7F0)
// Name invented: not in the binary
//   ClipCollisionDirectCallBack with the given filter and record callbacks, skipped (0) when the
//   collision group is 0.
inline int64_t clipDeadPointRay(int32_t* out, float* pos, float* ray, int32_t group, int32_t (*filterCb)(void*, void*),
                                int32_t (*recCb)(void*, void*)) {
    if (group == 0)
        return 0;
    return ::manager::ClipCollisionDirectCallBack(out, pos, ray, group, filterCb, nullptr, nullptr, recCb, nullptr);
}

// Exact port of getDeadPosAndQuaternion (RETAIL GAMECORE 0x401F7DB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D96A8 -- a dead-point type filter (t0 against entry+0x18) and the probe through clipDeadPointRay / getDeadPointFilter
// UPGRADED: coop -- reads the area table of the player the path work belongs to
inline uint64_t getDeadPosAndQuaternion(float maxDist, uint64_t obj, int32_t userPathWork, uint32_t* outPos,
                                        uint8_t (*outQuat)[16], int32_t deadType) {
    using namespace vu0;

    const uintptr_t work = static_cast<uintptr_t>(static_cast<uint32_t>(userPathWork));
    ::gamecore::UserPathWork* const workObj = reinterpret_cast<::gamecore::UserPathWork*>(work);

    // 0x401F7E00 lwc1 f22 from .rodata 0x40233ABC: 0x7FFFFFFF, the EE's largest float (flushIn: FLT_MAX).
    float bestSq = ::vu0::detail_vu0::flushIn(deadPosBestDistInit());  // f22

    // 401f7e04 `lw v1,15440(s6)`: the path data index.
    const int32_t areaIdx = workObj->areaIdx;  // 401f7e04

    ::gamecore::PathInfo* const areaEntry = &::gamecore::coopPathTableOf(workObj)[areaIdx];

    uint8_t* bestPoint = nullptr;  // 401f7e18 sp+92
    int32_t pass = 2;              // 401f7e2c sp+96

    // 401f7e3c: a0 is obj, untouched since entry.  401f7e44 daddu s5,v0,zero.
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // s5

    alignas(16) uint8_t rayHitThenRefAxis[80];

    // 401f7e4c: read ONCE here; the pass-loop re-entry at 401f7e50 does NOT reload it, and the
    // only refresh inside the loop is 401f7f48, after an inner scan completes.
    int32_t count = areaEntry->entryCount;  // 401f7e4c

    for (;;) {                                                    // 401f7e50
        if (count > 0) {                                          // 401f7e50 blez
            int32_t i = 0;                                        // 401f7e54 s7
            ::gamecore::PathAreaInfo* cursor = areaEntry->rec00;  // 401f7e58 s4
            do {
                // 401f7e60 `lw a0,28(s4)` — a 4-byte PS2 pointer field.
                uint32_t* list =  // 401f7e60
                    reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(cursor->deadDataHeader.addr));
                if (list != nullptr && *list != 0u) {
                    uint32_t j = 0;  // 401f7e74 s3
                    do {
                        // 401f7e78: a0 = list, a1 = j.
                        uint8_t* entry =  // 401f7e78
                            ::manager::getDeadPointData(reinterpret_cast<uint8_t*>(list), static_cast<int>(j));

                        // 401f7e80 `lw v1,308(s5)` — +0x134 is a 4-byte PS2 pointer.
                        float* refPos = ::kernel::ps2mem::ps2ptr<float>(
                            static_cast<std::uint32_t>(layoutClass->posPtr.addr));  // 401f7e80

                        vec4f vf5 = load(refPos);
                        vec4f vf6 = load(entry);
                        vec4f vf7 = vsub(vf5, vf6);
                        vf7.x = vf7.x * vf7.x;
                        vf7.y = vf7.y * vf7.y;
                        vf7.z = vf7.z * vf7.z;
                        vf7.x = vf7.x + vf7.y;
                        vf7.x = vf7.x + vf7.z;
                        const float sq = vf7.x;  // f20

                        ++j;  // 401f7eb0

                        if (sq < bestSq &&                     // 401f7ea8/ac
                            sq < maxDist * maxDist &&          // 401f7eb4/b8/bc
                            deadType == static_cast<int32_t>(  // 401f7ec4/c8/cc
                                            reinterpret_cast<const UserPathDeadPointData*>(entry)->deadType)) {
                            bool accepted = false;  // 401f7ee0 s2
                            if (pass != 2) {        // 401f7ed4/d8/dc
                                accepted = true;    // 401f7f20
                            } else {
                                // 401f7ee4 with a0 = the path data index (401f7ee8, the jal's
                                // delay slot).
                                const uint32_t coliGroup =  // 401f7ee4
                                    ::gamecore::getPathColiGroupByType(static_cast<int>(workObj->areaIdx));
                                int32_t (*const filterCb)(void*, void*) = getDeadPointFilter(work);  // 401f7ef0/f8
                                const int64_t probe = clipDeadPointRay(                              // 401f7f10
                                    reinterpret_cast<int32_t*>(rayHitThenRefAxis),
                                    // 401f7f00 RE-READS +0x134; the binary does not reuse the
                                    // pointer it loaded at 401f7e80 for the distance test.
                                    reinterpret_cast<float*>(static_cast<uintptr_t>(layoutClass->posPtr.addr)),
                                    reinterpret_cast<float*>(entry), static_cast<int32_t>(coliGroup), filterCb,
                                    reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc));
                                // 401f7f18 `bne v0,zero,0x401f7f24` SKIPS the `accepted = 1` at
                                // 401f7f20 — a NON-ZERO probe result REJECTS the candidate.
                                if (probe == 0)
                                    accepted = true;  // 401f7f18/20
                            }
                            if (accepted) {         // 401f7f24
                                bestPoint = entry;  // 401f7f2c
                                bestSq = sq;        // 401f7f30
                            }
                        }
                        // 401f7f34 reloads the list pointer before re-reading its count.
                        list = reinterpret_cast<uint32_t*>(
                            static_cast<uintptr_t>(cursor->deadDataHeader.addr));  // 401f7f34
                    } while (j < *list);  // 401f7f38..40
                    count = areaEntry->entryCount;  // 401f7f44/48
                }
                ++i;       // 401f7f4c
                ++cursor;  // 401f7f58
            } while (i < count);  // 401f7f50/54
        }
        if (bestPoint != nullptr)
            break;  // 401f7f5c/60
        --pass;     // 401f8120/28
        if (pass <= 0)
            return 0;  // 401f8124/2c
    }

    // 401f7f68/74: *outPos = the winning dead point's first quadword.
    const uint32_t* src = reinterpret_cast<const uint32_t*>(bestPoint);
    outPos[0] = src[0];
    outPos[1] = src[1];
    outPos[2] = src[2];
    outPos[3] = src[3];

    bool haveBest = false;  // 401f7f6c s6

    // 401f7f78/7c/80: *outQuat = *(*(layoutClass + 0x13C)).  +0x13C is a 4-byte PS2 pointer.
    {
        const uint8_t* q =
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(layoutClass->quatPtr.addr));
        store(outQuat[0], load(q));
    }

    // Copy 1 — 401f7f84..401f7fc0, the reference axis, stored at sp+0.
    {
        const uint8_t* qsrc =
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(layoutClass->quatPtr.addr));  // 401f7f84
        vec4f vf4 = load(qsrc);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vec4f vf8 = vmul(vf6, vf4);
        vf6.z = VF00.z - vf5.x;
        vf6.z = vf6.z - vf5.y;
        vf6.y = vf7.y + vf7.w;
        vf6.x = vf8.x - vf8.y;
        vf6.w = VF00.w - VF00.w;
        vf5.w = VF00.w + VF00.w;
        vf6.x = vf6.x * vf5.w;
        vf6.y = vf6.y * vf5.w;
        vf6.z = vf6.z * vf5.w;
        vf6.z = vf6.z + VF00.w;
        store(rayHitThenRefAxis, vf6);  // 401f7fc0
    }

    uint8_t* anglePtr = bestPoint + 16;  // 401f7fe0 s3
    int32_t remaining = 3;               // 401f7fec s4
    alignas(16) float angleQuat[4];      // sp+16 s0
    alignas(16) float axisBest[4];       // sp+32 s2
    alignas(16) float axisAngle[4];      // sp+48 s1

    do {                                                                  // 401f7ff0
        const int16_t raw = *reinterpret_cast<int16_t*>(anglePtr);        // 401f7ff0
        if (raw != -1) {                                                  // 401f7ff4 beql v0,s5 (s5 = -1)
            float angle = static_cast<float>(static_cast<int32_t>(raw));  // 401f7ffc/8000
            // 401f8004 `c.olt.s f22,f13` + 401f8008 bc1tl, whose target IS the next-but-one
            // instruction, so both arms land at 401f8010 and this is a conditional add.
            // f22 = 180.0f (401f7fcc/d0 lui 0x4334), f21 = -360.0f (401f7fd8/dc lui 0xC3B4).
            if (180.0f < angle)
                angle = angle + -360.0f;  // 401f800c
            // 401f801c: a0 = sp+16 (401f8010/18), f12 = 0 (401f8014, f20 seeded at 401f7fe4),
            // f13 = angle, f14 = 0 (401f8020, the jal's delay slot).
            ::kernel::GetQuaternionByDegEulerYXZ(angleQuat, 0.0f, angle, 0.0f);  // 401f801c

            bool take = true;
            if (haveBest) {  // 401f8024
                // Copy 2 — 401f8038..401f8070, the axis of the quaternion already in *outQuat.
                {
                    vec4f vf4 = load(outQuat[0]);  // 401f8038
                    vec4f vf5 = vmul(vf4, vf4);
                    vec4f vf6 = vmr32(vf4);
                    vec4f vf7 = vmul(vf6, vf4);
                    vf6 = vmr32(vf6);
                    vec4f vf8 = vmul(vf6, vf4);
                    vf6.z = VF00.z - vf5.x;
                    vf6.z = vf6.z - vf5.y;
                    vf6.y = vf7.y + vf7.w;
                    vf6.x = vf8.x - vf8.y;
                    vf6.w = VF00.w - VF00.w;
                    vf5.w = VF00.w + VF00.w;
                    vf6.x = vf6.x * vf5.w;
                    vf6.y = vf6.y * vf5.w;
                    vf6.z = vf6.z * vf5.w;
                    vf6.z = vf6.z + VF00.w;
                    store(axisBest, vf6);  // 401f8070
                }
                // Copy 3 — 401f8074..401f80ac, the axis of the candidate angle quaternion.
                {
                    vec4f vf4 = load(angleQuat);  // 401f8074
                    vec4f vf5 = vmul(vf4, vf4);
                    vec4f vf6 = vmr32(vf4);
                    vec4f vf7 = vmul(vf6, vf4);
                    vf6 = vmr32(vf6);
                    vec4f vf8 = vmul(vf6, vf4);
                    vf6.z = VF00.z - vf5.x;
                    vf6.z = vf6.z - vf5.y;
                    vf6.y = vf7.y + vf7.w;
                    vf6.x = vf8.x - vf8.y;
                    vf6.w = VF00.w - VF00.w;
                    vf5.w = VF00.w + VF00.w;
                    vf6.x = vf6.x * vf5.w;
                    vf6.y = vf6.y * vf5.w;
                    vf6.z = vf6.z * vf5.w;
                    vf6.z = vf6.z + VF00.w;
                    store(axisAngle, vf6);  // 401f80ac
                }
                float dotBest;
                {
                    vec4f vf5 = load(axisBest);           // 401f80b0
                    vec4f vf6 = load(rayHitThenRefAxis);  // 401f80b4
                    const float vf7x = VF00.x + VF00.w;   // 401f80b8
                    vf6.x = vf5.x * vf6.x;                // 401f80bc
                    vf6.y = vf5.y * vf6.y;
                    vf6.z = vf5.z * vf6.z;
                    float acc = VF00.x + vf6.x;    // 401f80c0
                    acc = acc + vf7x * vf6.y;      // 401f80c4
                    dotBest = acc + vf7x * vf6.z;  // 401f80c8/cc/d0
                }
                float dotAngle;
                {
                    vec4f vf5 = load(axisAngle);          // 401f80d4
                    vec4f vf6 = load(rayHitThenRefAxis);  // 401f80d8
                    const float vf7x = VF00.x + VF00.w;   // 401f80dc
                    vf6.x = vf5.x * vf6.x;                // 401f80e0
                    vf6.y = vf5.y * vf6.y;
                    vf6.z = vf5.z * vf6.z;
                    float acc = VF00.x + vf6.x;     // 401f80e4
                    acc = acc + vf7x * vf6.y;       // 401f80e8
                    dotAngle = acc + vf7x * vf6.z;  // 401f80ec/f0/f4
                }
                // 401f80f8 `c.olt.s f1,f0` + 401f80fc bc1fl: keep the candidate only when its
                // axis is MORE aligned with the reference than the one already stored.
                take = (dotBest < dotAngle);  // 401f80f8/fc
            } else {
                haveBest = true;  // 401f8030
            }
            if (take) {  // 401f8104/08
                store(outQuat[0], load(angleQuat));
            }
        }
        // One decrement per iteration on every path: 401f7ff8 (the beql's delay slot, taken),
        // 401f8100 (the bc1fl's delay slot, taken) or 401f810c (the store path).
        --remaining;
        anglePtr += 2;  // 401f8114
    } while (remaining >= 0);  // 401f8110

    return 1;  // 401f811c
}
}  // namespace gamecore
