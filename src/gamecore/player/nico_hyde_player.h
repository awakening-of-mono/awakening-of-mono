#pragma once

#include "../nico/nico_common_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
void searchPackedRefAndUpdateFlags(int targetId, uint32_t* packedRefs, std::int32_t count, uint64_t flagBit);

inline void searchPackedRefAndUpdateFlags(int targetId, uint32_t* packedRefs, std::int32_t count, uint64_t flagBit);
// Exact port of nico_hydePlayer (PREVIEW GAMECORE 0x40171190):
// UPGRADED: mods -- nico_hydePlayer is hookable
inline void nico_hydePlayer(void* targetId, std::int32_t hide) {
    AOM_MOD_HOOK(nico_hydePlayer, targetId, hide);

    const uint32_t list = ::kernel::xff_import::resolveImport("SH_PlayerHydeObjListDEFAULT");  // 40171198 addiu v1,v0,0
    const int count =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count);  // 401711a0 lw v0,12(v1)
    if (count != 0) {                                                                    // 401711a8 beq v0,zero
        searchPackedRefAndUpdateFlags(
            static_cast<int>(reinterpret_cast<intptr_t>(targetId)),
            reinterpret_cast<uint32_t*>(  // 401711b0 lw a1,16(v1)
                static_cast<uintptr_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs)),
            static_cast<std::int32_t>(count), static_cast<uint64_t>(hide == 0));
    }
}

}  // namespace gamecore
