#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdlib>  // std::getenv (AOM_FRONTEND leg-2 probe gate)
#include <cstring>  // std::strcmp — the runtime-linked `strcmp` scanMcSaveIconFiles calls
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <SDL.h>                                   // SDL_Log (AOM_FRONTEND leg-2 localization probes)

#include "../../manager/sprite/sprite_menu.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/save/mc_main_data_info_struct.h"
#include "../ui/scr_sprite_param_struct.h"
extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);  // 0x4028E148
void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t,
                           int);                // 0x4028E1E8: a1=layer value, a2=enable
void SpriteMenuSetLayer(uintptr_t, uintptr_t);  // 0x4028E450: VOID — see sprite_menu.h
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t,
                                     uintptr_t);  // SpriteMenuGetLayerNoByHash (0x4028E800): layer idx, -1 if none
int SpriteMenuGetSelectMenuIdBySpriteMenuClass(void* cls);   // 0x4028EB98
int SpriteMenuIsFadeCheckLayer(void* mgr, uintptr_t layer);  // 0x4028F0A8: nonzero = still fading (BUSY); 0 = done
// Sprite-menu class POST (cls+0x28) / DRAW (cls+0x2C) word dispatch -- link/link_bridges.h.
void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                               std::uint32_t eventCb, std::uint32_t work, float deltaTime);
void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);
}

namespace manager {
extern int32_t& mcMainNeedCluster;
inline void SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(std::uint8_t* menu, const char* layerName,
                                                                 const char* partsName, std::int32_t value);
}  // link/link_globals.cpp

namespace gamecore {

enum McBootCheckState : std::int32_t {  // guess
    kMcBootCheckPolling = 0,            // guess
    kMcBootCheckProceed = 1,            // guess
    kMcBootCheckNoCard = 2,             // guess
    kMcBootCheckNoSpace = 3,            // guess
    kMcBootCheckLoading = 4,            // guess
    kMcBootCheckLoadError = 5,          // guess
};

// Exact port of bootmccheckscriptNoBoot (RETAIL GAMECORE 0x401365A8)
// UPGRADED: mods -- bootmccheckscriptNoBoot is hookable
inline void bootmccheckscriptNoBoot() {
    AOM_MOD_HOOK(bootmccheckscriptNoBoot);
    mcBootChkActive() = 0;  // st_mcBootChk's active flag
}

// Exact port of mcBootGetDisplayMode (RETAIL GAMECORE 0x40135890)
// UPGRADED: mods -- mcBootGetDisplayMode is hookable
inline int32_t mcBootGetDisplayMode(int32_t* outFlag, int32_t* outMode) {
    AOM_MOD_HOOK(mcBootGetDisplayMode, outFlag, outMode);
    // Same declaration as st_mcBootChk's below — one PS2 cell, one host storage.
    extern uint8_t* const gMcBootInfoBuf;

    // 401358d8: see THE WAIT FUNCTION above — preview scrRun, deliberately.
    ::manager::mcReqSetWaitFunc(
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrRun)));

    // 401358e0..4013590c: poll both slots, spinning while the status is BUSY (2).
    int32_t cardMask = 0;
    for (int32_t slot = 0; slot < 2; ++slot) {
        auto status = ::manager::mcGetInfo(slot, 0);  // 401358e4
        while (status == 2) {                         // 401358ec
            status = ::manager::mcGetInfo(slot, 0);
        }
        if (status != 1) {            // 401358f4
            cardMask |= (1 << slot);  // 401358f8/fc
        }
    }

    if (cardMask == 0) {  // 40135910
        return 0;         // 40135914
    }

    bool found = false;  // s4, 401358bc
    // s3.  Never read before it is written: the `beql s4,zero` at 40135968 skips the
    // comparison until a record has been taken, and 401359ac writes s3 on that same path.
    int64_t bestTimestamp = 0;

    if (cardMask <= 0) {  // 40135918 — unreachable
        return found;     // 401359b8
    }

    int32_t mask = cardMask;  // s2
    int32_t slot = 0;         // s1, 4013591c
    do {
        const int32_t bit = mask & 1;  // 40135928
        mask >>= 1;                    // 40135930 `sra`, BOTH paths
        if (bit != 0) {                // 4013592c
            // 40135940: a2 = gMcBootInfoBuf (the OUT buffer), materialised at 40135934.
            const std::int32_t ok = ::manager::mcGetMainDataInfo(
                slot, 0, static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gMcBootInfoBuf))));
            if (ok == 0) {  // 40135948
                const ::manager::McMainDataInfo* const info =
                    reinterpret_cast<const ::manager::McMainDataInfo*>(gMcBootInfoBuf);
                if (info->cardState == ::manager::kMcCardUsable) {  // 40135950/54
                    if (info->mcGameData40.valid == 1) {            // 4013595c/60
                        // 40135968..40135978: the first accepted record is taken
                        // unconditionally; later ones only if strictly newer.
                        bool take = true;
                        if (found) {
                            take = bestTimestamp <
                                   static_cast<int64_t>(
                                       reinterpret_cast<const OmakeStat*>(info->mcGameData40.omakeData)->savedClock);
                        }
                        if (take) {
                            found = true;  // 40135984
                            // 4013596c / 40135980 / 40135998 all load the SAME word.
                            const int64_t w = static_cast<int64_t>(info->mcGameData40.omakeFlags);
                            *outFlag =
                                static_cast<int32_t>((w >> ::manager::kMcOmakeDisplayModeShift) & 1);  // 40135988..94
                            *outMode = static_cast<int32_t>((w >> ::manager::kMcOmakeLanguageShift) &
                                                            ::manager::kMcOmakeLanguageMask);  // 40135998..a8
                            bestTimestamp =
                                static_cast<int64_t>(reinterpret_cast<const OmakeStat*>(info->mcGameData40.omakeData)
                                                         ->savedClock);  // 401359ac
                        }
                    }
                }
            }
        }
        ++slot;  // 401359b4
    } while (mask > 0);  // 401359b0 `bgtz`

    return found;  // 401359b8
}

