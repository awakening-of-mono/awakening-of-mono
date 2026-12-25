#pragma once

#include <cstdint>

#include "particle_effect_struct.h"

namespace manager {

// Forward declarations for sheet functions used below.
// sheetFileGetDataAdrs(int) (0x402d5f58):
//   takes PS2 int-as-pointer to file context struct; returns int (PS2 addr of file data)
inline int sheetFileGetDataAdrs(int loadArg);
// allocAndReadSheetFile — canonical decl at game_util.h (0x402bbec0):
//   a0=handlePtr (uint32_t*), a1=size (int32_t); returns void* (allocated+loaded buffer)
inline void* allocAndReadSheetFile(uint32_t* handlePtr, int32_t size);

// Exact port of unload_npe_file_main (PREVIEW MANAGER 0x402BA030):
// UPGRADED: mods -- unload_npe_file_main is hookable
inline void unload_npe_file_main() {
    AOM_MOD_HOOK(unload_npe_file_main);
}

// Exact port of unload_npe_file_sub (PREVIEW MANAGER 0x402BA038):
// UPGRADED: mods -- unload_npe_file_sub is hookable
inline void unload_npe_file_sub() {
    AOM_MOD_HOOK(unload_npe_file_sub);
}

// Exact port of load_npe_file_main (PREVIEW MANAGER 0x402b9f90).
// UPGRADED: mods -- load_npe_file_main is hookable
// The return is allocAndReadSheetFile's v0 (40109FB8 jal; v0 is not rewritten before 40109FD4
// `jr ra`), not the data address the body stores through.
inline int32_t load_npe_file_main(int32_t sheetHandle, int32_t a1 /*a1: never read*/, int32_t size) {
    AOM_MOD_HOOK(load_npe_file_main, sheetHandle, a1, size);
    const int32_t fileData = sheetFileGetDataAdrs(sheetHandle);  // 40109FA8
    const int32_t buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        allocAndReadSheetFile(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                              size)));                                                                 // 40109FB8
    ::kernel::ps2mem::ps2ptr<SParticleSheetData>(static_cast<uint32_t>(fileData))->mainNpeData = buf;  // 40109FC0
    return buf;
}

// Exact port of load_npe_file_sub (PREVIEW MANAGER 0x402b9fe0).
// UPGRADED: mods -- load_npe_file_sub is hookable
// Same shape as load_npe_file_main, storing at +0x1C (4010A010) and returning the same v0.
inline int32_t load_npe_file_sub(int32_t sheetHandle, int32_t a1 /*a1: never read*/, int32_t size) {
    AOM_MOD_HOOK(load_npe_file_sub, sheetHandle, a1, size);
    const int32_t fileData = sheetFileGetDataAdrs(sheetHandle);  // 40109FF8
    const int32_t buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        allocAndReadSheetFile(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                              size)));                                                                // 4010A008
    ::kernel::ps2mem::ps2ptr<SParticleSheetData>(static_cast<uint32_t>(fileData))->subNpeData = buf;  // 4010A010
    return buf;
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
