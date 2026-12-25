#pragma once
// Font-drawn sprite-menu text (PC upgrade).
// A menu cell is keyed by its texture's SH_TexListDef hash and its rect (text_font_backend).
// One path for every language, booted or drawn over another boot: a group's string is drawn over the cells
// that spell the booted language's text of it (E) on screen this frame, the other cells suppressed.
// A string's size is its role (text_roles_backend.h), by its
// string id; a string wider than its art box grows the box, and shrinks only when it would run into its row's
// next text or off the safe area. A number (a run of the pack's D glyphs on one line, as
// spriteMenuDrawNumber and spriteMenuDrawTime lay them out) fills the {KB}, {TIME} or {COUNT} of the
// group it is spelt in, or is drawn as one string over its glyphs; a run holding a glyph of a D texture that no
// D record names keeps its art, and so does any group it would fill. With pc_save_ui a save-screen message
// drawn whole is replaced by its new wording (P records), found by its layout's cells. A cell in no group
// draws its own string on its own boot (M) and its art over another. A cell of the shared pack (assets/text/mul.txt:
// the language selector and the copyright line, the same text in every language and in their own face) is
// drawn from that pack whatever the language, in a frame of its own.
// AOM_DIAG_TEXT logs every menu cell key drawn (any setting).
#include <bgfx/bgfx.h>
#include <SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/strhash_resolve.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/pad/bindings_backend.h"
#include "../../kernel/pad/control_style_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/render/render_backend.h"
#include "../input/menu_back_button_backend.h"
#include "../asset/nto_loader.h"
#include "sprite.h"
#include "sprite_remaster_buttons_backend.h"
#include "text_font_backend.h"
#include "text_roles_backend.h"

extern "C" int32_t sheetFsLanguageCode;

namespace manager {
namespace textmenu {

inline bool mapped(uint32_t a, uint32_t n) {
    return a >= 0x100000u && ::kernel::ps2mem::isMapped(a, n);
}
inline uint32_t rd32(uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<uint32_t>(a);
}

inline bool probeOn() {
    return AOM_DBG_ON(DiagText);
}

// pc_save_ui (the save screens' new wording, P records), re-read twice a second.
inline bool saveUiOn() {
    static bool on = false;
    static uint32_t next = 0;
    const uint32_t now = SDL_GetTicks();
    if (next == 0 || now >= next) {
        on = ::kernel::platform::pcSaveUiEnabled();
        next = std::max(1u, now + 500u);
    }
    return on;
}

// sheetFsLanguageCode is the PAL code 1 EN, 2 FR, 3 ES, 4 DE, 5 IT.
inline const char* gameLanguage() {
    static const char* const k[] = {"en", "fr", "es", "de", "it"};
    const int32_t c = sheetFsLanguageCode;
    return (c >= 1 && c <= 5) ? k[c - 1] : "en";
}

constexpr const char* kShared = "mul";  // ISO 639-2: multiple languages

// The resident texture a sprite carries (+0) for a TexListDef hash: the def's +16 is the texture
// object, whose +12 SpriteMenuSetSpriteObjectParam hands the sprite.
inline uint32_t residentForHash(uint32_t hash) {
    uint32_t def = 0;
    if (!::kernel::xff2sym::resolveExternal(hash, def) || !mapped(def + 16, 4))
        return 0;
    const uint32_t obj = rd32(def + 16);
    return mapped(obj + 12, 4) ? rd32(obj + 12) : 0;
}

constexpr uint32_t kButtonIconSet = 0x02cb7e01u;  // tex_button_icon_set

// Every TexListDef hash a pack names, and the button pictures.
inline const std::vector<uint32_t>& knownHashes() {
    static std::vector<uint32_t> s;
    static bool built = false;
    if (!built) {
        built = true;
        std::unordered_set<uint32_t> seen{kButtonIconSet};
        for (const char* lang : {"en", "fr", "de", "es", "it", "ja", kShared}) {
            const TextPack* p = textPack(lang);
            if (!p)
                continue;
            for (const auto& kv : p->strings)
                if (kv.first.rfind("M:", 0) == 0)
                    seen.insert(static_cast<uint32_t>(std::strtoul(kv.first.c_str() + 2, nullptr, 16)));
            for (const TextPackGroup& g : p->groups)
                for (const TextPackCell& c : g.cells)
                    seen.insert(c.hash);
            for (const auto& kv : p->glyphs)
                seen.insert(static_cast<uint32_t>(std::strtoul(kv.first.c_str() + 2, nullptr, 16)));
            for (const auto& kv : p->fontCells)
                seen.insert(static_cast<uint32_t>(std::strtoul(kv.first.c_str() + 2, nullptr, 16)));
        }
        s.assign(seen.begin(), seen.end());
    }
    return s;
}

// The TexListDef hashes a pack's D records name.
inline const std::unordered_set<uint32_t>& glyphTextures(const TextPack& p) {
    static std::unordered_map<const TextPack*, std::unordered_set<uint32_t>> s;
    const auto it = s.find(&p);
    if (it != s.end())
        return it->second;
    std::unordered_set<uint32_t>& out = s[&p];
    for (const auto& kv : p.glyphs)
        out.insert(static_cast<uint32_t>(std::strtoul(kv.first.c_str() + 2, nullptr, 16)));
    return out;
}

// The TexListDef hash of a resident texture, or 0. Rebuilt from the known hashes at most four times a
// second when an unseen texture is drawn; an entry holds while its NTO header pointer is unchanged.
inline uint32_t hashForTexture(uint32_t tex) {
    struct Entry {
        uint32_t hash, nto;
    };
    static std::unordered_map<uint32_t, Entry> s_byTex;
    static uint32_t s_next = 0;
    if (!mapped(tex + 0x20, 4))
        return 0;
    const uint32_t nto = rd32(tex + 0x20);
    auto it = s_byTex.find(tex);
    if (it != s_byTex.end() && it->second.nto == nto)
        return it->second.hash;
    const uint32_t now = SDL_GetTicks();
    if (s_next != 0 && now < s_next)
        return 0;
    s_next = std::max(1u, now + 250u);
    s_byTex.clear();
    for (uint32_t h : knownHashes()) {
        const uint32_t t = residentForHash(h);
        if (mapped(t + 0x20, 4))
            s_byTex[t] = {h, rd32(t + 0x20)};
    }
    it = s_byTex.find(tex);
    if (it != s_byTex.end() && it->second.nto == nto)
        return it->second.hash;
    s_byTex[tex] = {0, nto};
    return 0;
}

// True when `tex` is the resident texture of a TexListDef a pack names, the button pictures aside:
// font text draws over its cells. Unthrottled, unlike hashForTexture; for a first decode, not a draw.
inline bool namedByTextPack(uint32_t tex) {
    for (uint32_t h : knownHashes())
        if (h != kButtonIconSet && residentForHash(h) == tex)
            return true;
    return false;
}

// The decoded pixels of a resident texture (texObj+0x20 the NTO2 header, +0x1C the xff whose +0x14 is
// the blob size), cached by header address and its first 64 bytes.
inline const NtoTexture* residentPixels(uint32_t tex) {
    struct Entry {
        uint8_t sig[64];
        std::shared_ptr<NtoTexture> pix;
    };
    static std::unordered_map<uint32_t, Entry> s_byNto;
    if (!mapped(tex + 0x20, 4) || !mapped(tex + 0x1C, 4))
        return nullptr;
    const uint32_t nto = rd32(tex + 0x20), xff = rd32(tex + 0x1C);
    if (!mapped(nto, 64) || !mapped(xff + 0x14, 4))
        return nullptr;
    const uint8_t* const p = ::kernel::ps2mem::ps2ptr<uint8_t>(nto);
    if (p[0] != 'N' || p[1] != 'T' || p[2] != 'O' || p[3] != '2')
        return nullptr;
    auto it = s_byNto.find(nto);
    if (it != s_byNto.end() && std::memcmp(it->second.sig, p, 64) == 0)
        return it->second.pix.get();
    Entry e{};
    std::memcpy(e.sig, p, 64);
    auto t = std::make_shared<NtoTexture>();
    const uint32_t size = rd32(xff + 0x14);
    if (mapped(nto, size) && loadNto(p, size, *t) && t->width > 0 && t->height > 0 &&
        t->rgba.size() == static_cast<size_t>(t->width) * t->height * 4)
        e.pix = t;
    return (s_byNto[nto] = std::move(e)).pix.get();
}

// The colour of a cell's letters: the mean of its brightest opaque texels (the art's dark glow excluded).
// The extent of a cell's letters (texels whose alpha reaches 40% of the cell's most opaque), relative
// to the cell; false when the art is not readable.
struct InkBox {
    int x0, y0, x1, y1;
};
inline bool inkBoxOf(uint32_t tex, int u, int v, int w, int h, InkBox& out) {
    const NtoTexture* t = residentPixels(tex);
    if (!t)
        return false;
    const int W = static_cast<int>(t->width), H = static_cast<int>(t->height);
    auto a = [&](int x, int y) { return static_cast<int>(t->rgba[(static_cast<size_t>(y) * W + x) * 4 + 3]); };
    int maxA = 0;
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            maxA = std::max(maxA, a(x, y));
    out = {w, h, -1, -1};
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            if (maxA > 0 && a(x, y) * 10 >= maxA * 4) {
                out.x0 = std::min(out.x0, x - u);
                out.y0 = std::min(out.y0, y - v);
                out.x1 = std::max(out.x1, x - u + 1);
                out.y1 = std::max(out.y1, y - v + 1);
            }
    return out.x1 > out.x0 && out.y1 > out.y0;
}

inline uint32_t inkOf(uint32_t tex, int u, int v, int w, int h) {
    const NtoTexture* t = residentPixels(tex);
    if (!t)
        return 0xFFFFFF;
    const int W = static_cast<int>(t->width), H = static_cast<int>(t->height);
    int maxA = 0, maxL = 0;
    auto at = [&](int x, int y) { return &t->rgba[(static_cast<size_t>(y) * W + x) * 4]; };
    auto lum = [](const uint8_t* c) { return (c[0] * 299 + c[1] * 587 + c[2] * 114) / 1000; };
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            maxA = std::max(maxA, static_cast<int>(at(x, y)[3]));
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            if (at(x, y)[3] * 10 >= maxA * 9)
                maxL = std::max(maxL, lum(at(x, y)));
    double sum[3] = {0, 0, 0};
    int n = 0;
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x) {
            const uint8_t* c = at(x, y);
            if (maxA > 0 && c[3] * 10 >= maxA * 9 && lum(c) * 10 >= maxL * 7) {
                for (int k = 0; k < 3; ++k)
                    sum[k] += c[k];
                ++n;
            }
        }
    if (n == 0)
        return 0xFFFFFF;
    return (static_cast<uint32_t>(sum[0] / n + 0.5) << 16) | (static_cast<uint32_t>(sum[1] / n + 0.5) << 8) |
           static_cast<uint32_t>(sum[2] / n + 0.5);
}

// Debug (AOM_TEXT_SAMPLES): called once, the first time the button pictures are drawn.
inline void (*iconsReadyHook)() = nullptr;

// The button pictures of tex_button_icon_set, the cells the options, load and pause menus draw them
// with; START has no menu cell, its rect is the picture's extent in the texture.
struct IconCell {
    const char* token;
    int u, v, w, h;
};
inline const IconCell kIconCells[] = {
    {"CROSS", 40, 20, 20, 19},     {"TRIANGLE", 0, 20, 20, 19},    {"CIRCLE", 20, 20, 20, 19},
    {"SQUARE", 60, 20, 20, 19},    {"L1", 0, 0, 29, 20},           {"R1", 58, 0, 29, 20},
    {"L2", 29, 0, 29, 20},         {"R2", 87, 0, 29, 20},          {"ANALOG", 36, 59, 18, 17},
    {"DPAD_LEFT", 92, 39, 18, 19}, {"DPAD_RIGHT", 56, 39, 18, 19}, {"START", 98, 20, 20, 19},
};
inline bool iconSource(const std::string& token, TextIcon& out);
inline bool iconSourceArt(const std::string& token, TextIcon& out);
inline bool padFamilyIcon(const std::string& token, TextIcon& out);

// The stick picture marked L or R (button legends, ANALOG_L / ANALOG_R): the ANALOG picture at its own
// resolution with a white letter, 9 texels tall, centred on it, in the shared pack's plain sans.
inline bool stickIcon(char side, TextIcon& out) {
    TextIcon base;
    const TextPack* sans = textPack(kShared);
    if (!sans || !iconSourceArt("ANALOG", base))
        return false;
    const float capRatio = textLineCapRatio(sans->font);
    const int W = base.w, H = base.h;
    if (capRatio <= 0)
        return false;
    const TextRaster r = textRasterize(sans->font, std::string(1, side), W, H, 1.0f, 9.0f * capRatio, false);
    if (!r.valid() || r.w != W || r.h != H)
        return false;
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (r.rgba[(static_cast<size_t>(y) * W + x) * 4 + 3] > 0) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
    if (x1 < 0)
        return false;
    const int dx = (W - (x0 + x1 + 1)) / 2, dy = (H - (y0 + y1 + 1)) / 2;
    out = base;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int sx = x - dx, sy = y - dy;
            if (sx < 0 || sy < 0 || sx >= W || sy >= H)
                continue;
            uint8_t* d = &out.rgba[(static_cast<size_t>(y) * W + x) * 4];
            const uint8_t* s = &r.rgba[(static_cast<size_t>(sy) * W + sx) * 4];
            const float a = s[3] / 255.0f, ad = d[3] / 255.0f, ao = a + ad * (1 - a);
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(ao > 0 ? (s[c] * a + d[c] * ad * (1 - a)) / ao + 0.5f : 0.0f);
            d[3] = static_cast<uint8_t>(ao * 255 + 0.5f);
        }
    return true;
}

// Whether every {TOKEN} in a PAL cell's string is a button picture (drawn inline from the game's
// art); a value token ({SLOT}, {KB}, ...) has nothing to fill it there, so the art draws instead.
inline bool onlyPictureTokens(const std::string& s) {
    for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        const size_t j = s.find('}', i);
        if (j == std::string::npos)
            return false;
        const std::string t = s.substr(i + 1, j - i - 1);
        const bool known =
            t == "ANALOG_L" || t == "ANALOG_R" || t == "MENU_BACK" ||
            std::any_of(std::begin(kIconCells), std::end(kIconCells), [&](const IconCell& k) { return t == k.token; });
        if (!known)
            return false;
    }
    return true;
}

inline std::string menuBackToken();

// The keycaps and mouse pictures menu_widgets_backend.h makes, for {KEY_<scancode>}, {CAP_<text>}, {MOUSE_x}, {WHEEL_x}
// in font text (the {TOKEN} grammar has no ':').
using IconExtraFn = bool (*)(const std::string& token, TextIcon& out);
inline IconExtraFn& iconExtra() {
    static IconExtraFn f = nullptr;
    return f;
}

// The button pictures as the art draws them: the cells of tex_button_icon_set and the pictures made from them.
inline bool iconSourceArt(const std::string& token, TextIcon& out) {
    if (token == "MENU_BACK")
        return iconSourceArt(menuBackToken(), out);
    if (iconExtra() && (token.rfind("KEY_", 0) == 0 || token.rfind("CAP_", 0) == 0 || token.rfind("MOUSE_", 0) == 0 ||
                        token.rfind("WHEEL_", 0) == 0))
        return iconExtra()(token, out);
    static std::unordered_map<std::string, TextIcon> s_have;
    const auto it = s_have.find(token);
    if (it != s_have.end()) {
        out = it->second;
        return true;
    }
    const bool family = token.rfind("XB_", 0) == 0 || token.rfind("NS_", 0) == 0 || token.rfind("GC_", 0) == 0 ||
                        token.rfind("NONE_", 0) == 0;
    if (token == "ANALOG_L" || token == "ANALOG_R" || family) {
        TextIcon ic;
        if (!(family ? padFamilyIcon(token, ic) : stickIcon(token.back(), ic)))
            return false;
        out = s_have[token] = std::move(ic);
        return true;
    }
    // The D-pad's up / down arm: the left-arm picture turned a quarter clockwise / anticlockwise.
    if (token == "DPAD_UP" || token == "DPAD_DOWN") {
        TextIcon left;
        if (!iconSourceArt("DPAD_LEFT", left))
            return false;
        const bool up = token == "DPAD_UP";
        TextIcon ic;
        ic.w = left.h;
        ic.h = left.w;
        ic.rgba.resize(left.rgba.size());
        for (int y = 0; y < left.h; ++y)
            for (int x = 0; x < left.w; ++x) {
                const int dx = up ? left.h - 1 - y : y, dy = up ? x : left.w - 1 - x;
                std::memcpy(&ic.rgba[(static_cast<size_t>(dy) * ic.w + dx) * 4],
                            &left.rgba[(static_cast<size_t>(y) * left.w + x) * 4], 4);
            }
        out = s_have[token] = std::move(ic);
        return true;
    }
    const IconCell* c = nullptr;
    for (const IconCell& k : kIconCells)
        if (token == k.token)
            c = &k;
    if (!c)
        return false;
    const NtoTexture* t = residentPixels(residentForHash(kButtonIconSet));
    if (!t || t->width < static_cast<uint32_t>(c->u + c->w) || t->height < static_cast<uint32_t>(c->v + c->h))
        return false;
    TextIcon ic;
    ic.w = c->w;
    ic.h = c->h;
    ic.rgba.resize(static_cast<size_t>(c->w) * c->h * 4);
    for (int y = 0; y < c->h; ++y)
        std::memcpy(&ic.rgba[static_cast<size_t>(y) * c->w * 4],
                    &t->rgba[(static_cast<size_t>(c->v + y) * t->width + c->u) * 4], static_cast<size_t>(c->w) * 4);
    out = s_have[token] = std::move(ic);
    return true;
}

