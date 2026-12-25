#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "light_col_man_struct.h"
#include "fog_col_man_struct.h"

namespace manager {

int32_t* getSpecularity();
int32_t GAMEUTIL_near_to_aim_yaw_dir(float* currentDir, int32_t p2, const float* targetDir, const float* aimDir,
                                     float yaw);

// ==========================================
// Lighting System
// ==========================================

constexpr int MAX_LIGHTS = 3;

// Light global offsets (from setLightParam decompilation)
namespace LightState {
constexpr int AMBIENT_BASE = 0x5bc0;      // base ambient value
constexpr int DIFFUSE_0 = 0x5bd0;         // light 0 diffuse RGBA (vec4)
constexpr int DIFFUSE_1 = 0x5be0;         // light 1 diffuse RGBA
constexpr int DIFFUSE_2 = 0x5bf0;         // light 2 diffuse RGBA
constexpr int AMBIENT_0 = 0x5c10;         // light 0 ambient RGBA (vec4)
constexpr int AMBIENT_1 = 0x5c20;         // light 1 ambient RGBA
constexpr int AMBIENT_2 = 0x5c30;         // light 2 ambient RGBA
constexpr int EXTRA_COLOR = 0x5c40;       // extra color RGBA
constexpr int DIR_PARAM_0 = 0x5c50;       // light 0 direction param
constexpr int DIR_PARAM_1 = 0x5c54;       // light 1 direction param
constexpr int DIR_PARAM_2 = 0x5c58;       // light 2 direction param
constexpr int EXTRA_PARAM = 0x5c5c;       // extra param
constexpr int SHADOW_INTENSITY = 0x61cc;  // shadow intensity
}

// Light enable flags (from setLight)
namespace LightEnableFlags {
constexpr int LIGHT_0 = 0x0de0;  // light 0 enable flag
constexpr int LIGHT_1 = 0x0de4;  // light 1 enable
constexpr int LIGHT_2 = 0x0de8;  // light 2 enable
constexpr int LIGHT_3 = 0x0dec;  // extra light enable
}

// Light direction data (from setLight, loaded when enabled)
namespace LightDirectionData {
constexpr int DIR_0 = 0x0da0;  // light 0 direction XYZ (3 floats + pad)
constexpr int DIR_1 = 0x0db0;  // light 1 direction XYZ
constexpr int DIR_2 = 0x0dc0;  // light 2 direction XYZ
constexpr int DIR_3 = 0x0dd0;  // extra direction XYZ
}

struct LightColor {
    float r, g, b, a;  // a always = 1.0 (from decompilation: 0x3f800000)
};

struct LightData {
    float dirParam;      // direction parameter
    LightColor ambient;  // ambient contribution
    LightColor diffuse;  // diffuse contribution
};

struct LightingState {
    float baseAmbient = 0;
    LightData lights[MAX_LIGHTS] = {};
    float lightDirs[MAX_LIGHTS][4] = {};  // direction vectors at 0x0D70/0x0D80/0x0D90
    float extraParam = 0;
    LightColor extraColor = {};
    float specularity = 0;
    float shadowIntensity = 0;

// TU restructure: bodies split into 2 files (included in original order).
#include "ambient_from_ambdef.h"
#include "update_fog_col.h"
#include "../geometry/geometry_pointer/elliptical_sphere_volume_inverse.h"
#include "../motion/blended_motion_root.h"
#include "../camera/camera_reset_sw.h"
#include "../particle/particle_camera_data.h"
#include "../render/set_mblur.h"
#include "../geometry/set_layout_display_flag.h"
#include "../animation/update_animation_class_past_simple_info.h"
#include "../save/mc_get_complete_time_attack.h"
#include "../collision/cancel_request_collision_wide_area_search.h"
#include "../debug/create_end_auto_mod_file.h"
#include "../manager_subsystems.h"
#include "../nico/script_intr_delete_jump.h"
