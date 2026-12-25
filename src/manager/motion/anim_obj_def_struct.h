#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// An _AnimObjDef record of a loaded motion resource, found through its XFF tag (section base +0x10 plus the index
// times the stride at *(base+8)+0xC, so no fixed size). +0 goes to iosJumpRecoverPoint when +0xC is still zero.
struct AnimObjDef {
    std::uint32_t name;       // guess
    std::uint32_t unused_04;  // zero in all 4483 disc records, never read
    std::uint32_t
        resourceObj;          // zero on disc; initAnimationObjResource returns it, its +0x20 is the resource  // guess
    std::uint32_t moduleObj;  // guess
};
static_assert(offsetof(AnimObjDef, name) == 0x00);
static_assert(offsetof(AnimObjDef, unused_04) == 0x04);
static_assert(offsetof(AnimObjDef, resourceObj) == 0x08);
static_assert(offsetof(AnimObjDef, moduleObj) == 0x0C);

// The object at AnimObjDef::moduleObj; retail GetAnimObjResource loads +0x20 from it. Only that member is known.
struct AnimObjModule {  // guess
    std::uint8_t pad00[0x20];
    std::uint32_t resource;  // guess
};
static_assert(offsetof(AnimObjModule, resource) == 0x20);

// One entry of AnimObjResource::nodeRecs (also the def of the fog/light layout commands), 12 bytes (`nodeIdx * 0xc`): +0 picks the case of GetObjectAnimationFloatFrame's
// jump table, +8 is the address of that case's data.
struct AnimObjResourceNode {  // guess
    std::uint32_t nodeType;   // guess
    std::uint32_t name;       // the fog/light layout commands read it  // guess
    std::uint32_t nodeData;   // guess
};
static_assert(offsetof(AnimObjResourceNode, nodeType) == 0x0);
static_assert(offsetof(AnimObjResourceNode, name) == 0x4);
static_assert(offsetof(AnimObjResourceNode, nodeData) == 0x8);
static_assert(sizeof(AnimObjResourceNode) == 0xC);
// AnimObjResourceNode::nodeType of an option node: interpCntrl and loadCdFiles set hasOptionNode on it.
inline constexpr std::uint32_t kAnimObjNodeOption = 0xE;

// The data AnimObjResourceNode::nodeData addresses. The formats differ per track type (AnimObjResourceNode::nodeType); the header
// bytes are read per type, +0x03 by every type that reads it.
struct AnimObjResourceNodeData {  // guess
    union {
        struct {
            std::uint8_t pad00[0x2];
            std::uint8_t translateFormat;  // lerpAnimPositionFromKeyframeDesc's format of translateKeys  // guess
            std::uint8_t trackFlags;       // guess
        };
        struct {
            std::uint8_t sizeFormat;       // guess
            std::uint8_t translateFormat;  // guess
        } damage;                          // track 3; guess
        union {
            std::uint32_t formats;     // translate format in bits 4..11  // guess
            std::uint8_t eventFormat;  // guess
        } effectSe;                    // track 12; guess
        struct {
            std::uint8_t pad00;
            std::uint8_t quatFormat;       // guess
            std::uint8_t translateFormat;  // guess
        } maskedPose;                      // tracks 36, 37; guess
    };
    std::uint32_t translateKeys;  // guess
    std::uint32_t rotateKeys;     // guess
    std::uint8_t pad0C[0x4];
    std::uint32_t dissolveKeys;  // guess
    float boxExtent[3];          // track 48  // guess
};
static_assert(offsetof(AnimObjResourceNodeData, translateFormat) == 0x02);
static_assert(offsetof(AnimObjResourceNodeData, trackFlags) == 0x03);
static_assert(offsetof(AnimObjResourceNodeData, damage.sizeFormat) == 0x00);
static_assert(offsetof(AnimObjResourceNodeData, damage.translateFormat) == 0x01);
static_assert(offsetof(AnimObjResourceNodeData, effectSe.formats) == 0x00);
static_assert(offsetof(AnimObjResourceNodeData, effectSe.eventFormat) == 0x00);
static_assert(offsetof(AnimObjResourceNodeData, maskedPose.quatFormat) == 0x01);
static_assert(offsetof(AnimObjResourceNodeData, maskedPose.translateFormat) == 0x02);
static_assert(offsetof(AnimObjResourceNodeData, translateKeys) == 0x04);
static_assert(offsetof(AnimObjResourceNodeData, rotateKeys) == 0x08);
static_assert(offsetof(AnimObjResourceNodeData, dissolveKeys) == 0x10);
static_assert(offsetof(AnimObjResourceNodeData, boxExtent) == 0x14);

