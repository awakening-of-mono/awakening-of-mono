#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/damage_class_struct.h"
#include "../collision/judge_volume_class_struct.h"
#include "../collision/secure_parent_info_struct.h"
#include "../motion/motion_kind_struct.h"
#include "control_def_rec_struct.h"
#include "../animation/motion_change_state_struct.h"

bool aom_coopPillion(std::int32_t rider, std::int32_t horse);  // link/bridges/coop_pillion.h

namespace manager {

// The output record of GetRootRotStatus.
struct RootRotStatus {
    float axis[4];            // guess
    float angle;              // guess
    std::uint32_t unused_14;  // never written or read
    std::uint64_t rotSpeed;   // guess
};
static_assert(offsetof(RootRotStatus, axis) == 0x0);
static_assert(offsetof(RootRotStatus, angle) == 0x10);
static_assert(offsetof(RootRotStatus, unused_14) == 0x14);
static_assert(offsetof(RootRotStatus, rotSpeed) == 0x18);
static_assert(sizeof(RootRotStatus) == 0x20);

// The edge-search record acceptEdgeCollisionCandidate fills; charrootdyn_detectCharClimbableWall seeds height/distance.
struct EdgeSearchResult {             // guess
    float edgePoint[4];               // guess
    float edgeFitPoint[4];            // guess
    std::int32_t found;               // guess
    std::uint32_t edgeObject;         // guess
    std::uint32_t edgeSurface;        // guess
    std::uint32_t edgeIndex;          // guess
    std::uint32_t edgeId;             // guess
    float edgeSlope;                  // guess
    float edgeHeight;                 // guess
    float edgeDistance;               // guess
    GeometryPointer geometryPointer;  // guess
    std::int32_t hasUpperPlane;       // guess
    std::uint32_t upperPlaneHit;      // guess
    std::uint32_t upperPlaneSurface;  // guess
    float upperPlaneSlope;            // guess
    std::int64_t upperPlaneAttr;      // guess
    float edgeEffectiveHeight;        // guess
    // Only the parent copy's is written (charrootdyn_getParentedEdgeInfo).
    std::int32_t edgeSide;  // guess
};
static_assert(offsetof(EdgeSearchResult, edgePoint) == 0x0);
static_assert(offsetof(EdgeSearchResult, edgeFitPoint) == 0x10);
static_assert(offsetof(EdgeSearchResult, found) == 0x20);
static_assert(offsetof(EdgeSearchResult, edgeObject) == 0x24);
static_assert(offsetof(EdgeSearchResult, edgeSurface) == 0x28);
static_assert(offsetof(EdgeSearchResult, edgeIndex) == 0x2C);
static_assert(offsetof(EdgeSearchResult, edgeId) == 0x30);
static_assert(offsetof(EdgeSearchResult, edgeSlope) == 0x34);
static_assert(offsetof(EdgeSearchResult, edgeHeight) == 0x38);
static_assert(offsetof(EdgeSearchResult, edgeDistance) == 0x3C);
static_assert(offsetof(EdgeSearchResult, geometryPointer) == 0x40);
static_assert(offsetof(EdgeSearchResult, hasUpperPlane) == 0x80);
static_assert(offsetof(EdgeSearchResult, upperPlaneHit) == 0x84);
static_assert(offsetof(EdgeSearchResult, upperPlaneSurface) == 0x88);
static_assert(offsetof(EdgeSearchResult, upperPlaneSlope) == 0x8C);
static_assert(offsetof(EdgeSearchResult, upperPlaneAttr) == 0x90);
static_assert(offsetof(EdgeSearchResult, edgeEffectiveHeight) == 0x98);
static_assert(offsetof(EdgeSearchResult, edgeSide) == 0x9C);
static_assert(sizeof(EdgeSearchResult) == 0xA0);

// The anime frame table record (ResetAnimeFrameTableInfo, ExecAnimeTableInfo).
struct AnimeFrameTableInfo {
    std::uint32_t eventTableA;  // guess
    std::uint32_t nextEventA;   // guess
    std::uint32_t eventTableB;  // guess
    std::uint32_t nextEventB;   // guess
};
static_assert(offsetof(AnimeFrameTableInfo, eventTableA) == 0x0);
static_assert(offsetof(AnimeFrameTableInfo, nextEventA) == 0x4);
static_assert(offsetof(AnimeFrameTableInfo, eventTableB) == 0x8);
static_assert(offsetof(AnimeFrameTableInfo, nextEventB) == 0xC);
static_assert(sizeof(AnimeFrameTableInfo) == 0x10);

// The animation class (InitAnimationClass, GetAnimationClass, UpdateAnimationClassPastSimpleInfo).
struct AnimationClass {
    ::kernel::ps2mem::Ptr32<MotionKind> curAnimation;
    std::int32_t lastMotion;
    float animationFrame;
    float pastAnimationFrame;
    float shiftAnimationFrame;      // guess
    float shiftPastAnimationFrame;  // guess
    float play;
    float motionSpeed;
    std::int32_t motionEnd;         // guess
    std::int32_t animationStopped;  // guess
    float motionStretchRatio;
    float invMotionStretchRatio;              // guess
    AnimeFrameTableInfo animeFrameTableInfo;  // guess
};
static_assert(offsetof(AnimationClass, curAnimation) == 0x0);
static_assert(offsetof(AnimationClass, lastMotion) == 0x4);
static_assert(offsetof(AnimationClass, animationFrame) == 0x8);
static_assert(offsetof(AnimationClass, pastAnimationFrame) == 0xC);
static_assert(offsetof(AnimationClass, shiftAnimationFrame) == 0x10);
static_assert(offsetof(AnimationClass, shiftPastAnimationFrame) == 0x14);
static_assert(offsetof(AnimationClass, play) == 0x18);
static_assert(offsetof(AnimationClass, motionSpeed) == 0x1C);
static_assert(offsetof(AnimationClass, motionEnd) == 0x20);
static_assert(offsetof(AnimationClass, animationStopped) == 0x24);
static_assert(offsetof(AnimationClass, motionStretchRatio) == 0x28);
static_assert(offsetof(AnimationClass, invMotionStretchRatio) == 0x2C);
static_assert(offsetof(AnimationClass, animeFrameTableInfo) == 0x30);
static_assert(offsetof(AnimationClass, animeFrameTableInfo.eventTableA) == 0x30);
static_assert(offsetof(AnimationClass, animeFrameTableInfo.nextEventA) == 0x34);
static_assert(offsetof(AnimationClass, animeFrameTableInfo.eventTableB) == 0x38);
static_assert(offsetof(AnimationClass, animeFrameTableInfo.nextEventB) == 0x3C);
static_assert(sizeof(AnimationClass) == 0x40);

// The root-dynamics work at CharacterClass +0xB30: each MotRootDyn mode's functions read one of these views.
struct RootDynPendulumWork {             // guess
    float base[4];                       // guess
    float tip[4];                        // guess
    float tipVelocity[4];                // guess
    float mid[4];                        // guess
    float root[4];                       // guess
    float midVelocity[4];                // guess
    float rootVelocity[4];               // guess
    float up[4];                         // guess
    float tipLocalPos[4];                // guess
    GeometryPointer tipGeometryPointer;  // guess
    float gpFollowRatio;                 // guess
    std::uint8_t padD4[0xC];
};
static_assert(offsetof(RootDynPendulumWork, base) == 0x00);
static_assert(offsetof(RootDynPendulumWork, tip) == 0x10);
static_assert(offsetof(RootDynPendulumWork, tipVelocity) == 0x20);
static_assert(offsetof(RootDynPendulumWork, mid) == 0x30);
static_assert(offsetof(RootDynPendulumWork, root) == 0x40);
static_assert(offsetof(RootDynPendulumWork, midVelocity) == 0x50);
static_assert(offsetof(RootDynPendulumWork, rootVelocity) == 0x60);
static_assert(offsetof(RootDynPendulumWork, up) == 0x70);
static_assert(offsetof(RootDynPendulumWork, tipLocalPos) == 0x80);
static_assert(offsetof(RootDynPendulumWork, tipGeometryPointer) == 0x90);
static_assert(offsetof(RootDynPendulumWork, gpFollowRatio) == 0xD0);
static_assert(sizeof(RootDynPendulumWork) == 0xE0);

struct RootDynXzFitWork {  // guess
    float fitOffset[4];    // guess
    float fitVec[4];       // guess
    float fitProgress;     // guess
};
static_assert(offsetof(RootDynXzFitWork, fitOffset) == 0x00);
static_assert(offsetof(RootDynXzFitWork, fitVec) == 0x10);
static_assert(offsetof(RootDynXzFitWork, fitProgress) == 0x20);
static_assert(sizeof(RootDynXzFitWork) == 0x24);

struct RootDynXzWork {  // guess
    std::uint8_t pad00[0x24];
    float parentRiseVelocity;  // guess
};
static_assert(offsetof(RootDynXzWork, parentRiseVelocity) == 0x24);
static_assert(sizeof(RootDynXzWork) == 0x28);

struct RootDynSwimWork {     // guess
    float verticalVelocity;  // guess
};
static_assert(offsetof(RootDynSwimWork, verticalVelocity) == 0x00);
static_assert(sizeof(RootDynSwimWork) == 0x4);

struct RootDynMotionFallWork {  // guess
    float velocity[4];          // guess
    float rotation[4];          // guess
};
static_assert(offsetof(RootDynMotionFallWork, velocity) == 0x00);
static_assert(offsetof(RootDynMotionFallWork, rotation) == 0x10);
static_assert(sizeof(RootDynMotionFallWork) == 0x20);

struct RootDynParentPointXzFitWork {  // guess
    float rootLocalPos[4];            // guess
    float relativeQuat[4];            // guess
};
static_assert(offsetof(RootDynParentPointXzFitWork, rootLocalPos) == 0x00);
static_assert(offsetof(RootDynParentPointXzFitWork, relativeQuat) == 0x10);
static_assert(sizeof(RootDynParentPointXzFitWork) == 0x20);

// CharacterClass::characterType, as the runtime field watch reads it per character;
// type 11 (four characters near the player) is unsettled.
enum CharacterType : std::int16_t {
    kCharacterTypePlayer = 2,
    kCharacterTypeHorse = 3,
    kCharacterTypeColossus = 4,
    kCharacterTypeWildlife = 5,  // guess
};

enum CharacterSyncMode : std::uint8_t {  // guess
    kSyncModeNone = 0,                   // guess
    kSyncModeNormal = 1,                 // guess
    kSyncModeAdd = 2,                    // guess
};

// The MANAGER character class, RETAIL layout (GetCharacterClass: obj+0x90, types 9 and 0x16).
// It starts with the layout class; 0x1C0 is the animation class (GetAnimationClass), 0x200 the damage class
// (GetDamageClass), 0x2A0 the judge volume class (GetJudgeVolumeClass).
struct CharacterClass {
    using Ptr = ::kernel::ps2mem::Ptr32<std::uint8_t>;

