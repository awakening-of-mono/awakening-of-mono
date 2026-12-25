#pragma once
// Host first-start import screen (PC upgrade): host-drawn text on black, in
// iosInit's hostOpenDisc, before any of the game's memory is set up. bgfx is already up (main.cpp initialises it
// before iosInit), and the font rasteriser needs neither the boot nor a text pack; the sprite backend and the GS
// backends are not up yet, so this draws its own quads with iosInit's textured program.
#include <SDL.h>
#include "../platform/sdl_syswm_backend.h"
#include <bgfx/bgfx.h>
#include <bx/math.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../../manager/sprite/text_font_backend.h"
#include "../platform/data_location_backend.h"
#include "../platform/file_picker_backend.h"
#include "../platform/settings_backend.h"
#include "../render/render_backend.h"
#include "character_cache_backend.h"
#include "disc_import_backend.h"
#include "disc_import_strings_backend.h"
#include "gameover_pack_backend.h"

namespace kernel {
namespace disc_import {

constexpr const char* kLangCodes[6] = {"en", "fr", "de", "it", "es", "ja"};
constexpr const char* kFontLatin = "LibertinusSans-Bold.ttf";
constexpr const char* kFontJa = "MPLUSRounded1c-Medium.ttf";

inline const char* screenText(const char* key, int lang) {
    for (const StringRow& r : kStringRows)
        if (std::strcmp(r.key, key) == 0)
            return r.text[lang];
    return "";
}

inline int languageByCode(const char* code) {
    if (!code || !*code)
        return -1;
    for (int i = 0; i < 6; ++i)
        if (SDL_strncasecmp(code, kLangCodes[i], 2) == 0 && (code[2] == 0 || code[2] == '_' || code[2] == '-'))
            return i;
    return -1;
}

// text_language, then system_language (a code or a PS2 language number), then the device's, then English.
inline int screenLanguage() {
    int lang = languageByCode(platform::setting("AOM_TEXT_LANGUAGE"));
    if (lang >= 0)
        return lang;
    if (const char* v = platform::setting("AOM_SYSTEM_LANGUAGE"); v && *v) {
        lang = languageByCode(v);
        if (lang >= 0)
            return lang;
        if (v[0] >= '0' && v[0] <= '5' && v[1] == 0) {
            static const int kPs2Numbers[6] = {5, 0, 1, 4, 2, 3};  // 0 ja, 1 en, 2 fr, 3 es, 4 de, 5 it
            return kPs2Numbers[v[0] - '0'];
        }
    }
    if (SDL_Locale* locales = SDL_GetPreferredLocales()) {
        for (const SDL_Locale* l = locales; l->language; ++l) {
            lang = languageByCode(l->language);
            if (lang >= 0)
                break;
        }
        SDL_free(locales);
        if (lang >= 0)
            return lang;
    }
    return 0;
}

enum class Page {
    Choose,
    Again,  // Choose, for game data that is there but damaged
    Picking,
    Typing,
    Checking,
    Importing,
    Finishing,
    FailUnreadable,
    FailNotImage,
    FailRelease,
    FailPartial,
    FailDamaged,
    FailSpace,
    Done
};

struct ImportScreen {
    SDL_Window* window;
    bgfx::ProgramHandle prog;
    bgfx::UniformHandle sampler;
    std::function<void(const SDL_Event&)> onEvent;
    int lang = 0;

    bgfx::TextureHandle white = BGFX_INVALID_HANDLE;
    struct Text {
        bgfx::TextureHandle tex = BGFX_INVALID_HANDLE;
        float w = 0, h = 0;  // box units
    };
    std::unordered_map<std::string, Text> texts;
    float textScale = 0.0f;
    int winW = 1, winH = 1;
    float s = 1.0f;
    float rowX0 = 0, rowY0 = 0, rowX1 = 0, rowY1 = 0;

