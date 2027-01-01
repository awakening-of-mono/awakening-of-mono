#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2lowp -- sub-64KB low-RAM shadow
#include "../gamestat/game_flags.h"                // _omakeGetFlagSet/_omakeGetFlagChk, _omakeSelectFlag* declarations
#include "restored_items_backend.h"
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "omake_item_rec_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

namespace manager {
int32_t SpriteMenuSetCheckBoxByHash(uint8_t* obj, uint32_t outerHash, uint32_t innerHash,
                                    int32_t value);  // MANAGER 0x4028EE28
// mcSetCompleteTimeAttack (MANAGER 0x402D1530) — the tail call of the 0x4016EEA0 time-attack
// completion scanner below.  Copied verbatim from its only body, manager/save/time_attack_save.h
// (inside `namespace manager`), for the same reason the line above is spelled out.
void mcSetCompleteTimeAttack(int32_t completeFlag1, int32_t completeFlag2);
inline void mcGetCompleteTimeAttack(int* out1, int* out2);  // save/mc_get_complete_time_attack.h
inline void SpriteMenuSetPartsDefValueByHash(void* obj, uint32_t menuHash, uint32_t partsHash,
                                             int value);  // sprite/sprite.h
}  // namespace manager

extern int getGameClearCnt();

extern void _omakeGetFlagCls(int flagClass);

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t frame, std::int32_t mode, std::int32_t flags);

namespace gamecore {

constexpr int OMAKE_STATE_SIZE = 0x70;

inline bool itemMenuSlotsShow(std::uint32_t obj);                // ui/item_menu_backend.h
inline bool itemMenuSlotsSelect(std::uint32_t obj, int menuId);  // ui/item_menu_backend.h

// --- Forward declarations ---
extern int32_t GetNumOmakeItem();
extern void nico_getOmakeItem(uint32_t itemObj, uint32_t owner);
extern std::int32_t getGameHardMode();
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline int32_t nico_CreatePlayerGetItemObject(uint32_t playerObj, uint32_t objRef);
inline std::uint64_t _SCRSetupLWS(std::uint32_t animDef, std::uint32_t geoPointer, std::uint32_t offsetPosPtr,
                                  std::uint32_t quatPtr, std::uint32_t parentObj);
extern "C" void gameFlagInit();  // retail 0x40115188 / preview 0x40112DD0
extern "C" void bossStatInit();  // retail 0x40110128 / preview 0x4010F4A8
extern int SCRGetGetGeometryPointerLegalParentObj(::manager::GeometryPointer* geometry);  // GAMECORE 0x4013D540
extern int getSelectWeapon();  // GAMECORE 0x401B47B8 -- reads
extern void gameflowSetPauseEnable(int param);
extern void gStatLoadPlayerAccessories();
// _omakeGetFlagCls: declared at GLOBAL scope above (its body is global scope).
// _omakeGetFlagSet (GAMECORE 0x40113878) is defined above in the TU.
extern void _omakeSelectFlagCls(int flagClass);
extern void _omakeSelectFlagSet(int flagId);
extern std::int32_t _omakeSelectFlagChk(int32_t flagId);
extern "C" ::manager::SpriteMenuClass*
GetSpriteMenuClass(uintptr_t);  // 0x4028E148 — arity fixed 2026-08-13 (takes the script obj)
extern "C" uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t, uintptr_t);
extern "C" void SpriteMenuSetDispFlag(uintptr_t, uintptr_t, int);
extern "C" void SpriteMenuSetLayer(uintptr_t, uintptr_t);
extern void SelectOmakeItem(uintptr_t menuObj, int selectedMenuId);  // 0x401B0710 -- STILL BODYLESS,
extern void SetItemMenuDisp(uintptr_t);                              // 0x401B05C8 -- STILL BODYLESS, tracking-DB row
extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

