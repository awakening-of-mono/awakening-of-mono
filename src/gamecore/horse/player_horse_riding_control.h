#pragma once
#include "horse_common_decls.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../manager/character/chara_ctrl_messages.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {

inline void aom_coopBeforeForcedMount(std::uint32_t player, std::uint32_t horse);  // link/bridges/coop_second_pair.h

// Exact port of st_nico_horseBridle (PREVIEW GAMECORE 0x401567F8)
// UPGRADED: mods -- st_nico_horseBridle is hookable
// `::manager::` is load-bearing: gamecore:: carries FOUR GetLayoutClass overloads, all defined,
// so an unqualified call binds a different function than the sect=0 import the reloc names.
inline void st_nico_horseBridle(void* param) {
    AOM_MOD_HOOK(st_nico_horseBridle, param);
    const int subThread = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread)));

    // 0x4015681C sets a1 BEFORE the branch; a0 is the delay slot's `lw a0,404(v0)` at 0x40156824.
    nico_setHorseBridleObjToHorseWork(layoutClass->aliasTarget.addr, static_cast<uint32_t>(subThread));

    // Tail `j isysJumpSubThread` @0x40156840.  a0 is the HI16/LO16 pair 0x40156828/0x40156838,
    // 'st_collisionalias' = 0x401197D8; isysJumpSubThread maps the word to its host entry.
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::st_collisionalias))),
                                param);
}

// Exact port of demo_op1_resetHorseBridle (PREVIEW GAMECORE 0x40165950)
// UPGRADED: mods -- demo_op1_resetHorseBridle is hookable
inline void demo_op1_resetHorseBridle() {
    AOM_MOD_HOOK(demo_op1_resetHorseBridle);
    // 0x4020926C = gcGlobalVar+0x26C (HORSE group) — reloc-named, see above.
    uint64_t horse =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(static_cast<uintptr_t>(horse)));
}

// Exact port of demo_op1_setHorseBridle (PREVIEW GAMECORE 0x40165978):
// UPGRADED: mods -- demo_op1_setHorseBridle is hookable
inline void demo_op1_setHorseBridle() {
    AOM_MOD_HOOK(demo_op1_setHorseBridle);
    // 0x4020926C = gcGlobalVar+0x26C (HORSE group), reloc-named; 0x40209268 = the PLAYER group,
    // formed as `addiu a0,s0,-4` off that same s0.  Call order is the binary's.
    uint64_t horseObj = ::gamecore::SCRGetFirstObj(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // 0x40165990
    uint64_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 0x4016599C

    nico_setHorseRidingStatusForHorseIndep(  // 0x401659E0 tail j
        static_cast<uint32_t>(horseObj),     // a0  0x401659B8 (s1, first call's v0)
        playerObj,                           // a1  0x401659C0 (v0, second call)
        ::kernel::xff_import::importedRecordField(
            "SkelFocusDef_PLAYER_HAND_A_L",
            offsetof(::manager::SkelFocusDef, focusNode)),  // a2  0x401659AC -> 0x401659BC
        cell::gamecore::op1BridleHandOfsL,                  // a3  0x401659B0/0x401659D0
        ::kernel::xff_import::importedRecordField(
            "SkelFocusDef_PLAYER_HAND_A_R",
            offsetof(::manager::SkelFocusDef, focusNode)),  // t0  0x401659B4 -> 0x401659C8
        cell::gamecore::op1BridleHandOfsR);                 // t1  0x401659C4/0x401659D8
}

// Exact port of demo_op2_resetHorseBridle (PREVIEW GAMECORE 0x401665A0):
// UPGRADED: mods -- demo_op2_resetHorseBridle is hookable
inline void demo_op2_resetHorseBridle() {
    AOM_MOD_HOOK(demo_op2_resetHorseBridle);
    void* horseObj = ::gamecore::gStatGetHorseDemoISYSObj();  // 0x401665A8 jal
    if (horseObj == nullptr) {                                // 0x401665B0 beq v0,zero
        return;                                               // -> 0x401665CC jr ra
    }
    nico_resetHorseRidingStatusForHorse(horseObj);  // 0x401665BC tail j
}

// Exact port of demo_op2_setHorseBridle (PREVIEW GAMECORE 0x401665D8):
// UPGRADED: mods -- demo_op2_setHorseBridle is hookable
inline void demo_op2_setHorseBridle() {
    AOM_MOD_HOOK(demo_op2_setHorseBridle);
    void* horseObj = ::gamecore::gStatGetHorseDemoISYSObj();  // 0x401665E4 jal; s0 = v0
    if (horseObj == nullptr) {                                // 0x401665F4 beq s0,zero
        return;                                               // -> 0x40166648 jr ra
    }
    // 0x40209268 = gcGlobalVar+0x268 (PLAYER group) -- reloc-named, see above.
    uint64_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 0x401665FC

    nico_setHorseRidingStatusForHorseIndep(                            // 0x4016663C tail j
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(horseObj)),  // a0  0x40166614
        playerObj,                                                     // a1  0x4016661C
        ::kernel::xff_import::importedRecordField("SkelFocusDef_PLAYER_HAND_A_L",
                                                  offsetof(::manager::SkelFocusDef, focusNode)),  // a2  0x40166618
        cell::gamecore::op2BridleHandOfsL,  // a3  0x40166620/0x4016662C
        ::kernel::xff_import::importedRecordField("SkelFocusDef_PLAYER_HAND_A_R",
                                                  offsetof(::manager::SkelFocusDef, focusNode)),  // t0  0x40166628
        cell::gamecore::op2BridleHandOfsR);  // t1  0x40166624/0x40166634
}

