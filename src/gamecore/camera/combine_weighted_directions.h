#pragma once
// ⚠ UNRECOVERABLE: the SOURCE ORDER of the integer and float parameters.  PS2
// EABI draws GPR and FP argument registers from independent pools, so any
// interleaving of these twelve compiles to byte-identical code.  CHOICE: all ten
// integer parameters first, then f12 and f13.  This function has exactly ONE
// caller (0x401BFC08's jal at 0x401BFE84) and no other host spelling, so nothing
// constrains it.
// The one data reference is ZeroVector (0x401C3D28/0x401C3D3C, sect=0
// runtime-linked IMPORT); its decoded 0x40033040 is the known +0x10-stale DATA
// import skew, so the reloc symbol NAME decides and ::ZeroVector is all zeros.

#include <cstdint>

#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector

namespace gamecore {



}  // namespace gamecore
