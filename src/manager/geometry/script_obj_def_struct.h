#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// Object definition records, resident in loaded data.
namespace manager {

// InitLayoutObj and GetLayoutObjWorkSize take every kind's record at +0; ScriptLayoutObjCreateParam::script follows at +0x7C.
// Not the 0x18 _LayoutObjDef sheet record, which initLayoutObj reads through raw offsets.
struct LayoutObjCreateParam {  // guess
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t name;            // guess
    std::int32_t nodeCount;       // guess
    std::int32_t model;           // guess
    Ptr32<void> clothModel;       // guess
    std::int32_t shadowModel;     // guess
    std::int32_t collisionEntry;  // guess
    std::int32_t unused_18;       // written, never read
    std::int32_t unused_1C;       // written, never read
    std::int32_t groupSheetRec;    // guess
    std::int32_t geometryPointer;  // guess
    std::int32_t basePosPtr;       // guess
    std::int32_t offsetPosPtr;     // guess
    std::int32_t quatPtr;          // guess
    std::int32_t scalePtr;         // guess
    std::int32_t useGeoDynamics;   // guess
    std::int32_t matrixFlags;  // guess
    std::int32_t useCameraTarget;     // guess
    std::int32_t cameraPlaceSegment;  // guess
    std::int32_t obstacleAvoidParam;  // guess
    std::int32_t focusSkeleton;       // guess
    float cameraEyeDistance;          // guess
    std::int32_t ownerObj;  // guess
    std::int32_t initFunc;  // guess
    std::int32_t unused_5C;  // copied only to LayoutClass::unused_188, which nothing reads
    std::int32_t dispFunc;  // guess
    std::int32_t preDispFunc;    // guess
    std::int32_t clipFunc;       // guess
    std::int32_t calcLightFunc;  // guess
    std::int32_t
        parentFunc;  // copied to LayoutClass::parentFunc; GetCharaRootDynamics calls it when parented  // guess
    std::int32_t saveGeoFunc;  // guess
    std::int32_t useSortObj;   // guess
};
static_assert(offsetof(LayoutObjCreateParam, name) == 0x0);
static_assert(offsetof(LayoutObjCreateParam, nodeCount) == 0x4);
static_assert(offsetof(LayoutObjCreateParam, model) == 0x8);
static_assert(offsetof(LayoutObjCreateParam, clothModel) == 0xC);
static_assert(offsetof(LayoutObjCreateParam, shadowModel) == 0x10);
static_assert(offsetof(LayoutObjCreateParam, collisionEntry) == 0x14);
static_assert(offsetof(LayoutObjCreateParam, unused_18) == 0x18);
static_assert(offsetof(LayoutObjCreateParam, unused_1C) == 0x1C);
static_assert(offsetof(LayoutObjCreateParam, groupSheetRec) == 0x20);
static_assert(offsetof(LayoutObjCreateParam, geometryPointer) == 0x24);
static_assert(offsetof(LayoutObjCreateParam, basePosPtr) == 0x28);
static_assert(offsetof(LayoutObjCreateParam, offsetPosPtr) == 0x2C);
static_assert(offsetof(LayoutObjCreateParam, quatPtr) == 0x30);
static_assert(offsetof(LayoutObjCreateParam, scalePtr) == 0x34);
static_assert(offsetof(LayoutObjCreateParam, useGeoDynamics) == 0x38);
static_assert(offsetof(LayoutObjCreateParam, matrixFlags) == 0x3C);
static_assert(offsetof(LayoutObjCreateParam, useCameraTarget) == 0x40);
static_assert(offsetof(LayoutObjCreateParam, cameraPlaceSegment) == 0x44);
static_assert(offsetof(LayoutObjCreateParam, obstacleAvoidParam) == 0x48);
static_assert(offsetof(LayoutObjCreateParam, focusSkeleton) == 0x4C);
static_assert(offsetof(LayoutObjCreateParam, cameraEyeDistance) == 0x50);
static_assert(offsetof(LayoutObjCreateParam, ownerObj) == 0x54);
static_assert(offsetof(LayoutObjCreateParam, initFunc) == 0x58);
static_assert(offsetof(LayoutObjCreateParam, unused_5C) == 0x5C);
static_assert(offsetof(LayoutObjCreateParam, dispFunc) == 0x60);
static_assert(offsetof(LayoutObjCreateParam, preDispFunc) == 0x64);
static_assert(offsetof(LayoutObjCreateParam, clipFunc) == 0x68);
static_assert(offsetof(LayoutObjCreateParam, calcLightFunc) == 0x6C);
static_assert(offsetof(LayoutObjCreateParam, parentFunc) == 0x70);
static_assert(offsetof(LayoutObjCreateParam, saveGeoFunc) == 0x74);
static_assert(offsetof(LayoutObjCreateParam, useSortObj) == 0x78);
static_assert(sizeof(LayoutObjCreateParam) == 0x7C);

// InitCharacterObj and GetCharacterObjWorkSize take the character and LWS records at +0; ScriptCharObjCreateParam::script follows at +0x11C.
struct CharacterObjDef {
    LayoutObjCreateParam layout;
    std::int32_t initialMotion;  // guess
    std::int16_t characterType;  // guess
    std::uint8_t pad82[0x2];
    std::int32_t charClassRec;             // guess
    std::int32_t defaultControlMode;       // guess
    std::int32_t baseNode;                 // guess
    std::int32_t characterTypeGroups;      // guess
    std::int32_t collisionFinderCapacity;  // guess
    std::int32_t additionMotionCount;      // guess
    float motionSpeedScale;                // guess
    float collisionRadius;                 // guess
    float collisionSphereRadius;           // guess
    float vColProbeHeight;                 // guess
    float groundProbeDepth;  // guess
    float rootHeight;  // guess
    float landingProbeOffsetY;  // guess
    float turnSpeedScale;       // guess
    float unused_BC;            // copied to CharacterClass::unused_730 only
    float airDragTime;  // guess
    float windMoveScale;     // guess
    float windScale;         // guess
    float slopeLimitDegree;  // guess
    float turnSpeedInterpTime;  // guess
    std::int32_t averageAdditionMotions;  // guess
    std::int32_t defaultParentFitParamsRef;  // guess
    float fitSlopeLimit;  // guess
    float climbWallSearchDistance;  // guess
    std::int32_t charaDefRef;  // guess
    std::int32_t scriptKeyEnableFlag;     // guess
    std::int32_t initialMotionStartTime;  // guess
    std::int32_t unused_F0;               // only zeroed
    std::int32_t crossfadeMotionListRef;  // guess
    std::int32_t subAnimationListRef;  // guess
    std::int32_t motionShiftListRef;   // guess
    std::int32_t initialMotionRef;     // guess
    std::int32_t syncMotionListRef;    // guess
    std::int32_t chainGroup;  // guess
    std::int32_t animSequenceThreadEntry;  // guess
    std::int32_t defaultMotion;  // guess
    std::int32_t unused_114;     // written, never read
    std::int32_t classDef;  // guess
};
static_assert(offsetof(CharacterObjDef, layout) == 0x0);
static_assert(offsetof(CharacterObjDef, initialMotion) == 0x7C);
static_assert(offsetof(CharacterObjDef, characterType) == 0x80);
static_assert(offsetof(CharacterObjDef, charClassRec) == 0x84);
static_assert(offsetof(CharacterObjDef, defaultControlMode) == 0x88);
static_assert(offsetof(CharacterObjDef, baseNode) == 0x8C);
static_assert(offsetof(CharacterObjDef, characterTypeGroups) == 0x90);
static_assert(offsetof(CharacterObjDef, collisionFinderCapacity) == 0x94);
static_assert(offsetof(CharacterObjDef, additionMotionCount) == 0x98);
static_assert(offsetof(CharacterObjDef, motionSpeedScale) == 0x9C);
static_assert(offsetof(CharacterObjDef, collisionRadius) == 0xA0);
static_assert(offsetof(CharacterObjDef, collisionSphereRadius) == 0xA4);
static_assert(offsetof(CharacterObjDef, vColProbeHeight) == 0xA8);
static_assert(offsetof(CharacterObjDef, groundProbeDepth) == 0xAC);
static_assert(offsetof(CharacterObjDef, rootHeight) == 0xB0);
static_assert(offsetof(CharacterObjDef, landingProbeOffsetY) == 0xB4);
static_assert(offsetof(CharacterObjDef, turnSpeedScale) == 0xB8);
static_assert(offsetof(CharacterObjDef, unused_BC) == 0xBC);
static_assert(offsetof(CharacterObjDef, airDragTime) == 0xC0);
static_assert(offsetof(CharacterObjDef, windMoveScale) == 0xC4);
static_assert(offsetof(CharacterObjDef, windScale) == 0xC8);
static_assert(offsetof(CharacterObjDef, slopeLimitDegree) == 0xCC);
static_assert(offsetof(CharacterObjDef, turnSpeedInterpTime) == 0xD0);
static_assert(offsetof(CharacterObjDef, averageAdditionMotions) == 0xD4);
static_assert(offsetof(CharacterObjDef, defaultParentFitParamsRef) == 0xD8);
static_assert(offsetof(CharacterObjDef, fitSlopeLimit) == 0xDC);
static_assert(offsetof(CharacterObjDef, climbWallSearchDistance) == 0xE0);
static_assert(offsetof(CharacterObjDef, charaDefRef) == 0xE4);
static_assert(offsetof(CharacterObjDef, scriptKeyEnableFlag) == 0xE8);
static_assert(offsetof(CharacterObjDef, initialMotionStartTime) == 0xEC);
static_assert(offsetof(CharacterObjDef, unused_F0) == 0xF0);
static_assert(offsetof(CharacterObjDef, crossfadeMotionListRef) == 0xF4);
static_assert(offsetof(CharacterObjDef, subAnimationListRef) == 0xF8);
static_assert(offsetof(CharacterObjDef, motionShiftListRef) == 0xFC);
static_assert(offsetof(CharacterObjDef, initialMotionRef) == 0x100);
static_assert(offsetof(CharacterObjDef, syncMotionListRef) == 0x104);
static_assert(offsetof(CharacterObjDef, chainGroup) == 0x108);
static_assert(offsetof(CharacterObjDef, animSequenceThreadEntry) == 0x10C);
static_assert(offsetof(CharacterObjDef, defaultMotion) == 0x110);
static_assert(offsetof(CharacterObjDef, unused_114) == 0x114);
static_assert(offsetof(CharacterObjDef, classDef) == 0x118);
static_assert(sizeof(CharacterObjDef) == 0x11C);

// initScriptObj reads +0..+0x20 for every kind (record +0x7C, +0x11C, +0x134, or +0); the character record's next field is at +0x24.
struct ScriptObjDef {
    std::int32_t threadEntry;  // guess
    std::int32_t argument;     // guess
    std::int32_t stackSize;    // guess
    std::int32_t priority;     // guess
    std::int32_t parentObj;    // guess
    std::uint8_t keepAfterThreadEnd;  // guess
    std::uint8_t pad15[0x3];
    std::int32_t editWorkDef;  // guess
    std::int32_t moveCtrlParamRef;  // guess
    std::int32_t scriptDataRef;     // guess
};
static_assert(offsetof(ScriptObjDef, threadEntry) == 0x0);
static_assert(offsetof(ScriptObjDef, argument) == 0x4);
static_assert(offsetof(ScriptObjDef, stackSize) == 0x8);
static_assert(offsetof(ScriptObjDef, priority) == 0xC);
static_assert(offsetof(ScriptObjDef, parentObj) == 0x10);
static_assert(offsetof(ScriptObjDef, keepAfterThreadEnd) == 0x14);
static_assert(offsetof(ScriptObjDef, editWorkDef) == 0x18);
static_assert(offsetof(ScriptObjDef, moveCtrlParamRef) == 0x1C);
static_assert(offsetof(ScriptObjDef, scriptDataRef) == 0x20);
static_assert(sizeof(ScriptObjDef) == 0x24);

// Kind 0xB: the block initScriptLayoutObj builds (buildLayoutObjInitRec) for CreateScriptLayoutObj / InitScriptLayoutObj.
struct ScriptLayoutObjCreateParam {  // guess
    LayoutObjCreateParam layout;
    ScriptObjDef script;
    std::int32_t paramRef;  // guess
};
static_assert(offsetof(ScriptLayoutObjCreateParam, layout) == 0x0);
static_assert(offsetof(ScriptLayoutObjCreateParam, script) == 0x7C);
static_assert(offsetof(ScriptLayoutObjCreateParam, paramRef) == 0xA0);

// Kind 0xD: the block initScriptAnimationObj and CreateScriptAnimationSequence build for CreateScriptAnimationObj, not
// the 0x74 _ScriptAnimationObjDef sheet record (animDefSegElement points at that).
struct ScriptAnimationObjCreateParam {  // guess
    ScriptLayoutObjCreateParam scriptLayout;
    std::uint32_t childGroup;  // guess
    std::uint32_t damageRecvGroup;    // guess
    std::uint32_t animDefSegElement;  // guess
    std::uint32_t playOnCreate;       // guess
    std::uint32_t cleanupObj;         // guess
    std::uint32_t useAltPlayMode;         // guess
    std::uint8_t followCollisionSurface;  // guess
};
static_assert(offsetof(ScriptAnimationObjCreateParam, childGroup) == 0xA4);
static_assert(offsetof(ScriptAnimationObjCreateParam, damageRecvGroup) == 0xA8);
static_assert(offsetof(ScriptAnimationObjCreateParam, animDefSegElement) == 0xAC);
static_assert(offsetof(ScriptAnimationObjCreateParam, playOnCreate) == 0xB0);
static_assert(offsetof(ScriptAnimationObjCreateParam, cleanupObj) == 0xB4);
static_assert(offsetof(ScriptAnimationObjCreateParam, useAltPlayMode) == 0xB8);
static_assert(offsetof(ScriptAnimationObjCreateParam, followCollisionSurface) == 0xBC);
static_assert(sizeof(ScriptAnimationObjCreateParam) == 0xC0);

// The _ScriptLayoutObjDef sheet record (SearchScriptLayoutObjDefByName steps 0x34), the scriptDef of initScriptLayoutObj:
// the *Ref words are packed back-references buildLayoutObjInitRec's block takes resolved, named after the
// LayoutObjInitRec slot each fills. +0x30 only has its address taken.
struct ScriptLayoutObjDef {
    std::uint32_t name;  // guess
    std::uint32_t kindGroup;          // CreateScriptAnimationObj: unless 5, the kindGroupTable slot it joins  // guess
    std::uint32_t modelRef;           // guess
    std::uint32_t clothModelRef;      // guess
    std::uint32_t shadowModelRef;     // guess
    std::uint32_t collisionEntryRef;  // guess
    std::uint32_t dispFunc;           // guess
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint8_t pad24[0x4];
    std::uint32_t parentFunc;        // info[5]: becomes LayoutObjCreateParam::parentFunc  // guess
    std::uint32_t groupSheetRecRef;  // guess
    std::uint32_t paramRef;          // guess
};
static_assert(offsetof(ScriptLayoutObjDef, name) == 0x0);
static_assert(offsetof(ScriptLayoutObjDef, kindGroup) == 0x4);
static_assert(offsetof(ScriptLayoutObjDef, modelRef) == 0x8);
static_assert(offsetof(ScriptLayoutObjDef, clothModelRef) == 0xC);
static_assert(offsetof(ScriptLayoutObjDef, shadowModelRef) == 0x10);
static_assert(offsetof(ScriptLayoutObjDef, collisionEntryRef) == 0x14);
static_assert(offsetof(ScriptLayoutObjDef, dispFunc) == 0x18);
static_assert(offsetof(ScriptLayoutObjDef, scriptThreadEntry) == 0x1C);
static_assert(offsetof(ScriptLayoutObjDef, scriptStackSize) == 0x20);
static_assert(offsetof(ScriptLayoutObjDef, parentFunc) == 0x28);
static_assert(offsetof(ScriptLayoutObjDef, groupSheetRecRef) == 0x2C);
static_assert(offsetof(ScriptLayoutObjDef, paramRef) == 0x30);
static_assert(sizeof(ScriptLayoutObjDef) == 0x34);

// The _AliasLayoutObjDef sheet record (objtype_aliaslayout, 0x18): the ScriptLayoutObjDef words without the gap at +4.
struct AliasLayoutObjDef {
    std::uint32_t name;               // guess
    std::uint32_t modelRef;           // guess
    std::uint32_t clothModelRef;      // guess
    std::uint32_t shadowModelRef;     // guess
    std::uint32_t collisionEntryRef;  // guess
    std::uint32_t collisionProc;      // guess
};
static_assert(offsetof(AliasLayoutObjDef, name) == 0x0);
static_assert(offsetof(AliasLayoutObjDef, modelRef) == 0x4);
static_assert(offsetof(AliasLayoutObjDef, clothModelRef) == 0x8);
static_assert(offsetof(AliasLayoutObjDef, shadowModelRef) == 0xC);
static_assert(offsetof(AliasLayoutObjDef, collisionEntryRef) == 0x10);
static_assert(offsetof(AliasLayoutObjDef, collisionProc) == 0x14);
static_assert(sizeof(AliasLayoutObjDef) == 0x18);

// The _LayoutObjDef sheet record (objtype_layout, 0x18): AliasLayoutObjDef's words with a group record ref in place
// of the collision proc. setLayoutClassInitParam resolves the five refs in order.
struct LayoutObjDef {
    std::uint32_t name;               // guess
    std::uint32_t modelRef;           // guess
    std::uint32_t clothModelRef;      // guess
    std::uint32_t shadowModelRef;     // guess
    std::uint32_t collisionEntryRef;  // guess
    std::uint32_t groupSheetRecRef;   // guess
};
static_assert(offsetof(LayoutObjDef, name) == 0x0);
static_assert(offsetof(LayoutObjDef, modelRef) == 0x4);
static_assert(offsetof(LayoutObjDef, clothModelRef) == 0x8);
static_assert(offsetof(LayoutObjDef, shadowModelRef) == 0xC);
static_assert(offsetof(LayoutObjDef, collisionEntryRef) == 0x10);
static_assert(offsetof(LayoutObjDef, groupSheetRecRef) == 0x14);
static_assert(sizeof(LayoutObjDef) == 0x18);

// A record a layout init resolves through a BackRef: resource is read on the model and shadow-model entries, groupFlags on
// the extension entry. +0xC differs by entry kind: the cloth entry holds a word there, the collision entry a byte at +0xE.
// No size.
struct LayoutObjSheetRec {
    std::uint8_t pad00[0x8];
    std::uint32_t resource;  // guess
    union {
        std::uint32_t clothChildDefsRef;  // cloth entry: packed back-reference SearchLayoutObjDefByName walks  // guess
        struct {
            std::uint8_t pad0C[0x2];
            std::int8_t garbageWork;  // collision entry: work from the garbage partition  // guess
            std::uint8_t pad0F;
        };
    };
    std::uint8_t pad10[0x24];
    std::int32_t groupFlags[16];  // guess
};
static_assert(offsetof(LayoutObjSheetRec, resource) == 0x8);
static_assert(offsetof(LayoutObjSheetRec, clothChildDefsRef) == 0xC);
static_assert(offsetof(LayoutObjSheetRec, garbageWork) == 0xE);
static_assert(offsetof(LayoutObjSheetRec, groupFlags) == 0x34);

// The record CharacterObjDef::charClassRec addresses: +0x20 is the skeleton. Only that member is known.
struct CharClassRecord {  // guess
    std::uint8_t pad00[0x20];
    std::int32_t skeleton;  // guess
};
static_assert(offsetof(CharClassRecord, skeleton) == 0x20);

// The record CharacterObjDef::classDef addresses, the offsets InitCharacterObj reads. skinReflectionRef,
// defaultControlModeRef, expressionDataPointsRef, gazeAddChannelDefs and workModuleDefs are packed back-references
// taken by address; judgeVolumeResource is where the judge-volume resource starts.
struct CharacterClassDef {  // guess
    std::uint8_t pad00[0xA];
    std::uint16_t placeCharacterType;  // guess
    std::uint8_t pad0C[0x4];
    std::uint32_t skinReflectionRef;  // guess
    std::uint8_t pad14[0x24];
    std::uint32_t charFlags;  // guess
    float animeTableDistance;  // guess
    std::uint8_t pad40[0x4];
    float speedRate;  // guess
    std::uint8_t pad48[0x8];
    std::uint32_t collisionFlags;  // guess
    std::uint8_t pad54[0x10];
    float
        expressionInterpWeight;  // the expression height-diff blend weight terrain_fit_work_dispatcher applies  // guess
    std::int32_t regularColFinderPosX;  // guess
    std::int32_t regularColFinderPosY;  // guess
    std::int32_t regularColFinderPosZ;  // guess
    std::uint8_t pad74[0x4];
    float chainDetectRadius;        // charrootdyn_getChainStatus squares it for the cloth-chain search  // guess
    std::int32_t collisionSphereX;  // guess
    std::int32_t collisionSphereY;  // guess
    std::int32_t collisionSphereZ;  // guess
    std::uint8_t pad88[0x14];
    std::uint32_t vColProbeFlags;  // guess
    float collFilterDownMoveDegree;  // guess
    float collFilterNormalYDegree;   // guess
    float collFilterFacingDegree;    // guess
    std::uint8_t padAC[0x18];
    float edgeStabDistance;  // the edge-stab reach charrootdyn_edgepointstab takes as f12/f13  // guess
    std::uint8_t padC8[0x24];
    std::uint32_t defaultControlModeRef;  // guess
    std::uint8_t padF0[0x3C];
    std::uint32_t viewIntervalRef;          // ViewIntervalClip resolves it and returns -1 when it is empty  // guess
    std::uint32_t expressionDataPointsRef;  // guess
    std::uint32_t gazeAddChannelDefs;   // guess
    float motionBlendOutFrames;         // guess
    std::uint32_t workModuleDefs[4];    // guess
    std::uint8_t pad14C[0x8];
    std::int32_t motShiftCallBackMaxEntry;  // guess
    std::uint32_t judgeVolumeResource;      // guess
};
static_assert(offsetof(CharacterClassDef, placeCharacterType) == 0x0A);
static_assert(offsetof(CharacterClassDef, skinReflectionRef) == 0x10);
static_assert(offsetof(CharacterClassDef, charFlags) == 0x38);
static_assert(offsetof(CharacterClassDef, animeTableDistance) == 0x3C);
static_assert(offsetof(CharacterClassDef, speedRate) == 0x44);
static_assert(offsetof(CharacterClassDef, collisionFlags) == 0x50);
static_assert(offsetof(CharacterClassDef, expressionInterpWeight) == 0x64);
static_assert(offsetof(CharacterClassDef, regularColFinderPosX) == 0x68);
static_assert(offsetof(CharacterClassDef, edgeStabDistance) == 0xC4);
static_assert(offsetof(CharacterClassDef, regularColFinderPosY) == 0x6C);
static_assert(offsetof(CharacterClassDef, regularColFinderPosZ) == 0x70);
static_assert(offsetof(CharacterClassDef, chainDetectRadius) == 0x78);
static_assert(offsetof(CharacterClassDef, collisionSphereX) == 0x7C);
static_assert(offsetof(CharacterClassDef, collisionSphereY) == 0x80);
static_assert(offsetof(CharacterClassDef, collisionSphereZ) == 0x84);
static_assert(offsetof(CharacterClassDef, collFilterDownMoveDegree) == 0xA0);
static_assert(offsetof(CharacterClassDef, collFilterNormalYDegree) == 0xA4);
static_assert(offsetof(CharacterClassDef, collFilterFacingDegree) == 0xA8);
static_assert(offsetof(CharacterClassDef, defaultControlModeRef) == 0xEC);
static_assert(offsetof(CharacterClassDef, viewIntervalRef) == 0x12C);
static_assert(offsetof(CharacterClassDef, vColProbeFlags) == 0x9C);
static_assert(offsetof(CharacterClassDef, expressionDataPointsRef) == 0x130);
static_assert(offsetof(CharacterClassDef, gazeAddChannelDefs) == 0x134);
static_assert(offsetof(CharacterClassDef, motionBlendOutFrames) == 0x138);
static_assert(offsetof(CharacterClassDef, workModuleDefs) == 0x13C);
static_assert(offsetof(CharacterClassDef, motShiftCallBackMaxEntry) == 0x154);
static_assert(offsetof(CharacterClassDef, judgeVolumeResource) == 0x158);

// The _ScriptCharObjDef sheet record (objtype_script_char, 0x168) initScriptCharObj and initScriptLwsorientObj read;
// the floats are the words both inits hand to CharacterObjDef's float fields.
struct ScriptCharObjDef {
    std::uint32_t name;  // guess
    std::uint32_t objKind;        // CreateScriptAnimationObj's kindGroupTable index; 5 joins no group  // guess
    std::uint32_t characterType;  // guess
    std::uint32_t charClassRef;   // guess
    std::uint8_t pad10[0x4];
    std::uint32_t modelRef;        // guess
    std::uint32_t clothModelRef;   // guess
    std::uint32_t shadowModelRef;  // guess
    std::uint32_t collisionRef;    // guess
    std::uint32_t collisionObjRefs;  // guess
    std::uint8_t pad28[0x18];
    std::uint32_t averageAdditionMotions;   // guess
    float motionSpeedScale;                 // guess
    std::uint32_t additionMotionCount;      // guess
    std::uint32_t collisionFinderCapacity;  // guess
    std::uint8_t pad50[0x4];
    float slopeLimitDegree;  // guess
    std::uint32_t scriptKeyEnableFlag;  // guess
    float turnSpeedScale;               // guess
    float turnSpeedInterpTime;  // guess
    std::uint8_t pad64[0x10];
    float collisionRadius;  // guess
    std::uint8_t pad78[0x10];
    float collisionSphereRadius;  // guess
    float rootHeight;             // guess
    float landingProbeOffsetY;    // guess
    float groundProbeDepth;  // guess
    float vColProbeHeight;   // guess
    std::uint8_t pad9C[0x10];
    float unused_AC;          // copied to CharacterObjDef::unused_BC only
    std::uint32_t unused_B0;  // file data, never read (CharacterObjDef::unused_114 holds its address)
    float airDragTime;  // guess
    float windMoveScale;  // guess
    float windScale;  // guess
    float fitSlopeLimit;  // guess
    std::uint8_t padC4[0x8];
    float climbWallSearchDistance;            // guess
    std::uint32_t defaultParentFitParamsRef;  // guess
    std::uint32_t baseNode;  // guess
    std::uint32_t syncMotionListRef;  // guess
    std::uint32_t initialMotionRef;  // guess
    std::uint8_t padE0[0x4];
    std::uint32_t defaultControlModeRef;  // guess
    std::uint32_t defaultMotionRef;       // guess
    std::uint8_t padEC[0x4];
    std::uint32_t crossfadeMotionListRef;  // guess
    std::uint32_t subAnimationListRef;  // guess
    std::uint32_t motionShiftListRef;   // guess
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint32_t charaDefRef;        // guess
    std::uint32_t parentFunc;         // copied to LayoutObjCreateParam::parentFunc  // guess
    std::uint32_t lookAtSkeletonRef;      // guess
    std::uint32_t cameraPlaceSegmentRef;  // guess
    std::uint32_t obstacleAvoidParamRef;  // guess
    std::uint32_t subjectiveCameraParamRef;  // guess
    std::uint8_t pad11C[0x8];
    std::uint32_t scriptEditWorkDef;  // guess
    std::uint32_t groupSheetRecRef;   // guess
    std::uint8_t pad12C[0x20];
    std::uint32_t moveCtrlParamRef;  // guess
    std::uint32_t scriptDataRef;     // guess
    std::uint8_t pad154[0x8];
    std::uint32_t objectCallback;  // guess
    std::uint8_t pad160[0x8];
};
static_assert(offsetof(ScriptCharObjDef, name) == 0x0);
static_assert(offsetof(ScriptCharObjDef, objKind) == 0x4);
static_assert(offsetof(ScriptCharObjDef, characterType) == 0x8);
static_assert(offsetof(ScriptCharObjDef, charClassRef) == 0xC);
static_assert(offsetof(ScriptCharObjDef, modelRef) == 0x14);
static_assert(offsetof(ScriptCharObjDef, clothModelRef) == 0x18);
static_assert(offsetof(ScriptCharObjDef, shadowModelRef) == 0x1C);
static_assert(offsetof(ScriptCharObjDef, collisionRef) == 0x20);
static_assert(offsetof(ScriptCharObjDef, collisionObjRefs) == 0x24);
static_assert(offsetof(ScriptCharObjDef, averageAdditionMotions) == 0x40);
static_assert(offsetof(ScriptCharObjDef, motionSpeedScale) == 0x44);
static_assert(offsetof(ScriptCharObjDef, additionMotionCount) == 0x48);
static_assert(offsetof(ScriptCharObjDef, collisionFinderCapacity) == 0x4C);
static_assert(offsetof(ScriptCharObjDef, slopeLimitDegree) == 0x54);
static_assert(offsetof(ScriptCharObjDef, scriptKeyEnableFlag) == 0x58);
static_assert(offsetof(ScriptCharObjDef, turnSpeedScale) == 0x5C);
static_assert(offsetof(ScriptCharObjDef, turnSpeedInterpTime) == 0x60);
static_assert(offsetof(ScriptCharObjDef, collisionRadius) == 0x74);
static_assert(offsetof(ScriptCharObjDef, collisionSphereRadius) == 0x88);
static_assert(offsetof(ScriptCharObjDef, rootHeight) == 0x8C);
static_assert(offsetof(ScriptCharObjDef, landingProbeOffsetY) == 0x90);
static_assert(offsetof(ScriptCharObjDef, groundProbeDepth) == 0x94);
static_assert(offsetof(ScriptCharObjDef, vColProbeHeight) == 0x98);
static_assert(offsetof(ScriptCharObjDef, unused_AC) == 0xAC);
static_assert(offsetof(ScriptCharObjDef, unused_B0) == 0xB0);
static_assert(offsetof(ScriptCharObjDef, airDragTime) == 0xB4);
static_assert(offsetof(ScriptCharObjDef, windMoveScale) == 0xB8);
static_assert(offsetof(ScriptCharObjDef, windScale) == 0xBC);
static_assert(offsetof(ScriptCharObjDef, fitSlopeLimit) == 0xC0);
static_assert(offsetof(ScriptCharObjDef, climbWallSearchDistance) == 0xCC);
static_assert(offsetof(ScriptCharObjDef, defaultParentFitParamsRef) == 0xD0);
static_assert(offsetof(ScriptCharObjDef, baseNode) == 0xD4);
static_assert(offsetof(ScriptCharObjDef, syncMotionListRef) == 0xD8);
static_assert(offsetof(ScriptCharObjDef, initialMotionRef) == 0xDC);
static_assert(offsetof(ScriptCharObjDef, defaultControlModeRef) == 0xE4);
static_assert(offsetof(ScriptCharObjDef, defaultMotionRef) == 0xE8);
static_assert(offsetof(ScriptCharObjDef, crossfadeMotionListRef) == 0xF0);
static_assert(offsetof(ScriptCharObjDef, subAnimationListRef) == 0xF4);
static_assert(offsetof(ScriptCharObjDef, motionShiftListRef) == 0xF8);
static_assert(offsetof(ScriptCharObjDef, scriptThreadEntry) == 0xFC);
static_assert(offsetof(ScriptCharObjDef, scriptStackSize) == 0x100);
static_assert(offsetof(ScriptCharObjDef, charaDefRef) == 0x104);
static_assert(offsetof(ScriptCharObjDef, parentFunc) == 0x108);
static_assert(offsetof(ScriptCharObjDef, lookAtSkeletonRef) == 0x10C);
static_assert(offsetof(ScriptCharObjDef, cameraPlaceSegmentRef) == 0x110);
static_assert(offsetof(ScriptCharObjDef, obstacleAvoidParamRef) == 0x114);
static_assert(offsetof(ScriptCharObjDef, subjectiveCameraParamRef) == 0x118);
static_assert(offsetof(ScriptCharObjDef, scriptEditWorkDef) == 0x124);
static_assert(offsetof(ScriptCharObjDef, groupSheetRecRef) == 0x128);
static_assert(offsetof(ScriptCharObjDef, moveCtrlParamRef) == 0x14C);
static_assert(offsetof(ScriptCharObjDef, scriptDataRef) == 0x150);
static_assert(offsetof(ScriptCharObjDef, objectCallback) == 0x15C);
static_assert(sizeof(ScriptCharObjDef) == 0x168);

// Kind 9: the block initScriptCharObj builds for CreateScriptCharObj, not the _ScriptCharObjDef sheet record. No size.
struct ScriptCharObjCreateParam {  // guess
    CharacterObjDef chara;
    ScriptObjDef script;
    std::int32_t cameraTargetLookAtNodeId;
    std::int32_t subjectiveCameraLwsAnimationParam;
    std::int32_t objectCallback;  // guess
};
static_assert(offsetof(ScriptCharObjCreateParam, chara) == 0x0);
static_assert(offsetof(ScriptCharObjCreateParam, script) == 0x11C);
static_assert(offsetof(ScriptCharObjCreateParam, cameraTargetLookAtNodeId) == 0x140);
static_assert(offsetof(ScriptCharObjCreateParam, subjectiveCameraLwsAnimationParam) == 0x144);
static_assert(offsetof(ScriptCharObjCreateParam, objectCallback) == 0x148);

// Kind 0x16. initScriptLwsorientObj builds one on its stack and copies 0x158 bytes to CreateScriptLwsOri's argument.
struct LwsOrientDef {
    CharacterObjDef chara;
    std::int32_t lwsDef;      // guess
    std::int32_t objGroup;    // guess
    std::int32_t childGroup;  // guess
    std::int32_t nodeCount;   // guess
    float unused_12C;         // copied only to ScriptLwsOrientDefinfo::unused_defFloat12C
    std::int32_t hasOptionNode;  // guess
    ScriptObjDef script;
};
static_assert(offsetof(LwsOrientDef, chara) == 0x0);
static_assert(offsetof(LwsOrientDef, lwsDef) == 0x11C);
static_assert(offsetof(LwsOrientDef, objGroup) == 0x120);
static_assert(offsetof(LwsOrientDef, childGroup) == 0x124);
static_assert(offsetof(LwsOrientDef, nodeCount) == 0x128);
static_assert(offsetof(LwsOrientDef, unused_12C) == 0x12C);
static_assert(offsetof(LwsOrientDef, hasOptionNode) == 0x130);
static_assert(offsetof(LwsOrientDef, script) == 0x134);
static_assert(sizeof(LwsOrientDef) == 0x158);

// The layoutDef block initLayoutObj and the script object inits read (their a3). +0x18 is read as a float.
struct LayoutObjInitDef {
    std::uint32_t basePosPtr;    // guess
    std::uint32_t offsetPosPtr;  // guess
    std::uint32_t quatPtr;       // guess
    std::uint32_t scalePtr;      // guess
    std::uint32_t useCameraTarget;    // guess
    std::uint32_t focusSkeleton;      // guess
    std::uint32_t cameraEyeDistance;  // guess
    std::uint32_t unused_1C;          // written, never read
    std::uint32_t geometryPointer;  // guess
    std::uint32_t ownerObj;         // guess
    std::uint32_t saveGeoFunc;      // guess
    std::uint32_t useGeoDynamics;   // guess
    std::uint32_t initialMotionStartTime;  // guess
    std::uint32_t matrixFlags;  // guess
};
static_assert(offsetof(LayoutObjInitDef, basePosPtr) == 0x0);
static_assert(offsetof(LayoutObjInitDef, offsetPosPtr) == 0x4);
static_assert(offsetof(LayoutObjInitDef, quatPtr) == 0x8);
static_assert(offsetof(LayoutObjInitDef, scalePtr) == 0xC);
static_assert(offsetof(LayoutObjInitDef, useCameraTarget) == 0x10);
static_assert(offsetof(LayoutObjInitDef, focusSkeleton) == 0x14);
static_assert(offsetof(LayoutObjInitDef, cameraEyeDistance) == 0x18);
static_assert(offsetof(LayoutObjInitDef, unused_1C) == 0x1C);
static_assert(offsetof(LayoutObjInitDef, geometryPointer) == 0x20);
static_assert(offsetof(LayoutObjInitDef, ownerObj) == 0x24);
static_assert(offsetof(LayoutObjInitDef, saveGeoFunc) == 0x28);
static_assert(offsetof(LayoutObjInitDef, useGeoDynamics) == 0x2C);
static_assert(offsetof(LayoutObjInitDef, initialMotionStartTime) == 0x30);
static_assert(offsetof(LayoutObjInitDef, matrixFlags) == 0x34);

// The block setLayoutClassInitParam and buildLayoutObjInitRec build and hand to the Create*LayoutObj routines. buildLayoutObjInitRec copies
// 0xA4 bytes; setLayoutClassInitParam copies only the first 0x7C. It has ScriptLayoutObjCreateParam's layout: LayoutObjCreateParam, then
// ScriptObjDef at +0x7C, which is where the field names come from.
struct LayoutObjInitRec {          // guess
    std::uint32_t name;            // guess
    std::uint32_t nodeCount;       // guess
    std::uint32_t model;           // guess
    std::uint32_t clothModel;      // guess
    std::uint32_t shadowModel;     // guess
    std::uint32_t collisionEntry;  // guess
    std::uint8_t pad18[0x8];
    std::uint32_t groupSheetRec;    // guess
    std::uint32_t geometryPointer;  // guess
    std::uint32_t basePosPtr;       // guess
    std::uint32_t offsetPosPtr;     // guess
    std::uint32_t quatPtr;          // guess
    std::uint32_t scalePtr;         // guess
    std::uint32_t useGeoDynamics;   // guess
    std::uint32_t matrixFlags;  // guess
    std::uint32_t useCameraTarget;  // guess
    std::uint8_t pad44[0x8];
    std::uint32_t focusSkeleton;      // guess
    std::uint32_t cameraEyeDistance;  // guess
    std::uint32_t ownerObj;  // guess
    std::uint8_t pad58[0x8];
    std::uint32_t dispFunc;  // guess
    std::uint8_t pad64[0x4];
    std::uint32_t clipFunc;       // guess
    std::uint32_t calcLightFunc;  // guess
    std::uint32_t parentFunc;     // the LayoutObjCreateParam::parentFunc slot  // guess
    std::uint32_t saveGeoFunc;  // guess
    std::uint8_t pad78[0x4];
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptArgument;     // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint32_t scriptPriority;     // guess
    std::uint32_t scriptParentObj;    // guess
    std::uint32_t scriptKeepAfterThreadEnd;  // guess
    std::uint8_t pad94[0xC];
    std::uint32_t paramRef;  // guess
};
static_assert(offsetof(LayoutObjInitRec, name) == 0x0);
static_assert(offsetof(LayoutObjInitRec, nodeCount) == 0x4);
static_assert(offsetof(LayoutObjInitRec, model) == 0x8);
static_assert(offsetof(LayoutObjInitRec, clothModel) == 0xC);
static_assert(offsetof(LayoutObjInitRec, shadowModel) == 0x10);
static_assert(offsetof(LayoutObjInitRec, collisionEntry) == 0x14);
static_assert(offsetof(LayoutObjInitRec, groupSheetRec) == 0x20);
static_assert(offsetof(LayoutObjInitRec, geometryPointer) == 0x24);
static_assert(offsetof(LayoutObjInitRec, basePosPtr) == 0x28);
static_assert(offsetof(LayoutObjInitRec, offsetPosPtr) == 0x2C);
static_assert(offsetof(LayoutObjInitRec, quatPtr) == 0x30);
static_assert(offsetof(LayoutObjInitRec, scalePtr) == 0x34);
static_assert(offsetof(LayoutObjInitRec, useGeoDynamics) == 0x38);
static_assert(offsetof(LayoutObjInitRec, matrixFlags) == 0x3C);
static_assert(offsetof(LayoutObjInitRec, useCameraTarget) == 0x40);
static_assert(offsetof(LayoutObjInitRec, focusSkeleton) == 0x4C);
static_assert(offsetof(LayoutObjInitRec, cameraEyeDistance) == 0x50);
static_assert(offsetof(LayoutObjInitRec, ownerObj) == 0x54);
static_assert(offsetof(LayoutObjInitRec, dispFunc) == 0x60);
static_assert(offsetof(LayoutObjInitRec, clipFunc) == 0x68);
static_assert(offsetof(LayoutObjInitRec, calcLightFunc) == 0x6C);
static_assert(offsetof(LayoutObjInitRec, parentFunc) == 0x70);
static_assert(offsetof(LayoutObjInitRec, saveGeoFunc) == 0x74);
static_assert(offsetof(LayoutObjInitRec, scriptThreadEntry) == 0x7C);
static_assert(offsetof(LayoutObjInitRec, scriptArgument) == 0x80);
static_assert(offsetof(LayoutObjInitRec, scriptStackSize) == 0x84);
static_assert(offsetof(LayoutObjInitRec, scriptPriority) == 0x88);
static_assert(offsetof(LayoutObjInitRec, scriptParentObj) == 0x8C);
static_assert(offsetof(LayoutObjInitRec, scriptKeepAfterThreadEnd) == 0x90);
static_assert(offsetof(LayoutObjInitRec, paramRef) == 0xA0);
static_assert(sizeof(LayoutObjInitRec) == 0xA4);

}  // namespace manager
