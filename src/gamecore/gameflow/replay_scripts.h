#pragma once
#include "../omake/omake_item_rec_struct.h"
#include "replay_struct.h"
#include <cstdint>
#include "gameflow_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/input/pad_manager_data.h"  // ::manager::padManagerData
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../ui/scr_sprite_param_struct.h"

extern "C" {
void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);  // 0x4028E1E8
inline void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);       // 0x4028E450
}
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work,
                                          float deltaTime);  // link/bridges/aomcc_dispatch.h
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);
namespace manager {
inline uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t* obj);                            // 0x4028EF88
inline void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId);                   // 0x4028EC20
inline uint32_t SpriteMenuGetMenuIdByHash(uint8_t* obj, int layerHash, int partsHash);  // 0x4028EA40
inline void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);                      // 0x4028E368
void scriptIntrSignal(std::uint32_t signalRec);                                         // 0x400D03D0
}  // namespace manager

namespace gamecore {

// Exact port of ReplayGameOverScriptBegin (RETAIL GAMECORE 0x401C6F50): all 58 instructions.
// UPGRADED: mods -- ReplayGameOverScriptBegin is hookable
inline void ReplayGameOverScriptBegin() {
    AOM_MOD_HOOK(ReplayGameOverScriptBegin);
    // 0x401C6F54/0x401C6F5C: s0 = 0x4022DBF0.
    Replay& replay = *g_Replay();

    // ---- first half: the REPLAY_OVER_BG arm (0x401C6F80..0x401C6FBC) -------------------
    const int32_t flagsBg = replay.closeFlags;          // 0x401C6F80 lw v0,12(s0)
    const int32_t triggerBg = replayOverBgAnimFlag();   // 0x401C6F88 lw a0,0(t2)
    replay.inOverMenu = 1;                              // 0x401C6F90 sw s1,8(s0)   (s1 = 1)
    replay.closeFlags = flagsBg & ~kReplayCloseOverBg;  // 0x401C6F8C and,-129 / 0x401C6F94 sw
    replay.phase = kReplayPhaseOverMenu;                // 0x401C6F9C -- the beq's DELAY SLOT, so
                                                        //   it runs on BOTH paths (s2 = 7)
    if (triggerBg != 0) {                               // 0x401C6F98 beq a0,zero,0x401C6FC0
        replayOverBgAnimFlag() = 0;                     // 0x401C6FA0 sw zero,0(t2)
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_OVER_BG")),  // 0x401C6FB0
                                0, nullptr, reinterpret_cast<void*>(&replayOverBgAnimFlag()), nullptr, nullptr);
    }

    const int32_t flagsAlert = replay.closeFlags;
    replay.inOverMenu = 1;
    replay.phase = kReplayPhaseOverMenu;
    const int32_t triggerAlert = replayOverAlertAnimFlag();
    replay.closeFlags = flagsAlert & ~kReplayCloseOver;      // 0x401C6FD8 and,-65 / 0x401C6FE8 sw
                                                             //   (the beq's DELAY SLOT: both paths)
    if (triggerAlert != 0) {                                 // 0x401C6FE4 beq v1,zero,0x401C7020
        replayOverAlertAnimFlag() = 0;                       // 0x401C6FEC sw zero,0(a0)
        // 0x401C7018 `j 0x401BB368` -- TAIL JUMP, after the same four restores.  a1 = a2 = t0 =
        // t1 = 0 (0x401C6FF8, 0x401C7000, 0x401C7008, 0x401C7010); a3 = a0 = 0x4022DC4C
        // (0x401C6FDC).
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_OVER_ALERT")),  // 0x401C6FFC
                                0, nullptr, reinterpret_cast<void*>(&replayOverAlertAnimFlag()), nullptr, nullptr);
    }
    // 0x401C7020..0x401C7034: the other exit is a plain `jr ra` after the same four restores.
}

inline void ScrSpriteParamSetup(void* frame, void* work);                              // retail 0x401BB410
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // retail 0x401BB448

inline void SetItemMenuDisp(uintptr_t menuObj);                      // omake/omake_menu.h
inline void SelectOmakeItem(uintptr_t menuObj, int selectedMenuId);  // omake/omake_menu.h
inline void OptionMenuStart(uintptr_t menuAnim, uintptr_t work2);    // ui/map_menu.h

// Exact port of replayRetryBegin (RETAIL GAMECORE 0x401C7720)
// Name invented: not in the binary
// UPGRADED: mods -- replayRetryBegin is hookable
inline void replayRetryBegin() {
    AOM_MOD_HOOK(replayRetryBegin);
    Replay& replay = *g_Replay();
    int32_t* const cell = &replayRetryAnimFlag();
    replay.phase = kReplayPhaseRetryMenu;
    replay.closeFlags &= ~kReplayCloseRetry;
    if (*cell != 0) {
        *cell = 0;
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_RETRY")),
                                0, nullptr, cell, nullptr, nullptr);  // 401c777c j
    }
}

// Exact port of replayEndBegin (RETAIL GAMECORE 0x401C7798)
// Name invented: not in the binary
// UPGRADED: mods -- replayEndBegin is hookable
inline void replayEndBegin() {
    AOM_MOD_HOOK(replayEndBegin);
    Replay& replay = *g_Replay();
    int32_t* const cell = &replayEndAnimFlag();
    replay.phase = kReplayPhaseEndMenu;
    replay.closeFlags &= ~kReplayCloseEnd;
    if (*cell != 0) {
        *cell = 0;
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_END")),
                                0, nullptr, cell, nullptr, nullptr);  // 401c77f4 j
    }
}

// Exact port of replayOverAlertBegin (RETAIL GAMECORE 0x401C7810)
// Name invented: not in the binary
// UPGRADED: mods -- replayOverAlertBegin is hookable
inline void replayOverAlertBegin() {
    AOM_MOD_HOOK(replayOverAlertBegin);
    Replay& replay = *g_Replay();
    int32_t* const cell = &replayOverAlertAnimFlag();
    replay.closeFlags &= ~kReplayCloseOver;
    replay.inOverMenu = 1;
    replay.phase = kReplayPhaseOverMenu;
    if (*cell != 0) {
        *cell = 0;
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_OVER_ALERT")),
                                0, nullptr, cell, nullptr, nullptr);  // 401c7874 j
    }
}

