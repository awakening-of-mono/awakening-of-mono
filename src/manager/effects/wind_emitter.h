#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cstring>

inline void* malloc_from_fast_get_partition(int32_t size, int32_t, int32_t fallback);
inline void CopyScriptAnimationWindGeometryPointer(void* dst, const void* src);
inline void CopyScriptAnimationWindParam(uint64_t* dst, const uint64_t* src);
inline void windUpdateDir(int32_t work, int32_t forceCenter, float dt);
inline void windUpdateBox(int32_t work, int32_t forceCenter, float dt);
inline void windUpdateVolume(int32_t work, int32_t forceCenter, float dt);

// Exact port of boot_wind_emitter (PREVIEW MANAGER 0x402bfd58):
// UPGRADED: mods -- boot_wind_emitter is hookable
inline int32_t boot_wind_emitter(int32_t windResource, int32_t geoPtr, int32_t deleteCallback, int32_t subLink) {
    AOM_MOD_HOOK(boot_wind_emitter, windResource, geoPtr, deleteCallback, subLink);
    if (windResource == 0)
        return -1;

    // Scan the pool at 0x4031D8F0 (sect13+0x26f0) for an empty slot
    // 4010fd9c `lw v0,0(a0)` stepped by `addiu a0,a0,4`: 4-byte slots, stride 4.
    int32_t* windPool = reinterpret_cast<int32_t*>(&windEmitterPool());
    int32_t slot = -1;
    for (int32_t i = 0; i < 80; i++) {
        if (windPool[i] == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return -1;

    ::manager::WindEmitterSphere* const work =
        static_cast<::manager::WindEmitterSphere*>(malloc_from_fast_get_partition(
            0x110, static_cast<std::int32_t>(cell::manager::tagWindSphere), 1));  // 0x4010FDD8
    ::manager::WindEmitter& hdr = work->header;

    hdr.windResource.addr = static_cast<std::uint32_t>(windResource);
    hdr.type = 0;  // type = directional

    if (geoPtr == 0) {
        hdr.geometryPointerReference = 0;
        CopyScriptAnimationWindGeometryPointer(&hdr.windGeometryPointer, InitialScriptAnimeWindGeometryPointer);
    } else {
        hdr.geometryPointerReference = 1;
        CopyScriptAnimationWindGeometryPointer(&hdr.windGeometryPointer,
                                               ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(geoPtr)));
    }

    CopyScriptAnimationWindParam(reinterpret_cast<uint64_t*>(&hdr.windParam),
                                 reinterpret_cast<const uint64_t*>(InitialScriptAnimeWindParam));

    hdr.elapsed = 0.0f;
    hdr.active = 1;

    std::memcpy(hdr.center, ::ZeroPoint, 16);
    std::memcpy(hdr.direction, ::ZUnitVector, 16);

    hdr.speed = hdr.elapsed;
    std::memcpy(hdr.velocity, ::ZUnitVector, 16);
    hdr.stopCallbackEnabled = 1;
    hdr.stopCallback = static_cast<std::uint32_t>(deleteCallback);
    hdr.stopCallbackArg = subLink;
    work->outerRadiusSq = hdr.elapsed;
    work->innerRadiusSq = hdr.elapsed;

    // 0x4010FE90: a0 = work, a1 = 1, f12 = *(float*)(work+0xA4) (`lwc1 f12,164(s0)` 0x4010FE54).
    windUpdateDir(static_cast<int32_t>(reinterpret_cast<uintptr_t>(work)), 1, hdr.elapsed);

    windPool[slot] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(work));  // 4010feac `sw s0,0(v1)`
    return slot;
}

