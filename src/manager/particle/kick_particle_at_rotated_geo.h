#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::XUnitVector, ::IdentityQuaternion, ::ZeroPoint
#include "../../kernel/kernel_decls.h"             // ::kernel::SetQuaternionByAxisRotateVWithNoRegularize
#include "../../kernel/memory/ps2_memory.h"        // ::kernel::ps2mem::ps2ptr
#include "particle_geo_state_struct.h"
#include <cstdint>

namespace manager {

extern int32_t kickParticle(int32_t particleId, int32_t, int32_t, int32_t,
                            uint32_t* geoState);                                        // 0x40288b30
extern uint32_t KickParticleGetResourceId(int particleHandle);                          // 0x402e1ed0
bool set_generate_particle_flag(uint64_t unreadA0, uint64_t emitterId, int32_t value);  // 0x402b9138

extern void updateParticleGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t, uint8_t*, int32_t, uint8_t*,
                              int32_t, uint32_t,
                              uint32_t);  // 0x40281940

extern void updateParticleDissolveGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t, uint8_t*, int32_t,
                                      uint8_t*, int32_t, uint32_t,
                                      uint32_t);  // 0x40288828

// Exact port of kickParticleAtRotatedGeo (PREVIEW MANAGER 0x402898B0)
// Name invented: not in the binary
// UPGRADED: mods -- kickParticleAtRotatedGeo is hookable
inline int32_t kickParticleAtRotatedGeo(int32_t obj,         // a0 -> s3
                                        int32_t geoState,    // a1 -> s4
                                        int32_t particleId,  // a2 -> s5
                                        int32_t a3  // a3: set by both callers, read by no instruction in this body
) {
    AOM_MOD_HOOK(kickParticleAtRotatedGeo, obj, geoState, particleId, a3);
    // Low-4GB arena: frame goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 160, 0x10);
    uint8_t* const frame = reinterpret_cast<uint8_t*>(s_frame);
    std::memset(frame, 0, sizeof(uint8_t) * 160);
    uint32_t* const state = reinterpret_cast<uint32_t*>(frame);   // sp+0
    float* const quatOut = reinterpret_cast<float*>(frame + 64);  // sp+64
    float* const quatIn = reinterpret_cast<float*>(frame + 80);   // sp+80

    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatIn, static_cast<int16_t>(-32768), ::XUnitVector);

    // 0x400D9908-9938: quaternion product, IdentityQuaternion x quatIn -> quatOut.
    // 0x402898E4/0x402898FC name IdentityQuaternion (decoded 0x40033000, true 0x40032FF0).
    {
        vu0::vec4f vf11 = vu0::load(::IdentityQuaternion);  // lqc2 vf11,0(s1)
        vu0::vec4f vf12 = vu0::load(quatIn);                // lqc2 vf12,0(v0)
        vu0::vec4f vf13 = vu0::quat_mul(vf12, vf11);
        vu0::store(quatOut, vf13);  // sqc2 vf13,0(s0)
    }

    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(state),
                                              static_cast<int32_t>(obj), 0, quatOut, const_cast<float*>(::ZeroPoint));

    int32_t handle = kickParticle(particleId, obj, 0, 0, state);

    // 0x400D996C `lb s1,33(s4)` -- SIGNED byte, and it is read after the call returns.
    int32_t flagByte = ::kernel::ps2mem::ps2ptr<ParticleGeoStateRec>(static_cast<uint32_t>(geoState))->visible;

    if (handle != 0) {
        uint32_t resourceId = KickParticleGetResourceId(handle);  // 0x400D997C
        set_generate_particle_flag(                               // 0x400D998C
            static_cast<uint64_t>(static_cast<uint32_t>(particleId)), static_cast<uint64_t>(resourceId), flagByte);
    }
    return handle;
}

