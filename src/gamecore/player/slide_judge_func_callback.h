#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL

namespace gamecore {
// Exact port of slideJudgeFuncCallBack (PREVIEW GAMECORE 0x401866A0):
// UPGRADED: mods -- slideJudgeFuncCallBack is hookable
// Reached only through an int32_t record callback (ClipCollisionDirectCallBack t3), so it returns a full int.
inline int32_t slideJudgeFuncCallBack(int32_t collResult) {
    AOM_MOD_HOOK(slideJudgeFuncCallBack, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));        // 401866a8
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 401866b0 ld
    return (flags & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcVrWall ? 1 : 0;      // 401866c8/cc
}

}  // namespace gamecore
