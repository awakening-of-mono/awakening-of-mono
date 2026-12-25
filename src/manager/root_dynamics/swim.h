#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../collision/collision_finder_hit_struct.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"

namespace manager {
std::int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass,
                                                            const float* posOffset,
                                                            const float* localOffset);  // 0x4025ef98
}

namespace kernel {
void StabilizeToYRotQuaternion(float* quat);  // 1-arg, in-place (0x40010168)
}  // namespace kernel

namespace manager {

int charrootdyn_addWindDynamicsToRoot(::manager::CharacterClass* obj, float windMoveScale, float deltaTime);

void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

std::int32_t charrootdyn_getWaterStatus(::manager::CharacterClass* charClass, float* outPos, float zero,
                                        std::int32_t waterEntry, std::int32_t* collDB, const float* pos);

inline std::int32_t charrootdyn_HslidecollisionCB(std::uint8_t* outResult, std::uint8_t* rayStart, std::uint8_t* rayEnd,
                                                  std::uint8_t* offset, float slopeLimit, float moveScale,
                                                  std::uint8_t* finder, std::uint8_t* t1_cbMode, std::uint8_t* t2_cb1,
                                                  std::uint8_t* t3_cb2,
                                                  std::uint32_t sp0_secondHitJudge);  // 0x4025B770

inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClass, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale);  // 0x4025C050

void charrootdyn_restoreposition(std::uint8_t* out, std::uint8_t* obj, std::uint8_t* quat, std::uint8_t* pos,
                                 std::uint8_t* vec, int flag);  // 0x40263490

int charrootdyn_getLandingSurface(std::uint8_t* result, std::int32_t* collDB, const float* rayStart, const float* pos,
                                  float negInput);

void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* sp0, float zero);

void charrootdyn_getChainStatus(std::int32_t charaObj);

void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale);

int32_t GetCharaVCollisionStatus(uint8_t* charClass);

