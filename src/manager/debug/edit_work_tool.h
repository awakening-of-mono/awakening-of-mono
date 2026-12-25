#pragma once

#include <cstdint>
#include "edit_work_struct.h"

// Canonical: src/kernel/thread/thread_backend.h -- the true form is variadic.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

namespace manager {

// Exact port of getEditWorkInitData (PREVIEW MANAGER 0x402E2388):
inline uint8_t* getEditWorkInitData(uint8_t* base) {
    if (!base)
        return nullptr;
    int32_t offset = reinterpret_cast<const ::manager::EditWorkHeader*>(base)->initDataOffset;
    return base + offset;
}

// Exact port of getEditWorkDebugHeader (PREVIEW MANAGER 0x402E23A8):
// UPGRADED: mods -- getEditWorkDebugHeader is hookable
inline uint8_t* getEditWorkDebugHeader(uint8_t* base) {
    AOM_MOD_HOOK(getEditWorkDebugHeader, base);
    if (!base)
        return nullptr;
    int32_t offset = reinterpret_cast<const ::manager::EditWorkHeader*>(base)->debugOffset;
    return (offset != 0) ? (base + offset) : nullptr;
}

// Exact port of getEditWorkSize (PREVIEW MANAGER 0x402e2348)
// UPGRADED: mods -- getEditWorkSize is hookable
inline int32_t getEditWorkSize(int32_t editData) {
    AOM_MOD_HOOK(getEditWorkSize, editData);
    if (editData == 0)
        return 0;
    const uint32_t a = static_cast<uint32_t>(editData);
    if (::kernel::ps2mem::ps2ptr<const ::manager::EditWorkHeader>(a)->magic == 0x53494442u) {
        return ::kernel::ps2mem::ps2ptr<const ::manager::EditWorkHeader>(a)->size;
    }
    ::kernel::iosJumpRecoverPoint(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errEditWork)));
    return 0;
}

// Exact port of getEditWorkDebugData (PREVIEW MANAGER 0x402e23c8):
// UPGRADED: mods -- getEditWorkDebugData is hookable
inline void* getEditWorkDebugData(void* param) {
    AOM_MOD_HOOK(getEditWorkDebugData, param);
    if (param == nullptr) {
        return nullptr;
    }

    uint8_t* base = reinterpret_cast<uint8_t*>(param);
    int32_t offset = reinterpret_cast<const ::manager::EditWorkHeader*>(base)->debugOffset;
    if (offset == 0) {
        return nullptr;
    }

    return base + offset + 0x20;
}

}  // namespace manager
