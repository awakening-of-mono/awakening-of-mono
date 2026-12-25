#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/render/gs_hw_fields.h"
}
;

// --- Text/Font System (from k* function decompilation) ---
namespace TextSystem {
constexpr int FONT_BOARD = 0x5a68;    // getFontBoard
constexpr int TEXT_COLOR_R = 0x5af0;  // kColor param1
constexpr int TEXT_COLOR_G = 0x5af4;  // kColor param2
constexpr int TEXT_COLOR_B = 0x5af8;  // kColor param3
constexpr int TEXT_COLOR_A = 0x5afc;  // kColor param4
constexpr int TEXT_ALPHA = 0x5b00;    // kColor param5
constexpr int FONT_TEXTURE = 0x5bb0;  // kSetTex (font texture handle)
}

// getlc1_g, getlc1_b, getlv1_h — defined in root_dynamics/fittingwithrot.h

// --- Mouse System (from mouse* function decompilation) ---
namespace MouseSystem {
constexpr int CURSOR_X = 0x67f8;  // mouseSetCursorPosition X
constexpr int CURSOR_Y = 0x67fc;  // mouseSetCursorPosition Y
// mouseInit calls usbdevAddCallbackFunc for PS2 USB mouse

}

namespace NicoRenderParams {
// --- Motion Blur ---
constexpr int CAMERA_BLUR_SW = 0x04d0;        // getCameraBlurSw
constexpr int BLUR_ALSO_CHARA = 0x04d4;       // getBlurAlsoChara
constexpr int BLUR_WORK_SIZE = 0x04d8;        // getBlurWorkSize
constexpr int N_BLUR_PLANES = 0x04dc;         // getNBlurPlanes
constexpr int BLUR_INTENSITY = 0x04e0;        // getBlurIntensity
constexpr int BLUR_Z_BASE = 0x04e8;           // getBlurZBase
constexpr int BLUR_MIN_THRESHOLD = 0x04ec;    // getBlurMinThreshold
constexpr int BLUR_MAX_THRESHOLD = 0x04f0;    // getBlurMaxThreshold
constexpr int BLUR_SHUTTER_SPEED = 0x04f4;    // getBlurShutterSpeed
constexpr int BLUR_XYZ_RATIO = 0x04f8;        // getBlurXYZRatio
constexpr int BLUR_CAM_MOVE_THRESH = 0x04fc;  // getBlurCamMoveThreshold

// --- Boss Death Effect ---
constexpr int BOSS_EFFECT_BLUR_LEVEL = 0x042c;   // getBossEffectBlurLevel
constexpr int BOSS_EFFECT_COLOR_R = 0x0430;      // getBossEffectColorR
constexpr int BOSS_EFFECT_COLOR_G = 0x0434;      // getBossEffectColorG
constexpr int BOSS_EFFECT_COLOR_B = 0x0438;      // getBossEffectColorB
constexpr int BOSS_EFFECT_BLEND_RATIO = 0x0440;  // getBossEffectBlendRatio
constexpr int BOSS_EFFECT_OUTLINE = 0x0444;      // getBossEffectOutLine

// --- Depth of Field ---
constexpr int DOF_SW = 0x0450;      // getDepthOfFieldSw
constexpr int DOF_LEVEL = 0x0454;   // getDepthOfFieldLevel
constexpr int DOF_PLANES = 0x0458;  // getDepthOfFieldPlanes
constexpr int DOF_NEAR_Z = 0x045c;  // getDepthOfFieldNearZ

// --- Fog (underwater) ---
constexpr int FOG_UNDERWATER = 0x04a8;  // getFogUnderWater

// --- Solar Flare ---
constexpr int SOLAR_FLARE_SW = 0x61e0;          // getSolarFlareSw
constexpr int SOLAR_FLARE_PANEL_Z = 0x61e4;     // getSolarFlarePanelZ
constexpr int SOLAR_FLARE_SAMPLE_PIX = 0x61e8;  // getSolarFlareSamplePix
constexpr int SOLAR_FLARE_BLUR = 0x61ec;        // getSolarFlareBlur
constexpr int SOLAR_FLARE_SOLAR_LVL = 0x61f0;   // getSolarFlareSolarLevel
constexpr int SOLAR_GLOW_LEVEL = 0x61f4;        // getSolarGlowLevel
constexpr int SOLAR_FLARE_COLOR_R = 0x61f8;     // getSolarFlareColorR
constexpr int SOLAR_FLARE_COLOR_G = 0x61fc;     // getSolarFlareColorG
constexpr int SOLAR_FLARE_COLOR_B = 0x6200;     // getSolarFlareColorB

// --- Refraction ---
constexpr int REFRACT_BLUR_SPEED = 0x6188;       // getRefractBlurSpeed
constexpr int REFRACT_BLUR_SPEED_RAND = 0x618c;  // getRefractBlurSpeedRand
constexpr int REFRACT_BLUR_LEVEL = 0x6190;       // getRefractBlurLevel
constexpr int REFRACT_BLUR_LEVEL_RAND = 0x6194;  // getRefractBlurLevelRand
constexpr int REFRACT_LENGTH_RATIO = 0x6198;     // getRefractLengthRatio
constexpr int REFRACT_BLEND_RATIO = 0x619c;      // getRefractBlendRatio
constexpr int REFRACT_BRIGHTNESS = 0x61a0;       // getRefractBrightness

// --- Shadow ---
constexpr int SHADOW_DISP_FLAG = 0x61c4;  // getShadowDispFlag
constexpr int SHADOW_INTENSITY = 0x61cc;  // getShadowIntensity
constexpr int SHADOW_DEBUG = 0x61d0;      // getShadowDebug

// --- Background ---
constexpr int BG_ANTI_LEVEL = 0x0338;   // getBgAntiLevel
constexpr int REF_BLUR_LEVEL = 0x6150;  // getRefBlurLevel

// --- Z-Fog ---
constexpr int ZFOG_DIVIDE = 0x65a4;          // getZFogDivide
constexpr int ZFOG_WIDTH = 0x65a8;           // getZFogWidth
constexpr int ZFOG_FAR_MARGIN = 0x65ac;      // getZFogFarMargin
constexpr int ZFOG_SCISSOR_MARGIN = 0x65b0;  // getZFogScissorMargin
constexpr int BG_FOG_OFFSET = 0x65b4;        // getBgFogOffset
constexpr int ZFOG_FAR = 0x65b8;             // getZFogFar

// --- Frame Buffer ---
constexpr int FB_OFS_U = 0x58c0;    // getFBOfsU
constexpr int FB_OFS_V = 0x58c4;    // getFBOfsV
constexpr int FB_OFS_X = 0x58c8;    // getFBOfsX
constexpr int FB_OFS_Y = 0x58cc;    // getFBOfsY
constexpr int MBLUR = 0x58ac;       // getMBlur
constexpr int BRIGHTNESS = 0x58b0;  // getBrightness
constexpr int FS_EFFECT = 0x58b4;   // getFullScreenEffect

// --- Texture ---
constexpr int TEX_TRANS_ENABLE = 0x659c;  // getTexTransEnableFlag

// --- Water ---
constexpr int IS_IN_WATER = 0x6184;  // getIsInWater

// --- Gameplay Flags ---
constexpr int ADD_MOTION_ENABLE = 0x6610;    // getAddMotionEnableFlag
constexpr int IK_CONTROL_ENABLE = 0x6614;    // getIkControlEnableFlag
constexpr int ROOT_MOVE_DISABLE = 0x6618;    // getRootMoveDisableFlag
constexpr int AIR_RESIST_ENABLE = 0x6b44;    // getAirResistEnableFlag
constexpr int DISABLE_EXTEND_WALL = 0x6b48;  // getDisableExtendWallFlag
constexpr int EDGE_HANG_DEBUG = 0x6b40;      // getEdgeHangDebugFlag
constexpr int JUMP_SPEED_LIMIT = 0x6b28;     // getJumpSpeedLimitEnableFlag
constexpr int LOCAL_ACCEL_DISP = 0x6b14;     // getLocalAccelDispFlag
constexpr int ROOT_FITTING_ENABLE = 0x6bd0;  // getRootFittingEnableFlag
constexpr int ROOT_FITTING_MODE = 0x6bd4;    // getRootFittingMode
constexpr int IK_EXPRESSION_SW = 0x6bd8;     // getIkExpressionSw

// --- Particle ---
constexpr int PARTICLE_GEODISP_GRP = 0x2630;    // get_particle_geodispobj_group
constexpr int PARTICLE_CAMERA_DATA = 0x2640;    // get_particle_camera_data
constexpr int PARTICLE_PRINTF_LEVEL = 0x70c8;   // get_particle_printf_disp_level
constexpr int PARTICLE_DISP = 0x70ec;           // getPtclDisp
constexpr int PARTICLE_GL_DRAW_LIMIT = 0x70f4;  // get_set_limit_gl_draw_particle_flag

// --- Sprite ---
constexpr int SPRITE_DISP_FLAG = 0x62a0;  // getSpriteDispFlag
constexpr int FONT_BOARD = 0x5a68;        // getFontBoard

// --- Debug ---
constexpr int DEB_PC_WIN_SW = 0x9f18;          // getDebPcWinSw
constexpr int DEB_PC_WIN_TYPE = 0x9f1c;        // getDebPcWinType
constexpr int DEB_PC_WIN_CATEGORY = 0x9f20;    // getDebPcWinCategory
constexpr int MEMORY_INFO_MODE = 0x6ce0;       // getMemoryInfoMode
constexpr int STACK_VIEW_FLAG = 0x6d78;        // getStackViewFlag
constexpr int OBJ_INIT_MSG_DEBUG = 0x6c34;     // getObjInitMessageDebugSw
constexpr int SUB_OBJ_DISP_SW = 0x6c04;        // getSubObjDispSw
constexpr int SHEET_DEBUG_NO_LOAD = 0x9efc;    // getSheetDebugNoLoadMode
constexpr int SE_TRIGGER_TEST = 0x9f54;        // getSETriggerTestMode
constexpr int COL_ATTR_CAM_SEL_FLAG = 0x9f34;  // get_col_attr_cam_region_select_flag
constexpr int COL_ATTR_CAM_SEL_IDX = 0x9f38;   // get_col_attr_cam_region_select_index
constexpr int SCREEN_SIZE_SCALE = 0x9f40;      // get_screen_size_scale_screen_matrix

// --- LWS ---
constexpr int LWS_DEBUG_MODE = 0x6dc0;     // getLWSDebugMode
constexpr int LWS_DEBUG_MODE_2 = 0x6dc4;   // getLWSDebugMode2
constexpr int EXTERNAL_LWS_FLAG = 0x6dc8;  // getExternalLWSFlag

// --- Motion/Animation Debug ---
constexpr int MOTION_BLUR_SW = 0x6c0c;          // getMotionBlurSw
constexpr int MOTION_DEBUG_PRINT = 0x6624;      // getMotionDebugPrintMode
constexpr int MOTION_INTERP_MODE = 0x6b24;      // getMotionInterpMode
constexpr int MOTION_PRINT_TARGET = 0x6af0;     // getMotionPrintTarget
constexpr int SCRIPT_SWITCH_DISP = 0x6b18;      // getScriptSwitchDispSw
constexpr int COLLISION_DISABLE_PLAY = 0x662c;  // getCollisionDisableAtDirectPlayFlag

// --- Collision Debug ---
constexpr int COL_LIGHT_DEBUG_STS = 0x6c24;    // getColLightDebugSts
constexpr int COL_DEBUG_GRAPH_MODE = 0x6f10;   // getCollisionDebugGraphMode
constexpr int COL_VIRTUAL_WALL_DISP = 0x6f14;  // getCollisionVirtualWallDispFlag
constexpr int VOL_COL_DEBUG_MODE = 0x6f0c;     // getVolumeCollisionDebugMode
constexpr int MEMORY_INFO_LIGHT_SW = 0x6ce4;   // getMemoryInfoLightSw

// --- Clip/Render Constants ---
constexpr int GAZE_IK_WORK_SIZE_C = 0x00c0;  // getSizeGazeIKWork (192 bytes)
constexpr int MAX_OBJECT_ANIM_CAM = 0x0032;  // get_max_object_animation_camera_region (50)
}

