#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The eight button-index words processCharaCtrlMailAndMotion reads from its third argument: the first eight words of
// GcGlobalVar::playerControlButtonContext, which optionMenuParamSetLoadData fills from the button-configuration rows.
struct CharaCtrlInputIndexRec {
    std::int32_t prevWeaponButton;    // guess
    std::int32_t nextWeaponButton;    // guess
    std::int32_t jumpButton;          // guess
    std::int32_t attackButton;        // guess
    std::int32_t actionButton;        // guess
    std::int32_t horseCallButton;     // guess
    std::int32_t grabButton;          // guess
    std::int32_t viewColossusButton;  // guess
};
static_assert(offsetof(CharaCtrlInputIndexRec, prevWeaponButton) == 0x00);
static_assert(offsetof(CharaCtrlInputIndexRec, nextWeaponButton) == 0x04);
static_assert(offsetof(CharaCtrlInputIndexRec, jumpButton) == 0x08);
static_assert(offsetof(CharaCtrlInputIndexRec, attackButton) == 0x0C);
static_assert(offsetof(CharaCtrlInputIndexRec, actionButton) == 0x10);
static_assert(offsetof(CharaCtrlInputIndexRec, horseCallButton) == 0x14);
static_assert(offsetof(CharaCtrlInputIndexRec, grabButton) == 0x18);
static_assert(offsetof(CharaCtrlInputIndexRec, viewColossusButton) == 0x1C);
static_assert(sizeof(CharaCtrlInputIndexRec) == 0x20);

// One 0x50 block per option node at CharacterClass::legIkBlocks (entityPerFrameUpdate steps by 0x50). No size: +0x40 is
// the last offset InitCharacterObj writes.
struct LegIkBlock {           // guess
    float legPos[4];          // guess
    float curveCtrlStart[4];  // guess
    float curveCtrlEnd[4];    // guess
    float groundHit[4];       // guess
    float lift;               // guess
};
static_assert(offsetof(LegIkBlock, legPos) == 0x00);
static_assert(offsetof(LegIkBlock, curveCtrlStart) == 0x10);
static_assert(offsetof(LegIkBlock, curveCtrlEnd) == 0x20);
static_assert(offsetof(LegIkBlock, groundHit) == 0x30);
static_assert(offsetof(LegIkBlock, lift) == 0x40);

// AdditionMotion::state: -2 a free slot, 0 playing, -1 its animation ran out (sub_animation_slots).
enum : std::int32_t { kAdditionMotionFree = -2, kAdditionMotionEnded = -1, kAdditionMotionActive = 0 };

// One entry of CharacterClass::additionMotions: SearchSubAnimation steps `p += 0x80`.
struct AdditionMotion {  // guess
    std::uint8_t pad00[0x4];
    std::int32_t curAnimation;  // guess
    std::uint8_t pad08[0x4];
    float animationFrame;      // guess
    float pastAnimationFrame;  // guess
    std::uint8_t pad14[0x18];
    float motionStretchRatio;             // guess
    float invMotionStretchRatio;          // guess
    std::int32_t animeFrameTableInfo[4];  // guess
    std::int32_t state;                   // guess
    std::uint8_t pad48[0x8];
    float blendLength;  // guess
    float blendRatio;   // guess
    std::uint8_t pad58[0x8];
    float rootOffset[4];  // root position minus its frame-0 position, blended (skelAnimTransformBlend); guess
    float rootDelta[4];   // GetMotionRootInfo's frame-to-frame root move; guess
};
static_assert(offsetof(AdditionMotion, curAnimation) == 0x4);
static_assert(offsetof(AdditionMotion, animationFrame) == 0xC);
static_assert(offsetof(AdditionMotion, pastAnimationFrame) == 0x10);
static_assert(offsetof(AdditionMotion, motionStretchRatio) == 0x2C);
static_assert(offsetof(AdditionMotion, invMotionStretchRatio) == 0x30);
static_assert(offsetof(AdditionMotion, animeFrameTableInfo) == 0x34);
static_assert(offsetof(AdditionMotion, state) == 0x44);
static_assert(offsetof(AdditionMotion, blendLength) == 0x50);
static_assert(offsetof(AdditionMotion, blendRatio) == 0x54);
static_assert(offsetof(AdditionMotion, rootOffset) == 0x60);
static_assert(offsetof(AdditionMotion, rootDelta) == 0x70);
static_assert(sizeof(AdditionMotion) == 0x80);

