#pragma once

#include <cstdint>

namespace manager {

void sheetFileRead(uint32_t* handlePtr, uint64_t param2, int32_t bytesToRead);

// Exact port of initLoadObjEditWork (PREVIEW MANAGER 0x402E22C8)
// UPGRADED: mods -- initLoadObjEditWork is hookable
inline int32_t initLoadObjEditWork(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(initLoadObjEditWork, sheetHandle, a1, size);
    void* buf = ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10);
    sheetFileRead(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(sheetHandle))),
                  reinterpret_cast<uint64_t>(buf), size);
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(buf));  // v0 = s0
}

// Exact port of delLoadObjEditWork (PREVIEW MANAGER 0x402E2328):
// UPGRADED: mods -- delLoadObjEditWork is hookable
inline void delLoadObjEditWork(int32_t param1, int32_t param2, void* editWork) {
    AOM_MOD_HOOK(delLoadObjEditWork, param1, param2, editWork);
    ::kernel::iosFree(editWork);
}

}  // namespace manager
