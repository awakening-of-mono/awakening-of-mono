#pragma once
#include "game_camera_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // SCameraModeConditionParam_INSURANCE
#include <cstdint>
#include "cameraman_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "camera_control_block_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

int32_t get_mode_condition_segment_camera_place_status(int32_t* outCount, int32_t zero, int32_t placeBase);
uint32_t CAM_get_target_obj(const void* obj);
int32_t getCameraCondLayoutMode(int32_t layoutHandle);
void getCameraCondCharaKeys(int32_t* outCharaType, int32_t* outMotionKind, int32_t charaObj, int32_t etcCondWork);
int32_t is_pass_camera_etc_condition(uint32_t conditionId, int32_t etcCondWork);
void reset_game_camera_param_update_data_manager(int32_t* updateDataMgr, int32_t flag);
void set_update_data_game_camera_param_update_data_manager(int32_t floatBits, int32_t manager, int32_t zero,
                                                           int32_t segment, int32_t param3, int32_t cameraWork);

// Exact port of cameraModeMatchSegment (RETAIL GAMECORE 0x401E5F80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C7658 -- retail place status, CAM target and character-class offsets; the chara-key lookup takes the etc-condition work
// UPGRADED: mods -- cameraModeMatchSegment is hookable
inline int32_t cameraModeMatchSegment(int32_t manager, int32_t cameraWork, int32_t paramMgr, int32_t modeFilter,
                                      int32_t placeFilter, int32_t etcCondWork, int32_t targetWork) {
    AOM_MOD_HOOK(cameraModeMatchSegment, manager, cameraWork, paramMgr, modeFilter, placeFilter, etcCondWork,
                 targetWork);
    ::gamecore::CameraControlBlock* const cameraWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(cameraWork));
    int32_t segmentCount = 0;
    int32_t segments = get_mode_condition_segment_camera_place_status(
        &segmentCount, 0, cameraWork + static_cast<int>(offsetof(::gamecore::CameraControlBlock, placeStatus)));

    int32_t targetObj = CAM_get_target_obj(reinterpret_cast<const void*>(&cameraWorkObj->camTarget));
    ::manager::CharacterClass* characterClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    int32_t currentMode = getCameraCondLayoutMode(0);

    // Set up character class data if valid
    int32_t charData1[2] = {0, 0};
    int32_t charData2[2] = {0, 0};
    int32_t numCharChecks = 0;

    if (characterClass != nullptr) {
        numCharChecks = 1;
        int32_t primaryChar = characterClass->controlTarget;
        getCameraCondCharaKeys(&charData1[0], &charData2[0], primaryChar, etcCondWork);

        if (primaryChar != targetObj) {
            numCharChecks = 2;
            getCameraCondCharaKeys(&charData1[1], &charData2[1], targetObj, etcCondWork);
        }
    }

    // Loop through segments checking conditions
    for (int32_t i = 0; i < segmentCount; i++) {
        int32_t seg = segments + i * static_cast<int32_t>(sizeof(::gamecore::SCameraModeConditionParam));
        const ::gamecore::SCameraModeConditionParam* const cond =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeConditionParam>(static_cast<std::uint32_t>(seg));

        // Check mode filter
        if (cond->priority != modeFilter)
            continue;

        // Check place filter
        int32_t segPlace = cond->manageObjStatus;
        if (segPlace != placeFilter && segPlace != 1000000)
            continue;

        // Check current mode
        int32_t segMode = cond->layoutMode;
        if (segMode != currentMode && segMode != 1000000)
            continue;

        // Check character class conditions
        bool matched = false;
        for (int32_t j = 0; j < numCharChecks; j++) {
            int32_t segChar = cond->characterType;
            int32_t segCharType = cond->motionKind;

            if (segChar == charData1[j] && (segCharType == charData2[j] || segCharType == 1000000)) {
                // Check additional etc condition
                int64_t condPass = is_pass_camera_etc_condition(cond->etcCondition, etcCondWork + 0x10);
                if (condPass == 1) {
                    matched = true;
                    break;
                }
            }
        }

        if (matched) {
            reset_game_camera_param_update_data_manager(
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(manager)), 1);
            set_update_data_game_camera_param_update_data_manager(0x3f800000, manager, 0, seg, paramMgr, cameraWork);
            return 1;
        }
    }

    return 0;
}

