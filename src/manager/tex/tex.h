#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {

// PS2 texture format header magic
constexpr uint32_t TEX_MAGIC_NTO2 = 0x324f544e;  // "NTO2" (from texGetSize)

// Texture system constants (from decompilation)
namespace TexConstants {
constexpr int FORMAT_TABLE_BASE = 0x62e0;  // format info table
constexpr int FORMAT_ENTRY_SIZE = 12;      // 0xc bytes per format entry
constexpr int TRANS_PACKET_SIZE = 0x20;    // DMA transfer packet size
}

// Texture header offsets (from texGetSize decompilation)
namespace TexHeaderOffsets {
constexpr int MAGIC = 0x00;         // must be 0x324f544e
constexpr int WIDTH_FIELD = 0x1e;   // width = 1 << (*(ushort*)(+0x1e) & 0xf)
constexpr int HEIGHT_FIELD = 0x1c;  // height = 1 << ((word7 >> 0x14) & 0xf)
constexpr int FORMAT_FLAGS = 0x1c;  // format type at (field & 0x3f) - 0x13
constexpr int NAME_OFFSET = 0x70;   // not in tex but shared with model
}

// Global model name for texture system (PS2 cell texModelName)
inline int g_texModelName = 0;

int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

extern "C" void texScaleClut(uint8_t* texObj, const float rgbaScale[4]);

extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t type, void* motionData, int32_t frameIdx);

// Exact port of texGetTexByteSize (PREVIEW MANAGER 0x4022C6F0)
// UPGRADED: mods -- texGetTexByteSize is hookable
inline int32_t texGetTexByteSize(int32_t width, int32_t height, int32_t psm) {
    AOM_MOD_HOOK(texGetTexByteSize, width, height, psm);
    // 0x4030FD60: 12-byte PSM records read unbounded; PSMs 0x3B..0x3F land in the cells after it.
    const int32_t pixels = width * height;  // 4007C6F4 mult v0,a0,a1
    const int32_t shift = static_cast<int32_t>(::texPsmInfoTable()[static_cast<uint32_t>(psm)].pixelShift);
    return (pixels >> (shift & 31)) << 2;  // 4007C70C srav / 4007C714 sll
}

}  // namespace manager

#include "../render/zfog.h"
#include "../sprite/sprite_draw_uv_st.h"
#include "tex_object.h"
#include "tex_trans.h"
#include "tex_scale_clut.h"

#include "../model/shadow_model_init.h"
#include "tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
// === end transitional wrapper ===
