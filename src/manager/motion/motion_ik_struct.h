#pragma once

#include <cstddef>
#include <cstdint>
#include "../game_util/double_spring_interp_cntrl_struct.h"

namespace manager {

// One node of a skeleton's table, 0x40 bytes (`childIdx * 0x40`).
struct SkeletonNode {    // guess
    std::uint32_t name;  // guess
    std::uint8_t pad04[0xC];
    float localOffset[4];      // guess
    float baseQuat[4];         // guess
    std::int32_t firstChild;   // guess
    std::int32_t nextSibling;  // guess
    std::int32_t parent;       // guess
    std::uint8_t pad3C[0x4];
};
static_assert(offsetof(SkeletonNode, name) == 0x0);
static_assert(offsetof(SkeletonNode, localOffset) == 0x10);
static_assert(offsetof(SkeletonNode, baseQuat) == 0x20);
static_assert(offsetof(SkeletonNode, firstChild) == 0x30);
static_assert(offsetof(SkeletonNode, nextSibling) == 0x34);
static_assert(offsetof(SkeletonNode, parent) == 0x38);
static_assert(sizeof(SkeletonNode) == 0x40);

// One entry of SkeletonRec::ikNodes, the option-node table (`id << 6`): +0x30 is the node it hangs from
// (GetMotionOptionNodeParentId), not a child.
struct SkeletonOptionNode {  // guess
    std::uint32_t name;      // offset from SkeletonRec::ikNodeNames  // guess
    std::uint8_t pad04[0xC];
    float localOffset[4];  // guess
    float baseQuat[4];     // guess
    std::int32_t parentId;
    std::uint8_t pad34[0xC];
};
static_assert(offsetof(SkeletonOptionNode, name) == 0x0);
static_assert(offsetof(SkeletonOptionNode, localOffset) == 0x10);
static_assert(offsetof(SkeletonOptionNode, baseQuat) == 0x20);
static_assert(offsetof(SkeletonOptionNode, parentId) == 0x30);
static_assert(sizeof(SkeletonOptionNode) == 0x40);

// The skeleton a character class holds: +4 the node count, +8 the node table.
struct SkeletonRec {
    std::int32_t matchIkNodes;  // MatchLayoutChildrenAgainstNameTables matches ikNodes only when > 0  // guess
    std::int32_t nodeCount;     // guess
    std::uint32_t nodes;        // guess
    std::uint8_t pad0C[0x4];
    float rootOffset[4];        // guess
    std::int32_t ikCount;       // guess
    std::uint32_t ikNodes;      // guess
    std::uint32_t ikNodeNames;  // guess
};
static_assert(offsetof(SkeletonRec, matchIkNodes) == 0x0);
static_assert(offsetof(SkeletonRec, nodeCount) == 0x4);
static_assert(offsetof(SkeletonRec, nodes) == 0x8);
static_assert(offsetof(SkeletonRec, rootOffset) == 0x10);
static_assert(offsetof(SkeletonRec, ikCount) == 0x20);
static_assert(offsetof(SkeletonRec, ikNodes) == 0x24);
static_assert(offsetof(SkeletonRec, ikNodeNames) == 0x28);

// The record get_temp_parameter_motion_ik_base fills (0x68 bytes): the base quaternion, its position and offset, the
// two axis directions GetQuaternionByAxisDirZY takes, and six angle limits in radians.
struct MotionIkTempParameter {  // guess
    float quat[4];              // guess
    float position[4];          // guess
    float offset[4];            // guess
    float zDir[4];              // guess
    float yDir[4];              // guess
    float angleLimits[6];       // guess
};
static_assert(offsetof(MotionIkTempParameter, quat) == 0x0);
static_assert(offsetof(MotionIkTempParameter, position) == 0x10);
static_assert(offsetof(MotionIkTempParameter, offset) == 0x20);
static_assert(offsetof(MotionIkTempParameter, zDir) == 0x30);
static_assert(offsetof(MotionIkTempParameter, yDir) == 0x40);
static_assert(offsetof(MotionIkTempParameter, angleLimits) == 0x50);
static_assert(sizeof(MotionIkTempParameter) == 0x68);

// One element of CharacterClass::ikInfos, stride 0xD0 (InitCharacterObj). Only the offsets it writes.
struct MotionIkInfo {  // guess
    std::uint8_t pad00[0x40];
    std::int32_t easedHitPos[4];  // guess
    float legPos[4];              // guess
    std::uint8_t pad60[0x10];
    float settleQuatOffset[4];       // guess
    float plane[4];                  // guess
    float childNodeQuat[4];          // guess
    std::int32_t currentQuat[4];     // guess
    std::int32_t settleTime;         // guess
    std::int32_t angleFadeTime;      // guess
    std::int32_t settleTimeRate;     // guess
    std::int32_t landingWobbleTime;  // guess
    std::int32_t angle;              // guess
    std::uint8_t settled;            // guess
    std::uint8_t grounded;           // guess
    std::uint8_t padC6[0xA];
};
static_assert(offsetof(MotionIkInfo, easedHitPos) == 0x40);
static_assert(offsetof(MotionIkInfo, legPos) == 0x50);
static_assert(offsetof(MotionIkInfo, settleQuatOffset) == 0x70);
static_assert(offsetof(MotionIkInfo, plane) == 0x80);
static_assert(offsetof(MotionIkInfo, childNodeQuat) == 0x90);
static_assert(offsetof(MotionIkInfo, currentQuat) == 0xA0);
static_assert(offsetof(MotionIkInfo, settleTime) == 0xB0);
static_assert(offsetof(MotionIkInfo, angleFadeTime) == 0xB4);
static_assert(offsetof(MotionIkInfo, settleTimeRate) == 0xB8);
static_assert(offsetof(MotionIkInfo, landingWobbleTime) == 0xBC);
static_assert(offsetof(MotionIkInfo, angle) == 0xC0);
static_assert(offsetof(MotionIkInfo, settled) == 0xC4);
static_assert(offsetof(MotionIkInfo, grounded) == 0xC5);
static_assert(sizeof(MotionIkInfo) == 0xD0);

// One node of a motion's IK chain (the sheet data MotionKind::ikChain resolves to), `s3 += 12`: +0 the packed node
// reference, +4 the exec function, +8 the node's arguments (only its address is handed on).
struct MotionIkChainNode {       // guess
    std::uint32_t focusNodeRef;  // guess
    std::int32_t exec;           // guess
    std::int32_t args;           // guess
};
static_assert(offsetof(MotionIkChainNode, focusNodeRef) == 0x0);
static_assert(offsetof(MotionIkChainNode, exec) == 0x4);
static_assert(offsetof(MotionIkChainNode, args) == 0x8);
static_assert(sizeof(MotionIkChainNode) == 0xC);

// The block CalcNodeQuaternionWithIK builds on its frame and hands to each _MotIKCtrlDef exec in a0 (a
// motion_ik_base's word 0 points at it): the node arrays, the node index, +0x18 the address of the def's packed ref.
struct MotIkCtrlWork {               // guess
    std::uint32_t characterObj;      // guess
    std::uint32_t localQuats;        // guess
    std::uint32_t matrices;          // guess
    std::uint32_t quats;             // guess
    std::uint32_t skeleton;          // guess
    std::int32_t nodeIndex;          // guess
    std::uint32_t typeParameterRef;  // guess
    std::uint8_t pad1C[0x4];
    float fallbackAxis[4];  // guess
    float matrix30[4][4];
    float matrix70[4][4];
    std::uint8_t padB0[0x4];
    std::uint32_t rootTrans;  // guess
    std::uint32_t scale;      // guess
};
static_assert(offsetof(MotIkCtrlWork, characterObj) == 0x00);
static_assert(offsetof(MotIkCtrlWork, localQuats) == 0x04);
static_assert(offsetof(MotIkCtrlWork, matrices) == 0x08);
static_assert(offsetof(MotIkCtrlWork, quats) == 0x0C);
static_assert(offsetof(MotIkCtrlWork, skeleton) == 0x10);
static_assert(offsetof(MotIkCtrlWork, nodeIndex) == 0x14);
static_assert(offsetof(MotIkCtrlWork, typeParameterRef) == 0x18);
static_assert(offsetof(MotIkCtrlWork, fallbackAxis) == 0x20);
static_assert(offsetof(MotIkCtrlWork, matrix30) == 0x30);
static_assert(offsetof(MotIkCtrlWork, matrix70) == 0x70);
static_assert(offsetof(MotIkCtrlWork, rootTrans) == 0xB4);
static_assert(offsetof(MotIkCtrlWork, scale) == 0xB8);

// The record get_type_parameter_segment_motion_ik_base's back-reference resolves to. +0..+0xC are what nico_aimIK reads.
struct MotionIkTypeParameterSegment {
    float turnLimit;                    // guess
    float pitchLimit;                   // guess
    float rotateSpeed;                  // guess
    float fadeOutTime;                  // guess
    union {                             // aim and designer-node records read +0x10 differently
        std::int32_t aimTargetNodeRef;  // nico_aimIK: back-reference to the target node record  // guess
        std::int32_t directQuat;        // designer node: non-zero takes the node quaternion as is  // guess
    };
    std::int32_t rotXYZMode;  // the rotation-order mode of the convert_*_rotXYZ_motion_ik_base pair  // guess
    float offsetPos[3];       // guess
    float axisDirZ[3];        // guess
    float axisDirY[3];        // guess
    std::uint8_t pad3C[0x24];
    float limitDegrees[6];  // guess
};
static_assert(offsetof(MotionIkTypeParameterSegment, turnLimit) == 0x00);
static_assert(offsetof(MotionIkTypeParameterSegment, pitchLimit) == 0x04);
static_assert(offsetof(MotionIkTypeParameterSegment, rotateSpeed) == 0x08);
static_assert(offsetof(MotionIkTypeParameterSegment, fadeOutTime) == 0x0C);
static_assert(offsetof(MotionIkTypeParameterSegment, aimTargetNodeRef) == 0x10);
static_assert(offsetof(MotionIkTypeParameterSegment, directQuat) == 0x10);
static_assert(offsetof(MotionIkTypeParameterSegment, rotXYZMode) == 0x14);
static_assert(offsetof(MotionIkTypeParameterSegment, offsetPos) == 0x18);
static_assert(offsetof(MotionIkTypeParameterSegment, axisDirZ) == 0x24);
static_assert(offsetof(MotionIkTypeParameterSegment, axisDirY) == 0x30);
static_assert(offsetof(MotionIkTypeParameterSegment, limitDegrees) == 0x60);

// What MotIkCtrlWork::typeParameterRef resolves to for the leg IK (nico_IK_legCalcAndSetUpper).
struct MotionIkLegTypeParameterSegment {
    std::uint8_t pad00[0x1C];
    float interpFrames;  // guess
    std::uint8_t pad20[0x4];
    std::uint32_t negateAngle;  // guess
    std::uint8_t pad28[0x4];
    float dampingPercent;  // guess
};
static_assert(offsetof(MotionIkLegTypeParameterSegment, interpFrames) == 0x1C);
static_assert(offsetof(MotionIkLegTypeParameterSegment, negateAngle) == 0x24);
static_assert(offsetof(MotionIkLegTypeParameterSegment, dampingPercent) == 0x2C);

// A motion_ik_base: one word, the MotIkCtrlWork its node works on (doit_motion_ik_base stores it).
struct MotionIkBase {
    std::uint32_t rec;  // guess
};
static_assert(offsetof(MotionIkBase, rec) == 0x00);
static_assert(sizeof(MotionIkBase) == 0x4);

// A motion_ik_interest: word 0 is its motion_ik_base, then the state words, the spring and the done flags.
struct MotionIkInterest {
    MotionIkBase ikBase;               // guess
    std::int32_t doing;                // guess
    std::int32_t endRequested;         // guess
    std::int32_t springResetPending;   // guess
    DoubleSpringInterpCntrl3D spring;  // guess
    float targetRot[4];                // guess
    float lastMoveYaw;                 // guess
    std::uint8_t pad64[0xC];
    float prevDesignerRot[4];    // guess
    std::uint32_t doneFlags[3];  // guess
};
static_assert(offsetof(MotionIkInterest, ikBase) == 0x00);
static_assert(offsetof(MotionIkInterest, doing) == 0x04);
static_assert(offsetof(MotionIkInterest, endRequested) == 0x08);
static_assert(offsetof(MotionIkInterest, springResetPending) == 0x0C);
static_assert(offsetof(MotionIkInterest, spring) == 0x10);
static_assert(offsetof(MotionIkInterest, targetRot) == 0x50);
static_assert(offsetof(MotionIkInterest, lastMoveYaw) == 0x60);
static_assert(offsetof(MotionIkInterest, prevDesignerRot) == 0x70);
static_assert(offsetof(MotionIkInterest, doneFlags) == 0x80);

// The work block nico_aimIK reaches through CharacterClass::workModules[1].
struct AimIKRec {
    float aimPoint[4];    // guess
    float ikQuat[4];      // guess
    std::int32_t aiming;  // guess
    float fade;           // guess
    float fadeOutTime;    // guess
};
static_assert(offsetof(AimIKRec, aimPoint) == 0x00);
static_assert(offsetof(AimIKRec, ikQuat) == 0x10);
static_assert(offsetof(AimIKRec, aiming) == 0x20);
static_assert(offsetof(AimIKRec, fade) == 0x24);
static_assert(offsetof(AimIKRec, fadeOutTime) == 0x28);

// A row of the motion_ik_interest_def sheet (_SMotIKInterestParam), one per axis X, Y, Z. doit_motion_ik_interest
// takes the spring parameters from the first row only. Angles are degrees.
struct SMotIKInterestParam {
    std::uint8_t pad00[0x4];
    float limitPos;  // guess
    float limitNeg;  // guess
    float springA;   // guess
    float springB;   // guess
    float maxSpeed;  // guess
};
static_assert(offsetof(SMotIKInterestParam, pad00) == 0x0);
static_assert(offsetof(SMotIKInterestParam, limitPos) == 0x4);
static_assert(offsetof(SMotIKInterestParam, limitNeg) == 0x8);
static_assert(offsetof(SMotIKInterestParam, springA) == 0xC);
static_assert(offsetof(SMotIKInterestParam, springB) == 0x10);
static_assert(offsetof(SMotIKInterestParam, maxSpeed) == 0x14);
static_assert(sizeof(SMotIKInterestParam) == 0x18);

}  // namespace manager