// Exact port of updateOmakeDisplayVisibility (PREVIEW GAMECORE 0x4016CF70)
// Name invented: not in the binary
// UPGRADED: mods -- updateOmakeDisplayVisibility is hookable
inline void updateOmakeDisplayVisibility(uintptr_t playerWorkAddr) {
    AOM_MOD_HOOK(updateOmakeDisplayVisibility, playerWorkAddr);
    ::gamecore::PlayerWork* const playerWork = reinterpret_cast<::gamecore::PlayerWork*>(playerWorkAddr);
    ::kernel::isysGetThisSubThread();

    int64_t omakeFlag = _omakeSelectFlagChk(7);
    int32_t handle1 = static_cast<int32_t>(playerWork->lwsHandle);

    if (omakeFlag == 0) {
        // Omake flag not set - use mode 1
        if (handle1 == 0) {
            handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
        } else if (playerWork->lwsHold == 0) {
            if (static_cast<int32_t>(playerWork->lwsEnd) != 0) {
                handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
            } else {
                // Skip - handled by conditional below
                ::manager::SetScriptAnimationObjAccessSwitch(handle1, 1);
                handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
            }
        } else {
            ::manager::SetScriptAnimationObjAccessSwitch(handle1, 1);
            handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
        }

        // Process second handle
        if (handle1 == 0) {
            return;
        }

        if (playerWork->lwsHold2 != 0) {
            ::manager::SetScriptAnimationObjAccessSwitch(handle1, 1);
            return;
        }

        int32_t tertiary = static_cast<int32_t>(playerWork->lwsEnd2);
        if (tertiary != 0) {
            return;
        }
        ::manager::SetScriptAnimationObjAccessSwitch(handle1, 1);
    } else {
        // Omake flag set - use mode 0
        if (handle1 == 0) {
            handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
        } else if (playerWork->lwsHold == 0) {
            if (static_cast<int32_t>(playerWork->lwsEnd) != 0) {
                handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
            } else {
                ::manager::SetScriptAnimationObjAccessSwitch(handle1, 0);
                handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
            }
        } else {
            ::manager::SetScriptAnimationObjAccessSwitch(handle1, 0);
            handle1 = static_cast<int32_t>(playerWork->lwsHandle2);
        }

        // Process second handle
        if (handle1 == 0) {
            return;
        }

        if (playerWork->lwsHold2 != 0) {
            ::manager::SetScriptAnimationObjAccessSwitch(handle1, 0);
            return;
        }

        int32_t tertiary = static_cast<int32_t>(playerWork->lwsEnd2);
        if (tertiary != 0) {
            return;
        }
        ::manager::SetScriptAnimationObjAccessSwitch(handle1, 0);
    }
}

// Exact port of getOmakeItemAndClearAIFields (RETAIL GAMECORE 0x4017BC58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172AD0 -- character work offsets; passes the owner as a1
// UPGRADED: mods -- getOmakeItemAndClearAIFields is hookable
inline void getOmakeItemAndClearAIFields(void* obj) {
    AOM_MOD_HOOK(getOmakeItemAndClearAIFields, obj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<intptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj)));

    nico_getOmakeItem(static_cast<uint32_t>(aiWork->itemPrevious),
                      static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(obj)));

    aiWork->itemCurrent = 0;
    aiWork->itemPrevious = 0;
}

// Exact port of GetNumOmakeItem (RETAIL GAMECORE 0x401C7580)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B11A8 -- 0x20-byte rows; a row whose NORMAL/HARD name hashes as "0" is not counted
// UPGRADED: restored_items -- the mask and the Eye, which the data lists in neither mode, count once owned
// UPGRADED: mods -- GetNumOmakeItem is hookable
inline int GetNumOmakeItem() {
    AOM_MOD_HOOK(GetNumOmakeItem);
    const uint32_t itemMenuImp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
    const ::kernel::SheetHeader* const table = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(
        (static_cast<uint32_t>(DldSysUndefSymbol) == itemMenuImp) ? 0u : itemMenuImp);

    const int32_t total = static_cast<int32_t>(table->count);
    int count = 0;
    if (total <= 0)
        return 0;
    std::uint32_t row = table->dataAdrs;
    for (int32_t remaining = total; remaining != 0; --remaining, row += 0x20u) {
        const std::uint32_t name = (getGameHardMode() != 0 ? ::kernel::ps2mem::ps2ptr<const ItemMenu>(row)->hardNameHash
                                                           : ::kernel::ps2mem::ps2ptr<const ItemMenu>(row)->nameHash);
        if (name == static_cast<std::uint32_t>(::kernel::MakeStrHashValue(
                        ::kernel::ps2mem::ps2ptr<const char>(cell::gamecore::strZero))) &&  // "0"
            !restoredItemListed(::kernel::ps2mem::ps2ptr<const ItemMenu>(row)->flagId))
            continue;
        if (_omakeGetFlagChk(static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<const ItemMenu>(row)->flagId)) != 0)
            ++count;
    }
    return count;
}