    std::atomic<Page> next{Page::Choose};
    Page shown = Page::Choose;
    enum class Fade { In, Out, Steady } fade = Fade::In;
    uint64_t fadeStart = 0;
    float fadeAlpha = 0.0f;

    std::thread worker;
    Progress progress;
    std::atomic<bool> imagesStep{false};  // Finishing's meter: the game-over images after Mono
    std::string gameData;                 // set by a successful import
    std::string typed;
    std::vector<uint8_t> glow = std::vector<uint8_t>(16, 0);
    double ringPhase = 0.0;
    double ringLast = 0.0;

    ImportScreen(SDL_Window* w, bgfx::ProgramHandle p, bgfx::UniformHandle u, std::function<void(const SDL_Event&)> ev)
        : window(w), prog(p), sampler(u), onEvent(std::move(ev)) {
        lang = screenLanguage();
        const uint32_t px = 0xFFFFFFFFu;
        white = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8,
                                      BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(&px, 4));
    }

    ~ImportScreen() {
        if (worker.joinable())
            worker.join();
        for (auto& kv : texts)
            if (bgfx::isValid(kv.second.tex))
                bgfx::destroy(kv.second.tex);
        if (bgfx::isValid(white))
            bgfx::destroy(white);
    }

    static double now() {
        return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency());
    }

    void measure() {
        SDL_GetWindowSize(window, &winW, &winH);
        if (winW < 1)
            winW = 1;
        if (winH < 1)
            winH = 1;
        s = std::min(static_cast<float>(winW) / 640.0f, static_cast<float>(winH) / 480.0f);
    }

    // A role's line height (the popup standard: 18 body and rows, 15 legend), in the Japanese font's taller line.
    float lineFor(float line) const {
        if (lang != 5)
            return line;
        const float r = manager::textLineCapRatio(kFontJa), base = manager::textLineCapRatio(kFontLatin);
        return r > 0.0f && base > 0.0f ? line * r / base : line;
    }

    // The rasterised text cropped to its ink; its size in box units. A glyph the Latin menu font lacks (a typed path in
    // another script) falls back to the Japanese font.
    Text& text(const std::string& str, float line) {
        if (textScale != s) {
            for (auto& kv : texts)
                if (bgfx::isValid(kv.second.tex))
                    bgfx::destroy(kv.second.tex);
            texts.clear();
            textScale = s;
        }
        const std::string key = std::to_string(line) + "|" + str;
        const auto it = texts.find(key);
        if (it != texts.end())
            return it->second;
        Text t;
        const float kBoxW = 500.0f, kBoxH = 240.0f;
        const float px = lineFor(line);
        manager::TextRaster r =
            manager::textRasterizeRich(lang == 5 ? kFontJa : kFontLatin, str, static_cast<int>(kBoxW),
                                       static_cast<int>(kBoxH), s, px, false, 0xFFFFFFu, false, 1.0f);
        if (!r.valid() && lang != 5)
            r = manager::textRasterizeRich(kFontJa, str, static_cast<int>(kBoxW), static_cast<int>(kBoxH), s,
                                           lineFor(line) * 1.0f, false, 0xFFFFFFu, false, 1.0f);
        if (r.valid()) {
            int x0 = r.w, x1 = -1, y0 = r.h, y1 = -1;
            for (int y = 0; y < r.h; ++y)
                for (int x = 0; x < r.w; ++x)
                    if (r.rgba[(y * r.w + x) * 4 + 3] != 0) {
                        x0 = std::min(x0, x);
                        x1 = std::max(x1, x);
                        y0 = std::min(y0, y);
                        y1 = std::max(y1, y);
                    }
            if (x1 >= x0) {
                const int w = x1 - x0 + 1, h = y1 - y0 + 1;
                std::vector<uint8_t> cropped(static_cast<size_t>(w) * h * 4);
                for (int y = 0; y < h; ++y)
                    std::memcpy(&cropped[y * w * 4], &r.rgba[(static_cast<size_t>(y0 + y) * r.w + x0) * 4], w * 4u);
                t.tex = bgfx::createTexture2D(static_cast<uint16_t>(w), static_cast<uint16_t>(h), false, 1,
                                              bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                              bgfx::copy(cropped.data(), static_cast<uint32_t>(cropped.size())));
                t.w = static_cast<float>(w) / s;
                t.h = static_cast<float>(h) / s;
            }
        }
        return texts[key] = t;
    }

