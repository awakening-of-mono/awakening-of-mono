#pragma once

#include <cstdint>

// link_bridges.h: dispatches the layout-obj debug-reset callback by its GAMECORE address.
extern "C" int aomcc_layout_debugResetCb(uint32_t fnAddr, int32_t obj);

namespace manager {

// Exact port of SetLayoutObjDebugResetFunc (PREVIEW MANAGER 0x402705F8)
// UPGRADED: mods -- SetLayoutObjDebugResetFunc is hookable
inline void SetLayoutObjDebugResetFunc(int32_t obj, int32_t func) {
    AOM_MOD_HOOK(SetLayoutObjDebugResetFunc, obj, func);
    uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 402705f8..40270678
    const uintptr_t cbAddr = reinterpret_cast<uintptr_t>(lc) + 0x14c;     // 4027067c sw s0,332(v0)
    *::kernel::ps2mem::ps2ptr<int32_t>(cbAddr) = func;
}

// Exact port of CallLayoutObjDebugResetFunc (PREVIEW MANAGER 0x40270690):
// UPGRADED: mods -- CallLayoutObjDebugResetFunc is hookable
inline void CallLayoutObjDebugResetFunc(int32_t obj) {
    AOM_MOD_HOOK(CallLayoutObjDebugResetFunc, obj);
    uint8_t* const lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    const uintptr_t cbAddr = reinterpret_cast<uintptr_t>(lc) + 0x14c;
    const int32_t callback = *::kernel::ps2mem::ps2ptr<int32_t>(cbAddr);
    if (callback != 0) {
        // The 4-byte cell holds a GAMECORE code address (jalr), never a host pointer.
        aomcc_layout_debugResetCb(static_cast<uint32_t>(callback), obj);
    }
}

}  // namespace manager
