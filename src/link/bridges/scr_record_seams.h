inline void cleanupDisplayList(uint64_t, void* ptr);
inline void callTerminateSmallManager();
inline void terminateUnagiDischargeHandles(void* scriptObj);  // gamecore/boss/eel.h
inline void unloadBossRockGroupObjs();                        // gamecore/boss/kirin.h
inline void fsEffectInstallReset();
namespace gamecore {
inline void scriptObjTeardown(void* ctx, uint32_t* work);
inline void GAMEUTIL_cleanup_object_array(void* context, uint8_t* objectArray);
inline void enableAutoGetBossInterestPos();
inline void resetDemoEndCamera(std::uintptr_t ctx, uint32_t* demoTaskData);
inline void resetDemoEnd2Camera(std::uintptr_t ctx, uint32_t* demoTaskData);
inline void resetDemoEnd3Camera(uint64_t ctx, uint32_t* demoTaskData);
inline void deleteAIUserPathWork(void* scriptObj);
inline void initPathWorkFromAIWork(void* scriptObj);
inline void deleteAIPathWork(void* scriptObj);
inline void deleteCharacterPathWork(void* scriptObj);
inline void cleanupDemoAndPauseGame(uint64_t ctx, uint32_t* demoWords);
inline void cleanupDemo2AndReleaseGame(uint64_t ctx, uint32_t* demoWords);
inline void endDemoSequence(uintptr_t ctx, uint32_t* demoWords);
inline void scrDataSystemDeleteCallBack(void* deletedObj);
inline void demoBattleDeleteCallback(std::uintptr_t ctx, std::uint32_t* demoTaskData);
inline void deleteCaptionNode(uint32_t obj, uint32_t node);  // ui/caption_display.h
inline void deleteCaptionLine(uint32_t obj, uint32_t line);  // ui/caption_display.h

inline void SmallBat_FreeUserPathWork(std::uint32_t obj, std::uint32_t work);  // wildlife/small_bat.h
inline void Kite_FreeUserPathWork(std::uint32_t obj, std::uint32_t work);      // ai/kite_ai.h
inline void clearArrowLwsOnDelete(std::uint32_t obj, std::uint32_t node);      // player/weapon/arrow_setup.h
inline void releasePlayerTorch();                                              // boss/leo.h
}  // namespace gamecore

extern "C" inline void aomcc_scriptObj_execDeleteCallback(std::uint32_t ps2CodeWord, std::int32_t obj,
                                                          std::int32_t data) {
    const std::uint32_t o = static_cast<std::uint32_t>(obj);
    const std::uint32_t d = static_cast<std::uint32_t>(data);
    void* const objP = ::kernel::ps2mem::ps2ptr<void>(o);
    std::uint32_t* const dataP = ::kernel::ps2mem::ps2ptr<std::uint32_t>(d);
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::cleanupDisplayList:
        ::cleanupDisplayList(o, dataP);
        return;
    case fn::gamecore::deleteCaptionNode:
        ::gamecore::deleteCaptionNode(o, d);
        return;
    case fn::gamecore::deleteCaptionLine:
        ::gamecore::deleteCaptionLine(o, d);
        return;
    case fn::gamecore::clearArrowLwsOnDelete:
        ::gamecore::clearArrowLwsOnDelete(o, d);
        return;
    case fn::gamecore::scriptObjTeardown:
        ::gamecore::scriptObjTeardown(objP, dataP);
        return;
    case fn::gamecore::GAMEUTIL_cleanup_object_array:
        ::gamecore::GAMEUTIL_cleanup_object_array(objP, ::kernel::ps2mem::ps2ptr<std::uint8_t>(d));
        return;
    case fn::gamecore::enableAutoGetBossInterestPos:
        ::gamecore::enableAutoGetBossInterestPos();
        return;
    case fn::gamecore::resetDemoEndCamera:
        ::gamecore::resetDemoEndCamera(o, dataP);
        return;
    case fn::gamecore::resetDemoEnd2Camera:
        ::gamecore::resetDemoEnd2Camera(o, dataP);
        return;
    case fn::gamecore::resetDemoEnd3Camera:
        ::gamecore::resetDemoEnd3Camera(o, dataP);
        return;
    case fn::gamecore::deleteAIUserPathWork:
        ::gamecore::deleteAIUserPathWork(objP);
        return;
    case fn::gamecore::initPathWorkFromAIWork:
        ::gamecore::initPathWorkFromAIWork(objP);
        return;
    case fn::gamecore::deleteAIPathWork:
        ::gamecore::deleteAIPathWork(objP);
        return;
    case fn::gamecore::cleanupDemoAndPauseGame:
        ::gamecore::cleanupDemoAndPauseGame(o, dataP);
        return;
    case fn::gamecore::cleanupDemo2AndReleaseGame:
        ::gamecore::cleanupDemo2AndReleaseGame(o, dataP);
        return;
    case fn::gamecore::deleteCharacterPathWork:
        ::gamecore::deleteCharacterPathWork(objP);
        return;
    case fn::gamecore::callTerminateSmallManager:
        ::callTerminateSmallManager();
        return;
    case fn::gamecore::endDemoSequence:
        ::gamecore::endDemoSequence(o, dataP);
        return;
    case fn::gamecore::unloadBossRockGroupObjs:          // nico_kirinBossStart's delete callback, reads no argument
    case fn::gamecore::tortoiseUnloadBossRockGroupObjs:  // nico_tortoiseBossStart's, the same instructions
        ::unloadBossRockGroupObjs();
        return;
    case fn::gamecore::terminateUnagiDischargeHandles:  // nico_unagiBossStart's delete callback
        ::terminateUnagiDischargeHandles(objP);
        return;
    case fn::gamecore::releasePlayerTorch:  // nico_leoBossStart's delete callback, reads no argument
        ::gamecore::releasePlayerTorch();
        return;
    case fn::gamecore::scrDataSystemDeleteCallBack:
        ::gamecore::scrDataSystemDeleteCallBack(objP);
        return;
    case fn::gamecore::SmallBat_FreeUserPathWork:
        ::gamecore::SmallBat_FreeUserPathWork(o, d);
        return;
    case fn::gamecore::Kite_FreeUserPathWork:
        ::gamecore::Kite_FreeUserPathWork(o, d);
        return;
    case fn::gamecore::demoBattleDeleteCallback:
        ::gamecore::demoBattleDeleteCallback(o, dataP);
        return;
    case fn::manager::fsEffectInstallReset:
        ::fsEffectInstallReset();
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("script-class delete callback", ps2CodeWord, "(obj=0x%08x data=0x%08x)",
                                             static_cast<unsigned>(o), static_cast<unsigned>(d));
}

namespace gamecore {
inline std::int32_t execCondition(std::uint64_t ctx, std::uint64_t entryLink);        // 0x401FA890
inline bool SCRConditionHorseRiddenOn(int32_t obj);                                   // 0x40154238
inline bool SCRConditionOverHorseLife(float threshold, void* scriptObj);              // 0x40154718
inline bool SCRConditionHorseNeighPermission(float interval, void* scriptObj);        // 0x40154818
inline bool SCRConditionPlayerNippingHorseAndWall(void* scriptObj);                   // 0x40154750
inline bool SCRConditionOverDistanceToPlayerWorld(void* scriptObj, float threshold);  // 0x401FC7B0
inline bool SCRConditionLessDistanceToPlayerWorld(void* scriptObj, float threshold);  // 0x401FC7E8
inline bool SCRConditionModeLapsedTime(void* scriptObj, float threshold);             // 0x401FCBE0
inline bool SCRConditionUnderWaterByBoneForHorse(int32_t obj, float offsetLow, float offsetHigh,
                                                 uint32_t* packedRef);                         // 0x401FDDD0
inline bool SRCConditionHorseHitColAttrChack(uint32_t obj, uint64_t mask, uint64_t expected);  // 0x40154CB0
inline std::int32_t SRCConditionHorseAngleFromPlayerToHorse(void* scriptObj, float minDeg,
                                                            float maxDeg);                  // 0x40154A68
inline bool SCRConditionPlayerLastMotionShiftCheck(void* ctx, uint32_t* packedRef);         // 0x401FC240
inline bool SCRConditionPlayerMotionShiftCheck(void* ctx, uint32_t* packedRef);             // 0x401FC180
inline bool SCRConditionOverDistanceToPlayerWorldXZ(float threshold, const char* scrWork);  // 0x401FC740
inline bool SCRConditionMyselfParentColAttr(void* charaObj, uintptr_t colAttrMask,
                                            uintptr_t colAttrExpected);          // 0x401FBCE8
inline bool SCRConditionMotionCheck(uint32_t* gameObjRef, uint32_t* packedRef);  // 0x401FCFA0
inline bool SCRConditionOverPlayerLife(float threshold, float hpRatio);          // 0x401FD798
inline float getPlayerHpRatio();                                                 // 0x4011B468
inline bool SCRConditionPlayerParentColAttr(void* ctx, uint64_t colAttrMask, uint64_t colAttrExpected,
                                            uint32_t refAddr);                                  // 0x401FB858
inline bool SCRConditionMyselfMotionShiftCheck(void* charaObj, uint32_t* packedRef);            // 0x401FBDF0
inline bool SCRConditionMyselfLastMotionShiftCheck(void* charaObj, uint32_t* packedRef);        // 0x401FBEA8
inline bool SCRConditionMyselfControlModeCheck(void* charaObj, uint32_t* packedRef);            // 0x401FC060
inline bool SCRConditionPlayerControlModeCheck(void* ctx, uint32_t* packedRef);                 // 0x401FC300
inline bool SCRConditionPlayerMotionCheck(void* charaObj, uint32_t* packedRef);                 // 0x401FC0E8
inline bool SCRConditionWayFinish(void* selfObj);                                               // 0x401FC658
inline int32_t SCRConditionRootAnglePlayerWorldXZ(float minDeg, float maxDeg, int32_t entity);  // 0x401FC888
inline int SCRFuncVolumeCheckByGameObjForSelfPos(int32_t selfObj, uint32_t* volumeObjRef,
                                                 uint32_t* packedRef);  // 0x401FCE88
inline uint32_t SCRConditionHorseForceStandby();                        // 0x40154F00
inline bool SCRSoundConditionPlayerParentColAttr(void* parentRef, uint64_t colAttrMask,
                                                 uint64_t colAttrExpected);                  // 0x402089E8
inline uint32_t SCRConditionGameFlagCheck(uint64_t scriptObj, int32_t flagId);               // 0x401FD540
inline bool SCRConditionControlModeCheck(uint32_t* gameObjRef, uint32_t* packedRef);         // 0x401FD2F0
inline bool SCRConditionGameObjMotionShiftCheck(uint32_t* gameObjRef, uint32_t* packedRef);  // 0x401FD0B0
inline int32_t SCRConditionGameObjParentColAttr(int32_t selfObj, int64_t unreadA1, int64_t unreadA2, int64_t unreadA3,
                                                int64_t colAttrMask, int64_t colAttrExpected, int64_t unreadT2,
                                                int32_t* gameObjRef);                       // 0x4021DE48
inline bool SCREventConditionLessDistanceToPlayerWorldXZ(float threshold, uint8_t* param);  // 0x40208C18
inline int32_t SCRConditionLWSCameraPlay();                                                 // 0x401FDF40
inline int32_t SCRConditionAPFinish(void* ctx);                                             // 0x401FC458
inline bool SCRConditionAnglePlayerWorldXZ(float degrees, const char* scrWork);             // 0x401FC820
inline std::int32_t SCRConditionAtkChackThreeRaySector(void* obj, float distX, float distY,
                                                       float threshold);          // 0x401FE440
inline bool SCRConditionAttackPassageTime(float threshold, const char* scrWork);  // 0x401FD558
inline uint32_t SCRConditionAttacked(void* selfObj);                              // 0x401FB1E0
inline std::int32_t SCRConditionCheckWayOrientAttainPlayer(void* ctx);            // 0x401FB5F8
inline bool SCRConditionDamagedColType(void* charaObj, std::uint64_t gpAttrMask,
                                       std::int64_t gpAttrExpected);                               // 0x401FB310
inline bool SCRConditionDamagedPlayer(void* ctx);                                                  // 0x401FBCB8
inline bool SCRConditionDamagedWeaponType(void* charaObj, int wantedWeaponType);                   // 0x401FB248
inline uint32_t SCRConditionExecGazeToPlayer(void* selfObj);                                       // 0x401FD700
inline uint32_t SCRConditionExistSoundBow();                                                       // 0x401FE0A8
inline int32_t SCRConditionGPFinish(void* ctx);                                                    // 0x401FC480
inline uint32_t SCRConditionHintPlayFunc(void* ctx, uint32_t* packedRef);                          // 0x401FFC48
inline bool SCRConditionInstantaneousPlayerInSight(const char* scrWork);                           // 0x401FC718
inline uint32_t SCRConditionInvisibilityCloak();                                                   // 0x401FE288
inline uint32_t SCRConditionLastPassagePointEventID(void* charaObj, std::int32_t eventId);         // 0x401FB3E8
inline bool SCRConditionLessAngryValue(float threshold, void* scriptObj);                          // 0x401F3448
inline bool SCRConditionLessMyselfLife(float threshold, const char* obj);                          // 0x401FD5E8
inline bool SCRConditionLessPlayerGrip(float threshold);                                           // 0x401FD850
inline uint32_t SCRConditionModeShiftByMySelf(void* ctx, uint32_t* packedRef);                     // 0x401FE1E8
inline bool SCRConditionModeStatusByMySelf(void* ctx, uint32_t* packedRef);                        // 0x401FE0C0
inline bool SCRConditionModeStatusByGameObj(uint32_t* gameObjRef, uint32_t* packedRef);            // 0x401FDF98
inline bool SCRConditionMyselfMotionCheck(void* charaObj, uint32_t* packedRef);                    // 0x401FBD68
inline bool SCRConditionOrientLapsedTime(float threshold, const char* scrWork);                    // 0x401FCC18
inline bool SCRConditionOverAngryValue(float threshold, void* scriptObj);                          // 0x401F3410
inline bool SCRConditionOverMyselfLife(float threshold, const char* obj);                          // 0x401FD590
inline bool SCRConditionPPPassageNum(void* selfObj, std::int32_t passageNum);                      // 0x401FC4D0
inline int SCRConditionPathStatus(void* selfObj);                                                  // 0x401FC678
inline bool SCRConditionPlayerInLost(const char* scrWork);                                         // 0x401FC6F0
inline int SCRConditionPlayerInSight(const char* scrWork);                                         // 0x401FC6D0
inline bool SCRConditionPlayerRidingHorse(void* ctx);                                              // 0x401FBC48
inline uint8_t SCRConditionPlayerTorch(void* ctx);                                                 // 0x401FC438
inline uint64_t SCRConditionVolumeCheckForPlayerPos(void* charaObj, uint32_t packedRef);           // 0x401FCC88
inline bool SCRConditionBossCheck(uint32_t* gameObjRef);                                           // 0x401FD888
inline uint32_t SCRConditionGPOrDPGroupIDChanged(void* selfObj, void* dpRelateRef);                // 0x401FC5C0
inline bool SCRConditionOverMyselfPartsLife(float threshold, const char* obj, uint32_t partAttr);  // 0x401FD640
inline bool SCRConditionLessMyselfPartsLife(float threshold, const char* obj, uint32_t partAttr);  // 0x401FD688
inline uint64_t SCRConditionGameFlagCheckByGameObj(uint32_t* gameObjRef);                          // 0x401FD400
inline bool SCRConditionHorseInterestExec(uint32_t obj);                                           // 0x401542D8
inline bool SRCConditionHorseBossChackAll();                                                       // 0x40154878
inline int32_t SCRConditionCheckAngleToNextPoint(uint8_t* scrWork,
                                                 float angleDeg);  // gamecore/script/scr_ai_callbacks.h
inline uint64_t SCRConditionOverDistanceToBossWorldXZ(float minDist,
                                                      void* charaObj);  // gamecore/boss/boss_script_cmds.h
inline bool SRCConditionHorseHitColChack(uint32_t obj);                 // gamecore/horse/scr_horse_conditions.h
inline uint32_t SCRFuncVolumeCheckByGameObj(void* ctx, uint32_t* volumeObjRef,
                                            uint32_t* volumeRef);  // gamecore/script/scr_ai_callbacks.h
inline uint32_t SCREventConditionVolumeCheckByGameObj(
    void* volumeObjRef,
    void* volumeRef);  // gamecore/script/scr_condition/poseidon_ray_event_volume_and_horse_key_send.h
inline int SCRConditionWeaponHitAttr(void* scriptObj, void*, void*, void*, uint64_t attrMask,
                                     uint64_t expectedAttr);  // gamecore/player/weapon/weapon_frame_update.h
inline bool SCRConditionTortoiseGeyserHitColAttr(void* ctx, uint64_t colAttrMask,
                                                 uint64_t colAttrExpected);  // gamecore/boss/tortoise.h
inline bool
SCRConditionTargetAttrOfInside(void* ctx, uint64_t attrMask,
                               uint64_t attrExpected);  // gamecore/script/scr_condition/ai_mode_status_conditions.h
inline uint32_t
SCRConditionSendDamageToCollisionObject3(int32_t selfObj, float angleThreshold, float sweepHalfWidth,
                                         float sweepDistance, uint64_t attrMask, uint64_t attrValue, uint64_t,
                                         void* dataTable);  // gamecore/script/scr_condition_send_damage.h
inline int32_t SCRConditionSendDamageToCollisionObject2(
    float angleThreshold, float lateralOffset, float forwardDistance, int32_t entity, uint32_t attrMask,
    uint32_t attrValue);  // gamecore/script/scr_condition/vu0_root_angle_and_collision_damage_conditions.h
inline uint32_t SCRConditionReturnStartMyself(void* ctx);  // gamecore/script/scr_player_attain_conditions.h
inline bool SCRConditionPlayerWaterIn(void* ctx);          // gamecore/script/scr_condition/player_water_in_condition.h
inline uint32_t SCRConditionPlayerParentRangeColAttr(
    void* ctx, int64_t colAttrMask, int64_t attrFrom,
    int64_t attrTo);  // gamecore/script/scr_condition/player_col_attr_unagi_damage_and_bone_volume.h
inline uint32_t
SCRConditionPlayerDamagedType(void* ctx,
                              uint32_t* packedRef);  // gamecore/script/scr_condition/player_damaged_type_condition.h
inline uint32_t SCRConditionPlayerBossParentOverTime(
    void* ctx, float threshold);             // gamecore/script/scr_condition/player_boss_parent_over_time_condition.h
inline bool SCRConditionPPCheck(void* ctx);  // gamecore/script/scr_condition/pp_check_condition.h
inline bool SCRConditionOverRandomVal(float threshold,
                                      const char* scrWork);  // gamecore/script/scr_condition/random_val_conditions.h
inline uint64_t
SCRConditionOverLengthXZPlayerFromGp(float minDist,
                                     void* charaObj);  // gamecore/script/scr_condition/gp_distance_conditions.h
inline int32_t
SCRConditionOldModeStatusByMySelf(void* ctx,
                                  int32_t* objPtr);  // gamecore/script/scr_condition/old_mode_status_condition.h
inline int32_t SCRConditionMyselfWeakDamaged(int32_t bossId,
                                             uint64_t weakPointId);  // gamecore/script/scr_player_attain_conditions.h
inline uint32_t SCRConditionMyselfAddMotionCheck(
    void* charaObj, uint32_t* packedRef);  // gamecore/script/scr_condition/myself_player_motion_conditions.h
inline int32_t SCRConditionLessMyselfWeakLife(int32_t bossId, uint64_t weakPointId,
                                              float threshold);      // gamecore/script/scr_player_attain_conditions.h
inline int32_t SCRConditionKameWallCaseFlagChack(int32_t scriptVM);  // gamecore/boss/kame_boss.h
inline int32_t SCRConditionKameNextTime(int32_t scriptVM, int32_t period);  // gamecore/boss/kame_boss.h
inline int32_t SCRConditionKameNextAtkTime(int32_t scriptVM);               // gamecore/boss/kame_boss.h
inline int32_t SCRConditionKameMoveTimeChack(int32_t scriptVM);             // gamecore/boss/kame_boss.h
inline bool
SCRConditionKameFallPatienceCunterCheck(void* obj);     // gamecore/script/scr_condition/colossus_battle_conditions.h
inline bool SCRConditionKameCrackAnimChack(void* obj);  // gamecore/script/scr_condition/colossus_battle_conditions.h
inline uint32_t
SCRConditionKameBattleAreaEscape(void* ctx,
                                 uint32_t* parentRef);  // gamecore/script/scr_condition/colossus_battle_conditions.h
inline bool SCRConditionHintEqualPlayCount(int count, const char* scrWork);  // gamecore/script/hint_work_start.h
inline int SCRConditionHardMode();                                           // gamecore/script/scr_chara.h
inline int32_t SCRConditionGPChanged(void* selfObj);  // gamecore/script/scr_condition/path_progress_conditions.h
inline bool SCRConditionFallRockChack(void* obj);     // gamecore/script/scr_condition/colossus_battle_conditions.h
inline int SCRConditionArrowParentOverNum(void* obj,
                                          int32_t threshold);  // gamecore/script/scr_condition/boss_battle_conditions.h
inline bool SCRConditionSwordFlareHitColAttr(
    uint64_t planeAttrMask,
    uint64_t planeAttrExpected);                 // gamecore/script/scr_condition/sword_flare_hit_col_attr_condition.h
inline int32_t SCRConditionPPFinish(void* ctx);  // gamecore/script/scr_condition/path_progress_conditions.h
inline bool SCRConditionMinoCBridgeRayChack(void* obj, float length, float upOffset, float backOffset,
                                            std::uint64_t attrMask, std::uint64_t attrValue,
                                            std::uint32_t* packedRef);  // RETAIL 0x40169AD0
inline bool SCRConditionMinoCBridgeRayChack2(void* obj, float length, float upOffset, float backOffset,
                                             std::uint64_t attrMask, std::uint64_t attrValue,
                                             std::uint32_t* packedRef);   // RETAIL 0x40169DA8
inline int SCRConditionMinoCTargetWallChangeChack(void* ctx);             // RETAIL 0x4016A108
inline int SCRConditionMinoCAtkWallEx(void* ctx);                         // RETAIL 0x4016A128
inline int SCRConditionMinoCAtkCountChack(void* ctx, int32_t threshold);  // RETAIL 0x4016A1B0
inline int32_t SCRConditionMinoCAddFlagChack(void* ctx);                  // RETAIL 0x4016A220
inline int SCRConditionMinoCWallCaseFlagChack(void* ctx);                 // RETAIL 0x4016A240
inline uint32_t SCRFuncMinoCPlayerInCorridorFlagChack(void* ctx);         // RETAIL 0x4016A2A8
}  // namespace gamecore
inline bool SCRConditionKirinIntervalOfMovement(void* selfObj, std::int32_t period,
                                                int activeSpan);  // gamecore/boss/kirin.h
