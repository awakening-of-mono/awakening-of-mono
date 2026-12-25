#pragma once
// AOM_TEXT_SAMPLES=<dir>: once the disc is open, rasterise a few font-text pack strings
// (manager/sprite/text_font_backend.h) to PNGs in <dir>, then run on. Each sample is written as
// uploaded (<name>.png, straight alpha) and over grey (<name>_on_grey.png) for viewing.
#include <SDL.h>
#include <bimg/bimg.h>
#include <bx/error.h>
#include <bx/file.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../gamecore/gameflow/staff_roll_def_struct.h"  // StaffRollCommand
#include "../kernel/render/gs_path1_backend.h"
#include "../manager/sprite/staff_roll_text_backend.h"
#include "../manager/sprite/text_font_backend.h"
#include "../manager/sprite/text_menu_backend.h"

namespace aom::dbg {

inline void writeTextSamplePng(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
    bx::FileWriter writer;
    bx::Error err;
    if (!bx::open(&writer, bx::FilePath(path.c_str()), false, &err)) {
        SDL_Log("[text-samples] cannot write %s", path.c_str());
        return;
    }
    bimg::imageWritePng(&writer, static_cast<uint32_t>(w), static_cast<uint32_t>(h), static_cast<uint32_t>(w * 4),
                        rgba.data(), bimg::TextureFormat::RGBA8, false, &err);
    bx::close(&writer);
}

// Every button picture of the PlayStation, Xbox, Nintendo and GameCube sets (and the missing-button outlines) and the
// keyboard and mouse, one row each, each picture
// 64 pixels tall (box-sampled from its own size), over grey: pad_glyphs.png.
inline void writePadGlyphSheet(const std::string& dir) {
    static const char* const kRows[5][19] = {
        {"CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "L3", "R3", "ANALOG_L", "ANALOG_R", "START",
         "SELECT", "DPAD_LEFT", "DPAD_RIGHT", "DPAD_UP", "DPAD_DOWN", "ANALOG"},
        {"XB_A", "XB_B", "XB_X", "XB_Y", "XB_LB", "XB_RB", "XB_LT", "XB_RT", "XB_LS", "XB_RS", "XB_MENU", "XB_VIEW"},
        {"NS_A", "NS_B", "NS_X", "NS_Y", "NS_L", "NS_R", "NS_ZL", "NS_ZR", "ANALOG_L", "ANALOG_R", "NS_PLUS",
         "NS_MINUS"},
        {"GC_A", "GC_B", "GC_X", "GC_Y", "GC_Z", "NS_L", "NS_R", "GC_START", "ANALOG", "GC_C", "NONE_DISC",
         "NONE_SHOULDER", "NONE_STICK", "NONE_DPAD"},
        {"CAP_E", "CAP_Esc", "CAP_Space", "CAP_L2", "MOUSE_L", "MOUSE_R", "MOUSE_M", "MOUSE_X1", "MOUSE_X2", "WHEEL_UP",
         "WHEEL_DOWN"},
    };
    constexpr int kCellW = 150, kCellH = 84, kCols = 19, kPicH = 64;
    const int W = kCellW * kCols, H = kCellH * 5;
    std::vector<uint8_t> img(static_cast<size_t>(W) * H * 4);
    for (size_t i = 0; i < img.size(); i += 4) {
        img[i] = img[i + 1] = img[i + 2] = 0x30;
        img[i + 3] = 255;
    }
    int drawn = 0;
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col < kCols; ++col) {
            if (!kRows[row][col])
                continue;
            ::manager::TextIcon ic;
            if (!::manager::textmenu::iconSource(kRows[row][col], ic) || ic.w <= 0 || ic.h <= 0) {
                SDL_Log("[text-samples] pad glyph %s: not available", kRows[row][col]);
                continue;
            }
            ++drawn;
            const float k = static_cast<float>(ic.h) / kPicH;
            const int pw = static_cast<int>(ic.w / k);
            const int ox = col * kCellW + (kCellW - pw) / 2, oy = row * kCellH + (kCellH - kPicH) / 2;
            for (int y = 0; y < kPicH; ++y)
                for (int x = 0; x < pw; ++x) {
                    const int X = ox + x, Y = oy + y;
                    if (X < 0 || Y < 0 || X >= W || Y >= H)
                        continue;
                    float acc[4] = {0, 0, 0, 0};
                    int n = 0;
                    for (int sy = static_cast<int>(y * k);
                         sy < std::max(static_cast<int>(y * k) + 1, static_cast<int>((y + 1) * k)); ++sy)
                        for (int sx = static_cast<int>(x * k);
                             sx < std::max(static_cast<int>(x * k) + 1, static_cast<int>((x + 1) * k)); ++sx) {
                            if (sx >= ic.w || sy >= ic.h)
                                continue;
                            const uint8_t* s = &ic.rgba[(static_cast<size_t>(sy) * ic.w + sx) * 4];
                            for (int c = 0; c < 3; ++c)
                                acc[c] += s[c] * s[3] / 255.0f;
                            acc[3] += s[3] / 255.0f;
                            ++n;
                        }
                    if (n == 0)
                        continue;
                    uint8_t* d = &img[(static_cast<size_t>(Y) * W + X) * 4];
                    const float a = acc[3] / n;
                    for (int c = 0; c < 3; ++c)
                        d[c] = static_cast<uint8_t>(acc[c] / n + d[c] * (1 - a) + 0.5f);
                }
        }
    writeTextSamplePng(dir + "/pad_glyphs.png", W, H, img);
    SDL_Log("[text-samples] pad glyphs: %d pictures", drawn);
}

