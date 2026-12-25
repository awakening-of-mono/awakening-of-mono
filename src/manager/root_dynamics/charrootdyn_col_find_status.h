#include "../character/character_class_struct.h"
// Forward declarations for ForceUnparentLayoutObj dependencies
// GetLayoutClass declared at namespace scope (canonical: int32_t GetLayoutClass(int32_t))
extern void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* src1,
                                          const uint32_t* src2);  // vec4 copy
extern int32_t DeleteTwoWayLink(int32_t ptr);  // clear/reset operation

inline int32_t UnlinkSecureParentInfo(int32_t info);  // collision/secure_parent_info_link.h

// Exact port of charrootdyn_resetHColFindFlag (RETAIL MANAGER 0x402633B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DBF0 -- the landing parent record, unlinked through UnlinkSecureParentInfo
// UPGRADED: mods -- charrootdyn_resetHColFindFlag is hookable
inline void charrootdyn_resetHColFindFlag(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(charrootdyn_resetHColFindFlag, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&charClass->hColFindInfo)));
}

// Exact port of charrootdyn_resetVColFindFlag (RETAIL MANAGER 0x402633D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DC28 -- character class offsets
// UPGRADED: mods -- charrootdyn_resetVColFindFlag is hookable
inline void charrootdyn_resetVColFindFlag(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(charrootdyn_resetVColFindFlag, charClass);
    int32_t flag;
    std::memcpy(&flag, &charClass->vColFindInfo.linked, sizeof(int32_t));
    if (flag != 0) {
        flag = 0;
        std::memcpy(&charClass->vColFindInfo.linked, &flag, sizeof(int32_t));
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->vColFindInfo.link)));
    }
}

// Exact port of charrootdyn_resetVColEdgeFindFlag (RETAIL MANAGER 0x40263408)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DC60 -- character class offsets
// UPGRADED: mods -- charrootdyn_resetVColEdgeFindFlag is hookable
inline void charrootdyn_resetVColEdgeFindFlag(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(charrootdyn_resetVColEdgeFindFlag, charClass);
    int32_t flag;
    std::memcpy(&flag, &charClass->vColEdgeSearch.found, sizeof(int32_t));
    if (flag != 0) {
        flag = 0;
        std::memcpy(&charClass->vColEdgeSearch.found, &flag, sizeof(int32_t));
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->vColEdgeFindLink)));
    }
}

// Exact port of charrootdyn_resetChainFindStatus (RETAIL MANAGER 0x40263440)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DC98 -- the chain parent record, unlinked through UnlinkSecureParentInfo
// UPGRADED: mods -- charrootdyn_resetChainFindStatus is hookable
inline void charrootdyn_resetChainFindStatus(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(charrootdyn_resetChainFindStatus, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    UnlinkSecureParentInfo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&charClass->chainFindInfo)));
}

// Exact port of charrootdyn_resetkeepcolhitstatus (RETAIL MANAGER 0x40263458)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025DCD0 -- character class offsets; retail also clears n_FF4
// UPGRADED: mods -- charrootdyn_resetkeepcolhitstatus is hookable
inline void charrootdyn_resetkeepcolhitstatus(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(charrootdyn_resetkeepcolhitstatus, charClass);
    int32_t flag;
    std::memcpy(&flag, &charClass->keepColHit, sizeof(int32_t));
    if (flag != 0) {
        flag = 0;
        std::memcpy(&charClass->keepColHit, &flag, sizeof(int32_t));
        DeleteTwoWayLink(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charClass->keepColHitLink))));
    }
    charClass->keepColHitFromRecord = 0;
}

// Exact port of charrootdyn_setEdgeUpperPlaneInfoFlag (PREVIEW MANAGER 0x4025DB30)
//   *(charClass + 0x20) = 1;
inline void setEdgeUpperPlaneInfoFlag(uint8_t* charClass) {
    int32_t val = 1;
    std::memcpy(charClass + CharRootDyn::EDGE_UPPER_FLAG, &val, sizeof(int32_t));
}

// Exact port of charrootdyn_resetEdgeUpperPlaneInfoFlag (PREVIEW MANAGER 0x4025DB40)
//   *(charClass + 0x20) = 0;
inline void resetEdgeUpperPlaneInfoFlag(uint8_t* charClass) {
    int32_t val = 0;
    std::memcpy(charClass + CharRootDyn::EDGE_UPPER_FLAG, &val, sizeof(int32_t));
}
