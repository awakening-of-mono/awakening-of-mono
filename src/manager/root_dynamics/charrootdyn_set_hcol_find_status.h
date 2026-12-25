#pragma once
#include <cstdint>
#include "../character/character_class_struct.h"

namespace manager {

inline std::int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
std::int32_t AddTwoWayLinkNext(std::int32_t headAddr, std::int32_t nodeAddr);
std::int32_t DeleteTwoWayLink(std::int32_t nodeAddr);
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);

inline std::int32_t UnlinkSecureParentInfo(std::int32_t info);
inline std::int32_t LinkSecureParentInfoByGP(std::int32_t info, ::manager::GeometryPointer* gp);

// Exact port of charrootdyn_setHColFindStatus (RETAIL MANAGER 0x40261C40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C528 -- class offsets; the parent record goes through the retail helpers
// UPGRADED: mods -- charrootdyn_setHColFindStatus is hookable
inline void charrootdyn_setHColFindStatus(::manager::CharacterClass* charClass, ::manager::GeometryPointer* geoPtr,
                                          float zero) {
    AOM_MOD_HOOK(charrootdyn_setHColFindStatus, charClass, geoPtr, zero);
    const std::int32_t record = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&charClass->hColFindInfo));
    UnlinkSecureParentInfo(record);
    LinkSecureParentInfoByGP(record, geoPtr);
    charClass->hColDistance = zero;
}

}  // namespace manager
