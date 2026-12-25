#pragma once
// Title menu polish (PC upgrade, setting options_ui).
// The title menu's cursor (part TITLE_CURSOR) is a picture in each language's
// tex_load_title_font2_* page; the German and Spanish pictures carry a dark glow round the arrow the
// others lack. Every language draws the arrow's white texels only, opaque: the English picture. The
// copyright note's cells (tex_scei_C_l) are recorded as they draw, and left out where the title's own line
// takes their place (gamecore/ui/title_version_backend.h).
#include <bgfx/bgfx.h>
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

#include "../../kernel/platform/settings_backend.h"
#include "sprite.h"
#include "text_menu_backend.h"

namespace manager {
namespace titlepolish {

// options_ui (empty: on), re-read after each SettingsBackend::save().
inline bool enabled() {
    static bool on = true;
    static uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        const char* v = ::kernel::platform::setting("AOM_OPTIONS_UI");
        on = !(v && std::strcmp(v, "0") == 0);
    }
    return on;
}

struct CursorCell {
    uint32_t hash;  // the page's SH_TexListDef hash
    int u, v, w, h;
};
// TITLE_CURSOR in each language's TITLE_LAYOUT, TITLE_LAYOUT2 and TITLE_LAYOUT3.
inline constexpr CursorCell kCursorCells[] = {
    {0x7cd85aa6u, 224, 105, 16, 23},  // tex_load_title_font2_uk
    {0x11f31d86u, 224, 105, 16, 23},  // tex_load_title_font2_fr
    {0x275429c3u, 224, 105, 16, 23},  // tex_load_title_font2_it
    {0x6e97a7d9u, 224, 105, 16, 23},  // tex_load_title_font2_sp
    {0x350849a2u, 239, 105, 17, 23},  // tex_load_title_font2_GE
};

// The resident texture of each cursor page, refreshed at most four times a second.
inline uint32_t residentCursorPage(size_t i) {
    static uint32_t s_tex[std::size(kCursorCells)] = {};
    static uint32_t s_next = 0;
    const uint32_t now = SDL_GetTicks();
    if (s_next == 0 || now >= s_next) {
        s_next = std::max(1u, now + 250u);
        for (size_t k = 0; k < std::size(kCursorCells); ++k)
            s_tex[k] = textmenu::residentForHash(kCursorCells[k].hash);
    }
    return s_tex[i];
}

// The cell's white texels at the English picture's alpha (PS2 0x7F), the rest clear; made once per
// page picture.
inline bgfx::TextureHandle plainArrowTexture(size_t i, uint32_t tex) {
    struct Made {
        const NtoTexture* src;
        bgfx::TextureHandle handle;
    };
    static std::unordered_map<size_t, Made> s_made;
    const NtoTexture* const t = textmenu::residentPixels(tex);
    const CursorCell& c = kCursorCells[i];
    if (!t || t->width < static_cast<uint32_t>(c.u + c.w) || t->height < static_cast<uint32_t>(c.v + c.h))
        return BGFX_INVALID_HANDLE;
    auto it = s_made.find(i);
    if (it != s_made.end() && it->second.src == t)
        return it->second.handle;
    std::vector<uint8_t> rgba(static_cast<size_t>(c.w) * c.h * 4, 0);
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x) {
            const uint8_t* s = &t->rgba[(static_cast<size_t>(c.v + y) * t->width + c.u + x) * 4];
            if (s[3] == 0 || s[0] < 0xF0 || s[1] < 0xF0 || s[2] < 0xF0)
                continue;
            uint8_t* d = &rgba[(static_cast<size_t>(y) * c.w + x) * 4];
            d[0] = d[1] = d[2] = 0xFF;
            d[3] = 0xFE;
        }
    if (it != s_made.end() && bgfx::isValid(it->second.handle))
        bgfx::destroy(it->second.handle);
    const bgfx::TextureHandle h = bgfx::createTexture2D(
        static_cast<uint16_t>(c.w), static_cast<uint16_t>(c.h), false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(rgba.data(), static_cast<uint32_t>(rgba.size())));
    s_made[i] = {t, h};
    return h;
}

