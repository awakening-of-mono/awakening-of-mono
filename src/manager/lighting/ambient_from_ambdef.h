}
;

namespace NicoLightParams {
// Light enable switches (from lightsw0..lightsw3)
constexpr int LIGHT_SW_0 = 0x0de0;  // light 0 enable switch
constexpr int LIGHT_SW_1 = 0x0de4;  // light 1 enable switch
constexpr int LIGHT_SW_2 = 0x0de8;  // light 2 enable switch
constexpr int LIGHT_SW_3 = 0x0dec;  // extra light enable switch

// Light color (from getlc0..getlc2 _r/_g/_b)
constexpr int LIGHT_COLOR_0R = 0x0da0;  // light 0 color R
constexpr int LIGHT_COLOR_0G = 0x0da4;  // light 0 color G
constexpr int LIGHT_COLOR_0B = 0x0da8;  // light 0 color B
constexpr int LIGHT_COLOR_1R = 0x0db0;  // light 1 color R
constexpr int LIGHT_COLOR_1G = 0x0db4;
constexpr int LIGHT_COLOR_1B = 0x0db8;
constexpr int LIGHT_COLOR_2R = 0x0dc0;  // light 2 color R
constexpr int LIGHT_COLOR_2G = 0x0dc4;
constexpr int LIGHT_COLOR_2B = 0x0dc8;

// Ambient color (from getamb_r/g/b)
constexpr int AMBIENT_R = 0x0dd0;  // ambient R
constexpr int AMBIENT_G = 0x0dd4;  // ambient G
constexpr int AMBIENT_B = 0x0dd8;  // ambient B

// Light direction heading/pitch/bank (from getlv0..getlv2 _h/_p/_b)
constexpr int LIGHT_DIR_0H = 0x5bd0;  // light 0 heading
constexpr int LIGHT_DIR_0P = 0x5bd4;  // light 0 pitch
constexpr int LIGHT_DIR_0B = 0x5bd8;  // light 0 bank
constexpr int LIGHT_DIR_1H = 0x5be0;  // light 1 heading
constexpr int LIGHT_DIR_1P = 0x5be4;
constexpr int LIGHT_DIR_1B = 0x5be8;
constexpr int LIGHT_DIR_2H = 0x5bf0;  // light 2 heading
constexpr int LIGHT_DIR_2P = 0x5bf4;
constexpr int LIGHT_DIR_2B = 0x5bf8;
}

// Exact port of CopyAmbFromAmbdef (RETAIL MANAGER 0x40217608)
// UPGRADED: mods -- CopyAmbFromAmbdef is hookable
// No arguments: lq from .bss+0x1420 (getamb_r's cell), sq to .data+0x5E00 (setLightParam's ambient).
inline void CopyAmbFromAmbdef() {
    AOM_MOD_HOOK(CopyAmbFromAmbdef);
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::manager::ambientColorR)), lightAmb(),
                16);
}

// Exact port of SetGlobalLightAvailable (RETAIL MANAGER 0x4027E400)
// UPGRADED: mods -- SetGlobalLightAvailable is hookable
inline void SetGlobalLightAvailable(uint8_t* globalLight, int32_t available) {
    AOM_MOD_HOOK(SetGlobalLightAvailable, globalLight, available);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(globalLight);
    if (glc != nullptr)              // 4027E400 bnel a0,zero
        glc->available = available;  // 4027E404 sw a1,324(a0)
}

void sendCameraFogPacket(float specularity);

// Exact port of modelSetEnviroment (RETAIL MANAGER 0x4021E828)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021D2D0 -- also clears the per-layer packet table
// UPGRADED: mods -- modelSetEnviroment is hookable
inline void modelSetEnviroment() {
    AOM_MOD_HOOK(modelSetEnviroment);
    const std::uint32_t* const arrayCells[] = {&modelArray(), &modelLayerArray()};
    const std::int32_t* const countCell = &modelMaxCount();

    for (const std::uint32_t* arrayCell : arrayCells) {
        if (*arrayCell != 0 && *countCell > 0) {
            for (std::int32_t i = 0; i < *countCell; i++)
                ::kernel::ps2mem::ps2ptr<std::int32_t>(*arrayCell)[i] = 0;
        }
    }

    transmitAllDisplayLayers();

    // getSpecularity returns the cell; the binary reads it with lwc1.
    sendCameraFogPacket(reinterpret_cast<float*>(getSpecularity())[0]);
}

int32_t getAmbientColorC(uint8_t* outColor, float* pos);
// Exact port of getAmbientColor (PREVIEW MANAGER 0x40216478)
// UPGRADED: mods -- getAmbientColor is hookable
inline void getAmbientColor(float* colorInOut, float* pos) {
    AOM_MOD_HOOK(getAmbientColor, colorInOut, pos);
    getAmbientColorC(reinterpret_cast<uint8_t*>(colorInOut), pos);

    using namespace vu0;
    constexpr float SCALE = 0x1.0101000000000p-8;  // 0x3b808080 = 1/255
    vec4f vf5 = load(colorInOut);
    vec4f vf6 = {SCALE, SCALE, SCALE, SCALE};
    vf5 = vmulbc_x(vf5, vf6);
    store(colorInOut, vf5);
}