// Exact port of replayPauseMenuStep (RETAIL GAMECORE 0x401C5C38)
// Name invented: not in the binary
// 1 when the pause menu has finished this frame. The state switch is the 14-entry table at 0x402330B0.
inline bool replayPauseMenuStep(void* scriptVM, void* statePtr) {
    Replay& state = *static_cast<Replay*>(statePtr);
    const uintptr_t self = reinterpret_cast<uintptr_t>(scriptVM);
    const uint32_t layerDef = g_strReplayPauseLayerDef()[state.pauseLayerIndex];  // s3
    auto hideLayer = [self](const char* name) {
        ::SpriteMenuSetDispFlag(self, ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(name)), 0);
    };
    const char* const layerName = ::kernel::ps2mem::ps2ptr<const char>(layerDef);

    if (::manager::SpriteMenuIsFadeCheckAllLayer(static_cast<uint8_t*>(scriptVM)) != 0) {
        return false;  // 401c5c70
    }
    int32_t mode = state.phase;
    if (mode != kReplayPhaseItemSelect && (::manager::padManagerData()->state.pressed & ::kernel::kIosPadStart) != 0) {
        mode = kReplayPhaseClosePause;  // 401c5c98
        state.phase = kReplayPhaseClosePause;
    }
    switch (mode) {
    case kReplayPhaseRetryMenu:  // 401c5cf8
        hideLayer(layerName);
        replayRetryBegin();
        return true;
    case kReplayPhaseEndMenu:  // 401c5d30
        hideLayer(layerName);
        state.unused_18 = 0;
        replayEndBegin();
        return true;
    case kReplayPhaseClosePause:  // 401c5cf0
        hideLayer(layerName);
        return true;
    case kReplayPhaseInDeclined:  // 401c5cc8
        if (::manager::SpriteMenuIsFadeCheckAllLayer(static_cast<uint8_t*>(scriptVM)) == 0) {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(self), 0);
            return true;
        }
        break;
    case kReplayPhaseItemSelect: {  // 401c5d68
        const char* const checkbox =
            ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox);  // "ITEM_CHECKBOX"
        ::SpriteMenuSetDispFlag(self, ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(checkbox)), 1);
        ::SpriteMenuSetLayer(self, ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(checkbox)));
        SetItemMenuDisp(self);
        break;
    }
    case kReplayPhaseItemReload:  // 401c5dc8
        if (*::kernel::ps2mem::ps2ptr<const std::int32_t>(cell::gamecore::replayOmakeReloadDone) != 0) {
            state.phase = kReplayPhasePauseMenu;
        }
        break;
    case kReplayPhaseOptions: {  // 401c5de0: run the option menu to completion
        static thread_local const std::uintptr_t s_done = ::kernel::ps2mem::createPartition(0x10, 0x10);
        int32_t* const done = reinterpret_cast<int32_t*>(s_done);  // sp+0, handed to OptionMenuStart by address
        *done = 0;
        ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));
        OptionMenuStart(s_done, 0);
        while (*done == 0) {
            ::aomcc_spriteMenu_execDraw(cls->drawFunc, static_cast<uint32_t>(self));
            ::gamecore::scrRun();
        }
        state.phase = kReplayPhasePauseMenu;
        break;
    }
    default:
        break;
    }
    // 401c5e30: a pending close request hides the layer.
    const int32_t flags = state.closeFlags;
    if ((flags & kReplayClosePause) != 0) {
        state.closeFlags = flags & ~kReplayClosePause;
        hideLayer(layerName);
        return true;
    }
    return false;
}

// Exact port of replayPauseMenuSelect (RETAIL GAMECORE 0x401C5980)
// Name invented: not in the binary
// ReplayPauseScript's event callback; replayPauseMenuStep acts on the state it writes.
inline void replayPauseMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    Replay& state = *reinterpret_cast<Replay*>(work);
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(ps2ptr<const char>(str)); };
    auto itemId = [&](std::uint32_t layout, std::uint32_t item) {
        return ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(obj),
                                                    static_cast<int>(hash(layout)), static_cast<int>(hash(item)));
    };

    if (state.phase == kReplayPhaseItemSelect) {
        if ((flags & 1) != 0) {
            SelectOmakeItem(obj, static_cast<int>(idx));
            return;
        }
        if ((flags & 2) == 0)
            return;
        ::SpriteMenuSetDispFlag(obj, ::SpriteMenuGetLayerNoByHash(obj, hash(cell::gamecore::strOmakeItemCheckbox)), 0);
        ::SpriteMenuSetLayer(obj, ::SpriteMenuGetLayerNoByHash(obj, hash(cell::gamecore::strReplayPauseAddItem)));
        ::manager::SpriteMenuSetSelectMenuId(
            reinterpret_cast<std::uint8_t*>(obj),
            itemId(cell::gamecore::strReplayPauseAddItem, cell::gamecore::strReplayModeItem));
        state.phase = kReplayPhaseItemReload;
        *ps2ptr<std::int32_t>(cell::gamecore::replayOmakeReloadDone) = 0;
        gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::st_pausemenu_load_omake_chara)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::replayOmakeReloadDone)),
            static_cast<int>(::kernel::rootPtn), 0x1000, 0, 8,
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strReplayStLoadOmake)));
        return;
    }
    if (state.phase == kReplayPhaseOptions)
        return;

    if ((flags & 1) == 0) {
        if ((flags & 2) != 0)
            state.phase = kReplayPhaseClosePause;
        return;
    }
    const std::uint32_t layerDef = g_strReplayPauseLayerDef()[static_cast<std::uint32_t>(state.pauseLayerIndex)];
    // The ids compare as the binary's sign-extended words: idx is sign-extended, the callee's return unsigned here.
    auto chosen = [&](std::uint32_t item) { return idx == static_cast<std::int32_t>(itemId(layerDef, item)); };
    if (chosen(cell::gamecore::strReplayModeContinue))
        state.phase = kReplayPhaseClosePause;
    else if (chosen(cell::gamecore::strReplayModeRetryItem))
        state.phase = kReplayPhaseRetryMenu;
    else if (chosen(cell::gamecore::strReplayModeKaisou))
        state.phase = kReplayPhaseEndMenu;
    else if (state.pauseLayerIndex != 0 && chosen(cell::gamecore::strReplayModeItem))
        state.phase = kReplayPhaseItemSelect;
    else if (chosen(cell::gamecore::strPauseOptionsItem))
        state.phase = kReplayPhaseOptions;
}

