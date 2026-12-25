#pragma once
// PC enhancement (antialiasing setting, no PS2 equivalent): FXAA or SMAA 1x over the finished
// display buffer, which GsVramBackend::present() then scales to the window. The PS2 draws its
// HUD, captions and menus into the same buffer between the 3D layers, so they are filtered too.
// Off, nothing here runs and present() reads the display buffer itself.
#include <bgfx/bgfx.h>

#include <cstdint>
#include <vector>

namespace kernel {

struct PostAa {
    enum Mode : int { kOff = 0, kFxaa = 1, kSmaa = 2 };
    // Ahead of GsVramBackend::kPresent; BloomBackend takes 100..106, the segments start at 110.
    static constexpr bgfx::ViewId kViewFirst = 107;

    // From the antialiasing setting ("fxaa", "smaa"; anything else is off). The debug menu changes
    // it in place; the passes follow on the next frame.
    static int& mode();
    static const char* settingValue(int mode);

    // Submits the passes over `src` (the w x h display) and appends their views to `order`.
    // Returns the texture present() reads: the filtered copy, or `src` when off.
    static bgfx::TextureHandle apply(bgfx::TextureHandle src, uint16_t w, uint16_t h, std::vector<bgfx::ViewId>& order);

    // bgfx's fatal callback, on its render thread, for Fatal::InvalidShader: true while a pass's programs are on
    // trial (OpenGL and OpenGL ES compile shader text as bgfx creates them), and that pass then stays off; false
    // leaves the fatal to abort.
    static bool takeShaderFailure();
};

}  // namespace kernel
