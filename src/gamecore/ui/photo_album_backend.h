#pragma once
// The photo album (PC feature, setting photo_album): the Gallery popup with
// the tabs Extras / My Photos / Favourites, a fixed 4 x 3 thumbnail grid per page, the full view, the slideshow, the
// delete question and favourites, laid out as the approved mockup (dev/aom_photo_pngs/photo_album_canvas). Built from
// the menus' own pieces: the window, text, legend and cursor of menu_widgets_backend.h, read from the Options menu's
// resident definition as photo mode's panel reads them (photoPanel::art), and the Options page-edge arrow. Its items
// come through Source: Extras the game's 33 Gallery pictures (photo_album_gallery_backend.h; numbered placeholders
// when opened by the test hook), My Photos and Favourites the photo index (step 1).
// It draws on a view of its own over the presented frame (link/bridges/photo_album.h), as the photo panel does.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../../kernel/pad/pad.h"
#include "../../kernel/platform/photo_album_entry_backend.h"
#include "../../kernel/platform/photo_index_backend.h"
#include "../../manager/input/menu_back_button_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "options_ui_backend.h"
#include "pause_save_ui_backend.h"
#include "photo_panel_backend.h"

namespace gamecore {
namespace photoAlbum {

namespace mui = ::manager::menuui;
namespace ou = optionsUi;
namespace PB = ::kernel::PadButton;

// ---- the items ----

// One picture: its thumbnail (invalid: drawn as a numbered placeholder with `label`, or as the empty slot while
// `loading`), its width over its height, and whether it is a favourite.
struct Item {
    bgfx::TextureHandle thumb = BGFX_INVALID_HANDLE;
    float aspect = 4.0f / 3.0f;
    bool favourite = false;
    bool loading = false;
    std::string label;
};

// Where a tab's pictures come from, newest first. full() may load on demand and may return the thumbnail. tick()
// runs once a frame of the album's input (`shown`: its tab is the one shown); the album does not close while busy().
class Source {
public:
    virtual ~Source() = default;
    virtual void tick(bool) {}
    virtual bool busy() { return false; }
    virtual int count() = 0;
    virtual Item item(int i) = 0;
    virtual bgfx::TextureHandle full(int i) = 0;
    virtual bool canFavourite() const { return false; }
    virtual bool canDelete() const { return false; }
    virtual void toggleFavourite(int) {}
    virtual void remove(int) {}
};

// The album's textures are destroyed at the next GP pass's draw (destroyPending, link/bridges/photo_album.h), once
// the draw kept to submit again on the display frames between passes no longer holds them. Never freed: a source's
// destructor may run at exit.
inline std::vector<bgfx::TextureHandle>& pendingDestroy() {
    static auto* const q = new std::vector<bgfx::TextureHandle>;
    return *q;
}
inline void destroyLater(bgfx::TextureHandle& t) {
    if (bgfx::isValid(t))
        pendingDestroy().push_back(t);
    t = BGFX_INVALID_HANDLE;
}
inline void destroyPending() {
    for (const bgfx::TextureHandle t : pendingDestroy())
        bgfx::destroy(t);
    pendingDestroy().clear();
}

inline bgfx::TextureHandle upload(const std::vector<std::uint8_t>& rgba, std::uint32_t w, std::uint32_t h) {
    if (w == 0 || h == 0 || w > 4096 || h > 4096 || rgba.size() < static_cast<std::size_t>(w) * h * 4)
        return BGFX_INVALID_HANDLE;
    return bgfx::createTexture2D(static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h), false, 1,
                                 bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                 bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size())));
}

// My Photos and Favourites: the photo index (kernel/platform/photo_index_backend.h), newest first. A thumbnail is
// made a texture the first time it is drawn; a photo when it is viewed, the last three kept.
class IndexSource : public Source {
public:
    IndexSource() { refresh(); }
    ~IndexSource() override {
        for (Tex& t : tex_)
            drop(t, true);
    }
    int count() override { return static_cast<int>(entries_.size()); }
    Item item(int i) override {
        const ::kernel::photo_index::Entry& e = entries_[static_cast<std::size_t>(i)];
        Tex& t = tex_[static_cast<std::size_t>(i)];
        if (!t.triedThumb) {
            t.triedThumb = true;
            std::vector<std::uint8_t> rgba;
            std::uint32_t w = 0, h = 0;
            if (::kernel::photo_index::loadThumbnail(e.file, rgba, w, h))
                t.thumb = upload(rgba, w, h);
            else
                SDL_Log("[photo-album] %s has no thumbnail", e.file.c_str());
        }
        Item it;
        it.thumb = t.thumb;
        it.aspect = e.h != 0 ? static_cast<float>(e.w) / static_cast<float>(e.h) : 4.0f / 3.0f;
        it.favourite = e.favourite;
        it.label = e.taken;
        return it;
    }
    bgfx::TextureHandle full(int i) override {
        Tex& t = tex_[static_cast<std::size_t>(i)];
        if (!bgfx::isValid(t.full) && !t.triedFull) {
            t.triedFull = true;
            std::vector<std::uint8_t> rgba;
            std::uint32_t w = 0, h = 0;
            if (::kernel::photo_index::loadPhoto(entries_[static_cast<std::size_t>(i)].file, rgba, w, h))
                t.full = upload(rgba, w, h);
            recent_.push_back(i);
            while (recent_.size() > 3) {
                drop(tex_[static_cast<std::size_t>(recent_.front())], false);
                recent_.erase(recent_.begin());
            }
        }
        return bgfx::isValid(t.full) ? t.full : t.thumb;
    }
    bool canFavourite() const override { return true; }
    bool canDelete() const override { return true; }
    void toggleFavourite(int i) override {
        ::kernel::photo_index::toggleFavourite(entries_[static_cast<std::size_t>(i)].file);
        entries_[static_cast<std::size_t>(i)].favourite ^= true;
    }
    void remove(int i) override {
        ::kernel::photo_index::remove(entries_[static_cast<std::size_t>(i)].file);
        refresh();
    }

private:
    struct Tex {
        bgfx::TextureHandle thumb = BGFX_INVALID_HANDLE, full = BGFX_INVALID_HANDLE;
        bool triedThumb = false, triedFull = false;
    };
    static void drop(Tex& t, bool thumbToo) {
        destroyLater(t.full);
        t.triedFull = false;
        if (thumbToo)
            destroyLater(t.thumb);
    }
    void refresh() {
        for (Tex& t : tex_)
            drop(t, true);
        entries_ = ::kernel::photo_index::list();
        tex_.assign(entries_.size(), Tex{});
        recent_.clear();
    }
    std::vector<::kernel::photo_index::Entry> entries_;
    std::vector<Tex> tex_;
    std::vector<int> recent_;
};

