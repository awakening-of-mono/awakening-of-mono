#pragma once
#include "slip_effect_work_struct.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>  // std::getenv (AOM_PLAYER1 runtime gate, wave-4)
#include <cstring>

#include "../../kernel/isys/strhash_resolve.h"     // kernel::xff2sym (gSymbolHash model)
#include "../../kernel/isys/xff_import_backend.h"  // rd32/wr32/resolveImport/importedRecordField
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2lowp (low-RAM shadow)
#include "avoid_danger_cliff_work_struct.h"
#include "hang_point_work_struct.h"
#include "../../kernel/kernel.h"  // iosCreatePartition / iosMallocAlign / isysGetThisSubThread / isysJumpSubThread
#include "../../kernel/math/ios_math_constants.h"           // YUnitVector (KERNEL 0x40033060 export model)
#include "../../manager/geometry/layout_obj_debug_reset.h"  // manager::SetLayoutObjDebugResetFunc (0x402705F8)
#include "../../manager/geometry/layout_obj_parent_link.h"  // manager::SetLayoutObjSubDispFunc (0x4026F538)
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace manager {
void InitTwoWayLink(std::uint8_t* link, std::uint8_t* owner);  // 0x402C12F0
}

namespace gamecore {
extern int DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel (link_globals.cpp:53)

namespace gamecore {

// link_globals.cpp storage for the GAMECORE anon .bss player-work blocks.
extern uint32_t gPlayerHangPointTable[0x60 / 4];  // .bss+0x9FF0 (4 records, stride 0x18)
extern uint32_t gPlayerSlipEffectWork[0x40 / 4];  // .bss+0xA060

namespace player_start_re {

using ::kernel::xff_import::rd32;
using ::kernel::xff_import::wr32;
using ::kernel::xff_import::resolveImport;
using ::kernel::xff_import::importedRecordField;

// Exact port of player_initHangPointWork (PREVIEW GAMECORE 0x40184C10) — re-port of the
// UPGRADED: mods -- player_initHangPointWork is hookable
inline void player_initHangPointWork(uint32_t workPtr) {
    AOM_MOD_HOOK(player_initHangPointWork, workPtr);
    struct ImportRow {
        const char* start;
        const char* end;
        const char* slip;
        const char* grip;
        uint32_t flag;
    };
    static const ImportRow kRows[4] = {
        {"SkelFocusDef_PLAYER_HAND_L_START", "SkelFocusDef_PLAYER_HAND_L_END", "ScriptCtrlDef_SCRPlayerLHandSlip",
         "ScriptCtrlDef_SCRPlayerLHandGrip", 1u},
        {"SkelFocusDef_PLAYER_HAND_R_START", "SkelFocusDef_PLAYER_HAND_R_END", "ScriptCtrlDef_SCRPlayerRHandSlip",
         "ScriptCtrlDef_SCRPlayerRHandGrip", 1u},
        {"SkelFocusDef_PLAYER_FOOT_L_START", "SkelFocusDef_PLAYER_FOOT_L_END", "ScriptCtrlDef_SCRPlayerLFootSlip",
         "ScriptCtrlDef_SCRPlayerLFootGrip", 0u},
        {"SkelFocusDef_PLAYER_FOOT_R_START", "SkelFocusDef_PLAYER_FOOT_R_END", "ScriptCtrlDef_SCRPlayerRFootSlip",
         "ScriptCtrlDef_SCRPlayerRFootGrip", 0u},
    };
    for (int i = 0; i < 4; ++i) {
        uint32_t* rec = &gPlayerHangPointTable[i * 6];  // .bss+0x9FF0 + i*0x18
        rec[0] = importedRecordField(kRows[i].start, offsetof(::manager::SkelFocusDef, focusNode));
        rec[1] = importedRecordField(kRows[i].end, offsetof(::manager::SkelFocusDef, focusNode));
        rec[2] = importedRecordField(kRows[i].slip, offsetof(::gamecore::ScriptCtrlDef, statusBit));
        rec[3] = importedRecordField(kRows[i].grip, offsetof(::gamecore::ScriptCtrlDef, statusBit));
        rec[4] = kRows[i].flag;
        rec[5] = kRows[i].flag;
    }
    static bool logged = false;
    if (!logged) {
        logged = true;
        AOM_DBG_ERR(
            "[player-start-re] hang-point table @.bss+0x9FF0: "
            "HAND_L={%u,%u,key %u/%u} HAND_R={%u,%u,key %u/%u} "
            "FOOT_L={%u,%u,key %u/%u} FOOT_R={%u,%u,key %u/%u}\n",
            gPlayerHangPointTable[0], gPlayerHangPointTable[1], gPlayerHangPointTable[2], gPlayerHangPointTable[3],
            gPlayerHangPointTable[6], gPlayerHangPointTable[7], gPlayerHangPointTable[8], gPlayerHangPointTable[9],
            gPlayerHangPointTable[12], gPlayerHangPointTable[13], gPlayerHangPointTable[14], gPlayerHangPointTable[15],
            gPlayerHangPointTable[18], gPlayerHangPointTable[19], gPlayerHangPointTable[20], gPlayerHangPointTable[21]);
    }
    ::kernel::ps2mem::ps2ptr<::gamecore::HangPointWork>(workPtr)->gripFlags = 0;  // 0x40184dec
    ::manager::InitTwoWayLink(::kernel::ps2mem::ps2ptr<::gamecore::HangPointWork>(workPtr)->groundLink,
                              ::kernel::ps2mem::ps2ptr<uint8_t>(workPtr));           // 0x40184DF4
    ::kernel::ps2mem::ps2ptr<::gamecore::HangPointWork>(workPtr)->groundLinked = 0;  // 0x40184dfc
}

// Exact port of player_initAvoidDangerCliffWork (PREVIEW GAMECORE 0x40173E90) — re-port
// UPGRADED: mods -- player_initAvoidDangerCliffWork is hookable
inline void player_initAvoidDangerCliffWork(uint32_t obj, uint32_t workPtr) {
    AOM_MOD_HOOK(player_initAvoidDangerCliffWork, obj, workPtr);
    wr32(workPtr, 0);
    // CopyGeometryPointer(dst, InitialGeometryPointer): the 64-byte record copy.
    ::gamecore::AvoidDangerCliffWork* const cliffWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::AvoidDangerCliffWork>(static_cast<std::uint32_t>(workPtr));
    std::memcpy(&cliffWork->edgePoint, ::manager::InitialGeometryPointer, 64);
    std::memcpy(&cliffWork->hellDangerPoint, ::manager::InitialGeometryPointer, 64);
    uint8_t* lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
    if (lc != 0) {
        uint32_t posPtr = lcObj->posPtr.addr;
        if (posPtr != 0)  // lq vf/sq 16-byte position copy
            std::memcpy(cliffWork->lastPos, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posPtr)),
                        16);
    }
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
        importedRecordField("ScriptCtrlDef_SCRPlayerFallDanger", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
        importedRecordField("ScriptCtrlDef_SCRPlayerHellDanger", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
}

// Exact port of player_initSlipEffect (RETAIL GAMECORE 0x40192200)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40185BF8 -- the 15-word init info (I[13] = 2)
// UPGRADED: mods -- player_initSlipEffect is hookable
inline void player_initSlipEffect(uint32_t unusedPlayerObj, uint32_t workPtr) {
    AOM_MOD_HOOK(player_initSlipEffect, unusedPlayerObj, workPtr);
    ::gamecore::SlipEffectWork* const slip = ::kernel::ps2mem::ps2ptr<::gamecore::SlipEffectWork>(workPtr);
    slip->groundAttr = 0;  // sd zero,8(a1)
    slip->effectObj = 0;   // sw zero,0(a1)
    for (int i = 0; i < 15; ++i)
        gPlayerSlipEffectWork[i] = 0;
    gPlayerSlipEffectWork[0x1c / 4] = 1;
    gPlayerSlipEffectWork[0x34 / 4] = 2;
}

// Exact port of MVHIST_Init (PREVIEW GAMECORE 0x40162F38)
// UPGRADED: mods -- MVHIST_Init is hookable
static inline void MVHIST_Init(uint32_t work) {
    AOM_MOD_HOOK(MVHIST_Init, work);
    ::gamecore::MvHist* const hist = ::kernel::ps2mem::ps2ptr<::gamecore::MvHist>(work);
    for (int i = 0; i < 90; ++i) {
        for (int j = 0; j < 4; ++j)
            hist->velocityRing[i][j] = 0.0f;
        for (int j = 0; j < 4; ++j)
            hist->positionRing[i][j] = 0.0f;
        hist->weightRing[i] = 0.0f;
    }
    hist->writeIdx = 0;
}

// Defined in nico_player1.h.
inline void hostEntry_nico_player1(void* work);

}  // namespace player_start_re

// Exact port of nico_playerstart (RETAIL GAMECORE 0x401789A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016FE68 -- character class, container tail and character work offsets only
// UPGRADED: mods -- hostEntry_nico_playerstart is hookable
// The tail is `j isysJumpSubThread` with a0 = nico_player1, so the
// subthread's entry becomes the host body of nico_player1 and this function returns into the
// scheduler's launch loop, which re-enters on the new entry.
inline void hostEntry_nico_playerstart(void* work) {
    AOM_MOD_HOOK(hostEntry_nico_playerstart, work);
    namespace re = ::gamecore::player_start_re;
    const uint32_t obj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    const uint8_t* objP = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(obj));