namespace CameraContextDefaults {
constexpr float ASPECT_CORRECTION = 0.94f;               // 0x3f70a3d7 at +0x08
constexpr float FAR_CLIP = 500.0f;                       // 0x43fa0000 at +0x10
constexpr float RENDER_TARGET_SZ = 2048.0f;              // 0x45000000 at +0x1c and +0x20
constexpr float NEAR_PARAM = 0.25f;                      // 0x3e800000 at +0x24
constexpr float Z_BUFFER_RANGE = 0x1.ffc7a00000000p+23;  // 0x4b7fe3d0 at +0x28
constexpr float NEAR_Z = 0x1.9999980000000p-5;           // 0x3d4ccccc at +0x2c
constexpr float MAX_VIEW_DIST = 65536.0f;                // 0x47800000 at +0x30
}

// Exact port of is_camera_lws_animation_using (PREVIEW MANAGER 0x402DA998)
// UPGRADED: mods -- is_camera_lws_animation_using is hookable
inline int32_t is_camera_lws_animation_using(const uint32_t* work) {
    AOM_MOD_HOOK(is_camera_lws_animation_using, work);
    return static_cast<int32_t>(*work != 0u);  // sltu v0,zero,v0
}

namespace CameraLWSType {
constexpr int MAIN = 0;
constexpr int SUB = 1;
constexpr int INTEREST = 2;
constexpr int FIXED_POINT = 3;
}

// Exact port of AddSortObj (PREVIEW MANAGER 0x4028b020):

struct SortEntry {
    int32_t userData;  // +0x00
    float sortKey;     // +0x04: sort distance
    int32_t prev;      // +0x08: prev entry pointer
    int32_t next;      // +0x0c: next entry pointer
};