inline int SCRConditionTortoiseGeyserDamaged(void* selfObj);      // gamecore/boss/tortoise.h
inline int32_t SCRConditionBossDeathLoopMotion();                 // gamecore/boss/boss_death_motion_conditions.h
inline int32_t SCRConditionBossDeathStartMotion();                // gamecore/boss/boss_death_motion_conditions.h
namespace gamecore {
inline int SCRConditionAttainRange(void* obj, void* unreadA1, void* unreadA2, void* unreadA3, int rangeParam);
inline int32_t SCRConditionCheckBuryingWormCtrl(void* scriptVM);
inline int SCRConditionCheckGameClearCnt(void* selfObj, int threshold);
inline bool SCRConditionCheckGameObjLwsPlayMode(void* selfObj, int playMode, uint32_t* gameObjRef);
inline int32_t SCRConditionChkDisplayOmakeCompleteAlert(int32_t param);
inline uint32_t SCRConditionDPGroupIDChanged(void* selfObj, void* dpRelateRef);
inline uint32_t SCRConditionDamagedPosRight(void* charaObj);
inline bool SCRConditionEyeModeLapsedTime(float threshold, const char* scrWork);
inline int SCRConditionGetOmakeFlag(int32_t flagIndex);
inline int32_t SCRConditionHorseControlModeCheck(int32_t scriptVM, int32_t p1, int32_t p2, int32_t p3,
                                                 int32_t* modePtr);
inline int32_t SCRConditionHorseMotionCheck(int32_t scriptVM, int32_t p1, int32_t p2, int32_t p3, int32_t* motionPtr);
inline int SCRConditionHorseParentColAttr(int32_t, int32_t, int32_t, int32_t, uint64_t attrMask, int64_t expectedAttr);
inline int32_t SCRConditionKnightGetStandKeyFlag(int32_t scriptVM);
inline bool SCRConditionLeoCheckArmorBroken(void* obj);
inline bool SCRConditionMyselfLessGlobalY(int32_t obj, float thresholdY);
inline bool SCRConditionMyselfOverGlobalY(int32_t obj, float thresholdY);
inline bool SCRConditionMyselfPartsDamaged(float curDamage);
inline float getBossPartsCurDamage(uint64_t obj, uint32_t colAttr);
inline int32_t SCRConditionNaragaBodyRot(uint8_t* obj, const uint32_t* nodeRef);
inline int32_t SCRConditionNargaPlayerDamage(uint32_t scriptCtx);
inline int SCRConditionNargaStruggleStart(void* obj, float rayLength);
inline int64_t SCRConditionNargaWallCheck2(void* obj, float rayLength);
inline int SCRConditionNargaWallCheck(intptr_t selfObj, int32_t expectedState);
inline int SCRConditionNargaWallNear(intptr_t selfObj, intptr_t unreadA1, intptr_t unreadA2, intptr_t unreadA3,
                                     uint64_t mask, uint64_t expectedValue);
inline uint32_t SCRConditionNextPointEventID(void* charaObj, short eventId);
inline uint32_t SCRConditionNowPassagePointEventID(void* charaObj, short eventId);
inline int SCRConditionOverGameWork(int32_t index, int32_t threshold);
inline int SCRConditionPathPassageNumOver(void* scriptCtx, int threshold);
inline int SCRConditionPlayerLessGlobalY(void* ctx, float threshold);
inline bool SCRConditionPlayerParentColAttrAndEquipmentCheck(void* charaObj, void* parentRef, uint64_t colAttrMask,
                                                             uint64_t colAttrExpected);
inline int SCRConditionPoseidonDamageCoreTime(float threshold, int32_t obj);
inline bool SCRConditionPoseidonGetPlayerTerrLog(void* selfObj, std::int32_t terrLog);
inline int SCRConditionPoseidonGetRevolutionRayChack(const char* aiWork);
inline int32_t SCRConditionPoseidonLessDistanceToGameobjWolrdXZ(float distThreshold, uint32_t* gameObjRef);
inline bool SCRConditionPoseidonMissAttackCheck(const char* aiWork);
inline int SCRConditionSendDamageToCollisionObject(void* scriptObj, float angleParam, int32_t expectedMask,
                                                   int32_t maskValue);
inline int SCRConditionUnageBossNotParentTime(void* ctx, float threshold);
inline int SCRConditionUnagiDamageCheck(void* scriptObj, int damageType);
inline int32_t SCRConditionVolumeCheckForPointPos(void* charaObj, void* eventId, uint32_t packedRef);
inline bool SCREventConditionPlayerRidingHorse();
inline uint32_t SCRConditionSoundSignal(uint64_t, uint32_t signal);
void* GetSCRCharaAIWorkPtr(void* obj);
inline void SCRFuncActiveDemoCancel(uint32_t* demoRef);
inline void SCRFuncActiveDemoStandby(uint32_t* demoRef);
inline void SCRFuncActiveDemoStart(uint32_t* scriptContext);
inline void SCRFuncBuddhaMissileInit(void* obj);
inline void SCRFuncBuddhaMissileInit2(void* obj);
inline void SCRFuncBuddhaMissileMain(uint8_t* scrWork, uint32_t, uint32_t, uint8_t* paramPtr);
inline void SCRFuncBuddhaMissileMain2(void* obj, std::int32_t useAimHeight, int maxShots, float missileTimer,
                                      float aimHeightOffset, float triggerTime, uint32_t* packedRef);
inline void SCRFuncSetGameWork(int32_t, int32_t index, int32_t value);
inline void SCRFuncCheckBoneColAndSendDamage(uint32_t sphereRadiusBits, float reachMargin, uint64_t charaObj,
                                             uint32_t* boneListRef,
                                             uint32_t* damageTargetRef);  // script/scr_func/bone_ray_attack_cmds.h
inline void SCRFuncSetSpeedByHorseForWormCtrl(float horseSpeedLimit, float fixedSpeed, float speedScale,
                                              uint64_t selfObj, uint64_t condRef);
inline void SCRFuncSoundResetPlayerAttrInfo();
inline void SCRFuncStartEventDemoGameModeCheck(int obj, std::int32_t flagId, int lwsMode, int spawnChild,
                                               uint32_t* lwsRef, uint32_t* bgmRef, std::int32_t condRef, float duration,
                                               float activeFlagId, float clsFlagId, float gateFlags);
inline void forceLoadSeamlessStage();
}  // namespace gamecore
inline std::int32_t SCRConditionUnagiCheckAttackLine(void* selfObj,
                                                     const std::uint32_t* surfaceDef);  // gamecore/boss/eel.h
inline std::int32_t SCRConditionUnagiSelectAttackLine(void* selfObj,
                                                      const std::uint32_t* surfaceDef);  // gamecore/boss/eel.h
