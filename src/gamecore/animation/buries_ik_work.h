#pragma once

#include <cstdint>

namespace manager {
int GetCharacterClassInitParamNbOptionNodes(int objPtr);
}

// KERNEL 0x40006c28 recovery jump. Canonical: kernel::iosJumpRecoverPoint(const char* fmt, ...)
// (kernel_decls.h) -- called directly rather than through the retired manager:: shim.
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}

// Exact port of getSizeBuriesIKWork (RETAIL GAMECORE 0x40226800)
// UPGRADED: mods -- getSizeBuriesIKWork is hookable
inline int32_t getSizeBuriesIKWork(int32_t objPtr) {
    AOM_MOD_HOOK(getSizeBuriesIKWork, objPtr);
    int32_t count = ::manager::GetCharacterClassInitParamNbOptionNodes(objPtr);
    if (count < 0) {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::gamecore::strBuriesIkNoOptionBoneErr)));
        return 0;
    }
    return count * 32 + 16;
}

#include <cstdint>
#include "buries_ik_work_struct.h"

namespace gamecore {

// Exact port of initBuriesIKWork (RETAIL GAMECORE 0x40226848)
// UPGRADED: mods -- initBuriesIKWork is hookable
inline void initBuriesIKWork(uint64_t charaObj, uint64_t initParam, uint32_t* ikWork) {
    AOM_MOD_HOOK(initBuriesIKWork, charaObj, initParam, ikWork);
    BuriesIkWork* const work = reinterpret_cast<BuriesIkWork*>(ikWork);
    work->entries.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work->entryArray));

    int32_t count = ::manager::GetCharacterClassInitParamNbOptionNodes(static_cast<int>(initParam));
    work->entryCount = count;

    if (count > 0) {
        BuriesIkEntry* const entries = work->entryArray;
        for (int32_t i = 0; i < count; i++) {
            BuriesIkEntry* const entry = &entries[i];
            entry->unused_10 = 0;
            entry->unused_18 = 0;
            entry->unused_14 = 0;
        }
    }
}

}  // namespace gamecore
