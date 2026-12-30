#pragma once
// The title's logo in Japanese (PC addition, text_language ja): assets/title/title_logo_ja.png, whose alpha is the
// letters' shape and which ends at their ink, in place of the page's English art. The disc has no Japanese logo.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "../../kernel/io/gameover_pack_backend.h"
#include "../../kernel/platform/data_location_backend.h"
#include "sprite_remaster_backend.h"
#include "text_font_backend.h"
#include "text_menu_backend.h"

namespace manager {
namespace titlelogo {

constexpr const char* kPage = "titlelogo_pal";
// The page's logo is two cells the title draws side by side: "SHADOW OF THE C" and "OLOSSUS".
constexpr float kFirstW = 256.0f, kFirstH = 38.0f, kSecondV = 64.0f, kSecondW = 154.0f;
// The logo's ink on the Japanese version's title, measured on a capture of it, as shares of the 4:3 frame. Its height
// follows the picture's own proportions.
constexpr float kLeft = 0.012f, kRight = 0.989f, kTop = 0.046f;

struct Picture {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> alpha;
};

// Read once; empty when the file is missing or broken, and the English logo stays.
inline const Picture& picture() {
    static const Picture s_picture = [] {
        Picture p;
        char* const base = SDL_GetBasePath();
        const std::filesystem::path dir = ::kernel::platform::dataPathFromUtf8(base ? base : "");
        SDL_free(base);
        std::vector<uint8_t> file;
        static bx::DefaultAllocator s_alloc;
        bx::Error err;
        bimg::ImageContainer* ic = nullptr;
        if (::kernel::gameover::readFile(dir / "assets" / "title" / "title_logo_ja.png", file) && !file.empty())
            ic = bimg::imageParse(&s_alloc, file.data(), static_cast<uint32_t>(file.size()), bimg::TextureFormat::RGBA8,
                                  &err);
        bimg::ImageMip mip;
        if (ic && ic->m_width != 0 && ic->m_height != 0 &&
            bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
            mip.m_size >= static_cast<size_t>(ic->m_width) * ic->m_height * 4) {
            p.w = ic->m_width;
            p.h = ic->m_height;
            p.alpha.resize(static_cast<size_t>(p.w) * p.h);
            for (size_t i = 0; i < p.alpha.size(); ++i)
                p.alpha[i] = mip.m_data[i * 4 + 3];
        }
        if (ic)
            bimg::imageFree(ic);
        if (p.alpha.empty())
            std::fprintf(stderr, "[title-logo] no Japanese picture, the English logo is drawn\n");
        return p;
    }();
    return s_picture;
}

// The mean of src over each of `to` equal parts of its `from` elements (`stride` apart, `lines` lines `step` apart).
inline std::vector<float> averaged(const std::vector<float>& src, uint32_t from, uint32_t to, size_t stride,
                                   uint32_t lines, size_t step, size_t outStride, size_t outStep) {
    std::vector<float> out(static_cast<size_t>(to) * lines);
    const float per = static_cast<float>(from) / static_cast<float>(to);
    for (uint32_t i = 0; i < to; ++i) {
        const float a = i * per, b = std::min(static_cast<float>(from), a + per);
        for (uint32_t s = static_cast<uint32_t>(a); s < from && static_cast<float>(s) < b; ++s) {
            const float part = (std::min(b, s + 1.0f) - std::max(a, static_cast<float>(s))) / per;
            for (uint32_t l = 0; l < lines; ++l)
                out[i * outStride + l * outStep] += src[s * stride + l * step] * part;
        }
    }
    return out;
}

// The picture at w x h display pixels, white: the sprite's own colour is the logo's. White in the clear texels too, so
// filtering leaves no dark edge.
inline bgfx::TextureHandle scaled(uint32_t w, uint32_t h) {
    static bgfx::TextureHandle s_made = BGFX_INVALID_HANDLE;
    static uint32_t s_w = 0, s_h = 0;
    spriteremaster::epoch();  // destroys what was retired
    if (bgfx::isValid(s_made) && s_w == w && s_h == h)
        return s_made;
    const Picture& p = picture();
    const uint32_t tw = std::clamp(w, 1u, p.w), th = std::clamp(h, 1u, p.h);
    std::vector<float> a(p.alpha.begin(), p.alpha.end());
    a = averaged(a, p.w, tw, 1, p.h, p.w, 1, tw);
    a = averaged(a, p.h, th, tw, tw, 1, tw, 1);
    const bgfx::Memory* const m = bgfx::alloc(tw * th * 4);
    for (size_t i = 0; i < a.size(); ++i) {
        m->data[i * 4] = m->data[i * 4 + 1] = m->data[i * 4 + 2] = 255;
        m->data[i * 4 + 3] = static_cast<uint8_t>(std::min(255.0f, a[i] + 0.5f));
    }
    spriteremaster::retire(s_made);
    s_made = bgfx::createTexture2D(static_cast<uint16_t>(tw), static_cast<uint16_t>(th), false, 1,
                                   bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, m);
    s_w = w;
    s_h = h;
    std::fprintf(stderr, "[title-logo] Japanese, %ux%u\n", w, h);
    return s_made;
}

enum class Draw { AsIs, Replaced, Nothing };

// Called by SpriteBackend::draw with a quad's corners, texture and normalised UVs. With Japanese the text's language,
// the logo's first quad takes the whole Japanese logo and its second draws nothing, so that no seam or overlap shows
// while they fade. Colour, alpha, blend and layer stay the sprite's. A texture pack's page stays.
inline Draw replace(const Sprite& spr, float atlasW, float atlasH, bgfx::TextureHandle& tex, float* px, float* py,
                    float& u0, float& v0, float& u1, float& v1, uint32_t& sampler) {
    if (!spriteremaster::namedAs(spriteremaster::ntoNameAddr(static_cast<uint32_t>(spr.texture)), kPage) ||
        textLanguage(textmenu::gameLanguage()) != "ja" || spriteremaster::shownFromPack(tex))
        return Draw::AsIs;
    const auto is = [&](float v, float w) {
        return std::fabs(u0 * atlasW) <= 1.0f && std::fabs(u1 * atlasW - w) <= 1.0f &&
               std::fabs(v0 * atlasH - v) <= 1.0f && std::fabs(v1 * atlasH - v - kFirstH) <= 1.0f;
    };
    const bool first = is(0.0f, kFirstW);
    float vx, vy, vw, vh, winW, winH;
    if ((!first && !is(kSecondV, kSecondW)) || spr.rotation != 0.0f || picture().alpha.empty() ||
        !::kernel::GsPath1Backend::displayRect(vx, vy, vw, vh, winW, winH))
        return Draw::AsIs;
    if (!first)
        return Draw::Nothing;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    const float perX = vw / static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
    const float perY = vh / static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
    const float orgX = 2048.0f - static_cast<float>(gsv.displayOffset & 0xFFFF) / 16.0f;
    const float orgY = 2048.0f - static_cast<float>((gsv.displayOffset >> 32) & 0xFFFF) / 16.0f;
    // Whole display pixels, so that each takes one texel.
    const float w = std::max(1.0f, std::round((kRight - kLeft) * vw));
    const float h = std::max(1.0f, std::round(w * picture().h / picture().w));
    const bgfx::TextureHandle made = scaled(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    if (!bgfx::isValid(made))
        return Draw::AsIs;
    const float x = std::round(vx + kLeft * vw), y = std::round(vy + kTop * vh);
    px[0] = px[3] = (x - vx) / perX - orgX;
    px[1] = px[2] = (x + w - vx) / perX - orgX;
    py[0] = py[1] = (y - vy) / perY - orgY;
    py[2] = py[3] = (y + h - vy) / perY - orgY;
    u0 = v0 = 0.0f;
    u1 = v1 = 1.0f;
    tex = made;
    sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    return Draw::Replaced;
}

}  // namespace titlelogo
}  // namespace manager
