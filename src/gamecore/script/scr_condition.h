#pragma once
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>

#include "scr_condition/attain_range_and_facing_damage_send.h"
#include "scr_condition/colossus_battle_conditions.h"
#include "scr_condition/basic_conditions.h"
#include "scr_condition/damaged_conditions.h"
#include "scr_condition/passage_point_event_id_conditions.h"
#include "scr_condition/parent_col_attr_conditions.h"
#include "scr_condition/player_water_in_condition.h"
#include "scr_condition/damaged_player_condition.h"
#include "scr_condition/myself_player_motion_conditions.h"
#include "scr_condition/myself_global_y_conditions.h"
#include "scr_condition/myself_keep_hit_condition.h"
#include "scr_condition/player_torch_condition.h"
#include "scr_condition/path_progress_conditions.h"
#include "scr_condition/player_perception_conditions.h"
#include "scr_condition/lapsed_time_conditions.h"
#include "scr_condition/volume_conditions.h"
#include "scr_condition/gameobj_motion_conditions.h"
#include "scr_condition/gameflag_conditions.h"
#include "scr_condition/life_conditions.h"
#include "scr_condition/attack_passage_time_condition.h"
#include "scr_condition/exec_gaze_to_player_condition.h"
#include "scr_condition/random_val_conditions.h"
#include "scr_condition/player_damaged_type_condition.h"
#include "scr_condition/gameobj_lws_play_mode_condition.h"
#include "scr_condition/gp_distance_conditions.h"
#include "scr_condition/sword_flare_hit_col_attr_condition.h"
#include "scr_condition/under_water_by_bone_condition.h"
#include "scr_condition/pp_check_condition.h"
#include "scr_condition/segment_load_condition.h"
#include "scr_condition/eye_mode_lapsed_time_condition.h"
#include "scr_condition/ai_mode_status_conditions.h"
#include "scr_condition/sound_signal_conditions.h"
#include "scr_condition/attacked_condition.h"
#include "scr_condition/invisibility_cloak_condition.h"
#include "scr_condition/player_boss_parent_over_time_condition.h"
#include "scr_condition/lws_camera_play_condition.h"
#include "scr_condition/exec_condition.h"
#include "scr_condition/get_dp_group_id.h"
#include "../../manager/character/script_class_struct.h"

// scrRunExecYieldDispatcher is defined `inline` at GLOBAL scope in player/player_movement.h,
// which lands later in this TU; the call in scrRun below needs it declared here.
inline void scrRunExecYieldDispatcher(std::int32_t obj);

// Trace marks for this file: src/debug/trace_marks.h (via debug_hooks_backend.h).

namespace gamecore {

// Exact port of scrRun (PREVIEW GAMECORE 0x40187200):
// UPGRADED: mods -- scrRun is hookable
inline void scrRun() {
    AOM_MOD_HOOK(scrRun);
    aom_srcLog(0, "40187208 scrRun -> isysGetThisSubThread", 0ul);
    const std::int32_t aom_srcObj = ::kernel::isysGetThisSubThread();
    aom_srcLog(1, "40187218 scrRun -> dispatcher obj",
               static_cast<std::uint32_t>(static_cast<std::uint32_t>(aom_srcObj)));
    ::scrRunExecYieldDispatcher(aom_srcObj);
    aom_srcLog(2, "40187200 scrRun RETURNED", 0ul);
}

// Exact port of scrInit (PREVIEW GAMECORE 0x401874E8):
// UPGRADED: mods -- scrInit is hookable
inline void scrInit(void* self) {
    AOM_MOD_HOOK(scrInit, self);
}

}  // namespace gamecore (reopened below — manager-ns decl for the real 0x402879d8 port)
namespace manager {
int ExecMotionSyncAnimation(void* parentObj, void* syncData, float blendWeight,
                            float timeDelta);  // (0x402879d8)
}
namespace gamecore {
extern void* get_main_cameraman_camera_obj();  // cameraman_manager.h:158
// Exact port of execMotionSyncAnimationTask (PREVIEW GAMECORE 0x40187878)
// Name invented: not in the binary
// UPGRADED: mods -- execMotionSyncAnimationTask is hookable
inline void execMotionSyncAnimationTask() {
    AOM_MOD_HOOK(execMotionSyncAnimationTask);
    std::uintptr_t obj = static_cast<std::uintptr_t>(
        static_cast<uint32_t>(::kernel::isysGetThisSubThread()));  // KERNEL 0x4001C5D8 (a0 unread; host 0-arg port)
    std::uintptr_t camera = reinterpret_cast<std::uintptr_t>(::gamecore::get_main_cameraman_camera_obj());
    float p12 = gcGlobal()->animeDelta;                                  // f12 = *(gcGlobalVar+0x190) blendWeight
    float p13 = gcGlobal()->animeDeltaInv;                               // f13 = *(gcGlobalVar+0x194) timeDelta
    ::manager::ExecMotionSyncAnimation(reinterpret_cast<void*>(obj),     // a0 = parentObj (the class-0x0d sync obj)
                                       reinterpret_cast<void*>(camera),  // a1 = syncData (main cameraman camera obj)
                                       p12,                              // f12 = blendWeight
                                       p13);                             // f13 = timeDelta
}

// Exact port of st_motionsyncanimation (PREVIEW GAMECORE 0x40187858)
// UPGRADED: mods -- st_motionsyncanimation is hookable
inline void st_motionsyncanimation() {
    AOM_MOD_HOOK(st_motionsyncanimation);
    while (true) {
        execMotionSyncAnimationTask();  // 0x40187860, R_MIPS_26 truetarget 0x40187878
        ::kernel::isysSleepSubThread();
    }
}

// Exact port of CheckSCRCharaAIWorkPtr (RETAIL GAMECORE 0x40194748)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187310 -- the AI work pointer is the container's +0x1200
// UPGRADED: mods -- CheckSCRCharaAIWorkPtr is hookable
inline std::intptr_t CheckSCRCharaAIWorkPtr(void* obj) {
    AOM_MOD_HOOK(CheckSCRCharaAIWorkPtr, obj);
    if (obj == nullptr)
        return 0;
    const ::manager::ScriptCharacterClass* charClass =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    return static_cast<const std::int32_t>(charClass->aiWork.addr);
}

}  // namespace gamecore

#include "../boss/boss_common.h"
#include "../horse/horse_common.h"
#include "../player/player_common.h"

#include "../boss/bird.h"
#include "../boss/kirin.h"
#include "../boss/leo.h"
#include "../boss/poseidon.h"
#include "../boss/tortoise.h"
#include "../boss/yamori.h"

#include "../boss/eel.h"
// === end transitional wrapper ===
