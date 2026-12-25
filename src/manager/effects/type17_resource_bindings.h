#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../nico/lwsorient_res_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../animation/script_lwsorient_obj_def_struct.h"
#include "../sprite/sprite_class_struct.h"
#include "../sprite/script_sprite_rec_struct.h"

namespace manager {

// `_isysCreateObj` and `isysSetObjImmediateDeleteFunc` were re-declared here, with C linkage and
// a `long` return, against a `uint64_t`-returning C++ canon. Both are redundant: the canonical
// declarations are already in this TU.

extern int32_t DldSysUndefSymbol;

inline uint32_t* get_camera_lws_animation_parameter_by_name(std::int32_t sheetRef, uint64_t name);

// Exact port of initType17ResourceBindings (PREVIEW MANAGER 0x4028AA18)
// Name invented: not in the binary
// UPGRADED: mods -- initType17ResourceBindings is hookable
//   Initializes type-0x17 object resource bindings from a packed definition list.
//   Resolves a packed ref from createArgs+8+0x10, allocates count*12 bytes at obj+0x54,
//   then dispatches by binding type through the 48-entry table at 0x40318e80.
inline void initType17ResourceBindings(uint8_t* createArgs, uint8_t* obj) {
    AOM_MOD_HOOK(initType17ResourceBindings, createArgs, obj);
    const std::uintptr_t type17Base =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientDefObj)
            ? reinterpret_cast<std::uintptr_t>(&reinterpret_cast<::manager::ScriptLwsOrientDefObj*>(obj)->definfo20)
            : 0u;
    const ::manager::ScriptLwsOrientDefCreateArgs* const args =
        reinterpret_cast<const ::manager::ScriptLwsOrientDefCreateArgs*>(createArgs);
    uint32_t* defRoot = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(args->resourceObj));  // 400daa48
    uint8_t* defHeader = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(           // 400daa50
        reinterpret_cast<const ::manager::AnimObjModule*>(defRoot)->resource));
    uint32_t allocRoot = args->segDef;
    uint32_t count = GetLwsOrientNodeNum(static_cast<int32_t>(
        static_cast<std::uintptr_t>(reinterpret_cast<const ::manager::AnimObjModule*>(defRoot)->resource)));
    uint8_t* packedRef = reinterpret_cast<uint8_t*>(
        &reinterpret_cast<::manager::ScriptLwsorientObjDef*>(static_cast<uintptr_t>(allocRoot))->nodesRef);
    uint32_t* list = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(  // 400daa60
        reinterpret_cast<const ::manager::AnimObjResource*>(defHeader)->nodeRecs));

    uint32_t refOffset = *reinterpret_cast<uint32_t*>(packedRef) & ::kernel::ps2mem::kBackRefOffsetMask;
    uint8_t* resolved = nullptr;
    if (refOffset != 0) {
        resolved = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 400daa94
            *reinterpret_cast<uint32_t*>(packedRef - refOffset)));
    }

    uint8_t* resourceBase = nullptr;
    if (resolved != nullptr &&
        resolved != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol)))) {
        resourceBase = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 400daab4
            reinterpret_cast<const ::kernel::SheetHeader*>(resolved)->dataAdrs));
    }

    uint8_t* entries =
        reinterpret_cast<uint8_t*>(::kernel::iosMallocAlign(*reinterpret_cast<uint32_t*>(obj), count * 0x0c, 0x10));
    ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientDefinfo>(type17Base)->optionNodes =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entries));  // 400daad4

    if (resourceBase == nullptr || count == 0) {
        return;
    }

    for (uint32_t i = 0; i < count; ++i, list += 3, entries += 0x0c) {
        uint32_t type = list[0];
        ::manager::ScriptLwsOriOptionNode* const outNode =
            reinterpret_cast<::manager::ScriptLwsOriOptionNode*>(entries);
        uint32_t* outFlag = reinterpret_cast<uint32_t*>(&outNode->persistent);
        uint32_t* outType = reinterpret_cast<uint32_t*>(&outNode->type);
        uint32_t* outValue = &outNode->resource;

        *outFlag = 0;
        *outType = type;

        // 0x400dac2c `sw s0,8(s1)` -- s0 is v0 of whichever switch arm ran, so this is the
        // integer each *ByName returns, not a pointer. `list[1]` (0x400daae8 `lw a1,4(s4)`)
        // is a name string, loaded once per iteration and passed as a1 to every arm.
        int32_t value = 0;
        const char* const entryName = reinterpret_cast<const char*>(static_cast<uintptr_t>(list[1]));
        switch (type) {
        case ::manager::kAnimTrackLayoutObj:
        case ::manager::kAnimTrackLayoutObjDissolve:
            value = static_cast<int32_t>(
                SearchLayoutObjDefByName(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                             resourceBase + offsetof(::manager::LwsorientRes, layoutObjDefs))),
                                         list[1]));
            break;
        case ::manager::kAnimTrackParticle:
        case ::manager::kAnimTrackParticleDissolve:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                get_particle_effect_id_by_name(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                   resourceBase + offsetof(::manager::LwsorientRes, particleEffects))),
                                               list[1])));
            if (value != 0 && is_loop_particle(reinterpret_cast<uint32_t*>(
                                  static_cast<uintptr_t>(static_cast<uint32_t>(value)))) == 1) {
                *outFlag = 1;
            }
            break;
        case ::manager::kAnimTrackDamage:
        case ::manager::kAnimTrackDamageCylinder:
        case ::manager::kAnimTrackDamageBox:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::manager::GetDamageDefByName(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                  resourceBase + offsetof(::manager::LwsorientRes, damageDefs))),
                                              static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entryName)))));
            break;
        case ::manager::kAnimTrackWind:
        case ::manager::kAnimTrackWindVolumeShape:
        case ::manager::kAnimTrackWindBox:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                get_wind_effect_data(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                         resourceBase + offsetof(::manager::LwsorientRes, windEffects))),
                                     list[1])));
            if (value != 0 && is_eternal_wind(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(value))) != 0) {
                *outFlag = 1;
            }
            break;
        case ::manager::kAnimTrackLight:
        case ::manager::kAnimTrackSubobjSprit:
            value = 1;
            break;
        case ::manager::kAnimTrackCameraVibration:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(get_camera_lws_animation_parameter_by_name(
                static_cast<std::int32_t>(
                    reinterpret_cast<intptr_t>(resourceBase + offsetof(::manager::LwsorientRes, cameraLwsAnimations))),
                list[1])));
            if (value != 0 && is_loop_camera_lws_animation(reinterpret_cast<uint32_t*>(
                                  static_cast<uintptr_t>(static_cast<uint32_t>(value)))) != 0) {
                *outFlag = 1;
            }
            break;
        case 8:
        case ::manager::kAnimTrackSubobjRoot:
        case ::manager::kAnimTrackFogColBall:
        case ::manager::kAnimTrackFogColBox:
        case ::manager::kAnimTrackFogAnim:
        case ::manager::kAnimTrackFogColBallFlag4:
        case ::manager::kAnimTrackFogColBoxFlag4:
        case ::manager::kAnimTrackFogColBallDirectional:
        case ::manager::kAnimTrackFogColBoxDirectional:
        case ::manager::kAnimTrackGlobalLightInRangeBall:
        case ::manager::kAnimTrackGlobalLightInRangeBox:
        case ::manager::kAnimTrackGlobalLightOutRange:
        case ::manager::kAnimTrackGlobalLightAmbient:
        case ::manager::kAnimTrackGlobalLightDistant:
        case ::manager::kAnimTrackGameLightFlag2:
        case ::manager::kAnimTrackGameLightFlag1:
        case ::manager::kAnimTrackWaterOnlyEffect:
        case ::manager::kAnimTrackWaterEnterEffect:
        case ::manager::kAnimTrackWaterLeaveEffect:
        case ::manager::kAnimTrackFogColExtent:
        case ::manager::kAnimTrackClipGameLightDirectional:
        case ::manager::kAnimTrackClipGameLightFlag8:
        case ::manager::kAnimTrackClipGameLightFlag10:
        case ::manager::kAnimTrackMaskedTrs:
        case ::manager::kAnimTrackDamageVolumeShape:
        case ::manager::kAnimTrackJudgeVolumeShape:
        case ::manager::kAnimTrackMotionNodeLayout:
            break;
        case ::manager::kAnimTrackLwsTrigger:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(getAnimationDefByName(
                reinterpret_cast<const uint32_t*>(resourceBase + offsetof(::manager::LwsorientRes, animationDefs)),
                entryName)));
            break;
        case ::manager::kAnimTrackEffectParticle:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                GetAnimationEffectDefByName(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                resourceBase + offsetof(::manager::LwsorientRes, effectParticles))),
                                            list[1])));
            break;
        case ::manager::kAnimTrackEffectSe:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                GetAnimationEffectDefByName(static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                                                resourceBase + offsetof(::manager::LwsorientRes, effectSes))),
                                            list[1])));
            break;
        case ::manager::kAnimTrackCameraRegionSphere:
        case ::manager::kAnimTrackCameraRegionBox:
        case ::manager::kAnimTrackCameraRegionCylinder:
        case ::manager::kAnimTrackCameraRegionEllipsoid:
            value = static_cast<int32_t>(reinterpret_cast<uintptr_t>(get_camera_region_resource_id_by_name(
                static_cast<int32_t>(
                    reinterpret_cast<uintptr_t>(resourceBase + offsetof(::manager::LwsorientRes, cameraRegions))),
                list[1])));
            if (value != 0) {
                *outFlag = 1;
            }
            break;
        default:
            if (type - 1 < 48) {
                break;
            }
            break;
        }

        *outValue = static_cast<uint32_t>(value);
    }
}