// The game's 33 Gallery pictures as numbered placeholders: the album opened by the test hook, outside a menu's frame.
constexpr int kGalleryPictures = 33;  // titleGalleryRecords
class ExtrasPlaceholderSource : public Source {
public:
    int count() override { return kGalleryPictures; }
    Item item(int i) override {
        Item it;
        it.label = ou::fill(ou::tr("album_extra_n"), "n", std::to_string(i + 1));
        return it;
    }
    bgfx::TextureHandle full(int) override { return BGFX_INVALID_HANDLE; }
};

// ---- the favourite mark ----

// A flat five-pointed star (the mockup's), white where covered: drawn in the menu's lit colour by `ink` baked in.
inline bgfx::TextureHandle starTexture(std::uint32_t ink) {
    static bgfx::TextureHandle s_tex = BGFX_INVALID_HANDLE;
    static std::uint32_t s_ink = 0;
    if (bgfx::isValid(s_tex) && s_ink == ink)
        return s_tex;
    destroyLater(s_tex);
    s_ink = ink;
    constexpr int N = 96;
    constexpr float kScale = N / 24.0f;
    static const float kPts[10][2] = {{12.0f, 2.5f},  {14.9f, 8.6f}, {21.5f, 9.4f}, {16.6f, 14.0f}, {17.9f, 20.6f},
                                      {12.0f, 17.3f}, {6.1f, 20.6f}, {7.4f, 14.0f}, {2.5f, 9.4f},   {9.1f, 8.6f}};
    auto inside = [&](float x, float y) {
        bool in = false;
        for (int i = 0, j = 9; i < 10; j = i++) {
            const float xi = kPts[i][0] * kScale, yi = kPts[i][1] * kScale;
            const float xj = kPts[j][0] * kScale, yj = kPts[j][1] * kScale;
            if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
                in = !in;
        }
        return in;
    };
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(N) * N * 4);
    constexpr int kSub = 4;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            int n = 0;
            for (int j = 0; j < kSub; ++j)
                for (int i = 0; i < kSub; ++i)
                    n += inside(x + (i + 0.5f) / kSub, y + (j + 0.5f) / kSub) ? 1 : 0;
            std::uint8_t* const o = &rgba[(static_cast<std::size_t>(y) * N + x) * 4];
            o[0] = static_cast<std::uint8_t>(ink >> 16);
            o[1] = static_cast<std::uint8_t>(ink >> 8);
            o[2] = static_cast<std::uint8_t>(ink);
            o[3] = static_cast<std::uint8_t>(std::lround(255.0f * static_cast<float>(n) / (kSub * kSub)));
        }
    s_tex =
        bgfx::createTexture2D(N, N, false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                              bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size())));
    return s_tex;
}

// ---- state ----

enum class Screen { Grid, View, Slide, Confirm };
constexpr int kTabs = 3, kCols = 4, kRows = 3, kPerPage = kCols * kRows;
inline const char* const kTabKeys[kTabs] = {"album_tab_extras", "album_tab_photos", "album_tab_favourites"};

struct State {
    bool open = false;
    int tab = 0, sel = 0;
    Screen screen = Screen::Grid;
    Screen confirmFrom = Screen::Grid;
    int confirmChoice = 1;  // 0 Yes, 1 No
    bool hidden = false;    // the full view's legend, arrows and mark hidden (R3)
    // The slideshow: the shown entry, the one fading out, and when the fade began / the next one is due.
    int slideIdx = 0, slidePrev = 0;
    Uint32 slideFadeAt = 0, slideNextAt = 0;
    std::shared_ptr<Source> extras, photos;
    void (*closed)() = nullptr;
    mui::MenuInputReader reader;
    std::uint16_t was = 0;  // the extra buttons (Square, Select, R3) last frame
    float t = 0.0f, closeAt = -1.0f;
};
inline State& state() {
    static State* const s = new State;  // never destroyed: its textures outlive bgfx at exit
    return *s;
}

