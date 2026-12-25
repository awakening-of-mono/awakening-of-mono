#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/kernel.h"                // isysLetterObjDiscardLetterAll / iosJumpRecoverPoint
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

static constexpr std::uintptr_t SCR_EXEC_GBASE = cell::gamecore::gcGlobalVar;  // s0 base (lui 0x4023/-15120)
static constexpr std::uintptr_t SCR_EXEC_FREEZE_FLAG =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, pauseGame));  // +0x1ac early-return flag
static constexpr std::uintptr_t SCR_EXEC_CLIP_DIST =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, animeTime));  // +0x188 clip distance param
static constexpr std::uintptr_t SCR_EXEC_CLIP_FALLBACK =
    (cell::gamecore::gcGlobalVar +
     offsetof(::gamecore::GcGlobalVar, animeDelta));  // +0x190 taken when the clip is negative
static constexpr std::uintptr_t SCR_EXEC_PREPROC_SCALE =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, gameTime));  // +0x178 preprocess scale
static constexpr std::uintptr_t SCR_EXEC_LWS_STRUCT =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, frameCameraPos));  // +0x370 LWS-orient struct

namespace gamecore {
inline uint32_t StageManagerCheckAreaExist(const float* position);
inline int SCRGetGetGeometryPointerLegalParentObj(::manager::GeometryPointer* geometry);
}  // namespace gamecore

namespace manager {
void FlushRequestViewIntervalClip(std::int32_t obj);
float ViewIntervalClip(std::uint32_t charObj, std::int32_t targetObj, float v);
void ExecCharaGeometry(std::int64_t charObj, void* viewPos);
std::int64_t ExecCharaGeometryPreprocess(float val1, float dt, float val3, std::intptr_t obj);
void ExecCharaGeometryPostprocess(std::int64_t objHandle);
std::int64_t ExecScriptLwsOrientClass(float frame, std::int32_t lwsObj, std::int32_t cameraObj, float invFrame,
                                      const float* orientVec);
}  // namespace manager

