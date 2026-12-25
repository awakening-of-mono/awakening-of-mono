inline void ReparentChildObjects(int32_t obj);

#include "../../character/exec_chara_geometry.h"
#include "../../demo/exec_child_group_manager_obj.h"
#include "../../character/character_class_accessors.h"
#include "../../root_dynamics/charrootdyn_reset_with_lower_collision_xz_fit.h"
#include "../find_nearby_collision_surface.h"
#include "../disp_collision_keep_area_flag.h"
#include "../../root_dynamics/get_air_resist_enable_flag.h"
#include "../collision_object_judge_callback_except_plural_obj_decl.h"
