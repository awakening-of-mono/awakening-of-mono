#pragma once
#include <cstdint>
#include "secure_parent_info_struct.h"
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"
#include "../../kernel/math/quaternion.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"

namespace manager {

// Exact port of GetDamagerClassDamageSheetType (RETAIL MANAGER 0x402EDEB8)
// UPGRADED: mods -- GetDamagerClassDamageSheetType is hookable
inline int32_t GetDamagerClassDamageSheetType(uint8_t* damagerClass) {
    AOM_MOD_HOOK(GetDamagerClassDamageSheetType, damagerClass);
    int32_t basePtr = static_cast<int32_t>(reinterpret_cast<::manager::DamageClass*>(damagerClass)->damageDef);
    int32_t offset = damageTableTypeCell() * 8;  // 0x402EDEC0
    int32_t* resultPtr = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(basePtr + offset));
    return resultPtr[4];  // +0x10 = [4] in int32 array
}

// The damage-sheet index cell is 0x403139CC from the reloc; the decoded 0x403239CC is 0x10000 high.

// MANAGER 0x402CEC28 (retail) / 0x402C12F0 (preview), the same four instructions in both.  This
// is a redeclaration of the non-inline body at link/link_bridges.h, not a new overload;
// the arguments below are cast to void* so only that overload is viable.
void InitTwoWayLink(uint8_t* link, uint8_t* owner);

// Exact port of InitSecureParentInfo (RETAIL MANAGER 0x40248288)
// UPGRADED: mods -- InitSecureParentInfo is hookable
inline void InitSecureParentInfo(uint8_t* obj) {
    AOM_MOD_HOOK(InitSecureParentInfo, obj);
    ::manager::SecureParentInfo* const info = reinterpret_cast<::manager::SecureParentInfo*>(obj);
    info->linked = 0;                                           // 40248294 sw zero,76(a0)
    InitTwoWayLink(info->link,                                  // 40248298 addiu a0,a0,64
                   reinterpret_cast<uint8_t*>(&info->linked));  // 4024828c addiu a1,a0,76
}

}  // namespace manager
