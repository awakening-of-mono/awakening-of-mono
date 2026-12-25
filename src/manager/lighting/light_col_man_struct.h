#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// One of a global light's three distant lights: stride 0x40 in IsEnvelopeDistantLightType.
struct GlobalLightSlot {
    float quaternion[4];
    float color[4];
    float brightness;
    float intensity;         // guess
    float brightnessWeight;  // guess
    std::uint32_t flags;
    std::int8_t slotId;  // guess
    std::uint8_t pad31[0xF];
};
static_assert(offsetof(GlobalLightSlot, quaternion) == 0x0);
static_assert(offsetof(GlobalLightSlot, color) == 0x10);
static_assert(offsetof(GlobalLightSlot, brightness) == 0x20);
static_assert(offsetof(GlobalLightSlot, intensity) == 0x24);
static_assert(offsetof(GlobalLightSlot, brightnessWeight) == 0x28);
static_assert(offsetof(GlobalLightSlot, flags) == 0x2C);
static_assert(offsetof(GlobalLightSlot, slotId) == 0x30);
static_assert(sizeof(GlobalLightSlot) == 0x40);

enum GlobalLightSlotFlags : std::uint32_t {
    kGlobalLightSlotFixed = 0x10000u,     // guess
    kGlobalLightSlotFrameFlag = 0x1000u,  // guess
    kGlobalLightSlotEnvelope = 0x20000u,  // guess
};

enum GlobalLightFlags : std::uint32_t {
    kGlobalLightBall = 0x1u,             // guess
    kGlobalLightBox = 0x2u,              // guess
    kGlobalLightAmbient = 0x4u,          // guess
    kGlobalLightDistant0 = 0x8u,         // guess
    kGlobalLightDistant1 = 0x10u,        // guess
    kGlobalLightDistant2 = 0x20u,        // guess
    kGlobalLightAllLights = 0x3Cu,       // guess
    kGlobalLightStageDistant0 = 0x40u,   // guess
    kGlobalLightStageDistant1 = 0x80u,   // guess
    kGlobalLightStageDistant2 = 0x100u,  // guess
    kGlobalLightStageDistants = 0x1C0u,  // guess
    kGlobalLightPlaced = 0x200u,         // guess
    kGlobalLightShaped = 0x400u,         // guess
    kGlobalLightVolumeReady = 0x600u,    // guess
    kGlobalLightInUse = 0x1000u,         // guess
    kGlobalLightFixed = 0x10000u,        // guess
    kGlobalLightEnvelope = 0x20000u,     // guess
};

// CreateLightColMan: object 0x170 of kind 0x19, the class at +0x20, cleared for 0x150.
struct GlobalLightClass {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    GlobalLightSlot slots[3];
    float position[4];
    float quaternion[4];
    float inRange[4];
    float outRange[4];
    float ambientColor[4];
    std::uint32_t flags;
    Ptr32<const char> name;
    float rangeSq;  // guess
    float rate;
    std::int32_t distantLightNum;
    std::int32_t lightNum;
    float distanceSq;               // guess
    float ambientIntensity;         // guess
    float ambientBrightnessWeight;  // guess
    float rangeLength;              // guess
    float weight;                   // guess
    float rateScale;                // guess
    float ambientBrightness;
    std::int32_t available;
    std::uint8_t pad148[0x8];
};
static_assert(offsetof(GlobalLightClass, slots) == 0x0);
static_assert(offsetof(GlobalLightClass, position) == 0xC0);
static_assert(offsetof(GlobalLightClass, quaternion) == 0xD0);
static_assert(offsetof(GlobalLightClass, inRange) == 0xE0);
static_assert(offsetof(GlobalLightClass, outRange) == 0xF0);
static_assert(offsetof(GlobalLightClass, ambientColor) == 0x100);
static_assert(offsetof(GlobalLightClass, flags) == 0x110);
static_assert(offsetof(GlobalLightClass, name) == 0x114);
static_assert(offsetof(GlobalLightClass, rangeSq) == 0x118);
static_assert(offsetof(GlobalLightClass, rate) == 0x11C);
static_assert(offsetof(GlobalLightClass, distantLightNum) == 0x120);
static_assert(offsetof(GlobalLightClass, lightNum) == 0x124);
static_assert(offsetof(GlobalLightClass, distanceSq) == 0x128);
static_assert(offsetof(GlobalLightClass, ambientIntensity) == 0x12C);
static_assert(offsetof(GlobalLightClass, ambientBrightnessWeight) == 0x130);
static_assert(offsetof(GlobalLightClass, rangeLength) == 0x134);
static_assert(offsetof(GlobalLightClass, weight) == 0x138);
static_assert(offsetof(GlobalLightClass, rateScale) == 0x13C);
static_assert(offsetof(GlobalLightClass, ambientBrightness) == 0x140);
static_assert(offsetof(GlobalLightClass, available) == 0x144);
static_assert(sizeof(GlobalLightClass) == 0x150);