enum CharaPadFlags : std::uint64_t {
    kCharaPadGrabPressed = 0x1ull,            // guess
    kCharaPadAttackPressed = 0x2ull,          // guess
    kCharaPadAttackHeld = 0x4ull,             // guess
    kCharaPadActionPressed = 0x8ull,          // guess
    kCharaPadActionHeld = 0x10ull,            // guess
    kCharaPadViewColossusPressed = 0x20ull,   // guess
    kCharaPadViewColossusHeld = 0x40ull,      // guess
    kCharaPadViewColossusReleased = 0x80ull,  // guess
    kCharaPadR1Pressed = 0x100ull,            // guess
    kCharaPadSelectPressed = 0x200ull,        // guess
    kCharaPadUpPressed = 0x400ull,            // guess
    kCharaPadUpHeld = 0x800ull,               // guess
    kCharaPadPrevWeaponPressed = 0x1000ull,   // guess
    kCharaPadLeftHeld = 0x2000ull,            // guess
    kCharaPadNextWeaponPressed = 0x4000ull,   // guess
    kCharaPadRightHeld = 0x8000ull,           // guess
    kCharaPadDownPressed = 0x10000ull,        // guess
    kCharaPadDownHeld = 0x20000ull,           // guess
    kCharaPadDirectInput = 0x40000ull,        // guess
};

// The 28-byte record CharaCtrlSetScriptCtrlStatusCallBack fills and InitScriptControlButtonCallBack resets; retail
// copies it whole (ldl/ldr + sdl/sdr x3, lw/sw), so its words pair as 64-bit loads at +0x00/+0x08/+0x10.
struct ScriptControlButtonCallBack {  // guess
    std::int32_t statusBit;           // guess
    std::uint32_t enterFunc;          // guess
    std::uint32_t enterArg;           // guess
    std::uint32_t leaveFunc;          // guess
    std::uint32_t leaveArg;           // guess
    std::uint32_t cancelFunc;         // guess
    std::int32_t cancelArg;           // guess
};
static_assert(offsetof(ScriptControlButtonCallBack, statusBit) == 0x00);
static_assert(offsetof(ScriptControlButtonCallBack, enterFunc) == 0x04);
static_assert(offsetof(ScriptControlButtonCallBack, enterArg) == 0x08);
static_assert(offsetof(ScriptControlButtonCallBack, leaveFunc) == 0x0C);
static_assert(offsetof(ScriptControlButtonCallBack, leaveArg) == 0x10);
static_assert(offsetof(ScriptControlButtonCallBack, cancelFunc) == 0x14);
static_assert(offsetof(ScriptControlButtonCallBack, cancelArg) == 0x18);
static_assert(sizeof(ScriptControlButtonCallBack) == 0x1C);

