#pragma once
#include <cstring>
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "cameraman_struct.h"

// Forward declarations for set_update_data_game_camera_param_update_data_manager
inline int32_t get_best_mode_manager(int32_t modeCondParam, int32_t paramManager, int32_t cameraWork);
namespace gamecore {
namespace camera {
inline void initBlendStructFromSource(uint8_t* dest, const uint8_t* source);
}
}

void init_camera_work_struct(uint32_t* paramWords);

// Exact port of get_cur_base_mode_condition_game_camera_param_manager (RETAIL GAMECORE 0x401F2E18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4DB8 -- the mode condition is +0x130C
// UPGRADED: mods -- get_cur_base_mode_condition_game_camera_param_manager is hookable
inline int32_t get_cur_base_mode_condition_game_camera_param_manager(const char* paramMgr) {
    AOM_MOD_HOOK(get_cur_base_mode_condition_game_camera_param_manager, paramMgr);
    return reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramMgr)->curBaseModeCondition;
}

// Exact port of get_cur_base_mode_manager_game_camera_param_manager (RETAIL GAMECORE 0x401F2E20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4DC0 -- the second work block is +0x664
// UPGRADED: mods -- get_cur_base_mode_manager_game_camera_param_manager is hookable
inline int32_t get_cur_base_mode_manager_game_camera_param_manager(const char* paramMgr) {
    AOM_MOD_HOOK(get_cur_base_mode_manager_game_camera_param_manager, paramMgr);
    return reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramMgr)->curParam.baseModeManager;
}

// Exact port of is_base_mode_manager_update_game_camera_param_manager (PREVIEW GAMECORE 0x401D4DC8):
// UPGRADED: mods -- is_base_mode_manager_update_game_camera_param_manager is hookable
inline int32_t is_base_mode_manager_update_game_camera_param_manager(const int32_t* paramMgr) {
    AOM_MOD_HOOK(is_base_mode_manager_update_game_camera_param_manager, paramMgr);
    return reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramMgr)->baseModeManagerUpdate;
}

// Exact port of get_interp_game_camera_param_game_camera_param_manager (RETAIL GAMECORE 0x401F2E30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4DD0 -- the interpolated work block is +0xCB8
// UPGRADED: mods -- get_interp_game_camera_param_game_camera_param_manager is hookable
inline char* get_interp_game_camera_param_game_camera_param_manager(char* paramMgr) {
    AOM_MOD_HOOK(get_interp_game_camera_param_game_camera_param_manager, paramMgr);
    return reinterpret_cast<char*>(&reinterpret_cast<::gamecore::GameCameraParamManager*>(paramMgr)->interpParam);
}

// Exact port of get_interp_time_game_camera_param_manager (RETAIL GAMECORE 0x401F2E38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4DD8 -- the fallback time is +0x670
// UPGRADED: mods -- get_interp_time_game_camera_param_manager is hookable
inline float get_interp_time_game_camera_param_manager(const char* paramMgr) {
    AOM_MOD_HOOK(get_interp_time_game_camera_param_manager, paramMgr);
    const ::gamecore::GameCameraParamManager* const pm =
        reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramMgr);
    float time = pm->interpFromParam.modeManager04.interpTimeOverride;
    if (time < 0.0f) {
        time = pm->curParam.modeManager04.interpTime;
    }
    return time;
}

namespace gamecore {
// definition: src/gamecore/camera/cam.h (CAM_get_interp_ratio_by_time,
// GAMECORE 0x401C1FA8) -- four floats then the GPR argument.
inline float CAM_get_interp_ratio_by_time(float curvePower, float value, float range, float minRatio,
                                          int32_t invertFlag);
}  // namespace gamecore

// Exact port of get_interp_ratio_game_camera_param_manager (RETAIL GAMECORE 0x401F2E58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4DF8 -- fallback curve/time at +0x66C/+0x670
// UPGRADED: mods -- get_interp_ratio_game_camera_param_manager is hookable
inline float get_interp_ratio_game_camera_param_manager(const char* paramMgr) {
    AOM_MOD_HOOK(get_interp_ratio_game_camera_param_manager, paramMgr);
    const ::gamecore::GameCameraParamManager* const pm =
        reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramMgr);
    float time = pm->interpFromParam.modeManager04.interpTimeOverride;
    float curvePower = 1.0f;
    if (time < 0.0f) {
        curvePower = pm->curParam.modeManager04.interpCurvePower;
        time = pm->curParam.modeManager04.interpTime;
    }
    float value = pm->interpElapsed;
    return gamecore::CAM_get_interp_ratio_by_time(curvePower, value, time, 0.0f, 1);
}

