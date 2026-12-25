#pragma once

#include <cstdint>
#include <cstring>
#include "../save/save_data.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/sound/sg2_voice.h"       // kernel::setSoundMode for setOptionSoundMode
#include "../player/player_start.h"             // player_start_re::resolveImport / rd32, kernel::ps2mem
#include "../../manager/sprite/sprite_menu.h"   // SpriteMenuGetSpriteMenuPartsByHash: the inline body, not just a decl
#include "../../kernel/platform/display_adapt_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "option_menu_work_struct.h"
#include "scr_sprite_param_struct.h"

void setAspect();
void graphFrameBufferReInitializeRequest(int param);  // MANAGER retail 0x40214A48

inline void handleInputWithClampedCoords(std::uint8_t* param1, std::uint8_t* param2, std::uint8_t* param3);

void setZoomKey(uint32_t);

inline void setInterestKey(int32_t key);
inline void setBossInterestKey(int32_t key);

namespace gamecore {

// _SCRStartSpriteMenuAnim canonical C++ linkage decl is in save_data.h; do not re-declare here

extern uint32_t getBossInterestKey();

extern void* getFreeModeRevControlUD();
extern void* getFreeModeRevControlLR();
extern void* getFreeModeRevAngleVelRatio();
extern void* getSightOnRevCntrlUD();

// Exact port of _optionWorkSet (PREVIEW GAMECORE 0x40112E80).
// UPGRADED: mods -- _optionWorkSet is hookable
inline void _optionWorkSet(int32_t index, int32_t value) {
    AOM_MOD_HOOK(_optionWorkSet, index, value);
    // RETAIL sect11 base 0x40233F80 + addend 0x348.
    optionFlags()[index] = value;
}

// Exact port of _optionWorkCls (PREVIEW GAMECORE 0x40112E98).
// UPGRADED: mods -- _optionWorkCls is hookable
inline void _optionWorkCls(int32_t index) {
    AOM_MOD_HOOK(_optionWorkCls, index);
    // RETAIL sect11 base 0x40233F80 + addend 0x348.
    optionFlags()[index] = 0;
}

// Exact port of setOptionSoundMode (PREVIEW GAMECORE 0x4016BEE8)
// Name invented: not in the binary
// UPGRADED: mods -- setOptionSoundMode is hookable
inline void setOptionSoundMode(int32_t soundMode) {
    AOM_MOD_HOOK(setOptionSoundMode, soundMode);
    _optionWorkSet(3, soundMode);
    ::kernel::setSoundMode(soundMode);
}

// Exact port of _optionWorkChk (PREVIEW GAMECORE 0x40112EB0).
// UPGRADED: mods -- _optionWorkChk is hookable
inline int32_t _optionWorkChk(int32_t index) {
    AOM_MOD_HOOK(_optionWorkChk, index);
    // RETAIL sect11 base 0x40233F80 + addend 0x348.
    return optionFlags()[index];
}

// Exact port of _optionWorkPtr (PREVIEW GAMECORE 0x40112EC8).
// UPGRADED: mods -- _optionWorkPtr is hookable
inline int32_t* _optionWorkPtr(int32_t index) {
    AOM_MOD_HOOK(_optionWorkPtr, index);
    // RETAIL sect11 base 0x40233F80 + addend 0x348.
    return optionFlags() + index;
}

inline void optionMenuParamSetLoadData();  // ui/option_menu_param_set_load_data.h

// Exact port of getSightOnRevCntrlLR (PREVIEW GAMECORE 0x40109D10)
// UPGRADED: mods -- getSightOnRevCntrlLR is hookable
inline void* getSightOnRevCntrlLR() {
    AOM_MOD_HOOK(getSightOnRevCntrlLR);
    // sect 5 base 0x40208DF0 + addend 0x1D0.
    return reinterpret_cast<void*>(&sightOnReverseCntrlLR());
}

// Exact port of getInterestKey (PREVIEW GAMECORE 0x401CE2A0)
// UPGRADED: mods -- getInterestKey is hookable
inline uint32_t getInterestKey() {
    AOM_MOD_HOOK(getInterestKey);
    return interestKey();
}

// Exact port of getZoomKey (PREVIEW GAMECORE 0x401CE2B0):
// UPGRADED: mods -- getZoomKey is hookable
//   Returns zoom key binding global pointer.
inline uint32_t getZoomKey() {
    AOM_MOD_HOOK(getZoomKey);
    return ::zoomKey();  // LO16 addend 0x1b98
}

// Forward declarations for KERNEL/MANAGER dependencies

// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot2() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[2]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot3() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[3]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot4() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[4]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot6() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[6]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot7() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[7]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot8() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[8]);
}
// Name invented: not in the binary
inline uint32_t& playerCtrlButtonSlot9() {
    return *reinterpret_cast<uint32_t*>(&gcGlobal()->playerControlButtonContext[9]);
}

