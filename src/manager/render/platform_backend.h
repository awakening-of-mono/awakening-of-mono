#pragma once

#include <bgfx/bgfx.h>
#include <array>
#include <cstdint>
#include <vector>
#include <unordered_map>

namespace manager {

void removeNodeFromActiveList(int32_t* node);

// ==========================================
// Misc Manager Functions
// ==========================================

// Texture upload context — tracks parameters between SetDefLoadImage and ExecLoadImage
struct GsLoadImageContext {
    int x = 0, y = 0;
    int width = 0, height = 0;
    int psm = 0;  // PS2 pixel storage mode
    bool pending = false;
};

inline GsLoadImageContext& getLoadImageContext() {
    static GsLoadImageContext ctx;
    return ctx;
}

// Exact port of sceGsSetDefLoadImage (RETAIL KERNEL 0x40033D50)
// UPGRADED: mods -- sceGsSetDefLoadImage is hookable
inline int sceGsSetDefLoadImage(uint8_t* gifPacket, int destX, int destY, int bufWidth, int psm, int srcX, int srcY,
                                int width, int height) {
    AOM_MOD_HOOK(sceGsSetDefLoadImage, gifPacket, destX, destY, bufWidth, psm, srcX, srcY, width, height);
    (void)gifPacket;
    (void)bufWidth;
    (void)srcX;
    (void)srcY;
    // PS2 builds a GIF packet here — we store params for bgfx instead
    auto& ctx = getLoadImageContext();
    ctx.x = destX;
    ctx.y = destY;
    ctx.width = width;
    ctx.height = height;
    ctx.psm = psm;
    ctx.pending = true;
    return 6;  // PS2 returns qword count written to gifPacket
}

// Exact port of sceGsExecLoadImage (RETAIL KERNEL 0x40033F38)
inline int sceGsExecLoadImage(const uint8_t* gifPacket, const uint8_t* pixelData) {
    (void)gifPacket;
    auto& ctx = getLoadImageContext();
    if (!ctx.pending || !pixelData)
        return 0;

    ctx.pending = false;
    return 0;  // PS2 returns status code
}

// Exact port of ClearVRAM (RETAIL KERNEL 0x40016560)
// PS2: clears entire VRAM (4MB) by uploading 16 black 256x256 tiles
// PC: no-op — bgfx manages its own texture memory, no manual VRAM clear needed
inline void ClearVRAM() {
    // bgfx textures are cleared when created or updated — no manual VRAM clear
}

// Host equivalent of iosSetRootContext (RETAIL KERNEL 0x40014FC0)
// retail-anchored
inline void iosSetRootContext(void* contextStruct) {
    (void)contextStruct;
    // bgfx manages framebuffer/zbuffer allocation — no manual context setup
}

}  // namespace manager

#include "reflection_init.h"

#include "../game_util.h"
#include "gl_state.h"
#include "bg_draw.h"
#include "../effects/boss_effect.h"
#include "kprintf_context.h"
#include "zfog.h"
#include "../save/memory_card.h"
#include "../model/mesh_includes.h"
#include "../particle/ptclman_build_mat_packet.h"
#include "set_vif1_mark_callback_func.h"
#include "../video/movie_init.h"
// === end transitional wrapper ===
