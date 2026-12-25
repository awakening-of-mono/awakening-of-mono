#pragma once

#include <cstdint>
#include <cstring>

#include "../../kernel/math/ios_math_constants.h"
#include "neck_turn_work_struct.h"

namespace manager {

// Exact port of begin_neck_turn (PREVIEW MANAGER 0x4023b808):
// UPGRADED: mods -- begin_neck_turn is hookable
inline void begin_neck_turn(int32_t* neckWork, const float* identityQuat) {
    AOM_MOD_HOOK(begin_neck_turn, neckWork, identityQuat);
    if (neckWork[0xc] == 0) {
        neckWork[0] = 0;
        std::memcpy(&neckWork[4], identityQuat, 16);
        std::memcpy(&neckWork[8], identityQuat, 16);
        neckWork[0xc] = 1;
    }
    neckWork[0xd] = 0;
}

// Exact port of is_doit_neck_turn_need (PREVIEW MANAGER 0x4023b860):
// UPGRADED: mods -- is_doit_neck_turn_need is hookable
inline int32_t is_doit_neck_turn_need(const int32_t* work) {
    AOM_MOD_HOOK(is_doit_neck_turn_need, work);
    return reinterpret_cast<const NeckTurnWork*>(work)->active;
}

// Exact port of request_end_neck_turn (PREVIEW MANAGER 0x4023b840):
// UPGRADED: mods -- request_end_neck_turn is hookable
inline void request_end_neck_turn(int neckTurnPtr) {
    AOM_MOD_HOOK(request_end_neck_turn, neckTurnPtr);
    if (::kernel::ps2mem::ps2ptr<::manager::NeckTurnWork>(static_cast<std::uint32_t>(neckTurnPtr))->active != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::NeckTurnWork>(static_cast<std::uint32_t>(neckTurnPtr))->endRequested = 1;
    } else {
        ::kernel::ps2mem::ps2ptr<::manager::NeckTurnWork>(static_cast<std::uint32_t>(neckTurnPtr))->endRequested = 0;
    }
}

// Exact port of constructor_neck_turn (RETAIL MANAGER 0x4023F820)
// UPGRADED: mods -- constructor_neck_turn is hookable
inline void constructor_neck_turn(int32_t* ctrl) {
    AOM_MOD_HOOK(constructor_neck_turn, ctrl);
    ctrl[0] = 0;
    std::memcpy(&ctrl[4], ::ZeroVector, 16);
    std::memcpy(&ctrl[8], ::ZeroVector, 16);
    ctrl[0xd] = 0;
    ctrl[0xc] = 0;
}

}  // namespace manager