// Exact port of scanMcSaveIconFiles (PREVIEW GAMECORE 0x40130B00)
// Name invented: not in the binary
// UPGRADED: mods -- scanMcSaveIconFiles is hookable

inline void scanMcSaveIconFiles(int32_t cardMask) {
    AOM_MOD_HOOK(scanMcSaveIconFiles, cardMask);
    // 0x40130B3C..0x40130B68: the six name pointers at 0x4020B898 are copied into the frame
    // before anything else runs, and the compare loop reads them from there (s0 = sp).
    const char* names[6] = {
        "BISCPS-11003ico",  // 0x4020B838
        "BASCUS-97113ico",  // 0x4020B848
        "BESCES-50760ico",  // 0x4020B858
        "BISCPS-56001ico",  // 0x4020B868
        "BISCPS-55001ico",  // 0x4020B878
        "BISCCS-40005ico",  // 0x4020B888
    };
    // sp+32..sp+311 (5 entries x 56) and sp+320.  The binary leaves both uninitialised — they
    // are frame slots the callee fills — and only ever reads entries [0, count) after a
    // successful call, so the zero-init below is host hygiene, not a modelled store.
    static const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(5 * 56 + 4, 0x10);
    unsigned char* const dirTable = reinterpret_cast<unsigned char*>(s_frame);  // sp+32
    int32_t& entryCount = *reinterpret_cast<int32_t*>(s_frame + 5 * 56);        // sp+320
    bool found = false;  // sp+324, `sw zero,324(sp)` — the blez delay slot at
                         // 0x40130B70, so it runs on the cardMask<=0 path too

    [&]() {
        if (cardMask > 0) {           // 0x40130B6C blez s4 -> 0x40130C44
            int32_t mask = cardMask;  // s4
            int32_t port = 0;         // s6, 0x40130B14
            do {
                if (::manager::mcGetInfo(port, 0) == 0 && (mask & 1) != 0) {
                    int32_t offset = 0;  // s5, 0x40130B94
                    for (;;) {           // 0x40130BA0
                        if (::manager::mcReqGetDir(port, 0, static_cast<int32_t>(cell::gamecore::strIcoWildcard),
                                                   offset, 5, static_cast<int32_t>(s_frame),
                                                   static_cast<int32_t>(s_frame + 5 * 56)) != 0) {
                            break;  // 0x40130BC4 bnel — same tail again
                        }
                        int32_t count = entryCount;  // 0x40130BCC lw v1,320(sp)
                        if (count > 0) {             // 0x40130BD0 blez v1 -> 0x40130C30
                            int32_t entry = 0;       // s3, 0x40130BD4
                            do {                     // 0x40130BE0
                                // s2 = sp+56 at 0x40130BD8, `addiu s2,s2,56` at 0x40130C2C.
                                const char* entryName =
                                    reinterpret_cast<const ::manager::McDirEntry*>(dirTable + entry * 56)->name;
                                // 0x40130BE8..0x40130C14: six strcmp's, names[0..5] against this
                                // entry; s1 counts them and `sltiu v0,s1,6` bounds the loop.
                                for (int32_t i = 0; i < 6; ++i) {
                                    if (std::strcmp(names[i], entryName) == 0) {
                                        found = true;  // 0x40130C04 / 0x40130C0C
                                        return;        // 0x40130C08 `beq zero,zero,0x40130C44`
                                    }
                                }
                                count = entryCount;  // 0x40130C1C — sp+320 is RE-READ here
                                ++entry;             // 0x40130C20
                            } while (entry < count);  // 0x40130C24 slt / 0x40130C28 bne
                        }
                        offset += count;  // 0x40130C34 — the beq delay slot, so
                                          // it runs on BOTH arms
                        if (count != 5)
                            break;  // 0x40130C30 `beq v1,s7` -> 0x40130BA0
                    }
                }
                mask >>= 1;  // 0x40130C38 sra s4,s4,1
                ++port;      // 0x40130C40 — the bgtz delay slot
            } while (mask > 0);  // 0x40130C3C bgtz s4 -> 0x40130B78
        }
    }();

    // 0x40130C44 `jal gstatBootMcSetExistIcoData` with `lw a0,324(sp)` in the delay slot.  The
    // callee is void (lui / jr ra / sw a0), so v0 on return is meaningless and st_mcBootChk
    // ignores it — this function returns void.
    gstatBootMcSetExistIcoData(static_cast<uint32_t>(found));
}