extern std::uint32_t& playerCtrlButton0;
extern std::uint32_t& playerCtrlButton1;

// Exact port of optionMenuParamSetDefault (RETAIL GAMECORE 0x40170848)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40166690 -- vibration at 17, camera 18..22, ten button words, setAspect
// UPGRADED: mods -- optionMenuParamSetDefault is hookable
inline void optionMenuParamSetDefault() {
    AOM_MOD_HOOK(optionMenuParamSetDefault);
    using ::kernel::ps2mem::ps2ptr;
    _optionWorkSet(17, 1);
    _optionWorkSet(3, 0);
    ::manager::setVibrationEnableWorkAdrs(_optionWorkPtr(17));
    _optionWorkSet(1, *reinterpret_cast<int32_t*>(::manager::getBrightness()));
    _optionWorkSet(4, ::kernel::getScreenOffsetX());
    _optionWorkSet(5, ::kernel::getScreenOffsetY());
    _optionWorkSet(2, 0);
    _optionWorkSet(6, 0);
    ::setAspect();
    ::kernel::iosGsChangeScreenOffset();
    _optionWorkSet(18, *reinterpret_cast<int32_t*>(getFreeModeRevControlUD()));
    _optionWorkSet(19, *reinterpret_cast<int32_t*>(getFreeModeRevControlLR()));
    _optionWorkSet(20, *reinterpret_cast<int32_t*>(getFreeModeRevAngleVelRatio()));
    _optionWorkSet(21, *reinterpret_cast<int32_t*>(getSightOnRevCntrlUD()));
    _optionWorkSet(22, *reinterpret_cast<int32_t*>(getSightOnRevCntrlLR()));
    _optionWorkSet(7, gcGlobal()->playerControlButtonContext[6]);
    _optionWorkSet(8, gcGlobal()->playerControlButtonContext[2]);
    _optionWorkSet(9, gcGlobal()->playerControlButtonContext[4]);
    _optionWorkSet(10, gcGlobal()->playerControlButtonContext[3]);
    _optionWorkSet(11, gcGlobal()->playerControlButtonContext[5]);
    _optionWorkSet(12, gcGlobal()->playerControlButtonContext[7]);
    _optionWorkSet(13, gcGlobal()->playerControlButtonContext[8]);
    _optionWorkSet(14, gcGlobal()->playerControlButtonContext[9]);
    _optionWorkSet(15, gcGlobal()->playerControlButtonContext[0]);
    _optionWorkSet(16, gcGlobal()->playerControlButtonContext[1]);
}

inline void optionsUiNoteDefaults();  // ui/options_ui_backend.h

// Exact port of optionFlagInit (RETAIL GAMECORE 0x401160C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113CA0 -- the block is 136 bytes
// UPGRADED: options_ui -- the first block it leaves is kept as the new menu's Restore Defaults values
// UPGRADED: mods -- optionFlagInit is hookable
inline void optionFlagInit() {
    AOM_MOD_HOOK(optionFlagInit);
    std::memset(reinterpret_cast<void*>(optionFlags()), 0, 136);
    optionMenuParamSetDefault();
    optionsUiNoteDefaults();
}

extern "C" void aomcc_optionSetter_exec(std::uint32_t ps2CodeWord, std::int32_t value);  // link/link_bridges.h