// Exact port of boot_wind_emitter_by_box (PREVIEW MANAGER 0x402bfee0):
// UPGRADED: mods -- boot_wind_emitter_by_box is hookable
inline int32_t boot_wind_emitter_by_box(int32_t windResource, int32_t geoPtr, int32_t deleteCallback, int32_t subLink) {
    AOM_MOD_HOOK(boot_wind_emitter_by_box, windResource, geoPtr, deleteCallback, subLink);
    if (windResource == 0)
        return -1;

    // 4010ff24 `lw v0,0(a0)` stepped by `addiu a0,a0,4`: 4-byte slots, stride 4.
    int32_t* windPool = reinterpret_cast<int32_t*>(&windEmitterPool());
    int32_t slot = -1;
    for (int32_t i = 0; i < 80; i++) {
        if (windPool[i] == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return -1;

    ::manager::WindEmitterBox* const work = static_cast<::manager::WindEmitterBox*>(
        malloc_from_fast_get_partition(0x170, static_cast<std::int32_t>(cell::manager::tagWindBox), 1));  // 0x4010FF60
    ::manager::WindEmitter& hdr = work->header;

    hdr.windResource.addr = static_cast<std::uint32_t>(windResource);
    hdr.type = 1;  // type = box

    if (geoPtr == 0) {
        hdr.geometryPointerReference = 0;
        CopyScriptAnimationWindGeometryPointer(&hdr.windGeometryPointer, InitialScriptAnimeWindGeometryPointer);
    } else {
        hdr.geometryPointerReference = 1;
        CopyScriptAnimationWindGeometryPointer(&hdr.windGeometryPointer,
                                               ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(geoPtr)));
    }

    CopyScriptAnimationWindParam(reinterpret_cast<uint64_t*>(&hdr.windParam),
                                 reinterpret_cast<const uint64_t*>(InitialScriptAnimeWindParam));

    hdr.active = 1;
    hdr.elapsed = 0.0f;

    std::memcpy(hdr.center, ::ZeroPoint, 16);
    std::memcpy(hdr.direction, ::ZUnitVector, 16);
    hdr.speed = 0.0f;
    std::memcpy(hdr.velocity, ::ZUnitVector, 16);
    hdr.stopCallbackEnabled = 1;
    hdr.stopCallback = static_cast<std::uint32_t>(deleteCallback);
    hdr.stopCallbackArg = subLink;

    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(work->invMatrix),
                            *reinterpret_cast<const ::kernel::Mat4*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                static_cast<std::uint32_t>(cell::kernel::UnitMatrix))));  // 0x40110010

    std::memcpy(work->innerRadii, ::ZeroVector, 16);
    std::memcpy(work->outerRadii, ::ZeroVector, 16);
    work->outerRadiiLengthSq = 0.0f;

    // 0x4011003C: a0 = work, a1 = 1, f12 = *(float*)(work+0x160) (delay slot 0x40110040).
    windUpdateBox(static_cast<int32_t>(reinterpret_cast<uintptr_t>(work)), 1, work->outerRadiiLengthSq);

    windPool[slot] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(work));  // 40110058 `sw s0,0(v1)`
    return slot;
}