// Exact port of nico_playerCheckNippingWithHorseAndWall (RETAIL GAMECORE 0x40179EE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171208 -- character class offsets
// UPGRADED: mods -- nico_playerCheckNippingWithHorseAndWall is hookable
inline uint32_t nico_playerCheckNippingWithHorseAndWall(uint32_t obj) {
    AOM_MOD_HOOK(nico_playerCheckNippingWithHorseAndWall, obj);
    uint32_t hitObj;
    ::manager::CharacterClass* charaClass;
    ::manager::CharacterClass* hitClass;

    charaClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40171214
    if ((charaClass->slideBlocked != '\0') && (charaClass->keepColHit != 0)) {
        hitObj = static_cast<uint32_t>(charaClass->keepColHitObject);
        hitClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(hitObj)));  // 4017123c
        if ((hitClass != nullptr) && (hitClass->characterType == ::manager::kCharacterTypeHorse)) {
            return hitObj;
        }
    }
    return 0;
}

extern int getPlayerColCont2(uint32_t param);

// Exact port of resetHorseRidingIfOnHorse (RETAIL GAMECORE 0x4017A6B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401716B0 -- character class +0x950/+0x370 and work +0xD98 (the layout maps already gave them)
// UPGRADED: mods -- resetHorseRidingIfOnHorse is hookable
inline void resetHorseRidingIfOnHorse(int playerObj) {
    AOM_MOD_HOOK(resetHorseRidingIfOnHorse, playerObj);
    // 0x401716C4, a0 = the incoming playerObj (see (a) above).
    int aiWork = static_cast<int>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj))))));
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));

    // Check if player is on horse
    ::manager::CharacterClass* const entityData =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)))));
    int horseObj = entityData->controlTarget;

    // Validate horse object (not self, and of character type 3)
    if (horseObj != playerObj) {
        ::manager::CharacterClass* const horseEntity =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)))));
        if (horseEntity->characterType == ::manager::kCharacterTypeHorse) {
            // Valid horse, reset riding status
            nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(static_cast<uintptr_t>(horseObj)));
        } else {
            horseObj = 0;
        }
    } else {
        horseObj = 0;
    }

    // Clear AIWork field
    ::gamecore::PlayerWork* aiWork2 = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        static_cast<std::uint32_t>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj)))))));
    aiWork2->ridingFlag = 0;

    ColCont2_Release(
        ::kernel::ps2mem::ps2ptr<char>(static_cast<uint32_t>(getPlayerColCont2(static_cast<uint32_t>(playerObj)))));

    // Reset player state structures
    player_resetHangPointWork(aiWork + offsetof(::gamecore::PlayerWork, hangPointWork));
    player_resetAvoidDangerCliffWork(playerObj, aiWork + offsetof(::gamecore::PlayerWork, avoidDangerCliffWork));
    // 40185c60 `daddu s0,a1` then 40185c64 `lw v0,0(s0)` / 40185c7c `sw zero,0(s0)` -- a1 is a
    // slot the callee reads and clears, so the work base is a pointer, not an int handle.
    player_resetSlipEffect(static_cast<uint64_t>(static_cast<uint32_t>(playerObj)),
                           reinterpret_cast<int*>(&aiWorkObj->slipEffect[0]));
}

