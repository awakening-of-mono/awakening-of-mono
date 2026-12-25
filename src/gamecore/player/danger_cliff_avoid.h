#pragma once
#include "weapon/weapon_marker_decls.h"
#include "avoid_danger_cliff_work_struct.h"
#include <cstdint>
#include "player_start.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {

inline uint64_t rayTriangleIntersectionWithEdgeCheck(uint32_t param1, int* param2, int param3, uint32_t param4);
inline void player_HellDangerDetect(uint32_t playerHandle, uint8_t* param2);

// Exact port of player_resetAvoidDangerCliffWork (PREVIEW GAMECORE 0x40173F20):
// UPGRADED: mods -- player_resetAvoidDangerCliffWork is hookable
inline void player_resetAvoidDangerCliffWork(std::int32_t playerObj, int workPtr) {
    AOM_MOD_HOOK(player_resetAvoidDangerCliffWork, playerObj, workPtr);
    ::gamecore::player_start_re::player_initAvoidDangerCliffWork(static_cast<uint32_t>(playerObj),
                                                                 static_cast<uint32_t>(workPtr));
}

// Exact port of player_CliffDetect (RETAIL GAMECORE 0x4017D378)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40173FB0 -- character class offsets
// UPGRADED: mods -- player_CliffDetect is hookable
//   Starts the script key, probes work+0x10 against player collision data, and
//   ends the same key only when the probe reports a hit.
inline void player_CliffDetect(std::int32_t playerObj, int workPtr) {
    AOM_MOD_HOOK(player_CliffDetect, playerObj, workPtr);
    ::manager::CharacterClass* playerWork =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));  // 40173fcc
    uint32_t key = ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRPlayerFallDanger",
                                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit));

    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(playerObj)), key);

    // 0x40173FFC jal 0x401738c8 rayTriangleIntersectionWithEdgeCheck(a0=workPtr+0x10,
    // a1=the collision finder, a2=*(playerWork+0x138), a3=*(playerWork+0x134)) -- args already
    // matched the binary exactly; only the callee name was missing.
    std::int32_t hit = static_cast<std::int32_t>(rayTriangleIntersectionWithEdgeCheck(
        static_cast<uint32_t>(workPtr + 0x10), &playerWork->collisionFinderCount,
        static_cast<int>(playerWork->layout.prevPosPtr.addr), playerWork->layout.posPtr.addr));
    if (hit != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(playerObj)), key);
    }
}

// Exact port of player_setDangerEdgePoint (RETAIL GAMECORE 0x4017D418)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40174050 -- the copy into cc+0xEF0 is gone (retail
// charrootdyn_setVColFindFlag makes it), leaving one CopyGeometryPointer, into cc+0xE90
// UPGRADED: mods -- player_setDangerEdgePoint is hookable
inline void player_setDangerEdgePoint(std::int32_t playerObj, int workPtr) {
    AOM_MOD_HOOK(player_setDangerEdgePoint, playerObj, workPtr);
    ::manager::CharacterClass* const playerWorkObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    uint8_t* const playerWork = reinterpret_cast<uint8_t*>(playerWorkObj);
    ::manager::CharacterClass* const playerWorkClass = reinterpret_cast<::manager::CharacterClass*>(playerWork);
    int edgePoint = workPtr + 0x10;

    ::manager::charrootdyn_setVColFindFlag(
        playerWork, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(edgePoint)), 0.0f);
    ::manager::charrootdyn_resetVColEdgeFindFlag(playerWorkObj);

    uint64_t hit = ::manager::GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(edgePoint)));
    uint8_t* objData = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(hit))));
    ::manager::AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(objData + offsetof(::manager::LayoutClass, vColLinks))),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(playerWorkClass->vColEdgeFindLink)));

    playerWorkObj->vColEdgeSearch.found = 1;
    ::manager::CopyGeometryPointer(
        &playerWorkClass->vColEdgeSearch.geometryPointer,
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(edgePoint)));
}

