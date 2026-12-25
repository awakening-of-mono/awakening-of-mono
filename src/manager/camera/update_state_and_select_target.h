#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Forward declarations for ported MANAGER video functions
void _sceMpegError(int32_t mpegCtx, int32_t message);

extern "C" int32_t _sceMpegPictureData0(uint8_t*);

inline constexpr std::uint32_t mpegErrOddFieldPictures = cell::manager::mpegErrOddFieldPictures;
inline constexpr std::uint32_t mpegErrUnknownPictureStructure = cell::manager::mpegErrUnknownPictureStructure;

// Exact port of updateStateAndSelectTarget (PREVIEW MANAGER 0x402E7688)
// Name invented: not in the binary
// UPGRADED: mods -- updateStateAndSelectTarget is hookable
//   State machine that selects target pointer based on state field at +0x184,
//   conditionally clears +0x130 when state==3, calls helper, and sets result flag.
//   Returns the helper's int result (0x402E7740 `daddu v0,v1,zero`), not a pointer.
inline int32_t updateStateAndSelectTarget(uint8_t* obj) {
    AOM_MOD_HOOK(updateStateAndSelectTarget, obj);
    uint32_t state = *reinterpret_cast<uint32_t*>(obj + 0x184);

    // If state == 3 and field at +0x130 is non-zero, call function and clear field
    if (state == 3) {
        uint32_t val130 = *reinterpret_cast<uint32_t*>(obj + 0x130);
        if (val130 != 0) {
            uint8_t* dataPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mpegErrOddFieldPictures));
            _sceMpegError(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(dataPtr)));
            *reinterpret_cast<uint32_t*>(obj + 0x130) = 0;
            // Reload state after potential modification
            state = *reinterpret_cast<uint32_t*>(obj + 0x184);
        }
    }

    // Select target pointer based on state
    uint8_t* target;
    if (state == 1) {
        target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137708 lw s1,480
            *reinterpret_cast<uint32_t*>(obj + 0x1E0)));
    } else if (state == 2) {
        target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137710 lw s1,496
            *reinterpret_cast<uint32_t*>(obj + 0x1F0)));
    } else if (state == 3) {
        target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 40137700 lw s1,464
            *reinterpret_cast<uint32_t*>(obj + 0x1D0)));
    } else {
        // Default case (state not 1,2,3): use offset 464 and call function
        target = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 401376ec lw s1,464
            *reinterpret_cast<uint32_t*>(obj + 0x1D0)));
        uint8_t* dataPtr =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mpegErrUnknownPictureStructure));
        _sceMpegError(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(dataPtr)));
    }

    // 0x402E7724 / 0x402E772C `daddu v1,v0,zero` -- the callee's int result.
    const int32_t result = _sceMpegPictureData0(obj);

    // 0x402E7730 `beq v1,zero` / 0x402E7738 `sw v0,40(s1)` with v0 = 1.
    if (result != 0) {
        *reinterpret_cast<uint32_t*>(target + 0x28) = 1;
    }

    // 0x402E7740 `daddu v0,v1,zero` -- the callee's int is this function's return too.
    return result;
}

}  // namespace manager