// HOST CHOICE: the mockup's slideshow, a picture every 4 s with a 0.9 s crossfade.
constexpr Uint32 kSlideMs = 4000, kSlideFadeMs = 900;

inline Source* sourceOf(int tab) {
    State& s = state();
    return tab == 0 ? s.extras.get() : s.photos.get();
}
inline bool photosTab() {
    return state().tab != 0;
}

// The tab's entries as indices into its source: Favourites the favourite photos.
inline std::vector<int> entries() {
    const State& s = state();
    std::vector<int> out;
    Source* const src = sourceOf(s.tab);
    if (src == nullptr)
        return out;
    const int n = src->count();
    for (int i = 0; i < n; ++i)
        if (s.tab != 2 || src->item(i).favourite)
            out.push_back(i);
    return out;
}

// ---- input ----

struct Input {
    mui::MenuInput m;
    bool favourite = false, remove = false, slideshow = false, hide = false, any = false;
};

// The menu's reader for the directions, confirm, back and tabs; Triangle (the menu's other button, which follows the
// Back button's setting), Square, Select and R3 read here from the pad, its keys and a scripted press.
inline Input readInput() {
    State& s = state();
    Input in;
    in.m = s.reader.poll(false);
    in.favourite = in.m.restore;
    SDL_GameController* const pad = mui::menuController();
    auto btn = [&](SDL_GameControllerButton b) { return pad != nullptr && ::kernel::padclaim::button(pad, b); };
    const std::uint16_t hostBits = static_cast<std::uint16_t>(
        (::kernel::hostPadPress().ticks != 0 ? ::kernel::hostPadPress().bits : 0) | ::kernel::touchpad::heldBits());
    const std::uint16_t script = static_cast<std::uint16_t>(::aom::dbg::padScriptHeld() | hostBits);
    auto held = [&](std::uint16_t bit, SDL_GameControllerButton b) {
        return (script & bit) != 0 || btn(b) || mui::inputHeld(::kernel::platform::keyForPadButton(bit));
    };
    std::uint16_t now = 0;
    if (held(PB::SQUARE, SDL_CONTROLLER_BUTTON_X))
        now |= PB::SQUARE;
    if (held(PB::SELECT, SDL_CONTROLLER_BUTTON_BACK))
        now |= PB::SELECT;
    if (held(PB::R3, SDL_CONTROLLER_BUTTON_RIGHTSTICK))
        now |= PB::R3;
    const std::uint16_t pressed = static_cast<std::uint16_t>(now & ~s.was);
    s.was = now;
    in.remove = (pressed & PB::SQUARE) != 0;
    in.slideshow = (pressed & PB::SELECT) != 0;
    in.hide = (pressed & PB::R3) != 0;
    in.any = in.m.up || in.m.down || in.m.left || in.m.right || in.m.confirm || in.m.back || in.m.restore ||
             in.m.start || in.m.tabPrev || in.m.tabNext || pressed != 0;
    return in;
}

// ---- actions ----

inline void startSlides() {
    State& s = state();
    const int n = static_cast<int>(entries().size());
    if (n == 0)
        return;
    s.slideIdx = s.slidePrev = std::clamp(s.sel, 0, n - 1);
    s.slideFadeAt = 0;
    s.slideNextAt = SDL_GetTicks() + kSlideMs;
    s.screen = Screen::Slide;
    mui::playSound("SeList_decide");
    SDL_Log("[photo-album] slideshow from %d of %d", s.slideIdx + 1, n);
}

inline void toggleFavourite() {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    const std::vector<int> e = entries();
    if (src == nullptr || !src->canFavourite() || e.empty())
        return;
    const int i = e[static_cast<std::size_t>(std::clamp(s.sel, 0, static_cast<int>(e.size()) - 1))];
    src->toggleFavourite(i);
    mui::playSound("SeList_decide");
    const int n = static_cast<int>(entries().size());
    s.sel = std::clamp(s.sel, 0, std::max(0, n - 1));
    if (n == 0 && s.screen == Screen::View) {
        s.screen = Screen::Grid;
        s.hidden = false;
    }
    SDL_Log("[photo-album] favourite %d: %s", i, src->item(i).favourite ? "on" : "off");
}

inline void askDelete() {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    if (src == nullptr || !src->canDelete() || entries().empty())
        return;
    s.confirmFrom = s.screen;
    s.confirmChoice = 1;
    s.screen = Screen::Confirm;
    mui::playSound("SeList_decide");
}

inline void doDelete() {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    const std::vector<int> e = entries();
    if (src != nullptr && !e.empty()) {
        const int i = e[static_cast<std::size_t>(std::clamp(s.sel, 0, static_cast<int>(e.size()) - 1))];
        src->remove(i);
        SDL_Log("[photo-album] deleted %d", i);
    }
    const int n = static_cast<int>(entries().size());
    s.sel = std::clamp(s.sel, 0, std::max(0, n - 1));
    s.screen = s.confirmFrom == Screen::View && n > 0 ? Screen::View : Screen::Grid;
    if (s.screen == Screen::Grid)
        s.hidden = false;
}

