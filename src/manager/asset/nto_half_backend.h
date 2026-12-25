#pragma once
// Host textures of NTO2 art whose GS alpha passes 0x80 (above 1.0): RGBA16F instead of RGBA8.
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <vector>
#include "nto_loader.h"
#include "../debug/loaded_textures.h"

namespace manager {
namespace ntohalf {

// The RGBA16F levels of a texture with GS alpha above 0x80: `chain8`'s colour, and alpha
// min(2 A, 255) / 255 up to 0x80 and A / 128 above it (the shaders read a value above 1.0 as
// A / 128). The levels the NTO2 lacks average 2 x 2 as ModelRenderer::rgba8Chain's do.
inline std::vector<uint8_t> levels(const NtoTexture& t, const std::vector<uint8_t>& chain8) {
    const size_t n = chain8.size() / 4;
    std::vector<float> a(n, 1.0f);
    const size_t given = std::min(n, t.alphaHi.size());
    for (size_t i = 0; i < given; ++i) {
        const uint32_t v = t.alphaHi[i];
        a[i] = v <= 0x80u ? static_cast<float>(std::min(255u, v * 2)) / 255.0f : static_cast<float>(v) / 128.0f;
    }
    if (given < n) {
        uint32_t lw = std::max(1u, t.width >> (t.levels - 1)), lh = std::max(1u, t.height >> (t.levels - 1));
        size_t last = given - static_cast<size_t>(lw) * lh, at = given;
        while (at < n && (lw > 1 || lh > 1)) {
            const uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
            for (uint32_t y = 0; y < nh; ++y)
                for (uint32_t x = 0; x < nw; ++x) {
                    float sum = 0.0f;
                    for (uint32_t dy = 0; dy < 2; ++dy)
                        for (uint32_t dx = 0; dx < 2; ++dx)
                            sum += a[last + static_cast<size_t>(std::min(lh - 1, y * 2 + dy)) * lw +
                                     std::min(lw - 1, x * 2 + dx)];
                    a[at + static_cast<size_t>(y) * nw + x] = sum * 0.25f;
                }
            last = at;
            at += static_cast<size_t>(nw) * nh;
            lw = nw;
            lh = nh;
        }
    }
    std::vector<uint8_t> out(n * 8);
    uint16_t* h = reinterpret_cast<uint16_t*>(out.data());
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < 3; ++c)
            h[i * 4 + c] = bx::halfFromFloat(static_cast<float>(chain8[i * 4 + c]) / 255.0f);
        h[i * 4 + 3] = bx::halfFromFloat(a[i]);
    }
    return out;
}

// The RGBA16F handles alive (an fs_textured draw with GS alpha above 0x80 can only come from one).
// Never destroyed: static backends constructed before it destroy their textures through forget() at exit.
inline std::unordered_set<uint16_t>& handles() {
    static auto* s = new std::unordered_set<uint16_t>;
    return *s;
}
inline bool isHalf(bgfx::TextureHandle h) {
    return bgfx::isValid(h) && handles().count(h.idx) != 0;
}
inline void forget(bgfx::TextureHandle h) {
    handles().erase(h.idx);
}

// The base level of `t` into `h` when it has the format `t` needs, else into a new texture that
// replaces it (`h` destroyed). Returns the texture to sample.
inline bgfx::TextureHandle uploadBase(const NtoTexture& t, bgfx::TextureHandle h, uint64_t flags) {
    const bool half = !t.alphaHi.empty();
    const uint16_t w = static_cast<uint16_t>(t.width), hgt = static_cast<uint16_t>(t.height);
    if (bgfx::isValid(h) && isHalf(h) != half) {
        forget(h);
        unregisterLoadedTexture(h);
        bgfx::destroy(h);
        h = BGFX_INVALID_HANDLE;
    }
    if (!bgfx::isValid(h)) {
        h = bgfx::createTexture2D(w, hgt, false, 1, half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8,
                                  flags, nullptr);
        if (!bgfx::isValid(h))
            return h;
        if (half)
            handles().insert(h.idx);
    }
    if (half) {
        const std::vector<uint8_t> l = levels(t, t.rgba);
        bgfx::updateTexture2D(h, 0, 0, 0, 0, w, hgt, bgfx::copy(l.data(), static_cast<uint32_t>(l.size())));
    } else {
        bgfx::updateTexture2D(h, 0, 0, 0, 0, w, hgt, bgfx::copy(t.rgba.data(), static_cast<uint32_t>(t.rgba.size())));
    }
    return h;
}

// The blend `state` takes for an ADD / REVSUB draw whose shader writes Cs x As (u_gsAmpT,
// FogBackend::setDrawAmp): colour factor ONE, the alpha channel's blend kept.
inline uint64_t ampBlend(bool revsub) {
    return BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_SRC_ALPHA,
                                          BGFX_STATE_BLEND_ONE) |
           (revsub ? BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB) : 0);
}

}  // namespace ntohalf
}  // namespace manager