// Exact port of optionWorkWriteToSetters (RETAIL GAMECORE 0x40170CA0), unnamed FUN_40166ac0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40166AC0 -- ten button words at option indices 7..16, keys read back
// UPGRADED: mods -- optionWorkWriteToSetters is hookable
// s0 = the option work block 0x4023BB08, s1 = 0x4022D788, the setter table of twelve R_MIPS_32 .text words.
inline void optionWorkWriteToSetters() {
    AOM_MOD_HOOK(optionWorkWriteToSetters);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kWork = cell::gamecore::optionMenuWork;
    ::gamecore::OptionMenuWork* const w = ps2ptr<::gamecore::OptionMenuWork>(kWork);
    constexpr std::uint32_t kSetters = cell::gamecore::optionSetterTable;
    for (std::uint32_t i = 0; i < 7; ++i)
        aomcc_optionSetter_exec(*ps2ptr<std::uint32_t>(kSetters + i * 4u), w->getterValues[i]);
    const std::int32_t w34 = w->buttons.option7;  // read before the copy
    // 40 bytes from work+0x1C to gcGlobalVar+0x314, the button context.
    std::memcpy(reinterpret_cast<std::uint8_t*>(&gcGlobal()->playerControlButtonContext[0]),
                reinterpret_cast<const std::uint8_t*>(&w->buttons), sizeof(::gamecore::OptionMenuButtonContext));
    _optionWorkSet(7, w34);
    _optionWorkSet(8, w->buttons.option8);
    _optionWorkSet(9, w->buttons.option9);
    _optionWorkSet(10, w->buttons.option10);
    _optionWorkSet(11, w->buttons.option11);
    _optionWorkSet(12, w->buttons.bossInterestKey);
    _optionWorkSet(13, w->buttons.zoomKey);
    _optionWorkSet(14, w->buttons.interestKey);
    _optionWorkSet(15, w->buttons.option15);
    _optionWorkSet(16, w->buttons.option16);
    ::setZoomKey(static_cast<std::uint32_t>(_optionWorkChk(13)));
    ::setInterestKey(_optionWorkChk(14));
    ::setBossInterestKey(_optionWorkChk(12));
    for (std::uint32_t i = 7; i < 12; ++i)
        aomcc_optionSetter_exec(*ps2ptr<std::uint32_t>(kSetters + i * 4u), w->getterValuesB[i - 7]);
}

extern "C" std::int32_t aomcc_optionGetter_exec(std::uint32_t ps2CodeWord);  // link/link_bridges.h

// Exact port of optionWorkReadFromGetters (RETAIL GAMECORE 0x40170B60), unnamed FUN_40166980
// Name invented: not in the binary
// UPGRADED: mods -- optionWorkReadFromGetters is hookable
// s1 = 0x4022D750, the getter table of twelve R_MIPS_32 .text words; s0 = the option work block.
inline void optionWorkReadFromGetters() {
    AOM_MOD_HOOK(optionWorkReadFromGetters);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kWork = cell::gamecore::optionMenuWork;
    ::gamecore::OptionMenuWork* const w = ps2ptr<::gamecore::OptionMenuWork>(kWork);
    constexpr std::uint32_t kGetters = cell::gamecore::optionGetterTable;
    for (std::uint32_t i = 0; i < 7; ++i)
        w->getterValues[i] = aomcc_optionGetter_exec(*ps2ptr<std::uint32_t>(kGetters + i * 4u));
    // 40 bytes from gcGlobalVar+0x314, the button context, to work+0x1C.
    std::memcpy(&w->buttons, reinterpret_cast<const std::uint8_t*>(&gcGlobal()->playerControlButtonContext[0]), 40);
    w->buttons.zoomKey = static_cast<std::int32_t>(getZoomKey());
    w->buttons.interestKey = static_cast<std::int32_t>(getInterestKey());
    w->buttons.bossInterestKey = static_cast<std::int32_t>(getBossInterestKey());
    for (std::uint32_t i = 7; i < 12; ++i)
        w->getterValuesB[i - 7] = aomcc_optionGetter_exec(*ps2ptr<std::uint32_t>(kGetters + i * 4u));
}

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);
void SpriteMenuSetDispFlag(std::uintptr_t, std::uintptr_t, int);
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t, std::uintptr_t);
void SpriteMenuSetLayer(std::uintptr_t, std::uintptr_t);
}

}  // exit namespace gamecore
namespace manager {
void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId);
// Added for optionMenuCommandHandler (0x401670b8) — these are inline in body fragments
// that arrive inside namespace manager when included through collision_and_character_includes.h's chain.
uint32_t SpriteMenuGetSelectLayer(uint8_t* obj);
void SpriteMenuSetSelectSubMenuId(uint8_t* spriteObj, uint32_t subMenuId);
inline uint32_t SpriteMenuGetSelectMenuMode(uint8_t* obj);  // MANAGER 0x4028EF08
inline int SpriteMenuGetPartsDefValueByHashStr(uint8_t* menuObjPtr, const char* layerName,
                                               const char* partsName);  // sprite/sprite_menu_ops.h
inline void SpriteMenuSetPartsDefValueByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName,
                                                int value);  // sprite/sprite_menu_ops.h
inline int SpriteMenuSetSliderValueByHashStr(int menuObjPtr, const char* layerName, const char* partsName,
                                             int value);                // sprite/sprite_menu_ops.h
inline uint32_t SpriteMenuGetLayerByHash(uint8_t* obj, uint32_t hash);  // sprite/sprite_menu_getters.h
inline void SpriteMenuSetMenuDispFlag(uint8_t* obj, int layerIdx, int menuId,
                                      int show);  // sprite/sprite_menu_setters.h
}
namespace gamecore {

extern void scrRunM(int count);

inline void controllerAlertDisable(int32_t enable);  // gameflow/gameflow_controls.h

// The option script's work block (RETAIL optionMenuScript sp+0..0x1F): [0] menu object, [1]/[2] screen-offset
// deltas, [3] state, [4] extra POST flags, [5] (float) pad-hold start, [6] (float) progressive-test start,
// [7] the caller's done-flag address.
// Option cells: 0x4022D7C0 pointers into the option work, 0x4022D7F8 the 16 key codes, 0x4022D838 the ten
// OPTIONS_CHANGE_BUTTONn names, 0x402306E0 the ten button-context words, 0x4023BB60 the code inverse.

// Exact port of optionTopPadEvent (RETAIL GAMECORE 0x40170E70)
// Name invented: not in the binary
inline void optionTopPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    auto leave = [&]() {
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 0);  // "OPTION_TOP"
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionBg), 0);   // "OPTION_BG"
        work[3] = 3;
        optionWorkWriteToSetters();
    };
    if ((flags & ::manager::kMenuPadDecide) != 0) {
        const std::uint32_t id = static_cast<std::uint32_t>(idx);
        if (id >= 13u || (id >= 2u && id <= 10u && id != 8u)) {
            const std::uint32_t cell = optionWorkCellTable()[id];
            if (cell != 0)
                ::manager::SpriteMenuSetSelectSubMenuId(o, *ps2ptr<std::uint32_t>(cell));
            return;
        }
        switch (id) {
        case 0:
        case 8:
            ::manager::SpriteMenuSetSelectSubMenuId(o, *ps2ptr<std::uint32_t>(optionWorkCellTable()[id]));
            return;
        case 1:
            SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 0);
            SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strScrPosCursor), 1);  // "SCR_POS_CURSOR"
            SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strScrPosCursor));
            return;
        case 11: {
            SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 0);
            const std::uint32_t first = optionButtonKeyCodes()[0];
            for (std::uint32_t code = 0; code < 16u; ++code) {
                if (first == code) {
                    optionButtonAssign()[code] = 0;
                    continue;
                }
                for (std::uint32_t j = 1; j < 16u; ++j)
                    if (optionButtonKeyCodes()[j] == code) {
                        optionButtonAssign()[code] = j;
                        break;
                    }
            }
            for (std::uint32_t i = 0; i < 10u; ++i)
                ::manager::SpriteMenuSetPartsDefValueByHashStr(
                    o, ps2ptr<const char>(cell::gamecore::strButtonConfig),  // "BUTTON_CONFIG"
                    ps2ptr<const char>(optionButtonNameTable()[i]),
                    static_cast<int>(optionButtonKeyCodes()[*ps2ptr<std::uint32_t>(optionButtonCellPtrs()[i])]));
            SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strButtonConfig), 1);
            SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strButtonConfig));
            return;
        }
        default:  // 12
            leave();
            return;
        }
    }
    if ((flags & ::manager::kMenuPadCancel) != 0) {
        if (::manager::SpriteMenuGetSelectMenuMode(o) == 1u)
            return;
        leave();
        return;
    }
    if ((flags & ::manager::kMenuPadStart) == 0)
        return;
    if (::manager::SpriteMenuGetSelectMenuMode(o) == 1u)
        return;
    ::manager::sePlaySystemSound(
        static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_cancel"))));
    leave();
    if (work[7] != 0)
        *ps2ptr<std::uint32_t>(work[7]) = 1;
}

