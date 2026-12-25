#pragma once

#include <cstdint>

#include "memory_card_work_struct.h"
#include "pause_save_ui_backend.h"
#include "save_pages_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../save/save_point_struct.h"
#include "../save/omake_stat_struct.h"

// Forward declarations for kernel namespace
namespace kernel {
uint32_t MakeStrHashValue(const char* str);
}

// Forward declarations for manager namespace - these are the REAL definitions
namespace manager {
void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);
int32_t SpriteMenuIsFadeCheckSelectLayer(uint8_t* param);
void SpriteMenuSetDispFlagByHash(uint8_t* obj, uint32_t hash, int enable);
inline void SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(std::uint8_t* menu, const char* layerName,
                                                                 const char* partsName, std::int32_t value);
extern int32_t DldSysUndefSymbol;
inline int32_t mcGetInfo(int32_t port, int32_t slot);  // save/memory_card.h
inline int32_t mcGetMainDataInfo(int32_t port, int32_t slot, int32_t infoPtr);
inline int32_t mcSaveGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t iconData, int32_t dateInfo);
inline int32_t mcLoadGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t saveTable);
inline int32_t mcLoadOptionData(int32_t port, int32_t slot);
inline int32_t mcDeleteGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t dateInfo);
inline int32_t mcFormat(int32_t port, int32_t slot);
inline int32_t mcGetLastSaveGameDataIndex(int32_t mcInfo);
inline float mcGetProcessPer();
inline void mcReqSetWaitFunc(int32_t value);  // game_util/region.h
inline int32_t sePlaySystemSound(int32_t seId);
}
inline void getPosOnMap(float* pos, float* outX, float* outY);  // stage/seamless_stage_obj_init.h
namespace gamecore {
inline int getSavedPlaceId();                      // save/save_point_place_id.h
inline void setSavedPlaceId(int32_t placeId);      // save/save_data.h
inline std::uintptr_t gStatGetOmakeStatAdrs();     // gameflow/st_opflow_lws_and_omake.h
inline void gstatBootMcCurSetLastSaveOmakeStat();  // save/gstat_save.h
void scrRun();
}

// Use the extern "C" sprite menu functions from sprite_menu.h
extern "C" {
// sprite_menu.h - already defined there with extern "C" linkage
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash);
void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);
void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);
int SpriteMenuGetSelectMenuIdBySpriteMenuClass(void* cls);
}

inline void updateUIListEntries(std::uint32_t obj, std::uint32_t cls, std::uint32_t work,
                                std::int32_t file);                            // ui/ui_list_entries.h
inline void setLoadMapOffset(float x, float y, int32_t flag1, int32_t flag2);  // boot/set_load_map_offset.h

namespace gamecore {

enum McCardIoCommand : std::int32_t {  // guess
    kMcCardIoIdle = 0,                 // guess
    kMcCardIoPoll = 1,                 // guess
    kMcCardIoRescan = 2,               // guess
    kMcCardIoReadList = 3,             // guess
    kMcCardIoLoad = 4,                 // guess
    kMcCardIoSave = 5,                 // guess
    kMcCardIoFormat = 6,               // guess
    kMcCardIoDelete = 7,               // guess
};

enum McLoadMenuState : std::int32_t {  // guess
    kMcLoadDone = 0,                   // guess
    kMcLoadInit = 1,                   // guess
    kMcLoadCardCheck = 2,              // guess
    kMcLoadSlotSelect = 3,             // guess
    kMcLoadReadList = 4,               // guess
    kMcLoadFileSelectOpen = 5,         // guess
    kMcLoadFileSelect = 6,             // guess
    kMcLoadConfirm = 7,                // guess
    kMcLoadLoading = 8,                // guess
    kMcLoadFormatAlert = 9,            // guess
    kMcLoadFormatting = 10,            // guess
    kMcLoadFormatted = 11,             // guess
    kMcLoadFormatFail = 12,            // guess
    kMcLoadClose = 13,                 // guess
    kMcLoadFadeOut = 14,               // guess
    kMcLoadNoCard = 15,                // guess
    kMcLoadNoSaveBack = 17,            // guess
    kMcLoadNoSave = 18,                // guess
    kMcLoadAccessFail = 20,            // guess
    kMcLoadLoadFail = 21,              // guess
};

// Global state variable at 0x4020A144 (gcGlobalVar + 0x1144).  A REFERENCE into the 1:1 seeded
// window, defined in link/link_globals.cpp; an object here would be a second host storage.
extern int32_t& gcGlobalVar_mc_state;  // 0x4020A144

extern int32_t& gcGlobalVar_mc_save_state;  // 0x4020A140

extern uint32_t (&gcGlobalVar_layerStrArray)[16];  // 0x4022E050

inline const char* const kStr_MEMOCA_CHECK = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaCheck));  // sect8+0x1740 "MEMOCA_CHECK"
inline const char* const kStr_MAP_ALL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMapAll));  // sect8+0x1AA8 "MAP_ALL"
inline const char* const kStr_SLOT_SELECT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strSlotSelect));  // sect8+0x1898 "SLOT_SELECT"
inline const char* const kStr_MEMOCA_NOTHING = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaNothing));  // "MEMOCA_NOTHING"
inline const char* const kStr_LOADFILE_SELECT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strLoadfileSelect));  // sect8+0x1A38 "LOADFILE_SELECT"
inline const char* const kStr_SAVEDATA_NOTHING = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strSavedataNothing));  // sect8+0x1A58 "SAVEDATA_NOTHING"
inline const char* const kStr_MEMOCA_ACCESS_FAIL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaAccessFail));  // sect8+0x1768 "MEMOCA_ACCESS_FAIL"
inline const char* const kStr_DATALOAD_ALERT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strDataloadAlert));  // sect8+0x1A70 "DATALOAD_ALERT"
inline const char* const kStr_MAMOCA_EJECT_ALERT = ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
    cell::gamecore::strMamocaEjectAlert));  // sect8+0x1A80 "MAMOCA_EJECT_ALERT" (sic -- the game's own typo)
