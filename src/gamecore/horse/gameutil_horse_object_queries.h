#pragma once
#include "horse_common_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace gamecore {

// Exact port of GAMEUTIL_is_horse_obj (RETAIL GAMECORE 0x401098B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108F00 -- character class offsets; the object is null-tested before GetCharacterClass
// UPGRADED: mods -- GAMEUTIL_is_horse_obj is hookable
inline bool GAMEUTIL_is_horse_obj(uint32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_is_horse_obj, obj);
    int32_t type = -1000000;
    if (obj != 0) {
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (cc != 0)
            type = cc->characterType;
    }
    return type == 3;
}

// Exact port of GAMEUTIL_is_horse_obj_contact_ground (RETAIL GAMECORE 0x40109938)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40108F78 -- a zero object skips the second GetCharacterClass and reads as no type
// UPGRADED: mods -- GAMEUTIL_is_horse_obj_contact_ground is hookable
inline int32_t GAMEUTIL_is_horse_obj_contact_ground(int32_t* outParam, int32_t contextId) {
    AOM_MOD_HOOK(GAMEUTIL_is_horse_obj_contact_ground, outParam, contextId);
    ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(contextId)));

    bool onGround = false;
    int32_t riderId = 0;

    if (objData != nullptr) {
        riderId = objData->controlTarget;
        if (contextId == riderId) {
            riderId = 0;
        }
    }

    if (riderId == 0) {
        objData = reinterpret_cast<::manager::CharacterClass*>(
            contextId == 0 ? nullptr
                           : reinterpret_cast<void*>(::manager::GetCharacterClass(
                                 ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(contextId)))));
        int32_t objType = -1000000;  // 0xFFF0BDC0
        if (objData != nullptr) {
            objType = objData->characterType;
        }
        if (objType == 3) {
            onGround = true;
            riderId = contextId;
        }
    } else {
        onGround = true;
    }

    if (outParam != nullptr) {
        *outParam = riderId;
    }
    return onGround;
}

}  // namespace gamecore
