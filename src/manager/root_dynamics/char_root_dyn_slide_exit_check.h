#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2low/ps2lowp: sub-64KB main-RAM shadow
#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_struct.h"

namespace manager {

// The 13 this header DEFINES (sole definer; not in link_globals.cpp):
std::uint32_t MotRootDyn_FREEFALL = 0;            // sym_idx=1962 (0x4025a0dc HI16 — verified)
std::uint32_t MotRootDyn_FREEFALL_FORCESTOP = 0;  // sym_idx=2520 (0x4025a154 HI16 — verified)
std::uint32_t MotRootDyn_DIRECTPLAY = 0;          // sym_idx=2590
std::uint32_t MotRootDyn_XZ = 0;                  // sym_idx=287  (0x4025a388 HI16 — verified)
std::uint32_t MotRootDyn_XZFIT = 0;               // sym_idx=2165
std::uint32_t MotRootDyn_FALL_WITH_MOTION = 0;    // sym_idx=1703
std::uint32_t MotRootDyn_EDGEPOINT = 0;           // sym_idx=480  (0x4025a4ec LO16 — verified)
std::uint32_t MotRootDyn_PARENTPOINTXZFIT = 0;    // sym_idx=1139
std::uint32_t MotRootDyn_EDGEXZ = 0;              // sym_idx=2474
std::uint32_t MotRootDyn_CHAINHANG = 0;           // sym_idx=1534
std::uint32_t MotRootDyn_CHARNODE_PARENT = 0;     // sym_idx=1971
std::uint32_t MotRootDyn_PENDULUM = 0;            // sym_idx=2389
std::uint32_t MotRootDyn_SWIM = 0;                // sym_idx=1483
std::uint32_t MotRootDyn_MODECHANGE = 0;          // sym_idx=953  (startMotionTransition 0x402523e4 HI16 — verified)

// The 3 NOROOTDYNAMICS_* are DEFINED in link_globals.cpp (sym_idx 1919/2420/1870,
// sect=0). DECLARE only here (extern) — defining them here would ODR-collide.
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;  // sym_idx=1919 (link_globals.cpp)
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_VEL;         // sym_idx=2420 (link_globals.cpp)
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;    // sym_idx=1870 (link_globals.cpp)

}  // namespace manager

namespace manager {
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);  // 0x402abfa0
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);    // 0x402abc88
}  // namespace manager
namespace manager {
bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);  // CheckLegalCollisionGP 0x402ACC60
inline std::int32_t GetCollisionDBCurrentPointOnLastPlane(float* outPoint, const std::int32_t* collisionDB,
                                                          const float* currentPoint);  // 0x4029FEA8
}

// The shipped body is gated identically to the GetCharaRootDynamics body in
// get_chara_root_dynamics_subtree.h: odr-using the deep collision closure is reserved
// for the leg that proves it in-TU-linkable (Rule 5).