    // A quad in box units (640 x 480, centred in the window); rgb in 0..1 of white, alpha as the fade.
    void quad(float x0, float y0, float x1, float y1, bgfx::TextureHandle tex, float rgb, float alpha) {
        if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
            return;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
        render::Vertex* v = reinterpret_cast<render::Vertex*>(tvb.data);
        const float ox = (static_cast<float>(winW) / s - 640.0f) * 0.5f;
        const float oy = (static_cast<float>(winH) / s - 480.0f) * 0.5f;
        auto nx = [&](float x) { return (x + ox) * s * 2.0f / static_cast<float>(winW) - 1.0f; };
        auto ny = [&](float y) { return 1.0f - (y + oy) * s * 2.0f / static_cast<float>(winH); };
        const float xa = nx(x0), xb = nx(x1), ya = ny(y0), yb = ny(y1);
        // fs_textured doubles the vertex colour (GS MODULATE), so 0x80 is identity.
        const uint32_t g = static_cast<uint32_t>(std::clamp(rgb, 0.0f, 1.0f) * 128.0f);
        const uint32_t a = static_cast<uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * 128.0f);
        const uint32_t color = (a << 24) | (g << 16) | (g << 8) | g;
        const float corners[6][4] = {{xa, ya, 0, 0}, {xb, ya, 1, 0}, {xb, yb, 1, 1},
                                     {xa, ya, 0, 0}, {xb, yb, 1, 1}, {xa, yb, 0, 1}};
        for (int i = 0; i < 6; ++i)
            v[i] = {corners[i][0], corners[i][1], 0.0f, 0.0f, 0.0f, 0.0f, corners[i][2], corners[i][3], color};
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setTexture(0, sampler, tex);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_ALPHA);
        bgfx::submit(0, prog);
    }

    void drawString(const std::string& str, float cx, float y0, float line, float alpha, float* height = nullptr) {
        Text& t = text(str, line);
        if (height)
            *height = t.h;
        if (!bgfx::isValid(t.tex))
            return;
        quad(cx - t.w * 0.5f, y0, cx + t.w * 0.5f, y0 + t.h, t.tex, 1.0f, alpha);
    }

    const char* bodyKey(Page p) const {
        switch (p) {
        case Page::Again:
            return "again";
        case Page::Checking:
            return "checking";
        case Page::Importing:
        case Page::Finishing:
            return "importing";
        case Page::FailUnreadable:
            return "unreadable";
        case Page::FailNotImage:
            return "notimage";
        case Page::FailRelease:
            return "release";
        case Page::FailPartial:
            return "partial";
        case Page::FailDamaged:
            return "damaged";
        case Page::FailSpace:
            return "space";
        default:
            return "choose";
        }
    }

    const char* rowKey(Page p) const {
        switch (p) {
        case Page::Choose:
        case Page::Again:
            return "chooseRow";
        case Page::Importing:
            return "cancel";
        case Page::FailUnreadable:
        case Page::FailNotImage:
        case Page::FailRelease:
        case Page::FailPartial:
        case Page::FailDamaged:
        case Page::FailSpace:
            return "back";
        default:
            return nullptr;
        }
    }

    // The game's Now Loading ring (drawNowLoadingIndicator's geometry and timing): 16 plus marks at radius 20; 30
    // steps a second, each lighting the next mark at 255 and dimming every mark by 16.
    void drawRing(float cy, float alpha) {
        const double t = now();
        double phase = ringPhase + std::min(t - ringLast, 0.1) * 30.0;
        ringLast = t;
        for (int n = static_cast<int>(ringPhase) + 1; n <= static_cast<int>(phase); ++n) {
            for (uint8_t& g : glow)
                g = static_cast<uint8_t>(std::max(0, g - 16));
            glow[n % 16] = 255;
        }
        ringPhase = phase;
        if (ringPhase >= 16.0)
            ringPhase = std::fmod(ringPhase, 16.0);
        for (int i = 0; i < 16; ++i) {
            const float a = static_cast<float>(i) * 6.2831855f / 16.0f;
            const float x = 320.0f + std::cos(a) * 20.0f, y = cy + std::sin(a) * 20.0f;
            const float g = static_cast<float>(glow[i]) / 255.0f;
            quad(x - 1.0f, y - 0.45f, x + 1.0f, y + 0.45f, white, g, alpha);
            quad(x - 0.45f, y - 1.0f, x + 0.45f, y + 1.0f, white, g, alpha);
        }
    }

    void draw(float alpha, double pulseTime) {
        measure();
        bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000FFu, 1.0f, 0);
        bgfx::setViewRect(0, 0, 0, bgfx::BackbufferRatio::Equal);
        bgfx::setViewTransform(0, nullptr, nullptr);
        bgfx::touch(0);

        const Page p = shown;
        const float kBody = 18.0f, kRow = 18.0f, kGap = 14.0f, kRowsGap = 6.0f;
        const std::string body = screenText(bodyKey(p), lang);
        const float bodyH = text(body, kBody).h;
        float total = bodyH;
        const bool ring = p == Page::Checking;
        const bool meter = p == Page::Importing || p == Page::Finishing;
        const bool typing = p == Page::Typing;
        const char* const rowName = rowKey(p);
        const std::string row = rowName ? screenText(rowName, lang) : std::string();
        const float pctH = meter ? text("100%", 15.0f).h : 0.0f;
        const float rowH = rowName ? text(row, kRow).h : 0.0f;
        const std::string typedLine = typed.empty() ? std::string(" ") : typed;
        const float typedH = typing ? std::max(text(typedLine, 15.0f).h, 15.0f) : 0.0f;
        if (ring)
            total += kGap + 48.0f;
        if (meter)
            total += kGap + 4.0f + 7.0f + pctH;
        if (typing)
            total += kGap + typedH;
        if (rowName)
            total += kGap + kRowsGap + rowH;
        float y = 240.0f - total * 0.5f;
        drawString(body, 320.0f, y, kBody, alpha);
        y += bodyH;
        if (ring) {
            y += kGap;
            drawRing(y + 24.0f, alpha);
            y += 48.0f;
        }
        if (meter) {
            y += kGap;
            const uint64_t total64 = std::max<uint64_t>(progress.total.load(), 1);
            const double frac =
                p == Page::Finishing && !imagesStep.load()
                    ? 1.0
                    : std::min(1.0, static_cast<double>(progress.done.load()) / static_cast<double>(total64));
            const float x0 = 170.0f, x1 = 470.0f;
            quad(x0, y, x1, y + 4.0f, white, 0.18f, alpha);
            quad(x0, y, x0 + (x1 - x0) * static_cast<float>(frac), y + 4.0f, white, 1.0f, alpha);
            y += 4.0f + 7.0f;
            const std::string pct = std::to_string(static_cast<int>(frac * 100.0 + 1e-9)) + "%";
            drawString(pct, 320.0f, y, 15.0f, alpha);
            y += pctH;
        }
        if (typing) {
            y += kGap;
            drawString(typedLine, 320.0f, y, 15.0f, alpha);
            y += typedH;
        }
        rowX0 = rowY0 = rowX1 = rowY1 = 0.0f;
        if (rowName) {
            y += kGap + kRowsGap;
            // The selected row pulses as the game's do; the period is the mockup's.
            const double t = pulseTime / 1.1;
            const double tri = std::abs(std::fmod(t, 2.0) - 1.0);
            const float pulse = static_cast<float>(0.5 - 0.5 * std::cos(tri * 3.14159265));
            const float rowAlpha = 0.45f + 0.55f * pulse;
            Text& t2 = text(row, kRow);
            drawString(row, 320.0f, y, kRow, alpha * rowAlpha);
            const float ox = (static_cast<float>(winW) / s - 640.0f) * 0.5f;
            const float oy = (static_cast<float>(winH) / s - 480.0f) * 0.5f;
            const float halfW = t2.w * 0.5f + 11.0f;
            rowX0 = (320.0f - halfW + ox) * s;
            rowX1 = (320.0f + halfW + ox) * s;
            rowY0 = (y - 2.0f + oy) * s;
            rowY1 = (y + rowH + 2.0f + oy) * s;
        }
    }

    void setPageFromWorker(Page p) { next.store(p); }

    void reset() {
        if (worker.joinable())
            worker.join();
        progress.cancel.store(false);
        imagesStep.store(false);
        progress.done.store(0);
        progress.total.store(0);
    }

    // Checks, the copy, Mono, then the game-over images, on the worker thread.
    void runImport(ImageFile&& file) {
        setPageFromWorker(Page::Checking);
        if (!file.readable()) {
            SDL_Log("[import] the file cannot be read: %s", std::strerror(errno));
            setPageFromWorker(Page::FailUnreadable);
            return;
        }
        const ReadFn read = [&file](uint64_t off, void* dst, size_t n) { return file.read(off, dst, n); };
        Inspection in = inspect(read);
        Status st = in.status;
        if (st == Status::Ok)
            st = checkSpace(in, platform::dataRoot());
        SDL_Log("[import] checked: %s", statusName(st));
        if (st != Status::Ok) {
            fail(st);
            return;
        }
        setPageFromWorker(Page::Importing);
        st = importImage(read, in, platform::dataRoot(), progress);
        SDL_Log("[import] copied: %s", statusName(st));
        if (st == Status::Cancelled) {
            setPageFromWorker(Page::Choose);
            return;
        }
        if (st != Status::Ok) {
            fail(st);
            return;
        }
        setPageFromWorker(Page::Finishing);
        const std::string nico = NicoOverlay::u8s(platform::dataRoot() / kGameDataFolder / "NICO.DAT");
        characterCacheBuildNow(nico, NicoOverlay::charactersDir());
        gameover::installFromDisc(nico, gameover::cacheDir(), [this](size_t done, size_t total) {
            progress.total.store(total);
            progress.done.store(done);
            imagesStep.store(true);
        });
        gameData = NicoOverlay::u8s(platform::dataRoot() / kGameDataFolder);
        setPageFromWorker(Page::Done);
    }

    void fail(Status st) {
        Page p = Page::FailDamaged;
        switch (st) {
        case Status::NotImage:
            p = Page::FailNotImage;
            break;
        case Status::WrongRelease:
            p = Page::FailRelease;
            break;
        case Status::Partial:
            p = Page::FailPartial;
            break;
        case Status::NoSpace:
            p = Page::FailSpace;
            break;
        default:
            break;
        }
        setPageFromWorker(p);
    }

    void startPick() {
        reset();
        next.store(Page::Picking);
        void* owner = nullptr;
#ifdef _WIN32
        SDL_SysWMinfo wmi;
        SDL_VERSION(&wmi.version);
        if (SDL_GetWindowWMInfo(window, &wmi))
            owner = wmi.info.win.window;
#endif
        worker = std::thread([this, owner] {
            struct Pick {
                platform::PickResult result;
                std::atomic<bool> done{false};
            };
            const auto pick = std::make_shared<Pick>();
            std::thread([pick, title = std::string(screenText("chooseRow", lang)), owner] {
                pick->result = platform::pickGameImage(title.c_str(), owner);
                pick->done = true;
            }).detach();
            while (!pick->done) {
                if (progress.cancel)
                    return;  // the window was closed: the game does not wait for the dialog
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            const platform::PickResult& r = pick->result;
            if (r.kind == platform::PickKind::Picked)
                runImport(r.file ? ImageFile(r.file) : ImageFile(r.path));
            else if (r.kind == platform::PickKind::Refused)
                setPageFromWorker(Page::FailUnreadable);
            else if (r.kind == platform::PickKind::TypePath)
                setPageFromWorker(Page::Typing);
            else
                setPageFromWorker(Page::Choose);
        });
    }

    void startImport(const std::string& path) {
        reset();
        worker = std::thread([this, path] { runImport(ImageFile(path)); });
    }

    void activateRow(Page p) {
        switch (p) {
        case Page::Choose:
        case Page::Again:
            startPick();
            break;
        case Page::Importing:
            progress.cancel.store(true);
            break;
        case Page::FailUnreadable:
        case Page::FailNotImage:
        case Page::FailRelease:
        case Page::FailPartial:
        case Page::FailDamaged:
        case Page::FailSpace:
            next.store(Page::Choose);
            break;
        default:
            break;
        }
    }

    // Returns false when the window is closed.
    bool handleEvents() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            onEvent(e);
            if (e.type == SDL_QUIT)
                return false;
            const bool settled = fade == Fade::Steady && shown == next.load();
            if (shown == Page::Typing) {
                if (e.type == SDL_TEXTINPUT && settled) {
                    typed += e.text.text;
                } else if (e.type == SDL_KEYDOWN && settled) {
                    if (e.key.keysym.sym == SDLK_BACKSPACE && !typed.empty()) {
                        size_t n = typed.size() - 1;
                        while (n > 0 && (static_cast<uint8_t>(typed[n]) & 0xC0) == 0x80)
                            --n;
                        typed.resize(n);
                    } else if (e.key.keysym.sym == SDLK_ESCAPE) {
                        next.store(Page::Choose);
                    } else if ((e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) &&
                               !typed.empty()) {
                        startImport(typed);
                    }
                }
                continue;
            }
            if (!settled || !rowKey(shown))
                continue;
            bool activate = false;
            if (e.type == SDL_KEYDOWN) {
                const SDL_Keycode k = e.key.keysym.sym;
                activate = k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE ||
                           (k == SDLK_ESCAPE && rowKey(shown) != std::string("chooseRow"));
            } else if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                activate = e.cbutton.button == SDL_CONTROLLER_BUTTON_A ||
                           (e.cbutton.button == SDL_CONTROLLER_BUTTON_B && rowKey(shown) != std::string("chooseRow"));
            } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                const float mx = static_cast<float>(e.button.x), my = static_cast<float>(e.button.y);
                activate = mx >= rowX0 && mx <= rowX1 && my >= rowY0 && my <= rowY1;
            }
            if (activate)
                activateRow(shown);
        }
        return true;
    }

    // One frame of the fade state machine. -> false when the screen is over.
    bool frame(double tNow) {
        const Page target = next.load();
        const double kFade = 0.2;
        if (fade == Fade::Steady && target != shown) {
            fade = Fade::Out;
            fadeStart = static_cast<uint64_t>(tNow * 1e6);
        }
        const double elapsed = tNow - static_cast<double>(fadeStart) * 1e-6;
        if (fade == Fade::Out) {
            fadeAlpha = static_cast<float>(1.0 - std::min(elapsed / kFade, 1.0));
            if (elapsed >= kFade) {
                if (target == Page::Done)
                    return false;
                shown = target;
                if (shown == Page::Typing)
                    SDL_StartTextInput();
                else
                    SDL_StopTextInput();
                fade = Fade::In;
                fadeStart = static_cast<uint64_t>(tNow * 1e6);
            }
        } else if (fade == Fade::In) {
            fadeAlpha = static_cast<float>(std::min(elapsed / kFade, 1.0));
            if (elapsed >= kFade)
                fade = Fade::Steady;
        } else {
            fadeAlpha = 1.0f;
        }
        return true;
    }

    bool run(const char* testImage) {
        const double t0 = now();
        ringLast = t0;
        fadeStart = static_cast<uint64_t>(t0 * 1e6);
        bool started = false;
        for (;;) {
            if (!handleEvents()) {
                progress.cancel.store(true);
                return false;
            }
            const double t = now();
            if (!frame(t))
                return true;
            if (testImage && !started && fade == Fade::Steady && (shown == Page::Choose || shown == Page::Again)) {
                started = true;
                startImport(testImage);
            }
            draw(fadeAlpha, t - t0);
            bgfx::frame();
        }
    }

    // AOM_IMPORT_TEST_SHOTS: every page in every language to dir, then the end of the run.
    void shots(const char* dir) {
        static const struct {
            Page page;
            const char* name;
        } kPages[] = {{Page::Choose, "choose"},
                      {Page::Checking, "checking"},
                      {Page::Importing, "importing"},
                      {Page::Finishing, "finishing"},
                      {Page::FailUnreadable, "unreadable"},
                      {Page::FailNotImage, "notimage"},
                      {Page::FailRelease, "release"},
                      {Page::FailPartial, "partial"},
                      {Page::FailDamaged, "damaged"},
                      {Page::FailSpace, "space"},
                      {Page::Again, "again"}};
        progress.total.store(100);
        progress.done.store(62);
        for (int l = 0; l < 6; ++l) {
            lang = l;
            for (const auto& page : kPages) {
                shown = page.page;
                next.store(page.page);
                fade = Fade::Steady;
                fadeAlpha = 1.0f;
                for (int f = 0; f < 4; ++f) {
                    SDL_Event e;
                    while (SDL_PollEvent(&e))
                        onEvent(e);
                    draw(1.0f, 1.1 + static_cast<double>(f) * 1.0 / 30.0);
                    if (f == 2) {
                        const std::string path = std::string(dir) + "/" + kLangCodes[l] + "_" + page.name + ".png";
                        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path.c_str());
                    }
                    bgfx::frame();
                }
                for (int f = 0; f < 3; ++f) {
                    bgfx::touch(0);
                    bgfx::frame();
                }
            }
        }
    }
};

