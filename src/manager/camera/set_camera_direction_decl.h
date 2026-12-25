#pragma once

// Exact port of set_camera_direction (PREVIEW MANAGER 0x402db9d8):
//   Normalizes vector from src, stores at dest+0x1f0.
void set_camera_direction(
    uint8_t* dest, float* src);
