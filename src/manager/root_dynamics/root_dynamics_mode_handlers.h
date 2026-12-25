#pragma once

#include <cstdint>
#include "../../kernel/math/quaternion.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {
namespace collision_handlers {
void norootdynamics(std::int32_t charObj, std::int32_t rootOffset, std::int32_t rootDynMove, std::int32_t useCollFinder,
                    std::int32_t windFlag, std::int32_t withMotion, float interpRatio, float deltaTime,
                    float invDeltaTime);  // 0x402599f8
}
}

namespace manager {

// Exact port of freefallnostab (PREVIEW MANAGER 0x4025FFB0):
// UPGRADED: mods -- freefallnostab is hookable
// UNRECOVERABLE: parameter types beyond position 5. The wrapper is a pure tail call (sets t1=0,
// jumps) so disassembly cannot distinguish int vs float in the forwarded arguments. CHOICE: match
// updateCharacterPhysics's signature minus t1, tie-breaker = PS2 EABI independent register pools.
inline void freefallnostab(std::int32_t obj, std::int32_t rootOffset, std::int32_t rootDynMove,
                           std::int32_t useCollFinder, std::int32_t windFlag, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(freefallnostab, obj, rootOffset, rootDynMove, useCollFinder, windFlag, deltaTime, invDeltaTime);
    (void)updateCharacterPhysics(obj, rootOffset, rootDynMove, useCollFinder, windFlag, 0, deltaTime, invDeltaTime);
}

// Exact port of motionfall (PREVIEW MANAGER 0x4025ffc8):
// UPGRADED: mods -- motionfall is hookable
// UNRECOVERABLE: see freefallnostab above.
inline void motionfall(std::int32_t obj, std::int32_t rootOffset, std::int32_t rootDynMove, std::int32_t useCollFinder,
                       std::int32_t windFlag, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(motionfall, obj, rootOffset, rootDynMove, useCollFinder, windFlag, deltaTime, invDeltaTime);
    (void)updateCharacterPhysics(obj, rootOffset, rootDynMove, useCollFinder, windFlag, 1, deltaTime, invDeltaTime);
}

// Exact port of norootdynamics_vel_xzstab (PREVIEW MANAGER 0x40260168):
// UPGRADED: mods -- norootdynamics_vel_xzstab is hookable
inline void norootdynamics_vel_xzstab(void* outRoot, void* p1, void* p2, void* p3, void* p4, float interpRatio,
                                      float deltaTime, float invDeltaTime, float motionUnused70) {
    AOM_MOD_HOOK(norootdynamics_vel_xzstab, outRoot, p1, p2, p3, p4, interpRatio, deltaTime, invDeltaTime,
                 motionUnused70);
    using namespace vu0;
    using kernel::StabilizeToYRotQuaternion;

    ::manager::LayoutClass* state = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(0u));

    ::manager::LayoutClass* statebytes = state;
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(  // 400b01c8 lw a0,316(s0)
        statebytes->quatPtr.addr);
    StabilizeToYRotQuaternion(reinterpret_cast<float*>(quatPtr));

    vec4f offset = load(statebytes->velocity);
    vec4f scaled;
    scaled.x = offset.x * deltaTime;
    scaled.y = offset.y * deltaTime;
    scaled.z = offset.z * deltaTime;
    scaled.w = offset.w;

    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* prevPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(statebytes->prevPosPtr.addr));
    uint8_t* outPosPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(statebytes->posPtr.addr));
    vec4f prev = load(prevPosPtr);
    vec4f newPos;
    newPos.x = prev.x + scaled.x;
    newPos.y = prev.y + scaled.y;
    newPos.z = prev.z + scaled.z;
    newPos.w = prev.w;
    store(outPosPtr, newPos);

    ::manager::collision_handlers::norootdynamics(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(outRoot)),
                                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p1)),
                                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p2)),
                                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p3)),
                                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p4)),
                                                  0 /* t1: never written here, never read by the callee */, interpRatio,
                                                  deltaTime, invDeltaTime);
}

void ForceUnparentLayoutObj(std::int32_t obj);
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat, const float* pos);

