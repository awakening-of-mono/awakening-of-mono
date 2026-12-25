namespace FogOffsets {
constexpr int MODE = 0x00c8;         // fog mode
constexpr int NEAR_DIST = 0x00cc;    // near distance
constexpr int FAR_DIST = 0x00d0;     // far distance
constexpr int NEAR_RATE = 0x00d4;    // near rate
constexpr int FAR_RATE = 0x00d8;     // far rate
constexpr int RATE = 0x00dc;         // fog rate
constexpr int UNDER_WATER = 0x00e0;  // underwater flag
constexpr int COLOR_R = 0x00e4;      // fog color R
constexpr int COLOR_G = 0x00e8;      // fog color G
constexpr int COLOR_B = 0x00ec;      // fog color B
}

// Working fog state offsets (from getFogFactor0/getFogFactor1):
//   These are the live fog params used for rendering.
namespace FogWorkingState {
constexpr int NEAR_DIST = 0x00f0;    // working near
constexpr int NEAR_ACTUAL = 0x00f4;  // actual near (used in factor calc)
constexpr int FAR_DIST = 0x00f8;     // working far
constexpr int NEAR_RATE = 0x00fc;    // working near rate
constexpr int FAR_RATE = 0x0100;     // working far rate
constexpr int OFFSET = 0x0104;       // fog offset multiplier
}

// Default fog parameter offsets (from setFogParamDefault):
namespace FogDefaults {
constexpr int NEAR_DIST = 0x0478;
constexpr int FAR_DIST = 0x0480;
constexpr int NEAR_RATE = 0x0488;
constexpr int FAR_RATE = 0x0490;
constexpr int OFFSET = 0x0498;
}

// Exact port of UpdateFogCol (PREVIEW MANAGER 0x4026b538)
// UPGRADED: mods -- UpdateFogCol is hookable
inline void UpdateFogCol(FogColClass* obj, const float* params) {
    AOM_MOD_HOOK(UpdateFogCol, obj, params);
    obj->colorR = static_cast<uint8_t>((2147483648.0f <= (params[0]))
                                           ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((params[0]), 2147483648.0f))
                                           : ::vu0::ps2_cvt_w_s(params[0]));
    obj->colorG = static_cast<uint8_t>((2147483648.0f <= (params[1]))
                                           ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((params[1]), 2147483648.0f))
                                           : ::vu0::ps2_cvt_w_s(params[1]));
    obj->colorB = static_cast<uint8_t>((2147483648.0f <= (params[2]))
                                           ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fsub((params[2]), 2147483648.0f))
                                           : ::vu0::ps2_cvt_w_s(params[2]));

    obj->nearDist = params[4];
    obj->farDist = params[5];
    obj->offset = params[6];
    obj->nearRate = params[8];
    obj->farRate = params[9];
    obj->unused_fogParam10 = params[10];
}

constexpr float FOG_DISABLED_FAR = 510.0f;  // 0x43ff0000

constexpr int FOG_SEAMLESS_INTERP_FRAMES = 0x78;  // 120 frames for seamless fog transition

// ModelDispGetWorkSize: returns 0x2c3 (707 bytes)
constexpr int MODEL_DISP_WORK_SIZE = 0x2c3;
