#pragma once

#include "../nico/fiber_scheduler.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"
#include "pause_save_ui_backend.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "scr_sprite_param_struct.h"

int getGameClearCnt();
namespace manager {
inline int32_t sePlaySystemSound(int32_t seId);
}

namespace gamecore {

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t ctx);         // MANAGER 0x4028E148
void SpriteMenuSetDispFlag(std::uintptr_t, std::uintptr_t, int);            // MANAGER 0x4028E1E8
std::uintptr_t SpriteMenuGetLayerNoByHash(std::uintptr_t, std::uintptr_t);  // MANAGER 0x4028E800
void SpriteMenuSetLayer(std::uintptr_t, std::uintptr_t);                    // MANAGER 0x4028E450
}
inline void ScrSpriteParamSetup(void* frame, void* work);                              // (0x401A7148)
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // (0x401A7180)
inline bool pauseItemRowOffered();                                                     // ui/item_menu_backend.h
inline void scrRun();                                                // script/scr_condition.h:38 (0x40187200)
inline void OptionMenuStart(uintptr_t menuAnim, uintptr_t work2);    // ui/map_menu.h
inline void SetItemMenuDisp(uintptr_t menuObj);                      // omake/omake_menu.h
inline void SelectOmakeItem(uintptr_t menuObj, int selectedMenuId);  // omake/omake_menu.h
inline int aom_coopMenuPlayer();                                     // link/bridges/coop_second_pair.h
inline void coopLogLoadout(int player, const char* why);             // player/coop_player_backend.h
inline void fadeOut(float duration, int wait, int releaseGame);      // fade/fade_in_out.h
inline bool fadeChkStat(uint32_t bits);                              // fade/fade.h

// The pause work block (RETAIL pauseMenuScript sp+0..0x13): [0] state, [1] post flags, [2] option menu
// done / post enable, [3] option menu quit, [4] the script's done-flag address.

// Exact port of pauseMenuStateHandler (RETAIL GAMECORE 0x40173770)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40169058 -- states 1..7 (option menu, game-end fade), no 0x4020A1B0 flag
// UPGRADED: pause_load -- state 3: a file chosen on the load screen opened by Load leaves as Quit Game's Yes does;
// the menu is drawn while the load screen's segment unloads
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// UPGRADED: mods -- pauseMenuStateHandler is hookable
inline int pauseMenuStateHandler(std::uintptr_t threadCtx, std::uintptr_t cls, std::uint32_t* statePtr) {
    AOM_MOD_HOOK(pauseMenuStateHandler, threadCtx, cls, statePtr);
    // MENU_LIST_ADD_ITEM while the Item row is offered, else MENU_LIST_NORMAL.
    auto pauseList = [](std::uintptr_t o) {
        return SpriteMenuGetLayerNoByHash(
            o, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                   pauseItemRowOffered() ? cell::gamecore::strMenuListAddItem : cell::gamecore::strMenuListNormal)));
    };
    switch (statePtr[0]) {
    case 1:
        statePtr[0] = 2;
        return 0;
    case 3:
        if (statePtr[3] != 0) {
            SpriteMenuSetDispFlag(threadCtx, pauseList(threadCtx), 0);
            statePtr[0] = 7;
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(statePtr[4]) = 0;
            return 0;
        }
        if (statePtr[2] == 0)
            return 0;
        if (pauseLoadClosed(static_cast<std::uint32_t>(threadCtx), static_cast<std::uint32_t>(cls))) {
            fadeOut(1.0f, 0, 1);
            statePtr[0] = 6;
            statePtr[1] = 0;
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(statePtr[4]) = 1;
            return 0;
        }
        SpriteMenuSetDispFlag(threadCtx, pauseList(threadCtx), 1);
        SpriteMenuSetLayer(threadCtx, pauseList(threadCtx));
        statePtr[0] = 2;
        return 0;
    case 6:
        if (!fadeChkStat(2))
            return 0;
        statePtr[0] = 0;
        return 1;
    case 7:
        if (::manager::SpriteMenuIsFadeCheckSelectLayer(reinterpret_cast<std::uint8_t*>(threadCtx)) != 0)
            return 0;
        statePtr[0] = 0;
        return 1;
    default:
        return 0;
    }
}

