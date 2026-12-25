#pragma once
// Mods step 10: the game side of the Lua input, screen, sound and text
// tables (mod_interface_lua_backend.cpp), in main.cpp's unity build. No ported body
// changes. Input reads the pad driver's buttons (AOM_PAD_SCRIPT's presses included) without taking them from the
// game. What mods draw is drawn each frame by a host script object, through the host menus' font text and quads, on a
// display-list layer over the HUD, in screen units mapped onto the game's display. Game sound effects go through
// sePlaySystemSound; a mod's own files through kernel/sound/mod_sound_backend.h. Game text is the font-text packs'
// strings (text_font_backend.h), set by key.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "../pad/pad_backend.h"
#include "../sound/mod_sound_backend.h"
#include "mod_interface_lua_backend.h"

namespace gamecore {
namespace mod_interface {

using ::kernel::platform::ModScreenItem;
namespace mui = ::manager::menuui;

constexpr float kScreenH = 720.0f;
constexpr std::uint32_t kLayer = 12;  // DrawCtx::dl: over the HUD's sprite-menu layers

struct Screen {
    std::vector<ModScreenItem> items;
    unsigned gen = 0;       // the drawing script object in force; an older one ends
    unsigned beat = 0;      // frames it has drawn
    unsigned beatSeen = 0;  // beat at the last screenSet
    int quiet = 0;          // screenSets since the beat last moved
    bool started = false;
    unsigned sets = 0, spawnedAt = 0;  // screenSet calls, and the call that last started a script object
    unsigned frames = 0;               // frames drawn with something on the list
    unsigned texts = 0, textsDrawn = 0, rects = 0, lines = 0;  // since the last report
};
inline Screen& screen() {
    static Screen s;
    return s;
}

inline std::uint16_t padDown(int port) {
    if (port < 0 || port >= ::kernel::PAD_MAX_PADS)
        return 0;
    const ::kernel::PadSysRecord* r = reinterpret_cast<const ::kernel::PadSysRecord*>(::kernel::padSysGet(port, 0));
    return static_cast<std::uint16_t>(r->buttons[0] | (r->buttons[1] << 8));
}

inline bool screenWidth(float& w) {
    mui::DisplayMap dm;
    if (!mui::displayMap(dm))
        return false;
    w = kScreenH * dm.vw / dm.vh;
    return true;
}

// An untextured quad (four corners in sprite coordinates), as mui::drawFill draws a rectangle.
inline void drawQuad(const float* quad, std::uint32_t rgb, float alpha) {
    if (alpha <= 0.0f)
        return;
    ::manager::Sprite s = mui::quadSprite(1.0f);
    s.red = static_cast<std::uint8_t>(rgb >> 16);
    s.green = static_cast<std::uint8_t>(rgb >> 8);
    s.blue = static_cast<std::uint8_t>(rgb);
    s.alpha = 0x80;
    s.fade = std::clamp(alpha * 0.5f, 0.0f, 1.0f);  // an untextured quad doubles its alpha
    ++::manager::getSpriteBackend().autofitExempt;
    ::kernel::iosDlPushLayer(static_cast<std::int32_t>(kLayer) + 25);
    ::manager::getSpriteBackend().draw(s, BGFX_INVALID_HANDLE, quad);
    ::kernel::iosDlPopLayer();
    --::manager::getSpriteBackend().autofitExempt;
}

inline void drawAll() {
    Screen& sc = screen();
    if (sc.items.empty())
        return;
    mui::DisplayMap dm;
    if (!mui::displayMap(dm))
        return;
    const float W = kScreenH * dm.vw / dm.vh;
    auto SX = [&](float x) { return (x / W - 0.5f) * dm.fbW; };
    auto SY = [&](float y) { return (y / kScreenH - 0.5f) * dm.fbH; };
    mui::DrawCtx ctx;
    ctx.dl = kLayer;
    auto line = [&](float x1, float y1, float x2, float y2, float width, std::uint32_t rgb, float alpha) {
        const float dx = x2 - x1, dy = y2 - y1, len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0f)
            return;
        const float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
        const float q[8] = {SX(x1 + nx), SY(y1 + ny), SX(x2 + nx), SY(y2 + ny),
                            SX(x2 - nx), SY(y2 - ny), SX(x1 - nx), SY(y1 - ny)};
        drawQuad(q, rgb, alpha);
    };
    for (const ModScreenItem& it : sc.items) {
        switch (it.kind) {
        case ModScreenItem::Text: {
            const mui::Align a = it.align == 1   ? mui::Align::Centre
                                 : it.align == 2 ? mui::Align::Right
                                                 : mui::Align::Left;
            const float lineH = it.size / kScreenH * dm.fbH;
            std::size_t start = 0;
            for (int row = 0;; ++row) {
                const std::size_t nl = it.text.find('\n', start);
                const std::string part =
                    it.text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
                ++sc.texts;
                if (part.empty() || mui::drawText(part, SX(it.x), SY(it.y + it.size * (row + 0.5f)), lineH, it.rgb, a,
                                                  it.alpha, ctx) > 0.0f)
                    ++sc.textsDrawn;
                if (nl == std::string::npos)
                    break;
                start = nl + 1;
            }
            break;
        }
        case ModScreenItem::Rect:
            ++sc.rects;
            if (it.fill) {
                const float q[8] = {SX(it.x),         SY(it.y),         SX(it.x + it.x2), SY(it.y),
                                    SX(it.x + it.x2), SY(it.y + it.y2), SX(it.x),         SY(it.y + it.y2)};
                drawQuad(q, it.rgb, it.alpha);
            } else {
                const float x0 = it.x, y0 = it.y, x1 = it.x + it.x2, y1 = it.y + it.y2, h = it.width * 0.5f;
                line(x0 - h, y0, x1 + h, y0, it.width, it.rgb, it.alpha);
                line(x0 - h, y1, x1 + h, y1, it.width, it.rgb, it.alpha);
                line(x0, y0 + h, x0, y1 - h, it.width, it.rgb, it.alpha);
                line(x1, y0 + h, x1, y1 - h, it.width, it.rgb, it.alpha);
            }
            break;
        case ModScreenItem::Line:
            ++sc.lines;
            line(it.x, it.y, it.x2, it.y2, it.width, it.rgb, it.alpha);
            break;
        }
    }
    if (sc.frames++ % 300 == 0) {
        std::fprintf(stderr,
                     "[mod-screen] frame %u with mod drawing: %u text line(s) (%u drawn in the font), %u rect(s), %u "
                     "line(s) since the last report; screen %.0f x 720 on a %.0f x %.0f display, framebuffer %.0f x "
                     "%.0f\n",
                     sc.frames, sc.texts, sc.textsDrawn, sc.rects, sc.lines, W, dm.vw, dm.vh, dm.fbW, dm.fbH);
        std::fflush(stderr);
        sc.texts = sc.textsDrawn = sc.rects = sc.lines = 0;
    }
}

// The host script object: draws the list each frame until a newer one takes over.
inline void drawEntry(void*) {
    const unsigned gen = screen().gen;
    while (gen == screen().gen) {
        ++screen().beat;
        drawAll();
        scrRun();
    }
}

inline void screenSet(std::vector<ModScreenItem>&& items) {
    Screen& sc = screen();
    sc.items = std::move(items);
    ++sc.sets;
    if (sc.beat != sc.beatSeen) {
        sc.beatSeen = sc.beat;
        sc.quiet = 0;
    } else if (sc.started) {
        ++sc.quiet;
    }
    // None yet, or the last one stopped drawing (the game ends every script object when it changes mode): a new one,
    // at most once a second, as a paused game holds script objects without ending them.
    if (!sc.items.empty() && (!sc.started || (sc.quiet > 3 && sc.sets - sc.spawnedAt >= 60))) {
        ++sc.gen;
        sc.started = true;
        sc.quiet = 0;
        sc.spawnedAt = sc.sets;
        std::fprintf(stderr, "[mod-screen] drawing script object %u started\n", sc.gen);
        ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&drawEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                      0x8000, 0, 8, nullptr);
    }
}