// Exact port of callWithAxisRotatedGeoState (PREVIEW MANAGER 0x40289418)
// Name invented: not in the binary
// UPGRADED: mods -- callWithAxisRotatedGeoState is hookable
inline int32_t callWithAxisRotatedGeoState(int32_t (*callback)(int32_t, int32_t, int32_t, int32_t,
                                                               uint8_t*),  // a0, spilled to sp+96
                                           int32_t callbackArg1,           // a1 -> s8 : callback arg 1
                                           int32_t callbackArg2,           // a2 -> s7 : callback arg 2
                                           int32_t callbackArg3,           // a3 -> s5 : callback arg 3
                                           int32_t callbackArg4,           // t0 -> s6 : callback arg 4
                                           int32_t obj,           // t1 -> s2 : SetGeometryPointerNodePosState a1
                                           int32_t parentNodeId,  // t2 -> s3 : SetGeometryPointerNodePosState a2
                                           int32_t baseQuat,      // t3 -> s1 : quaternion source, `lqc2 vf11,0(s1)`
                                           int32_t pos            // sp+192 -> s4 : SetGeometryPointerNodePosState t0
) {
    AOM_MOD_HOOK(callWithAxisRotatedGeoState, callback, callbackArg1, callbackArg2, callbackArg3, callbackArg4, obj,
                 parentNodeId, baseQuat, pos);
    // Low-4GB arena: the callback hands sp on as a 4-byte word (ExecEff -> GetGeometryPointerQuatPos).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(192, 0x10);
    uint8_t* const frame = reinterpret_cast<uint8_t*>(s_frame);
    uint32_t* const state = reinterpret_cast<uint32_t*>(frame);   // sp+0
    float* const quatOut = reinterpret_cast<float*>(frame + 64);  // sp+64
    float* const quatIn = reinterpret_cast<float*>(frame + 80);   // sp+80

    // 0x40289478: R_MIPS_26 sym_idx=2138 SetQuaternionByAxisRotateVWithNoRegularize (sect=0
    // import -> KERNEL 0x4000F9D8); the pair at 0x4028941C/0x40289438 names XUnitVector.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatIn, static_cast<int16_t>(-32768), ::XUnitVector);

    // 0x400D9484-94B4: the same quaternion product as 0x402898B0, but the left operand comes
    // from argument 8 instead of a relocation, so it stays a PS2 address here.
    {
        vu0::vec4f vf11 = vu0::load(::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(baseQuat)));
        vu0::vec4f vf12 = vu0::load(quatIn);
        vu0::vec4f vf13 = vu0::quat_mul(vf12, vf11);
        vu0::store(quatOut, vf13);
    }

    // 0x402894C8: R_MIPS_26 sym_idx=1555 SetGeometryPointerNodePosState (MANAGER 0x402ACB68).
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(state), obj, parentNodeId,
                                              quatOut, ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(pos)));

    // 0x402894E4 `jalr ra,v1`; the caller at 0x40280FFC passes &kickEffect (0x40288B18, named
    // by the reloc pair at 0x40280FCC/0x40280FDC).  The epilogue leaves v0 alone, and that
    // caller returns it.
    return callback(callbackArg1, callbackArg2, callbackArg3, callbackArg4, reinterpret_cast<uint8_t*>(state));
}

// Exact port of updateParticleGeoAndKick (PREVIEW MANAGER 0x40289520)
// Name invented: not in the binary
// UPGRADED: mods -- updateParticleGeoAndKick is hookable
//   Particle wrapper that calls updateParticleGeo, then TAIL CALLS 0x402898b0.
//   37 instructions.
inline int32_t updateParticleGeoAndKick(int32_t obj,         // a0 -> s2
                                        int32_t lwsObj,      // a1 (saved as v1)
                                        int32_t layoutObj,   // a2
                                        int32_t geoState,    // a3 -> s1
                                        int32_t particleId,  // t0 -> s0
                                        int32_t parent       // t1 -> s3
) {
    AOM_MOD_HOOK(updateParticleGeoAndKick, obj, lwsObj, layoutObj, geoState, particleId, parent);
    uint32_t sp = 0;
    uint32_t v0 = 0, v1 = 0, a0 = 0, a1 = 0, a2 = 0, a3 = 0;
    uint32_t t0 = 0, t1 = 0, t2 = 0;
    uint32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;

    // @0x400d9520: prologue
    sp -= 80;

    // @0x400d9524-56c: parameter shuffling and setup
    v1 = static_cast<uint32_t>(lwsObj);
    s1 = static_cast<uint32_t>(geoState);
    s2 = static_cast<uint32_t>(obj);
    s3 = static_cast<uint32_t>(parent);
    s0 = static_cast<uint32_t>(particleId);

    // @0x400d9540-574: prepare call to updateParticleGeo
    // 0x40289540 R_MIPS_HI16 + 0x40289560 R_MIPS_LO16, sect=1, truetarget=0x40288b30 = kickParticle.
    v0 = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickParticle);
    a0 = 0;
    a1 = s2;
    a2 = v1;
    a3 = static_cast<uint32_t>(layoutObj);
    t0 = 0;
    t1 = s1;
    t2 = s3;
    uint32_t t3 = 0;

    // Stack args for updateParticleGeo (12 params total: 8 reg + 4 stack)
    uint32_t stack0 = s0;
    uint32_t stack8 = 1;
    uint32_t stack16 = v0;
    uint32_t stack24 = 0;

    updateParticleGeo(static_cast<int32_t>(a0), static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                      reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a3)), static_cast<int32_t>(t0),
                      static_cast<int32_t>(t1), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t2)),
                      static_cast<int32_t>(t3), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(stack0)),
                      static_cast<int32_t>(stack8), stack16, stack24);

    // @0x400d958c-5a8: prepare tail call arguments
    a0 = s2;
    a1 = s1;
    a2 = s0;
    a3 = s3;

    sp += 80;
    return kickParticleAtRotatedGeo(static_cast<int32_t>(a0), static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                    static_cast<int32_t>(a3));
}