inline const char* const kStr_DATALOAD_FAIL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strDataloadFail));  // sect8+0x1A98 "DATALOAD_FAIL"
inline const char* const kStr_MEMOCA_FORMATING = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaFormating));  // sect8+0x1798 "MEMOCA_FORMATING"
inline const char* const kStr_MEMOCA_FORMATED = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaFormated));  // sect8+0x17B0 "MEMOCA_FORMATED"
inline const char* const kStr_MEMOCA_FORMAT_FAIL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaFormatFail));  // sect8+0x17C0 "MEMOCA_FORMAT_FAIL"
inline const char* const kStr_MEMOCA_FORMAT_ALERT = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strMemocaFormatAlert));  // sect8+0x1780 "MEMOCA_FORMAT_ALERT"
inline const char* const kStr_BUTTON_MANUAL = ::kernel::ps2mem::ps2ptr<const char>(
    static_cast<std::uint32_t>(cell::gamecore::strButtonManual));  // sect8+0x1878 "BUTTON_MANUAL"

// Exact port of initFallenEffectBatch12 (RETAIL GAMECORE 0x40166520)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015EDC8 -- the card test is the port's bit (both when no port), the
// state is 0x4022D6F8, and the alert layers are shown before being selected
// UPGRADED: mods -- initFallenEffectBatch12 is hookable
// The load menu's card-pulled check: when the child saw a change and the port's card is gone, hide every load
// layer and show MEMOCA_NOTHING(2). Returns 1 when it did.
inline uint32_t initFallenEffectBatch12(void* param1, void* param2) {
    AOM_MOD_HOOK(initFallenEffectBatch12, param1, param2);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* const menu = static_cast<uint8_t*>(param1);
    MemoryCardWork* const w = static_cast<MemoryCardWork*>(param2);
    if (w->cardChanged == 0)
        return 0;
    const int32_t bit = w->port == -1 ? 3 : (1 << w->port);
    w->cardChanged = 0;
    if ((w->cardMask & bit) != 0)
        return 0;
    for (const uint32_t name :
         {cell::gamecore::strMemocaCheck, cell::gamecore::strMemocaAccessFail, cell::gamecore::strSavedataNothing,
          cell::gamecore::strLoadfileSelect, cell::gamecore::strDataloadAlert, cell::gamecore::strMamocaEjectAlert,
          cell::gamecore::strDataloadFail, cell::gamecore::strMemocaFormatAlert, cell::gamecore::strMemocaFormating,
          cell::gamecore::strMemocaFormated, cell::gamecore::strMemocaFormatFail, cell::gamecore::strButtonManual})
        ::manager::SpriteMenuSetDispFlagByHash(menu, ::kernel::MakeStrHashValue(ps2ptr<const char>(name)), 0);
    w->ioCommand = kMcCardIoRescan;
    w->cardChanged = 0;
    w->commandDone = 0;
    const uint32_t nothing = w->port != -1 ? cell::gamecore::strMemocaNothing
                                           : cell::gamecore::strMemocaNothing2;  // MEMOCA_NOTHING / MEMOCA_NOTHING2
    const int32_t layer = static_cast<int32_t>(::SpriteMenuGetLayerNoByHash(
        reinterpret_cast<uintptr_t>(menu), ::kernel::MakeStrHashValue(ps2ptr<const char>(nothing))));
    gcGlobalVar_mc_state = kMcLoadNoCard;
    if (layer != -1) {
        ::SpriteMenuSetDispFlag(reinterpret_cast<uintptr_t>(menu), static_cast<uintptr_t>(layer), 1);
        ::SpriteMenuSetLayer(reinterpret_cast<uintptr_t>(menu), static_cast<uintptr_t>(layer));
    }
    return 1;
}

inline void setSpriteMenuLayerAlphaWithFormatting(std::uint32_t obj, ::manager::SpriteMenuClass* cls,
                                                  std::uint32_t work, std::uint32_t layerName, std::int32_t keep,
                                                  float alpha);  // ui/sprite_menu_layer_alpha.h