// Exact port of CheckSelectDisp (RETAIL GAMECORE 0x401C7640)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1228 -- 0x20-byte rows: NORMAL/HARD name at +4/+8 (a "0" name is skipped), flag at +0x18
// UPGRADED: mods -- CheckSelectDisp is hookable
inline void CheckSelectDisp(uint8_t* menuObj) {
    AOM_MOD_HOOK(CheckSelectDisp, menuObj);
    using ::kernel::ps2mem::ps2ptr;
    {
        const uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
        const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;  // movz
        int32_t left = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        uint32_t row = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        const uint32_t layerHash =
            static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
        for (; left > 0; --left, row += 0x20u) {
            const uint32_t name = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardNameHash
                                                          : ps2ptr<const ItemMenu>(row)->nameHash);
            if (name ==
                static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero))))  // "0"
                continue;
            const int32_t set = static_cast<int32_t>(_omakeSelectFlagChk(ps2ptr<const ItemMenu>(row)->flagId));
            ::manager::SpriteMenuSetCheckBoxByHash(reinterpret_cast<uint8_t*>(menuObj), layerHash, name, set);
        }
    }
}

// Exact port of omakeGetAndSelectCls (RETAIL GAMECORE 0x40114928)
// UPGRADED: mods -- omakeGetAndSelectCls is hookable
inline void omakeGetAndSelectCls(int flag_index) {
    AOM_MOD_HOOK(omakeGetAndSelectCls, flag_index);
    _omakeGetFlagCls(flag_index);
    _omakeSelectFlagCls(flag_index);
}

// Exact port of omakeGetAndSelectSet (RETAIL GAMECORE 0x40115E48)
// UPGRADED: mods -- omakeGetAndSelectSet is hookable
inline void omakeGetAndSelectSet(int flag_index) {
    AOM_MOD_HOOK(omakeGetAndSelectSet, flag_index);
    _omakeGetFlagSet(flag_index);  // 0x40113878
    _omakeSelectFlagSet(flag_index);
}

// Exact port of time_attack_init_gstat_adrs (RETAIL GAMECORE 0x4012E280):
// UPGRADED: mods -- time_attack_init_gstat_adrs is hookable
// Walks the SH_GameObjectStatusDEFAULT rows (0x14 bytes) and, for each row whose packed reference
// resolves to &SH_TimeAttackItemListDEFAULT, stores the row address at +0x10 of the element that
// reference selects.  Both imports are ADDRESS-taken (addiu, 4012e28c / 4012e2f8), not loaded.
inline void time_attack_init_gstat_adrs() {
    AOM_MOD_HOOK(time_attack_init_gstat_adrs);
    extern std::uint32_t* g_gameObjectStatusBase;  // &SH_GameObjectStatusDEFAULT
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);  // 4012e290
    const std::uint32_t statusImport =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_gameObjectStatusBase));
    // 4012e2f8: the import's own address; an unresolved one is the DldSysUndefSymbol word.
    std::uint32_t listImport = ::kernel::xff_import::resolveImport("SH_TimeAttackItemListDEFAULT");
    if (listImport == 0)
        listImport = undef;
    const std::uint32_t base = (undef ^ statusImport) != 0 ? statusImport : 0u;  // 4012e2a0 movn

    std::int32_t count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);  // 4012e2a4
    std::uint32_t row = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;  // 4012e2ac (delay slot)
    if (count <= 0)
        return;
    constexpr std::uint32_t kMask = ::kernel::ps2mem::kBackRefOffsetMask;
    std::int32_t i = 0;
    do {
        const std::uint32_t packed = *ps2ptr<uint32_t>(row);  // 4012e2c0
        const std::uint32_t off = packed & kMask;
        const std::uint32_t ref = off != 0 ? *ps2ptr<uint32_t>(row - off) : 0u;
        const std::uint32_t resolved = (ref != 0 && ref != undef) ? ref : 0u;
        const bool match = (undef == listImport) ? (resolved == 0)            // 4012e318 bnel
                                                 : (resolved == listImport);  // 4012e304 beq
        if (match) {
            std::uint32_t target = 0;  // 4012e340
            if (ref != 0 && ref != undef) {
                const std::uint32_t index =
                    (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                target = ps2ptr<::kernel::SheetHeader>(ref)->dataAdrs +
                         index * ps2ptr<::kernel::SheetHeader>(ref)->type->recordSize;
            }
            ::kernel::ps2mem::ps2ptr<TimeAttackItemListEntry>(target)->gameObjectStatus = row;  // 4012e374
            count = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count);      // 4012e378
        }
        ++i;
        row += 0x14u;  // 4012e388 (delay slot)
    } while (i < count);
}