// Kind 0x19: CreateLightColMan makes 0x170-byte objects of it; GetGlobalLightClass returns +0x20 (0x4027E3EC).
struct GlobalLightObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    GlobalLightClass globalLight20;
};
static_assert(offsetof(GlobalLightObj, header) == 0x0);
static_assert(offsetof(GlobalLightObj, pad1C) == 0x1C);
static_assert(offsetof(GlobalLightObj, globalLight20) == 0x20);
static_assert(sizeof(GlobalLightObj) == 0x170);

enum GameLightFlags : std::uint32_t {
    kGameLightPoint = 0x1u,            // guess
    kGameLightAimed = 0x2u,            // guess
    kGameLightClipDirectional = 0x4u,  // guess
    kGameLightClipPoint = 0x8u,        // guess
    kGameLightClipAimed = 0x10u,       // guess
    kGameLightClipMask = 0x1Cu,
    kGameLightFrameFlag = 0x100u,   // GameLightFrameBlock::lightFlag
    kGameLightFixed = 0x10000u,     // guess
    kGameLightEnvelope = 0x20000u,  // guess
};

// CreateLightColMan: object 0x80 of kind 0x1A, the class at +0x20, cleared for 0x60.
struct GameLightClass {
    float position[4];
    float quaternion[4];
    std::uint32_t color;
    float intensity;  // guess
    float range;      // guess
    std::uint32_t flags;
    std::int32_t name;  // guess
    float rangeSq;      // guess
    std::uint8_t brightness;
    std::uint8_t available;
    std::uint8_t pad3A[0x2];
    std::uint32_t appliedColor;  // guess
    float maxIntensity;          // guess
    float coneInnerCos;          // guess
    float coneOuterCos;          // guess
    float clipRangeSq;           // guess
    std::uint32_t userParam;
    std::uint32_t userFunc;
    std::uint8_t pad58[0x8];
};
static_assert(offsetof(GameLightClass, position) == 0x0);
static_assert(offsetof(GameLightClass, quaternion) == 0x10);
static_assert(offsetof(GameLightClass, color) == 0x20);
static_assert(offsetof(GameLightClass, intensity) == 0x24);
static_assert(offsetof(GameLightClass, range) == 0x28);
static_assert(offsetof(GameLightClass, flags) == 0x2C);
static_assert(offsetof(GameLightClass, name) == 0x30);
static_assert(offsetof(GameLightClass, rangeSq) == 0x34);
static_assert(offsetof(GameLightClass, brightness) == 0x38);
static_assert(offsetof(GameLightClass, available) == 0x39);
static_assert(offsetof(GameLightClass, appliedColor) == 0x3C);
static_assert(offsetof(GameLightClass, maxIntensity) == 0x40);
static_assert(offsetof(GameLightClass, coneInnerCos) == 0x44);
static_assert(offsetof(GameLightClass, coneOuterCos) == 0x48);
static_assert(offsetof(GameLightClass, clipRangeSq) == 0x4C);
static_assert(offsetof(GameLightClass, userParam) == 0x50);
static_assert(offsetof(GameLightClass, userFunc) == 0x54);
static_assert(sizeof(GameLightClass) == 0x60);