// The grid's cursor: a page of 4 x 3 that never moves, Left / Right past its edge to the next page's same row.
inline void moveGrid(const mui::MenuInput& m, int n) {
    State& s = state();
    const int page = s.sel / kPerPage, i = s.sel % kPerPage, r = i / kCols, c = i % kCols;
    const int was = s.sel;
    if (m.up && r > 0)
        s.sel -= kCols;
    else if (m.down && r < kRows - 1 && s.sel + kCols < n)
        s.sel += kCols;
    else if (m.left) {
        if (c > 0)
            s.sel -= 1;
        else if (page > 0)
            s.sel = std::min(n - 1, (page - 1) * kPerPage + r * kCols + kCols - 1);
    } else if (m.right) {
        if (c < kCols - 1 && s.sel + 1 < n)
            s.sel += 1;
        else if ((page + 1) * kPerPage < n)
            s.sel = std::min(n - 1, (page + 1) * kPerPage + r * kCols);
    }
    if (s.sel != was)
        mui::playSound("SeList_cursor");
}

// ---- layout ----

// HOST CHOICE: the mockup's popup, 1104 px wide at y 105, padded 40 across and 24 down, its title row 40 tall and
// 18 above the grid; thumbnails 220 x 165 px, 18 apart, the grid where the mockup's 656 px popup centres it; the
// window's bottom as far below the grid as its sides are beside it (85 px); the page arrows 32 px out from the grid;
// the legend centred 32 px above the screen's bottom; the frame's alpha at the mockup's window opacity, 0.72 (the
// window art itself is a black veil that lets half of what lies behind it through, as the pause menu's own window).
// In sprite units, from those mockup pixels: x px over 1280 of the display's width, y px over 960 of its height.
struct Layout {
    float x0, x1, y0, y1, padX, titleY;
    float thumbW, thumbH, gapX, gapY, gridW, gridX0, gridY0, areaCy;
    float arrowGap, arrowH, tabGap, frameX, frameY;
    float starW, starH, starInX, starInY, viewStarW, viewStarH, viewStarInX, viewStarInY, viewArrowIn;
    float legendUp, emptyGap;
};
inline Layout lay() {
    float fbW = 512.0f, fbH = 448.0f;
    mui::DisplayMap dm;
    if (mui::displayMap(dm)) {
        fbW = dm.fbW;
        fbH = dm.fbH;
    }
    const float sx = fbW / 1280.0f, sy = fbH / 960.0f;
    auto X = [&](float px) { return (px - 640.0f) * sx; };
    auto Y = [&](float py) { return (py - 480.0f) * sy; };
    Layout l;
    l.x0 = X(88.0f);
    l.x1 = X(1192.0f);
    l.y0 = Y(105.0f);
    l.padX = 40.0f * sx;
    l.titleY = Y(105.0f + 24.0f + 20.0f);
    l.thumbW = 220.0f * sx;
    l.thumbH = 165.0f * sy;
    l.gapX = 18.0f * sx;
    l.gapY = 18.0f * sy;
    l.gridW = 934.0f * sx;
    l.gridX0 = X(640.0f - 467.0f);
    const float areaMid = (105.0f + 24.0f + 40.0f + 18.0f + 761.0f - 24.0f) * 0.5f;
    l.areaCy = Y(areaMid);
    l.gridY0 = Y(areaMid - 265.5f);
    l.y1 = Y(areaMid + 265.5f + (640.0f - 467.0f - 88.0f));
    l.arrowGap = 32.0f * sx;
    l.arrowH = 37.0f * sy;
    l.tabGap = 30.0f * sx;
    l.frameX = 3.0f * sx;
    l.frameY = 3.0f * sy;
    l.starW = 24.0f * sx;
    l.starH = 24.0f * sy;
    l.starInX = 7.0f * sx;
    l.starInY = 7.0f * sy;
    l.viewStarW = 34.0f * sx;
    l.viewStarH = 34.0f * sy;
    l.viewStarInX = 36.0f * sx;
    l.viewStarInY = 30.0f * sy;
    l.viewArrowIn = 30.0f * sx;
    l.legendUp = 32.0f * sy;
    l.emptyGap = 18.0f * sy;
    return l;
}
constexpr std::uint8_t kWindowAlpha = 184;
// HOST CHOICE: over the pause menu's map the window is backed at 0.664 so that it reads as the mockup's pause view, its
// (38, 37, 34) window at 0.72 over the map dimmed to 60%: the art, a black veil, lets 0.5 through, so the map shows
// 0.28 x 0.6 = 0.168 with the backing at 1 - 0.168 / 0.5, in the mockup's colour x 0.72 / (0.5 x 0.664).
constexpr float kPauseBacking = 1.0f - 0.28f * 0.6f / 0.5f;
constexpr std::uint32_t kPauseBackingInk = 0x52504Au;
constexpr std::uint32_t kBars = 0x0E0E0Du, kPlaceholder = 0x4A4740u, kPlaceholderInk = 0xD8D4C6u;

struct Screen4 {
    float left, right, top, bottom;
};
inline Screen4 screenEdges() {
    Screen4 e{-256.0f, 256.0f, -256.0f, 256.0f};
    mui::DisplayMap dm;
    if (mui::displayMap(dm)) {
        e.left = -dm.vx / dm.vw * dm.fbW - dm.orgX;
        e.right = (dm.winW - dm.vx) / dm.vw * dm.fbW - dm.orgX;
        e.top = -dm.vy / dm.vh * dm.fbH - dm.orgY;
        e.bottom = (dm.winH - dm.vy) / dm.vh * dm.fbH - dm.orgY;
    }
    return e;
}