// Exact port of directplay (RETAIL MANAGER 0x40265848)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40260338 -- character class offsets
// UPGRADED: mods -- directplay is hookable
// UNRECOVERABLE: the PS2 float-argument slot of `deltaTime`.  The binary reads f12 (lerp
//   factor) and f14 (velocity scale) and never touches f13, so the PS2 prototype has an
//   unused second float slot -- consistent with the uniform motrootdyn handler ABI
//   (a0..a3,t0,f12..f15) that the 0x400B0168 sibling above uses.  Nothing in the
//   disassembly distinguishes "3 floats, #2 unused" from "2 floats, oddly allocated", and
//   the tree contains no call site.  CHOICE: keep the existing 4-argument host shape with
//   deltaTime == f14; tie-breaker is that no call site exists to disagree.
//
//   PS2 register map: a0 = obj, a1 = scaleVec, f12 -> f20 = t, f14 -> f21 = deltaTime.
inline void directplay(uint8_t* obj, const float* scaleVec, float t, float deltaTime) {
    AOM_MOD_HOOK(directplay, obj, scaleVec, t, deltaTime);
    using namespace vu0;

    const int32_t objH = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)));

    ::manager::CharacterClass* const characterObj =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objH)));  // s2
    uint8_t* character = reinterpret_cast<uint8_t*>(characterObj);

    // 0x400B0380/0388/0394 are `lw` -- 4-byte PS2 pointers, not host 8-byte ones.
    // (0x400B0394 is the ForceUnparentLayoutObj jal's delay slot, so all three land first.)
    uint8_t* ptr_13c = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(static_cast<int32_t>(characterObj->layout.quatPtr.addr)));  // s5
    uint8_t* ptr_134 = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(static_cast<int32_t>(characterObj->layout.posPtr.addr)));  // s3
    uint8_t* ptr_138 = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(static_cast<int32_t>(characterObj->layout.prevPosPtr.addr)));  // s6

    ForceUnparentLayoutObj(objH);

    store(ptr_13c, VF00);  // 0x400B0398 sqc2 vf0,0(s5)   -- vf0 = (0,0,0,1)
    store(characterObj->layout.parentLocalQuat,
          VF00);  // 0x400B039C sqc2 vf0,0(s0 = s2+0x60)
    std::memset(characterObj->layout.parentLocalPos, 0,
                16);  // 0x400B03A0 sq zero,0(s4 = s2+0x70)

    // 0x400B03AC-B4  vmul.xyz vf5,vf5,vf6 -- sp16 = *scaleVec * *(s2+0xa0).  The full-width
    // vmul is used because sp16.w is never read (every consumer below is .xyz-masked).
    vec4f sp16 = vmul(load(scaleVec), load(characterObj->layout.invScale));

    // Both arms are vadd.xyz, so the stored w lane stays the BASE's w.
    vec4f sp0 = (characterObj->demoMotionMode == 1) ? vadd_xyz(load(characterObj->demoOrientPos), sp16)
                                                    : vadd_xyz(load(characterObj->layout.basePos), sp16);
    sp0 = vadd_xyz(sp0, load(characterObj->layout.parentLocalPos));  // 0x400B03F8-0404 vadd.xyz with *(s4)

    if (1.0f <= t) {
        store(ptr_134, sp0);  // 0x400B041C/24 lq v0,0(sp) ; sq v0,0(s3)
    } else {
        vec4f vf7 = qmtc2(t);             // 0x400B042C qmtc2 t0,vf7
        vec4f vf8 = vsubbc_x(VF00, vf7);  // 0x400B0438 vsubbc.w.x -> vf8.w = 1 - t
        vec4f acc = vmulabc_x(sp0, vf7);  // 0x400B043C vmulabc.xyzw.x ACC,vf5,vf7
        // 0x400B0440/44 vmaddbc.xyzw.w vf9,vf6,vf8 ; sqc2 vf9,0(s3)
        store(ptr_134, vmaddbc_w(acc, load(ptr_134), vf8));
    }
    *reinterpret_cast<float*>(ptr_134 + 12) = 1.0f;  // 0x400B0458 swc1 f0,12(s3)

    // 0x400B045C-68  vsub.xyzw vf7,vf5,vf6 -- sp32 = *(s3) - *(s6)
    vec4f pos_current = load(ptr_134);
    vec4f diff = vsub(pos_current, load(ptr_138));

    // 0x400B0474/78/7C  vmulbc.xyz.x vf5,vf5,vf6 ; sqc2 vf5,0(v1 = s2+0x30)
    // (.xyz-masked, so the stored w lane is diff.w -- 0x400B0480 then zeroes it.)
    store(characterObj->layout.velocity, vmulbc_xyz_x(diff, qmtc2(deltaTime)));
    reinterpret_cast<int32_t&>(characterObj->layout.velocity[3]) = 0;  // 0x400B0480 sw zero,12(v1)

    // 0x400B0490/049C  lq v0,0(s3) ; sq v0,0(s6) -- the jal's delay slot, so this lands
    // before the callee runs.
    store(ptr_138, pos_current);

    charrootdyn_getRegularColFinderPosition(&characterObj->collisionFinderPos[0], character,
                                            reinterpret_cast<const float*>(ptr_13c),
                                            reinterpret_cast<const float*>(ptr_134));

    // 0x400B04A0-AC  v1 = *(int*)(s2+0x19c); if (v1 != 0) *(int8*)(v1+0x8c) = 1
    const int32_t lc = static_cast<int32_t>(characterObj->layout.geoDynamics.addr);
    if (lc != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(lc))->warped = 1;  // sb v0,140(v1)
    }
}

}  // namespace manager
