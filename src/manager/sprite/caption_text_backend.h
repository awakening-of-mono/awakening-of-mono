#pragma once
// Font-drawn caption strips (PC upgrade).
// The GS path-1 backend asks for the texture of one 512x64 caption strip: the caption page's texture
// object is mapped to its TexListDef SH hash by resolving each pack's page hashes the way
// st_dispcaptiontable does (import -> +0x10 caption -> +0x0C texture), and the strip's key is
// that hash + row. Invalid handle: the original strip draws. A caption's button pictures are drawn as
// the player's layout presses them (textmenu::hintTokens).
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/isys/strhash_resolve.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_hint_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "text_font_backend.h"
#include "text_menu_backend.h"

extern "C" int32_t sheetFsLanguageCode;

namespace manager {

extern int32_t DldSysUndefSymbol;

// Caption ink: the brightest opaque texel of tex_wanda_cap_uk_op2_02 is 172 of 255 (preview
// wanda_cap_j_op2_02: 177), drawn with vertex colour 0x80 = 1.0; the font raster is white.
constexpr float kCaptionInkGrey = 172.0f / 255.0f;
// Almendra's line height (ascent - descent) in PS2 frame lines, matched to the art's x-height by capture: at 22 the
// Almendra lower case is 0.7 of the art's. Two lines shrink to fit the 64-line strip.
constexpr float kCaptionNominalPx = 30.0f;
// Line height of plate text in texels: the art's two-line hints are 15 texel rows apart.
constexpr float kPlateNominalPx = 15.0f;
// subtitle_size / hint_size when unset, percent of the art's size.
constexpr std::int32_t kSubtitleSizeDefault = 90;
constexpr std::int32_t kHintSizeDefault = 100;

struct CaptionTextBackend {
    std::vector<uint32_t> pageHashes;                  // every caption page any pack names
    std::unordered_map<uint32_t, uint32_t> pageByTex;  // texture object -> page hash
    std::set<uint64_t> probed;
    std::unordered_map<std::string, float> baseByFont;
    std::unordered_map<std::string, float> heights;
    bool warm = false;

    static uint32_t rd(uint32_t a) {
        return ::kernel::ps2mem::isMapped(a, 4) ? *::kernel::ps2mem::ps2ptr<uint32_t>(a) : 0u;
    }

    // The texture object the caption page with this hash holds now, 0 when it is not loaded.
    static uint32_t texOfPage(uint32_t hash) {
        uint32_t v = 0;
        if (!::kernel::xff2sym::resolveExternal(hash, v) || v == 0 || v == static_cast<uint32_t>(DldSysUndefSymbol))
            return 0;
        const uint32_t caption = rd(v + 0x10);
        return caption != 0 ? rd(caption + 0x0C) : 0u;
    }

    void collectPageHashes() {
        std::set<uint32_t> s;
        for (const char* lang : {"en", "fr", "es", "de", "it", "ja"}) {
            const TextPack* p = textPack(lang);
            if (!p)
                continue;
            for (const auto& kv : p->strings) {
                unsigned h = 0;
                int row = 0;
                if (kv.first.compare(0, 2, "C:") == 0 && std::sscanf(kv.first.c_str(), "C:%8x:%d", &h, &row) == 2)
                    s.insert(h);
            }
        }
        pageHashes.assign(s.begin(), s.end());
    }

    void rebuild() {
        if (pageHashes.empty())
            collectPageHashes();
        pageByTex.clear();
        for (uint32_t h : pageHashes)
            if (const uint32_t t = texOfPage(h))
                pageByTex[t] = h;
        if (AOM_DBG_ON(DiagText)) {
            for (const auto& kv : pageByTex)
                if (probed.insert((uint64_t{1} << 63) | (uint64_t{kv.first} << 32) | kv.second).second)
                    SDL_Log("[text-probe] page %08x -> texObj 0x%08x (%u page hashes in the packs)", kv.second,
                            kv.first, static_cast<unsigned>(pageHashes.size()));
        }
    }

    uint32_t pageOf(uint32_t texObj) {
        auto it = pageByTex.find(texObj);
        if (it != pageByTex.end() && texOfPage(it->second) == texObj)
            return it->second;
        rebuild();
        it = pageByTex.find(texObj);
        return it != pageByTex.end() ? it->second : 0u;
    }

