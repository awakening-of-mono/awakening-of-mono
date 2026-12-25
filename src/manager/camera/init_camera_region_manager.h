#pragma once
// Exact port of init_camera_region_manager (PREVIEW MANAGER 0x402DC510)
// UPGRADED: mods -- init_camera_region_manager is hookable
inline void init_camera_region_manager() {
    AOM_MOD_HOOK(init_camera_region_manager);
    std::memset(reinterpret_cast<void*>(&cameraRegionTable()), 0, 200);
}