struct SortList {
    uint32_t buckets;    // +0x00: bucket array
    int32_t numBuckets;  // +0x04
    float invMaxDist;    // +0x08: 1/maxDistance for bucket scaling
    int32_t sortMode;    // +0x0c: 0=ascending, 1=descending
    int32_t iterBucket;  // the bucket GetFirstSortObj / GetNextSortObj are on  // guess
};
static_assert(offsetof(SortEntry, userData) == 0x00);
static_assert(offsetof(SortEntry, sortKey) == 0x04);
static_assert(offsetof(SortEntry, prev) == 0x08);
static_assert(offsetof(SortEntry, next) == 0x0C);
static_assert(offsetof(SortList, buckets) == 0x00);
static_assert(offsetof(SortList, numBuckets) == 0x04);
static_assert(offsetof(SortList, invMaxDist) == 0x08);
static_assert(offsetof(SortList, sortMode) == 0x0C);
static_assert(offsetof(SortList, iterBucket) == 0x10);
static_assert(sizeof(SortList) == 0x14);  // CreateSortList allocates 0x14

// Exact port of AddSortObj (PREVIEW MANAGER 0x4028B020):
// UPGRADED: mods -- AddSortObj is hookable
inline void AddSortObj(int32_t* listPtr, int32_t entryValue) {
    AOM_MOD_HOOK(AddSortObj, listPtr, entryValue);
    const int32_t list = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(listPtr)));
    const int32_t entry = entryValue;

    SortEntry* const entryObj = ::kernel::ps2mem::ps2ptr<SortEntry>(static_cast<uint32_t>(entry));
    const SortList* const listObj = ::kernel::ps2mem::ps2ptr<SortList>(static_cast<uint32_t>(list));

    const float key = entryObj->sortKey;
    const int32_t buckets = static_cast<int32_t>(listObj->buckets);
    const int numBuckets = listObj->numBuckets;
    const float invMaxDist = listObj->invMaxDist;
    const int mode = listObj->sortMode;

    int rawIdx = static_cast<int>(key * invMaxDist);
    int idx = numBuckets - 1;
    if (rawIdx < numBuckets) {
        idx = 0;
        if (rawIdx >= 0)
            idx = rawIdx;
    }
    if (mode == 1)
        idx = (numBuckets - idx) - 1;

    const int32_t bucketSlot = buckets + idx * 4;  // &buckets[idx]
    int32_t cur = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(bucketSlot));

    if (cur == 0) {
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(bucketSlot)) = entry;
        entryObj->prev = 0;  // prev
        entryObj->next = 0;  // next
        return;
    }

    while (true) {
        const int32_t node = cur;
        SortEntry* const nodeObj = ::kernel::ps2mem::ps2ptr<SortEntry>(static_cast<uint32_t>(node));
        const float nodeKey = nodeObj->sortKey;
        bool goTail = false;

        if (mode != 0 || key <= nodeKey) {
            if (mode != 1) {
                // mode==0, key <= sortKey: insert toward head
            } else if (nodeKey <= key) {
                // mode==1, sortKey <= key: insert toward head
            } else {
                goTail = true;  // mode==1, sortKey > key: toward tail
            }
        } else {
            goTail = true;  // mode==0, key > sortKey: toward tail
        }

        if (goTail) {
            cur = nodeObj->prev;  // prev
            if (cur == 0) {
                entryObj->prev = 0;
                entryObj->next = node;
                nodeObj->prev = entry;
                return;
            }
            continue;
        }

        // Insert toward head (next/0x0c direction)
        const int32_t headward = nodeObj->next;
        if (headward == 0) {
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(bucketSlot)) = entry;
            entryObj->next = 0;
            entryObj->prev = node;
            nodeObj->next = entry;
            return;
        }
        ::kernel::ps2mem::ps2ptr<SortEntry>(static_cast<uint32_t>(headward))->prev = entry;
        entryObj->prev = node;
        entryObj->next = headward;
        nodeObj->next = entry;
        return;
    }
}

// --- Manager Global State Offsets (batch 2) ---
// These offsets were decompiled from additional get* functions.
namespace ManagerState {
// --- Motion/Animation Flags ---
constexpr int ADD_MOTION_ENABLE = 0x6610;         // getAddMotionEnableFlag
constexpr int IK_CONTROL_ENABLE = 0x6614;         // getIkControlEnableFlag
constexpr int ROOT_MOVE_DISABLE = 0x6618;         // getRootMoveDisableFlag
constexpr int MOTION_DEBUG_PRINT = 0x6624;        // getMotionDebugPrintMode
constexpr int COLLISION_DISABLE_DIRECT = 0x662c;  // getCollisionDisableAtDirectPlayFlag

// --- Motion Print/Debug ---
constexpr int MOTION_PRINT_TARGET = 0x6af0;      // getMotionPrintTarget
constexpr int LOCAL_ACCEL_DISP = 0x6b14;         // getLocalAccelDispFlag
constexpr int SCRIPT_SWITCH_DISP = 0x6b18;       // getScriptSwitchDispSw
constexpr int MOTION_INTERP_MODE = 0x6b24;       // getMotionInterpMode
constexpr int JUMP_SPEED_LIMIT_ENABLE = 0x6b28;  // getJumpSpeedLimitEnableFlag
constexpr int EDGE_HANG_DEBUG = 0x6b40;          // getEdgeHangDebugFlag
constexpr int AIR_RESIST_ENABLE = 0x6b44;        // getAirResistEnableFlag
constexpr int DISABLE_EXTEND_WALL = 0x6b48;      // getDisableExtendWallFlag
constexpr int ROOT_FITTING_ENABLE = 0x6bd0;      // getRootFittingEnableFlag
constexpr int ROOT_FITTING_MODE = 0x6bd4;        // getRootFittingMode
constexpr int IK_EXPRESSION_SW = 0x6bd8;         // getIkExpressionSw/SwBool

// --- Layout/Sub Display ---
constexpr int SUB_OBJ_DISP = 0x6c04;        // getSubObjDispSw
constexpr int MOTION_BLUR_SW = 0x6c0c;      // getMotionBlurSw
constexpr int OBJ_INIT_MSG_DEBUG = 0x6c34;  // getObjInitMessageDebugSw
constexpr int MEMORY_INFO_MODE = 0x6ce0;    // getMemoryInfoMode
constexpr int MEMORY_INFO_LIGHT = 0x6ce4;   // getMemoryInfoLightSw

// --- LWS/Stack/Script ---
constexpr int LWS_DEBUG_MODE = 0x6dc0;     // getLWSDebugMode
constexpr int LWS_DEBUG_MODE_2 = 0x6dc4;   // getLWSDebugMode2
constexpr int EXTERNAL_LWS_FLAG = 0x6dc8;  // getExternalLWSFlag
constexpr int STACK_VIEW_FLAG = 0x6d78;    // getStackViewFlag

// --- Micro Code ---
// getMicroCodeAddress(idx) = *(idx * 4 + 0x6ea0)

// --- Collision Debug ---
constexpr int VOLUME_COLL_DEBUG = 0x6f0c;  // getVolumeCollisionDebugMode
constexpr int COLL_DEBUG_GRAPH = 0x6f10;   // getCollisionDebugGraphMode
constexpr int COLL_VWALL_DISP = 0x6f14;    // getCollisionVirtualWallDispFlag

// --- Particle ---
constexpr int PTCL_DISP = 0x70ec;  // getPtclDisp

// --- Gaze IK ---
constexpr int GAZE_IK_WORK_SIZE = 0xc0;  // getSizeGazeIKWork (constant, not offset)

// --- Sheet/SE/Movie ---
constexpr int SHEET_DEBUG_NO_LOAD = 0x9efc;  // getSheetDebugNoLoadMode
constexpr int SE_TRIGGER_TEST = 0x9f54;      // getSETriggerTestMode
}