// Exact port of is_base_default_dir_attr_change_game_camera_param_manager (RETAIL GAMECORE 0x401F2EB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4E50 -- compares the two work blocks' retail common-param fields +0x8C/+0xA8/+0x90
// UPGRADED: mods -- is_base_default_dir_attr_change_game_camera_param_manager is hookable
inline int32_t is_base_default_dir_attr_change_game_camera_param_manager(int32_t* paramMgr) {
    AOM_MOD_HOOK(is_base_default_dir_attr_change_game_camera_param_manager, paramMgr);
    ::gamecore::GameCameraParamManager* const pm = reinterpret_cast<::gamecore::GameCameraParamManager*>(paramMgr);
    if (pm->baseModeManagerUpdate == 0) {
        return 0;
    }
    if (reinterpret_cast<std::uintptr_t>(&pm->interpFromParam) == 0) {
        return 1;
    }
    const ::gamecore::SCameraModeCommonParam* const cur = &pm->interpFromParam.commonParam;
    const ::gamecore::SCameraModeCommonParam* const next = &pm->curParam.commonParam;

    const int32_t attr = next->baseDirectionKind;
    bool same = false;
    if (attr == cur->baseDirectionKind && next->baseDirectionYawOnly == cur->baseDirectionYawOnly) {
        if (attr == 1) {
            same = true;
        } else {
            const int32_t kind = next->baseDirectionObj;
            if (kind == cur->baseDirectionObj && static_cast<uint32_t>(kind - 100) < 3u) {
                same = attr == 0 || attr == 4 || attr == 5 || attr == 6;
            }
        }
    }
    return same ? 0 : 1;
}

// Exact port of act_camera_cutout_game_camera_param_manager (RETAIL GAMECORE 0x401F2F58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4EF8 -- the current mode is gameCam+0x1360
// UPGRADED: mods -- act_camera_cutout_game_camera_param_manager is hookable
inline int32_t act_camera_cutout_game_camera_param_manager(int32_t paramMgr, int32_t gameCam) {
    AOM_MOD_HOOK(act_camera_cutout_game_camera_param_manager, paramMgr, gameCam);
    int32_t cutoutFlag =
        ::kernel::ps2mem::ps2ptr<::gamecore::GameCameraParamManager>(static_cast<std::uint32_t>(paramMgr))
            ->cameraCutoutFlag;

    if (cutoutFlag == 1) {
        int32_t camMode =
            ::kernel::ps2mem::ps2ptr<::gamecore::GameCamera>(static_cast<std::uint32_t>(gameCam))->curMode;
        if (camMode == ::gamecore::kGameCameraModeNormal) {
            return 1;
        }
        return 0;
    }
    return 0;
}

// Exact port of drop_camera_cutout_flag_game_camera_param_manager (PREVIEW GAMECORE 0x401D4F20):
// UPGRADED: mods -- drop_camera_cutout_flag_game_camera_param_manager is hookable
inline void drop_camera_cutout_flag_game_camera_param_manager(char* paramMgr) {
    AOM_MOD_HOOK(drop_camera_cutout_flag_game_camera_param_manager, paramMgr);
    reinterpret_cast<::gamecore::GameCameraParamManager*>(paramMgr)->cameraCutoutFlag = 0;
}

// Exact port of constructor_game_camera_param_update_data_manager (PREVIEW GAMECORE 0x401D4F28)
// UPGRADED: mods -- constructor_game_camera_param_update_data_manager is hookable
inline void constructor_game_camera_param_update_data_manager(int32_t* updateDataMgr) {
    AOM_MOD_HOOK(constructor_game_camera_param_update_data_manager, updateDataMgr);
    ::gamecore::GameCameraParamUpdateDataManager* const mgr =
        reinterpret_cast<::gamecore::GameCameraParamUpdateDataManager*>(updateDataMgr);
    mgr->count = 0;
    mgr->entries.addr = 0;
}

// Exact port of reset_game_camera_param_update_data_manager (RETAIL GAMECORE 0x401F2F98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4F38 -- update entries are 8 + 0x654 bytes
// UPGRADED: mods -- reset_game_camera_param_update_data_manager is hookable
inline void reset_game_camera_param_update_data_manager(int32_t* updateDataMgr, int32_t count) {
    AOM_MOD_HOOK(reset_game_camera_param_update_data_manager, updateDataMgr, count);
    constexpr int32_t kUpdateEntry = static_cast<int32_t>(sizeof(::gamecore::GameCameraParamUpdateData));
    ::gamecore::GameCameraParamUpdateDataManager* const mgr =
        reinterpret_cast<::gamecore::GameCameraParamUpdateDataManager*>(updateDataMgr);
    mgr->count = 0;

    // Free existing data if allocated
    if (mgr->entries.addr != 0) {
        kernel::iosFree(mgr->entries.get());
        mgr->entries.addr = 0;
    }

    mgr->count = count;

    void* data = kernel::iosMallocAlign(static_cast<int32_t>(::kernel::rootPtn),
                                        static_cast<size_t>(count) * kUpdateEntry, 0x10);
    mgr->entries.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));

    // Initialize each entry
    if (count > 0 && data) {
        for (int i = 0; i < count; i++) {
            ::gamecore::GameCameraParamUpdateData* const entry =
                reinterpret_cast<::gamecore::GameCameraParamUpdateData*>(static_cast<char*>(data) + i * kUpdateEntry);
            entry->weight = 0.0f;
            entry->alreadySet = 0;
            init_camera_work_struct(reinterpret_cast<uint32_t*>(&entry->param));
        }
    }
}

