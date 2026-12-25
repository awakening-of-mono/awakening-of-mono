#pragma once
#include <cstddef>  // std::size_t
#include <cstdint>  // std::int32_t / std::uint8_t
#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../script/character_work_struct.h"
#include "../camera/camera_target_approach_struct.h"

namespace manager {
inline void qsort(void* base, std::size_t num, std::size_t size, int (*compare)(const void*, const void*));
std::int32_t ExecEff(std::uint64_t animeNode, std::int64_t obj, std::uint32_t parentObj, std::uint32_t linkGroup,
                     std::uint64_t geoPtr);
}

namespace gamecore {
std::uint64_t nico_GetGeometryPointerAttr(void* geo);

// Exact port of dispatchByFieldType (RETAIL GAMECORE 0x40178490)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172D90 -- latches the hit attribute; COM torch, ICO and POSEIDON defs
// UPGRADED: mods -- dispatchByFieldType is hookable
inline void dispatchByFieldType(void* obj) {
    AOM_MOD_HOOK(dispatchByFieldType, obj);
    namespace xi = ::kernel::xff_import;
    extern void* GetSCRCharaAIWorkPtr(void* obj);
    extern int DldSysUndefSymbol;

    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(obj));
    work->weaponRayHit = 1;
    const std::uint64_t attr = nico_GetGeometryPointerAttr(&work->weaponGeometryPointer);
    const std::int32_t kind = work->weaponType;
    work->weaponHitAttr = attr;  // sd in the delay slot of the kind==9 bne

    const char* def;
    if (kind == 9) {
        def = "ScriptRequestEffectDef_COM_TORCHHIT";
    } else {
        // The loader patches an unresolved import to *DldSysUndefSymbol; resolveImport's unresolved value is 0.
        const std::uint32_t poseidonHit = xi::resolveImport("SH_ScriptRequestEffectDefPOSEIDON_HIT");
        const bool unlinked = poseidonHit == 0 || poseidonHit == static_cast<std::uint32_t>(DldSysUndefSymbol);
        if (kind == 3) {
            def = unlinked ? "ScriptRequestEffectDef_ICOSWORDHIT" : "ScriptRequestEffectDef_POSE_ICOSWORDHIT";
        } else {
            def = unlinked ? "ScriptRequestEffectDef_SWORDHIT" : "ScriptRequestEffectDef_POSE_SWORDHIT";
        }
    }

    ::manager::ExecEff(static_cast<std::uint64_t>(xi::rd32(xi::resolveImport(def))), 0,
                       static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)), 0u,
                       static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&work->weaponGeometryPointer)));
}

// Exact port of dispatchByFieldTypeMiddle (RETAIL GAMECORE 0x401785F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172E08 -- latches the hit attribute; COM torch, ICO and POSEIDON defs
// UPGRADED: mods -- dispatchByFieldTypeMiddle is hookable
inline void dispatchByFieldTypeMiddle(void* obj) {
    AOM_MOD_HOOK(dispatchByFieldTypeMiddle, obj);
    namespace xi = ::kernel::xff_import;
    extern void* GetSCRCharaAIWorkPtr(void* obj);
    extern int DldSysUndefSymbol;

    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(obj));
    work->weaponRayHit = 1;
    const std::uint64_t attr = nico_GetGeometryPointerAttr(&work->weaponGeometryPointer);
    const std::int32_t kind = work->weaponType;
    work->weaponHitAttr = attr;  // sd in the delay slot of the kind==9 bne

    const char* def;
    if (kind == 9) {
        def = "ScriptRequestEffectDef_COM_TORCHHIT";
    } else {
        // The loader patches an unresolved import to *DldSysUndefSymbol; resolveImport's unresolved value is 0.
        const std::uint32_t poseidonHit = xi::resolveImport("SH_ScriptRequestEffectDefPOSEIDON_HIT");
        const bool unlinked = poseidonHit == 0 || poseidonHit == static_cast<std::uint32_t>(DldSysUndefSymbol);
        if (kind == 3) {
            def = unlinked ? "ScriptRequestEffectDef_ICOSWORDHIT_M" : "ScriptRequestEffectDef_POSE_ICOSWORDHIT_M";
        } else {
            def = unlinked ? "ScriptRequestEffectDef_SWORDHIT_M" : "ScriptRequestEffectDef_POSE_SWORDHIT_M";
        }
    }

    ::manager::ExecEff(static_cast<std::uint64_t>(xi::rd32(xi::resolveImport(def))), 0,
                       static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)), 0u,
                       static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&work->weaponGeometryPointer)));
}

