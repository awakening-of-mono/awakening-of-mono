#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {

void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);
inline int32_t SequenceKickCameraVibration(int32_t vibObj, int32_t geoPtr);
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* p3);
int32_t ExecEff(uint64_t animeNode, int64_t obj, uint32_t parentObj, uint32_t linkGroup, uint64_t geoPtr);

// Exact port of kickCameraVibrationAtGeo (PREVIEW MANAGER 0x40289650)
// Name invented: not in the binary
// UPGRADED: mods -- kickCameraVibrationAtGeo is hookable
inline int32_t kickCameraVibrationAtGeo(uint8_t* quatPtr, int32_t obj, int32_t zero) {
    AOM_MOD_HOOK(kickCameraVibrationAtGeo, quatPtr, obj, zero);
    // Low-4GB arena: stackBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(sizeof(float) * 20, 0x10);
    float* const stackBuf = reinterpret_cast<float*>(s_stackBuf);

    SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(stackBuf), obj, zero,
                                   const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));

    // 0x4028967C is a `jal` with nothing after it but the epilogue: its v0 is ours.
    return SequenceKickCameraVibration(static_cast<int32_t>(reinterpret_cast<uintptr_t>(quatPtr)),
                                       static_cast<int32_t>(reinterpret_cast<uintptr_t>(stackBuf)));
}

// Exact port of execEffOnSurfaceEnter (RETAIL MANAGER 0x40291EB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402899C0 -- character class offsets
// UPGRADED: mods -- execEffOnSurfaceEnter is hookable
inline int32_t execEffOnSurfaceEnter(int32_t linkGroup, int32_t animeNode, int32_t charaObj, int32_t layoutObj,
                                     int32_t parentObj, int32_t unreadT1) {
    AOM_MOD_HOOK(execEffOnSurfaceEnter, linkGroup, animeNode, charaObj, layoutObj, parentObj, unreadT1);
    uint32_t s2, s3, s4, s5, s6;
    // Low-4GB arena: stackBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(sizeof(float) * 32, 0x10);
    float* const stackBuf = reinterpret_cast<float*>(s_stackBuf);

    s3 = static_cast<uint32_t>(charaObj);
    s6 = static_cast<uint32_t>(linkGroup);
    s2 = static_cast<uint32_t>(layoutObj);
    s4 = static_cast<uint32_t>(animeNode);
    s5 = static_cast<uint32_t>(parentObj);

    ::manager::CharacterClass* const charaClass =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s3)));
    if (charaClass == nullptr) {
        return 0;
    }

    ::manager::LayoutClass* const surfaceLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2)))));

    uint32_t typeGroups = static_cast<uint32_t>(charaClass->characterTypeGroups);
    uint32_t charaType = static_cast<uint16_t>(charaClass->characterType);
    uint32_t surfacePos = surfaceLayout->posPtr.addr;
    uint32_t typeGroupEntry = (charaType << 2) + typeGroups;  // sll a3,a3,2; addu a3,v0,a3

    int64_t collResult =
        CheckUnderVariableXZSurface(reinterpret_cast<uint8_t*>(0), ::kernel::ps2mem::ps2ptr<const uint8_t>(surfacePos),
                                    ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(surfacePos)),
                                    ::kernel::ps2mem::ps2ptr<const uint8_t>(typeGroupEntry));

    if (collResult != 0) {
        float scaleX = surfaceLayout->scale[0];
        // Compare with 0.5f (lui at,0x3f00; mtc1 at,f0)
        if (scaleX < 0.5f) {
            // 0x40289a54/0x40289a68 name IdentityQuaternion, 0x40289a58/0x40289a70 name
            // ZeroPoint; both decoded operands are +0x10 stale.
            SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(stackBuf),
                                           static_cast<int32_t>(s2), 0, const_cast<float*>(::IdentityQuaternion),
                                           const_cast<float*>(::ZeroPoint));

            ExecEff(static_cast<uint64_t>(s4), static_cast<int64_t>(s3), static_cast<uint32_t>(s5),
                    static_cast<uint32_t>(s6), reinterpret_cast<uint64_t>(stackBuf));

            uint8_t vec[16];
            std::memcpy(vec, ::All1Vector, 16);
            std::memcpy(surfaceLayout->scale, vec, 16);
            return 0;
        }
    }

    // Alternate path: check if scaleX > 0.5f
    float scaleX = surfaceLayout->scale[0];
    if (0.5f < scaleX) {
        uint8_t vec[16];
        std::memcpy(vec, ::ZeroVector, 16);
        std::memcpy(surfaceLayout->scale, vec, 16);
    }

    return 0;
}

