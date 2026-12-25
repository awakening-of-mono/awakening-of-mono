#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../character/script_class_header_struct.h"
#include "sprite_menu_layer_struct.h"

// What GetSpriteMenuClass returns: type-0x21 object +0x90, to the end of the 0xC0 object CreateScriptSpriteMenuObj
// makes.
namespace manager {

enum SpriteMenuPadEvent : std::uint32_t {
    kMenuPadDecide = 0x1u,          // guess
    kMenuPadCancel = 0x2u,          // guess
    kMenuPadUp = 0x4u,              // guess
    kMenuPadDown = 0x8u,            // guess
    kMenuPadLeft = 0x10u,           // guess
    kMenuPadRight = 0x20u,          // guess
    kMenuPadVertical = 0xCu,        // guess
    kMenuPadHorizontal = 0x30u,     // guess
    kMenuPadR1 = 0x80u,             // guess
    kMenuPadL1 = 0x100u,            // guess
    kMenuPadStart = 0x200u,         // guess
    kMenuPadSelect = 0x400u,        // guess
    kMenuPadExtraButtons = 0x780u,  // guess
    kMenuPadExtDecide = 0x800u,     // guess
    kMenuPadAnyDecide = 0x801u,     // guess
};

struct SpriteMenuClass {
    ::kernel::ps2mem::Ptr32<SpriteMenuLayer> layers;
    std::int32_t layerCount;  // guess
    std::int32_t selectLayer;
    std::uint32_t padEvent;
    std::uint32_t decidedLayer;  // guess
    std::uint32_t decidedItem;   // guess
    std::uint8_t pad18[0x4];
    std::uint32_t param;
    std::uint32_t padEventCb;  // guess
    std::uint32_t postFunc;    // guess
    std::uint32_t drawFunc;    // guess
    std::uint32_t deleteFunc;
};
static_assert(offsetof(SpriteMenuClass, layers) == 0x0);
static_assert(offsetof(SpriteMenuClass, layerCount) == 0x4);
static_assert(offsetof(SpriteMenuClass, selectLayer) == 0x8);
static_assert(offsetof(SpriteMenuClass, padEvent) == 0xC);
static_assert(offsetof(SpriteMenuClass, decidedLayer) == 0x10);
static_assert(offsetof(SpriteMenuClass, decidedItem) == 0x14);
static_assert(offsetof(SpriteMenuClass, pad18) == 0x18);
static_assert(offsetof(SpriteMenuClass, param) == 0x1C);
static_assert(offsetof(SpriteMenuClass, padEventCb) == 0x20);
static_assert(offsetof(SpriteMenuClass, postFunc) == 0x24);
static_assert(offsetof(SpriteMenuClass, drawFunc) == 0x28);
static_assert(offsetof(SpriteMenuClass, deleteFunc) == 0x2C);
static_assert(sizeof(SpriteMenuClass) == 0x30);

// Kind 0x21: CreateScriptSpriteMenuObj makes 0xC0 bytes. GetScriptSpriteMenuClass returns +0x20,
// GetSpriteMenuClass +0x90.
struct ScriptSpriteMenuObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    ScriptClassHeader scriptClassHeader20;
    SpriteMenuClass spriteMenu90;
};
static_assert(offsetof(ScriptSpriteMenuObj, header) == 0x0);
static_assert(offsetof(ScriptSpriteMenuObj, pad1C) == 0x1C);
static_assert(offsetof(ScriptSpriteMenuObj, scriptClassHeader20) == 0x20);
static_assert(offsetof(ScriptSpriteMenuObj, spriteMenu90) == 0x90);
static_assert(sizeof(ScriptSpriteMenuObj) == 0xC0);

}  // namespace manager
