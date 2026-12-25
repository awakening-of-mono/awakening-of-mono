#pragma once

#include <cstdint>
#include <cmath>

#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../kernel/memory/ios_malloc.h"     // for ios::iosFree
#include "../gamestat/game_flags.h"             // _gameFlagSet / _gameFlagCls
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace gamecore {

void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

void _SCRStartSpriteAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t scriptVMInstance);
inline bool replayPauseMenuStep(void* scriptVM, void* state);  // gameflow/replay_scripts.h
}  // namespace gamecore
