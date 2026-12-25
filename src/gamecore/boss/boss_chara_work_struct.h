#pragma once

#include <cstddef>
#include <cstdint>
#include "../script/character_work_struct.h"
#include "worm/worm_ik_work_struct.h"
#include "../fade/fade_param_struct.h"

// The per-kind character work of the colossi (RETAIL): what script character class +0x1200 points to.
// Every kind starts {ScrCharaWorkHeader, SCRDataCtrlWork}: nico_*Start stores SCRCharaInitBossWork's return at +0
// and getSCRDataCtrlWork returns +0x10 for all of them. Tails are per kind; no two share a type without a shared callee.
// Sizes are the _SCRMallocAlign size in each start function.
namespace gamecore {

// nico_yamori2Start
struct Yamori2Work {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    float damageCheck[4];           // SCRConditionYamoriBDamageCheck FrontR, BackR, FrontL, BackL
    float attackPosTimer;           // guess
    float calcPosOffset;            // SCRFuncYamoriBSetCalcPosOffset
    std::int32_t windAttainFixed;   // guess
    std::uint32_t breathChargeLws;  // ScriptAnimationObjDef_YAMORI_B_BREATH_CHARGE
    std::uint32_t breathVolume;     // SCRFuncYamoriBSetBreathVolume
    std::int32_t randomOn;          // guess
    std::int32_t useRandomRadius2;  // guess
    float randomRadius[2];          // SCRFuncYamoriBSetRandomRadius
    std::int32_t bellyDamage;       // SCRConditionYamoriBBellyDamageCheck
    float bellyDamageProgress;      // SCRConditionYamoriBLessBellyDamageProgress
    float bellyDamageParam;         // SCRFuncYamoriBSetBellyDamageParam
    float attainPoint[4];           // SCRFuncYamoriBSetAttainPointForAttack
};
static_assert(offsetof(Yamori2Work, hdr) == 0x0);
static_assert(offsetof(Yamori2Work, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(Yamori2Work, damageCheck) == 0x41B0);
static_assert(offsetof(Yamori2Work, attackPosTimer) == 0x41C0);
static_assert(offsetof(Yamori2Work, calcPosOffset) == 0x41C4);
static_assert(offsetof(Yamori2Work, windAttainFixed) == 0x41C8);
static_assert(offsetof(Yamori2Work, breathChargeLws) == 0x41CC);
static_assert(offsetof(Yamori2Work, breathVolume) == 0x41D0);
static_assert(offsetof(Yamori2Work, randomOn) == 0x41D4);
static_assert(offsetof(Yamori2Work, useRandomRadius2) == 0x41D8);
static_assert(offsetof(Yamori2Work, randomRadius) == 0x41DC);
static_assert(offsetof(Yamori2Work, bellyDamage) == 0x41E4);
static_assert(offsetof(Yamori2Work, bellyDamageProgress) == 0x41E8);
static_assert(offsetof(Yamori2Work, bellyDamageParam) == 0x41EC);
static_assert(offsetof(Yamori2Work, attainPoint) == 0x41F0);
static_assert(sizeof(Yamori2Work) == 0x4200);  // nico_yamori2Start: _SCRMallocAlign(.., 0x4200, 0x10)

// nico_BossMinotaurCStart. Nothing in the minotaur code touches +0x41B0..+0x41DF.
struct MinotaurCWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint8_t pad41B0[0x30];
    std::int32_t weaponDefaultLws;      // ScriptAnimationObjDef_MINO_C_WEAPON_DEFAULT
    std::int32_t weaponFallLws;         // ScriptAnimationObjDef_MINO_C_WEAPON_FALL
    std::int32_t atkCount;              // SCRFuncMinoCAddAtkCount
    std::int32_t addFlag;               // SCRConditionMinoCAddFlagChack
    std::int32_t wallCaseFlag;          // SCRConditionMinoCWallCaseFlagChack
    std::int32_t playerInCorridorFlag;  // SCRFuncMinoCSetPlayerInCorridorFlag
    std::int32_t targetWallChange;      // SCRConditionMinoCTargetWallChangeChack
    std::int32_t wallCase;              // guess
    std::int32_t weaponDropRequest;     // guess
    std::int32_t atkWallEx;             // SCRConditionMinoCAtkWallEx
    std::uint8_t pad4208[0x08];
};
static_assert(offsetof(MinotaurCWork, hdr) == 0x0);
static_assert(offsetof(MinotaurCWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(MinotaurCWork, weaponDefaultLws) == 0x41E0);
static_assert(offsetof(MinotaurCWork, weaponFallLws) == 0x41E4);
static_assert(offsetof(MinotaurCWork, atkCount) == 0x41E8);
static_assert(offsetof(MinotaurCWork, addFlag) == 0x41EC);
static_assert(offsetof(MinotaurCWork, wallCaseFlag) == 0x41F0);
static_assert(offsetof(MinotaurCWork, playerInCorridorFlag) == 0x41F4);
static_assert(offsetof(MinotaurCWork, targetWallChange) == 0x41F8);
static_assert(offsetof(MinotaurCWork, wallCase) == 0x41FC);
static_assert(offsetof(MinotaurCWork, weaponDropRequest) == 0x4200);
static_assert(offsetof(MinotaurCWork, atkWallEx) == 0x4204);
static_assert(sizeof(MinotaurCWork) == 0x4210);  // nico_BossMinotaurCStart: _SCRMallocAlign(.., 0x4210, 0x10)

// nico_BossMinotaurStart
struct MinotaurBWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint8_t pad41B0[0x30];
    std::int32_t canossaWallBreak;  // SCRFuncMinoBCanossaWallBreak
    std::uint8_t pad41E4[0x0C];
};
static_assert(offsetof(MinotaurBWork, hdr) == 0x0);
static_assert(offsetof(MinotaurBWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(MinotaurBWork, canossaWallBreak) == 0x41E0);
static_assert(sizeof(MinotaurBWork) == 0x41F0);  // nico_BossMinotaurStart: _SCRMallocAlign(.., 0x41F0, 0x10)

// nico_BossMinotaurAStart: no reader or writer of the tail was found.
struct MinotaurAWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint8_t pad41B0[0x30];
};
static_assert(offsetof(MinotaurAWork, hdr) == 0x0);
static_assert(offsetof(MinotaurAWork, scrDataCtrlWork10) == 0x10);
static_assert(sizeof(MinotaurAWork) == 0x41E0);  // nico_BossMinotaurAStart: _SCRMallocAlign(.., 0x41E0, 0x10)

// nico_unagiBossStart
struct UnagiWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    WormIKWork wormIKWork41B0;
    std::uint32_t thunderLws[3];         // ScriptAnimationObjDef_EEL_THUNDER_A, _B, _C
    std::int32_t damageCheck[3];         // SCRConditionUnagiDamageCheck, damage type 0, 1, 2
    std::int32_t weakPointDestroyed[3];  // guess
    std::uint32_t dischargeObj[3];       // GameObject_EEL_DISCHARGE
    float attackParam0[4];               // SCRFuncUnagiSetAttackParam0
    float attackParam1[3];               // SCRFuncUnagiSetAttackParam1
    std::uint32_t tblIdx;                // SCRFuncUnageIncTblIdx
    float attackPos[5][4];               // SCRFuncUnageSetAttackPos
    float attackDir[4];                  // guess
    float bossNotParentTime;             // SCRConditionUnageBossNotParentTime
    std::int32_t attainSpeedLowered;     // guess
    std::uint8_t pad5B38[0x08];
};
static_assert(offsetof(UnagiWork, hdr) == 0x0);
static_assert(offsetof(UnagiWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(UnagiWork, wormIKWork41B0) == kWormIKWorkOffset);
static_assert(offsetof(UnagiWork, thunderLws) == 0x5A80);
static_assert(offsetof(UnagiWork, damageCheck) == 0x5A8C);
static_assert(offsetof(UnagiWork, weakPointDestroyed) == 0x5A98);
static_assert(offsetof(UnagiWork, dischargeObj) == 0x5AA4);
static_assert(offsetof(UnagiWork, attackParam0) == 0x5AB0);
static_assert(offsetof(UnagiWork, attackParam1) == 0x5AC0);
static_assert(offsetof(UnagiWork, tblIdx) == 0x5ACC);
static_assert(offsetof(UnagiWork, attackPos) == 0x5AD0);
static_assert(offsetof(UnagiWork, attackDir) == 0x5B20);
static_assert(offsetof(UnagiWork, bossNotParentTime) == 0x5B30);
static_assert(offsetof(UnagiWork, attainSpeedLowered) == 0x5B34);
static_assert(sizeof(UnagiWork) == 0x5B40);  // nico_unagiBossStart: _SCRMallocAlign(.., 0x5B40, 0x10)

// nico_snakeCBossStart
struct SnakeCWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    WormIKWork wormIKWork41B0;
    std::uint32_t fadeFront;   // set with ScriptCtrlDef_SCRSnakeFadeFront
    std::uint32_t fadeCenter;  // set with ScriptCtrlDef_SCRSnakeFadeCenter
    std::uint32_t fadeBack;    // set with ScriptCtrlDef_SCRSnakeFadeBack
    std::uint32_t deflateEnd;  // SCRFuncSnakeCDeflateEnd
    std::uint32_t upGround;    // SCRFuncSnakeCUpGroundInit
    std::uint8_t pad5A94[0x0C];
};
static_assert(offsetof(SnakeCWork, hdr) == 0x0);
static_assert(offsetof(SnakeCWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(SnakeCWork, wormIKWork41B0) == kWormIKWorkOffset);
static_assert(offsetof(SnakeCWork, fadeFront) == 0x5A80);
static_assert(offsetof(SnakeCWork, fadeCenter) == 0x5A84);
static_assert(offsetof(SnakeCWork, fadeBack) == 0x5A88);
static_assert(offsetof(SnakeCWork, deflateEnd) == 0x5A8C);
static_assert(offsetof(SnakeCWork, upGround) == 0x5A90);
static_assert(sizeof(SnakeCWork) == 0x5AA0);  // nico_snakeCBossStart: _SCRMallocAlign(.., 0x5AA0, 0x10)

// nico_nargaBossStart
struct NargaWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    WormIKWork wormIKWork41B0;
    float wallPos[4];           // guess
    float wallDir[4];           // guess
    std::int32_t wallCheck;     // SCRConditionNargaWallCheck
    std::int32_t playerDamage;  // SCRFuncNargaSetPlayerDamage
    std::uint64_t wallNear;     // SCRConditionNargaWallNear
    std::uint8_t pad5AB0[0x10];
};
static_assert(offsetof(NargaWork, hdr) == 0x0);
static_assert(offsetof(NargaWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(NargaWork, wormIKWork41B0) == kWormIKWorkOffset);
static_assert(offsetof(NargaWork, wallPos) == 0x5A80);
static_assert(offsetof(NargaWork, wallDir) == 0x5A90);
static_assert(offsetof(NargaWork, wallCheck) == 0x5AA0);
static_assert(offsetof(NargaWork, playerDamage) == 0x5AA4);
static_assert(offsetof(NargaWork, wallNear) == 0x5AA8);
static_assert(sizeof(NargaWork) == 0x5AC0);  // nico_nargaBossStart: _SCRMallocAlign(.., 0x5AC0, 0x10)

// nico_buddhaStart
struct BuddhaWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    ::kernel::ps2mem::Ptr32<std::uint8_t> editWorkInitData;  // guess
    float missileTimer;                                      // guess
    float shotTimer;                                         // guess
    std::int32_t volleyOn;                                   // guess
    std::int32_t shotCount;                                  // guess
    std::uint32_t aimMode;  // the MissileType it fires (kMissileBuddha / kMissileBuddha2); guess
    float aimHeightOffset;  // guess
    std::uint8_t pad41CC[0x04];
};
static_assert(offsetof(BuddhaWork, hdr) == 0x0);
static_assert(offsetof(BuddhaWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(BuddhaWork, editWorkInitData) == 0x41B0);
static_assert(offsetof(BuddhaWork, missileTimer) == 0x41B4);
static_assert(offsetof(BuddhaWork, shotTimer) == 0x41B8);
static_assert(offsetof(BuddhaWork, volleyOn) == 0x41BC);
static_assert(offsetof(BuddhaWork, shotCount) == 0x41C0);
static_assert(offsetof(BuddhaWork, aimMode) == 0x41C4);
static_assert(offsetof(BuddhaWork, aimHeightOffset) == 0x41C8);
static_assert(sizeof(BuddhaWork) == 0x41D0);  // nico_buddhaStart: _SCRMallocAlign(.., 0x41D0, 0x10)

// TortoiseWork::missileRadiusMode: the argument SCRFuncKameSetMissileRadius finds non-zero, and the shot
// tortoiseLaunchMissile makes of it (a random x/z scatter of 3.5 / 2.5 / 1.5, or the target itself).
enum TortoiseMissileRadiusMode : std::uint32_t {
    kTortoiseMissileScatterWide = 0,
    kTortoiseMissileScatterMid = 1,
    kTortoiseMissileScatterNarrow = 2,
    kTortoiseMissileAtTarget = 3,
};

// nico_tortoiseBossStart
struct TortoiseWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::int32_t geyserDamaged;  // SCRConditionTortoiseGeyserDamaged
    std::uint8_t pad41B4[0x04];
    std::uint64_t geyserHitColAttr;   // SCRConditionTortoiseGeyserHitColAttr
    float fallPatienceCunter;         // SCRFuncKameFallPatienceCunterMain
    std::uint32_t missileRadiusMode;  // guess
    std::int32_t rockCount;           // guess
    float crackAnimTimer;             // SCRSetCrackAnimTimer
    std::uint32_t plsChargeLws;       // ScriptAnimationObjDef_TTS_PLS_CHARGE
    std::int32_t wallCaseFlag;        // SCRConditionKameWallCaseFlagChack
    std::int32_t demoFlag;            // SCRFuncKameDemoFlagSet
    float moveTime;                   // SCRFuncKameMoveTimeSet
    float nextAtkTime;                // SCRFuncKameNextAtkTimeInit
    std::uint8_t pad41E4[0x0C];
};
static_assert(offsetof(TortoiseWork, hdr) == 0x0);
static_assert(offsetof(TortoiseWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(TortoiseWork, geyserDamaged) == 0x41B0);
static_assert(offsetof(TortoiseWork, geyserHitColAttr) == 0x41B8);
static_assert(offsetof(TortoiseWork, fallPatienceCunter) == 0x41C0);
static_assert(offsetof(TortoiseWork, missileRadiusMode) == 0x41C4);
static_assert(offsetof(TortoiseWork, rockCount) == 0x41C8);
static_assert(offsetof(TortoiseWork, crackAnimTimer) == 0x41CC);
static_assert(offsetof(TortoiseWork, plsChargeLws) == 0x41D0);
static_assert(offsetof(TortoiseWork, wallCaseFlag) == 0x41D4);
static_assert(offsetof(TortoiseWork, demoFlag) == 0x41D8);
static_assert(offsetof(TortoiseWork, moveTime) == 0x41DC);
static_assert(offsetof(TortoiseWork, nextAtkTime) == 0x41E0);
static_assert(sizeof(TortoiseWork) == 0x41F0);  // nico_tortoiseBossStart: _SCRMallocAlign(.., 0x41F0, 0x10)

// nico_kirinBossStart
struct KirinWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::int32_t rockCount;             // guess
    float fallRockTimer;                // SCRFuncSetFallRockTimer
    std::int32_t fallRockTimerSetFlag;  // SCRFuncKirinFallRockTimerSetFlagOn
    std::int32_t groundDestFlag;        // SCRFuncSetFallRockTimerAndSetGroundDestFlag
};
static_assert(offsetof(KirinWork, hdr) == 0x0);
static_assert(offsetof(KirinWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(KirinWork, rockCount) == 0x41B0);
static_assert(offsetof(KirinWork, fallRockTimer) == 0x41B4);
static_assert(offsetof(KirinWork, fallRockTimerSetFlag) == 0x41B8);
static_assert(offsetof(KirinWork, groundDestFlag) == 0x41BC);
static_assert(sizeof(KirinWork) == 0x41C0);  // nico_kirinBossStart: _SCRMallocAlign(.., 0x41C0, 0x10)

// nico_KnightBossStart
struct KnightWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint32_t keyFlags;  // guess
    float walkTimer;         // guess
    float shakeStopTimer;    // guess
    std::uint8_t pad41BC[0x04];
};
static_assert(offsetof(KnightWork, hdr) == 0x0);
static_assert(offsetof(KnightWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(KnightWork, keyFlags) == 0x41B0);
static_assert(offsetof(KnightWork, walkTimer) == 0x41B4);
static_assert(offsetof(KnightWork, shakeStopTimer) == 0x41B8);
// KnightWork::keyFlags: set by SCRFuncKnightSetStand (bit 0), SCRFuncKnightSetWalk (bit 1) and SCRFuncKnightSetShakeStop
// (bit 2); SCRConditionKnightGetStandKeyFlag and SCRFuncKnightParentMoveControlScriptKey read them.
inline constexpr std::uint32_t kKnightKeyStand = 0x1u;
inline constexpr std::uint32_t kKnightKeyWalk = 0x2u;
inline constexpr std::uint32_t kKnightKeyShakeStop = 0x4u;
static_assert(sizeof(KnightWork) == 0x41C0);  // nico_KnightBossStart: _SCRMallocAlign(.., 0x41C0, 0x10)

// nico_leoBossStart
struct LeoWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint32_t armerLws[4];  // ScriptAnimationObjDef_LEO_ARMER0..3
    std::int32_t armorBroken;   // SCRConditionLeoCheckArmorBroken
    std::uint8_t pad41C4[0x0C];
};
static_assert(offsetof(LeoWork, hdr) == 0x0);
static_assert(offsetof(LeoWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(LeoWork, armerLws) == 0x41B0);
static_assert(offsetof(LeoWork, armorBroken) == 0x41C0);
static_assert(sizeof(LeoWork) == 0x41D0);  // nico_leoBossStart: _SCRMallocAlign(.., 0x41D0, 0x10)

// nico_cerberusRStart
struct CerberusWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint32_t armorLws[6];      // SCRCerberusArmorBroken starts all six
    std::uint32_t playerParentObj;  // SCRFuncCerberusSetPlayerParentObj
    std::uint8_t pad41CC[0x04];
};
static_assert(offsetof(CerberusWork, hdr) == 0x0);
static_assert(offsetof(CerberusWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(CerberusWork, armorLws) == 0x41B0);
static_assert(offsetof(CerberusWork, playerParentObj) == 0x41C8);
static_assert(sizeof(CerberusWork) == 0x41D0);  // nico_cerberusRStart: _SCRMallocAlign(.., 0x41D0, 0x10)

// nico_birdBossStart
struct BirdWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::uint8_t pad41B0[0x04];
    std::uint32_t unused_41B4;  // only zeroed
    std::uint32_t unused_41B8;  // only zeroed
    std::uint8_t pad41BC[0x04];
    float unused_41C0[4];    // written, never read
    std::int32_t rotMode;    // SCRFuncBirdInitRotMode
    float playerDistXZ;      // guess
    float prevPlayerDistXZ;  // guess
    std::uint8_t pad41DC[0x04];
};
static_assert(offsetof(BirdWork, hdr) == 0x0);
static_assert(offsetof(BirdWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(BirdWork, unused_41B4) == 0x41B4);
static_assert(offsetof(BirdWork, unused_41B8) == 0x41B8);
static_assert(offsetof(BirdWork, unused_41C0) == 0x41C0);
static_assert(offsetof(BirdWork, rotMode) == 0x41D0);
static_assert(offsetof(BirdWork, playerDistXZ) == 0x41D4);
static_assert(offsetof(BirdWork, prevPlayerDistXZ) == 0x41D8);
static_assert(sizeof(BirdWork) == 0x41E0);  // nico_birdBossStart: _SCRMallocAlign(.., 0x41E0, 0x10)

// nico_mammosBossStart: the tail is empty.
struct MammothWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
};
static_assert(offsetof(MammothWork, hdr) == 0x0);
static_assert(offsetof(MammothWork, scrDataCtrlWork10) == 0x10);
static_assert(sizeof(MammothWork) == 0x41B0);  // nico_mammosBossStart: _SCRMallocAlign(.., 0x41B0, 0x10)