// The RETAIL load/save work block (.bss 0x4023B3F8): +0 child running, +4 child command, +8/+C port status,
// +10 card change seen, +14 card mask, +1C polled port, +20 command done, +24 load ok, +28 port, +2C file,
// +30 percent, +34 slot-select shown, +38 the main-data info (ten 0x98-byte file records from +0x110),
// +700 the save point.  0x4022D6FC/+700 the map offset (current, x/y), 0x4022D704/+708 its target,
// 0x4022D70C/+710 the place id and area handed to setLoadMapOffset.

inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);  // effects/save_point_markers.h

// Exact port of mcLoadMapStep (RETAIL GAMECORE 0x40166288)
// Name invented: not in the binary
// Eases the load map's offset 0.6 of the way to its target each frame, snapping inside one unit.
inline void mcLoadMapStep() {
    using ::kernel::ps2mem::ps2ptr;
    float& curX = loadMapCurX();
    float& curY = loadMapCurY();
    const float tgtX = loadMapTargetX();
    const float tgtY = loadMapTargetY();
    const float kEase = 0.6f;  // 0x3F199999
    if (tgtX != curX)
        curX = ::vu0::ps2_fadd(curX, ::vu0::ps2_fmul(::vu0::ps2_fsub(tgtX, curX), kEase));
    if (tgtY != curY)
        curY = ::vu0::ps2_fadd(curY, ::vu0::ps2_fmul(::vu0::ps2_fsub(tgtY, curY), kEase));
    const float dx = ::vu0::ps2_fsub(tgtX, curX);
    if (dx < 0.0f ? -1.0f < dx : dx < 1.0f)
        curX = tgtX;
    const float dy = ::vu0::ps2_fsub(tgtY, curY);
    if (dy < 0.0f ? -1.0f < dy : dy < 1.0f)
        curY = tgtY;
    ::setLoadMapOffset(curX, curY, loadMapPlaceId(), loadMapBossClearCnt());
}

// Exact port of mcLoadMapFocus (RETAIL GAMECORE 0x401663D0)
// Name invented: not in the binary
// Points the load map at a save point: a1, or (a1 == 0) the SH_SavePoint record whose place id is 0x4022D70C.
inline void mcLoadMapFocus(std::uint32_t /*obj*/, std::uint32_t entry) {
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t savePoints = ::kernel::xff_import::resolveImport("SH_SavePointDEFAULT");
    const std::uint32_t table =
        static_cast<std::uint32_t>(::manager::DldSysUndefSymbol) == savePoints ? 0u : savePoints;
    const std::uint32_t records = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
    if (entry == 0) {
        const std::int32_t count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        for (std::int32_t i = 0; i < count; ++i) {
            const std::uint32_t rec = records + static_cast<std::uint32_t>(i) * sizeof(::gamecore::SavePoint);
            if (ps2ptr<::gamecore::SavePoint>(rec)->placeId == loadMapPlaceId()) {
                entry = rec;
                break;
            }
        }
        if (entry == 0)
            return;
    }
    alignas(16) float center[4];
    alignas(16) float pos[4] = {-ps2ptr<::gamecore::SavePoint>(entry)->markerPos[0],
                                ps2ptr<::gamecore::SavePoint>(entry)->markerPos[1],
                                -ps2ptr<::gamecore::SavePoint>(entry)->markerPos[2], 1.0f};
    YattsukeGetSeamlessAreaCenter(center, ps2ptr<::gamecore::SavePoint>(entry)->areaId);
    for (int k = 0; k < 3; ++k)
        pos[k] = ::vu0::ps2_fadd(pos[k], center[k]);
    float mapX = 0.0f;
    float mapY = 0.0f;
    ::getPosOnMap(pos, &mapX, &mapY);
    const float x = ::vu0::ps2_fmul(::vu0::ps2_fmul(mapX, 512.0f), 0.1f);
    const float y = ::vu0::ps2_fmul(::vu0::ps2_fmul(-mapY, 512.0f), 0.1f);
    loadMapTargetX() = -x;
    loadMapTargetY() = -y;
}

// Exact port of mcLoadSetSlotNumber (RETAIL GAMECORE 0x401667B0)
// Name invented: not in the binary
// Writes the card port into LOAD_MEMOCASLOT_NUMBER on every load alert.
inline void mcLoadSetSlotNumber(std::uint32_t obj, std::int32_t port) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = ps2ptr<std::uint8_t>(obj);
    const char* const kSlot = ps2ptr<const char>(cell::gamecore::strLoadMemocaslotNumber);  // "LOAD_MEMOCASLOT_NUMBER"
    for (const std::uint32_t layer :
         {cell::gamecore::strDataloadFail, cell::gamecore::strMemocaAccessFail, cell::gamecore::strMemocaCheck,
          cell::gamecore::strMemocaFormating, cell::gamecore::strMemocaFormatAlert, cell::gamecore::strMemocaFormatFail,
          cell::gamecore::strMemocaNothing, cell::gamecore::strSavedataNothing, cell::gamecore::strMamocaEjectAlert})
        ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(o, ps2ptr<const char>(layer), kSlot, port);
}

extern "C" std::int32_t aomcc_mcLoadCheck_exec(std::uint32_t ps2CodeWord);  // link/bridges/aomcc_dispatch.h