    static const char* gameLanguage() {
        static const char* const k[] = {"en", "fr", "es", "de", "it"};  // sceScf codes 1..5
        const int32_t c = ::sheetFsLanguageCode;
        return c >= 1 && c <= 5 ? k[c - 1] : "en";
    }

    // The English pack's font draws every PAL language (subtitle_font may swap it).
    static bool latinPack(const TextPack& pack) {
        const TextPack* en = textPack("en");
        return !en || en->font == pack.font;
    }

    // The pack's line height over Almendra's: a Latin font has Almendra's x-height, any other its kanji ink height
    // ('国') equal to Almendra's cap top to descender bottom ("Hg"). 1 when a glyph is missing.
    float baseFactor(const TextPack& pack) {
        const std::string id = pack.font + "|" + std::to_string(textCaptionFontGeneration());
        const auto it = baseByFont.find(id);
        if (it != baseByFont.end())
            return it->second;
        const bool latin = latinPack(pack);
        const float ref = textInkHeight(kTextCaptionFontAlmendra, latin ? "x" : "Hg");
        const float own = textInkHeight(pack.font, latin ? "x" : "\xE5\x9B\xBD");
        return baseByFont[id] = ref > 0 && own > 0 ? ref / own : 1.0f;
    }

    // subtitle_size for a subtitle, hint_size for the rest, as a factor 0.4..1.5; the default when unset or not a number.
    static float sizeFactor(const TextPack& pack, const std::string& key) {
        const auto c = pack.category.find(key);
        const bool subtitle = c != pack.category.end() && c->second == "subtitle";
        const char* v = ::kernel::platform::setting(subtitle ? "AOM_SUBTITLE_SIZE" : "AOM_HINT_SIZE");
        const std::int32_t def = subtitle ? kSubtitleSizeDefault : kHintSizeDefault;
        char* end = nullptr;
        const std::int32_t pct = v && *v ? std::strtol(v, &end, 10) : def;
        return static_cast<float>(end && *end != 0 ? def : std::clamp(pct, 40, 150)) / 100.0f;
    }

    // textStringWrappedHeight of an outlined caption, kept: a strip is drawn every frame.
    float wrappedHeight(const std::string& drawn, const std::string& lang, int boxW, float scale, float nominal) {
        char at[80];
        std::snprintf(at, sizeof(at), "|%d|%a|%a|%u", boxW, scale, nominal, textCaptionFontGeneration());
        const std::string id = drawn + "|" + lang + at;
        const auto it = heights.find(id);
        if (it != heights.end())
            return it->second;
        const float h = textStringWrappedHeight(drawn, lang, boxW, scale, nominal, false, 1);
        if (drawn.find('{') != std::string::npos)  // its pictures may change
            return h;
        if (heights.size() >= 256)
            heights.clear();
        return heights[id] = h;
    }

    // Once, at the first displayed frame: what the first caption of the run would otherwise read while it is drawn.
    void warmUp() {
        if (warm)
            return;
        warm = true;
        if (pageHashes.empty())
            collectPageHashes();
        if (const TextPack* const p = textPack(textLanguage(gameLanguage())))
            baseFactor(*p);
    }