// Exact port of execObjectWithNonTaskSwitch (RETAIL GAMECORE 0x401942C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186F08 -- a negative ViewIntervalClip result falls back to the +0x190 cell
// UPGRADED: mods -- execObjectWithNonTaskSwitch is hookable
inline void execObjectWithNonTaskSwitch(void* obj) {
    AOM_MOD_HOOK(execObjectWithNonTaskSwitch, obj);
    std::uint32_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<std::uintptr_t>(obj))->type;

    // Fixed-address GAMECORE globals (1:1 PS2 arena reads — see SCR_EXEC_* above).
    const std::int32_t freezeFlag = *reinterpret_cast<std::int32_t*>(SCR_EXEC_FREEZE_FLAG);
    const float clipDist = *reinterpret_cast<float*>(SCR_EXEC_CLIP_DIST);

    if (objType == 9) {
        if (freezeFlag != 0) {
            ::manager::FlushRequestViewIntervalClip(
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
            std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
            ::manager::ViewIntervalClip(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                        static_cast<std::int32_t>(camera), clipDist);
            ::kernel::isysLetterObjDiscardLetterAll(
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
            return;
        }

        ::manager::CharacterClass* entity =
            ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));  // a0 is still the entry object
        std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
        std::uintptr_t result = 0;
        float viewInterval =
            ::manager::ViewIntervalClip(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                        static_cast<std::int32_t>(camera), clipDist);
        if (viewInterval < 0.0f)  // 0x40194398 c.olt.s / bc1tl
            viewInterval = *reinterpret_cast<float*>(SCR_EXEC_CLIP_FALLBACK);

        if (entity->visible != 0) {
            ::manager::CharacterClass* playerCtx = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));
            bool skipPreprocess = false;
            if (playerCtx->checkAreaExist != 0) {
                ::manager::LayoutClass* objData = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
                std::uint32_t areaExists = ::gamecore::StageManagerCheckAreaExist(
                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(objData->posPtr.addr)));
                if (areaExists == 0 && entity->characterType != ::manager::kCharacterTypeColossus) {
                    void* objData2 = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
                    ::manager::LayoutClass* const objData2Obj = reinterpret_cast<::manager::LayoutClass*>(objData2);
                    bool typeOk = false;
                    if (objData2 != nullptr) {
                        if (objData2Obj->hasGeometryPointer != 0) {
                            int parentObj =
                                ::gamecore::SCRGetGetGeometryPointerLegalParentObj(&objData2Obj->geometryPointer);
                            if (parentObj != 0) {
                                std::uint8_t parentType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(
                                                              static_cast<std::uint32_t>(parentObj))
                                                              ->type;
                                typeOk = true;
                                if (parentType != 0xd) {
                                    if (parentType < 0xe) {
                                        if (parentType == objType) {
                                            typeOk = true;
                                        } else {
                                            typeOk = false;
                                        }
                                    } else if (parentType == 0x16) {
                                        typeOk = true;
                                    } else {
                                        typeOk = false;
                                    }
                                }
                            }
                        }
                    }
                    // The sync mode is a byte in retail (a word in preview).
                    if (!typeOk && entity->syncMode != ::manager::kSyncModeNormal && entity->demoMotionMode != 1 &&
                        entity->characterType != 0xb) {
                        skipPreprocess = true;
                    }
                }
            }
            if (!skipPreprocess) {
                float invViewInterval = ::vu0::ps2_div(1.0f, viewInterval);
                const float preprocScale = *reinterpret_cast<float*>(SCR_EXEC_PREPROC_SCALE);
                result = static_cast<std::uintptr_t>(::manager::ExecCharaGeometryPreprocess(
                    preprocScale, viewInterval, invViewInterval, reinterpret_cast<std::intptr_t>(obj)));
            }
        }

        if (result != 0) {
            ::manager::CharacterClass* playerCtx2 = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));
            ::manager::ExecCharaGeometry(static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                         reinterpret_cast<void*>(SCR_EXEC_LWS_STRUCT));
            ::manager::LayoutClass* objData3 = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
            std::uint32_t area = ::gamecore::StageManagerCheckAreaExist(
                ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(objData3->posPtr.addr)));
            playerCtx2->areaExist = static_cast<std::uint8_t>(area);
        }
        ::manager::ExecCharaGeometryPostprocess(static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(obj)));
        ::kernel::isysLetterObjDiscardLetterAll(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
        return;
    }

    if (objType == 0x16) {
        if (freezeFlag != 0) {
            ::manager::FlushRequestViewIntervalClip(
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
            std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
            ::manager::ViewIntervalClip(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                        static_cast<std::int32_t>(camera), clipDist);
        } else {
            std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
            float viewInterval =
                ::manager::ViewIntervalClip(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                            static_cast<std::int32_t>(camera), clipDist);
            if (viewInterval < 0.0f)  // 0x40194578 c.olt.s / bc1tl
                viewInterval = *reinterpret_cast<float*>(SCR_EXEC_CLIP_FALLBACK);
            std::uintptr_t camera2 = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
            float invViewInterval = ::vu0::ps2_div(1.0f, viewInterval);
            ::manager::ExecScriptLwsOrientClass(viewInterval,
                                                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                                static_cast<std::int32_t>(camera2),  // 401945b4 a0 = obj, a1 = camera
                                                invViewInterval, reinterpret_cast<const float*>(SCR_EXEC_LWS_STRUCT));
        }
        ::kernel::isysLetterObjDiscardLetterAll(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))));
        return;
    }

    // 0x40194324 j iosJumpRecoverPoint: a1 is not written; the group walk's ForFirst/ForNext leave it 0.
    ::kernel::iosJumpRecoverPoint(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strExecObjectUnsupportedErr)),
        static_cast<const char*>(nullptr));
}
