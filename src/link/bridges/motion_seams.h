#include "../../manager/animation/gaze_ik.h"  // initGazeIKWork
#include <cstdint>
#include "../../debug/harness/chara_hide_notes.h"
#include "../../kernel/platform/coop_view_backend.h"  // co-op: whose view this frame draws
#include "../../kernel/platform/coop_horse_backend.h"  // co-op: riderSlot
namespace manager {
inline int32_t getSizeGazeIKWork();
}  // namespace manager
namespace gamecore {
inline int getPinAttackIKWorkSize(int objPtr);
inline uint32_t getSizeAimIKWork();
inline uint32_t getSizeAttackIKWork();
inline uint32_t getSizeBeardIKWork();
inline uint32_t getSizeTailIKWork();
inline void initPinAttackIKWork(uint64_t charaObj, uint64_t initParam, uint32_t* ikNodes);
inline void initAimIKWork(uint64_t, uint64_t, uint8_t* ikWork);
inline void initAttackWaistIKWork(uint64_t, uint64_t, uint8_t* ikWork);
inline void initBeardIKWork(uint64_t, uint64_t, uint8_t* ikWork);
inline void initBuriesIKWork(uint64_t, uint64_t initParam, uint32_t* ikWork);
inline void initTailIKWork(uint64_t, uint64_t, int32_t ikWork);
}  // namespace gamecore
inline int32_t getSizeBuriesIKWork(int32_t objPtr);
extern "C" std::int32_t aomcc_chara_execWorkModuleGetSize(std::uint32_t ps2CodeWord, std::int32_t params) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::getSizeGazeIKWork:  // getSizeGazeIKWork
        return ::manager::getSizeGazeIKWork();
    case fn::gamecore::getPinAttackIKWorkSize:
        return ::gamecore::getPinAttackIKWorkSize(params);
    case fn::gamecore::getSizeAimIKWork:
        return static_cast<std::int32_t>(::gamecore::getSizeAimIKWork());
    case fn::gamecore::getSizeAttackIKWork:
        return static_cast<std::int32_t>(::gamecore::getSizeAttackIKWork());
    case fn::gamecore::getSizeBeardIKWork:
        return static_cast<std::int32_t>(::gamecore::getSizeBeardIKWork());
    case fn::gamecore::getSizeBuriesIKWork:
        return ::getSizeBuriesIKWork(params);
    case fn::gamecore::getSizeTailIKWork:
        return static_cast<std::int32_t>(::gamecore::getSizeTailIKWork());
    default:
        ::kernel::name_registry::missingFunction("character work-module size", ps2CodeWord, "(params=0x%08x)",
                                                 static_cast<unsigned>(params));
        return 0;
    }
}
extern "C" void aomcc_chara_execWorkModuleInit(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t params,
                                               std::int32_t work) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::initGazeIKWork:  // initGazeIKWork: touches only a2
        ::manager::initGazeIKWork(
            obj, params,
            reinterpret_cast<::manager::GazeIKWork*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initPinAttackIKWork:
        ::gamecore::initPinAttackIKWork(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initAimIKWork:
        ::gamecore::initAimIKWork(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)),
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initAttackWaistIKWork:
        ::gamecore::initAttackWaistIKWork(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)),
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initBeardIKWork:
        ::gamecore::initBeardIKWork(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)),
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initBuriesIKWork:
        ::gamecore::initBuriesIKWork(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(work))));
        return;
    case fn::gamecore::initTailIKWork:
        ::gamecore::initTailIKWork(static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
                                   static_cast<std::uint64_t>(static_cast<std::uint32_t>(params)), work);
        return;
    default:
        ::kernel::name_registry::missingFunction("character work-module init", ps2CodeWord,
                                                 "(obj=0x%08x params=0x%08x)", static_cast<unsigned>(obj),
                                                 static_cast<unsigned>(params));
        return;
    }
}

namespace gamecore {
inline void nico_horseBodyExpression(std::int32_t obj);
}
namespace gamecore {
inline void nico_kameBodyExpression(void* obj);
}
namespace gamecore {
inline void nico_leoBodyExpression(std::int32_t obj);
}
namespace gamecore {
inline void nico_kirinBodyExpression(std::int32_t obj);
}
extern "C" void aomcc_rootfit_execHandler(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::nico_horseBodyExpression:
        ::gamecore::nico_horseBodyExpression(obj);
        return;
    case fn::gamecore::nico_kameBodyExpression:
        ::gamecore::nico_kameBodyExpression(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::nico_leoBodyExpression:
        ::gamecore::nico_leoBodyExpression(obj);
        return;
    case fn::gamecore::nico_kirinBodyExpression:
        ::gamecore::nico_kirinBodyExpression(obj);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("root-fitting handler", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(obj));
}

namespace gamecore {
inline int32_t horseHydeObjectCallback(int32_t obj, int32_t hide);
inline int32_t nico_hydePlayerByNearClip(void* playerObj, void* hide);
inline bool aom_coopSecondPlayerNearClipHide(std::int32_t obj, std::int32_t hide);  // coop_second_pair.h
}  // namespace gamecore
// The character class +0xCC0 hide callback DispDispObjGroupModel calls with (obj, hide).
extern "C" void aomcc_charaHideCallback(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t hide) {
    namespace fn = ::kernel::name_registry::fn;
#if AOM_DEBUG_TOOLS
    ::aom::dbg::noteCharaHide(obj, hide);
#endif
    // Co-op split: the verdict is the drawn view's, and it sets bits that the player's weapons and the
    // owner's other view read, so a player's or horse's callback runs only in its owner's view.
    // A ridden horse's owner here is its rider.
    // With full split the other half's pass (otherView) leaves them too, so they change on the frames they change
    // with alternate halves.
    if (::kernel::platform::coopOn() && ::kernel::platform::coop::view().split &&
        (::kernel::platform::coop::view().otherView ||
         (::kernel::platform::coop::riderSlot(static_cast<std::uint32_t>(obj)) >= 0
              ? ::kernel::platform::coop::riderSlot(static_cast<std::uint32_t>(obj))
              : ::kernel::platform::coop::playerOfObject(static_cast<std::uint32_t>(obj))) !=
             ::kernel::platform::coop::viewPlayer())) {
        const int f = ::kernel::name_registry::functionOf(ps2CodeWord);
        if (f == fn::gamecore::horseHydeObjectCallback || f == fn::gamecore::nico_hydePlayerByNearClip)
            return;
    }
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::horseHydeObjectCallback:
        ::gamecore::horseHydeObjectCallback(obj, hide);
        return;
    case fn::gamecore::nico_hydePlayerByNearClip:
        if (::gamecore::aom_coopSecondPlayerNearClipHide(obj, hide))
            return;
        ::gamecore::nico_hydePlayerByNearClip(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hide))));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("character hide callback", ps2CodeWord, "(obj=0x%08x hide=%d)",
                                             static_cast<unsigned>(obj), static_cast<int>(hide));
}