// Exact port of SetPlayerDangerEdgePoint (RETAIL GAMECORE 0x4017B960)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401727E8 -- character work offsets
// UPGRADED: mods -- SetPlayerDangerEdgePoint is hookable
inline void SetPlayerDangerEdgePoint(std::int32_t playerObj) {
    AOM_MOD_HOOK(SetPlayerDangerEdgePoint, playerObj);
    int aiWork = static_cast<int>(reinterpret_cast<std::intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(playerObj)))));
    player_setDangerEdgePoint(playerObj,
                              aiWork + static_cast<int>(offsetof(::gamecore::PlayerWork, avoidDangerCliffWork)));
}

// Exact port of player_setHellDangerPoint (PREVIEW GAMECORE 0x40174178):
// UPGRADED: mods -- player_setHellDangerPoint is hookable
//   Adds 0x70 to the work pointer and tail-calls the danger-edge setup.
inline void player_setHellDangerPoint(std::int32_t playerObj, int workPtr) {
    AOM_MOD_HOOK(player_setHellDangerPoint, playerObj, workPtr);
    ::manager::ParentLayoutObj(
        static_cast<std::int32_t>(playerObj),
        &::kernel::ps2mem::ps2ptr<::gamecore::AvoidDangerCliffWork>(static_cast<std::uint32_t>(workPtr))
             ->hellDangerPoint);
}

// Exact port of player_AvoidDangerCliff (RETAIL GAMECORE 0x4017D530)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40174190 -- character class offsets
// UPGRADED: mods -- player_AvoidDangerCliff is hookable
//   Runs the cliff avoidance probe from work+0x10 against player collision data,
//   triggers the script key when the probe hits, and refreshes saved position
//   at work+0x50 when the player has moved more than 0x3c23d708 squared units.
inline void player_AvoidDangerCliff(std::int32_t playerObj, int workPtr) {
    AOM_MOD_HOOK(player_AvoidDangerCliff, playerObj, workPtr);
    player_HellDangerDetect(static_cast<uint32_t>(playerObj),
                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(workPtr)));

    ::manager::CharacterClass* playerWork =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));  // 401741b4
    uint32_t key = ::gamecore::player_start_re::importedRecordField("ScriptCtrlDef_SCRPlayerFallDanger",
                                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit));

    // 0x401741d0 R_MIPS_26 name='CharaCtrlResetScriptCtrlStatus' -> MANAGER 0x4024CD98.
    ::manager::CharaCtrlResetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(playerObj)), key);

    std::int32_t hit = static_cast<std::int32_t>(rayTriangleIntersectionWithEdgeCheck(
        static_cast<uint32_t>(workPtr + 0x10), &playerWork->collisionFinderCount,
        static_cast<int>(playerWork->layout.prevPosPtr.addr), playerWork->layout.posPtr.addr));
    if (hit != 0) {
        // 0x401741f8 R_MIPS_26 name='CharaCtrlSetScriptCtrlStatus' -> MANAGER 0x4024CD00.
        ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(playerObj)), key);
    }

    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
    const float* currentPos = ::kernel::ps2mem::ps2ptr<const float>(  // 4017420c lw v1,308(v0)
        objData->posPtr.addr);
    float* savedPos =
        ::kernel::ps2mem::ps2ptr<::gamecore::AvoidDangerCliffWork>(static_cast<std::uint32_t>(workPtr))->lastPos;
    float dx = savedPos[0] - currentPos[0];
    float dy = savedPos[1] - currentPos[1];
    float dz = savedPos[2] - currentPos[2];
    float distSq = dx * dx + dy * dy + dz * dz;

    if (distSq > 0.009999998f) {
        savedPos[0] = currentPos[0];
        savedPos[1] = currentPos[1];
        savedPos[2] = currentPos[2];
        savedPos[3] = currentPos[3];
    }
}

// Exact port of player_resetHangPointWork (PREVIEW GAMECORE 0x40184E20)
// UPGRADED: mods -- player_resetHangPointWork is hookable
inline void player_resetHangPointWork(int workPtr) {
    AOM_MOD_HOOK(player_resetHangPointWork, workPtr);
    // 40184e2c / 40184e30
    if (*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(workPtr)) != 0) {
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(workPtr)) = 0;  // 40184e3c
        ::manager::DeleteTwoWayLink(static_cast<int32_t>(workPtr + 0x50));  // 40184e34 (a0) / 40184e40 (tail jump)
    }
}

}  // namespace gamecore