// The translate keys of format 2 (lerpAnimPositionFromKeyframeDesc, interpAnimVec3): an int16 triple per frame,
// each component times its scale and 2^-15, plus its offset.
struct AnimVec3PackedKeys {   // guess
    float offsetScale[3][2];  // {offset, scale} for x, y, z  // guess
    std::uint32_t frames;     // int16 x, y, z per frame  // guess
};
static_assert(offsetof(AnimVec3PackedKeys, offsetScale) == 0x00);
static_assert(offsetof(AnimVec3PackedKeys, frames) == 0x18);
static_assert(sizeof(AnimVec3PackedKeys) == 0x1C);

// The class GetAnimationDefClass returns: the object's +0x1C for kind 0x12 (GetAnimationDefClass). Offset names.
struct AnimationDefClass {
    std::uint32_t elementCount;       // guess
    std::int16_t playMode;            // guess
    std::int16_t altPlayMode;         // guess
    std::int32_t startFrameCount;     // guess
    std::uint32_t startFrames;        // guess
    std::uint32_t defaultStartFrame;  // guess
    std::uint32_t motionDef;          // guess
    std::uint32_t elements;           // guess
};
static_assert(offsetof(AnimationDefClass, elementCount) == 0x00);
static_assert(offsetof(AnimationDefClass, playMode) == 0x04);
static_assert(offsetof(AnimationDefClass, altPlayMode) == 0x06);
static_assert(offsetof(AnimationDefClass, startFrameCount) == 0x08);
static_assert(offsetof(AnimationDefClass, startFrames) == 0x0C);
static_assert(offsetof(AnimationDefClass, defaultStartFrame) == 0x10);
static_assert(offsetof(AnimationDefClass, motionDef) == 0x14);
static_assert(offsetof(AnimationDefClass, elements) == 0x18);

// Kind 0x12: CreateAnimationDefObj makes 0x38 bytes; GetAnimationDefClass returns +0x1C.
struct AnimationDefObj {
    ::kernel::IsysObj header;
    AnimationDefClass animationDef1C;
};
static_assert(offsetof(AnimationDefObj, header) == 0x0);
static_assert(offsetof(AnimationDefObj, animationDef1C) == 0x1C);

// One entry of AnimationDefClass::elements, 12 bytes: +0 is the kind, +4 its parameter, +8 the infinite-part flag
// every kind reads; the bytes after it are read per kind.
struct AnimationDefElement {  // guess
    std::int32_t trackType;   // guess
    std::int32_t param;       // guess
    union {
        struct {
            std::int8_t infinitePart;  // guess
            std::uint8_t byte09;
            std::uint16_t half0A;
        };
        std::uint32_t effectParticleChild;  // track 11: bit 16 set = emit from child (word >> 17)  // guess
        struct {
            std::uint8_t pad00[0x2];
            std::int8_t noDirectRay;  // guess
        } placeOnSurface;             // track 29; guess
    };
};
static_assert(offsetof(AnimationDefElement, trackType) == 0x0);
static_assert(offsetof(AnimationDefElement, param) == 0x4);
static_assert(offsetof(AnimationDefElement, infinitePart) == 0x8);
static_assert(offsetof(AnimationDefElement, byte09) == 0x9);
static_assert(offsetof(AnimationDefElement, half0A) == 0xA);
static_assert(offsetof(AnimationDefElement, effectParticleChild) == 0x8);
static_assert(offsetof(AnimationDefElement, placeOnSurface.noDirectRay) == 0xA);
static_assert(sizeof(AnimationDefElement) == 0xC);
// AnimationDefElement::param of a sub-object track: negative is an lws-orient parent ("scranim_lwsori_parent"), bit 30
// a script-layout parent ("scranim_sclay_parent"), otherwise a plain "scranim_subobj"; the low 30 bits are its def.
inline constexpr std::uint32_t kAnimDefSubobjLwsOriParent = 0x80000000u;
inline constexpr std::int32_t kAnimDefSubobjSclayParent = 0x40000000;
inline constexpr std::int32_t kAnimDefSubobjDefMask = 0x3fffffff;
// AnimationDefElement::effectParticleChild bit 16: emit from the entry object the bits above it index.
inline constexpr std::uint32_t kAnimDefEffectFromChild = 0x10000u;
inline constexpr int kAnimDefEffectChildShift = 17;