extern "C" void gStatCheckPointSaveCore(void* context, int32_t param2);  // gamestat/gstat_checkpoint_save_core.h

// Exact port of gStatInitNotOmakeInit (RETAIL GAMECORE 0x4011A320)
// UPGRADED: mods -- gStatInitNotOmakeInit is hookable
inline void gStatInitNotOmakeInit() {
    AOM_MOD_HOOK(gStatInitNotOmakeInit);
    extern void backStageInit();

    gameFlagInit();
    bossStatInit();
    backStageInit();
    time_attack_init_gstat_adrs();
    gStatCheckPointSaveCore(nullptr, 1);  // 4011a354 j 0x401191B8, a0 = 0, a1 = 1
}

inline void aom_coopBeforePlayerAccessories();  // link/bridges/coop_second_pair.h
inline void aom_coopAfterPlayerAccessories();

// Exact port of st_pausemenu_load_omake_chara (RETAIL GAMECORE 0x401D19F8) -- all 11 instructions.
// UPGRADED: coop -- player 2's mask, cloak and invisibility follow player 2's own choice
// UPGRADED: mods -- st_pausemenu_load_omake_chara is hookable
inline void st_pausemenu_load_omake_chara(int* reloadDone) {
    AOM_MOD_HOOK(st_pausemenu_load_omake_chara, reloadDone);
    aom_coopBeforePlayerAccessories();
    gStatLoadPlayerAccessories();  // 401d1a04 jal 0x401193d0 -- zero-arg
    aom_coopAfterPlayerAccessories();
    *reloadDone = 1;  // 401d1a14 sw v0,0(s0), v0 = 1
}

// Exact port of SCRConditionGetOmakeFlag (RETAIL GAMECORE 0x40220888):
// UPGRADED: mods -- SCRConditionGetOmakeFlag is hookable
inline int SCRConditionGetOmakeFlag(int32_t flagIndex) {
    AOM_MOD_HOOK(SCRConditionGetOmakeFlag, flagIndex);
    return _omakeGetFlagChk(flagIndex);
}

// Exact port of SCRConditionChkDisplayOmakeCompleteAlert (RETAIL GAMECORE 0x402208A0)
// UPGRADED: mods -- SCRConditionChkDisplayOmakeCompleteAlert is hookable
inline int32_t SCRConditionChkDisplayOmakeCompleteAlert(int32_t param) {
    AOM_MOD_HOOK(SCRConditionChkDisplayOmakeCompleteAlert, param);
    if (param == 0) {                      // 402208a0 beql a1,zero -> 0x402208b8
        return dispCompleteAlertNormal();  // 402208bc lw v0,-10464(v0)  (0x4022D720)
    }
    return dispCompleteAlertHard();  // 402208b0 lw v0,-10460(v0)  (0x4022D724)
}

extern int DldSysUndefSymbol;

// .bss: the get-item object nico_getOmakeItem creates and nico_delOmakeItem deletes.
constexpr uint32_t kOmakeGetItemObj = cell::gamecore::omakeGetItemObj;