// Exact port of st_mcBootChk (RETAIL GAMECORE 0x401359F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130C80 -- waits for bootmccheck, state 4/5 load alert, card-change polls
// UPGRADED: mods -- st_mcBootChk is hookable
// Polls both card slots and hands bootmccheck its state (0x4022D35C): 1 save found, 2 no card, 3 not
// enough space, 4 loading the option data, 5 load error; reruns while bootmccheck is active (0x4023A938).
inline void st_mcBootChk(uint32_t* outComplete) {
    AOM_MOD_HOOK(st_mcBootChk, outComplete);
    using ::kernel::ps2mem::ps2ptr;
    int32_t& state = reinterpret_cast<int32_t&>(mcBootCheckState());
    int32_t& fullMask = mcBootFullMask();  // slots whose save area is too small
    const int32_t& alertReady = mcBootAlertReady();
    int32_t& loadOption = mcBootLoadOption();
    const int32_t& active = mcBootChkActive();
    int32_t& loadSlot = mcBootLoadSlot();
    const uint32_t infoBuf = cell::gamecore::mcBootInfoBuf;

    ::manager::mcReqSetWaitFunc(
        static_cast<int32_t>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrRun)));
    while (alertReady == 0)
        ::gamecore::scrRun();
    mcBootChkActive() = 1;
    state = kMcBootCheckPolling;
    fullMask = 0;
    state = kMcBootCheckPolling;

    for (;;) {
        int32_t cardMask = 0;                  // s4
        bool found = false;                    // sp+4
        int32_t bestSlot = 0;                  // s7
        uint32_t omake = 0;                    // sp+8
        int64_t newest = 0;                    // sp+16: written only together with found = 1, read only when found != 0
        int32_t result = kMcBootCheckPolling;  // s1

        for (int32_t slot = 0; slot < 2; ++slot) {
            int32_t info;
            do {
                info = ::manager::mcGetInfo(slot, 0);
            } while (info == 2);
            if (info != 1)
                cardMask |= 1 << slot;
            if (result == kMcBootCheckPolling && (info == 3 || info == 5))
                result = kMcBootCheckProceed;
        }

        if (cardMask == 0) {
            fullMask = 0;
            result = kMcBootCheckNoCard;
        } else {
            fullMask = 0;
            int32_t mask = cardMask;
            for (int32_t slot = 0; mask > 0; mask >>= 1, ++slot) {
                if ((mask & 1) == 0)
                    continue;
                const int32_t rc = ::manager::mcGetMainDataInfo(slot, 0, static_cast<int32_t>(infoBuf));
                if (rc == 0) {
                    const ::manager::McMainDataInfo* const info = ps2ptr<const ::manager::McMainDataInfo>(infoBuf);
                    if (info->cardState == ::manager::kMcCardUsable) {
                        const ::manager::McGameData* const rec = &info->mcGameData40;
                        const OmakeStat* const stat = reinterpret_cast<const OmakeStat*>(rec->omakeData);
                        result = kMcBootCheckProceed;
                        if (rec->valid == 1 && (!found || newest < static_cast<int64_t>(stat->savedClock))) {
                            newest = static_cast<int64_t>(stat->savedClock);
                            omake = stat->gameClearCnt;
                            bestSlot = slot;
                            found = true;
                            gstatBootMcSetLastSaveOmakeStat(stat);
                        }
                    } else if (result != kMcBootCheckProceed) {
                        fullMask |= 1 << slot;
                        result = kMcBootCheckNoSpace;
                    }
                } else if (rc == 3 || rc == 5 || rc == 4) {
                    result = kMcBootCheckProceed;
                }
            }
            if (found && loadOption != 0) {
                state = kMcBootCheckLoading;
                result = kMcBootCheckPolling;
                loadSlot = bestSlot;
                const int32_t rc = ::manager::mcLoadOptionData(bestSlot, 0);
                state = kMcBootCheckPolling;
                if (rc == 0) {
                    loadOption = 0;
                    opflowMcBootLoadedOptionData() = 1;  // opflowMcBootLoadedOptionData
                } else {
                    result = kMcBootCheckLoadError;
                    state = kMcBootCheckLoadError;
                }
            }
        }
        state = result;

        if (true /*probe: always*/) {
            static bool once = false;
            if (!once) {
                once = true;
                AOM_DBG_LOG("[AOM_FRONTEND] st_mcBootChk: mcGetInfo poll done cardMask=0x%x -> state=%d", cardMask,
                            result);
            }
        }

        if (result != kMcBootCheckPolling && active != 0) {
            // Wait for the card set to change while the alert shows.
            do {
                if (cardMask == 0) {
                    for (int32_t slot = 0; slot < 2; ++slot) {
                        if (::manager::mcGetInfo(slot, 0) != 1) {
                            state = kMcBootCheckPolling;
                            ::gamecore::scrRunM(10);
                        }
                    }
                } else {
                    int32_t seen = 0;
                    for (int32_t slot = 0; slot < 2; ++slot) {
                        const int32_t info = ::manager::mcGetInfo(slot, 0);
                        if (info == 1)
                            continue;
                        seen |= 1 << slot;
                        if (static_cast<uint32_t>(info - 2) < 2u || info == 5) {
                            state = kMcBootCheckPolling;
                            ::gamecore::scrRunM(10);
                        }
                    }
                    if (seen != cardMask) {
                        state = kMcBootCheckPolling;
                        ::gamecore::scrRunM(10);
                        break;
                    }
                }
            } while (state != kMcBootCheckPolling && active != 0);
        }

        if (active != 0) {
            state = kMcBootCheckPolling;
            continue;
        }
        scanMcSaveIconFiles(cardMask);
        gstatBootMcSetExistNicoData(static_cast<uint32_t>(found), omake);
        if (active != 0) {
            state = kMcBootCheckPolling;
            continue;
        }
        *outComplete = 1;
        return;
    }
}