// Kind 0x1A: CreateLightColMan makes 0x80-byte objects of it (0x4027B540); GetGameLightClass returns +0x20.
struct GameLightObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    GameLightClass gameLight20;
};
static_assert(offsetof(GameLightObj, header) == 0x0);
static_assert(offsetof(GameLightObj, pad1C) == 0x1C);
static_assert(offsetof(GameLightObj, gameLight20) == 0x20);
static_assert(sizeof(GameLightObj) == 0x80);

// The block at +0x10 of the animation frame record UpdateGameLight, UpdateClipGameLight and
// applyGameLightLayoutCommand read: position, quaternion, the light floats.
struct GameLightFrameBlock {
    float position[4];      // guess
    float quaternion[4];    // guess
    float intensity;        // guess
    float range;            // guess
    float colorR;           // guess
    float colorG;           // guess
    float colorB;           // guess
    std::int8_t lightFlag;  // non-zero sets GameLightClass flags 0x100 (work light type 0x100)  // guess
    std::uint8_t pad35[0x3];
    float coneOuterCos;  // guess
    float coneInnerCos;  // guess
    float clipRange;     // guess
};
static_assert(offsetof(GameLightFrameBlock, position) == 0x00);
static_assert(offsetof(GameLightFrameBlock, quaternion) == 0x10);
static_assert(offsetof(GameLightFrameBlock, intensity) == 0x20);
static_assert(offsetof(GameLightFrameBlock, range) == 0x24);
static_assert(offsetof(GameLightFrameBlock, colorR) == 0x28);
static_assert(offsetof(GameLightFrameBlock, colorG) == 0x2C);
static_assert(offsetof(GameLightFrameBlock, colorB) == 0x30);
static_assert(offsetof(GameLightFrameBlock, lightFlag) == 0x34);
static_assert(offsetof(GameLightFrameBlock, coneOuterCos) == 0x38);
static_assert(offsetof(GameLightFrameBlock, coneInnerCos) == 0x3C);
static_assert(offsetof(GameLightFrameBlock, clipRange) == 0x40);

// GetNextWorkLightClass hands out LightColMan +0x450 + n * 0x40.
struct WorkLightClass {
    float position[4];  // guess
    float direction[4];
    float color[4];
    std::uint32_t type;  // guess
    std::int32_t name;   // guess
    float impact;
    float range;  // guess
};
static_assert(offsetof(WorkLightClass, position) == 0x0);
static_assert(offsetof(WorkLightClass, direction) == 0x10);
static_assert(offsetof(WorkLightClass, color) == 0x20);
static_assert(offsetof(WorkLightClass, type) == 0x30);
static_assert(offsetof(WorkLightClass, name) == 0x34);
static_assert(offsetof(WorkLightClass, impact) == 0x38);
static_assert(offsetof(WorkLightClass, range) == 0x3C);
static_assert(sizeof(WorkLightClass) == 0x40);

enum WorkLightType : std::uint32_t {
    kWorkLightDistant = 0x2u,      // guess
    kWorkLightPoint = 0x4u,        // the lighting-off path copies position and range from it
    kWorkLightDirectional = 0x8u,  // guess
    kWorkLightFrameFlag = 0x100u,  // guess
};

// ExecGameLight fills it per light and passes it to populateLightSlot.
struct GameLightTestWork {
    float position[4];          // guess
    float distance;             // guess
    float impact;               // guess
    std::uint32_t outsideFlag;  // guess
    float spotCos;              // guess
    float coneFactor;           // guess
};
static_assert(offsetof(GameLightTestWork, position) == 0x0);
static_assert(offsetof(GameLightTestWork, distance) == 0x10);
static_assert(offsetof(GameLightTestWork, impact) == 0x14);
static_assert(offsetof(GameLightTestWork, outsideFlag) == 0x18);
static_assert(offsetof(GameLightTestWork, spotCos) == 0x1C);
static_assert(offsetof(GameLightTestWork, coneFactor) == 0x20);
static_assert(sizeof(GameLightTestWork) == 0x24);

