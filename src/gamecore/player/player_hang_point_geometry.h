#pragma once
#include "player_decls.h"
#include "player_start.h"  // player_start_re::resolveImport / rd32 (ONE-deref import read)
#include "../../manager/character/character_class_struct.h"
#include "hang_point_work_struct.h"

namespace gamecore {

// Exact port of player_setEdgeHangPointGeometry (RETAIL GAMECORE 0x40190630).
// UPGRADED: mods -- player_setEdgeHangPointGeometry is hookable
inline void player_setEdgeHangPointGeometry(uint8_t* playerObj, uint8_t* hangWork) {
    AOM_MOD_HOOK(player_setEdgeHangPointGeometry, playerObj, hangWork);
    // 40190644: s1 = a1 + 0x70.
    ::manager::GeometryPointer* geoPtr = &reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->wallGeometry;

    // 40190648: a0 is forwarded unchanged; the delay slot spills f20 and carries no argument.
    uint8_t* cc = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(playerObj)));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    // 40190650: f20 = 0.0f, and every `mov.s f12,f20` delay slot below hands it over as f12.

    ::manager::charrootdyn_setHColFindStatus(ccObj, geoPtr,
                                             0.0f);  // 40190660
    ::manager::charrootdyn_setVColFindFlag(cc, geoPtr,
                                           0.0f);  // 40190670

    ::manager::CopyGeometryPointer(&ccObj->vColEdgeSearch.geometryPointer,
                                   geoPtr);  // 4019067c (a0 = s0+3728)
    ccObj->vColEdgeSearch.found = 1;         // 40190688 (sw v0,3696)

    // 401906a4: tail `j`, with a0 = charClass and a1 = geoPtr already loaded at 4019068c/90.
    ::manager::charrootdyn_setFallDownLandingOffset(ccObj, geoPtr);
}

// Exact port of player_setGripHangPointGeometry (RETAIL GAMECORE 0x401906B0).
// UPGRADED: mods -- player_setGripHangPointGeometry is hookable
inline void player_setGripHangPointGeometry(uint8_t* playerObj, uint8_t* hangWork) {
    AOM_MOD_HOOK(player_setGripHangPointGeometry, playerObj, hangWork);
    // 401906c0: s0 = a1 + 0xB0.
    ::manager::GeometryPointer* geoPtr = &reinterpret_cast<::gamecore::HangPointWork*>(hangWork)->gripGeometry;

    // 401906c8: a0 forwarded unchanged; the delay slot spills f20 and carries no argument.
    uint8_t* cc = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(playerObj)));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    // 401906d0: f20 = 0.0f, handed over as f12 by the `mov.s` in each jal's delay slot.

    ::manager::charrootdyn_setHColFindStatus(ccObj, geoPtr,
                                             0.0f);  // 401906e0
    ::manager::charrootdyn_setVColFindFlag(cc, geoPtr,
                                           0.0f);  // 401906f0

    // 40190710: tail `j`, with a0 = charClass and a1 = geoPtr already loaded at 401906f8/fc.
    ::manager::charrootdyn_setFallDownLandingOffset(ccObj, geoPtr);
}

// Global: player last parent object, RETAIL 0x4022d868.
// RETAIL-ONLY GLOBAL -- verified absent from the PREVIEW build (proof below).
extern int32_t g_playerLastParentObj;

// Global: player status disable fade compare switch at 0x4022d9d4 (retail-only)
extern int32_t g_playerStatusDisableFadeCompareSwitch;

// Exact port of getPlayerLastParentObj (RETAIL GAMECORE 0x40179B48)
// UPGRADED: mods -- getPlayerLastParentObj is hookable
inline int32_t getPlayerLastParentObj() {
    AOM_MOD_HOOK(getPlayerLastParentObj);
    return g_playerLastParentObj;
}

// Exact port of SCRPlayerSendDeathDamageLater (RETAIL GAMECORE 0x4017ABC8)
// UPGRADED: mods -- SCRPlayerSendDeathDamageLater is hookable
// a1 = 0x4017BF70 (HI16/LO16 @0x4017abcc/0x4017abd4, addends 0x00080000 / -16528).
// Retail packs 13 thunks into this run where preview has 8; this is one of the 5 retail added.
inline void SCRPlayerSendDeathDamageLater(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSendDeathDamageLater, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::playerSendDeathDamageLaterShift));
}

// Exact port of SCRPlayerSowrdDeathHitSound (RETAIL GAMECORE 0x4017AC08)
// UPGRADED: mods -- SCRPlayerSowrdDeathHitSound is hookable
// a1 = 0x40178320 (HI16/LO16 @0x4017ac0c/0x4017ac14, addends 0x00080000 / -31968).
// Retail-added like the one above.  "Sowrd" is a typo in the original symbol table.
inline void SCRPlayerSowrdDeathHitSound(void* charaObj) {
    AOM_MOD_HOOK(SCRPlayerSowrdDeathHitSound, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::swordDeathHitEffect));
}

// Exact port of player_IsHorseHang (RETAIL GAMECORE 0x40179938)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170E08 -- character class offsets
// UPGRADED: mods -- player_IsHorseHang is hookable
inline uint32_t player_IsHorseHang(uint32_t obj) {
    AOM_MOD_HOOK(player_IsHorseHang, obj);
    ::manager::CharacterClass* playerState =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40170e10
    int32_t stateValue = static_cast<int32_t>(playerState->controlMode);

    if (stateValue == static_cast<int32_t>(player_start_re::rd32(
                          player_start_re::resolveImport("ControlMode_PLAYER_RIDING_HANG"))) /* @0x40170e18 */
        || stateValue == static_cast<int32_t>(player_start_re::rd32(
                             player_start_re::resolveImport("ControlMode_PLAYER_RIDING_HANG_DOWN_R"))) /* @0x40170e28 */
        || stateValue == static_cast<int32_t>(player_start_re::rd32(
                             player_start_re::resolveImport("ControlMode_PLAYER_RIDING_HANG_DOWN_L"))) /* @0x40170e34 */
        || stateValue == static_cast<int32_t>(player_start_re::rd32(
                             player_start_re::resolveImport("ControlMode_PLAYER_DUMMY"))) /* @0x40170e40 */) {
        return 1;
    }

    return 0;
}
}  // namespace gamecore
