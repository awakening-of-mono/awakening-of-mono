#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
// Exact port of FlushCollisionEdgeLinkDBVWallFinder (PREVIEW MANAGER 0x402A4408)
// UPGRADED: mods -- FlushCollisionEdgeLinkDBVWallFinder is hookable
inline void FlushCollisionEdgeLinkDBVWallFinder(int32_t finder) {
    AOM_MOD_HOOK(FlushCollisionEdgeLinkDBVWallFinder, finder);
    uint32_t zero = 0;
    std::memcpy(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(finder))) + 0x20, &zero,
                sizeof(uint32_t));
}

// Forward declaration for helper function

// Exact port of ChangeCharacterObjCollisionResourceAttribute (RETAIL MANAGER 0x40247248)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242DF8 -- character class offsets
// UPGRADED: mods -- ChangeCharacterObjCollisionResourceAttribute is hookable
inline void ChangeCharacterObjCollisionResourceAttribute(int64_t obj, int64_t p2, int64_t p3, int64_t p4, int64_t p5,
                                                         int64_t p6, int64_t p7) {
    AOM_MOD_HOOK(ChangeCharacterObjCollisionResourceAttribute, obj, p2, p3, p4, p5, p6, p7);
    uint8_t* objPtr = reinterpret_cast<uint8_t*>(obj);
    // 0x40092e44 `lbu a0,8(s2)` -- UNSIGNED byte load.
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(objPtr)->type;

    // 0x40092e4c `addiu v1,s2,144` (the beq's delay slot, always runs) then 0x40092e58
    // `movn v1,zero,v0` with v0 = objType ^ 22: v1 keeps obj+0x90 only for type 9 or 22.
    int64_t ccBase = 0;
    ::manager::CharacterClass* ccBaseObj = reinterpret_cast<::manager::CharacterClass*>(ccBase);
    if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        ccBase = obj + 0x90;
        ccBaseObj = reinterpret_cast<::manager::CharacterClass*>(ccBase);
    }

    if (ccBase != 0) {
        int32_t* collArray = ccBaseObj->collisionObjs;
        for (int i = 0; i < 4; i++) {
            if (collArray[i] != 0) {
                ChangeLayoutObjCollisionResourceAttribute(collArray[i], p2, p3, p4, p5, p6, p7);
            }
        }
    }

    // Call on the object itself
    ChangeLayoutObjCollisionResourceAttribute(obj, p2, p3, p4, p5, p6, p7);
}

// Exact port of ChangeLayoutObjCollisionResourceAttribute (RETAIL MANAGER 0x402786E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402708D0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- ChangeLayoutObjCollisionResourceAttribute is hookable
inline void ChangeLayoutObjCollisionResourceAttribute(int64_t obj, int64_t mask1, int64_t match1, int64_t mask2,
                                                             int64_t match2, int64_t clearMask, int64_t setMask) {
    AOM_MOD_HOOK(ChangeLayoutObjCollisionResourceAttribute, obj, mask1, match1, mask2, match2, clearMask, setMask);
    uint8_t* objPtr = reinterpret_cast<uint8_t*>(obj);
    uint8_t objType =
        reinterpret_cast<const ::kernel::IsysObj*>(objPtr)->type;  // 40270904 lbu v0,8(a0) -- UNSIGNED byte load

    int64_t lc;  // the value in v0 at 0x4027097c
    ::manager::LayoutClass* lcObj = nullptr;
    switch (objType) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        lc = obj + 0x90;
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);  // 40270970 addiu v0,a0,144
        break;
    case ::kernel::kLayoutObj:
        lc = obj + 0x20;
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);  // 40270930 addiu v0,a0,32
        break;
    case ::kernel::kScriptLayoutObj:  // 40270938 jal GetScriptLayoutClass, +112
        lc = static_cast<int64_t>(reinterpret_cast<uintptr_t>(&GetScriptLayoutClass(objPtr)->layout70));
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
        break;
    case ::kernel::kSCameraObj: {  // 40270948 jal dynamic_cast_to_camera_obj,
        // 40270950 jal get_camera_obj_layout_class
        ::manager::CameraObj* camObj =
            dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        uint8_t* camLc = reinterpret_cast<uint8_t*>(get_camera_obj_layout_class(camObj));
        lc = static_cast<int64_t>(reinterpret_cast<uintptr_t>(camLc));
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
        break;
    }
    case ::kernel::kLightObj:  // 40270960 jal GetLightClass
        lc = static_cast<int64_t>(
            reinterpret_cast<uintptr_t>(GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
        break;
    default:
        lc = 0;
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);  // 40270978 daddu v0,zero,zero
        break;
    }

    if (lc != 0) {
        int32_t collRes = static_cast<int32_t>(lcObj->collisionData.addr);
        int32_t collData = (collRes != 0)
                               ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                                          static_cast<uint32_t>(collRes))
                                                          ->header20.addr)
                               : 0;
        if (collData != 0) {  // 40270984 beq a0,zero,402709c8
            ChangeCollisionResourceAttribute(collData, mask1, match1, mask2, match2, clearMask, setMask);
        }
    }
}

// Forward declaration for sub-geometry blend helper (skipped - dispatch table)

// Forward declaration for matrix sub-geometry blend helper (skipped)

// Exact port of CheckLegalCollisionGP (PREVIEW MANAGER 0x402ACC60)
// UPGRADED: mods -- CheckLegalCollisionGP is hookable
inline bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB) {
    AOM_MOD_HOOK(CheckLegalCollisionGP, collDB);
    int32_t type;
    std::memcpy(&type, &collDB->state, sizeof(int32_t));
    return type >= 2 && type < 6;
}

// Exact port of ClipCollisionDirectExceptObj (PREVIEW MANAGER 0x402abc48):
// Exact port of ClipCollisionDirectForParticle (PREVIEW MANAGER 0x402bad98):