// Exact port of nico_getOmakeItem (RETAIL GAMECORE 0x4016F148)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40165088 -- creates the get-item object and plays the lightning LWS
// UPGRADED: mods -- nico_getOmakeItem is hookable
inline void nico_getOmakeItem(uint32_t itemObj, uint32_t owner) {
    AOM_MOD_HOOK(nico_getOmakeItem, itemObj, owner);
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const lc0 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(itemObj));
    const int parentObj = SCRGetGetGeometryPointerLegalParentObj(&lc0->geometryPointer);
    ::manager::LayoutClass* const lc1 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));

    const uint32_t link = lc1->ownerObj.addr + offsetof(GameObject, gobjStatRef);
    const uint32_t linkWord = *ps2ptr<uint32_t>(link);
    const uint32_t backOfs = linkWord & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container = backOfs != 0 ? *ps2ptr<uint32_t>(link - backOfs) : 0u;
    uint32_t record = 0;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t stride = ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;
        record = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs +
                 ((linkWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }

    gStatGobjDispGflagSet(static_cast<int>(record));

    const uint32_t backOfs2 = *ps2ptr<uint32_t>(record) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container2 = backOfs2 != 0 ? *ps2ptr<uint32_t>(record - backOfs2) : 0u;
    uint32_t item = 0;
    if (container2 != 0 && container2 != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const uint32_t stride2 = ps2ptr<::kernel::SheetHeader>(container2)->type->recordSize;
        item = ps2ptr<::kernel::SheetHeader>(container2)->dataAdrs +
               ((*ps2ptr<uint32_t>(record) >> ::kernel::ps2mem::kBackRefIndexShift) &
                ::kernel::ps2mem::kBackRefIndexMask) *
                   stride2;
    }

    const std::int32_t hard = getGameHardMode();
    const uint32_t flagId =
        hard == 0 ? ps2ptr<TimeAttackItemListEntry>(item)->flagId : ps2ptr<TimeAttackItemListEntry>(item)->hardFlagId;
    if (flagId != 0) {
        const uint32_t link3 = hard != 0 ? item + offsetof(TimeAttackItemListEntry, hardCharDef)
                                         : item + offsetof(TimeAttackItemListEntry, charDef);
        const uint32_t linkWord3 = *ps2ptr<uint32_t>(link3);
        const uint32_t backOfs3 = linkWord3 & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t container3 = backOfs3 != 0 ? *ps2ptr<uint32_t>(link3 - backOfs3) : 0u;
        uint32_t charDef = 0;
        if (container3 != 0 && container3 != static_cast<uint32_t>(DldSysUndefSymbol)) {
            const uint32_t stride3 = ps2ptr<::kernel::SheetHeader>(container3)->type->recordSize;
            charDef =
                ps2ptr<::kernel::SheetHeader>(container3)->dataAdrs +
                ((linkWord3 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride3;
        }
        const uint32_t player = static_cast<uint32_t>(SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));  // gcGlobalVar+0x2B0
        *ps2ptr<int32_t>(kOmakeGetItemObj) = nico_CreatePlayerGetItemObject(player, charDef);
    }

    const std::uint64_t lws =
        _SCRSetupLWS(::kernel::xff_import::rd32(
                         ::kernel::xff_import::resolveImport("ScriptAnimationObjDef_HOME_ITEM_LIGHTNING_END")),
                     0u, lc0->posPtr.addr, cell::kernel::IdentityQuaternion /* IdentityQuaternion */, owner);
    ::_SCRStartLWS(lws, -1, 3, 0);
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(itemObj));
}

// Exact port of nico_delOmakeItem (RETAIL GAMECORE 0x4016F358)
// UPGRADED: mods -- nico_delOmakeItem is hookable
inline void nico_delOmakeItem() {
    AOM_MOD_HOOK(nico_delOmakeItem);
    gameflowSetPauseEnable(1);
    ::kernel::isysRequestDeleteObj(*::kernel::ps2mem::ps2ptr<int32_t>(kOmakeGetItemObj));
}

// Exact port of itemTakeDeleteShift (RETAIL GAMECORE 0x4017BCA0)
// Name invented: not in the binary
// UPGRADED: mods -- itemTakeDeleteShift is hookable
inline void itemTakeDeleteShift() {
    AOM_MOD_HOOK(itemTakeDeleteShift);
    nico_delOmakeItem();
}

// Exact port of SetItemMenuDisp (RETAIL GAMECORE 0x401C55C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B05C8 -- 0x20-byte rows: NORMAL/HARD name +4/+8 (a "0" name is skipped), parts +0xC/+0x10 take the row index, flag +0x18
// UPGRADED: new_game_plus, restored_items -- the slots also show an owned item the difficulty's rows lack
// UPGRADED: mods -- SetItemMenuDisp is hookable
inline void SetItemMenuDisp(uintptr_t menuObj) {
    AOM_MOD_HOOK(SetItemMenuDisp, menuObj);
    if (itemMenuSlotsShow(static_cast<std::uint32_t>(menuObj)))
        return;
    using ::kernel::ps2mem::ps2ptr;
    {
        const uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
        const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;  // movz
        const int32_t count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        uint32_t row = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        const uint32_t layerHash =
            static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
        for (int32_t i = 0; i < count; ++i, row += 0x20u) {
            const uint32_t name = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardNameHash
                                                          : ps2ptr<const ItemMenu>(row)->nameHash);  // 401c5638
            if (name ==
                static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero))))  // "0"
                continue;
            const uint32_t menuId = ::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(menuObj), static_cast<int>(layerHash), static_cast<int>(name));
            const uint32_t shown =
                _omakeGetFlagChk(static_cast<uint32_t>(ps2ptr<const ItemMenu>(row)->flagId));  // 401c5678
            const uintptr_t layerNo = SpriteMenuGetLayerNoByHash(menuObj, layerHash);
            ::manager::SpriteMenuSetMenuDispFlag(reinterpret_cast<uint8_t*>(menuObj), static_cast<int>(layerNo),
                                                 static_cast<int>(menuId), static_cast<int>(shown));
            const uint32_t parts = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardPartsDefValue
                                                           : ps2ptr<const ItemMenu>(row)->partsDefValue);  // 401c56a4
            ::manager::SpriteMenuSetPartsDefValueByHash(reinterpret_cast<void*>(menuObj), layerHash, parts, i);
        }
    }
    {
        const uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
        const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;  // movz
        int32_t left = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        uint32_t row = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        const uint32_t layerHash =
            static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
        for (; left > 0; --left, row += 0x20u) {
            const uint32_t name = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardNameHash
                                                          : ps2ptr<const ItemMenu>(row)->nameHash);
            if (name ==
                static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero))))  // "0"
                continue;
            const int32_t set = static_cast<int32_t>(_omakeSelectFlagChk(ps2ptr<const ItemMenu>(row)->flagId));
            ::manager::SpriteMenuSetCheckBoxByHash(reinterpret_cast<uint8_t*>(menuObj), layerHash, name, set);
        }
    }
}