inline bool SCRConditionYamoriBBellyDamageCheck(void* scriptObj, int32_t threshold);     // gamecore/boss/yamori.h
inline bool SCRConditionYamoriBChangeAttainPointForAttack(void* selfObj, void* unreadA1, void* useLastPlayerPos);
inline bool SCRConditionYamoriBDamageCheckBackL(void* obj);
inline bool SCRConditionYamoriBDamageCheckBackR(void* obj);
inline bool SCRConditionYamoriBDamageCheckFrontL(void* obj);
inline bool SCRConditionYamoriBDamageCheckFrontR(void* obj);
inline bool SCRConditionYamoriBLessBellyDamageProgress(void* scriptObj, float threshold);
inline void SCRFuncSnakeCDeflateEnd(void* obj);  // gamecore/boss/snake.h
inline void SCRFuncSnakeCUpGroundInit(void* obj);
inline void SCRFuncSnakeCUpGroundMain(void* selfObj, uint32_t* packedRef);
extern "C" inline std::int32_t aomcc_scr_execConditionRecord(std::uint32_t ps2CodeWord, std::uint64_t ctx,
                                                             std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                                             std::int64_t t0, std::int64_t t1, std::int64_t t2,
                                                             std::uint32_t t3, std::uint32_t sp0, std::uint32_t sp8,
                                                             float f12, float f13, float f14) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::SCRConditionTrue:  // SCRConditionTrue
        return 1;
    case fn::gamecore::SCRConditionSubFunc:  // SCRConditionSubFunc
        // 0x401FB1C8: `lw a1,0(sp)` then `j execCondition` -- a1 = the first stack word.
        return static_cast<std::int32_t>(::gamecore::execCondition(ctx, sp0));
    case fn::gamecore::SCRConditionHorseRiddenOn:
        return ::gamecore::SCRConditionHorseRiddenOn(static_cast<std::int32_t>(ctx)) ? 1 : 0;
    case fn::gamecore::SCRConditionHorseForceStandby:  // reads no argument
        return static_cast<std::int32_t>(::gamecore::SCRConditionHorseForceStandby());
    case fn::gamecore::SCRConditionOverHorseLife:  // a0, f12
        return ::gamecore::SCRConditionOverHorseLife(f12, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionHorseNeighPermission:  // a0, f12
        return ::gamecore::SCRConditionHorseNeighPermission(f12,
                                                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerNippingHorseAndWall:  // a0
        return ::gamecore::SCRConditionPlayerNippingHorseAndWall(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOverDistanceToPlayerWorld:  // a0, f12
        return ::gamecore::SCRConditionOverDistanceToPlayerWorld(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessDistanceToPlayerWorld:  // a0, f12
        return ::gamecore::SCRConditionLessDistanceToPlayerWorld(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionModeLapsedTime:  // a0, f12
        return ::gamecore::SCRConditionModeLapsedTime(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionUnderWaterByBoneForHorse:  // a0, f12, f13, sp+0
        return ::gamecore::SCRConditionUnderWaterByBoneForHorse(
                   static_cast<std::int32_t>(static_cast<std::uint32_t>(ctx)), f12, f13,
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMinoCBridgeRayChack:  // a0, f12..f14, t0, t1 (64-bit), sp+0
        return ::gamecore::SCRConditionMinoCBridgeRayChack(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12, f13, f14,
                   static_cast<std::uint64_t>(t0), static_cast<std::uint64_t>(t1),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMinoCBridgeRayChack2:  // a0, f12..f14, t0, t1 (64-bit), sp+0
        return ::gamecore::SCRConditionMinoCBridgeRayChack2(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12, f13, f14,
                   static_cast<std::uint64_t>(t0), static_cast<std::uint64_t>(t1),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMinoCTargetWallChangeChack:  // a0
        return ::gamecore::SCRConditionMinoCTargetWallChangeChack(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    case fn::gamecore::SCRConditionMinoCAtkWallEx:  // a0
        return ::gamecore::SCRConditionMinoCAtkWallEx(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    case fn::gamecore::SCRConditionMinoCAtkCountChack:  // a0, a1
        return ::gamecore::SCRConditionMinoCAtkCountChack(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                          a1);
    case fn::gamecore::SCRConditionMinoCAddFlagChack:  // a0
        return ::gamecore::SCRConditionMinoCAddFlagChack(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    case fn::gamecore::SCRConditionMinoCWallCaseFlagChack:  // a0
        return ::gamecore::SCRConditionMinoCWallCaseFlagChack(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    case fn::gamecore::SCRFuncMinoCPlayerInCorridorFlagChack:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRFuncMinoCPlayerInCorridorFlagChack(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SRCConditionHorseHitColAttrChack:  // a0, t0, t1 (64-bit)
        return ::gamecore::SRCConditionHorseHitColAttrChack(
                   static_cast<std::uint32_t>(ctx), static_cast<std::uint64_t>(t0), static_cast<std::uint64_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SRCConditionHorseAngleFromPlayerToHorse:  // a0, f12, f13
        return ::gamecore::SRCConditionHorseAngleFromPlayerToHorse(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12, f13);
    case fn::gamecore::SCRConditionPlayerMotionCheck:  // a0, sp+0
        return ::gamecore::SCRConditionPlayerMotionCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerMotionShiftCheck:  // a0, sp+0 (0x401FC18C)
        return ::gamecore::SCRConditionPlayerMotionShiftCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerLastMotionShiftCheck:  // a0, sp+0
        return ::gamecore::SCRConditionPlayerLastMotionShiftCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOverDistanceToPlayerWorldXZ:  // a0 -> getSCRDataCtrlWork
        return ::gamecore::SCRConditionOverDistanceToPlayerWorldXZ(
                   f12, reinterpret_cast<const char*>(
                            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessDistanceToPlayerWorldXZ:  // a0, f12
        return ::gamecore::SCRConditionLessDistanceToPlayerWorldXZ(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMyselfParentColAttr:
        return ::gamecore::SCRConditionMyselfParentColAttr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                           static_cast<std::uintptr_t>(t0),
                                                           static_cast<std::uintptr_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMotionCheck:  // t3 and the sp+0 word
        return ::gamecore::SCRConditionMotionCheck(reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3)),
                                                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOverPlayerLife:  // 0x401FD7A4 jal getPlayerHpRatio
        return ::gamecore::SCRConditionOverPlayerLife(f12, ::gamecore::getPlayerHpRatio()) ? 1 : 0;
    case fn::gamecore::SCRConditionGameObjParentColAttr:  // t0 mask, t1 value, t3 packed ref (END_PLAYABLE2)
        return ::gamecore::SCRConditionGameObjParentColAttr(
            static_cast<std::int32_t>(ctx), a1, a2, a3, t0, t1, t2,
            reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(t3)));
    case fn::gamecore::SCRConditionGameFlagCheck:  // a1 (0x401FD544)
        return ::gamecore::SCRConditionGameFlagCheck(ctx, a1) != 0 ? 1 : 0;
    case fn::gamecore::SCRConditionControlModeCheck:  // t3, sp+0 (0x401FD308/14)
        return ::gamecore::SCRConditionControlModeCheck(
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionGameObjMotionShiftCheck:  // t3, sp+0 (0x401FD0C8/D4)
        return ::gamecore::SCRConditionGameObjMotionShiftCheck(
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLWSCameraPlay:  // reads no argument
        return ::gamecore::SCRConditionLWSCameraPlay() != 0 ? 1 : 0;
    case fn::gamecore::SCREventConditionLessDistanceToPlayerWorldXZ:  // f12, t3 (0x40208C20/34)
        return ::gamecore::SCREventConditionLessDistanceToPlayerWorldXZ(
                   f12, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(t3)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRSoundConditionPlayerParentColAttr:  // t0, t1, t3
        return ::gamecore::SCRSoundConditionPlayerParentColAttr(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(t3)), static_cast<std::uint64_t>(t0),
                   static_cast<std::uint64_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerParentColAttr:  // a0, t0, t1, t3
        return ::gamecore::SCRConditionPlayerParentColAttr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                           static_cast<std::uint64_t>(t0),
                                                           static_cast<std::uint64_t>(t1), t3)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMyselfMotionShiftCheck:  // a0, sp+0
        return ::gamecore::SCRConditionMyselfMotionShiftCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMyselfLastMotionShiftCheck:  // a0, sp+0
        return ::gamecore::SCRConditionMyselfLastMotionShiftCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMyselfControlModeCheck:  // a0, sp+0
        return ::gamecore::SCRConditionMyselfControlModeCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerControlModeCheck:  // a0, sp+0
        return ::gamecore::SCRConditionPlayerControlModeCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionWayFinish:  // a0; tail j getWayFinish
        return ::gamecore::SCRConditionWayFinish(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1 : 0;
    case fn::gamecore::SCRConditionRootAnglePlayerWorldXZ:  // a0, f12, f13
        return ::gamecore::SCRConditionRootAnglePlayerWorldXZ(
            f12, f13, static_cast<std::int32_t>(static_cast<std::uint32_t>(ctx)));
    case fn::gamecore::SCRFuncVolumeCheckByGameObjForSelfPos:  // a0, t3, sp+0
        return ::gamecore::SCRFuncVolumeCheckByGameObjForSelfPos(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(ctx)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)));
    case fn::gamecore::SCRConditionAPFinish:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionAPFinish(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionAnglePlayerWorldXZ:  // a0 -> getSCRDataCtrlWork, f12
        return ::gamecore::SCRConditionAnglePlayerWorldXZ(
                   f12, reinterpret_cast<const char*>(
                            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionAtkChackThreeRaySector:  // a0, f12, f13, f14
        return static_cast<std::int32_t>(::gamecore::SCRConditionAtkChackThreeRaySector(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12, f13, f14));
    case fn::gamecore::SCRConditionAttackPassageTime:  // a0 -> getSCRDataCtrlWork, f12
        return ::gamecore::SCRConditionAttackPassageTime(
                   f12, reinterpret_cast<const char*>(
                            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionAttacked:  // a0 (tail j)
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionAttacked(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionCheckWayOrientAttainPlayer:  // a0
        return ::gamecore::SCRConditionCheckWayOrientAttainPlayer(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)));
    case fn::gamecore::SCRConditionDamagedColType:  // a0, t0, t1 (64-bit)
        return ::gamecore::SCRConditionDamagedColType(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                      static_cast<std::uint64_t>(t0), static_cast<std::int64_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionDamagedPlayer:  // a0
        return ::gamecore::SCRConditionDamagedPlayer(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1 : 0;
    case fn::gamecore::SCRConditionDamagedWeaponType:  // a0, a1
        return ::gamecore::SCRConditionDamagedWeaponType(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), a1)
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionExecGazeToPlayer:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionExecGazeToPlayer(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionExistSoundBow:  // reads no argument (tail j)
        return static_cast<std::int32_t>(::gamecore::SCRConditionExistSoundBow());
    case fn::gamecore::SCRConditionGPFinish:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionGPFinish(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionHintPlayFunc:  // a0, sp+0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionHintPlayFunc(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                 reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionInstantaneousPlayerInSight:  // a0 -> getSCRDataCtrlWork
        return ::gamecore::SCRConditionInstantaneousPlayerInSight(reinterpret_cast<const char*>(
                   ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionInvisibilityCloak:  // reads no argument (tail j)
        return static_cast<std::int32_t>(::gamecore::SCRConditionInvisibilityCloak());
    case fn::gamecore::SCRConditionLastPassagePointEventID:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionLastPassagePointEventID(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), a1));
    case fn::gamecore::SCRConditionLessAngryValue:  // a0, f12
        return ::gamecore::SCRConditionLessAngryValue(f12, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessMyselfLife:  // a0 -> SCRGetBossWork, f12
        return ::gamecore::SCRConditionLessMyselfLife(f12,
                                                      reinterpret_cast<const char*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessPlayerGrip:  // f12
        return ::gamecore::SCRConditionLessPlayerGrip(f12) ? 1 : 0;
    case fn::gamecore::SCRConditionModeShiftByMySelf:  // a0, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionModeShiftByMySelf(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionModeStatusByGameObj:  // t3 (0x401FDFB0), sp+0 (0x401FDFBC)
        return ::gamecore::SCRConditionModeStatusByGameObj(
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionModeStatusByMySelf:  // a0, sp+0
        return ::gamecore::SCRConditionModeStatusByMySelf(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionMyselfMotionCheck:  // a0, sp+0
        return ::gamecore::SCRConditionMyselfMotionCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                   reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOrientLapsedTime:  // a0 -> getSCRDataCtrlWork, f12
        return ::gamecore::SCRConditionOrientLapsedTime(
                   f12, reinterpret_cast<const char*>(
                            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOverAngryValue:  // a0, f12
        return ::gamecore::SCRConditionOverAngryValue(f12, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionOverMyselfLife:  // a0 -> SCRGetBossWork, f12
        return ::gamecore::SCRConditionOverMyselfLife(f12,
                                                      reinterpret_cast<const char*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPPPassageNum:  // a0, a1
        return ::gamecore::SCRConditionPPPassageNum(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), a1) ? 1
                                                                                                                   : 0;
    case fn::gamecore::SCRConditionPathStatus:  // a0 (tail j getPathStatus)
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionPathStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionPlayerInLost:  // a0 -> getSCRDataCtrlWork
        return ::gamecore::SCRConditionPlayerInLost(reinterpret_cast<const char*>(
                   ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPlayerInSight:  // a0 -> getSCRDataCtrlWork; lw +0x402C
        return static_cast<std::int32_t>(::gamecore::SCRConditionPlayerInSight(reinterpret_cast<const char*>(
            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))))));
    case fn::gamecore::SCRConditionPlayerRidingHorse:  // a0
        return ::gamecore::SCRConditionPlayerRidingHorse(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1
                                                                                                                    : 0;
    case fn::gamecore::SCRConditionPlayerTorch:  // a0 (tail j getTorchInfo)
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionPlayerTorch(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionVolumeCheckForPlayerPos:  // a0, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionVolumeCheckForPlayerPos(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), sp0));
    case fn::gamecore::SCRConditionBossCheck:  // t3
        return ::gamecore::SCRConditionBossCheck(reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3))) ? 1
                                                                                                                    : 0;
    case fn::gamecore::SCRConditionGPOrDPGroupIDChanged:  // a0, t3
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionGPOrDPGroupIDChanged(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                         reinterpret_cast<void*>(static_cast<std::uintptr_t>(t3))));
    case fn::gamecore::SCRConditionOverMyselfPartsLife:  // a0 -> getBossPartsLifeRatio, t1, f12
        return ::gamecore::SCRConditionOverMyselfPartsLife(
                   f12, reinterpret_cast<const char*>(static_cast<std::uintptr_t>(ctx)), static_cast<std::uint32_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessMyselfPartsLife:  // a0 -> getBossPartsLifeRatio, t1, f12
        return ::gamecore::SCRConditionLessMyselfPartsLife(
                   f12, reinterpret_cast<const char*>(static_cast<std::uintptr_t>(ctx)), static_cast<std::uint32_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionGameFlagCheckByGameObj:  // t3 (tail j gStatGobjDispGflagChk)
        return static_cast<std::int32_t>(::gamecore::SCRConditionGameFlagCheckByGameObj(
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t3))));
    case fn::gamecore::SCRConditionHorseInterestExec:  // a0
        return ::gamecore::SCRConditionHorseInterestExec(static_cast<std::uint32_t>(ctx)) ? 1 : 0;
    case fn::gamecore::SRCConditionHorseBossChackAll:  // reads no argument
        return ::gamecore::SRCConditionHorseBossChackAll() ? 1 : 0;
    case fn::gamecore::SCRConditionPPFinish:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionPPFinish(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionSwordFlareHitColAttr:  // t0, t1
        return ::gamecore::SCRConditionSwordFlareHitColAttr(static_cast<uint64_t>(t0), static_cast<uint64_t>(t1)) ? 1
                                                                                                                  : 0;
    case fn::gamecore::SCRConditionArrowParentOverNum:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionArrowParentOverNum(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), static_cast<int32_t>(a1)));
    case fn::gamecore::SCRConditionFallRockChack:  // a0
        return ::gamecore::SCRConditionFallRockChack(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1 : 0;
    case fn::gamecore::SCRConditionGPChanged:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionGPChanged(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionHardMode:  // reads no argument
        return static_cast<std::int32_t>(::gamecore::SCRConditionHardMode());
    case fn::gamecore::SCRConditionHintEqualPlayCount:  // a1, a0 -> getSCRDataCtrlWork
        return ::gamecore::SCRConditionHintEqualPlayCount(
                   static_cast<int>(a1), reinterpret_cast<const char*>(::gamecore::getSCRDataCtrlWork(
                                             reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionKameBattleAreaEscape:  // a0, t3
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionKameBattleAreaEscape(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                         reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t3))));
    case fn::gamecore::SCRConditionKameCrackAnimChack:  // a0
        return ::gamecore::SCRConditionKameCrackAnimChack(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionKameFallPatienceCunterCheck:  // a0
        return ::gamecore::SCRConditionKameFallPatienceCunterCheck(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionKameMoveTimeChack:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionKameMoveTimeChack(static_cast<int32_t>(ctx)));
    case fn::gamecore::SCRConditionKameNextAtkTime:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionKameNextAtkTime(static_cast<int32_t>(ctx)));
    case fn::gamecore::SCRConditionKameNextTime:  // a0, a1
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionKameNextTime(static_cast<int32_t>(ctx), static_cast<int32_t>(a1)));
    case fn::gamecore::SCRConditionKameWallCaseFlagChack:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionKameWallCaseFlagChack(static_cast<int32_t>(ctx)));
    case fn::gamecore::SCRConditionKirinIntervalOfMovement:  // a0, a1, a2
        return ::SCRConditionKirinIntervalOfMovement(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                     static_cast<std::int32_t>(a1), static_cast<int>(a2))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionLessMyselfWeakLife:  // a0, t1, f12
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionLessMyselfWeakLife(static_cast<int32_t>(ctx), static_cast<uint64_t>(t1), f12));
    case fn::gamecore::SCRConditionMyselfAddMotionCheck:  // a0, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionMyselfAddMotionCheck(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionMyselfWeakDamaged:  // a0, t1
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionMyselfWeakDamaged(static_cast<int32_t>(ctx), static_cast<uint64_t>(t1)));
    case fn::gamecore::SCRConditionOldModeStatusByMySelf:  // a0, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionOldModeStatusByMySelf(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
            reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionOverLengthXZPlayerFromGp:  // f12, a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionOverLengthXZPlayerFromGp(
            f12, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionOverRandomVal:  // f12, a0 -> getSCRDataCtrlWork
        return ::gamecore::SCRConditionOverRandomVal(
                   f12, reinterpret_cast<const char*>(
                            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)))))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionPPCheck:  // a0
        return ::gamecore::SCRConditionPPCheck(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1 : 0;
    case fn::gamecore::SCRConditionPlayerBossParentOverTime:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionPlayerBossParentOverTime(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), f12));
    case fn::gamecore::SCRConditionPlayerDamagedType:  // a0, sp+0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionPlayerDamagedType(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                      reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionPlayerParentRangeColAttr:  // a0, t0, t1, t2
        return static_cast<std::int32_t>(::gamecore::SCRConditionPlayerParentRangeColAttr(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), static_cast<int64_t>(t0),
            static_cast<int64_t>(t1), static_cast<int64_t>(t2)));
    case fn::gamecore::SCRConditionPlayerWaterIn:  // a0
        return ::gamecore::SCRConditionPlayerWaterIn(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))) ? 1 : 0;
    case fn::gamecore::SCRConditionReturnStartMyself:  // a0
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionReturnStartMyself(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionSendDamageToCollisionObject2:  // f12, f13, f14, a0, t0, t1
        return static_cast<std::int32_t>(::gamecore::SCRConditionSendDamageToCollisionObject2(
            f12, f13, f14, static_cast<int32_t>(ctx), static_cast<uint32_t>(t0), static_cast<uint32_t>(t1)));
    case fn::gamecore::SCRConditionSendDamageToCollisionObject3:  // a0, f12, f13, f14, t0, t1, t2, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionSendDamageToCollisionObject3(
            static_cast<int32_t>(ctx), f12, f13, f14, static_cast<uint64_t>(t0), static_cast<uint64_t>(t1),
            static_cast<uint64_t>(t2), reinterpret_cast<void*>(static_cast<std::uintptr_t>(t3))));
    case fn::gamecore::SCRConditionTargetAttrOfInside:  // a0, t0, t1
        return ::gamecore::SCRConditionTargetAttrOfInside(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                          static_cast<uint64_t>(t0), static_cast<uint64_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionTortoiseGeyserDamaged:  // a0
        return static_cast<std::int32_t>(
            ::SCRConditionTortoiseGeyserDamaged(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionTortoiseGeyserHitColAttr:  // a0, t0, t1
        return ::gamecore::SCRConditionTortoiseGeyserHitColAttr(
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)), static_cast<uint64_t>(t0),
                   static_cast<uint64_t>(t1))
                   ? 1
                   : 0;
    case fn::gamecore::SCRConditionWeaponHitAttr:  // a0, a1, a2, a3, t0, t1
        return static_cast<std::int32_t>(::gamecore::SCRConditionWeaponHitAttr(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a3))),
            static_cast<uint64_t>(t0), static_cast<uint64_t>(t1)));
    case fn::gamecore::SCREventConditionVolumeCheckByGameObj:  // t3, sp+0
        return static_cast<std::int32_t>(::gamecore::SCREventConditionVolumeCheckByGameObj(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(t3)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRFuncVolumeCheckByGameObj:  // a0, t3, sp+0
        return static_cast<std::int32_t>(
            ::gamecore::SCRFuncVolumeCheckByGameObj(reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx)),
                                                    reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t3)),
                                                    reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0))));
    case fn::gamecore::SCRConditionBossDeathLoopMotion:  // reads no argument
        return static_cast<std::int32_t>(::SCRConditionBossDeathLoopMotion());
    case fn::gamecore::SCRConditionBossDeathStartMotion:  // reads no argument
        return static_cast<std::int32_t>(::SCRConditionBossDeathStartMotion());
    case fn::gamecore::SRCConditionHorseHitColChack:  // a0
        return ::gamecore::SRCConditionHorseHitColChack(static_cast<uint32_t>(ctx)) ? 1 : 0;
    case fn::gamecore::SCRConditionOverDistanceToBossWorldXZ:  // f12, a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionOverDistanceToBossWorldXZ(
            f12, reinterpret_cast<void*>(static_cast<std::uintptr_t>(ctx))));
    case fn::gamecore::SCRConditionAttainRange:  // a0, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionAttainRange(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a3))),
            static_cast<int>(sp0)));
    case fn::gamecore::SCRConditionCheckBuryingWormCtrl:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionCheckBuryingWormCtrl(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionCheckGameClearCnt:  // a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionCheckGameClearCnt(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1));
    case fn::gamecore::SCRConditionCheckGameObjLwsPlayMode:  // a1, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionCheckGameObjLwsPlayMode(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1,
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionChkDisplayOmakeCompleteAlert:  // a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionChkDisplayOmakeCompleteAlert(a1));
    case fn::gamecore::SCRConditionDPGroupIDChanged:  // a0, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionDPGroupIDChanged(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionDamagedPosRight:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionDamagedPosRight(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionEyeModeLapsedTime:  // a0 -> getSCRDataCtrlWork, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionEyeModeLapsedTime(
            f12, reinterpret_cast<const char*>(
                     ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ctx))))));
    case fn::gamecore::SCRConditionGetOmakeFlag:  // a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionGetOmakeFlag(a1));
    case fn::gamecore::SCRConditionHorseControlModeCheck:  // sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionHorseControlModeCheck(
            static_cast<std::int32_t>(ctx), a1, a2, a3,
            reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sp0)))));
    case fn::gamecore::SCRConditionHorseMotionCheck:  // sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionHorseMotionCheck(
            static_cast<std::int32_t>(ctx), a1, a2, a3,
            reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sp0)))));
    case fn::gamecore::SCRConditionHorseParentColAttr:  // t0, t1
        return static_cast<std::int32_t>(::gamecore::SCRConditionHorseParentColAttr(
            static_cast<std::int32_t>(ctx), a1, a2, a3, static_cast<uint64_t>(t0), t1));
    case fn::gamecore::SCRConditionKnightGetStandKeyFlag:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionKnightGetStandKeyFlag(static_cast<std::int32_t>(ctx)));
    case fn::gamecore::SCRConditionLeoCheckArmorBroken:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionLeoCheckArmorBroken(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionMyselfLessGlobalY:  // a0, f12
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionMyselfLessGlobalY(static_cast<std::int32_t>(ctx), f12));
    case fn::gamecore::SCRConditionMyselfOverGlobalY:  // a0, f12
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionMyselfOverGlobalY(static_cast<std::int32_t>(ctx), f12));
    case fn::gamecore::SCRConditionMyselfPartsDamaged:  // a0, t1 -> getBossPartsCurDamage
        return static_cast<std::int32_t>(::gamecore::SCRConditionMyselfPartsDamaged(
            ::gamecore::getBossPartsCurDamage(ctx, static_cast<uint32_t>(t1))));
    case fn::gamecore::SCRConditionNaragaBodyRot:  // a0, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionNaragaBodyRot(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<const uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionNargaPlayerDamage:  // a0
        return static_cast<std::int32_t>(::gamecore::SCRConditionNargaPlayerDamage(static_cast<uint32_t>(ctx)));
    case fn::gamecore::SCRConditionNargaStruggleStart:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionNargaStruggleStart(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12));
    case fn::gamecore::SCRConditionNargaWallCheck2:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionNargaWallCheck2(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12));
    case fn::gamecore::SCRConditionNargaWallCheck:  // a0, a1
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionNargaWallCheck(reinterpret_cast<intptr_t>(reinterpret_cast<void*>(
                                                       static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))),
                                                   a1));
    case fn::gamecore::SCRConditionNargaWallNear:  // a0, t0, t1
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionNargaWallNear(reinterpret_cast<intptr_t>(reinterpret_cast<void*>(
                                                      static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))),
                                                  a1, a2, a3, static_cast<uint64_t>(t0), static_cast<uint64_t>(t1)));
    case fn::gamecore::SCRConditionNextPointEventID:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionNextPointEventID(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            static_cast<short>(a1)));
    case fn::gamecore::SCRConditionNowPassagePointEventID:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionNowPassagePointEventID(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            static_cast<short>(a1)));
    case fn::gamecore::SCRConditionOverGameWork:  // a1, a2
        return static_cast<std::int32_t>(::gamecore::SCRConditionOverGameWork(a1, a2));
    case fn::gamecore::SCRConditionPathPassageNumOver:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionPathPassageNumOver(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1));
    case fn::gamecore::SCRConditionPlayerLessGlobalY:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionPlayerLessGlobalY(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12));
    case fn::gamecore::SCRConditionPlayerParentColAttrAndEquipmentCheck:  // a0, t0, t1, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionPlayerParentColAttrAndEquipmentCheck(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3))),
            static_cast<uint64_t>(t0), static_cast<uint64_t>(t1)));
    case fn::gamecore::SCRConditionPoseidonDamageCoreTime:  // a0, f12
        return static_cast<std::int32_t>(
            ::gamecore::SCRConditionPoseidonDamageCoreTime(f12, static_cast<std::int32_t>(ctx)));
    case fn::gamecore::SCRConditionPoseidonGetPlayerTerrLog:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionPoseidonGetPlayerTerrLog(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1));
    case fn::gamecore::SCRConditionPoseidonGetRevolutionRayChack:  // a0 -> GetSCRCharaAIWorkPtr
        return static_cast<std::int32_t>(::gamecore::SCRConditionPoseidonGetRevolutionRayChack(static_cast<const char*>(
            ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ctx))))));
    case fn::gamecore::SCRConditionPoseidonLessDistanceToGameobjWolrdXZ:  // f12, t3
        return static_cast<std::int32_t>(::gamecore::SCRConditionPoseidonLessDistanceToGameobjWolrdXZ(
            f12, reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionPoseidonMissAttackCheck:  // a0 -> GetSCRCharaAIWorkPtr
        return static_cast<std::int32_t>(::gamecore::SCRConditionPoseidonMissAttackCheck(static_cast<const char*>(
            ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(ctx))))));
    case fn::gamecore::SCRConditionSendDamageToCollisionObject:  // a0, f12, t0, t1
        return static_cast<std::int32_t>(::gamecore::SCRConditionSendDamageToCollisionObject(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12,
            static_cast<int32_t>(t0), static_cast<int32_t>(t1)));
    case fn::gamecore::SCRConditionUnageBossNotParentTime:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionUnageBossNotParentTime(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12));
    case fn::gamecore::SCRConditionUnagiCheckAttackLine:  // a0, t3
        return static_cast<std::int32_t>(::SCRConditionUnagiCheckAttackLine(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionUnagiSelectAttackLine:  // a0, t3
        return static_cast<std::int32_t>(::SCRConditionUnagiSelectAttackLine(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t3)))));
    case fn::gamecore::SCRConditionUnagiDamageCheck:  // a0, a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionUnagiDamageCheck(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1));
    case fn::gamecore::SCRConditionVolumeCheckForPointPos:  // a0, a1, sp+0
        return static_cast<std::int32_t>(::gamecore::SCRConditionVolumeCheckForPointPos(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))), sp0));
    case fn::gamecore::SCRConditionYamoriBBellyDamageCheck:  // a0, a1
        return static_cast<std::int32_t>(::SCRConditionYamoriBBellyDamageCheck(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), a1));
    case fn::gamecore::SCRConditionYamoriBChangeAttainPointForAttack:  // a0, a2
        return static_cast<std::int32_t>(::SCRConditionYamoriBChangeAttainPointForAttack(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2)))));
    case fn::gamecore::SCRConditionYamoriBDamageCheckBackL:  // a0
        return static_cast<std::int32_t>(::SCRConditionYamoriBDamageCheckBackL(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionYamoriBDamageCheckBackR:  // a0
        return static_cast<std::int32_t>(::SCRConditionYamoriBDamageCheckBackR(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionYamoriBDamageCheckFrontL:  // a0
        return static_cast<std::int32_t>(::SCRConditionYamoriBDamageCheckFrontL(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionYamoriBDamageCheckFrontR:  // a0
        return static_cast<std::int32_t>(::SCRConditionYamoriBDamageCheckFrontR(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx)))));
    case fn::gamecore::SCRConditionYamoriBLessBellyDamageProgress:  // a0, f12
        return static_cast<std::int32_t>(::SCRConditionYamoriBLessBellyDamageProgress(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(ctx))), f12));
    case fn::gamecore::SCREventConditionPlayerRidingHorse:  // reads no argument
        return static_cast<std::int32_t>(::gamecore::SCREventConditionPlayerRidingHorse());
    case fn::gamecore::SCRConditionSoundSignal:  // a1
        return static_cast<std::int32_t>(::gamecore::SCRConditionSoundSignal(ctx, static_cast<uint32_t>(a1)));
    case fn::gamecore::SCRConditionCheckAngleToNextPoint:  // a0, f12
        return static_cast<std::int32_t>(::gamecore::SCRConditionCheckAngleToNextPoint(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(ctx)), f12));
    default:
        break;
    }
    static std::uint32_t s_seen[32] = {};
    static int s_seenN = 0;
    for (int i = 0; i < s_seenN; ++i)
        if (s_seen[i] == ps2CodeWord)
            return 0;
    if (s_seenN < 32)
        s_seen[s_seenN++] = ps2CodeWord;
    std::fprintf(stderr,
                 "[scr-cond-seam] UNMAPPED predicate word 0x%08x (ctx=0x%08x a1=0x%08x "
                 "a2=0x%08x a3=0x%08x t0=0x%08x) -- answers 0\n",
                 static_cast<unsigned>(ps2CodeWord), static_cast<unsigned>(ctx), static_cast<unsigned>(a1),
                 static_cast<unsigned>(a2), static_cast<unsigned>(a3), static_cast<unsigned>(t0));
    return 0;
}

