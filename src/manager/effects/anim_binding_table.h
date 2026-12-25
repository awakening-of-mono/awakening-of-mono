#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../link/canonical_decls.h"  // ::kernel::iosMallocAlign and friends
#include "../animation/object_animation_frame_struct.h"
#include "wind_emitter_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include <cstdio>  // buildAnimBindingTable per-entry resolve diag (AOM_DIAG_DEMOOP1)
#include <cstdlib>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// External global
extern int32_t DldSysUndefSymbol;

// External functions
int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h
// Forward decls for two same-file helpers used by buildAnimBindingTable BEFORE their definitions
// below (fixes C3861 use-before-declared when this header is compiled standalone).
inline int SearchJudgeVolumeByName(uint32_t* sheetRef, uint64_t name);
inline uint32_t* get_camera_lws_animation_parameter_by_name(std::int32_t sheetRef, uint64_t name);
extern "C" int64_t SearchLayoutObjDefByName(int32_t param1, uint32_t param2);
extern "C" uint32_t SearchScriptLayoutObjDefByName(int32_t param1, uint32_t param2);
extern "C" uint32_t SearchLwsOrientObjDefByName(int32_t param1, uint32_t param2);
extern "C" uint32_t* get_particle_effect_id_by_name(int32_t param1, uint32_t param2);
extern "C" int32_t is_loop_particle(uint32_t* sheet);
extern "C" uint32_t* GetDamageDefByName(int32_t param1, uint32_t param2);
// Exact port of get_wind_effect_data (PREVIEW MANAGER 0x402bfc28):
// UPGRADED: mods -- get_wind_effect_data is hookable
inline uint32_t* get_wind_effect_data(int32_t sheetRef, uint32_t effectName) {
    AOM_MOD_HOOK(get_wind_effect_data, sheetRef, effectName);
    if (sheetRef == 0) {
        return nullptr;
    }

    uint32_t* structPtr = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetRef));

    // Load offset and dereference to get base pointer
    uint32_t offset = *structPtr & ::kernel::ps2mem::kBackRefOffsetMask;
    int basePtr = 0;
    if (offset != 0) {
        basePtr = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(structPtr) - offset);
    }

    // Check for null or sentinel
    if (basePtr == 0 || basePtr == DldSysUndefSymbol) {
        return nullptr;
    }

    // Load count and array pointer
    int count =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(basePtr))->count);
    int arrayBase = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(basePtr))->dataAdrs);

    if (count <= 0) {
        return nullptr;
    }

    // Search array
    uint8_t* entry = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(arrayBase));
    for (int i = 0; i < count; i++) {
        const char* entryName =
            ::kernel::ps2mem::ps2ptr<const char>(reinterpret_cast<const SWindEffectData*>(entry)->name);

        std::int32_t cmpResult =
            ::manager::strcmp(entryName, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(effectName)));
        if (cmpResult == 0) {
            return reinterpret_cast<uint32_t*>(entry);
        }

        entry += 0x18;  // Stride 24 bytes
    }

    return nullptr;
}
extern "C" int64_t is_eternal_wind(uint32_t* param);
extern "C" int64_t is_loop_camera_lws_animation(uint32_t* param);
extern "C" uint32_t* GetAttributeRelationEffectDefByName(uint32_t* out, int32_t param1, uint32_t param2);
extern "C" uint32_t* GetAnimationEffectDefByName(int32_t param1, uint32_t param2);
extern "C" uint32_t* GetCollisionDetectEffectWaterOnlyDefByName(int32_t param1, uint32_t param2);
extern "C" uint32_t* get_camera_region_resource_id_by_name(int32_t param1, uint32_t param2);