// The record CheckControlDef reads as its def argument: CharacterClass::controlDef (anime_table_walker) or the AI work
// (chara_aiaction_decision). processCharaCtrlMailAndMotion fills +0x00..+0x7F from the pad and copies it to +0x80, the
// block CheckControlDef reads; computeSecureParentLinkInfo fills +0x100..+0x1BF.
struct CharaControlInput {               // guess
    float padStickLengthSq;              // guess
    float padStickY;                     // guess
    float padStickX;                     // also SCRPlayableCharaTurnDirectInput // guess
    std::int32_t padStickStableFrames;   // guess
    float padCameraStick[4];             // guess
    std::int32_t padJumpPressed;         // guess
    std::int32_t padJumpHeld;            // guess
    float padJumpHeldTime;               // guess
    std::int32_t padJumpReleased;        // guess
    float padJumpReleasedHeldTime;       // guess
    std::int32_t padHorseCallPressed;    // guess
    std::int32_t padHorseCallHeld;       // guess
    float padHorseCallHeldTime;          // guess
    std::int32_t padHorseCallReleased;   // guess
    float padHorseCallReleasedHeldTime;  // guess
    std::int32_t padL3Pressed;           // guess
    std::int32_t padL3Held;              // guess
    float padL3HeldTime;                 // guess
    std::int32_t padL3Released;          // guess
    float padL3ReleasedHeldTime;         // guess
    std::int32_t padR3Pressed;           // guess
    std::int32_t padR3Held;              // guess
    float padR3HeldTime;                 // guess
    std::int32_t padR3Released;          // guess
    float padR3ReleasedHeldTime;         // guess
    std::int32_t padGrabHeld;            // guess
    float padGrabHeldTime;               // guess
    std::uint64_t padButtonFlags;        // guess
    float stickLengthSq;                 // guess
    float stickY;                        // guess
    float stickX;                        // also SCRCharaTurnDirectInput // guess
    std::int32_t stickStableFrames;      // guess
    std::uint8_t pad90[0x10];
    std::int32_t jumpPressed;         // guess
    std::int32_t jumpHeld;            // guess
    float jumpHeldTime;               // guess
    std::int32_t jumpReleased;        // guess
    float jumpReleasedHeldTime;       // guess
    std::int32_t horseCallPressed;    // guess
    std::int32_t horseCallHeld;       // guess
    float horseCallHeldTime;          // guess
    std::int32_t horseCallReleased;   // guess
    float horseCallReleasedHeldTime;  // guess
    std::int32_t l3Pressed;           // guess
    std::int32_t l3Held;              // guess
    float l3HeldTime;                 // guess
    std::int32_t l3Released;          // guess
    float l3ReleasedHeldTime;         // guess
    std::int32_t r3Pressed;           // guess
    std::int32_t r3Held;              // guess
    float r3HeldTime;                 // guess
    std::int32_t r3Released;          // guess
    float r3ReleasedHeldTime;         // guess
    std::int32_t grabHeld;            // guess
    float grabHeldTime;               // guess
    std::int64_t buttonFlags;         // guess
    std::int32_t turnYAngleValid;     // guess
    float turnYAngle;                 // guess
    std::uint8_t pad108[0x8];
    float groundVelocityDeltaDirX;  // guess
    float groundVelocityDeltaDirY;  // guess
    float groundVelocityDeltaDirZ;  // guess
    std::uint8_t pad11C[0x4];
    float groundVelocityDirX;  // guess
    float groundVelocityDirY;  // guess
    float groundVelocityDirZ;  // guess
    std::uint8_t pad12C[0x4];
    float localLandingVelocityX;  // guess
    float localLandingVelocityY;  // guess
    float localLandingVelocityZ;  // guess
    std::uint8_t pad13C[0x4];
    float landingSpeedSq;        // guess
    float downAngleYZ;           // guess
    float downAngleXZ;           // guess
    float tiltAngle;             // guess
    float localGroundVelocityX;  // guess
    float localGroundVelocityY;  // guess
    float localGroundVelocityZ;  // guess
    std::uint8_t pad15C[0x14];
    float groundVelocityHeading;  // guess
    float groundSpeedSq;          // guess
    std::uint8_t pad178[0x8];
    float negLocalWindX;  // guess
    float negLocalWindY;  // guess
    float negLocalWindZ;  // guess
    std::uint8_t pad18C[0x14];
    float windHeading;             // guess
    std::int32_t damageSheetType;  // guess
    std::int32_t weaponDamaged;    // guess
    float damageAngleXZ;           // guess
    float damageAngleYZ;           // guess
    std::uint8_t pad1B4[0xC];
    std::int64_t scriptCtrlStatus;
    std::int64_t outsideScriptCtrlStatus;
    ScriptControlButtonCallBack scriptCtrlStatusCallBack;
    std::int32_t playerControlled;  // guess
};
static_assert(offsetof(CharaControlInput, padStickLengthSq) == 0x00);
static_assert(offsetof(CharaControlInput, padStickX) == 0x08);
static_assert(offsetof(CharaControlInput, padStickStableFrames) == 0x0C);
static_assert(offsetof(CharaControlInput, padCameraStick) == 0x10);
static_assert(offsetof(CharaControlInput, padJumpPressed) == 0x20);
static_assert(offsetof(CharaControlInput, padJumpHeldTime) == 0x28);
static_assert(offsetof(CharaControlInput, padHorseCallHeldTime) == 0x3C);
static_assert(offsetof(CharaControlInput, padL3HeldTime) == 0x50);
static_assert(offsetof(CharaControlInput, padR3ReleasedHeldTime) == 0x6C);
static_assert(offsetof(CharaControlInput, padGrabHeldTime) == 0x74);
static_assert(offsetof(CharaControlInput, padButtonFlags) == 0x78);
static_assert(offsetof(CharaControlInput, stickLengthSq) == 0x80);
static_assert(offsetof(CharaControlInput, stickY) == 0x84);
static_assert(offsetof(CharaControlInput, stickX) == 0x88);
static_assert(offsetof(CharaControlInput, stickStableFrames) == 0x8C);
static_assert(offsetof(CharaControlInput, jumpPressed) == 0xA0);
static_assert(offsetof(CharaControlInput, jumpHeld) == 0xA4);
static_assert(offsetof(CharaControlInput, jumpHeldTime) == 0xA8);
static_assert(offsetof(CharaControlInput, jumpReleased) == 0xAC);
static_assert(offsetof(CharaControlInput, jumpReleasedHeldTime) == 0xB0);
static_assert(offsetof(CharaControlInput, horseCallPressed) == 0xB4);
static_assert(offsetof(CharaControlInput, horseCallHeld) == 0xB8);
static_assert(offsetof(CharaControlInput, horseCallHeldTime) == 0xBC);
static_assert(offsetof(CharaControlInput, horseCallReleased) == 0xC0);
static_assert(offsetof(CharaControlInput, horseCallReleasedHeldTime) == 0xC4);
static_assert(offsetof(CharaControlInput, l3Pressed) == 0xC8);
static_assert(offsetof(CharaControlInput, l3Held) == 0xCC);
static_assert(offsetof(CharaControlInput, l3HeldTime) == 0xD0);
static_assert(offsetof(CharaControlInput, l3Released) == 0xD4);
static_assert(offsetof(CharaControlInput, l3ReleasedHeldTime) == 0xD8);
static_assert(offsetof(CharaControlInput, r3Pressed) == 0xDC);
static_assert(offsetof(CharaControlInput, r3Held) == 0xE0);
static_assert(offsetof(CharaControlInput, r3HeldTime) == 0xE4);
static_assert(offsetof(CharaControlInput, r3Released) == 0xE8);
static_assert(offsetof(CharaControlInput, r3ReleasedHeldTime) == 0xEC);
static_assert(offsetof(CharaControlInput, grabHeld) == 0xF0);
static_assert(offsetof(CharaControlInput, grabHeldTime) == 0xF4);
static_assert(offsetof(CharaControlInput, buttonFlags) == 0xF8);
static_assert(offsetof(CharaControlInput, turnYAngleValid) == 0x100);
static_assert(offsetof(CharaControlInput, turnYAngle) == 0x104);
static_assert(offsetof(CharaControlInput, groundVelocityDeltaDirX) == 0x110);
static_assert(offsetof(CharaControlInput, groundVelocityDeltaDirY) == 0x114);
static_assert(offsetof(CharaControlInput, groundVelocityDeltaDirZ) == 0x118);
static_assert(offsetof(CharaControlInput, groundVelocityDirX) == 0x120);
static_assert(offsetof(CharaControlInput, groundVelocityDirY) == 0x124);
static_assert(offsetof(CharaControlInput, groundVelocityDirZ) == 0x128);
static_assert(offsetof(CharaControlInput, localLandingVelocityX) == 0x130);
static_assert(offsetof(CharaControlInput, localLandingVelocityY) == 0x134);
static_assert(offsetof(CharaControlInput, localLandingVelocityZ) == 0x138);
static_assert(offsetof(CharaControlInput, landingSpeedSq) == 0x140);
static_assert(offsetof(CharaControlInput, downAngleYZ) == 0x144);
static_assert(offsetof(CharaControlInput, downAngleXZ) == 0x148);
static_assert(offsetof(CharaControlInput, tiltAngle) == 0x14C);
static_assert(offsetof(CharaControlInput, localGroundVelocityX) == 0x150);
static_assert(offsetof(CharaControlInput, localGroundVelocityY) == 0x154);
static_assert(offsetof(CharaControlInput, localGroundVelocityZ) == 0x158);
static_assert(offsetof(CharaControlInput, groundVelocityHeading) == 0x170);
static_assert(offsetof(CharaControlInput, groundSpeedSq) == 0x174);
static_assert(offsetof(CharaControlInput, negLocalWindX) == 0x180);
static_assert(offsetof(CharaControlInput, negLocalWindY) == 0x184);
static_assert(offsetof(CharaControlInput, negLocalWindZ) == 0x188);
static_assert(offsetof(CharaControlInput, windHeading) == 0x1A0);
static_assert(offsetof(CharaControlInput, damageSheetType) == 0x1A4);
static_assert(offsetof(CharaControlInput, weaponDamaged) == 0x1A8);
static_assert(offsetof(CharaControlInput, damageAngleXZ) == 0x1AC);
static_assert(offsetof(CharaControlInput, damageAngleYZ) == 0x1B0);
static_assert(offsetof(CharaControlInput, scriptCtrlStatus) == 0x1C0);
static_assert(offsetof(CharaControlInput, outsideScriptCtrlStatus) == 0x1C8);
static_assert(offsetof(CharaControlInput, playerControlled) == 0x1EC);
static_assert(offsetof(CharaControlInput, scriptCtrlStatusCallBack) == 0x1D0);
static_assert(offsetof(CharaControlInput, scriptCtrlStatusCallBack.enterFunc) == 0x1D4);
static_assert(offsetof(CharaControlInput, scriptCtrlStatusCallBack.cancelArg) == 0x1E8);
static_assert(sizeof(CharaControlInput) == 0x1F0);
// CharaControlInput::buttonFlags bit 9: SCRCharaDead sets it; CheckControlDef reads it as kCtrlCondDead.
inline constexpr std::int64_t kCharaButtonDead = 0x200;