// The SeList symbol holds the address of the effect's record, which sePlaySystemSound takes, as the host menus play
// theirs (menuui::playSound).
inline bool playSe(const std::string& name, std::string& err) {
    const std::uint32_t at = name.compare(0, 7, "SeList_") == 0 ? ::kernel::xff_import::resolveImport(name.c_str()) : 0;
    const std::uint32_t node = at != 0 ? ::kernel::xff_import::rd32(at) : 0;
    if (node == 0) {
        err = "no sound effect named '" + name + "' (a SeList name such as \"SeList_decide\")";
        return false;
    }
    const std::int32_t r = ::manager::sePlaySystemSound(static_cast<std::int32_t>(node));
    std::fprintf(stderr, "[mod-sound] sound effect %s: record 0x%08x, sePlaySystemSound -> player 0x%08x\n",
                 name.c_str(), node, static_cast<unsigned>(r));
    return true;
}

inline int playFile(const std::filesystem::path& file, float volume, bool loop, std::string& err) {
    return ::kernel::modsound::play(file, volume, loop, err);
}

inline std::string textLang() {
    return mui::menuTextLanguage();
}

inline bool textGet(const std::string& lang, const std::string& key, std::string& out) {
    const ::manager::TextPack* p = ::manager::textPack(lang);
    if (p == nullptr)
        return false;
    const auto it = p->strings.find(key);
    if (it == p->strings.end())
        return false;
    out = it->second;
    return true;
}

inline void textSet(const std::string& lang, const std::string& key, const std::string* text) {
    if (!::manager::textSetModString(lang, key, text))
        std::fprintf(stderr, "[mod-text] no text pack for '%s': %s not set\n", lang.c_str(), key.c_str());
}

inline void textFind(const std::string& lang, const std::string& needle, std::size_t max,
                     std::vector<std::pair<std::string, std::string>>& out) {
    const ::manager::TextPack* p = ::manager::textPack(lang);
    if (p == nullptr)
        return;
    auto lower = [](std::string s) {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string n = lower(needle);
    for (const auto& [k, v] : p->strings)
        if (lower(v).find(n) != std::string::npos)
            out.emplace_back(k, v);
    std::sort(out.begin(), out.end());
    if (out.size() > max)
        out.resize(max);
}

inline void start() {
    static ::kernel::platform::ModInterfaceHost h;
    h.padDown = &padDown;
    h.screenWidth = &screenWidth;
    h.screenSet = &screenSet;
    h.playSe = &playSe;
    h.playFile = &playFile;
    h.stopSound = &::kernel::modsound::stop;
    h.soundPlaying = &::kernel::modsound::playing;
    h.textGet = &textGet;
    h.textSet = &textSet;
    h.textLanguage = &textLang;
    h.textFind = &textFind;
    ::kernel::platform::modInterfaceSetHost(&h);
}

}  // namespace mod_interface
}  // namespace gamecore