namespace gamecore {
inline void SCRFuncSubFunc(intptr_t param1, intptr_t funcId);  // 0x401F6128
inline void SCRFuncHorseStandRundmSendkey(void* obj, std::uint64_t condRef, float w1, float w2, float w3,
                                          float w4);  // 0x40155108
inline void SCRFuncHorseBossCircumferenceMain(uint8_t* scriptObj, float baseRadius, float lowerBound, float upperBound,
                                              float heightOffset);                                // horse/horse.h
inline void SCRFuncSetAttainPlayer(void* ctx, float yOffset);                                     // 0x401F5188
inline void SCRFuncConditionSendKey(void* selfObj, uint64_t condRef, uint32_t stackRef);          // 0x401F5EB8
inline void SRCFuncHorseAngleFromPlayerToHorse(std::int32_t selfObj);                             // 0x401548A0
inline void SCRFuncHorseForceScriptKey(void* scriptObj, uint32_t* packedRef);                     // 0x40154658
inline void SRCFuncHorseRayHitColAttr(std::int32_t objHandle, float fwdScale, float pitchScale);  // 0x40154B08
inline void SCRFuncConditionStillnessTimerSet(float timerValue, void* obj, uint64_t condRef,
                                              uint64_t funcRef);                                         // 0x40154E68
inline void SCRFuncFromHorceToPlayerSendKey(void* scriptObj, void* a1, void* a2, void* a3, void* arg5);  // 0x40154D68
inline void SCRFuncConditionExecFunc(void* selfObj, uint64_t condRef, uint64_t funcRef);                 // 0x401F60D0
inline void SCRFuncChangeSegmentVariation(void* obj, int segVariation);                                  // 0x401F7F50
inline void SCRFuncStartEventDemo(void* obj, int32_t flagId, int32_t lwsMode, int64_t spawnChild, uint32_t lwsRef,
                                  uint32_t bgmRef, uint32_t condRef, uint32_t condListRef, float duration,
                                  float activeFlagId, float clsFlagId, float gateFlags);  // 0x40218018
inline void SCRFuncBootBoss();                                                            // 0x401F6A60
inline void SCRFuncForceRenewLastPos(void* ctx);                                          // 0x401F77A8
inline void SCRFuncForceSetPerceptionWork(void* selfObj);                                 // 0x401F7778
inline void SCRFuncMinoASetTemporaryTarget(void* scrWork, float distance, float yOffset);
inline void SCRFuncMinoBSetTemporaryTarget(void* scrWork, float distance, float yOffset, std::uint64_t attrMask,
                                           std::uint64_t attrValue);  // RETAIL 0x401687B8
inline void SCRFuncMinoBCanossaWallBreak(void* scrWork, void* refSlot, const uint32_t* judgeResource,
                                         uint8_t* subRefObj, float distance);  // RETAIL 0x40168A58
inline void SCRFuncMinoCSetTemporaryTarget(void* scrWork, float distOther, float distWallB, float distWallA,
                                           std::uint64_t attrMask, std::uint64_t attrValue);  // RETAIL 0x401697A8
inline void SCRFuncMinoCTargetWallReset(void* ctx);                                           // RETAIL 0x4016A148
inline void SCRFuncMinoCAtkCountInit(void* obj);                                              // RETAIL 0x4016A168
inline void SCRFuncMinoCAddAtkCount(void* obj);                                               // RETAIL 0x4016A188
inline void SCRFuncMinoCSetPlayerInCorridorFlag(void* ctx);                                   // RETAIL 0x4016A260
inline void SCRFuncMinoCResetPlayerInCorridorFlag(void* ctx);                                 // RETAIL 0x4016A288
inline void SCRFuncParentRelateInit(void* ctx);                                               // 0x401F6CB0
inline void SCRFuncParentRelateMain(uint64_t selfObj, uint32_t* parentRelateRef);             // 0x401F6CD8
inline void SCRFuncSegmentLoadRequestByMyself(void* selfObj, void* stageStrPtr);              // 0x401F7DE0
inline void SCRFuncSegmentUnloadRequest(void* stageStrPtr);                                   // 0x401F7E38
inline void SCRFuncSetAngryValue(float value, void* scriptObj);                               // 0x401F7610
inline void SCRFuncSetAttainLostPlayerPos(void* ctx, float yOffset);                          // 0x401F5238
inline void SCRFuncSetAttainNearPlayerPoint(void* ctx, float yOffset);                        // 0x401F5570
inline void SCRFuncSetAttainNowPlayerPos(void* ctx, float yOffset);                           // 0x401F51E8
inline void SCRFuncSetAttainPlayerGroundPos(void* ctx, float heightOffset);                   // 0x401F5328
inline void SCRFuncSetAttakIKPosForMotionCheck(uint64_t charaObj, uint32_t* motionRef);       // 0x401F6BF8
inline void SCRFuncSetGameFlag(intptr_t param1, intptr_t flagId);                             // 0x401F6BB0
inline void SCRFuncSetGripDamage(void* ctx, float gripDamageRate);                            // 0x401F7F90
inline void SCRFuncUpdatePathSystem(uint64_t selfObj);                                        // 0x401F54D0
void* GetSCRCharaAIWorkPtr(void* obj);                                                        // 0x401872F0
inline void SCRFuncAddAngryValue(void* ctx, float angryDelta);                                // 0x401F7638
inline void SCRFuncInputRotateMotionKey(uint32_t obj, float input_scale);                     // 0x401F61F8
inline void SCRFuncSetAttainHitPosByWayCollision(void* ctx, float scaleFactor);               // 0x401F7558
inline void SCRFuncSetDPGroupID(void* selfObj, void* dpRelateRef);                            // 0x401F5120
inline void SCRFuncStartGameObjectLWS(int playMode, std::int32_t setGameFlag, uint32_t* gameObjRef);  // 0x401F6728
inline void SCRFuncAttackCancelForOneBoneRay(void* obj, uint64_t a3Word, uint64_t t0Word, float radius, float localX,
                                             float localY, float localZ, uint32_t* boneRef,
                                             uint32_t* keyRef);  // 0x401F5B38
inline void SCRFuncKnightParentMoveControlScriptKey(float shakeStopTime, float extendTime, float stopTime,
                                                    uint64_t selfObj);       // 0x4015A798
inline void SCRFuncKnightSetStand(char* aiWork);                             // 0x4015ACA8
inline void SCRFuncKnightSetWalk(char* aiWork);                              // 0x4015ACD0
inline void SCRFuncKnightSetShakeStop(char* aiWork);                         // 0x4015AD08
inline void SCRFuncHorseInterestInit(void* scriptObj);                       // 0x40154268
inline void SCRFuncHorseInterestMain(uint32_t obj, uint32_t* interestMeta);  // 0x40154298
inline void SCRFuncYamoriAdjustment(void* scriptObj, float frame,
                                    uint32_t packedRef);  // gamecore/boss/yamori_wind_attack.h
inline void SCRFuncYamoriBProgramRotForWindAttack(void* scriptObj, uint32_t packedRef, float rotDeg, float aimReach,
                                                  float attainOffset);  // 0x401B6848
inline void SCRFuncProgramRotInputForGP(void* obj, float thresholdDeg, float keep, uint32_t refWalk,
                                        uint32_t refNext);  // gamecore/script/scr_func/rotate_input_cmds.h
inline void SCRFuncYamoriBSendKLeftStandUpLey(void* obj,
                                              uint32_t ctrlRef);         // gamecore/player/player_expression_type2.h
inline void SCRFuncBirdInputRotateMotionKey(void* obj, float angleDeg);  // gamecore/boss/bird/bird_boss_scr_funcs.h
inline void SCRFuncResetAcceleParamWormCtrlParam(void* obj);             // gamecore/boss/narga_float.h
inline void SCRFuncSetAcceleParamWormCtrlParam(void* obj, float param1, float param2,
                                               float param3);  // gamecore/boss/narga_float.h
inline void SCRFuncPoseidonParallelTrans(float angleDeg, float orbitRadius, float probeLength, uint64_t selfObj,
                                         uintptr_t checkPlayerRay, uintptr_t lowRay);  // gamecore/boss/poseidon.h
inline void SCRFuncRegressFromPlayer(uint32_t* scrWork,
                                     float threshold);  // gamecore/script/scr_func/regress_from_player.h
inline void SCRFuncHorseEscapeFromBossMain(uint8_t* obj, float minDistance, float maxDistance,
                                           float escapeScale);    // gamecore/horse/horse.h
inline void SCRFuncCerberusSetPlayerParentObj(uint64_t selfObj);  // gamecore/boss/cerberus.h
inline void SCRFuncPoseidonModifyGP2AttainPos(uint64_t selfObj);  // gamecore/boss/poseidon.h
inline void SCRFuncSetAttainMyselfFrontPos(uint8_t* scriptContext,
                                           float distance);  // gamecore/script/scr_func/attain_pos_cmds.h
inline void SCRFuncSetAttainNearMyselfPoint(float yOffset,
                                            uint64_t selfObj);  // gamecore/script/scr_func/attain_pos_cmds.h
inline void SCRFuncUnageSetAttackPos(uint64_t selfObj,
                                     int64_t attackKind);  // gamecore/script/scr_func_unage_set_attack_pos.h
inline void SCREventFuncSetGripDamage(float damage);       // gamecore/script/scr_func/sound_cmds.h
inline void SCRFuncSetPlayerAttainForHorse(void* obj, int32_t pointTypeId, int32_t, uint64_t colStatusMask,
                                           uint64_t colStatusValue);  // gamecore/horse/scr_horse_conditions.h
inline void SCRFuncOutsideSendKeyToGameObj(uint32_t* gameObjRef,
                                           uint32_t* packedRef);  // gamecore/script/scr_func/gameobj_key_cmds.h
inline void SCRFuncSetAttainPosForEscapeToPlayer(void* ctx, float angleDeg,
                                                 float minDist);                // gamecore/script/scr_ai_callbacks.h
inline void SCRFuncHorseBossDetectStop(void* obj);                              // gamecore/horse/horse.h
inline void SCRFuncHorseEscapeFromBoss(void* scriptObj, float escapeDistance);  // gamecore/horse/horse.h
inline void SCRFuncHorseStandByFlag(void*, int32_t flag);                       // gamecore/horse/horse.h
inline void SCRFuncHorseAdvertisFlag(uint32_t obj, int32_t flag);               // gamecore/horse/scr_horse_conditions.h
inline void SCRFuncUnageMainBossNotParentTime(void* obj,
                                              uint32_t* focusDefRef);  // gamecore/script/scr_func/unage_cmds.h
inline void SCRFuncUnageInitBossNotParentTime(void* obj);              // gamecore/script/scr_func/unage_cmds.h
inline void SCRFuncUnageIncTblIdx(void* obj);                          // gamecore/script/scr_func/unage_cmds.h
inline void SCRFuncTortoiseGeyserDamagedMain(void* selfObj, uint32_t* geyserRef);  // gamecore/boss/tortoise.h
inline void SCRFuncStartGameObjectLWSCheckStatus(int playMode, std::int32_t setGameFlag,
                                                 uint32_t* gameObjRef);  // gamecore/script/scr_func/gameobj_lws_cmds.h
inline void SCRFuncSetWorkIKAttainVector(void* obj);                     // gamecore/boss/worm/worm_ctrl_work_setters.h
inline void SCRFuncSetRotColCheckWormCtrlParam(void* scriptCtx,
                                               int32_t param);  // gamecore/boss/worm/worm_ctrl_work_setters.h
inline void SCRFuncSetPlayerAttainDir(void* scriptContext);     // gamecore/script/scr_player_attain_conditions.h
inline void SCRFuncSetPerceptionParam(void* ctx,
                                      uint32_t* perceptionParamRef);  // gamecore/script/scr_func/set_perception_param.h
inline void SCRFuncSetObstacleWormCtrl(void* scriptCtx, int32_t param);  // gamecore/boss/worm/worm_ctrl_work_setters.h
inline void SCRFuncSetNextRouteMaxAngle(intptr_t param1,
                                        float angle);  // gamecore/script/script_tasks/line_route_cmds.h
inline void SCRFuncSetMiddleTargetWormCtrlParam(void* scriptCtx,
                                                int param);  // gamecore/boss/worm/worm_ctrl_work_setters.h
inline void SCRFuncSetDistByHorseForWormCtrl(float distThreshold1, float distThreshold2, float maxDist,
                                             uint8_t* scrWork,
                                             uint8_t* wormWork);  // gamecore/boss/worm/worm_scr_params.h
inline void SCRFuncSetDispFlagGameObj(int dispFlag,
                                      uint32_t* gameObjRef);  // gamecore/script/scr_func/set_disp_flag_game_obj.h
inline void SCRFuncSetCreateTempAttain(void* scriptContext,
                                       void* param);                   // gamecore/script/scr_player_attain_conditions.h
inline void SCRFuncSetAttainRange(void* selfObj, uint32_t* rangeRef);  // gamecore/script/scr_func/attain_pos_cmds.h
inline void SCRFuncSetAttainPlayerPosAndGlobalY(void* ctx,
                                                float globalY);  // gamecore/script/scr_func/attain_pos_cmds.h
inline void SCRFuncSetAttainLostPlayerPosGlobalY(void* scriptContext,
                                                 float globalY);  // gamecore/script/scr_player_attain_conditions.h
inline void SCRFuncResetWormCtrlParam(void* ctx);                 // gamecore/boss/worm/worm_scr_params.h
inline void SCRFuncPoseidonToothMiRTexAnimStrat(void* obj);       // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonToothMiRTexAnimEnd(void* obj);         // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonToothMiLTexAnimStrat(void* obj);       // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonToothMiLTexAnimEnd(void* obj);         // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonToothMiFTexAnimStrat(void* obj);       // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonToothMiFTexAnimEnd(void* obj);         // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonSetPlayerTerrLog(void* selfObj, int terrLog);  // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonResetRevolutionDirection(void* obj);           // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonResetPlayerTerrLog(void* obj);                 // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonMissAttackInit(char* aiWork, int32_t count);   // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonMissAttackAdd(char* aiWork);                   // gamecore/boss/poseidon.h
inline void SCRFuncPoseidonAngryCountInit(int32_t obj);                   // gamecore/boss/poseidon.h
inline void SCRFuncNargaWallCheckMain(void* obj, float f12, float f13, float f14, float f15);  // gamecore/boss/narga.h
inline void SCRFuncNargaSetWallAttainPos(void* scriptCtx, float distance);                     // gamecore/boss/narga.h
inline void SCRFuncNargaSetWallAttainDir(void* scriptCtx);                                     // gamecore/boss/narga.h
inline void SCRFuncNargaSetPlayerDamage(void* scriptCtx, int32_t damageValue);                 // gamecore/boss/narga.h
inline void SCRFuncNargaSetPlayerAttainmentPos(void* obj, float distThreshold);                // gamecore/boss/narga.h
inline void SCRFuncNargaPlayerStop();                                                          // gamecore/boss/narga.h
inline void SCRFuncNargaFloatMain(void* obj, float minHeight, float maxHeight,
                                  float duration);                      // gamecore/boss/narga.h
inline void SCRFuncLineUnsetRoute(void* selfObj, int16_t lineEventId);  // gamecore/script/scr_func/line_unset_route.h
inline void SCRFuncLineSetRoute(intptr_t param1, int16_t lineId);  // gamecore/script/script_tasks/line_route_cmds.h
inline void SCRFuncKameSetTemporaryTarget(void* scrWork, float scaleParam,
                                          float distParam);  // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncKameSetMissileRadius(void* obj, float scatterWide, float scatterMid, float scatterNarrow,
                                        float atTarget);        // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncKameNextAtkTimeMain(void* ctx);              // gamecore/boss/kame_boss.h