// Exact port of optionScreenPosPadEvent (RETAIL GAMECORE 0x40171218)
// Name invented: not in the binary
// Decide or cancel both keep the screen offset moved so far and return to OPTION_TOP.
inline void optionScreenPosPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags) {
    using ::kernel::ps2mem::ps2ptr;
    const char* se;
    if ((flags & ::manager::kMenuPadDecide) != 0)
        se = "SeList_decide";
    else if ((flags & ::manager::kMenuPadCancel) != 0)
        se = "SeList_cancel";
    else
        return;
    ::manager::sePlaySystemSound(
        static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(se))));
    std::uint32_t* const opt = &optionMenuWork();
    opt[1] += work[1];
    opt[2] += work[2];
    work[1] = 0;
    work[2] = 0;
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strScrPosCursor), 0);  // "SCR_POS_CURSOR"
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 1);     // "OPTION_TOP"
    SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strOptionTop));
    aomcc_optionSetter_exec(optionSetterTable()[1], static_cast<std::int32_t>(opt[1]));
    aomcc_optionSetter_exec(optionSetterTable()[2], static_cast<std::int32_t>(opt[2]));
    ::kernel::iosGsChangeScreenOffset();
}

// Exact port of optionProgressiveTestPadEvent (RETAIL GAMECORE 0x401716E0)
// Name invented: not in the binary
// PROGRESSIVE_TEST's handler: either answer or cancel drops back to interlace and OPTION_TOP; "keep" (idx 1)
// leaves the progressive state alone.
inline void optionProgressiveTestPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                          std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    auto toTop = [&]() {
        controllerAlertDisable(0);
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strProgressiveTest), 0);  // "PROGRESSIVE_TEST"
        SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strOptionTop));              // "OPTION_TOP"
        work[4] &= ~4u;
    };
    if ((flags & ::manager::kMenuPadDecide) != 0) {
        if (idx == 1) {
            toTop();
            return;
        }
        if (idx != 0)
            return;
    } else if ((flags & ::manager::kMenuPadCancel) == 0) {
        return;
    }
    toTop();
    *reinterpret_cast<float*>(&work[5]) = (gcGlobal()->systemTime - 3.0f) + 1.0f;
    if (::kernel::getProgressiveMode() != 0) {
        ::kernel::getGSState().progressive = false;
        ::graphFrameBufferReInitializeRequest(
            static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect)));
    }
    subMenuIdMirrorSlot3() = 0;
    ::manager::SpriteMenuSetSelectSubMenuId(reinterpret_cast<std::uint8_t*>(obj), 0);
}

// Exact port of optionProgressiveAlertPadEvent (RETAIL GAMECORE 0x40171430)
// Name invented: not in the binary
// PROGRESSIVE_ALERT: "yes" switches to progressive and opens PROGRESSIVE_TEST, "no" or cancel go back.
inline void optionProgressiveAlertPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags,
                                           std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    const int setAspect =
        static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect));
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    if ((flags & ::manager::kMenuPadDecide) != 0 && idx == 0) {
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strProgressiveAlert), 0);  // "PROGRESSIVE_ALERT"
        controllerAlertDisable(1);
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strProgressiveTest), 1);  // "PROGRESSIVE_TEST"
        SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strProgressiveTest));
        ::manager::SpriteMenuSetSelectMenuId(o, 0);
        *reinterpret_cast<float*>(&work[5]) = gcGlobal()->systemTime;
        if (::kernel::getProgressiveMode() != 1) {
            ::kernel::getGSState().progressive = true;
            ::graphFrameBufferReInitializeRequest(setAspect);
        }
        subMenuIdMirrorSlot3() = 1;
        ::manager::SpriteMenuSetSelectSubMenuId(o, 1);
        *reinterpret_cast<float*>(&work[6]) = gcGlobal()->systemTime;
        return;
    }
    if ((flags & ::manager::kMenuPadDecide) != 0 ? idx != 1 : (flags & ::manager::kMenuPadCancel) == 0)
        return;
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strProgressiveAlert), 0);
    SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strOptionTop));  // "OPTION_TOP"
    work[4] &= ~4u;
    if (::kernel::getProgressiveMode() != 0) {
        ::kernel::getGSState().progressive = false;
        ::graphFrameBufferReInitializeRequest(setAspect);
    }
    subMenuIdMirrorSlot3() = 0;
    ::manager::SpriteMenuSetSelectSubMenuId(o, 0);
}