inline void recordsOpenPause(std::uint32_t obj, std::uint32_t cls,
                             std::uintptr_t done);  // ui/colossus_records_backend.h

// Exact port of pauseMenuMainSelect (RETAIL GAMECORE 0x40173028)
// Name invented: not in the binary
// UPGRADED: pause_load -- decide on Load (a host item before Quit Game) opens the load screen over the shown list
// UPGRADED: colossus_records -- decide on Records (a host item over Load) opens the Records page as Options opens its menu
// UPGRADED: photo_album -- decide on Photos (a host item over Load) opens the photo album on My Photos the same way
// UPGRADED: skins -- decide on Skins (a host item over Load) opens the Skins window over the shown list, as Load
// UPGRADED: coop -- the item list shows the ticks of the player who paused
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// UPGRADED: mods -- pauseMenuMainSelect is hookable
// The pause list: Options, (Bonus Items on MENU_LIST_ADD_ITEM), Quit Game; cancel closes the pause.
inline void pauseMenuMainSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    AOM_MOD_HOOK(pauseMenuMainSelect, obj, work, flags, idx);
    auto pauseList = [](std::uintptr_t o) {
        return SpriteMenuGetLayerNoByHash(
            o, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                   pauseItemRowOffered() ? cell::gamecore::strMenuListAddItem : cell::gamecore::strMenuListNormal)));
    };
    const std::uintptr_t cls = reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(obj));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    auto layerOf = [&](std::uint32_t str) {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(str)));
    };
    auto selected = [&]() { return static_cast<std::uintptr_t>(static_cast<std::uint32_t>(clsObj->selectLayer)); };
    const std::uintptr_t work8 = reinterpret_cast<std::uintptr_t>(work) + 8;
    auto toOptions = [&](std::uint32_t list) {
        SpriteMenuSetDispFlag(obj, layerOf(list), 0);
        work[0] = 3;
        work[2] = 0;
        OptionMenuStart(work8, work8 + 4);
    };
    auto toGameEndAlert = [&]() {
        work[0] = 4;
        SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strPauseGameEndAlert), 1);  // "GAMEEND_ALERT"
        SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strPauseGameEndAlert));
        ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<std::uint8_t*>(obj), 1);
    };
    if ((flags & ::manager::kMenuPadDecide) != 0 && pauseListLoadSelected()) {
        work[0] = 3;
        work[2] = 0;
        pauseLoadRequest(work8);
        return;
    }
    if ((flags & ::manager::kMenuPadDecide) != 0 && pauseListRecordsSelected()) {
        if (!pauseListSkinsSelected())
            SpriteMenuSetDispFlag(obj, pauseList(obj), 0);
        work[0] = 3;
        work[2] = 0;
        recordsOpenPause(static_cast<std::uint32_t>(obj), static_cast<std::uint32_t>(cls), work8);
        return;
    }
    if ((flags & ::manager::kMenuPadDecide) != 0) {
        if (selected() == static_cast<std::uintptr_t>(
                              static_cast<std::uint32_t>(layerOf(cell::gamecore::strMenuListNormal)))) {  // NORMAL
            if (idx == 0)
                toOptions(cell::gamecore::strMenuListNormal);
            else if (idx == 2)
                toGameEndAlert();
            return;
        }
        if (selected() != static_cast<std::uintptr_t>(
                              static_cast<std::uint32_t>(layerOf(cell::gamecore::strMenuListAddItem))))  // ADD_ITEM
            return;
        if (idx == 1) {
            SpriteMenuSetDispFlag(obj, layerOf(cell::gamecore::strItemCheckbox), 1);  // "ITEM_CHECKBOX"
            SpriteMenuSetLayer(obj, layerOf(cell::gamecore::strItemCheckbox));
            work[0] = 5;
            const ::kernel::platform::coop::Scope owner(aom_coopMenuPlayer());
            SetItemMenuDisp(obj);
        } else if (idx == 0) {
            toOptions(cell::gamecore::strMenuListAddItem);
        } else if (idx == 2) {
            toGameEndAlert();
        }
        return;
    }
    if ((flags & (::manager::kMenuPadStart | ::manager::kMenuPadCancel)) == 0)
        return;
    ::manager::sePlaySystemSound(
        static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_cancel"))));
    SpriteMenuSetDispFlag(obj, pauseList(obj), 0);
    work[0] = 7;
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(work[4]) = 0;
}