// Exact port of buildAnimBindingTable (PREVIEW MANAGER 0x4023BDC8)
// Name invented: not in the binary
// UPGRADED: mods -- buildAnimBindingTable is hookable
inline void buildAnimBindingTable(int32_t* animObjDef, uint32_t* createdObj) {
    AOM_MOD_HOOK(buildAnimBindingTable, animObjDef, createdObj);
    int32_t searchBase;
    uint32_t entryName;
    uint32_t elemTable;
    uint32_t startFrameCount;
    uint32_t startFrameData;
    uint32_t trackType;
    uint32_t refWord;
    uint32_t refBackOfs;
    int32_t objDefAddr;
    int32_t sheetAddr;
    int32_t startFrameRec;
    int32_t nodesLeft;
    uint32_t backOfs;
    uint32_t scriptDef;
    uint32_t elemFlags;
    int32_t triggerSheet;
    int32_t triggerCount;
    int32_t scanLeft;
    int32_t judgeIdx;
    uint32_t foundDef;
    int64_t searchResult;
    uint32_t* refField;
    uint32_t* defClass;
    uint32_t* elem;
    uint32_t* nameCursor;
    int32_t listSheet;
    int32_t triggersLeft;
    int32_t nodeIdx;
    uint32_t attrName;
    int32_t animRes;
    uint32_t* srcEntries;
    uint32_t* srcEntry;

    animRes = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(static_cast<uint32_t>(*animObjDef))->resource);
    defClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(createdObj)->type == ::kernel::kAnimationDefObj) {
        defClass = createdObj + 7;
    }
    const ::manager::AnimObjResource* const animResObj =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(animRes));
    srcEntries = ::kernel::ps2mem::ps2ptr<uint32_t>(animResObj->nodeRecs);
    *defClass = static_cast<uint32_t>(animResObj->nodeCount);
    elemTable = static_cast<uint32_t>(
        reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(*createdObj, animResObj->nodeCount * 0xc, 4)));
    defClass[6] = elemTable;
    reinterpret_cast<AnimationDefClass*>(defClass)->playMode = static_cast<int16_t>(
        ::kernel::ps2mem::ps2ptr<ScriptAnimationObjDef>(static_cast<uint32_t>(animObjDef[1]))->playMode);
    reinterpret_cast<AnimationDefClass*>(defClass)->altPlayMode = static_cast<int16_t>(
        ::kernel::ps2mem::ps2ptr<ScriptAnimationObjDef>(static_cast<uint32_t>(animObjDef[1]))->altPlayMode);
    objDefAddr = animObjDef[1];
    defClass[5] = objDefAddr;
    refField = ::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<uint32_t>(objDefAddr + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, startFrameGroupRef))));
    backOfs = *refField & ::kernel::ps2mem::kBackRefOffsetMask;
    if (backOfs == 0) {
        sheetAddr = 0;
    } else {
        sheetAddr = *::kernel::ps2mem::ps2ptr<int32_t>((int32_t)(std::uintptr_t)refField - backOfs);
    }
    if (sheetAddr == 0) {
        startFrameCount = 0;
    } else if (sheetAddr == DldSysUndefSymbol) {
        startFrameCount = 0;
    } else {
        startFrameCount = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))->count;
    }
    defClass[2] = startFrameCount;
    refField = ::kernel::ps2mem::ps2ptr<uint32_t>(
        defClass[5] + static_cast<uint32_t>(offsetof(ScriptAnimationObjDef, startFrameGroupRef)));
    backOfs = *refField & ::kernel::ps2mem::kBackRefOffsetMask;
    if (backOfs == 0) {
        sheetAddr = 0;
    } else {
        sheetAddr = *::kernel::ps2mem::ps2ptr<int32_t>((int32_t)(std::uintptr_t)refField - backOfs);
    }
    if (sheetAddr == 0) {
        startFrameData = 0;
    } else if (sheetAddr == DldSysUndefSymbol) {
        startFrameData = 0;
    } else {
        startFrameData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr))->dataAdrs;
    }
    defClass[3] = startFrameData;
    refField = ::kernel::ps2mem::ps2ptr<uint32_t>(
        defClass[5] + static_cast<uint32_t>(offsetof(ScriptAnimationObjDef, startFrameGroupRef)));
    refWord = *refField;
    refBackOfs = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
    if (refBackOfs == 0) {
        sheetAddr = 0;
    } else {
        sheetAddr = *::kernel::ps2mem::ps2ptr<int32_t>((int32_t)(std::uintptr_t)refField - refBackOfs);
    }
    if ((sheetAddr == 0) || (sheetAddr == DldSysUndefSymbol)) {
        startFrameRec = 0;
    } else {
        const ::kernel::SheetHeader* const startFrames =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr));
        startFrameRec = static_cast<int32_t>(startFrames->dataAdrs) +
                        (refWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                            static_cast<int32_t>(startFrames->type->recordSize);
    }
    defClass[4] = startFrameRec;
    elem = ::kernel::ps2mem::ps2ptr<uint32_t>(defClass[6]);
    srcEntry = srcEntries;
    nodesLeft = animResObj->nodeCount;
    searchBase = animObjDef[1];

    do {
        nodesLeft = nodesLeft + -1;
        if (nodesLeft == -1) {
            return;
        }
        foundDef = 0;
        trackType = *srcEntry;
        entryName = srcEntry[1];
        *elem = trackType;
        reinterpret_cast<AnimationDefElement*>(elem)->infinitePart = 0;
        reinterpret_cast<AnimationDefElement*>(elem)->byte09 = 0;
        reinterpret_cast<AnimationDefElement*>(elem)->half0A = 0;

        bool elemStored = false;  // the arm stored elem[1] itself (elemDone)
        switch (trackType) {
        case kAnimTrackLayoutObj:
        case kAnimTrackLayoutObjDissolve:
            searchResult = SearchLayoutObjDefByName(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, layoutObjDefGroupRef)), entryName);
            if (searchResult == 0) {
                scriptDef = SearchScriptLayoutObjDefByName(
                    searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, scriptLayoutObjDefGroupRef)),
                    entryName);
                if (scriptDef == 0) {
                    scriptDef = SearchLwsOrientObjDefByName(
                        searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, lwsOrientObjDefGroupRef)),
                        entryName);
                    foundDef = 0;
                    if (scriptDef != 0) {
                        foundDef = ::kernel::ps2mem::toMasked(scriptDef) | kAnimDefSubobjLwsOriParent;
                    }
                } else {
                    foundDef = ::kernel::ps2mem::toMasked(scriptDef) | kAnimDefSubobjSclayParent;
                }
                break;
            }
            elem[1] = ::kernel::ps2mem::toMasked((uint32_t)(int32_t)searchResult);
            elemStored = true;
            break;

        case kAnimTrackParticle:
        case kAnimTrackParticleDissolve:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(get_particle_effect_id_by_name(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, particleEffectGroupRef)),
                entryName)));
            if (foundDef == 0) {
                elem[1] = 0;
            } else {
                searchResult = is_loop_particle(::kernel::ps2mem::ps2ptr<uint32_t>(foundDef));
                if (searchResult == 1) {
                    reinterpret_cast<AnimationDefElement*>(elem)->infinitePart = 1;
                    break;
                }
                elem[1] = foundDef;
            }
            elemStored = true;
            break;

        case kAnimTrackDamage:
        case ::manager::kAnimTrackDamageCylinder:
        case ::manager::kAnimTrackDamageBox:
        case ::manager::kAnimTrackDamageVolumeShape:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetDamageDefByName(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, damageDefGroupRef)), entryName)));
            break;

        case kAnimTrackWind:
        case kAnimTrackWindVolumeShape:
        case kAnimTrackWindBox:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(get_wind_effect_data(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, windEffectGroupRef)), entryName)));
            if (foundDef != 0) {
                searchResult = is_eternal_wind(::kernel::ps2mem::ps2ptr<uint32_t>(foundDef));
                if (searchResult != 0) {
                    reinterpret_cast<AnimationDefElement*>(elem)->infinitePart = 1;
                }
                break;
            }
            elem[1] = 0;
            elemStored = true;
            break;

        case ::manager::kAnimTrackLight:
            foundDef = 1;
            break;

        case kAnimTrackCameraVibration:
            foundDef =
                static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(get_camera_lws_animation_parameter_by_name(
                    searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, cameraLwsAnimationGroupRef)),
                    entryName)));
            if (foundDef != 0) {
                searchResult = is_loop_camera_lws_animation(::kernel::ps2mem::ps2ptr<uint32_t>(foundDef));
                if (searchResult != 0) {
                    reinterpret_cast<AnimationDefElement*>(elem)->infinitePart = 1;
                }
                break;
            }
            elem[1] = 0;
            elemStored = true;
            break;

        case kAnimTrackLwsTrigger:
            refField = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, lwsTriggerRef))));
            backOfs = *refField & ::kernel::ps2mem::kBackRefOffsetMask;
            if (backOfs == 0) {
                triggerSheet = 0;
            } else {
                triggerSheet = *::kernel::ps2mem::ps2ptr<int32_t>((int32_t)(std::uintptr_t)refField - backOfs);
            }
            if (triggerSheet == 0) {
                triggerCount = 0;
            } else if (triggerSheet == DldSysUndefSymbol) {
                triggerCount = 0;
            } else {
                triggerCount = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(triggerSheet))->count);
            }
            backOfs = *refField & ::kernel::ps2mem::kBackRefOffsetMask;
            if (backOfs == 0) {
                listSheet = 0;
            } else {
                listSheet = *::kernel::ps2mem::ps2ptr<int32_t>((int32_t)(std::uintptr_t)refField - backOfs);
            }
            if (listSheet == 0) {
                foundDef = 0;
            } else if (listSheet == DldSysUndefSymbol) {
                foundDef = 0;
            } else {
                foundDef = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(listSheet))->dataAdrs;
            }
            triggersLeft = triggerCount + -1;
            {
                bool matched = false;
                if (triggerCount != 0) {
                    do {
                        searchResult = ::manager::strcmp(
                            reinterpret_cast<const char*>(
                                static_cast<uintptr_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(foundDef))),
                            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(entryName)));
                        triggersLeft = triggersLeft + -1;
                        if (searchResult == 0) {
                            matched = true;
                            break;
                        }
                        foundDef = foundDef + 0x1d * sizeof(uint32_t);
                    } while (triggersLeft != -1);
                }
                if (!matched)
                    foundDef = 0;
            }
            break;

        case kAnimTrackEffectSe:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetAnimationEffectDefByName(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, seEffectGroupRef)), entryName)));
            if (foundDef != 0) {  // markLoopIfFound, shared with the camera-region case
                *(uint8_t*)(elem + 2) = 1;
            }
            break;

        // A miss falls through: water-only -> effect particle -> water enter/leave.
        case ::manager::kAnimTrackWaterOnlyEffect:
            foundDef =
                static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetCollisionDetectEffectWaterOnlyDefByName(
                    searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, waterOnlyEffectGroupRef)),
                    entryName)));
            if (foundDef != 0) {
                reinterpret_cast<AnimationDefElement*>(elem)->placeOnSurface.noDirectRay = 1;
                break;
            }
            [[fallthrough]];

        case kAnimTrackEffectParticle:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetAttributeRelationEffectDefByName(
                &attrName,
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, attributeRelationEffectGroupRef)),
                entryName)));
            if (foundDef != 0) {
                nodeIdx = 0;
                scanLeft = animResObj->nodeCount;
                nameCursor = srcEntries;
                while (scanLeft = scanLeft + -1, scanLeft != -1) {
                    searchResult = ::manager::strcmp(
                        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(nameCursor[1])),
                        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(attrName)));
                    if (searchResult == 0) {
                        elem[2] = elem[2] & ((1u << kAnimDefEffectChildShift) - 1u) | nodeIdx
                                                                                          << kAnimDefEffectChildShift;
                        break;
                    }
                    nodeIdx = nodeIdx + 1;
                    nameCursor = nameCursor + 3;
                }
                elemFlags = elem[2];
                elem[2] = elemFlags | kAnimDefEffectFromChild;
                break;
            }
            [[fallthrough]];

        case ::manager::kAnimTrackWaterEnterEffect:
        case ::manager::kAnimTrackWaterLeaveEffect:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(GetAnimationEffectDefByName(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, animationEffectGroupRef)),
                entryName)));
            break;

        case ::manager::kAnimTrackCameraRegionSphere:
        case ::manager::kAnimTrackCameraRegionBox:
        case ::manager::kAnimTrackCameraRegionCylinder:
        case ::manager::kAnimTrackCameraRegionEllipsoid:
            foundDef = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(get_camera_region_resource_id_by_name(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, cameraRegionGroupRef)), entryName)));
            if (foundDef != 0) {
                *(uint8_t*)(elem + 2) = 1;
            }
            break;

        case ::manager::kAnimTrackJudgeVolumeShape:
        case ::manager::kAnimTrackMotionNodeLayout:
            judgeIdx = SearchJudgeVolumeByName(
                ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(
                    searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, judgeVolumeGroupRef)))),
                entryName);
            foundDef = static_cast<uint32_t>(judgeIdx + 1);
            break;

        default:
            break;
        }

        if (!elemStored)
            elem[1] = foundDef;
        if (AOM_DBG_ON(DiagDemoop1)) {
            const char* nm = (::kernel::ps2mem::isRegionReachable(entryName))
                                 ? reinterpret_cast<const char*>(static_cast<uintptr_t>(entryName))
                                 : "(non-resident)";
            // Decode the +0x28 layout-obj-def search group's packed-ref (same as SearchLayoutObjDefByName):
            // packed=*(grp); back=packed&0x3ffff; module=*(grp-back); count=*(module+0xc). count==0 =>
            // the group is EMPTY on host (streaming/registration gap); count>0 => populated (name-format gap).
            uint32_t grpAddr = static_cast<uint32_t>(
                searchBase + static_cast<int32_t>(offsetof(ScriptAnimationObjDef, layoutObjDefGroupRef)));
            uint32_t packed = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(static_cast<int32_t>(grpAddr)));
            uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
            uint32_t module =
                back ? *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(static_cast<int32_t>(grpAddr - back)))
                     : 0;
            int32_t gcount = (module != 0 && static_cast<int32_t>(module) != DldSysUndefSymbol)
                                 ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->count)
                                 : 0;
            AOM_DBG_ERR("[bind-entry] type=%u name='%.31s' -> motionRef=0x%08x active=%u  "
                        "[grp+0x28=0x%08x packed=0x%08x module=0x%08x count=%d]\n",
                        trackType, nm, elem[1], static_cast<unsigned>(*(uint8_t*)(elem + 2)), grpAddr, packed, module,
                        gcount);
        }
        elem = elem + 3;
        srcEntry = srcEntry + 3;
    } while (true);
}