inline void SCRFuncKameNextAtkTimeInit(void* ctx, float time);  // gamecore/boss/kame_boss.h
inline void SCRFuncKameMoveTimeSet(void* ctx, float time);      // gamecore/boss/kame_boss.h
inline void SCRFuncKameMoveTimeReset(void* obj);                // gamecore/script/scr_func/kame_move_time_reset.h
inline void SCRFuncKameMoveTimeMain(void* ctx);                 // gamecore/script/scr_condition/kame_move_time_main.h
inline void SCRFuncKameFallPatienceCunterMain(void* obj);       // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncKameFallPatienceCunterInit(void* obj, float patience,
                                              float patienceBonus);  // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncKameFallPatienceCunterEnd(void* obj);             // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncKameDemoFlagSet(void* ctx);                       // gamecore/demo/demo_common.h
inline void SCRFuncKameDemoFlagReset(void* ctx);                     // gamecore/demo/demo_common.h
inline void SCRFuncKameCrackAnimMain(void* obj);                     // gamecore/script/scr_func/kame_cmds.h
inline void SCRFuncDamageSendFunc(void* obj, uint64_t, uint64_t, int64_t attrMask, int64_t attrValue, uint64_t,
                                  uint32_t* damageRef);  // gamecore/script/scr_condition_send_damage.h
inline void SCRFuncChangedColDamageOn(uint64_t colAttrMask, uint64_t colAttrMatch,
                                      uint32_t* collisionRef);  // gamecore/script/scr_func/col_damage_cmds.h