// sprite_remaster on: the approved pictures (spriteremaster::buttonPicture), remade when its epoch moves; a token with
// none, or any before there is a display, as the art draws it.
inline bool iconSource(const std::string& token, TextIcon& out) {
    if (!spriteremaster::enabled())
        return iconSourceArt(token, out);
    if (token == "MENU_BACK")
        return iconSource(menuBackToken(), out);
    static std::unordered_map<std::string, TextIcon> s_made;
    static uint32_t s_epoch = 0;
    const uint32_t e = spriteremaster::epoch();
    if (e != s_epoch) {
        s_made.clear();
        s_epoch = e;
    }
    const auto it = s_made.find(token);
    if (it != s_made.end()) {
        out = it->second;
        return true;
    }
    const TextPack* sans = textPack(kShared);
    TextIcon ic;
    if (sans && spriteremaster::buttonPicture(token, sans->font, ic)) {
        out = s_made[token] = std::move(ic);
        return true;
    }
    return iconSourceArt(token, out);
}

// ---- Pad family pictures (PC upgrade, setting options_ui) ----

// The pad family whose pictures are shown (kernel::bindings::padFamily); the original Options menu
// (options_ui = 0) keeps the PS2 ones everywhere.
inline int glyphFamily() {
    const char* v = ::kernel::platform::setting("AOM_OPTIONS_UI");
    if (v && std::strcmp(v, "0") == 0)
        return ::kernel::bindings::kPadPlayStation;
    return ::kernel::bindings::padFamily();
}

// A picture token as the pad shown draws it: the PS2 token, or the one SDL maps to the same button (Nintendo
// pads by position, SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS 0). The D-pad is the same on every pad. NONE_*:
// the pad has no such button.
inline std::string padToken(const std::string& token) {
    namespace kb = ::kernel::bindings;
    static const char* const kXbox[][2] = {
        {"CROSS", "XB_A"},     {"CIRCLE", "XB_B"},  {"SQUARE", "XB_X"},    {"TRIANGLE", "XB_Y"},  {"L1", "XB_LB"},
        {"R1", "XB_RB"},       {"L2", "XB_LT"},     {"R2", "XB_RT"},       {"CAP:L2", "XB_LT"},   {"CAP:R2", "XB_RT"},
        {"CAP:L3", "XB_LS"},   {"CAP:R3", "XB_RS"}, {"ANALOG_L", "XB_LS"}, {"ANALOG_R", "XB_RS"}, {"START", "XB_MENU"},
        {"SELECT", "XB_VIEW"}, {"L3", "XB_LS"},     {"R3", "XB_RS"},
    };
    // Switch Pro Controller and Joy-Con pair; the sticks keep ANALOG_L / ANALOG_R.
    static const char* const kNintendo[][2] = {
        {"CROSS", "NS_B"},    {"CIRCLE", "NS_A"},     {"SQUARE", "NS_Y"},     {"TRIANGLE", "NS_X"},
        {"L1", "NS_L"},       {"R1", "NS_R"},         {"L2", "NS_ZL"},        {"R2", "NS_ZR"},
        {"CAP:L2", "NS_ZL"},  {"CAP:R2", "NS_ZR"},    {"CAP:L3", "ANALOG_L"}, {"CAP:R3", "ANALOG_R"},
        {"START", "NS_PLUS"}, {"SELECT", "NS_MINUS"}, {"L3", "ANALOG_L"},     {"R3", "ANALOG_R"},
    };
    // ANALOG_L / ANALOG_R: the main stick and the C-stick, which cannot be pressed (L3 / R3). L and R draw as the
    // Switch's.
    static const char* const kGameCube[][2] = {
        {"CROSS", "GC_A"},       {"CIRCLE", "GC_X"},   {"SQUARE", "GC_B"},       {"TRIANGLE", "GC_Y"},
        {"L1", "NONE_SHOULDER"}, {"R1", "GC_Z"},       {"L2", "NS_L"},           {"R2", "NS_R"},
        {"CAP:L2", "NS_L"},      {"CAP:R2", "NS_R"},   {"CAP:L3", "NONE_STICK"}, {"CAP:R3", "NONE_STICK"},
        {"ANALOG_L", "ANALOG"},  {"ANALOG_R", "GC_C"}, {"START", "GC_START"},    {"SELECT", "NONE_DISC"},
        {"L3", "NONE_STICK"},    {"R3", "NONE_STICK"},
    };
    auto look = [&](const auto& map) {
        for (const auto& m : map)
            if (token == m[0])
                return std::string(m[1]);
        return token;
    };
    switch (glyphFamily()) {
    case kb::kPadXbox:
        return look(kXbox);
    case kb::kPadNintendo:
        return look(kNintendo);
    case kb::kPadGameCube:
        return look(kGameCube);
    default:
        return token;
    }
}

// Whether the pad shown lacks the button a picture token names.
inline bool padLacks(const std::string& token) {
    return padToken(token).rfind("NONE_", 0) == 0;
}

// {MENU_BACK}, the gallery's "Menu" picture: the menus' Back button (menuBackButtonApply), Triangle
// or Circle, as the pad shown draws it.
inline std::string menuBackToken() {
    return padToken(::kernel::platform::backIsCircle() ? "CIRCLE" : "TRIANGLE");
}

// A string's {TOKEN} pictures as the pad shown draws them.
inline std::string padTokens(const std::string& utf8) {
    if (utf8.find('{') == std::string::npos)
        return utf8;
    std::string s = utf8;
    for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        const size_t j = s.find('}', i);
        if (j == std::string::npos)
            break;
        const std::string name = s.substr(i + 1, j - i - 1);
        const std::string mapped = name == "MENU_BACK" ? menuBackToken() : padToken(name);
        if (mapped != name)
            s.replace(i + 1, j - i - 1, mapped);
    }
    return s;
}

inline std::string menuCellToken(const std::string& token);

// A pad bit (kernel::bindings::PadBit) as a caption's picture token; empty for Select.
inline const char* padBitPicture(uint32_t bit) {
    static const char* const kNames[16] = {"L2",      "R2",         "L1",        "R1",       "TRIANGLE", "CIRCLE",
                                           "CROSS",   "SQUARE",     "",          "ANALOG_L", "ANALOG_R", "START",
                                           "DPAD_UP", "DPAD_RIGHT", "DPAD_DOWN", "DPAD_LEFT"};
    return bit < 16 ? kNames[bit] : "";
}

// A caption's {TOKEN} pictures as the game reads them now: {MENU_X} as the menus' button map has X
// (menuCellToken), and a button the Original layout gives an action as the button player 1's layout
// gives that action now (Control Style). art: the pictures the caption's art draws ({MENU_X} as X).
// player >= 0: that player's layout (co-op), else the live one.
inline std::string hintTokens(const std::string& utf8, bool art = false, int player = -1) {
    namespace kb = ::kernel::bindings;
    if (utf8.find('{') == std::string::npos)
        return utf8;
    static kb::PadLayout s_orig;
    static bool s_haveOrig = false;
    if (!s_haveOrig && !art)
        s_haveOrig = kb::originalPadLayout(s_orig);
    kb::PadLayout live;
    if (s_haveOrig && !art) {
        if (player >= 0)
            kb::readPlayerLayout(live, player);
        else
            kb::readPadLayout(live);
    }
    std::string s = utf8;
    for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        const size_t j = s.find('}', i);
        if (j == std::string::npos)
            break;
        const std::string name = s.substr(i + 1, j - i - 1);
        std::string mapped = name;
        if (name.rfind("MENU_", 0) == 0 && name != "MENU_BACK") {
            mapped = art ? name.substr(5) : menuCellToken(name.substr(5));
        } else if (s_haveOrig && !art) {
            for (int a = 0; a < kb::kPadActionCount; ++a)
                if (name == padBitPicture(s_orig[a])) {
                    const char* now = padBitPicture(live[a]);
                    if (*now)
                        mapped = now;
                    break;
                }
        }
        if (mapped != name)
            s.replace(i + 1, j - i - 1, mapped);
    }
    return s;
}

// A picture at twice its texel size, bilinear on premultiplied colour.
inline TextIcon iconUpscale2(const TextIcon& in) {
    TextIcon o;
    o.w = in.w * 2;
    o.h = in.h * 2;
    o.rgba.assign(static_cast<size_t>(o.w) * o.h * 4, 0);
    auto px = [&](int x, int y) {
        x = std::clamp(x, 0, in.w - 1);
        y = std::clamp(y, 0, in.h - 1);
        return &in.rgba[(static_cast<size_t>(y) * in.w + x) * 4];
    };
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            const float fx = (x + 0.5f) * 0.5f - 0.5f, fy = (y + 0.5f) * 0.5f - 0.5f;
            const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
            const float tx = fx - x0, ty = fy - y0;
            float acc[4] = {0, 0, 0, 0};
            for (int k = 0; k < 4; ++k) {
                const uint8_t* s = px(x0 + (k & 1), y0 + (k >> 1));
                const float wgt = ((k & 1) ? tx : 1 - tx) * ((k >> 1) ? ty : 1 - ty);
                const float a = s[3] / 255.0f;
                for (int c = 0; c < 3; ++c)
                    acc[c] += s[c] * a * wgt;
                acc[3] += a * wgt;
            }
            uint8_t* d = &o.rgba[(static_cast<size_t>(y) * o.w + x) * 4];
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(acc[3] > 0 ? std::min(255.0f, acc[c] / acc[3] + 0.5f) : 0.0f);
            d[3] = static_cast<uint8_t>(acc[3] * 255 + 0.5f);
        }
    return o;
}

struct IconBox {
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;  // inclusive; empty when x1 < x0
    float cx() const { return (x0 + x1 + 1) * 0.5f; }
    float cy() const { return (y0 + y1 + 1) * 0.5f; }
    int h() const { return y1 - y0 + 1; }
};

// The picture's face without its symbol or lettering: every pixel at least inset pixels inside the
// picture's outline (its row's and its column's span of pixels at least half opaque), and every coloured
// one (the symbol's), takes its row's face colour and opacity (the darker quarter of the inner pixels,
// over three rows); the grey edge and its shading are kept. face: the inner area's extent; mark: the
// pixels the erase changed. colourOnly: only the coloured pixels change, for a face whose art is grey but
// for its symbol (the round buttons: their lit rim runs along the bottom inside the inner area).
inline void iconEraseFace(TextIcon& ic, int inset, IconBox& face, IconBox& mark, bool colourOnly = false) {
    const int W = ic.w, H = ic.h;
    auto at = [&](int x, int y) { return &ic.rgba[(static_cast<size_t>(y) * W + x) * 4]; };
    std::vector<int> rx0(static_cast<size_t>(H), W), rx1(static_cast<size_t>(H), -1);
    std::vector<int> cy0(static_cast<size_t>(W), H), cy1(static_cast<size_t>(W), -1);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (at(x, y)[3] >= 128) {
                rx0[static_cast<size_t>(y)] = std::min(rx0[static_cast<size_t>(y)], x);
                rx1[static_cast<size_t>(y)] = std::max(rx1[static_cast<size_t>(y)], x);
                cy0[static_cast<size_t>(x)] = std::min(cy0[static_cast<size_t>(x)], y);
                cy1[static_cast<size_t>(x)] = std::max(cy1[static_cast<size_t>(x)], y);
            }
    auto isInner = [&](int x, int y) {
        return x >= rx0[static_cast<size_t>(y)] + inset && x <= rx1[static_cast<size_t>(y)] - inset &&
               y >= cy0[static_cast<size_t>(x)] + inset && y <= cy1[static_cast<size_t>(x)] - inset;
    };
    std::vector<std::array<float, 4>> row(static_cast<size_t>(H));
    std::vector<char> have(static_cast<size_t>(H), 0);
    face = {W, H, -1, -1};
    for (int y = 0; y < H; ++y) {
        std::vector<std::array<int, 5>> px;
        for (int x = 0; x < W; ++x)
            if (isInner(x, y)) {
                const uint8_t* c = at(x, y);
                px.push_back({c[0] * 3 + c[1] * 6 + c[2], c[0], c[1], c[2], c[3]});
                face.x0 = std::min(face.x0, x);
                face.x1 = std::max(face.x1, x);
                face.y0 = std::min(face.y0, y);
                face.y1 = std::max(face.y1, y);
            }
        if (px.empty())
            continue;
        std::sort(px.begin(), px.end());
        const size_t n = std::max<size_t>(1, px.size() / 4);
        std::array<float, 4> sum{0, 0, 0, 0};
        for (size_t k = 0; k < n; ++k)
            for (size_t c = 0; c < 4; ++c)
                sum[c] += static_cast<float>(px[k][c + 1]);
        for (size_t c = 0; c < 4; ++c)
            row[static_cast<size_t>(y)][c] = sum[c] / static_cast<float>(n);
        have[static_cast<size_t>(y)] = 1;
    }
    mark = {W, H, -1, -1};
    for (int y = 0; y < H; ++y) {
        std::array<float, 4> col{0, 0, 0, 0};
        int n = 0;
        for (int v = std::max(0, y - 1); v <= std::min(H - 1, y + 1); ++v)
            if (have[static_cast<size_t>(v)]) {
                for (size_t c = 0; c < 4; ++c)
                    col[c] += row[static_cast<size_t>(v)][c];
                ++n;
            }
        for (int k = 2; n == 0 && k < H; ++k)
            for (const int v : {y - k, y + k})
                if (n == 0 && v >= 0 && v < H && have[static_cast<size_t>(v)]) {
                    col = row[static_cast<size_t>(v)];
                    n = 1;
                }
        if (n == 0)
            continue;
        for (int x = 0; x < W; ++x) {
            uint8_t* d = at(x, y);
            const int sat = std::max({d[0], d[1], d[2]}) - std::min({d[0], d[1], d[2]});
            const bool inner = isInner(x, y);
            if ((colourOnly || !inner) && (d[3] == 0 || sat <= (colourOnly ? 2 : 16)))
                continue;
            int diff = 0;
            for (size_t c = 0; c < 3; ++c) {
                const uint8_t v = static_cast<uint8_t>(col[c] / static_cast<float>(n) + 0.5f);
                diff = std::max(diff, std::abs(static_cast<int>(v) - static_cast<int>(d[c])));
                d[c] = v;
            }
            if (inner)
                d[3] = static_cast<uint8_t>(col[3] / static_cast<float>(n) + 0.5f);
            if (diff > 24) {
                mark.x0 = std::min(mark.x0, x);
                mark.x1 = std::max(mark.x1, x);
                mark.y0 = std::min(mark.y0, y);
                mark.y1 = std::max(mark.y1, y);
            }
        }
    }
}

// Composites coverage (0..1 per pixel of ic) in rgb over the picture.
inline void iconComposite(TextIcon& ic, const std::vector<float>& cover, uint32_t rgb) {
    const uint8_t col[3] = {static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)};
    for (size_t i = 0; i < cover.size(); ++i) {
        const float a = std::clamp(cover[i], 0.0f, 1.0f);
        if (a <= 0)
            continue;
        uint8_t* d = &ic.rgba[i * 4];
        const float ad = d[3] / 255.0f, ao = a + ad * (1 - a);
        for (int c = 0; c < 3; ++c)
            d[c] = static_cast<uint8_t>((col[c] * a + d[c] * ad * (1 - a)) / ao + 0.5f);
        d[3] = static_cast<uint8_t>(ao * 255 + 0.5f);
    }
}

// label in the shared pack's plain sans, capPx pixels to the cap, its ink centred on (cx, cy), in rgb;
// edge > 0 lays a one-pixel light rim of that opacity under it.
inline bool iconStampLabel(TextIcon& ic, const std::string& label, float capPx, uint32_t rgb, float edge, float cx,
                           float cy) {
    const TextPack* sans = textPack(kShared);
    const float capRatio = sans ? textLineCapRatio(sans->font) : 0.0f;
    if (capRatio <= 0)
        return false;
    const int W = ic.w, H = ic.h;
    const TextRaster r = textRasterize(sans->font, label, W, H, 1.0f, capPx * capRatio, false);
    if (!r.valid() || r.w != W || r.h != H)
        return false;
    IconBox b{W, H, -1, -1};
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (r.rgba[(static_cast<size_t>(y) * W + x) * 4 + 3] > 0) {
                b.x0 = std::min(b.x0, x);
                b.x1 = std::max(b.x1, x);
                b.y0 = std::min(b.y0, y);
                b.y1 = std::max(b.y1, y);
            }
    if (b.x1 < 0)
        return false;
    const int dx = static_cast<int>(std::lround(cx - b.cx())), dy = static_cast<int>(std::lround(cy - b.cy()));
    std::vector<float> ink(static_cast<size_t>(W) * H, 0.0f);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int sx = x - dx, sy = y - dy;
            if (sx >= 0 && sy >= 0 && sx < W && sy < H)
                ink[static_cast<size_t>(y) * W + x] = r.rgba[(static_cast<size_t>(sy) * W + sx) * 4 + 3] / 255.0f;
        }
    if (edge > 0) {
        std::vector<float> rim(ink.size(), 0.0f);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float m = 0;
                for (int v = -1; v <= 1; ++v)
                    for (int u = -1; u <= 1; ++u)
                        if (x + u >= 0 && y + v >= 0 && x + u < W && y + v < H)
                            m = std::max(m, ink[static_cast<size_t>(y + v) * W + x + u]);
                rim[static_cast<size_t>(y) * W + x] = m * edge;
            }
        iconComposite(ic, rim, 0xF2F2F2);
    }
    iconComposite(ic, ink, rgb);
    return true;
}

// A shape given by inside(x, y) in pixel units, 4x4 supersampled, composited in rgb.
template <typename Inside> inline void iconPaint(TextIcon& ic, Inside inside, uint32_t rgb) {
    constexpr int kSub = 4;
    std::vector<float> cover(static_cast<size_t>(ic.w) * ic.h, 0.0f);
    for (int y = 0; y < ic.h; ++y)
        for (int x = 0; x < ic.w; ++x) {
            int n = 0;
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx)
                    n += inside(x + (sx + 0.5f) / kSub, y + (sy + 0.5f) / kSub) ? 1 : 0;
            cover[static_cast<size_t>(y) * ic.w + x] = static_cast<float>(n) / (kSub * kSub);
        }
    iconComposite(ic, cover, rgb);
}