// Exact port of SelectOmakeItem (RETAIL GAMECORE 0x401C57A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0710 -- 0x20-byte rows: NORMAL/HARD name +4/+8 (a "0" name is skipped), flag +0x18, weapon link +0x1C
// UPGRADED: new_game_plus, restored_items -- a slot may hold an owned item the difficulty's rows lack
// UPGRADED: mods -- SelectOmakeItem is hookable
inline void SelectOmakeItem(uintptr_t menuObj, int selectedMenuId) {
    AOM_MOD_HOOK(SelectOmakeItem, menuObj, selectedMenuId);
    if (itemMenuSlotsSelect(static_cast<std::uint32_t>(menuObj), selectedMenuId))
        return;
    using ::kernel::ps2mem::ps2ptr;
    {
        const uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
        const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;  // movz
        int32_t left = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        uint32_t row = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        const uint32_t layerHash =
            static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
        for (; left > 0; --left, row += 0x20u) {
            const uint32_t name = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardNameHash
                                                          : ps2ptr<const ItemMenu>(row)->nameHash);  // 401c5820
            if (name ==
                static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero))))  // "0"
                continue;
            const int menuId = static_cast<int>(::manager::SpriteMenuGetMenuIdByHash(
                reinterpret_cast<uint8_t*>(menuObj), static_cast<int>(layerHash), static_cast<int>(name)));
            if (menuId != selectedMenuId)  // 401c585c
                continue;
            const int32_t flagId = ps2ptr<const ItemMenu>(row)->flagId;
            if (_omakeSelectFlagChk(flagId) == 0) {  // 401c5870
                _omakeSelectFlagSet(flagId);         // 401c58a0
            } else {
                const uint32_t weaponLink = ps2ptr<const ItemMenu>(row)->weaponLink;
                if (((weaponLink >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) !=
                    static_cast<uint32_t>(getSelectWeapon()))                                    // 401c5888
                    _omakeSelectFlagCls(flagId);                                                 // 401c5890
            }
        }
    }
    {
        const uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
        const uint32_t table = (static_cast<uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;  // movz
        int32_t left = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(table)->count);
        uint32_t row = ps2ptr<::kernel::SheetHeader>(table)->dataAdrs;
        const uint32_t layerHash =
            static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
        for (; left > 0; --left, row += 0x20u) {
            const uint32_t name = (getGameHardMode() != 0 ? ps2ptr<const ItemMenu>(row)->hardNameHash
                                                          : ps2ptr<const ItemMenu>(row)->nameHash);
            if (name ==
                static_cast<uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero))))  // "0"
                continue;
            const int32_t set = static_cast<int32_t>(_omakeSelectFlagChk(ps2ptr<const ItemMenu>(row)->flagId));
            ::manager::SpriteMenuSetCheckBoxByHash(reinterpret_cast<uint8_t*>(menuObj), layerHash, name, set);
        }
    }
}

// dispCompleteAlertNormal / dispCompleteAlertHard are RETAIL GAMECORE .data (sect 5) 0x4022D720 /
// 0x4022D724; in a preview image those addresses are .bss.

