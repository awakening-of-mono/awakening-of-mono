#pragma once
// Font-drawn staff roll (PC upgrade).
// The GS path-1 backend spells each staff-roll line from its glyph sprites and asks here for the
// font texture and the box it goes in; the spelt string is the pack key (S records). Invalid
// handle: the glyphs draw.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <cmath>
#include <cstdint>
#include <set>
#include <string>

#include "../../debug/debug_hooks_backend.h"
#include "caption_text_backend.h"
#include "text_font_backend.h"

namespace manager {
inline void* texSearchMopByName(const char* name);  // tex/tex_object.h

// Measured on tex_staffroll_font_256 ('H' ink rows 3..12 of a 16-row cell): the art's cap height
// and baseline, in cell rows.
constexpr float kStaffRollCapRows = 10.0f;
constexpr float kStaffRollBaselineRows = 13.0f;
// The roll's line in frame-buffer pixels: the script's margins row `10 0_512`.
constexpr float kStaffRollLineW = 512.0f;

struct StaffRollTextBackend {
    uint32_t atlasQuery = 0;
    bool atlasIs = false;
    uint32_t atlasCheckedAt = 0;
    std::set<std::string> probed;

    // Whether texObj is the atlas StaffRollStart hands the script ("staffroll_font_256", GAMECORE
    // 0x4022F378), looked up again for a new texture object or after a second.
    bool isAtlas(uint32_t texObj) {
        const uint32_t now = SDL_GetTicks();
        if (texObj != atlasQuery || now - atlasCheckedAt > 1000u) {
            atlasQuery = texObj;
            atlasCheckedAt = now;
            atlasIs =
                texObj != 0 &&
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(texSearchMopByName("staffroll_font_256"))) == texObj;
        }
        return atlasIs;
    }

    struct Box {
        std::string text;  // the pack string to draw
        float x0 = 0, y0 = 0;
        int w = 0, h = 0;  // frame-buffer pixels
        float capPx = 0;
    };

    // The box for the font line of `drawn`, whose glyphs span gx0..gx1 from top gy in cells of
    // `cell` pixels, at `scale` host pixels per frame-buffer pixel: aligned on the glyph run as the
    // pack's S record says, its baseline and cap height on the art's.
    static bool layout(const TextPack& p, const std::string& lang, const std::string& drawn, float gx0, float gx1,
                       float gy, float cell, float scale, Box& out) {
        const std::string key = textCreditKey(drawn);
        const auto st = p.strings.find(key);
        const auto al = p.creditAlign.find(key);
        if (st == p.strings.end() || al == p.creditAlign.end())
            return false;
        out.text = st->second;
        out.capPx = kStaffRollCapRows * cell / 16.0f;
        out.h = static_cast<int>(std::ceil(cell * 2.0f));
        TextLineMetrics m = textCreditMetrics(out.text, lang, out.h, scale, out.capPx);
        if (!m.valid())
            return false;
        // A line wider than the roll (the de dedication) is drawn smaller, to fit it.
        if (m.width > kStaffRollLineW) {
            out.capPx *= kStaffRollLineW / m.width;
            m = textCreditMetrics(out.text, lang, out.h, scale, out.capPx);
            if (!m.valid())
                return false;
        }
        const float left = al->second == 'l' ? gx0 : al->second == 'r' ? gx1 - m.width : (gx0 + gx1 - m.width) * 0.5f;
        out.w = static_cast<int>(std::ceil(m.width + 2.0f * m.left)) + 2;
        out.x0 = left - m.left;
        out.y0 = gy + kStaffRollBaselineRows * cell / 16.0f - m.baseline;
        return true;
    }

    // Host side of aom_staffRollTextHost.
    bgfx::TextureHandle texture(uint32_t texObj, const std::string& drawn, float gx0, float gx1, float gy, float cell,
                                float scale, Box& box) {
        const bool probe = AOM_DBG_ON(DiagText);
        if (!isAtlas(texObj))
            return BGFX_INVALID_HANDLE;
        const std::string lang = textLanguage(CaptionTextBackend::gameLanguage());
        const TextPack* pack = textPack(lang);
        const bool placed = pack && scale > 0 && layout(*pack, lang, drawn, gx0, gx1, gy, cell, scale, box);
        if (probe && probed.insert(drawn).second)
            SDL_Log("[text-probe] staff roll \"%s\" lang=%s %s%s%s", drawn.c_str(), lang.c_str(),
                    placed ? "FOUND \"" : "NOT DRAWABLE", placed ? box.text.c_str() : "", placed ? "\"" : "");
        if (!placed)
            return BGFX_INVALID_HANDLE;
        return textTextureCredit(box.text, lang, box.w, box.h, scale, box.capPx);
    }
};

inline StaffRollTextBackend& getStaffRollTextBackend() {
    static StaffRollTextBackend s;
    return s;
}

}  // namespace manager