// Hint captions with button pictures as the game draws them (hintTokens, then the pad shown's pictures), written
// once the game has drawn tex_button_icon_set.
inline void writeTextIconSamples() {
    namespace tm = ::manager::textmenu;
    static std::string s_dir;
    if (s_dir.empty()) {
        const char* d = std::getenv("AOM_TEXT_SAMPLES");
        s_dir = d ? d : "";
    }
    writePadGlyphSheet(s_dir);
    struct Sample {
        const char* name;
        const char* lang;
        std::string key;
    };
    const Sample samples[] = {
        {"en_hint_icons", "en", ::manager::textCaptionKey(0xfbfbb7a8u, 2)},
        {"ja_hint_icons", "ja", ::manager::textCaptionKey(0xfbfbb7a8u, 2)},
        {"en_hint_icons_start", "en", ::manager::textCaptionKey(0xfbfbb7a8u, 6)},
        {"ja_hint_icons_start", "ja", ::manager::textCaptionKey(0xfbfbb7a8u, 6)},
        {"en_hint_icons_stick", "en", ::manager::textCaptionKey(0xfbfbb7a8u, 3)},
    };
    for (const Sample& s : samples) {
        const ::manager::TextPack* p = ::manager::textPack(s.lang);
        const auto it = p ? p->strings.find(s.key) : std::unordered_map<std::string, std::string>::const_iterator{};
        if (!p || it == p->strings.end()) {
            SDL_Log("[text-samples] %s: no string %s in pack %s", s.name, s.key.c_str(), s.lang);
            continue;
        }
        const ::manager::TextRaster r = ::manager::textRasterizeRich(p->font, tm::padTokens(tm::hintTokens(it->second)),
                                                                     512, 64, 2.0f, 22.0f, p->outline, 0xFFFFFF);
        if (!r.valid()) {
            SDL_Log("[text-samples] %s: %s not drawable", s.name, s.key.c_str());
            continue;
        }
        std::vector<uint8_t> grey(r.rgba.size());
        for (size_t i = 0; i < r.rgba.size(); i += 4) {
            const int a = r.rgba[i + 3];
            for (int c = 0; c < 3; ++c)
                grey[i + c] = static_cast<uint8_t>((r.rgba[i + c] * a + 0x30 * (255 - a)) / 255);
            grey[i + 3] = 255;
        }
        writeTextSamplePng(s_dir + "/" + s.name + "_on_grey.png", r.w, r.h, grey);
        SDL_Log("[text-samples] %s: %s %dx%d", s.name, s.key.c_str(), r.w, r.h);
    }
}