// Exact port of set_update_data_game_camera_param_update_data_manager (RETAIL GAMECORE 0x401F3040)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4FE0 -- update entries are 8 + 0x654 bytes
// UPGRADED: mods -- set_update_data_game_camera_param_update_data_manager is hookable
// UNRECOVERABLE: int vs float argument order. PS2 EABI draws from independent pools.
// The first int (a0) is updateDataMgr, but the first float (f12) could be at any
// position among the ints on x64. Kept as first int param per existing call sites.
inline void set_update_data_game_camera_param_update_data_manager(int32_t floatBits, int32_t updateDataMgr,
                                                                  int32_t index, int32_t paramStore, int32_t paramBest1,
                                                                  int32_t paramBest2) {
    AOM_MOD_HOOK(set_update_data_game_camera_param_update_data_manager, floatBits, updateDataMgr, index, paramStore,
                 paramBest1, paramBest2);
    constexpr int32_t STRIDE = static_cast<int32_t>(sizeof(::gamecore::GameCameraParamUpdateData));
    int32_t offset = index * STRIDE;
    const ::gamecore::GameCameraParamUpdateDataManager* const mgr =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::GameCameraParamUpdateDataManager>(
            static_cast<std::uint32_t>(updateDataMgr));
    int32_t dataPtr = static_cast<int32_t>(mgr->entries.addr);

    int32_t element = dataPtr + offset;
    ::gamecore::GameCameraParamUpdateData* const elementObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::GameCameraParamUpdateData>(static_cast<std::uint32_t>(element));

    // swc1 f12,0(v1): the float's bits.
    std::memcpy(&elementObj->weight, &floatBits, sizeof(floatBits));

    elementObj->alreadySet = paramStore;

    // get_best_mode_manager(paramStore, paramBest1, paramBest2) -> result
    int32_t result = get_best_mode_manager(paramStore, paramBest1, paramBest2);

    // initBlendStructFromSource(element+8, result)
    ::gamecore::camera::initBlendStructFromSource(
        reinterpret_cast<uint8_t*>(&elementObj->param),
        reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(result))));
}

// Exact port of is_already_set_game_camera_param_update_data_manager (RETAIL GAMECORE 0x401F30A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D5048 -- update entries are 8 + 0x654 bytes
// UPGRADED: mods -- is_already_set_game_camera_param_update_data_manager is hookable
inline bool is_already_set_game_camera_param_update_data_manager(const char* updateDataMgr, int32_t modeIndex) {
    AOM_MOD_HOOK(is_already_set_game_camera_param_update_data_manager, updateDataMgr, modeIndex);
    const ::gamecore::GameCameraParamUpdateDataManager* const mgr =
        reinterpret_cast<const ::gamecore::GameCameraParamUpdateDataManager*>(updateDataMgr);
    const ::gamecore::GameCameraParamUpdateData* const entries = mgr->entries.get();
    return entries[modeIndex].alreadySet != 0;
}

// Exact port of constructor_game_camera_mode_local_parameter (RETAIL GAMECORE 0x401F30C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D5068 -- the retail parameter is 16 words
// UPGRADED: mods -- constructor_game_camera_mode_local_parameter is hookable
inline void constructor_game_camera_mode_local_parameter(int32_t* param) {
    AOM_MOD_HOOK(constructor_game_camera_mode_local_parameter, param);
    param[7] = 0x40900000;   // 4.5f
    param[15] = 0x3f800000;  // 1.0f
    param[10] = 0x40000000;  // 2.0f
    param[13] = 0x3f000000;  // 0.5f
    param[14] = 0x42340000;  // 45.0f

    param[0] = 0;
    param[1] = 0;
    param[2] = 0;
    param[3] = 0;
    param[4] = 0;
    param[5] = 0;
    param[6] = 0;

    param[8] = 0x40000000;   // 2.0f
    param[9] = 0x40000000;   // 2.0f
    param[11] = 0x3f000000;  // 0.5f
    param[12] = 0x3f000000;  // 0.5f
}

// Exact port of get_mode_common_data_filter_base_dist_to_look_at (RETAIL GAMECORE 0x401F3138)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D50D8 -- the common-param word is +0x150
// UPGRADED: mods -- get_mode_common_data_filter_base_dist_to_look_at is hookable
inline float get_mode_common_data_filter_base_dist_to_look_at(const int* commonParamRef) {
    AOM_MOD_HOOK(get_mode_common_data_filter_base_dist_to_look_at, commonParamRef);
    const ::gamecore::SCameraModeCommonParam* const common =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::SCameraModeCommonParam>(static_cast<std::uint32_t>(*commonParamRef));
    return common->filterBaseDistToLookAt;
}