// The picture of aspect `aspect` (width over height, on screen) fitted whole into x0..x1 x y0..y1 of a screen whose
// x unit is `xUnit` times the y unit on screen.
inline void fitBox(float aspect, float x0, float y0, float x1, float y1, float xUnit, float& ox0, float& oy0,
                   float& ox1, float& oy1) {
    const float bw = (x1 - x0) * xUnit, bh = y1 - y0;
    float w = bw, h = bw / std::max(aspect, 0.01f);
    if (h > bh) {
        h = bh;
        w = bh * aspect;
    }
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
    ox0 = cx - w / xUnit * 0.5f;
    ox1 = cx + w / xUnit * 0.5f;
    oy0 = cy - h * 0.5f;
    oy1 = cy + h * 0.5f;
}
// The display's x unit over its y unit on screen (4:3 over 512 x 512: 4/3).
inline float xUnit() {
    mui::DisplayMap dm;
    if (!mui::displayMap(dm))
        return 4.0f / 3.0f;
    return (dm.vw / dm.fbW) / (dm.vh / dm.fbH);
}

// ---- drawing ----

inline void drawStar(float x0, float y0, float w, float h, std::uint32_t ink, float alpha, const mui::DrawCtx& c) {
    mui::drawTexture(starTexture(ink), x0, y0, x0 + w, y0 + h, alpha, c);
}

// Options' page arrow (pageArrowTexture), lay().arrowH tall, centred on cx, cy, pulsing as Options' does.
inline void drawPageArrow(float cx, float cy, int d, float alpha, const mui::DrawCtx& c) {
    const bgfx::TextureHandle t = ou::pageArrowTexture();
    if (!bgfx::isValid(t))
        return;
    const float phase = static_cast<float>(SDL_GetTicks() % 1400u) / 1400.0f * 6.2831853f;
    const float a = 0.7f + 0.3f * (0.5f + 0.5f * std::cos(phase));
    const float u = lay().arrowH / static_cast<float>(ou::kPageArrowShapeH);
    const float hw = static_cast<float>(ou::kPageArrowTexW) * 0.5f * u,
                hh = static_cast<float>(ou::kPageArrowTexH) * 0.5f * u;
    mui::drawTexture(t, cx - hw, cy - hh, cx + hw, cy + hh, alpha * a, c, d < 0);
}
inline float arrowHalfW() {
    return static_cast<float>(ou::kPageArrowShapeW) * 0.5f * lay().arrowH / static_cast<float>(ou::kPageArrowShapeH);
}

// One thumbnail in its slot: dark bars, the picture fitted whole at full brightness (or the placeholder), the
// favourite mark, and the lit frame outside it when chosen.
inline void drawThumb(const Item& it, float x0, float y0, bool chosen, std::uint32_t ink, const mui::DrawCtx& c) {
    const float x1 = x0 + lay().thumbW, y1 = y0 + lay().thumbH;
    if (bgfx::isValid(it.thumb)) {
        mui::drawFill(x0, y0, x1, y1, kBars, 2.0f, c);
        float a0, b0, a1, b1;
        fitBox(it.aspect, x0, y0, x1, y1, xUnit(), a0, b0, a1, b1);
        mui::drawTexture(it.thumb, a0, b0, a1, b1, 1.0f, c);
    } else if (it.loading) {
        mui::drawFill(x0, y0, x1, y1, kBars, 2.0f, c);
    } else {
        mui::drawFill(x0, y0, x1, y1, kPlaceholder, 2.0f, c);
        mui::drawText(
            it.label, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f,
            ::manager::textRoleLine(::manager::TextRole::Table) *
                photoPanel::fitScale(mui::textWidth(it.label, ::manager::textRoleLine(::manager::TextRole::Table)),
                                     lay().thumbW - 6.0f),
            kPlaceholderInk, mui::Align::Centre, 1.0f, c);
    }
    if (it.favourite)
        drawStar(x1 - lay().starInX - lay().starW, y0 + lay().starInY, lay().starW, lay().starH, ink, 1.0f, c);
    if (chosen) {
        mui::drawFill(x0 - lay().frameX, y0 - lay().frameY, x1 + lay().frameX, y0, ink, 2.0f, c);
        mui::drawFill(x0 - lay().frameX, y1, x1 + lay().frameX, y1 + lay().frameY, ink, 2.0f, c);
        mui::drawFill(x0 - lay().frameX, y0, x0, y1, ink, 2.0f, c);
        mui::drawFill(x1, y0, x1 + lay().frameX, y1, ink, 2.0f, c);
    }
}

inline std::string keyOr(std::uint16_t button, const char* padTok) {
    if (mui::padShown())
        return padTok;
    const std::string t = mui::inputToken(::kernel::platform::keyForPadButton(button));
    return t.empty() ? std::string(padTok) : t;
}