// Exact port of mcCardIoScript (RETAIL GAMECORE 0x40163110)
// Name invented: not in the binary
// UPGRADED: options_ui -- command 7 deletes file w->selectedFile of port w->port (the card manager's mcDeleteGameData)
// The card-I/O child of both memory-card menus (createMcCheckScript): runs work+4's command, then raises +0x20.
// 1 polls both ports, 2 rescans them, 3 reads the file list, 4 loads (and the option data when 0x4023BB00's
// check accepts it), 5 saves, 6 formats.
inline void mcCardIoScript(void* workPtr) {
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t workAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(workPtr));
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(workAddr);
    const std::int32_t info = static_cast<std::int32_t>(workAddr + 0x38u);
    auto isCard = [](std::int32_t r) { return r == 0 || r == 2 || r == 3 || r == 5; };
    auto pollPorts = [&](bool track) {
        for (std::int32_t port = 0; port < 2; ++port) {
            if (track)
                w->polledPort = port;
            const std::int32_t r = ::manager::mcGetInfo(port, 0);
            w->portStatus[port] = r;
            if (isCard(r))
                w->cardMask |= 1 << port;
            else
                w->cardMask &= ~(1 << port);
        }
    };
    while (w->ioRunning != 0) {
        const std::int32_t mask = w->cardMask;
        switch (w->ioCommand) {
        case kMcCardIoPoll:
            pollPorts(false);
            if (mask != w->cardMask)
                w->cardChanged = 1;
            break;
        case kMcCardIoRescan:
            w->progressPercent = 0;
            pollPorts(true);
            w->polledPort = -1;
            w->commandDone = 1;
            w->ioCommand = kMcCardIoIdle;
            break;
        case kMcCardIoReadList: {
            w->progressPercent = 0;
            const std::int32_t r = ::manager::mcGetInfo(w->port, 0);
            w->portStatus[w->port] = r;
            if (isCard(r)) {
                const std::int32_t r2 = ::manager::mcGetMainDataInfo(w->port, 0, info);
                w->portStatus[w->port] = r2;
                if (r2 == 0) {
                    const std::int32_t last = ::manager::mcGetLastSaveGameDataIndex(info);
                    w->selectedFile = last;
                    if (!(static_cast<std::uint32_t>(last) < 10u))
                        w->selectedFile = 0;
                }
            }
            w->ioCommand = kMcCardIoIdle;
            w->commandDone = 1;
            break;
        }
        case kMcCardIoLoad: {
            w->progressPercent = 0;
            const std::int32_t r = ::manager::mcGetInfo(w->port, 0);
            w->portStatus[w->port] = r;
            bool ok = false;
            if (isCard(r)) {
                const std::uint32_t check = mcLoadCheck();
                bool loadOptions = false;
                if (check != 0)
                    loadOptions = aomcc_mcLoadCheck_exec(check) == 0;
                const std::int32_t r2 = ::manager::mcLoadGameData(w->port, 0, w->selectedFile, info);
                w->portStatus[w->port] = r2;
                if (r2 == 0)
                    ok = !loadOptions || ::manager::mcLoadOptionData(w->port, 0) == 0;
            }
            if (ok) {
                w->ioSucceeded = 1;
            } else {
                w->ioSucceeded = 0;
                w->selectedFile = -1;
            }
            w->ioCommand = kMcCardIoIdle;
            w->commandDone = 1;
            break;
        }
        case kMcCardIoSave: {
            w->progressPercent = 0;
            const std::int32_t r = ::manager::mcGetInfo(w->port, 0);
            w->portStatus[w->port] = r;
            if (isCard(r)) {
                const int savedPlace = ::gamecore::getSavedPlaceId();
                const std::uint32_t point = w->savePointRecord;
                ::gamecore::setSavedPlaceId(point != 0 ? ps2ptr<SavePoint>(point)->placeId : 99);
                const std::uintptr_t omake = ::gamecore::gStatGetOmakeStatAdrs();
                const std::int32_t r2 = ::manager::mcSaveGameData(
                    w->port, 0, w->selectedFile, static_cast<std::int32_t>(static_cast<std::uint32_t>(omake)), info);
                w->portStatus[w->port] = r2;
                if (r2 != 0) {
                    w->ioSucceeded = 0;
                    w->selectedFile = -1;
                    ::gamecore::setSavedPlaceId(savedPlace);
                } else {
                    ::gamecore::gstatBootMcCurSetLastSaveOmakeStat();
                    w->ioSucceeded = 1;
                }
            } else {
                w->ioSucceeded = 0;
                w->selectedFile = -1;
            }
            w->ioCommand = kMcCardIoIdle;
            w->commandDone = 1;
            break;
        }
        case kMcCardIoFormat: {
            w->progressPercent = 0;
            const std::int32_t r = ::manager::mcGetInfo(w->port, 0);
            w->portStatus[w->port] = r;
            if (r == 3 || r == 5)
                w->portStatus[w->port] = ::manager::mcFormat(w->port, 0);
            w->ioCommand = kMcCardIoIdle;
            w->commandDone = 1;
            break;
        }
        case kMcCardIoDelete: {
            w->progressPercent = 0;
            const std::int32_t r = ::manager::mcGetInfo(w->port, 0);
            w->portStatus[w->port] = r;
            if (isCard(r))
                w->portStatus[w->port] = ::manager::mcDeleteGameData(w->port, 0, w->selectedFile, info);
            w->ioCommand = kMcCardIoIdle;
            w->commandDone = 1;
            break;
        }
        default:
            break;
        }
        ::gamecore::scrRun();
    }
}