// Exact port of spriteDraw (RETAIL MANAGER 0x402D6F10)
// UPGRADED: mods -- spriteDraw is hookable
// One textured sprite in the open gsReg packet; the caller has set TEX0.
inline void spriteDraw(int x, int y, int w, int h, int z, int u0, int v0, int u1, int v1, int r, int g, int b, int a) {
    AOM_MOD_HOOK(spriteDraw, x, y, w, h, z, u0, v0, u1, v1, r, g, b, a);
    // 32-bit sll/addu results are sign-extended into the 64-bit register before the dsll/or.
    auto w32 = [](int32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(v)); };
    const uint64_t zw = static_cast<uint64_t>(static_cast<uint32_t>(z)) << 32;
    const uint64_t fog = 0xFF00ull << 48;
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 342);  // PRIM 0x156
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>(w32(r) | (0xFE00ull << 46) | (w32(g) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                                         (w32(b) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                                         (w32(a) << ::kernel::gsp1::RGBAQ_A_SHIFT)));  // RGBAQ, Q = 1.0f
    ::kernel::gsReg(::kernel::gsp1::R_UV,
                    static_cast<int64_t>(w32(u0 << 4) | (w32(v0 << 4) << ::kernel::gsp1::UV_V_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(w32((x << 4) + 0x8000) |
                                         (zw | (w32((y << 4) + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT)) | fog));
    ::kernel::gsReg(::kernel::gsp1::R_UV,
                    static_cast<int64_t>(w32(u1 << 4) | (w32(v1 << 4) << ::kernel::gsp1::UV_V_SHIFT)));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(w32(((x + w) << 4) + 0x8000) |
                                         (zw | (w32(((y + h) << 4) + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT)) |
                                         fog));  // j gsReg
}

// Exact port of mouseDrawCursor (RETAIL MANAGER 0x402D17D8)
// UPGRADED: mods -- mouseDrawCursor is hookable
// UNRECOVERABLE: the int-vs-float ARGUMENT ORDER. a0 holds the cursor type while x and y arrive
// in f12/f13, and the PS2 EABI draws GPR and FP arguments from INDEPENDENT pools, so
// (int,float,float), (float,int,float) and (float,float,int) all compile to byte-identical PS2
// code. This is a CHOICE, not a derivation. Tie-breaker: there are no existing call sites to
// keep consistent (the tree's only mouseDrawCursor text was an empty MouseBackend::drawCursor()
// member), so the fallback rule is register order as read -- a0 first, then f12, then f13.
inline void mouseDrawCursor(int cursorType, float x, float y) {
    AOM_MOD_HOOK(mouseDrawCursor, cursorType, x, y);
    const float elapsed =
        ::kernel::iosGetSecondFromTCount(static_cast<std::int64_t>(::kernel::platform::iosGetTCountExtension())) -
        mouseLastEventTime();
    // 40113b94 `lui at,0x40a0` -> 5.0f; 40113ba0 `c.olt.s f2,f0` is 5.0 < elapsed, and the
    // bc1tl at 40113ba4 takes the early-exit tail. Hide the cursor after five idle seconds.
    if (5.0f < elapsed)
        return;
    if (cursorType == 6)
        return;  // 40113bb0 beql s0,6 -> same tail

    ::kernel::gsRegBegin();  // 40113bb8
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                        (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // ALPHA_1, FIX 0x80
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 0);  // TEX1_1; TEX0 is never written here
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0000000000030000LL);

    int xoff, yoff, srcX, srcY;
    if (cursorType == 2) {
        xoff = -8;
        yoff = -4;
        srcX = 48;
        srcY = 0;
    } else if (cursorType == 1) {
        xoff = -4;
        yoff = -8;
        srcX = 32;
        srcY = 16;
    } else if (cursorType == 3) {
        xoff = -8;
        yoff = -8;
        srcX = 48;
        srcY = 16;
    } else if (cursorType == 4) {
        xoff = -8;
        yoff = -8;
        srcX = 32;
        srcY = 32;
    } else {
        xoff = 0;
        yoff = 0;
        srcX = 32;
        srcY = 0;
    }

    spriteDraw(static_cast<int>(x + static_cast<float>(xoff)), static_cast<int>(y + static_cast<float>(yoff)), 16, 16,
               0x00FFFFFF, srcX, srcY, srcX + 16, srcY + 16, 255, 255, 255, 128);

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x000000000005000DLL);  // 40113ce0  TEST_1 restore
    ::kernel::gsRegEnd();                                             // 40113cf8  j 0x400160b0  TAIL CALL
}

inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor, int32_t dstFactor);

// Exact port of spriteDrawUVSensitive (RETAIL MANAGER 0x402D7088)
// UPGRADED: mods -- spriteDrawUVSensitive is hookable
inline void spriteDrawUVSensitive(int x, int y, int w, int h, int z, int u0, int v0, int u1, int v1, int r, int g,
                                  int b, int a) {
    AOM_MOD_HOOK(spriteDrawUVSensitive, x, y, w, h, z, u0, v0, u1, v1, r, g, b, a);
    manager::Sprite spr = {};
    spr.posX = static_cast<float>(x);
    spr.posY = static_cast<float>(y);
    // z has no host-sprite field: retail 0x402D70FC puts it in XYZ2 bits 32-63 of both vertices.
    spr.texWidth = static_cast<float>(w);
    spr.texHeight = static_cast<float>(h);
    spr.scaleX = 1.0f;
    spr.scaleY = 1.0f;
    spr.rotation = 0.0f;
    spr.fade = 1.0f;
    spriteSetBlendMode(&spr, 1, 0, 0);

    // RGBAQ, one channel per argument (the packed-ABGR unpack this replaced had no operand).
    spr.red = static_cast<uint8_t>(r & 0xFF);
    spr.green = static_cast<uint8_t>(g & 0xFF);
    spr.blue = static_cast<uint8_t>(b & 0xFF);
    spr.alpha = static_cast<uint8_t>(a & 0xFF);

    // UV coordinates
    spr.u0 = u0;
    spr.v0 = v0;
    spr.u1 = u1;
    spr.v1 = v1;

    if (!AOM_DBG_ON(DiagTexfastColor))
        return;
    bgfx::TextureHandle tex = BGFX_INVALID_HANDLE;
    manager::getSpriteBackend().draw(spr, tex);
}

// ============================================================================
// Sprite Object Management (PS2 hardware connectors)
// ============================================================================