enum PoseidonToothTexFlags : std::uint32_t {  // guess
    kPoseidonToothFTexIn = 0x01u,             // guess
    kPoseidonToothFTexOut = 0x02u,            // guess
    kPoseidonToothRTexIn = 0x04u,             // guess
    kPoseidonToothRTexOut = 0x08u,            // guess
    kPoseidonToothLTexIn = 0x10u,             // guess
    kPoseidonToothLTexOut = 0x20u,            // guess
};

// nico_poseidonStart
struct PoseidonWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    std::int32_t revolutionRay;      // SCRConditionPoseidonGetRevolutionRayChack
    std::uint32_t gp2AttainPending;  // guess
    std::uint8_t pad41B8[0x04];
    std::int32_t damageFlag;           // SCRConditionPoseidonDamageFlagSet
    std::int32_t unused_41C0;          // only zeroed
    std::int32_t missAttack;           // SCRFuncPoseidonMissAttackAdd
    std::int32_t revolutionDirection;  // SCRFuncPoseidonResetRevolutionDirection
    std::int32_t playerTerrLog;        // SCRFuncPoseidonSetPlayerTerrLog
    std::int32_t angryCount;           // SCRFuncPoseidonAngryCountAdd
    std::uint32_t toothTexFlags;       // guess
    float damageCoreTime;              // SCRConditionPoseidonDamageCoreTime
    float angryTimer;                  // guess
};
static_assert(offsetof(PoseidonWork, hdr) == 0x0);
static_assert(offsetof(PoseidonWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(PoseidonWork, revolutionRay) == 0x41B0);
static_assert(offsetof(PoseidonWork, gp2AttainPending) == 0x41B4);
static_assert(offsetof(PoseidonWork, damageFlag) == 0x41BC);
static_assert(offsetof(PoseidonWork, unused_41C0) == 0x41C0);
static_assert(offsetof(PoseidonWork, missAttack) == 0x41C4);
static_assert(offsetof(PoseidonWork, revolutionDirection) == 0x41C8);
static_assert(offsetof(PoseidonWork, playerTerrLog) == 0x41CC);
static_assert(offsetof(PoseidonWork, angryCount) == 0x41D0);
static_assert(offsetof(PoseidonWork, toothTexFlags) == 0x41D4);
static_assert(offsetof(PoseidonWork, damageCoreTime) == 0x41D8);
static_assert(offsetof(PoseidonWork, angryTimer) == 0x41DC);
// PoseidonWork::revolutionDirection: 0 until the orbit step picks a side (1 when the player's angle about the goal is
// below this one's, else 2); 1 turns the orbit offset by minus the step angle about Y, 2 by plus; a hit swaps them.
enum PoseidonRevolutionDirection : std::int32_t {
    kPoseidonRevolutionUnset = 0,
    kPoseidonRevolutionNegY = 1,
    kPoseidonRevolutionPosY = 2,
};
static_assert(sizeof(PoseidonWork) == 0x41E0);  // nico_poseidonStart: _SCRMallocAlign(.., 0x41E0, 0x10)

// A weak point record: chkBossTrigTurnOff walks BossWork::partDefs by 0x58, BossWork::partCount times, with `ld v0,40(a1)`.
struct BossPartsDamage {
    std::uint32_t partAttr;  // guess
    std::uint8_t pad04[0x10];
    float lifeWeight;                             // guess
    float vitalLife;                              // guess
    float maxLife;                                // guess
    ::kernel::ps2mem::BackRef<void> bloodLwsRef;  // guess
    std::uint8_t pad24[0x04];
    std::uint64_t weakAttr;                       // guess
    float angle;                                  // SCRGetBossWeakPointAngleFromIndex  // guess
    float lightRangeScale;                        // boot_weakpoint_effect f13, via the weak-point hit record  // guess
    float lightIntensityScale;                    // boot_weakpoint_effect f14, via the weak-point hit record  // guess
    float glowAlpha;                              // guess
    float glowHoldTime;                           // guess
    ::kernel::ps2mem::BackRef<void> clutRefs[4];  // guess
    ::kernel::ps2mem::BackRef<void> conditionList;  // execCondition's list  // guess
};
static_assert(offsetof(BossPartsDamage, partAttr) == 0x00);
static_assert(offsetof(BossPartsDamage, lifeWeight) == 0x14);
static_assert(offsetof(BossPartsDamage, vitalLife) == 0x18);
static_assert(offsetof(BossPartsDamage, maxLife) == 0x1C);
static_assert(offsetof(BossPartsDamage, bloodLwsRef) == 0x20);
static_assert(offsetof(BossPartsDamage, weakAttr) == 0x28);
static_assert(offsetof(BossPartsDamage, angle) == 0x30);
static_assert(offsetof(BossPartsDamage, lightRangeScale) == 0x34);
static_assert(offsetof(BossPartsDamage, lightIntensityScale) == 0x38);
static_assert(offsetof(BossPartsDamage, glowAlpha) == 0x3C);
static_assert(offsetof(BossPartsDamage, glowHoldTime) == 0x40);
static_assert(offsetof(BossPartsDamage, clutRefs) == 0x44);
static_assert(offsetof(BossPartsDamage, conditionList) == 0x54);
static_assert(sizeof(BossPartsDamage) == 0x58);  // chkBossTrigTurnOff: addiu a1,a1,88

// What ScrCharaWorkHeader::charaDef points to: SCRCharaInitBossWork allocates and fills it.
struct BossWork {
    std::uint8_t pad00[0x8];
    std::int32_t handleCount;  // guess
    std::uint8_t pad0C[0x4];
    ::kernel::ps2mem::Ptr32<BossPartsDamage> partDefs;  // guess
    std::int32_t curMotion;                             // guess
    float motionFrame;                                  // guess
    float pastMotionFrame;                              // guess
    float elapsedTime;                                  // guess
    std::uint8_t pad24[0x1C];
    float maxLife;  // guess
    float life;     // guess
    std::uint32_t absoluteDeath;
    std::uint8_t pad4C[0x04];
    std::uint32_t bloodPool;  // guess
    std::int32_t partCount;   // guess
    std::uint8_t pad58[0x4];
    std::uint32_t handles;  // guess
    std::uint8_t pad60[0x70];
    FadeParam fade;                // SCRCharaInitBossWork: initFadeParam(+0xD0, 1.0)
    std::uint32_t saveArea;        // SCRCharaInitBossWork stores backStageGetBossSaveArea's return
    std::uint32_t deadMotionFlag;  // guess
};
static_assert(offsetof(BossWork, handleCount) == 0x8);
static_assert(offsetof(BossWork, partDefs) == 0x10);
static_assert(offsetof(BossWork, curMotion) == 0x14);
static_assert(offsetof(BossWork, motionFrame) == 0x18);
static_assert(offsetof(BossWork, pastMotionFrame) == 0x1C);
static_assert(offsetof(BossWork, elapsedTime) == 0x20);
static_assert(offsetof(BossWork, maxLife) == 0x40);
static_assert(offsetof(BossWork, life) == 0x44);
static_assert(offsetof(BossWork, absoluteDeath) == 0x48);
static_assert(offsetof(BossWork, bloodPool) == 0x50);
static_assert(offsetof(BossWork, partCount) == 0x54);
static_assert(offsetof(BossWork, handles) == 0x5C);
static_assert(offsetof(BossWork, fade) == 0xD0);
static_assert(offsetof(BossWork, saveArea) == 0xE8);
static_assert(offsetof(BossWork, deadMotionFlag) == 0xEC);
static_assert(sizeof(BossWork) == 0xF0);  // SCRCharaInitBossWork: addiu a1,zero,240 into its allocator

// One weak part's row of the boss save record, indexed like BossWork::partDefs.
struct BossPartSaveRow {  // guess
    float damage;         // guess
    float hitDamage;      // guess
};
static_assert(offsetof(BossPartSaveRow, damage) == 0x0);
static_assert(offsetof(BossPartSaveRow, hitDamage) == 0x4);
static_assert(sizeof(BossPartSaveRow) == 0x8);

// The record BossWork::saveArea points to (backStageBossSaveArea): partCount rows from +0x24.
struct BossSaveArea {        // guess
    std::uint32_t objectId;  // guess
    float pose[6];           // guess
    std::uint8_t pad1C[0x8];
    BossPartSaveRow parts[1];  // guess
};
static_assert(offsetof(BossSaveArea, objectId) == 0x0);
static_assert(offsetof(BossSaveArea, pose) == 0x4);
static_assert(offsetof(BossSaveArea, parts) == 0x24);

}  // namespace gamecore
