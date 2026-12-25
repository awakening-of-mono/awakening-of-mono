#pragma once
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);
void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);
}
namespace gamecore {
inline void OptionMenuStart(uintptr_t menuAnim, uintptr_t work2);
void scrRun();
}  // namespace gamecore

// Exact port of handleSpriteMenuStateTransition (RETAIL GAMECORE 0x401C4418)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AF538 -- waits for the fades, START resumes, state 16 runs the options
// UPGRADED: mods -- handleSpriteMenuStateTransition is hookable
// taState is g_TimeAttack + 4: [0] the state, [2] the menu flags.
inline uint32_t handleSpriteMenuStateTransition(uintptr_t spriteMenu, int32_t* taState) {
    AOM_MOD_HOOK(handleSpriteMenuStateTransition, spriteMenu, taState);
    namespace pm = ::kernel::ps2mem;
    std::uint8_t* const obj = reinterpret_cast<std::uint8_t*>(spriteMenu);
    auto hidePause = [&]() {
        const uintptr_t h = ::kernel::MakeStrHashValue(
            pm::ps2ptr<const char>(cell::gamecore::strTimeAttackPauseMenu));  // "TIME_ATTACK_PAUSE"
        ::manager::SpriteMenuSetDispFlag(spriteMenu, ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, h), 0);
    };
    if (::manager::SpriteMenuIsFadeCheckAllLayer(obj) != 0)
        return 0;
    if ((::manager::padManagerData()->state.pressed & ::kernel::kIosPadStart) != 0)
        taState[0] = 9;
    switch (taState[0]) {
    case 3:
        hidePause();
        setMenuStateThreeAndRestart();
        return 1;
    case 4:
        hidePause();
        setMenuStateFourAndRestart();
        return 1;
    case 9:
        hidePause();
        return 1;
    case 13:
        if (::manager::SpriteMenuIsFadeCheckAllLayer(obj) == 0) {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(static_cast<uint32_t>(spriteMenu)), 0);
            return 1;
        }
        break;
    case 16: {
        static thread_local const std::uintptr_t s_done = pm::createPartition(16, 0x10);
        std::int32_t* const done = reinterpret_cast<std::int32_t*>(s_done);
        *done = 0;
        ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(spriteMenu))));
        ::gamecore::OptionMenuStart(s_done, 0);
        while (*done == 0) {
            aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<std::uint32_t>(spriteMenu));
            ::gamecore::scrRun();
        }
        taState[0] = 2;
        break;
    }
    default:
        break;
    }
    const uint32_t flags = static_cast<uint32_t>(taState[2]);
    if ((flags & 4) == 0)
        return 0;
    taState[2] = static_cast<int32_t>(flags & 0xfffffffbU);
    hidePause();
    return 1;
}

// Exact port of handleMenuStateFlags (RETAIL GAMECORE 0x401C45E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AF698 -- g_TimeAttack fields at +4 (one word inserted at +0); taState is g_TimeAttack + 4
// UPGRADED: mods -- handleMenuStateFlags is hookable
inline uint32_t handleMenuStateFlags(uintptr_t spriteMenu, int32_t* taState) {
    AOM_MOD_HOOK(handleMenuStateFlags, spriteMenu, taState);
    int32_t state = taState[0];
    if (state == 10) {
        uintptr_t value = ::kernel::MakeStrHashValue(
            ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));  // "TIME_ATTACK_END"
        value = ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, value);
        ::manager::SpriteMenuSetDispFlag(spriteMenu, value, 0);
        clearMenuFlagAndRestartSprite();
        return 1;
    }
    uint32_t flags;
    if (state < 0xb) {
        if (state == 2) {
            uintptr_t value = ::kernel::MakeStrHashValue(
                ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));  // "TIME_ATTACK_END"
            value = ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, value);
            ::manager::SpriteMenuSetDispFlag(spriteMenu, value, 0);
            gamecore::timeAttackPauseScriptBegin();
            return 1;
        }
        flags = static_cast<uint32_t>(taState[2]);
    } else {
        if (state == 0xb) {
            uintptr_t value = ::kernel::MakeStrHashValue(
                ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));  // "TIME_ATTACK_END"
            value = ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, value);
            ::manager::SpriteMenuSetDispFlag(spriteMenu, value, 0);
            return 1;
        }
        flags = static_cast<uint32_t>(taState[2]);
    }
    if ((flags & 0x10) == 0) {
        return 0;
    }
    taState[2] = static_cast<int32_t>(flags & 0xffffffefU);
    uintptr_t value = ::kernel::MakeStrHashValue(
        ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));  // "TIME_ATTACK_END"
    value = ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, value);
    ::manager::SpriteMenuSetDispFlag(spriteMenu, value, 0);
    return 1;
}