// Exact port of spriteCreateObject (RETAIL MANAGER 0x4022A218)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40224E30 -- allocate, then spriteInitObject (retail layout)
// UPGRADED: mods -- spriteCreateObject is hookable
inline void* spriteCreateObject(void* allocator, void* texData) {
    AOM_MOD_HOOK(spriteCreateObject, allocator, texData);
    void* const mem = kernel::iosMallocAlign(
        static_cast<kernel::Partition>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(allocator))),
        SPRITE_OBJECT_SIZE, 16);
    ::manager::Sprite* const memObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(mem));
    Sprite* const spr = memObj;

    const uint32_t texData32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(texData));
    const uint32_t texHdr = ::kernel::ps2mem::ps2ptr<const ::manager::TexObject>(texData32)->ntoHeader;
    const int widthBits =
        ::kernel::ps2mem::ps2ptr<const ::manager::NtoHeader>(texHdr)->log2WidthBits & ::manager::kNtoFormatLog2SizeMask;
    const int heightBits =
        (::kernel::ps2mem::ps2ptr<const ::manager::NtoHeader>(texHdr)->format >> ::manager::kNtoFormatLog2HeightShift) &
        ::manager::kNtoFormatLog2SizeMask;
    spr->init(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(texData)), widthBits, heightBits);
    return mem;
}

// Exact port of spriteSetPosition (RETAIL MANAGER 0x4022A278)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227338 -- no z store
// UPGRADED: mods -- spriteSetPosition is hookable
inline void spriteSetPosition(void* spriteObjRaw, float x, float y) {
    AOM_MOD_HOOK(spriteSetPosition, spriteObjRaw, x, y);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->posY = y;
    spr->posX = x;
}

// Exact port of spriteSetScale (RETAIL MANAGER 0x4022A3D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227488 -- scale at +0x40/+0x44
// UPGRADED: mods -- spriteSetScale is hookable
inline void spriteSetScale(void* spriteObjRaw, float scaleX, float scaleY) {
    AOM_MOD_HOOK(spriteSetScale, spriteObjRaw, scaleX, scaleY);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->scaleX = scaleX;
    spr->scaleY = scaleY;
}

// Exact port of spriteSetRotation (RETAIL MANAGER 0x4022A3E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227498 -- rotation is the low word of +0x48
// UPGRADED: mods -- spriteSetRotation is hookable
inline void spriteSetRotation(void* spriteObjRaw, float rotation) {
    AOM_MOD_HOOK(spriteSetRotation, spriteObjRaw, rotation);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->rotation = rotation;
}

// Exact port of spriteSetColor (RETAIL MANAGER 0x4022A3B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227470 -- RGBA at +0x04..+0x07
// UPGRADED: mods -- spriteSetColor is hookable
inline void spriteSetColor(void* spriteObjRaw, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    AOM_MOD_HOOK(spriteSetColor, spriteObjRaw, r, g, b, a);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->alpha = a;
    spr->red = r;
    spr->green = g;
    spr->blue = b;
}

// Exact port of spriteSetFade (RETAIL MANAGER 0x4022A478)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402274F0 -- fade at +0x08
// UPGRADED: mods -- spriteSetFade is hookable
inline void spriteSetFade(void* spriteObjRaw, float fade) {
    AOM_MOD_HOOK(spriteSetFade, spriteObjRaw, fade);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    spriteObj->fade = fade;
}

// Exact port of spriteSetBlendMode (RETAIL MANAGER 0x4022A3E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402274A0 -- mode, source, destination in bits 40-47 of +0x48
// UPGRADED: mods -- spriteSetBlendMode is hookable
inline void spriteSetBlendMode(void* spriteObjRaw, int32_t mode, int32_t srcFactor, int32_t dstFactor) {
    AOM_MOD_HOOK(spriteSetBlendMode, spriteObjRaw, mode, srcFactor, dstFactor);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    uint64_t w = spr->renderWord;
    w = (w & ~(::manager::kSpriteBlendModeMask << ::manager::kSpriteBlendModeShift)) |
        ((static_cast<uint64_t>(mode) & ::manager::kSpriteBlendModeMask) << ::manager::kSpriteBlendModeShift);
    w = (w & ~(3ULL << 44)) | ((static_cast<uint64_t>(static_cast<uint32_t>(srcFactor)) & 3) << 44);
    w = (w & ~(3ULL << 46)) | ((static_cast<uint64_t>(static_cast<uint32_t>(dstFactor)) & 3) << 46);
    spr->renderWord = w;
}

// Exact port of spriteSetPriority (RETAIL MANAGER 0x4022A480)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402274F8 -- one byte at +0x4C
// UPGRADED: mods -- spriteSetPriority is hookable
inline void spriteSetPriority(void* spriteObjRaw, int32_t priority) {
    AOM_MOD_HOOK(spriteSetPriority, spriteObjRaw, priority);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->priority = static_cast<uint8_t>(priority);
}

// Exact port of spriteSetTextureCoordinateUV (RETAIL MANAGER 0x4022A360)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227428 -- size at +0x38/+0x3C, ST bit 48 cleared
// UPGRADED: mods -- spriteSetTextureCoordinateUV is hookable
inline void spriteSetTextureCoordinateUV(void* spriteObjRaw, float u0, float v0, float width, float height) {
    AOM_MOD_HOOK(spriteSetTextureCoordinateUV, spriteObjRaw, u0, v0, width, height);
    ::manager::Sprite* const spriteObj =
        ::kernel::ps2mem::ps2ptr<::manager::Sprite>(reinterpret_cast<std::uintptr_t>(spriteObjRaw));
    manager::Sprite* const spr = spriteObj;
    spr->texHeight = height;
    spr->u0 = static_cast<int32_t>(u0);
    spr->v0 = static_cast<int32_t>(v0);
    spr->u1 = static_cast<int32_t>(u0 + width);
    spr->setSTMode(false);
    spr->v1 = static_cast<int32_t>(v0 + height);
    spr->texWidth = width;
}

// Exact port of spriteSetTextureCoordinateST (RETAIL MANAGER 0x4022A288)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227350 -- ST mode is bit 48 of +0x48
// UPGRADED: mods -- spriteSetTextureCoordinateST is hookable
// f14/f15 are a width and height: S1 = s0 + width, T1 = t0 + height.
inline void spriteSetTextureCoordinateST(void* spriteObjRaw, float s0, float t0, float width, float height) {
    AOM_MOD_HOOK(spriteSetTextureCoordinateST, spriteObjRaw, s0, t0, width, height);
    ::manager::Sprite* const spriteObj = reinterpret_cast<::manager::Sprite*>(spriteObjRaw);
    manager::Sprite* spr = spriteObj;
    spr->s0 = s0;
    spr->t0 = t0;
    spr->setSTMode(true);
    spr->t1 = t0 + height;
    spr->s1 = s0 + width;
}