// Exact port of nico_setPlayerHorseBridle (RETAIL GAMECORE 0x4017B2E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172140 -- character class offsets
// UPGRADED: mods -- nico_setPlayerHorseBridle is hookable
inline void nico_setPlayerHorseBridle(int playerObj) {
    AOM_MOD_HOOK(nico_setPlayerHorseBridle, playerObj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    int horseObj = cc->controlTarget;

    if (horseObj != playerObj) {
        // a0 is set at 0x40172160, the delay slot of the branch before the call, so the argument is horseObj.
        ::manager::CharacterClass* targetClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)));
        if (targetClass->characterType != ::manager::kCharacterTypeHorse) {
            horseObj = 0;
        }
    } else {
        horseObj = 0;
    }

    if (horseObj != 0) {
        uint32_t p4 = ::kernel::xff_import::importedRecordField(
            "SkelFocusDef_PLAYER_HAND_A_L",
            offsetof(::manager::SkelFocusDef, focusNode));
        // a3 RECOVERED: 0x40172194 `lui a3,0x4021` + 0x401721a8 `addiu a3,a3,-13472` -> 0x4020CB60
        // (reloc sym_idx=3 sect=8 symBase=0x4020aba0, truetarget agrees).  Was the bare module base
        // 0x40100000.
        nico_setHorseRidingStatusForHorse(0x1.1eb85p-5f /* 0x3D0F5C28; 0.035f is 0x3D0F5C29 */, horseObj, playerObj, p4,
                                          static_cast<int>(cell::gamecore::playerBridleHandOfs));
    }
}

// Exact port of nico_ChangePlayerHorseRidingControlWithParentObj (RETAIL GAMECORE 0x4017B540)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172398 -- character work offsets
// UPGRADED: mods -- nico_ChangePlayerHorseRidingControlWithParentObj is hookable
inline void nico_ChangePlayerHorseRidingControlWithParentObj(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_ChangePlayerHorseRidingControlWithParentObj, playerObj);
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    uint8_t* geoPointer = reinterpret_cast<uint8_t*>(&layout->geometryPointer);
    if (layout->hasGeometryPointer != 0) {
        ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
            static_cast<std::uint32_t>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj)))))));
        uint64_t horseObj = ::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(reinterpret_cast<uintptr_t>(geoPointer)));
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object.
        ::manager::SendCharaControlChangeMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        // a0 = s0 = the geometry-pointer object, a1 = s2 = playerObj, a2 = s3 = geoPointer.
        // NOTE the a0/a1 swap against the sibling calls -- it is the binary's, not a typo.
        ::manager::SendCharaControlledChangeMsg(
            static_cast<int32_t>(horseObj), static_cast<int32_t>(playerObj),
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(geoPointer)))));
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object (type-5 mail).
        ::manager::SendCharaAddMotionSyncStartMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        uint64_t parentNodeObj = ::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(reinterpret_cast<uintptr_t>(geoPointer)));
        ::manager::SendCharaNodeParentSetMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(parentNodeObj),
                                             0x10000);
        nico_setHorseRidingStatusForHorse(
            0x1.1eb85p-5f /* 0x3D0F5C28; 0.035f is 0x3D0F5C29 */, horseObj, playerObj,
            ::kernel::xff_import::importedRecordField(
                "SkelFocusDef_PLAYER_HAND_A_L",
                offsetof(::manager::SkelFocusDef, focusNode)),  // lw v0,0(&sym); lw a2,8(v0)
            static_cast<int>(cell::gamecore::playerBridleHandOfs));
        aiWork->ridingFlag = 1;
    }
}

