#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../player/hang_point_work_struct.h"
#include "../player/avoid_danger_cliff_work_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "../nico/sight_on_work_struct.h"
#include "../ai/ai_util/edit_work_init_data_struct.h"

// The per-character work that the script character class container +0x1200 points to (RETAIL).
namespace gamecore {

// The first 0x10 bytes of the player's and the scripted kinds' work. The non-player kinds put the SCR data
// ctrl work at +0x10 (getSCRDataCtrlWork); the player work carries its own fields from +0x10. The small-animal
// works do not start with this header: their +0x00 is the kind AI_InitAnimalWork writes.
struct ScrCharaWorkHeader {
    ::kernel::ps2mem::Ptr32<void> charaDef;  // the kind's definition record (SCRGetBossWork returns it)
    std::uint8_t pad04[0x0C];
};
static_assert(offsetof(ScrCharaWorkHeader, charaDef) == 0x00);
static_assert(sizeof(ScrCharaWorkHeader) == 0x10);

// getPlayerColCont2 = player work +0xDD0. Writers and readers stop at +0x24: the tail is the distance to the next
// PlayerWork member, not a proven size.
struct ColCont2 {
    std::uint64_t colStatus;        // ColCont2_IsColStatus
    std::uint64_t eventAttr;        // ColCont2_EventAttrReset
    std::uint32_t parentObj;        // ColCont2_IsParentObj
    std::uint8_t twoWayLink[0x0C];  // InitTwoWayLink a0
    std::uint32_t linkActive;       // InitTwoWayLink a1; nonzero while twoWayLink is linked  // guess
    float colStatusTime;            // guess
    std::uint8_t pad28[0x08];
};
static_assert(offsetof(ColCont2, colStatus) == 0x00);
static_assert(offsetof(ColCont2, eventAttr) == 0x08);
static_assert(offsetof(ColCont2, parentObj) == 0x10);
static_assert(offsetof(ColCont2, twoWayLink) == 0x14);
static_assert(offsetof(ColCont2, linkActive) == 0x20);
static_assert(offsetof(ColCont2, colStatusTime) == 0x24);

// getPlayerColCont = player work +0xDC0: ColCont_Reset clears +0 (64-bit) and +8; ColCont_Update writes both.
struct ColCont {
    std::uint64_t colStatus;  // ColCont_IsColStatus
    float colStatusTime;      // guess
    std::uint8_t pad0C[0x04];
};
static_assert(offsetof(ColCont, colStatus) == 0x00);
static_assert(offsetof(ColCont, colStatusTime) == 0x08);
static_assert(sizeof(ColCont) == 0x10);

// getPlayerMVHIST = player work +0xE00: MVHIST_Init / MVHIST_Update keep a 90-entry ring of weighted
// velocities and positions, their weighted average and the write index.
struct MvHist {
    float velocityRing[90][4];  // guess
    float positionRing[90][4];  // guess
    float averageVelocity[4];   // getPlayerPosAfterXSeconds reads it as the velocity  // guess
    float weightRing[90];       // guess
    std::int32_t writeIdx;      // guess
    std::uint8_t padCBC[0x04];
};
static_assert(offsetof(MvHist, velocityRing) == 0x000);
static_assert(offsetof(MvHist, positionRing) == 0x5A0);
static_assert(offsetof(MvHist, averageVelocity) == 0xB40);
static_assert(offsetof(MvHist, weightRing) == 0xB50);
static_assert(offsetof(MvHist, writeIdx) == 0xCB8);
static_assert(sizeof(MvHist) == 0xCC0);

// Every kind but the player starts with this: getSCRDataCtrlWork = (work + 0x13) & ~0xF. For code that serves any kind.
struct ScrCharaCtrlWork {
    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
};
static_assert(offsetof(ScrCharaCtrlWork, hdr) == 0x0);
static_assert(offsetof(ScrCharaCtrlWork, scrDataCtrlWork10) == 0x10);

// Embedded sub-structs are opaque byte blocks here; each gets its own struct in a later unit.
struct PlayerWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    ScrCharaWorkHeader hdr;
    float arrowPos[4];
    std::uint32_t arrowInfo;
    std::uint8_t pad24[0x0C];
    float weaponMarkerPos[4];
    float prevWeaponMarkerPos[4];
    std::uint8_t weaponTargetMarker;
    std::uint8_t prevWeaponTargetMarker;
    std::uint8_t pad52[0x0E];
    std::uint32_t lwsHandle;
    std::uint32_t lwsHandle2;
    std::uint32_t lwsEnd;  // _SCRStartLWS end flag
    std::uint32_t lwsEnd2;
    std::int32_t weaponType;  // 9 = torch
    std::uint8_t lwsHold;
    std::uint8_t lwsHold2;
    std::uint8_t pad76[0x02];
    Ptr32<void> weaponObj;
    std::uint32_t weaponSet;
    std::uint32_t weaponChangeIconMax;
    float torchDuration;
    float torchStartTime;
    std::uint32_t torchLwsHandle;
    std::uint32_t torchLwsEnd;
    std::uint8_t torchLit;
    std::uint8_t torchExtinguished;
    std::uint8_t pad96[0x0A];
    ::manager::GeometryPointer weaponGeometryPointer;
    std::uint32_t weaponCollisionBusy;
    std::uint8_t padE4[0x0C];
    ::manager::GeometryPointer weaponRayGeometryPointer;
    std::uint32_t gripHold;
    std::int32_t deathLatched;
    float gripDamage;
    float damageTimer;
    float damageCooldown;
    std::uint32_t unused_144;  // only zeroed
    std::int32_t itemCurrent;
    std::int32_t itemPrevious;
    Ptr32<void> torchObj;
    std::int32_t struggleCount;
    float struggleAccum;
    float struggleAimX;
    float struggleAimZ;
    float avoidTimer;
    std::uint8_t pad168[0x04];
    std::uint32_t damageCooldownArmed;
    std::int32_t weaponRayHit;
    std::uint8_t pad174[0x04];
    std::uint64_t weaponHitAttr;
    std::uint32_t actionDamageFlag;
    Ptr32<PlayerEditWorkInitData> editWorkInitData;  // player_GetBoundDamageLevel reads its +0x54
    std::uint32_t player1State;
    std::uint8_t pad18C[0x04];
    SightOnWork sightOn190;
    std::uint8_t sightAimSpring[0x20];  // a DoubleSpringInterpCntrl
    float attentionRot[4];
    float attentionPos[4];
    std::uint32_t attentionHeadActFlag;
    std::uint8_t pad4B4[0x0C];
    std::uint8_t attentionHead[0x90];  // motion IK interest
    std::uint8_t attentionChest[0x90];
    std::uint8_t expression5E0[0x730];
    std::uint8_t expressionChangeD10[0x7C];  // an ExpressionChangeWork
    std::uint32_t accumulateAttack;
    Ptr32<void> pickUpObj;
    std::uint32_t unused_D94;  // only zeroed
    std::int32_t ridingFlag;
    std::uint8_t callHorse;
    std::uint8_t horseAutoControl;
    std::uint8_t padD9E[0x02];
    std::uint8_t directTurn[0x20];
    ColCont colContDC0;
    ColCont2 colCont2DD0;
    MvHist mvhistE00;
    HangPointWork hangPointWork;
    AvoidDangerCliffWork avoidDangerCliffWork;
    Ptr32<void> parachuteObj;
    std::uint8_t pad1C64[0x04];
    std::uint8_t slipEffect[0x10];
    std::uint32_t groundGeometry;  // layout class +0x124 of the frame's ground
    std::uint8_t pad1C7C[0x04];
    std::uint64_t groundColAttr;  // layout class GP collision attribute of the frame's ground
    std::uint8_t pad1C88[0x08];
};
static_assert(offsetof(PlayerWork, hdr) == 0x00);
static_assert(offsetof(PlayerWork, arrowPos) == 0x10);
static_assert(offsetof(PlayerWork, arrowInfo) == 0x20);
static_assert(offsetof(PlayerWork, weaponMarkerPos) == 0x30);
static_assert(offsetof(PlayerWork, prevWeaponMarkerPos) == 0x40);
static_assert(offsetof(PlayerWork, weaponTargetMarker) == 0x50);
static_assert(offsetof(PlayerWork, prevWeaponTargetMarker) == 0x51);
static_assert(offsetof(PlayerWork, lwsHandle) == 0x60);
static_assert(offsetof(PlayerWork, lwsHandle2) == 0x64);
static_assert(offsetof(PlayerWork, lwsEnd) == 0x68);
static_assert(offsetof(PlayerWork, lwsEnd2) == 0x6C);
static_assert(offsetof(PlayerWork, weaponType) == 0x70);
static_assert(offsetof(PlayerWork, lwsHold) == 0x74);
static_assert(offsetof(PlayerWork, lwsHold2) == 0x75);
static_assert(offsetof(PlayerWork, weaponObj) == 0x78);
static_assert(offsetof(PlayerWork, weaponSet) == 0x7C);
static_assert(offsetof(PlayerWork, weaponChangeIconMax) == 0x80);
static_assert(offsetof(PlayerWork, torchDuration) == 0x84);
static_assert(offsetof(PlayerWork, torchStartTime) == 0x88);
static_assert(offsetof(PlayerWork, torchLwsHandle) == 0x8C);
static_assert(offsetof(PlayerWork, torchLwsEnd) == 0x90);
static_assert(offsetof(PlayerWork, torchLit) == 0x94);
static_assert(offsetof(PlayerWork, torchExtinguished) == 0x95);
static_assert(offsetof(PlayerWork, weaponGeometryPointer) == 0xA0);
static_assert(offsetof(PlayerWork, weaponCollisionBusy) == 0xE0);
static_assert(offsetof(PlayerWork, weaponRayGeometryPointer) == 0xF0);
static_assert(offsetof(PlayerWork, gripHold) == 0x130);
static_assert(offsetof(PlayerWork, deathLatched) == 0x134);
static_assert(offsetof(PlayerWork, gripDamage) == 0x138);
static_assert(offsetof(PlayerWork, damageTimer) == 0x13C);
static_assert(offsetof(PlayerWork, damageCooldown) == 0x140);
static_assert(offsetof(PlayerWork, unused_144) == 0x144);
static_assert(offsetof(PlayerWork, itemCurrent) == 0x148);
static_assert(offsetof(PlayerWork, itemPrevious) == 0x14C);
static_assert(offsetof(PlayerWork, torchObj) == 0x150);
static_assert(offsetof(PlayerWork, struggleCount) == 0x154);
static_assert(offsetof(PlayerWork, struggleAccum) == 0x158);
static_assert(offsetof(PlayerWork, struggleAimX) == 0x15C);
static_assert(offsetof(PlayerWork, struggleAimZ) == 0x160);
static_assert(offsetof(PlayerWork, avoidTimer) == 0x164);
static_assert(offsetof(PlayerWork, damageCooldownArmed) == 0x16C);
static_assert(offsetof(PlayerWork, weaponRayHit) == 0x170);
static_assert(offsetof(PlayerWork, weaponHitAttr) == 0x178);
static_assert(offsetof(PlayerWork, actionDamageFlag) == 0x180);
static_assert(offsetof(PlayerWork, editWorkInitData) == 0x184);
static_assert(offsetof(PlayerWork, player1State) == 0x188);
static_assert(offsetof(PlayerWork, sightOn190) == 0x190);
static_assert(offsetof(PlayerWork, sightAimSpring) == 0x470);
static_assert(offsetof(PlayerWork, attentionRot) == 0x490);
static_assert(offsetof(PlayerWork, attentionPos) == 0x4A0);
static_assert(offsetof(PlayerWork, attentionHeadActFlag) == 0x4B0);
static_assert(offsetof(PlayerWork, attentionHead) == 0x4C0);
static_assert(offsetof(PlayerWork, attentionChest) == 0x550);
static_assert(offsetof(PlayerWork, expression5E0) == 0x5E0);
static_assert(offsetof(PlayerWork, expressionChangeD10) == 0xD10);
static_assert(offsetof(PlayerWork, accumulateAttack) == 0xD8C);
static_assert(offsetof(PlayerWork, pickUpObj) == 0xD90);
static_assert(offsetof(PlayerWork, unused_D94) == 0xD94);
static_assert(offsetof(PlayerWork, ridingFlag) == 0xD98);
static_assert(offsetof(PlayerWork, callHorse) == 0xD9C);
static_assert(offsetof(PlayerWork, horseAutoControl) == 0xD9D);
static_assert(offsetof(PlayerWork, directTurn) == 0xDA0);
static_assert(offsetof(PlayerWork, colContDC0) == 0xDC0);
static_assert(offsetof(PlayerWork, colCont2DD0) == 0xDD0);
static_assert(offsetof(PlayerWork, mvhistE00) == 0xE00);
static_assert(offsetof(PlayerWork, hangPointWork) == 0x1AC0);
static_assert(offsetof(PlayerWork, avoidDangerCliffWork) == 0x1BB0);
static_assert(offsetof(PlayerWork, parachuteObj) == 0x1C60);
static_assert(offsetof(PlayerWork, slipEffect) == 0x1C68);
static_assert(offsetof(PlayerWork, groundGeometry) == 0x1C78);
static_assert(offsetof(PlayerWork, groundColAttr) == 0x1C80);
static_assert(sizeof(PlayerWork) == 0x1C90);  // nico_playerstart: _SCRMallocAlign(.., 0x1C90, 0x10)