// all three global scope
int32_t get_hit_camera_region_camera_place_status(const char* placeStatus);
int32_t get_manage_obj_camera_place_status(const char* placeStatus);
int32_t get_place_status_camera_place_status(const int32_t* placeStatus);
namespace manager {
inline bool is_parent_obj_boss_camera_region(int region);
}

// Exact port of cameraRegionMatchSegment (RETAIL GAMECORE 0x401E61D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C78A8 -- retail place status, CAM target and character-class offsets; the chara-key lookup takes the etc-condition work
// UPGRADED: mods -- cameraRegionMatchSegment is hookable
inline uint64_t cameraRegionMatchSegment(int32_t updateDataMgr, int32_t controlBlockAddr, int32_t paramMgr,
                                         int32_t priority, int32_t manageObjStatus, int32_t etcCondWork,
                                         int32_t targetWork) {
    AOM_MOD_HOOK(cameraRegionMatchSegment, updateDataMgr, controlBlockAddr, paramMgr, priority, manageObjStatus,
                 etcCondWork, targetWork);
    ::gamecore::CameraControlBlock* const controlBlock =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(controlBlockAddr));
    int32_t placeStatus = controlBlockAddr + static_cast<int>(offsetof(::gamecore::CameraControlBlock, placeStatus));
    int32_t hitRegion = get_hit_camera_region_camera_place_status(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(placeStatus)));
    bool isParentBoss = ::manager::is_parent_obj_boss_camera_region(hitRegion);
    int32_t manageObj = get_manage_obj_camera_place_status(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(placeStatus)));

    int32_t segCount = 0;
    int32_t segments = get_mode_condition_segment_camera_place_status(&segCount, 1, placeStatus);
    int32_t targetObj = CAM_get_target_obj(reinterpret_cast<const void*>(&controlBlock->camTarget));
    ::manager::CharacterClass* characterClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));
    int32_t currentMode = getCameraCondLayoutMode(manageObj);

    int32_t charData1[2] = {0, 0};
    int32_t charData2[2] = {0, 0};
    int32_t charCheckCount = 0;
    if (characterClass != nullptr) {
        charCheckCount = 1;
        int32_t primaryChar = characterClass->controlTarget;
        getCameraCondCharaKeys(&charData1[0], &charData2[0], primaryChar, etcCondWork);
        if (primaryChar != targetObj) {
            charCheckCount = 2;
            getCameraCondCharaKeys(&charData1[1], &charData2[1], targetObj, etcCondWork);
        }
    }

    for (int32_t segIndex = 0; segIndex < segCount; segIndex++) {
        int32_t seg = segments + segIndex * static_cast<int32_t>(sizeof(::gamecore::SCameraModeConditionParam));
        const ::gamecore::SCameraModeConditionParam* const cond =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeConditionParam>(static_cast<std::uint32_t>(seg));

        if (isParentBoss) {
            std::int64_t gate = cond->placeKey;
            if (gate != 0x1f0000 && gate != 0x1f8000) {
                // fast skip -- neither sentinel matched, this segment is not a candidate
                continue;
            }
        }
        // Reached directly when !isParentBoss, or after the gate above
        // matched one of its two sentinels.
        if (cond->priority != priority) {
            continue;
        }
        int32_t segPlace = cond->manageObjStatus;
        if (segPlace != manageObjStatus && segPlace != 1000000) {
            continue;
        }
        int32_t segMode = cond->layoutMode;
        if (segMode != currentMode && segMode != 1000000) {
            continue;
        }
        if (charCheckCount <= 0) {
            continue;
        }

        bool matched = false;
        for (int32_t j = 0; j < charCheckCount; j++) {
            int32_t segChar = cond->characterType;
            int32_t segCharType = cond->motionKind;
            if (segChar == charData1[j] && (segCharType == charData2[j] || segCharType == 1000000)) {
                std::int32_t condPass = is_pass_camera_etc_condition(cond->etcCondition, etcCondWork + 0x10);
                if (condPass == 1) {
                    matched = true;
                    break;
                }
            }
        }

        if (matched) {
            reset_game_camera_param_update_data_manager(
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(updateDataMgr)), 1);
            set_update_data_game_camera_param_update_data_manager(0x3f800000, updateDataMgr, 0, seg, paramMgr,
                                                                  controlBlockAddr);
            return 1;
        }
        // no match on this segment -- loop continues (segIndex++/seg+=0x48 via the for-loop)
    }

    // Fall back to cameraModeMatchSegment with the ORIGINAL seven parameters.
    return cameraModeMatchSegment(updateDataMgr, controlBlockAddr, paramMgr, priority, manageObjStatus, etcCondWork,
                                  targetWork);
}

