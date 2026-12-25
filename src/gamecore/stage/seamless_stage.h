#pragma once

#include "stage_restart_transition.h"
#include "seamless_stage_load.h"
#include "stage_chip_area_query.h"
#include "seamless_stage_unload.h"
#include "stage_object_load_and_segments.h"
#include "stage_manager_slot_table.h"
#include "stage_slot_unload.h"
#include "bgm_stage_init.h"
#include "stage_data_loader.h"
#include "start_stage_layout_lws.h"

namespace gamecore {}  // namespace gamecore

// Transitional include: the opening/title/attract sequencer (front-end gap). Header-only
// inline port; included here so it compiles in main.cpp's TU. Not yet wired into st_gameflow's call graph (AOM_FRONTEND step).
#include "../gameflow/st_opflow.h"