// Exact port of pauseMenuGameEndAlert (RETAIL GAMECORE 0x401733D8)
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// Name invented: not in the binary
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// UPGRADED: mods -- pauseMenuGameEndAlert is hookable
inline void pauseMenuGameEndAlert(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    AOM_MOD_HOOK(pauseMenuGameEndAlert, obj, work, flags, idx);
    auto pauseList = [](std::uintptr_t o) {
        return SpriteMenuGetLayerNoByHash(
            o, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                   pauseItemRowOffered() ? cell::gamecore::strMenuListAddItem : cell::gamecore::strMenuListNormal)));
    };
    auto gameEndAlert = [&]() {
        return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                                                   cell::gamecore::strPauseGameEndAlert)));
    };
    if ((flags & ::manager::kMenuPadDecide) != 0) {
        if (idx == 0) {
            fadeOut(1.0f, 0, 1);
            work[0] = 6;
            work[1] = 0;
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(work[4]) = 1;
            return;
        }
        if (idx != 1)
            return;
        SpriteMenuSetDispFlag(obj, pauseList(obj), 1);
        SpriteMenuSetDispFlag(obj, gameEndAlert(), 0);
    } else {
        if ((flags & ::manager::kMenuPadCancel) == 0)
            return;
        SpriteMenuSetDispFlag(obj, gameEndAlert(), 0);
        SpriteMenuSetDispFlag(obj, pauseList(obj), 1);
    }
    SpriteMenuSetLayer(obj, pauseList(obj));
    work[0] = 2;
}

// Exact port of pauseMenuItemSelect (RETAIL GAMECORE 0x40173618)
// Name invented: not in the binary
// UPGRADED: coop -- a tick changes the loadout of the player who paused
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// UPGRADED: mods -- pauseMenuItemSelect is hookable
inline void pauseMenuItemSelect(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    AOM_MOD_HOOK(pauseMenuItemSelect, obj, work, flags, idx);
    auto pauseList = [](std::uintptr_t o) {
        return SpriteMenuGetLayerNoByHash(
            o, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                   pauseItemRowOffered() ? cell::gamecore::strMenuListAddItem : cell::gamecore::strMenuListNormal)));
    };
    if ((flags & ::manager::kMenuPadDecide) != 0) {
        const int player = aom_coopMenuPlayer();
        {
            const ::kernel::platform::coop::Scope owner(player);
            SelectOmakeItem(obj, static_cast<int>(idx));
        }
        if (player != 0)
            coopLogLoadout(player, "item menu");
        return;
    }
    if ((flags & ::manager::kMenuPadCancel) == 0)
        return;
    SpriteMenuSetDispFlag(
        obj,
        SpriteMenuGetLayerNoByHash(
            obj, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strItemCheckbox))),
        0);
    SpriteMenuSetDispFlag(obj, pauseList(obj), 1);
    SpriteMenuSetLayer(obj, pauseList(obj));
    work[0] = 2;
}

// Exact port of pauseMenuPadEvent (RETAIL GAMECORE 0x40173B28)
// Name invented: not in the binary
// UPGRADED: mods -- pauseMenuPadEvent is hookable
// pauseMenuScript's event callback: routes by state to the list (2), the game-end alert (4), the items (5).
inline void pauseMenuPadEvent(std::uintptr_t obj, std::uint32_t* work, std::uint64_t flags, std::intptr_t idx) {
    AOM_MOD_HOOK(pauseMenuPadEvent, obj, work, flags, idx);
    switch (work[0]) {
    case 2:
        pauseMenuMainSelect(obj, work, flags, idx);
        return;
    case 4:
        pauseMenuGameEndAlert(obj, work, flags, idx);
        return;
    case 5:
        pauseMenuItemSelect(obj, work, flags, idx);
        return;
    default:
        return;
    }
}

extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work,
                                          float deltaTime);  // link_bridges.h
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of pauseMenuScript (RETAIL GAMECORE 0x40173970)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40169280 -- the retail pause callback and work block, class +0x24/+0x28
// UPGRADED: options_ui -- the list's cursor runs over a Load item, and a legend line replaces its button hints
// UPGRADED: pause_load -- each frame services Load's screen (made resident, opened), the menu drawn while it loads
// UPGRADED: item_menu -- the Item row shows whenever the list has a row, without a clear
// UPGRADED: mods -- pauseMenuScript is hookable
inline void pauseMenuScript(void* param) {
    AOM_MOD_HOOK(pauseMenuScript, param);
    auto pauseList = [](std::uintptr_t o) {
        return SpriteMenuGetLayerNoByHash(
            o, ::kernel::MakeStrHashValue(::kernel::ps2mem::ps2ptr<const char>(
                   pauseItemRowOffered() ? cell::gamecore::strMenuListAddItem : cell::gamecore::strMenuListNormal)));
    };
    const std::uintptr_t threadCtx =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uintptr_t cls = reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(threadCtx));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, param);
    SpriteMenuSetDispFlag(threadCtx, pauseList(threadCtx), 1);
    SpriteMenuSetLayer(threadCtx, pauseList(threadCtx));

    static thread_local const std::uintptr_t s_work = ::kernel::ps2mem::createPartition(0x20, 0x10);
    std::uint32_t* const work = reinterpret_cast<std::uint32_t*>(s_work);
    work[1] = 1;
    work[4] = frame.argCell;
    work[2] = 1;
    work[0] = 1;
    work[3] = 0;
    const std::uint32_t cb =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::pauseMenuPadEvent);
    pauseListOpen();
    while (pauseMenuStateHandler(threadCtx, cls, work) == 0) {
        aomcc_spriteMenu_execPost(clsObj->postFunc, static_cast<std::uint32_t>(threadCtx), work[2] == 0 ? 0u : work[1],
                                  cb, static_cast<std::uint32_t>(s_work), gcGlobal()->systemDelta);
        pauseLoadService(static_cast<std::uint32_t>(threadCtx), static_cast<std::uint32_t>(cls));
        pauseListAfterPost(static_cast<std::uint32_t>(threadCtx), static_cast<std::uint32_t>(cls), work[0],
                           gcGlobal()->systemDelta);
        const PauseListLayout layout =
            pauseListLayoutBegin(static_cast<std::uint32_t>(threadCtx), static_cast<std::uint32_t>(cls));
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, static_cast<std::uint32_t>(threadCtx));
        pauseListDraw(layout);
        pauseListLayoutEnd(layout);
        scrRun();
    }
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));
}

inline void aom_coopMapLogClear();                     // link/bridges/coop_map.h
inline void aom_coopMapLogRecord(std::uint16_t flag);  // link/bridges/coop_map.h

// Exact port of createPauseMenuMap (PREVIEW GAMECORE 0x4016BFF8)
// UPGRADED: coop -- player 2's trail ring is cleared with player 1's
// UPGRADED: mods -- createPauseMenuMap is hookable
inline void createPauseMenuMap() {
    AOM_MOD_HOOK(createPauseMenuMap);
    // The two PS2 cells, addressed directly -- see the "two different globals" note above.
    // sect5 base 0x40208DF0 (+0x1504 / +0x14E0), inside the resident preview data window.
    int32_t* const handleCell = &pauseMenuMapHandle();
    int32_t* const stateTriple =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::sprLogTail));

    int handle = *handleCell;
    stateTriple[2] = 0;
    stateTriple[0] = 0;
    stateTriple[1] = 0;
    aom_coopMapLogClear();

    if (handle == 0) {  // 4016c020 bne v0,zero,0x4016c058
        *handleCell = ::gamecore::gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scriptLoopProcessPlayer)),
            // a0 = scriptLoopProcessPlayer (4016c028/c034 HI16+LO16)
            nullptr,            // a1 = 0            (4016c040 daddu a1,zero,zero)
            ::kernel::rootPtn,  // a2 = rootPtn, the KERNEL root memory partition (reloc-NAMED)
            0x1000,             // a3 = 0x1000       (4016c044 addiu a3,zero,4096)
            0,                  // a4/t0 = 0         (4016c048 daddu t0,zero,zero)
            8,                  // a5/t1 = 8         (4016c050 addiu t1,zero,8, delay slot)
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStMaplog)));
    }
}

