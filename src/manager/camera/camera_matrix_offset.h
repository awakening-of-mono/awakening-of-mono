#pragma once

namespace CameraMatrixOffset {
constexpr int WV = 0x000;    // World-View matrix
constexpr int VC = 0x040;    // View-Clip matrix
constexpr int CS = 0x080;    // Clip-Screen matrix
constexpr int WVC = 0x0c0;   // World-View-Clip combined
constexpr int VCS = 0x100;   // View-Clip-Screen combined
constexpr int WVCS = 0x1c0;  // World-View-Clip-Screen (full MVP)
}