// InitLightColMan clears 0xBD0 at cell lightColManWork; LoopExecPreLightColMan copies 0xBD quadwords of it to scratchpad.
struct LightColMan {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    float position[4];          // guess
    float initRadiusSq;         // retail stores zero only  // guess
    float radiusSq;             // guess
    std::uint32_t outsideFlag;  // guess
    std::uint8_t pad1C[0x4];
    GameLightTestWork gameLightTest;
    std::uint8_t pad44[0xC];
    float workLightColor[3][4];
    float workLightDirection[3][4];
    float inverseMatrix[16];
    GlobalLightClass stageLight;
    GlobalLightClass light240;
    GlobalLightSlot stageSlotBackup[3];
    WorkLightClass workLightClasses[3];
    std::int32_t globalLightCount;
    std::uint32_t globalLightFreeGroup;
    std::uint32_t globalLightGroup518;
    std::uint32_t globalLightActiveGroup;
    std::int32_t gameLightCount;
    std::uint32_t gameLightFreeGroup;
    std::uint32_t gameLightActiveGroup;
    std::uint32_t dirtyFlags;
    std::int32_t workLightCount;
    Ptr32<WorkLightClass> workLights[3];
    Ptr32<GlobalLightClass> activeLights[33];
    Ptr32<GlobalLightClass> globalLights[128];
    Ptr32<GameLightClass> gameLights[256];
    std::uint8_t padBC4[0xC];
};
static_assert(offsetof(LightColMan, position) == 0x0);
static_assert(offsetof(LightColMan, initRadiusSq) == 0x10);
static_assert(offsetof(LightColMan, radiusSq) == 0x14);
static_assert(offsetof(LightColMan, outsideFlag) == 0x18);
static_assert(offsetof(LightColMan, gameLightTest) == 0x20);
static_assert(offsetof(LightColMan, workLightColor) == 0x50);
static_assert(offsetof(LightColMan, workLightDirection) == 0x80);
static_assert(offsetof(LightColMan, inverseMatrix) == 0xB0);
static_assert(offsetof(LightColMan, stageLight) == 0xF0);
static_assert(offsetof(LightColMan, light240) == 0x240);
static_assert(offsetof(LightColMan, stageSlotBackup) == 0x390);
static_assert(offsetof(LightColMan, workLightClasses) == 0x450);
static_assert(offsetof(LightColMan, globalLightCount) == 0x510);
static_assert(offsetof(LightColMan, globalLightFreeGroup) == 0x514);
static_assert(offsetof(LightColMan, globalLightGroup518) == 0x518);
static_assert(offsetof(LightColMan, globalLightActiveGroup) == 0x51C);
static_assert(offsetof(LightColMan, gameLightCount) == 0x520);
static_assert(offsetof(LightColMan, gameLightFreeGroup) == 0x524);
static_assert(offsetof(LightColMan, gameLightActiveGroup) == 0x528);
static_assert(offsetof(LightColMan, dirtyFlags) == 0x52C);
static_assert(offsetof(LightColMan, workLightCount) == 0x530);
static_assert(offsetof(LightColMan, workLights) == 0x534);
static_assert(offsetof(LightColMan, activeLights) == 0x540);
static_assert(offsetof(LightColMan, globalLights) == 0x5C4);
static_assert(offsetof(LightColMan, gameLights) == 0x7C4);
static_assert(sizeof(LightColMan) == 0xBD0);
// LightColMan::dirtyFlags, cleared by LoopExecPreLightColMan: AddGlLightMan and GlobalLightConsistencyWorkGrp set bit
// 0, AddGaLightMan and NewCreateGameLightClass bit 2, DeleteGlobalLight and DeleteGameLight both bit 1. Bit 1 purges the
// global lights, bit 3 the game lights; nothing in retail writes bit 3.
enum LightColDirty : std::uint32_t {
    kLightColGlobalAdded = 0x1u,
    kLightColDeleted = 0x2u,
    kLightColGameAdded = 0x4u,
    kLightColGameDeleted = 0x8u,  // guess
    kLightColDirtyMask = 0xFu,
};

inline LightColMan* lightColManWork() {
    return ::kernel::ps2mem::ps2ptr<LightColMan>(cell::manager::lightColManWork);
}

}  // namespace manager