// The picture's greys recoloured: its face grey (0x40) takes rgb, darker greys darken it, lighter ones lighten it.
inline void iconTint(TextIcon& ic, uint32_t rgb) {
    const float c[3] = {static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF),
                        static_cast<float>(rgb & 0xFF)};
    for (size_t i = 0; i + 3 < ic.rgba.size(); i += 4) {
        const float f = (ic.rgba[i] + ic.rgba[i + 1] + ic.rgba[i + 2]) / (3.0f * 64.0f);
        for (size_t k = 0; k < 3; ++k) {
            const float v = f <= 1.0f ? c[k] * f : c[k] + (255.0f - c[k]) * std::min(f - 1.0f, 1.0f) * 0.6f;
            ic.rgba[i + k] = static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
        }
    }
}

// The picture shrunk by s about (px, py), 4x4 samples a pixel, bilinear on premultiplied colour.
inline TextIcon iconScaled(const TextIcon& in, float s, float px, float py) {
    TextIcon o;
    o.w = in.w;
    o.h = in.h;
    o.rgba.assign(in.rgba.size(), 0);
    auto at = [&](int x, int y, int c) {
        if (x < 0 || y < 0 || x >= in.w || y >= in.h)
            return 0.0f;
        const uint8_t* p = &in.rgba[(static_cast<size_t>(y) * in.w + x) * 4];
        return c == 3 ? p[3] / 255.0f : p[c] * (p[3] / 255.0f);
    };
    constexpr int kSub = 4;
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            float acc[4] = {0, 0, 0, 0};
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx) {
                    const float u = px + (x + (sx + 0.5f) / kSub - px) / s - 0.5f;
                    const float v = py + (y + (sy + 0.5f) / kSub - py) / s - 0.5f;
                    const int x0 = static_cast<int>(std::floor(u)), y0 = static_cast<int>(std::floor(v));
                    const float tx = u - x0, ty = v - y0;
                    for (int c = 0; c < 4; ++c)
                        acc[c] += (at(x0, y0, c) * (1 - tx) + at(x0 + 1, y0, c) * tx) * (1 - ty) +
                                  (at(x0, y0 + 1, c) * (1 - tx) + at(x0 + 1, y0 + 1, c) * tx) * ty;
                }
            uint8_t* d = &o.rgba[(static_cast<size_t>(y) * o.w + x) * 4];
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(acc[3] > 0 ? std::min(255.0f, acc[c] / acc[3] + 0.5f) : 0.0f);
            d[3] = static_cast<uint8_t>(acc[3] / (kSub * kSub) * 255 + 0.5f);
        }
    return o;
}

// src over dst, src's top left at (dx, dy).
inline void iconOver(TextIcon& dst, const TextIcon& src, int dx, int dy) {
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            const int X = x + dx, Y = y + dy;
            if (X < 0 || Y < 0 || X >= dst.w || Y >= dst.h)
                continue;
            const uint8_t* s = &src.rgba[(static_cast<size_t>(y) * src.w + x) * 4];
            uint8_t* d = &dst.rgba[(static_cast<size_t>(Y) * dst.w + X) * 4];
            const float a = s[3] / 255.0f, ad = d[3] / 255.0f, ao = a + ad * (1 - a);
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(ao > 0 ? (s[c] * a + d[c] * ad * (1 - a)) / ao + 0.5f : 0.0f);
            d[3] = static_cast<uint8_t>(ao * 255 + 0.5f);
        }
}

// The pad family pictures are drawn at twice the PS2 pictures' texel size (as the keycaps are), from the game's own
// button art.

// The Cross picture with its symbol erased (iconEraseFace); face: the face's extent.
inline bool iconBlankFace(TextIcon& out, IconBox& face) {
    TextIcon base;
    IconBox mark;
    if (!iconSourceArt("CROSS", base))
        return false;
    out = iconUpscale2(base);
    iconEraseFace(out, 2, face, mark, true);
    return face.x1 >= 0;
}

// The L1 (side 'L') or R1 picture with its lettering replaced by label, in the lettering's colour at its height,
// centred where it was; tint: the key recoloured first (iconTint), 0 for none.
inline bool iconShoulder(char side, const char* label, uint32_t tint, TextIcon& out) {
    TextIcon base;
    IconBox face, mark;
    if (!iconSourceArt(side == 'L' ? "L1" : "R1", base))
        return false;
    out = iconUpscale2(base);
    const TextIcon lettered = out;
    iconEraseFace(out, 2, face, mark);
    if (face.x1 < 0)
        return false;
    uint32_t ink = 0xF0F0F0;
    if (mark.x1 >= 0) {
        int best = -1;
        for (int y = mark.y0; y <= mark.y1; ++y)
            for (int x = mark.x0; x <= mark.x1; ++x) {
                const uint8_t* c = &lettered.rgba[(static_cast<size_t>(y) * out.w + x) * 4];
                const int l = c[0] * 3 + c[1] * 6 + c[2];
                if (l > best) {
                    best = l;
                    ink = (static_cast<uint32_t>(c[0]) << 16) | (static_cast<uint32_t>(c[1]) << 8) | c[2];
                }
            }
    }
    if (tint)
        iconTint(out, tint);
    const float cap = mark.x1 >= 0 ? static_cast<float>(mark.h()) : out.h * 0.4f;
    const float cx = mark.x1 >= 0 ? mark.cx() : face.cx(), cy = mark.x1 >= 0 ? mark.cy() : face.cy();
    return iconStampLabel(out, label, cap, ink, 0.0f, cx, cy);
}

// Xbox: A / B / X / Y a letter in the button's colour on the blank face; LB / RB / LT / RT on the L1 / R1 picture;
// LS / RS on the stick picture, lettered as ANALOG_L / ANALOG_R are; Menu and View drawn on the blank face.
inline bool xboxIcon(const std::string& token, TextIcon& out) {
    struct Face {
        const char* token;
        const char* label;
        uint32_t rgb;
    };
    static const Face kFaces[] = {
        {"XB_A", "A", 0x5DC21E}, {"XB_B", "B", 0xE8343C}, {"XB_X", "X", 0x3C8EF0}, {"XB_Y", "Y", 0xF5C518}};
    static const char* const kShoulders[][2] = {{"XB_LB", "LB"}, {"XB_RB", "RB"}, {"XB_LT", "LT"}, {"XB_RT", "RT"}};
    IconBox face;
    for (const Face& f : kFaces)
        if (token == f.token)
            return iconBlankFace(out, face) &&
                   iconStampLabel(out, f.label, out.h * 0.42f, f.rgb, 0.55f, face.cx(), face.cy());
    for (const auto& s : kShoulders)
        if (token == s[0])
            return iconShoulder(s[1][0], s[1], 0, out);
    if (token == "XB_LS" || token == "XB_RS") {
        TextIcon base;
        if (!iconSourceArt("ANALOG", base))
            return false;
        out = iconUpscale2(base);
        return iconStampLabel(out, token == "XB_LS" ? "LS" : "RS", out.h * 0.36f, 0xFFFFFF, 0.0f, out.w * 0.5f,
                              out.h * 0.5f);
    }
    if (token == "XB_MENU" || token == "XB_VIEW") {
        if (!iconBlankFace(out, face))
            return false;
        const float cx = face.cx(), cy = face.cy(), s = static_cast<float>(face.h());
        if (token == "XB_MENU") {
            const float hw = s * 0.26f, ht = s * 0.045f, gap = s * 0.16f;
            iconPaint(
                out,
                [=](float x, float y) {
                    if (std::abs(x - cx) > hw)
                        return false;
                    for (int k = -1; k <= 1; ++k)
                        if (std::abs(y - (cy + k * gap)) <= ht)
                            return true;
                    return false;
                },
                0xF0F0F0);
        } else {
            const float half = s * 0.17f, off = s * 0.07f, t = s * 0.06f;
            auto in = [](float x, float y, float x0, float y0, float h) {
                return std::abs(x - x0) <= h && std::abs(y - y0) <= h;
            };
            iconPaint(
                out,
                [=](float x, float y) {
                    const float bx = cx + off, by = cy - off, fx = cx - off, fy = cy + off;
                    if (in(x, y, fx, fy, half))
                        return !in(x, y, fx, fy, half - t);
                    return in(x, y, bx, by, half) && !in(x, y, bx, by, half - t);
                },
                0xF0F0F0);
        }
        return true;
    }
    return false;
}

// Switch: A / B / X / Y a light letter on the blank face; L / R / ZL / ZR on the L1 / R1 picture; + and - drawn on the
// blank face.
inline bool nintendoIcon(const std::string& token, TextIcon& out) {
    static const char* const kFaces[][2] = {{"NS_A", "A"}, {"NS_B", "B"}, {"NS_X", "X"}, {"NS_Y", "Y"}};
    static const char* const kShoulders[][2] = {{"NS_L", "L"}, {"NS_R", "R"}, {"NS_ZL", "ZL"}, {"NS_ZR", "ZR"}};
    IconBox face;
    for (const auto& f : kFaces)
        if (token == f[0])
            return iconBlankFace(out, face) &&
                   iconStampLabel(out, f[1], out.h * 0.42f, 0xF0F0F0, 0.0f, face.cx(), face.cy());
    for (const auto& s : kShoulders)
        if (token == s[0])
            return iconShoulder(s[1][std::strlen(s[1]) - 1], s[1], 0, out);
    if (token == "NS_PLUS" || token == "NS_MINUS") {
        if (!iconBlankFace(out, face))
            return false;
        const float cx = face.cx(), cy = face.cy(), s = static_cast<float>(face.h());
        const float hw = s * 0.26f, ht = s * 0.05f;
        const bool plus = token == "NS_PLUS";
        iconPaint(
            out,
            [=](float x, float y) {
                const float dx = std::abs(x - cx), dy = std::abs(y - cy);
                return (dx <= hw && dy <= ht) || (plus && dx <= ht && dy <= hw);
            },
            0xF0F0F0);
        return true;
    }
    return false;
}

// GameCube, in the pad's colours: A and the smaller B on the blank face recoloured; the kidney buttons X and Y painted
// in the face's shading (the art has no kidney); Z the R1 picture recoloured; Start the art's caption under a small
// grey button; the C-stick the stick picture recoloured and lettered.
inline bool gamecubeIcon(const std::string& token, TextIcon& out) {
    IconBox face;
    if (token == "GC_A" || token == "GC_B") {
        const bool a = token == "GC_A";
        const float s = a ? 1.0f : 0.78f;
        if (!iconBlankFace(out, face))
            return false;
        iconTint(out, a ? 0x23A45F : 0xD6333A);
        // Shrunk about the disc's centre, (10, 9.4) of the 20 x 19 cell.
        const float px = out.w * 0.5f, py = out.h * (9.4f / 19.0f);
        if (!a)
            out = iconScaled(out, s, px, py);
        return iconStampLabel(out, a ? "A" : "B", out.h * 0.42f * s, 0xF4F4F4, 0.0f, px + (face.cx() - px) * s,
                              py + (face.cy() - py) * s);
    }
    if (token == "GC_X" || token == "GC_Y") {
        // A quadratic's stroke with round ends, in texels of the 20 x 19 cell: its ends, control point and width.
        const bool x = token == "GC_X";
        const float p0x = x ? 8.6f : 4.0f, p0y = x ? 3.8f : 10.0f, qx = x ? 13.8f : 10.0f, qy = x ? 9.2f : 5.0f,
                    p1x = x ? 8.6f : 16.0f, p1y = x ? 14.2f : 10.0f, half = (x ? 6.4f : 6.6f) * 0.5f;
        if (!iconBlankFace(out, face))
            return false;
        std::fill(out.rgba.begin(), out.rgba.end(), uint8_t{0});
        const float k = out.w / 20.0f;
        constexpr int kN = 60;
        std::array<std::array<float, 2>, kN> pts{};
        for (int i = 0; i < kN; ++i) {
            const float t = static_cast<float>(i) / (kN - 1), u = 1 - t;
            pts[static_cast<size_t>(i)] = {u * u * p0x + 2 * u * t * qx + t * t * p1x,
                                           u * u * p0y + 2 * u * t * qy + t * t * p1y};
        }
        auto bean = [&pts, k, half](float dx, float dy) {
            return [&pts, k, half, dx, dy](float X, float Y) {
                const float px = (X - dx) / k, py = (Y - dy) / k;
                for (size_t i = 0; i + 1 < pts.size(); ++i) {
                    const float ax = pts[i][0], ay = pts[i][1], bx = pts[i + 1][0] - ax, by = pts[i + 1][1] - ay;
                    const float t = std::clamp(((px - ax) * bx + (py - ay) * by) / (bx * bx + by * by), 0.0f, 1.0f);
                    const float ex = px - ax - bx * t, ey = py - ay - by * t;
                    if (ex * ex + ey * ey <= half * half)
                        return true;
                }
                return false;
            };
        };
        iconPaint(out, bean(0.0f, 1.6f * k), 0x535353);
        iconPaint(out, bean(0.0f, 0.0f), 0xE8E8E8);
        iconPaint(out, bean(0.75f * k, 0.75f * k), 0xC6C6C6);
        const float mx = 0.25f * p0x + 0.5f * qx + 0.25f * p1x, my = 0.25f * p0y + 0.5f * qy + 0.25f * p1y;
        return iconStampLabel(out, x ? "X" : "Y", k * 6.0f * 0.92f, 0x3A3A3A, 0.0f, k * mx, k * my);
    }
    if (token == "GC_Z")
        return iconShoulder('R', "Z", 0x7B67CC, out);
    if (token == "GC_START") {
        TextIcon start, disc;
        if (!iconSourceArt("START", start) || !iconBlankFace(disc, face))
            return false;
        out = iconUpscale2(start);
        // The art's START caption alone (its rows from 13 of 19), under the grey button.
        std::fill_n(out.rgba.begin(), static_cast<size_t>(out.h * 13 / 19) * out.w * 4, uint8_t{0});
        iconTint(disc, 0x9C9C9C);
        iconOver(out, iconScaled(disc, 0.6f, disc.w * 0.5f, 0.0f), 0,
                 static_cast<int>(std::lround(out.h * 1.5f / 19.0f)));
        return true;
    }
    if (token == "GC_C") {
        TextIcon stick;
        if (!iconSourceArt("ANALOG", stick))
            return false;
        out = iconUpscale2(stick);
        iconTint(out, 0xECBB1E);
        const float k = out.w / 18.0f;
        return iconStampLabel(out, "C", k * 5.6f * 0.9f, 0x332800, 0.0f, out.w * 0.5f, k * 4.6f);
    }
    return false;
}

// A button the pad lacks (NONE_*): the dashed outline struck through, as sprite_remaster draws it, at two pixels a
// texel as the pictures above.
inline bool padFamilyIcon(const std::string& token, TextIcon& out) {
    if (token.rfind("NONE_", 0) == 0) {
        const TextPack* sans = textPack(kShared);
        return sans && spriteremaster::buttonPicture(token, sans->font, out, 2);
    }
    return xboxIcon(token, out) || nintendoIcon(token, out) || gamecubeIcon(token, out);
}

// The pack keys a PAL font draws in, in raster units (a quarter of a display pixel wide) so that the
// raster has the display's pixel aspect.
struct Raster {
    int boxW, boxH;
    float scale, nominalPx;
};
inline Raster rasterFor(float w, float h, float sx, float sy, float lineH) {
    const float k = sy / sx;
    return {std::max(1, static_cast<int>(std::lround(w * 4))), std::max(1, static_cast<int>(std::lround(h * k * 4))),
            sx / 4, lineH * k * 4};
}

constexpr const char* kNumberTokens[] = {"{KB}", "{TIME}", "{COUNT}"};

// Lower-case letters and digits (and any non-ASCII byte): how a group's English is spelt by its cells;
// {SLOT} is spelt '\x01' and a number token '\x02' (a run of D glyphs).
inline std::string spell(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        size_t tok = 0;
        for (const char* t : kNumberTokens)
            if (s.compare(i, std::strlen(t), t) == 0)
                tok = std::strlen(t);
        if (tok) {
            o += '\x02';
            i += tok - 1;
        } else if (s.compare(i, 6, "{SLOT}") == 0) {
            o += '\x01';
            i += 5;
        } else if (c >= 0x80 || std::isalnum(c)) {
            o += static_cast<char>(std::tolower(c));
        }
    }
    return o;
}

// A group's role, from its string id ("<boot>:" and "#n" dropped: no language in it).
inline TextRole groupRole(const std::string& id) {
    const size_t colon = id.find(':');
    std::string s = colon == std::string::npos ? id : id.substr(colon + 1);
    s = s.substr(0, s.find('#'));
    auto is = [&](const char* prefix) { return s.rfind(prefix, 0) == 0; };
    if (s == "gameover.title")
        return TextRole::Title;
    if (s == "common.confirm" || s == "common.back" || is("pause.stick_") || s == "bonus.previous" ||
        s == "bonus.menu" || s == "bonus.next")
        return TextRole::Legend;
    if (s == "bonus.50hz_note" || s == "ntsc.bonus_note")
        return TextRole::Small;
    const bool question = s.size() > 2 && s.compare(s.size() - 2, 2, "_q") == 0;
    if (question || is("card.") || s == "common.yes" || s == "common.no" || s == "pad.removed" || s == "ta.limit" ||
        s == "ta.record")
        return TextRole::Body;
    return TextRole::Row;
}

struct GroupInfo {
    const TextPackGroup* g;
    std::string ja, target;
    std::unordered_set<std::string> members;
    TextRole role = TextRole::Row;
    // The spelling drops punctuation, so "End Reminiscence Mode" and its question spell alike: where another group
    // spells this one's target with the other punctuation (twin), the art's question mark cell decides.
    bool question = false, twin = false;
};