// Exact port of optionButtonConfigPadEvent (RETAIL GAMECORE 0x40171948)
// Name invented: not in the binary
// BUTTON_CONFIG: idx 10 restores the default context, 11 (or cancel) stores the layout and returns to
// OPTION_TOP, any other row opens BUTTON_SELECT_WINDOW on that row's code.
inline void optionButtonConfigPadEvent(std::uintptr_t obj, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    const char* const kButtonConfig = ps2ptr<const char>(cell::gamecore::strButtonConfig);
    auto name = [](std::uint32_t i) { return ps2ptr<const char>(optionButtonNameTable()[i]); };
    auto slot = [](std::uint32_t i) { return optionButtonCellPtrs()[i]; };
    auto store = [&]() {
        for (std::uint32_t i = 0; i < 10u; ++i) {
            const int v = ::manager::SpriteMenuGetPartsDefValueByHashStr(o, kButtonConfig, name(i));
            *ps2ptr<std::uint32_t>(slot(i)) = optionButtonAssign()[static_cast<std::uint32_t>(v)];
        }
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strButtonConfig), 0);
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 1);  // "OPTION_TOP"
        SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strOptionTop));
    };
    if ((flags & ::manager::kMenuPadDecide) == 0) {
        if ((flags & ::manager::kMenuPadCancel) != 0)
            store();
        return;
    }
    if (idx == 10) {
        std::memcpy(ps2ptr<std::uint8_t>(cell::gamecore::optionMenuButtons),
                    ps2ptr<const std::uint8_t>(::kernel::xff_import::rd32(
                        ::kernel::xff_import::resolveImport("PlayerControlButtonContext_control_default"))),
                    40);
        const std::uint32_t first = optionButtonKeyCodes()[0];
        for (std::uint32_t code = 0; code < 16u; ++code) {
            if (first == code) {
                optionButtonAssign()[code] = 0;
                continue;
            }
            for (std::uint32_t j = 1; j < 16u; ++j)
                if (optionButtonKeyCodes()[j] == code) {
                    optionButtonAssign()[code] = j;
                    break;
                }
        }
        for (std::uint32_t i = 0; i < 10u; ++i)
            ::manager::SpriteMenuSetPartsDefValueByHashStr(
                o, kButtonConfig, name(i), static_cast<int>(optionButtonKeyCodes()[*ps2ptr<std::uint32_t>(slot(i))]));
        return;
    }
    if (idx == 11) {
        store();
        return;
    }
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strButtonSelectWindow), 1);  // "BUTTON_SELECT_WINDOW"
    SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strButtonSelectWindow));
    ::manager::SpriteMenuSetSelectMenuId(
        o, optionButtonKeyCodes()[*ps2ptr<std::uint32_t>(slot(static_cast<std::uint32_t>(idx)))]);
}

// Exact port of optionButtonConfigSwap (RETAIL GAMECORE 0x40171E78)
// Name invented: not in the binary
// Gives the selected BUTTON_CONFIG row the chosen code; the row that held it takes the old one.
inline void optionButtonConfigSwap(std::uintptr_t obj, std::intptr_t value) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    const char* const kButtonConfig = ps2ptr<const char>(cell::gamecore::strButtonConfig);
    const std::uint32_t layer = ::manager::SpriteMenuGetLayerByHash(o, ::kernel::MakeStrHashValue(kButtonConfig));
    auto rowName = [&]() {
        const std::int32_t row =
            static_cast<std::int32_t>(ps2ptr<::manager::SpriteMenuLayer>(layer)->selectFlags << 11) >> 22;
        return ps2ptr<const char>(optionButtonNameTable()[static_cast<std::uint32_t>(row)]);
    };
    const int old = ::manager::SpriteMenuGetPartsDefValueByHashStr(o, kButtonConfig, rowName());
    for (std::uint32_t i = 0; i < 10u; ++i) {
        const char* const n = ps2ptr<const char>(optionButtonNameTable()[i]);
        if (::manager::SpriteMenuGetPartsDefValueByHashStr(o, kButtonConfig, n) == static_cast<int>(value)) {
            ::manager::SpriteMenuSetPartsDefValueByHashStr(o, kButtonConfig, n, old);
            break;
        }
    }
    ::manager::SpriteMenuSetPartsDefValueByHashStr(o, kButtonConfig, rowName(), static_cast<int>(value));
}

