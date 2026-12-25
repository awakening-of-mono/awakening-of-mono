namespace CameraFlags {
constexpr int CAMERA_RESET_SW = 0x0688;  // preview offset from 0x40310000
}
// Exact port of SetCameraResetSw (PREVIEW MANAGER 0x40272D78)
// UPGRADED: mods -- SetCameraResetSw is hookable
inline void SetCameraResetSw(int value) {
    AOM_MOD_HOOK(SetCameraResetSw, value);
    ::cameraResetSw() = value;
}

// ==========================================
// VU0 Phase — zero-VU0 mis-tagged functions (ported from Ghidra)
// ==========================================

// Exact port of constructor_camera_region (PREVIEW MANAGER 0x402dbf90):
// UPGRADED: mods -- constructor_camera_region is hookable
inline void constructor_camera_region(int32_t* region) {
    AOM_MOD_HOOK(constructor_camera_region, region);
    region[0] = -1;  // status = inactive
    region[1] = 0;
    region[2] = 0;
    region[3] = 0;
    region[4] = 0;
    region[5] = 0;
    // Store identity quaternion (vf00 = {0,0,0,1})
    region[8] = 0;
    region[9] = 0;
    region[10] = 0;
    *reinterpret_cast<float*>(&region[11]) = 1.0f;  // 0x3f800000
}