// Exact port of dispatchByFieldTypeLarge (RETAIL GAMECORE 0x40178750)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172E80 -- latches the hit attribute; COM torch, ICO and POSEIDON defs
// UPGRADED: mods -- dispatchByFieldTypeLarge is hookable
inline void dispatchByFieldTypeLarge(void* obj) {
    AOM_MOD_HOOK(dispatchByFieldTypeLarge, obj);
    namespace xi = ::kernel::xff_import;
    extern void* GetSCRCharaAIWorkPtr(void* obj);
    extern int DldSysUndefSymbol;

    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(GetSCRCharaAIWorkPtr(obj));
    work->weaponRayHit = 1;
    const std::uint64_t attr = nico_GetGeometryPointerAttr(&work->weaponGeometryPointer);
    const std::int32_t kind = work->weaponType;
    work->weaponHitAttr = attr;  // sd in the delay slot of the kind==9 bne

    const char* def;
    if (kind == 9) {
        def = "ScriptRequestEffectDef_COM_TORCHHIT";
    } else {
        // The loader patches an unresolved import to *DldSysUndefSymbol; resolveImport's unresolved value is 0.
        const std::uint32_t poseidonHit = xi::resolveImport("SH_ScriptRequestEffectDefPOSEIDON_HIT");
        const bool unlinked = poseidonHit == 0 || poseidonHit == static_cast<std::uint32_t>(DldSysUndefSymbol);
        if (kind == 3) {
            def = unlinked ? "ScriptRequestEffectDef_ICOSWORDHIT_L" : "ScriptRequestEffectDef_POSE_ICOSWORDHIT_L";
        } else {
            def = unlinked ? "ScriptRequestEffectDef_SWORDHIT_L" : "ScriptRequestEffectDef_POSE_SWORDHIT_L";
        }
    }

    ::manager::ExecEff(static_cast<std::uint64_t>(xi::rd32(xi::resolveImport(def))), 0,
                       static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)), 0u,
                       static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(&work->weaponGeometryPointer)));
}

// Exact port of compareFloatY (PREVIEW GAMECORE 0x401BE3B0)
// Name invented: not in the binary
inline int compareFloatY(const void* a, const void* b) {
    const std::uint8_t* const ea = *reinterpret_cast<const std::uint8_t* const*>(a);          // 401be3b0
    const std::uint8_t* const eb = *reinterpret_cast<const std::uint8_t* const*>(b);          // 401be3b4
    const float ka = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(ea)->yaw;  // 401be3b8
    const float kb = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(eb)->yaw;  // 401be3bc
    return (kb < ka) ? 1 : -1;                                                                // 401be3c0..cc
}

// Exact port of collectActiveEntriesByFlag (PREVIEW GAMECORE 0x401BE158)
// Name invented: not in the binary
// UPGRADED: mods -- collectActiveEntriesByFlag is hookable
inline void collectActiveEntriesByFlag(std::int32_t* outCount, std::uint8_t** candidates, std::uint8_t* base) {
    AOM_MOD_HOOK(collectActiveEntriesByFlag, outCount, candidates, base);
    std::uint8_t* entry =
        reinterpret_cast<std::uint8_t*>(reinterpret_cast<CameraTargetVisibleAngleManager*>(base)->entries);  // 401be164
    *outCount = 0;                                                                                           // 401be168
    std::int32_t i = 19;                                                                                     // 401be170
    do {
        if (reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(entry)->visible == 1) {  // 401be178/17c
            candidates[*outCount] = entry;                                                         // 401be184..190
            *outCount += 1;                                                                        // 401be194..19c
        }
        --i;                                        // 401be180 (delay slot)
        entry += sizeof(CameraTargetVisibleAngle);  // 401be1a4 (delay slot)
    } while (i >= 0);  // 401be1a0 bgez

    // 401be1a8..401be1c0: the tail `j qsort` (R_MIPS_26 sym 'qsort', a sect-0 runtime import).
    // a0 = candidates, a1 = *outCount, a2 = element size, a3 = the 0x401BE3B0 comparator.
    ::manager::qsort(candidates, static_cast<std::size_t>(*outCount), sizeof(std::uint8_t*), &compareFloatY);
}

}  // namespace gamecore
