#pragma once

#include "gamecore_extern_decls.h"
#include "common_data_load.h"
#include "../gameflow/st_gameflow.h"
#include "initgc_tasks.h"
#include "game_loop.h"
#include "zero_buffer_struct_init.h"
#include "process_entity_flags_from_module.h"
#include "boss_stat_init.h"
#include "process_entity_game_flags.h"
#include "set_frame_rate_mode.h"
#include "set_player_max_hp.h"
#include "boss_stat_time_attack_jump_sekiban.h"
#include "object_hierarchy_link.h"
#include "extract_grid_cell_tiles.h"
#include "torch_extinguish.h"
#include "nico_entity_state_dispatcher.h"
#include "subsystem_mode_init.h"
#include "player_state_init.h"
#include "time_attack_begin.h"

namespace gamecore {}  // namespace gamecore

#include "../ui/time_attack.h"
namespace gamecore {
// Host thread-entry dispatch (defined in initgcchartest.h, after the per-frame loop bodies):
// maps a raw PS2 task-entry address to its ported host trampoline, or returns it unchanged.
// Without this the host fiber scheduler skips every PS2-address entry, so no spawned task runs.
inline void* resolveHostThreadEntry(void* entry);

// Exact port of gcCreateScriptObj (PREVIEW GAMECORE 0x4010B770): zero t2/t3 and tail-jump to createScriptObj.
// UPGRADED: mods -- gcCreateScriptObj is hookable
// The 7th parameter is the caller's t2, which the binary overwrites. rule 4(b): a host-pointer entry rides
// spawnHostEntry to the fiber seam, and the fiber's `work` argument is the parent: the entry's a0 is
// scriptClass+0x24, which isysStartSubThread stores in the saved-a0 slot (KERNEL 4001bd2c).
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* unread) {
    AOM_MOD_HOOK(gcCreateScriptObj, entry, parent, pool, stackSize, extraSize, priority, unread);
    auto& th = ::kernel::platform::getKernelPlatform().threading;
    if (reinterpret_cast<std::uintptr_t>(entry) >= 0x100000000ULL)
        th.spawnHostEntry = entry;
    const std::int32_t obj = ::manager::createScriptObj(
        static_cast<std::int32_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(entry))),  // a0 = the raw PS2 entry
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(parent))),  // a1
        static_cast<std::int32_t>(pool),       // a2 = pool (rootPtn partition)
        static_cast<std::int32_t>(stackSize),  // a3 = paramData / stack size
        static_cast<std::int32_t>(extraSize),  // t0 = extraSize
        static_cast<std::int32_t>(priority),   // t1
        0, 0);                                 // t2/t3 zeroed by the wrapper
    th.spawnHostEntry = nullptr;
    const int id = th.findSubThread(obj);
    if (id > 0)
        th.threads[id].work = parent;
    return obj;  // 4010B784 tail-jumps: v0 is createScriptObj's
}
}  // namespace gamecore
#include "../render/scissoring_screen_size.h"
#include "../player/set_default_player_control_button.h"
#include "../effects/special_effect_manager.h"
#include "../path/path_work_accessors.h"
#include "../ui/titlemenu.h"
#include "initgcchartest.h"

#include "../boss/boss_common.h"
#include "../demo/demo_common.h"
#include "../horse/horse_common.h"
#include "../nico/nico_script_funcs.h"
#include "../player/player_common.h"
#include "../stage/seamless_stage.h"

#include "../boss/kirin.h"
#include "../wildlife/lizard.h"
#include "../boss/minotaur.h"

#include "../boss/evis.h"
#include "../boss/cerberus.h"
#include "../boss/knight.h"
#include "../boss/mammoth.h"

#include "../boss/minotaur_c.h"

#include "boot_mc_check_and_logo.h"