// Numbers on screens the boot does not reach: synthetic frames of three UK layouts (cell centres in
// layout units, used as display units; the glyphs placed
// as spriteMenuDrawNumber / spriteMenuDrawTime advance them; made-up values) resolved as a frame
// is, logging what each language would draw and writing the Japanese groups found.
inline void writeTextNumberSamples(const char* dir) {
    namespace tm = ::manager::textmenu;
    struct TextCell {
        uint32_t hash;
        int u, v, w, h;
        float cx, cy;
    };
    struct Number {
        uint32_t hash;
        const char* text;
        bool time;
        float x, y;
    };
    struct Screen {
        const char* name;
        std::vector<TextCell> cells;
        std::vector<Number> numbers;
    };
    const Screen screens[] = {
        {"boot_card_nothing",
         {{0xe0f98222u, 0, 0, 154, 14, -39, -61},
          {0xe0f98222u, 0, 15, 55, 14, 67.5f, -61},
          {0xe0f98222u, 58, 15, 159, 14, -36.5f, -43},
          {0xe0f98222u, 219, 15, 10, 14, 48, -43},
          {0xe0f98222u, 0, 60, 16, 14, 63, -43},
          {0xe0f98222u, 236, 15, 15, 14, 80.5f, -43},
          {0xe0f98222u, 173, 75, 73, 14, -79.5f, -25},
          {0xe0f98222u, 0, 90, 144, 14, 31, -25},
          {0xe0f98222u, 164, 90, 20, 14, -72, -7},
          {0xe0f98222u, 186, 90, 46, 14, -37, -7},
          {0xe0f98222u, 0, 105, 127, 14, 51.5f, -7}},
         {{0x59435333u, "184", false, -116, -8}}},
        {"time_attack_in",
         {{0x5c596729u, 0, 0, 35, 14, -17.5f, 104},
          {0x5c596729u, 69, 45, 36, 14, 20, 104},
          {0x5c596729u, 1, 75, 105, 14, -14.5f, 120}},
         {{0x02adde1eu, "/ 4:30:00", true, 52.5f, 104}, {0x02adde1eu, "/ 3:12:45", true, 52.5f, 120}}},
        {"dataload_alert",
         {{0xcc4ec8e6u, 130, 232, 62, 14, 0, 129}},
         {{0x59435333u, "3", false, -22.5f, 128}, {0x0d2853bcu, "/ 1:23:45", true, 62, 129}}},
    };
    for (const char* lang : {"en", "fr", "de", "es", "it", "ja"}) {
        const ::manager::TextPack* p = ::manager::textPack(lang);
        if (!p)
            continue;
        const bool ja = std::string(lang) == "ja";
        for (const Screen& sc : screens) {
            tm::Frame f;
            f.pack = p;
            for (const TextCell& t : sc.cells) {
                tm::Cell c;
                c.key = ::manager::textMenuKey(t.hash, t.u, t.v, t.w, t.h);
                const auto en = p->cellEn.find(c.key);
                if (en != p->cellEn.end())
                    c.spelt = tm::spell(en->second);
                const auto st = p->strings.find(c.key);
                if (st != p->strings.end())
                    c.text = st->second;
                c.u = t.u;
                c.v = t.v;
                c.w = t.w;
                c.h = t.h;
                c.x0 = t.cx - t.w * 0.5f;
                c.x1 = t.cx + t.w * 0.5f;
                c.y0 = t.cy - t.h * 0.5f;
                c.y1 = t.cy + t.h * 0.5f;
                f.cells.push_back(c);
            }
            for (const Number& n : sc.numbers) {
                float x = 0, w0 = 0;
                for (const auto& kv : p->glyphs)
                    if (kv.second == '0' && std::strtoul(kv.first.c_str() + 2, nullptr, 16) == n.hash && w0 == 0)
                        std::sscanf(kv.first.c_str() + 11, "%*d,%*d,%f", &w0);
                for (size_t i = 0; n.text[i]; ++i) {
                    int u = -1, v = 1 << 30, w = 0, h = 0;
                    for (const auto& kv : p->glyphs) {
                        int ku = 0, kv2 = 0, kw = 0, kh = 0;
                        if (kv.second == n.text[i] && std::strtoul(kv.first.c_str() + 2, nullptr, 16) == n.hash &&
                            std::sscanf(kv.first.c_str() + 11, "%d,%d,%d,%d", &ku, &kv2, &kw, &kh) == 4 && kv2 < v) {
                            u = ku;
                            v = kv2;
                            w = kw;
                            h = kh;
                        }
                    }
                    if (u < 0) {
                        x += (n.time || i > 0) ? w0 : w0 * 0.5f;
                        continue;
                    }
                    if (i > 0)
                        x += w * 0.5f;
                    tm::Cell c;
                    c.key = ::manager::textMenuKey(n.hash, u, v, w, h);
                    c.u = u;
                    c.v = v;
                    c.w = w;
                    c.h = h;
                    c.x0 = n.x + x - w * 0.5f;
                    c.x1 = n.x + x + w * 0.5f;
                    c.y0 = n.y - h * 0.5f;
                    c.y1 = n.y + h * 0.5f;
                    c.glyphCell = true;
                    c.glyph = n.text[i];
                    c.inkR = static_cast<float>(w);
                    f.cells.push_back(c);
                    x += w * 0.5f;
                }
            }
            tm::resolve(f);
            for (const tm::Cell& c : f.cells) {
                if (c.state == 3) {
                    SDL_Log("[text-samples] number %s %s: \"%s\" at x %.1f..%.1f", lang, sc.name, c.number.c_str(),
                            c.ux0, c.ux1);
                } else if (c.state == 2 && c.group >= 0) {
                    std::string s;
                    const std::string id = tm::groupInfo(*p)[static_cast<size_t>(c.group)].g->id;
                    if (!tm::groupText(f, c, s)) {
                        SDL_Log("[text-samples] number %s %s: group %s keeps its art", lang, sc.name, id.c_str());
                        continue;
                    }
                    SDL_Log("[text-samples] number %s %s: group %s \"%s\"", lang, sc.name, id.c_str(), s.c_str());
                    if (!ja)
                        continue;
                    const ::manager::TextRaster r = ::manager::textRasterize(p->font, s, 360, 40, 3.0f, 14.0f, false);
                    if (!r.valid())
                        continue;
                    std::vector<uint8_t> grey(r.rgba.size());
                    for (size_t i = 0; i < r.rgba.size(); i += 4) {
                        const int a = r.rgba[i + 3];
                        for (int k = 0; k < 3; ++k)
                            grey[i + k] = static_cast<uint8_t>((r.rgba[i + k] * a + 0x60 * (255 - a)) / 255);
                        grey[i + 3] = 255;
                    }
                    writeTextSamplePng(std::string(dir) + "/number_ja_" + id + ".png", r.w, r.h, grey);
                }
            }
            for (const tm::Cell& c : f.cells)
                if (c.glyphCell && c.state == 0)
                    SDL_Log("[text-samples] number %s %s: glyph '%c' keeps its art", lang, sc.name, c.glyph);
        }
    }
}