// Exact port of optionMenuPadEvent (RETAIL GAMECORE 0x40171FA0)
// Name invented: not in the binary
// optionMenuScript's event callback: routes by the selected layer.
inline void optionMenuPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto selectedIs = [&](std::uint32_t str) {
        const std::uint32_t sel = ::manager::SpriteMenuGetSelectLayer(o);
        return sel == static_cast<std::uint32_t>(
                          SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str))));
    };
    if (selectedIs(cell::gamecore::strOptionTop)) {  // "OPTION_TOP"
        optionTopPadEvent(obj, work, flags, idx);
        return;
    }
    if (selectedIs(cell::gamecore::strScrPosCursor)) {  // "SCR_POS_CURSOR"
        optionScreenPosPadEvent(obj, work, flags);
        return;
    }
    if (selectedIs(cell::gamecore::strProgressiveAlert)) {  // "PROGRESSIVE_ALERT"
        optionProgressiveAlertPadEvent(obj, work, flags, idx);
        return;
    }
    if (selectedIs(cell::gamecore::strProgressiveTest)) {  // "PROGRESSIVE_TEST"
        optionProgressiveTestPadEvent(obj, work, flags, idx);
        return;
    }
    if (selectedIs(cell::gamecore::strButtonConfig)) {  // "BUTTON_CONFIG"
        optionButtonConfigPadEvent(obj, flags, idx);
        return;
    }
    if (!selectedIs(cell::gamecore::strButtonSelectWindow))  // "BUTTON_SELECT_WINDOW"
        return;
    if ((flags & (::manager::kMenuPadDecide | ::manager::kMenuPadCancel)) == 0)
        return;
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strButtonSelectWindow), 0);
    SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strButtonConfig), 1);
    SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strButtonConfig));
    optionButtonConfigSwap(obj, idx);
}

// Exact port of optionMenuStateMachine (RETAIL GAMECORE 0x40172938)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401684C0 -- priorities 4/3, slider values by name, no exit flag
// UPGRADED: display_options -- OPTION_TOP's screen-ratio (menu 2) and progressive (menu 3) entries are hidden
// UPGRADED: mods -- optionMenuStateMachine is hookable
inline uint32_t optionMenuStateMachine(std::uintptr_t obj, std::uintptr_t cls, std::uint32_t* work) {
    AOM_MOD_HOOK(optionMenuStateMachine, obj, cls, work);
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str)));
    };
    switch (work[3]) {
    case 1:
        ::manager::SpriteSubMenuSetPadEventCallback(
            o, static_cast<int>(layerOf(cell::gamecore::strOptionTop)),  // "OPTION_TOP"
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nicoEntityStateDispatcher));
        ::manager::SpriteMenuSetLayerPriorityAllLayer(static_cast<int32_t>(obj), 4);
        ::manager::SpriteMenuSetLayerPriority(o, static_cast<int>(layerOf(cell::gamecore::strOptionBg)),
                                              3u);  // "OPTION_BG"
        ::manager::SpriteMenuSetSliderValueByHashStr(
            static_cast<int>(obj), ps2ptr<const char>(cell::gamecore::strOptionTop),
            ps2ptr<const char>(cell::gamecore::strOptionsSliderBrightness),  // "OPTIONS_SLIDER_BRIGHTNESS"
            *ps2ptr<std::int32_t>(optionWorkCellTable()[0]));
        ::manager::SpriteMenuSetSliderValueByHashStr(
            static_cast<int>(obj), ps2ptr<const char>(cell::gamecore::strOptionTop),
            ps2ptr<const char>(cell::gamecore::strOptionsSliderCamContSpeed),  // "OPTIONS_SLIDER_CAMCONTSPEED"
            *ps2ptr<std::int32_t>(optionWorkCellTable()[8]));
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionBg), 1);
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strOptionTop), 1);
        SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strOptionTop));
        if (!::kernel::platform::DisplayAdaptBackend::showDisplayOptions()) {
            ::manager::SpriteMenuSetMenuDispFlag(o, static_cast<int>(layerOf(cell::gamecore::strOptionTop)), 2, 0);
            ::manager::SpriteMenuSetMenuDispFlag(o, static_cast<int>(layerOf(cell::gamecore::strOptionTop)), 3, 0);
        }
        work[3] = 2;
        return 0;
    case 2:
        ::handleInputWithClampedCoords(o, reinterpret_cast<std::uint8_t*>(cls), reinterpret_cast<std::uint8_t*>(work));
        return 0;
    case 3:
        if (::manager::SpriteMenuIsFadeCheckSelectLayer(o) != 0)
            return 0;
        work[3] = 0;
        return 1;
    default:
        return 0;
    }
}