// Exact port of nico_ChangePlayerHorseRidingControlWithVCol (RETAIL GAMECORE 0x4017B618)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172470 -- character class and character work offsets
// UPGRADED: mods -- nico_ChangePlayerHorseRidingControlWithVCol is hookable
inline void nico_ChangePlayerHorseRidingControlWithVCol(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_ChangePlayerHorseRidingControlWithVCol, playerObj);
    ::manager::CharacterClass* const ccObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    ::manager::CharacterClass* const cc = ccObj;
    ::manager::GeometryPointer* const geoPointer = &cc->vColFindInfo.geometryPointer;  // s3
    if (ccObj->vColFindInfo.linked != 0) {
        ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
            static_cast<std::uint32_t>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj)))))));
        uint64_t horseObj = ::manager::GetGeometryPointerObject(geoPointer);
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object.
        ::manager::SendCharaControlChangeMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        // a0 = s0 = the geometry-pointer object, a1 = s2 = playerObj, a2 = s3 = geoPointer.
        // NOTE the a0/a1 swap against the sibling calls -- it is the binary's, not a typo.
        ::manager::SendCharaControlledChangeMsg(static_cast<int32_t>(horseObj), static_cast<int32_t>(playerObj),
                                                geoPointer);
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object (type-5 mail).
        ::manager::SendCharaAddMotionSyncStartMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        uint64_t parentNodeObj = ::manager::GetGeometryPointerObject(geoPointer);
        ::manager::SendCharaNodeParentSetMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(parentNodeObj),
                                             0x10000);
        nico_setHorseRidingStatusForHorse(
            0x1.1eb85p-5f /* 0x3D0F5C28; 0.035f is 0x3D0F5C29 */, horseObj, playerObj,
            ::kernel::xff_import::importedRecordField(
                "SkelFocusDef_PLAYER_HAND_A_L",
                offsetof(::manager::SkelFocusDef, focusNode)),  // lw v0,0(&sym); lw a2,8(v0)
            static_cast<int>(cell::gamecore::playerBridleHandOfs));
        aiWork->ridingFlag = 1;
    }
}

// Exact port of nico_ChangePlayerHorseRidingControlWithHCol (RETAIL GAMECORE 0x4017B6F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172548 -- character class and character work offsets
// UPGRADED: mods -- nico_ChangePlayerHorseRidingControlWithHCol is hookable
inline void nico_ChangePlayerHorseRidingControlWithHCol(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_ChangePlayerHorseRidingControlWithHCol, playerObj);
    uint8_t* const cc = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj))));
    intptr_t classAddr = static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(cc));
    ::gamecore::PlayerWork* classAsPlayer = reinterpret_cast<::gamecore::PlayerWork*>(classAddr);
    ::manager::CharacterClass* charaClass = reinterpret_cast<::manager::CharacterClass*>(classAddr);
    intptr_t hColInfo = reinterpret_cast<int64_t>(&charaClass->hColFindInfo);
    if (charaClass->hColFindInfo.linked != 0) {
        intptr_t aiWorkAddr = static_cast<intptr_t>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj))))));
        ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(aiWorkAddr);
        ::manager::CharacterClass* aiWorkAsClass = reinterpret_cast<::manager::CharacterClass*>(aiWorkAddr);
        uint64_t horseObj = ::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(hColInfo)));
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object.
        ::manager::SendCharaControlChangeMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        // a0 = s0 = the geometry-pointer object, a1 = s2 = playerObj, a2 = s3 = hColInfo.
        // NOTE the a0/a1 swap against the sibling calls -- it is the binary's, not a typo.
        ::manager::SendCharaControlledChangeMsg(static_cast<int32_t>(horseObj), static_cast<int32_t>(playerObj),
                                                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                    static_cast<std::uint32_t>(static_cast<int32_t>(hColInfo))));
        // a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object (type-5 mail).
        ::manager::SendCharaAddMotionSyncStartMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        uint64_t parentNodeObj = ::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(hColInfo)));
        ::manager::SendCharaNodeParentSetMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(parentNodeObj),
                                             0x10000);
        nico_setHorseRidingStatusForHorse(
            0x1.1eb85p-5f /* 0x3D0F5C28; 0.035f is 0x3D0F5C29 */, horseObj, playerObj,
            ::kernel::xff_import::importedRecordField(
                "SkelFocusDef_PLAYER_HAND_A_L",
                offsetof(::manager::SkelFocusDef, focusNode)),  // lw v0,0(&sym); lw a2,8(v0)
            static_cast<int>(cell::gamecore::playerBridleHandOfs));
        aiWork->ridingFlag = 1;
    }
}

