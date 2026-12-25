#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::YUnitVector {0,1,0,0} / ::IdentityQuaternion
#include "../../../kernel/memory/ps2_memory.h"
#include "../../motion/move_ctrl_work_struct.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace manager {
extern std::uint32_t MotRootDyn_NOROOTDYNAMICS_POS_FREE;
}

inline float getValueInterp(float fromValue, float toValue, float total,
                            float current);  // gamecore/math/value_interp.h

// Exact port of wormCtrlWorkIntegrate (RETAIL GAMECORE 0x40211948)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F2220 -- the worm work and tmp work offsets, the orientation blend
// before the forward step, and a height ease toward work+0xC0 for move type 4
// UPGRADED: mods -- wormCtrlWorkIntegrate is hookable
inline void wormCtrlWorkIntegrate(std::uint8_t* work) {
    AOM_MOD_HOOK(wormCtrlWorkIntegrate, work);
    using namespace vu0;

    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(work);  // s0
    auto word = [](const std::uint8_t* p, int off) { return *reinterpret_cast<const std::uint32_t*>(p + off); };
    auto fld = [](std::uint8_t* p, int off) -> float& { return *reinterpret_cast<float*>(p + off); };
    ::gamecore::WormCtrlWork* const ctrlWork = tmp->wormCtrlWork.get();
    // gcGlobalVar+0x190, re-read at every use as the binary does
    const float* const gcDelta = &gcGlobal()->animeDelta;
    auto chara = [&] { return tmp->base.characterClass.get(); };
    auto layout = [&] { return reinterpret_cast<std::uint8_t*>(tmp->base.layoutClass.get()); };
    auto rootFree = [&] { return ::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE == chara()->curMotionRootDyn; };

    float f2;
    const std::uint32_t state = chara()->controlMode;
    if (state != ctrlWork->groundCheckMode0 && state != ctrlWork->groundCheckMode1) {
        f2 = ctrlWork->moveSpeed;
    } else if (ctrlWork->onFlatGround != 0) {
        const float underFriction = ctrlWork->underFrictionCoff;
        if (0.0f <= underFriction) {
            ctrlWork->moveAccel = 0.0f;
            f2 = 0.0f;
            ctrlWork->moveSpeed = 0.0f;
        } else {
            f2 = ctrlWork->moveSpeed;
            if (0.0f < f2)
                ctrlWork->moveAccel = ps2_fadd(ctrlWork->moveAccel, ps2_fmul(underFriction, *gcDelta));
        }
    } else {
        if (tmp->grounded != 0) {
            const float speed = ctrlWork->moveSpeed;
            f2 = ctrlWork->groundFrictionCoff;
            if (0.0f < speed && f2 < 0.0f)
                ctrlWork->moveAccel = ps2_fadd(ctrlWork->moveAccel, ps2_fmul(f2, *gcDelta));
        } else {
            const float limit = ctrlWork->maxFallSpeed;
            const float curFallSpeed = ctrlWork->fallSpeed;
            f2 = ctrlWork->groundFrictionCoff;
            if (curFallSpeed < limit)
                ctrlWork->fallSpeed = ps2_fadd(curFallSpeed, ps2_fmul(std::fabs(ctrlWork->fallGravCoff), *gcDelta));
        }
        if (0.0f <= f2) {
            ctrlWork->moveSpeed = 0.0f;
            ctrlWork->moveAccel = 0.0f;
        }
        if (rootFree()) {
            // the vertical rate by hand, along the KERNEL Y unit vector
            alignas(16) float step[4];
            store(step, vmulbc_x(load(::YUnitVector), qmtc2(ps2_fmul(-ctrlWork->fallSpeed, *gcDelta))));
            std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308));
            store(pos, vadd_xyz(load(pos), load(step)));
        }
        f2 = ctrlWork->moveSpeed;
    }

    {
        const float accel = ctrlWork->moveAccel;
        const float speed = ps2_fadd(f2, ps2_fmul(accel, *gcDelta));
        ctrlWork->moveSpeed = speed;
        if (speed <= 0.0f) {
            ctrlWork->moveSpeed = 0.0f;
            if (accel < 0.0f)
                ctrlWork->moveAccel = 0.0f;
        }
    }

    if (!rootFree())
        return;

    alignas(16) float deltaQuat[4];
    alignas(16) float identityQuat[4];
    alignas(16) float moveStep[4];
    const float dt = *gcDelta;
    std::memcpy(identityQuat, ::IdentityQuaternion, 16);
    const float* const target = ctrlWork->rotRateQuat;
    {
        vec4f d = vmul(load(target), load(identityQuat));
        d.x = vaddbc_y(d, d).x;
        d.x = vaddbc_z(d, d).x;
        d.x = vaddbc_w(d, d).x;
        std::int32_t bits;
        std::memcpy(&bits, &d.x, 4);  // swc1 / lw: the sign test is on the word
        if (bits < 0)
            store(identityQuat, vmulbc_x(load(identityQuat), qmtc2(-1.0f)));
    }
    {
        const vec4f vf7 = qmtc2(dt);
        vec4f vf8 = {0.0f, 0.0f, 0.0f, 0.0f};
        vf8.w = vsubbc_x(VF00, vf7).w;
        store(deltaQuat, vmaddbc_w(vmulabc_x(load(target), vf7), load(identityQuat), vf8));
        vec4f n = vmul(load(deltaQuat), load(deltaQuat));
        n.x = vaddbc_y(n, n).x;
        n.x = vaddbc_z(n, n).x;
        n.x = vaddbc_w(n, n).x;
        store(deltaQuat, vmulq(load(deltaQuat), vrsqrt(1.0f, n.x)));
    }
    {
        std::uint8_t* const orient = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 316));
        store(orient, quat_mul(load(deltaQuat), load(orient)));
    }
    {
        std::uint8_t* const orient = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 316));
        const vec4f q = load(orient);
        vec4f n = vmul(q, q);
        n.x = vaddbc_y(n, n).x;
        n.x = vaddbc_z(n, n).x;
        n.x = vaddbc_w(n, n).x;
        store(orient, vmulq(q, vrsqrt(1.0f, n.x)));
    }

    std::uint8_t* const pos0 = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308));
    const float oldY = fld(pos0, 4);  // 40211c58 f12, still live at the getValueInterp call
    {
        // the local +Z axis of the new orientation
        store(moveStep, quat_axis_z(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 316)))));
        store(moveStep, vmulbc_xyz_x(load(moveStep), qmtc2(ps2_fmul(ctrlWork->moveSpeed, *gcDelta))));
        std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308));
        store(pos, vadd_xyz(load(pos), load(moveStep)));
    }
    std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308));
    fld(pos, 12) = 1.0f;

    if (ctrlWork->offsetMode != ::gamecore::kWormOffsetHeightLock)
        return;
    // 0x3E32B8C2 = 10 degrees
    if (std::fabs(tmp->forwardPitch) < 0x1.657184p-3f &&
        std::fabs(ps2_fsub(fld(::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308)), 4),
                           ctrlWork->offsetParamC0)) < 2.0f)
        ctrlWork->offsetHeightLock = 1;
    if (ctrlWork->offsetHeightLock != 0)
        fld(::kernel::ps2mem::ps2ptr<std::uint8_t>(word(layout(), 308)), 4) =
            getValueInterp(oldY, ctrlWork->offsetParamC0, 5.0f, *gcDelta);
}