// A pack's groups with their spelt booted-language text (E); with pc_save_ui, a save message's new wording.
// Only the booted language's groups: an id "<boot>:..." names its boot language, an id without one draws over
// English. The shared pack's groups hold whatever the boot.
inline const std::vector<GroupInfo>& groupInfo(const TextPack& p) {
    struct Entry {
        std::vector<GroupInfo> groups;
        bool built = false, save = false;
        std::string boot;
    };
    static std::unordered_map<const TextPack*, Entry> s_by;
    Entry& e = s_by[&p];
    const bool save = saveUiOn();
    const std::string boot = gameLanguage();
    if (!e.built || e.save != save || e.boot != boot) {
        e.built = true;
        e.save = save;
        e.boot = boot;
        e.groups.clear();
        for (const TextPackGroup& g : p.groups) {
            const size_t colon = g.id.find(':');
            if (p.lang != kShared && (colon == std::string::npos ? std::string("en") : g.id.substr(0, colon)) != boot)
                continue;
            const auto ja = p.strings.find(textGroupKey(g.id));
            const auto en = p.groupEn.find(g.id);
            if (ja == p.strings.end() || en == p.groupEn.end())
                continue;
            const auto pc = save ? p.saveGroupText.find(g.id) : p.saveGroupText.end();
            GroupInfo gi{
                &g, pc != p.saveGroupText.end() ? pc->second : ja->second, spell(en->second), {}, groupRole(g.id)};
            for (const TextPackCell& c : g.cells)
                gi.members.insert(textMenuKey(c.hash, c.u, c.v, c.w, c.h));
            gi.question = en->second.find('?') != std::string::npos;
            if (!gi.target.empty())
                e.groups.push_back(std::move(gi));
        }
        std::unordered_map<std::string, int> kinds;
        for (const GroupInfo& g : e.groups)
            kinds[g.target] |= g.question ? 1 : 2;
        for (GroupInfo& g : e.groups)
            g.twin = kinds[g.target] == 3;
    }
    return e.groups;
}

// Whether a W record names a cell of this texture: a page of menu words.
inline bool spelledPage(const TextPack& p, uint32_t hash) {
    static std::unordered_map<const TextPack*, std::unordered_set<uint32_t>> s_pages;
    auto it = s_pages.find(&p);
    if (it == s_pages.end()) {
        std::unordered_set<uint32_t> pages;
        for (const auto& kv : p.cellEn)
            if (kv.first.size() > 10)
                pages.insert(static_cast<uint32_t>(std::strtoul(kv.first.c_str() + 2, nullptr, 16)));
        it = s_pages.emplace(&p, std::move(pages)).first;
    }
    return it->second.count(hash) != 0;
}

enum : int {
    kTextCellUndecided = -1,
    kTextCellOwnString = 0,
    kTextCellSuppressed = 1,
    kTextCellGroup = 2,
    kTextCellNumber = 3,
};

struct Cell {
    std::string key, spelt;
    uint32_t tex;
    int u, v, w, h;
    float x0, y0, x1, y1;
    // -1 undecided, 0 its own string, else its art, 1 suppressed, 2 draws group `group` or save message
    // `save`, 3 draws its number
    int state = kTextCellUndecided;
    int group = -1;
    float ux0 = 0, uy0 = 0, ux1 = 0, uy1 = 0;  // the group's rect (leader); a number's, from its ink
    float lineH = 0;                           // the group's line height (leader)
    float jaNominal = 0, jaRight = 0;          // a group leader's line height and box end (0: none)
    bool jaListed = false;                     // a group leader: an item of a stacked list
    float jaInk0 = 0;                          // a group leader: where its cells' letters start, display
    float jaInk1 = 0;                          // a group leader: where its cells' letters end, display
    bool jaCentred = false;                    // a group leader: centred on its art's letters (centreJa)
    float jaPen = -1e9f;                       // a list item: its pen start, display (-1e9: none)
    bool jaRightList = false;                  // an item of a list stacked at its right edge
    bool plainArt = false;  // a small cell of a spelt page with no record (a list's cursor): art, never text
    float shiftX = 0;       // plainArt beside a right-aligned item: moved with its text
    char slot = 0;
    bool glyphCell = false;  // a cell of a D texture; glyph its character, 0 when no D record names it
    char glyph = 0;
    uint32_t drawColour = 0;   // a glyph cell: the sprite's colour and alpha as drawn
    std::string number;        // a number's leader: the number; a group's leader: the number it fills in
    std::string text;          // the cell's string on its own boot (M), else empty
    uint32_t ink = 0xFFFFFF;   // its art's letter colour
    float inkL = 0, inkR = 0;  // the art's letters in texels (inkR 0: unreadable)
    int save = -1;             // leader of a save message (pack saveMessages index)
    std::string legend;        // leader of a button legend (L record): its action words
    std::string picture;       // legend leader: its L record's picture token
    int link = -1;             // legend leader: its picture in icons; picture: its leader
    float legendX0 = 0;        // legend leader: its picture's left edge, display
    int legendLaid = 0;        // legend leader: 0 not laid out, 1 laid out, -1 failed
    float legendNominal = 0, legendPen = 0, legendIconX = 0;  // legend leader: its layout, display
};

// The items of one menu list: boxes (display) stacked as a column, each next one 0.8..6 of its height
// below the previous one, as tall within 0.25, and sharing its left edge, its centre or its right edge. The list
// of each box, -1 for a box in no list of two or more.
struct StackBox {
    float x0, x1, y0, y1;
};
inline std::vector<int> stackLists(const std::vector<StackBox>& u) {
    std::vector<int> root(u.size());
    for (size_t i = 0; i < u.size(); ++i)
        root[i] = static_cast<int>(i);
    auto find = [&](int i) {
        while (root[static_cast<size_t>(i)] != i)
            i = root[static_cast<size_t>(i)];
        return i;
    };
    for (size_t a = 0; a < u.size(); ++a) {
        const float h = u[a].y1 - u[a].y0, cy = (u[a].y0 + u[a].y1) * 0.5f;
        int best = -1;
        float bestDy = 0;
        for (size_t b = 0; b < u.size(); ++b) {
            const float hb = u[b].y1 - u[b].y0, dy = (u[b].y0 + u[b].y1) * 0.5f - cy;
            if (b == a || std::fabs(hb - h) > 0.25f * std::max(h, hb) || dy < 0.8f * h || dy > 6.0f * h)
                continue;
            if (std::fabs(u[b].x0 - u[a].x0) > 1.5f && std::fabs((u[b].x0 + u[b].x1) - (u[a].x0 + u[a].x1)) > 3.0f &&
                std::fabs(u[b].x1 - u[a].x1) > 1.5f)
                continue;
            if (best < 0 || dy < bestDy) {
                best = static_cast<int>(b);
                bestDy = dy;
            }
        }
        if (best >= 0)
            root[static_cast<size_t>(find(static_cast<int>(a)))] = find(best);
    }
    std::vector<int> n(u.size(), 0), out(u.size(), -1);
    for (size_t i = 0; i < u.size(); ++i)
        ++n[static_cast<size_t>(find(static_cast<int>(i)))];
    for (size_t i = 0; i < u.size(); ++i)
        if (n[static_cast<size_t>(find(static_cast<int>(i)))] >= 2)
            out[i] = find(static_cast<int>(i));
    return out;
}

// How far right of the display's centre a string may run before the fit rule shrinks it: the menus' display is 512 wide.
constexpr float kMenuSafeRight = 252.0f;

// The fit rule's shrink for a list's items (display): each may run to half a row before the next text on its row, or
// to the safe area's edge, and always to its own art's end. Sets each item's scale (the shared size over its own) and
// avail. Items whose art starts at one left edge (x0 within 1.5) also share one pen start, the lower median of their
// own (each art word's ink starts a few texels apart, with its first letter's shape).
struct StackItem {
    float y0, y1, start, total, natural, x1;
    float scale = 1, avail = 0;
    float x0 = 1e9f;  // the art's left edge, display (1e9: unknown, the item keeps its own start)
};
inline void shareSize(std::vector<StackItem>& m, const std::vector<StackBox>& others) {
    if (m.empty())
        return;
    bool oneLeft = true;
    std::vector<float> starts;
    for (const StackItem& a : m) {
        oneLeft = oneLeft && a.x0 < 1e9f && std::fabs(a.x0 - m[0].x0) <= 1.5f;
        starts.push_back(a.start);
    }
    if (oneLeft) {
        std::sort(starts.begin(), starts.end());
        for (StackItem& a : m)
            a.start = starts[(starts.size() - 1) / 2];
    }
    float shared = 1e9f;
    for (StackItem& a : m) {
        const float h = a.y1 - a.y0;
        float bound = kMenuSafeRight;
        for (const StackBox& o : others)
            if (std::min(o.y1, a.y1) - std::max(o.y0, a.y0) >= 0.5f * h && o.x0 > a.start + 0.5f * h)
                bound = std::min(bound, o.x0 - 0.5f * h);
        a.avail = std::max(bound, a.x1) - a.start;
        shared = std::min(shared, a.natural * (a.total > 0 && a.avail > 0 ? std::min(1.0f, a.avail / a.total) : 1.0f));
    }
    for (StackItem& a : m) {
        a.scale = a.natural > 0 ? shared / a.natural : 1.0f;
        a.avail = a.total > 0 ? std::min(a.avail, a.total * a.scale) : a.avail;
    }
}

// A list's letter size is held from the first frame its items are seen (keys: an item's text and
// art box), so a piece that comes and goes beside the list (the bonus menu's 50 Hz note, shown
// for some cursor items only) never resizes it: an item already held keeps its size and width,
// and a newcomer takes the list's held size and pen start.
struct HeldListItem {
    float shared, avail, start;
    bool oneStart;  // the list's items share start
};
inline std::unordered_map<std::string, HeldListItem>& heldListItems() {
    static std::unordered_map<std::string, HeldListItem> m;
    return m;
}
inline std::string listItemKey(const std::string& lang, const std::string& text, float x0, float y0, float x1,
                               float y1) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "|%d,%d,%d,%d", static_cast<int>(std::lround(x0)),
                  static_cast<int>(std::lround(y0)), static_cast<int>(std::lround(x1)),
                  static_cast<int>(std::lround(y1)));
    return lang + "|" + text + buf;
}
// After shareSize: replaces the live size by the held one where the list has any, and holds the rest.
inline void holdListSize(std::vector<StackItem>& m, const std::vector<std::string>& keys) {
    auto& held = heldListItems();
    if (held.size() > 8192)
        held.clear();
    bool have = false;
    float shared = 0, start = 0;
    for (const std::string& k : keys) {
        const auto it = held.find(k);
        if (it != held.end() && it->second.shared > 0 && (!have || it->second.shared < shared)) {
            shared = it->second.shared;
            start = it->second.start;
            have = true;
        }
    }
    const bool oneStart = std::all_of(m.begin(), m.end(), [&](const StackItem& a) { return a.start == m[0].start; });
    for (size_t i = 0; i < m.size(); ++i) {
        StackItem& a = m[i];
        if (!have) {
            if (a.natural > 0)
                held[keys[i]] = {a.scale * a.natural, a.avail, a.start, oneStart};
            continue;
        }
        a.scale = a.natural > 0 ? shared / a.natural : 1.0f;
        if (oneStart)
            a.start = start;
        const auto it = held.find(keys[i]);
        if (it != held.end())
            a.avail = it->second.avail;
        else
            held[keys[i]] = {shared, a.avail, a.start, oneStart};
    }
}

// The file list's columns for one draw with pc_save_ui (ui/save_pages_backend.h, savePageLayoutBegin to End): x in the
// list layer's space, y in it less its draw offset (yOff); list 0: none. A frame holds them in display space.
// Name invented: not in the binary
struct FileListPlan {
    uint32_t list = 0;
    float yOff = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // the window
    float nominal = 0;                     // the rows' line
    float cursorX = 0, cursorInk = 0;      // where the cursor's ink starts; that start, a fraction of its art's width
    float nameX = 0, countRight = 0, clearRight = 0, letterX = 0;
    float labelRight = 0, markRight = 0;  // where the characters' names and the mods marks end
    float scale = 1;                      // the text's, to fit the display
};
// Name invented: not in the binary
inline FileListPlan& fileListPlan() {
    static FileListPlan p;
    return p;
}

struct Frame {
    std::vector<Cell> cells;
    std::vector<Cell> icons;  // this frame's button pictures (tex_button_icon_set)
    bool resolved = false;
    bool replayed = false;
    const TextPack* pack = nullptr;
    FileListPlan listPlan;
};
// The language pack's frame, or the shared pack's.
inline Frame& frame(bool shared) {
    static Frame f[2];
    return f[shared ? 1 : 0];
}

// This frame's cells for pack p (a new frame once the last one was replayed); nullptr once its
// groups were found: the cell draws as if it were in none.
inline Frame* openFrame(const TextPack* p) {
    Frame& f = frame(p && p == textPack(kShared));
    if (f.replayed || f.cells.size() >= 2048 || f.pack != p) {
        f.cells.clear();
        f.icons.clear();
        f.resolved = false;
        f.replayed = false;
        f.pack = p;
        f.listPlan = {};
    }
    const FileListPlan& plan = fileListPlan();
    if (!f.resolved && plan.list != 0 && mapped(plan.list + 28, 8)) {
        // Display space: the list layer where it is drawn this frame.
        const float ox = *::kernel::ps2mem::ps2ptr<float>(plan.list + 28),
                    oy = *::kernel::ps2mem::ps2ptr<float>(plan.list + 32) + plan.yOff;
        f.listPlan = plan;
        for (float* x : {&f.listPlan.x0, &f.listPlan.x1, &f.listPlan.cursorX, &f.listPlan.nameX, &f.listPlan.countRight,
                         &f.listPlan.clearRight, &f.listPlan.letterX, &f.listPlan.labelRight})
            *x += ox;
        f.listPlan.y0 += oy;
        f.listPlan.y1 += oy;
    }
    return f.resolved ? nullptr : &f;
}

// Joins this frame's D glyphs into numbers: each next glyph on the previous one's line, drawn in its
// colour, starting within -0.5..1 of its height from its end (spriteMenuDrawNumber/DrawTime abut the
// glyphs and advance a space by one glyph width; one call draws them all with one sprite, so a part
// in another colour beside it, a save row's playthrough number after its time, is a number of its
// own). The leftmost glyph's cell takes the number and the run's rect and is spelt '\x02', the others
// are suppressed; a run with an unnamed glyph keeps its art.
inline void findNumbers(Frame& f) {
    std::vector<int> gl;
    for (size_t i = 0; i < f.cells.size(); ++i)
        if (f.cells[i].glyphCell)
            gl.push_back(static_cast<int>(i));
    std::stable_sort(gl.begin(), gl.end(), [&](int a, int b) {
        return f.cells[static_cast<size_t>(a)].x0 < f.cells[static_cast<size_t>(b)].x0;
    });
    std::vector<bool> inRun(f.cells.size(), false);
    for (int start : gl) {
        if (inRun[static_cast<size_t>(start)])
            continue;
        std::vector<int> run{start};
        inRun[static_cast<size_t>(start)] = true;
        for (;;) {
            const Cell& a = f.cells[static_cast<size_t>(run.back())];
            const float h = a.y1 - a.y0, cy = (a.y0 + a.y1) * 0.5f;
            int best = -1;
            float bestGap = 0;
            for (int i : gl) {
                const Cell& b = f.cells[static_cast<size_t>(i)];
                const float gap = b.x0 - a.x1;
                if (!inRun[static_cast<size_t>(i)] && b.drawColour == a.drawColour &&
                    std::fabs((b.y0 + b.y1) * 0.5f - cy) < 0.25f * h && gap >= -0.5f * h && gap <= h &&
                    (best < 0 || gap < bestGap)) {
                    best = i;
                    bestGap = gap;
                }
            }
            if (best < 0)
                break;
            run.push_back(best);
            inRun[static_cast<size_t>(best)] = true;
        }
        std::string text;
        bool named = true;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        bool digit = false;
        for (size_t k = 0; k < run.size(); ++k) {
            const Cell& c = f.cells[static_cast<size_t>(run[k])];
            named = named && c.glyph != 0;
            if (k > 0) {
                const Cell& a = f.cells[static_cast<size_t>(run[k - 1])];
                if (c.x0 - a.x1 >= 0.5f * std::min(a.x1 - a.x0, c.x1 - c.x0))
                    text += ' ';
            }
            text += c.glyph;
            x0 = std::min(x0, c.x0);
            y0 = std::min(y0, c.y0);
            x1 = std::max(x1, c.x1);
            y1 = std::max(y1, c.y1);
            digit = digit || (c.glyph >= '0' && c.glyph <= '9');
        }
        for (int i : run)
            f.cells[static_cast<size_t>(i)].state = named ? kTextCellSuppressed : kTextCellOwnString;
        if (!named || !digit)
            continue;
        Cell& l = f.cells[static_cast<size_t>(start)];
        l.state = kTextCellNumber;
        l.number = text;
        l.spelt = "\x02";
        l.ux0 = l.x0 + l.inkL * (l.x1 - l.x0) / static_cast<float>(l.w);
        l.uy0 = y0;
        const Cell& last = f.cells[static_cast<size_t>(run.back())];
        l.ux1 = last.x0 + last.inkR * (last.x1 - last.x0) / static_cast<float>(last.w);
        l.uy1 = y1;
        l.x0 = x0;
        l.y0 = y0;
        l.x1 = x1;
        l.y1 = y1;
        if (probeOn()) {
            static std::unordered_set<std::string> s_logged;
            if (s_logged.size() < 4096 && s_logged.insert(text + std::to_string(static_cast<int>(x0))).second)
                SDL_Log("[text-menu-probe] number \"%s\" at=(%.1f,%.1f)-(%.1f,%.1f) %zu glyph(s) colour=%08X",
                        text.c_str(), x0, y0, x1, y1, run.size(), l.drawColour);
        }
    }
}

