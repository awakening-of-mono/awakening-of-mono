#pragma once
#include "../math/geom_vu0_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace render {
void disphalfarc(const float* colorPtr, float angle, float radius);
}  // namespace render
namespace manager {
extern std::uint32_t MotRootDyn_PENDULUM;
}  // namespace manager

namespace manager {
extern std::uint32_t MotRootDyn_PENDULUM;
}  // namespace manager

namespace gamecore {

// Forward declarations for unported dependencies

// Exact port of pendulum_test (PREVIEW GAMECORE 0x40136638):
extern "C" void pendulum_test(uint8_t* structPtr);

// Exact port of pendulum_test (RETAIL GAMECORE 0x40191E20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40136638 -- character class offsets
// UPGRADED: mods -- pendulum_test is hookable
inline void pendulum_test(uint8_t* structPtr) {
    AOM_MOD_HOOK(pendulum_test, structPtr);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using detail_vu0::vuAdd;
    using detail_vu0::vuSub;

    alignas(16) float zAxis[4];  // the quaternion's z axis
    alignas(16) float pendulumDir[4];
    alignas(16) float diffQuat[4];  // differential quaternion

    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(structPtr)));
    if (static_cast<const uint32_t>(cc->motRootDyn) != ::manager::MotRootDyn_PENDULUM)  // 40136664
        return;

    {  // 40136670..401366a8
        const vec4f q = load(ps2ptr<uint8_t>(cc->layout.quatPtr.addr));
        const vec4f sq = vmul(q, q);
        vec4f r = vmr32(q);
        const vec4f p1 = vmul(r, q);
        r = vmr32(r);
        const vec4f p2 = vmul(r, q);
        vec4f axis = r;
        axis.z = vuSub(VF00.z, sq.x);
        axis.z = vuSub(axis.z, sq.y);
        axis.y = vuAdd(p1.y, p1.w);
        axis.x = vuSub(p2.x, p2.y);
        axis.w = vuSub(VF00.w, VF00.w);
        axis = vmulbc_xyz_w(axis, vec4f{0.0f, 0.0f, 0.0f, vuAdd(VF00.w, VF00.w)});
        axis.z = vuAdd(axis.z, VF00.w);
        store(zAxis, axis);
    }
    {  // 401366ac..401366e8
        const vec4f a = load(cc->pendulumWork.tip);
        const vec4f b = load(cc->pendulumWork.mid);
        const vec4f d = {vuSub(a.x, b.x), vuSub(a.y, b.y), vuSub(a.z, b.z), a.w};
        store(pendulumDir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
    }
    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, pendulumDir, zAxis, ::YUnitVector);  // 401366fc

    const ::manager::MotIkCtrlWork* const ikWork = reinterpret_cast<const ::manager::MotIkCtrlWork*>(structPtr);
    uint8_t* const bone = ps2ptr<uint8_t>(ikWork->localQuats) + (static_cast<uint32_t>(ikWork->nodeIndex) << 4);
    store(bone, quat_mul(load(bone), load(diffQuat)));  // 40136734
}

extern "C" void setupObjectRenderTransform(uint8_t* objPtr, uint8_t* param);