inline std::vector<mui::LegendItem> legend(bool view, int n) {
    const bool pad = mui::padShown();
    const bool photos = photosTab();
    auto dpad = [&](bool leftRight) {
        if (pad)
            return leftRight ? std::vector<std::string>{"DPAD_LEFT", "DPAD_RIGHT"}
                             : std::vector<std::string>{"DPAD_UP"};
        std::vector<std::string> out;
        if (!leftRight)
            out = {"KEY:" + std::to_string(SDL_SCANCODE_UP), "KEY:" + std::to_string(SDL_SCANCODE_DOWN)};
        out.push_back("KEY:" + std::to_string(SDL_SCANCODE_LEFT));
        out.push_back("KEY:" + std::to_string(SDL_SCANCODE_RIGHT));
        return out;
    };
    const mui::LegendItem tab{mui::LegendAction::Tabs, ou::tr("album_legend_tab"), {}};
    const mui::LegendItem back{mui::LegendAction::Back, ou::tr("legend_back"), {}};
    const mui::LegendItem fav{mui::LegendAction::Restore, ou::tr("album_legend_favourite"), {}};
    const mui::LegendItem del{mui::LegendAction::Custom, ou::tr("photo_preset_delete"), {keyOr(PB::SQUARE, "SQUARE")}};
    const mui::LegendItem slide{
        mui::LegendAction::Custom, ou::tr("album_legend_slideshow"), {keyOr(PB::SELECT, "SELECT")}};
    const mui::LegendItem hide{mui::LegendAction::Custom, ou::tr("album_legend_hide"), {keyOr(PB::R3, "R3")}};
    if (view) {
        const mui::LegendItem prevNext{mui::LegendAction::Custom, ou::tr("album_legend_prev_next"), dpad(true)};
        if (photos)
            return {prevNext, fav, del, slide, hide, back};
        return {prevNext, slide, hide, back};
    }
    if (n == 0)
        return {tab, back};
    const mui::LegendItem choose{mui::LegendAction::Custom, ou::tr("photo_legend_choose"), dpad(false)};
    const mui::LegendItem viewIt{mui::LegendAction::Confirm, ou::tr("album_legend_view"), {}};
    if (photos)
        return {tab, choose, viewIt, fav, del, slide, back};
    return {tab, choose, viewIt, slide, back};
}

// The tabs in a row ending at the window's right edge on the title row, the shown one lit, the others dimmed.
inline void drawTabs(std::uint32_t ink, const mui::DrawCtx& c) {
    const float line = ::manager::textRoleLine(::manager::TextRole::Table);
    float x = lay().x1 - lay().padX;
    for (int k = kTabs - 1; k >= 0; --k) {
        const std::string t = ou::tr(kTabKeys[k]);
        x -= std::max(0.0f, mui::textWidth(t, line));
        mui::drawText(t, x, lay().titleY, line, ink, mui::Align::Left, k == state().tab ? 1.0f : 0.45f, c);
        x -= lay().tabGap;
    }
}

inline void drawGrid(const std::vector<int>& e, std::uint32_t ink, const mui::DrawCtx& c) {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    namespace pa = ::kernel::platform::photoAlbumEntry;
    if (pa::albumOpenFrom(pa::AlbumReturn::PauseMenu)) {
        constexpr float kInset = 2.0f;  // inside the corner parts' rounding, as drawWindow's own backing
        mui::drawFill(lay().x0 + kInset, lay().y0 + kInset, lay().x1 - kInset, lay().y1 - kInset, kPauseBackingInk,
                      2.0f * kPauseBacking, c);  // drawFill: 2 is opaque
    }
    mui::drawWindow(lay().x0, lay().y0, lay().x1, lay().y1, c.window, ink, c);
    mui::drawText(ou::tr("album_title"), lay().x0 + lay().padX, lay().titleY,
                  ::manager::textRoleLine(::manager::TextRole::Title), ink, mui::Align::Left, 1.0f, c);
    drawTabs(ink, c);
    const int n = static_cast<int>(e.size());
    if (n == 0) {
        const bool favs = s.tab == 2 && src != nullptr && src->count() > 0;
        const float l1 = ::manager::textRoleLine(::manager::TextRole::Body),
                    l2 = ::manager::textRoleLine(::manager::TextRole::Small);
        const float top = lay().areaCy - (l1 + lay().emptyGap + l2) * 0.5f;
        mui::drawText(ou::tr(favs ? "album_empty_favourites" : "album_empty_photos"), 0.0f, top + l1 * 0.5f, l1, ink,
                      mui::Align::Centre, 1.0f, c);
        mui::drawText(ou::tr(favs ? "album_empty_favourites_hint" : "album_empty_photos_hint"), 0.0f,
                      top + l1 + lay().emptyGap + l2 * 0.5f, l2, ink, mui::Align::Centre, 0.6f, c);
        return;
    }
    const int sel = std::clamp(s.sel, 0, n - 1), page = sel / kPerPage;
    for (int k = page * kPerPage; k < std::min(n, (page + 1) * kPerPage); ++k) {
        const int slot = k - page * kPerPage;
        const float x0 = lay().gridX0 + static_cast<float>(slot % kCols) * (lay().thumbW + lay().gapX);
        const float y0 = lay().gridY0 + static_cast<float>(slot / kCols) * (lay().thumbH + lay().gapY);
        Item it = src->item(e[static_cast<std::size_t>(k)]);
        if (!src->canFavourite())
            it.favourite = false;
        drawThumb(it, x0, y0, k == sel, ink, c);
    }
    const float ax = lay().gridW * 0.5f + lay().arrowGap + arrowHalfW();
    if (page > 0)
        drawPageArrow(-ax, lay().areaCy, -1, 1.0f, c);
    if ((page + 1) * kPerPage < n)
        drawPageArrow(ax, lay().areaCy, 1, 1.0f, c);
}

