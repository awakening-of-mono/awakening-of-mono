#pragma once

#include <cstdint>
#include "memory_card_menu_state_machine.h"

// Forward declarations for kernel namespace (global scope, not inside gamecore)
namespace kernel {
uint32_t MakeStrHashValue(const char* str);
}

// Forward declarations for manager namespace - use actual signatures from headers
namespace manager {
int32_t SpriteMenuIsFadeCheckSelectLayer(uint8_t* param);
void SpriteMenuSetDispFlagByHash(uint8_t* obj, uint32_t hash, int enable);
extern int32_t& mcMainNeedCluster;  // link/link_globals.cpp
inline void SpriteMenuSetPartsDefValueByHashStr(uint8_t* menuObjPtr, const char* layerName, const char* partsName,
                                                int value);  // sprite/sprite_menu_ops.h
}
inline uint32_t getClearGameHotStartFlag();  // gameflow/gameflow_phase_leaves.h
namespace gamecore {
inline std::int32_t _gameFlagChk(uint32_t id);
}

// extern "C" MANAGER functions - sprite_menu.h has these defined
extern "C" {
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash);
void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);
void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);
int SpriteMenuGetSelectMenuIdBySpriteMenuClass(void* cls);  // 0x4028EB98, sprite_menu.h
}

namespace gamecore {

extern int _gcCreateChildScriptObj(uint32_t scriptAddr, void* work, uint32_t rootPtn, uint32_t param, int32_t zero,
                                   int32_t four, uint32_t tableAddr, void* menu);
inline uint32_t initFallenEffectBatch15(void* param1, void* param2);  // effects/fallen_effects.h

// External globals
// 0x4015cffc `lw v1,-24256(s5)`: sect 5 + 0x1350 = 0x4020A140; defined in link/link_globals.cpp.
extern int32_t& gcGlobalVar_mc_save_state;

// String constants from rodata (addresses computed from lui 0x4021 + addiu offset)
// These are runtime-resolved pointers; for the port we use the string values directly.
constexpr const char* STR_SAVE_START_ALERT = "SAVE_START_ALERT";            // 0x4020c400
constexpr const char* STR_SLOT_SELECT = "SLOT_SELECT";                      // 0x4020c438
constexpr const char* STR_MEMOCA_NOTHING = "MEMOCA_NOTHING";                // 0x4020c428
constexpr const char* STR_MEMOCA_CHECK = "MEMOCA_CHECK";                    // 0x4020c2e0
constexpr const char* STR_BACKHOME_NO_MEMOCA = "BACKHOME_NO_MEMOCA";        // 0x4020c3e8
constexpr const char* STR_MEMOCA_VOL_NOTHING = "MEMOCA_VOL_NOTHING";        // 0x4020c2f0
constexpr const char* STR_MEMOCA_FORMAT_ALERT = "MEMOCA_FORMAT_ALERT";      // 0x4020c320
constexpr const char* STR_MEMOCA_FORMATING = "MEMOCA_FORMATING";            // 0x4020c338
constexpr const char* STR_MEMOCA_FORMATED = "MEMOCA_FORMATED";              // 0x4020c350
constexpr const char* STR_MEMOCA_FORMAT_FAIL = "MEMOCA_FORMAT_FAIL";        // 0x4020c360
constexpr const char* STR_MEMOCA_ACCESS_FAIL = "MEMOCA_ACCESS_FAIL";        // 0x4020c308
constexpr const char* STR_SAVEFILE_SELECT = "SAVEFILE_SELECT";              // 0x4020c378
constexpr const char* STR_SAVEFILE_OVERWRITE = "SAVEFILE_OVERWRITE_ALERT";  // 0x4020c388
constexpr const char* STR_FILE_SAVING = "FILE_SAVING_ALERT";                // 0x4020c3a8
constexpr const char* STR_FILE_SAVE_FAIL = "FILE_SAVE_FAIL";                // 0x4020c3c0
constexpr const char* STR_FILE_SAVE_FINISH = "FILE_SAVE_FINISH";            // 0x4020c3d0
constexpr const char* STR_BUTTON_MANUAL = "BUTTON_MANUAL";                  // 0x4020c418
constexpr const char* STR_SAVE_BOOT_FILESIZE = "SAVE_BOOT_FILESIZE";        // 0x4020c448

// Exact port of mcSaveSetSlotNumber (RETAIL GAMECORE 0x40164180)
// Name invented: not in the binary
// Writes the card port into SAVE_MEMOCASLOT_NUMBER on every save alert.
inline void mcSaveSetSlotNumber(std::uint32_t obj, std::int32_t port) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = ps2ptr<std::uint8_t>(obj);
    const char* const kSlot = ps2ptr<const char>(cell::gamecore::strSaveMemocaslotNumber);  // "SAVE_MEMOCASLOT_NUMBER"
    for (const std::uint32_t layer :
         {cell::gamecore::strFileSaveFail, cell::gamecore::strMemocaAccessFail, cell::gamecore::strMemocaCheck,
          cell::gamecore::strMemocaFormating, cell::gamecore::strMemocaFormatAlert, cell::gamecore::strMemocaFormatFail,
          cell::gamecore::strMemocaNothing, cell::gamecore::strMemocaVolNothing, cell::gamecore::strFileSavingAlert})
        ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(o, ps2ptr<const char>(layer), kSlot, port);
}