// Exact port of updateParticleDissolveGeoAndKick (PREVIEW MANAGER 0x402895B8)
// Name invented: not in the binary
// UPGRADED: mods -- updateParticleDissolveGeoAndKick is hookable
//   Particle wrapper that calls updateParticleDissolveGeo, then TAIL CALLS 0x402898b0.
//   Nearly identical to Unit 2, but calls updateParticleDissolveGeo instead.
//   37 instructions.
inline int32_t updateParticleDissolveGeoAndKick(int32_t obj,         // a0 -> s2
                                                int32_t lwsObj,      // a1 (saved as v1)
                                                int32_t layoutObj,   // a2
                                                int32_t geoState,    // a3 -> s1
                                                int32_t particleId,  // t0 -> s0
                                                int32_t parent       // t1 -> s3
) {
    AOM_MOD_HOOK(updateParticleDissolveGeoAndKick, obj, lwsObj, layoutObj, geoState, particleId, parent);
    uint32_t sp = 0;
    uint32_t v0 = 0, v1 = 0, a0 = 0, a1 = 0, a2 = 0, a3 = 0;
    uint32_t t0 = 0, t1 = 0, t2 = 0;
    uint32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;

    // @0x400d95b8: prologue
    sp -= 80;

    // @0x400d95bc-604: parameter shuffling (same pattern as Unit 2)
    v1 = static_cast<uint32_t>(lwsObj);
    s1 = static_cast<uint32_t>(geoState);
    s2 = static_cast<uint32_t>(obj);
    s3 = static_cast<uint32_t>(parent);
    s0 = static_cast<uint32_t>(particleId);

    // @0x400d95d8-60c: prepare call to updateParticleDissolveGeo
    // 0x402895d8 R_MIPS_HI16 + 0x402895f8 R_MIPS_LO16, sect=1, truetarget=0x40288b30 = kickParticle.
    v0 = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickParticle);
    a0 = 0;
    a1 = s2;
    a2 = v1;
    a3 = static_cast<uint32_t>(layoutObj);
    t0 = 0;
    t1 = s1;
    t2 = s3;
    uint32_t t3 = 0;

    // Stack args (12 params total: 8 reg + 4 stack)
    uint32_t stack0 = s0;
    uint32_t stack8 = 1;
    uint32_t stack16 = v0;
    uint32_t stack24 = 0;

    updateParticleDissolveGeo(static_cast<int32_t>(a0), static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                              reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a3)), static_cast<int32_t>(t0),
                              static_cast<int32_t>(t1), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t2)),
                              static_cast<int32_t>(t3), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(stack0)),
                              static_cast<int32_t>(stack8), stack16, stack24);

    // @0x400d9624-644: prepare tail call arguments
    a0 = s2;
    a1 = s1;
    a2 = s0;
    a3 = s3;

    sp += 80;
    return kickParticleAtRotatedGeo(static_cast<int32_t>(a0), static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                    static_cast<int32_t>(a3));
}

}  // namespace manager