// May b follow a in reading order: on a's line to its right, or, when no cell continues a's line,
// starting the next line left of a's end.
inline bool follows(const std::vector<Cell>& cells, const Cell& a, const Cell& b) {
    const float h = a.y1 - a.y0, cyA = (a.y0 + a.y1) * 0.5f, cyB = (b.y0 + b.y1) * 0.5f;
    auto sameLine = [&](const Cell& c) { return std::fabs((c.y0 + c.y1) * 0.5f - cyA) < 0.5f * h; };
    if (sameLine(b))
        return b.x0 >= a.x0 + 0.5f * (a.x1 - a.x0) && b.x0 - a.x1 < 3.0f * h;
    // A number and its words share a row: in a list the row above's play time would chain on to the
    // next row's count word.
    if (a.state == kTextCellNumber || b.state == kTextCellNumber)
        return false;
    if (!(cyB - cyA >= 0.5f * h && cyB - cyA <= 2.5f * h && b.x0 <= a.x1))
        return false;
    return std::none_of(cells.begin(), cells.end(), [&](const Cell& c) {
        return !c.spelt.empty() && sameLine(c) && c.x0 >= a.x1 - 0.5f * h && c.x0 - a.x1 < 1.5f * h;
    });
}

// Extends chain with cells from cand (the first one fixed to `first`) until target is spelt.
inline bool spellFrom(const std::vector<Cell>& cells, const std::vector<int>& cand, int first,
                      const std::string& target, size_t pos, std::vector<int>& chain, std::vector<bool>& used,
                      char& slot) {
    if (pos == target.size())
        return true;
    for (int i : cand) {
        if (used[static_cast<size_t>(i)] || (chain.empty() && i != first))
            continue;
        const Cell& c = cells[static_cast<size_t>(i)];
        if (!chain.empty() && !follows(cells, cells[static_cast<size_t>(chain.back())], c))
            continue;
        const std::string& sp = c.spelt;
        char digit = 0;
        bool ok = false;
        if (target[pos] == '\x01') {
            ok = sp.size() == 1 && (sp[0] == '1' || sp[0] == '2');
            digit = ok ? sp[0] : 0;
        } else {
            ok = !sp.empty() && target.compare(pos, sp.size(), sp) == 0;
        }
        if (!ok)
            continue;
        used[static_cast<size_t>(i)] = true;
        chain.push_back(i);
        const char before = slot;
        if (digit)
            slot = digit;
        if (spellFrom(cells, cand, first, target, pos + (digit ? 1 : sp.size()), chain, used, slot))
            return true;
        slot = before;
        chain.pop_back();
        used[static_cast<size_t>(i)] = false;
    }
    return false;
}

// A resolved leader l (f.cells[li]) of group `id` that is a button legend (L record "{TOKEN} words")
// draws its words, and takes the button picture drawn on its row just left of it (gap -0.5..1.5
// rows: the art's "=" may sit between) to move beside them.
inline void findLegend(Frame& f, size_t li, const std::string& id) {
    const auto it = f.pack->legends.find(id);
    Cell& l = f.cells[li];
    const size_t at = it == f.pack->legends.end() ? std::string::npos : it->second.find("} ");
    if (at == std::string::npos || it->second[0] != '{')
        return;
    l.picture = it->second.substr(1, at - 1);
    l.legend = it->second.substr(at + 2);
    l.legendX0 = l.ux0;
    const float h = l.uy1 - l.uy0, cy = (l.uy0 + l.uy1) * 0.5f;
    int best = -1;
    float bestGap = 0;
    for (size_t i = 0; i < f.icons.size(); ++i) {
        const Cell& ic = f.icons[i];
        const float gap = l.ux0 - ic.x1;
        if (ic.link >= 0 || std::fabs((ic.y0 + ic.y1) * 0.5f - cy) >= 0.5f * h || gap < -0.5f * h || gap > 1.5f * h)
            continue;
        if (best < 0 || gap < bestGap) {
            best = static_cast<int>(i);
            bestGap = gap;
        }
    }
    if (best >= 0) {
        f.icons[static_cast<size_t>(best)].link = static_cast<int>(li);
        l.link = best;
        l.legendX0 = f.icons[static_cast<size_t>(best)].x0;
    }
}

inline void resolveSave(Frame& f, std::vector<bool>& taken);

// Finds the save messages (pc_save_ui), then the groups spelt by this frame's cells, the longest English
// first, each taking its cells; a member cell inside or beside a found group's rect (punctuation, an
// alternative crop) is suppressed with it.
inline void resolve(Frame& f) {
    f.resolved = true;
    if (!f.pack)
        return;
    findNumbers(f);
    const std::vector<GroupInfo>& groups = groupInfo(*f.pack);
    std::vector<size_t> order(groups.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return groups[a].target.size() > groups[b].target.size(); });
    std::vector<bool> taken(f.cells.size(), false);
    for (size_t i = 0; i < f.cells.size(); ++i)
        taken[i] = (f.cells[i].glyphCell && f.cells[i].state != kTextCellNumber) || f.cells[i].plainArt;
    if (saveUiOn())
        resolveSave(f, taken);
    for (size_t gi : order) {
        const GroupInfo& g = groups[gi];
        const bool hasNumber = g.target.find('\x02') != std::string::npos;
        std::vector<int> cand;
        for (size_t i = 0; i < f.cells.size(); ++i)
            if (!taken[i] && (g.members.count(f.cells[i].key) || (hasNumber && f.cells[i].state == kTextCellNumber)))
                cand.push_back(static_cast<int>(i));
        if (cand.empty())
            continue;
        std::sort(cand.begin(), cand.end(), [&](int a, int b) {
            const Cell &ca = f.cells[static_cast<size_t>(a)], &cb = f.cells[static_cast<size_t>(b)];
            return ca.y0 != cb.y0 ? ca.y0 < cb.y0 : ca.x0 < cb.x0;
        });
        for (int start : cand) {
            if (taken[static_cast<size_t>(start)])
                continue;
            std::vector<int> chain;
            char slot = 0;
            std::vector<bool> used = taken;
            if (!spellFrom(f.cells, cand, start, g.target, 0, chain, used, slot))
                continue;
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, hMax = 0, ink0 = 1e9f, ink1 = -1e9f;
            int leader = chain.front();
            std::string number;
            for (int i : chain) {
                const Cell& c = f.cells[static_cast<size_t>(i)];
                if (c.state == kTextCellNumber)
                    number = c.number;
                ink0 = std::min(ink0, c.state == kTextCellNumber ? c.ux0
                                      : c.w > 0 ? c.x0 + c.inkL * (c.x1 - c.x0) / static_cast<float>(c.w)
                                                : c.x0);
                ink1 = std::max(ink1, c.state == kTextCellNumber ? c.ux1
                                      : c.w > 0 && c.inkR > 0 ? c.x0 + c.inkR * (c.x1 - c.x0) / static_cast<float>(c.w)
                                                              : c.x1);
                x0 = std::min(x0, c.x0);
                y0 = std::min(y0, c.y0);
                x1 = std::max(x1, c.x1);
                y1 = std::max(y1, c.y1);
                hMax = std::max(hMax, c.y1 - c.y0);
                leader = std::min(leader, i);
            }
            std::vector<int> all = chain;
            for (int i : cand) {
                const Cell& c = f.cells[static_cast<size_t>(i)];
                // A number beside the group (the file list's play time) is not one of its cells.
                if (!used[static_cast<size_t>(i)] && g.members.count(c.key) && c.x1 > x0 - hMax && c.x0 < x1 + hMax &&
                    c.y1 > y0 + 0.25f * hMax && c.y0 < y1 - 0.25f * hMax)
                    all.push_back(i);
            }
            if (g.twin) {
                bool mark = false;
                for (size_t k = chain.size(); k < all.size(); ++k) {
                    const auto t = f.pack->cellEn.find(f.cells[static_cast<size_t>(all[k])].key);
                    mark = mark || (t != f.pack->cellEn.end() && t->second.find('?') != std::string::npos);
                }
                if (mark != g.question)
                    continue;
            }
            for (int i : all) {
                taken[static_cast<size_t>(i)] = true;
                f.cells[static_cast<size_t>(i)].state = kTextCellSuppressed;
            }
            Cell& l = f.cells[static_cast<size_t>(leader)];
            l.state = kTextCellGroup;
            l.group = static_cast<int>(gi);
            l.slot = slot;
            l.number = number;
            l.lineH = l.glyphCell ? hMax : l.y1 - l.y0;
            l.ux0 = x0;
            l.uy0 = y0;
            l.ux1 = x1;
            l.uy1 = y1;
            l.jaInk0 = ink0 < x1 ? ink0 : x0;
            l.jaInk1 = ink1 > l.jaInk0 ? ink1 : x1;
            findLegend(f, static_cast<size_t>(leader), g.g->id);
        }
    }
    for (Cell& c : f.cells)
        if (c.state < 0)
            c.state = kTextCellOwnString;
    if (probeOn()) {
        static std::unordered_set<std::string> s_logged;
        for (const Cell& c : f.cells) {
            const std::string what = c.state == kTextCellGroup && c.group >= 0
                                         ? "group " + groups[static_cast<size_t>(c.group)].g->id
                                     : c.state == kTextCellGroup                    ? std::string()
                                     : c.state == kTextCellOwnString && !c.plainArt ? std::string("art")
                                                                                    : std::string();
            if (!what.empty() && s_logged.size() < 4096 && s_logged.insert(c.key + what).second)
                SDL_Log("[text-menu-probe] %s over %s: %s at=(%.1f,%.1f) %s", f.pack->lang.c_str(), gameLanguage(),
                        c.key.c_str(), c.x0, c.y0, what.c_str());
        }
    }
}

// Finds the booted language's save messages (pc_save_ui) drawn whole this frame, the most cells first, each layout's cells
// in reading order: the next cell of a row on the previous one's line to its right, a row's first cell
// on the nearest line below starting 0.5..2.5 rows down; the slot digit is any narrow cell next on the
// line, or none. The first cell leads (state 2, save) over the cells' rect, the others draw nothing.
inline void resolveSave(Frame& f, std::vector<bool>& taken) {
    const std::vector<TextPackSaveMessage>& msgs = f.pack->saveMessages;
    std::vector<size_t> order(msgs.size());
    std::vector<size_t> size(msgs.size(), 0);
    for (size_t i = 0; i < msgs.size(); ++i) {
        order[i] = i;
        for (const auto& row : msgs[i].rows)
            size[i] += row.size();
    }
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return size[a] > size[b]; });
    const std::string boot = std::string(gameLanguage()) + ":";
    auto keyOf = [](const TextPackCell& c) { return textMenuKey(c.hash, c.u, c.v, c.w, c.h); };
    auto cy = [](const Cell& c) { return (c.y0 + c.y1) * 0.5f; };
    for (size_t mi : order) {
        const TextPackSaveMessage& m = msgs[mi];
        if (m.id.compare(0, boot.size(), boot) != 0)
            continue;
        const std::string first = keyOf(m.rows[0][0]);
        for (size_t s = 0; s < f.cells.size(); ++s) {
            if (taken[s] || f.cells[s].key != first)
                continue;
            std::vector<int> chain{static_cast<int>(s)};
            auto inChain = [&](size_t i) {
                return std::find(chain.begin(), chain.end(), static_cast<int>(i)) != chain.end();
            };
            size_t rowStart = s;
            bool ok = true;
            for (size_t r = 0; ok && r < m.rows.size(); ++r) {
                for (size_t k = (r == 0 ? 1 : 0); ok && k < m.rows[r].size(); ++k) {
                    const TextPackCell& want = m.rows[r][k];
                    const Cell& a = f.cells[static_cast<size_t>(chain.back())];
                    const float h = a.y1 - a.y0;
                    int best = -1;
                    float bestD = 0;
                    if (k == 0) {
                        const Cell& anchor = f.cells[rowStart];
                        const std::string key = keyOf(want);
                        for (size_t i = 0; i < f.cells.size(); ++i) {
                            const Cell& b = f.cells[i];
                            const float dy = cy(b) - cy(anchor);
                            if (taken[i] || inChain(i) || b.key != key || dy < 0.5f * h || dy > 2.5f * h)
                                continue;
                            const float d = dy * 1000.0f + b.x0;
                            if (best < 0 || d < bestD) {
                                best = static_cast<int>(i);
                                bestD = d;
                            }
                        }
                        if (best >= 0)
                            rowStart = static_cast<size_t>(best);
                    } else {
                        const bool slot = want.w == 0;
                        const std::string key = slot ? std::string() : keyOf(want);
                        const std::string after =
                            slot && k + 1 < m.rows[r].size() ? keyOf(m.rows[r][k + 1]) : std::string();
                        for (size_t i = 0; i < f.cells.size(); ++i) {
                            const Cell& b = f.cells[i];
                            const float gap = b.x0 - a.x1;
                            if (taken[i] || inChain(i) || std::fabs(cy(b) - cy(a)) >= 0.5f * h ||
                                b.x0 < a.x0 + 0.5f * (a.x1 - a.x0) || gap > 2.0f * h)
                                continue;
                            if (slot ? (b.glyphCell || b.key == after || b.x1 - b.x0 > 1.5f * h) : b.key != key)
                                continue;
                            if (best < 0 || gap < bestD) {
                                best = static_cast<int>(i);
                                bestD = gap;
                            }
                        }
                        if (best < 0 && slot)
                            continue;
                    }
                    if (best < 0)
                        ok = false;
                    else
                        chain.push_back(best);
                }
            }
            if (!ok)
                continue;
            Cell& l = f.cells[s];
            l.ux0 = l.x0;
            l.uy0 = l.y0;
            l.ux1 = l.x1;
            l.uy1 = l.y1;
            for (int i : chain) {
                Cell& c = f.cells[static_cast<size_t>(i)];
                l.ux0 = std::min(l.ux0, c.x0);
                l.uy0 = std::min(l.uy0, c.y0);
                l.ux1 = std::max(l.ux1, c.x1);
                l.uy1 = std::max(l.uy1, c.y1);
                c.state = kTextCellSuppressed;
                taken[static_cast<size_t>(i)] = true;
            }
            l.state = kTextCellGroup;
            l.save = static_cast<int>(mi);
            l.lineH = l.y1 - l.y0;
            l.jaInk0 = l.ux0;
            l.jaInk1 = l.ux1;
            if (probeOn()) {
                static std::unordered_set<std::string> s_logged;
                if (s_logged.size() < 4096 && s_logged.insert(m.id + std::to_string(static_cast<int>(l.ux0))).second)
                    SDL_Log("[text-menu-probe] save %s at=(%.1f,%.1f)-(%.1f,%.1f) %zu cell(s)", m.id.c_str(), l.ux0,
                            l.uy0, l.ux1, l.uy1, chain.size());
            }
        }
    }
}

// A line whose art's letters are centred on the display (x 0, display units, within this) is taken as
// centred: the game centres its popups' questions on the screen.
constexpr float kScreenCentreTol = 8.0f;

// How a piece is drawn: str in the box rx0..rx1 x ry0..ry1 (boxW x boxH box units, lineH the
// line height and nominal the font line, both box units).
struct PieceDraw {
    std::string str;
    uint32_t col = 0xFFFFFF;
    float rx0, ry0, rx1, ry1, boxW, boxH, lineH, nominal;
    bool left = true;
};

// A cell's own string or a number (state 3) as drawn on its own, a Row: the string from where the cell's ink starts, a
// number centred over its glyphs' ink (on a group's row it takes that group's size, numberBesideGroup).
inline PieceDraw pieceDraw(const Cell& c, const std::string& lang) {
    PieceDraw d;
    const float rowLine = textFontLine(textRoleLine(TextRole::Row), lang);
    if (c.state == kTextCellNumber) {
        d.str = c.number;
        d.col = inkOf(c.tex, c.u, c.v, c.w, c.h);
        d.rx0 = c.ux0;
        d.ry0 = c.uy0;
        d.rx1 = c.ux1;
        d.ry1 = c.uy1;
        d.lineH = d.ry1 - d.ry0;
        d.boxW = d.rx1 - d.rx0;
        d.boxH = d.lineH;
        d.nominal = rowLine * (c.y1 - c.y0) / static_cast<float>(c.h);
        d.left = false;
        return d;
    }
    const float cellW = static_cast<float>(c.w), cellH = static_cast<float>(c.h);
    d.str = c.text;
    d.col = c.ink;
    d.rx0 = c.x0;
    d.ry0 = c.y0;
    d.rx1 = c.x1;
    d.ry1 = c.y1;
    d.boxW = cellW;
    d.boxH = cellH;
    d.lineH = cellH;
    d.nominal = rowLine;
    if (c.inkL > 0 && c.inkL < cellW) {
        d.rx0 += c.inkL * (c.x1 - c.x0) / cellW;
        d.boxW -= c.inkL;
    }
    return d;
}

// A host string drawn in place of a group's own, by the group's id without its boot ("gameover.retry"); an empty
// string: the group's own.
inline std::string (*&groupTextOverride())(const std::string& id) {
    static std::string (*fn)(const std::string&) = nullptr;
    return fn;
}

// A group a host mode lays out as an item of a right-edge list though it stands alone (Boss Rush's elapsed time, the
// remaining-time row under it hidden), so that it ends where its art does and its number follows it; by the group's id
// without its boot. nullptr: none.
// Name invented: not in the binary
inline bool (*&groupRightLabel())(const std::string& id) {
    static bool (*fn)(const std::string&) = nullptr;
    return fn;
}

