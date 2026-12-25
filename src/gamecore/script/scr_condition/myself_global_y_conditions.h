#pragma once

#include "scr_condition_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {
// Exact port of SCRConditionMyselfOverGlobalY (PREVIEW GAMECORE 0x401FC398):
// the float-only host spelling dropped. UNRECOVERABLE: PS2 EABI draws GPR and FP
// arguments from independent pools, so the binary cannot order (obj, y) against
// (y, obj) -- object-first is CHOSEN to match sibling SCRConditionMyself* conditions
// that carry the object as their first parameter. No call sites exist today.
// UPGRADED: mods -- SCRConditionMyselfOverGlobalY is hookable
inline bool SCRConditionMyselfOverGlobalY(int32_t obj, float thresholdY) {
    AOM_MOD_HOOK(SCRConditionMyselfOverGlobalY, obj, thresholdY);
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    float y = *::kernel::ps2mem::ps2ptr<float>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<int>(layout->posPtr.addr)) + 4));
    return thresholdY <= y;
}

// Exact port of SCRConditionMyselfLessGlobalY (PREVIEW GAMECORE 0x401FC3D8):
// the float-only host spelling dropped. UNRECOVERABLE: PS2 EABI draws GPR and FP
// arguments from independent pools, so the binary cannot order (obj, y) against
// (y, obj) -- object-first is CHOSEN to match sibling SCRConditionMyself* conditions
// that carry the object as their first parameter. No call sites exist today.
// UPGRADED: mods -- SCRConditionMyselfLessGlobalY is hookable
inline bool SCRConditionMyselfLessGlobalY(int32_t obj, float thresholdY) {
    AOM_MOD_HOOK(SCRConditionMyselfLessGlobalY, obj, thresholdY);
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    float y = *::kernel::ps2mem::ps2ptr<float>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<int>(layout->posPtr.addr)) + 4));
    return y <= thresholdY;
}

}  // namespace gamecore