// Exact port of replayRetryMenuSelect (RETAIL GAMECORE 0x401C7998)
// Name invented: not in the binary
// ReplayRetryScript's event callback.
inline void replayRetryMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    Replay& state = *reinterpret_cast<Replay*>(work);
    auto chosen = [&](std::uint32_t item) {
        const std::uint32_t id = ::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<std::uint8_t*>(obj),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strReplayRetry))),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(item))));
        return idx == static_cast<std::int32_t>(id);
    };
    if ((flags & 1) == 0) {
        if ((flags & 2) != 0)
            state.phase = kReplayPhasePauseMenu;
        return;
    }
    if (chosen(cell::gamecore::strReplayModeYes))
        state.phase = kReplayPhaseRetryChosen;
    else if (chosen(cell::gamecore::strReplayModeNo))
        state.phase = kReplayPhasePauseMenu;
}

// Exact port of replayEndMenuSelect (RETAIL GAMECORE 0x401C7A78)
// Name invented: not in the binary
// ReplayEndScript's event callback.
inline void replayEndMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    Replay& state = *reinterpret_cast<Replay*>(work);
    auto chosen = [&](std::uint32_t item) {
        const std::uint32_t id = ::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<std::uint8_t*>(obj),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strReplayEnd))),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(item))));
        return idx == static_cast<std::int32_t>(id);
    };
    if ((flags & 1) == 0) {
        if ((flags & 2) != 0)
            state.phase = state.inOverMenu == 1 ? kReplayPhaseBackToOver : kReplayPhasePauseMenu;
        return;
    }
    if (chosen(cell::gamecore::strReplayModeYes))
        state.phase = kReplayPhaseEndChosen;
    else if (chosen(cell::gamecore::strReplayModeNo))
        state.phase = state.inOverMenu == 1 ? kReplayPhaseBackToOver : kReplayPhasePauseMenu;
}

// Exact port of replayInMenuSelect (RETAIL GAMECORE 0x401C7890)
// Name invented: not in the binary
// ReplayInScript's event callback.
inline void replayInMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    Replay& state = *reinterpret_cast<Replay*>(work);
    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(ps2ptr<const char>(str)); };
    auto chosen = [&](std::uint32_t item) {
        const std::uint32_t id = ::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<std::uint8_t*>(obj), static_cast<int>(hash(cell::gamecore::strReplayIn)),
            static_cast<int>(hash(item)));
        return idx == static_cast<std::int32_t>(id);
    };
    if ((flags & 1) == 0) {
        if ((flags & 2) == 0)
            return;
        ::SpriteMenuSetDispFlag(obj, ::SpriteMenuGetLayerNoByHash(obj, hash(cell::gamecore::strReplayIn)), 0);
        state.phase = kReplayPhaseInDeclined;
        return;
    }
    if (chosen(cell::gamecore::strReplayModeYes))
        state.phase = kReplayPhaseRetryChosen;
    else if (chosen(cell::gamecore::strReplayModeNo))
        state.phase = kReplayPhaseInDeclined;
}

// Exact port of replayOverMenuSelect (RETAIL GAMECORE 0x401C7B68)
// Name invented: not in the binary
// ReplayOverAlertScript's event callback; it has no cancel.
inline void replayOverMenuSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    using ::kernel::ps2mem::ps2ptr;
    Replay& state = *reinterpret_cast<Replay*>(work);
    auto chosen = [&](std::uint32_t item) {
        const std::uint32_t id = ::manager::SpriteMenuGetMenuIdByHash(
            reinterpret_cast<std::uint8_t*>(obj),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strReplayOver))),
            static_cast<int>(::kernel::MakeStrHashValue(ps2ptr<const char>(item))));
        return idx == static_cast<std::int32_t>(id);
    };
    if ((flags & 1) == 0)
        return;
    if (chosen(cell::gamecore::strReplayModeRetryItem))
        state.phase = kReplayPhaseRetryChosen;
    else if (chosen(cell::gamecore::strReplayModeKaisou))
        state.phase = kReplayPhaseEndMenu;
}

inline void itemMenuReplayFrame(std::uint32_t obj, std::uint32_t cls, std::int32_t state);  // ui/item_menu_backend.h
inline bool itemMenuEnabled();                                                              // ui/item_menu_backend.h
inline bool itemMenuOwnsBeyondList();                                                       // ui/item_menu_backend.h

