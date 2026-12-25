#pragma once

#include <cstdint>
#include <cstdlib>                              // std::getenv — the render_state/sprite.h FRAGMENT needs it and cannot
                                                // carry its own include (it is spliced inside `namespace manager`)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "kprintf_context_struct.h"             // ../sprite/sprite_object.h, included in namespace manager

namespace manager {

// Complete rendering state offsets (from getter function decompilation)
// Each constant is the exact value returned by the corresponding get* function.
namespace RenderState {

// --- Fog System ---
constexpr int FOG_MODE = 0x00c8;       // getFogMode (200 decimal)
constexpr int FOG_NEAR_DIST = 0x00cc;  // getFogNearDist
constexpr int FOG_FAR_DIST = 0x00d0;   // getFogFarDist
constexpr int FOG_NEAR_RATE = 0x00d4;  // getFogNearRate
constexpr int FOG_FAR_RATE = 0x00d8;   // getFogFarRate
constexpr int FOG_RATE = 0x00dc;       // getFogRate
constexpr int FOG_OFFSET = 0x00e0;     // getFogOffset
constexpr int FOG_COLOR_R = 0x00e4;    // getFogColorR
constexpr int FOG_COLOR_G = 0x00e8;    // getFogColorG
constexpr int FOG_COLOR_B = 0x00ec;    // getFogColorB
// Fog factor computation params (from getFogFactor0/1):
constexpr int FOG_PARAM_F4 = 0x00f4;   // fog computation param
constexpr int FOG_PARAM_F8 = 0x00f8;   // fog computation param
constexpr int FOG_PARAM_FC = 0x00fc;   // fog computation param
constexpr int FOG_PARAM_100 = 0x0100;  // fog computation param
// getFogFactor0 = (f8 * f4 * (fc - 100)) / ...
// getFogFactor1 = ((100 - fc) * (f8 + f4)) / ...

// --- Current/working fog values ---
constexpr int FOG_CUR_COLOR_R = 0x010c;  // GetNowFogColorR (current interpolated)
constexpr int FOG_CUR_COLOR_G = 0x0110;  // GetNowFogColorG
constexpr int FOG_CUR_COLOR_B = 0x0114;  // GetNowFogColorB
constexpr int FOG_BG_COLOR_R = 0x0118;   // SetAndLockBgColor R
constexpr int FOG_BG_COLOR_G = 0x011c;   // SetAndLockBgColor G
constexpr int FOG_BG_COLOR_B = 0x0120;   // SetAndLockBgColor B

// --- Background Anti-aliasing ---
constexpr int BG_ANTI_LEVEL = 0x0338;  // getBgAntiLevel

// --- Boss Effect (colossus damage/death effects) ---
constexpr int BOSS_EFFECT_NOW = 0x0420;      // getNowBossEffect (global read)
constexpr int BOSS_EFFECT_BLUR = 0x042c;     // getBossEffectBlurLevel
constexpr int BOSS_EFFECT_COLOR_R = 0x0430;  // getBossEffectColorR
constexpr int BOSS_EFFECT_COLOR_G = 0x0434;  // getBossEffectColorG
constexpr int BOSS_EFFECT_COLOR_B = 0x0438;  // getBossEffectColorB
constexpr int BOSS_EFFECT_BLEND = 0x0440;    // getBossEffectBlendRatio
constexpr int BOSS_EFFECT_OUTLINE = 0x0444;  // getBossEffectOutLine

// --- Depth of Field ---
constexpr int DOF_SWITCH = 0x0450;  // getDepthOfFieldSw
constexpr int DOF_LEVEL = 0x0454;   // getDepthOfFieldLevel
constexpr int DOF_PLANES = 0x0458;  // getDepthOfFieldPlanes
constexpr int DOF_NEAR_Z = 0x045c;  // getDepthOfFieldNearZ

// --- Underwater Fog ---
constexpr int FOG_UNDERWATER = 0x04a8;  // getFogUnderWater

// --- Camera Blur ---
constexpr int BLUR_SWITCH = 0x04d0;      // getCameraBlurSw
constexpr int BLUR_ALSO_CHARA = 0x04d4;  // getBlurAlsoChara
constexpr int BLUR_WORK_SIZE = 0x04d8;   // getBlurWorkSize
constexpr int BLUR_N_PLANES = 0x04dc;    // getNBlurPlanes
constexpr int BLUR_INTENSITY = 0x04e0;   // getBlurIntensity
constexpr int BLUR_Z_BASE = 0x04e8;      // getBlurZBase
constexpr int BLUR_MIN_THRESH = 0x04ec;  // getBlurMinThreshold
constexpr int BLUR_MAX_THRESH = 0x04f0;  // getBlurMaxThreshold
constexpr int BLUR_SHUTTER = 0x04f4;     // getBlurShutterSpeed
constexpr int BLUR_XYZ_RATIO = 0x04f8;   // getBlurXYZRatio
constexpr int BLUR_CAM_THRESH = 0x04fc;  // getBlurCamMoveThreshold

// --- Full Screen Effects ---
constexpr int MOTION_BLUR = 0x58ac;  // getMBlur
constexpr int BRIGHTNESS = 0x58b0;   // getBrightness
constexpr int FS_EFFECT = 0x58b4;    // getFullScreenEffect

// --- Fade Color ---
constexpr int FADE_COLOR_R = 0x04c0;  // setFadeColor (0=black, 200=white)
constexpr int FADE_COLOR_G = 0x04c4;  // setFadeColor
constexpr int FADE_COLOR_B = 0x04c8;  // setFadeColor

// --- Fog Defaults (target values) ---
constexpr int FOG_DEFAULT_BASE = 0x0478;  // setFogParamDefault copies from 0x478-0x498

// --- BG Color Lock ---
constexpr int BG_COLOR_LOCK = 0x04ac;  // SetAndLockBgColor lock flag

// --- Frame Buffer Offset ---
constexpr int FB_OFS_U = 0x58c0;  // getFBOfsU
constexpr int FB_OFS_V = 0x58c4;  // getFBOfsV
constexpr int FB_OFS_X = 0x58c8;  // getFBOfsX
constexpr int FB_OFS_Y = 0x58cc;  // getFBOfsY
}

// --- Lighting Globals (from setLightParam decompilation) ---
namespace LightState {
constexpr int SPECULAR_POWER = 0x5bc0;   // setSpecularity
constexpr int DIFFUSE_COLOR_R = 0x5bd0;  // setLightParam: from layout+0x44
constexpr int DIFFUSE_COLOR_G = 0x5bd4;
constexpr int DIFFUSE_COLOR_B = 0x5bd8;
constexpr int DIFFUSE_COLOR_W = 0x5bdc;  // always 1.0
constexpr int AMBIENT_COLOR_R = 0x5c10;  // setLightParam: from layout+0x38
constexpr int AMBIENT_COLOR_G = 0x5c14;
constexpr int AMBIENT_COLOR_B = 0x5c18;
constexpr int AMBIENT_COLOR_W = 0x5c1c;   // always 1.0
constexpr int LIGHT_PARAM_0 = 0x5c50;     // from layout+0x34
constexpr int LIGHT_PARAM_1 = 0x5c54;     // from layout+0x50
constexpr int SHADOW_DISP_FLAG = 0x61c4;  // getShadowDispFlag
// SHADOW_INTENSITY = 0x61cc — defined in manager/lighting/lighting.h (LightState::SHADOW_INTENSITY)
constexpr int SHADOW_DEBUG = 0x61d0;             // getShadowDebug
constexpr int SHADOW_EFFECT = 0x0424;            // setShadowEffect (flag)
constexpr int REF_BLUR_LEVEL = 0x6150;           // getRefBlurLevel
constexpr int IS_IN_WATER = 0x6184;              // getIsInWater (underwater flag)
constexpr int REFRACT_BLUR_SPEED = 0x6188;       // getRefractBlurSpeed
constexpr int REFRACT_BLUR_SPEED_RAND = 0x618c;  // getRefractBlurSpeedRand
constexpr int REFRACT_BLUR_LEVEL = 0x6190;       // getRefractBlurLevel
constexpr int REFRACT_BLUR_LEVEL_RAND = 0x6194;  // getRefractBlurLevelRand
constexpr int REFRACT_LENGTH_RATIO = 0x6198;     // getRefractLengthRatio
constexpr int REFRACT_BLEND_RATIO = 0x619c;      // getRefractBlendRatio
constexpr int REFRACT_BRIGHTNESS = 0x61a0;       // getRefractBrightness

// --- Solar Flare ---
constexpr int SOLAR_FLARE_SW = 0x61e0;           // getSolarFlareSw
constexpr int SOLAR_FLARE_PANEL_Z = 0x61e4;      // getSolarFlarePanelZ
constexpr int SOLAR_FLARE_SAMPLE_PIX = 0x61e8;   // getSolarFlareSamplePix
constexpr int SOLAR_FLARE_BLUR = 0x61ec;         // getSolarFlareBlur
constexpr int SOLAR_FLARE_SOLAR_LEVEL = 0x61f0;  // getSolarFlareSolarLevel
constexpr int SOLAR_GLOW_LEVEL = 0x61f4;         // getSolarGlowLevel
constexpr int SOLAR_FLARE_COLOR_R = 0x61f8;      // getSolarFlareColorR
constexpr int SOLAR_FLARE_COLOR_G = 0x61fc;      // getSolarFlareColorG
constexpr int SOLAR_FLARE_COLOR_B = 0x6200;      // getSolarFlareColorB

// --- Sprite ---
constexpr int SPRITE_DISP_FLAG = 0x62a0;  // getSpriteDispFlag

constexpr int TEX_TRANS_ENABLE = 0x659c;  // getTexTransEnableFlag

// --- Z-Fog ---
constexpr int Z_FOG_DIVIDE = 0x65a4;          // getZFogDivide
constexpr int Z_FOG_WIDTH = 0x65a8;           // getZFogWidth
constexpr int Z_FOG_FAR_MARGIN = 0x65ac;      // getZFogFarMargin
constexpr int Z_FOG_SCISSOR_MARGIN = 0x65b0;  // getZFogScissorMargin
constexpr int BG_FOG_OFFSET = 0x65b4;         // getBgFogOffset
constexpr int Z_FOG_FAR = 0x65b8;             // setZFogFar/getZFogFar
}

// --- Light Switches ---
constexpr int LIGHT0_SWITCH = 0x0de0;  // lightsw0
constexpr int LIGHT1_SWITCH = 0x0de4;  // lightsw1
constexpr int LIGHT2_SWITCH = 0x0de8;  // lightsw2
constexpr int LIGHT3_SWITCH = 0x0dec;  // lightsw3

// --- Per-Light Parameters (from getlc*/getlv* functions) ---
// 3 directional lights, each with color (RGB) and direction (HPB)
// Light 0:
constexpr int LIGHT0_COLOR_R = 0x0da0;  // getlc0_r
constexpr int LIGHT0_COLOR_G = 0x0da4;  // getlc0_g
constexpr int LIGHT0_COLOR_B = 0x0da8;  // getlc0_b
constexpr int LIGHT0_DIR_H = 0x5bd0;    // getlv0_h (heading)
constexpr int LIGHT0_DIR_P = 0x5bd4;    // getlv0_p (pitch)
constexpr int LIGHT0_DIR_B = 0x5bd8;    // getlv0_b (bank)
// Light 1:
constexpr int LIGHT1_COLOR_R = 0x0db0;  // getlc1_r
constexpr int LIGHT1_COLOR_G = 0x0db4;  // getlc1_g
constexpr int LIGHT1_COLOR_B = 0x0db8;  // getlc1_b
constexpr int LIGHT1_DIR_H = 0x5be0;    // getlv1_h
constexpr int LIGHT1_DIR_P = 0x5be4;    // getlv1_p
constexpr int LIGHT1_DIR_B = 0x5be8;    // getlv1_b
// Light 2:
constexpr int LIGHT2_COLOR_R = 0x0dc0;  // getlc2_r
constexpr int LIGHT2_COLOR_G = 0x0dc4;  // getlc2_g
constexpr int LIGHT2_COLOR_B = 0x0dc8;  // getlc2_b
constexpr int LIGHT2_DIR_H = 0x5bf0;    // getlv2_h
constexpr int LIGHT2_DIR_P = 0x5bf4;    // getlv2_p
constexpr int LIGHT2_DIR_B = 0x5bf8;    // getlv2_b

constexpr int AMBIENT_DEFAULT_R = 0x0dd0;  // CopyAmbFromAmbdef source
constexpr int AMBIENT_DEFAULT_G = 0x0dd4;
constexpr int AMBIENT_DEFAULT_B = 0x0dd8;
constexpr int AMBIENT_DEFAULT_W = 0x0ddc;
constexpr int AMBIENT_WORKING_R = 0x5c40;  // CopyAmbFromAmbdef destination
constexpr int AMBIENT_WORKING_G = 0x5c44;
constexpr int AMBIENT_WORKING_B = 0x5c48;
constexpr int AMBIENT_WORKING_W = 0x5c4c;

// MODEL_DISP_WORK_SIZE = 0x2c3 — defined in manager/lighting/lighting.h

// --- Ported getter functions as struct accessors ---
// In the original, each get* function returns an offset into a global struct.
// In our port, we provide typed accessor methods on a RenderStateData struct.

struct RenderStateData {
    // Fog system
    float fogNearDist;   // at FOG_NEAR_DIST
    float fogFarDist;    // at FOG_FAR_DIST
    float fogNearRate;   // at FOG_NEAR_RATE
    float fogFarRate;    // at FOG_FAR_RATE
    float fogRate;       // at FOG_RATE
    float fogOffset;     // at FOG_OFFSET
    float fogColorR;     // at FOG_COLOR_R
    float fogColorG;     // at FOG_COLOR_G
    float fogColorB;     // at FOG_COLOR_B
    float fogCurColorR;  // at FOG_CUR_COLOR_R
    float fogCurColorG;  // at FOG_CUR_COLOR_G
    float fogCurColorB;  // at FOG_CUR_COLOR_B
    float bgColorR;      // at FOG_BG_COLOR_R
    float bgColorG;      // at FOG_BG_COLOR_G
    float bgColorB;      // at FOG_BG_COLOR_B
    int bgAntiLevel;     // at BG_ANTI_LEVEL
    // Boss effect
    int bossEffectNow;  // at BOSS_EFFECT_NOW
    float bossBlur;     // at BOSS_EFFECT_BLUR
    float bossColorR;   // at BOSS_EFFECT_COLOR_R
    float bossColorG;   // at BOSS_EFFECT_COLOR_G
    float bossColorB;   // at BOSS_EFFECT_COLOR_B
    float bossBlend;    // at BOSS_EFFECT_BLEND
    float bossOutline;  // at BOSS_EFFECT_OUTLINE
    // DOF
    int dofSwitch;   // at DOF_SWITCH
    float dofLevel;  // at DOF_LEVEL
    int dofPlanes;   // at DOF_PLANES
    float dofNearZ;  // at DOF_NEAR_Z
    // Blur
    int blurSwitch;       // at BLUR_SWITCH
    int blurAlsoChara;    // at BLUR_ALSO_CHARA
    int blurWorkSize;     // at BLUR_WORK_SIZE
    int blurNPlanes;      // at BLUR_N_PLANES
    float blurIntensity;  // at BLUR_INTENSITY
    float blurZBase;      // at BLUR_Z_BASE
    float blurMinThresh;  // at BLUR_MIN_THRESH
    float blurMaxThresh;  // at BLUR_MAX_THRESH
    float blurShutter;    // at BLUR_SHUTTER
    float blurXYZRatio;   // at BLUR_XYZ_RATIO
    float blurCamThresh;  // at BLUR_CAM_THRESH
    // Screen
    int motionBlur;    // at MOTION_BLUR
    float brightness;  // at BRIGHTNESS
    int fsEffect;      // at FS_EFFECT
    // Underwater
    int fogUnderwater;         // at FOG_UNDERWATER
    float refBlurLevel;        // at REF_BLUR_LEVEL
    int isInWater;             // at IS_IN_WATER
    float refractBlurSpeed;    // at REFRACT_BLUR_SPEED
    float refractBlurLevel;    // at REFRACT_BLUR_LEVEL
    float refractLengthRatio;  // at REFRACT_LENGTH_RATIO
    float refractBlendRatio;   // at REFRACT_BLEND_RATIO
    float refractBrightness;   // at REFRACT_BRIGHTNESS
    // Fade
    int fadeColorR;   // at FADE_COLOR_R
    int fadeColorG;   // at FADE_COLOR_G
    int fadeColorB;   // at FADE_COLOR_B
    int bgColorLock;  // at BG_COLOR_LOCK

// TU restructure: bodies split into 2 files (included in original order).
#include "../sprite/sprite_object.h"
#include "../nico/script_intr_signal.h"
