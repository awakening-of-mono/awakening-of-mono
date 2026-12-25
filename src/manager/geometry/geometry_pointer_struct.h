#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

enum GeometryPointerState : std::int32_t {  // guess
    kGeoPtrGlobal = 0,                      // guess
    kGeoPtrObjectNode = 1,                  // guess
    kGeoPtrCollisionNodeLocal = 2,          // guess
    kGeoPtrCollisionSt = 3,                 // guess
    kGeoPtrCollisionEdge = 4,               // guess
    kGeoPtrCollisionZNormal = 5,            // guess
    kGeoPtrGlobalPointer = 6,               // guess
    kGeoPtrGlobalPosPointer = 7,            // guess
    kGeoPtrNodePosGlobalRot = 8,            // guess
    kGeoPtrChainPos = 9,                    // guess
    kGeoPtrVariableXzSurf = 10,             // guess
};

// The MATERIAL field of a collision attribute, bits 10..14 (attr & 0x7C00), as the masked value. Names from the
// game's own table collisionMaterialNames (DEBUG_disp_collision_attribute_info "MATERI : %s").
enum CollisionMaterial : std::uint32_t {
    kCollisionMaterialNothing = 0x0000,
    kCollisionMaterialStone = 0x0400,
    kCollisionMaterialGrass = 0x0800,
    kCollisionMaterialMetal = 0x0C00,
    kCollisionMaterialRock = 0x1000,
    kCollisionMaterialGravel = 0x1400,
    kCollisionMaterialSoil = 0x1800,
    kCollisionMaterialWood = 0x1C00,
    kCollisionMaterialSand = 0x2000,
    kCollisionMaterialWater8Bottom = 0x2400,
    kCollisionMaterialLeaf = 0x2800,
    kCollisionMaterialSkin = 0x2C00,
    kCollisionMaterialFur = 0x3000,
    kCollisionMaterialBone = 0x3400,
    kCollisionMaterialSwamp = 0x3800,
    kCollisionMaterialWaterLow = 0x3C00,
    kCollisionMaterialGrassLong = 0x4000,
    kCollisionMaterialWater1Top = 0x4400,
    kCollisionMaterialWater1Bottom = 0x4800,
    kCollisionMaterialWater2Top = 0x4C00,
    kCollisionMaterialWater2Bottom = 0x5000,
    kCollisionMaterialWater3Top = 0x5400,
    kCollisionMaterialWater3Bottom = 0x5800,
    kCollisionMaterialWater4Top = 0x5C00,
    kCollisionMaterialWater4Bottom = 0x6000,
    kCollisionMaterialWater5Top = 0x6400,
    kCollisionMaterialWater5Bottom = 0x6800,
    kCollisionMaterialWater6Top = 0x6C00,
    kCollisionMaterialWater6Bottom = 0x7000,
    kCollisionMaterialWater7Top = 0x7400,
    kCollisionMaterialWater7Bottom = 0x7800,
    kCollisionMaterialWater8Top = 0x7C00,
};

// The other fields of a collision attribute word, as DEBUG_disp_collision_attribute_info prints them (BOSS .. PATH);
// the weak class (bits 54..55) and the hard-mode bit (56) are the weak files'. The value sets below are masked
// values named from the game's tables collisionPartsNames, collisionActionNames, collisionEtcNames,
// collisionCamOptNames and collisionDpNames.
enum CollisionAttrField : std::uint64_t {
    kCollisionAttrBoss = 0x1ull,
    kCollisionAttrSlip = 0x2ull,
    kCollisionAttrGrip = 0x4ull,
    kCollisionAttrDamage = 0x8ull,
    kCollisionAttrPartsMask = 0x3F0ull,
    kCollisionAttrMaterialMask = 0x7C00ull,
    kCollisionAttrCameraMask = 0x1F8000ull,
    kCollisionAttrEventMask = 0x1E00000ull,
    kCollisionAttrActionMask = 0x7C000000ull,
    kCollisionAttrEtcMask = 0xF80000000ull,
    kCollisionAttrCamPlaceMask = 0x3F000000000ull,
    kCollisionAttrCamOptMask = 0x3C0000000000ull,
    kCollisionAttrDpMask = 0x3F800000000000ull,
    kCollisionAttrWeakMask = 0xC0000000000000ull,
    kCollisionAttrHardOnly = 0x100000000000000ull,
    kCollisionAttrPath = 0x2000000000000000ull,
};
// The lowest bit of each multi-bit field: (attr & kMask) >> kShift is the row of its name table.
inline constexpr int kCollisionAttrPartsShift = 4;
inline constexpr int kCollisionAttrMaterialShift = 10;
inline constexpr int kCollisionAttrCameraShift = 15;
inline constexpr int kCollisionAttrEventShift = 21;
inline constexpr int kCollisionAttrActionShift = 26;
inline constexpr int kCollisionAttrEtcShift = 31;
inline constexpr int kCollisionAttrCamPlaceShift = 36;
inline constexpr int kCollisionAttrCamOptShift = 42;
inline constexpr int kCollisionAttrDpShift = 47;