// Exact port of nico_ForceChangePlayerHorseRidingControl (RETAIL GAMECORE 0x4017B7C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172620 -- character work offsets
// UPGRADED: coop -- another rider of the horse, and the player from another horse, get off first
// UPGRADED: mods -- nico_ForceChangePlayerHorseRidingControl is hookable
inline void nico_ForceChangePlayerHorseRidingControl(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_ForceChangePlayerHorseRidingControl, playerObj);
    // gcGlobalVar+0x26C, the HORSE object group.
    uint64_t horse =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    if (horse != 0) {
        aom_coopBeforeForcedMount(static_cast<std::uint32_t>(playerObj), static_cast<std::uint32_t>(horse));
        // In the low-4GB arena: GetGeometryPointerObject and SendCharaControlledChangeMsg take it
        // as a 4-byte word.
        static thread_local const std::uintptr_t s_geoPointer = ::kernel::ps2mem::createPartition(64, 0x10);
        ::manager::GeometryPointer* const geoPointer = reinterpret_cast<::manager::GeometryPointer*>(s_geoPointer);
        // 'IdentityQuaternion' and 'ZeroPoint': sym.sect=0 KERNEL DATA imports, cells by NAME.
        ::manager::SetGeometryPointerNodePosState(
            geoPointer, static_cast<std::int32_t>(horse), 0,
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));

        ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
            static_cast<intptr_t>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(playerObj)))))));
        // a0 is a pointer lane (0x402AC8C8 only dereferences it); `geoPointer` is a HOST stack
        // buffer that does not fit 32 bits, so the int view truncated it here.
        uint64_t horseObj =
            static_cast<uint64_t>(static_cast<uint32_t>(::manager::GetGeometryPointerObject(geoPointer)));

        // 40172680/88 a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object.
        ::manager::SendCharaControlChangeMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));
        ::manager::SendCharaControlledChangeMsg(static_cast<int32_t>(horseObj), static_cast<int32_t>(playerObj),
                                                geoPointer);
        // 401726a0/a4 a0 = s2 = playerObj, a1 = s0 = the geometry-pointer object (type-5 mail).
        ::manager::SendCharaAddMotionSyncStartMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(horseObj));

        uint64_t parentNodeObj =
            static_cast<uint64_t>(static_cast<uint32_t>(::manager::GetGeometryPointerObject(geoPointer)));
        // 401726b4/b8/bc/c0 a0 = playerObj, a1 = v0 = parentNodeObj, a2 = `lui a2,0x0001` = 0x00010000
        // (no relocation on that word).
        ::manager::SendCharaNodeParentSetMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(parentNodeObj),
                                             0x10000);

        nico_setHorseRidingStatusForHorse(
            0x1.1eb85p-5f /* 0x3D0F5C28; 0.035f is 0x3D0F5C29 */, horseObj, playerObj,
            ::kernel::xff_import::importedRecordField(
                "SkelFocusDef_PLAYER_HAND_A_L",
                offsetof(::manager::SkelFocusDef, focusNode)),  // lw v0,0(&sym); lw a2,8(v0)
            static_cast<int>(cell::gamecore::playerBridleHandOfs));

        aiWork->ridingFlag = 1;
    }
}

// Exact port of nico_ChangePlayerHorseRidingParentWithVCol (RETAIL GAMECORE 0x4017B8B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172710 -- character class offsets
// UPGRADED: mods -- nico_ChangePlayerHorseRidingParentWithVCol is hookable
inline void nico_ChangePlayerHorseRidingParentWithVCol(uint64_t playerObj) {
    AOM_MOD_HOOK(nico_ChangePlayerHorseRidingParentWithVCol, playerObj);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)))));
    if (cc->vColFindInfo.linked != 0) {
        uint64_t parentObj = ::manager::GetGeometryPointerObject(&cc->vColFindInfo.geometryPointer);
        // 40172738/3c/40/44 a0 = s0 = playerObj, a1 = v0 = the geometry-pointer object,
        // a2 = `lui a2,0x0001` = 0x00010000 in the jal's delay slot.
        ::manager::SendCharaNodeParentSetMsg(static_cast<int32_t>(playerObj), static_cast<int32_t>(parentObj), 0x10000);
    }
}