inline void SCRFuncChangedColDamageOff(uint64_t colAttrMask, uint64_t colAttrMatch,
                                       uint32_t* collisionRef);  // gamecore/script/scr_func/col_damage_cmds.h
inline void SCRFuncBirdSetAttainFarPosForPathData(intptr_t obj, intptr_t event1,
                                                  intptr_t event2);  // gamecore/boss/bird/bird_ctrl_work_setters.h
inline void SCRFuncBirdInitRotMode(void* obj);                       // gamecore/boss/bird/bird_boss_scr_funcs.h
inline void SCRConditionPoseidonDamageFlagSet(void* obj);            // gamecore/boss/poseidon.h
inline void SCRConditionPoseidonDamageFlagReset(void* obj);          // gamecore/boss/poseidon.h
inline void SCRConditionPoseidonDamageCoreTimeMain(int32_t obj);     // gamecore/boss/poseidon.h
inline void SCRCerberusArmorBroken(int32_t obj);                     // gamecore/boss/cerberus.h
inline void SCRFuncStartStageLayoutLWS(uint64_t obj, int playMode, std::int32_t setGameFlag,
                                       uint32_t* layoutRef);  // gamecore/stage/start_stage_layout_lws.h
inline int32_t
SCRFuncSetMyselfMotionSpeedRatio(float speedRatio,
                                 char* objData);  // gamecore/script/scr_func/set_myself_motion_speed_ratio.h
inline void SCRFuncSetGpCalcDist(void* ctx, float gpCalcDist);  // gamecore/script/scr_func/set_gp_calc_dist.h
inline void SCRFuncSetAutoBossGazePos();                        // gamecore/boss/boss_script_cmds.h
inline void SCRFuncSetAttainPointPosForEventID(
    uint64_t selfObj, uint64_t eventId);  // gamecore/script/scr_func/attain_pos_parallel_trans_and_hitpos_cmds.h
inline void SCRFuncSetAttainMyselfPosAndGlobalY(void* obj,
                                                float globalY);  // gamecore/script/scr_func/attain_pos_cmds.h
inline void SCRFuncSendKeyToGameObj(uint32_t* gameObjRef,
                                    uint32_t* packedRef);          // gamecore/script/scr_func/gameobj_key_cmds.h
inline void SCRFuncSegmentLoadWait(void* stageStrPtr);             // gamecore/script/scr_func/segment_load_cmds.h
inline void SCRFuncResetPathSystem(void* ctx);                     // gamecore/script/scr_func/path_system.h
inline void SCRFuncResetKeyToGameObj(uint32_t* gameObjRef);        // gamecore/script/scr_func/gameobj_key_cmds.h
inline void SCRFuncLineCut(intptr_t param1, intptr_t lineId);      // gamecore/script/scr_func/event_line_cmds.h
inline void SCRFuncLineConnect(intptr_t param1, intptr_t lineId);  // gamecore/script/scr_func/event_line_cmds.h
inline void SCRFuncLineAllReset(void* ctx);                        // gamecore/script/scr_func/event_line_cmds.h
inline void SCRFuncBirdSetLandingPos(void* selfObj, void* startEventId,
                                     void* endEventId);  // gamecore/boss/bird/bird_boss_scr_funcs.h
inline void SCRFuncBirdSetAttainPosForPathData(intptr_t obj, intptr_t event1,
                                               intptr_t event2);  // gamecore/boss/bird/bird_boss_scr_funcs.h
inline void SCRFuncBirdSetAttainNearPosForPathData(intptr_t obj, intptr_t event1,
                                                   intptr_t event2);  // gamecore/boss/bird/bird_boss_scr_funcs.h
inline void
SCRFuncAttackCancelForTwoBoneRay(uint64_t charaObj, uint64_t unreadA1, uint64_t unreadA2, uint64_t filterArg0,
                                 uint64_t filterArg1, uint64_t unreadT1, uint32_t* focusRef1, uint32_t* focusRef2,
                                 uint32_t* ctrlStatusRef);  // gamecore/script/scr_func/bone_ray_attack_cmds.h
}  // namespace gamecore
inline void SCRFuncKirinCameraNeckDownIdReset(int32_t obj);     // gamecore/boss/kirin.h
inline void SCRFuncKirinCameraNeckDownIdSet(int32_t obj);       // gamecore/boss/kirin.h
inline void SCRFuncKirinFallRockMain(void* obj);                // gamecore/boss/kirin.h
inline void SCRFuncKirinFallRockTimerSetFlagOff(char* aiWork);  // gamecore/boss/kirin.h
inline void SCRFuncKirinFallRockTimerSetFlagOn(char* aiWork);   // gamecore/boss/kirin.h
inline void SCRFuncUnagiResetSelfColiForPath(void* obj);        // gamecore/boss/eel.h
inline void SCRFuncUnagiSetAttackParam0(void* obj, float attack0, float attack1, float attack2,
                                        float attack3);                                        // gamecore/boss/eel.h
inline void SCRFuncUnagiSetAttackParam1(void* obj, float param1, float param2, float param3);  // gamecore/boss/eel.h
inline void SCRFuncUnagiSetPlayerGazePos(void* obj);                                           // gamecore/boss/eel.h
inline void SCRFuncUnagiSetSelfColiForPath(void* obj);                                         // gamecore/boss/eel.h
inline void SCRFuncYamoriBAimInit(void* obj, float, float reach);                              // gamecore/boss/yamori.h
inline void SCRFuncYamoriBDamageCheckInit(void* obj);                                          // gamecore/boss/yamori.h
inline void SCRFuncYamoriBGounrdAttackMain(uint64_t selfObj);                                  // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetAttackPosAndGazePosInit(void* obj);                               // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetBellyDamageInitWork(void* obj);                                   // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetBellyDamageParam(void* obj, float param);                         // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetBreathVolume(void* obj, uint32_t volume);                         // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetCalcPosOffset(void* obj, float param);                            // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetRandomRadius2(void* obj, float param1, float param2);             // gamecore/boss/yamori.h
inline void SCRFuncYamoriBUnsetRandom(void* obj);                                              // gamecore/boss/yamori.h
inline void SCRFuncUnagiThunder(float thunderHeight, uint64_t selfObj);                        // gamecore/boss/eel.h
inline void SCRFuncYamoriBSetAttainPointForAttack(uint64_t selfObj, uint64_t unreadA1,
                                                  uint64_t useLastPlayerPos);  // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetAttainPos(uint8_t* selfObj, uint8_t*,
                                       uint8_t* useLastPlayerPos);              // gamecore/boss/yamori_attack_pos.h
inline void SCRFuncYamoriBSendFallKey(uint64_t selfObj);                        // gamecore/boss/yamori.h
inline void SCRFuncYamoriBDamageCheckMain(float expireTime, uint64_t selfObj);  // gamecore/boss/yamori.h
inline void SCRFuncYamoriBSetAttackPosAndGazePosMain(void* obj, int32_t billboardA2, int32_t billboardA3, float reload,
                                                     float reach, float lift,
                                                     uint32_t ctrlRef);  // gamecore/boss/yamori_attack_pos.h
