#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "../character/character_class_struct.h"

extern "C" void aomcc_motion_execCallback(uint32_t ps2CodeWord, uint64_t a0, int32_t a1);  // link_bridges.h

namespace manager {

inline int32_t CallMotShiftCallBackElemEntryFunc(const int32_t* cbArray, int32_t motionId, int64_t param3);

// Exact port of callEntryFunc (RETAIL MANAGER 0x40258460)
// UPGRADED: mods -- callEntryFunc is hookable
inline int32_t callEntryFunc(int32_t baseRaw, int32_t arg, int32_t elem) {
    AOM_MOD_HOOK(callEntryFunc, baseRaw, arg, elem);
    ::manager::CharacterClass* const base =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(baseRaw));
    uint32_t cursor = static_cast<uint32_t>(elem) + 0x94;                        // 40258474
    int32_t remaining = 4;                                                       // 4025847c
    uint32_t fn = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cursor));  // 40258490
    for (;;) {
        cursor += 4;    // 4025849c
        if (fn != 0) {  // 40258498
            // UNRECOVERABLE: a1 is never set here; it is `arg` on the first call and whatever the previous
            // callee left in it afterwards. CHOICE: 0, as motion_transition's walk of the same +0x94 list passes.
            aomcc_motion_execCallback(fn, static_cast<uint32_t>(arg), 0);  // 402584a0 jalr ra,v0
        }
        --remaining;  // 402584a8
        if (remaining < 0)
            break;                                                          // 402584ac bgezl
        fn = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cursor));  // 402584b0
    }
    return CallMotShiftCallBackElemEntryFunc(&base->motShiftCallBackMaxEntry,  // 402584b4
                                             elem,                             // 402584bc
                                             arg);                             // 402584c4 / 402584d8
}

}  // namespace manager