// Called by SpriteBackend::draw for a textured UV-mode quad with its normalised UVs and its page's size: a title cursor
// cell draws the plain arrow (tex and the UVs replaced). False: unchanged.
inline bool plainArrow(const Sprite& spr, float atlasW, float atlasH, bgfx::TextureHandle& tex, float& u0, float& v0,
                       float& u1, float& v1) {
    if (atlasW <= 0.0f || atlasH <= 0.0f)
        return false;
    const int w = static_cast<int>(spr.texWidth + 0.5f), h = static_cast<int>(spr.texHeight + 0.5f);
    for (size_t i = 0; i < std::size(kCursorCells); ++i) {
        const CursorCell& c = kCursorCells[i];
        if (spr.u0 != c.u || spr.v0 != c.v || w != c.w || h != c.h || !enabled())
            continue;
        const uint32_t page = static_cast<uint32_t>(spr.texture);
        if (page == 0 || residentCursorPage(i) != page)
            continue;
        const bgfx::TextureHandle t = plainArrowTexture(i, page);
        if (!bgfx::isValid(t))
            return false;
        auto map = [](float n, float atlas, int origin, int size) { return (n * atlas - origin) / size; };
        u0 = map(u0, atlasW, c.u, c.w);
        u1 = map(u1, atlasW, c.u, c.w);
        v0 = map(v0, atlasH, c.v, c.h);
        v1 = map(v1, atlasH, c.v, c.h);
        tex = t;
        return true;
    }
    return false;
}

// ---- the copyright note's place this frame ----

constexpr uint32_t kCopyrightPage = 0xdf2ab15au;  // tex_scei_C_l

struct NoteSeen {
    uint32_t serial = 0;   // bumped by each copyright cell drawn
    float y0 = 0, y1 = 0;  // the cells' top and bottom, sprite y
    int texH = 0;          // a cell's texel height
    uint8_t r = 0x80, g = 0x80, b = 0x80;
    float alpha = 0.0f;  // the cells' GS alpha (colorA * fade) / 128
    bool open = false;   // a frame's cells are being collected (titleVersionBegin arms it)
    // Set once this pass's line is drawn; the cells, submitted later in the frame, read it.
    std::shared_ptr<bool> replaced;
};
inline NoteSeen& noteSeen() {
    static NoteSeen s;
    return s;
}

// Called by SpriteBackend::draw with a UV-mode quad's corner ys: a tex_scei_C_l cell drawn while the title's bottom
// line is armed extends the note's top and bottom. Returns the pass's NoteSeen::replaced; nullptr for any other quad.
inline std::shared_ptr<bool> noteCopyright(const Sprite& spr, const float* py) {
    NoteSeen& n = noteSeen();
    if (!n.open || spr.texture == 0)
        return nullptr;
    static uint32_t s_page = 0, s_next = 0;
    const uint32_t now = SDL_GetTicks();
    if (s_next == 0 || now >= s_next) {
        s_next = std::max(1u, now + 250u);
        s_page = textmenu::residentForHash(kCopyrightPage);
    }
    if (static_cast<uint32_t>(spr.texture) != s_page)
        return nullptr;
    const float y0 = std::min(std::min(py[0], py[1]), std::min(py[2], py[3]));
    const float y1 = std::max(std::max(py[0], py[1]), std::max(py[2], py[3]));
    if (n.serial == 0) {
        n.y0 = y0;
        n.y1 = y1;
    } else {
        n.y0 = std::min(n.y0, y0);
        n.y1 = std::max(n.y1, y1);
    }
    n.texH = static_cast<int>(spr.texHeight + 0.5f);
    n.r = spr.red;
    n.g = spr.green;
    n.b = spr.blue;
    n.alpha = std::min(spr.alpha * spr.fade, 255.0f) / 128.0f;
    ++n.serial;
    return n.replaced;
}

}  // namespace titlepolish
}  // namespace manager