enum CharaCtrlConditionKind : std::int32_t {      // guess
    kCtrlCondEnd = 0x01,                          // guess
    kCtrlCondParentPlaneSlope = 0x02,             // guess
    kCtrlCondParentPlaneSlopeAverage = 0x03,      // guess
    kCtrlCondParentColAttr = 0x04,                // guess
    kCtrlCondGroundVelocityDeltaDirX = 0x05,      // guess
    kCtrlCondGroundVelocityDeltaDirY = 0x06,      // guess
    kCtrlCondGroundVelocityDeltaDirZ = 0x07,      // guess
    kCtrlCondGroundVelocityDirX = 0x08,           // guess
    kCtrlCondGroundVelocityDirY = 0x09,           // guess
    kCtrlCondGroundVelocityDirZ = 0x0A,           // guess
    kCtrlCondGroundVelocityDeltaLen = 0x0B,       // guess
    kCtrlCondGroundSpeed = 0x0C,                  // guess
    kCtrlCondGroundVelocityHeading = 0x0D,        // guess
    kCtrlCondLocalGroundVelocityX = 0x0E,         // guess
    kCtrlCondLocalGroundVelocityY = 0x0F,         // guess
    kCtrlCondLocalGroundVelocityZ = 0x10,         // guess
    kCtrlCondWindOnPlane = 0x11,                  // guess
    kCtrlCondWindHeading = 0x12,                  // guess
    kCtrlCondNegLocalWindX = 0x13,                // guess
    kCtrlCondNegLocalWindY = 0x14,                // guess
    kCtrlCondNegLocalWindZ = 0x15,                // guess
    kCtrlCondParentPlaneUpwardEdgeSlope = 0x16,   // guess
    kCtrlCondParentPlaneUpperPlaneSlope = 0x17,   // guess
    kCtrlCondParentUpperPlaneAttr = 0x18,         // guess
    kCtrlCondParentEdgeEffectiveHeight = 0x19,    // guess
    kCtrlCondParentEdgeSide = 0x1A,               // guess
    kCtrlCondEdgeHeight = 0x1B,                   // guess
    kCtrlCondUpperPlaneSlope = 0x1C,              // guess
    kCtrlCondEdgeEffectiveHeight = 0x1D,          // guess
    kCtrlCondEdgeLost = 0x1E,                     // guess
    kCtrlCondNotClimbableWallA = 0x20,            // guess
    kCtrlCondNotClimbableWallB = 0x21,            // guess
    kCtrlCondVColDistance = 0x22,                 // guess
    kCtrlCondVColPlaneAttr = 0x23,                // guess
    kCtrlCondVColTurnYAngle = 0x24,               // guess
    kCtrlCondVColPlaneSlope = 0x25,               // guess
    kCtrlCondHColFound = 0x26,                    // guess
    kCtrlCondHColAttr = 0x27,                     // guess
    kCtrlCondHColSlope = 0x28,                    // guess
    kCtrlCondLocalLandingVelocityX = 0x29,        // guess
    kCtrlCondLocalLandingVelocityY = 0x2A,        // guess
    kCtrlCondLocalLandingVelocityZ = 0x2B,        // guess
    kCtrlCondLandingSpeed = 0x2C,                 // guess
    kCtrlCondNipPlaneDistance = 0x2D,             // guess
    kCtrlCondNipPlaneSlope = 0x2E,                // guess
    kCtrlCondSlideCornerHit = 0x2F,               // guess
    kCtrlCondVColControlMode = 0x32,              // guess
    kCtrlCondHColControlMode = 0x33,              // guess
    kCtrlCondPendulumStepDone = 0x34,             // guess
    kCtrlCondPendulumPastEdge = 0x35,             // guess
    kCtrlCondControlMode = 0x36,                  // guess
    kCtrlCondScriptSwitch = 0x37,                 // guess
    kCtrlCondScriptCtrlKey = 0x38,                // guess
    kCtrlCondOutsideScriptCtrlKey = 0x39,         // guess
    kCtrlCondLostGround = 0x3A,                   // guess
    kCtrlCondFallDownDamage = 0x3B,               // guess
    kCtrlCondDownAngleXZ = 0x3C,                  // guess
    kCtrlCondDownAngleYZ = 0x3D,                  // guess
    kCtrlCondFallDistance = 0x3E,                 // guess
    kCtrlCondLandingSurfaceHit = 0x3F,            // guess
    kCtrlCondStickLength = 0x40,                  // guess
    kCtrlCondTurnYAngle = 0x41,                   // guess
    kCtrlCondStickX = 0x42,                       // guess
    kCtrlCondStickY = 0x43,                       // guess
    kCtrlCondStickStableFrames = 0x44,            // guess
    kCtrlCondPlayerControlled = 0x45,             // guess
    kCtrlCondHasControlledTarget = 0x46,          // guess
    kCtrlCondControlTargetControlMode = 0x47,     // guess
    kCtrlCondControlledTargetAttr = 0x48,         // guess
    kCtrlCondControlledTargetControlMode = 0x49,  // guess
    kCtrlCondMotionSpeedAtMax = 0x4A,             // guess
    kCtrlCondMotionSpeedAtMin = 0x4B,             // guess
    kCtrlCondRelationAttr = 0x4C,                 // guess
    kCtrlCondParentPlaneTurnYAngle = 0x4D,        // guess
    kCtrlCondSlopeUpwardAngleAverage = 0x4E,      // guess
    kCtrlCondChainFound = 0x4F,                   // guess
    kCtrlCondWaterSurfaceDamage = 0x50,           // guess
    kCtrlCondWaterDepth = 0x51,                   // guess
    kCtrlCondWaterIntrusion = 0x52,               // guess
    kCtrlCondTiltAngle = 0x53,                    // guess
    kCtrlCondCurAnimation = 0x54,                 // guess
    kCtrlCondSubAnimation = 0x55,                 // guess
    kCtrlCondControlTargetAnimation = 0x56,       // guess
    kCtrlCondDamageSheetType = 0x57,              // guess
    kCtrlCondDamageSurfaceAttr = 0x58,            // guess
    kCtrlCondDamageAngleXZ = 0x59,                // guess
    kCtrlCondDamageAngleYZ = 0x5A,                // guess
    kCtrlCondDamageWeaponType = 0x5B,             // guess
    kCtrlCondDamageWeaponClass = 0x5C,            // guess
    kCtrlCondLandingCancelled = 0x60,             // guess
    kCtrlCondLostParent = 0x61,                   // guess
    kCtrlCondGameClearCount = 0x62,               // guess
    kCtrlCondAreaExist = 0x63,                    // guess
    kCtrlCondSlideBlocked = 0x64,                 // guess
    kCtrlCondButtonBit3 = 0x65,                   // guess
    kCtrlCondButtonBit4 = 0x66,                   // guess
    kCtrlCondJumpPressed = 0x67,                  // guess
    kCtrlCondJumpHeldTime = 0x68,                 // guess
    kCtrlCondJumpReleased = 0x69,                 // guess
    kCtrlCondButtonBit1 = 0x6A,                   // guess
    kCtrlCondButtonBit2 = 0x6B,                   // guess
    kCtrlCondHorseCallPressed = 0x6C,             // guess
    kCtrlCondHorseCallHeldTime = 0x6D,            // guess
    kCtrlCondHorseCallReleased = 0x6E,            // guess
    kCtrlCondL3Pressed = 0x6F,                    // guess
    kCtrlCondL3HeldTime = 0x70,                   // guess
    kCtrlCondL3Released = 0x71,                   // guess
    kCtrlCondR3Pressed = 0x72,                    // guess
    kCtrlCondR3HeldTime = 0x73,                   // guess
    kCtrlCondR3Released = 0x74,                   // guess
    kCtrlCondDead = 0x75,                         // buttonFlags bit 9, which SCRCharaDead sets
    kCtrlCondButtonBit10 = 0x76,                  // guess
    kCtrlCondButtonBit11 = 0x77,                  // guess
    kCtrlCondButtonBit12 = 0x78,                  // guess
    kCtrlCondButtonBit13 = 0x79,                  // guess
    kCtrlCondButtonBit14 = 0x7A,                  // guess
    kCtrlCondButtonBit15 = 0x7B,                  // guess
    kCtrlCondButtonBit16 = 0x7C,                  // guess
    kCtrlCondButtonBit17 = 0x7D,                  // guess
    kCtrlCondButtonBit5 = 0x7E,                   // guess
    kCtrlCondButtonBit6 = 0x7F,                   // guess
    kCtrlCondButtonBit7 = 0x80,                   // guess
    kCtrlCondButtonBit0 = 0x81,                   // guess
    kCtrlCondGrabHeldTime = 0x82,                 // guess
    kCtrlCondButtonBit8 = 0x83,                   // guess
};