inline void SCRFuncYamoriBSetAttainPointForWindAttack(float pushDistance, uint64_t selfObj);  // gamecore/boss/yamori.h
inline void SCRFuncKirinCaveFallRockLWSLoad(void* obj, uint32_t rockRef);                     // gamecore/boss/kirin.h
inline void SCRFuncKirinSlopeFallRockLWSLoad(uint8_t* selfObj, uint32_t* rockLayoutRef);      // gamecore/boss/kirin.h
extern "C" inline void aomcc_scr_execBaseFuncRecord(std::uint32_t ps2CodeWord, void* ctx, std::int32_t a1,
                                                    std::int32_t a2, std::int64_t a3, std::int64_t t0, std::uint32_t t1,
                                                    std::uint32_t t2, std::uint32_t t3, std::uint32_t sp0, float f12,
                                                    float f13, float f14, float f15) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::SCRFuncSubFunc:  // a0, t3
        ::gamecore::SCRFuncSubFunc(reinterpret_cast<intptr_t>(ctx), static_cast<intptr_t>(t3));
        return;
    case fn::gamecore::SCRFuncHorseStandRundmSendkey:  // a0, t2, f12..f15
        ::gamecore::SCRFuncHorseStandRundmSendkey(ctx, t2, f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncHorseBossCircumferenceMain:  // a0, f12..f15
        ::gamecore::SCRFuncHorseBossCircumferenceMain(static_cast<uint8_t*>(ctx), f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncSetAttainPlayer:  // a0, f12
        ::gamecore::SCRFuncSetAttainPlayer(ctx, f12);
        return;
    case fn::gamecore::SCRFuncConditionSendKey:  // a0, t2, sp+0
        ::gamecore::SCRFuncConditionSendKey(ctx, t2, sp0);
        return;
    case fn::gamecore::SRCFuncHorseAngleFromPlayerToHorse:  // a0
        ::gamecore::SRCFuncHorseAngleFromPlayerToHorse(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncHorseForceScriptKey:  // a0, sp+0
        ::gamecore::SCRFuncHorseForceScriptKey(ctx, reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SRCFuncHorseRayHitColAttr:  // a0, f12, f13
        ::gamecore::SRCFuncHorseRayHitColAttr(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(ctx)), f12,
                                              f13);
        return;
    case fn::gamecore::SCRFuncFromHorceToPlayerSendKey:  // a0 (unread), sp+0
        ::gamecore::SCRFuncFromHorceToPlayerSendKey(ctx, nullptr, nullptr, nullptr,
                                                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncConditionStillnessTimerSet:  // a0, f12, t2, t3
        ::gamecore::SCRFuncConditionStillnessTimerSet(f12, ctx, t2, t3);
        return;
    case fn::gamecore::SCRFuncConditionExecFunc:  // a0, t2, t3
        ::gamecore::SCRFuncConditionExecFunc(ctx, t2, t3);
        return;
    case fn::gamecore::SCRFuncChangeSegmentVariation:  // a1 (0x401F7F60)
        ::gamecore::SCRFuncChangeSegmentVariation(ctx, a1);
        return;
    case fn::gamecore::SCRFuncStartEventDemo:  // a0..a3, t1..t3, sp+0, f12..f15
        ::gamecore::SCRFuncStartEventDemo(ctx, a1, a2, a3, t1, t2, t3, sp0, f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncBootBoss:  // reads no argument (tail j bossStatStartDemo)
        ::gamecore::SCRFuncBootBoss();
        return;
    case fn::gamecore::SCRFuncForceRenewLastPos:  // a0
        ::gamecore::SCRFuncForceRenewLastPos(ctx);
        return;
    case fn::gamecore::SCRFuncForceSetPerceptionWork:  // a0
        ::gamecore::SCRFuncForceSetPerceptionWork(ctx);
        return;
    case fn::gamecore::SCRFuncMinoASetTemporaryTarget:  // a0, f12, f13
        ::gamecore::SCRFuncMinoASetTemporaryTarget(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncMinoBSetTemporaryTarget:  // a0, f12, f13, a3, t0 (64-bit)
        ::gamecore::SCRFuncMinoBSetTemporaryTarget(ctx, f12, f13, static_cast<std::uint64_t>(a3),
                                                   static_cast<std::uint64_t>(t0));
        return;
    case fn::gamecore::SCRFuncMinoBCanossaWallBreak:  // a0, t1, t2, t3, f12
        ::gamecore::SCRFuncMinoBCanossaWallBreak(
            ctx, reinterpret_cast<void*>(static_cast<std::uintptr_t>(t1)),
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(t2)),
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(t3)), f12);
        return;
    case fn::gamecore::SCRFuncMinoCSetTemporaryTarget:  // a0, f12..f14, a3, t0 (64-bit)
        ::gamecore::SCRFuncMinoCSetTemporaryTarget(ctx, f12, f13, f14, static_cast<std::uint64_t>(a3),
                                                   static_cast<std::uint64_t>(t0));
        return;
    case fn::gamecore::SCRFuncMinoCTargetWallReset:  // a0
        ::gamecore::SCRFuncMinoCTargetWallReset(ctx);
        return;
    case fn::gamecore::SCRFuncMinoCAtkCountInit:  // a0
        ::gamecore::SCRFuncMinoCAtkCountInit(ctx);
        return;
    case fn::gamecore::SCRFuncMinoCAddAtkCount:  // a0
        ::gamecore::SCRFuncMinoCAddAtkCount(ctx);
        return;
    case fn::gamecore::SCRFuncMinoCSetPlayerInCorridorFlag:  // a0
        ::gamecore::SCRFuncMinoCSetPlayerInCorridorFlag(ctx);
        return;
    case fn::gamecore::SCRFuncMinoCResetPlayerInCorridorFlag:  // a0
        ::gamecore::SCRFuncMinoCResetPlayerInCorridorFlag(ctx);
        return;
    case fn::gamecore::SCRFuncParentRelateInit:  // a0
        ::gamecore::SCRFuncParentRelateInit(ctx);
        return;
    case fn::gamecore::SCRFuncParentRelateMain:  // a0, t1
        ::gamecore::SCRFuncParentRelateMain(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncSegmentLoadRequestByMyself:  // a0, t2
        ::gamecore::SCRFuncSegmentLoadRequestByMyself(ctx, reinterpret_cast<void*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSegmentUnloadRequest:  // t2
        ::gamecore::SCRFuncSegmentUnloadRequest(reinterpret_cast<void*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSetAngryValue:  // a0, f12
        ::gamecore::SCRFuncSetAngryValue(f12, ctx);
        return;
    case fn::gamecore::SCRFuncSetAttainLostPlayerPos:  // a0, f12
        ::gamecore::SCRFuncSetAttainLostPlayerPos(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainNearPlayerPoint:  // a0, f12
        ::gamecore::SCRFuncSetAttainNearPlayerPoint(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainNowPlayerPos:  // a0, f12
        ::gamecore::SCRFuncSetAttainNowPlayerPos(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainPlayerGroundPos:  // a0, f12
        ::gamecore::SCRFuncSetAttainPlayerGroundPos(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttakIKPosForMotionCheck:  // a0, t2
        ::gamecore::SCRFuncSetAttakIKPosForMotionCheck(
            static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSetGameFlag:  // a1 (0x401F6BB4)
        ::gamecore::SCRFuncSetGameFlag(reinterpret_cast<intptr_t>(ctx), a1);
        return;
    case fn::gamecore::SCRFuncSetGripDamage:  // a0, f12
        ::gamecore::SCRFuncSetGripDamage(ctx, f12);
        return;
    case fn::gamecore::SCRFuncUpdatePathSystem:  // a0
        ::gamecore::SCRFuncUpdatePathSystem(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncAddAngryValue:  // a0, f12
        ::gamecore::SCRFuncAddAngryValue(ctx, f12);
        return;
    case fn::gamecore::SCRFuncInputRotateMotionKey:  // a0, f12
        ::gamecore::SCRFuncInputRotateMotionKey(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(ctx)), f12);
        return;
    case fn::gamecore::SCRFuncSetAttainHitPosByWayCollision:  // a0, f12
        ::gamecore::SCRFuncSetAttainHitPosByWayCollision(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetDPGroupID:  // a0, t1
        ::gamecore::SCRFuncSetDPGroupID(ctx, reinterpret_cast<void*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncStartGameObjectLWS:  // a1, a2, t1
        ::gamecore::SCRFuncStartGameObjectLWS(a1, a2,
                                              reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncAttackCancelForOneBoneRay:  // a0, a3, t0, t2, sp+0, f12..f15
        ::gamecore::SCRFuncAttackCancelForOneBoneRay(
            ctx, static_cast<std::uint64_t>(a3), static_cast<std::uint64_t>(t0), f12, f13, f14, f15,
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t2)),
            reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncKnightParentMoveControlScriptKey:  // a0, f12, f13, f14
        ::gamecore::SCRFuncKnightParentMoveControlScriptKey(
            f12, f13, f14, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncKnightSetStand:  // a0 -> GetSCRCharaAIWorkPtr
        ::gamecore::SCRFuncKnightSetStand(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncKnightSetWalk:  // a0 -> GetSCRCharaAIWorkPtr
        ::gamecore::SCRFuncKnightSetWalk(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncKnightSetShakeStop:  // a0 -> GetSCRCharaAIWorkPtr
        ::gamecore::SCRFuncKnightSetShakeStop(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncHorseInterestInit:  // a0
        ::gamecore::SCRFuncHorseInterestInit(ctx);
        return;
    case fn::gamecore::SCRFuncHorseInterestMain:  // a0, t1
        ::gamecore::SCRFuncHorseInterestMain(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                             reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncYamoriAdjustment:  // a0, f12, t2
        ::gamecore::SCRFuncYamoriAdjustment(ctx, f12, t2);
        return;
    case fn::gamecore::SCRFuncYamoriBProgramRotForWindAttack:  // a0, t2, f12..f14
        ::gamecore::SCRFuncYamoriBProgramRotForWindAttack(ctx, t2, f12, f13, f14);
        return;
    case fn::gamecore::SCRFuncAttackCancelForTwoBoneRay:  // a0, a1, a2, a3, t0, t1, t2, t3, sp+0
        ::gamecore::SCRFuncAttackCancelForTwoBoneRay(
            static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)), static_cast<uint64_t>(a1),
            static_cast<uint64_t>(a2), static_cast<uint64_t>(a3), static_cast<uint64_t>(t0), static_cast<uint64_t>(t1),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t3)),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncBirdSetAttainNearPosForPathData:  // a0, a1, a2
        ::gamecore::SCRFuncBirdSetAttainNearPosForPathData(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                           static_cast<intptr_t>(a1), static_cast<intptr_t>(a2));
        return;
    case fn::gamecore::SCRFuncBirdSetAttainPosForPathData:  // a0, a1, a2
        ::gamecore::SCRFuncBirdSetAttainPosForPathData(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                       static_cast<intptr_t>(a1), static_cast<intptr_t>(a2));
        return;
    case fn::gamecore::SCRFuncBirdSetLandingPos:  // a0, a1, a2
        ::gamecore::SCRFuncBirdSetLandingPos(
            ctx, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    case fn::gamecore::SCRFuncKirinCameraNeckDownIdReset:  // a0
        ::SCRFuncKirinCameraNeckDownIdReset(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncKirinCameraNeckDownIdSet:  // a0
        ::SCRFuncKirinCameraNeckDownIdSet(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncLineAllReset:  // a0
        ::gamecore::SCRFuncLineAllReset(ctx);
        return;
    case fn::gamecore::SCRFuncLineConnect:  // a0, a1
        ::gamecore::SCRFuncLineConnect(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                       static_cast<intptr_t>(a1));
        return;
    case fn::gamecore::SCRFuncLineCut:  // a0, a1
        ::gamecore::SCRFuncLineCut(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                   static_cast<intptr_t>(a1));
        return;
    case fn::gamecore::SCRFuncResetKeyToGameObj:  // t1
        ::gamecore::SCRFuncResetKeyToGameObj(reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncResetPathSystem:  // a0
        ::gamecore::SCRFuncResetPathSystem(ctx);
        return;
    case fn::gamecore::SCRFuncSegmentLoadWait:  // t2
        ::gamecore::SCRFuncSegmentLoadWait(reinterpret_cast<void*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSendKeyToGameObj:  // t1, sp+0
        ::gamecore::SCRFuncSendKeyToGameObj(reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)),
                                            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncSetAttainMyselfPosAndGlobalY:  // a0, f12
        ::gamecore::SCRFuncSetAttainMyselfPosAndGlobalY(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainPointPosForEventID:  // a0, a1
        ::gamecore::SCRFuncSetAttainPointPosForEventID(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                       static_cast<uint64_t>(a1));
        return;
    case fn::gamecore::SCRFuncSetAutoBossGazePos:  // reads no argument
        ::gamecore::SCRFuncSetAutoBossGazePos();
        return;
    case fn::gamecore::SCRFuncSetGpCalcDist:  // a0, f12
        ::gamecore::SCRFuncSetGpCalcDist(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetMyselfMotionSpeedRatio:  // f12, a0
        ::gamecore::SCRFuncSetMyselfMotionSpeedRatio(f12, static_cast<char*>(ctx));
        return;
    case fn::gamecore::SCRFuncStartStageLayoutLWS:  // a0, a1, a2, t2
        ::gamecore::SCRFuncStartStageLayoutLWS(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                               static_cast<int>(a1), static_cast<std::int32_t>(a2),
                                               reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRCerberusArmorBroken:  // a0
        ::gamecore::SCRCerberusArmorBroken(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRConditionPoseidonDamageCoreTimeMain:  // a0
        ::gamecore::SCRConditionPoseidonDamageCoreTimeMain(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRConditionPoseidonDamageFlagReset:  // a0
        ::gamecore::SCRConditionPoseidonDamageFlagReset(ctx);
        return;
    case fn::gamecore::SCRConditionPoseidonDamageFlagSet:  // a0
        ::gamecore::SCRConditionPoseidonDamageFlagSet(ctx);
        return;
    case fn::gamecore::SCRFuncBirdInitRotMode:  // a0
        ::gamecore::SCRFuncBirdInitRotMode(ctx);
        return;
    case fn::gamecore::SCRFuncBirdSetAttainFarPosForPathData:  // a0, a1, a2
        ::gamecore::SCRFuncBirdSetAttainFarPosForPathData(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                          static_cast<intptr_t>(a1), static_cast<intptr_t>(a2));
        return;
    case fn::gamecore::SCRFuncChangedColDamageOff:  // a3, t0, t2
        ::gamecore::SCRFuncChangedColDamageOff(static_cast<uint64_t>(a3), static_cast<uint64_t>(t0),
                                               reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncChangedColDamageOn:  // a3, t0, t2
        ::gamecore::SCRFuncChangedColDamageOn(static_cast<uint64_t>(a3), static_cast<uint64_t>(t0),
                                              reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncDamageSendFunc:  // a0, a1, a2, a3, t0, t1, t2
        ::gamecore::SCRFuncDamageSendFunc(ctx, static_cast<uint64_t>(a1), static_cast<uint64_t>(a2),
                                          static_cast<int64_t>(a3), static_cast<int64_t>(t0), static_cast<uint64_t>(t1),
                                          reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncKameCrackAnimMain:  // a0
        ::gamecore::SCRFuncKameCrackAnimMain(ctx);
        return;
    case fn::gamecore::SCRFuncKameDemoFlagReset:  // a0
        ::gamecore::SCRFuncKameDemoFlagReset(ctx);
        return;
    case fn::gamecore::SCRFuncKameDemoFlagSet:  // a0
        ::gamecore::SCRFuncKameDemoFlagSet(ctx);
        return;
    case fn::gamecore::SCRFuncKameFallPatienceCunterEnd:  // a0
        ::gamecore::SCRFuncKameFallPatienceCunterEnd(ctx);
        return;
    case fn::gamecore::SCRFuncKameFallPatienceCunterInit:  // a0, f12, f13
        ::gamecore::SCRFuncKameFallPatienceCunterInit(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncKameFallPatienceCunterMain:  // a0
        ::gamecore::SCRFuncKameFallPatienceCunterMain(ctx);
        return;
    case fn::gamecore::SCRFuncKameMoveTimeMain:  // a0
        ::gamecore::SCRFuncKameMoveTimeMain(ctx);
        return;
    case fn::gamecore::SCRFuncKameMoveTimeReset:  // a0
        ::gamecore::SCRFuncKameMoveTimeReset(ctx);
        return;
    case fn::gamecore::SCRFuncKameMoveTimeSet:  // a0, f12
        ::gamecore::SCRFuncKameMoveTimeSet(ctx, f12);
        return;
    case fn::gamecore::SCRFuncKameNextAtkTimeInit:  // a0, f12
        ::gamecore::SCRFuncKameNextAtkTimeInit(ctx, f12);
        return;
    case fn::gamecore::SCRFuncKameNextAtkTimeMain:  // a0
        ::gamecore::SCRFuncKameNextAtkTimeMain(ctx);
        return;
    case fn::gamecore::SCRFuncKameSetMissileRadius:  // a0, f12, f13, f14, f15
        ::gamecore::SCRFuncKameSetMissileRadius(ctx, f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncKameSetTemporaryTarget:  // a0, f12, f13
        ::gamecore::SCRFuncKameSetTemporaryTarget(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncKirinFallRockMain:  // a0
        ::SCRFuncKirinFallRockMain(ctx);
        return;
    case fn::gamecore::SCRFuncKirinFallRockTimerSetFlagOff:  // a0 -> GetSCRCharaAIWorkPtr
        ::SCRFuncKirinFallRockTimerSetFlagOff(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncKirinFallRockTimerSetFlagOn:  // a0 -> GetSCRCharaAIWorkPtr
        ::SCRFuncKirinFallRockTimerSetFlagOn(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncLineSetRoute:  // a0, a1
        ::gamecore::SCRFuncLineSetRoute(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                        static_cast<int16_t>(a1));
        return;
    case fn::gamecore::SCRFuncLineUnsetRoute:  // a0, a1
        ::gamecore::SCRFuncLineUnsetRoute(ctx, static_cast<int16_t>(a1));
        return;
    case fn::gamecore::SCRFuncNargaFloatMain:  // a0, f12, f13, f14
        ::gamecore::SCRFuncNargaFloatMain(ctx, f12, f13, f14);
        return;
    case fn::gamecore::SCRFuncNargaPlayerStop:  // reads no argument
        ::gamecore::SCRFuncNargaPlayerStop();
        return;
    case fn::gamecore::SCRFuncNargaSetPlayerAttainmentPos:  // a0, f12
        ::gamecore::SCRFuncNargaSetPlayerAttainmentPos(ctx, f12);
        return;
    case fn::gamecore::SCRFuncNargaSetPlayerDamage:  // a0, a1
        ::gamecore::SCRFuncNargaSetPlayerDamage(ctx, static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncNargaSetWallAttainDir:  // a0
        ::gamecore::SCRFuncNargaSetWallAttainDir(ctx);
        return;
    case fn::gamecore::SCRFuncNargaSetWallAttainPos:  // a0, f12
        ::gamecore::SCRFuncNargaSetWallAttainPos(ctx, f12);
        return;
    case fn::gamecore::SCRFuncNargaWallCheckMain:  // a0, f12, f13, f14, f15
        ::gamecore::SCRFuncNargaWallCheckMain(ctx, f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncPoseidonAngryCountInit:  // a0
        ::gamecore::SCRFuncPoseidonAngryCountInit(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncPoseidonMissAttackAdd:  // a0 -> GetSCRCharaAIWorkPtr
        ::gamecore::SCRFuncPoseidonMissAttackAdd(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)));
        return;
    case fn::gamecore::SCRFuncPoseidonMissAttackInit:  // a0 -> GetSCRCharaAIWorkPtr, a1
        ::gamecore::SCRFuncPoseidonMissAttackInit(static_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(ctx)),
                                                  static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncPoseidonResetPlayerTerrLog:  // a0
        ::gamecore::SCRFuncPoseidonResetPlayerTerrLog(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonResetRevolutionDirection:  // a0
        ::gamecore::SCRFuncPoseidonResetRevolutionDirection(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonSetPlayerTerrLog:  // a0, a1
        ::gamecore::SCRFuncPoseidonSetPlayerTerrLog(ctx, static_cast<int>(a1));
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiFTexAnimEnd:  // a0
        ::gamecore::SCRFuncPoseidonToothMiFTexAnimEnd(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiFTexAnimStrat:  // a0
        ::gamecore::SCRFuncPoseidonToothMiFTexAnimStrat(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiLTexAnimEnd:  // a0
        ::gamecore::SCRFuncPoseidonToothMiLTexAnimEnd(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiLTexAnimStrat:  // a0
        ::gamecore::SCRFuncPoseidonToothMiLTexAnimStrat(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiRTexAnimEnd:  // a0
        ::gamecore::SCRFuncPoseidonToothMiRTexAnimEnd(ctx);
        return;
    case fn::gamecore::SCRFuncPoseidonToothMiRTexAnimStrat:  // a0
        ::gamecore::SCRFuncPoseidonToothMiRTexAnimStrat(ctx);
        return;
    case fn::gamecore::SCRFuncResetWormCtrlParam:  // a0
        ::gamecore::SCRFuncResetWormCtrlParam(ctx);
        return;
    case fn::gamecore::SCRFuncSetAttainLostPlayerPosGlobalY:  // a0, f12
        ::gamecore::SCRFuncSetAttainLostPlayerPosGlobalY(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainPlayerPosAndGlobalY:  // a0, f12
        ::gamecore::SCRFuncSetAttainPlayerPosAndGlobalY(ctx, f12);
        return;
    case fn::gamecore::SCRFuncSetAttainRange:  // a0, t3
        ::gamecore::SCRFuncSetAttainRange(ctx, reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t3)));
        return;
    case fn::gamecore::SCRFuncSetCreateTempAttain:  // a0, a1
        ::gamecore::SCRFuncSetCreateTempAttain(
            ctx, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))));
        return;
    case fn::gamecore::SCRFuncSetDispFlagGameObj:  // a1, t1
        ::gamecore::SCRFuncSetDispFlagGameObj(static_cast<int>(a1),
                                              reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncSetDistByHorseForWormCtrl:  // f12, f13, f14, a0, t2
        ::gamecore::SCRFuncSetDistByHorseForWormCtrl(f12, f13, f14, static_cast<uint8_t*>(ctx),
                                                     reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSetMiddleTargetWormCtrlParam:  // a0, a1
        ::gamecore::SCRFuncSetMiddleTargetWormCtrlParam(ctx, static_cast<int>(a1));
        return;
    case fn::gamecore::SCRFuncSetNextRouteMaxAngle:  // a0, f12
        ::gamecore::SCRFuncSetNextRouteMaxAngle(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(ctx)), f12);
        return;
    case fn::gamecore::SCRFuncSetObstacleWormCtrl:  // a0, a1
        ::gamecore::SCRFuncSetObstacleWormCtrl(ctx, static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncSetPerceptionParam:  // a0, t2
        ::gamecore::SCRFuncSetPerceptionParam(ctx, reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSetPlayerAttainDir:  // a0
        ::gamecore::SCRFuncSetPlayerAttainDir(ctx);
        return;
    case fn::gamecore::SCRFuncSetRotColCheckWormCtrlParam:  // a0, a1
        ::gamecore::SCRFuncSetRotColCheckWormCtrlParam(ctx, static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncSetWorkIKAttainVector:  // a0
        ::gamecore::SCRFuncSetWorkIKAttainVector(ctx);
        return;
    case fn::gamecore::SCRFuncStartGameObjectLWSCheckStatus:  // a1, a2, t1
        ::gamecore::SCRFuncStartGameObjectLWSCheckStatus(static_cast<int>(a1), static_cast<std::int32_t>(a2),
                                                         reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncTortoiseGeyserDamagedMain:  // a0, t1
        ::gamecore::SCRFuncTortoiseGeyserDamagedMain(ctx, reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)));
        return;
    case fn::gamecore::SCRFuncUnageIncTblIdx:  // a0
        ::gamecore::SCRFuncUnageIncTblIdx(ctx);
        return;
    case fn::gamecore::SCRFuncUnageInitBossNotParentTime:  // a0
        ::gamecore::SCRFuncUnageInitBossNotParentTime(ctx);
        return;
    case fn::gamecore::SCRFuncUnageMainBossNotParentTime:  // a0, t2
        ::gamecore::SCRFuncUnageMainBossNotParentTime(ctx,
                                                      reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncUnagiResetSelfColiForPath:  // a0
        ::SCRFuncUnagiResetSelfColiForPath(ctx);
        return;
    case fn::gamecore::SCRFuncUnagiSetAttackParam0:  // a0, f12, f13, f14, f15
        ::SCRFuncUnagiSetAttackParam0(ctx, f12, f13, f14, f15);
        return;
    case fn::gamecore::SCRFuncUnagiSetAttackParam1:  // a0, f12, f13, f14
        ::SCRFuncUnagiSetAttackParam1(ctx, f12, f13, f14);
        return;
    case fn::gamecore::SCRFuncUnagiSetPlayerGazePos:  // a0
        ::SCRFuncUnagiSetPlayerGazePos(ctx);
        return;
    case fn::gamecore::SCRFuncUnagiSetSelfColiForPath:  // a0
        ::SCRFuncUnagiSetSelfColiForPath(ctx);
        return;
    case fn::gamecore::SCRFuncYamoriBAimInit:  // a0, f12, f13
        ::SCRFuncYamoriBAimInit(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncYamoriBDamageCheckInit:  // a0
        ::SCRFuncYamoriBDamageCheckInit(ctx);
        return;
    case fn::gamecore::SCRFuncYamoriBGounrdAttackMain:  // a0
        ::SCRFuncYamoriBGounrdAttackMain(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncYamoriBSetAttackPosAndGazePosInit:  // a0
        ::SCRFuncYamoriBSetAttackPosAndGazePosInit(ctx);
        return;
    case fn::gamecore::SCRFuncYamoriBSetBellyDamageInitWork:  // a0
        ::SCRFuncYamoriBSetBellyDamageInitWork(ctx);
        return;
    case fn::gamecore::SCRFuncYamoriBSetBellyDamageParam:  // a0, f12
        ::SCRFuncYamoriBSetBellyDamageParam(ctx, f12);
        return;
    case fn::gamecore::SCRFuncYamoriBSetBreathVolume:  // a0, t2
        ::SCRFuncYamoriBSetBreathVolume(ctx, static_cast<uint32_t>(t2));
        return;
    case fn::gamecore::SCRFuncYamoriBSetCalcPosOffset:  // a0, f12
        ::SCRFuncYamoriBSetCalcPosOffset(ctx, f12);
        return;
    case fn::gamecore::SCRFuncYamoriBSetRandomRadius2:  // a0, f12, f13
        ::SCRFuncYamoriBSetRandomRadius2(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncYamoriBUnsetRandom:  // a0
        ::SCRFuncYamoriBUnsetRandom(ctx);
        return;
    case fn::gamecore::SCRFuncHorseAdvertisFlag:  // a0, a1
        ::gamecore::SCRFuncHorseAdvertisFlag(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                             static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncHorseStandByFlag:  // a0, a1
        ::gamecore::SCRFuncHorseStandByFlag(ctx, static_cast<int32_t>(a1));
        return;
    case fn::gamecore::SCRFuncHorseEscapeFromBoss:  // a0, f12
        ::gamecore::SCRFuncHorseEscapeFromBoss(ctx, f12);
        return;
    case fn::gamecore::SCRFuncHorseBossDetectStop:  // a0
        ::gamecore::SCRFuncHorseBossDetectStop(ctx);
        return;
    case fn::gamecore::SCRFuncSetAttainPosForEscapeToPlayer:  // a0, f12, f13
        ::gamecore::SCRFuncSetAttainPosForEscapeToPlayer(ctx, f12, f13);
        return;
    case fn::gamecore::SCRFuncOutsideSendKeyToGameObj:  // t1, sp+0
        ::gamecore::SCRFuncOutsideSendKeyToGameObj(reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)),
                                                   reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncSetPlayerAttainForHorse:  // a0, a1, a2, a3, t0
        ::gamecore::SCRFuncSetPlayerAttainForHorse(ctx, static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                                   static_cast<uint64_t>(a3), static_cast<uint64_t>(t0));
        return;
    case fn::gamecore::SCREventFuncSetGripDamage:  // f12
        ::gamecore::SCREventFuncSetGripDamage(f12);
        return;
    case fn::gamecore::SCRFuncUnagiThunder:  // f12, a0
        ::SCRFuncUnagiThunder(f12, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncUnageSetAttackPos:  // a0, a1
        ::gamecore::SCRFuncUnageSetAttackPos(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                             static_cast<int64_t>(a1));
        return;
    case fn::gamecore::SCRFuncSetAttainNearMyselfPoint:  // f12, a0
        ::gamecore::SCRFuncSetAttainNearMyselfPoint(f12, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncSetAttainMyselfFrontPos:  // a0, f12
        ::gamecore::SCRFuncSetAttainMyselfFrontPos(static_cast<uint8_t*>(ctx), f12);
        return;
    case fn::gamecore::SCRFuncPoseidonModifyGP2AttainPos:  // a0
        ::gamecore::SCRFuncPoseidonModifyGP2AttainPos(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncCerberusSetPlayerParentObj:  // a0
        ::gamecore::SCRFuncCerberusSetPlayerParentObj(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncHorseEscapeFromBossMain:  // a0, f12, f13, f14
        ::gamecore::SCRFuncHorseEscapeFromBossMain(static_cast<uint8_t*>(ctx), f12, f13, f14);
        return;
    case fn::gamecore::SCRFuncRegressFromPlayer:  // a0, f12
        ::gamecore::SCRFuncRegressFromPlayer(static_cast<uint32_t*>(ctx), f12);
        return;
    case fn::gamecore::SCRFuncPoseidonParallelTrans:  // f12, f13, f14, a0, a1, a2
        ::gamecore::SCRFuncPoseidonParallelTrans(f12, f13, f14,
                                                 static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                 static_cast<uintptr_t>(a1), static_cast<uintptr_t>(a2));
        return;
    case fn::gamecore::SCRFuncYamoriBSetAttainPointForAttack:  // a0, a1, a2
        ::SCRFuncYamoriBSetAttainPointForAttack(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                static_cast<uint64_t>(a1), static_cast<uint64_t>(a2));
        return;
    case fn::gamecore::SCRFuncYamoriBSetAttainPos:  // a0, a1, a2
        ::SCRFuncYamoriBSetAttainPos(
            static_cast<uint8_t*>(ctx),
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    case fn::gamecore::SCRFuncSetAcceleParamWormCtrlParam:  // a0, f12, f13, f14
        ::gamecore::SCRFuncSetAcceleParamWormCtrlParam(ctx, f12, f13, f14);
        return;
    case fn::gamecore::SCRFuncResetAcceleParamWormCtrlParam:  // a0
        ::gamecore::SCRFuncResetAcceleParamWormCtrlParam(ctx);
        return;
    case fn::gamecore::SCRFuncBirdInputRotateMotionKey:  // a0, f12
        ::gamecore::SCRFuncBirdInputRotateMotionKey(ctx, f12);
        return;
    case fn::gamecore::SCRFuncYamoriBSendFallKey:  // a0
        ::SCRFuncYamoriBSendFallKey(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncYamoriBDamageCheckMain:  // f12, a0
        ::SCRFuncYamoriBDamageCheckMain(f12, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncYamoriBSetAttackPosAndGazePosMain:  // a0, a1, a2, f12, f13, f14, sp+0
        ::SCRFuncYamoriBSetAttackPosAndGazePosMain(ctx, static_cast<int32_t>(a1), static_cast<int32_t>(a2), f12, f13,
                                                   f14, static_cast<uint32_t>(sp0));
        return;
    case fn::gamecore::SCRFuncYamoriBSetAttainPointForWindAttack:  // f12, a0
        ::SCRFuncYamoriBSetAttainPointForWindAttack(f12, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)));
        return;
    case fn::gamecore::SCRFuncYamoriBSendKLeftStandUpLey:  // a0, sp+0
        ::gamecore::SCRFuncYamoriBSendKLeftStandUpLey(ctx, static_cast<uint32_t>(sp0));
        return;
    case fn::gamecore::SCRFuncProgramRotInputForGP:  // a0, f12, f13, t2, t3
        ::gamecore::SCRFuncProgramRotInputForGP(ctx, f12, f13, static_cast<uint32_t>(t2), static_cast<uint32_t>(t3));
        return;
    case fn::gamecore::SCRFuncKirinCaveFallRockLWSLoad:  // a0, t2
        ::SCRFuncKirinCaveFallRockLWSLoad(ctx, static_cast<uint32_t>(t2));
        return;
    case fn::gamecore::SCRFuncActiveDemoCancel:  // t2
        ::gamecore::SCRFuncActiveDemoCancel(
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t2))));
        return;
    case fn::gamecore::SCRFuncActiveDemoStandby:  // t2
        ::gamecore::SCRFuncActiveDemoStandby(
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t2))));
        return;
    case fn::gamecore::SCRFuncActiveDemoStart:  // t2
        ::gamecore::SCRFuncActiveDemoStart(
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t2))));
        return;
    case fn::gamecore::SCRFuncBuddhaMissileInit:  // a0
        ::gamecore::SCRFuncBuddhaMissileInit(ctx);
        return;
    case fn::gamecore::SCRFuncBuddhaMissileInit2:  // a0
        ::gamecore::SCRFuncBuddhaMissileInit2(ctx);
        return;
    case fn::gamecore::SCRFuncBuddhaMissileMain:  // a0, sp+0
        ::gamecore::SCRFuncBuddhaMissileMain(
            static_cast<uint8_t*>(ctx), 0, 0,
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sp0))));
        return;
    case fn::gamecore::SCRFuncBuddhaMissileMain2:  // a0..a2, f12..f14, sp+0
        ::gamecore::SCRFuncBuddhaMissileMain2(ctx, a1, a2, f12, f13, f14,
                                              reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(sp0)));
        return;
    case fn::gamecore::SCRFuncCheckBoneColAndSendDamage:  // a0, t1, t2, f12 (stored as the damage word), f13
        ::gamecore::SCRFuncCheckBoneColAndSendDamage(__builtin_bit_cast(uint32_t, f12), f13,
                                                     static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)),
                                                     reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t1)),
                                                     reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    case fn::gamecore::SCRFuncSetGameWork:  // a1, a2
        ::gamecore::SCRFuncSetGameWork(0, a1, a2);
        return;
    case fn::gamecore::SCRFuncSetSpeedByHorseForWormCtrl:  // a0, t2, f12..f14
        ::gamecore::SCRFuncSetSpeedByHorseForWormCtrl(
            f12, f13, f14, static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(ctx)), static_cast<uint64_t>(t2));
        return;
    case fn::gamecore::SCRFuncSnakeCDeflateEnd:  // a0
        ::SCRFuncSnakeCDeflateEnd(ctx);
        return;
    case fn::gamecore::SCRFuncSnakeCUpGroundInit:  // a0
        ::SCRFuncSnakeCUpGroundInit(ctx);
        return;
    case fn::gamecore::SCRFuncSnakeCUpGroundMain:  // a0, sp+0
        ::SCRFuncSnakeCUpGroundMain(
            ctx, reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(sp0))));
        return;
    case fn::gamecore::SCRFuncSoundResetPlayerAttrInfo:  // reads no argument
        ::gamecore::SCRFuncSoundResetPlayerAttrInfo();
        return;
    case fn::gamecore::SCRFuncStartEventDemoGameModeCheck:  // a0..a3, t1..t3, f12..f15
        ::gamecore::SCRFuncStartEventDemoGameModeCheck(
            static_cast<int>(reinterpret_cast<std::uintptr_t>(ctx)), a1, a2, static_cast<int>(a3),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t1))),
            reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t2))),
            static_cast<std::int32_t>(t3), f12, f13, f14, f15);
        return;
    case fn::gamecore::forceLoadSeamlessStage:  // reads no argument
        ::gamecore::forceLoadSeamlessStage();
        return;
    case fn::gamecore::SCRFuncKirinSlopeFallRockLWSLoad:  // a0, t2
        ::SCRFuncKirinSlopeFallRockLWSLoad(static_cast<uint8_t*>(ctx),
                                           reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(t2)));
        return;
    default:
        break;
    }
    static std::uint32_t s_seen[32] = {};
    static int s_seenN = 0;
    for (int i = 0; i < s_seenN; ++i)
        if (s_seen[i] == ps2CodeWord)
            return;
    if (s_seenN < 32)
        s_seen[s_seenN++] = ps2CodeWord;
    std::fprintf(stderr,
                 "[scr-basefunc-seam] skip UNMAPPED record word 0x%08x (ctx=0x%08x "
                 "a1=0x%08x a2=0x%08x) -- add to the resolver\n",
                 static_cast<unsigned>(ps2CodeWord), static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(ctx)),
                 static_cast<unsigned>(a1), static_cast<unsigned>(a2));
}

extern "C" void aomcc_isysSubThreadHostFiber(std::int32_t objPtr, std::int32_t entry, std::int32_t stackSize) {
    auto& th = ::kernel::platform::getKernelPlatform().threading;
    void* host = th.spawnHostEntry;
    th.spawnHostEntry = nullptr;
    // A host entry's word is the low half of its host pointer: logged whole, because the gate normalisers keep an
    // 8-digit entry= of 0x400xxxxx-0x403xxxxx, which an ASLR base can give that low half.
    char entryText[24];
    if (host != nullptr &&
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(host)) == static_cast<std::uint32_t>(entry))
        std::snprintf(entryText, sizeof entryText, "0x%016llx",
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(host)));
    else
        std::snprintf(entryText, sizeof entryText, "0x%08x", static_cast<unsigned>(entry));
    if (host == nullptr)
        host = ::gamecore::resolveHostThreadEntry(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(entry))));
    const unsigned type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objPtr))->type;
    if (reinterpret_cast<std::uintptr_t>(host) < 0x100000000ULL) {
        SDL_Log("[subthread] obj=0x%08x type=%u entry=%s unmapped (no host body) -- no fiber",
                static_cast<unsigned>(objPtr), type, entryText);
        return;
    }
    const int fid = th.createThread(host, stackSize);
    if (fid <= 0) {
        SDL_Log("[subthread] obj=0x%08x type=%u entry=%s -- fiber pool exhausted", static_cast<unsigned>(objPtr), type,
                entryText);
        return;
    }
    th.threads[fid].psObj = objPtr;  // isysGetThisSubThread's cell 0x40033530 holds the object
    SDL_Log("[subthread] obj=0x%08x type=%u entry=%s -> fiber %d", static_cast<unsigned>(objPtr), type, entryText, fid);
}

namespace manager {

// --- C) manager:: signature-adapter forwarding bridges -------------------------------

// memcpy (manager-scope block-extern in initScriptObj: void(void*,int,int)).
// src is a PS2 int address; size is an int. Forward to std::memcpy with 1:1 low-4GB ptr.
void memcpy(void* dst, int src, int size) {
    std::memcpy(dst, reinterpret_cast<const void*>(static_cast<uintptr_t>(static_cast<uint32_t>(src))),
                static_cast<size_t>(size));
}

// isysInitGroup (manager scope, demanded by initScriptObj); every bridge forwards to ::kernel::isysInitGroup (isys_backend.h, labelled "Replaces",
//  not an exact-port banner — it is the rule-4(a) isys-manager host equivalent).
void isysInitGroup(void* groupPtr) {  // 0x40019bd8
    ::kernel::isysInitGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(groupPtr)));
}

}  // namespace manager

#include "../../manager/collision/init_collision_edge_link_db.h"
#include <cstdint>

namespace manager {

// ForceAcceptMotion is force-emitted in the _chartest_force_emit table.

}  // namespace manager

// charactrl_wire_bridge.cpp (gamecore/character/sub_animation_slots.h) declares InitAnimationClass non-inline and
// links to the out-of-line copy this TU emits; taking its address keeps that copy in a Release build.
static void (*volatile s_force_emit_InitAnimationClass)(int32_t*, int32_t) = &::manager::InitAnimationClass;