    // hostW x hostH: the strip's size in host pixels; maxW x maxH: the largest rectangle with the
    // strip's horizontal centre and bottom edge that the display holds. *ink: the factor for the
    // vertex colour; *drawW x *drawH: the size to draw the texture at, in host pixels, with the
    // strip's horizontal centre and bottom edge.
    // plateW x plateH > 0: the art sets this text on a plate of that many texels (hints and alerts,
    // in the PAL menu face); hostW x hostH is the plate, maxW x maxH the largest one with its centre and
    // bottom edge, and the text is drawn in the menu font, without an outline, inside it, at the
    // plate's size; *drawW x *drawH is the plate's.
    // ahead: null, or the strip is not drawn yet: a subtitle's raster is started (textPrepareString), the handle is
    // invalid and *ahead tells whether nothing is left to prepare.
    bgfx::TextureHandle texture(uint32_t texObj, int32_t row, float hostW, float hostH, float maxW, float maxH,
                                int32_t plateW, int32_t plateH, float* ink, float* drawW, float* drawH,
                                bool* ahead = nullptr) {
        AOM_HOST_PROF(Caption);
        if (ahead)
            *ahead = true;
        const uint32_t page = pageOf(texObj);
        const std::string lang = textLanguage(gameLanguage());
        const std::string key = textCaptionKey(page, row);
        const TextPack* pack = textPack(lang);
        // Player 1 as Mono: the captions about the player and the altar figure take their gender (CA records).
        const std::string* const text =
            pack ? textCaptionString(*pack, key, ::kernel::nicoOverlay().characterName()) : nullptr;
        const bool found = text != nullptr;
        const int owner = ::kernel::platform::coop::stripOwner(texObj, static_cast<uint32_t>(row));
        int player = owner;
        if (player < 0 && ::kernel::platform::coop::playerObject(1) != 0)
            player = ::kernel::platform::coop::viewPlayer();
        std::string drawn = found ? textmenu::hintTokens(*text, false, player) : std::string();
        if (found && owner >= 0 && !ahead) {
            static std::string s_last;
            if (s_last != drawn) {
                s_last = drawn;
                SDL_Log("[coop-hint] strip %08x row %d in player %d's pictures: %s", page, row, player + 1,
                        drawn.c_str());
            }
        }
        const bool probe = !ahead && AOM_DBG_ON(DiagText);
        textmenu::installTextIcons();
        if (probe &&
            probed.insert((uint64_t{texObj} << 32) | (uint64_t{page} << 8) | static_cast<uint8_t>(row)).second) {
            SDL_Log("[text-probe] caption texObj=0x%08x page=%08x row=%d game=%s lang=%s key=%s %s%s%s", texObj, page,
                    row, gameLanguage(), lang.c_str(), key.c_str(), found ? "FOUND \"" : "NOT IN PACK",
                    found ? drawn.c_str() : "", found ? "\"" : "");
        }
        if (page == 0 || !found || hostW < 1.0f || hostH < 1.0f)
            return BGFX_INVALID_HANDLE;
        if (ahead) {
            // Only a drawn strip's art tells whether it has a plate; a subtitle has none.
            const auto c = pack->category.find(key);
            if (c == pack->category.end() || c->second != "subtitle")
                return BGFX_INVALID_HANDLE;
        }
        const float f = sizeFactor(*pack, key);
        *drawW = hostW;
        *drawH = hostH;
        if (plateW > 0 && plateH > 0) {
            // The whole plate scales by f, kept on the display: text grown inside a fixed plate is
            // shrunk back to fit it, so the setting would do nothing above that size.
            const float g = std::min({f, maxW / hostW, maxH / hostH});
            *drawW = hostW * g;
            *drawH = hostH * g;
            *ink = 1.0f;
            return textTextureString(drawn, lang, plateW, plateH, *drawH / static_cast<float>(plateH), kPlateNominalPx,
                                     0xFFFFFF, false, true, 0.6f, 0);
        }
        const float nominal = kCaptionNominalPx * baseFactor(*pack);
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        const auto drawText = [&](int boxW, int boxH, float scale, float wrapAt) {
            if (ahead)
                *ahead = textPrepareString(drawn, lang, boxW, boxH, scale, nominal, 0xFFFFFF, false, false, wrapAt, 1);
            else
                h = textTextureString(drawn, lang, boxW, boxH, scale, nominal, 0xFFFFFF, false, false, wrapAt, 1);
        };
        if (f == 1.0f && latinPack(*pack) && hostW <= maxW + 0.5f) {
            const float scale = hostH / 64.0f;
            const int boxW = static_cast<int>(hostW / scale + 0.5f);
            drawText(boxW, 64, scale, 0.6f);
        } else {
            // The strip scaled by f, the text rendered at f times its pixel size, unshrunk: a line that
            // does not fit (the strip, or maxW when split shows only part of the display) wraps, and
            // the box grows upward to hold the lines.
            const float scale = hostH / 64.0f * f;
            const int boxW =
                std::max(1, static_cast<int>(std::min(std::round(hostW * f / scale), std::floor(maxW / scale))));
            float boxH = std::max(64.0f, std::ceil(wrappedHeight(drawn, lang, boxW, scale, nominal)));
            boxH = std::min(boxH, std::floor(maxH / scale));
            if (boxH >= 1.0f)
                drawText(boxW, static_cast<int>(boxH), scale, 1.0f);
            *drawW = boxW * scale;
            *drawH = boxH * scale;
        }
        *ink = kCaptionInkGrey;
        return h;
    }
};

inline CaptionTextBackend& getCaptionTextBackend() {
    static CaptionTextBackend s;
    return s;
}

}  // namespace manager