// Exact port of swim (RETAIL MANAGER 0x4026C010)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40266608 -- 0x88-byte slide record at sp+0x70, a settle flag for a
// near-still surface, and restoreposition replaces the hit's velocity rewrite
// UPGRADED: mods -- swim is hookable
inline void swim(int32_t obj, int32_t rootOffset, float interpRatio /*f12 -- never read by the binary*/,
                 float deltaTime, float invDeltaTime, int32_t rootDynMove, int32_t useCollFinder, int32_t windFlag) {
    AOM_MOD_HOOK(swim, obj, rootOffset, interpRatio, deltaTime, invDeltaTime, rootDynMove, useCollFinder, windFlag);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x100, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    std::memset(sp, 0, 0x100);
    float* const moveVec = reinterpret_cast<float*>(sp + 0x10);
    float* const outPos = reinterpret_cast<float*>(sp + 0x20);
    float* const sp30 = reinterpret_cast<float*>(sp + 0x30);
    std::uint8_t* const start = sp + 0x40;
    std::uint8_t* const end = sp + 0x50;
    float* const sphereOfs = reinterpret_cast<float*>(sp + 0x60);
    std::uint8_t* const hitRecord = sp + 0x70;

    const float dt = deltaTime;
    ::manager::CharacterClass* const ccObj = GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    uint8_t* const pos = ps2ptr<uint8_t>(ccObj->layout.posPtr.addr);
    uint8_t* const prevPos = ps2ptr<uint8_t>(ccObj->layout.prevPosPtr.addr);
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    uint8_t* const collFinder = ccObj->collisionFinder;
    uint8_t* const colFinderPos = reinterpret_cast<uint8_t*>(&ccObj->collisionFinderPos[0]);
    const uint32_t layout = ccObj->animation.curAnimation.addr;
    int32_t wind = 0;
    bool hit = false;
    bool settled = false;
    float accel = ccObj->collisionRadius;

    auto quatRotate = [&](const vec4f& v) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        vec4f acc = vmulabc_x(r0, v);
        acc = vmaddabc_y(acc, r1, v);
        acc = vmaddabc_z(acc, r2, v);
        return vmaddbc_w(acc, VF00, v);
    };

    charrootdyn_updateCharacterClassParentGeometry(ccObj, ::ZeroPoint, &ccObj->motionInterpRootOfs[0]);
    ::kernel::StabilizeToYRotQuaternion(ps2ptr<float>(ccObj->layout.quatPtr.addr));

    std::memcpy(ccObj->rootDynLocalMove, ps2ptr<uint8_t>(static_cast<uint32_t>(rootDynMove)), 16);
    store(moveVec, quatRotate(load(ccObj->rootDynLocalMove)));
    store(moveVec, vmulbc_x(load(moveVec), qmtc2(dt)));
    store(pos, vadd_xyz(load(pos), load(moveVec)));

    if (windFlag != 0) {
        wind = charrootdyn_addWindDynamicsToRoot(ccObj, ccObj->windMoveScale, dt);
    }
    charrootdyn_getRegularColFinderPosition(reinterpret_cast<float*>(colFinderPos), cc,
                                            reinterpret_cast<const float*>(quat), reinterpret_cast<const float*>(pos));
    charrootdyn_getCollisionDB(reinterpret_cast<uint32_t*>(collFinder),
                               ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2), obj,
                               reinterpret_cast<const float*>(colFinderPos), &ccObj->prevCollisionFinderPos[0],
                               layout != 0 ? ps2ptr<const uint8_t>(layout) : nullptr, accel);
    accel = 0.0f;

    float* const velY = &ccObj->swimWork.verticalVelocity;
    float vel;
    if (charrootdyn_getWaterStatus(ccObj, outPos, -ccObj->rootHeight,
                                   ccObj->characterTypeGroups + (static_cast<int32_t>(ccObj->characterType) << 2),
                                   reinterpret_cast<int32_t*>(collFinder), reinterpret_cast<const float*>(pos)) != 0) {
        store(sp30, vmove_xyz(load(pos), vsub(load(pos), load(ps2ptr<uint8_t>(static_cast<uint32_t>(rootOffset))))));
        const float depth = sp30[1] - outPos[1];
        if (accel < depth) {
            if (1.5f < depth) {
                accel = -14.6999988555908203125f;  // 0xC16B3332
            } else {
                const float damped = *velY * 0.79999995231628417968750f;                  // 0x3F4CCCCC
                accel = (depth * -14.6999988555908203125f) * 0.66666662693023681640625f;  // 0x3F2AAAAA
                *velY = damped;
            }
        } else {
            accel = 10.0f;
            if (!(depth < -0.14999999105930328369140625f)) {         // 0xBE199999
                accel = (-depth * 10.0f) * 6.66666698455810546875f;  // 0x40D55556
            }
            *velY = *velY * 0.79999995231628417968750f;
        }
        vel = *velY;
        const bool depthStill =
            (depth < 0.0f) ? (-0.00999999977648258209228515625f < depth) : (depth < 0.00999999977648258209228515625f);
        if (depthStill) {
            const bool velStill =
                (vel < 0.0f) ? (-0.00999999977648258209228515625f < vel) : (vel < 0.00999999977648258209228515625f);
            if (velStill) {
                settled = true;
            }
        }
    } else {
        accel = -14.6999988555908203125f;  // 0xC16B3332
        vel = *velY;
    }
    vel = vel + accel * dt;
    *velY = vel;
    *reinterpret_cast<float*>(pos + 4) = *reinterpret_cast<const float*>(pos + 4) + vel * dt;

    store(sphereOfs, quatRotate(load(ccObj->collisionSphere)));
    store(start, vadd_xyz(load(prevPos), load(sphereOfs)));
    store(end, vadd_xyz(load(pos), load(sphereOfs)));
    if (charrootdyn_HslidecollisionCB(
            hitRecord, start, end, reinterpret_cast<uint8_t*>(const_cast<float*>(::ZeroVector)),
            ccObj->collisionSphere[3],
            0.00999999977648258209228515625f,  // 0x3C23D70A
            collFinder,
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionSwimSurfaceCheck))),
            nullptr, nullptr, 0) != 0) {
        charrootdyn_setkeepcolhitstatus(
            cc, reinterpret_cast<const ::manager::HslideCollisionResult*>(hitRecord)->collResult,
            reinterpret_cast<const ::manager::HslideCollisionResult*>(hitRecord)->pos,
            reinterpret_cast<const ::manager::HslideCollisionResult*>(hitRecord)->plane,
            reinterpret_cast<std::uint8_t*>(&reinterpret_cast<::manager::HslideCollisionResult*>(hitRecord)->bossInfo),
            ccObj->collisionSphereRadius);
        store(prevPos, vmove_xyz(load(hitRecord + 0x10), vsub(load(hitRecord + 0x10), load(sphereOfs))));
        store(pos, vmove_xyz(load(hitRecord), vsub(load(hitRecord), load(sphereOfs))));
        hit = true;
    }

    bool restoreFlag = false;
    if (!hit) {
        restoreFlag = wind != 0 ? false : settled;
    }
    charrootdyn_restoreposition(pos, ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), quat, pos,
                                ps2ptr<uint8_t>(static_cast<uint32_t>(rootOffset)), restoreFlag);

    if (charrootdyn_getLandingSurface(hitRecord, reinterpret_cast<int32_t*>(collFinder),
                                      reinterpret_cast<const float*>(prevPos), reinterpret_cast<const float*>(pos),
                                      -ccObj->rootHeight) != 0) {
        charrootdyn_setHColFindStatus(ccObj, reinterpret_cast<::manager::GeometryPointer*>(hitRecord), 0.0f);
    }
    charrootdyn_getChainStatus(obj);
    charrootdyn_getvelocity(&ccObj->layout.velocity[0], reinterpret_cast<const float*>(pos),
                            reinterpret_cast<const float*>(prevPos), invDeltaTime);
    if (useCollFinder != 0) {
        GetCharaVCollisionStatus(cc);
    }
}

}  // namespace manager
