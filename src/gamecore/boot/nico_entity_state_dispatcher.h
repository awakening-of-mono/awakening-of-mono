#pragma once

#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace manager {
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
}  // namespace manager
namespace gamecore {
inline void optionWorkWriteToSetters();  // 0x40170CA0, ui/option.h
}  // namespace gamecore
namespace manager {
void SpriteMenuSetSelectSubMenuId(uint8_t* spriteObj, uint32_t subMenuId);
inline void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId);  // sprite/sprite_menu_setters.h
inline void SpriteMenuSetSelectMenuMode(void* obj, int mode);          // sprite/sprite.h
inline uint32_t SpriteMenuGetSelectSubMenuId(uint8_t* obj);            // sprite/sprite_menu_getters.h
}
extern "C" void SpriteMenuSetLayer(std::uintptr_t mgr, std::uintptr_t newLayer);  // 0x4028E450
void graphFrameBufferReInitializeRequest(int param);                              // MANAGER retail 0x40214A48
namespace gamecore {

// Exact port of nicoEntityStateDispatcher (RETAIL GAMECORE 0x40172290), unnamed FUN_40167e18
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40167E18 -- decide is ignored, progressive off through setAspect
// UPGRADED: mods -- nicoEntityStateDispatcher is hookable
// optionMenuScript's OPTION_TOP sub-menu callback: a0 = obj, a1 = the option script's work block, a2 = pad
// mask, a3 = menu id, t0 = the new value. 0x4022D7C0 holds PS2 addresses of option work cells.
inline void nicoEntityStateDispatcher(uint64_t menuObj, int* menuWork, uint64_t inputFlags, int64_t stateIndex,
                                      uint32_t stateValue) {
    AOM_MOD_HOOK(nicoEntityStateDispatcher, menuObj, menuWork, inputFlags, stateIndex, stateValue);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kTable = cell::gamecore::optionWorkCellTable;
    if ((inputFlags & ::manager::kMenuPadDecide) != 0 || (inputFlags & ::manager::kMenuPadHorizontal) == 0)
        return;
    uint8_t* const obj = reinterpret_cast<uint8_t*>(menuObj);
    auto layerOf = [&](uint32_t str) {
        return SpriteMenuGetLayerNoByHash(menuObj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    if (static_cast<int64_t>(static_cast<int32_t>(::manager::SpriteMenuGetSelectLayer(obj))) !=
        static_cast<int64_t>(layerOf(cell::gamecore::strOptionTop)))  // "OPTION_TOP"
        return;

    if (stateIndex == 3) {
        const uint32_t cell = ps2ptr<uint32_t>(kTable)[3];
        if (cell != 0)
            *ps2ptr<uint32_t>(cell) = ::manager::SpriteMenuGetSelectSubMenuId(obj);
        ::manager::SpriteMenuSetSelectMenuMode(obj, 0);
        // A null cell reads page 0, as the binary's `lw v1,0(v0)` does.
        if (*ps2ptr<int32_t>(ps2ptr<uint32_t>(kTable)[3]) == 1) {
            menuWork[4] |= 4;
            ::SpriteMenuSetLayer(static_cast<std::uintptr_t>(menuObj),
                                 layerOf(cell::gamecore::strProgressiveAlert));  // "PROGRESSIVE_ALERT"
            SpriteMenuSetDispFlag(menuObj, layerOf(cell::gamecore::strProgressiveAlert), 1);
            ::manager::SpriteMenuSetSelectMenuId(obj, 1u);
            return;
        }
        *reinterpret_cast<float*>(&menuWork[5]) = (gcGlobal()->systemTime - 3.0f) + 1.0f;
        if (::kernel::getProgressiveMode() != 0) {
            ::kernel::getGSState().progressive = false;
            ::graphFrameBufferReInitializeRequest(
                static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect)));
        }
        subMenuIdMirrorSlot3() = 0;
        ::manager::SpriteMenuSetSelectSubMenuId(obj, 0);
        return;
    }
    const uint32_t slot = kTable + static_cast<uint32_t>(stateIndex) * 4u;
    if (stateIndex == 0 || stateIndex == 8) {
        if (*ps2ptr<uint32_t>(slot) != 0)
            *ps2ptr<uint32_t>(*ps2ptr<uint32_t>(slot)) = stateValue;
        optionWorkWriteToSetters();
        return;
    }
    if (*ps2ptr<uint32_t>(slot) == 0)
        return;
    const uint32_t id = ::manager::SpriteMenuGetSelectSubMenuId(obj);
    *ps2ptr<uint32_t>(*ps2ptr<uint32_t>(slot)) = id;
}
}  // namespace gamecore