// Exact port of spriteSetTextureCoordinateSTFromUV (RETAIL MANAGER 0x4022A2B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227380 -- ST mode is bit 48 of +0x48
// UPGRADED: mods -- spriteSetTextureCoordinateSTFromUV is hookable
//   (u, v, width, height) arrive in f12..f15; a0 is the only GPR argument. The texture size comes
//   from the NTO2 header (*(sourceRef+0x20), word +0x1c), not from texWidth/texHeight, which
//   setTextureCoordinateUV overwrites with a rect extent.
inline void spriteSetTextureCoordinateSTFromUV(void* spriteObjRaw, float u, float v, float width, float height) {
    AOM_MOD_HOOK(spriteSetTextureCoordinateSTFromUV, spriteObjRaw, u, v, width, height);
    ::manager::Sprite* const spriteObj = reinterpret_cast<::manager::Sprite*>(spriteObjRaw);
    manager::Sprite* spr = spriteObj;
    const std::uint32_t hdr =  // 40077380 lw v0,0(a0)
        ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(spr->texture))
            ->ntoHeader;                                                                   // 40077394 lw v1,32(v0)
    const std::uint32_t sz = ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(hdr)->format;  // 400773a0 lw v0,28(v1)
    const float texW =
        static_cast<float>(1 << ((sz >> ::manager::kNtoFormatLog2WidthShift) & ::manager::kNtoFormatLog2SizeMask));
    const float texH =
        static_cast<float>(1 << ((sz >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask));
    spr->setSTMode(true);
    u += 0.5f;
    v += 0.5f;
    const float u1 = u + width;
    const float v1 = v + height;
    const float rw = ::vu0::ps2_div(1.0f, texW);
    const float rh = ::vu0::ps2_div(1.0f, texH);
    spr->s1 = u1 * rw;
    spr->s0 = u * rw;
    spr->t1 = v1 * rh;
    spr->t0 = v * rh;
}

// Exact port of spriteDrawNoTex (RETAIL MANAGER 0x402D71E8)
// UPGRADED: mods -- spriteDrawNoTex is hookable
// One untextured SPRITE as gsReg writes; x, y are relative to the current DC's XYOFFSET.
inline void spriteDrawNoTex(int x, int y, int w, int h, int z, int r, int g, int b, int a) {
    AOM_MOD_HOOK(spriteDrawNoTex, x, y, w, h, z, r, g, b, a);
    auto sx = [](int32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(v)); };
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 0x146);
    ::kernel::gsReg(
        ::kernel::gsp1::R_RGBAQ,
        static_cast<int64_t>((sx(r) | (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT)) |
                             ((sx(b) << ::kernel::gsp1::RGBAQ_B_SHIFT) | (sx(g) << ::kernel::gsp1::RGBAQ_G_SHIFT)) |
                             (sx(a) << ::kernel::gsp1::RGBAQ_A_SHIFT)));
    const uint64_t zf = (sx(z) << ::kernel::gsp1::XYZ_Z_SHIFT) | (0xFFull << ::kernel::gsp1::XYZF_F_SHIFT);
    ::kernel::gsReg(
        ::kernel::gsp1::R_XYZF2,
        static_cast<int64_t>(sx((x << 4) + 0x8000) | (sx((y << 4) + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT) | zf));
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(sx(((x + w) << 4) + 0x8000) |
                                         (sx(((y + h) << 4) + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT) | zf));
}

// Exact port of mouseMoveCursorPosition (PREVIEW MANAGER 0x402C43F0)
// UPGRADED: mods -- mouseMoveCursorPosition is hookable
inline void mouseMoveCursorPosition(float dx, float dy) {
    AOM_MOD_HOOK(mouseMoveCursorPosition, dx, dy);
    float* const cursor = &usbMouseState();  // sect13 base + 0x67F8
    cursor[0] = cursor[0] + dx;              // lwc1 f0 / add.s / swc1
    cursor[1] = cursor[1] + dy;              // lwc1 f1 / add.s / swc1
}

// ============================================================================
// Texture / VRAM Hardware Connector Stubs
// ============================================================================

// Exact port of loadImage (PREVIEW MANAGER 0x402E4430)
inline void loadImage(int32_t dmaChain) {
    kernel::iosDlPushLayer(27);                            // 40134440
    kernel::iosDlChainTailCurrent(dmaChain & 0x0FFFFFFF);  // 40134450
    kernel::iosDlPopLayer();                               // 40134460 (tail call)
}

// Exact port of setBossEffectTexture (RETAIL MANAGER 0x4020A138)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4020A0E8 -- TBP0 past the frame buffers (getFrameBufferSizeTBP + w*h/64), TEST 0x51003
// UPGRADED: mods -- setBossEffectTexture is hookable
// The 256x256 PSMCT32 target bossDeathEffectBegin draws the death mask into, as TEX0 of both contexts.
inline void setBossEffectTexture() {
    AOM_MOD_HOOK(setBossEffectTexture);
    if (!(bossEffectFlags() & 1))
        return;
    auto tex0 = []() {
        const int32_t base = ::kernel::getFrameBufferSizeTBP();  // 4020a190
        const int32_t width = ::kernel::getDrawScreenWidth();
        const int32_t height = ::kernel::getDrawScreenHeight();
        int32_t tw = 0;
        while ((1 << tw) < 256) {
            if (++tw >= 11) {
                tw = -1;
                break;
            }
        }
        int32_t th = 0;
        while ((1 << th) < 256) {
            if (++th >= 11) {
                th = -1;
                break;
            }
        }
        const int32_t tbp = base + ((width * height) >> 6);  // 4020a234 sra / 4020a23c addu
        return static_cast<int64_t>(
            static_cast<uint64_t>(static_cast<int64_t>(tbp | (4 << ::kernel::gsp1::TEX0_TBW_SHIFT))) |
            (static_cast<uint64_t>(static_cast<int64_t>(tw)) << ::kernel::gsp1::TEX0_TH_SHIFT) |
            (static_cast<uint64_t>(static_cast<int64_t>(th)) << ::kernel::gsp1::TEX0_TW_SHIFT) |
            (static_cast<uint64_t>(0x8000) << 19));
    };
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEXFLUSH, 1);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x51003);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, tex0());
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 0x60);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_2, 0x51003);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_2, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_2, tex0());
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_2, 0x60);
    ::kernel::gsRegEnd();
}

inline int getFogNearDist() {
    return cell::manager::fogNearDist;
}

// Exact port of getFogFarDist (PREVIEW MANAGER 0x4020dd48) -- .bss+0xD0, see the block above.
// UPGRADED: mods -- getFogFarDist is hookable
inline int getFogFarDist() {
    AOM_MOD_HOOK(getFogFarDist);
    return cell::manager::fogFarDist;
}

// Exact port of getFogNearRate (PREVIEW MANAGER 0x4020dd58) -- .bss+0xD4, see the block above.
// UPGRADED: mods -- getFogNearRate is hookable
inline int getFogNearRate() {
    AOM_MOD_HOOK(getFogNearRate);
    return cell::manager::fogNearRate;
}

// Exact port of getFogFarRate (PREVIEW MANAGER 0x4020dd68) -- .bss+0xD8, see the block above.
// UPGRADED: mods -- getFogFarRate is hookable
inline int getFogFarRate() {
    AOM_MOD_HOOK(getFogFarRate);
    return cell::manager::fogFarRate;
}

// Exact port of getFogUnderWater (PREVIEW MANAGER 0x4020dd98):
// UPGRADED: mods -- getFogUnderWater is hookable
inline int* getFogUnderWater() {
    AOM_MOD_HOOK(getFogUnderWater);
    return ::kernel::ps2mem::ps2ptr<int>(cell::manager::fogUnderWater);
}

// Exact port of getFogFactor0 (PREVIEW MANAGER 0x4020DFA0):
// UPGRADED: mods -- getFogFactor0 is hookable
inline float getFogFactor0() {
    AOM_MOD_HOOK(getFogFactor0);
    const ::manager::FogCellParams* const cur = fogCurrentParams();
    float nearDist = cur->nearDist;
    float farDist = cur->farDist;
    float nearRate = cur->nearRate;
    float farRate = cur->farRate;
    return ::vu0::ps2_div((farDist * nearDist * (nearRate - farRate)), (farDist - nearDist));
}