// The string a group's leader draws, its {SLOT} and number filled in; false: the art draws.
inline bool groupText(const Frame& f, const Cell& c, std::string& out) {
    const GroupInfo& g = groupInfo(*f.pack)[static_cast<size_t>(c.group)];
    out = g.ja;
    if (groupTextOverride() != nullptr) {
        const size_t colon = g.g->id.find(':');
        std::string host = groupTextOverride()(colon == std::string::npos ? g.g->id : g.g->id.substr(colon + 1));
        if (!host.empty())
            out = std::move(host);
    }
    const size_t at = out.find("{SLOT}");
    if (at != std::string::npos) {
        if (!c.slot)
            return false;
        out.replace(at, 6, std::string(1, c.slot));
    }
    for (const char* tok : kNumberTokens) {
        const size_t n = out.find(tok);
        if (n == std::string::npos)
            continue;
        if (c.number.empty())
            return false;
        out.replace(n, std::strlen(tok), c.number);
    }
    return true;
}

// groupText before the draw: the string group `id` (without its boot) draws in the booted language, its number
// `number`; false when the pack has no such group.
// Name invented: not in the binary
inline bool groupTextById(const std::string& id, const std::string& number, std::string& out) {
    const TextPack* const p = textPack(textLanguage(gameLanguage()));
    if (!p)
        return false;
    for (const GroupInfo& g : groupInfo(*p)) {
        const size_t colon = g.g->id.find(':');
        if ((colon == std::string::npos ? g.g->id : g.g->id.substr(colon + 1)) != id)
            continue;
        out = g.ja;
        if (groupTextOverride() != nullptr) {
            std::string host = groupTextOverride()(id);
            if (!host.empty())
                out = std::move(host);
        }
        for (const char* tok : kNumberTokens)
            for (size_t n = out.find(tok); n != std::string::npos; n = out.find(tok, n + number.size()))
                out.replace(n, std::strlen(tok), number);
        return out.find('{') == std::string::npos;
    }
    return false;
}

// Does a leader's group span more than one art row?
inline bool spansRows(const Cell& c) {
    return c.uy1 - c.uy0 > 1.5f * c.lineH;
}

// A string with the line breaks of its own language's art, for an art with one row, so that it does not grow into what
// is below it; as written when one line from where it starts would leave the safe area.
inline std::string joinLines(const std::string& s, const std::string& lang, float nominal, float k, float start) {
    if (s.find('\n') == std::string::npos)
        return s;
    std::string one = s;
    const char* const with = lang == "ja" ? "" : " ";
    for (size_t at = one.find('\n'); at != std::string::npos; at = one.find('\n', at))
        one.replace(at, 1, with);
    return textStringWidth(one, lang, nominal, true) * k <= kMenuSafeRight - start ? one : s;
}

// A leader's line height, the sprite's own scale kept. The shared pack's letters are the art's (K), not a role's.
inline float leaderLine(const Frame& f, const Cell& c, TextRole role) {
    const float scale = (c.y1 - c.y0) / static_cast<float>(c.h);
    const TextPack& p = *f.pack;
    if (p.lang == kShared) {
        const auto k = p.capLine.find(static_cast<uint32_t>(std::strtoul(c.key.c_str() + 2, nullptr, 16)));
        const float r = textLineCapRatio(p.menuFont.empty() ? p.font : p.menuFont);
        return k != p.capLine.end() && r > 0 ? k->second.first * scale * r : c.lineH;
    }
    return textFontLine(textRoleLine(role), p.lang) * scale;
}

// Group leaders drawn centred on their art's letters: one in no list, its letters centred on the display,
// whose left edge no line 0.5..2.5 rows above or below it shares.
inline void centreJa(Frame& f) {
    auto inkLeft = [](const Cell& c) {
        return c.state == kTextCellGroup ? c.jaInk0
               : c.w > 0                 ? c.x0 + c.inkL * (c.x1 - c.x0) / static_cast<float>(c.w)
                                         : c.x0;
    };
    for (Cell& c : f.cells) {
        if (c.state != kTextCellGroup || c.group < 0 || !c.legend.empty() || c.jaListed ||
            std::fabs((c.jaInk0 + c.jaInk1) * 0.5f) > kScreenCentreTol)
            continue;
        const float h = c.lineH, cy = (c.uy0 + c.uy1) * 0.5f;
        bool sameLeft = false;
        for (const Cell& o : f.cells) {
            if (&o == &c || o.plainArt || (o.state != kTextCellOwnString && o.state != kTextCellGroup))
                continue;
            const float oy0 = o.state == kTextCellGroup ? o.uy0 : o.y0, oy1 = o.state == kTextCellGroup ? o.uy1 : o.y1;
            const float ox0 = o.state == kTextCellGroup ? o.ux0 : o.x0, ox1 = o.state == kTextCellGroup ? o.ux1 : o.x1;
            const float dy = std::fabs((oy0 + oy1) * 0.5f - cy);
            if (dy >= 0.5f * h && dy <= 2.5f * h && ox1 > c.ux0 && ox0 < c.ux1 &&
                std::fabs(inkLeft(o) - c.jaInk0) <= 1.5f)
                sameLeft = true;
        }
        c.jaCentred = !sameLeft;
    }
}

// Display units between a right-aligned label's letters and the number after it (numberBesideGroup).
constexpr float kNumberAfterLabel = 3.0f;

// The group just left of number c on its row (a group of one line, sized), nullptr for none.
inline const Cell* groupBeforeNumber(const Frame& f, const Cell& c) {
    const float h = c.uy1 - c.uy0, cyN = (c.uy0 + c.uy1) * 0.5f;
    const Cell* best = nullptr;
    float bestGap = 0;
    for (const Cell& o : f.cells) {
        if (o.state != kTextCellGroup || o.group < 0 || !(o.jaNominal > 0))
            continue;
        const float oh = o.uy1 - o.uy0, gap = c.x0 - o.ux1;
        if (std::fabs((o.uy0 + o.uy1) * 0.5f - cyN) > 0.5f * std::max(h, oh) || gap < -0.5f * h || gap > 2.0f * oh)
            continue;
        if (!best || gap < bestGap) {
            best = &o;
            bestGap = gap;
        }
    }
    return best;
}

// The Time Attack clock (a right-aligned list, a number after each label): the font's digits run narrower than the
// game's, so each list's rows move right together until the widest number ends where the game drew its last digit
// cell (the number's x1). Its width is taken with every digit a 0, so the rows do not move as the numbers change.
inline void lineUpNumbersAfterLabels(Frame& f, const std::string& lang, float sx, float sy) {
    std::vector<std::pair<const Cell*, const Cell*>> rows;  // label, number
    for (const Cell& n : f.cells)
        if (n.state == kTextCellNumber && !n.number.empty())
            if (const Cell* l = groupBeforeNumber(f, n); l && l->jaRightList)
                rows.emplace_back(l, &n);
    std::vector<bool> done(rows.size(), false);
    for (size_t i = 0; i < rows.size(); ++i) {
        if (done[i])
            continue;
        const float right = rows[i].first->jaInk1;
        float end = right;
        for (const Cell& o : f.cells)
            if (o.jaRightList && std::fabs(o.jaInk1 - right) <= 1.5f)
                end = std::max(end, o.jaInk1);
        float move = 1e9f, digitsEnd = 0;
        for (size_t k = i; k < rows.size(); ++k) {
            if (std::fabs(rows[k].first->jaInk1 - right) > 1.5f)
                continue;
            done[k] = true;
            std::string shape = rows[k].second->number;
            for (char& ch : shape)
                if (ch >= '0' && ch <= '9')
                    ch = '0';
            const float w = textStringWidth(shape, lang, rows[k].first->jaNominal, true) * sy / sx;
            if (rows[k].second->x1 - (end + kNumberAfterLabel + w) < move) {
                move = rows[k].second->x1 - (end + kNumberAfterLabel + w);
                digitsEnd = rows[k].second->x1;
            }
        }
        if (!(std::fabs(move) < 1e8f))
            continue;
        if (probeOn()) {
            char b[192];
            std::snprintf(b, sizeof(b), "[text-menu-probe] line-up: labels ending at %.1f moved %+.2f, digits end %.1f",
                          right, move, digitsEnd);
            static std::unordered_set<std::string> s_logged;
            if (s_logged.size() < 256 && s_logged.insert(b).second)
                SDL_Log("%s", b);
        }
        for (Cell& o : f.cells) {
            if (!o.jaRightList || std::fabs(o.jaInk1 - right) > 1.5f)
                continue;
            o.jaInk1 += move;
            o.jaPen += move;
            o.jaRight += move;
        }
    }
}

// The line height of each leader: its role. Single-row groups are then held to the fit rule: a stacked list's items, a
// lone string, and everything of one role on one row come out at one size, the smallest any of them needs.
inline void sizeGroups(Frame& f, float sx, float sy) {
    if (!f.pack)
        return;
    const std::vector<GroupInfo>& groups = groupInfo(*f.pack);
    const std::string& lang = f.pack->lang;
    std::vector<size_t> unit;
    std::vector<StackBox> boxes;
    std::vector<std::string> str;
    std::vector<TextRole> role;
    for (size_t i = 0; i < f.cells.size(); ++i) {
        Cell& c = f.cells[i];
        if (c.state != kTextCellGroup)
            continue;
        if (c.group < 0) {
            c.jaNominal = leaderLine(f, c, TextRole::Body);
            continue;
        }
        const TextRole rl = groups[static_cast<size_t>(c.group)].role;
        c.jaNominal = leaderLine(f, c, rl);
        std::string text;
        if (spansRows(c) || !c.legend.empty() || !groupText(f, c, text))
            continue;
        text = joinLines(text, lang, c.jaNominal, sy / sx, c.jaInk0);
        if (text.find('\n') != std::string::npos)
            continue;
        unit.push_back(i);
        boxes.push_back({c.ux0, c.ux1, c.uy0, c.uy1});
        str.push_back(text);
        role.push_back(rl);
    }
    const std::vector<int> stack = stackLists(boxes);
    for (size_t k = 0; k < unit.size(); ++k)
        f.cells[unit[k]].jaListed = stack[k] >= 0;
    centreJa(f);

    struct List {
        std::vector<size_t> mem;  // indices into unit
        std::vector<StackItem> items;
        std::vector<std::string> keys;
        float shared = 0;
        int merged = 0;
        bool stacked = false;
        bool right = false;  // stacked at its right edge only: each item ends where its art's letters end
    };
    std::vector<List> lists;
    std::unordered_map<int, size_t> byStack;
    for (size_t k = 0; k < unit.size(); ++k) {
        const Cell& c = f.cells[unit[k]];
        const float w = textStringWidth(str[k], lang, c.jaNominal, true) * sy / sx;
        if (w <= 0)
            continue;
        size_t at = lists.size();
        if (stack[k] >= 0) {
            const auto it = byStack.find(stack[k]);
            if (it != byStack.end())
                at = it->second;
            else
                byStack[stack[k]] = at;
        }
        if (at == lists.size())
            lists.emplace_back();
        List& l = lists[at];
        l.stacked = stack[k] >= 0;
        const float pen = l.stacked ? c.jaInk0 - 0.15f * c.lineH + 1 / sx : c.jaInk0;
        l.mem.push_back(k);
        l.items.push_back({c.uy0, c.uy1, pen, w, c.jaNominal, c.ux1});
        if (l.stacked)
            l.items.back().x0 = c.ux0;
        l.keys.push_back(listItemKey(lang, str[k], c.ux0, c.uy0, c.ux1, c.uy1));
    }
    for (size_t n = 0; n < lists.size(); ++n) {
        List& l = lists[n];
        l.merged = static_cast<int>(n);
        const Cell& first = f.cells[unit[l.mem[0]]];
        if (first.jaCentred) {
            // A centred string may take the display's width either side of its centre.
            const float mid = (first.jaInk0 + first.jaInk1) * 0.5f;
            const float avail = 2.0f * (kMenuSafeRight - std::fabs(mid));
            StackItem& a = l.items[0];
            a.scale = a.total > avail ? avail / a.total : 1.0f;
            l.shared = a.natural * a.scale;
            continue;
        }
        std::vector<StackBox> others;
        for (size_t i = 0; i < f.cells.size(); ++i) {
            const Cell& c = f.cells[i];
            const bool member = std::any_of(l.mem.begin(), l.mem.end(), [&](size_t j) { return unit[j] == i; });
            if (member || c.plainArt)
                continue;
            if (c.state == kTextCellOwnString || c.state == kTextCellNumber)
                others.push_back({c.x0, c.x1, c.y0, c.y1});
            else if (c.state == kTextCellGroup)
                others.push_back({c.ux0, c.ux1, c.uy0, c.uy1});
        }
        l.right = l.stacked && l.items.size() > 1;
        bool oneLeft = true;
        for (const StackItem& a : l.items) {
            oneLeft = oneLeft && std::fabs(a.x0 - l.items[0].x0) <= 1.5f;
            l.right = l.right && std::fabs(a.x1 - l.items[0].x1) <= 1.5f;
        }
        std::string id;
        if (first.group >= 0) {
            const std::string& groupId = groups[static_cast<size_t>(first.group)].g->id;
            const size_t colon = groupId.find(':');
            id = colon == std::string::npos ? groupId : groupId.substr(colon + 1);
        }
        // The file list's defeated count ends every row at one x (a 1 and a 12 end together): a page whose counts all
        // have one digit starts every row at one x too, and is still that right-aligned list, its time just after it.
        l.right = l.right && (!oneLeft || id == "file.defeated");
        if (!l.right && l.items.size() == 1 && groupRightLabel() != nullptr)
            l.right = groupRightLabel()(id);
        if (l.right) {
            // The mirror of shareSize: each item may run left to half a row after the text before it on its row, or to
            // the safe area's edge, and always to its own art's start.
            float shared = 1e9f;
            for (size_t k = 0; k < l.items.size(); ++k) {
                StackItem& a = l.items[k];
                const Cell& c = f.cells[unit[l.mem[k]]];
                const float h = a.y1 - a.y0;
                float bound = -kMenuSafeRight;
                for (const StackBox& o : others)
                    if (std::min(o.y1, a.y1) - std::max(o.y0, a.y0) >= 0.5f * h && o.x1 < c.jaInk1 - 0.5f * h)
                        bound = std::max(bound, o.x1 + 0.5f * h);
                a.avail = c.jaInk1 - std::min(bound, c.jaInk0);
                shared = std::min(shared,
                                  a.natural * (a.total > 0 && a.avail > 0 ? std::min(1.0f, a.avail / a.total) : 1.0f));
            }
            for (StackItem& a : l.items)
                a.scale = a.natural > 0 ? shared / a.natural : 1.0f;
        } else {
            shareSize(l.items, others);
        }
        l.shared = l.items[0].natural * l.items[0].scale;
    }
    // Lists of one role with a row in common are one list: a file row's place, count and time.
    for (size_t a = 0; a < lists.size(); ++a)
        for (size_t b = a + 1; b < lists.size(); ++b) {
            if (role[lists[a].mem[0]] != role[lists[b].mem[0]])
                continue;
            for (const StackItem& p : lists[a].items)
                for (const StackItem& q : lists[b].items)
                    if (std::min(p.y1, q.y1) - std::max(p.y0, q.y0) >= 0.5f * std::min(p.y1 - p.y0, q.y1 - q.y0)) {
                        const int from = lists[b].merged, to = lists[a].merged;
                        for (List& l : lists)
                            if (l.merged == from)
                                l.merged = to;
                    }
        }
    auto lowest = [&](int m) {
        float low = 1e9f;
        for (const List& l : lists)
            if (l.merged == m)
                low = std::min(low, l.shared);
        return low;
    };
    auto apply = [&](List& l, float shared) {
        for (StackItem& a : l.items) {
            a.scale = a.natural > 0 ? shared / a.natural : 1.0f;
            if (a.total > 0)
                a.avail = std::min(a.avail, a.total * a.scale);
        }
    };
    for (List& l : lists) {
        apply(l, lowest(l.merged));
        if (l.stacked) {
            holdListSize(l.items, l.keys);
            l.shared = l.items[0].natural * l.items[0].scale;
        }
    }
    for (List& l : lists) {
        apply(l, lowest(l.merged));
        for (size_t n = 0; n < l.mem.size(); ++n) {
            Cell& c = f.cells[unit[l.mem[n]]];
            const StackItem& a = l.items[n];
            c.jaNominal = a.natural * a.scale;
            if (l.right) {
                // Drawn from its ink start: the pen is that start less the outline, as for a left-aligned item. The
                // cursor the game sets just left of the art moves with the letters' start.
                const float ink0 = c.jaInk1 - a.total * a.scale;
                c.jaPen = ink0 - 0.15f * c.lineH + 1 / sx;
                c.jaRight = c.jaInk1 + 0.15f * c.lineH;
                c.jaRightList = true;
                const float h = c.uy1 - c.uy0;
                for (Cell& o : f.cells)
                    if (o.plainArt && std::min(o.y1, c.uy1) - std::max(o.y0, c.uy0) >= 0.5f * h &&
                        c.ux0 - o.x1 >= -0.5f * h && c.ux0 - o.x1 <= 1.5f * h)
                        o.shiftX = ink0 - c.jaInk0;
            } else if (l.stacked) {
                c.jaPen = a.start;
                c.jaRight = a.start + a.avail + 0.15f * c.lineH;
            }
        }
    }
    lineUpNumbersAfterLabels(f, lang, sx, sy);
}

// A piece of a page whose pack gives its art's baseline (K): moved so that the font's baseline,
// its line centred in the box, lands on the art's.
inline void alignBaseline(PieceDraw& d, const Cell& c, const std::string& lang) {
    const TextPack* p = textPack(lang);
    if (!p || c.state == kTextCellNumber || c.key.size() < 10)
        return;
    const auto it = p->capLine.find(static_cast<uint32_t>(std::strtoul(c.key.c_str() + 2, nullptr, 16)));
    const float a = textAscentRatio(p->menuFont.empty() ? p->font : p->menuFont);
    if (it == p->capLine.end() || a <= 0 || d.boxH <= 0)
        return;
    const float ky = (d.ry1 - d.ry0) / d.boxH;
    const float want = it->second.second * (c.y1 - c.y0) / static_cast<float>(c.h) + c.y0 - d.ry0;
    const float have = ((d.boxH - d.nominal) * 0.5f + d.nominal * a) * ky;
    d.ry0 += want - have;
    d.ry1 += want - have;
}