// Sprite-menu class POST (cls+0x24) / DRAW (cls+0x28) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

inline void ScrSpriteParamSetup(void*, void*);
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam*, void*);
inline void scrRun();
inline bool optionsUiEnabled();                                                              // ui/options_ui_backend.h
inline uint32_t optionsUiStep(std::uintptr_t obj, std::uintptr_t cls, std::uint32_t* work);  // same
// Exact port of optionMenuScript (RETAIL GAMECORE 0x40172B18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40168760 -- the retail work block and callback 0x40171FA0, class +0x24/+0x28
// UPGRADED: options_ui -- the tabbed host menu's step runs in place of optionMenuStateMachine
// UPGRADED: mods -- optionMenuScript is hookable
inline void optionMenuScript(void* menuWork) {
    AOM_MOD_HOOK(optionMenuScript, menuWork);
    using ::kernel::ps2mem::ps2ptr;

    const std::uint32_t thread = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    float texTime = 0.0f;
    const std::uintptr_t cls = reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(thread));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    alignas(8)::gamecore::ScrSpriteParam frame;
    ScrSpriteParamSetup(&frame, menuWork);

    // The work block's address is the POST's a3, stored as a 4-byte word: it lives in the PS2 arena.
    static thread_local const std::uintptr_t s_work = ::kernel::ps2mem::createPartition(0x20, 0x10);
    std::uint32_t* const work = reinterpret_cast<std::uint32_t*>(s_work);
    const float now = gcGlobal()->systemTime;
    work[3] = 1;
    work[1] = 0;
    work[2] = 0;
    work[4] = 0;
    *reinterpret_cast<float*>(&work[6]) = now;
    *reinterpret_cast<float*>(&work[5]) = now - 3.0f;
    work[0] = thread;
    work[7] = frame.argCell;
    if (frame.argCell != 0)
        *ps2ptr<std::uint32_t>(frame.argCell) = 0;
    optionWorkReadFromGetters();
    void* const mop =
        ::manager::texSearchMopByName(ps2ptr<const char>(cell::gamecore::strMenuSandstorm));  // "menu_sandstorm"

    const std::uint32_t cb =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::optionMenuPadEvent);
    const bool hostUi = optionsUiEnabled();
    for (;;) {
        const std::uint32_t held = (3.0f <= gcGlobal()->systemTime - *reinterpret_cast<float*>(&work[5])) ? 1u : 0u;
        if ((hostUi ? optionsUiStep(thread, cls, work) : optionMenuStateMachine(thread, cls, work)) != 0)
            break;
        aomcc_spriteMenu_execPost(clsObj->postFunc, thread, held | work[4], cb, static_cast<std::uint32_t>(s_work),
                                  gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, thread);
        texTime = ::manager::texAnimationOne(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(mop)), texTime,
                                             gcGlobal()->systemDelta);
        scrRun();
    }
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

// Exact port of gOptionMcLoad (RETAIL GAMECORE 0x40115EF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40113A80 -- the block is 136 bytes
// UPGRADED: mods -- gOptionMcLoad is hookable
inline int32_t gOptionMcLoad(int32_t mcWork) {
    AOM_MOD_HOOK(gOptionMcLoad, mcWork);
    std::uint8_t* const block = reinterpret_cast<std::uint8_t*>(_optionWorkPtr(0));
    alignas(8) std::uint8_t backup[136];
    std::memcpy(backup, block, sizeof(backup));
    const int32_t result =
        ::manager::mcRead(mcWork, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(block)), 136);
    if (result == 0) {
        optionMenuParamSetLoadData();
    } else {
        std::memcpy(block, backup, sizeof(backup));
    }
    return result;
}

}  // namespace gamecore

#include "../nico/nico_common.h"
#include "option_camera_control_accessors.h"
#include "map_menu.h"
#include <cstdint>
#include "title_menu_items.h"

#include "../boss/boss_common.h"
#include "../save/gstat_save.h"
#include "title_menu_items.h"
#include "options_ui_backend.h"
#include "boot_screens_backend.h"
// === end transitional wrapper ===
