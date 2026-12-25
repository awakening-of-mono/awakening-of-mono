#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <SDL.h>
#include <bgfx/bgfx.h>

#include "../../kernel/kernel.h"                // _isysCreateObj, isysSetObjImmediateDeleteFunc, isysGetThisSubThread
#include "../../kernel/memory/ps2_memory.h"     // ps2mem::readRegion32 (resident layout records)
#include "../../kernel/pad/pad.h"               // kernel::getPadSystem() — up/down nav edge
#include "../../manager/render/render_state.h"  // spriteCreateObject / spriteSet* (manager)
#include "../../manager/sprite/sprite.h"        // manager::Sprite (cursor reposition)
#include "../../manager/sprite/sprite_texture_backend.h"  // spritePartTexHash