struct AnimationClass;
::manager::AnimationClass* GetAnimationClass(uint8_t* obj);

// Exact port of SearchJudgeVolumeByName (PREVIEW MANAGER 0x4026cb80)
// UPGRADED: mods -- SearchJudgeVolumeByName is hookable
inline int SearchJudgeVolumeByName(uint32_t* sheetRef, uint64_t name) {
    AOM_MOD_HOOK(SearchJudgeVolumeByName, sheetRef, name);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sheetRef));
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    const int32_t count = (base != 0 && base != undef)
                              ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count)
                              : 0;  // 400bcbdc
    base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
    uint32_t nameSlot = 0;
    if (base != 0 && base != undef)
        nameSlot = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    if (count <= 0)
        return -1;
    for (int32_t i = 0; i < count; ++i, nameSlot += 4) {
        if (::manager::strcmp(ps2ptr<const char>(*ps2ptr<uint32_t>(nameSlot)),  // jal strcmp (0x400bcc54)
                              reinterpret_cast<const char*>(static_cast<uintptr_t>(name))) == 0)
            return i;
    }
    return -1;
}

// Exact port of get_camera_lws_animation_parameter_by_name (RETAIL MANAGER 0x402E8F30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DACF8 -- the parameter records are 0xC8 bytes (preview 0xDC)
// UPGRADED: mods -- get_camera_lws_animation_parameter_by_name is hookable
inline uint32_t* get_camera_lws_animation_parameter_by_name(std::int32_t sheetRef, uint64_t name) {
    AOM_MOD_HOOK(get_camera_lws_animation_parameter_by_name, sheetRef, name);
    namespace pm = ::kernel::ps2mem;
    if (sheetRef == 0)
        return nullptr;
    const uint32_t at = static_cast<uint32_t>(sheetRef);
    auto container = [&]() -> uint32_t {
        const uint32_t b = *pm::ps2ptr<uint32_t>(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t o = b ? *pm::ps2ptr<uint32_t>(at - b) : 0u;
        return (o != 0 && o != static_cast<uint32_t>(DldSysUndefSymbol)) ? o : 0u;
    };
    uint32_t rec = container() ? pm::ps2ptr<::kernel::SheetHeader>(container())->dataAdrs : 0u;
    for (int32_t i = 0;
         i < (container() ? static_cast<int32_t>(pm::ps2ptr<::kernel::SheetHeader>(container())->count) : 0);
         ++i, rec += 200) {
        if (::manager::strcmp(pm::ps2ptr<const char>(*pm::ps2ptr<uint32_t>(rec)),
                              reinterpret_cast<const char*>(static_cast<uintptr_t>(name))) == 0)
            return pm::ps2ptr<uint32_t>(rec);
    }
    return nullptr;
}

}  // namespace manager

#if !defined(AOM_GWED_SKIP_TAIL)
#include "../animation/animation.h"
#endif
// === end transitional wrapper ===
