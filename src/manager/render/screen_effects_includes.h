#pragma once

#include <cstdint>

#include "../model/shadow_model_struct.h"  // shadow.h, included in namespace manager
namespace manager {

#include "shadow.h"
#include "solar_flare_params.h"
#include "refraction_state.h"

}  // namespace manager

#include "../camera/clip_screen.h"

#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../camera/clip_screen.h"
// === end transitional wrapper ===
