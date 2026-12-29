#pragma once

#include <cstdint>
#include <cstring>

#include "memory_card_work.h"
#include "../save/save_point_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "pause_save_ui_backend.h"
#include "save_pages_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "scr_sprite_param_struct.h"

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);  // MANAGER 0x4028E148
}

namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}
inline uint32_t getClearGameHotStartFlag();  // gameflow/gameflow_phase_leaves.h

namespace gamecore {

void scrRun();
void _gameFlagSet(int bit_index);  // link/link_bridges.h
inline std::int32_t _gameFlagChk(uint32_t id);
inline void _gameFlagCls(uint32_t id);
inline void gameModeSet(int bits);
inline void gameModeCls(int bits);
inline int gStatPlaceIdToSavePoint(int placeId);
inline void gStatCheckPointSave();
inline void gStatChekcPointSaveHookPlayerHorsePos(void* playerVec1, void* playerVec2, void* horseVec1, void* horseVec2,
                                                  int32_t conditionalParam);
inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);
inline int32_t mcSaveLoadStateMachine(std::uint32_t obj, std::uint32_t cls, std::uint32_t workAddr);
inline int coopSaveMenuBegin(std::uint32_t self);            // link/bridges/coop_shrine.h
inline void coopSaveMenuEnd(std::uint32_t self, int saver);  // link/bridges/coop_shrine.h
inline bool aom_netHostSaves();                              // link/bridges/net_world.h
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline void ScrSpriteParamSetup(void* frame, void* work);
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);
inline void controllerAlertDisable(int32_t enable);  // gameflow/gameflow_controls.h

// 0x4022D6F0, defined in link/link_globals.cpp.
extern int32_t& gcGlobalVar_mc_save_state;