// Exact port of ReplayPauseScript (RETAIL GAMECORE 0x401C61A8)
// UPGRADED: item_menu -- the item list is the host page, its frame after the menu's draw
// UPGRADED: mods -- ReplayPauseScript is hookable
inline void ReplayPauseScript(int32_t param) {
    AOM_MOD_HOOK(ReplayPauseScript, param);
    ::gamecore::ScrSpriteParam stackVars = {};

    int32_t scriptVMInstance = ::kernel::isysGetThisSubThread();  // 0x401c61c4
    void* const scriptVM = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVMInstance));

    // Get script manager
    const std::uint32_t scriptManager = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        GetSpriteMenuClass(reinterpret_cast<std::uintptr_t>(scriptVM))));  // 0x401c61d0
    ::manager::SpriteMenuClass* localScriptCtx = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(scriptManager);

    Replay& replayState = *g_Replay();

    // Get layer definition pointer from table indexed by pauseLayerIndex
    int32_t layerIndex = replayState.pauseLayerIndex;
    int32_t* layerDefPtr = &reinterpret_cast<int32_t*>(g_strReplayPauseLayerDef())[layerIndex];
    int32_t layerDef = *layerDefPtr;  // 0x401C61F8 lw s0,-9168(s0); -9168 = -0x23D0, so
                                      // the base is 0x4022DC30, not the 0x4023dc30 named here

    ScrSpriteParamSetup(&stackVars, reinterpret_cast<void*>(static_cast<uintptr_t>(param)));

    // Store script VM instance in replay state
    replayState.pauseScriptThread = scriptVMInstance;

    // Get script data pointer from layer definition
    const uint32_t scriptDataPtr1 = static_cast<uint32_t>(::kernel::MakeStrHashValue(
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(layerDef))));  // 0x401c6208

    // Call script operations
    const int result1 = static_cast<int>(
        ::SpriteMenuGetLayerNoByHash(reinterpret_cast<uintptr_t>(scriptVM), scriptDataPtr1));  // 0x401c6214
    ::SpriteMenuSetDispFlag(reinterpret_cast<uintptr_t>(scriptVM), static_cast<uintptr_t>(result1),
                            1);  // 0x401c6224, a2=1

    const uint32_t scriptDataPtr2 = static_cast<uint32_t>(::kernel::MakeStrHashValue(
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(layerDef))));  // 0x401c622c
    const int result2 = static_cast<int>(
        ::SpriteMenuGetLayerNoByHash(reinterpret_cast<uintptr_t>(scriptVM), scriptDataPtr2));  // 0x401c6238
    ::SpriteMenuSetLayer(reinterpret_cast<uintptr_t>(scriptVM),
                         static_cast<uintptr_t>(static_cast<uint32_t>(result2)));  // 0x401c6244

    const uint32_t scriptDataPtr3 = static_cast<uint32_t>(::kernel::MakeStrHashValue(
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(layerDef))));  // 0x401c624c

    // 0x401C6254/58 `lui a0,0x4023` + `addiu a0,a0,12336`: a POSITIVE addend, so the string
    // address is 0x40233030 with no carry.
    const uint32_t scriptDataPtr4 = static_cast<uint32_t>(::kernel::MakeStrHashValue(
        ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strReplayModeContinue)));  // 0x401c625c

    // Execute script operations
    const uint32_t result3 =
        ::manager::SpriteMenuGetMenuIdByHash(static_cast<uint8_t*>(scriptVM), static_cast<int>(scriptDataPtr3),
                                             static_cast<int>(scriptDataPtr4));      // 0x401c626c
    ::manager::SpriteMenuSetSelectMenuId(static_cast<uint8_t*>(scriptVM), result3);  // 0x401c6278

    // Main script loop.  0x401C6284 `beq zero,zero,0x401C62A4` enters at the loop HEAD, so the
    // continue block at 0x401C6290 is only ever reached through the back edge at 0x401C62D0.
    while (true) {
        float timeScale = gcGlobal()->systemDelta;  // 0x401c62ac lwc1 f12,368(v0)

        // 0x401c62bc jalr: the sprite-menu class POST slot (+0x24), through the dispatcher.
        ::aomcc_spriteMenu_execPost(
            localScriptCtx->postFunc, static_cast<std::uint32_t>(scriptVMInstance), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::replayPauseMenuSelect),
            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(&replayState)), timeScale);

        // Check script completion
        int32_t isDone = replayPauseMenuStep(scriptVM, &replayState);  // 0x401c62c8

        if (isDone == 0) {  // 0x401c62d0 beq v0,zero,0x401c6290
            // Not done, execute update callback and continue loop
            // ⚠ THE DROPPED a0, CORRECTED 2026-09-05: this was `void(*)()`, no argument.  a0 is
            // set to s1 in the branch's OWN DELAY SLOT (0x401C62D4 `daddu a0,s1,zero`, not
            // branch-likely, so it always executes), and 0x401C6290..0x401C6298 is reached only
            // by that branch -- so the callback always sees a0 = the sub-thread handle.  The
            // `nop` in the jalr's delay slot is what makes the argument setup invisible unless
            // the branch delay slot is read.  Same shape as the sibling ReplayRetryScript's
            // `void(*)(int32_t)` update callback.
            ::aomcc_spriteMenu_execDraw(localScriptCtx->drawFunc,
                                        static_cast<std::uint32_t>(scriptVMInstance));  // 0x401c6294

            itemMenuReplayFrame(static_cast<std::uint32_t>(scriptVMInstance), scriptManager, replayState.phase);

            ::gamecore::scrRun();  // Frame update at 0x401c629c
            continue;
        }

        // Done, break out of loop
        break;
    }

    // 0x401C62DC `jal ScrSpriteParamEnd` with a0 = sp (0x401C62E0, the delay slot) and a1 = 1
    // (0x401C62D8).  Same two arguments as the siblings ReplayRetryScript / ReplayEndScript.
    ScrSpriteParamEnd(&stackVars, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));

    int32_t mode = replayState.phase;
    if (mode < kReplayPhaseRetryMenu) {
        // Mode 0..2: nothing
    } else if (mode < 5) {
        // Mode 3 or 4: nothing
    } else if (mode != kReplayPhaseClosePause) {
        // Mode 5..8 and 10+: nothing
    } else {
        // 0x401C630C/14 read the WORD AT the sect=0 import ScrIntrDef_MENU_CONTINUE.
        ::manager::scriptIntrSignal(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_MENU_CONTINUE")));  // 0x401c6310
    }
    // 0x401C6318..0x401C6334 epilogue: restore s0-s4 + ra, jr ra, addiu sp,sp,64.
}

// SH_ItemMenuDEFAULT -- the GAMECORE runtime-linked omake item-menu head, used BY ADDRESS in
// ReplayPauseScriptBegin below and read at the export address resolveImport returns.

extern int DldSysUndefSymbol;

extern std::int32_t getGameHardMode();