enum CollisionParts : std::uint64_t {
    kCollisionPartsHead1 = 0x10ull,
    kCollisionPartsHead2 = 0x20ull,
    kCollisionPartsEye = 0x30ull,
    kCollisionPartsEar = 0x40ull,
    kCollisionPartsMouth = 0x50ull,
    kCollisionPartsShoulderR1 = 0x60ull,
    kCollisionPartsShoulderR2 = 0x70ull,
    kCollisionPartsShoulderL1 = 0x80ull,
    kCollisionPartsShoulderL2 = 0x90ull,
    kCollisionPartsArmR1 = 0xA0ull,
    kCollisionPartsArmR2 = 0xB0ull,
    kCollisionPartsArmL1 = 0xC0ull,
    kCollisionPartsArmL2 = 0xD0ull,
    kCollisionPartsThighR1 = 0xE0ull,
    kCollisionPartsThighR2 = 0xF0ull,
    kCollisionPartsThighL1 = 0x100ull,
    kCollisionPartsThighL2 = 0x110ull,
    kCollisionPartsLegR1 = 0x120ull,
    kCollisionPartsLegR2 = 0x130ull,
    kCollisionPartsLegL1 = 0x140ull,
    kCollisionPartsLegL2 = 0x150ull,
    kCollisionPartsBreastR = 0x160ull,
    kCollisionPartsBreastL = 0x170ull,
    kCollisionPartsBellyR = 0x180ull,
    kCollisionPartsBellyL = 0x190ull,
    kCollisionPartsBackR1 = 0x1A0ull,
    kCollisionPartsBackR2 = 0x1B0ull,
    kCollisionPartsBackL1 = 0x1C0ull,
    kCollisionPartsBackL2 = 0x1D0ull,
    kCollisionPartsHip1 = 0x1E0ull,
    kCollisionPartsHip2 = 0x1F0ull,
    kCollisionPartsTaleR1 = 0x200ull,
    kCollisionPartsTaleR2 = 0x210ull,
    kCollisionPartsTaleL1 = 0x220ull,
    kCollisionPartsTaleL2 = 0x230ull,
    kCollisionPartsSuneR1 = 0x240ull,
    kCollisionPartsSuneR2 = 0x250ull,
    kCollisionPartsSuneL1 = 0x260ull,
    kCollisionPartsSuneL2 = 0x270ull,
    kCollisionPartsElbowR1 = 0x280ull,
    kCollisionPartsElbowR2 = 0x290ull,
    kCollisionPartsElbowL1 = 0x2A0ull,
    kCollisionPartsElbowL2 = 0x2B0ull,
    kCollisionPartsNeckR1 = 0x2C0ull,
    kCollisionPartsNeckR2 = 0x2D0ull,
    kCollisionPartsNeckL1 = 0x2E0ull,
    kCollisionPartsNeckL2 = 0x2F0ull,
    kCollisionPartsKneeR1 = 0x300ull,
    kCollisionPartsKneeR2 = 0x310ull,
    kCollisionPartsKneeL1 = 0x320ull,
    kCollisionPartsKneeL2 = 0x330ull,
    kCollisionPartsFootR1 = 0x340ull,
    kCollisionPartsFootR2 = 0x350ull,
    kCollisionPartsFootL1 = 0x360ull,
    kCollisionPartsFootL2 = 0x370ull,
    kCollisionPartsCheekR1 = 0x380ull,
    kCollisionPartsCheekR2 = 0x390ull,
    kCollisionPartsCheekL1 = 0x3A0ull,
    kCollisionPartsCheekL2 = 0x3B0ull,
};

