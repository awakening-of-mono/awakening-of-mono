#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVectorInv
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "ai_util/animal_work_struct.h"

// Forward declaration from ai_util.h
extern void AI_GetSmallAnimalAIParam(::gamecore::SmallAnimalAIParam* out, const float* sourcePos,
                                     const float* targetPos, const float* quat, const float* refVec1,
                                     const float* refVec2);

// Exact port of updateSmallAnimalTargetOffset (RETAIL GAMECORE 0x401AF9F8)
// Name invented: not in the binary
// UPGRADED: mods -- updateSmallAnimalTargetOffset is hookable
//   State 7: +0x1D4 = class +0xFF0 and +0x1E0 = the class target point (+0x1000) in the animal's local
//   frame, the flag cleared when the target (+0xFF8) is the player (+0x44). State 2: on a collision
//   attribute (0xF800 << 20) == (0xE000 << 18) under the animal, +0x1D4 = 1 and +0x1E0 = ZUnitVectorInv.
inline void updateSmallAnimalTargetOffset(::gamecore::GexWork* work) {
    AOM_MOD_HOOK(updateSmallAnimalTargetOffset, work);
    using namespace vu0;
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(self));
    const std::int32_t state = work->animal.type;
    const std::int32_t target = cc->keepColHit;
    work->targetOffsetOn = 0;
    if (state == ::gamecore::kAnimalKame) {
        work->targetOffsetOn = target;
        if (target == 0)
            return;
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(self));
        const std::int32_t owner = cc->keepColHitObject;
        const vec4f src = load(cc->keepColHitPos);
        const vec4f pos = load(::kernel::ps2mem::ps2ptr<float>(lc->posPtr.addr));
        const vec4f diff = {src.x - pos.x, src.y - pos.y, src.z - pos.z, src.w};  // vsub.xyz
        const vec4f negOne = vmove_x(VF00, vsubbc_w(VF00, VF00));
        const vec4f conj = vmulbc_xyz_x(load(::kernel::ps2mem::ps2ptr<float>(lc->quatPtr.addr)), negOne);
        vec4f r0, r1, r2;
        quat_matrix_rows(conj, r0, r1, r2);
        store(work->targetOffset, mat4_mul_vec4(r0, r1, r2, VF00, diff));
        if (owner == work->playerObj)
            work->targetOffsetOn = 0;
        return;
    }
    if (state != ::gamecore::kAnimalLizard)
        return;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(self));
    if (static_cast<const std::uint32_t>(lc->hasGeometryPointer) == 0)
        return;
    const std::int32_t desc =
        ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(&lc->geometryPointer));
    const std::uint64_t bits = *::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(desc));
    if ((bits & ::manager::kCollisionAttrEtcMask) != ::manager::kCollisionEtcArrowThrough)
        return;
    work->targetOffsetOn = 1;
    std::memcpy(work->targetOffset, ::ZUnitVectorInv, 16);
}

// Exact port of initSmallAnimalAIParams (RETAIL GAMECORE 0x401AFB90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019E1E0 -- the target block moves to updateSmallAnimalTargetOffset, the work cells move +0x10, and the speed comes from the player's position delta
// UPGRADED: mods -- initSmallAnimalAIParams is hookable
inline void initSmallAnimalAIParams(void* gexWork) {
    AOM_MOD_HOOK(initSmallAnimalAIParams, gexWork);
    using namespace vu0;
    ::gamecore::GexWork* const w = reinterpret_cast<::gamecore::GexWork*>(gexWork);
    auto posOf = [](const uint8_t* lc) {
        return ::kernel::ps2mem::ps2ptr<const float>(reinterpret_cast<const ::manager::LayoutClass*>(lc)->posPtr.addr);
    };

    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::LayoutClass* const selfLayoutObj = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(self));
    uint8_t* const selfLayout = reinterpret_cast<uint8_t*>(selfLayoutObj);
    uint8_t* const playerLayout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const std::uint32_t>(w->playerObj))));  // the player
    ::manager::CharacterClass* const selfChara = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(self));
    updateSmallAnimalTargetOffset(w);
    w->fallbackTargetOffsetOn = 0;
    w->motion = 39;

    const vec4f quat = load(::kernel::ps2mem::ps2ptr<float>(selfLayoutObj->quatPtr.addr));
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(quat, r0, r1, r2);
        store(w->forwardAxis, mat4_mul_vec4(r0, r1, r2, VF00, load(::ZUnitVectorInv)));
    }
    std::memcpy(w->forwardFlat, w->forwardAxis, 16);
    w->forwardFlat[1] = 0.0f;
    {
        const vec4f v = load(w->forwardFlat);
        store(w->forwardFlat, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    {
        const vec4f negOne = vmove_x(VF00, vsubbc_w(VF00, VF00));
        store(w->invQuat, vmulbc_xyz_x(load(::kernel::ps2mem::ps2ptr<float>(selfLayoutObj->quatPtr.addr)), negOne));
    }

    AI_GetSmallAnimalAIParam(&w->playerAIParam, posOf(playerLayout), posOf(selfLayout), &w->invQuat[0],
                             &w->forwardAxis[0], &w->forwardFlat[0]);
    AI_GetSmallAnimalAIParam(&w->aiParamB0, &w->layout.pos[0], posOf(selfLayout), &w->invQuat[0], &w->forwardAxis[0],
                             &w->forwardFlat[0]);

    // The player's per-frame displacement: +0x150 holds last frame's position (updateTimersAndBounds).
    {
        const vec4f prev = load(w->playerPrevPos);
        const float* const cur = posOf(playerLayout);
        vec4f d = {prev.x - cur[0], prev.y - cur[1], prev.z - cur[2], prev.w};  // vsub.xyz
        const float dt = gcGlobal()->animeDelta;
        if (0.0f < dt) {
            d = vmulbc_x(d, {::vu0::ps2_div(1.0f, dt), 0.0f, 0.0f, 0.0f});
            const float speed = vsqrt(dot3(d, d));
            w->playerSpeed = speed;
            w->playerAccel = ::vu0::ps2_div(speed - w->prevPlayerSpeed, dt);
        }
    }

    const std::uintptr_t dataPtr = selfChara->classDef;
    w->speedRate = reinterpret_cast<const ::manager::CharacterClassDef*>(dataPtr)->speedRate;
}
