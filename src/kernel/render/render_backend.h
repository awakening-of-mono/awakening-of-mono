#pragma once

#include <bgfx/bgfx.h>
#include <cstdint>

namespace render {

struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;

    Color() = default;
    Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}

    uint32_t toABGR() const {
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) |
               static_cast<uint32_t>(r);
    }

    // PS2 GS color range is 0-128 for alpha (not 0-255).
    // This converts PS2 color to standard 0-255 range.
    static Color fromPS2(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        return {static_cast<uint8_t>((r * 255) / 128), static_cast<uint8_t>((g * 255) / 128),
                static_cast<uint8_t>((b * 255) / 128), static_cast<uint8_t>((a * 255) / 128)};
    }
};

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    uint32_t color;

    static bgfx::VertexLayout layout;
    static void initLayout() {
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
    }
};

// iosCopyFrameBuffer's sprite copy of the display into FRAME `frame` through SCISSOR `scissor`,
// set by GsPath1Backend::init (kernel/render/gs_vram_backend.h does the copy).
inline void (*g_gsFrameCopyHook)(uint64_t frame, uint64_t scissor) = nullptr;

}  // namespace render
