#pragma once

#include <cstddef>
#include <cstdint>
#include "../lighting/light_col_man_struct.h"
#include "../particle/particle_geo_state_struct.h"

namespace manager {

enum AnimTrackType : std::int32_t {           // guess
    kAnimTrackLayoutObj = 1,                  // guess
    kAnimTrackParticle = 2,                   // guess
    kAnimTrackDamage = 3,                     // guess
    kAnimTrackWind = 4,                       // guess
    kAnimTrackLayoutObjDissolve = 5,          // guess
    kAnimTrackLight = 6,                      // guess
    kAnimTrackCameraVibration = 7,            // guess
    kAnimTrackLwsTrigger = 9,                 // guess
    kAnimTrackDamageCylinder = 10,            // guess
    kAnimTrackEffectParticle = 11,            // guess
    kAnimTrackEffectSe = 12,                  // guess
    kAnimTrackDamageBox = 13,                 // guess
    kAnimTrackSubobjRoot = 14,                // child "scranim_subobj_root"
    kAnimTrackFogColBall = 15,                // FogColClass flags Ball|Shaped
    kAnimTrackFogColBox = 16,                 // FogColClass flags Box|Shaped
    kAnimTrackFogAnim = 17,                   // guess
    kAnimTrackFogColBallFlag4 = 18,           // guess
    kAnimTrackFogColBoxFlag4 = 19,            // guess
    kAnimTrackFogColBallDirectional = 20,     // guess
    kAnimTrackFogColBoxDirectional = 21,      // guess
    kAnimTrackGlobalLightInRangeBall = 22,    // guess
    kAnimTrackGlobalLightInRangeBox = 23,     // guess
    kAnimTrackGlobalLightOutRange = 24,       // guess
    kAnimTrackGlobalLightAmbient = 25,        // guess
    kAnimTrackGlobalLightDistant = 26,        // guess
    kAnimTrackGameLightFlag2 = 27,            // guess
    kAnimTrackGameLightFlag1 = 28,            // guess
    kAnimTrackWaterOnlyEffect = 29,           // guess
    kAnimTrackWaterEnterEffect = 30,          // child "scranim_subobj_waterenter"
    kAnimTrackWaterLeaveEffect = 31,          // guess
    kAnimTrackFogColExtent = 32,              // guess
    kAnimTrackClipGameLightDirectional = 33,  // guess
    kAnimTrackClipGameLightFlag8 = 34,        // guess
    kAnimTrackClipGameLightFlag10 = 35,       // guess
    kAnimTrackMaskedTrs = 36,                 // guess
    kAnimTrackMaskedPose = 37,                // guess
    kAnimTrackSubobjSprit = 38,               // guess
    kAnimTrackCameraRegionSphere = 39,        // DEBUG_disp_region_object kind 0
    kAnimTrackCameraRegionBox = 40,           // kind 3
    kAnimTrackCameraRegionCylinder = 41,      // kind 2
    kAnimTrackCameraRegionEllipsoid = 42,     // kind 1
    kAnimTrackDamageVolumeShape = 43,         // guess
    kAnimTrackJudgeVolumeShape = 44,          // guess
    kAnimTrackParticleDissolve = 45,          // guess
    kAnimTrackMotionNodeLayout = 46,          // guess
    kAnimTrackWindVolumeShape = 47,           // guess
    kAnimTrackWindBox = 48,                   // guess
};

// The two words a volume object's LayoutClass::prevPosPtr points at: updateVolumeShapePQSGeo writes them and
// volumeShapeDamageLetterCallback hands them to SendVolumeShapeDamageLetter.
struct VolumeShapeDamageRef {  // guess
    std::int32_t shapeType;    // guess
    std::int32_t damageDef;    // guess
};
static_assert(offsetof(VolumeShapeDamageRef, shapeType) == 0x0);
static_assert(offsetof(VolumeShapeDamageRef, damageDef) == 0x4);
static_assert(sizeof(VolumeShapeDamageRef) == 0x8);

// The sample GetObjectAnimationFloatFrame writes and Get/SetTRS_Onake_From_ObjectAnimation read and write; +0 is
// the track type that picks the jump-table case, and the type decides how +0x10..+0x60 is read.
struct ObjectAnimationFrame {
    std::int32_t trackType;  // guess
    std::uint8_t pad04[0xC];
    union {
        struct {
            float translate[4];  // guess
            float rotate[4];     // guess
            float scale[4];      // guess
        };
        struct {
            std::uint8_t pad00[0x30];
            float dissolve;                  // guess
            std::uint32_t billboard;         // guess
            std::uint32_t cameraAttachMode;  // guess
        } layout;                            // tracks 1, 5; guess
        ParticleGeoStateRec particle;        // tracks 2, 11, 45
        struct {
            std::uint8_t pad00[0x10];
            float size[4];  // guess
        } damage;           // track 3; guess
        struct {
            std::uint8_t pad00[0x30];
            std::int8_t kick;  // guess
            std::uint8_t pad31[0xF];
            float boxExtent[4];  // guess
        } wind;                  // tracks 4, 48; guess
        struct {
            std::uint8_t pad00[0x20];
            std::int8_t kick;           // guess
        } trigger;                      // tracks 7, 9; guess
        GameLightFrameBlock gameLight;  // tracks 6, 27, 28, 33-35
        struct {
            float quaternion[4];        // guess
            float intensity;            // guess
            std::int32_t slotId;        // guess
            float color[3];             // guess
            std::int8_t slotFlagBit12;  // guess
        } globalLightDistant;           // track 26; guess
        struct {
            float color[4];  // guess
            std::uint8_t pad10[0x14];
            float intensity;   // guess
        } globalLightAmbient;  // track 25; guess
        struct {
            float position[4];    // guess
            float quaternion[4];  // guess
            float outRange[4];    // guess
            float rateScale;      // guess
        } globalLightOutRange;    // track 24; guess
        struct {
            std::uint8_t pad00[0x20];
            float inRange[4];  // guess
        } globalLightInRange;  // tracks 22, 23; guess
        struct {
            std::uint8_t pad00[0x20];
            std::uint32_t unused_nodeMask;  // written, never read; guess
        } maskedPose;                       // tracks 36, 37; guess
        struct {
            std::uint8_t pad00[0x30];
            float rootPos[4];        // copied to LayoutClass::rootPos  // guess
            std::int32_t shapeType;  // stored in the volume object's VolumeShapeDamageRef  // guess
        } volumeShape;               // tracks 43, 44, 47; guess
        struct {
            std::uint8_t pad00[0x10];
            std::int8_t kick;             // guess
            std::int8_t keyOnOff;         // the seSetKeyOnOff argument  // guess
            std::int8_t applyToChildren;  // guess
        } se;                             // track 12; guess
        struct {
            float color[4];  // guess
            float nearDist;  // guess
            float farDist;   // guess
            float offset;    // guess
            std::uint8_t pad1C[0x4];
            float nearRate;    // guess
            float farRate;     // guess
            float fogParam10;  // guess
        } fogColParam;         // applyFogColLayoutCommand node types 15..21; guess
        struct {
            float position[4];    // guess
            float quaternion[4];  // guess
            float range[4];       // halved into FogColClass inRange (type 0x11) or outRange (type 0x20)  // guess
        } fogColPlace;            // applyFogColLayoutCommand node types 0x11, 0x20; guess
    };
};
static_assert(offsetof(ObjectAnimationFrame, trackType) == 0x00);
static_assert(offsetof(ObjectAnimationFrame, pad04) == 0x04);
static_assert(offsetof(ObjectAnimationFrame, translate) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, rotate) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, scale) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, layout.dissolve) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, layout.billboard) == 0x44);
static_assert(offsetof(ObjectAnimationFrame, layout.cameraAttachMode) == 0x48);
static_assert(offsetof(ObjectAnimationFrame, particle) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, particle.parentFollowMode) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, particle.blendRatio) == 0x50);
static_assert(offsetof(ObjectAnimationFrame, damage.size) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, wind.kick) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, wind.boxExtent) == 0x50);
static_assert(offsetof(ObjectAnimationFrame, trigger.kick) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, gameLight) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, gameLight.intensity) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, gameLight.colorB) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, globalLightDistant.quaternion) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, globalLightDistant.intensity) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, globalLightDistant.slotId) == 0x24);
static_assert(offsetof(ObjectAnimationFrame, globalLightDistant.color) == 0x28);
static_assert(offsetof(ObjectAnimationFrame, globalLightDistant.slotFlagBit12) == 0x34);
static_assert(offsetof(ObjectAnimationFrame, globalLightAmbient.color) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, globalLightAmbient.intensity) == 0x34);
static_assert(offsetof(ObjectAnimationFrame, globalLightOutRange.position) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, globalLightOutRange.quaternion) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, globalLightOutRange.outRange) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, globalLightOutRange.rateScale) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, globalLightInRange.inRange) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, maskedPose.unused_nodeMask) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, volumeShape.rootPos) == 0x40);
static_assert(offsetof(ObjectAnimationFrame, volumeShape.shapeType) == 0x50);
static_assert(offsetof(ObjectAnimationFrame, se.kick) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, se.keyOnOff) == 0x21);
static_assert(offsetof(ObjectAnimationFrame, se.applyToChildren) == 0x22);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.color) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.nearDist) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.farDist) == 0x24);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.offset) == 0x28);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.nearRate) == 0x30);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.farRate) == 0x34);
static_assert(offsetof(ObjectAnimationFrame, fogColParam.fogParam10) == 0x38);
static_assert(offsetof(ObjectAnimationFrame, fogColPlace.position) == 0x10);
static_assert(offsetof(ObjectAnimationFrame, fogColPlace.quaternion) == 0x20);
static_assert(offsetof(ObjectAnimationFrame, fogColPlace.range) == 0x30);
static_assert(sizeof(ObjectAnimationFrame) == 0x60);

}  // namespace manager