// Staff-roll pages, which a retail run does not reach: <dir>/glyphs.tsv
// holds the glyph sprites the game writes for each page. Each line's sprites go
// through the path-1 hook's spelling (GsPath1Backend::staffRollSpell) and the staff-roll layout, and
// the font raster is composited at 2x over black: <dir>/font_<lang>_page_NN.png beside the art's
// art_page_NN.png.
inline void writeStaffRollSamples(const char* dir) {
    FILE* f = std::fopen((std::string(dir) + "/glyphs.tsv").c_str(), "r");
    if (!f)
        return;
    struct Glyph {
        int page, line, x0, y0, x1, y1, u0, v0, u1, v1;
    };
    std::vector<Glyph> gs;
    char buf[256];
    while (std::fgets(buf, sizeof(buf), f)) {
        Glyph g{};
        if (std::sscanf(buf, "%d %d %d %d %d %d %d %d %d %d", &g.page, &g.line, &g.x0, &g.y0, &g.x1, &g.y1, &g.u0,
                        &g.v0, &g.u1, &g.v1) == 10)
            gs.push_back(g);
    }
    std::fclose(f);
    constexpr int kW = 640, kH = 448, kS = 2;
    constexpr uint64_t kTex0 = (8ull << 26) | (8ull << 30);  // 256 x 256, as tex_staffroll_font_256
    for (const char* lang : {"en", "ja"}) {
        const ::manager::TextPack* p = ::manager::textPack(lang);
        if (!p)
            continue;
        int lines = 0, drawn = 0;
        for (size_t i = 0; i < gs.size();) {
            const int page = gs[i].page;
            std::vector<uint8_t> img(static_cast<size_t>(kW * kS) * kH * kS * 4, 0);
            for (size_t k = 3; k < img.size(); k += 4)
                img[k] = 255;
            while (i < gs.size() && gs[i].page == page) {
                std::vector<::kernel::gsp1::Batch> bs;
                const int line = gs[i].line;
                for (; i < gs.size() && gs[i].page == page && gs[i].line == line; ++i) {
                    ::kernel::gsp1::Batch b;
                    b.topo = ::kernel::gsp1::P_SPRITE;
                    b.prim = 0x150;
                    b.alpha = 0x44;
                    b.tex0 = kTex0;
                    ::kernel::gsp1::Vertex a, z;
                    a.x = static_cast<float>(gs[i].x0);
                    a.y = static_cast<float>(gs[i].y0);
                    a.u = static_cast<uint16_t>(gs[i].u0 * 16 + 8);
                    a.v = static_cast<uint16_t>(gs[i].v0 * 16 + 8);
                    z.x = static_cast<float>(gs[i].x1);
                    z.y = static_cast<float>(gs[i].y1);
                    z.u = static_cast<uint16_t>(gs[i].u1 * 16 + 8);
                    z.v = static_cast<uint16_t>(gs[i].v1 * 16 + 8);
                    b.verts = {a, z};
                    bs.push_back(b);
                }
                ++lines;
                std::vector<::kernel::GsPath1Backend::StaffRollPass> passes;
                int cell = 0;
                ::manager::StaffRollTextBackend::Box box;
                if (!::kernel::GsPath1Backend::staffRollSpell(bs, kTex0, cell, passes) ||
                    !::manager::StaffRollTextBackend::layout(*p, lang, passes[0].text, passes[0].x0, passes[0].x1,
                                                             passes[0].y0, static_cast<float>(cell), kS, box)) {
                    SDL_Log("[text-samples] staff roll %s page %d line %d: \"%s\" keeps its glyphs", lang, page, line,
                            passes.empty() ? "" : passes[0].text.c_str());
                    continue;
                }
                const ::manager::TextRaster r =
                    ::manager::textRasterizeCredit(box.text, lang, box.w, box.h, kS, box.capPx);
                if (!r.valid())
                    continue;
                ++drawn;
                const int ox = static_cast<int>(std::lround(box.x0 * kS)),
                          oy = static_cast<int>(std::lround(box.y0 * kS));
                for (int y = 0; y < r.h; ++y)
                    for (int x = 0; x < r.w; ++x) {
                        const int X = ox + x, Y = oy + y;
                        if (X < 0 || Y < 0 || X >= kW * kS || Y >= kH * kS)
                            continue;
                        const uint8_t* s = &r.rgba[(static_cast<size_t>(y) * r.w + x) * 4];
                        uint8_t* d = &img[(static_cast<size_t>(Y) * kW * kS + X) * 4];
                        for (int c = 0; c < 3; ++c)
                            d[c] = static_cast<uint8_t>((s[c] * s[3] + d[c] * (255 - s[3])) / 255);
                    }
            }
            char name[64];
            std::snprintf(name, sizeof(name), "/font_%s_page_%02d.png", lang, page);
            writeTextSamplePng(std::string(dir) + name, kW * kS, kH * kS, img);
        }
        SDL_Log("[text-samples] staff roll %s: %d of %d page lines spelt, found in the pack and drawn", lang, drawn,
                lines);
    }
}