// Exact port of getFogFactor1 (PREVIEW MANAGER 0x4020DFE0):
// UPGRADED: mods -- getFogFactor1 is hookable
inline float getFogFactor1() {
    AOM_MOD_HOOK(getFogFactor1);
    const ::manager::FogCellParams* const cur = fogCurrentParams();
    float nearDist = cur->nearDist;
    float farDist = cur->farDist;
    float nearRate = cur->nearRate;
    float farRate = cur->farRate;
    float rate = cur->rate;
    return (::vu0::ps2_div(((farRate - nearRate) * (farDist + nearDist)), (farDist - nearDist)) + farRate + nearRate) *
           rate;
}

// --- Camera Blur Getters ---

// getFullScreenEffect, getFBOfsU/V/X/Y, getMBlur — defined in render/graph_frame_init.h

// Exact port of getWideRatio (RETAIL MANAGER 0x402EB3E0)
// UPGRADED: mods -- getWideRatio is hookable
inline float getWideRatio() {
    AOM_MOD_HOOK(getWideRatio);
    return ::wideRatio();
}

// Global render state variable used by getRefractLengthRatio
inline float g_refractLengthRatio = 1.0f;

}  // namespace manager

// getTexTransEnableFlag — defined in render/zfog.h

// Exact port of GetAmbientLightObjGroup (PREVIEW MANAGER 0x4027ef88):

// Exact port of getSheetDebugNoLoadMode (PREVIEW MANAGER 0x402d8d28):
// UPGRADED: mods -- getSheetDebugNoLoadMode is hookable
//   Returns pointer to sheet debug no-load mode (constant address 0x4031397c)
inline int* getSheetDebugNoLoadMode() {
    AOM_MOD_HOOK(getSheetDebugNoLoadMode);
    return &sheetDebugNoLoadMode();
}

// Exact port of getDebPcWinSw (PREVIEW MANAGER 0x402d9058):
// UPGRADED: mods -- getDebPcWinSw is hookable
//   Returns pointer to PC window debug switch (constant address 0x40313998)
inline int* getDebPcWinSw() {
    AOM_MOD_HOOK(getDebPcWinSw);
    return &debPcWinSw();
}

// ============================================================================
// RETAIL-ONLY FUNCTIONS
// ============================================================================

// Exact port of graphFrameBufferReInitializeRequest (RETAIL MANAGER 0x40214A48)
// UPGRADED: mods -- graphFrameBufferReInitializeRequest is hookable
inline void graphFrameBufferReInitializeRequest(int param) {
    AOM_MOD_HOOK(graphFrameBufferReInitializeRequest, param);
    frameBufferReInitRequest() = 1;
    frameBufferReInitCallback() = param;
}

// Forward declaration for transMicroCode
void transMicroCode(int32_t microcodeId);

