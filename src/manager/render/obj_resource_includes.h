#pragma once

#include <cstdint>

// Forward declarations for isysMoveModuleObj / isysResolveOneModuleObj
// (defined in src/kernel/sound/ios_sound.h; pulled in here to avoid a full include cycle)
inline void isysMoveModuleObj(int32_t, int32_t);
inline void isysResolveOneModuleObj(int32_t);

#include "../motion/anim_obj_def_struct.h"
#include "../animation/script_lwsorient_obj_def_struct.h"
#include "../lighting/light_obj_def_struct.h"
#include "../lighting/ambient_texture_def_struct.h"
#include "../sprite/tex_list_def_struct.h"
#include "../model/shadow_model_struct.h"  // ../asset/garbage_nmo_callbacks.h, included in namespace manager
#include "../model/cloth_obj_def_struct.h"

namespace manager {

// === Concept-split into pure body fragments (included below, inside namespace) ===
// Bodies moved verbatim; see each fragment's "// from ..." provenance comments.
#include "obj_resource_init.h"               // resource/light/segment init + delete
#include "../asset/cd_file_unload.h"         // CD file load/unload
#include "../nico/entry_interest_group.h"    // script objects (initScriptObj, GetScriptClass, EntryInterestGroup, ...)
#include "../debug/mem_debug_state.h"        // render_state accessors + malloc-error check
#include "../asset/garbage_nmo_callbacks.h"  // debug-disp stubs + garbageNmoCallBack

}  // namespace manager

#include "../animation/animation.h"
#include "../motion/motion_includes.h"
#include "particle_sprite_includes.h"
#include "../window/window.h"
// === end transitional wrapper ===