// One entry of ScriptAnimationClass::entryObjs: +0 the child object, +4 its light or collision object. Stride 8.
struct ScriptAnimationChildEntry {  // guess
    std::int32_t childObj;          // guess
    std::uint32_t partObj;          // guess
};
static_assert(offsetof(ScriptAnimationChildEntry, childObj) == 0x0);
static_assert(offsetof(ScriptAnimationChildEntry, partObj) == 0x4);
static_assert(sizeof(ScriptAnimationChildEntry) == 0x8);

// The _ScriptAnimationObjDef sheet record (initAnimDefSegOneElement's argument). +0xC, +0x10 and +0x60 are packed
// back-references taken by address; +0x14 holds the live-object cap (bits 0-3) and count (bits 4-7), the
// motion-sync-to-carrier flag (bit 8, exec_motion_sync_anim) and the carrier-geometry flag (bit 13); +0x6C caches the
// created object. initAnimDefSeg and deleteAnimDefSeg step by 0x74. It is also AnimationDefClass::motionDef
// (buildAnimBindingTable). +0x64 and +0x68 are fn slots: PlayScriptAnimationSequence calls +0x64 in mode 3,
// execMotionSyncAnimInternal calls +0x68 when a mode-3 play ends.
struct ScriptAnimationObjDef {
    std::uint8_t pad00[0x4];
    std::uint32_t animObjDefRef;  // an AnimObjDef: initAnimationObjResource's handle  // guess
    std::uint8_t pad08[0x4];
    std::uint32_t eventTableRef;   // guess
    std::uint32_t judgeVolumeRef;  // guess
    union {
        std::uint32_t segFlags;  // guess
        struct {
            std::uint16_t segFlagsLo;
            std::uint16_t segFlagsHi;  // scriptAnimation reads bit 0 of it alone (lhu +0x16)  // guess
        };
    };
    std::uint32_t
        startFrameGroupRef;  // buildAnimBindingTable: AnimationDefClass startFrameCount/startFrames/defaultStartFrame  // guess
    union {
        std::int32_t
            lwsLeaveType;  // resolveLinkedObjGeometry: _SCRStartLWS's mode and GetAnimationDefObjLeaveType's argument  // guess
        std::uint16_t
            playMode;  // buildAnimBindingTable copies the low half (lhu) to AnimationDefClass::playMode  // guess
    };
    std::uint16_t altPlayMode;  // buildAnimBindingTable copies it (lhu) to AnimationDefClass::altPlayMode  // guess
    std::uint8_t pad22[0x2];
    std::uint32_t lwsTriggerRef;               // the kAnimTrackLwsTrigger binding  // guess
    std::uint32_t layoutObjDefGroupRef;        // SearchLayoutObjDefByName  // guess
    std::uint32_t scriptLayoutObjDefGroupRef;  // SearchScriptLayoutObjDefByName  // guess
    std::uint32_t lwsOrientObjDefGroupRef;     // SearchLwsOrientObjDefByName  // guess
    std::uint8_t pad34[0x4];
    std::uint32_t particleEffectGroupRef;           // get_particle_effect_id_by_name  // guess
    std::uint32_t damageDefGroupRef;                // GetDamageDefByName  // guess
    std::uint32_t windEffectGroupRef;               // get_wind_effect_data  // guess
    std::uint32_t cameraLwsAnimationGroupRef;       // get_camera_lws_animation_parameter_by_name  // guess
    std::uint32_t cameraRegionGroupRef;             // get_camera_region_resource_id_by_name  // guess
    std::uint32_t animationEffectGroupRef;          // GetAnimationEffectDefByName, tracks 0x1E/0x1F  // guess
    std::uint32_t waterOnlyEffectGroupRef;          // GetCollisionDetectEffectWaterOnlyDefByName  // guess
    std::uint32_t attributeRelationEffectGroupRef;  // GetAttributeRelationEffectDefByName  // guess
    std::uint32_t seEffectGroupRef;                 // GetAnimationEffectDefByName, kAnimTrackEffectSe  // guess
    std::uint32_t judgeVolumeGroupRef;              // SearchJudgeVolumeByName  // guess
    std::uint32_t effectRef;                        // guess
    std::int32_t sequenceStartFunc;                 // guess
    std::int32_t sequenceEndFunc;                   // guess
    std::int32_t animDefObj;                        // guess
    std::uint32_t threadEntry;  // loadObj's initScriptAnimationObj entry, st_playObjAnim when 0  // guess
};
static_assert(offsetof(ScriptAnimationObjDef, animObjDefRef) == 0x04);
static_assert(offsetof(ScriptAnimationObjDef, eventTableRef) == 0x0C);
static_assert(offsetof(ScriptAnimationObjDef, judgeVolumeRef) == 0x10);
static_assert(offsetof(ScriptAnimationObjDef, segFlags) == 0x14);
static_assert(offsetof(ScriptAnimationObjDef, startFrameGroupRef) == 0x18);
static_assert(offsetof(ScriptAnimationObjDef, lwsLeaveType) == 0x1C);
static_assert(offsetof(ScriptAnimationObjDef, playMode) == 0x1C);
static_assert(offsetof(ScriptAnimationObjDef, altPlayMode) == 0x20);
static_assert(offsetof(ScriptAnimationObjDef, segFlagsLo) == 0x14);
static_assert(offsetof(ScriptAnimationObjDef, segFlagsHi) == 0x16);
static_assert(offsetof(ScriptAnimationObjDef, lwsTriggerRef) == 0x24);
static_assert(offsetof(ScriptAnimationObjDef, layoutObjDefGroupRef) == 0x28);
static_assert(offsetof(ScriptAnimationObjDef, scriptLayoutObjDefGroupRef) == 0x2C);
static_assert(offsetof(ScriptAnimationObjDef, lwsOrientObjDefGroupRef) == 0x30);
static_assert(offsetof(ScriptAnimationObjDef, particleEffectGroupRef) == 0x38);
static_assert(offsetof(ScriptAnimationObjDef, damageDefGroupRef) == 0x3C);
static_assert(offsetof(ScriptAnimationObjDef, windEffectGroupRef) == 0x40);
static_assert(offsetof(ScriptAnimationObjDef, cameraLwsAnimationGroupRef) == 0x44);
static_assert(offsetof(ScriptAnimationObjDef, cameraRegionGroupRef) == 0x48);
static_assert(offsetof(ScriptAnimationObjDef, animationEffectGroupRef) == 0x4C);
static_assert(offsetof(ScriptAnimationObjDef, waterOnlyEffectGroupRef) == 0x50);
static_assert(offsetof(ScriptAnimationObjDef, attributeRelationEffectGroupRef) == 0x54);
static_assert(offsetof(ScriptAnimationObjDef, seEffectGroupRef) == 0x58);
static_assert(offsetof(ScriptAnimationObjDef, judgeVolumeGroupRef) == 0x5C);
static_assert(offsetof(ScriptAnimationObjDef, effectRef) == 0x60);
static_assert(offsetof(ScriptAnimationObjDef, sequenceStartFunc) == 0x64);
static_assert(offsetof(ScriptAnimationObjDef, sequenceEndFunc) == 0x68);
static_assert(offsetof(ScriptAnimationObjDef, animDefObj) == 0x6C);
static_assert(offsetof(ScriptAnimationObjDef, threadEntry) == 0x70);

