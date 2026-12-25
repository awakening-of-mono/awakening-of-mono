#pragma once

#include <cstdint>

extern "C" {

// Exact port of mcname (PREVIEW MANAGER 0x40310950).
inline const char* mcname[16] = {"SOLID",                // preview [ 0] 403191a0
                                 "SOLID_WATER",          // preview [ 1] 40319190
                                 "SOLID_DISSOLVE",       // preview [ 2] 40319180  — retail has SOLID_WATER_REFRACT here
                                 "SOLID_POINTLIGHT",     // preview [ 3] 40319168
                                 "SKIN",                 // preview [ 4] 40319160
                                 "SKIN_DISSOLVE",        // preview [ 5] 40319150
                                 "PARTICLE",             // preview [ 6] 40319140
                                 "SOLID_SHADOW_VOLUME",  // preview [ 7] 40319128
                                 "SKIN_SHADOW_VOLUME",   // preview [ 8] 40319110
                                 "MESH",                 // preview [ 9] 40319108
                                 "LINE",                 // preview [10] 40319100
                                 "COLLISION",            // preview [11] 403190f0
                                 nullptr,
                                 nullptr,
                                 nullptr,
                                 nullptr};

// Exact port of FILENAME (PREVIEW MANAGER 0x403144A0)
inline const char FILENAME[48] = {'h', 'o', 's', 't', '0', ':', '/', 'h', 'o', 'm', 'e', '/', 'h', 'o',  'r',  'a',
                                  'g', 'a', 'i', '/', 't', 'o', 'o', 'l', '/', 'm', 'p', 'g', 's', 'g',  '2',  '/',
                                  'a', 'd', 'v', 'e', 'r', 't', 'i', 's', 'e', '.', 'p', 's', 's', '\0', '\0', '\0'};

// Exact port of s_IopPath (PREVIEW MANAGER 0x40314160)
inline const char s_IopPath[34] = {'h', 'o', 's', 't', '0', ':', '/', 'u', 's', 'r', '/', 'l',
                                   'o', 'c', 'a', 'l', '/', 's', 'c', 'e', '/', 'i', 'o', 'p',
                                   '/', 'm', 'o', 'd', 'u', 'l', 'e', 's', '/', '\0'};

// Exact port of s_IopModule (PREVIEW MANAGER 0x40314360)
struct IopModuleEntry {
    char name[12];  // module filename, zero-padded
    uint8_t pad[52];
};
inline const IopModuleEntry s_IopModule[] = {
    {{'s', 'i', 'o', '2', 'm', 'a', 'n', '.', 'i', 'r', 'x', '\0'}, {}},
    {{'p', 'a', 'd', 'm', 'a', 'n', '.', 'i', 'r', 'x', '\0'}, {}},
    {{'l', 'i', 'b', 's', 'd', '.', 'i', 'r', 'x', '\0'}, {}},
    {{'s', 'd', 'r', 'd', 'r', 'v', '.', 'i', 'r', 'x', '\0'}, {}},
};

// Exact port of DL_LAYER_NAME (RETAIL MANAGER 0x4031EC60)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4030F2B0 -- 32 name pointers (preview 31 + 0); words to genv follow
inline const uint32_t DL_LAYER_NAME[] = {
    cell::manager::dlLayerNameInit,
    cell::manager::dlLayerNameFarView,
    cell::manager::dlLayerNameOpaqueGeneral,
    cell::manager::dlLayerNameTransGeneral,
    cell::manager::dlLayerNameFarViewDraw,
    cell::manager::dlLayerNameOpaqueChara,
    cell::manager::dlLayerNameTransChara,
    cell::manager::dlLayerNameShadow,
    cell::manager::dlLayerNameBossEffect,
    cell::manager::dlLayerNameWaterSurfaceRefraction,
    cell::manager::dlLayerNameUnderwaterFog,
    cell::manager::dlLayerNameParticleBefore,
    cell::manager::dlLayerNameWaterReflectModelOpaque,
    cell::manager::dlLayerNameWaterReflectModelTrans,
    cell::manager::dlLayerNameNonWaterReflect,
    cell::manager::dlLayerNameWaterReflectSurface,
    cell::manager::dlLayerNameNonWaterReflectUpper,
    cell::manager::dlLayerNameWaterSurface,
    cell::manager::dlLayerName3dEffect,
    cell::manager::dlLayerNameRefraction,
    cell::manager::dlLayerNameFullScreenEffect,
    cell::manager::dlLayerNameParticleAfter,
    cell::manager::dlLayerNameGlow,
    cell::manager::dlLayerName3dDebugDisp,
    cell::manager::dlLayerName3dFont,
    cell::manager::dlLayerNameSprite1,
    cell::manager::dlLayerNameSprite2,
    cell::manager::dlLayerNameFade,
    cell::manager::dlLayerNameAboveFade,
    cell::manager::dlLayerNameDebugFont,
    cell::manager::dlLayerNameWindow,
    cell::manager::dlLayerNameFinish,
    0x00000000,
    0x00000008,
    0x00000001,
    0x00000000,
    0xFFFFFFF8,
    0xFFFFFFF8,
    0xFFFFFFF8,
    0xFFFFFFF8,
    0x6000000A,
    0x00000000,
    0x11000000,
    0x50000009,
    0x00008008,
    0x10000000,
    0x0000000E,
    0x00000000,
    0x00000000,
    0x00000000,
    0x0000004A,
    0x00000000,
    0x00000000,
    0x00000000,
    0x0000004B,
    0x00000000,
    0x00000080,
    0x00000080,
    0x0000003B,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000049,
    0x00000000,
    0x00000001,
    0x00000000,
    0x00000046,
    0x00000000,
    0x0005164C,
    0x00000000,
    0x00000047,
    0x00000000,
    0x0005164C,
    0x00000000,
    0x00000048,
    0x00000000,
    0x00FFFFFF,
    0x00000000,
    0x0000003D,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x11000000,
    0x6000000A,
    0x00000000,
    0x11000000,
    0x50000009,
    0x00008008,
    0x10000000,
    0x0000000E,
    0x00000000,
    0x00000000,
    0x00000000,
    0x0000004A,
    0x00000000,
    0x00000000,
    0x00000000,
    0x0000004B,
    0x00000000,
    0x00000080,
    0x00000080,
    0x0000003B,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000049,
    0x00000000,
    0x00000001,
    0x00000000,
    0x00000046,
    0x00000000,
    0x0005164C,
    0x00000000,
    0x00000047,
    0x00000000,
    0x0005164C,
    0x00000000,
    0x00000048,
    0x00000000,
    0x00FFFFFF,
    0x00000000,
    0x0000003D,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x11000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
};

// Exact port of genv (PREVIEW MANAGER 0x4030F4B8)
// first 0x100 bytes.
inline const uint32_t genv[] = {
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    // VU1 DMA tag at +0xD8 -- PREVIEW.  Retail places the identical eight words at +0xE0,
    // two zero words later; that two-word shift is the whole difference between the builds.
    0x60000009,
    0x00000000,
    0x11000000,
    0x50000008,
    0x00008007,
    0x10000000,
    0x0000000E,
    0x00000000,
};

inline const uint32_t execScriptGroup[32] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

// Exact port of InitialScriptAnimeWindParam (RETAIL MANAGER 0x403202E0)
// 0x40 bytes; MicroCode (+0x50) and mcname (+0x88) follow it, and transMicroCode reads those from the image.
inline const uint32_t InitialScriptAnimeWindParam[16] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
    0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000,
};

// Exact port of shockManagerVibePause (RETAIL MANAGER 0x40322B54):
inline const uint32_t shockManagerVibePause[24] = {
    0x00000000, 0x00000001, 0x00000001, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x000000C0,
    0x000000C0, 0x000000C0, 0x00000080, 0x00000080, 0x00000080, 0x00000080, 0x00000080, 0x000000C0,
    0x000000C0, 0x000000C0, 0x00000080, 0x00000060, 0x00000060, 0x00000060, 0x00000080, 0x000000FF,
};

}  // extern "C"

#include "../asset/sheet_fs_init.h"
#include "../collision/collision_db.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "particle_sprite_includes.h"
// === end transitional wrapper ===