// Exact port of setupObjectRenderTransform (RETAIL GAMECORE 0x40102D88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40102CF8 -- no GetGlDebugSw gate; degrees become radians by one multiply by pi/180; character class offsets
// UPGRADED: mods -- setupObjectRenderTransform is hookable
inline void setupObjectRenderTransform(uint8_t* objPtrRaw, uint8_t* param) {
    AOM_MOD_HOOK(setupObjectRenderTransform, objPtrRaw, param);
    ::manager::CharacterClass* const objPtr = reinterpret_cast<::manager::CharacterClass*>(objPtrRaw);
    using namespace vu0;

    // 0x40102db8/0x40102dbc: objPtr+0x13c and objPtr+0x134 are 4-byte PS2 POINTER FIELDS (`lw`,
    // then `lqc2` through the loaded value) -- one level of indirection the old body skipped.
    const uint32_t quatFieldRaw = objPtr->layout.quatPtr.addr;
    const uint32_t posFieldRaw = objPtr->layout.posPtr.addr;
    const void* quatAddr = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(quatFieldRaw));
    const void* posAddr = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posFieldRaw));

    vec4f r0, r1, r2;
    quat_matrix_rows(load(quatAddr), r0, r1, r2);
    alignas(16) float matrixBuf[16];
    store(matrixBuf + 0, r0);
    store(matrixBuf + 4, r1);
    store(matrixBuf + 8, r2);
    vec4f row3 = load(posAddr);
    row3.w = 1.0f;
    store(matrixBuf + 12, row3);

    ::glLoadMatrixf(matrixBuf);

    glEnable(3);
    glEnable(7);
    glDisable(8);

    // 0x40102e58: renderState = *(objPtr+0x1c0) -- also a pointer field (this part of the old
    // body was already correct).
    const uint32_t renderStateRaw = objPtr->animation.curAnimation.addr;
    if (renderStateRaw == 0) {
        return;
    }
    const uint8_t* renderState = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(renderStateRaw));

    // 0x40102e64/68: int->float, `cvt.s.w`.
    const float angleDeg =
        static_cast<float>(reinterpret_cast<const ::manager::MotionKind*>(renderState)->rotationLimit);
    const float baseAngle = objPtr->rotationLimit;    // 0x40103044, direct
    const float baseScale = objPtr->collisionRadius;  // 0x40102f1c, direct

    constexpr float kPi = 0x1.921fb4p+1f;        // 0x40490FDA -- same truncated PI as disphalfarc's own kPi
    constexpr float k2Pi = 0x1.921fb4p+2f;       // 0x40C90FDA = 2*kPi
    constexpr float kDegToRad = 0x1.1DF46Ap-6f;  // 0x3C8EFA35

    // 0x4022E6A0/B0/C0/D0: four 16-byte GAMECORE .rodata constants, read directly out of
    // GAMECORE.XFF -- every component in [0,1], an RGBA color (disphalfarc's real
    // `colorPtr` param), not the fabricated "globalQuat" the old body invented.
    alignas(16) static constexpr float kColor0[4] = {0x1.999998p-4f, 0x1.333332p-2f, 0x1.999998p-3f, 0x1.999998p-4f};
    alignas(16) static constexpr float kColor1[4] = {0x1.999998p-4f, 0x1.333332p-1f, 0x1.999998p-3f, 0x1.333332p-2f};
    alignas(16) static constexpr float kColor2[4] = {0x1.999998p-4f, 0x1.333332p-2f, 0.5f, 0x1.999998p-2f};
    alignas(16) static constexpr float kColor3[4] = {0x1.999998p-4f, 0x1.999998p-3f, 0x1.333332p-2f, 0x1.333332p-1f};

    // Group 1 (0x40102e6c..0x40102f48): converts ONLY when angleDeg >= 0.0f; when angleDeg < 0.0f
    // the binary uses kPi outright.
    {
        const float pre = (angleDeg >= 0.0f) ? ps2_fmul(angleDeg, kDegToRad) : kPi;
        const float angle = ((pre <= -kPi) ? -kPi : ((pre >= kPi) ? kPi : pre));
        render::disphalfarc(kColor0, angle, baseScale);
        render::disphalfarc(kColor0, -angle, baseScale);
    }

    // Group 2 (0x40102f4c..0x40103040): same shape, additionally divided by 30.0f.
    {
        const float pre = (angleDeg >= 0.0f) ? ps2_div(ps2_fmul(angleDeg, kDegToRad), 30.0f) : kPi;
        const float angle = ((pre <= -kPi) ? -kPi : ((pre >= kPi) ? kPi : pre));
        render::disphalfarc(kColor1, angle, baseScale);
        render::disphalfarc(kColor1, -angle, baseScale);
    }

    // Group 3 (0x40103044..0x40103108): UNCONDITIONAL negate-and-convert (no branch/default this
    // time), clamped to +-2*kPi, ONE call only (not a +/- pair).
    {
        const float pre = -ps2_fmul(baseAngle, kDegToRad);
        const float angle = ((pre <= -k2Pi) ? -k2Pi : ((pre >= k2Pi) ? k2Pi : pre));
        render::disphalfarc(kColor2, angle, ps2_fmul(baseScale, 0x1.666666p-1f));
    }

    // Group 4 (0x4010310c..0x401031e0): same as group 3, additionally divided by 30.0f.
    {
        const float pre = ps2_div(-ps2_fmul(baseAngle, kDegToRad), 30.0f);
        const float angle = ((pre <= -k2Pi) ? -k2Pi : ((pre >= k2Pi) ? k2Pi : pre));
        render::disphalfarc(kColor3, angle, ps2_fmul(baseScale, 0x1.666666p-1f));
    }

    uint8_t* const ctx = param;
    if (angleDeg < 0.0f) {
        kprintfContextCentering(
            ctx, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strRotLimitInfinite)));
        return;
    }
    const double angleDegD = static_cast<double>(angleDeg);    // 0x40103210 jal fptodp
    const double baseAngleD = static_cast<double>(baseAngle);  // 0x40103220 jal fptodp
    kprintfContextCentering(
        ctx, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strRotLimitFmt)),
        angleDegD, baseAngleD);
}
}  // namespace gamecore