// initInterestWork clears +0..+0xC; updateInterestWork and getInterestExec read no further.
struct InterestWork {
    std::int32_t interestRec;     // guess
    float elapsedTime;            // guess
    std::int32_t pathId;          // -1 when idle  // guess
    std::uint32_t isSmallAnimal;  // guess
};
static_assert(offsetof(InterestWork, interestRec) == 0x0);
static_assert(offsetof(InterestWork, elapsedTime) == 0x4);
static_assert(offsetof(InterestWork, pathId) == 0x8);
static_assert(offsetof(InterestWork, isSmallAnimal) == 0xC);

struct HorseWork {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    ScrCharaWorkHeader hdr;
    SCRDataCtrlWork scrDataCtrlWork10;
    InterestWork interest;
    std::uint32_t standBy;         // guess
    Ptr32<std::uint8_t> editData;  // guess
    float riderlessRunTime;        // guess
    std::uint8_t pad41CC[0x04];
    float followPos[4];           // guess
    std::uint32_t prevTurnState;  // guess
    std::uint32_t turnState;      // guess
    float turnTime;               // guess
    float keptSteer;              // guess
    float padNeutralTime;         // guess
    std::int32_t semiAutomaticCtrl;
    std::uint32_t runShiftUp;    // guess
    std::uint32_t walkShiftUp;   // guess
    std::uint32_t steerDecided;  // guess
    std::int32_t advertisFlag;
    std::uint64_t forceScriptKey;
    float accelTimes[3];    // guess
    float repeatAccelTime;  // guess
    float life;
    float targetHeading;  // guess
    float deathTimer;     // guess
    float unused_422C;    // written, never read
    std::uint8_t pad4230[0x04];
    float angleFromPlayerToHorse;
    std::uint64_t rayHitColAttr;
    float stillnessTimer;
    std::int32_t standSelect;  // guess
    Ptr32<void> bridleObj;
    std::uint8_t pad424C[0x04];
};
static_assert(offsetof(HorseWork, hdr) == 0x0);
static_assert(offsetof(HorseWork, scrDataCtrlWork10) == 0x10);
static_assert(offsetof(HorseWork, interest) == 0x41B0);
static_assert(offsetof(HorseWork, standBy) == 0x41C0);
static_assert(offsetof(HorseWork, editData) == 0x41C4);
static_assert(offsetof(HorseWork, riderlessRunTime) == 0x41C8);
static_assert(offsetof(HorseWork, followPos) == 0x41D0);
static_assert(offsetof(HorseWork, prevTurnState) == 0x41E0);
static_assert(offsetof(HorseWork, turnState) == 0x41E4);
static_assert(offsetof(HorseWork, turnTime) == 0x41E8);
static_assert(offsetof(HorseWork, keptSteer) == 0x41EC);
static_assert(offsetof(HorseWork, padNeutralTime) == 0x41F0);
static_assert(offsetof(HorseWork, semiAutomaticCtrl) == 0x41F4);
static_assert(offsetof(HorseWork, runShiftUp) == 0x41F8);
static_assert(offsetof(HorseWork, walkShiftUp) == 0x41FC);
static_assert(offsetof(HorseWork, steerDecided) == 0x4200);
static_assert(offsetof(HorseWork, advertisFlag) == 0x4204);
static_assert(offsetof(HorseWork, forceScriptKey) == 0x4208);
static_assert(offsetof(HorseWork, accelTimes) == 0x4210);
static_assert(offsetof(HorseWork, repeatAccelTime) == 0x421C);
static_assert(offsetof(HorseWork, life) == 0x4220);
static_assert(offsetof(HorseWork, targetHeading) == 0x4224);
static_assert(offsetof(HorseWork, deathTimer) == 0x4228);
static_assert(offsetof(HorseWork, unused_422C) == 0x422C);
static_assert(offsetof(HorseWork, angleFromPlayerToHorse) == 0x4234);
static_assert(offsetof(HorseWork, rayHitColAttr) == 0x4238);
static_assert(offsetof(HorseWork, stillnessTimer) == 0x4240);
static_assert(offsetof(HorseWork, standSelect) == 0x4244);
static_assert(offsetof(HorseWork, bridleObj) == 0x4248);
static_assert(sizeof(HorseWork) == 0x4250);  // nico_horseRStart: _SCRMallocAlign(.., 0x4250, 0x10)

}  // namespace gamecore