enum McSaveMenuState : std::int32_t {  // guess
    kMcSaveDone = 0,                   // guess
    kMcSaveInit = 1,                   // guess
    kMcSaveStartAlert = 2,             // guess
    kMcSaveCardCheckStart = 3,         // guess
    kMcSaveCardCheck = 4,              // guess
    kMcSaveSlotSelect = 5,             // guess
    kMcSaveReadListStart = 6,          // guess
    kMcSaveReadList = 7,               // guess
    kMcSaveFileSelectOpen = 8,         // guess
    kMcSaveFileSelect = 9,             // guess
    kMcSaveOverwriteConfirm = 10,      // guess
    kMcSaveSaving = 11,                // guess
    kMcSaveFormatAlert = 12,           // guess
    kMcSaveFormatting = 13,            // guess
    kMcSaveFormatted = 14,             // guess
    kMcSaveContinue = 15,              // guess
    kMcSaveClose = 16,                 // guess
    kMcSaveFadeOut = 17,               // guess
    kMcSaveNoCard = 18,                // guess
    kMcSaveBackHome = 19,              // guess
    kMcSaveNoSpace = 20,               // guess
    kMcSaveAccessFail = 21,            // guess
    kMcSaveSaveFail = 22,              // guess
    kMcSaveSaveFinish = 23,            // guess
    kMcSaveFormatFail = 24,            // guess
};