// The record CharacterClass::controlMode points at. +0 is a packed back-reference to its 0x10-byte rows (the sheet
// count is the row count, PredictMotionOrientByScriptCtrl); DEBUG_get_cntrl_mode_name returns +8. No size.
struct ControlModeDef {     // guess
    std::uint32_t rowsRef;  // guess
    std::uint8_t pad04[0x4];
    std::uint32_t name;         // guess
    std::int32_t syncSlotKind;  // findMotionSlotByKind's kind for the sync partner's slot; < 0 none  // guess
};
static_assert(offsetof(ControlModeDef, rowsRef) == 0x0);
static_assert(offsetof(ControlModeDef, name) == 0x8);
static_assert(offsetof(ControlModeDef, syncSlotKind) == 0xC);

// One row of a control def: CheckControlDef walks them `row += 0x30` until +0 is 1. +0x14 is a packed back-reference.
struct ControlDef {
    std::int32_t conditionKind;  // guess
    float lowerLimit;            // guess
    std::uint8_t pad08[0x4];
    float upperLimit;  // guess
    std::uint8_t pad10[0x4];
    std::uint32_t auxRef;       // guess
    std::int64_t mask;          // guess
    std::int64_t compareValue;  // guess
    std::int32_t invert;        // guess
    std::uint8_t pad2C[0x4];
};
static_assert(offsetof(ControlDef, conditionKind) == 0x0);
static_assert(offsetof(ControlDef, lowerLimit) == 0x4);
static_assert(offsetof(ControlDef, upperLimit) == 0xC);
static_assert(offsetof(ControlDef, auxRef) == 0x14);
static_assert(offsetof(ControlDef, mask) == 0x18);
static_assert(offsetof(ControlDef, compareValue) == 0x20);
static_assert(offsetof(ControlDef, invert) == 0x28);
static_assert(sizeof(ControlDef) == 0x30);