// Sprite-menu class POST (cls+0x24) / DRAW (cls+0x28) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of memoryCardSaveScript (RETAIL GAMECORE 0x40165EE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015E728 -- controller alerts off for the menu, the 26 flag only
// outside a clear-game hot start, the retail state machine, class +0x24/+0x28
// UPGRADED: pc_save_ui -- no slot selector, the list window in its place with the page bar
// UPGRADED: options_ui -- the legend line for the button hints, and the Yes / No popup
// UPGRADED: coop -- the praying player's pad drives it; its end ends that player's pray and applies a character change
// UPGRADED: online -- in the host's game a guest keeps the checkpoint made here but gets no menu: the host saves
// UPGRADED: mods -- memoryCardSaveScript is hookable
inline void memoryCardSaveScript(void* work) {
    AOM_MOD_HOOK(memoryCardSaveScript, work);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kWork = cell::gamecore::mcWork;
    std::int32_t* const gameTimeExec = &::vschedGameTimeExec();  // vschedGameTimeExec
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::GetSpriteMenuClass(self)));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    const bool timeWasRunning = *gameTimeExec != 0;
    const int saver = coopSaveMenuBegin(self);
    controllerAlertDisable(1);
    ::gamecore::ScrSpriteParam frame;
    ScrSpriteParamSetup(&frame, work);
    if (timeWasRunning)
        *gameTimeExec = 0;
    const std::uint32_t record = frame.argCell;
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(kWork);
    gcGlobalVar_mc_save_state = 1;
    w->selectedFile = -1;
    w->ioRunning = 0;
    w->ioCommand = 0;
    w->portStatus[1] = -1;
    w->portStatus[0] = -1;
    w->cardChanged = 0;
    w->cardMask = 0;
    w->commandDone = 0;
    w->ioSucceeded = 0;
    w->polledPort = -1;
    w->port = -1;
    w->slotSelectShown = 0;
    w->savePointRecord = record;

    std::int32_t placeId = 99;
    if (record != 0) {
        const std::int32_t flag = static_cast<std::int32_t>(ps2ptr<::gamecore::SavePoint>(record)->gameFlag);
        if (flag != 0)
            _gameFlagSet(flag);
        const std::uint32_t rec = w->savePointRecord;
        if (rec != 0)
            placeId = ps2ptr<::gamecore::SavePoint>(rec)->placeId;
    }
    if (placeId != 99 && _gameFlagChk(27) == 0 && getClearGameHotStartFlag() == 0)
        _gameFlagSet(26);

    if (w->savePointRecord != 0) {
        const std::uint32_t sp = static_cast<std::uint32_t>(gStatPlaceIdToSavePoint(placeId));
        const float* const f = ps2ptr<const float>(sp);
        if (sp != 0 && (f[5] != 0.0f || f[6] != 0.0f || f[7] != 0.0f)) {
            // sp+0x10 area centre, +0x20 player pos, +0x30 player dir, +0x40 horse dir, +0x50 horse pos;
            // +0x60 scratch.
            // UNRECOVERABLE: the horse dir's w (sp+0x4C) is never written, so the callee gets stale stack.
            //   CHOICE: 0, as the zeroed player dir's w.
            alignas(16) float areaCentre[4];
            alignas(16) float playerPos[4];
            alignas(16) float playerDir[4] = {};
            alignas(16) float horseDir[4];
            alignas(16) float horsePos[4];
            alignas(16) float scratch[4];
            playerDir[0] = -f[5];
            playerDir[1] = f[6];
            playerDir[2] = -f[7];
            std::memcpy(playerPos, playerDir, 16);
            horseDir[0] = 0.0f;
            horseDir[1] = f[8];
            horseDir[2] = 0.0f;
            horseDir[3] = 0.0f;
            std::memcpy(playerDir, horseDir, 12);
            std::memset(scratch, 0, 16);
            scratch[0] = -f[9];
            scratch[1] = f[10];
            scratch[2] = -f[11];
            std::memcpy(horsePos, scratch, 16);
            scratch[0] = 0.0f;
            scratch[1] = f[12];
            scratch[2] = 0.0f;
            std::memcpy(horseDir, scratch, 12);
            std::int32_t mode = 1;
            if (_gameFlagChk(27) == 0)
                mode = *ps2ptr<std::int8_t>(sp + 2u);
            YattsukeGetSeamlessAreaCenter(areaCentre, *ps2ptr<std::int8_t>(sp));
            // vadd.xyz into the centre's register, which is what is stored: w is the centre's.
            for (int i = 0; i < 3; ++i) {
                playerPos[i] = ::vu0::ps2_fadd(areaCentre[i], playerPos[i]);
                horsePos[i] = ::vu0::ps2_fadd(areaCentre[i], horsePos[i]);
            }
            playerPos[3] = areaCentre[3];
            horsePos[3] = areaCentre[3];
            gStatChekcPointSaveHookPlayerHorsePos(playerPos, playerDir, horsePos, horseDir, mode);
        } else {
            gStatCheckPointSave();
        }
    }

    _gameFlagCls(26);
    gameModeSet(1);
    const bool saves = !aom_netHostSaves();
    if (saves)
        saveScreenOpen();
    else
        gcGlobalVar_mc_save_state = 0;
    while (saves) {
        const bool hostBusy = saveScreenFrame();
        if (mcSaveLoadStateMachine(self, cls, kWork) != 0)
            break;
        aomcc_spriteMenu_execPost(clsObj->postFunc, self, hostBusy ? 0u : 1u, 0, 0, gcGlobal()->systemDelta);
        const SavePageLayout layout =
            savePageLayoutBegin(self, cls, cell::gamecore::strSavefileSelect);  // "SAVEFILE_SELECT"
        const SaveLegendLayout legend = saveLegendBegin(self, cls, cell::gamecore::strSavefileSelect);
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
        savePageBarDraw(layout);
        saveLegendDraw(legend);
        saveLegendEnd(legend);
        savePageLayoutEnd(layout);
        ::gamecore::scrRun();
    }
    coopSaveMenuEnd(self, saver);
    gameModeCls(1);

    const std::uint64_t player = saver > 0 ? ::kernel::platform::coop::playerObject(saver)
                                           : ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                                 reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    const std::uint32_t defObj =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerPrayEnd"));
    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
        ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(player)),
        static_cast<int>(ps2ptr<::gamecore::ScriptCtrlDef>(defObj)->statusBit));
    if (timeWasRunning)
        *gameTimeExec = 1;
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
    controllerAlertDisable(0);
}

}  // namespace gamecore