// Exact port of boot_wind_emitter_by_judge_volume (PREVIEW MANAGER 0x402c0090):
// UPGRADED: mods -- boot_wind_emitter_by_judge_volume is hookable
//   Same as boot_wind_emitter but sets type=2 (volume), stores judge volume object handle.
//   TRUE ARITY: 4 args (windResource, volumeObj, deleteCallback, subLink).
//   The 13-parameter version was a fabrication.
inline int32_t boot_wind_emitter_by_judge_volume(int32_t windResource, int32_t volumeObj, int32_t deleteCallback,
                                                 int32_t subLink) {
    AOM_MOD_HOOK(boot_wind_emitter_by_judge_volume, windResource, volumeObj, deleteCallback, subLink);
    if (windResource == 0)
        return -1;

    // 401100d4 `lw v0,0(a0)` stepped by `addiu a0,a0,4`: 4-byte slots, stride 4.
    int32_t* windPool = reinterpret_cast<int32_t*>(&windEmitterPool());
    int32_t slot = -1;
    for (int32_t i = 0; i < 80; i++) {
        if (windPool[i] == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0)
        return -1;

    ::manager::WindEmitterJudgeVolume* const work =
        static_cast<::manager::WindEmitterJudgeVolume*>(malloc_from_fast_get_partition(
            0x110, static_cast<std::int32_t>(cell::manager::tagWindVolume), 1));  // 0x40110110
    ::manager::WindEmitter& hdr = work->header;

    hdr.type = 2;  // type = judge volume
    hdr.windResource.addr = static_cast<std::uint32_t>(windResource);
    hdr.geometryPointerReference = 0;

    CopyScriptAnimationWindGeometryPointer(&hdr.windGeometryPointer,
                                           InitialScriptAnimeWindGeometryPointer);  // 0x40110134

    CopyScriptAnimationWindParam(  // 0x40110144
        reinterpret_cast<uint64_t*>(&hdr.windParam), reinterpret_cast<const uint64_t*>(InitialScriptAnimeWindParam));

    hdr.elapsed = 0.0f;
    hdr.active = 1;

    // 0x402c0154/0x402c015c name ZeroPoint and 0x402c0160/0x402c016c name ZUnitVector;
    // both decoded operands are +0x10 stale.  Same shape as boot_wind_emitter.
    std::memcpy(hdr.center, ::ZeroPoint, 16);
    std::memcpy(hdr.direction, ::ZUnitVector, 16);

    hdr.speed = hdr.elapsed;
    std::memcpy(hdr.velocity, ::ZUnitVector, 16);
    hdr.stopCallbackEnabled = 1;
    hdr.stopCallback = static_cast<std::uint32_t>(deleteCallback);
    hdr.stopCallbackArg = subLink;
    work->volumeObj = volumeObj;

    // 0x4011019C: a0 = work, a1 = 1, f12 = *(float*)(work+0xA4) (`lwc1 f12,164(s0)` 0x40110164).
    windUpdateVolume(static_cast<int32_t>(reinterpret_cast<uintptr_t>(work)), 1, hdr.elapsed);

    windPool[slot] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(work));  // 401101b8 `sw s0,0(v1)`
    return slot;
}

// Exact port of end_wind_emitter (PREVIEW MANAGER 0x402C0288)
// UPGRADED: mods -- end_wind_emitter is hookable
inline int32_t end_wind_emitter(int32_t slot) {
    AOM_MOD_HOOK(end_wind_emitter, slot);
    uint32_t emitter = 0;
    if (static_cast<uint32_t>(slot) < 80u) {  // 4011028c sltiu -- UNSIGNED compare
        // HI16/LO16 sym 5 sect=13 (NOBITS, base 0x4031B200) + addend 0x26F0 at 4011029c/a4.
        const uint32_t* windEmitterTable = &windEmitterPool();
        emitter = windEmitterTable[slot];
    }
    // 401102a8 `beq a0,zero,0x401102c0` is the ONLY return-0, and both failure arms reach it:
    // 40110294 `bnel` annuls its delay slot when NOT taken, so `daddu a0,zero,zero` runs only
    // on the out-of-range path and leaves a0 == 0 for this same test.
    if (emitter == 0) {
        return 0;
    }
    ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(emitter)->active = 0;
    return 1;
}

// Exact port of is_ambient_directional_wind_emitter (PREVIEW MANAGER 0x402c04a8):
// UPGRADED: mods -- is_ambient_directional_wind_emitter is hookable
//   Tests if wind emitter's child type is directional (0).
inline bool is_ambient_directional_wind_emitter(const ::manager::WindEmitter* work) {
    AOM_MOD_HOOK(is_ambient_directional_wind_emitter, work);
    const int32_t* child = ::kernel::ps2mem::ps2ptr<const int32_t>(work->windResource.addr);
    return child[1] == 0;
}