// What GetControlCheckStatusFromGP fills from a geometry pointer and checkControlDefRowByStatus tests ControlDef rows
// against. The caller's buffer is 0x70 bytes; no more is written.
struct ControlCheckStatus {         // guess
    std::int32_t surfaceValid;      // guess
    float surfaceSlopeDegree;       // guess
    std::int64_t surfaceAttribute;  // guess
    std::int32_t groundValid;       // guess
    float heightAboveGround;        // guess
};
static_assert(offsetof(ControlCheckStatus, surfaceValid) == 0x0);
static_assert(offsetof(ControlCheckStatus, surfaceSlopeDegree) == 0x4);
static_assert(offsetof(ControlCheckStatus, surfaceAttribute) == 0x8);
static_assert(offsetof(ControlCheckStatus, groundValid) == 0x10);
static_assert(offsetof(ControlCheckStatus, heightAboveGround) == 0x14);
static_assert(sizeof(ControlCheckStatus) == 0x18);

// One entry of the array at ScriptLwsOriClass::nodeTrsArray: `arr += 0x50`; +0 is the object, +4 the non-isys
// resource (light, collision) deleteScriptLwsOrientObj hands to SubCallDeleteFuncNonISysObjTypeRes, then the node's
// four quads.
struct ScriptLwsOriNodeTrs {  // guess
    std::int32_t object;      // guess
    std::int32_t nonIsysObj;  // guess
    std::uint8_t pad08[0x8];
    float pos[4];       // guess
    float quat[4];      // guess
    float scale[4];     // guess
    float dissolve[4];  // the E slot of Get/SetTRS_Onake_From_ObjectAnimation (layout transparency)  // guess
};
static_assert(offsetof(ScriptLwsOriNodeTrs, object) == 0x0);
static_assert(offsetof(ScriptLwsOriNodeTrs, nonIsysObj) == 0x4);
static_assert(offsetof(ScriptLwsOriNodeTrs, pos) == 0x10);
static_assert(offsetof(ScriptLwsOriNodeTrs, quat) == 0x20);
static_assert(offsetof(ScriptLwsOriNodeTrs, scale) == 0x30);
static_assert(offsetof(ScriptLwsOriNodeTrs, dissolve) == 0x40);
static_assert(sizeof(ScriptLwsOriNodeTrs) == 0x50);

}  // namespace manager