// Exact port of scriptLoopProcessPlayer (PREVIEW GAMECORE 0x4016C0F8), unnamed FUN_4016c0f8
// Name invented: not in the binary
// UPGRADED: coop -- player 2's position is recorded into its own trail ring after player 1's
// UPGRADED: mods -- scriptLoopProcessPlayer is hookable
inline void scriptLoopProcessPlayer() {
    AOM_MOD_HOOK(scriptLoopProcessPlayer);
    for (;;) {
        // 4016c104/c10c R_MIPS_HI16/LO16 sym#449 'gcGlobalVar' sect=5 addend 0x268.
        const std::uint64_t obj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 4016c108
        if (obj != 0) {                                                                               // 4016c110
            ::manager::LayoutClass* const layoutClass =                                               // 4016c118
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            if (layoutClass != 0) {       // 4016c120
                ::recordSplinePathPoint(  // 4016c128
                    reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layoutClass->posPtr.addr)),
                    0);  // 4016c124
            }
        }
        aom_coopMapLogRecord(0);
        ::gamecore::scrRun();  // 4016c130
    }
}

inline void aom_netMenuOpened();           // link/bridges/net_pause.h
inline void scrInit(void* obj);            // script/scr_condition.h:45 (0x401874E8, empty by design)
void PauseGame(int param);                 // boot/game_pause.h:19      (0x4010B4D0) — NOT inline there
inline void execPause();                   // (0x4016C0A8)
inline void timeAttackPauseScriptBegin();  // ui/time_attack_ui.h:121   (0x401B08F0); same `inline`
                                           //   spelling as ui/time_attack_scripts.h:247
void adpcmGamePause(int param);            // (MANAGER import)
void sndSepPauseAll(int param);            // (KERNEL 0x4001D1B8)

void ReleaseGame(int bits);                // boot/game_pause.h
inline void setLayerFade(uint32_t value);  // fade/fade.h
inline void ReplayPauseScriptBegin();      // gameflow/replay_scripts.h
inline std::uint64_t _SCRSetupLWS(std::uint32_t animDef, std::uint32_t geoPointer, std::uint32_t offsetPosPtr,
                                  std::uint32_t quatPtr, std::uint32_t parentObj);  // omake/omake_menu.h
}  // namespace gamecore
extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t frame, std::int32_t mode, std::int32_t flags);
namespace gamecore {

// Exact port of st_menupause (RETAIL GAMECORE 0x40116108)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40115CA0 -- gameflow-state release, PAUSE_CLOUD_START LWS, replay pause, scrRunM(50)
// UPGRADED: online -- the menu opens for every player
// UPGRADED: mods -- st_menupause is hookable
inline void st_menupause() {
    AOM_MOD_HOOK(st_menupause);
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self)));

    if (::gameflowState() != 0) {  // st_gameflow state
        ReleaseGame(1);
        return;
    }

    aom_netMenuOpened();
    std::int32_t& vschedGameTimeExec = ::vschedGameTimeExec();
    if (::gstatTimeAttackMode() == 0) {  // gstatTimeAttackMode
        PauseGame(1);
        const std::uint64_t lws = _SCRSetupLWS(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_PAUSE_CLOUD_START")),
            0u, cell::kernel::ZeroPoint /* ZeroPoint */, cell::kernel::IdentityQuaternion /* IdentityQuaternion */,
            self);
        ::_SCRStartLWS(lws, -1, 3, 0);
        vschedGameTimeExec = 0;
        execPause();
    } else {
        PauseGame(1);
        const std::int32_t replayMode = gameflowStartMenuKaisou();
        vschedGameTimeExec = 0;
        reinterpret_cast<std::int32_t&>(pauseState()) = 2;
        if (replayMode == 0) {
            timeAttackPauseScriptBegin();
        } else {
            fadeOut(0x1.999998p-2f, 1, 0);  // 0x3ECCCCCC, one ULP below 0.4f
            setLayerFade(25);
            ReplayPauseScriptBegin();
        }
    }

    ::manager::adpcmGamePause(1);
    ::kernel::sndSepPauseAll(1);
    ::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_pause"))));
    ::nico::scrRunM(50);
}

}  // namespace gamecore

#include "../omake/omake_menu.h"
// === end transitional wrapper ===
#include "colossus_records_backend.h"
