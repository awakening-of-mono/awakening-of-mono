#include "character_class_struct.h"
inline void SetLayoutObjCollisionEnableFlag(int32_t obj, int flag);  // 0x40270790

// Exact port of ChangeCharacterObjCollisionEnableFlag (RETAIL MANAGER 0x402471B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242D60 -- character class offsets
// UPGRADED: mods -- ChangeCharacterObjCollisionEnableFlag is hookable
inline void ChangeCharacterObjCollisionEnableFlag(int64_t obj, int64_t flag) {
    AOM_MOD_HOOK(ChangeCharacterObjCollisionEnableFlag, obj, flag);
    uint8_t* objPtr = reinterpret_cast<uint8_t*>(obj);
    char objType = reinterpret_cast<const ::kernel::IsysObj*>(objPtr)->type;

    // Check if type is 9 or 0x16 (22)
    int32_t ccBase = 0;
    ::manager::CharacterClass* ccBaseObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccBase));
    if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        ccBase = static_cast<int32_t>(obj + 0x90);
        ccBaseObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccBase));
    }

    // Iterate collision object array at +0x5A0 (4 entries)
    if (ccBase != 0) {
        int32_t* collArray = ccBaseObj->collisionObjs;
        for (int i = 0; i < 4; i++) {
            if (collArray[i] != 0) {
                SetLayoutObjCollisionEnableFlag(collArray[i], static_cast<int>(flag));
            }
        }
    }

    // Call on the object itself
    SetLayoutObjCollisionEnableFlag(static_cast<int32_t>(obj), static_cast<int>(flag));
}