    // a0 = the rootPtn import (reloc name).
    const auto ptn =
        ::kernel::iosCreatePartition(::kernel::rootPtn, static_cast<int>(sizeof(::gamecore::PlayerWork)) + 0x33);
    ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(const_cast<uint8_t*>(objP))))
        ->ownedMemory = static_cast<uint32_t>(ptn);

    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));

    ::manager::ScriptCharacterClass* const scc = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(const_cast<uint8_t*>(objP))));
    // _SCRMallocAlign (0x4013c388) is `j iosMallocAlign`.
    const uint32_t aiwork = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(ptn, static_cast<int>(sizeof(::gamecore::PlayerWork)), 0x10)));
    ::gamecore::PlayerWork* const aiworkObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiwork);
    scc->aiWork.addr = aiwork;

    const uint32_t wl = re::rd32(re::resolveImport("WeaponList_SWORD"));
    uint32_t ccls = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* cclsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(ccls);
    uint32_t sw0 = 0;
    {
        const uint32_t ref = wl + 0x14u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            sw0 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    cclsObj->scriptSwitches[0] = static_cast<std::int32_t>(sw0);
    ccls = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    cclsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(ccls);
    uint32_t sw1 = 0;
    {
        const uint32_t ref = wl + 0x18u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            sw1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    cclsObj->scriptSwitches[1] = static_cast<std::int32_t>(sw1);

    ::manager::SetLayoutObjDebugResetFunc(static_cast<int32_t>(obj),
                                          static_cast<int32_t>(::kernel::name_registry::handleOf(
                                              ::kernel::name_registry::fn::gamecore::resetHorseRidingIfOnHorse)));
    ::manager::SetLayoutObjSubDispFunc(static_cast<int32_t>(obj),
                                       reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                           ::kernel::name_registry::fn::gamecore::playerSubDispHook))),
                                       nullptr);

    aiworkObj->ridingFlag = static_cast<std::int32_t>(0);
    re::MVHIST_Init(aiwork + static_cast<int>(offsetof(::gamecore::PlayerWork, mvhistE00)));

    ccls = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    cclsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(ccls);
    uint32_t def = 0;
    {
        const uint32_t ref = static_cast<std::uint32_t>(cclsObj->charaDefRef);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            def = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    aiworkObj->hdr.charaDef.addr = def;

    re::player_initHangPointWork(aiwork + static_cast<int>(offsetof(::gamecore::PlayerWork, hangPointWork)));
    re::player_initAvoidDangerCliffWork(
        obj, aiwork + static_cast<int>(offsetof(::gamecore::PlayerWork, avoidDangerCliffWork)));
    re::player_initSlipEffect(obj, aiwork + static_cast<int>(offsetof(::gamecore::PlayerWork, slipEffect)));

    ccls = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    cclsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(ccls);
    // t0 = filterItemsByFlags (a HI16/LO16 pair over GAMECORE .text).
    ::manager::SetCollisionEdgeLinkDBFinderCollectStatus(
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cclsObj->collisionEdgeLinkDB)), 0u, 1u,
        reinterpret_cast<const uint32_t*>(YUnitVector),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::filterItemsByFlags), 1.0f);
    cclsObj->xzFitVWallDirEnable = 1;
    cclsObj->xzFitVWallFinderEnable = 1;
    aiworkObj->parachuteObj.addr = 0;

    AOM_DBG_ERR("[player-start-re] nico_playerstart COMPLETE obj=0x%08x ptn=0x%08x "
                "aiwork=0x%08x ccls=0x%08x -> isysJumpSubThread(nico_player1)\n",
                obj, static_cast<uint32_t>(ptn), aiwork, ccls);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&re::hostEntry_nico_player1),
                                reinterpret_cast<void*>(static_cast<uintptr_t>(aiwork)));
}

}  // namespace gamecore