// Exact port of waterRefractionBegin (RETAIL MANAGER 0x402210B0)
// UPGRADED: mods -- waterRefractionBegin is hookable
inline void waterRefractionBegin(float frameDelta) {
    AOM_MOD_HOOK(waterRefractionBegin, frameDelta);
    const int32_t w = kernel::getDrawScreenWidth();   // 402210f0
    const int32_t h = kernel::getDrawScreenHeight();  // 402210f8

    // Three 16-byte RGBA templates, each read with two `ld` and written with two `sd` -- the
    // copy is TWO 8-byte moves, not four 4-byte ones.
    const int64_t* const rgbaSrc1 = &waterRefractionRgbaA();  // 40221170/74
    const int64_t* const rgbaSrc2 = &waterRefractionRgbaB();  // 40221250/58
    const int64_t* const rgbaSrc3 = &waterRefractionRgbaC();  // 40221344/4c

    int32_t rect[4];                                  // sp+0
    alignas(8) int32_t rgba1[4], rgba2[4], rgba3[4];  // sp+16/48/80
    int32_t uv1[4], uv2[4], uv3[4];                   // sp+32/64/96

    kernel::iosDlPushLayer(9);                                  // 40221104
    kernel::gsRegBegin();                                       // 4022110c
    kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);                  // 40221118
    kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000008000400080);  // 40221134
    kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);           // 40221144
    kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                  (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                      (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                      (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                      (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 40221150
    kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);                                     // 4022115c
    kernel::gsReg(::kernel::gsp1::R_PABE, 0);                                        // 40221168

    // --- sprite 1 -------------------------------------------------------------------------
    reinterpret_cast<int64_t*>(rgba1)[1] = rgbaSrc1[1];  // 4022117c/88
    reinterpret_cast<int64_t*>(rgba1)[0] = rgbaSrc1[0];  // 40221184/8c
    rect[0] = -2048;                                     // 40221190
    rect[1] = -2048;                                     // 40221194
    rect[2] = 4096;                                      // 40221198
    rect[3] = 4096;                                      // 4022119c
    uv1[2] = w * 16;                                     // 40221178/a0
    uv1[3] = h * 16;                                     // 40221180/a4
    uv1[0] = 4;                                          // 402211a8
    uv1[1] = 4;                                          // 402211b0
    kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                  kernel::getFrameBufferSizeFBP() | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 402211ac/bc
    kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, 0x0000780000007800);                          // 402211d0
    kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x000000FF00FF0000);                           // 402211e8
    {
        const int32_t tbp = kernel::getDrawBufferAddressTBP();  // 402211f0
        // 402211f8..4022120c is the compiler's signed /64: `slti`, `addiu +63`, `movn`, `sra 6`.
        kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                      tbp | (static_cast<int64_t>(w / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT)  // 40221214..20
                          | ((::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                             (9 << ::kernel::gsp1::TEX0_TW_SHIFT) | (9LL << ::kernel::gsp1::TEX0_TH_SHIFT) |
                             (1LL << ::kernel::gsp1::TEX0_TCC_SHIFT)));  // 40221204/08/24
    }
    kernel::spriteTexFast(rect[0], rect[1], rect[2], rect[3], 0x00FFFFFF,  // 4022122c..48
                          uv1, rgba1, 0);

    // --- sprite 2 -------------------------------------------------------------------------
    rect[1] = -1024;                                     // 4022125c
    reinterpret_cast<int64_t*>(rgba2)[1] = rgbaSrc2[1];  // 40221260/68
    reinterpret_cast<int64_t*>(rgba2)[0] = rgbaSrc2[0];  // 40221264/6c
    rect[0] = -1024;                                     // 40221270
    rect[2] = 2048;                                      // 40221274
    rect[3] = 2048;                                      // 40221278
    uv2[0] = 4;                                          // 4022127c
    uv2[1] = 4;                                          // 40221280
    uv2[2] = 4096;                                       // 40221284
    uv2[3] = 4096;                                       // 4022128c
    kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                  (kernel::getFrameBufferSizeFBP() + 32) | (2 << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 40221288..9c
    kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, 0x00007C0000007C00);                                 // 402212b0
    kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x0000007F007F0000);                                  // 402212c8
    {
        const int32_t tbp = kernel::getFrameBufferSizeTBP();  // 402212d0
        // TWO independent getTWH calls with the same argument -- not one result reused.
        const int64_t twhA = kernel::getTWH(256);  // 402212dc
        const int64_t twhB = kernel::getTWH(256);  // 402212e8
        kernel::gsReg(
            ::kernel::gsp1::R_TEX0_1,
            (tbp | (1LL << ::kernel::gsp1::TEX0_TCC_SHIFT))  // 402210cc/d0, f8
                | ((twhA << ::kernel::gsp1::TEX0_TW_SHIFT) |
                   (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT))                        // 402212f4/fc
                | ((twhB << ::kernel::gsp1::TEX0_TH_SHIFT) | (4 << ::kernel::gsp1::TEX0_TBW_SHIFT)));  // 40221300/08
    }
    kernel::spriteTexFast(rect[0], rect[1], rect[2], rect[3], 0x00FFFFFF,  // 40221320..3c
                          uv2, rgba2, 0);

    // --- sprite 3 -------------------------------------------------------------------------
    rect[1] = -2048;                                     // 40221348
    rect[3] = 4096;                                      // 40221350
    reinterpret_cast<int64_t*>(rgba3)[1] = rgbaSrc3[1];  // 40221354/5c
    reinterpret_cast<int64_t*>(rgba3)[0] = rgbaSrc3[0];  // 40221358/60
    rect[0] = -2048;                                     // 40221364
    rect[2] = 4096;                                      // 40221368
    uv3[1] = 4;                                          // 4022136c
    uv3[0] = 4;                                          // 40221370
    uv3[2] = 2048;                                       // 40221374
    uv3[3] = 2048;                                       // 4022137c
    kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                  kernel::getFrameBufferSizeFBP() | (4 << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 40221378/88
    kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, 0x0000780000007800);                          // 4022139c
    kernel::gsReg(::kernel::gsp1::R_SCISSOR_1, 0x000000FF00FF0000);                           // 402213b4
    {
        const int32_t tbp = kernel::getFrameBufferSizeTBP();                                              // 402213bc
        const int64_t twhC = kernel::getTWH(128);                                                         // 402213c8
        const int64_t twhD = kernel::getTWH(128);                                                         // 402213d4
        kernel::gsReg(::kernel::gsp1::R_TEX0_1, ((tbp + 1024) | (1LL << ::kernel::gsp1::TEX0_TCC_SHIFT))  // 402213dc/ec
                                                    | ((twhC << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                                       (2 << ::kernel::gsp1::TEX0_TBW_SHIFT))    // 402213e0/e4/e8
                                                    | (twhD << ::kernel::gsp1::TEX0_TH_SHIFT));  // 402213f4/40221400
    }
    kernel::spriteTexFast(rect[0], rect[1], rect[2], rect[3], 0x00FFFFFF,  // 40221408..24
                          uv3, rgba3, 0);

    // --- restore -------------------------------------------------------------------------
    kernel::gsReg(::kernel::gsp1::R_PABE, 1);          // 40221430
    kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x51001);  // 40221440
    {
        const int32_t tbp = kernel::getFrameBufferSizeTBP();  // 40221448
        const int64_t twhE = kernel::getTWH(256);             // 40221454
        const int64_t twhF = kernel::getTWH(256);             // 40221460
        kernel::gsReg(
            ::kernel::gsp1::R_TEX0_1,
            (tbp | (1LL << ::kernel::gsp1::TEX0_TCC_SHIFT))  // 40221478
                | ((twhE << ::kernel::gsp1::TEX0_TW_SHIFT) |
                   (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT))                        // 4022146c/70
                | ((twhF << ::kernel::gsp1::TEX0_TH_SHIFT) | (4 << ::kernel::gsp1::TEX0_TBW_SHIFT)));  // 4022147c/80
    }
    kernel::gsReg(::kernel::gsp1::R_FRAME_1, kernel::getDrawBufferAddressFBP()  // 40221494
                                                 | (static_cast<int64_t>((w >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                                    << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 4022149c..b0
    {
        // 402214b4..cc is the compiler's signed /2 (`srl 31`, `addu`, `sra 1`) on each axis.
        const int32_t xOfs = (2048 - w / 2) << 4;  // 402214d0/dc
        const int32_t yOfs = (2048 - h / 2) << 4;  // 402214d4/d8
        kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                      static_cast<int64_t>(xOfs)                                                  // 402214e8
                          | (static_cast<int64_t>(yOfs) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // 402214e0
    }
    kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                  (static_cast<int64_t>(w - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)          // 402214e4/f0
                      | (static_cast<int64_t>(h - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // 402214c4/f8
    kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);                                                // 4022150c
    kernel::gsRegEnd();                                                                         // 40221514
    kernel::iosDlPopLayer();                                                                    // 4022151c
}

// Exact port of waterRefractionEnd (RETAIL MANAGER 0x40222020)
// UPGRADED: mods -- waterRefractionEnd is hookable
// Finishes water refraction rendering pass
// Calls sequence of graphics operations to complete refraction effect
inline void waterRefractionEnd() {
    AOM_MOD_HOOK(waterRefractionEnd);
    kernel::iosDlPushLayer(9);

    // Graphics operation
    kernel::gsRegBegin();

    // Graphics operation with params
    kernel::gsReg(::kernel::gsp1::R_PABE, 0);

    // Graphics operation with params
    kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                 (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                 (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                 (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));

    // Graphics operation with params (0x50000078d = large constant)
    kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x50000078d);

    // Graphics operation
    kernel::gsRegEnd();

    kernel::iosSetRootDC();

    // Pop layer (tail call)
    kernel::iosDlPopLayer();
}

// Exact port of _SetMultiCastLetterReceiverInfo (PREVIEW MANAGER 0x402df8b8):
// UPGRADED: mods -- _SetMultiCastLetterReceiverInfo is hookable
inline void _SetMultiCastLetterReceiverInfo(uint8_t* obj, int32_t value, const void* src, std::size_t size) {
    AOM_MOD_HOOK(_SetMultiCastLetterReceiverInfo, obj, value, src, size);
    *reinterpret_cast<int32_t*>(obj) = value;
    std::memcpy(obj + 16, src, size);
}

// Exact port of _SetLetterKindVariable (PREVIEW MANAGER 0x402df900):
// UPGRADED: mods -- _SetLetterKindVariable is hookable
//   A bare tail call to `memcpy`, named by the relocation at 0x402df90c.
inline void _SetLetterKindVariable(void* dst, const void* src, std::size_t size) {
    AOM_MOD_HOOK(_SetLetterKindVariable, dst, src, size);
    std::memcpy(dst, src, size);
}

// Forward declarations for manager-internal functions whose headers are #included later
namespace manager {
void setFogImmediate();  // defined in lighting/fog_backend.h
}

// Exact port of changeFogParam (PREVIEW MANAGER 0x4020ddd8):
// UPGRADED: mods -- changeFogParam is hookable
//   Trivial wrapper that calls setFogImmediate.
inline void changeFogParam() {
    AOM_MOD_HOOK(changeFogParam);
    manager::setFogImmediate();
}

// Forward declarations needed by scriptIntrSignal (defined in their canonical headers below)
namespace manager {
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);
}