// Exact port of ReplayPauseScriptBegin (RETAIL GAMECORE 0x401C6A68): all 80 executable
// UPGRADED: item_menu -- the Item row always shows
// UPGRADED: new_game_plus, restored_items -- an owned item the difficulty's rows lack shows the Item row
// UPGRADED: mods -- ReplayPauseScriptBegin is hookable
inline void ReplayPauseScriptBegin() {
    AOM_MOD_HOOK(ReplayPauseScriptBegin);
    Replay& replay = *g_Replay();  // 0x401C6A6C/0x401C6A7C: s4 = 0x4022DBF0

    int32_t hitCount = 0;  // 0x401C6A74 daddu s3,zero,zero

    const int32_t flags = replay.closeFlags;         // 0x401C6AAC lw a0,12(s4)
    replay.phase = kReplayPhasePauseMenu;            // 0x401C6AB0 sw a2,4(s4)   (a2 = 2)
    replay.inOverMenu = 0;                           // 0x401C6ABC sw zero,8(s4)
    replay.closeFlags = flags & ~kReplayClosePause;  // 0x401C6AB8 and,-5 / 0x401C6AC0 sw

    // 0x401C6AB4 xor / 0x401C6AC4 movz -- itemMenu is null exactly when the import never resolved.
    const uint32_t itemMenuImp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
    const uint32_t* const itemMenu = (static_cast<uint32_t>(DldSysUndefSymbol) == itemMenuImp)
                                         ? nullptr
                                         : reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(itemMenuImp));

    const int32_t rowCount = itemMenu ? static_cast<int32_t>(itemMenu[3]) : *::kernel::ps2mem::ps2lowp<int32_t>(0x0Cu);
    uint32_t row = (itemMenu ? itemMenu[4] : static_cast<uint32_t>(*::kernel::ps2mem::ps2lowp<int32_t>(0x10u))) +
                   24u;  // 0x401C6AD4 addiu s1,a0,24

    if (rowCount > 0) {                // 0x401C6ACC blez v1
        int32_t remaining = rowCount;  // 0x401C6AD8 daddu s2,v1,zero
        do {
            const int32_t nameHash =
                (getGameHardMode() != 0)
                    ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<ItemMenu>(row - 24u)->hardNameHash)  // 0x401C6AF4
                    : static_cast<int32_t>(::kernel::ps2mem::ps2ptr<ItemMenu>(row - 24u)->nameHash);     // 0x401C6AF8

            // 0x401C6AEC a0 = 0x40232FA0 ("0"); 0x401C6AFC jal MakeStrHashValue.  Re-hashed every
            // iteration -- s5 is loaded once at 0x401C6ADC but the call is inside the loop.
            const uint32_t unusedNameHash = static_cast<uint32_t>(
                ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strZero)));

            // 0x401C6B04 `beql s0,v0` -- branch-LIKELY: its delay slot `addiu s2,s2,-1` runs only
            // when the branch is TAKEN, and the fall-through arm decrements at 0x401C6B1C
            // instead, so `remaining` drops by exactly one either way.
            if (static_cast<uint32_t>(nameHash) != unusedNameHash) {
                if (_omakeGetFlagChk(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(row))) != 0) {
                    ++hitCount;
                }
            }
            --remaining;  // 0x401C6B08 / 0x401C6B1C
            row += 32u;   // 0x401C6B24 (delay slot)
        } while (remaining != 0);  // 0x401C6B20 bne s2,zero
    }

    replay.pauseLayerIndex = (itemMenuEnabled() || hitCount != 0 || itemMenuOwnsBeyondList()) ? 1 : 0;

    // 0x401C6B2C/0x401C6B34: t2 = 0x4022DC3C, the pause-anim request flag.  Raw address, not a
    // host static: the address itself is passed on as a3 below, and PS2 globals are mapped 1:1.
    int32_t* const requestFlag = &replayPauseAnimRequest();
    if (*requestFlag != 0) {  // 0x401C6B38 lw / 0x401C6B3C beq
        // 0x401C6B48 `lw a0,0(v0)` reads the first word of the sect=0 import.
        const uint32_t spriteDef = ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_PAUSE"));

        *requestFlag = 0;  // 0x401C6B78 sw zero,0(t2)

        // 0x401C6B7C `j 0x401BB368` -- TAIL JUMP.  a1 = a2 = t0 = t1 = 0 (0x401C6B54, 0x401C6B5C,
        // 0x401C6B64, 0x401C6B6C); a3 = t2 = the flag's address (0x401C6B4C).
        _SCRStartSpriteMenuAnim(spriteDef, 0, nullptr, reinterpret_cast<void*>(&replayPauseAnimRequest()), nullptr,
                                nullptr);
    }
    // 0x401C6B88..0x401C6BA8: the other exit is a plain `jr ra` after the same seven restores.
}

inline void ScrSpriteParamSetup(void* frame, void* work);                              // retail 0x401BB410
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // retail 0x401BB448