// The port credits, which only the ending reaches: the pack's R records laid out as staffRollProcessText walks them at
// line height 13, each drawn row's glyph sprites placed from <dir>/widths.tsv (the game's advance table) and sent through
// staffRollSpell and the staff-roll layout. <dir>/port_credits_<lang>_page_NN.png, one screen each at 2x, and
// port_credits_<lang>_hold.png, the screen as the roll holds it.
inline void writePortCreditSamples(const char* dir) {
    FILE* wf = std::fopen((std::string(dir) + "/widths.tsv").c_str(), "r");
    if (!wf)
        return;
    int widths[256] = {};
    for (int i = 0; i < 256 && std::fscanf(wf, "%d", &widths[i]) == 1; ++i) {
    }
    std::fclose(wf);
    constexpr int kW = 640, kH = 448, kS = 2, kLineH = 13, kCell = 16;
    constexpr uint64_t kTex0 = (8ull << 26) | (8ull << 30);
    struct Row {
        int y, type, left, right;
        std::string text;
    };
    for (const char* lang : {"en", "ja", "es"}) {
        const ::manager::TextPack* p = ::manager::textPack(lang);
        if (!p)
            continue;
        std::vector<Row> rows;
        int y = 0, n = 0, left = 0, right = kW;
        for (const ::manager::TextPackRollEntry& e : p->rollEntries) {
            std::string s = e.raw;
            for (char& c : s)
                if (c == '_')
                    c = ' ';
            switch (e.type) {
            case ::gamecore::kStaffRollTextCenter:
            case ::gamecore::kStaffRollTextCenterNewline:
            case ::gamecore::kStaffRollTextRight:
            case ::gamecore::kStaffRollTextRightNewline:
            case ::gamecore::kStaffRollTextLeft:
            case ::gamecore::kStaffRollTextLeftNewline:
                rows.push_back({y, static_cast<int>(e.type), left, right, s});
                if (e.type & 1)
                    y += kLineH;
                break;
            case ::gamecore::kStaffRollSkipLines:
                std::sscanf(s.c_str(), "%d", &n);
                y += kLineH * n;
                break;
            case ::gamecore::kStaffRollSkipHalfScreens:
                std::sscanf(s.c_str(), "%d", &n);
                y += (kH >> 1) * n;
                break;
            case ::gamecore::kStaffRollMargins:
                std::sscanf(s.c_str(), "%d %d", &left, &right);
                break;
            default:
                break;
            }
        }
        const int height = y;
        int drawn = 0;
        const auto page = [&](int top, const std::string& name, bool count) {
            std::vector<uint8_t> img(static_cast<size_t>(kW * kS) * kH * kS * 4, 0);
            for (size_t k = 3; k < img.size(); k += 4)
                img[k] = 255;
            for (const Row& r : rows) {
                const int sy = r.y - top;
                if (sy + (kLineH >> 1) <= 0 || sy + (kLineH >> 1) >= kH)
                    continue;
                int tw = 0;
                for (unsigned char c : r.text)
                    tw += widths[c];
                float x = static_cast<float>(r.type <= 1   ? (r.left + r.right - tw) >> 1
                                             : r.type <= 3 ? r.right - tw
                                                           : r.left);
                std::vector<::kernel::gsp1::Batch> bs;
                for (unsigned char c : r.text) {
                    const int w = widths[c];
                    if (c >= 0x21 && c <= 0x7A) {
                        ::kernel::gsp1::Batch b;
                        b.topo = ::kernel::gsp1::P_SPRITE;
                        b.prim = 0x150;
                        b.alpha = 0x44;
                        b.tex0 = kTex0;
                        ::kernel::gsp1::Vertex v0, v1;
                        const int u = (c & 15) * kCell, v = (c >> 4) * kCell;
                        v0.x = x;
                        v0.y = static_cast<float>(sy);
                        v0.u = static_cast<uint16_t>(u * 16 + 8);
                        v0.v = static_cast<uint16_t>(v * 16 + 8);
                        v1.x = x + w;
                        v1.y = static_cast<float>(sy + kCell);
                        v1.u = static_cast<uint16_t>((u + w) * 16 + 8);
                        v1.v = static_cast<uint16_t>((v + kCell) * 16 + 8);
                        b.verts = {v0, v1};
                        bs.push_back(b);
                    }
                    x += w;
                }
                std::vector<::kernel::GsPath1Backend::StaffRollPass> passes;
                int cell = 0;
                ::manager::StaffRollTextBackend::Box box;
                if (!::kernel::GsPath1Backend::staffRollSpell(bs, kTex0, cell, passes) ||
                    !::manager::StaffRollTextBackend::layout(*p, lang, passes[0].text, passes[0].x0, passes[0].x1,
                                                             passes[0].y0, static_cast<float>(cell), kS, box)) {
                    SDL_Log("[text-samples] port credits %s: \"%s\" NOT DRAWABLE (spelt \"%s\")", lang, r.text.c_str(),
                            passes.empty() ? "" : passes[0].text.c_str());
                    continue;
                }
                const ::manager::TextRaster ras =
                    ::manager::textRasterizeCredit(box.text, lang, box.w, box.h, kS, box.capPx);
                if (!ras.valid()) {
                    SDL_Log("[text-samples] port credits %s: \"%s\" raster failed", lang, r.text.c_str());
                    continue;
                }
                if (count) {
                    ++drawn;
                    SDL_Log("[text-samples] port credits %s: y %d type %d x %.1f..%.1f \"%s\" -> \"%s\"", lang, r.y,
                            r.type, passes[0].x0, passes[0].x1, r.text.c_str(), box.text.c_str());
                }
                const int ox = static_cast<int>(std::lround(box.x0 * kS)),
                          oy = static_cast<int>(std::lround(box.y0 * kS));
                for (int py = 0; py < ras.h; ++py)
                    for (int px = 0; px < ras.w; ++px) {
                        const int X = ox + px, Y = oy + py;
                        if (X < 0 || Y < 0 || X >= kW * kS || Y >= kH * kS)
                            continue;
                        const uint8_t* s = &ras.rgba[(static_cast<size_t>(py) * ras.w + px) * 4];
                        uint8_t* d = &img[(static_cast<size_t>(Y) * kW * kS + X) * 4];
                        for (int c = 0; c < 3; ++c)
                            d[c] = static_cast<uint8_t>((s[c] * s[3] + d[c] * (255 - s[3])) / 255);
                    }
            }
            writeTextSamplePng(std::string(dir) + "/port_credits_" + lang + "_" + name + ".png", kW * kS, kH * kS, img);
        };
        for (int k = 0; k * kH < height; ++k) {
            char name[16];
            std::snprintf(name, sizeof(name), "page_%02d", k);
            page(k * kH, name, true);
        }
        page(height - (kH - kLineH), "hold", false);
        SDL_Log("[text-samples] port credits %s: %d rows, %d drawn, height %d px", lang, static_cast<int>(rows.size()),
                drawn, height);
    }
}

