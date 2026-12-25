#pragma once

#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../character/character_class_struct.h"

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
}

namespace manager {

extern int32_t DldSysUndefSymbol;
extern std::uint32_t MotRootDyn_XZ, MotRootDyn_XZFIT, MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB;

// Exact port of computeNode0Base (RETAIL MANAGER 0x4027FCB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402778C0 -- character class offsets
// UPGRADED: mods -- computeNode0Base is hookable
inline void computeNode0Base(::manager::CharacterClass* objPtr, ::manager::CharacterClass* cc, uint8_t* nodeRes) {
    AOM_MOD_HOOK(computeNode0Base, objPtr, cc, nodeRes);
    using namespace vu0;

    alignas(16) float baseQuat[4];
    alignas(16) float worldOfs[4];
    alignas(16) float stabXRot[4];
    alignas(16) float baseZRot[4];
    alignas(16) float localOfs[4];
    alignas(16) float stabZRot[4];
    alignas(16) float rootOfsVec[4];
    alignas(16) float xzZRot[4];
    alignas(16) float quat[4];

    float angleScale;
    float piConst;
    uint32_t w = 0x47000000u;  // 32768.0
    std::memcpy(&angleScale, &w, 4);
    w = 0x40490fdau;  // pi
    std::memcpy(&piConst, &w, 4);

    const float turnUnits = ps2_div(ps2_fmul(objPtr->turnSpeed, angleScale), piConst);
    const float stabXUnits = ps2_div(ps2_fmul(objPtr->stabXAngle, angleScale), piConst);
    const int16_t turnAngle16 = static_cast<int16_t>(ps2_cvt_w_s(turnUnits));
    const int16_t stabXAngle16 = static_cast<int16_t>(ps2_cvt_w_s(stabXUnits));

    std::memset(baseQuat, 0, 16);
    baseQuat[3] = 1.0f;
    std::memcpy(cc->layout.rootPos, ::kernel::ps2mem::ps2ptr<uint8_t>(cc->layout.posPtr.addr), 16);

    uint8_t* const ref = nodeRes + 8;
    const uint32_t packed = *reinterpret_cast<const uint32_t*>(ref);
    const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t entry = (back != 0) ? *reinterpret_cast<const uint32_t*>(ref - back) : 0u;
    uint32_t node = 0;
    if (entry != 0 && entry != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t idx = (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        node = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(entry)->dataAdrs +
               idx * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(entry)->type->recordSize;
    }

    if (node == MotRootDyn_XZ) {
        std::memset(rootOfsVec, 0, 16);
        rootOfsVec[1] = objPtr->motionInterpRootOfs[1];
        std::memcpy(&localOfs[2], &rootOfsVec[2], 8);
        std::memcpy(localOfs, rootOfsVec, 8);
        const uint32_t q13c = cc->layout.quatPtr.addr;
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(xzZRot, static_cast<int16_t>(-turnAngle16), ::ZUnitVector);
        store(cc->layout.rootQuat, quat_mul(load(xzZRot), load(::kernel::ps2mem::ps2ptr<uint8_t>(q13c))));

        store(worldOfs, quat_matrix_mul(load(cc->layout.rootQuat), load(localOfs)));
        cc->layout.rootPos[0] = ps2_fadd(cc->layout.rootPos[0], worldOfs[0]);
        cc->layout.rootPos[2] = ps2_fadd(cc->layout.rootPos[2], worldOfs[2]);
        cc->layout.rootPos[1] = ps2_fsub(cc->layout.rootPos[1], ps2_fsub(objPtr->motionInterpRootOfs[1], worldOfs[1]));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, static_cast<int16_t>(-turnAngle16), ::ZUnitVector);
        store(baseQuat, quat_mul(load(quat), load(baseQuat)));
        return;
    }
    if (node == MotRootDyn_XZFIT)
        return;
    if (node == MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB) {
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stabXRot, static_cast<int16_t>(-stabXAngle16),
                                                             ::XUnitVector);
        store(baseQuat, quat_mul(load(stabXRot), load(baseQuat)));
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(stabZRot, static_cast<int16_t>(-turnAngle16),
                                                             ::ZUnitVector);
        store(baseQuat, quat_mul(load(stabZRot), load(baseQuat)));
        store(cc->layout.rootQuat,
              quat_mul(load(baseQuat), load(::kernel::ps2mem::ps2ptr<uint8_t>(cc->layout.quatPtr.addr))));
        return;
    }
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(baseZRot, static_cast<int16_t>(-turnAngle16), ::ZUnitVector);
    store(baseQuat, quat_mul(load(baseZRot), load(baseQuat)));
    std::memcpy(cc->layout.rootQuat, ::kernel::ps2mem::ps2ptr<uint8_t>(cc->layout.quatPtr.addr), 16);
}

}  // namespace manager