// Exact port of ReplayRetryScript (RETAIL GAMECORE 0x401C6338):
// UPGRADED: mods -- ReplayRetryScript is hookable
inline void ReplayRetryScript(int32_t param) {
    AOM_MOD_HOOK(ReplayRetryScript, param);
    ::gamecore::ScrSpriteParam stackVars = {};

    int32_t scriptVMInstance = ::kernel::isysGetThisSubThread();
    void* const scriptVM = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptVMInstance));

    ::manager::SpriteMenuClass* localScriptCtx =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(static_cast<std::uintptr_t>(scriptVMInstance)))));

    // Global replay state = the retail symbol g_Replay at 0x4022DBF0 (0x401C6394, LO16 addend
    // 0x1960 off symBase 0x4022C290).  The 0x4023dbf0 that stood here was 0x10000 high; the
    // arithmetic is in the banner above.
    ::gamecore::Replay* const replayState = g_Replay();

    ScrSpriteParamSetup(&stackVars, reinterpret_cast<void*>(static_cast<uintptr_t>(param)));

    // Script data pointer from global at 0x40233078
    int32_t scriptDataSrc = cell::gamecore::strReplayRetry;

    // Initialize script operations (3 calls to same source)
    const uint32_t ptr1 = static_cast<uint32_t>(
        ::kernel::MakeStrHashValue(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(scriptDataSrc))));
    const int res1 =
        static_cast<int>(::SpriteMenuGetLayerNoByHash(static_cast<std::uintptr_t>(scriptVMInstance), ptr1));
    ::SpriteMenuSetDispFlag(static_cast<std::uintptr_t>(scriptVMInstance), static_cast<uintptr_t>(res1), 1);

    const uint32_t ptr2 = static_cast<uint32_t>(
        ::kernel::MakeStrHashValue(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(scriptDataSrc))));
    const int res2 =
        static_cast<int>(::SpriteMenuGetLayerNoByHash(static_cast<std::uintptr_t>(scriptVMInstance), ptr2));
    ::SpriteMenuSetLayer(static_cast<std::uintptr_t>(scriptVMInstance),
                         static_cast<uintptr_t>(static_cast<uint32_t>(res2)));

    const uint32_t ptr3 = static_cast<uint32_t>(
        ::kernel::MakeStrHashValue(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(scriptDataSrc))));
    const uint32_t ptr4 = static_cast<uint32_t>(
        ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strReplayModeNo)));
    const uint32_t res3 = ::manager::SpriteMenuGetMenuIdByHash(static_cast<uint8_t*>(scriptVM), static_cast<int>(ptr3),
                                                               static_cast<int>(ptr4));
    ::manager::SpriteMenuSetSelectMenuId(static_cast<uint8_t*>(scriptVM), res3);

    // Main loop
    while (true) {
        float timeScale = gcGlobal()->systemDelta;

        ::aomcc_spriteMenu_execPost(
            localScriptCtx->postFunc, static_cast<std::uint32_t>(scriptVMInstance), 1,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::replayRetryMenuSelect),
            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(replayState)), timeScale);

        // Mode-specific dispatch
        int32_t mode = replayState->phase;
        bool shouldExit = false;

        if (mode == kReplayPhasePauseMenu) {
            // Mode 2: Execute script from 0x40233078 with a2=0
            const uint32_t modePtr = static_cast<uint32_t>(
                ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strReplayRetry)));
            const int modeRes =
                static_cast<int>(::SpriteMenuGetLayerNoByHash(static_cast<std::uintptr_t>(scriptVMInstance), modePtr));
            ::SpriteMenuSetDispFlag(static_cast<std::uintptr_t>(scriptVMInstance), static_cast<uintptr_t>(modeRes), 0);

            // Call ReplayPauseScriptBegin
            ReplayPauseScriptBegin();  // ReplayPauseScriptBegin

            shouldExit = true;
        } else if (mode == kReplayPhaseRetryChosen) {
            // Mode 8: Execute script from 0x40233078
            const uint32_t modePtr = static_cast<uint32_t>(
                ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strReplayRetry)));
            const int modeRes =
                static_cast<int>(::SpriteMenuGetLayerNoByHash(static_cast<std::uintptr_t>(scriptVMInstance), modePtr));
            ::SpriteMenuSetDispFlag(static_cast<std::uintptr_t>(scriptVMInstance), static_cast<uintptr_t>(modeRes), 0);

            shouldExit = true;
        } else {
            // Check if bit 3 of closeFlags is set
            int32_t flags = replayState->closeFlags;
            if (flags & kReplayCloseRetry) {
                // Clear bit 3 (and with 0xFFFFFFF7 = -9)
                replayState->closeFlags = flags & ~kReplayCloseRetry;

                // Execute script from 0x40233078
                const uint32_t modePtr = static_cast<uint32_t>(
                    ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strReplayRetry)));
                const int modeRes = static_cast<int>(
                    ::SpriteMenuGetLayerNoByHash(static_cast<std::uintptr_t>(scriptVMInstance), modePtr));
                ::SpriteMenuSetDispFlag(static_cast<std::uintptr_t>(scriptVMInstance), static_cast<uintptr_t>(modeRes),
                                        0);

                shouldExit = true;
            }
        }

        if (shouldExit)
            break;

        // Continue loop: call update callback
        ::aomcc_spriteMenu_execDraw(localScriptCtx->drawFunc, static_cast<std::uint32_t>(scriptVMInstance));

        ::gamecore::scrRun();  // Frame update
    }

    ScrSpriteParamEnd(&stackVars, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));

    // If mode == 8, signal the script interrupt
    if (replayState->phase == kReplayPhaseRetryChosen) {
        // 0x401C6528/30 read the WORD AT the sect=0 import ScrIntrDef_TIMEATTACK_RETRY.
        ::manager::scriptIntrSignal(::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("ScrIntrDef_TIMEATTACK_RETRY")));  // 0x401c652c
    }
}

// Retail replay globals, from the retail symbol table and confirmed by every R_MIPS_LO16
// relocation in the five bodies below.
inline constexpr std::uintptr_t kGReplay = cell::gamecore::g_Replay;      // retail sym g_Replay
inline constexpr std::uintptr_t kGcGlobal = cell::gamecore::gcGlobalVar;  // retail sym gcGlobalVar
inline constexpr std::uintptr_t kReplayInStartCell = cell::gamecore::replayInStartAnimFlag;

}  // namespace gamecore

namespace gamecore {

// Exact port of ReplayInScriptBegin (RETAIL GAMECORE 0x401C6E88)
// UPGRADED: mods -- ReplayInScriptBegin is hookable
inline void ReplayInScriptBegin() {
    AOM_MOD_HOOK(ReplayInScriptBegin);
    auto* const replay = g_Replay();                                              // 401c6e94
    auto* const startCell = reinterpret_cast<std::int32_t*>(kReplayInStartCell);  // 401c6ea0

    const std::int32_t pending = *startCell;        // 401c6eb0
    const std::int32_t flags = replay->closeFlags;  // 401c6ea8 (+0x0c)

    replay->phase = kReplayPhaseInMenu;            // 401c6eb8 (+0x04)
    replay->closeFlags = flags & ~kReplayCloseIn;  // 401c6eb4/401c6ebc
    replay->inOverMenu = 0;                        // 401c6ec4 (delay, both paths)

    if (pending == 0) {  // 401c6ec0
        return;
    }
    *startCell = 0;           // 401c6ec8
    _SCRStartSpriteMenuAnim(  // 401c6ee8 (tail `j`)
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
            "ScriptSpriteMenuObjDef_SPRITE_REPLAY_MODE_IN")),                 // 401c6ed8, the word at the import
        0,                                                                    // 401c6ed4
        nullptr,                                                              // 401c6edc
        reinterpret_cast<void*>(static_cast<uintptr_t>(kReplayInStartCell)),  // 401c6eac (a3)
        nullptr,                                                              // 401c6ee0
        nullptr);                                                             // 401c6ee4
}

}  // namespace gamecore

