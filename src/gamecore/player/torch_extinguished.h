#pragma once

#include <cstdint>
#include <cstring>
#include "../script/character_work_struct.h"

namespace manager {
void ExchangeLWQuaternion(uint8_t* output, const uint8_t* quatInput);
}

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t dur, std::int32_t mode, std::int32_t flags);

namespace gamecore {
void* GetSCRCharaAIWorkPtr(void* obj);  // GAMECORE 0x401872F0

// Exact port of torchExtinguished (RETAIL GAMECORE 0x40179768)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170C50 -- the LWS end word +0x90 is passed and the handle kept; character work offsets
// UPGRADED: mods -- torchExtinguished is hookable
void torchExtinguished(void* obj) {
    AOM_MOD_HOOK(torchExtinguished, obj);
    ::gamecore::PlayerWork* aiwork = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    uint32_t lwsHandle = aiwork->torchLwsHandle;
    if (lwsHandle != 0) {
        ::_SCRStartLWS(lwsHandle, -1, 3,
                       static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&aiwork->torchLwsEnd)));
        aiwork->torchExtinguished = 1;
        reinterpret_cast<uint32_t&>(aiwork->torchStartTime) = 0;
    }
}

namespace player_motioncol_leaves_re {

// NOT CLOSED — ClipCollisionDirect (MANAGER 0x402A9270) is NOT a leaf.
// Unported: bottoms out on 4 unported VU0 collision sub-routines (clipCollDirectTraverseBspI32,
// clipCollDirectTraverseBspU16, clipCollDirectTraverseBspU8U24, _CalcCollisionMultiDepSurfBoundary).

}  // namespace player_motioncol_leaves_re
}  // namespace gamecore