inline void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
// Exact port of bootscelogoscript (PREVIEW GAMECORE 0x40131660):
// UPGRADED: mods -- bootscelogoscript is hookable
inline void bootscelogoscript(uint64_t doneCell, uint64_t waitCell) {
    AOM_MOD_HOOK(bootscelogoscript, doneCell, waitCell);
    // a0 = the word at the ScriptSpriteMenuObjDef_SPRITE_SCE_LOGO_LAYOUT import (GAMECORE.XFF
    // sym_idx=4099), the def record itself.
    _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_SCE_LOGO_LAYOUT")),
                            0, nullptr, reinterpret_cast<void*>(static_cast<uintptr_t>(doneCell)),
                            reinterpret_cast<void*>(static_cast<uintptr_t>(waitCell)), nullptr);
}

void ScrSpriteParamSetup(void* frame, void* work);
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);

inline void ScrSpriteParamSetup(void* frame, void* work);
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);
// Exact port of bootmccheck (RETAIL GAMECORE 0x40135DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130FC0 -- retail sprite-menu engine, six states from st_mcBootChk
// UPGRADED: mods -- bootmccheck is hookable
// The BOOT_ALERT sprite menu.  Layers: 0 save found, 1 no card, 2 loading, 3 not enough space in both
// slots, 4 load error; st_mcBootChk sets the state (0x4022D35C), a decide on item 0 dismisses the alert.
inline void bootmccheck(int* work /* a0 = the work block */) {
    AOM_MOD_HOOK(bootmccheck, work);
    namespace pm = ::kernel::ps2mem;
    const char* const kNotEnough =
        pm::ps2ptr<const char>(cell::gamecore::strBootMemocaNotEnough);  // "MEMOCA_NOT_ENOUGH"
    const char* const kSlotNumber =
        pm::ps2ptr<const char>(cell::gamecore::strBootSaveMemocaslotNumber);  // "SAVE_MEMOCASLOT_NUMBER"
    const char* const kNothing = pm::ps2ptr<const char>(cell::gamecore::strBootMemocaNothing);  // "MEMOCA_NOTHING"
    const char* const kFileSize = pm::ps2ptr<const char>(cell::gamecore::strBootFilesize);      // "BOOT_FILESIZE"
    const char* const kNotEnough12 =
        pm::ps2ptr<const char>(cell::gamecore::strBootMemocaNotEnough1And2);  // "MEMOCA_NOT_ENOUGH1AND2"
    const char* const kLoadAlert =
        pm::ps2ptr<const char>(cell::gamecore::strBootMemocaLoadAlert);                     // "MEMOCA_LOAD_ALERT"
    const char* const kError = pm::ps2ptr<const char>(cell::gamecore::strBootMemocaError);  // "MEMOCA_ERROR"
    int32_t& state = reinterpret_cast<int32_t&>(mcBootCheckState());
    int32_t& fullMask = mcBootFullMask();
    const int32_t& loadSlot = mcBootLoadSlot();

    bool loop = true;  // s7
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    const uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);
    uint8_t* const menu = pm::ps2ptr<uint8_t>(self);
    const int32_t needCluster = ::manager::mcMainNeedCluster;
    mcBootCheckResult() = -1;
    mcBootAlertReady() = 1;
    mcBootCheckSelf() = self;
    mcBootCheckClass() = cls;
    ::manager::SpriteMenuSetPartsDefValueByHashStr(menu, kNothing, kFileSize, needCluster);
    ::manager::SpriteMenuSetNumPartsFormatByHashStr(static_cast<int>(self), kNothing, kFileSize, 3);
    ::manager::SpriteMenuSetPartsDefValueByHashStr(menu, kNotEnough, kFileSize, ::manager::mcMainNeedCluster);
    ::manager::SpriteMenuSetNumPartsFormatByHashStr(static_cast<int>(self), kNotEnough, kFileSize, 3);
    if (pm::ps2ptr<::manager::SpriteMenuClass>(mcBootCheckClass())->layerCount >= 4) {
        ::manager::SpriteMenuSetPartsDefValueByHashStr(menu, kNotEnough12, kFileSize, ::manager::mcMainNeedCluster);
        ::manager::SpriteMenuSetNumPartsFormatByHashStr(static_cast<int>(self), kNotEnough12, kFileSize, 3);
    }

    auto layerCount = [self]() {
        return ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
                   static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))))
            ->layerCount;
    };
    auto hideAll = [&]() {
        const int32_t n = layerCount();
        for (int32_t i = 0; i < n; ++i)
            SpriteMenuSetDispFlag(self, static_cast<uintptr_t>(i), 0);
        return n;
    };
    auto showOnly = [&](int32_t k) {
        const int32_t n = layerCount();
        for (int32_t i = 0; i < n; ++i)
            SpriteMenuSetDispFlag(self, static_cast<uintptr_t>(i), i == k ? 1 : 0);
        SpriteMenuSetLayer(self, static_cast<uintptr_t>(k));
    };
    uint32_t& decided = clsObj->padEvent;
    // A decide (cls+0xC bit 0) on item 0 returns to state 0, on item 1 ends the menu.
    enum Next { kDraw, kClearDecided };

    do {
        const int32_t mask = fullMask;
        if (mask != 0) {
            const int32_t slot = (mask & 1) == 0 ? 1 : 0;
            ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(menu, kNotEnough, kSlotNumber, slot);
            ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(menu, kNothing, kSlotNumber, slot);
        }
        Next next = kDraw;
        switch (static_cast<uint32_t>(state)) {
        case kMcBootCheckPolling:
            hideAll();
            break;
        case kMcBootCheckProceed:
            if (SpriteMenuIsFadeCheckLayer(pm::ps2ptr<void>(self), 0) == 0)
                loop = false;
            break;
        case kMcBootCheckNoCard:
        case kMcBootCheckNoSpace:
            if (state == kMcBootCheckNoCard) {
                showOnly(0);
            } else if (pm::ps2ptr<::manager::SpriteMenuClass>(mcBootCheckClass())->layerCount >= 4 && fullMask == 3) {
                showOnly(3);
            } else {
                showOnly(1);
            }
            if ((decided & ::manager::kMenuPadDecide) == 0) {
                next = kClearDecided;
                break;
            }
            switch (SpriteMenuGetSelectMenuIdBySpriteMenuClass(clsObj)) {
            case 0:
                hideAll();
                state = kMcBootCheckPolling;
                break;
            case 1:
                hideAll();
                loop = false;
                break;
            default:
                break;
            }
            next = kClearDecided;
            break;
        case kMcBootCheckLoading:
            showOnly(2);
            ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(menu, kLoadAlert, kSlotNumber, loadSlot);
            break;
        case kMcBootCheckLoadError:
            showOnly(4);
            ::manager::SpriteMenuSetPartsDefValueByHashStrWithoutErrorCheck(menu, kError, kSlotNumber, loadSlot);
            if ((decided & ::manager::kMenuPadDecide) == 0) {
                next = kClearDecided;
                break;
            }
            switch (SpriteMenuGetSelectMenuIdBySpriteMenuClass(clsObj)) {
            case 0:
                showOnly(2);
                state = kMcBootCheckPolling;
                fullMask = 0;
                break;
            case 1:
                hideAll();
                loop = false;
                break;
            default:
                break;
            }
            next = kClearDecided;
            break;
        default:
            break;
        }
        if (next == kClearDecided)
            decided = 0;
        aomcc_spriteMenu_execPost(clsObj->postFunc, self, 1, 0, 0, gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
        ::gamecore::scrRun();
    } while (loop);
    *pm::ps2ptr<int32_t>(frame.argCell) = mcBootCheckResult();
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
    mcBootChkActive() = 0;
    mcBootAlertReady() = 0;
}