namespace gamecore {

inline constexpr const char* kStrReplayIn = "REPLAY_IN";                // 0x40232FE0
inline constexpr const char* kStrReplayModeIie = "REPLAYMODE_IIE";      // 0x40233000
inline constexpr const char* kStrReplayModeRetry = "REPLAYMODE_RETRY";  // 0x40233048
inline constexpr const char* kStrReplayEnd = "REPLAY_END";              // 0x40233088
inline constexpr const char* kStrReplayOver = "REPLAY_OVER";            // 0x40233098
inline constexpr const char* kStrReplayOverBg = "REPLAY_OVER_BG";       // 0x402330E8

// Exact port of checkReplayEndSelect (RETAIL GAMECORE 0x401C5E98)
// Name invented: not in the binary
// 1 when the end-of-replay menu has been answered this frame.
inline bool checkReplayEndSelect(std::uintptr_t self, std::int32_t* replay) {
    auto hideEnd = [self] {
        ::SpriteMenuSetDispFlag(self, ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayEnd)), 0);
    };
    switch (replay[1]) {
    case kReplayPhaseBackToOver:  // 401c5f28
        hideEnd();
        replayOverAlertBegin();
        return true;
    case kReplayPhasePauseMenu:  // 401c5ef0
        hideEnd();
        ReplayPauseScriptBegin();
        return true;
    case kReplayPhaseEndChosen:  // 401c5ee0
        hideEnd();
        return true;
    default:
        break;
    }
    const std::int32_t flags = replay[3];  // 401c5f60
    if ((flags & kReplayCloseEnd) != 0) {
        replay[3] = flags & ~kReplayCloseEnd;
        hideEnd();
        return true;
    }
    return false;
}

inline void ScrSpriteParamSetup(void* frame, void* work);                              // 0x401BB410
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // 0x401BB448
inline void scrRun();  // 0x401945E8 script/scr_condition.h:38

// Exact port of ReplayEndScript (RETAIL GAMECORE 0x401C6560)
// UPGRADED: mods -- ReplayEndScript is hookable
inline void ReplayEndScript(void* work) {
    AOM_MOD_HOOK(ReplayEndScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 401c657c/6584
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));  // 401c6588

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);  // 401c65a8

    auto* const replay = g_Replay();  // 401c65ac

    ::SpriteMenuSetDispFlag(self,  // 401c65b0..cc
                            ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayEnd)), 1);
    ::SpriteMenuSetLayer(self,  // 401c65d4..ec
                         ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayEnd)));

    {
        const std::uint32_t hLayout = ::kernel::MakeStrHashValue(kStrReplayEnd);    // 401c65f4
        const std::uint32_t hItem = ::kernel::MakeStrHashValue(kStrReplayModeIie);  // 401c6604
        ::manager::SpriteMenuSetSelectMenuId(
            reinterpret_cast<std::uint8_t*>(self),  // 401c6620
            ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self), static_cast<int>(hLayout),
                                                 static_cast<int>(hItem)));  // 401c6614
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;  // 401c6654
        ::aomcc_spriteMenu_execPost(update, static_cast<std::uint32_t>(self), 1,
                                    static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                                        ::kernel::name_registry::fn::gamecore::replayEndMenuSelect)),
                                    static_cast<std::uint32_t>(kGReplay), delta);  // 401c6664

        if (checkReplayEndSelect(self, reinterpret_cast<std::int32_t*>(replay)) != 0) {  // 401c6670/6678
            break;
        }
        const std::uint32_t draw = cls->drawFunc;
        ::aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));  // 401c663c
        scrRun();                                                             // 401c6644
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 401c6684

    if (replay->phase == kReplayPhaseEndChosen) {                             // 401c668c..94
        ::manager::scriptIntrSignal(::kernel::xff_import::rd32(               // 401c66a0
            ::kernel::xff_import::resolveImport("ScrIntrDef_GAME_CANCEL")));  // 401c669c/a4
    }
}

// Exact port of ReplayOverBGScript (RETAIL GAMECORE 0x401C66C8)
// UPGRADED: mods -- ReplayOverBGScript is hookable
inline void ReplayOverBGScript(void* work) {
    AOM_MOD_HOOK(ReplayOverBGScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 401c66ec/f4
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));  // 401c66f8

    auto* const replay = g_Replay();  // 401c6710

    ::gamecore::ScrSpriteParam frame = {};
    const std::int32_t savedSubState = replay->inOverMenu;  // 401c671c (+0x08)
    ScrSpriteParamSetup(&frame, work);                      // 401c6718

    ::SpriteMenuSetDispFlag(self,  // 401c6720..3c
                            ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayOverBg)), 1);

    for (;;) {
        replay->inOverMenu = 1;  // 401c674c

        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;  // 401c675c
        ::aomcc_spriteMenu_execPost(update, static_cast<std::uint32_t>(self), 1, static_cast<std::uint32_t>(0),
                                    static_cast<std::uint32_t>(kGReplay), delta);  // 401c6764

        bool done;
        const std::int32_t state = replay->phase;  // 401c6770 (+0x04)
        // `hash` is only ever READ on the three arms that set it; the initializer is a C++
        // definedness requirement, not an instruction (the binary simply never reaches
        // 0x401c67e4 from the 0x401c6808 arm).
        std::uint32_t hash = 0;
        if (state == kReplayPhaseRetryChosen) {                   // 401c6778
            hash = ::kernel::MakeStrHashValue(kStrReplayOverBg);  // 401c6790
            done = true;
        } else if (state == kReplayPhaseEndChosen) {              // 401c6780
            hash = ::kernel::MakeStrHashValue(kStrReplayOverBg);  // 401c67a8
            done = true;
        } else {
            const std::int32_t flags = replay->closeFlags;  // 401c678c (+0x0c)
            if ((flags & kReplayCloseOverBg) == 0) {        // 401c67c0/c4
                done = false;                               // 401c6808
            } else {
                replay->closeFlags = flags & ~kReplayCloseOverBg;     // 401c67d0/d8
                hash = ::kernel::MakeStrHashValue(kStrReplayOverBg);  // 401c67d4
                done = true;
            }
        }
        if (done) {                        // 401c6800 / 401c6808
            ::SpriteMenuSetDispFlag(self,  // 401c67e4..f4
                                    ::SpriteMenuGetLayerNoByHash(self, hash), 0);
            break;  // 401c680c
        }

        const std::uint32_t draw = cls->drawFunc;
        ::aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));  // 401c6818
        scrRun();                                                             // 401c6820
    }

    replay->inOverMenu = savedSubState;                                                  // 401c6838 (delay)
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 401c6834
}

