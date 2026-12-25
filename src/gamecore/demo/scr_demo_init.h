#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"

namespace gamecore {

// Exact port of scrDemoInit (RETAIL GAMECORE 0x40221F38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF150 -- clears the two 0x58-byte event-demo slots (176 bytes; preview 2 x 76)
// UPGRADED: mods -- scrDemoInit is hookable
// The slots are GAMECORE sect 11 + 0x21F58; the `j` target is the reloc-named import memset.
void scrDemoInit() {
    AOM_MOD_HOOK(scrDemoInit);
    std::memset(eventDemoSlots(), 0, 176);
}

}  // namespace gamecore
