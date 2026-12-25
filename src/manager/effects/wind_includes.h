#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../util/two_way_link_struct.h"
#include "../input/kb_work_struct.h"

// iosFree canonical: extern "C" int32_t version (camera_context.h / clip_finder.h)

// wind_emitter.h reads it; the definition comes later in the TU.
extern "C" inline const std::uint32_t InitialScriptAnimeWindParam[16];

namespace manager {

// Concept-split into pure-body fragment files (included below within namespace manager).
// Preprocessed output = this prelude + regrouped bodies + close — same code, reordered.
#include "wind_emitter.h"                         // wind emitter boot/end/query + wind effect data
#include "../collision/modified_manager_flush.h"  // ModifiedManager flush + script-layout flush
#include "../util/two_way_link.h"                 // doubly-linked TwoWayLink ops
#include "../input/kb_get_status.h"               // kbGetStatus

}  // namespace manager

#include "../geometry/layout_class_geometry_includes.h"
// === end transitional wrapper ===