enum CollisionAction : std::uint64_t {
    kCollisionActHorseJump = 0x4000000ull,
    kCollisionActHorseSpeedLow = 0x8000000ull,
    kCollisionActHorseSpeedMid = 0xC000000ull,
    kCollisionActHorseSpeedHigh = 0x10000000ull,
    kCollisionActOnehandEdge = 0x14000000ull,
    kCollisionActEdgeNoHang = 0x18000000ull,
    kCollisionActHorseR = 0x1C000000ull,
    kCollisionActHorseL = 0x20000000ull,
    kCollisionActThruByRolling = 0x24000000ull,
    kCollisionActAirresistMove = 0x28000000ull,
    kCollisionActBossDeadBody = 0x2C000000ull,
    kCollisionActGripWall = 0x30000000ull,
    kCollisionActJumpWall = 0x34000000ull,
    kCollisionActAnimalMove = 0x38000000ull,
    kCollisionActBirdMove = 0x3C000000ull,
    kCollisionActHorseNonStop = 0x40000000ull,
    kCollisionActEdgeJump = 0x44000000ull,
    kCollisionActNoReactionWall = 0x48000000ull,
    kCollisionActNoJumpFloor = 0x4C000000ull,
    kCollisionActPray = 0x50000000ull,
    kCollisionActAbsoluteSlip = 0x54000000ull,
    kCollisionActAbsoluteSlip2 = 0x58000000ull,
    kCollisionActBoundDeath = 0x5C000000ull,
    kCollisionActDeathWater = 0x60000000ull,
    kCollisionActFallWall = 0x64000000ull,
    kCollisionActFlyWall = 0x68000000ull,
    kCollisionActBirdWall = 0x6C000000ull,
    kCollisionActHorseAbsoluteSlip = 0x70000000ull,
    kCollisionActDoublehandEdge = 0x74000000ull,
    kCollisionActHorseStandbyOff = 0x78000000ull,
    kCollisionActHorseStandbyOn = 0x7C000000ull,
};

enum CollisionEtc : std::uint64_t {
    kCollisionEtcMizo = 0x80000000ull,
    kCollisionEtcExplodeThrough = 0x100000000ull,
    kCollisionEtcAnimalNotEnter = 0x180000000ull,
    kCollisionEtcHorseOnlyStop = 0x200000000ull,
    kCollisionEtcCameraOnlyStop = 0x280000000ull,
    kCollisionEtcHorseAt = 0x300000000ull,
    kCollisionEtcArrowThrough = 0x380000000ull,
    kCollisionEtcTimeAttackQuit = 0x400000000ull,
    kCollisionEtcEdgepointOnlyCol = 0x480000000ull,
    kCollisionEtcHorseAt2 = 0x500000000ull,
    kCollisionEtcArrowNoDamage = 0x580000000ull,
    kCollisionEtcBossAttackWall = 0x600000000ull,
    kCollisionEtcHorseReactionWall = 0x680000000ull,
    kCollisionEtcPlayerAttackFail2 = 0x700000000ull,
    kCollisionEtcVrWall = 0x780000000ull,
    kCollisionEtcIkAndEffThrough = 0x800000000ull,
    kCollisionEtcDemoStart = 0x880000000ull,
    kCollisionEtcDemoStandby = 0x900000000ull,
    kCollisionEtcDemoCansel = 0x980000000ull,
    kCollisionEtcDangerFloor = 0xA00000000ull,
    kCollisionEtcHellDangerWall = 0xA80000000ull,
    kCollisionEtcEdgeAbsoluteGrip = 0xB00000000ull,
    kCollisionEtcHorseStopPasThrough = 0xB80000000ull,
    kCollisionEtcBossStatue = 0xC00000000ull,
    kCollisionEtcHandslip = 0xC80000000ull,
    kCollisionEtcSeColIgnore = 0xD00000000ull,
    kCollisionEtcTrig1 = 0xD80000000ull,
    kCollisionEtcTrig2 = 0xE00000000ull,
    kCollisionEtcTrig3 = 0xE80000000ull,
    kCollisionEtcTrig4 = 0xF00000000ull,
    kCollisionEtcTrig5 = 0xF80000000ull,
};

