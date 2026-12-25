#pragma once

#include <cstdint>

namespace manager {

inline void motionBlendWeightUpdate(uint8_t* outResult, uint8_t* neckWork, uint8_t* targetPos, uint8_t* a3_param4,
                                    float delta);  // MANAGER 0x4023B430

// Exact port of doit_neck_turn (PREVIEW MANAGER 0x4023B868).
// UPGRADED: mods -- doit_neck_turn is hookable
// UNRECOVERABLE: f12delta's POSITION in the parameter list.  Its EXISTENCE is derived, not
//   chosen -- motionBlendWeightUpdate reads f12 at 0x4008B480 before writing it, and nothing in this
//   function's extent touches f12, so the value can only have come from this function's own
//   caller.  But GPR and FP arguments come from independent PS2 EABI pools, so where it sat
//   among a0..a3 in the source is not recoverable; last is the choice, and there is no caller
//   anywhere in preview MANAGER or GAMECORE to constrain it.
inline void doit_neck_turn(int32_t* neckWork, const int32_t* target1, const int32_t* target2, const uint32_t* resource,
                           float f12delta) {
    AOM_MOD_HOOK(doit_neck_turn, neckWork, target1, target2, resource, f12delta);
    extern int DldSysUndefSymbol;

    if (neckWork[0xc] == 0)
        return;  // 4008b878
    // Low-4GB arena: targetPos goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_targetPos = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const targetPos = reinterpret_cast<float*>(s_targetPos);
    if (neckWork[0xd] == 0) {  // 4008b888
        std::memcpy(targetPos, target1, 16);
    } else {
        std::memcpy(targetPos, target2, 16);
    }
    // Resolve resource
    uint32_t val = *resource, br = val & ::kernel::ps2mem::kBackRefOffsetMask;  // 4008b898-4008b8a4
    int32_t container = br ? *reinterpret_cast<int32_t*>(reinterpret_cast<uintptr_t>(resource) - br) : 0;
    int32_t resolved = 0;
    if (container != 0 && container != DldSysUndefSymbol) {  // 4008b8bc / 4008b8c8
        resolved =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))
                                     ->dataAdrs);  // 4008b8d4
    }
    // Low-4GB arena: result goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_result = ::kernel::ps2mem::createPartition(sizeof(int32_t) * 4, 0x10);
    int32_t* const result = reinterpret_cast<int32_t*>(s_result);
    motionBlendWeightUpdate(reinterpret_cast<uint8_t*>(result),  // 4008b8e4
                            reinterpret_cast<uint8_t*>(neckWork), reinterpret_cast<uint8_t*>(targetPos),
                            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(resolved))),
                            f12delta);
    std::memcpy(&neckWork[8], result, 16);         // 4008b8f8
    if (neckWork[0xd] != 0 && neckWork[0] == 0) {  // 4008b8f4 / 4008b900
        neckWork[0xc] = 0;                         // 4008b904
    }
}

}  // namespace manager
