#pragma once
#include "player_decls.h"
#include <cstddef>
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (0x40032FF0) / ::ZeroPoint
                                                   // (0x40033070) -- the two KERNEL DATA imports
                                                   // player_updateSlipEffect binds by NAME.

// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

// Declared, not #included, so this fragment stays self-sufficient; WITHOUT the real default
// argument (align = 0x40), which cannot be redeclared once given.
namespace kernel {
namespace ps2mem {
std::uintptr_t createPartition(std::size_t size, std::size_t align);
}
}

namespace manager {
std::int32_t ExecEff(std::uint64_t animeNode, std::int64_t obj, std::uint32_t parentObj, std::uint32_t linkGroup,
                     std::uint64_t geoPtr);
inline void SetInertiaRotInterpMode(uint8_t* obj);  // 0x402440B0
}

// GAMECORE sect=0 runtime DATA import (reloc sym_idx=2326 at 0x40185B7C/0x40185B84); the
// `lw a0,0(v0)` takes its FIRST WORD, not its address. Storage, sizing and the extern "C"
// spelling follow its two siblings ScriptRequestEffectDef_TORCHHIT / _SWORDHIT.
extern "C" uint32_t ScriptRequestEffectDef_PLA_SLIP[8];

namespace gamecore {

// GAMECORE .bss+0xA060; declared here so this fragment does not depend on player_start.h
// arriving first in the TU.
extern uint32_t gPlayerSlipEffectWork[0x40 / 4];

// Namespace scope, not block scope: a block-scope `extern` mints a gamecore:: homonym whose
// binding depends on whether the definition has already been parsed.
extern int32_t ControlMode_PLAYER_DEFAULT;

}  // namespace gamecore