// Exact port of checkTimeAttackCompletion (RETAIL GAMECORE 0x4016EEA0), unnamed FUN_4016eea0, extent ..0x4016EFF8,
// Name invented: not in the binary
inline void checkTimeAttackCompletion() {
    // Sub-64KB PS2 addresses must go through the low-RAM shadow; see the note above.
    using ::kernel::ps2mem::ps2ptr;

    uint32_t listBase = ::kernel::xff_import::resolveImport("SH_TimeAttackItemListDEFAULT");  // 4016eea4 / 4016eeac
    if (listBase == 0)
        listBase = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    const int32_t count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(listBase)->count);  // 4016eecc
    uint32_t row = ps2ptr<::kernel::SheetHeader>(listBase)->dataAdrs;  // 4016eed4 (delay slot)

    const std::int32_t hardMode = getGameHardMode();  // 4016eed0

    int32_t normalDone = 0;                                      // sp+0
    int32_t hardDone = 0;                                        // sp+4
    dispCompleteAlertHard() = 0;                                 // 4016eee4 (0x4022D724)
    dispCompleteAlertNormal() = 0;                               // 4016eeec (delay slot)
    ::manager::mcGetCompleteTimeAttack(&normalDone, &hardDone);  // 4016eee8

    // Both arms converge on the single `jal mcSetCompleteTimeAttack` at 0x4016EFD4; these hold
    // the a0/a1 that reach it.
    int32_t setNormal = normalDone;  // 4016eef8 / ef44 / ef6c / efac
    int32_t setHard = hardDone;      // 4016eef4 / efd0

    if (hardMode == 0) {  // 4016eef0 bne s0,zero
        // --- NORMAL arm: only runs while the normal set is not already complete -------------
        if (normalDone == 0) {                                                         // 4016eefc bne a0,zero
            int32_t i = 0;                                                             // 4016ef00
            for (; i < count; ++i) {                                                   // 4016ef08/ef14 slt, ef18 beq
                const uint32_t flagId = ps2ptr<TimeAttackItemListEntry>(row)->flagId;  // 4016ef20 lw v0,0(s1)
                row += 20;                                                             // 4016ef24
                if (flagId == 0) {                                                     // 4016ef28 beq -> 4016ef10
                    continue;
                }
                if (_omakeGetFlagChk(flagId) == 0) {  // 4016ef30 / ef38 bnel
                    break;
                }
            }
            if (i == count) {                     // 4016ef40 bne s0,s2
                normalDone = 1;                   // 4016ef54 (dead store)
                setNormal = 1;                    // 4016ef4c addiu a0,zero,1
                if (setHard != 0) {               // 4016ef50 beq a1,zero
                    dispCompleteAlertHard() = 1;  // 4016ef5c (0x4022D724)
                } else {
                    dispCompleteAlertNormal() = 1;  // 4016ef64 (0x4022D720)
                }
            }
        }
    } else {
        // --- HARD arm: only runs while the hard set is not already complete -----------------
        if (hardDone == 0) {                                                               // 4016ef68 bne a1,zero
            int32_t i = 0;                                                                 // 4016ef74
            for (; i < count; ++i) {                                                       // 4016ef7c slt, ef80 beq
                const uint32_t flagId = ps2ptr<TimeAttackItemListEntry>(row)->hardFlagId;  // 4016ef88 lw v0,8(s1)
                row += 20;                                                                 // 4016ef8c
                if (flagId == 0) {                                                         // 4016ef90 beq -> 4016ef78
                    continue;
                }
                if (_omakeGetFlagChk(flagId) == 0) {  // 4016ef98 / efa0 bnel
                    break;
                }
            }
            if (i == count) {                     // 4016efa8 bne s0,s2
                hardDone = 1;                     // 4016efb8 (dead store)
                setHard = 1;                      // 4016efb0 addiu a1,zero,1
                if (setNormal != 0) {             // 4016efb4 beq a0,zero
                    dispCompleteAlertHard() = 1;  // 4016efc0 (0x4022D724)
                } else {
                    dispCompleteAlertNormal() = 1;  // 4016efcc (0x4022D720)
                }
            }
        }
    }

    ::manager::mcSetCompleteTimeAttack(setNormal, setHard);  // 4016efd4
}