namespace gamecore {
uint64_t cameraParamUpdateDispatcher(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
}
namespace gamecore {
uint32_t get_manage_obj_status_camera_place_status(int32_t placeStatus);
}
inline void doit_camera_etc_condition(float deltaTime, int32_t* camEtcCond, char* gameCam, char* targetWork);
namespace manager {
int32_t get_camera_lws_animation_param(uint8_t* param);
}
// link/link_globals.cpp -- gamecore:: scope. See that file for both cells' own notes.
namespace gamecore {
extern std::int32_t DldSysUndefSymbol;
}

// Exact port of cameraModeConditionMatcher (RETAIL GAMECORE 0x401E5D08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C73E8 -- retail game camera and control block; the LWS record's link word is +0x80
// UPGRADED: mods -- cameraModeConditionMatcher is hookable
inline void cameraModeConditionMatcher(void* updateDataMgr, void* controlBlock, void* gameCamera, void* paramMgr,
                                       void* targetWork) {
    AOM_MOD_HOOK(cameraModeConditionMatcher, updateDataMgr, controlBlock, gameCamera, paramMgr, targetWork);
    // gameCamera is the game camera, controlBlock its control block.
    std::int32_t gameCamAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(gameCamera));
    ::gamecore::GameCamera* const gc =
        ::kernel::ps2mem::ps2ptr<::gamecore::GameCamera>(static_cast<std::uint32_t>(gameCamAddr));
    std::int32_t updateDataMgrAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(updateDataMgr));
    std::int32_t controlBlockAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(controlBlock));
    std::int32_t paramMgrAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(paramMgr));

    std::int32_t mode = gc->curMode;
    std::int32_t lwsMode = 0;
    if (mode == ::gamecore::kGameCameraModeLwsFixedPoint) {
        lwsMode = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gc->lwsFixedPoint));
    } else if (mode == ::gamecore::kGameCameraModeLwsMovie) {
        lwsMode = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gc->lwsMovie));
    }

    std::int32_t placeStatus =
        controlBlockAddr + static_cast<int>(offsetof(::gamecore::CameraControlBlock, placeStatus));
    // The pre-call placeStatus is kept on the stack for the later get_place_status call.
    std::uint32_t manageObjStatus = ::gamecore::get_manage_obj_status_camera_place_status(placeStatus);
    ::doit_camera_etc_condition(cameraFrameDelta(), reinterpret_cast<std::int32_t*>(&gc->etcCondition),
                                reinterpret_cast<char*>(static_cast<std::uintptr_t>(gameCamAddr)),
                                reinterpret_cast<char*>(targetWork));

    bool found = false;
    if (lwsMode != 0 && ::kernel::ps2mem::ps2ptr<::gamecore::LwsAnimeModeBase>(static_cast<std::uint32_t>(lwsMode))
                                ->lwsAnimation.addr != 0) {
        // a0 = *(lwsMode+0x90) itself, and get_camera_lws_animation_param dereferences it.
        std::uint32_t lwsField =
            ::kernel::ps2mem::ps2ptr<::gamecore::LwsAnimeModeBase>(static_cast<std::uint32_t>(lwsMode))
                ->lwsAnimation.addr;
        std::int32_t lwsParam = ::manager::get_camera_lws_animation_param(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(lwsField)));
        std::uint32_t modeRefWord =
            ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<std::uint32_t>(lwsParam))
                ->modeManagerRef;
        std::uint32_t relOffset = modeRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
        std::int32_t resolved = 0;
        if (relOffset != 0) {
            resolved = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(
                lwsParam + static_cast<std::int32_t>(offsetof(::manager::SCameraLwsAnimationParam, modeManagerRef)) -
                relOffset));
        }
        if (resolved == 0 || resolved == ::gamecore::DldSysUndefSymbol) {
            resolved = 0;
        } else {
            std::int32_t idx = static_cast<std::int32_t>((modeRefWord >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                         ::kernel::ps2mem::kBackRefIndexMask);
            std::int32_t base = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(resolved))->dataAdrs);
            std::int32_t strideSrc = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(resolved))->type.addr);
            std::int32_t stride = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(strideSrc))->recordSize);
            resolved = base + idx * stride;
        }
        if (resolved != 0) {
            ::reset_game_camera_param_update_data_manager(
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(updateDataMgrAddr)), 1);
            found = true;
            ::set_update_data_game_camera_param_update_data_manager(0x3f800000, updateDataMgrAddr, 0, resolved,
                                                                    paramMgrAddr, controlBlockAddr);
        }
    }

    if (!found) {
        std::int32_t priority = 2;
        std::int32_t dispatchResult = 0;
        do {
            std::int32_t placeSel = get_place_status_camera_place_status(
                ::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(placeStatus)));
            if (placeSel == 0) {
                dispatchResult =
                    cameraModeMatchSegment(updateDataMgrAddr, controlBlockAddr, paramMgrAddr, priority,
                                           static_cast<std::int32_t>(manageObjStatus), gameCamAddr,
                                           static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(targetWork)));
            } else if (placeSel == 1) {
                dispatchResult = static_cast<std::int32_t>(
                    cameraRegionMatchSegment(updateDataMgrAddr, controlBlockAddr, paramMgrAddr, priority,
                                             static_cast<std::int32_t>(manageObjStatus), gameCamAddr,
                                             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(targetWork))));
            } else if (placeSel == 2) {
                dispatchResult = static_cast<std::int32_t>(::gamecore::cameraParamUpdateDispatcher(
                    updateDataMgrAddr, controlBlockAddr, paramMgrAddr, priority,
                    static_cast<std::int32_t>(manageObjStatus), gameCamAddr,
                    static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(targetWork))));
            }
            // placeSel outside {0,1,2}: dispatchResult keeps its PREVIOUS value (0 on the first
            // iteration, matching the binary -- s4/dispatchResult is never reset mid-loop).
            priority = priority - 1;
        } while (dispatchResult != 1 && priority >= 0);

        if (dispatchResult == 0) {
            // 0x401c75e8 traps when the import is unresolved; the host import read returns 0
            // there instead (resolveImport's null route), so the success side always runs.
            ::reset_game_camera_param_update_data_manager(
                ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(updateDataMgrAddr)), 1);
            ::set_update_data_game_camera_param_update_data_manager(
                0x3f800000, updateDataMgrAddr, 0,
                static_cast<std::int32_t>(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("SCameraModeConditionParam_INSURANCE"))),
                paramMgrAddr, controlBlockAddr);
        }
    }
}
