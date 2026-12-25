#pragma once
#include "../scr_functions_unresolved_decls.h"

namespace gamecore {

// Exact port of SCRGuardArrowShoot (PREVIEW GAMECORE 0x4014FCA8)
// UPGRADED: mods -- SCRGuardArrowShoot is hookable
inline void SCRGuardArrowShoot(void* charaObj) {
    AOM_MOD_HOOK(SCRGuardArrowShoot, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::quatToZAxisAndRender));
}

// Exact port of SCRKnightBossPartsBroken (PREVIEW GAMECORE 0x4015AC88)
// UPGRADED: mods -- SCRKnightBossPartsBroken is hookable
inline void SCRKnightBossPartsBroken(void* charaObj) {
    AOM_MOD_HOOK(SCRKnightBossPartsBroken, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::computeQuatTangentForBlending));
}

// Exact port of SCRLeoTorch0_Disp (RETAIL GAMECORE 0x40162248)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B638 -- a1 is the retail extinguishTorchAndRelease
// UPGRADED: mods -- SCRLeoTorch0_Disp is hookable
inline void SCRLeoTorch0_Disp(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoTorch0_Disp, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::extinguishTorchAndRelease));
}

// Exact port of SCRLeoTorch1_Disp (RETAIL GAMECORE 0x40162268)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B658 -- a1 is the retail extinguishTorch1AndRelease
// UPGRADED: mods -- SCRLeoTorch1_Disp is hookable
inline void SCRLeoTorch1_Disp(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoTorch1_Disp, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::extinguishTorch1AndRelease));
}

// Exact port of SCRLeoTorch2_Disp (RETAIL GAMECORE 0x40162288)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B678 -- a1 is the retail extinguishTorch2AndRelease
// UPGRADED: mods -- SCRLeoTorch2_Disp is hookable
inline void SCRLeoTorch2_Disp(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoTorch2_Disp, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::extinguishTorch2AndRelease));
}

// Exact port of SCRLeoTorch3_Disp (RETAIL GAMECORE 0x401622A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B698 -- a1 is the retail extinguishTorch3AndRelease
// UPGRADED: mods -- SCRLeoTorch3_Disp is hookable
inline void SCRLeoTorch3_Disp(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoTorch3_Disp, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::extinguishTorch3AndRelease));
}

// Exact port of SCRLeoFall (RETAIL GAMECORE 0x40162310)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B700 -- a1 is the retail nopCallback0 (`jr ra; nop`)
// UPGRADED: mods -- SCRLeoFall is hookable
inline void SCRLeoFall(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoFall, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopCallback0));
}

// Exact port of SCRLeoDamage (RETAIL GAMECORE 0x40162330)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B720 -- a1 is the retail nopCallback1 (`jr ra; nop`)
// UPGRADED: mods -- SCRLeoDamage is hookable
inline void SCRLeoDamage(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoDamage, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopCallback1));
}

// Exact port of SCRLeoDashAttackEnd (RETAIL GAMECORE 0x40162350)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B740 -- a1 is the retail nopCallback2 (`jr ra; nop`)
// UPGRADED: mods -- SCRLeoDashAttackEnd is hookable
inline void SCRLeoDashAttackEnd(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoDashAttackEnd, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopCallback2));
}

// Exact port of SCRLeoDashAttack (RETAIL GAMECORE 0x40162370)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B760 -- a1 is the retail nopCallback3 (`jr ra; nop`)
// UPGRADED: mods -- SCRLeoDashAttack is hookable
inline void SCRLeoDashAttack(void* charaObj) {
    AOM_MOD_HOOK(SCRLeoDashAttack, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopCallback3));
}

// Exact port of SCRGuardSwordPickup (RETAIL GAMECORE 0x40154D38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F0A0 -- a1 is the retail initMotionCollisionWork
// UPGRADED: mods -- SCRGuardSwordPickup is hookable
inline void SCRGuardSwordPickup(void* charaObj) {
    AOM_MOD_HOOK(SCRGuardSwordPickup, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::initMotionCollisionWork));
}

// Exact port of SCRBossDebugDeath (RETAIL GAMECORE 0x401367C0)
// UPGRADED: mods -- SCRBossDebugDeath is hookable
inline void SCRBossDebugDeath(void* charaObj) {
    AOM_MOD_HOOK(SCRBossDebugDeath, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearObjectWorkAndCleanup));
}

// Exact port of SCRMammothBreaksWall (PREVIEW GAMECORE 0x401316B0)
// UPGRADED: mods -- SCRMammothBreaksWall is hookable
// a1 = 0x40131710 = startLwsMode3 (same file, :40).
inline void SCRMammothBreaksWall(void* charaObj) {
    AOM_MOD_HOOK(SCRMammothBreaksWall, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::startLwsMode3));
}

// Exact port of SCRBuddhaShoot (RETAIL GAMECORE 0x4013EFF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139748 -- the same body at the retail address
// UPGRADED: mods -- SCRBuddhaShoot is hookable
inline void SCRBuddhaShoot(void* charaObj) {
    AOM_MOD_HOOK(SCRBuddhaShoot, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::calcDirectionToCamera));
}

// Exact port of SCRPoseidonShoot (RETAIL GAMECORE 0x40192E80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186670 -- a1 is the retail computeRotatedPlayerOffset
// UPGRADED: mods -- SCRPoseidonShoot is hookable
inline void SCRPoseidonShoot(void* charaObj) {
    AOM_MOD_HOOK(SCRPoseidonShoot, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::computeRotatedPlayerOffset));
}

// Exact port of SCRTortoiseShoot (PREVIEW GAMECORE 0x401B2860)
// UPGRADED: mods -- SCRTortoiseShoot is hookable
inline void SCRTortoiseShoot(void* charaObj) {
    AOM_MOD_HOOK(SCRTortoiseShoot, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::triggerAIStateFromPositionPtr));
}

// Exact port of SCRTortoisePulseCharge (PREVIEW GAMECORE 0x401B2880)
// UPGRADED: mods -- SCRTortoisePulseCharge is hookable
inline void SCRTortoisePulseCharge(void* charaObj) {
    AOM_MOD_HOOK(SCRTortoisePulseCharge, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setupLWSTargetParent));
}

// Exact port of SCRTortoisePulseChargeStop (PREVIEW GAMECORE 0x401B28A0)
// UPGRADED: mods -- SCRTortoisePulseChargeStop is hookable
inline void SCRTortoisePulseChargeStop(void* charaObj) {
    AOM_MOD_HOOK(SCRTortoisePulseChargeStop, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteTortoiseChargeLws));
}

// Exact port of SCRKnightBossPartsDelete (RETAIL GAMECORE 0x401618C0)
// UPGRADED: mods -- SCRKnightBossPartsDelete is hookable
// a1 is breakKnightArmAndNeckParts (script/lws_mode_start.h); preview has no twin.
inline void SCRKnightBossPartsDelete(void* charaObj) {
    AOM_MOD_HOOK(SCRKnightBossPartsDelete, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::breakKnightArmAndNeckParts));
}

//       UNRECOVERABLE: which C++ parameter POSITION each value occupies is undecidable -- a0/a1
//       come from the GPR pool and f12..f15 from the independent FP pool, so
//       (v0,v1,v2,v3,dest,src) and (dest,src,v0,v1,v2,v3) compile to byte-identical PS2 code.
//       The survivor's order is the choice, tie-broken by its existing call sites.

}  // namespace gamecore