inline void writeTextSamples(const char* dir) {
    ::manager::textmenu::iconsReadyHook = &writeTextIconSamples;
    writeTextNumberSamples(dir);
    writeStaffRollSamples(dir);
    writePortCreditSamples(dir);
    struct Sample {
        const char* name;
        const char* lang;
        std::string key;
        int boxW, boxH;
        float scale, nominalPx;
    };
    const Sample samples[] = {
        {"en_subtitle", "en", ::manager::textCaptionKey(0x3ccb0d40u, 0), 512, 64, 2.0f, 22.0f},
        {"ja_subtitle", "ja", ::manager::textCaptionKey(0x3ccb0d40u, 0), 512, 64, 2.0f, 22.0f},
        {"ja_menu_group", "ja", ::manager::textGroupKey("ntsc.desc_50"), 320, 48, 3.0f, 16.0f},
        {"ja_menu_wrapped", "ja", ::manager::textGroupKey("lang.prompt"), 64, 48, 3.0f, 16.0f},
        {"es_subtitle_x1", "es", ::manager::textCaptionKey(0xd719a210u, 0), 512, 64, 1.0f, 22.0f},
        {"en_hint_token", "en", ::manager::textCaptionKey(0x9e6e57f2u, 0), 512, 64, 2.0f, 22.0f},
    };
    for (const Sample& s : samples) {
        const ::manager::TextPack* p = ::manager::textPack(s.lang);
        const auto it = p ? p->strings.find(s.key) : std::unordered_map<std::string, std::string>::const_iterator{};
        if (!p || it == p->strings.end()) {
            SDL_Log("[text-samples] %s: no string %s in pack %s", s.name, s.key.c_str(), s.lang);
            continue;
        }
        const ::manager::TextRaster r =
            ::manager::textRasterize(p->font, it->second, s.boxW, s.boxH, s.scale, s.nominalPx, p->outline);
        if (!r.valid()) {
            SDL_Log("[text-samples] %s: %s not drawable (the original art would draw)", s.name, s.key.c_str());
            continue;
        }
        const std::string base = std::string(dir) + "/" + s.name;
        writeTextSamplePng(base + ".png", r.w, r.h, r.rgba);
        std::vector<uint8_t> grey(r.rgba.size());
        for (size_t i = 0; i < r.rgba.size(); i += 4) {
            const int a = r.rgba[i + 3];
            for (int c = 0; c < 3; ++c)
                grey[i + c] = static_cast<uint8_t>((r.rgba[i + c] * a + 0x60 * (255 - a)) / 255);
            grey[i + 3] = 255;
        }
        writeTextSamplePng(base + "_on_grey.png", r.w, r.h, grey);
        SDL_Log("[text-samples] %s: %s %dx%d -> %s.png", s.name, s.key.c_str(), r.w, r.h, base.c_str());
    }
}

}  // namespace aom::dbg
