#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>  // std::fprintf (AOM_PLAYER1 player-LWS-setup boundary diag)
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>
#include <string>
#include <SDL.h>  // SDL_Log
#include "../ios/isys_accessors.h"
#include "../nico/task.h"
#include "../nico/fiber_scheduler.h"
#include "../../manager/render/graph_frame.h"
#include "../../manager/asset/sheet_backend.h"
#include "../../kernel/isys/isys_backend.h"     // kernel::MakeStrHashValue
#include "../../kernel/memory/ps2_memory.h"     // kernel::ps2mem::readRegion32 (stage-data diag)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../camera/cameraman_manager.h"        // camera-manager creation subgraph (create_cameraman,
                                                // initCameraSystemAndManager) — in the TU + reachable here

// leg9 UNIFIED-UNBLOCK: the collisionSubtaskDispatch MotOriKind_* dispatch-marker resolver
// (defined in link/bridges/charactrl_wire_adapters.h, main TU; AOM_PLAYER1-gated).  File-scope decl so
// st_gameflow can call it after streamControlDefGraphBoot registers grp92 e10.
extern "C" void aom_resolveMotOriKindMarkers();
// MotRootDyn_* dispatch type-IDs for GetCharaRootDynamics (root-motion handler select).
extern "C" void aom_resolveMotRootDynMarkers();

void bootMcCheckAndSceLogoSequence(int* bootStatus);

namespace gamecore {

extern int32_t g_op1PlayerOrientRec;
extern int32_t g_op1GirlBOrientRec;
extern int32_t g_op1BirdBOrientRec;
extern int32_t g_op1LeafOrientRec;
extern int32_t g_op1HorseOrientRec;  // OpHorseOrient — consumed by the Agro create (STEP 3)
extern int32_t g_op1Participants[8];
extern int32_t g_op1ParticipantRecs[8];
extern int32_t g_op1ParticipantCount;

// Constants from initgc decompilation
constexpr int32_t SCREEN_W_PS2 = 0x200;  // 512
constexpr int32_t SCREEN_H_PS2 = 0x1C0;  // 448
constexpr int32_t MAIN_WORK_SIZE = 0x4000;
constexpr uint32_t RANDOM_SEED = 0x4116f837;  // ~9.498f as float

}  // namespace gamecore