// Exact port of execEffOnSurfaceLeave (RETAIL MANAGER 0x40291FE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289AF0 -- character class offsets
// UPGRADED: mods -- execEffOnSurfaceLeave is hookable
inline int32_t execEffOnSurfaceLeave(int32_t linkGroup, int32_t animeNode, int32_t charaObj, int32_t layoutObj,
                                     int32_t parentObj, int32_t unreadT1) {
    AOM_MOD_HOOK(execEffOnSurfaceLeave, linkGroup, animeNode, charaObj, layoutObj, parentObj, unreadT1);
    uint32_t s2, s3, s4, s5, s6;
    // Low-4GB arena: stackBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(sizeof(float) * 32, 0x10);
    float* const stackBuf = reinterpret_cast<float*>(s_stackBuf);

    s3 = static_cast<uint32_t>(charaObj);
    s6 = static_cast<uint32_t>(linkGroup);
    s2 = static_cast<uint32_t>(layoutObj);
    s4 = static_cast<uint32_t>(animeNode);
    s5 = static_cast<uint32_t>(parentObj);

    ::manager::CharacterClass* const charaClass =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s3)));
    if (charaClass == nullptr) {
        return 0;
    }

    ::manager::LayoutClass* const surfaceLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s2)))));

    uint32_t typeGroups = static_cast<uint32_t>(charaClass->characterTypeGroups);
    uint32_t charaType = static_cast<uint16_t>(charaClass->characterType);
    uint32_t surfacePos = surfaceLayout->posPtr.addr;
    uint32_t typeGroupEntry = (charaType << 2) + typeGroups;  // sll a3,a3,2; addu a3,v0,a3

    int64_t collResult =
        CheckUnderVariableXZSurface(reinterpret_cast<uint8_t*>(0), ::kernel::ps2mem::ps2ptr<const uint8_t>(surfacePos),
                                    ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(surfacePos)),
                                    ::kernel::ps2mem::ps2ptr<const uint8_t>(typeGroupEntry));

    if (collResult != 0) {
        float scaleX = surfaceLayout->scale[0];
        // Compare with 0.5f; this version uses bc1f (not bc1fl)
        if (scaleX < 0.5f) {
            // Store All1Vector (swapped compared to execEffOnSurfaceEnter).
            // 0x40289b84/0x40289b88 name All1Vector (decoded 0x40033090 is +0x10 stale).
            uint8_t vec[16];
            std::memcpy(vec, ::All1Vector, 16);
            std::memcpy(surfaceLayout->scale, vec, 16);
            return 0;
        }
    }

    // Alternate path: check if scaleX > 0.5f
    float scaleX = surfaceLayout->scale[0];
    if (0.5f < scaleX) {
        // 0x40289bac/0x40289bc0 name IdentityQuaternion, 0x40289bb0/0x40289bc8 name
        // ZeroPoint; both decoded operands are +0x10 stale.
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(stackBuf),
                                       static_cast<int32_t>(s2), 0, const_cast<float*>(::IdentityQuaternion),
                                       const_cast<float*>(::ZeroPoint));

        ExecEff(static_cast<uint64_t>(s4), static_cast<int64_t>(s3), static_cast<uint32_t>(s5),
                static_cast<uint32_t>(s6), reinterpret_cast<uint64_t>(stackBuf));

        // Store ZeroVector (swapped compared to execEffOnSurfaceEnter).
        // 0x40289be4/0x40289be8 name ZeroVector (decoded 0x40033040 is +0x10 stale).
        uint8_t vec[16];
        std::memcpy(vec, ::ZeroVector, 16);
        std::memcpy(surfaceLayout->scale, vec, 16);
    }

    return 0;
}

}  // namespace manager
