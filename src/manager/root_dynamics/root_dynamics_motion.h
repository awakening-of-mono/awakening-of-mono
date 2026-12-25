#pragma once

#include <cstdint>

// charrootdyn_slideExceptionJudgeCB (0x4025C618), the filter word charrootdyn_parent_hcol_gp.h
// and charrootdyn_reset_with_lower_collision.h form.  Global scope: a namespaced extern "C" redeclaration makes
// the address ambiguous wherever both scopes are visible.
extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

namespace manager {

// TU restructure: bodies split into 2 files (included in original order).
#include "charrootdyn_parent_hcol_gp.h"
#include "charrootdyn_find_geometry_point.h"
#include "charrootdyn_reset_with_lower_collision.h"