// The game data when disc_dir gives none: a completed folder in the data location, else the screen. `damaged`: the
// data that is there has no usable modules, so the folder is not taken and the screen says so.
// -> the folder (UTF-8), or empty when the window was closed. The disc_dir setting is written on import.
inline std::string ensureGameData(SDL_Window* window, bgfx::ProgramHandle prog, bgfx::UniformHandle sampler,
                                  bool damaged, std::function<void(const SDL_Event&)> onEvent) {
    const std::filesystem::path done = platform::dataRoot() / kGameDataFolder;
    std::error_code ec;
    if (!damaged && std::filesystem::is_regular_file(done / "NICO.DAT", ec)) {
        const std::string found = NicoOverlay::u8s(done);
        platform::SettingsBackend::get().save("disc_dir", found);
        return found;
    }
    // A copy cut off by a kill or a power loss: its bytes would count against the space check of the next import.
    const std::filesystem::path partial = platform::dataRoot() / kGameDataTemp;
    if (std::filesystem::exists(partial, ec)) {
        std::filesystem::remove_all(partial, ec);
        std::fprintf(stderr, "[import] discarded an unfinished import%s%s\n", ec ? ": " : "",
                     ec ? ec.message().c_str() : "");
    }
    ImportScreen screen(window, prog, sampler, std::move(onEvent));
    if (damaged) {
        screen.shown = Page::Again;
        screen.next.store(Page::Again);
    }
    if (const char* d = std::getenv("AOM_IMPORT_TEST_SHOTS"); d && *d) {
        screen.shots(d);
        return {};
    }
    if (!screen.run(std::getenv("AOM_IMPORT_TEST_IMAGE")))
        return {};
    if (!screen.gameData.empty())
        platform::SettingsBackend::get().save("disc_dir", screen.gameData);
    return screen.gameData;
}

}  // namespace disc_import
}  // namespace kernel