// Exact port of nico_setOmakeItemFlag (RETAIL GAMECORE 0x4016F000)
// UPGRADED: mods -- nico_setOmakeItemFlag is hookable
inline void nico_setOmakeItemFlag(uint32_t obj) {
    AOM_MOD_HOOK(nico_setOmakeItemFlag, obj);
    using ::kernel::ps2mem::ps2ptr;

    ::manager::LayoutClass* const lc0 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4016f00c
    gameflowSetPauseEnable(0);                                                                     // 4016f018
    const int parentObj = SCRGetGetGeometryPointerLegalParentObj(&lc0->geometryPointer);           // 4016f020
    ::manager::LayoutClass* const lc1 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));  // 4016f028

    // --- decode 1: the layout class's +0x1A4 block, link word at +0x10 --------------------
    const uint32_t link = lc1->ownerObj.addr + offsetof(GameObject, gobjStatRef);  // 4016f034/03c
    const uint32_t linkWord = *ps2ptr<uint32_t>(link);                             // 4016f040 (a2)
    const uint32_t backOfs = linkWord & ::kernel::ps2mem::kBackRefOffsetMask;      // 4016f044
    uint32_t container = 0;                                                        // 4016f058 a0 = 0
    if (backOfs != 0) {                                                            // 4016f048
        container = *ps2ptr<uint32_t>(link - backOfs);                             // 4016f04c/54
    }
    uint32_t record = 0;                                                                     // 4016f090 s0 = 0
    if (container != 0 &&                                                                    // 4016f05c
        container != static_cast<uint32_t>(DldSysUndefSymbol)) {                             // 4016f064/68
        const uint32_t index =
            (linkWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 4016f06c/74
        const uint32_t base = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs;            // 4016f078 (a0)
        const uint32_t stride = ps2ptr<::kernel::SheetHeader>(container)->type->recordSize;  // 4016f07c (v1)
        record = base + index * stride;                                                      // 4016f080/88
    }

    gStatGobjDispGflagSet(static_cast<int>(record));  // 4016f094

    // --- decode 2: the same idiom on the record's own first word ---------------------------
    const uint32_t recWord = *ps2ptr<uint32_t>(record);     // 4016f09c (v1)
    const uint32_t backOfs2 = recWord & ::kernel::ps2mem::kBackRefOffsetMask;  // 4016f0a8
    uint32_t container2 = 0;                                // 4016f0c0 a1 = 0
    if (backOfs2 != 0) {                                    // 4016f0ac
        container2 = *ps2ptr<uint32_t>(record - backOfs2);  // 4016f0b0/b8
    }
    uint32_t item = 0;                                                               // 4016f100 / 4016f0d4
    if (container2 != 0 &&                                                           // 4016f0c4
        container2 != static_cast<uint32_t>(DldSysUndefSymbol)) {                    // 4016f0cc/d0 (beql)
        const uint32_t index2 = (*ps2ptr<uint32_t>(record) >> ::kernel::ps2mem::kBackRefIndexShift) &
                                ::kernel::ps2mem::kBackRefIndexMask;                 // 4016f0d8/e0/ec --
                                                                                     // the binary RE-LOADS *(s0)
        const uint32_t base2 = ps2ptr<::kernel::SheetHeader>(container2)->dataAdrs;  // 4016f0e4 (a1)
        const uint32_t stride2 = ps2ptr<::kernel::SheetHeader>(container2)->type->recordSize;  // 4016f0e8 (v1)
        item = base2 + index2 * stride2;                                                       // 4016f0f0/f8
    }

    // 4016f104 getGameHardMode; 4016f10c beql picks the NORMAL (+0x00) or HARD (+0x08) flag id.
    const uint32_t flagId = (getGameHardMode() == 0) ? ps2ptr<TimeAttackItemListEntry>(item)->flagId       // 4016f110
                                                     : ps2ptr<TimeAttackItemListEntry>(item)->hardFlagId;  // 4016f114
    if (flagId == 0) {  // 4016f118 beql
        return;         // 4016f138..f140
    }
    _omakeGetFlagSet(flagId);     // 4016f120
    checkTimeAttackCompletion();  // 4016f130 tail j
}

// Exact port of itemTakeBeginShift (RETAIL GAMECORE 0x4017BC20)
// Name invented: not in the binary
// UPGRADED: mods -- itemTakeBeginShift is hookable
// SCRItemTakeBegin's word: the item stash, then nico_setOmakeItemFlag on the stashed item (a1 = obj is unread).
inline void itemTakeBeginShift(void* obj) {
    AOM_MOD_HOOK(itemTakeBeginShift, obj);
    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(
        reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj)));
    const uint32_t item = static_cast<uint32_t>(work->itemCurrent);
    work->itemCurrent = 0;
    work->itemPrevious = item;
    nico_setOmakeItemFlag(item);
}

}  // namespace gamecore