void ScrSpriteParamSetup(void* frame, void* work);
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);

inline void ScrSpriteParamSetup(void* frame, void* work);
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);
inline void scrRun();
inline bool optionsUiEnabled();                           // ui/options_ui_backend.h
inline void bootDrawPublisherScreen(std::uint32_t slot);  // ui/boot_screens_backend.h
// Exact port of bootscelogo (RETAIL GAMECORE 0x401365B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40131488 -- the class POST/DRAW words are +0x24/+0x28
// UPGRADED: options_ui -- the layer's photo is not drawn; the wording is drawn as text on black at its fade
// UPGRADED: mods -- bootscelogo is hookable
// The SCEI_LOGO sprite menu: fade in, hold 3 s (or while the frame.runCell cell is set), fade out.
inline void bootscelogo(int* work /* a0 = the work block */) {
    AOM_MOD_HOOK(bootscelogo, work);
    namespace pm = ::kernel::ps2mem;
    int32_t& state = reinterpret_cast<int32_t&>(bootSceLogoState());

    bool loopFlag = true;
    float waitStart = 0.0f;
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);
    const uintptr_t layer = SpriteMenuGetLayerNoByHash(
        self, ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(cell::gamecore::strSceiLogo)));  // "SCEI_LOGO"
    SpriteMenuSetLayer(self, 0);
    const bool hostScreen = optionsUiEnabled();
    const std::uint32_t slot = cls->layers.addr + static_cast<std::uint32_t>(layer) * 0x44u;
    state = 0;
    do {
        switch (static_cast<uint32_t>(state)) {
        case 0:
            SpriteMenuSetDispFlag(self, layer, 1);
            state = 1;
            break;
        case 1:
            if (SpriteMenuIsFadeCheckLayer(pm::ps2ptr<void>(self), layer) == 0) {
                state = 2;
                waitStart = gcGlobal()->systemTime;
            }
            break;
        case 2:
            if (*pm::ps2ptr<int32_t>(frame.runCell) == 0 && 3.0f < ::vu0::ps2_fsub(gcGlobal()->systemTime, waitStart)) {
                SpriteMenuSetDispFlag(self, layer, 0);
                state = 3;
            }
            break;
        case 3:
            if (SpriteMenuIsFadeCheckLayer(pm::ps2ptr<void>(self), layer) == 0)
                state = 4;
            break;
        case 4:
            state = 0;
            loopFlag = false;
            break;
        default:
            break;
        }
        aomcc_spriteMenu_execPost(cls->postFunc, self, 1, 0, 0, gcGlobal()->systemDelta);
        if (hostScreen)
            bootDrawPublisherScreen(slot);
        else
            aomcc_spriteMenu_execDraw(cls->drawFunc, self);
        ::gamecore::scrRun();
    } while (loopFlag);
    ScrSpriteParamEnd(&frame, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
}

}  // namespace gamecore
