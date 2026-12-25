#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../gamecore/boot/initgcchartest/initgcchartest_decls.h"

namespace gamecore {

extern void st_motionsyncanimation();
extern void SCRSimpleExecCharaGeometry(std::uint64_t obj);
extern void scrRun();

// 0x4016FE68 nico_playerstart, PLAYER_A's def-bound AI start. Body: gamecore/player/player_start.h.
inline void hostEntry_nico_playerstart(void* /*work*/);

[[noreturn]] inline void st_controltarget();  // stage/stage_manager.h
inline void aom_hostEntry_st_controltarget(void* /*work*/) {
    st_controltarget();
}

inline void aom_hostEntry_st_motionsyncanimation(void* /*work*/) {
    st_motionsyncanimation();  // [[noreturn]] cooperative loop (yields per frame)
}

// Host fiber entry of nico_parentSync (GAMECORE 0x4010A588), the geo-parented char's AI fiber;
// the body is in script/script_tasks/nico_parent_sync.h.
inline void nico_parentSync();
inline void aom_hostEntry_nico_parentSync(void* /*work*/) {
    nico_parentSync();
}
}  // namespace gamecore
