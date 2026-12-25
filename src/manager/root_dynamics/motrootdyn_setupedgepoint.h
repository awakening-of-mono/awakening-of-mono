#pragma once

#include <cstdint>
#include "../character/character_class_struct.h"

namespace manager {

inline int setEdgePointRootQuaternion(uint8_t* charClass, uint8_t* plane);
inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*,
                                                   const float*);  // 0x4025CCF8

// Exact port of motrootdyn_setupedgepoint (RETAIL MANAGER 0x40268988)
// UPGRADED: mods -- motrootdyn_setupedgepoint is hookable
inline void motrootdyn_setupedgepoint(uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_setupedgepoint, charClass);
    uint8_t* const s0 = charClass;
    ::manager::CharacterClass* const s0Obj = reinterpret_cast<::manager::CharacterClass*>(s0);

    (void)setEdgePointRootQuaternion(s0, nullptr);

    const int32_t quatCell = static_cast<int32_t>(s0Obj->layout.quatPtr.addr);  // 402689a8
    const int32_t posCell = static_cast<int32_t>(s0Obj->layout.posPtr.addr);    // 402689b0
    charrootdyn_getLocalOffsetFromParentGP(                                     // 402689b8 j
        &s0Obj->motionInterpRootOfs[0],
        reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(quatCell))),
        reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(posCell))),
        reinterpret_cast<const float*>(&s0Obj->layout.geometryPointer));
}

}  // namespace manager