// A number drawn in no group (the file list's play time) takes the size and line box of the group just left of it on
// its row.
inline void numberBesideGroup(const Frame& f, const Cell& c, PieceDraw& d) {
    const Cell* const best = groupBeforeNumber(f, c);
    if (!best)
        return;
    d.ry0 = best->uy0;
    d.ry1 = best->uy1;
    d.boxH = d.ry1 - d.ry0;
    d.lineH = best->lineH;
    d.nominal = best->jaNominal;
    if (!best->jaRightList)
        return;
    // Beside a right-aligned label (the Time Attack clock) it starts just after the label, not centred in the art's
    // wider digit run; the rows of the list share one start, so their slashes line up (lineUpNumbersAfterLabels moved
    // the labels so that the widest ends where the art's digits end).
    float end = best->jaInk1;
    for (const Cell& o : f.cells)
        if (o.jaRightList && std::fabs(o.jaInk1 - best->jaInk1) <= 1.5f)
            end = std::max(end, o.jaInk1);
    const float w = d.rx1 - d.rx0;
    d.rx0 = end + kNumberAfterLabel;
    d.rx1 = d.rx0 + w;
    d.left = true;
}

// The file list's clear number and Hard letter: the size and line of the row's defeated count, as its time has (the
// art draws both a smaller run). True when the row has that count to its left.
inline bool sizeLikeFileCount(const Frame& f, const Cell& c, PieceDraw& d) {
    static const std::string kCount = "file.defeated";
    const float h = d.ry1 - d.ry0, cy = (d.ry0 + d.ry1) * 0.5f;
    for (const Cell& o : f.cells) {
        if (o.state != kTextCellGroup || o.group < 0 || !(o.jaNominal > 0) || o.ux1 > d.rx0 ||
            std::fabs((o.uy0 + o.uy1) * 0.5f - cy) > 0.5f * std::max(h, o.uy1 - o.uy0))
            continue;
        const std::string& id = groupInfo(*f.pack)[static_cast<size_t>(o.group)].g->id;
        if (id.size() < kCount.size() || id.compare(id.size() - kCount.size(), kCount.size(), kCount) != 0)
            continue;
        if (c.state != kTextCellNumber)
            d.left = false;
        d.ry0 = o.uy0;
        d.ry1 = o.uy1;
        d.boxH = d.ry1 - d.ry0;
        d.lineH = o.lineH;
        d.nominal = o.jaNominal;
        return true;
    }
    return false;
}

// A cell of the frame's file list (FileListPlan) is the defeated count, a group ending in file.defeated.
// Name invented: not in the binary
inline bool fileListCount(const Frame& f, const Cell& c) {
    static const std::string kCount = "file.defeated";
    if (c.state != kTextCellGroup || c.group < 0 || !f.pack)
        return false;
    const std::string& id = groupInfo(*f.pack)[static_cast<size_t>(c.group)].g->id;
    return id.size() >= kCount.size() && id.compare(id.size() - kCount.size(), kCount.size(), kCount) == 0;
}

// A piece centred at (cx, cy), h tall, is in the window of the frame's file list on one of its rows: a row has a
// defeated count.
// Name invented: not in the binary
inline bool fileListRow(const Frame& f, float cx, float cy, float h) {
    const FileListPlan& p = f.listPlan;
    if (p.list == 0 || !f.pack || cx < p.x0 || cx > p.x1 || cy < p.y0 || cy > p.y1)
        return false;
    return std::any_of(f.cells.begin(), f.cells.end(), [&](const Cell& o) {
        return fileListCount(f, o) && std::fabs((o.uy0 + o.uy1) * 0.5f - cy) <= 0.5f * std::max(h, o.uy1 - o.uy0);
    });
}

// The file list's columns with pc_save_ui (the frame's FileListPlan), at the rows' line: a row's place from nameX, its
// defeated count ending at countRight and its time just after it, its clear number ending at clearRight, its Hard
// letter from letterX. False when the piece is not on a row of the list.
// Name invented: not in the binary
inline bool fileListPiece(const Frame& f, const Cell& c, PieceDraw& d, const std::string& lang, float sx, float sy) {
    const FileListPlan& p = f.listPlan;
    if (c.plainArt || !fileListRow(f, (d.rx0 + d.rx1) * 0.5f, (d.ry0 + d.ry1) * 0.5f, d.ry1 - d.ry0))
        return false;
    const float w = textStringWidth(d.str, lang, p.nominal, true) * sy / sx;
    if (w <= 0)
        return false;
    float x0 = p.letterX;
    if (fileListCount(f, c))
        x0 = p.countRight - w;
    else if (c.state == kTextCellGroup)
        x0 = p.nameX;
    else if (c.state == kTextCellNumber)
        x0 = c.number.find(':') != std::string::npos ? p.countRight + kNumberAfterLabel : p.clearRight - w;
    // The pen starts at x0: a left-aligned piece is drawn from its box's start less the outline (pieceDraw).
    d.nominal = p.nominal;
    d.rx0 = x0 + 0.15f * d.lineH - 1 / sx;
    d.rx1 = d.rx0 + w;
    d.boxW = w;
    d.left = true;
    return true;
}

// The widest word of a string a raster may wrap: the box must hold it, or a word breaks. Japanese breaks between
// characters.
inline float widestWord(const std::string& s, const std::string& lang, float nominal) {
    if (lang == "ja")
        return 0;
    float w = 0;
    for (size_t a = 0; a < s.size();) {
        const size_t b = std::min(s.find(' ', a), s.find('\n', a));
        const size_t end = b == std::string::npos ? s.size() : b;
        if (end > a)
            w = std::max(w, textStringWidth(s.substr(a, end - a), lang, nominal, true));
        a = end + 1;
    }
    return w;
}

// The fit rule at the draw: a string is drawn at d.nominal, so its box grows until it holds it. A string on one art
// row grows along its row. A string on several wraps at the art's width and grows upward, away from the choices below.
inline void growToFit(PieceDraw& d, const std::string& lang, float sx, float sy, bool rows) {
    const float k = sy / sx, kx = (d.rx1 - d.rx0) / d.boxW, ky = (d.ry1 - d.ry0) / d.boxH;
    const float need =
        (rows ? widestWord(d.str, lang, d.nominal) : textStringWidth(d.str, lang, d.nominal, true)) * k * kx + 1;
    const float extra = need - (d.rx1 - d.rx0);
    if (extra > 0) {
        if (d.left) {
            d.rx1 += extra;
        } else {
            d.rx0 -= extra * 0.5f;
            d.rx1 += extra * 0.5f;
        }
        d.boxW += extra / kx;
    }
    if (!rows)
        return;
    const float mx = 0.15f * d.lineH, my = 0.35f * d.lineH;
    const Raster r = rasterFor(d.boxW + 2 * mx, d.boxH + 2 * my, sx, sy, d.nominal);
    const float h = textStringWrappedHeight(d.str, lang, r.boxW, r.scale, r.nominalPx, true);
    if (h > r.boxH) {
        const float up = (h - r.boxH) / (k * 4);
        d.ry0 -= up * ky;
        d.boxH += up;
    }
}

// A draw's replacement, applied when its quad is submitted: the quad's display corners map to clip
// space through ax/bx, ay/by.
// A button legend draws its words without the art's "=", its picture beside them.
// Laid out right-aligned where the art's row ends, its picture one space before the words (an
// ANALOG_L / ANALOG_R picture is the stick marked L or R), at most a row left of where the picture
// was; display units. False when the words cannot be measured.
inline bool layLegend(Frame& f, Cell& c, const std::string& lang, float sx, float sy) {
    if (c.legendLaid != 0)
        return c.legendLaid > 0;
    c.legendLaid = -1;
    float nominal = c.jaNominal > 0 ? c.jaNominal : c.lineH;
    const float k = sy / sx;
    float w = textStringWidth(c.legend, lang, nominal, true) * k;
    float space = textStringWidth(" ", lang, nominal, true) * k;
    if (!(w > 0) || !(space > 0))
        return false;
    const Cell* ic =
        c.link >= 0 && static_cast<size_t>(c.link) < f.icons.size() ? &f.icons[static_cast<size_t>(c.link)] : nullptr;
    const float iconW = ic ? ic->x1 - ic->x0 + space : 0.0f;
    const float avail = c.ux1 - c.legendX0 + (c.uy1 - c.uy0) - iconW;
    if (w > avail && avail > 0) {
        nominal *= avail / w;
        space *= avail / w;
        w = avail;
    }
    c.legendNominal = nominal;
    c.legendPen = c.ux1 - w;
    c.legendIconX = ic ? c.legendPen - space - (ic->x1 - ic->x0) : 0.0f;
    c.legendLaid = 1;
    return true;
}

// A picture token (the stick marked L or R, a pad family's picture) as a texture, made once.
inline bgfx::TextureHandle pictureTexture(const std::string& token) {
    static std::unordered_map<std::string, bgfx::TextureHandle> s_tex;
    static uint32_t s_epoch = 0;
    if (spriteremaster::epoch() != s_epoch) {
        s_epoch = spriteremaster::epoch();
        for (const auto& kv : s_tex)
            spriteremaster::retire(kv.second);
        s_tex.clear();
    }
    const auto it = s_tex.find(token);
    if (it != s_tex.end())
        return it->second;
    TextIcon ic;
    if (!iconSource(token, ic))
        return BGFX_INVALID_HANDLE;
    const bgfx::TextureHandle t = bgfx::createTexture2D(
        static_cast<uint16_t>(ic.w), static_cast<uint16_t>(ic.h), false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(ic.rgba.data(), static_cast<uint32_t>(ic.rgba.size())));
    s_tex[token] = t;
    return t;
}

// The quad drawn with the whole of texture t; false while it is not available.
inline bool useWholeTexture(bgfx::TextureHandle t, bgfx::TextureHandle& tex, std::array<::render::Vertex, 6>& q,
                            uint32_t& sampler) {
    if (!bgfx::isValid(t))
        return false;
    static const float kU[6] = {0, 1, 1, 0, 1, 0}, kV[6] = {0, 0, 1, 0, 1, 1};
    tex = t;
    sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    for (size_t i = 0; i < 6; ++i) {
        q[i].u = kU[i];
        q[i].v = kV[i];
    }
    return true;
}

// The quad drawn with the whole of a picture token's texture; false while it is not available.
inline bool usePicture(const std::string& token, bgfx::TextureHandle& tex, std::array<::render::Vertex, 6>& q,
                       uint32_t& sampler) {
    return useWholeTexture(pictureTexture(token), tex, q, sampler);
}

struct CellSwap {
    bool glyph = false;    // a D texture's cell: art unless its number or group draws
    bool icon = false;     // a button picture (frame().icons[index]): art unless a legend draws it
    bool padOnly = false;  // nothing but pad
    bool hidden = false;   // a cell font text draws as nothing (H record)
    size_t index = 0;      // the cell in frame()
    std::string pad;       // a button picture's cell drawn as the pad shown draws it (padToken)
    std::string lang;
    float ax, bx, ay, by, sx, sy;
    std::string word;  // an F record: the cell is this word in the caption font
    float cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;
    int cellW = 0, cellH = 0;
    InkBox wordInk{};  // the art's letters, texels of the cell

    // The word white with no outline, as the art is drawn, its capitals as tall as the art's letters and centred on
    // them, at the host resolution; the quad keeps the art's vertex colour, so the game's fade still applies.
    bool drawWord(bgfx::TextureHandle& tex, std::array<::render::Vertex, 6>& q, uint32_t& sampler) const {
        const TextPack* p = textPack(lang);
        const float lineCap = p ? textLineCapRatio(p->font) : 0.0f, ascent = p ? textAscentRatio(p->font) : 0.0f;
        const float kx = (cx1 - cx0) / static_cast<float>(cellW), ky = (cy1 - cy0) / static_cast<float>(cellH);
        const float scale = ky * sy;  // host pixels per texel, and per raster unit
        if (lineCap <= 0 || ascent <= 0 || kx <= 0 || ky <= 0 || sx <= 0 || scale <= 0)
            return true;
        const float capT = static_cast<float>(wordInk.y1 - wordInk.y0), lineT = capT * lineCap;
        const float wordT = textStringWidth(word, lang, lineT, false);
        if (wordT <= 0)
            return true;
        const int boxW = static_cast<int>(std::ceil(wordT)) + 4, boxH = static_cast<int>(std::ceil(lineT)) + 4;
        const bgfx::TextureHandle t =
            textTextureString(word, lang, boxW, boxH, scale, lineT, 0xFFFFFF, false, false, 0.6f, 0);
        if (!bgfx::isValid(t))
            return true;
        tex = t;
        sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        const float capMid = (boxH - lineT) * 0.5f + ascent * lineT - capT * 0.5f;
        const float midX = cx0 + (wordInk.x0 + wordInk.x1) * 0.5f * kx;
        const float halfW = boxW * scale / sx * 0.5f;
        const float rx0 = midX - halfW, rx1 = midX + halfW;
        const float ry0 = cy0 + ((wordInk.y0 + wordInk.y1) * 0.5f - capMid) * ky, ry1 = ry0 + boxH * ky;
        const ::render::Vertex base = q[0];
        auto put = [&](int i, float x, float y, float u, float v) {
            q[static_cast<size_t>(i)] = base;
            q[static_cast<size_t>(i)].x = ax * x + bx;
            q[static_cast<size_t>(i)].y = ay * y + by;
            q[static_cast<size_t>(i)].u = u;
            q[static_cast<size_t>(i)].v = v;
        };
        put(0, rx0, ry0, 0, 0);
        put(1, rx1, ry0, 1, 0);
        put(2, rx1, ry1, 1, 1);
        put(3, rx0, ry0, 0, 0);
        put(4, rx1, ry1, 1, 1);
        put(5, rx0, ry1, 0, 1);
        return true;
    }

    // A button picture a legend took, moved beside its words; ANALOG_L / ANALOG_R draw the marked stick
    // (padToken: the pad shown's stick).
    bool movePicture(Frame& f, const Cell& ic, bgfx::TextureHandle& tex, std::array<::render::Vertex, 6>& q,
                     uint32_t& sampler) {
        if (ic.link < 0 || static_cast<size_t>(ic.link) >= f.cells.size())
            return true;
        Cell& l = f.cells[static_cast<size_t>(ic.link)];
        if (!layLegend(f, l, lang, sx, sy))
            return true;
        for (::render::Vertex& v : q)
            v.x += ax * (l.legendIconX - ic.x0);
        if (l.picture == "ANALOG_L" || l.picture == "ANALOG_R")
            usePicture(padToken(l.picture), tex, q, sampler);
        return true;
    }