enum CollisionCamOpt : std::uint64_t {
    kCollisionCamOptRayThrough = 0x40000000000ull,
    kCollisionCamOptLeave = 0x80000000000ull,
    kCollisionCamOptNoNearUp = 0xC0000000000ull,
    kCollisionCamOptNoEdgeCamUp = 0x100000000000ull,
    kCollisionCamOptLocalVsOfst = 0x140000000000ull,
    kCollisionCamOptNoNearEdgeUp = 0x180000000000ull,
    kCollisionCamOptAbsoluteWindFloat = 0x1C0000000000ull,
    kCollisionCamOptCameraOnlyThrough = 0x200000000000ull,
    kCollisionCamOptHorseLookAtOfstDec = 0x240000000000ull,
    kCollisionCamOptDelayEdgeCamUp = 0x280000000000ull,
    kCollisionCamOptLookAtOfstCut = 0x2C0000000000ull,
    kCollisionCamOptNoNearUpLookAtOfstCut = 0x300000000000ull,
    kCollisionCamOptRayThroughLookAtOfstCut = 0x340000000000ull,
};

enum CollisionDp : std::uint64_t {
    kCollisionDpSplHorseRunStop = 0x21000000000000ull,
    kCollisionDpSplHorseNearEventNo = 0x21800000000000ull,
    kCollisionDpSplEndPlayableEdge = 0x22000000000000ull,
    kCollisionDpSplAbsoluteSlip = 0x22800000000000ull,
    kCollisionDpSplDangerFloor = 0x23000000000000ull,
    kCollisionDpSplAbsoluteSwordLightHit = 0x23800000000000ull,
    kCollisionDpSwordHitOnly = 0x24000000000000ull,
    kCollisionDpSplBgmOrient = 0x24800000000000ull,
    kCollisionDpSplSwordThrough = 0x25000000000000ull,
    kCollisionDpSplGerden = 0x25800000000000ull,
    kCollisionDpSplGerdenOutLoadF15 = 0x26000000000000ull,
    kCollisionDpSplGerdenLoadF15 = 0x26800000000000ull,
    kCollisionDpSplGerdenLoadF2 = 0x27000000000000ull,
    kCollisionDpSplEdgeNoHang = 0x27800000000000ull,
};

// CopyGeometryPointer copies eight doublewords; every setter stores the state word at +0x30.
struct GeometryPointer {
    union {
        float quaternion[4];
        std::int32_t edge[3];
        struct {
            std::int32_t object;
            std::int32_t parentNodeId;
            float s;
            float t;
        };
    };
    union {
        float position[4];  // a quaternion in the kGeoPtrGlobalPointer and kGeoPtrNodePosGlobalRot states
        std::int32_t otherSide;
    };
    float localOffset[4];  // a quaternion in the kGeoPtrGlobalPosPointer state  // guess
    std::int32_t state;
    std::uint32_t unused_34;  // copied with the struct, never read
    std::uint32_t unused_38;  // copied with the struct, never read (a host debug log prints it)
    std::uint32_t unused_3C;  // copied with the struct, never read
};

static_assert(offsetof(GeometryPointer, quaternion) == 0x00);
static_assert(offsetof(GeometryPointer, edge) == 0x00);
static_assert(offsetof(GeometryPointer, object) == 0x00);
static_assert(offsetof(GeometryPointer, parentNodeId) == 0x04);
static_assert(offsetof(GeometryPointer, s) == 0x08);
static_assert(offsetof(GeometryPointer, t) == 0x0C);
static_assert(offsetof(GeometryPointer, position) == 0x10);
static_assert(offsetof(GeometryPointer, otherSide) == 0x10);
static_assert(offsetof(GeometryPointer, localOffset) == 0x20);
static_assert(offsetof(GeometryPointer, state) == 0x30);
static_assert(offsetof(GeometryPointer, unused_34) == 0x34);
static_assert(offsetof(GeometryPointer, unused_38) == 0x38);
static_assert(offsetof(GeometryPointer, unused_3C) == 0x3C);
static_assert(sizeof(GeometryPointer) == 0x40);

}  // namespace manager