namespace manager {

// Exact port of charRootDynSlideExitCheck (RETAIL MANAGER 0x40258DC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40254208 -- character class offsets; the length goes to +0xA20
// UPGRADED: mods -- charRootDynSlideExitCheck is hookable
inline void charRootDynSlideExitCheck(std::int32_t cc, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(charRootDynSlideExitCheck, cc, deltaTime, invDeltaTime);
    ::manager::CharacterClass* const ccObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const float f20 = deltaTime;      // mov.s f20,f12
    const float s5sc = invDeltaTime;  // mfc1 s5,f13 (broadcast scalar)
    const std::int32_t rotDeltaAddr =
        cc + static_cast<int>(offsetof(::manager::CharacterClass, parentGeometryRotDelta));
    const std::int32_t geoPtrAddr =
        cc + offsetof(::manager::CharacterClass, layout.geometryPointer);  // addiu s4,s2,192
    const bool active = (ccObj->layout.hasGeometryPointer != 0);           // lw v0,292(s2)

    static const std::uintptr_t s_rdScratch = ::kernel::ps2mem::createPartition(0x30, 0x10);
    std::uint8_t* sp = reinterpret_cast<std::uint8_t*>(s_rdScratch);
    std::uint8_t* gpPos = reinterpret_cast<std::uint8_t*>(s_rdScratch + 0x10);
    std::uint8_t* planePoint = reinterpret_cast<std::uint8_t*>(s_rdScratch + 0x20);

    ::manager::GeoDynamics* geoDyn;
    if (active) {
        GetGeometryPointerQuaternion(
            reinterpret_cast<float*>(sp),
            ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoPtrAddr)));  // jal 0x402abfa0
        // vf11 = *(cc+p_9F0); vf5.x = vf0.x-vf0.w = -1; vmulbc.xyz.x -> negate xyz, keep w (CONJUGATE)
        vec4f q11 = load(ccObj->parentGeometryQuat);
        q11.x = -q11.x;
        q11.y = -q11.y;
        q11.z = -q11.z;
        // 0x400a426c/70: vf11 = *(sp), vf12 = conj(cc+p_9F0); the block computes vf12 (x) vf11.
        vec4f r = quat_mul(q11, load(sp));
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rotDeltaAddr)), vmulq(r, vrsqrt(1.0f, dot4(r, r))));
        geoDyn = ccObj->layout.geoDynamics.get();  // lw s1,412(s2)
    } else {
        store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rotDeltaAddr)), VF00);  // sqc2 vf0,0(s0)
        geoDyn = ccObj->layout.geoDynamics.get();                                     // lw s1,412(s2)
    }

    if (active) {
        float* const lastGroundVel = geoDyn->lastGroundVelocity;  // addiu s3,s1,16
        // CheckLegalCollisionGP result decides v0src; GetGeometryPointerPosition + the
        // *(s3)=*(s1) copy are UNCONDITIONAL in the binary (call @0x400a42f8 precedes the
        // beq @0x400a4304; the sq is that branch's delay slot @0x400a4308).
        const bool legal = ::manager::CheckLegalCollisionGP(
            ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoPtrAddr)));  // jal 0x002acc60
        GetGeometryPointerPosition(
            reinterpret_cast<float*>(gpPos),
            ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoPtrAddr)));  // jal 0x002abc88 (ALWAYS)
        std::memcpy(lastGroundVel, geoDyn->groundVelocity, 16);                           // sq v0,0(s3) (ALWAYS)
        std::int32_t v0src;
        if (legal != 0) {
            GetCollisionDBCurrentPointOnLastPlane(
                reinterpret_cast<float*>(planePoint),
                reinterpret_cast<const std::int32_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(geoPtrAddr))),
                reinterpret_cast<const float*>(gpPos));                                       // jal 0x0029fea8
            v0src = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(planePoint));  // v0 = sp+0x30
        } else {
            v0src = static_cast<std::int32_t>(ccObj->layout.geoDynamics.addr) + 0x20;  // v0 = *(cc+0x19c)+0x20
        }
        // *(s1) = *(v1=gpPos) - *(v0=v0src) ; then *(s1).xyz *= s5.x  (w kept)
        store(geoDyn->groundVelocity, vsub(load(gpPos), load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                                                            v0src)))));  // vf5=*(gpPos); vf6=*(v0src); vsub.xyzw
        store(geoDyn->groundVelocity, vmulbc_xyz_x(load(geoDyn->groundVelocity),
                                                   qmtc2(s5sc)));  // qmtc2 s5; vmulbc.xyz.x (keep w)

        constexpr float kBlendLimit = 0x1.11111p-5f;  // 0x3D088888 (0x40254354), kept in f1
        if (f20 < kBlendLimit) {                      // c.olt.s f20,f1 ; bc1f skips when >=
            vec4f sc = qmtc2(f20 * 32.0f);            // f0=f20*32.0 (0x41f0); qmtc2 t0
            vec4f acc = vmulabc_x(load(geoDyn->groundVelocity),
                                  sc);  // vmulabc.xyzw.x ACC,vf5,vf7
            store(geoDyn->groundVelocity,
                  vmaddbc_w(acc, load(lastGroundVel), vsubbc_x(VF00, sc)));  // vsubbc.w.x; vmaddbc.w
        }

        ::manager::GeoDynamics* pp = ccObj->layout.geoDynamics.get();  // lw a0,412(s2)
        if (pp->lastHasGeometryPointer != 0) {                         // lb v0,142(a0)
            const float blendRate = f20 * 32.0f;                       // 0x41f0 = 32.0
            std::uint8_t slideDelta[16];
            // sp+0x40 = (*(s1) - *(s3)) ; then .xyz *= s5.x (w kept)
            store(slideDelta, vmulbc_xyz_x(vsub(load(geoDyn->groundVelocity), load(lastGroundVel)), qmtc2(s5sc)));
            if (kBlendLimit < f20) {  // c.olt.s f1,f20 ; bc1f
                ::manager::GeoDynamics* pp2 = ccObj->layout.geoDynamics.get();
                std::memcpy(pp2->groundVelocityDelta, slideDelta, 16);  // sq v0,48(v1)
            } else {
                float* pp2 = ccObj->layout.geoDynamics->groundVelocityDelta;
                vec4f scf = qmtc2(blendRate);
                vec4f accf = vmulabc_x(load(slideDelta), scf);
                store(pp2, vmaddbc_w(accf, load(pp2), vsubbc_x(VF00, scf)));
            }
            // angle accumulator *(pp+0x88)
            vec4f a = load(slideDelta), b = load(geoDyn->groundVelocity), c = load(lastGroundVel);
            float la = dot3(a, a);                                     // vf7.w = sum of sq (vsqrt->f3)
            float lb = dot3(b, b);                                     // |*(s1)|.xyz^2 (f1)
            float lc = dot3(c, c);                                     // |*(s3)|.xyz^2 (f0)
            float deltaLen = vsqrt(la);                                // 0x40254430 vsqrt Q,vf7w
            float signedDeltaLen = (lc <= lb) ? deltaLen : -deltaLen;  // c.ole.s f0,f1 ; mov/neg
            ::manager::GeoDynamics* pp3 = ccObj->layout.geoDynamics.get();
            if (kBlendLimit < f20) {  // 0x40254480 c.olt.s f0(0x3D088888),f20 ; bc1t -> plain
                pp3->groundVelocityDeltaLen = signedDeltaLen;
            } else {
                float prev = pp3->groundVelocityDeltaLen;
                pp3->groundVelocityDeltaLen =
                    ps2_fadd(ps2_fmul(signedDeltaLen, blendRate),
                             ps2_fmul(prev, ps2_fsub(1.0f, blendRate)));  // mul.s, sub.s, mul.s, add.s
            }
        } else {
            std::memcpy(pp->groundVelocityDelta, ::ZeroVector,
                        16);                    // lq v1,0(0x33040); sq v1,48(a0)
            pp->groundVelocityDeltaLen = 0.0f;  // sw zero,136(v0)
        }
        ::manager::GeoDynamics* pp4 = ccObj->layout.geoDynamics.get();
        pp4->lastHasGeometryPointer =  // sb v0,142(v1)
            static_cast<std::int8_t>(reinterpret_cast<const std::uint8_t&>(ccObj->layout.hasGeometryPointer));
    } else {
        // not active (0x400a44f0..0x400a452c)
        std::memcpy(geoDyn->groundVelocity, ccObj->layout.velocity,
                    16);  // lq v0,48(s2); sq v0,0(s1)
        ::manager::GeoDynamics* pp = ccObj->layout.geoDynamics.get();
        std::memcpy(pp->lastGroundVelocity, ccObj->layout.velocity,
                    16);  // sq v0,16(v1)
        ::manager::GeoDynamics* pp2 = ccObj->layout.geoDynamics.get();
        pp2->lastHasGeometryPointer =  // sb v0,142(a0)
            static_cast<std::int8_t>(reinterpret_cast<const std::uint8_t&>(ccObj->layout.hasGeometryPointer));
        ::manager::GeoDynamics* pp3 = ccObj->layout.geoDynamics.get();
        std::memcpy(pp3->groundVelocityDelta, ::ZeroVector,
                    16);  // lq v1,0(0x33040); sq v1,48(v0)
        ::manager::GeoDynamics* pp4 = ccObj->layout.geoDynamics.get();
        pp4->groundVelocityDeltaLen = 0.0f;  // sw zero,136(a0)
    }

    // final length write *(cc+p_A10)
    if (active) {
        ::manager::GeoDynamics* pp = ccObj->layout.geoDynamics.get();
        vec4f d = vsub(load(ccObj->layout.velocity),
                       load(pp->groundVelocity));  // vf5=*(cc+0x30); vf6=*(*(cc+0x19c)); vsub.xyz
        ccObj->relativeSpeed =                     // 40259138 swc1 f0,2592(s2)
            vsqrt(dot3(d, d));
    } else {
        vec4f v = load(ccObj->layout.velocity);  // lqc2 vf7,0(v1=s2+48)
        ccObj->relativeSpeed = vsqrt(dot3(v, v));
    }
}

}  // namespace manager