    LayoutClass layout;
    union {
        std::uint8_t animationClass[0x40];
        AnimationClass animation;
    };
    union {
        std::uint8_t damageClass[0xA0];
        DamageClass damage;
    };
    union {
        std::uint8_t judgeVolumeClass[0xC];
        JudgeVolumeClass judgeVolume;
    };
    std::int32_t defaultMotion;       // guess
    std::int32_t defaultControlMode;  // guess
    std::uint8_t freezeBossFlag;
    std::uint8_t pad2B5[0x3];
    std::int32_t unused_2B8;  // only zeroed
    std::int32_t unused_2BC;  // only zeroed
    std::int32_t unused_2C0;  // only zeroed
    std::int32_t unused_2C4;  // only zeroed
    std::int32_t motShiftCallBackMaxEntry;
    std::int32_t motShiftCallBackEntries;
    std::uint32_t motionFrameQuaternions;  // guess
    std::int32_t unused_nodeQuatBuffer;    // written, never read; guess
    ::kernel::ps2mem::Ptr32<::kernel::Mat4> initialInverseMatrices;
    std::uint32_t snapNodeQuaternions;   // guess
    std::int32_t interpNodeQuaternions;  // guess
    std::int32_t optionNodeQuaternions;  // guess
    std::int32_t fkNodeQuaternions;      // guess
    std::int32_t optionNodeLocalQuaternions;
    std::int32_t optionNodeLocalPositions;
    std::int32_t interpNodePositionsBuf0;     // guess
    std::int32_t interpNodePositionsBuf1;     // guess
    std::int32_t optionNodeParentInfos;       // guess
    std::int32_t unused_nodeHalfBuffer;       // written, never read; guess
    std::uint32_t additionMotionNodeBuffers;  // guess
    std::uint32_t additionMotionChangeRequests;
    std::int32_t additionMotions;
    std::int32_t defaultMotionNodeMatrices;     // guess
    std::int32_t defaultMotionNodeQuaternions;  // guess
    std::int32_t syncAddNodeQuaternions;        // guess
    std::int32_t ikInfos;
    std::int32_t ikNodeInterpWeights;      // guess
    std::int32_t ikNodeInterpFrames;       // guess
    std::int32_t ikNodeTargetQuaternions;  // guess
    std::int32_t legIkBlocks;              // guess
    std::uint32_t legIkStates;             // guess
    std::int32_t gazeAddChannelDefs;
    std::int32_t expressionDataPoints;  // guess
    std::int32_t expressionLocalHeightDiffs;
    std::int32_t curNodeQuaternions;  // guess
    std::int32_t motionNodeMatrices;
    std::int32_t motionNodeQuaternions;
    std::int32_t motionInterpNodePositions;
    std::int32_t motionInterpNodeLastPositions;
    std::int32_t charClassRec;  // guess
    std::int32_t skeleton;
    std::int8_t lostGround;         // guess
    std::int8_t hitGround;          // guess
    std::int8_t landingSurfaceHit;  // guess
    std::int8_t edgeLost;           // guess
    std::int8_t motionShifted;
    std::int8_t hitWaterSurface;  // guess
    std::int8_t waterIn;
    std::uint8_t hasMotionRootDir;  // guess
    std::uint8_t pad364[0xC];
    std::int16_t characterType;
    std::int16_t placeCharacterType;  // guess
    float motionSpeedScale;           // guess
    std::int32_t baseNode;            // guess
    std::uint8_t pad37C[0x4];
    float baseNodeDiffQuat[4];  // guess
    float scaledRootOffset[4];  // guess
    std::uint8_t pad3A0[0x10];
    float collisionSphereLocal[4];  // guess
    float regularColFinderPos[4];
    float vColProbeHeight;        // guess
    float turnSpeedScale;         // guess
    float groundProbeDepth;       // guess
    float rootHeight;             // guess
    float landingProbeOffsetY;    // guess
    float collisionSphereRadius;  // guess
    float airDragTime;            // guess
    float windMoveScale;          // guess
    float windScale;              // guess
    std::int32_t charaDefRef;     // guess
    std::uint8_t pad3F8[0x4];
    std::int32_t additionMotionCount;
    float slopeLimitAngle;                // guess
    float turnSpeedInterpTime;            // guess
    std::int32_t defaultParentFitParams;  // guess
    float fitSlopeLimit;                  // guess
    float climbWallSearchDistance;        // guess
    std::int32_t scriptKeyEnableFlag;     // guess
    std::int32_t averageAdditionMotions;  // guess
    std::int32_t gazeAddChannelCount;
    std::int32_t expressionDataPointCount;  // guess
    float collFilterDownMoveCos;            // guess
    float collFilterNormalYCos;             // guess
    float collFilterFacingCos;              // guess
    std::int32_t lastRequestedMotion;       // guess
    float lastRequestedMotionPlay;          // guess
    std::int32_t motRootDyn;
    float targetTurnSpeed;  // guess
    float stabXAngle;       // guess
    std::uint8_t pad444[0xC];
    float node0Quat[4];
    float rootBasePos[4];  // guess
    float rootQuaternion[4];
    float interpRootQuat[4];       // guess
    float rootQuatOffset[4];       // guess
    float unused_4A0[4];           // written, never read
    float rootRotDynamicsQuat[4];  // guess
    float collisionFinderPos[4];
    float prevCollisionFinderPos[4];
    float rootOffset[4];        // guess
    float rootDynamicsMove[4];  // guess
    float prevPrevPos[4];
    std::uint32_t curMotionRootDyn;  // guess
    float relativeWindOnPlane;       // guess
    float windOnPlaneSq;             // guess
    float fallDownDamage;
    float fallDistance;  // guess
    float motionPlaySpeedRatio;
    std::uint8_t forceNoExpressionInterp;
    std::int8_t rootRotDynamicsEnable;
    std::uint8_t clothResetSteps;    // guess
    std::int8_t motionInterpEnable;  // guess
    std::int8_t ikEnable;            // guess
    std::int8_t slopeLimitEnable;    // guess
    std::int8_t additionMotionEnable;
    std::int8_t collisionProcFlag;
    std::int8_t slideCornerHit;     // guess
    std::int8_t lostParent;         // guess
    std::int8_t damageEnable;       // guess
    std::int8_t motionMatrixValid;  // guess
    std::int8_t visible;            // guess
    std::int8_t slideBlocked;       // guess
    std::int8_t fallRootFitEnable;  // guess
    std::int8_t scriptKeyEnableFlagOnDemoOrient;
    std::int8_t motionChangeFadeByFrames;  // guess
    std::uint8_t areaExist;                // guess
    std::int8_t screenSmall;               // guess
    std::int8_t isFar;                     // guess
    std::int8_t clothUpdateDisable;        // guess
    std::int8_t motionShiftFuncCount;
    std::uint8_t pad53E[0x2];
    float landingVelocity[4];  // guess
    std::int32_t motionShiftFuncs[8];
    float rootScaleRatio;
    float rootTurnScaleRatio;
    std::int32_t latestMotion;
    std::int32_t animSequenceThreadEntry;  // guess
    std::int32_t colSphereOverrideArg;
    std::int32_t colSphereOverrideFunc;
    std::uint8_t pad588[0x8];
    float gazeRootQuat[4];        // guess
    float rootShiftBlendQuat[4];  // guess
    std::int32_t collisionObjs[4];
    float motionCurrentSpeed;
    float motionMaximumSpeed;
    float motionMinimumSpeed;
    float variablePlaybackAccelGradient;  // guess
    float variablePlaybackGradient;
    float variablePlaybackBrakeGradient;  // guess
    float speedAtMaxThreshold;            // guess
    float speedAtMinThreshold;            // guess
    std::int8_t speedAtMaxArmed;          // guess
    std::int8_t speedAtMinArmed;          // guess
    std::int8_t variablePlayback;
    std::uint8_t pad5E3[0x1];
    float variablePlaybackRate;  // guess
    std::uint8_t pad5E8[0x8];
    EdgeSearchResult parentEdgeSearch;  // guess
    std::uint64_t parentColAttr;
    std::uint64_t lastParentColAttr;  // guess
    float parentPlane[4];
    float motionFrameStep;  // guess
    float parentPlaneSlopeDegree;
    float parentPlaneSlopeAverage;
    float parentPlaneTurnYAngle;
    float slopeUpwardAngleAverage;
    std::uint8_t pad6C4[0xC];
    float motionInterpRootOfs[4];
    float rootGlobalXZOffset[4];  // guess
    float rootDynLocalMove[4];    // guess
    float memoryPosition[4];
    float blendedGazeQuat[4];  // guess
    float motInterpFrames;
    float motInterpRatio;
    float turnSpeed;  // guess
    float rotationLimit;
    float unused_730;            // written, never read
    float syncCrossfadeRatio;    // guess
    float syncCrossfadeTimer;    // guess
    float motionChangeFade;      // guess
    float motionBlendOutFrames;  // guess
    float motionBlendOutRatio;   // guess
    std::uint8_t pad748[0x8];
    std::uint32_t controlMode;
    std::int32_t prevControlMode;
    std::uint8_t pad758[0x8];
    CharaControlInput controlDef;
    std::int32_t controlTarget;
    std::uint8_t pad954[0xC];
    GeometryPointer controlledTargetGeometryPointer;
    std::int32_t controlledTarget;
    std::int32_t controlledTargetFlag;  // guess
    std::uint8_t pad9A8[0x8];
    float radiconDeadZone;  // guess
    std::int32_t controlCallBackFunc;
    std::int32_t controlBypassFunc;
    std::int32_t afterMotOrientCallBackFunc;
    std::int8_t padControlEnable;      // guess
    std::uint8_t hasControlledTarget;  // guess
    std::uint8_t pad9C2[0xE];
    float windVelocity[4];            // guess
    float motionBasicVelocity[4];     // guess
    float additionMotionVelocity[4];  // guess
    float parentGeometryQuat[4];      // guess
    float parentGeometryRotDelta[4];  // guess
    float relativeSpeed;              // guess
    std::int8_t pendulumStepDone;     // guess
    std::uint8_t hSlideMode;          // guess
    std::uint8_t rootRotStatusValid;  // guess
    std::int8_t rootDynKindReset;     // guess
    std::int8_t addParentVelocityDisable;
    std::int8_t inertiaRotInterpMode;
    std::uint8_t padA2A[0x6];
    RootRotStatus rootRotStatus;     // guess
    RootRotStatus inertiaRotStatus;  // guess
    float prevRootNodeQuat[4];       // guess
    float fallDownLandingOffset[3];
    std::int32_t parentPointXZFitGpChangeJudgeFunc;
    std::int8_t parentPointXZFitGpChangeFlag;  // guess
    std::uint8_t padA91[0x3];
    std::int8_t climbableWallA;  // guess
    std::int8_t climbableWallB;  // guess
    std::uint8_t padA96[0xA];
    std::uint8_t xzVWallFinderEnable;  // guess
    std::uint8_t padAA1[0xF];
    float slideVector[4];                 // guess
    SecureParentInfo xzFitSecureParent;   // guess
    std::uint8_t xzFitVWallFinderEnable;  // guess
    std::uint8_t xzFitVWallDirEnable;     // guess
    std::uint8_t padB12[0xE];
    std::int8_t keepPrevPosOnSlide;  // guess
    std::uint8_t padB21[0xF];
    union {
        std::uint8_t rootDynamicsWork[0xE0];               // guess
        RootDynPendulumWork pendulumWork;                  // guess
        RootDynXzFitWork xzFitWork;                        // guess
        RootDynXzWork xzWork;                              // guess
        RootDynSwimWork swimWork;                          // guess
        RootDynMotionFallWork motionFallWork;              // guess
        RootDynParentPointXzFitWork parentPointXzFitWork;  // guess
    };
    float parentLocalOffset[4];           // guess
    float pendulumSuspension;             // guess
    float pendulumSuspensionVelocity;     // guess
    std::int8_t pendulumSlideHit;         // guess
    std::int8_t pendulumEdgeNoOtherSide;  // guess
    std::int8_t pendulumInFrontOfEdge;    // guess
    std::int8_t pendulumPastEdge;         // face beyond the edge, or no virtual plane; read by condition 0x35  // guess
    std::uint8_t padC2C[0x4];
    std::uint32_t parentPlaneDiscontinuousJudgeFunc;
    std::uint8_t padC34[0xC];
    std::int8_t motionChangeRequest;
    std::uint8_t padC41[0x3];
    std::int32_t requestedMotion;
    std::int32_t requestedMotionParam;  // guess
    std::uint8_t motionChangeHasParam;
    std::uint8_t padC4D[0x3];
    float motionChangeParam;
    std::int32_t motionDirRequest;
    std::uint8_t padC58[0x8];
    float requestedMotionTurnLevel;
    std::uint8_t padC64[0xC];
    float requestedMotionDirection[4];
    float requestedRootOffset[4];
    std::int32_t motionPlaySpeedRequest;
    std::int8_t additionMotionChangeRequestCount;
    std::int8_t windForceMoveRequest;
    std::uint8_t slipRequest;
    std::uint8_t padC97[0x1];
    ScriptControlButtonCallBack stagedScriptControlButton;  // guess
    std::uint8_t padCB4[0xC];
    std::uint32_t hideFunc;                           // guess
    ScriptControlButtonCallBack scriptControlButton;  // guess
    float preprocessDeltaTime;                        // guess
    float preprocessInvDeltaTime;                     // guess
    float preprocessTime;                             // guess
    std::uint8_t preprocessDone;                      // guess
    std::uint8_t padCED[0x13];
    std::int32_t syncPartner;
    std::uint8_t syncModeLinks[0x4];
    std::uint8_t padD08[0x8];
    union {
        std::uint8_t syncPartnerLink[0x8];
        struct {
            std::uint32_t syncModeLink;
            std::uint32_t syncPartnerLinkNext;  // guess
        };
    };
    std::uint8_t padD18[0x8];
    AnimationClass syncAddAnimation;  // guess
    float syncAddRootPosDelta[4];     // guess
    float syncAddRootFrameDelta[4];   // guess
    std::int8_t syncMotionShifted;    // guess
    std::uint8_t padD81[0xF];
    std::uint8_t syncMode;                     // guess
    std::uint8_t syncPartnerDemoMotionMode;    // guess
    std::uint8_t motSyncAnimGroup[0x4];        // guess
    std::uint8_t motChangeSyncAnimGroup[0x4];  // guess
    std::uint8_t padD9A[0x6];
    SecureParentInfo chainFindInfo;
    std::int32_t chainGroup;  // guess
    std::uint8_t padDF4[0xC];
    float collisionSphere[4];
    float blendedCollisionSphere[4];  // guess
    union {
        std::uint8_t collisionFinder[0x14];
        struct {
            std::int32_t collisionFinderCount;
            std::uint32_t collisionFinderMaxCount;         // guess
            std::uint32_t collisionFinderRelyNumber;       // guess
            std::uint32_t collisionFinderEntryArray;       // guess
            std::uint32_t collisionFinderTwoWayLinkArray;  // guess
        };
    };
    float collisionRadius;
    std::int32_t characterTypeGroups;
    std::int32_t collisionFinderCapacity;
    std::int32_t collisionEdgeLinkDB;
    std::uint8_t padE44[0xC];
    EdgeSearchResult vColEdgeSearch;  // guess
    SecureParentInfo vColFindInfo;    // guess
    std::int64_t vColPlaneAttr;
    float vColDistance;
    float vColPlaneSlopeDegree;
    float vColTurnYAngle;  // guess
    std::uint8_t padF54[0xC];
    std::uint8_t vColEdgeFindLink[0x8];
    std::uint8_t padF68[0x8];
    SecureParentInfo hColFindInfo;
    float hColDistance;  // guess
    std::uint8_t padFC4[0xC];
    union {
        std::uint8_t nipPlaneStatus[0x20];
        struct {
            std::int32_t nipPlaneFindFlag;
            float nipPlaneDistanceSq;
            float nipPlaneSlope;
            std::uint8_t padFDC[0x4];
            float nipPlanePos[4];
        };
    };
    std::int32_t keepColHit;
    std::int32_t keepColHitFromRecord;  // guess
    std::int32_t keepColHitObject;      // guess
    std::uint32_t keepColHitSurface;    // guess
    float keepColHitPos[4];             // guess
    std::uint32_t keepColHitLink;
    std::uint32_t keepColHitLinkNext;  // guess
    std::uint8_t pad1018[0x8];
    SecureParentInfo positionMemoryInfo;
    std::int32_t demoMotionMode;
    std::uint8_t pad1074[0xC];
    float demoOrientPos[4];          // guess
    std::uint32_t demoOrientHandle;  // guess
    std::uint32_t demoOrientEntry;   // guess
    std::uint8_t pad1098[0x8];
    std::int8_t demoCutFinishFlag;
    std::int8_t slipApplied;           // guess
    std::uint8_t prevSlipApplied;      // guess
    std::uint8_t slipStarted;          // guess
    std::uint8_t slipEnded;            // guess
    std::int8_t skinReflectionEnable;  // guess
    std::int8_t landingCancelled;      // guess
    std::int8_t inFreeFall;            // guess
    std::uint8_t pad10A8[0x8];
    float fallDownTopPos[4];        // guess
    std::int8_t hasParentGeometry;  // guess
    std::uint8_t pad10C1[0x3];
    float waterDepth;
    float waterSurfaceY;  // guess
    float waterIntrusion;
    std::uint8_t mailQueue[0x14];
    std::uint8_t ctrlRelationInfos[0x4];
    std::int32_t crossfadeMotionListRef;  // guess
    std::int32_t subAnimationListRef;     // guess
    std::int32_t motionShiftListRef;      // guess
    std::int32_t initialMotionRef;        // guess
    std::int32_t syncMotionListRef;       // guess
    std::int32_t workModuleDefs[4];       // guess
    std::uint32_t workModules[4];         // guess
    std::int32_t scriptSwitches[5];
    std::int8_t interpNodePositionsParity;  // guess
    std::uint8_t pad1131[0x3];
    std::int32_t rootFitApplied;  // guess
    float suspensionVelocity;     // guess
    float suspensionRootDelta;    // guess
    std::uint32_t classDef;       // guess
    std::uint8_t pad1144[0xC];
    float suspensionRootPos[4];   // guess
    float subGeometryScale;       // guess
    float viewClipAccum;          // guess
    float viewClipLastValue;      // guess
    float viewClipResult;         // guess
    std::int32_t checkAreaExist;  // guess
    std::uint8_t pad1174[0xC];
};
static_assert(offsetof(CharacterClass, layout) == 0x0);
static_assert(offsetof(CharacterClass, animationClass) == 0x1C0);
static_assert(offsetof(CharacterClass, animation) == 0x1C0);
static_assert(offsetof(CharacterClass, animation.curAnimation) == 0x1C0);
static_assert(offsetof(CharacterClass, animation.lastMotion) == 0x1C4);
static_assert(offsetof(CharacterClass, animation.animationFrame) == 0x1C8);
static_assert(offsetof(CharacterClass, animation.pastAnimationFrame) == 0x1CC);
static_assert(offsetof(CharacterClass, animation.shiftAnimationFrame) == 0x1D0);
static_assert(offsetof(CharacterClass, animation.shiftPastAnimationFrame) == 0x1D4);
static_assert(offsetof(CharacterClass, animation.play) == 0x1D8);
static_assert(offsetof(CharacterClass, animation.motionSpeed) == 0x1DC);
static_assert(offsetof(CharacterClass, animation.motionEnd) == 0x1E0);
static_assert(offsetof(CharacterClass, animation.animationStopped) == 0x1E4);
static_assert(offsetof(CharacterClass, animation.motionStretchRatio) == 0x1E8);
static_assert(offsetof(CharacterClass, animation.invMotionStretchRatio) == 0x1EC);
static_assert(offsetof(CharacterClass, animation.animeFrameTableInfo.eventTableA) == 0x1F0);
static_assert(offsetof(CharacterClass, animation.animeFrameTableInfo.nextEventA) == 0x1F4);
static_assert(offsetof(CharacterClass, animation.animeFrameTableInfo.eventTableB) == 0x1F8);
static_assert(offsetof(CharacterClass, animation.animeFrameTableInfo.nextEventB) == 0x1FC);
static_assert(offsetof(CharacterClass, damageClass) == 0x200);
static_assert(offsetof(CharacterClass, damage) == 0x200);
static_assert(offsetof(CharacterClass, damage.hitGeometryPointer) == 0x210);
static_assert(offsetof(CharacterClass, damage.weaponType) == 0x260);
static_assert(offsetof(CharacterClass, judgeVolumeClass) == 0x2A0);
static_assert(offsetof(CharacterClass, judgeVolume) == 0x2A0);
static_assert(offsetof(CharacterClass, judgeVolume.groupCount) == 0x2A0);
static_assert(offsetof(CharacterClass, judgeVolume.objectGroup) == 0x2A4);
static_assert(offsetof(CharacterClass, judgeVolume.label) == 0x2A8);
static_assert(offsetof(CharacterClass, defaultMotion) == 0x2AC);
static_assert(offsetof(CharacterClass, defaultControlMode) == 0x2B0);
static_assert(offsetof(CharacterClass, freezeBossFlag) == 0x2B4);
static_assert(offsetof(CharacterClass, unused_2B8) == 0x2B8);
static_assert(offsetof(CharacterClass, unused_2BC) == 0x2BC);
static_assert(offsetof(CharacterClass, unused_2C0) == 0x2C0);
static_assert(offsetof(CharacterClass, unused_2C4) == 0x2C4);
static_assert(offsetof(CharacterClass, motShiftCallBackMaxEntry) == 0x2C8);
static_assert(offsetof(CharacterClass, motShiftCallBackEntries) == 0x2CC);
static_assert(offsetof(CharacterClass, motionFrameQuaternions) == 0x2D0);
static_assert(offsetof(CharacterClass, unused_nodeQuatBuffer) == 0x2D4);
static_assert(offsetof(CharacterClass, initialInverseMatrices) == 0x2D8);
static_assert(offsetof(CharacterClass, snapNodeQuaternions) == 0x2DC);
static_assert(offsetof(CharacterClass, interpNodeQuaternions) == 0x2E0);
static_assert(offsetof(CharacterClass, optionNodeQuaternions) == 0x2E4);
static_assert(offsetof(CharacterClass, fkNodeQuaternions) == 0x2E8);
static_assert(offsetof(CharacterClass, optionNodeLocalQuaternions) == 0x2EC);
static_assert(offsetof(CharacterClass, optionNodeLocalPositions) == 0x2F0);
static_assert(offsetof(CharacterClass, interpNodePositionsBuf0) == 0x2F4);
static_assert(offsetof(CharacterClass, interpNodePositionsBuf1) == 0x2F8);
static_assert(offsetof(CharacterClass, optionNodeParentInfos) == 0x2FC);
static_assert(offsetof(CharacterClass, unused_nodeHalfBuffer) == 0x300);
static_assert(offsetof(CharacterClass, additionMotionNodeBuffers) == 0x304);
static_assert(offsetof(CharacterClass, additionMotionChangeRequests) == 0x308);
static_assert(offsetof(CharacterClass, additionMotions) == 0x30C);
static_assert(offsetof(CharacterClass, defaultMotionNodeMatrices) == 0x310);
static_assert(offsetof(CharacterClass, defaultMotionNodeQuaternions) == 0x314);
static_assert(offsetof(CharacterClass, syncAddNodeQuaternions) == 0x318);
static_assert(offsetof(CharacterClass, ikInfos) == 0x31C);
static_assert(offsetof(CharacterClass, ikNodeInterpWeights) == 0x320);
static_assert(offsetof(CharacterClass, ikNodeInterpFrames) == 0x324);
static_assert(offsetof(CharacterClass, ikNodeTargetQuaternions) == 0x328);
static_assert(offsetof(CharacterClass, legIkBlocks) == 0x32C);
static_assert(offsetof(CharacterClass, legIkStates) == 0x330);
static_assert(offsetof(CharacterClass, gazeAddChannelDefs) == 0x334);
static_assert(offsetof(CharacterClass, expressionDataPoints) == 0x338);
static_assert(offsetof(CharacterClass, expressionLocalHeightDiffs) == 0x33C);
static_assert(offsetof(CharacterClass, curNodeQuaternions) == 0x340);
static_assert(offsetof(CharacterClass, motionNodeMatrices) == 0x344);
static_assert(offsetof(CharacterClass, motionNodeQuaternions) == 0x348);
static_assert(offsetof(CharacterClass, motionInterpNodePositions) == 0x34C);
static_assert(offsetof(CharacterClass, motionInterpNodeLastPositions) == 0x350);
static_assert(offsetof(CharacterClass, charClassRec) == 0x354);
static_assert(offsetof(CharacterClass, skeleton) == 0x358);
static_assert(offsetof(CharacterClass, lostGround) == 0x35C);
static_assert(offsetof(CharacterClass, hitGround) == 0x35D);
static_assert(offsetof(CharacterClass, landingSurfaceHit) == 0x35E);
static_assert(offsetof(CharacterClass, edgeLost) == 0x35F);
static_assert(offsetof(CharacterClass, motionShifted) == 0x360);
static_assert(offsetof(CharacterClass, hitWaterSurface) == 0x361);
static_assert(offsetof(CharacterClass, waterIn) == 0x362);
static_assert(offsetof(CharacterClass, hasMotionRootDir) == 0x363);
static_assert(offsetof(CharacterClass, characterType) == 0x370);
static_assert(offsetof(CharacterClass, placeCharacterType) == 0x372);
static_assert(offsetof(CharacterClass, motionSpeedScale) == 0x374);
static_assert(offsetof(CharacterClass, baseNode) == 0x378);
static_assert(offsetof(CharacterClass, baseNodeDiffQuat) == 0x380);
static_assert(offsetof(CharacterClass, scaledRootOffset) == 0x390);
static_assert(offsetof(CharacterClass, collisionSphereLocal) == 0x3B0);
static_assert(offsetof(CharacterClass, regularColFinderPos) == 0x3C0);
static_assert(offsetof(CharacterClass, vColProbeHeight) == 0x3D0);
static_assert(offsetof(CharacterClass, turnSpeedScale) == 0x3D4);
static_assert(offsetof(CharacterClass, groundProbeDepth) == 0x3D8);
static_assert(offsetof(CharacterClass, rootHeight) == 0x3DC);
static_assert(offsetof(CharacterClass, landingProbeOffsetY) == 0x3E0);
static_assert(offsetof(CharacterClass, collisionSphereRadius) == 0x3E4);
static_assert(offsetof(CharacterClass, airDragTime) == 0x3E8);
static_assert(offsetof(CharacterClass, windMoveScale) == 0x3EC);
static_assert(offsetof(CharacterClass, windScale) == 0x3F0);
static_assert(offsetof(CharacterClass, charaDefRef) == 0x3F4);
static_assert(offsetof(CharacterClass, additionMotionCount) == 0x3FC);
static_assert(offsetof(CharacterClass, slopeLimitAngle) == 0x400);
static_assert(offsetof(CharacterClass, turnSpeedInterpTime) == 0x404);
static_assert(offsetof(CharacterClass, defaultParentFitParams) == 0x408);
static_assert(offsetof(CharacterClass, fitSlopeLimit) == 0x40C);
static_assert(offsetof(CharacterClass, climbWallSearchDistance) == 0x410);
static_assert(offsetof(CharacterClass, scriptKeyEnableFlag) == 0x414);
static_assert(offsetof(CharacterClass, averageAdditionMotions) == 0x418);
static_assert(offsetof(CharacterClass, gazeAddChannelCount) == 0x41C);
static_assert(offsetof(CharacterClass, expressionDataPointCount) == 0x420);
static_assert(offsetof(CharacterClass, collFilterDownMoveCos) == 0x424);
static_assert(offsetof(CharacterClass, collFilterNormalYCos) == 0x428);
static_assert(offsetof(CharacterClass, collFilterFacingCos) == 0x42C);
static_assert(offsetof(CharacterClass, lastRequestedMotion) == 0x430);
static_assert(offsetof(CharacterClass, lastRequestedMotionPlay) == 0x434);
static_assert(offsetof(CharacterClass, motRootDyn) == 0x438);
static_assert(offsetof(CharacterClass, targetTurnSpeed) == 0x43C);
static_assert(offsetof(CharacterClass, stabXAngle) == 0x440);
static_assert(offsetof(CharacterClass, node0Quat) == 0x450);
static_assert(offsetof(CharacterClass, rootBasePos) == 0x460);
static_assert(offsetof(CharacterClass, rootQuaternion) == 0x470);
static_assert(offsetof(CharacterClass, interpRootQuat) == 0x480);
static_assert(offsetof(CharacterClass, rootQuatOffset) == 0x490);
static_assert(offsetof(CharacterClass, unused_4A0) == 0x4A0);
static_assert(offsetof(CharacterClass, rootRotDynamicsQuat) == 0x4B0);
static_assert(offsetof(CharacterClass, collisionFinderPos) == 0x4C0);
static_assert(offsetof(CharacterClass, prevCollisionFinderPos) == 0x4D0);
static_assert(offsetof(CharacterClass, rootOffset) == 0x4E0);
static_assert(offsetof(CharacterClass, rootDynamicsMove) == 0x4F0);
static_assert(offsetof(CharacterClass, prevPrevPos) == 0x500);
static_assert(offsetof(CharacterClass, curMotionRootDyn) == 0x510);
static_assert(offsetof(CharacterClass, relativeWindOnPlane) == 0x514);
static_assert(offsetof(CharacterClass, windOnPlaneSq) == 0x518);
static_assert(offsetof(CharacterClass, fallDownDamage) == 0x51C);
static_assert(offsetof(CharacterClass, fallDistance) == 0x520);
static_assert(offsetof(CharacterClass, motionPlaySpeedRatio) == 0x524);
static_assert(offsetof(CharacterClass, forceNoExpressionInterp) == 0x528);
static_assert(offsetof(CharacterClass, rootRotDynamicsEnable) == 0x529);
static_assert(offsetof(CharacterClass, clothResetSteps) == 0x52A);
static_assert(offsetof(CharacterClass, motionInterpEnable) == 0x52B);
static_assert(offsetof(CharacterClass, ikEnable) == 0x52C);
static_assert(offsetof(CharacterClass, slopeLimitEnable) == 0x52D);
static_assert(offsetof(CharacterClass, additionMotionEnable) == 0x52E);
static_assert(offsetof(CharacterClass, collisionProcFlag) == 0x52F);
static_assert(offsetof(CharacterClass, slideCornerHit) == 0x530);
static_assert(offsetof(CharacterClass, lostParent) == 0x531);
static_assert(offsetof(CharacterClass, damageEnable) == 0x532);
static_assert(offsetof(CharacterClass, motionMatrixValid) == 0x533);
static_assert(offsetof(CharacterClass, visible) == 0x534);
static_assert(offsetof(CharacterClass, slideBlocked) == 0x535);
static_assert(offsetof(CharacterClass, fallRootFitEnable) == 0x536);
static_assert(offsetof(CharacterClass, scriptKeyEnableFlagOnDemoOrient) == 0x537);
static_assert(offsetof(CharacterClass, motionChangeFadeByFrames) == 0x538);
static_assert(offsetof(CharacterClass, areaExist) == 0x539);
static_assert(offsetof(CharacterClass, screenSmall) == 0x53A);
static_assert(offsetof(CharacterClass, isFar) == 0x53B);
static_assert(offsetof(CharacterClass, clothUpdateDisable) == 0x53C);
static_assert(offsetof(CharacterClass, motionShiftFuncCount) == 0x53D);
static_assert(offsetof(CharacterClass, landingVelocity) == 0x540);
static_assert(offsetof(CharacterClass, motionShiftFuncs) == 0x550);
static_assert(offsetof(CharacterClass, rootScaleRatio) == 0x570);
static_assert(offsetof(CharacterClass, rootTurnScaleRatio) == 0x574);
static_assert(offsetof(CharacterClass, latestMotion) == 0x578);
static_assert(offsetof(CharacterClass, animSequenceThreadEntry) == 0x57C);
static_assert(offsetof(CharacterClass, colSphereOverrideArg) == 0x580);
static_assert(offsetof(CharacterClass, colSphereOverrideFunc) == 0x584);
static_assert(offsetof(CharacterClass, gazeRootQuat) == 0x590);
static_assert(offsetof(CharacterClass, rootShiftBlendQuat) == 0x5A0);
static_assert(offsetof(CharacterClass, collisionObjs) == 0x5B0);
static_assert(offsetof(CharacterClass, motionCurrentSpeed) == 0x5C0);
static_assert(offsetof(CharacterClass, motionMaximumSpeed) == 0x5C4);
static_assert(offsetof(CharacterClass, motionMinimumSpeed) == 0x5C8);
static_assert(offsetof(CharacterClass, variablePlaybackAccelGradient) == 0x5CC);
static_assert(offsetof(CharacterClass, variablePlaybackGradient) == 0x5D0);
static_assert(offsetof(CharacterClass, variablePlaybackBrakeGradient) == 0x5D4);
static_assert(offsetof(CharacterClass, speedAtMaxThreshold) == 0x5D8);
static_assert(offsetof(CharacterClass, speedAtMinThreshold) == 0x5DC);
static_assert(offsetof(CharacterClass, speedAtMaxArmed) == 0x5E0);
static_assert(offsetof(CharacterClass, speedAtMinArmed) == 0x5E1);
static_assert(offsetof(CharacterClass, variablePlayback) == 0x5E2);
static_assert(offsetof(CharacterClass, variablePlaybackRate) == 0x5E4);
static_assert(offsetof(CharacterClass, parentEdgeSearch) == 0x5F0);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgePoint) == 0x5F0);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeFitPoint) == 0x600);
static_assert(offsetof(CharacterClass, parentEdgeSearch.found) == 0x610);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeObject) == 0x614);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeSurface) == 0x618);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeIndex) == 0x61C);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeId) == 0x620);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeSlope) == 0x624);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeHeight) == 0x628);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeDistance) == 0x62C);
static_assert(offsetof(CharacterClass, parentEdgeSearch.geometryPointer) == 0x630);
static_assert(offsetof(CharacterClass, parentEdgeSearch.hasUpperPlane) == 0x670);
static_assert(offsetof(CharacterClass, parentEdgeSearch.upperPlaneHit) == 0x674);
static_assert(offsetof(CharacterClass, parentEdgeSearch.upperPlaneSurface) == 0x678);
static_assert(offsetof(CharacterClass, parentEdgeSearch.upperPlaneSlope) == 0x67C);
static_assert(offsetof(CharacterClass, parentEdgeSearch.upperPlaneAttr) == 0x680);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeEffectiveHeight) == 0x688);
static_assert(offsetof(CharacterClass, parentEdgeSearch.edgeSide) == 0x68C);
static_assert(offsetof(CharacterClass, parentColAttr) == 0x690);
static_assert(offsetof(CharacterClass, lastParentColAttr) == 0x698);
static_assert(offsetof(CharacterClass, parentPlane) == 0x6A0);
static_assert(offsetof(CharacterClass, motionFrameStep) == 0x6B0);
static_assert(offsetof(CharacterClass, parentPlaneSlopeDegree) == 0x6B4);
static_assert(offsetof(CharacterClass, parentPlaneSlopeAverage) == 0x6B8);
static_assert(offsetof(CharacterClass, parentPlaneTurnYAngle) == 0x6BC);
static_assert(offsetof(CharacterClass, slopeUpwardAngleAverage) == 0x6C0);
static_assert(offsetof(CharacterClass, motionInterpRootOfs) == 0x6D0);
static_assert(offsetof(CharacterClass, rootGlobalXZOffset) == 0x6E0);
static_assert(offsetof(CharacterClass, rootDynLocalMove) == 0x6F0);
static_assert(offsetof(CharacterClass, memoryPosition) == 0x700);
static_assert(offsetof(CharacterClass, blendedGazeQuat) == 0x710);
static_assert(offsetof(CharacterClass, motInterpFrames) == 0x720);
static_assert(offsetof(CharacterClass, motInterpRatio) == 0x724);
static_assert(offsetof(CharacterClass, turnSpeed) == 0x728);
static_assert(offsetof(CharacterClass, rotationLimit) == 0x72C);
static_assert(offsetof(CharacterClass, unused_730) == 0x730);
static_assert(offsetof(CharacterClass, syncCrossfadeRatio) == 0x734);
static_assert(offsetof(CharacterClass, syncCrossfadeTimer) == 0x738);
static_assert(offsetof(CharacterClass, motionChangeFade) == 0x73C);
static_assert(offsetof(CharacterClass, motionBlendOutFrames) == 0x740);
static_assert(offsetof(CharacterClass, motionBlendOutRatio) == 0x744);
static_assert(offsetof(CharacterClass, controlMode) == 0x750);
static_assert(offsetof(CharacterClass, prevControlMode) == 0x754);
static_assert(offsetof(CharacterClass, controlDef) == 0x760);
static_assert(offsetof(CharacterClass, controlTarget) == 0x950);
static_assert(offsetof(CharacterClass, controlledTargetGeometryPointer) == 0x960);
static_assert(offsetof(CharacterClass, controlledTarget) == 0x9A0);
static_assert(offsetof(CharacterClass, controlledTargetFlag) == 0x9A4);
static_assert(offsetof(CharacterClass, radiconDeadZone) == 0x9B0);
static_assert(offsetof(CharacterClass, controlCallBackFunc) == 0x9B4);
static_assert(offsetof(CharacterClass, controlBypassFunc) == 0x9B8);
static_assert(offsetof(CharacterClass, afterMotOrientCallBackFunc) == 0x9BC);
static_assert(offsetof(CharacterClass, padControlEnable) == 0x9C0);
static_assert(offsetof(CharacterClass, hasControlledTarget) == 0x9C1);
static_assert(offsetof(CharacterClass, windVelocity) == 0x9D0);
static_assert(offsetof(CharacterClass, motionBasicVelocity) == 0x9E0);
static_assert(offsetof(CharacterClass, additionMotionVelocity) == 0x9F0);
static_assert(offsetof(CharacterClass, parentGeometryQuat) == 0xA00);
static_assert(offsetof(CharacterClass, parentGeometryRotDelta) == 0xA10);
static_assert(offsetof(CharacterClass, relativeSpeed) == 0xA20);
static_assert(offsetof(CharacterClass, pendulumStepDone) == 0xA24);
static_assert(offsetof(CharacterClass, hSlideMode) == 0xA25);
static_assert(offsetof(CharacterClass, rootRotStatusValid) == 0xA26);
static_assert(offsetof(CharacterClass, rootDynKindReset) == 0xA27);
static_assert(offsetof(CharacterClass, addParentVelocityDisable) == 0xA28);
static_assert(offsetof(CharacterClass, inertiaRotInterpMode) == 0xA29);
static_assert(offsetof(CharacterClass, rootRotStatus) == 0xA30);
static_assert(offsetof(CharacterClass, rootRotStatus.axis) == 0xA30);
static_assert(offsetof(CharacterClass, rootRotStatus.angle) == 0xA40);
static_assert(offsetof(CharacterClass, rootRotStatus.unused_14) == 0xA44);
static_assert(offsetof(CharacterClass, rootRotStatus.rotSpeed) == 0xA48);
static_assert(offsetof(CharacterClass, inertiaRotStatus) == 0xA50);
static_assert(offsetof(CharacterClass, inertiaRotStatus.axis) == 0xA50);
static_assert(offsetof(CharacterClass, inertiaRotStatus.angle) == 0xA60);
static_assert(offsetof(CharacterClass, inertiaRotStatus.unused_14) == 0xA64);
static_assert(offsetof(CharacterClass, inertiaRotStatus.rotSpeed) == 0xA68);
static_assert(offsetof(CharacterClass, prevRootNodeQuat) == 0xA70);
static_assert(offsetof(CharacterClass, fallDownLandingOffset[0]) == 0xA80);
static_assert(offsetof(CharacterClass, fallDownLandingOffset[1]) == 0xA84);
static_assert(offsetof(CharacterClass, fallDownLandingOffset[2]) == 0xA88);
static_assert(offsetof(CharacterClass, parentPointXZFitGpChangeJudgeFunc) == 0xA8C);
static_assert(offsetof(CharacterClass, parentPointXZFitGpChangeFlag) == 0xA90);
static_assert(offsetof(CharacterClass, climbableWallA) == 0xA94);
static_assert(offsetof(CharacterClass, climbableWallB) == 0xA95);
static_assert(offsetof(CharacterClass, xzVWallFinderEnable) == 0xAA0);
static_assert(offsetof(CharacterClass, slideVector) == 0xAB0);
static_assert(offsetof(CharacterClass, xzFitSecureParent) == 0xAC0);
static_assert(offsetof(CharacterClass, xzFitSecureParent.link) == 0xB00);
static_assert(offsetof(CharacterClass, xzFitSecureParent.linked) == 0xB0C);
static_assert(offsetof(CharacterClass, xzFitVWallFinderEnable) == 0xB10);
static_assert(offsetof(CharacterClass, xzFitVWallDirEnable) == 0xB11);
static_assert(offsetof(CharacterClass, keepPrevPosOnSlide) == 0xB20);
static_assert(offsetof(CharacterClass, rootDynamicsWork) == 0xB30);
static_assert(offsetof(CharacterClass, pendulumWork) == 0xB30);
static_assert(offsetof(CharacterClass, pendulumWork.tip) == 0xB40);
static_assert(offsetof(CharacterClass, pendulumWork.tipVelocity) == 0xB50);
static_assert(offsetof(CharacterClass, pendulumWork.mid) == 0xB60);
static_assert(offsetof(CharacterClass, pendulumWork.root) == 0xB70);
static_assert(offsetof(CharacterClass, pendulumWork.midVelocity) == 0xB80);
static_assert(offsetof(CharacterClass, pendulumWork.rootVelocity) == 0xB90);
static_assert(offsetof(CharacterClass, pendulumWork.up) == 0xBA0);
static_assert(offsetof(CharacterClass, pendulumWork.tipLocalPos) == 0xBB0);
static_assert(offsetof(CharacterClass, pendulumWork.tipGeometryPointer) == 0xBC0);
static_assert(offsetof(CharacterClass, pendulumWork.gpFollowRatio) == 0xC00);
static_assert(offsetof(CharacterClass, xzFitWork.fitOffset) == 0xB30);
static_assert(offsetof(CharacterClass, xzFitWork.fitVec) == 0xB40);
static_assert(offsetof(CharacterClass, xzFitWork.fitProgress) == 0xB50);
static_assert(offsetof(CharacterClass, xzWork.parentRiseVelocity) == 0xB54);
static_assert(offsetof(CharacterClass, swimWork.verticalVelocity) == 0xB30);
static_assert(offsetof(CharacterClass, motionFallWork.velocity) == 0xB30);
static_assert(offsetof(CharacterClass, motionFallWork.rotation) == 0xB40);
static_assert(offsetof(CharacterClass, parentPointXzFitWork.rootLocalPos) == 0xB30);
static_assert(offsetof(CharacterClass, parentPointXzFitWork.relativeQuat) == 0xB40);
static_assert(offsetof(CharacterClass, parentLocalOffset) == 0xC10);
static_assert(offsetof(CharacterClass, pendulumSuspension) == 0xC20);
static_assert(offsetof(CharacterClass, pendulumSuspensionVelocity) == 0xC24);
static_assert(offsetof(CharacterClass, pendulumSlideHit) == 0xC28);
static_assert(offsetof(CharacterClass, pendulumEdgeNoOtherSide) == 0xC29);
static_assert(offsetof(CharacterClass, pendulumInFrontOfEdge) == 0xC2A);
static_assert(offsetof(CharacterClass, pendulumPastEdge) == 0xC2B);
static_assert(offsetof(CharacterClass, parentPlaneDiscontinuousJudgeFunc) == 0xC30);
static_assert(offsetof(CharacterClass, motionChangeRequest) == 0xC40);
static_assert(offsetof(CharacterClass, requestedMotion) == 0xC44);
static_assert(offsetof(CharacterClass, requestedMotionParam) == 0xC48);
static_assert(offsetof(CharacterClass, motionChangeHasParam) == 0xC4C);
static_assert(offsetof(CharacterClass, motionChangeParam) == 0xC50);
static_assert(offsetof(CharacterClass, motionDirRequest) == 0xC54);
static_assert(offsetof(CharacterClass, requestedMotionTurnLevel) == 0xC60);
static_assert(offsetof(CharacterClass, requestedMotionDirection) == 0xC70);
static_assert(offsetof(CharacterClass, requestedRootOffset) == 0xC80);
static_assert(offsetof(CharacterClass, motionPlaySpeedRequest) == 0xC90);
static_assert(offsetof(CharacterClass, additionMotionChangeRequestCount) == 0xC94);
static_assert(offsetof(CharacterClass, windForceMoveRequest) == 0xC95);
static_assert(offsetof(CharacterClass, slipRequest) == 0xC96);
static_assert(offsetof(CharacterClass, stagedScriptControlButton) == 0xC98);
static_assert(offsetof(CharacterClass, stagedScriptControlButton.enterArg) == 0xCA0);
static_assert(offsetof(CharacterClass, stagedScriptControlButton.leaveArg) == 0xCA8);
static_assert(offsetof(CharacterClass, stagedScriptControlButton.cancelArg) == 0xCB0);
static_assert(offsetof(CharacterClass, hideFunc) == 0xCC0);
static_assert(offsetof(CharacterClass, scriptControlButton) == 0xCC4);
static_assert(offsetof(CharacterClass, scriptControlButton.enterFunc) == 0xCC8);
static_assert(offsetof(CharacterClass, scriptControlButton.cancelFunc) == 0xCD8);
static_assert(offsetof(CharacterClass, scriptControlButton.cancelArg) == 0xCDC);
static_assert(offsetof(CharacterClass, preprocessDeltaTime) == 0xCE0);
static_assert(offsetof(CharacterClass, preprocessInvDeltaTime) == 0xCE4);
static_assert(offsetof(CharacterClass, preprocessTime) == 0xCE8);
static_assert(offsetof(CharacterClass, preprocessDone) == 0xCEC);
static_assert(offsetof(CharacterClass, syncPartner) == 0xD00);
static_assert(offsetof(CharacterClass, syncModeLinks) == 0xD04);
static_assert(offsetof(CharacterClass, syncPartnerLink) == 0xD10);
static_assert(offsetof(CharacterClass, syncModeLink) == 0xD10);
static_assert(offsetof(CharacterClass, syncPartnerLinkNext) == 0xD14);
static_assert(offsetof(CharacterClass, syncAddAnimation) == 0xD20);
static_assert(offsetof(CharacterClass, syncAddAnimation.curAnimation) == 0xD20);
static_assert(offsetof(CharacterClass, syncAddAnimation.lastMotion) == 0xD24);
static_assert(offsetof(CharacterClass, syncAddAnimation.animationFrame) == 0xD28);
static_assert(offsetof(CharacterClass, syncAddAnimation.pastAnimationFrame) == 0xD2C);
static_assert(offsetof(CharacterClass, syncAddAnimation.play) == 0xD38);
static_assert(offsetof(CharacterClass, syncAddAnimation.motionEnd) == 0xD40);
static_assert(offsetof(CharacterClass, syncAddAnimation.motionStretchRatio) == 0xD48);
static_assert(offsetof(CharacterClass, syncAddAnimation.invMotionStretchRatio) == 0xD4C);
static_assert(offsetof(CharacterClass, syncAddAnimation.animeFrameTableInfo.eventTableA) == 0xD50);
static_assert(offsetof(CharacterClass, syncAddAnimation.animeFrameTableInfo.nextEventA) == 0xD54);
static_assert(offsetof(CharacterClass, syncAddAnimation.animeFrameTableInfo.eventTableB) == 0xD58);
static_assert(offsetof(CharacterClass, syncAddAnimation.animeFrameTableInfo.nextEventB) == 0xD5C);
static_assert(offsetof(CharacterClass, syncAddRootPosDelta) == 0xD60);
static_assert(offsetof(CharacterClass, syncAddRootFrameDelta) == 0xD70);
static_assert(offsetof(CharacterClass, syncMotionShifted) == 0xD80);
static_assert(offsetof(CharacterClass, syncMode) == 0xD90);
static_assert(offsetof(CharacterClass, syncPartnerDemoMotionMode) == 0xD91);
static_assert(offsetof(CharacterClass, motSyncAnimGroup) == 0xD92);
static_assert(offsetof(CharacterClass, motChangeSyncAnimGroup) == 0xD96);
static_assert(offsetof(CharacterClass, chainFindInfo) == 0xDA0);
static_assert(offsetof(CharacterClass, chainFindInfo.link) == 0xDE0);
static_assert(offsetof(CharacterClass, chainFindInfo.linked) == 0xDEC);
static_assert(offsetof(CharacterClass, chainGroup) == 0xDF0);
static_assert(offsetof(CharacterClass, collisionSphere) == 0xE00);
static_assert(offsetof(CharacterClass, blendedCollisionSphere) == 0xE10);
static_assert(offsetof(CharacterClass, collisionFinder) == 0xE20);
static_assert(offsetof(CharacterClass, collisionFinderCount) == 0xE20);
static_assert(offsetof(CharacterClass, collisionFinderMaxCount) == 0xE24);
static_assert(offsetof(CharacterClass, collisionFinderRelyNumber) == 0xE28);
static_assert(offsetof(CharacterClass, collisionFinderEntryArray) == 0xE2C);
static_assert(offsetof(CharacterClass, collisionFinderTwoWayLinkArray) == 0xE30);
static_assert(offsetof(CharacterClass, collisionRadius) == 0xE34);
static_assert(offsetof(CharacterClass, characterTypeGroups) == 0xE38);
static_assert(offsetof(CharacterClass, collisionFinderCapacity) == 0xE3C);
static_assert(offsetof(CharacterClass, collisionEdgeLinkDB) == 0xE40);
static_assert(offsetof(CharacterClass, vColEdgeSearch) == 0xE50);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgePoint) == 0xE50);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeFitPoint) == 0xE60);
static_assert(offsetof(CharacterClass, vColEdgeSearch.found) == 0xE70);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeObject) == 0xE74);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeSurface) == 0xE78);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeIndex) == 0xE7C);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeId) == 0xE80);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeSlope) == 0xE84);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeHeight) == 0xE88);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeDistance) == 0xE8C);
static_assert(offsetof(CharacterClass, vColEdgeSearch.geometryPointer) == 0xE90);
static_assert(offsetof(CharacterClass, vColEdgeSearch.hasUpperPlane) == 0xED0);
static_assert(offsetof(CharacterClass, vColEdgeSearch.upperPlaneHit) == 0xED4);
static_assert(offsetof(CharacterClass, vColEdgeSearch.upperPlaneSurface) == 0xED8);
static_assert(offsetof(CharacterClass, vColEdgeSearch.upperPlaneSlope) == 0xEDC);
static_assert(offsetof(CharacterClass, vColEdgeSearch.upperPlaneAttr) == 0xEE0);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeEffectiveHeight) == 0xEE8);
static_assert(offsetof(CharacterClass, vColEdgeSearch.edgeSide) == 0xEEC);
static_assert(offsetof(CharacterClass, vColFindInfo) == 0xEF0);
static_assert(offsetof(CharacterClass, vColFindInfo.link) == 0xF30);
static_assert(offsetof(CharacterClass, vColFindInfo.linked) == 0xF3C);
static_assert(offsetof(CharacterClass, vColPlaneAttr) == 0xF40);
static_assert(offsetof(CharacterClass, vColDistance) == 0xF48);
static_assert(offsetof(CharacterClass, vColPlaneSlopeDegree) == 0xF4C);
static_assert(offsetof(CharacterClass, vColTurnYAngle) == 0xF50);
static_assert(offsetof(CharacterClass, vColEdgeFindLink) == 0xF60);
static_assert(offsetof(CharacterClass, hColFindInfo) == 0xF70);
static_assert(offsetof(CharacterClass, hColFindInfo.link) == 0xFB0);
static_assert(offsetof(CharacterClass, hColFindInfo.linked) == 0xFBC);
static_assert(offsetof(CharacterClass, hColDistance) == 0xFC0);
static_assert(offsetof(CharacterClass, nipPlaneStatus) == 0xFD0);
static_assert(offsetof(CharacterClass, nipPlaneFindFlag) == 0xFD0);
static_assert(offsetof(CharacterClass, nipPlaneDistanceSq) == 0xFD4);
static_assert(offsetof(CharacterClass, nipPlaneSlope) == 0xFD8);
static_assert(offsetof(CharacterClass, nipPlanePos) == 0xFE0);
static_assert(offsetof(CharacterClass, keepColHit) == 0xFF0);
static_assert(offsetof(CharacterClass, keepColHitFromRecord) == 0xFF4);
static_assert(offsetof(CharacterClass, keepColHitObject) == 0xFF8);
static_assert(offsetof(CharacterClass, keepColHitSurface) == 0xFFC);
static_assert(offsetof(CharacterClass, keepColHitPos) == 0x1000);
static_assert(offsetof(CharacterClass, keepColHitLink) == 0x1010);
static_assert(offsetof(CharacterClass, keepColHitLinkNext) == 0x1014);
static_assert(offsetof(CharacterClass, positionMemoryInfo) == 0x1020);
static_assert(offsetof(CharacterClass, positionMemoryInfo.link) == 0x1060);
static_assert(offsetof(CharacterClass, positionMemoryInfo.linked) == 0x106C);
static_assert(offsetof(CharacterClass, demoMotionMode) == 0x1070);
static_assert(offsetof(CharacterClass, demoOrientPos) == 0x1080);
static_assert(offsetof(CharacterClass, demoOrientHandle) == 0x1090);
static_assert(offsetof(CharacterClass, demoOrientEntry) == 0x1094);
static_assert(offsetof(CharacterClass, demoCutFinishFlag) == 0x10A0);
static_assert(offsetof(CharacterClass, slipApplied) == 0x10A1);
static_assert(offsetof(CharacterClass, prevSlipApplied) == 0x10A2);
static_assert(offsetof(CharacterClass, slipStarted) == 0x10A3);
static_assert(offsetof(CharacterClass, slipEnded) == 0x10A4);
static_assert(offsetof(CharacterClass, skinReflectionEnable) == 0x10A5);
static_assert(offsetof(CharacterClass, landingCancelled) == 0x10A6);
static_assert(offsetof(CharacterClass, inFreeFall) == 0x10A7);
static_assert(offsetof(CharacterClass, fallDownTopPos) == 0x10B0);
static_assert(offsetof(CharacterClass, hasParentGeometry) == 0x10C0);
static_assert(offsetof(CharacterClass, waterDepth) == 0x10C4);
static_assert(offsetof(CharacterClass, waterSurfaceY) == 0x10C8);
static_assert(offsetof(CharacterClass, waterIntrusion) == 0x10CC);
static_assert(offsetof(CharacterClass, mailQueue) == 0x10D0);
static_assert(offsetof(CharacterClass, ctrlRelationInfos) == 0x10E4);
static_assert(offsetof(CharacterClass, crossfadeMotionListRef) == 0x10E8);
static_assert(offsetof(CharacterClass, subAnimationListRef) == 0x10EC);
static_assert(offsetof(CharacterClass, motionShiftListRef) == 0x10F0);
static_assert(offsetof(CharacterClass, initialMotionRef) == 0x10F4);
static_assert(offsetof(CharacterClass, syncMotionListRef) == 0x10F8);
static_assert(offsetof(CharacterClass, workModuleDefs[0]) == 0x10FC);
static_assert(offsetof(CharacterClass, workModuleDefs[1]) == 0x1100);
static_assert(offsetof(CharacterClass, workModules[0]) == 0x110C);
static_assert(offsetof(CharacterClass, workModules[1]) == 0x1110);
static_assert(offsetof(CharacterClass, workModules[3]) == 0x1118);
static_assert(offsetof(CharacterClass, scriptSwitches) == 0x111C);
static_assert(offsetof(CharacterClass, interpNodePositionsParity) == 0x1130);
static_assert(offsetof(CharacterClass, rootFitApplied) == 0x1134);
static_assert(offsetof(CharacterClass, suspensionVelocity) == 0x1138);
static_assert(offsetof(CharacterClass, suspensionRootDelta) == 0x113C);
static_assert(offsetof(CharacterClass, classDef) == 0x1140);
static_assert(offsetof(CharacterClass, suspensionRootPos) == 0x1150);
static_assert(offsetof(CharacterClass, subGeometryScale) == 0x1160);
static_assert(offsetof(CharacterClass, viewClipAccum) == 0x1164);
static_assert(offsetof(CharacterClass, viewClipLastValue) == 0x1168);
static_assert(offsetof(CharacterClass, viewClipResult) == 0x116C);
static_assert(offsetof(CharacterClass, checkAreaExist) == 0x1170);
static_assert(sizeof(CharacterClass) == 0x1180);  // the container field after it is class +0x1180
// CharacterClass::slipRequest: RequestCharacterClassSlip sets 1 (only from 0), RequestCharacterClassNoClimbableSlip 2;
// the root dynamics skip the local move while it is 2.
enum CharacterSlipRequest : std::uint8_t {
    kSlipRequestNone = 0,
    kSlipRequestSlip = 1,
    kSlipRequestNoClimbable = 2,
};

// CharacterClass::clothResetSteps: bits 0..6 the cloth steps run after a reset (InitLayoutCharObj sets 5); bit 7 is set
// once the reset has run, and characterControlProc then clears the byte.
inline constexpr std::uint8_t kClothResetStepsMask = 0x7F;
inline constexpr std::uint8_t kClothResetDone = 0x80;

}  // namespace manager

#include "script_class_struct.h"
