#include "layout_class_struct.h"
// Exact port of GetLayoutObjNum (PREVIEW MANAGER 0x4026f0c0):
// UPGRADED: mods -- GetLayoutObjNum is hookable
inline int GetLayoutObjNum() {
    AOM_MOD_HOOK(GetLayoutObjNum);
    // Uses canonical isysGroupForFirst/Next/Exit (int32_t versions)
    int lastObj = 0;
    int count = 0;

    void* group = GetLayoutObjGroup();
    int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(reinterpret_cast<uintptr_t>(group)));

    while (node != 0) {
        lastObj = node;  // 400bf0fc lw s0,0(v0) (delay slot): folded into the host iterator
        node = ::kernel::isysGroupForNext(node);
        count = count + 1;
    }

    if (lastObj != 0) {
        ::kernel::isysGroupForExit(lastObj);
    }

    return count;
}

inline int8_t CheckClothChainExist(const uint8_t* obj);  // collision/envelope_type_checks.h (0x402B3498)

// Exact port of CheckLayoutObjChainExist (PREVIEW MANAGER 0x40270550)
// UPGRADED: mods -- CheckLayoutObjChainExist is hookable
inline int8_t CheckLayoutObjChainExist(int32_t obj) {
    AOM_MOD_HOOK(CheckLayoutObjChainExist, obj);
    uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    ::manager::LayoutClass* layoutClass = nullptr;

    switch (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type) {
    case ::kernel::kScriptCharObj:       // Character type 1
    case ::kernel::kScriptAnimationObj:  // Script animation
    case ::kernel::kScriptLwsOrientObj:  // Character type 2
        layoutClass = &reinterpret_cast<::manager::ScriptCharObj*>(objp)->scriptCharacter20.character70.layout;
        break;
    case ::kernel::kLayoutObj:  // Script layout
        layoutClass = &reinterpret_cast<::manager::LayoutObj*>(objp)->layout20;
        break;
    case ::kernel::kScriptLayoutObj:  // Type 0xb — dispatcher GetScriptLayoutClass
        layoutClass = reinterpret_cast<::manager::LayoutClass*>(
            reinterpret_cast<uint8_t*>(&::manager::GetScriptLayoutClass(objp)->layout70));
        break;
    case ::kernel::kSCameraObj:  // Camera type — dynamic cast chain
        layoutClass = get_camera_obj_layout_class(dynamic_cast_to_camera_obj(objp));
        break;
    case ::kernel::kLightObj:  // Light type
        layoutClass = GetLightClass(objp);
        break;
    case ::kernel::kWindowObj:        // Window
    case ::kernel::kScriptSpriteObj:  // Sprite menu
    case ::kernel::kSWaySegment:      // Type 0xf
    case ::kernel::kIsysLetterObj:    // Type 0x10
    case ::kernel::kAnimationDefObj:  // Type 0x12
    case ::kernel::kAmbientLightObj:  // Ambient light
    case ::kernel::kSubLinkObj:       // Sub link
    default:
        layoutClass = nullptr;
        break;
    }

    if (layoutClass == nullptr) {
        return 0;
    }

    return CheckClothChainExist(::kernel::ps2mem::ps2ptr<const uint8_t>(layoutClass->clothWork.addr));  // j 0x402b3498
}
