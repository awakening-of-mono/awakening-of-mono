#pragma once

// Pulled into ::manager by lighting/lighting.h, the scope particle_camera_data.h declares these in too.
inline void solarFlareReset();                // render/solar_flare_params.h
inline void cameraBlurClearIntensityArray();  // render/camera_blur_params.h

// Exact port of SetLayoutDisplayFlag (RETAIL MANAGER 0x4027B3F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402730A0 -- resets the solar flare and the camera blur before the store
// UPGRADED: mods -- SetLayoutDisplayFlag is hookable
inline void SetLayoutDisplayFlag(int value) {
    AOM_MOD_HOOK(SetLayoutDisplayFlag, value);
    solarFlareReset();
    cameraBlurClearIntensityArray();
    layoutDisplayFlag() = value;
}