// Exact port of setMenuStateThreeAndRestart (RETAIL GAMECORE 0x401C7038)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0B50 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- setMenuStateThreeAndRestart is hookable
inline void setMenuStateThreeAndRestart() {
    AOM_MOD_HOOK(setMenuStateThreeAndRestart);
    std::int32_t* const menuState = &g_TimeAttack()->menuState;
    std::int32_t* const restartFlag = &timeAttackRetryAnimFlag();
    std::uint32_t* const menuFlags = &g_TimeAttack()->closeFlags;

    int32_t previous = *restartFlag;
    *menuFlags = *menuFlags & ~::gamecore::kTaCloseRetry;
    *menuState = 3;
    if (previous != 0) {
        *restartFlag = 0;
        ::gamecore::_SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_RETRY")),
                                            0, 0, reinterpret_cast<void*>(&timeAttackRetryAnimFlag()), 0, 0);
        // restart flag @0x401C7094
    }
}

// Exact port of setMenuStateFourAndRestart (RETAIL GAMECORE 0x401C70B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0BC8 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- setMenuStateFourAndRestart is hookable
//   Clears bit 4 of the shared menu flags, sets state 4, and restarts the sprite menu if needed.
inline void setMenuStateFourAndRestart() {
    AOM_MOD_HOOK(setMenuStateFourAndRestart);
    std::int32_t* const menuState = &g_TimeAttack()->menuState;
    std::int32_t* const restartFlag = &timeAttackEndAnimFlag();
    std::uint32_t* const menuFlags = &g_TimeAttack()->closeFlags;

    int32_t previous = *restartFlag;
    *menuFlags = *menuFlags & ~::gamecore::kTaCloseEnd;
    *menuState = 4;
    if (previous != 0) {
        *restartFlag = 0;
        ::gamecore::_SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_END")),
                                            0, 0, reinterpret_cast<void*>(&timeAttackEndAnimFlag()), 0, 0);
        // restart flag @0x401C710C
    }
}

// Exact port of clearMenuFlagAndRestartSprite (RETAIL GAMECORE 0x401C7128)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0C40 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- clearMenuFlagAndRestartSprite is hookable
inline void clearMenuFlagAndRestartSprite() {
    AOM_MOD_HOOK(clearMenuFlagAndRestartSprite);
    std::int32_t* const menuState = &g_TimeAttack()->menuState;
    std::int32_t* const restartFlag = &timeAttackOverAlertAnimFlag();
    std::uint32_t* const menuFlags = &g_TimeAttack()->closeFlags;

    int32_t previous = *restartFlag;
    *menuFlags = *menuFlags & ~::gamecore::kTaCloseOver;
    g_TimeAttack()->inOverMenu = 1;
    *menuState = 7;
    if (previous != 0) {
        *restartFlag = 0;
        ::gamecore::_SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_OVER_ALERT")),
                                            0, 0, reinterpret_cast<void*>(&timeAttackOverAlertAnimFlag()), 0, 0);
        // restart flag @0x401C718C
    }
}

// Exact port of setEventTargetState (RETAIL GAMECORE 0x401C71E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0CF8 -- g_TimeAttack fields at +4 (one word inserted at +0); taState is g_TimeAttack + 4
// UPGRADED: mods -- setEventTargetState is hookable
inline void setEventTargetState(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags, intptr_t selectedId) {
    AOM_MOD_HOOK(setEventTargetState, spriteMenu, taState, inputFlags, selectedId);
    uint32_t next;
    if ((inputFlags & 1) == 0) {
        if ((inputFlags & 2) == 0)
            return;
        uintptr_t value =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackInMenu));
        // "TIME_ATTACK_IN"
        value = ::manager::SpriteMenuGetLayerNoByHash(spriteMenu, value);
        ::manager::SpriteMenuSetDispFlag(spriteMenu, value, 0);
        next = 0xd;
    } else {
        uintptr_t a =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackInMenu));
        // "TIME_ATTACK_IN"
        uintptr_t b =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackYesItem));
        // "TIMEATTACK_HAI"
        intptr_t match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
        if (selectedId == match) {
            next = 8;
        } else {
            a = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackInMenu));
            // "TIME_ATTACK_IN"
            b = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackNoItem));
            // "TIMEATTACK_IIE"
            match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
            if (selectedId != match)
                return;
            next = 0xd;
        }
    }
    *taState = next;
}

