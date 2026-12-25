#pragma once

#include <cstdint>
#include "adpcm_channel_struct.h"

namespace manager {

inline int sheetFileGetDataAdrs(int sheetEntry);
inline void sheetFileRead(uint32_t* handlePtr, uint64_t param2, int32_t bytesToRead);

// Exact port of adpcmLoadStsFile (RETAIL MANAGER 0x402DEE60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0908 -- marks the loaded header at +0xC
// UPGRADED: mods -- adpcmLoadStsFile is hookable
inline int32_t adpcmLoadStsFile(int32_t sheetEntry, int32_t a1 /*a1 unread*/, int32_t size) {
    AOM_MOD_HOOK(adpcmLoadStsFile, sheetEntry, a1, size);
    int32_t buf = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
        ::kernel::rootPtn, static_cast<size_t>(size), 16))));  // jal 'iosMallocAlign', a0=&rootPtn
    int32_t dataAdrs = sheetFileGetDataAdrs(sheetEntry);       // jal 'sheetFileGetDataAdrs'
    sheetFileRead(                                             // jal 'sheetFileRead'
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetEntry)),
        static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);
    ::kernel::ps2mem::ps2ptr<AdpcmFile>(static_cast<std::uint32_t>(dataAdrs))->header.addr =
        static_cast<uint32_t>(buf);                                                        // 402deebc
    ::kernel::ps2mem::ps2ptr<AdpcmFileHeader>(static_cast<std::uint32_t>(buf))->loop = 1;  // 402deec4
    return 0;
}

}  // namespace manager
