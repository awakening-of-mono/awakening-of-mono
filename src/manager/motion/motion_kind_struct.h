#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// A NICO.DAT motion-def (`_MotionKind`, 220 bytes by its type descriptor) or ph_motion_def (`_PHMotionKind`, same
// size and reference offsets) record. Only the offsets read through AnimationClass::curAnimation are named.
namespace manager {

struct MotionKind {
    std::uint8_t pad00[0x8];
    ::kernel::ps2mem::BackRef<void> rootDynamics;  // guess
    std::int32_t layoutRef;                        // guess
    std::uint8_t pad10[0x4];
    ::kernel::ps2mem::BackRef<void> hangRayList;  // the hang-point rays the player attr-status walk reads  // guess
    std::uint32_t
        playSpeedFlags;  // bit 1: the frame rate is scaled by the character's motion speed (2 on 2327, 3 on 103, 0 on 179 records)  // guess
    ::kernel::ps2mem::BackRef<void>
        takeoffVelocitySource;  // calcJumpTakeoffVelocity's source, read on the motion left  // guess
    std::uint8_t pad20[0x4];
    ::kernel::ps2mem::BackRef<void> rootTurn;         // applyMotionTurnToRootQuaternion's record  // guess
    ::kernel::ps2mem::BackRef<void> jumpVelocityDef;  // compared with the JumpVelocityDef_* exports  // guess
    std::uint8_t pad2C[0x4];
    ::kernel::ps2mem::BackRef<void> ikChain;  // guess
    std::uint32_t rootRotMode;                // resourceRot's axis mode: 0 none, 1/2 +-90 degrees, 3 180  // guess
    float windScale;                          // guess
    float waterSpeedScale;          // the play-rate scale while waterIntrusion exceeds waterDepthLimit  // guess
    float waterDepthLimit;          // guess
    std::uint8_t timeSlowFrames;    // nico_timeSlow's transition length in frames  // guess
    std::uint8_t timeResumeFrames;  // nico_timeResume's transition length in frames  // guess
    std::uint8_t pad46[0x2];
    ::kernel::ps2mem::BackRef<void> eventTableA;  // guess
    ::kernel::ps2mem::BackRef<void> eventTableB;  // guess
    union {
        std::uint8_t resource50[0xC];  // GetMotionResourceFrames takes its address
        struct {
            ::kernel::ps2mem::BackRef<void> ref50;
            ::kernel::ps2mem::BackRef<void> syncAnimA;  // guess
            ::kernel::ps2mem::BackRef<void> syncAnimB;  // guess
        };
    };
    std::int32_t frameRate;
    std::uint8_t pad60[0x8];
    std::uint32_t motionFlags;  // guess
    std::uint32_t cameraFlags;  // guess
    float unused_70;            // GetCharaRootDynamics f12, forwarded only as pendulum's unread f15
    std::int32_t rotationLimit;
    float rotationInterpTime;        // guess
    float airDragTime;               // guess
    float gravityScale;              // guess
    float slidePowBaseLow;           // low end of charrootdyn_addSlideElement's pow-base lerp  // guess
    float slidePowBaseHigh;          // high end of that lerp  // guess
    std::int32_t changeRootTurnDeg;  // -1000 keep the root, 1000 face the next motion, else degrees about Y  // guess
    std::int32_t motionType;         // guess
    std::uint32_t entryCode[5];      // PS2 code words run on entry  // guess
    std::uint32_t leaveCode[2];      // PS2 code words run on leave  // guess
    std::uint8_t padB0[0x4];
    float lifeRecoveryRate;  // the life change per second updateDamageRecoveryTime applies (negative drains)  // guess
    std::uint8_t padB8[0x10];
    ::kernel::ps2mem::BackRef<void> refC8;
    std::uint32_t dynamicCallFunc;   // PS2 code word SetMotionDynamicCallFunc stores  // guess
    std::uint32_t dynamicCallParam;  // guess
    std::uint32_t shiftList;         // guess
    std::uint32_t shiftCount;        // guess
};
static_assert(offsetof(MotionKind, rootDynamics) == 0x08);
static_assert(offsetof(MotionKind, layoutRef) == 0x0C);
static_assert(offsetof(MotionKind, hangRayList) == 0x14);
static_assert(offsetof(MotionKind, playSpeedFlags) == 0x18);
static_assert(offsetof(MotionKind, takeoffVelocitySource) == 0x1C);
static_assert(offsetof(MotionKind, rootTurn) == 0x24);
static_assert(offsetof(MotionKind, jumpVelocityDef) == 0x28);
static_assert(offsetof(MotionKind, ikChain) == 0x30);
static_assert(offsetof(MotionKind, rootRotMode) == 0x34);
static_assert(offsetof(MotionKind, timeSlowFrames) == 0x44);
static_assert(offsetof(MotionKind, timeResumeFrames) == 0x45);
static_assert(offsetof(MotionKind, eventTableA) == 0x48);
static_assert(offsetof(MotionKind, eventTableB) == 0x4C);
static_assert(offsetof(MotionKind, resource50) == 0x50);
static_assert(offsetof(MotionKind, windScale) == 0x38);
static_assert(offsetof(MotionKind, waterSpeedScale) == 0x3C);
static_assert(offsetof(MotionKind, waterDepthLimit) == 0x40);
static_assert(offsetof(MotionKind, ref50) == 0x50);
static_assert(offsetof(MotionKind, syncAnimA) == 0x54);
static_assert(offsetof(MotionKind, syncAnimB) == 0x58);
static_assert(offsetof(MotionKind, frameRate) == 0x5C);
static_assert(offsetof(MotionKind, airDragTime) == 0x7C);
static_assert(offsetof(MotionKind, gravityScale) == 0x80);
static_assert(offsetof(MotionKind, slidePowBaseLow) == 0x84);
static_assert(offsetof(MotionKind, slidePowBaseHigh) == 0x88);
static_assert(offsetof(MotionKind, motionFlags) == 0x68);
static_assert(offsetof(MotionKind, cameraFlags) == 0x6C);
static_assert(offsetof(MotionKind, unused_70) == 0x70);
static_assert(offsetof(MotionKind, rotationLimit) == 0x74);
static_assert(offsetof(MotionKind, rotationInterpTime) == 0x78);
static_assert(offsetof(MotionKind, changeRootTurnDeg) == 0x8C);
static_assert(offsetof(MotionKind, motionType) == 0x90);
static_assert(offsetof(MotionKind, entryCode) == 0x94);
static_assert(offsetof(MotionKind, leaveCode) == 0xA8);
static_assert(offsetof(MotionKind, lifeRecoveryRate) == 0xB4);
static_assert(offsetof(MotionKind, refC8) == 0xC8);
static_assert(offsetof(MotionKind, dynamicCallFunc) == 0xCC);
static_assert(offsetof(MotionKind, dynamicCallParam) == 0xD0);
static_assert(offsetof(MotionKind, shiftList) == 0xD4);
static_assert(offsetof(MotionKind, shiftCount) == 0xD8);
static_assert(sizeof(MotionKind) == 0xDC);
// MotionKind::cameraFlags fields named by their GAMECORE getters: bits 0..3 CAM_get_motion_kind_follow_rot_axis_attr,
// bits 6..7 CAM_motion_kind_get_interest_dir_reset_attr (an InterestDirResetAxes value); bits 10..14 the player's
// expression type (PlayerExpressionType, read by nico_playerExpression and the sight-on camera).
inline constexpr std::uint32_t kMotionCameraFollowRotAxisMask = 0xFu;
inline constexpr int kMotionCameraInterestDirResetShift = 6;
inline constexpr std::uint32_t kMotionCameraInterestDirResetMask = 0x3u;
inline constexpr int kMotionCameraExpressionShift = 10;
inline constexpr std::uint32_t kMotionCameraExpressionMask = 0x1Fu;
// MotionKind::motionType 49: the retail ph_motion_def PLAYER rows of this type all play player_A_hang_atk* or
// player_A_grip_atk* (tools/list_motion_animations.py --word 0x90 --width 8).
inline constexpr std::int32_t kMotionTypeGripAttack = 49;

// The record MotionKind::layoutRef resolves to (a packed back-reference). Only these members are read.
struct MotRootDynXzFitSetupParam {  // guess
    std::uint32_t limitModeFlags;   // guess
    std::uint8_t pad04[0x10];
    std::uint32_t fitFlags;  // bit 1: fitVec is set  // guess
    float fitVec[4];         // guess
};
static_assert(offsetof(MotRootDynXzFitSetupParam, limitModeFlags) == 0x00);
static_assert(offsetof(MotRootDynXzFitSetupParam, fitFlags) == 0x14);
static_assert(offsetof(MotRootDynXzFitSetupParam, fitVec) == 0x18);

// A NICO.DAT motrootdyn_pendulum_setupparam record (`_MotRootDyn_PendulumSetupParam`, 0x2C bytes): what
// MotionKind::layoutRef or CharacterClass::defaultParentFitParams resolves to on a pendulum motion.
struct MotRootDynPendulumSetupParam {
    std::uint8_t pad00[0x8];
    float minSuspension;  // the floor motrootdyn_setupPendulumWork puts under pendulumSuspension  // guess
    std::uint8_t pad0C[0x20];
};
static_assert(offsetof(MotRootDynPendulumSetupParam, minSuspension) == 0x8);
static_assert(sizeof(MotRootDynPendulumSetupParam) == 0x2C);

// A NICO.DAT motion-root-dynamics record (`_MotRootDyn`, 16 bytes, ref at 0): what MotionKind::rootDynamics resolves to.
struct MotRootDyn {
    ::kernel::ps2mem::BackRef<void> prepFunc;  // a motion-root-dynamics-prepfunc record in the loaded data  // guess
    std::uint32_t name;  // EUC-JP display name (a relocated pointer in every retail row)  // guess
    std::uint8_t pad08[0x4];
    std::uint32_t flags;  // bit 0 is skelAnimTransformBlend's modeFlag  // guess
};
static_assert(offsetof(MotRootDyn, prepFunc) == 0x0);
static_assert(offsetof(MotRootDyn, name) == 0x4);
static_assert(offsetof(MotRootDyn, flags) == 0xC);
static_assert(sizeof(MotRootDyn) == 0x10);

// A NICO.DAT motroot_rot_def record (`_MotRootRotDef`, 20 bytes): what MotionKind::rootTurn resolves to.
struct MotRootRotDef {
    float axis[3];              // SetQuaternionByAxisRotate's axis  // guess
    float turnDegrees;          // guess
    float groundRotSpeedScale;  // scales GeoDynamics::groundRotSpeed in free fall  // guess
};
static_assert(offsetof(MotRootRotDef, axis) == 0x0);
static_assert(offsetof(MotRootRotDef, turnDegrees) == 0xC);
static_assert(offsetof(MotRootRotDef, groundRotSpeedScale) == 0x10);
static_assert(sizeof(MotRootRotDef) == 0x14);

// A NICO.DAT motion-orient-def record (`_MotOriKind`, 12 bytes): what MotionOrient::oriKind, a control row's orient
// kind and CharacterClass::requestedMotion point at.
struct MotOriKind {
    std::uint32_t flags;    // bit 0: the control row requests no motion change  // guess
    std::uint32_t handler;  // fn slot: the code word collisionSubtaskDispatch runs after the request  // guess
    std::uint32_t name;     // a relocated string pointer in every retail row  // guess
};
static_assert(offsetof(MotOriKind, flags) == 0x0);
static_assert(offsetof(MotOriKind, handler) == 0x4);
static_assert(offsetof(MotOriKind, name) == 0x8);
static_assert(sizeof(MotOriKind) == 0xC);

// One entry of a motion def's shift list at +0xD4, or of the character's list: 28 bytes (`entry += 28`, count * 28).
struct MotionOrient {
    std::uint32_t fromMotion;  // guess
    std::uint32_t oriKind;     // guess
    std::uint32_t toMotion;    // guess
    float shiftFrame;          // guess
    union {
        std::uint32_t interpFramesBits;  // guess
        float interpFrames;              // guess
    };
    std::uint32_t shiftCallback;       // guess
    std::uint32_t shiftCallbackParam;  // guess
};
static_assert(offsetof(MotionOrient, fromMotion) == 0x0);
static_assert(offsetof(MotionOrient, oriKind) == 0x4);
static_assert(offsetof(MotionOrient, toMotion) == 0x8);
static_assert(offsetof(MotionOrient, shiftFrame) == 0xC);
static_assert(offsetof(MotionOrient, interpFramesBits) == 0x10);
static_assert(offsetof(MotionOrient, interpFrames) == 0x10);
static_assert(offsetof(MotionOrient, shiftCallback) == 0x14);
static_assert(offsetof(MotionOrient, shiftCallbackParam) == 0x18);
static_assert(sizeof(MotionOrient) == 0x1C);

}  // namespace manager