// A picture over the whole screen, fitted whole, black around it; the placeholder at the mockup's 960 x 720 px.
inline void drawFull(Source* src, int i, float alpha, const Screen4& e, const mui::DrawCtx& c) {
    const Item it = src->item(i);
    const bgfx::TextureHandle t = src->full(i);
    if (bgfx::isValid(t)) {
        float a0, b0, a1, b1;
        fitBox(it.aspect, e.left, e.top, e.right, e.bottom, xUnit(), a0, b0, a1, b1);
        mui::drawTexture(t, a0, b0, a1, b1, alpha, c);
        return;
    }
    if (it.loading)
        return;
    const Layout l = lay();
    const float hw = l.thumbW / 220.0f * 480.0f, hh = l.thumbH / 165.0f * 360.0f;  // 960 x 720 px
    mui::drawFill(-hw, -hh, hw, hh, kPlaceholder, 2.0f * alpha, c);
    mui::drawText(it.label, 0.0f, 0.0f, ::manager::textRoleLine(::manager::TextRole::Option), kPlaceholderInk,
                  mui::Align::Centre, alpha, c);
}

inline void drawView(const std::vector<int>& e, std::uint32_t ink, const mui::DrawCtx& c) {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    const Screen4 ed = screenEdges();
    mui::drawFill(ed.left, ed.top, ed.right, ed.bottom, 0x000000u, 2.0f, c);
    const int n = static_cast<int>(e.size());
    if (n == 0 || src == nullptr)
        return;
    const int sel = std::clamp(s.sel, 0, n - 1);
    drawFull(src, e[static_cast<std::size_t>(sel)], 1.0f, ed, c);
    if (s.hidden || s.screen == Screen::Confirm)
        return;
    if (src->canFavourite() && src->item(e[static_cast<std::size_t>(sel)]).favourite)
        drawStar(ed.right - lay().viewStarInX - lay().viewStarW, ed.top + lay().viewStarInY, lay().viewStarW,
                 lay().viewStarH, ink, 1.0f, c);
    const float cy = ed.top + (ed.bottom - ed.top) * (458.5f / 960.0f);
    if (sel > 0)
        drawPageArrow(ed.left + lay().viewArrowIn + arrowHalfW(), cy, -1, 1.0f, c);
    if (sel < n - 1)
        drawPageArrow(ed.right - lay().viewArrowIn - arrowHalfW(), cy, 1, 1.0f, c);
}

inline void drawSlide(const std::vector<int>& e, const mui::DrawCtx& c) {
    State& s = state();
    Source* const src = sourceOf(s.tab);
    const Screen4 ed = screenEdges();
    mui::drawFill(ed.left, ed.top, ed.right, ed.bottom, 0x000000u, 2.0f, c);
    const int n = static_cast<int>(e.size());
    if (n == 0 || src == nullptr)
        return;
    const Uint32 now = SDL_GetTicks();
    const float f =
        s.slideFadeAt == 0 ? 1.0f : std::clamp(static_cast<float>(now - s.slideFadeAt) / kSlideFadeMs, 0.0f, 1.0f);
    if (f < 1.0f)
        drawFull(src, e[static_cast<std::size_t>(std::clamp(s.slidePrev, 0, n - 1))], 1.0f, ed, c);
    drawFull(src, e[static_cast<std::size_t>(std::clamp(s.slideIdx, 0, n - 1))], f, ed, c);
}

// The delete question in the game's popup, centred on the screen as the mockup has it, No chosen first; Yes over No
// with the menu cursor left of the chosen row, as YesNoPopup (the side-by-side layout wants an up-arrow cursor art).
inline void drawConfirm(std::uint32_t ink, const mui::DrawCtx& c) {
    const Screen4 ed = screenEdges();
    mui::drawFill(ed.left, ed.top, ed.right, ed.bottom, 0x000000u, 0.35f * 2.0f, c);
    mui::PopupContent pc;
    pc.placed = true;
    pc.cx = 0.0f;
    pc.cy = 0.0f;
    mui::drawPopup(ou::tr("album_delete_q"), {mui::PopupRow{ou::tr("popup_yes")}, mui::PopupRow{ou::tr("popup_no")}},
                   state().confirmChoice, ink, c, mui::kPopupGameBottom, pc);
}

}  // namespace photoAlbum

// Opens the album on `tab` (0 Extras, 1 My Photos, 2 Favourites) with its sources; `closed` runs when it is left.
// Name invented: not in the binary
inline void photoAlbumOpen(int tab, std::shared_ptr<photoAlbum::Source> extras,
                           std::shared_ptr<photoAlbum::Source> photos, void (*closed)()) {
    using namespace photoAlbum;
    State& s = state();
    s.open = true;
    s.tab = std::clamp(tab, 0, kTabs - 1);
    s.sel = 0;
    s.screen = Screen::Grid;
    s.hidden = false;
    s.extras = extras ? std::move(extras) : std::make_shared<ExtrasPlaceholderSource>();
    s.photos = photos ? std::move(photos) : std::make_shared<IndexSource>();
    s.closed = closed;
    s.t = 0.0f;
    s.closeAt = -1.0f;
    s.reader.poll(true);
    s.was = 0xffffu;
    photoPanel::art();
    mui::playSound("SeList_decide");
    SDL_Log("[photo-album] open on tab %d: %d extras, %d photos", s.tab, s.extras->count(), s.photos->count());
}

// Name invented: not in the binary
inline bool photoAlbumIsOpen() {
    return photoAlbum::state().open;
}