// Exact port of timeAttackPauseMenuSelect (RETAIL GAMECORE 0x401C42E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0E00 -- a fourth item, PAUSE_OPTIONS, selects state 16
// UPGRADED: mods -- timeAttackPauseMenuSelect is hookable
// taState is g_TimeAttack + 4 (the retail body stores at +4 of the symbol).
inline void timeAttackPauseMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags,
                                      intptr_t selectedId) {
    AOM_MOD_HOOK(timeAttackPauseMenuSelect, spriteMenu, taState, inputFlags, selectedId);
    auto itemId = [&](std::uint32_t item) -> intptr_t {
        const uintptr_t a =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackPauseMenu));
        const uintptr_t b = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(item));
        return static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<uint8_t*>(spriteMenu),
                                                                          static_cast<int>(a), static_cast<int>(b)));
    };
    if ((inputFlags & 1) == 0) {
        if ((inputFlags & 2) != 0)
            *taState = 9;
        return;
    }
    uint32_t next;
    if (selectedId == itemId(cell::gamecore::strTimeAttackContinueItem))  // "TIMEATTACK_CONTINUE"
        next = 9;
    else if (selectedId == itemId(cell::gamecore::strTimeAttackRetryItem))  // "TIMEATTACK_RETRY"
        next = 3;
    else if (selectedId == itemId(cell::gamecore::strTimeAttackEndItem))  // "TIMEATTACK_TIMEATTACK_END"
        next = 4;
    else if (selectedId == itemId(cell::gamecore::strPauseOptionsItem))  // "PAUSE_OPTIONS"
        next = 16;
    else
        return;
    *taState = next;
}

// Exact port of timeAttackRetryMenuSelect (RETAIL GAMECORE 0x401C72E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0F10 -- g_TimeAttack fields at +4 (one word inserted at +0); taState is g_TimeAttack + 4
// UPGRADED: mods -- timeAttackRetryMenuSelect is hookable
inline void timeAttackRetryMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags,
                                      intptr_t selectedId) {
    AOM_MOD_HOOK(timeAttackRetryMenuSelect, spriteMenu, taState, inputFlags, selectedId);
    uint32_t next;
    if ((inputFlags & 1) == 0) {
        next = 2;
        if ((inputFlags & 2) == 0)
            return;
    } else {
        uintptr_t a =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackRetryMenu));
        // "TIME_ATTACK_RETRY"
        uintptr_t b =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackYesItem));
        // "TIMEATTACK_HAI"
        intptr_t match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
        if (selectedId == match) {
            next = 8;
        } else {
            a = ::kernel::MakeStrHashValue(
                ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackRetryMenu));
            // "TIME_ATTACK_RETRY"
            b = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackNoItem));
            // "TIMEATTACK_IIE"
            match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
            if (selectedId != match)
                return;
            next = 2;
        }
    }
    *taState = next;
}

// Exact port of timeAttackEndMenuSelect (RETAIL GAMECORE 0x401C73C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0FF0 -- g_TimeAttack fields at +4 (one word inserted at +0); taState is g_TimeAttack + 4
// UPGRADED: mods -- timeAttackEndMenuSelect is hookable
inline void timeAttackEndMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags, intptr_t selectedId) {
    AOM_MOD_HOOK(timeAttackEndMenuSelect, spriteMenu, taState, inputFlags, selectedId);
    uint32_t next;
    if ((inputFlags & 1) == 0) {
        if ((inputFlags & 2) == 0)
            return;
        next = (taState[1] == 1) ? 10U : 2U;
    } else {
        uintptr_t a =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));
        // "TIME_ATTACK_END"
        uintptr_t b =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackYesItem));
        // "TIMEATTACK_HAI"
        intptr_t match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
        next = 0xb;
        if (selectedId != match) {
            a = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndMenu));
            // "TIME_ATTACK_END"
            b = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackNoItem));
            // "TIMEATTACK_IIE"
            match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
            if (selectedId != match)
                return;
            next = (taState[1] == 1) ? 10U : 2U;
        }
    }
    *taState = next;
}

// Exact port of timeAttackOverMenuSelect (RETAIL GAMECORE 0x401C74B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B10E0 -- g_TimeAttack fields at +4 (one word inserted at +0); taState is g_TimeAttack + 4
// UPGRADED: mods -- timeAttackOverMenuSelect is hookable
inline void timeAttackOverMenuSelect(uintptr_t spriteMenu, uint32_t* taState, uint64_t inputFlags,
                                     intptr_t selectedId) {
    AOM_MOD_HOOK(timeAttackOverMenuSelect, spriteMenu, taState, inputFlags, selectedId);
    if ((inputFlags & 1) != 0) {
        uintptr_t a =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackOverMenu));
        // "TIMEATTACK_OVER"
        uintptr_t b =
            ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackRetryItem));
        // "TIMEATTACK_RETRY"
        intptr_t match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
        uint32_t next;
        if (selectedId == match) {
            next = 8;
        } else {
            a = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackOverMenu));
            // "TIMEATTACK_OVER"
            b = ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strTimeAttackEndItem));
            // "TIMEATTACK_TIMEATTACK_END"
            match = static_cast<intptr_t>(::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(spriteMenu), static_cast<int>(a), static_cast<int>(b)));
            if (selectedId != match)
                return;
            next = 4;
        }
        *taState = next;
    }
}