// Exact port of ReplayInScript (RETAIL GAMECORE 0x401C5FC0)
// UPGRADED: mods -- ReplayInScript is hookable
inline void ReplayInScript(void* work) {
    AOM_MOD_HOOK(ReplayInScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 401c6000/08
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));  // 401c600c

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);  // 401c6028

    auto* const replay = g_Replay();  // 401c602c

    ::SpriteMenuSetDispFlag(self,  // 401c6030..4c
                            ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayIn)), 1);
    ::SpriteMenuSetLayer(self,  // 401c6054..6c
                         ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayIn)));

    {
        const std::uint32_t hLayout = ::kernel::MakeStrHashValue(kStrReplayIn);     // 401c6074
        const std::uint32_t hItem = ::kernel::MakeStrHashValue(kStrReplayModeIie);  // 401c6084
        ::manager::SpriteMenuSetSelectMenuId(
            reinterpret_cast<std::uint8_t*>(self),  // 401c60a0
            ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self), static_cast<int>(hLayout),
                                                 static_cast<int>(hItem)));  // 401c6094
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;  // 401c60bc
        ::aomcc_spriteMenu_execPost(update, static_cast<std::uint32_t>(self), 1,
                                    static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                                        ::kernel::name_registry::fn::gamecore::replayInMenuSelect)),
                                    static_cast<std::uint32_t>(kGReplay), delta);  // 401c60c8

        bool done;
        const std::int32_t state = replay->phase;  // 401c60d0 (+0x04)
        std::int32_t flags;
        if (state == kReplayPhaseRetryChosen || state == kReplayPhaseInDeclined) {  // 401c60d4/dc
            if (::manager::SpriteMenuIsFadeCheckAllLayer(                           // 401c60e4/ec
                    reinterpret_cast<std::uint8_t*>(self)) == 0) {
                ::manager::SpriteMenuSetDispFlagAll(  // 401c60f8
                    static_cast<std::int32_t>(self), 0);
                break;  // 401c6104 -> done
            }
            flags = replay->closeFlags;  // 401c60f0 (+0x0c)
        } else {
            flags = replay->closeFlags;  // 401c60e0 (+0x0c)
        }

        if ((flags & kReplayCloseIn) == 0) {  // 401c610c/10
            done = false;                     // 401c6148
        } else {
            replay->closeFlags = flags & ~kReplayCloseIn;  // 401c6108/11c
            ::SpriteMenuSetDispFlag(self,                  // 401c6118..34
                                    ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayIn)), 0);
            done = true;  // 401c6140
        }
        if (done) {  // 401c614c
            break;
        }

        const std::uint32_t draw = cls->drawFunc;
        ::aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));  // 401c6158
        scrRun();                                                             // 401c6160
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 401c6170
}

// Exact port of ReplayOverAlertScript (RETAIL GAMECORE 0x401C6860)
// UPGRADED: mods -- ReplayOverAlertScript is hookable
inline void ReplayOverAlertScript(void* work) {
    AOM_MOD_HOOK(ReplayOverAlertScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 401c6890/98
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));  // 401c689c

    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);  // 401c68b8

    auto* const replay = g_Replay();  // 401c68bc

    ::SpriteMenuSetDispFlag(self,  // 401c68c0..dc
                            ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayOver)), 1);
    ::SpriteMenuSetLayer(self,  // 401c68e4..fc
                         ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayOver)));

    {
        const std::uint32_t hLayout = ::kernel::MakeStrHashValue(kStrReplayOver);     // 401c6904
        const std::uint32_t hItem = ::kernel::MakeStrHashValue(kStrReplayModeRetry);  // 401c6914
        ::manager::SpriteMenuSetSelectMenuId(
            reinterpret_cast<std::uint8_t*>(self),  // 401c6930
            ::manager::SpriteMenuGetMenuIdByHash(reinterpret_cast<std::uint8_t*>(self), static_cast<int>(hLayout),
                                                 static_cast<int>(hItem)));  // 401c6924
    }

    for (;;) {
        const std::uint32_t update = cls->postFunc;
        const float delta = gcGlobal()->systemDelta;  // 401c6944
        ::aomcc_spriteMenu_execPost(update, static_cast<std::uint32_t>(self), 1,
                                    static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                                        ::kernel::name_registry::fn::gamecore::replayOverMenuSelect)),
                                    static_cast<std::uint32_t>(kGReplay), delta);  // 401c6954

        const std::int32_t state = replay->phase;  // 401c6960 (+0x04)
        if (state == kReplayPhaseEndMenu) {        // 401c6968
            ::SpriteMenuSetDispFlag(self,          // 401c6990..ac
                                    ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(kStrReplayOver)), 0);
            replay->unused_18 = 0;  // 401c69b8 (delay)
            replayEndBegin();       // 401c69b4
            break;                  // 401c69c0 -> done
        }

        bool done;
        // `hash` is only READ on the two arms that set it; the initializer is a C++
        // definedness requirement, not an instruction (the binary never reaches 0x401c69ec
        // from the 0x401c6a10 arm).
        std::uint32_t hash = 0;
        if (state == kReplayPhaseRetryChosen) {                 // 401c6970
            hash = ::kernel::MakeStrHashValue(kStrReplayOver);  // 401c6978
            done = true;
        } else {
            const std::int32_t flags = replay->closeFlags;  // 401c6974 (+0x0c)
            if ((flags & kReplayCloseOver) == 0) {          // 401c69c8/cc
                done = false;                               // 401c6a10
            } else {
                replay->closeFlags = flags & ~kReplayCloseOver;     // 401c69d8/e0
                hash = ::kernel::MakeStrHashValue(kStrReplayOver);  // 401c69dc
                done = true;
            }
        }
        if (done) {                        // 401c6a08
            ::SpriteMenuSetDispFlag(self,  // 401c69ec..fc
                                    ::SpriteMenuGetLayerNoByHash(self, hash), 0);
            break;  // 401c6a14
        }

        const std::uint32_t draw = cls->drawFunc;
        ::aomcc_spriteMenu_execDraw(draw, static_cast<std::uint32_t>(self));  // 401c6a20
        scrRun();                                                             // 401c6a28
    }

    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 401c6a38
}

}  // namespace gamecore