// One display frame of the open album's input.
// Name invented: not in the binary
inline void photoAlbumInput(float dt) {
    using namespace photoAlbum;
    State& s = state();
    if (!s.open)
        return;
    ou::curLang() = ou::menuLangIndex();
    const Input in = readInput();
    s.t += dt;
    if (s.closeAt >= 0.0f) {
        if (s.t - s.closeAt < records::kPopOut || (s.extras && s.extras->busy()))
            return;
        s.open = false;
        s.extras.reset();
        s.photos.reset();
        SDL_Log("[photo-album] closed");
        if (s.closed != nullptr)
            s.closed();
        return;
    }
    if (s.extras)
        s.extras->tick(s.tab == 0);
    const std::vector<int> e = entries();
    const int n = static_cast<int>(e.size());
    s.sel = std::clamp(s.sel, 0, std::max(0, n - 1));
    switch (s.screen) {
    case Screen::Slide: {
        if (in.any) {
            s.screen = Screen::View;
            s.sel = std::clamp(s.slideIdx, 0, std::max(0, n - 1));
            mui::playSound("SeList_cancel");
            SDL_Log("[photo-album] slideshow stopped at %d", s.sel + 1);
            return;
        }
        const Uint32 now = SDL_GetTicks();
        if (n > 1 && static_cast<Sint32>(now - s.slideNextAt) >= 0) {
            s.slidePrev = s.slideIdx;
            s.slideIdx = (s.slideIdx + 1) % n;
            s.slideFadeAt = now;
            s.slideNextAt = now + kSlideMs;
        }
        return;
    }
    case Screen::Confirm:
        if (in.m.left || in.m.right || in.m.up || in.m.down) {
            s.confirmChoice ^= 1;
            mui::playSound("SeList_cursor");
        } else if (in.m.confirm) {
            mui::playSound(s.confirmChoice == 0 ? "SeList_decide" : "SeList_cancel");
            if (s.confirmChoice == 0)
                doDelete();
            else
                s.screen = s.confirmFrom;
        } else if (in.m.back) {
            mui::playSound("SeList_cancel");
            s.screen = s.confirmFrom;
        }
        return;
    case Screen::View:
        if (in.favourite && photosTab())
            toggleFavourite();
        else if (in.remove && photosTab())
            askDelete();
        else if (in.slideshow)
            startSlides();
        else if (in.hide) {
            s.hidden = !s.hidden;
            mui::playSound("SeList_cursor");
        } else if (in.m.left && s.sel > 0) {
            --s.sel;
            mui::playSound("SeList_cursor");
        } else if (in.m.right && s.sel < n - 1) {
            ++s.sel;
            mui::playSound("SeList_cursor");
        } else if (in.m.back) {
            s.screen = Screen::Grid;
            s.hidden = false;
            mui::playSound("SeList_cancel");
        }
        return;
    case Screen::Grid:
        if (in.m.tabPrev || in.m.tabNext) {
            s.tab = (s.tab + (in.m.tabNext ? 1 : kTabs - 1)) % kTabs;
            s.sel = 0;
            mui::playSound("SeList_cursor");
            SDL_Log("[photo-album] tab %d", s.tab);
        } else if (in.favourite && photosTab()) {
            toggleFavourite();
        } else if (in.remove && photosTab()) {
            askDelete();
        } else if (in.slideshow) {
            startSlides();
        } else if (in.m.confirm && n > 0) {
            s.screen = Screen::View;
            mui::playSound("SeList_decide");
        } else if (in.m.back) {
            s.closeAt = s.t;
            mui::playSound("SeList_cancel");
        } else if (n > 0) {
            moveGrid(in.m, n);
        }
        return;
    }
}

// The album's draw for this frame, on the caller's sprite view.
// Name invented: not in the binary
inline void photoAlbumDraw() {
    using namespace photoAlbum;
    State& s = state();
    if (!s.open)
        return;
    ou::curLang() = ou::menuLangIndex();
    const photoPanel::Art& a = photoPanel::art();
    mui::DrawCtx c = photoPanel::ctx();
    const float in = std::clamp(s.t / records::kPopIn, 0.0f, 1.0f);
    const float out = s.closeAt < 0.0f ? 1.0f : 1.0f - std::clamp((s.t - s.closeAt) / records::kPopOut, 0.0f, 1.0f);
    c.alpha = std::min(in, out);
    const std::uint32_t ink = a.valueInk;
    const std::vector<int> e = entries();
    const int n = static_cast<int>(e.size());
    const Screen shown = s.screen == Screen::Confirm ? s.confirmFrom : s.screen;
    const Screen4 ed = screenEdges();
    const auto draw = [&] {
        if (shown == Screen::Slide) {
            drawSlide(e, c);
            return;
        }
        if (shown == Screen::View)
            drawView(e, ink, c);
        else
            drawGrid(e, ink, c);
        if (s.screen == Screen::Confirm) {
            drawConfirm(ink, c);
            return;
        }
        if (shown == Screen::View && s.hidden)
            return;
        mui::drawLegend(legend(shown == Screen::View, n), ed.bottom - lay().legendUp, ink, c);
    };
    // The full view and slideshow cover the whole window, past the 4:3 frame a wide window has.
    const bool full = shown == Screen::View || shown == Screen::Slide;
    if (full)
        ++::manager::getSpriteBackend().sideReach;
    draw();
    if (full)
        --::manager::getSpriteBackend().sideReach;
}

}  // namespace gamecore