namespace gamecore {
inline void SCRPlayerCallHorse(void* obj);
}
namespace manager {
inline void FinishCharacterObjAllAdditionMotion(int32_t charObj);
}
namespace gamecore {
inline void SCRPlayerCallHorseEnd(void* selfObj);
}
namespace manager {
inline void SetCharacterObjMotionJumpSpeedLimit(int32_t, int32_t limit);
}
namespace manager {
inline void applyMotionJumpSpeedLimitHook(int32_t obj, uint32_t refWord);
}
namespace gamecore {
inline void SCRWeaponReload(void* charaObj);
}
namespace gamecore {
inline void SCRDirectionalArrowEnd(void* charaObj);
}
namespace gamecore {
inline void SCRDirectionalArrowBegin(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerCombatMode(void* charaObj);
}
namespace gamecore {
inline void SCRArrowStart(void* charaObj);
}
namespace gamecore {
inline void SCRArrowContinue(void* charaObj);
}
namespace gamecore {
inline void SCRArrowLoopStart(void* charaObj);
}
namespace gamecore {
inline void SCRArrowLoopEnd(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerNonCombatMode(void* charaObj);
}
namespace gamecore {
inline void SCRPowerReset(void* selfObj);
}
namespace gamecore {
inline void SCRPlayerReset(std::uint32_t obj);
}
namespace gamecore {
inline void nico_deletePlayerParachute(uint64_t playerObj);
}
namespace gamecore {
inline void nico_SendPlayerBoundDamageMail(uint32_t playerObj);
}
namespace manager {
inline void SetMotionMinimumSpeed(int32_t charObj);
}
namespace manager {
inline void SetMotionMaximumSpeed(int32_t charObj);
}
namespace manager {
inline void ContinueMotionCurrentSpeed(int32_t charObj);
}
namespace gamecore {
inline void nico_setPlayerHorseBridle(int playerObj);
}
namespace gamecore {
inline void nico_ChangePlayerHorseRidingControlWithVCol(uint64_t playerObj);
}
namespace gamecore {
inline void nico_ChangePlayerHorseRidingControlWithHCol(uint64_t playerObj);
}
namespace gamecore {
inline void SCRHorseKick(void* selfObj);
}
namespace gamecore {
inline void nico_ResetPlayerHorseRidingControl(std::uint64_t obj);
}
namespace gamecore {
inline void nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed(std::int32_t obj);
}
namespace manager {
inline void DisableCharacterObjAddParentVelocity(uint8_t* obj);
}
namespace manager {
inline void EnableCharacterObjAddParentVelocity(uint8_t* obj);
}
namespace gamecore {
inline void nico_SendPlayerFallDownDamageMail(uint32_t playerObj);
}
namespace gamecore {
inline void SetPlayerDangerEdgePoint(std::int32_t playerObj);
}
namespace gamecore {
inline void SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot(void* obj);
inline void nico_setPlayerEdgePoint(uint8_t* playerObj);
inline void nico_setPlayerGripPoint(void* playerObj);
inline void SetPlayerDangerEdgeOtherSidePlanePoint(void* obj);  // gamecore/player/player_danger_edge.h
inline void SCRResetCharacterObj4DDynamicsInfo(void* selfObj);  // gamecore/script/scr_chara_cmds.h
inline void SCRKnightBossPartsDelete(void* charaObj);           // gamecore/script/scr_func/boss_motion_shift_cmds.h
}
namespace manager {
inline void ResetCharacterObjGeoDynamics(int32_t obj);
inline void
charrootdyn_resetRootDynamicsWithLowerCollisionForXZ(int32_t arg);  // manager/debug/debug_parent_char_col_attr.h
}
namespace gamecore {
inline void nico_SendSuicideMail(uint32_t charaObj);
}
namespace gamecore {
inline void SCRSetScriptKeyToWallObject(int scriptCtxArg, void* refSlot);
}
namespace gamecore {
inline void mc_save_scr_begin(uintptr_t saverObj);
}
namespace gamecore {
inline void nico_StabCharacterRootRotationToXZ(std::int32_t obj);
}
namespace gamecore {
inline void nico_deleteMyself(void* selfObj);
}
namespace gamecore {
inline void nico_SendAttackMailToVCol(void* charaObj);
}
namespace gamecore {
inline void time_attack_begin();
inline void time_attack_search(int32_t obj);
}
namespace gamecore {
inline void SCRBossDebugDeath(void* charaObj);
}
namespace gamecore {
inline void SCRMammothBreaksWall(void* charaObj);
}
namespace gamecore {
inline void SCRBuddhaShoot(void* charaObj);
}
namespace gamecore {
inline void SCRSetMyOwnGameFlag(uint64_t obj);
}
namespace gamecore {
inline void SCRGuardSwordPickup(void* charaObj);
}
namespace gamecore {
inline void SCRGuardArrowShoot(void* charaObj);
}
inline void SCRKirinFallRockEnd(void* charaObj);
namespace gamecore {
inline void SCRKnightBossPartsBroken(void* charaObj);
}
namespace gamecore {
inline void SCRLeoTorch0_Disp(void* charaObj);
}
namespace gamecore {
inline void SCRLeoTorch1_Disp(void* charaObj);
}
namespace gamecore {
inline void SCRLeoTorch2_Disp(void* charaObj);
}
namespace gamecore {
inline void SCRLeoTorch3_Disp(void* charaObj);
}
inline void SCRLeoArmorBroken(void* selfObj);
inline void nico_mammothArmRightTexEnd();
inline void nico_mammothArmRightTexStart();
inline void nico_mammothArmLeftTexEnd();
inline void nico_mammothArmLeftTexStart();
inline void nico_mammothLegRightTexEnd();
inline void nico_mammothLegRightTexStart();
inline void nico_mammothLegLeftTexEnd();
inline void nico_mammothLegLeftTexStart();
inline void nico_mammothAllTexEnd();
namespace gamecore {
inline void SCRMinotourCSetFallWeaponFlag(void* selfObj);
inline void SCRCanossaWallBreakEnd(void* selfObj);
inline void SCRCanossaWallDelete(void* selfObj);
inline void SCRMinoCSetAddFlag(void* selfObj);
inline void SCRMinoCResetAddFlag(void* obj);
inline void SCRMinotourCResetWeaponCameraFlag(void* selfObj);
}
namespace gamecore {
inline void nico_createPlayerParachute(std::int32_t param1);
}
namespace gamecore {
inline void nico_resetPlayerHorseBridle(std::int32_t obj);
}
namespace gamecore {
inline void SCRPlayerPickUp(void* scriptObj);
}
namespace gamecore {
inline void SCRFoodTakeBegin(void* charaObj);
}
namespace gamecore {
inline void SCRFoodTakeEnd(void* charaObj);
}
namespace gamecore {
inline void SCRItemTakeBegin(void* charaObj);
}
namespace gamecore {
inline void SCRItemTakeEnd(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerBeginAccumulateAttack(std::uint32_t obj);
}
namespace gamecore {
inline void SCRHarpoonStart(void* charaObj);
}
namespace gamecore {
inline void SCRHarpoonContinue(void* charaObj);
}
namespace gamecore {
inline void SCRHarpoonLoopStart(void* charaObj);
}
namespace gamecore {
inline void SCRHarpoonLoopEnd(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerSendDamageLater(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerSendDiveDamageLater(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerSowrdHitSound(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerSowrdHitSoundMiddle(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerSowrdHitSoundLarge(void* charaObj);
}
namespace gamecore {
inline void SCRPlayerFullPower(void* charaObj);
}
namespace gamecore {}
namespace gamecore {}
namespace gamecore {
inline void SCRPlayerTorchThrow(void* charaObj);
}
namespace gamecore {
inline void nico_ChangePlayerHorseRidingControlWithParentObj(uint64_t playerObj);
}
namespace gamecore {
inline void nico_ForceChangePlayerHorseRidingControl(uint64_t playerObj);
}
namespace gamecore {
inline void SetPlayerHellDangerPoint(void* obj);
}
namespace gamecore {
inline void nico_playerRootReverseByZRot(int32_t obj);
}
namespace gamecore {
inline void SCRPoseidonShoot(void* charaObj);
}
namespace gamecore {}
namespace gamecore {}
namespace gamecore {
inline void bossDemoPlayerBreakDownAccept();
}
namespace gamecore {
inline void bossDemoPlayerBreakDownEnd();
}
namespace gamecore {
inline void GexCutTail(std::uintptr_t obj);
}
namespace gamecore {
inline void gextailStopColProc(void* charaObj);
inline void gexStopColProc(void* charaObj);  // ai/ai_util/gex_collision_proc.h
inline void gextailUpdateQuat(void* obj);    // ai/ai_util/gex_collision_proc.h
}
inline void nico_snakeBellyFrontTexEnd();
inline void nico_snakeBellyFrontTexStart();
inline void nico_snakeBellyCenterTexEnd();
inline void nico_snakeBellyCenterTexStart();
inline void nico_snakeBellyBackTexEnd();
inline void nico_snakeBellyBackTexStart();
inline void nico_snakeAllTexEnd();
namespace gamecore {
inline void SCRTortoiseShoot(void* charaObj);
}
namespace gamecore {
inline void SCRTortoisePulseCharge(void* charaObj);
}
namespace gamecore {
inline void SCRTortoisePulseChargeStop(void* charaObj);
}
namespace gamecore {}
inline void SCRYamori2BeginStand(void* scriptCtx);
inline void SCRYamori2StartMogaki(void* scriptCtx);
inline void nico_yamoriArmRightTexEnd();
inline void nico_yamoriArmRightTexStart();
inline void nico_yamoriArmLeftTexEnd();
inline void nico_yamoriArmLeftTexStart();
inline void nico_yamoriLegRightTexEnd();
inline void nico_yamoriLegRightTexStart();
inline void nico_yamoriLegLeftTexEnd();
inline void nico_yamoriLegLeftTexStart();
namespace manager {
inline void SetInertiaRotInterpMode(uint8_t* obj);
}
namespace manager {}
namespace gamecore {
inline void SCRMinotourCFallWeapon(void* selfObj);
}
inline void nico_yamoriAllTexEnd();
inline uint64_t SCRJumpNearestDeadGeometry(void* selfObj);
namespace manager {
inline void charrootdyn_parentHColGp(std::int32_t obj);
}
namespace gamecore {
inline void SCRPlayerSendDamage(void* charaObj);
inline void SCRPlayerSendDeathDamageLater(void* charaObj);
inline void SCRWeaponSword(void* charaObj);
inline void SCRWeaponHand(void* charaObj);
inline void SCRPlayerSowrdDeathHitSound(void* charaObj);
inline void SCRPlayerSowrdDiveHitSound(void* charaObj);
inline void SCRPlayerFullPowerAndHp(void* charaObj);
inline void SCRItemTakeDelete(void* charaObj);
}  // namespace gamecore
inline void SCRYamoriBReadyToBreeze2(void* param1);
inline void SCRYamoriBPulseCharge(void* charaObj);
inline void SCRYamoriBPulseStop(void* charaObj);
inline uint64_t SCRJumpNearestPointUsingDeadGeometry(void* selfObj);  // gamecore/script/scr_jump_dead_geometry.h
inline void nico_yamoriAllTexStart();                                 // gamecore/boss/yamori.h
namespace gamecore {  // player/player_demo_cloth_collision.h, boss/evis.h
inline void nico_setPlayerDemoAdditionClothCollisionFloorTable1();
inline void nico_setPlayerDemoAdditionClothCollisionFloorTable();
inline void nico_setPlayerDemoAdditionClothCollisionRightArm(int collisionObj);
inline void nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep(int collisionObj);
inline void nico_setPlayerDemoAdditionClothCollisionRightHandAndSword(int collisionObj);
inline void nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor();
inline void nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor(uint32_t param);
inline void nico_setPlayerDemoAdditionClothCollisionRightHand(int posArg);
inline void nico_setPlayerDemoAdditionClothCollisionRightHandY(uint32_t param);
inline void nico_setPlayerDemoAdditionClothCollisionHand(int posArg);
inline void nico_setPlayerDemoAdditionClothCollisionLeftHandY(uint32_t param);
inline void nico_resetPlayerDemoAdditionClothCollision();
inline void nico_setPlayerDemoAdditionClothCollisionEvisFloor();
inline void nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor();
inline void nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2(int posArg);
}  // namespace gamecore
namespace gamecore {
inline void nico_poseidonToothFTexAnimStrat();  // boss/poseidon.h
inline void nico_poseidonToothFTexAnimEnd();
inline void nico_poseidonToothRTexAnimStrat();
inline void nico_poseidonToothRTexAnimEnd();
inline void nico_poseidonToothLTexAnimStrat();
inline void nico_poseidonToothLTexAnimEnd();
inline void nico_poseidonToothTexAnimInit();        // boss/poseidon_tooth_tex_anim.h
inline void nico_eelHigeTexEnd();                   // boss/eel.h
inline void SCRFallRockSub(void* selfObj);          // boss/fall_rock_end_cmds.h
inline void SCRFallRockDelete(void* charaObj);      // demo/demo_common.h
inline void SCRPlayerPauseDisable(void* charaObj);  // script/scr_func/player_motion_shift_cmds.h
inline void SCRPlayerPauseEnable(void* charaObj);
inline void SCRGuardSwordPickupEnd(int32_t obj);  // nico/guard_start.h
}  // namespace gamecore
inline void nico_eelAllTexEnd();                    // gamecore/boss/eel.h
inline void SCRYamoriBReadyToBreeze(void* param1);  // gamecore/boss/yamori.h
namespace manager {
inline void SetCharacterObjForceNoExpressionInterp(int32_t charObj);
inline void charrootdyn_exchangeEdgePointOtherSideSurface(int32_t obj);
}  // namespace manager
extern "C" bool aomcc_motion_execCallbackTail(std::uint32_t ps2CodeWord, std::uint64_t a0);  // end of file
extern "C" void aomcc_motion_execCallback(std::uint32_t ps2CodeWord, std::uint64_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::SCRPlayerCallHorse:
        ::gamecore::SCRPlayerCallHorse(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::FinishCharacterObjAllAdditionMotion:
        ::manager::FinishCharacterObjAllAdditionMotion(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::SCRPlayerCallHorseEnd:
        ::gamecore::SCRPlayerCallHorseEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::SetCharacterObjMotionJumpSpeedLimit:  // descriptor[8]; a1 = descriptor[9], the stored limit
        ::manager::SetCharacterObjMotionJumpSpeedLimit(static_cast<std::int32_t>(a0), a1);
        return;
    case fn::manager::applyMotionJumpSpeedLimitHook:  // the 0x403105B4 hook; a1 = the +0x5B8 word
        ::manager::applyMotionJumpSpeedLimitHook(static_cast<std::int32_t>(a0), static_cast<std::uint32_t>(a1));
        return;
    case fn::gamecore::SCRWeaponReload:
        ::gamecore::SCRWeaponReload(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRDirectionalArrowEnd:
        ::gamecore::SCRDirectionalArrowEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRDirectionalArrowBegin:
        ::gamecore::SCRDirectionalArrowBegin(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRArrowStart:
        ::gamecore::SCRArrowStart(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRArrowContinue:
        ::gamecore::SCRArrowContinue(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRArrowLoopStart:
        ::gamecore::SCRArrowLoopStart(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRArrowLoopEnd:
        ::gamecore::SCRArrowLoopEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerCombatMode:
        ::gamecore::SCRPlayerCombatMode(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerNonCombatMode:
        ::gamecore::SCRPlayerNonCombatMode(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPowerReset:
        ::gamecore::SCRPowerReset(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::SetMotionMinimumSpeed:  // SetMotionMinimumSpeed(obj)
        ::manager::SetMotionMinimumSpeed(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::SCRPlayerReset:  // SCRPlayerReset, `jr ra; nop`
        ::gamecore::SCRPlayerReset(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::nico_deletePlayerParachute:  // nico_deletePlayerParachute(obj)
        ::gamecore::nico_deletePlayerParachute(static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_SendPlayerBoundDamageMail:  // PHMotionKindPLAYER+0xA8; reads a0 only
        ::gamecore::nico_SendPlayerBoundDamageMail(static_cast<std::uint32_t>(a0));
        return;
    case fn::manager::SetMotionMaximumSpeed:  // SetMotionMaximumSpeed(obj)
        ::manager::SetMotionMaximumSpeed(static_cast<std::int32_t>(a0));
        return;
    case fn::manager::ContinueMotionCurrentSpeed:  // ContinueMotionCurrentSpeed(obj)
        ::manager::ContinueMotionCurrentSpeed(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerHorseBridle:  // nico_setPlayerHorseBridle(obj)
        ::gamecore::nico_setPlayerHorseBridle(static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerHorseBridleDoubleShort:  // 0x401721D8 (obj)
        ::gamecore::nico_setPlayerHorseBridleDoubleShort(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerHorseBridleLeftLong:  // 0x40172248 (obj)
        ::gamecore::nico_setPlayerHorseBridleLeftLong(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerHorseBridleRightLong:  // 0x401722B8 (obj)
        ::gamecore::nico_setPlayerHorseBridleRightLong(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerHorseBridleDoubleLong:  // 0x40172328 (obj)
        ::gamecore::nico_setPlayerHorseBridleDoubleLong(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_ChangePlayerHorseRidingControlWithVCol:  // nico_ChangePlayerHorseRidingControlWithVCol(obj)
        ::gamecore::nico_ChangePlayerHorseRidingControlWithVCol(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_ChangePlayerHorseRidingControlWithHCol:  // nico_ChangePlayerHorseRidingControlWithHCol(obj)
        ::gamecore::nico_ChangePlayerHorseRidingControlWithHCol(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::SCRHorseKick:  // SCRHorseKick(obj)
        ::gamecore::SCRHorseKick(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_ResetPlayerHorseRidingControl:  // nico_ResetPlayerHorseRidingControl(obj)
        ::gamecore::nico_ResetPlayerHorseRidingControl(static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::
        nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed:  // nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed(obj)
        ::gamecore::nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed(static_cast<std::int32_t>(a0));
        return;
    case fn::manager::DisableCharacterObjAddParentVelocity:  // DisableCharacterObjAddParentVelocity(obj)
        ::manager::DisableCharacterObjAddParentVelocity(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::EnableCharacterObjAddParentVelocity:  // EnableCharacterObjAddParentVelocity(obj)
        ::manager::EnableCharacterObjAddParentVelocity(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SetPlayerDangerEdgePoint:  // SetPlayerDangerEdgePoint(obj)
        ::gamecore::SetPlayerDangerEdgePoint(static_cast<std::int32_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::
        SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot:  // SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot(obj)
        ::gamecore::SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_setPlayerEdgePoint:  // nico_setPlayerEdgePoint(obj)
        ::gamecore::nico_setPlayerEdgePoint(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_setPlayerGripPoint:  // nico_setPlayerGripPoint(obj)
        ::gamecore::nico_setPlayerGripPoint(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::ResetCharacterObjGeoDynamics:  // ResetCharacterObjGeoDynamics(obj)
        ::manager::ResetCharacterObjGeoDynamics(static_cast<std::int32_t>(a0));
        return;
    case fn::manager::charrootdyn_resetRootDynamicsWithLowerCollisionForXZ:  // a0
        ::manager::charrootdyn_resetRootDynamicsWithLowerCollisionForXZ(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_SendPlayerFallDownDamageMail:  // nico_SendPlayerFallDownDamageMail(obj)
        ::gamecore::nico_SendPlayerFallDownDamageMail(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::nico_SendSuicideMail:  // nico_SendSuicideMail(obj)
        ::gamecore::nico_SendSuicideMail(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::SCRSetScriptKeyToWallObject:  // SCRSetScriptKeyToWallObject(obj, a1 = descriptor ref slot)
        ::gamecore::SCRSetScriptKeyToWallObject(
            static_cast<int>(static_cast<std::uint32_t>(a0)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))));
        return;
    case fn::gamecore::nico_StabCharacterRootRotationToXZ:  // nico_StabCharacterRootRotationToXZ(obj)
        ::gamecore::nico_StabCharacterRootRotationToXZ(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::mc_save_scr_begin:  // mc_save_scr_begin(check character)
        ::gamecore::mc_save_scr_begin(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_deleteMyself:
        ::gamecore::nico_deleteMyself(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_SendAttackMailToVCol:
        ::gamecore::nico_SendAttackMailToVCol(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::time_attack_begin:
        ::gamecore::time_attack_begin();
        return;
    case fn::gamecore::time_attack_search:
        ::gamecore::time_attack_search(static_cast<int32_t>(a0));
        return;
    case fn::gamecore::SCRBossDebugDeath:
        ::gamecore::SCRBossDebugDeath(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRMammothBreaksWall:
        ::gamecore::SCRMammothBreaksWall(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRBuddhaShoot:
        ::gamecore::SCRBuddhaShoot(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRSetMyOwnGameFlag:
        ::gamecore::SCRSetMyOwnGameFlag(static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::SCRGuardSwordPickup:
        ::gamecore::SCRGuardSwordPickup(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRGuardArrowShoot:
        ::gamecore::SCRGuardArrowShoot(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRKirinFallRockEnd:
        ::SCRKirinFallRockEnd(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRKnightBossPartsBroken:
        ::gamecore::SCRKnightBossPartsBroken(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRLeoTorch0_Disp:
        ::gamecore::SCRLeoTorch0_Disp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRLeoTorch1_Disp:
        ::gamecore::SCRLeoTorch1_Disp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRLeoTorch2_Disp:
        ::gamecore::SCRLeoTorch2_Disp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRLeoTorch3_Disp:
        ::gamecore::SCRLeoTorch3_Disp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRLeoArmorBroken:
        ::SCRLeoArmorBroken(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_mammothArmRightTexEnd:
        ::nico_mammothArmRightTexEnd();
        return;
    case fn::gamecore::nico_mammothArmRightTexStart:
        ::nico_mammothArmRightTexStart();
        return;
    case fn::gamecore::nico_mammothArmLeftTexEnd:
        ::nico_mammothArmLeftTexEnd();
        return;
    case fn::gamecore::nico_mammothArmLeftTexStart:
        ::nico_mammothArmLeftTexStart();
        return;
    case fn::gamecore::nico_mammothLegRightTexEnd:
        ::nico_mammothLegRightTexEnd();
        return;
    case fn::gamecore::nico_mammothLegRightTexStart:
        ::nico_mammothLegRightTexStart();
        return;
    case fn::gamecore::nico_mammothLegLeftTexEnd:
        ::nico_mammothLegLeftTexEnd();
        return;
    case fn::gamecore::nico_mammothLegLeftTexStart:
        ::nico_mammothLegLeftTexStart();
        return;
    case fn::gamecore::nico_mammothAllTexEnd:
        ::nico_mammothAllTexEnd();
        return;
    case fn::gamecore::SCRMinotourCSetFallWeaponFlag:
        ::gamecore::SCRMinotourCSetFallWeaponFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRCanossaWallBreakEnd:
        ::gamecore::SCRCanossaWallBreakEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRCanossaWallDelete:
        ::gamecore::SCRCanossaWallDelete(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRMinoCSetAddFlag:
        ::gamecore::SCRMinoCSetAddFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRMinoCResetAddFlag:
        ::gamecore::SCRMinoCResetAddFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRMinotourCResetWeaponCameraFlag:
        ::gamecore::SCRMinotourCResetWeaponCameraFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_createPlayerParachute:
        ::gamecore::nico_createPlayerParachute(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::nico_resetPlayerHorseBridle:
        ::gamecore::nico_resetPlayerHorseBridle(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::SCRPlayerPickUp:
        ::gamecore::SCRPlayerPickUp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRFoodTakeBegin:
        ::gamecore::SCRFoodTakeBegin(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRFoodTakeEnd:
        ::gamecore::SCRFoodTakeEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRItemTakeBegin:
        ::gamecore::SCRItemTakeBegin(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRItemTakeEnd:
        ::gamecore::SCRItemTakeEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerBeginAccumulateAttack:
        ::gamecore::SCRPlayerBeginAccumulateAttack(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::SCRHarpoonStart:
        ::gamecore::SCRHarpoonStart(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRHarpoonContinue:
        ::gamecore::SCRHarpoonContinue(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRHarpoonLoopStart:
        ::gamecore::SCRHarpoonLoopStart(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRHarpoonLoopEnd:
        ::gamecore::SCRHarpoonLoopEnd(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSendDamageLater:
        ::gamecore::SCRPlayerSendDamageLater(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSendDiveDamageLater:
        ::gamecore::SCRPlayerSendDiveDamageLater(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSowrdHitSound:
        ::gamecore::SCRPlayerSowrdHitSound(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSowrdHitSoundMiddle:
        ::gamecore::SCRPlayerSowrdHitSoundMiddle(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSowrdHitSoundLarge:
        ::gamecore::SCRPlayerSowrdHitSoundLarge(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerFullPower:
        ::gamecore::SCRPlayerFullPower(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerTorchThrow:
        ::gamecore::SCRPlayerTorchThrow(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_ChangePlayerHorseRidingControlWithParentObj:
        ::gamecore::nico_ChangePlayerHorseRidingControlWithParentObj(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_ForceChangePlayerHorseRidingControl:
        ::gamecore::nico_ForceChangePlayerHorseRidingControl(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::SetPlayerHellDangerPoint:
        ::gamecore::SetPlayerHellDangerPoint(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_playerRootReverseByZRot:
        ::gamecore::nico_playerRootReverseByZRot(static_cast<int32_t>(a0));
        return;
    case fn::gamecore::SCRPoseidonShoot:
        ::gamecore::SCRPoseidonShoot(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::bossDemoPlayerBreakDownAccept:
        ::gamecore::bossDemoPlayerBreakDownAccept();
        return;
    case fn::gamecore::bossDemoPlayerBreakDownEnd:
        ::gamecore::bossDemoPlayerBreakDownEnd();
        return;
    case fn::gamecore::GexCutTail:
        ::gamecore::GexCutTail(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::gextailStopColProc:
        ::gamecore::gextailStopColProc(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::gexStopColProc:  // MotionOrientSMALL_KAME +0x14
        ::gamecore::gexStopColProc(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::gextailUpdateQuat:  // MotionOrientGEX_TAIL(_AURA) +0x14
        ::gamecore::gextailUpdateQuat(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_snakeBellyFrontTexEnd:
        ::nico_snakeBellyFrontTexEnd();
        return;
    case fn::gamecore::nico_snakeBellyFrontTexStart:
        ::nico_snakeBellyFrontTexStart();
        return;
    case fn::gamecore::nico_snakeBellyCenterTexEnd:
        ::nico_snakeBellyCenterTexEnd();
        return;
    case fn::gamecore::nico_snakeBellyCenterTexStart:
        ::nico_snakeBellyCenterTexStart();
        return;
    case fn::gamecore::nico_snakeBellyBackTexEnd:
        ::nico_snakeBellyBackTexEnd();
        return;
    case fn::gamecore::nico_snakeBellyBackTexStart:
        ::nico_snakeBellyBackTexStart();
        return;
    case fn::gamecore::nico_snakeAllTexEnd:
        ::nico_snakeAllTexEnd();
        return;
    case fn::gamecore::SCRTortoiseShoot:
        ::gamecore::SCRTortoiseShoot(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRTortoisePulseCharge:
        ::gamecore::SCRTortoisePulseCharge(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRTortoisePulseChargeStop:
        ::gamecore::SCRTortoisePulseChargeStop(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRYamori2BeginStand:
        ::SCRYamori2BeginStand(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_yamoriArmRightTexEnd:
        ::nico_yamoriArmRightTexEnd();
        return;
    case fn::gamecore::nico_yamoriArmRightTexStart:
        ::nico_yamoriArmRightTexStart();
        return;
    case fn::gamecore::nico_yamoriArmLeftTexEnd:
        ::nico_yamoriArmLeftTexEnd();
        return;
    case fn::gamecore::nico_yamoriArmLeftTexStart:
        ::nico_yamoriArmLeftTexStart();
        return;
    case fn::gamecore::nico_yamoriLegRightTexEnd:
        ::nico_yamoriLegRightTexEnd();
        return;
    case fn::gamecore::nico_yamoriLegRightTexStart:
        ::nico_yamoriLegRightTexStart();
        return;
    case fn::gamecore::nico_yamoriLegLeftTexEnd:
        ::nico_yamoriLegLeftTexEnd();
        return;
    case fn::gamecore::nico_yamoriLegLeftTexStart:
        ::nico_yamoriLegLeftTexStart();
        return;
    case fn::manager::SetInertiaRotInterpMode:
        ::manager::SetInertiaRotInterpMode(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRMinotourCFallWeapon:
        ::gamecore::SCRMinotourCFallWeapon(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_yamoriAllTexEnd:
        ::nico_yamoriAllTexEnd();
        return;
    case fn::gamecore::SCRJumpNearestDeadGeometry:
        ::SCRJumpNearestDeadGeometry(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::charrootdyn_parentHColGp:
        ::manager::charrootdyn_parentHColGp(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::SCRPlayerSendDamage:
        ::gamecore::SCRPlayerSendDamage(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSendDeathDamageLater:
        ::gamecore::SCRPlayerSendDeathDamageLater(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRWeaponSword:
        ::gamecore::SCRWeaponSword(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRWeaponHand:
        ::gamecore::SCRWeaponHand(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSowrdDeathHitSound:
        ::gamecore::SCRPlayerSowrdDeathHitSound(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerFullPowerAndHp:
        ::gamecore::SCRPlayerFullPowerAndHp(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerSowrdDiveHitSound:
        ::gamecore::SCRPlayerSowrdDiveHitSound(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRItemTakeDelete:
        ::gamecore::SCRItemTakeDelete(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::nico_poseidonToothFTexAnimStrat:  // reads no argument
        ::gamecore::nico_poseidonToothFTexAnimStrat();
        return;
    case fn::gamecore::nico_poseidonToothFTexAnimEnd:  // reads no argument
        ::gamecore::nico_poseidonToothFTexAnimEnd();
        return;
    case fn::gamecore::nico_poseidonToothRTexAnimStrat:  // reads no argument
        ::gamecore::nico_poseidonToothRTexAnimStrat();
        return;
    case fn::gamecore::nico_poseidonToothRTexAnimEnd:  // reads no argument
        ::gamecore::nico_poseidonToothRTexAnimEnd();
        return;
    case fn::gamecore::nico_poseidonToothLTexAnimStrat:  // reads no argument
        ::gamecore::nico_poseidonToothLTexAnimStrat();
        return;
    case fn::gamecore::nico_poseidonToothLTexAnimEnd:  // reads no argument
        ::gamecore::nico_poseidonToothLTexAnimEnd();
        return;
    case fn::gamecore::nico_poseidonToothTexAnimInit:  // reads no argument
        ::gamecore::nico_poseidonToothTexAnimInit();
        return;
    case fn::gamecore::nico_eelHigeTexEnd:  // reads no argument
        ::gamecore::nico_eelHigeTexEnd();
        return;
    case fn::gamecore::nico_eelAllTexEnd:  // reads no argument
        ::nico_eelAllTexEnd();
        return;
    case fn::gamecore::SCRFallRockSub:  // a0
        ::gamecore::SCRFallRockSub(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRFallRockDelete:  // a0
        ::gamecore::SCRFallRockDelete(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerPauseDisable:  // a0
        ::gamecore::SCRPlayerPauseDisable(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRPlayerPauseEnable:  // a0
        ::gamecore::SCRPlayerPauseEnable(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRGuardSwordPickupEnd:  // a0
        ::gamecore::SCRGuardSwordPickupEnd(static_cast<std::int32_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::SCRYamoriBReadyToBreeze:  // a0
        ::SCRYamoriBReadyToBreeze(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::SetCharacterObjForceNoExpressionInterp:  // a0
        ::manager::SetCharacterObjForceNoExpressionInterp(static_cast<std::int32_t>(a0));
        return;
    case fn::manager::charrootdyn_exchangeEdgePointOtherSideSurface:  // a0
        ::manager::charrootdyn_exchangeEdgePointOtherSideSurface(static_cast<std::int32_t>(a0));
        return;
    case fn::gamecore::SCRYamoriBReadyToBreeze2:  // the registry pairs it with PREVIEW SCRYamori2StartMogaki
        ::SCRYamoriBReadyToBreeze2(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRYamoriBPulseCharge:
        ::SCRYamoriBPulseCharge(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRYamoriBPulseStop:
        ::SCRYamoriBPulseStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::SCRJumpNearestPointUsingDeadGeometry:  // a0
        ::SCRJumpNearestPointUsingDeadGeometry(reinterpret_cast<void*>(static_cast<std::uintptr_t>(a0)));
        return;
    case fn::gamecore::SCRKnightBossPartsDelete:  // a0
        ::gamecore::SCRKnightBossPartsDelete(reinterpret_cast<void*>(static_cast<std::uintptr_t>(a0)));
        return;
    case fn::gamecore::SCRResetCharacterObj4DDynamicsInfo:  // a0
        ::gamecore::SCRResetCharacterObj4DDynamicsInfo(reinterpret_cast<void*>(static_cast<std::uintptr_t>(a0)));
        return;
    case fn::gamecore::SetPlayerDangerEdgeOtherSidePlanePoint:  // a0
        ::gamecore::SetPlayerDangerEdgeOtherSidePlanePoint(reinterpret_cast<void*>(static_cast<std::uintptr_t>(a0)));
        return;
    case fn::gamecore::nico_yamoriAllTexStart:  // reads no argument
        ::nico_yamoriAllTexStart();
        return;
    // The demo-addition cloth setters; the ones with an argument store a0 (the character) in the arg cell.
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionFloorTable1:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionFloorTable1();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionFloorTable:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionFloorTable();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightArm:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightArm(static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep(
            static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandAndSword:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandAndSword(
            static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHand:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHand(static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandY:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionRightHandY(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionHand:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionHand(static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionLeftHandY:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionLeftHandY(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::nico_resetPlayerDemoAdditionClothCollision:
        ::gamecore::nico_resetPlayerDemoAdditionClothCollision();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionEvisFloor:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionEvisFloor();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor();
        return;
    case fn::gamecore::nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2:
        ::gamecore::nico_setPlayerDemoAdditionClothCollisionLastBattleEvisFloor2(
            static_cast<int>(static_cast<std::uint32_t>(a0)));
        return;
    default:
        if (aomcc_motion_execCallbackTail(ps2CodeWord, a0))
            return;
        break;
    }
    ::kernel::name_registry::missingFunction("motion-transition callback", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                             static_cast<unsigned>(a0), static_cast<unsigned>(a1));
}

inline void cleanupObjectResources(void* ctx);
namespace gamecore {
inline void wrapTailCall();
inline void resetAttackPower();
inline void beginPlayerHoistSwordState();
}
namespace gamecore {
inline void setupWeaponPlayerIfNeeded(std::int32_t param1);
inline void clearWeaponAndResolveRefs(std::int32_t param1);
}
namespace gamecore {
inline void beginWeaponSightMode(std::int32_t param1);
inline void manageWeaponLWSMode3(uint32_t targetObj);
}
namespace gamecore {
inline void manageWeaponLWSMode5(uint32_t targetObj);
inline void setupArrowLWSWithDirection(uint32_t targetObj);
}
namespace gamecore {
inline void setHorseForceKeyIfRiding(uint64_t obj);
}
inline void foodTakeBeginStashItem(void* ctx);
namespace gamecore {
inline void handleFruitTailReward(void* ctx);
}
namespace gamecore {
inline void poseidonTailCallWrapper(std::int32_t obj);
}
inline void calcDirectionToCamera(uint8_t* selfObj);
namespace gamecore {}
namespace gamecore {}
namespace gamecore {
inline void initMotionCollisionWork(std::uintptr_t charaObj);
}
namespace gamecore {}
namespace gamecore {
inline void extinguishTorchAndRelease();
}
namespace gamecore {
inline void extinguishTorch1AndRelease();
}
namespace gamecore {
inline void extinguishTorch2AndRelease();
}
namespace gamecore {
inline void extinguishTorch3AndRelease();
}
inline void setGameFlag78IfClear();
namespace gamecore {
inline void decrementCanossaWallCounter();
inline void setCanossaWallDeletedFlags();
inline void minoCRequestWeaponDrop(void* obj);
inline void minoCSetAddFlag(void*);
inline void minoCResetAddFlag(void*);
inline void minoCSetWeaponCollision(void* obj);
}  // namespace gamecore
namespace gamecore {
inline void setupWeaponLWSMode3Simple(std::int32_t param1);
}
namespace gamecore {
inline void setupArrowLWSSimple(std::int32_t param1);
}
namespace gamecore {
inline void clearLWSForPickupWeapon(std::int32_t param1);
}
namespace gamecore {
inline void getOmakeItemAndClearAIFields(void* obj);
}
namespace gamecore {
inline void updateCharaMotionPos(std::int32_t param1);
}
namespace gamecore {
inline void player_weapon_collision_busy_on(void* obj);
}
namespace gamecore {
inline void player_weapon_collision_busy_off(std::uint32_t obj);
}
namespace gamecore {
inline void testWeaponBoneCollision(std::int32_t param1);
}
namespace gamecore {
inline void testWeaponBoneCollisionMode5(std::int32_t param1);
}
namespace gamecore {
inline void dispatchByFieldType(void* obj);
inline void dispatchByFieldTypeMiddle(void* obj);
inline void dispatchByFieldTypeLarge(void* obj);
}
inline void playerFullPowerMotionShift();
inline void computeRotatedPlayerOffset(uint8_t* param);
inline void triggerAIStateFromPositionPtr(void* param);
inline void setupLWSTargetParent(uintptr_t selfObj);
inline void deleteTortoiseChargeLws(void* obj);
inline void chooseTargetPosition(uintptr_t charaObj);
namespace gamecore {
inline void quatToZAxisAndRender(uint8_t* obj);
}
namespace gamecore {
inline void clearObjectWorkAndCleanup(std::uint32_t obj);
inline void startLwsMode3();
inline void decrementKirinRockCount();
inline void computeQuatTangentForBlending(std::uint32_t obj);
inline void startPairedLWSResources(std::uint32_t obj);
inline void cleanupMotionIkWork(std::uint32_t obj);
}  // namespace gamecore
namespace gamecore {
inline void playerSendDamageShift(std::int32_t param1);
inline void playerFullPowerAndHpShift();
inline void playerSendDeathDamageLaterShift(std::int32_t param1);
inline void weaponSwordShift(std::int32_t obj);
inline void weaponHandShift(std::int32_t obj);
inline void swordDeathHitEffect(std::int32_t obj);
inline void swordDiveHitEffect(std::int32_t obj);
inline void itemTakeDeleteShift();
inline void itemTakeBeginShift(void* obj);
inline void fallRockDeleteCallback(void* charaObj);            // demo/demo_common.h
inline void decrementKameRockCountUnlessDemo();                // boss/tortoise.h
inline void guardSwordPickupEndCallback();                     // nico/guard_start.h
inline void breakKnightArmAndNeckParts();                      // script/lws_mode_start.h
inline void playerPauseDisableCallback();                      // player/player_clear_lws.h
inline void playerPauseEnableCallback();                       // player/player_clear_lws.h
inline void resetCharaObj4DDynamicsInfoThunk(void* charaObj);  // script/scr_chara_cmds.h
}  // namespace gamecore
inline void yamoriBReadyToBreeze2Shift(uintptr_t obj);
inline void yamoriBPulseChargeShift(uintptr_t obj);
inline void yamoriBPulseStopShift(uintptr_t obj);
extern "C" void aomcc_motionShift_exec(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::foodTakeBeginStashItem:  // SCRFoodTakeBegin's word
        ::foodTakeBeginStashItem(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::handleFruitTailReward:  // SCRFoodTakeEnd's word
        if (::kernel::platform::coopOn())
            std::fprintf(stderr, "[coop] food taken: obj 0x%08x as player %d\n", static_cast<unsigned>(obj),
                         ::kernel::platform::coop::activePlayer() + 1);
        ::gamecore::handleFruitTailReward(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::cleanupObjectResources:  // SCRWeaponReload's word
        ::cleanupObjectResources(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::wrapTailCall:  // SCRDirectionalArrowEnd's word; reads no argument
        ::gamecore::wrapTailCall();
        return;
    case fn::gamecore::beginPlayerHoistSwordState:  // SCRDirectionalArrowBegin's word; reads no argument
        if (::kernel::platform::coopOn())
            std::fprintf(stderr, "[coop-beam] hoist begin: obj 0x%08x as player %d\n", static_cast<unsigned>(obj),
                         ::kernel::platform::coop::activePlayer() + 1);
        ::gamecore::beginPlayerHoistSwordState();
        return;
    case fn::gamecore::setupWeaponPlayerIfNeeded:  // SCRPlayerCombatMode's word
        ::gamecore::setupWeaponPlayerIfNeeded(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::clearWeaponAndResolveRefs:  // SCRPlayerNonCombatMode's word
        ::gamecore::clearWeaponAndResolveRefs(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::beginWeaponSightMode:  // SCRArrowStart's word
        ::gamecore::beginWeaponSightMode(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::manageWeaponLWSMode3:  // SCRArrowContinue's word
        ::gamecore::manageWeaponLWSMode3(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::manageWeaponLWSMode5:  // SCRArrowLoopStart's word
        ::gamecore::manageWeaponLWSMode5(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::setupArrowLWSWithDirection:  // SCRArrowLoopEnd's word
        ::gamecore::setupArrowLWSWithDirection(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::setHorseForceKeyIfRiding:  // SCRHorseKick's word
        ::gamecore::setHorseForceKeyIfRiding(static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::nopMotionCallback:
    case fn::gamecore::nopFilterCallback:
    case fn::gamecore::nopCallback0:
    case fn::gamecore::nopCallback1:
    case fn::gamecore::nopCallback2:
    case fn::gamecore::nopCallback3:
    case fn::gamecore::nopCharaCallback0:
    case fn::gamecore::nopCharaCallback1:
    case fn::gamecore::nopCollisionCallback:
    case fn::gamecore::nopSoundCallback0:
    case fn::gamecore::nopSoundCallback1:
    case fn::gamecore::nopSoundCallback2:
        return;  // each is `jr ra; nop`
    case fn::gamecore::clearMotionShiftGlobal:
        // SCRPowerReset's word: an unnamed copy of resetAttackPower (0x4011B938), the same three
        // instructions and the same .bss+0x4A00 relocation (`sw zero,0x4A00(v0)` at 0x4011BA60).
        ::gamecore::resetAttackPower();
        return;
    case fn::gamecore::clearObjectWorkAndCleanup:
        ::gamecore::clearObjectWorkAndCleanup(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::fallRockDeleteCallback:  // SCRFallRockDelete's word; a0
        ::gamecore::fallRockDeleteCallback(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::decrementKameRockCountUnlessDemo:  // SCRFallRockSub's word; reads no argument
        ::gamecore::decrementKameRockCountUnlessDemo();
        return;
    case fn::gamecore::guardSwordPickupEndCallback:  // SCRGuardSwordPickupEnd's word; reads no argument
        ::gamecore::guardSwordPickupEndCallback();
        return;
    case fn::gamecore::breakKnightArmAndNeckParts:  // SCRKnightBossPartsDelete's word; reads no argument
        ::gamecore::breakKnightArmAndNeckParts();
        return;
    case fn::gamecore::playerPauseDisableCallback:  // SCRPlayerPauseDisable's word; reads no argument
        ::gamecore::playerPauseDisableCallback();
        return;
    case fn::gamecore::playerPauseEnableCallback:  // SCRPlayerPauseEnable's word; reads no argument
        ::gamecore::playerPauseEnableCallback();
        return;
    case fn::gamecore::resetCharaObj4DDynamicsInfoThunk:  // SCRResetCharacterObj4DDynamicsInfo's word; a0
        ::gamecore::resetCharaObj4DDynamicsInfoThunk(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::startLwsMode3:  // reads no argument register
        ::gamecore::startLwsMode3();
        return;
    case fn::gamecore::decrementKirinRockCount:  // reads no argument register
        ::gamecore::decrementKirinRockCount();
        return;
    case fn::gamecore::computeQuatTangentForBlending:
        ::gamecore::computeQuatTangentForBlending(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::startPairedLWSResources:
        ::gamecore::startPairedLWSResources(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::cleanupMotionIkWork:
        ::gamecore::cleanupMotionIkWork(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::poseidonTailCallWrapper:
        ::gamecore::poseidonTailCallWrapper(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::calcDirectionToCamera:
        ::calcDirectionToCamera(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::initMotionCollisionWork:
        ::gamecore::initMotionCollisionWork(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::extinguishTorchAndRelease:
        ::gamecore::extinguishTorchAndRelease();
        return;
    case fn::gamecore::extinguishTorch1AndRelease:
        ::gamecore::extinguishTorch1AndRelease();
        return;
    case fn::gamecore::extinguishTorch2AndRelease:
        ::gamecore::extinguishTorch2AndRelease();
        return;
    case fn::gamecore::extinguishTorch3AndRelease:
        ::gamecore::extinguishTorch3AndRelease();
        return;
    case fn::gamecore::setGameFlag78IfClear:  // SCRMinotourCSetFallWeaponFlag's word (retail 0x4016A328)
        ::setGameFlag78IfClear();
        return;
    case fn::gamecore::decrementCanossaWallCounter:  // SCRCanossaWallBreakEnd's word; reads no argument
        ::gamecore::decrementCanossaWallCounter();
        return;
    case fn::gamecore::setCanossaWallDeletedFlags:  // SCRCanossaWallDelete's word; reads no argument
        ::gamecore::setCanossaWallDeletedFlags();
        return;
    case fn::gamecore::minoCRequestWeaponDrop:  // SCRMinotourCFallWeapon's word
        ::gamecore::minoCRequestWeaponDrop(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::minoCSetAddFlag:  // SCRMinoCSetAddFlag's word
        ::gamecore::minoCSetAddFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::minoCResetAddFlag:  // SCRMinoCResetAddFlag's word
        ::gamecore::minoCResetAddFlag(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::minoCSetWeaponCollision:  // SCRMinotourCResetWeaponCameraFlag's word
        ::gamecore::minoCSetWeaponCollision(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::setupWeaponLWSMode3Simple:
        ::gamecore::setupWeaponLWSMode3Simple(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::setupArrowLWSSimple:
        ::gamecore::setupArrowLWSSimple(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::clearLWSForPickupWeapon:
        ::gamecore::clearLWSForPickupWeapon(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::itemTakeBeginShift:  // SCRItemTakeBegin's word
        ::gamecore::itemTakeBeginShift(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::getOmakeItemAndClearAIFields:
        ::gamecore::getOmakeItemAndClearAIFields(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::updateCharaMotionPos:
        ::gamecore::updateCharaMotionPos(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::player_weapon_collision_busy_on:
        ::gamecore::player_weapon_collision_busy_on(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::player_weapon_collision_busy_off:
        ::gamecore::player_weapon_collision_busy_off(static_cast<std::uint32_t>(obj));
        return;
    case fn::gamecore::testWeaponBoneCollision:
        ::gamecore::testWeaponBoneCollision(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::testWeaponBoneCollisionMode5:
        ::gamecore::testWeaponBoneCollisionMode5(static_cast<std::int32_t>(obj));
        return;
    case fn::gamecore::dispatchByFieldType:
        ::gamecore::dispatchByFieldType(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::dispatchByFieldTypeMiddle:
        ::gamecore::dispatchByFieldTypeMiddle(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::dispatchByFieldTypeLarge:
        ::gamecore::dispatchByFieldTypeLarge(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::playerFullPowerMotionShift:
        ::playerFullPowerMotionShift();
        return;
    case fn::gamecore::computeRotatedPlayerOffset:
        ::computeRotatedPlayerOffset(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::triggerAIStateFromPositionPtr:
        ::triggerAIStateFromPositionPtr(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::setupLWSTargetParent:
        ::setupLWSTargetParent(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::deleteTortoiseChargeLws:
        ::deleteTortoiseChargeLws(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::chooseTargetPosition:
        ::chooseTargetPosition(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::quatToZAxisAndRender:
        ::gamecore::quatToZAxisAndRender(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));
        return;
    case fn::gamecore::playerFullPowerAndHpShift:  // SCRPlayerFullPowerAndHp's word
        ::gamecore::playerFullPowerAndHpShift();
        return;
    case fn::gamecore::playerSendDamageShift:  // SCRPlayerSendDamage's word
        ::gamecore::playerSendDamageShift(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::playerSendDeathDamageLaterShift:  // SCRPlayerSendDeathDamageLater's word
        ::gamecore::playerSendDeathDamageLaterShift(static_cast<std::int32_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::weaponSwordShift:  // SCRWeaponSword's word
        ::gamecore::weaponSwordShift(obj);
        return;
    case fn::gamecore::weaponHandShift:  // SCRWeaponHand's word
        ::gamecore::weaponHandShift(obj);
        return;
    case fn::gamecore::swordDeathHitEffect:  // SCRPlayerSowrdDeathHitSound's word
        ::gamecore::swordDeathHitEffect(obj);
        return;
    case fn::gamecore::swordDiveHitEffect:  // SCRPlayerSowrdDiveHitSound's word
        ::gamecore::swordDiveHitEffect(obj);
        return;
    case fn::gamecore::itemTakeDeleteShift:  // SCRItemTakeDelete's word; reads no argument
        ::gamecore::itemTakeDeleteShift();
        return;
    case fn::gamecore::yamoriBReadyToBreeze2Shift:  // SCRYamoriBReadyToBreeze2's word
        ::yamoriBReadyToBreeze2Shift(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::yamoriBPulseChargeShift:  // SCRYamoriBPulseCharge's word
        ::yamoriBPulseChargeShift(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    case fn::gamecore::yamoriBPulseStopShift:  // SCRYamoriBPulseStop's word
        ::yamoriBPulseStopShift(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("motion-shift queue", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(obj));
}

namespace gamecore {
inline void nico_playerExpression(std::uint32_t obj);
}
extern "C" void aomcc_charUserFunc_exec(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::nico_playerExpression:  // nico_playerExpression (PLAYER_A)
        ::gamecore::nico_playerExpression(static_cast<std::uint32_t>(obj));
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("script-char user func", ps2CodeWord, "(obj=0x%08x)",
                                             static_cast<unsigned>(obj));
}

namespace gamecore {
inline void scaleFloatFields(std::int32_t lightClass);
}

extern "C" void aomcc_gameLightUserFunc(std::uint32_t ps2CodeWord, std::int32_t lightClass) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::scaleFloatFields:  // BOSS_WEAKNESS_LIGHT range/intensity scaler
        ::gamecore::scaleFloatFields(lightClass);
        return;
    default:
        break;
    }
    // Never blind-call: on x64 a host code pointer cannot fit this 4-byte PS2 cell, so a
    // non-zero unmapped word is always a PS2 .text address and calling it faults.
    ::kernel::name_registry::missingFunction("game-light user func", ps2CodeWord, "(lightClass=0x%08x)",
                                             static_cast<unsigned>(lightClass));
}

namespace gamecore {
inline int finishLoadMotList(uint32_t* motListRef);
inline uint16_t stagemanager_checkstageAlreadyLoadRequestedByStrptr(const uint32_t* strPtr);
}  // namespace gamecore
extern "C" std::int32_t aomcc_loadingCheck_exec(std::uint32_t ps2CodeWord, std::uint32_t param) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::finishLoadMotList:
        return ::gamecore::finishLoadMotList(reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(param)));
    case fn::gamecore::stagemanager_checkstageAlreadyLoadRequestedByStrptr:  // v0 is the `lhu` result, zero-extended
        return ::gamecore::stagemanager_checkstageAlreadyLoadRequestedByStrptr(
            reinterpret_cast<const uint32_t*>(static_cast<std::uintptr_t>(param)));
    default:
        break;
    }
    // Not deliverable by the binary.  When skipped, returning non-zero is a choice: 0 would hold
    // the game paused (PauseGame(1)) in the caller's retry loop for good.
    ::kernel::name_registry::missingFunction("loading check", ps2CodeWord, "(param=0x%08x)",
                                             static_cast<unsigned>(param));
    return 1;
}
// Motion-transition callback cases added after the main switch (aomcc_motion_execCallback's default).
namespace gamecore {
inline void nico_ChangePlayerHorseRidingParentWithVCol(uint64_t playerObj);  // horse/player_horse_riding_control.h
}  // namespace gamecore
extern "C" bool aomcc_motion_execCallbackTail(std::uint32_t ps2CodeWord, std::uint64_t a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::nico_ChangePlayerHorseRidingParentWithVCol:  // (obj)
        ::gamecore::nico_ChangePlayerHorseRidingParentWithVCol(
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return true;
    default:
        return false;
    }
}