// ScriptAnimationObjDef::segFlags: bits 0..3 cap the def's live objects (0 for no cap), bits 4..7 count them;
// createScriptAnimationObj raises the count, deleteScriptSegObj lowers it.
inline constexpr std::uint32_t kScriptAnimDefCapMask = 0xFu;
inline constexpr int kScriptAnimDefLiveShift = 4;
inline constexpr std::uint32_t kScriptAnimDefLiveMask = 0xFu;
static_assert(sizeof(ScriptAnimationObjDef) == 0x74);

// What GetAnimObjResource returns: the word at +0x20 of the object at AnimObjDef::moduleObj.
struct AnimObjResource {
    std::int16_t version;  // guess
    std::uint16_t flags;   // guess
    union {
        std::uint32_t stretchRatioBits;  // bits 20-31: the motion stretch ratio in 1/4096 (0 = 1.0)  // guess
        struct {
            std::int16_t frameCount;      // guess
            std::uint16_t rootPosFormat;  // version 6+: low 4 bits, extractMotionPositionVec3's key format  // guess
        };
    };
    std::uint32_t nodeTypes;       // one type byte per node (the samplers' decoder selector), or 0  // guess
    std::uint32_t rootPosData;     // guess
    std::uint32_t nodeRecs;        // guess
    std::int32_t nodeCount;        // guess
    std::int32_t optionNodeCount;  // guess
    std::uint32_t optionNodeData;  // 16-byte key tracks, one per optionNodeIds entry  // guess
    std::int32_t rootDirFormat;    // an AnimQuatKeyFormat  // guess
    std::uint32_t rootDirData;     // guess
    std::uint32_t optionNodeIds;   // one node id byte per option node  // guess
    union {
        std::uint32_t colSphereFormats;  // guess
        struct {
            std::uint8_t colSphereRadiusFormat;  // unpackPositionData's format  // guess
            std::uint8_t pad2D;
            std::uint8_t colSphereCenterFormat;  // 0 constant, 2 int16 scaled, else float per frame  // guess
            std::uint8_t pad2F;
        };
    };
    std::uint32_t colSphereCenter;  // guess
    std::uint32_t colSphereRadius;  // guess
    std::uint32_t gazeDirType;      // guess
    std::uint32_t gazeDirData;      // guess
    std::uint32_t dissolveKeys;     // version 10+: one byte per frame, GetDissolveAnimation  // guess
    std::uint32_t morphWeights;     // guess
};
static_assert(offsetof(AnimObjResource, version) == 0x00);
static_assert(offsetof(AnimObjResource, flags) == 0x02);
static_assert(offsetof(AnimObjResource, stretchRatioBits) == 0x04);
static_assert(offsetof(AnimObjResource, optionNodeCount) == 0x18);
static_assert(offsetof(AnimObjResource, optionNodeData) == 0x1C);
static_assert(offsetof(AnimObjResource, rootDirFormat) == 0x20);
static_assert(offsetof(AnimObjResource, rootDirData) == 0x24);
static_assert(offsetof(AnimObjResource, optionNodeIds) == 0x28);
static_assert(offsetof(AnimObjResource, colSphereFormats) == 0x2C);
static_assert(offsetof(AnimObjResource, colSphereRadiusFormat) == 0x2C);
static_assert(offsetof(AnimObjResource, colSphereCenterFormat) == 0x2E);
static_assert(offsetof(AnimObjResource, colSphereCenter) == 0x30);
static_assert(offsetof(AnimObjResource, colSphereRadius) == 0x34);
static_assert(offsetof(AnimObjResource, gazeDirType) == 0x38);
static_assert(offsetof(AnimObjResource, gazeDirData) == 0x3C);
static_assert(offsetof(AnimObjResource, dissolveKeys) == 0x40);
static_assert(offsetof(AnimObjResource, morphWeights) == 0x44);
static_assert(offsetof(AnimObjResource, frameCount) == 0x04);
static_assert(offsetof(AnimObjResource, rootPosFormat) == 0x06);
static_assert(offsetof(AnimObjResource, rootPosData) == 0x0C);
static_assert(offsetof(AnimObjResource, nodeTypes) == 0x08);
static_assert(offsetof(AnimObjResource, nodeRecs) == 0x10);
static_assert(offsetof(AnimObjResource, nodeCount) == 0x14);
// AnimObjResource::rootPosFormat low nibble, as extractMotionPositionVec3 decodes it: 0 one vec3, 2 int16 keys with a
// scale and offset per axis, anything else one vec3 per frame.
inline constexpr std::uint16_t kAnimRootPosFormatMask = 0xf;
inline constexpr std::uint16_t kAnimRootPosConstant = 0;
inline constexpr std::uint16_t kAnimRootPosQuantized16 = 2;

}  // namespace manager
