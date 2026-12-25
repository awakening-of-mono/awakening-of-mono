#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"
#include "../geometry/geometry_pointer_struct.h"

// The three objects boot_wind_emitter* allocate through malloc_from_fast_get_partition.
namespace manager {

// CopyScriptAnimationWindGeometryPointer copies 0x50 bytes (RETAIL MANAGER 0x402900B8).
struct ScriptAnimationWindGeometryPointer {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<void> unused_00;     // address of an on/off byte, read only to fill ScriptAnimationWindParam::unused_00
    Ptr32<void> strengthPtr;   // guess
    Ptr32<void> innerSizePtr;  // guess
    Ptr32<void> outerSizePtr;  // guess
    GeometryPointer geometryPointer;
};
static_assert(offsetof(ScriptAnimationWindGeometryPointer, unused_00) == 0x0);
static_assert(offsetof(ScriptAnimationWindGeometryPointer, strengthPtr) == 0x4);
static_assert(offsetof(ScriptAnimationWindGeometryPointer, innerSizePtr) == 0x8);
static_assert(offsetof(ScriptAnimationWindGeometryPointer, outerSizePtr) == 0xC);
static_assert(offsetof(ScriptAnimationWindGeometryPointer, geometryPointer) == 0x10);
static_assert(sizeof(ScriptAnimationWindGeometryPointer) == 0x50);

// CopyScriptAnimationWindParam copies 0x40 bytes (RETAIL MANAGER 0x40290070); GetScriptAnimationWindParam fills it.
struct ScriptAnimationWindParam {
    std::int32_t unused_00;  // the on/off byte GetScriptAnimationWindParam copies and returns; nothing reads either
    float strength;          // guess
    float innerRadius;       // guess
    float outerRadius;       // guess
    float position[4];
    float quaternion[4];
    float scale[4];  // guess
};
static_assert(offsetof(ScriptAnimationWindParam, unused_00) == 0x0);
static_assert(offsetof(ScriptAnimationWindParam, strength) == 0x4);
static_assert(offsetof(ScriptAnimationWindParam, innerRadius) == 0x8);
static_assert(offsetof(ScriptAnimationWindParam, outerRadius) == 0xC);
static_assert(offsetof(ScriptAnimationWindParam, position) == 0x10);
static_assert(offsetof(ScriptAnimationWindParam, quaternion) == 0x20);
static_assert(offsetof(ScriptAnimationWindParam, scale) == 0x30);
static_assert(sizeof(ScriptAnimationWindParam) == 0x40);

// A `_SWindEffectData` record (csv wind_effect_def, 0x18): what WindEmitter::windResource addresses.
struct SWindEffectData {
    std::int32_t priority;              // the wind-zone search sorts by it; -100000 takes the zone outright  // guess
    std::int32_t velocityMode;          // evalWindZoneElementVector: 0 the emitter velocity, 4 none  // guess
    std::int32_t centerFollowsEmitter;  // guess
    float duration;                     // guess
    float speedScale;                   // guess
    std::uint32_t name;                 // guess
};
static_assert(offsetof(SWindEffectData, priority) == 0x0);
static_assert(offsetof(SWindEffectData, velocityMode) == 0x4);
static_assert(offsetof(SWindEffectData, centerFollowsEmitter) == 0x8);
static_assert(offsetof(SWindEffectData, duration) == 0xC);
static_assert(offsetof(SWindEffectData, speedScale) == 0x10);
static_assert(offsetof(SWindEffectData, name) == 0x14);
static_assert(sizeof(SWindEffectData) == 0x18);

// The part all three share; each type's own fields start at +0x100.
struct WindEmitter {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::int32_t type;         // guess
    Ptr32<void> windResource;  // guess
    std::int32_t geometryPointerReference;
    std::uint8_t pad0C[0x4];
    ScriptAnimationWindGeometryPointer windGeometryPointer;
    ScriptAnimationWindParam windParam;
    std::int32_t active;  // guess
    float elapsed;        // guess
    std::uint8_t padA8[0x8];
    float center[4];     // guess
    float direction[4];  // guess
    float speed;         // guess
    std::uint8_t padD4[0xC];
    float velocity[4];                 // guess
    std::int32_t stopCallbackEnabled;  // guess
    std::uint32_t stopCallback;        // guess
    std::int32_t stopCallbackArg;      // guess
    std::uint8_t padFC[0x4];
};
static_assert(offsetof(WindEmitter, type) == 0x0);
static_assert(offsetof(WindEmitter, windResource) == 0x4);
static_assert(offsetof(WindEmitter, geometryPointerReference) == 0x8);
static_assert(offsetof(WindEmitter, windGeometryPointer) == 0x10);
static_assert(offsetof(WindEmitter, windParam) == 0x60);
static_assert(offsetof(WindEmitter, active) == 0xA0);
static_assert(offsetof(WindEmitter, elapsed) == 0xA4);
static_assert(offsetof(WindEmitter, center) == 0xB0);
static_assert(offsetof(WindEmitter, direction) == 0xC0);
static_assert(offsetof(WindEmitter, speed) == 0xD0);
static_assert(offsetof(WindEmitter, velocity) == 0xE0);
static_assert(offsetof(WindEmitter, stopCallbackEnabled) == 0xF0);
static_assert(offsetof(WindEmitter, stopCallback) == 0xF4);
static_assert(offsetof(WindEmitter, stopCallbackArg) == 0xF8);
static_assert(sizeof(WindEmitter) == 0x100);

// boot_wind_emitter: malloc_from_fast_get_partition(0x110, tag "球風") at 0x402CD708.
struct WindEmitterSphere {
    WindEmitter header;
    float innerRadiusSq;  // guess
    float outerRadiusSq;  // guess
    std::uint8_t pad108[0x8];
};
static_assert(offsetof(WindEmitterSphere, header) == 0x0);
static_assert(offsetof(WindEmitterSphere, innerRadiusSq) == 0x100);
static_assert(offsetof(WindEmitterSphere, outerRadiusSq) == 0x104);
static_assert(sizeof(WindEmitterSphere) == 0x110);

// boot_wind_emitter_by_box: malloc_from_fast_get_partition(0x170, tag "箱風") at 0x402CD890.
struct WindEmitterBox {
    WindEmitter header;
    float invMatrix[16];       // guess
    float innerRadii[4];       // guess
    float outerRadii[4];       // guess
    float outerRadiiLengthSq;  // guess
    std::uint8_t pad164[0xC];
};
static_assert(offsetof(WindEmitterBox, header) == 0x0);
static_assert(offsetof(WindEmitterBox, invMatrix) == 0x100);
static_assert(offsetof(WindEmitterBox, innerRadii) == 0x140);
static_assert(offsetof(WindEmitterBox, outerRadii) == 0x150);
static_assert(offsetof(WindEmitterBox, outerRadiiLengthSq) == 0x160);
static_assert(sizeof(WindEmitterBox) == 0x170);

// boot_wind_emitter_by_judge_volume: malloc_from_fast_get_partition(0x110, tag "ボリューム風") at 0x402CDA4C.
struct WindEmitterJudgeVolume {
    WindEmitter header;
    std::int32_t volumeObj;  // guess
    std::uint8_t pad104[0xC];
};
static_assert(offsetof(WindEmitterJudgeVolume, header) == 0x0);
static_assert(offsetof(WindEmitterJudgeVolume, volumeObj) == 0x100);
static_assert(sizeof(WindEmitterJudgeVolume) == 0x110);

// One record of collectWindZones' result table (MANAGER .bss +0x29D0, 0x20 each, sorted by priority); GetWindVector
// sums them through evalWindZoneElementVector.
struct WindZoneHit {
    std::int32_t slot;  // index into windEmitterPool
    float intensity;
    float lengthSq;
    std::uint8_t pad0C[0x4];
    float direction[4];
};
static_assert(offsetof(WindZoneHit, slot) == 0x0);
static_assert(offsetof(WindZoneHit, intensity) == 0x4);
static_assert(offsetof(WindZoneHit, lengthSq) == 0x8);
static_assert(offsetof(WindZoneHit, direction) == 0x10);
static_assert(sizeof(WindZoneHit) == 0x20);

}  // namespace manager