// Exact port of stop_wind_emitter_callback (PREVIEW MANAGER 0x402c0248):
// UPGRADED: mods -- stop_wind_emitter_callback is hookable
//   Stops wind emitter callback by clearing callback field at +0xf0.
inline int stop_wind_emitter_callback(int index) {
    AOM_MOD_HOOK(stop_wind_emitter_callback, index);
    uint32_t emitter = 0;
    if (static_cast<uint32_t>(index) < 80u) {  // 4011024c sltiu -- UNSIGNED compare
        // 40110248 `sll v1,a0,2` + 40110264 `lw a0,9968(a0)`: stride 4, load 4.
        const uint32_t* windEmitterTable = &windEmitterPool();
        emitter = windEmitterTable[index];
    }
    // 40110268 `beq a0,zero,0x40110280` is the ONLY return-0, and both failure arms reach it:
    // 40110254 `bnel` annuls its delay slot when NOT taken, so `daddu a0,zero,zero` runs only
    // on the out-of-range path and leaves a0 == 0 for this same test.
    if (emitter == 0) {
        return 0;
    }
    ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(emitter)->stopCallbackEnabled = 0;
    return 1;
}

void cleanupCallbackData(int32_t objPtr);  // 0x402C04E8/0x402C0538/0x402C0588

// Exact port of free_wind_segment (PREVIEW MANAGER 0x402C0CB0)
// UPGRADED: mods -- free_wind_segment is hookable
inline void free_wind_segment(int32_t* windData) {
    AOM_MOD_HOOK(free_wind_segment, windData);
    if (windData == 0)
        return;                                // beq a0,zero @0x40110CD0
    const int32_t count = windData[0x0C / 4];  // lw s3,12(a0)
    if (count <= 0)
        return;                        // blez s3 @0x40110CE0
    int32_t seg = windData[0x10 / 4];  // lw a0,16(a0), plain delay

    for (int32_t i = 0; i < count; ++i, seg += 24) {        // slt/bne @0x40110D74/78
        int32_t* slot = ::kernel::ps2mem::ps2ptr<int32_t>(  // s0 = s6 each outer pass
            static_cast<std::uint32_t>(cell::manager::windEmitterPool));
        for (int32_t n = 79; n >= 0; --n, ++slot) {  // bgez s2 @0x40110D68
            const int32_t work = *slot;              // lw a0,0(s0)
            if (work == 0)
                continue;  // beql @0x40110D04
            const ::manager::WindEmitter* const w =
                ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<uint32_t>(work));
            if (static_cast<int32_t>(w->windResource.addr) != seg)
                continue;                  // bnel v0,s1 @0x40110D10
            const int32_t type = w->type;  // lw v0,0(a0)
            if (type == 0)
                cleanupCallbackData(work);  // jal 0x402C04E8 @0x40110D24
            else if (type == 1)
                cleanupCallbackData(work);  // jal 0x402C0538 @0x40110D40
            else
                cleanupCallbackData(work);                     // jal 0x402C0588 @0x40110D50
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // jal @0x40110D58, sym 518;
                static_cast<uint32_t>(*slot)));                // a0 = *(s0) reloaded
            *slot = 0;                                         // sw zero @0x40110D60
        }
    }
}

// Exact port of constructor_wind_effect_data (RETAIL MANAGER 0x402CDDB8)
// UPGRADED: mods -- constructor_wind_effect_data is hookable
inline void constructor_wind_effect_data(int32_t* data) {
    AOM_MOD_HOOK(constructor_wind_effect_data, data);
    data[0] = 0;
    data[1] = 0;
    data[5] = static_cast<int32_t>(cell::manager::strUnregistered);
    data[2] = 0;
    data[3] = 0;
    data[4] = 0;
}

// Exact port of get_wind_emitter_direct (PREVIEW MANAGER 0x402C04B8): return *(index*4 + windEmitterBase)
// UPGRADED: mods -- get_wind_emitter_direct is hookable
inline int32_t get_wind_emitter_direct(int32_t index, const int32_t* windEmitterTable) {
    AOM_MOD_HOOK(get_wind_emitter_direct, index, windEmitterTable);
    return windEmitterTable[index];
}

// Exact port of get_wind_effect_data_direct (PREVIEW MANAGER 0x402C04D0):
// UPGRADED: mods -- get_wind_effect_data_direct is hookable
inline int32_t get_wind_effect_data_direct(int32_t index) {
    AOM_MOD_HOOK(get_wind_effect_data_direct, index);
    int32_t* windEffectArray = &::windEffectArray();
    return windEffectArray[index];
}