    // false: draw nothing.
    bool apply(bgfx::TextureHandle& tex, std::array<::render::Vertex, 6>& q, uint32_t& sampler) {
        if (hidden)
            return false;
        if (padOnly) {
            usePicture(pad, tex, q, sampler);
            return true;
        }
        if (!word.empty())
            return drawWord(tex, q, sampler);
        Frame& f = frame(lang == kShared);
        f.replayed = true;
        if (!f.resolved) {
            resolve(f);
            sizeGroups(f, sx, sy);
        }
        if (icon) {
            // button_legends off: a button legend's picture, as its words, is not drawn.
            if (index < f.icons.size() && f.icons[index].link >= 0 && !::kernel::platform::buttonLegendsOn())
                return false;
            const bgfx::TextureHandle art = tex;
            if (index < f.icons.size())
                movePicture(f, f.icons[index], tex, q, sampler);
            if (!pad.empty() && tex.idx == art.idx)
                usePicture(pad, tex, q, sampler);
            return true;
        }
        if (index >= f.cells.size())
            return true;
        const int state = f.cells[index].state;
        if (state == kTextCellSuppressed)
            return false;
        if (state != kTextCellGroup && state != kTextCellNumber && (glyph || f.cells[index].text.empty())) {
            const Cell& c = f.cells[index];
            float shift = c.shiftX;
            // The file list's cursor (the picture on a row, in the window's left half) with its ink at the plan's
            // cursorX.
            if (c.plainArt && fileListRow(f, (c.x0 + c.x1) * 0.5f, (c.y0 + c.y1) * 0.5f, c.y1 - c.y0) &&
                c.x0 + c.x1 < f.listPlan.x0 + f.listPlan.x1)
                shift = f.listPlan.cursorX - (c.x0 + f.listPlan.cursorInk * (c.x1 - c.x0));
            for (::render::Vertex& v : q)
                v.x += ax * shift;
            return true;
        }
        std::string lng = lang;
        PieceDraw d;
        bool onCountLine = false;
        const bool save = state == kTextCellGroup && f.cells[index].save >= 0;
        const bool legend = state == kTextCellGroup && !f.cells[index].legend.empty();
        if (legend) {
            if (!::kernel::platform::buttonLegendsOn())
                return false;
            Cell& c = f.cells[index];
            if (!layLegend(f, c, lang, sx, sy))
                return true;
            d.col = c.ink;
            d.str = c.legend;
            d.nominal = c.legendNominal;
            d.left = true;
            d.lineH = c.uy1 - c.uy0;
            d.ry0 = c.uy0;
            d.ry1 = c.uy1;
            d.boxH = d.ry1 - d.ry0;
            d.boxW = (c.ux1 - c.legendPen) + std::max(0.0f, 2 / sx - 2 * 0.15f * d.lineH) + 1;
            d.rx0 = c.legendPen - (1 / sx - 0.15f * d.lineH);
            d.rx1 = d.rx0 + d.boxW;
        } else if (save) {
            // A save message's new wording, centred over the message's cells at its letters' cap height.
            const Cell& c = f.cells[index];
            const TextPack* p = f.pack;
            if (!p || static_cast<size_t>(c.save) >= p->saveMessages.size())
                return true;
            d.str = p->saveMessages[static_cast<size_t>(c.save)].text;
            if (d.str.empty())
                return false;  // a hidden line (card.slot2)
            if (!spansRows(c))
                d.str = joinLines(d.str, lang, c.jaNominal, sy / sx, c.jaInk0);
            d.col = c.ink;
            d.rx0 = c.ux0;
            d.ry0 = c.uy0;
            d.rx1 = c.ux1;
            d.ry1 = c.uy1;
            d.lineH = c.lineH;
            d.boxW = d.rx1 - d.rx0;
            d.boxH = d.ry1 - d.ry0;
            d.nominal = c.jaNominal > 0 ? c.jaNominal : d.lineH;
            d.left = false;
        } else if (state == kTextCellGroup) {
            const Cell& c = f.cells[index];
            if (!groupText(f, c, d.str))
                return true;
            if (d.str.empty())
                return false;  // a hidden line (card.slot2's empty P record)
            if (!spansRows(c))
                d.str = joinLines(d.str, lang, c.jaNominal, sy / sx, c.jaInk0);
            d.col = c.ink;
            d.rx0 = c.jaPen > -1e9f ? c.jaPen + 0.15f * c.lineH - 1 / sx : c.jaInk0;
            d.ry0 = c.uy0;
            d.rx1 = std::max(c.ux1, c.jaRight);
            d.ry1 = c.uy1;
            d.lineH = c.lineH;
            d.boxW = d.rx1 - d.rx0;
            d.boxH = d.ry1 - d.ry0;
            d.nominal = c.jaNominal > 0 ? c.jaNominal : d.lineH;
            if (c.jaCentred) {
                // Centred on the art's letters and no wider: a cell's blank edge can reach the window's.
                const float mid = (c.jaInk0 + c.jaInk1) * 0.5f;
                const float half = std::max((c.jaInk1 - c.jaInk0) * 0.5f - 0.15f * c.lineH, 1.0f);
                d.rx0 = mid - half;
                d.rx1 = mid + half;
                d.boxW = d.rx1 - d.rx0;
                d.left = false;
            }
        } else {
            const Cell& c = f.cells[index];
            d = pieceDraw(c, lang);
            if (state == kTextCellNumber)
                numberBesideGroup(f, c, d);
            onCountLine = !legend && lang != kShared && sizeLikeFileCount(f, c, d);
        }
        const bool sharedPack = lang == kShared;
        if (!sharedPack && !legend && !save)
            fileListPiece(f, f.cells[index], d, lang, sx, sy);
        if (!sharedPack && !legend)
            growToFit(d, lang, sx, sy,
                      state == kTextCellGroup && (spansRows(f.cells[index]) || d.str.find('\n') != std::string::npos));
        if (!save && !legend && !onCountLine)
            alignBaseline(d, f.cells[index], lang);
        if (probeOn()) {
            // The size each string is drawn at, display units: its font line, and that shrunk to fit its box.
            const float kyd = (d.ry1 - d.ry0) / d.boxH, kxd = (d.rx1 - d.rx0) / d.boxW;
            const float w = textStringWidth(d.str, lng, d.nominal, true) * (sy / sx) * kxd;
            const float line = d.nominal * kyd;
            const float boxH = (d.ry1 - d.ry0) + 0.7f * d.lineH * kyd;
            const float fit =
                std::min(w > 0 && w > d.rx1 - d.rx0 ? (d.rx1 - d.rx0) / w : 1.0f, line > boxH ? boxH / line : 1.0f);
            char b[384];
            std::snprintf(b, sizeof(b), "[text-menu-probe] draw \"%s\" line=%.2f fit=%.2f drawn=%.2f at=(%.1f,%.1f) %s",
                          d.str.c_str(), line, fit, line * fit, d.rx0, d.ry0,
                          state == kTextCellNumber  ? "number"
                          : state == kTextCellGroup ? "group"
                                                    : "cell");
            static std::unordered_set<std::string> s_logged;
            if (s_logged.size() < 4096 && s_logged.insert(b).second)
                SDL_Log("%s", b);
        }
        // The box is the rect grown by 0.35 of a line above and below, 0.15 at the sides (the outline).
        float rx0 = d.rx0, ry0 = d.ry0, rx1 = d.rx1, ry1 = d.ry1, boxW = d.boxW, boxH = d.boxH;
        const float mx = 0.15f * d.lineH, my = 0.35f * d.lineH;
        const float kx = (rx1 - rx0) / boxW, ky = (ry1 - ry0) / boxH;
        rx0 -= mx * kx;
        rx1 += mx * kx;
        ry0 -= my * ky;
        ry1 += my * ky;
        boxW += 2 * mx;
        boxH += 2 * my;
        const Raster r = rasterFor(boxW, boxH, sx, sy, d.nominal);
        const bgfx::TextureHandle t = textTextureString(d.str, lng, r.boxW, r.boxH, r.scale, r.nominalPx, d.col, d.left,
                                                        true, sharedPack ? 0.6f : 1.0f);
        if (!bgfx::isValid(t))
            return true;
        tex = t;
        sampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        const ::render::Vertex base = q[0];
        auto put = [&](int i, float x, float y, float u, float v) {
            q[static_cast<size_t>(i)] = base;
            q[static_cast<size_t>(i)].x = ax * x + bx;
            q[static_cast<size_t>(i)].y = ay * y + by;
            q[static_cast<size_t>(i)].u = u;
            q[static_cast<size_t>(i)].v = v;
        };
        put(0, rx0, ry0, 0, 0);
        put(1, rx1, ry0, 1, 0);
        put(2, rx1, ry1, 1, 1);
        put(3, rx0, ry0, 0, 0);
        put(4, rx1, ry1, 1, 1);
        put(5, rx0, ry1, 0, 1);
        return true;
    }
};

inline void probeLog(uint32_t hash, uint32_t tex, int u, int v, int w, int h, float x0, float y0, float x1, float y1) {
    static std::unordered_set<std::string> s_seen;
    static std::unordered_set<uint32_t> s_unknown;
    if (hash == 0) {
        if (s_unknown.size() < 4096 && s_unknown.insert(tex).second) {
            const NtoTexture* t = residentPixels(tex);
            SDL_Log("[text-menu-probe] tex=0x%08x %ux%u no-hash", tex, t ? t->width : 0u, t ? t->height : 0u);
        }
        return;
    }
    const std::string key = textMenuKey(hash, u, v, w, h);
    if (s_seen.size() >= 8192 || !s_seen.insert(key).second)
        return;
    // packs: those drawing it as its own language's cell; over: those drawing over it (a W record).
    std::string packs, over;
    for (const char* lang : {"en", "fr", "de", "es", "it", "ja", kShared}) {
        const TextPack* p = textPack(lang);
        if (p && p->strings.count(key))
            packs += std::string(packs.empty() ? "" : ",") + lang;
        if (p && p->cellEn.count(key))
            over += std::string(over.empty() ? "" : ",") + lang;
    }
    SDL_Log("[text-menu-probe] %s at=(%.1f,%.1f)-(%.1f,%.1f) lang=%s draw=%s packs=%s over=%s", key.c_str(), x0, y0, x1,
            y1, gameLanguage(), textLanguage(gameLanguage()).c_str(), packs.empty() ? "-" : packs.c_str(),
            over.empty() ? "-" : over.c_str());
}

// The rich text's button pictures (iconSource) and their pad family (padTokens), set once.
inline void installTextIcons() {
    static bool s_icons = false;
    if (!s_icons) {
        s_icons = true;
        textSetIconSource(&iconSource);
        textSetTokenMap(&padTokens);
        textSetIconEpoch(&spriteremaster::epoch);
    }
}

// Called by SpriteBackend::draw for a textured UV-mode quad with display corners px/py; the mapping
// to clip space is x * ax + bx, y * ay + by, and sx/sy host pixels per display pixel. nullptr: the
// draw is unchanged.
// A tex_button_icon_set cell's picture in the game's menus: with back_button = circle the menus take
// Circle for Back and Triangle for Circle's role (menuBackButtonApply), so the two pictures trade
// places. Only menus draw these cells; the hints draw their pictures from caption text, unswapped.
inline std::string menuCellToken(const std::string& token) {
    if (!::kernel::platform::backIsCircle())
        return token;
    return token == "TRIANGLE" ? "CIRCLE" : token == "CIRCLE" ? "TRIANGLE" : token;
}

// The cells of tex_button_icon_set no host picture reads, drawn as these tokens under sprite_remaster.
inline const IconCell kRemasterOnlyCells[] = {
    {"L3", 0, 59, 36, 17}, {"R3", 36, 59, 37, 17}, {"DPAD_UP", 38, 39, 18, 19}, {"DPAD_DOWN", 74, 39, 18, 19}};

// The picture a tex_button_icon_set cell draws as (menuCellToken, then padToken); empty for its own art. With
// sprite_remaster on every button cell draws as its token, so the generated picture replaces the art.
inline std::string padCellToken(uint32_t hash, int u, int v, int w, int h) {
    if (hash != kButtonIconSet)
        return "";
    const bool remaster = spriteremaster::enabled();
    for (const IconCell& k : kIconCells)
        if (k.u == u && k.v == v && k.w == w && k.h == h) {
            const std::string t = padToken(menuCellToken(k.token));
            return t != k.token || remaster ? t : "";
        }
    if (remaster)
        for (const IconCell& k : kRemasterOnlyCells)
            if (k.u == u && k.v == v && k.w == w && k.h == h)
                return padToken(k.token);
    return "";
}

// A sprite's button-picture cell drawn as the pad shown draws it; nullptr otherwise.
inline std::shared_ptr<CellSwap> padSwap(const Sprite& spr) {
    const uint32_t tex = static_cast<uint32_t>(spr.texture), hash = hashForTexture(tex);
    const int w = static_cast<int>(std::lround(spr.texWidth)), h = static_cast<int>(std::lround(spr.texHeight));
    const std::string t = padCellToken(hash, spr.u0, spr.v0, w, h);
    if (t.empty())
        return nullptr;
    auto s = std::make_shared<CellSwap>();
    s->padOnly = true;
    s->pad = t;
    return s;
}

// The string a sprite's art cell draws as its own in the booted language (a file row's Hard letter); false: none.
// Name invented: not in the binary
inline bool artTextOf(const Sprite& spr, std::string& out) {
    const uint32_t hash = hashForTexture(static_cast<uint32_t>(spr.texture));
    const TextPack* const p = textPack(textLanguage(gameLanguage()));
    if (hash == 0 || !p)
        return false;
    const auto st = p->strings.find(textMenuKey(hash, spr.u0, spr.v0, static_cast<int>(std::lround(spr.texWidth)),
                                                static_cast<int>(std::lround(spr.texHeight))));
    if (st == p->strings.end() || !onlyPictureTokens(st->second))
        return false;
    out = st->second;
    return true;
}

inline std::shared_ptr<CellSwap> cellSwap(const Sprite& spr, const float* px, const float* py, float ax, float bx,
                                          float ay, float by, float sx, float sy) {
    const bool probe = probeOn();
    installTextIcons();
    const uint32_t tex = static_cast<uint32_t>(spr.texture);
    const uint32_t hash = hashForTexture(tex);
    const int u = spr.u0, v = spr.v0;
    const int w = static_cast<int>(std::lround(spr.texWidth)), h = static_cast<int>(std::lround(spr.texHeight));
    const float x0 = std::min(std::min(px[0], px[1]), std::min(px[2], px[3]));
    const float x1 = std::max(std::max(px[0], px[1]), std::max(px[2], px[3]));
    const float y0 = std::min(std::min(py[0], py[1]), std::min(py[2], py[3]));
    const float y1 = std::max(std::max(py[0], py[1]), std::max(py[2], py[3]));
    if (probe)
        probeLog(hash, tex, u, v, w, h, x0, y0, x1, y1);
    if (hash == kButtonIconSet && iconsReadyHook) {
        void (*const hook)() = iconsReadyHook;
        iconsReadyHook = nullptr;
        hook();
    }
    if (hash == 0 || w <= 0 || h <= 0)
        return padSwap(spr);
    // An axis-aligned quad only: a rotated cell keeps its art.
    if (!(px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3]))
        return padSwap(spr);
    const std::string key = textMenuKey(hash, u, v, w, h);
    const TextPack* const shared = textPack(kShared);
    const bool isShared = shared && shared->strings.count(key);
    const std::string lang = isShared ? std::string(kShared) : textLanguage(gameLanguage());
    const TextPack* p = isShared ? shared : textPack(lang);
    if (!p)
        return padSwap(spr);
    auto s = std::make_shared<CellSwap>();
    if (p->hiddenCells.count(key)) {
        s->hidden = true;
        return s;
    }
    s->ax = ax;
    s->bx = bx;
    s->ay = ay;
    s->by = by;
    s->sx = sx;
    s->sy = sy;
    if (const auto word = p->fontCells.find(key); word != p->fontCells.end()) {
        static std::unordered_map<std::string, InkBox> s_ink;
        auto ink = s_ink.find(key);
        if (ink == s_ink.end()) {
            InkBox ib{};
            if (!inkBoxOf(tex, u, v, w, h, ib))
                return padSwap(spr);
            ink = s_ink.emplace(key, ib).first;
        }
        s->word = word->second;
        s->lang = lang;
        s->cx0 = x0;
        s->cy0 = y0;
        s->cx1 = x1;
        s->cy1 = y1;
        s->cellW = w;
        s->cellH = h;
        s->wordInk = ink->second;
        return s;
    }
    if (hash == kButtonIconSet) {
        const bool known = std::any_of(std::begin(kIconCells), std::end(kIconCells),
                                       [&](const IconCell& k) { return k.u == u && k.v == v && k.w == w && k.h == h; });
        Frame* const f = known ? openFrame(p) : nullptr;
        if (!f)
            return padSwap(spr);
        s->pad = padCellToken(hash, u, v, w, h);
        Cell c;
        c.key = key;
        c.tex = tex;
        c.u = u;
        c.v = v;
        c.w = w;
        c.h = h;
        c.x0 = x0;
        c.y0 = y0;
        c.x1 = x1;
        c.y1 = y1;
        s->icon = true;
        s->lang = lang;
        s->index = f->icons.size();
        f->icons.push_back(std::move(c));
        return s;
    }
    if (glyphTextures(*p).count(hash)) {
        Frame* const f = openFrame(p);
        if (!f)
            return nullptr;
        struct Ink {
            float inkL, inkR;
        };
        static std::unordered_map<std::string, Ink> s_ink;
        auto ink = s_ink.find(key);
        if (ink == s_ink.end()) {
            InkBox ib{};
            const bool ok = inkBoxOf(tex, u, v, w, h, ib);
            ink = s_ink
                      .emplace(key, Ink{ok ? static_cast<float>(ib.x0) : 0.0f,
                                        ok ? static_cast<float>(ib.x1) : static_cast<float>(w)})
                      .first;
        }
        const auto gl = p->glyphs.find(key);
        Cell c;
        c.key = key;
        c.tex = tex;
        c.u = u;
        c.v = v;
        c.w = w;
        c.h = h;
        c.x0 = x0;
        c.y0 = y0;
        c.x1 = x1;
        c.y1 = y1;
        c.glyphCell = true;
        c.glyph = gl != p->glyphs.end() ? gl->second : 0;
        c.drawColour = (static_cast<uint32_t>(std::lround(std::min(spr.alpha * spr.fade, 255.0f))) << 24) |
                       (static_cast<uint32_t>(spr.blue) << 16) | (static_cast<uint32_t>(spr.green) << 8) | spr.red;
        c.inkL = ink->second.inkL;
        c.inkR = ink->second.inkR;
        s->glyph = true;
        s->lang = lang;
        s->index = f->cells.size();
        f->cells.push_back(std::move(c));
        return s;
    }
    const auto en = p->cellEn.find(key);
    const auto st = p->strings.find(key);
    const bool own = st != p->strings.end() && onlyPictureTokens(st->second);
    const bool plain = en == p->cellEn.end() && !own && st == p->strings.end() && w <= h && spelledPage(*p, hash);
    if (en == p->cellEn.end() && !own && !plain)
        return nullptr;
    Frame* const fp = openFrame(p);
    if (!fp)
        return nullptr;  // drawn after this frame's groups were found: the original art
    if (plain) {
        Cell c;
        c.key = key;
        c.tex = tex;
        c.u = u;
        c.v = v;
        c.w = w;
        c.h = h;
        c.x0 = x0;
        c.y0 = y0;
        c.x1 = x1;
        c.y1 = y1;
        c.plainArt = true;
        s->lang = lang;
        s->index = fp->cells.size();
        fp->cells.push_back(std::move(c));
        return s;
    }
    struct Art {
        uint32_t ink;
        float inkL, inkR;
    };
    static std::unordered_map<std::string, Art> s_art;
    auto art = s_art.find(key);
    if (art == s_art.end()) {
        Art a{inkOf(tex, u, v, w, h), 0, 0};
        InkBox ib{};
        if (inkBoxOf(tex, u, v, w, h, ib)) {
            a.inkL = static_cast<float>(ib.x0);
            a.inkR = static_cast<float>(ib.x1);
        }
        art = s_art.emplace(key, a).first;
    }
    Cell c;
    c.key = key;
    if (en != p->cellEn.end())
        c.spelt = spell(en->second);
    if (own)
        c.text = st->second;
    c.tex = tex;
    c.u = u;
    c.v = v;
    c.w = w;
    c.h = h;
    c.x0 = x0;
    c.y0 = y0;
    c.x1 = x1;
    c.y1 = y1;
    c.ink = art->second.ink;
    c.inkL = art->second.inkL;
    c.inkR = art->second.inkR;
    s->lang = lang;
    s->index = fp->cells.size();
    fp->cells.push_back(std::move(c));
    return s;
}

}  // namespace textmenu
}  // namespace manager