// Exact port of mcSaveLoadStateMachine (RETAIL GAMECORE 0x40164290), unnamed FUN_4015cff0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015CFF0 -- 24 states, the start/continue alerts and the
// 0x4022D6F4 clear-game flag, the retail layer layout
// UPGRADED: pc_save_ui -- state 9: left/right switch the save page, re-read the card and refill the list in
// place (state 7 only on a card error or too little space)
// UPGRADED: options_ui -- state 9: Delete on the other face button, after a Yes / No popup
// UPGRADED: coop -- state 9: Change Character on Square, in a save menu a co-op pray opened
// UPGRADED: mods -- mcSaveLoadStateMachine is hookable
// memoryCardSaveScript's step: a0 = the menu object, a1 = its class, a2 = the work block; state 0x4022D6F0.
// Returns 1 once the menu has faded out.
inline int32_t mcSaveLoadStateMachine(std::uint32_t obj, std::uint32_t cls, std::uint32_t workAddr) {
    AOM_MOD_HOOK(mcSaveLoadStateMachine, obj, cls, workAddr);
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = ps2ptr<std::uint8_t>(obj);
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(workAddr);
    std::int32_t& state = mcSaveState();
    std::int32_t& noContinue = mcNoContinue();
    constexpr std::uint32_t kNothing = cell::gamecore::strMemocaNothing;             // "MEMOCA_NOTHING"
    constexpr std::uint32_t kNothing2 = cell::gamecore::strMemocaNothing2;           // "MEMOCA_NOTHING2"
    constexpr std::uint32_t kCheck = cell::gamecore::strMemocaCheck;                 // "MEMOCA_CHECK"
    constexpr std::uint32_t kVolNothing = cell::gamecore::strMemocaVolNothing;       // "MEMOCA_VOL_NOTHING"
    constexpr std::uint32_t kAccessFail = cell::gamecore::strMemocaAccessFail;       // "MEMOCA_ACCESS_FAIL"
    constexpr std::uint32_t kFormatAlert = cell::gamecore::strMemocaFormatAlert;     // "MEMOCA_FORMAT_ALERT"
    constexpr std::uint32_t kFormating = cell::gamecore::strMemocaFormating;         // "MEMOCA_FORMATING"
    constexpr std::uint32_t kFormated = cell::gamecore::strMemocaFormated;           // "MEMOCA_FORMATED"
    constexpr std::uint32_t kFormatFail = cell::gamecore::strMemocaFormatFail;       // "MEMOCA_FORMAT_FAIL"
    constexpr std::uint32_t kFileSelect = cell::gamecore::strSavefileSelect;         // "SAVEFILE_SELECT"
    constexpr std::uint32_t kOverwrite = cell::gamecore::strSavefileOverwriteAlert;  // "SAVEFILE_OVERWRITE_ALERT"
    constexpr std::uint32_t kSaving = cell::gamecore::strFileSavingAlert;            // "FILE_SAVING_ALERT"
    constexpr std::uint32_t kSaveFail = cell::gamecore::strFileSaveFail;             // "FILE_SAVE_FAIL"
    constexpr std::uint32_t kSaveFinish = cell::gamecore::strFileSaveFinish;         // "FILE_SAVE_FINISH"
    constexpr std::uint32_t kBackHome = cell::gamecore::strBackhomeNoMemoca;         // "BACKHOME_NO_MEMOCA"
    constexpr std::uint32_t kStartAlert = cell::gamecore::strSaveStartAlert;         // "SAVE_START_ALERT"
    constexpr std::uint32_t kButtonManual = cell::gamecore::strButtonManual;         // "BUTTON_MANUAL"
    constexpr std::uint32_t kContinue = cell::gamecore::strContinueGame;             // "CONTINUE_GAME"
    constexpr std::uint32_t kSlotSelect = cell::gamecore::strSlotSelect;             // "SLOT_SELECT"

    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(ps2ptr<const char>(str)); };
    auto layerOf = [&](std::uint32_t str) {
        return static_cast<std::int32_t>(::SpriteMenuGetLayerNoByHash(obj, hash(str)));
    };
    auto hide = [&](std::uint32_t str) { ::manager::SpriteMenuSetDispFlagByHash(o, hash(str), 0); };
    // The state store sits in the delay slot of the -1 test, so it lands even without the layer.
    auto showLayer = [&](std::int32_t layer, std::int32_t next, bool select) {
        state = next;
        if (layer != -1) {
            ::SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(layer), 1);
            if (select)
                ::SpriteMenuSetLayer(obj, static_cast<std::uintptr_t>(layer));
        }
    };
    auto show = [&](std::uint32_t str, std::int32_t next, bool select = true) {
        showLayer(layerOf(str), next, select);
    };
    auto layerRec = [&](std::int32_t layer) {
        return *ps2ptr<std::uint32_t>(cls) + static_cast<std::uint32_t>(layer) * 0x44u;
    };
    auto setMenuId = [&](std::uint32_t str, std::int32_t id) {
        const std::uint32_t rec = layerRec(layerOf(str));
        ps2ptr<::manager::SpriteMenuLayer>(rec)->selectFlags =
            (ps2ptr<::manager::SpriteMenuLayer>(rec)->selectFlags &
             ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
            ((static_cast<std::uint32_t>(id) & ::manager::kSpriteSelectIdMask) << ::manager::kSpriteSelectIdShift);
    };
    auto progress = [&](std::int32_t step) {
        const std::uint32_t layer = layerRec(ps2ptr<::manager::SpriteMenuClass>(cls)->selectLayer);
        w->progressPercent += step;
        if (!(w->progressPercent < 101))
            w->progressPercent = 100;
        w->progressPercent = static_cast<std::int32_t>(::vu0::ps2_fmul(::manager::mcGetProcessPer(), 100.0f));
        for (std::int32_t i = 0; i < static_cast<std::int32_t>((ps2ptr<::manager::SpriteMenuLayer>(layer)->state >>
                                                                ::manager::kSpriteLayerPartCountShift) &
                                                               ::manager::kSpriteLayerPartCountMask);
             ++i) {
            const std::uint32_t rec = ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.get()[i].partsDef;
            if ((ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags & ::manager::kMenuPartGauge) != 0)
                ps2ptr<::manager::SpriteMenuPartsDef>(rec)->value = w->progressPercent;
        }
    };
    auto portResult = [&]() {
        std::int32_t r = -3;
        if (w->port != -1) {
            const std::int32_t st = w->portStatus[w->port];
            if (st == 0)
                r = 0;
            else if (st == 3 || st == 5)
                r = -2;
        }
        return r;
    };
    auto pad = [&]() { return ps2ptr<::manager::SpriteMenuClass>(cls)->padEvent; };
    auto selectedId = [&]() {
        return SpriteMenuGetSelectMenuIdBySpriteMenuClass(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cls)));
    };
    auto cardCheck = [&]() { return initFallenEffectBatch15(o, ps2ptr<std::uint8_t>(workAddr)) != 0; };
    auto fileRec = [&](std::int32_t file) { return &w->mainDataInfo.mcGameDataD8[file]; };
    auto toContinue = [&]() {
        show(kContinue, kMcSaveContinue);
        setMenuId(kContinue, 1);
    };
    auto toBackHome = [&]() {
        show(kBackHome, kMcSaveBackHome);
        setMenuId(kBackHome, 0);
    };
    auto restartCheck = [&]() {
        w->ioCommand = kMcCardIoRescan;
        w->cardChanged = 0;
        w->commandDone = 0;
        state = kMcSaveCardCheck;
        w->port = -1;
    };

    switch (state) {
    case kMcSaveInit: {
        savePageReading() = false;
        bool flag = false;
        if (::gamecore::_gameFlagChk(27) == 0)
            flag = ::getClearGameHotStartFlag() == 0;
        noContinue = flag;
        w->selectedFile = -1;
        w->ioRunning = 1;
        w->portStatus[1] = -1;
        w->portStatus[0] = -1;
        w->polledPort = -1;
        w->port = -1;
        w->ioCommand = kMcCardIoIdle;
        w->cardChanged = 0;
        w->cardMask = 0;
        w->commandDone = 0;
        w->ioSucceeded = 0;
        w->slotSelectShown = 0;
        ::manager::mcReqSetWaitFunc(static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrRun)));
        _gcCreateChildScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::mcCardIoScript),
            ps2ptr<void>(workAddr), ::kernel::rootPtn, 0x4000u, 0, 4, cell::gamecore::strCreateMcCheckScript,
            ps2ptr<void>(obj));
        show(kStartAlert, kMcSaveStartAlert);
        setMenuId(kStartAlert, 0);
        return 0;
    }
    case kMcSaveStartAlert: {
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            if (selectedId() == 0) {
                state = kMcSaveCardCheckStart;
            } else if (noContinue != 0) {
                state = kMcSaveClose;
            } else {
                toContinue();
            }
            hide(kStartAlert);
            return 0;
        }
        if (noContinue == 0 || (buttons & 2u) == 0)
            return 0;
        state = kMcSaveClose;
        return 0;
    }
    case kMcSaveCardCheckStart:
        w->ioCommand = kMcCardIoRescan;
        w->cardChanged = 0;
        w->commandDone = 0;
        state = kMcSaveCardCheck;
        w->port = -1;
        return 0;
    case kMcSaveCardCheck: {
        progress(10);
        if (w->commandDone == 0)
            return 0;
        w->commandDone = 0;
        progress(100);
        const std::int32_t mask = w->cardMask;
        if (mask == 0) {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(obj), 0);
            showLayer(layerOf(w->port != -1 ? kNothing : kNothing2), kMcSaveNoCard, true);
            return 0;
        }
        if ((mask & 3) == 3) {
            show(kSlotSelect, kMcSaveSlotSelect);
            setMenuId(kSlotSelect, 0);
            hide(kCheck);
            return 0;
        }
        if ((mask & 3) == 0)
            return 0;
        w->port = mask - 1;
        show(kSlotSelect, kMcSaveSlotSelect, false);
        setMenuId(kSlotSelect, w->port);
        show(kCheck, kMcSaveReadListStart);
        return 0;
    }
    case kMcSaveSlotSelect: {
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            w->slotSelectShown = 1;
            w->port = selectedId();
            show(kCheck, kMcSaveReadListStart);
            return 0;
        }
        if ((buttons & 2u) == 0)
            return 0;
        if (noContinue != 0)
            state = kMcSaveClose;
        else
            toContinue();
        hide(kSlotSelect);
        return 0;
    }
    case kMcSaveReadListStart:
        mcSaveSetSlotNumber(obj, w->port);
        w->ioCommand = kMcCardIoReadList;
        w->cardChanged = 0;
        w->commandDone = 0;
        show(kCheck, kMcSaveReadList);
        return 0;
    case kMcSaveReadList: {
        progress(2);
        if (w->commandDone == 0)
            return 0;
        const std::int32_t result = mcLoadResult(workAddr);
        w->commandDone = 0;
        progress(100);
        if (!(result < -1)) {
            if (w->mainDataInfo.cardState == ::manager::kMcCardNoSpace) {
                show(kVolNothing, kMcSaveNoSpace);
                ::manager::SpriteMenuSetPartsDefValueByHashStr(
                    o, ps2ptr<const char>(kVolNothing),
                    ps2ptr<const char>(cell::gamecore::strSaveBootFilesize),  // "SAVE_BOOT_FILESIZE"
                    ::manager::mcMainNeedCluster);
            } else {
                state = kMcSaveFileSelectOpen;
                w->ioCommand = kMcCardIoPoll;
                w->cardChanged = 0;
                w->commandDone = 0;
            }
        } else if (result == -3) {
            showLayer(layerOf(w->port != -1 ? kNothing : kNothing2), kMcSaveNoCard, true);
        } else if (result == -2) {
            show(kFormatAlert, kMcSaveFormatAlert);
            setMenuId(kFormatAlert, 1);
            w->ioCommand = kMcCardIoPoll;
            w->cardChanged = 0;
            w->commandDone = 0;
        } else {
            show(kAccessFail, kMcSaveAccessFail);
        }
        hide(kCheck);
        return 0;
    }
    case kMcSaveFileSelectOpen:
        if (cardCheck())
            return 0;
        show(kFileSelect, kMcSaveFileSelect);
        setSpriteMenuLayerAlphaWithFormatting(obj, ps2ptr<::manager::SpriteMenuClass>(cls), workAddr, kFileSelect, 1,
                                              128.0f);
        ::manager::SpriteMenuSetDispFlagByHash(o, hash(kButtonManual), 1);
        return 0;
    case kMcSaveFileSelect: {
        if (cardCheck())
            return 0;
        if (saveDeleteStep(w))
            return 0;
        if (savePageReading()) {
            if (w->commandDone == 0)
                return 0;
            savePageReading() = false;
            if (mcLoadResult(workAddr) < -1 || w->mainDataInfo.cardState == ::manager::kMcCardNoSpace) {
                hide(kFileSelect);
                hide(kButtonManual);
                state = kMcSaveReadList;
                return 0;
            }
            w->commandDone = 0;
            w->ioCommand = kMcCardIoPoll;
            w->cardChanged = 0;
            w->selectedFile = 0;
            setSpriteMenuLayerAlphaWithFormatting(obj, ps2ptr<::manager::SpriteMenuClass>(cls), workAddr, kFileSelect,
                                                  1, 128.0f);
            return 0;
        }
        if (saveListPopupBusy())
            return 0;
        {
            std::int32_t file = -1;
            if (saveListTakeYes(file) == pauseSaveUi::kActDelete) {
                saveDeleteStart(w, file);
                return 0;
            }
        }
        if (savePageSwitch(cls, false)) {
            savePageReading() = true;
            w->ioCommand = kMcCardIoReadList;
            w->cardChanged = 0;
            w->commandDone = 0;
            return 0;
        }
        if (saveListDeletePressed()) {
            if (fileRec(selectedId())->valid == 1)
                saveListAsk(pauseSaveUi::kActDelete, selectedId(), saveDeleteQuestion(workAddr, selectedId()));
            else
                ::manager::sePlaySystemSound(static_cast<std::int32_t>(
                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_cancel2"))));
            return 0;
        }
        if (saveListCharacterPressed()) {
            saveListAskCharacter();
            return 0;
        }
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            w->selectedFile = selectedId();
            if (fileRec(w->selectedFile)->valid == 1) {
                show(kOverwrite, kMcSaveOverwriteConfirm);
                const std::uint32_t layer = layerRec(ps2ptr<::manager::SpriteMenuClass>(cls)->selectLayer);
                const ::manager::McGameData* const file = fileRec(w->selectedFile);
                for (std::int32_t i = 0;
                     i < static_cast<std::int32_t>((ps2ptr<::manager::SpriteMenuLayer>(layer)->state >>
                                                    ::manager::kSpriteLayerPartCountShift) &
                                                   ::manager::kSpriteLayerPartCountMask);
                     ++i) {
                    const std::uint32_t rec = ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.get()[i].partsDef;
                    if ((ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags & ::manager::kMenuPartLinked) != 0)
                        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->value =
                            file->valid == 1 ? static_cast<std::int8_t>(file->omakeData[0]) : 0;
                }
                updateUIListEntries(obj, cls, workAddr, w->selectedFile);
                setMenuId(kOverwrite, 1);
            } else {
                w->ioCommand = kMcCardIoSave;
                w->cardChanged = 0;
                w->commandDone = 0;
                show(kSaving, kMcSaveSaving);
            }
            hide(kButtonManual);
            return 0;
        }
        if ((buttons & 2u) == 0)
            return 0;
        if (w->slotSelectShown != 0) {
            show(kSlotSelect, kMcSaveSlotSelect);
            setMenuId(kSlotSelect, 0);
        } else if (noContinue != 0) {
            state = kMcSaveClose;
        } else {
            toContinue();
        }
        hide(kFileSelect);
        hide(kButtonManual);
        return 0;
    }
    case kMcSaveOverwriteConfirm: {
        if (cardCheck())
            return 0;
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0 && selectedId() == 0) {
            w->cardChanged = 0;
            w->ioCommand = kMcCardIoSave;
            w->commandDone = 0;
            hide(kOverwrite);
            show(kSaving, kMcSaveSaving);
            return 0;
        }
        if ((buttons & 3u) == 0)
            return 0;
        hide(kOverwrite);
        show(kFileSelect, kMcSaveFileSelect);
        ::manager::SpriteMenuSetDispFlagByHash(o, hash(kButtonManual), 1);
        return 0;
    }
    case kMcSaveSaving: {
        progress(1);
        if (w->commandDone == 0)
            return 0;
        const std::int32_t result = portResult();
        w->commandDone = 0;
        progress(100);
        if (result >= 0) {
            noContinue = 1;
            hide(kSaving);
            setSpriteMenuLayerAlphaWithFormatting(obj, ps2ptr<::manager::SpriteMenuClass>(cls), workAddr, kFileSelect,
                                                  1, 128.0f);
            show(kSaveFinish, kMcSaveSaveFinish);
        } else {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(obj), 0);
            show(kSaveFail, kMcSaveSaveFail);
        }
        return 0;
    }
    case kMcSaveFormatAlert: {
        if (cardCheck())
            return 0;
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0 && selectedId() == 0) {
            w->ioCommand = kMcCardIoFormat;
            w->cardChanged = 0;
            w->commandDone = 0;
            show(kFormating, kMcSaveFormatting);
        } else if ((buttons & 3u) != 0) {
            toBackHome();
        } else {
            return 0;
        }
        hide(kFormatAlert);
        return 0;
    }
    case kMcSaveFormatting: {
        progress(1);
        if (w->commandDone == 0)
            return 0;
        const std::int32_t result = portResult();
        w->commandDone = 0;
        progress(100);
        if (result == 0)
            show(kFormated, kMcSaveFormatted);
        else
            show(kFormatFail, kMcSaveFormatFail);
        hide(kFormating);
        return 0;
    }
    case kMcSaveFormatted:
        if ((pad() & 3u) == 0)
            return 0;
        show(kCheck, kMcSaveReadListStart);
        hide(kFormated);
        return 0;
    case kMcSaveContinue: {
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            if (selectedId() == 1)
                restartCheck();
            else
                state = kMcSaveClose;
        } else if ((buttons & 2u) != 0) {
            restartCheck();
        } else {
            return 0;
        }
        hide(kContinue);
        return 0;
    }
    case kMcSaveClose:
        ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(obj), 0);
        state = kMcSaveFadeOut;
        return 0;
    case kMcSaveFadeOut:
        if (::manager::SpriteMenuIsFadeCheckSelectLayer(o) != 0)
            return 0;
        w->ioRunning = 0;
        state = kMcSaveDone;
        return 1;
    case kMcSaveNoCard:
        if ((pad() & 3u) == 0)
            return 0;
        toBackHome();
        hide(kNothing);
        hide(kNothing2);
        return 0;
    case kMcSaveBackHome:
        if ((pad() & 1u) == 0)
            return 0;
        if (selectedId() != 0) {
            state = kMcSaveClose;
            return 0;
        }
        restartCheck();
        hide(kBackHome);
        return 0;
    case kMcSaveNoSpace:
        if ((pad() & 3u) == 0)
            return 0;
        toBackHome();
        hide(kVolNothing);
        return 0;
    case kMcSaveAccessFail:
    case kMcSaveSaveFail:
    case kMcSaveFormatFail: {
        if ((pad() & 3u) == 0)
            return 0;
        hide(state == kMcSaveAccessFail ? kAccessFail : state == kMcSaveSaveFail ? kSaveFail : kFormatFail);
        toBackHome();
        return 0;
    }
    case kMcSaveSaveFinish:
        if ((pad() & 3u) == 0)
            return 0;
        state = kMcSaveClose;
        return 0;
    default:
        return 0;
    }
}

}  // namespace gamecore