// Exact port of nico_GetPlayerCharacterRidingHorseObject (RETAIL GAMECORE 0x401125C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111608 -- character class offsets
// UPGRADED: mods -- nico_GetPlayerCharacterRidingHorseObject is hookable
inline std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj) {
    AOM_MOD_HOOK(nico_GetPlayerCharacterRidingHorseObject, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40111614
    if (cc == 0) {
        return 0;  // 40111620 beql
    }
    int targetObj = cc->controlTarget;
    if (targetObj == static_cast<int>(obj)) {
        return 0;  // 4011162c/30 movz
    }
    return static_cast<std::int32_t>(targetObj);
}

// Exact port of setHorseForceKeyIfRiding (PREVIEW GAMECORE 0x401730A8)
// Name invented: not in the binary
// UPGRADED: coop -- a passenger does not kick the horse on
// UPGRADED: mods -- setHorseForceKeyIfRiding is hookable
inline void setHorseForceKeyIfRiding(uint64_t obj) {
    AOM_MOD_HOOK(setHorseForceKeyIfRiding, obj);
    std::int32_t horseObj = nico_GetPlayerCharacterRidingHorseObject(obj);
    if (horseObj != 0 && !::aom_coopPillion(static_cast<std::int32_t>(obj), horseObj)) {
        // 401730c0/c8 `lui v0,0` + `lw a1,0(v0)`: reloc HI16/LO16 name 'ScriptCtrlDef_SCRHorseKicked'
        // (sym.sect=0), so a1 is the import word itself, the record address.
        const uint32_t cell = ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRHorseKicked");
        const uint32_t record = cell ? ::kernel::xff_import::rd32(cell) : 0u;
        ::gamecore::setHorseForceScriptKey(static_cast<uintptr_t>(static_cast<uint32_t>(horseObj)),
                                           static_cast<uintptr_t>(record));
    }
}

// Exact port of isHorseWithCheck (PREVIEW GAMECORE 0x401B8A48)
// Name invented: not in the binary
// UPGRADED: mods -- isHorseWithCheck is hookable
inline std::int32_t isHorseWithCheck(void* objPtr, void* exceptListPtr) {
    AOM_MOD_HOOK(isHorseWithCheck, objPtr, exceptListPtr);
    const std::uint32_t obj = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(objPtr));
    std::uintptr_t isHorse = GAMEUTIL_is_horse_obj(obj);  // 401b8a60
    if ((isHorse != 1) || (isHorse = static_cast<std::uintptr_t>(
                               ::manager::CollisionObjectJudgeCallbackExceptPluralObj(objPtr, exceptListPtr)),
                           isHorse != 1)) {
        return 0;
    }
    return 1;
}

// Exact port of setHorsePathColiGroup (PREVIEW GAMECORE 0x401D9A68):
// UPGRADED: mods -- setHorsePathColiGroup is hookable
inline void setHorsePathColiGroup(uint32_t group) {
    AOM_MOD_HOOK(setHorsePathColiGroup, group);
    g_horsePathColiGroup = group;
}

// Exact port of IsHorseCalled_withFlgOff (RETAIL GAMECORE 0x401798E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170DB0 -- character work offsets
// UPGRADED: mods -- IsHorseCalled_withFlgOff is hookable
inline int32_t IsHorseCalled_withFlgOff(void* obj) {
    AOM_MOD_HOOK(IsHorseCalled_withFlgOff, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(obj));
    if (aiWork == nullptr)
        return 0;  // low-memory guard, see above
    const uint8_t flag = aiWork->callHorse;
    if (flag == 1) {
        aiWork->callHorse = 0;
    }
    return static_cast<int32_t>(flag);
}

// Exact port of IsHorseAutoControlled (RETAIL GAMECORE 0x40179918)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170DE8 -- character work offsets
// UPGRADED: mods -- IsHorseAutoControlled is hookable
inline int32_t IsHorseAutoControlled(void* obj) {
    AOM_MOD_HOOK(IsHorseAutoControlled, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(obj));
    if (aiWork == nullptr)
        return 0;  // low-memory guard, see IsHorseCalled_withFlgOff
    return static_cast<int32_t>(aiWork->horseAutoControl);
}

}  // namespace gamecore