// Exact port of CreateScriptSpriteObj (RETAIL MANAGER 0x40299C90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F9A8 -- 135 bytes per part, class word at cls+0xCC
// UPGRADED: mods -- CreateScriptSpriteObj is hookable
//   a0 = pool, a1 = def size, a2 = the PS2 address of the 24-word create block.
inline std::int32_t CreateScriptSpriteObj(uint64_t partition, int32_t extraDataSize, uint64_t createParam) {
    AOM_MOD_HOOK(CreateScriptSpriteObj, partition, extraDataSize, createParam);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t block = static_cast<uint32_t>(createParam);
    const uint32_t setup = block + 0x3cu;  // s4
    const int32_t parts = ps2ptr<::manager::ScriptSpriteObjCreateParam>(block)->partCount * 135;
    const int32_t work = GetScriptObjWorkSize(ps2ptr<uint8_t>(setup));
    const int32_t obj = ::kernel::_isysCreateObj(static_cast<int32_t>(partition), ::kernel::kScriptSpriteObj, 0xf0,
                                                 extraDataSize + (parts + 67 + work),
                                                 static_cast<int32_t>(::kernel::name_registry::handleOf(
                                                     ::kernel::name_registry::fn::manager::DeleteScriptSpriteObj)),
                                                 0x10);
    if (obj != 0) {
        // Root-qualified: two manager:: isysSetObjImmediateDeleteFunc overloads are in this TU.
        ::kernel::isysSetObjImmediateDeleteFunc(
            obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::scriptSpriteObjImmediateDelete))));
        InitSpriteObj(obj, static_cast<int32_t>(block));
        initScriptObj(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), ps2ptr<int>(setup),
                      *ps2ptr<uint32_t>(static_cast<uint32_t>(obj)));
        const uint32_t work20 =
            (ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type == ::kernel::kScriptSpriteObj)
                ? static_cast<uint32_t>(obj) + 0x20u
                : 0u;
        *ps2ptr<uint32_t>(work20 + (offsetof(::manager::ScriptSpriteObj, sprite90.deleteFunc) -
                                    offsetof(::manager::ScriptSpriteObj, scriptClassHeader20))) =
            ps2ptr<::manager::ScriptSpriteObjCreateParam>(block)->deleteFunc;
    }
    return obj;
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