// Exact port of mcLoadResult (RETAIL GAMECORE 0x401635B8)
// Name invented: not in the binary
// The file-list outcome for the selected port: the last-saved file (0 when unset) if any file is valid, -1 for
// none, -3 for no card or the port's status 1, -2 for unformatted/broken (3/5), -4 otherwise.
inline std::int32_t mcLoadResult(std::uint32_t workAddr) {
    using ::kernel::ps2mem::ps2ptr;
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(workAddr);
    if (w->port == -1)
        return -3;
    const std::int32_t st = w->portStatus[w->port];
    if (st == 0) {
        bool any = false;
        for (std::int32_t i = 0; i < 10; ++i)
            if (w->mainDataInfo.mcGameDataD8[i].valid == 1) {
                any = true;
                break;
            }
        if (!any)
            return -1;
        return w->selectedFile < 0 ? 0 : w->selectedFile;
    }
    if (st == 1)
        return -3;
    if (st == 3 || st == 5)
        return -2;
    return -4;
}

// Exact port of mcLoadMenuStateMachine (RETAIL GAMECORE 0x401668C0)
// Name invented: not in the binary
// UPGRADED: pc_save_ui -- states 6 and 18: left/right switch page (state 18 only to a page with saves); state 6
// re-reads the card and refills the list in place, an empty page too (state 4 only when the card read fails)
// UPGRADED: options_ui -- states 3 and 6: Delete on the other face button, the pause Load's Yes / No, and the
// title's load of a pause Load's file without input
// UPGRADED: options_ui -- state 6: Square lists the save's mods, and a save with some missing asks once, naming them
// UPGRADED: player_character -- state 6: a save whose character is not available opens an alert in place of the load
// memoryCardLoadScript's step: a0 = the menu object, a1 = its class, a2 = the work block; state 0x4022D6F8.
// Returns 1 once the menu has faded out. States 9..12 store their next state in the SAVE state cell 0x4022D6F0,
// as the binary does.
inline bool mcLoadMenuStateMachine(std::uint32_t obj, std::uint32_t cls, std::uint32_t workAddr) {
    using ::kernel::ps2mem::ps2ptr;
    std::uint8_t* const o = ps2ptr<std::uint8_t>(obj);
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(workAddr);
    std::int32_t& state = mcState();
    std::int32_t& saveState = mcSaveState();
    constexpr std::uint32_t kNothing = cell::gamecore::strMemocaNothing;          // "MEMOCA_NOTHING"
    constexpr std::uint32_t kNothing2 = cell::gamecore::strMemocaNothing2;        // "MEMOCA_NOTHING2"
    constexpr std::uint32_t kCheck = cell::gamecore::strMemocaCheck;              // "MEMOCA_CHECK"
    constexpr std::uint32_t kAccessFail = cell::gamecore::strMemocaAccessFail;    // "MEMOCA_ACCESS_FAIL"
    constexpr std::uint32_t kFormatAlert = cell::gamecore::strMemocaFormatAlert;  // "MEMOCA_FORMAT_ALERT"
    constexpr std::uint32_t kFormating = cell::gamecore::strMemocaFormating;      // "MEMOCA_FORMATING"
    constexpr std::uint32_t kFormated = cell::gamecore::strMemocaFormated;        // "MEMOCA_FORMATED"
    constexpr std::uint32_t kFormatFail = cell::gamecore::strMemocaFormatFail;    // "MEMOCA_FORMAT_FAIL"
    constexpr std::uint32_t kButtonManual = cell::gamecore::strButtonManual;      // "BUTTON_MANUAL"
    constexpr std::uint32_t kSlotSelect = cell::gamecore::strSlotSelect;          // "SLOT_SELECT"
    constexpr std::uint32_t kFileSelect = cell::gamecore::strLoadfileSelect;      // "LOADFILE_SELECT"
    constexpr std::uint32_t kSaveNothing = cell::gamecore::strSavedataNothing;    // "SAVEDATA_NOTHING"
    constexpr std::uint32_t kLoadAlert = cell::gamecore::strDataloadAlert;        // "DATALOAD_ALERT"
    constexpr std::uint32_t kEjectAlert = cell::gamecore::strMamocaEjectAlert;    // "MAMOCA_EJECT_ALERT"
    constexpr std::uint32_t kLoadFail = cell::gamecore::strDataloadFail;          // "DATALOAD_FAIL"

    auto hash = [](std::uint32_t str) { return ::kernel::MakeStrHashValue(ps2ptr<const char>(str)); };
    auto layerOf = [&](std::uint32_t str) {
        return static_cast<std::int32_t>(::SpriteMenuGetLayerNoByHash(obj, hash(str)));
    };
    auto hide = [&](std::uint32_t str) { ::manager::SpriteMenuSetDispFlagByHash(o, hash(str), 0); };
    // The state store sits in the delay slot of the -1 test, so it lands even without the layer.
    auto show = [&](std::uint32_t str, std::int32_t& cell, std::int32_t next, bool select) {
        const std::int32_t layer = layerOf(str);
        cell = next;
        if (layer != -1) {
            ::SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(layer), 1);
            if (select)
                ::SpriteMenuSetLayer(obj, static_cast<std::uintptr_t>(layer));
        }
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
    // Raises the percent by `step` (capped at 100), then takes the card's own figure, into every 0x200 part
    // of the selected layer.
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
    // 0x40167914: the command result for the selected port.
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
    auto noCard = [&]() {
        const std::int32_t port = w->port;
        w->ioCommand = kMcCardIoRescan;
        w->cardChanged = 0;
        w->commandDone = 0;
        show(port != -1 ? kNothing : kNothing2, state, kMcLoadNoCard, true);
    };
    auto fileRec = [&](std::int32_t file) { return &w->mainDataInfo.mcGameDataD8[file]; };

    switch (state) {
    case kMcLoadInit: {
        loadMapPlaceId() = 23;
        loadMapBossClearCnt() = 0;
        mcLoadMapFocus(obj, 0);
        loadMapCurY() = loadMapTargetY();
        loadMapCurX() = loadMapTargetX();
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
        show(kCheck, state, kMcLoadCardCheck, true);
        w->port = -1;
        w->ioCommand = kMcCardIoRescan;
        w->cardChanged = 0;
        w->commandDone = 0;
        return false;
    }
    case kMcLoadCardCheck: {
        if (w->polledPort != -1)
            ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(
                o, ps2ptr<const char>(kCheck), ps2ptr<const char>(cell::gamecore::strLoadMemocaslotNumber),
                w->polledPort);
        progress(10);
        if (w->commandDone == 0)
            return false;
        w->commandDone = 0;
        progress(100);
        const std::int32_t mask = w->cardMask;
        if (mask == 0) {
            noCard();
            hide(kCheck);
            return false;
        }
        if ((mask & 3) == 3) {
            show(kSlotSelect, state, kMcLoadSlotSelect, true);
            setMenuId(kSlotSelect, 0);
            hide(kCheck);
            return false;
        }
        if ((mask & 3) == 0)
            return false;
        w->port = mask - 1;
        show(kSlotSelect, state, kMcLoadSlotSelect, false);
        setMenuId(kSlotSelect, w->port);
        show(kCheck, state, kMcLoadReadList, true);
        w->cardChanged = 0;
        w->ioCommand = kMcCardIoReadList;
        w->commandDone = 0;
        return false;
    }
    case kMcLoadSlotSelect: {
        loadMapPlaceId() = 23;
        loadMapBossClearCnt() = 0;
        mcLoadMapFocus(obj, 0);
        const std::uint32_t buttons = pad();
        const std::int32_t autoPort = pauseLoadAutoPort();
        if ((buttons & 1u) != 0 || autoPort >= 0) {
            w->slotSelectShown = 1;
            w->port = autoPort >= 0 ? autoPort : selectedId();
            show(kCheck, state, kMcLoadReadList, true);
            w->cardChanged = 0;
            w->ioCommand = kMcCardIoReadList;
            w->commandDone = 0;
            return false;
        }
        if ((buttons & 2u) == 0)
            return false;
        state = kMcLoadClose;
        hide(kSlotSelect);
        return false;
    }
    case kMcLoadReadList: {
        mcLoadSetSlotNumber(obj, w->port);
        progress(2);
        if (w->commandDone == 0)
            return false;
        const std::int32_t result = mcLoadResult(workAddr);
        w->commandDone = 0;
        progress(100);
        w->cardChanged = 0;
        w->ioCommand = kMcCardIoPoll;
        w->commandDone = 0;
        if (result >= 0) {
            state = kMcLoadFileSelectOpen;
        } else if (result == -3) {
            noCard();
        } else if (static_cast<std::uint32_t>(result + 2) < 2u) {
            show(kSaveNothing, state, kMcLoadNoSave, true);
        } else {
            show(kAccessFail, state, kMcLoadAccessFail, true);
        }
        hide(kCheck);
        return false;
    }
    case kMcLoadFileSelectOpen:
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        show(kFileSelect, state, kMcLoadFileSelect, true);
        setSpriteMenuLayerAlphaWithFormatting(obj, ps2ptr<::manager::SpriteMenuClass>(cls), workAddr, kFileSelect, 0,
                                              128.0f);
        ::manager::SpriteMenuSetDispFlagByHash(o, hash(kButtonManual), 1);
        return false;
    case kMcLoadFileSelect: {
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        const std::uint32_t listLayer = layerRec(layerOf(kFileSelect));
        const std::uint32_t savePoints = ::kernel::xff_import::resolveImport("SH_SavePointDEFAULT");
        const std::uint32_t table =
            static_cast<std::uint32_t>(::manager::DldSysUndefSymbol) == savePoints ? 0u : savePoints;
        auto row = [&]() {
            return fileRec(
                static_cast<std::int32_t>(ps2ptr<::manager::SpriteMenuLayer>(listLayer)->selectFlags << 11) >> 22);
        };
        const std::int32_t count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        std::uint32_t entry = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        bool found = false;
        for (std::int32_t i = 0; i < count; ++i, entry += sizeof(::gamecore::SavePoint)) {
            const std::int32_t place = ps2ptr<::gamecore::SavePoint>(entry)->placeId;
            if (place == static_cast<std::int8_t>(row()->omakeData[0])) {
                loadMapPlaceId() = place;
                loadMapBossClearCnt() = reinterpret_cast<const ::gamecore::OmakeStat*>(row()->omakeData)->bossClearCnt;
                mcLoadMapFocus(obj, entry);
                found = true;
                break;
            }
        }
        if (!found) {
            loadMapPlaceId() = 23;
            loadMapBossClearCnt() = 0;
            mcLoadMapFocus(obj, 0);
        }
        if (saveDeleteStep(w))
            return false;
        if (savePageReading()) {
            if (w->commandDone == 0)
                return false;
            savePageReading() = false;
            if (mcLoadResult(workAddr) < -1) {
                hide(kFileSelect);
                hide(kButtonManual);
                state = kMcLoadReadList;
                return false;
            }
            w->commandDone = 0;
            w->ioCommand = kMcCardIoPoll;
            w->cardChanged = 0;
            w->selectedFile = 0;
            setSpriteMenuLayerAlphaWithFormatting(obj, ps2ptr<::manager::SpriteMenuClass>(cls), workAddr, kFileSelect,
                                                  0, 128.0f);
            return false;
        }
        if (saveListPopupBusy())
            return false;
        auto isSave = [&](std::int32_t file) { return fileRec(file)->valid == 1; };
        auto cancel2 = [&]() {
            ::manager::sePlaySystemSound(static_cast<std::int32_t>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_cancel2"))));
        };
        auto load = [&](std::int32_t file) {
            w->selectedFile = file;
            w->ioCommand = kMcCardIoLoad;
            w->cardChanged = 0;
            w->commandDone = 0;
            hide(kButtonManual);
            show(kEjectAlert, state, kMcLoadLoading, true);
        };
        {
            std::int32_t file = -1;
            const int yes = saveListTakeYes(file);
            if (yes == pauseSaveUi::kActLoad) {
                load(file);
                return false;
            }
            if (yes == pauseSaveUi::kActDelete) {
                saveDeleteStart(w, file);
                return false;
            }
            if (yes == pauseSaveUi::kActPauseLoad) {
                pauseLoadArm(w->port, file);
                hide(kFileSelect);
                hide(kButtonManual);
                state = kMcLoadClose;
                return false;
            }
        }
        const std::int32_t autoFile = pauseLoadAutoFile();
        if (autoFile >= 0) {
            if (!isSave(autoFile)) {
                hide(kFileSelect);
                hide(kButtonManual);
                state = kMcLoadClose;
                return false;
            }
            load(autoFile);
            return false;
        }
        if (savePageSwitch(cls, false)) {
            savePageReading() = true;
            w->cardChanged = 0;
            w->ioCommand = kMcCardIoReadList;
            w->commandDone = 0;
            return false;
        }
        if (saveListDeletePressed()) {
            if (isSave(selectedId()))
                saveListAsk(pauseSaveUi::kActDelete, selectedId(), saveDeleteQuestion(workAddr, selectedId()));
            else
                cancel2();
            return false;
        }
        if (pauseSaveUi::squarePressed() && saveListModsOffered(selectedId())) {
            saveListShowMods(selectedId());
            return false;
        }
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            if (!isSave(selectedId())) {
                cancel2();
                return false;
            }
            if (saveListCharacterMissing(selectedId()))
                return false;
            if (saveListAskMissingMods(workAddr, selectedId(),
                                       pauseLoadMode() ? pauseSaveUi::kActPauseLoad : pauseSaveUi::kActLoad))
                return false;
            if (optionsUiEnabled() && pauseLoadMode()) {
                saveListAsk(pauseSaveUi::kActPauseLoad, selectedId(), pauseSaveText::text("pause_load_warn"));
                return false;
            }
            w->selectedFile = selectedId();
            show(kLoadAlert, state, kMcLoadConfirm, true);
            const std::uint32_t layer = layerRec(ps2ptr<::manager::SpriteMenuClass>(cls)->selectLayer);
            const ::manager::McGameData* const file = fileRec(w->selectedFile);
            for (std::int32_t i = 0; i < static_cast<std::int32_t>((ps2ptr<::manager::SpriteMenuLayer>(layer)->state >>
                                                                    ::manager::kSpriteLayerPartCountShift) &
                                                                   ::manager::kSpriteLayerPartCountMask);
                 ++i) {
                const std::uint32_t rec = ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.get()[i].partsDef;
                if ((ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags & ::manager::kMenuPartLinked) != 0)
                    ps2ptr<::manager::SpriteMenuPartsDef>(rec)->value =
                        file->valid == 1 ? static_cast<std::int8_t>(file->omakeData[0]) : 0;
            }
            ::updateUIListEntries(obj, cls, workAddr, w->selectedFile);
            setMenuId(kLoadAlert, 0);
            hide(kButtonManual);
            return false;
        }
        if ((buttons & 2u) == 0)
            return false;
        if (w->slotSelectShown != 0) {
            show(kSlotSelect, state, kMcLoadSlotSelect, true);
            setMenuId(kSlotSelect, 0);
        } else {
            state = kMcLoadClose;
        }
        hide(kFileSelect);
        hide(kButtonManual);
        return false;
    }
    case kMcLoadConfirm: {
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0 && selectedId() == 0) {
            w->ioCommand = kMcCardIoLoad;
            w->cardChanged = 0;
            w->commandDone = 0;
            show(kEjectAlert, state, kMcLoadLoading, true);
        } else if ((buttons & 3u) != 0) {
            show(kFileSelect, state, kMcLoadFileSelect, true);
            ::manager::SpriteMenuSetDispFlagByHash(o, hash(kButtonManual), 1);
        } else {
            return false;
        }
        hide(kLoadAlert);
        return false;
    }
    case kMcLoadLoading: {
        progress(8);
        if (w->commandDone == 0)
            return false;
        const std::int32_t result = portResult();
        w->commandDone = 0;
        progress(100);
        hide(kFileSelect);
        hide(kEjectAlert);
        if (result == 0) {
            state = kMcLoadClose;
            return false;
        }
        show(kLoadFail, state, kMcLoadLoadFail, true);
        return false;
    }
    case kMcLoadFormatAlert: {
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        const std::uint32_t buttons = pad();
        if ((buttons & 1u) != 0) {
            if (selectedId() == 0) {
                w->ioCommand = kMcCardIoFormat;
                w->cardChanged = 0;
                w->commandDone = 0;
                show(kFormating, saveState, 10, true);
            } else {
                noCard();
            }
        } else if ((buttons & 2u) != 0) {
            state = kMcLoadClose;
        } else {
            return false;
        }
        hide(kFormatAlert);
        return false;
    }
    case kMcLoadFormatting: {
        progress(1);
        if (w->commandDone == 0)
            return false;
        const std::int32_t result = portResult();
        w->commandDone = 0;
        progress(100);
        if (result == 0)
            show(kFormated, saveState, 11, true);
        else
            show(kFormatFail, saveState, 12, true);
        hide(kFormating);
        return false;
    }
    case kMcLoadFormatted:
    case kMcLoadFormatFail:
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        if ((pad() & 3u) == 0)
            return false;
        show(kCheck, saveState, 4, true);
        hide(state == kMcLoadFormatted ? kFormated : kFormatFail);
        return false;
    case kMcLoadClose:
        if (w->ioSucceeded == 0)
            ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(obj), 0);
        state = kMcLoadFadeOut;
        return false;
    case kMcLoadFadeOut:
        if (w->ioSucceeded == 0 && ::manager::SpriteMenuIsFadeCheckSelectLayer(o) != 0)
            return false;
        w->ioRunning = 0;
        state = kMcLoadDone;
        return true;
    case kMcLoadNoCard: {
        if (w->commandDone != 0) {
            const std::int32_t bit = w->port == -1 ? 3 : (1 << w->port);
            w->commandDone = 0;
            if ((w->cardMask & bit) != 0) {
                show(kCheck, state, kMcLoadCardCheck, true);
                hide(kNothing);
                hide(kNothing2);
                w->port = -1;
            }
            w->cardChanged = 0;
            w->ioCommand = kMcCardIoRescan;
            w->commandDone = 0;
            return false;
        }
        if ((pad() & 3u) == 0)
            return false;
        state = kMcLoadClose;
        hide(kNothing);
        hide(kNothing2);
        return false;
    }
    case kMcLoadNoSaveBack:
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        if ((pad() & 3u) == 0)
            return false;
        state = kMcLoadFileSelectOpen;
        hide(kSaveNothing);
        return false;
    case kMcLoadNoSave:
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        if (savePageSwitch(cls, true)) {
            hide(kSaveNothing);
            show(kCheck, state, kMcLoadReadList, true);
            w->cardChanged = 0;
            w->ioCommand = kMcCardIoReadList;
            w->commandDone = 0;
            return false;
        }
        if ((pad() & 3u) == 0)
            return false;
        if ((w->cardMask & 3) == 3) {
            show(kSlotSelect, state, kMcLoadSlotSelect, true);
            setMenuId(kSlotSelect, 0);
        } else {
            state = kMcLoadClose;
        }
        hide(kSaveNothing);
        return false;
    case kMcLoadAccessFail:
    case kMcLoadLoadFail: {
        if (initFallenEffectBatch12(o, ps2ptr<std::uint8_t>(workAddr)) != 0)
            return false;
        if ((pad() & 3u) == 0)
            return false;
        const std::uint32_t alert = state == kMcLoadAccessFail ? kAccessFail : kLoadFail;
        state = kMcLoadClose;
        hide(alert);
        return false;
    }
    default:
        return false;
    }
}

}  // namespace gamecore
