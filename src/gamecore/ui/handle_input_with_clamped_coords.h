#pragma once

#include <cstdint>
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"

void graphFrameBufferReInitializeRequest(int param);  // MANAGER retail 0x40214A48
namespace gamecore {
inline void controllerAlertDisable(int32_t enable);  // gameflow/gameflow_controls.h
}

// Exact port of handleInputWithClampedCoords (RETAIL GAMECORE 0x401724E8), unnamed FUN_40168140
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40168140 -- OPTION_TOP dims unchosen parts inline, offsets clamp to
// +-10, the progressive test times out through setAspect
// optionMenuScript's state-2 step: a0 = obj, a1 = the menu class, a2 = the script's work block.
// UPGRADED: mods -- handleInputWithClampedCoords is hookable
inline void handleInputWithClampedCoords(uint8_t* param1, uint8_t* param2, uint8_t* param3) {
    AOM_MOD_HOOK(handleInputWithClampedCoords, param1, param2, param3);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kOptionTop = cell::gamecore::strOptionTop;                    // "OPTION_TOP"
    constexpr uint32_t kButtonSelectWindow = cell::gamecore::strButtonSelectWindow;  // "BUTTON_SELECT_WINDOW"
    constexpr uint32_t kScrPosCursor = cell::gamecore::strScrPosCursor;              // "SCR_POS_CURSOR"
    constexpr uint32_t kProgressiveAlert = cell::gamecore::strProgressiveAlert;      // "PROGRESSIVE_ALERT"
    constexpr uint32_t kProgressiveTest = cell::gamecore::strProgressiveTest;        // "PROGRESSIVE_TEST"
    constexpr uint32_t kWork = cell::gamecore::optionMenuWork;
    constexpr uint32_t kSetters = cell::gamecore::optionSetterTable;
    constexpr uint32_t kCells = cell::gamecore::optionWorkCellTable;

    const std::uintptr_t obj = reinterpret_cast<std::uintptr_t>(param1);
    int32_t* const w = reinterpret_cast<int32_t*>(param3);
    auto selectedIs = [&](uint32_t str) {
        const uint32_t sel = ::manager::SpriteMenuGetSelectLayer(param1);
        return sel ==
               static_cast<uint32_t>(::SpriteMenuGetLayerNoByHash(
                   obj, ::kernel::MakeStrHashValue(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(str)))));
    };
    auto layerOf = [&](uint32_t str) {
        return ::SpriteMenuGetLayerNoByHash(
            obj, ::kernel::MakeStrHashValue(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(str))));
    };

    if (selectedIs(kOptionTop)) {
        // Each part with a cell index (rec+0x14) and a value (rec+0x18) shows full alpha when its cell holds
        // that value and half alpha otherwise.
        const ::manager::SpriteMenuClass* const cls = reinterpret_cast<const ::manager::SpriteMenuClass*>(param2);
        const ::manager::SpriteMenuLayer* const layer = ps2ptr<const ::manager::SpriteMenuLayer>(
            cls->layers.addr + static_cast<uint32_t>(cls->selectLayer) * 0x44u);
        uint32_t st = layer->state;
        if ((st & ::manager::kSpriteLayerStateMask) == 0 ||
            ((st >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask) == 0)
            return;
        int32_t i = 0;
        do {
            ::manager::SpriteMenuPartsParam* const entry =
                ps2ptr<::manager::SpriteMenuPartsParam>(layer->parts.addr + static_cast<uint32_t>(i) * 28u);
            const ::manager::SpriteMenuPartsDef* const rec =
                ps2ptr<const ::manager::SpriteMenuPartsDef>(entry->partsDef);
            const int32_t cellIdx = static_cast<int32_t>(rec->selectId);
            const int32_t value = static_cast<int32_t>(rec->subSelectId);
            if (cellIdx != -1 && value != -1 && (rec->flags & ::manager::kMenuPartValue) == 0) {
                const uint32_t cell = *ps2ptr<uint32_t>(kCells + static_cast<uint32_t>(cellIdx) * 4u);
                if (cell != 0) {
                    entry->fade = *ps2ptr<int32_t>(cell) == value ? 1.0f : 0.5f;
                    st = layer->state;
                }
            }
            ++i;
        } while (i < static_cast<int32_t>((st >> ::manager::kSpriteLayerPartCountShift) &
                                          ::manager::kSpriteLayerPartCountMask));
        return;
    }
    if (selectedIs(kScrPosCursor)) {
        const uint32_t pad = ::manager::SpriteMenuGetPadEvent(param1);
        const int32_t x0 = w[1];  // s3
        const int32_t y0 = w[2];  // s4
        int32_t x = x0;           // a1
        int32_t y = y0;           // a0
        if ((pad & ::manager::kMenuPadUp) != 0) {
            y = y0 - 1;
            w[2] = y;
        }
        if ((pad & ::manager::kMenuPadDown) != 0) {
            y = y + 1;
            w[2] = y;
        }
        if ((pad & ::manager::kMenuPadLeft) != 0) {
            x = x0 - 1;
            w[1] = x;
        }
        if ((pad & ::manager::kMenuPadRight) != 0) {
            x = x + 1;
            w[1] = x;
        }
        const int32_t* const opt = ps2ptr<int32_t>(kWork);
        if (opt[1] + x < -10) {
            x = -10 - opt[1];
            w[1] = x;
        }
        if (!(opt[1] + x < 11)) {
            x = 10 - opt[1];
            w[1] = x;
        }
        if (opt[2] + y < -10) {
            y = -10 - opt[2];
            w[2] = y;
        }
        if (!(opt[2] + y < 11))
            w[2] = 10 - opt[2];
        ::gamecore::aomcc_optionSetter_exec(*ps2ptr<uint32_t>(kSetters + 4u), opt[1] + x);
        ::gamecore::aomcc_optionSetter_exec(*ps2ptr<uint32_t>(kSetters + 8u), opt[2] + w[2]);
        if (x0 != w[1] || y0 != w[2])
            ::kernel::iosGsChangeScreenOffset();
        return;
    }
    if (selectedIs(kButtonSelectWindow) || selectedIs(kProgressiveAlert) || !selectedIs(kProgressiveTest))
        return;
    const float now = gcGlobal()->systemTime;
    if (!(15.0f <= now - reinterpret_cast<const float*>(w)[6]))
        return;
    ::gamecore::controllerAlertDisable(0);
    ::SpriteMenuSetDispFlag(obj, layerOf(kProgressiveTest), 0);
    ::SpriteMenuSetLayer(obj, layerOf(kOptionTop));
    w[4] = static_cast<int32_t>(static_cast<uint32_t>(w[4]) & ~4u);
    reinterpret_cast<float*>(w)[5] = (gcGlobal()->systemTime - 3.0f) + 1.0f;
    if (::kernel::getProgressiveMode() != 0) {
        ::kernel::getGSState().progressive = false;
        ::graphFrameBufferReInitializeRequest(
            static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect)));
    }
    subMenuIdMirrorSlot3() = 0;
    ::manager::SpriteMenuSetSelectSubMenuId(param1, 0);
}
