#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "secure_parent_info_struct.h"

namespace manager {

inline int32_t DeleteTwoWayLink(int32_t nodeAddr);

// Exact port of UnlinkSecureParentInfo (RETAIL MANAGER 0x40248030)
// UPGRADED: mods -- UnlinkSecureParentInfo is hookable
inline int32_t UnlinkSecureParentInfo(int32_t info) {
    AOM_MOD_HOOK(UnlinkSecureParentInfo, info);
    int32_t* linked = &::kernel::ps2mem::ps2ptr<::manager::SecureParentInfo>(static_cast<std::uint32_t>(info))->linked;
    if (*linked == 0)
        return 0;
    *linked = 0;
    return DeleteTwoWayLink(info + static_cast<int32_t>(offsetof(::manager::SecureParentInfo, link)));
}

inline int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);
inline void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const int32_t* collResult,
                                                             const float* targetPoint);

// Exact port of LinkSecureParentInfoByGP (RETAIL MANAGER 0x40248068) -- RETAIL-ANCHORED, 25
// UPGRADED: mods -- LinkSecureParentInfoByGP is hookable
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp) {
    AOM_MOD_HOOK(LinkSecureParentInfoByGP, info, gp);
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<uint32_t>(GetGeometryPointerObject(gp)))));  // 40248084 / 4024808c
    CopyGeometryPointer(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(info)),
                        gp);                                               // 4024809c
    ::kernel::ps2mem::ps2ptr<::manager::SecureParentInfo>(static_cast<std::uint32_t>(info))->linked = 1;  // 402480a8
    return AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass + offsetof(::manager::LayoutClass, vColLinks))),
        info + static_cast<int32_t>(offsetof(::manager::SecureParentInfo, link)));  // 402480c4
}

// Exact port of LinkSecureParentInfoByDBPos (RETAIL MANAGER 0x402480D0)
// UPGRADED: mods -- LinkSecureParentInfoByDBPos is hookable
inline int32_t LinkSecureParentInfoByDBPos(int32_t info, const int32_t* dbPos, const float* targetPoint) {
    AOM_MOD_HOOK(LinkSecureParentInfoByDBPos, info, dbPos, targetPoint);
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dbPos[0]))));  // 402480f4
    GetGeometryPointerWithCollisionDBDataGlobalPoint(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(info)), dbPos,
        targetPoint);  // 40248108
    ::kernel::ps2mem::ps2ptr<::manager::SecureParentInfo>(static_cast<std::uint32_t>(info))->linked = 1;  // 40248118
    return AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass + offsetof(::manager::LayoutClass, vColLinks))),
        info + static_cast<int32_t>(offsetof(::manager::SecureParentInfo, link)));  // 40248134
}

}  // namespace manager
