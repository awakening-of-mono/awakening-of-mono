#pragma once
// Achievements' drawing (PC extra, setting achievements): the coins, the popup
// (one at a time, top right, in play only) and the page (Extras and the pause list, Records-sized, two columns by six
// rows on four pages).
#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bimg/decode.h>
#include <bx/allocator.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "achievements_backend.h"
#include "achievements_triggers_backend.h"
#include "boss_rush_backend.h"
#include "colossus_records_backend.h"
#include "pause_save_ui_backend.h"

namespace gamecore {

inline float getDemoBarFade();  // demo/demo_bar.h
inline float getFadeValue();    // player/set_default_player_control_button.h

namespace achievements {

namespace mui = ::manager::menuui;

// ---- the coins ----

constexpr int kCoinLocked = 4;  // the silver coin in dim grey, the same for every tier

// The PNGs ship in assets/achievements/ beside the exe, read from SDL_GetBasePath (not the data root).
inline std::string coinPath(int tier) {
    static const std::string base = [] {
        char* const p = SDL_GetBasePath();
        const std::string s = p != nullptr ? std::string(p) : std::string();
        SDL_free(p);
        return s;
    }();
    static const char* const kFile[4] = {"coin_bronze.png", "coin_silver.png", "coin_gold.png", "coin_platinum.png"};
    return base + "assets/achievements/" + kFile[tier];
}

inline bool decodeCoin(const std::string& path, std::vector<std::uint8_t>& rgba, std::uint32_t& w, std::uint32_t& h) {
    std::ifstream f(::kernel::platform::dataPathFromUtf8(path.c_str()), std::ios::binary | std::ios::ate);
    if (!f)
        return false;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    static bx::DefaultAllocator s_alloc;
    bx::Error err;
    bimg::ImageContainer* const ic = bimg::imageParse(&s_alloc, bytes.data(), static_cast<std::uint32_t>(bytes.size()),
                                                      bimg::TextureFormat::RGBA8, &err);
    if (ic == nullptr)
        return false;
    w = ic->m_width;
    h = ic->m_height;
    bimg::ImageMip mip;
    const bool ok = w != 0 && h != 0 && bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
                    mip.m_size >= static_cast<std::size_t>(w) * h * 4;
    if (ok)
        rgba.assign(mip.m_data, mip.m_data + static_cast<std::size_t>(w) * h * 4);
    bimg::imageFree(ic);
    return ok;
}

// Tier 0..3, or kCoinLocked; invalid when its PNG could not be read (logged once).
inline bgfx::TextureHandle coinTexture(int tier) {
    static bgfx::TextureHandle s_tex[5] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE,
                                           BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    static bool s_tried = false;
    if (s_tried)
        return s_tex[tier];
    s_tried = true;
    for (int t = 0; t < 4; ++t) {
        std::vector<std::uint8_t> rgba;
        std::uint32_t w = 0, h = 0;
        if (!decodeCoin(coinPath(t), rgba, w, h)) {
            SDL_Log("[achievements] cannot read %s", coinPath(t).c_str());
            continue;
        }
        auto upload = [&]() {
            return bgfx::createTexture2D(static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h), false, 1,
                                         bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                         bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size())));
        };
        s_tex[t] = upload();
        if (t == kSilver) {
            for (std::size_t i = 0; i < rgba.size(); i += 4) {
                const std::uint32_t luma = (rgba[i] * 77u + rgba[i + 1] * 150u + rgba[i + 2] * 29u) >> 8;
                rgba[i] = rgba[i + 1] = rgba[i + 2] = static_cast<std::uint8_t>(luma * 42u / 100u);
                rgba[i + 3] = static_cast<std::uint8_t>(rgba[i + 3] * 3u / 4u);
            }
            s_tex[kCoinLocked] = upload();
        }
    }
    return s_tex[tier];
}

// A coin centred at x, y, size high; drawn square on screen.
inline void drawCoin(int tier, float x, float y, float size, float alpha, const mui::DrawCtx& ctx) {
    mui::DisplayMap dm;
    const float halfW = (mui::displayMap(dm) ? size * dm.sy() / dm.sx() : size) * 0.5f;
    mui::drawTexture(coinTexture(tier), x - halfW, y - size * 0.5f, x + halfW, y + size * 0.5f, alpha, ctx);
}

inline float coinWidth(float size) {
    mui::DisplayMap dm;
    return mui::displayMap(dm) ? size * dm.sy() / dm.sx() : size;
}

// ---- text ----

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}
inline std::string nameOf(int id) {
    return text((std::string("ach_name_") + kTable[id].key).c_str());
}
inline std::string descOf(int id) {
    return text((std::string("ach_desc_") + kTable[id].key).c_str());
}
inline std::string tierName(int tier) {
    static const char* const kKeys[4] = {"ach_tier_bronze", "ach_tier_silver", "ach_tier_gold", "ach_tier_platinum"};
    return text(kKeys[tier]);
}

// Fills every {key} of a format string.
inline void fillKey(std::string& s, const char* key, const std::string& v) {
    const std::string k = std::string("{") + key + "}";
    for (std::size_t at = s.find(k); at != std::string::npos; at = s.find(k, at + v.size()))
        s.replace(at, k.size(), v);
}

// A stored YYYY-MM-DD in the menu text language's date format.
inline std::string dateText(const std::string& iso) {
    static const char* const kMonths[12] = {"ach_month_jan", "ach_month_feb", "ach_month_mar", "ach_month_apr",
                                            "ach_month_may", "ach_month_jun", "ach_month_jul", "ach_month_aug",
                                            "ach_month_sep", "ach_month_oct", "ach_month_nov", "ach_month_dec"};
    int y = 0, m = 0, d = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12)
        return iso;
    std::string s = text("ach_date_format");
    fillKey(s, "d", std::to_string(d));
    fillKey(s, "m", text(kMonths[m - 1]));
    fillKey(s, "y", std::to_string(y));
    return s;
}

// ---- the popup ----

constexpr float kPopupShow = 3.0f, kPopupGap = 0.35f;  // seconds on screen, and between two
constexpr float kPopupRight = 240.0f, kPopupTop = -212.0f, kPopupPad = 8.0f, kPopupCoin = 34.0f, kPopupCoinGap = 8.0f;
constexpr float kPopupMaxDesc = 190.0f;

struct Popup {
    int id = -1;  // -1: none on screen
    float t = 0.0f, closeAt = -1.0f, gap = 0.0f;
};
inline Popup& popup() {
    static Popup p;
    return p;
}

// Play proper: not a menu, a cutscene, a load, a fade, the hidden HUD or the Boss Rush card and picture.
inline bool canShow() {
    if (bossRush::gameflowState() != 0 || records::playHeld() || !bossRush::playerPresent() || !bossRush::stageIdle())
        return false;
    if (bossRush::resultsFrames() >= 0 || bossRush::pictureFrames() >= 0)
        return false;
    return getFadeValue() == 0.0f && getDemoBarFade() == 1.0f && playerStatusSwitch() != 0;
}

inline void drawPopupCard(int id, const mui::DrawCtx& ctx) {
    const float headLine = ::manager::textRoleLine(::manager::TextRole::Table);
    const float nameLine = ::manager::textRoleLine(::manager::TextRole::Heading);
    const float descLine = ::manager::textRoleLine(::manager::TextRole::Table);
    const std::uint32_t ink = 0xFFFFFFu;
    const std::string head = text("ach_earned"), name = nameOf(id);
    const std::vector<std::string> desc = mui::wrapBalanced(descOf(id), kPopupMaxDesc, descLine);
    float textW = std::max(mui::textWidth(head, headLine), mui::textWidth(name, nameLine));
    for (const std::string& l : desc)
        textW = std::max(textW, mui::textWidth(l, descLine));
    const float textH = headLine + nameLine + descLine * static_cast<float>(desc.size());
    const float bodyH = std::max(kPopupCoin, textH);
    const float x1 = kPopupRight, y0 = kPopupTop;
    const float x0 = x1 - (kPopupPad * 2.0f + coinWidth(kPopupCoin) + kPopupCoinGap + textW);
    const float y1 = y0 + kPopupPad * 2.0f + bodyH;
    mui::drawWindow(x0, y0, x1, y1, ctx.window, ink, ctx);
    drawCoin(kTable[id].tier, x0 + kPopupPad + coinWidth(kPopupCoin) * 0.5f, (y0 + y1) * 0.5f, kPopupCoin, 1.0f, ctx);
    const float tx = x0 + kPopupPad + coinWidth(kPopupCoin) + kPopupCoinGap;
    float y = (y0 + y1) * 0.5f - textH * 0.5f + headLine * 0.5f;
    mui::drawText(head, tx, y, headLine, ink, mui::Align::Left, 0.72f, ctx);
    y += headLine * 0.5f + nameLine * 0.5f;
    mui::drawText(name, tx, y, nameLine, ink, mui::Align::Left, 1.0f, ctx);
    y += nameLine * 0.5f + descLine * 0.5f;
    for (const std::string& l : desc) {
        mui::drawText(l, tx, y, descLine, ink, mui::Align::Left, 0.78f, ctx);
        y += descLine;
    }
}

// ---- the page ----

constexpr int kCols = 2, kRows = 5, kPerPage = kCols * kRows;
constexpr int kPages = (kCount + kPerPage - 1) / kPerPage;
namespace rec = ::gamecore::records;

// The cells inside the Records window; the Records page's arrows are just inside its sides.
constexpr float kCellX[kCols] = {-230.0f, 8.0f};
constexpr float kCellW = 224.0f, kCellTop = -162.0f, kCellsH = 306.0f, kCellPitch = kCellsH / kRows;
constexpr float kCursorX = 5.0f, kCoinX = 30.0f, kCoinSize = 36.0f, kTextX = 54.0f;

inline float nameLine() {
    return ::manager::textRoleLine(::manager::TextRole::Heading);
}
inline float descLine() {
    return ::manager::textRoleLine(::manager::TextRole::Table);
}

struct Page {
    bool open = false;
    void (*closed)() = nullptr;
    mui::MenuInputReader reader;
    float t = 0.0f, closeAt = -1.0f;
    bool ready = false;
    int sel = 0;
    int hoverArrow = 0;  // -1 / 1: the mouse is over that page arrow
    std::vector<mui::LegendHit> legend;
};
inline Page& page() {
    static Page p;
    return p;
}

inline int pageOf(int sel) {
    return sel / kPerPage;
}
inline float arrowY() {
    return kCellTop + kCellPitch * static_cast<float>(kRows) * 0.5f - 6.0f;
}

// The page's cell under x, y (the selection index), or -1.
inline int cellAt(int pageNo, float x, float y) {
    for (int k = 0; k < kPerPage; ++k) {
        const int id = pageNo * kPerPage + k;
        if (id >= kCount)
            return -1;
        const float x0 = kCellX[k % kCols];
        const float y0 = kCellTop + kCellPitch * static_cast<float>(k / kCols);
        if (x >= x0 && x <= x0 + kCellW && y >= y0 && y < y0 + kCellPitch)
            return id;
    }
    return -1;
}

inline void turnPage(Page& p, int dir) {
    const int to = pageOf(p.sel) + dir;
    if (to < 0 || to >= kPages)
        return;
    const int cell = p.sel % kPerPage;
    p.sel = std::min(to * kPerPage + cell, static_cast<int>(kCount) - 1);
    mui::playSound("SeList_cursor");
}

// One frame of input while the page is open.
inline void pageInput(Page& p) {
    const mui::MenuInput in = p.reader.poll(false);
    p.t += rec::frameStep();
    if (p.closeAt >= 0.0f) {
        if (p.t - p.closeAt < rec::kPopOut)
            return;
        p.open = false;
        if (p.closed != nullptr)
            p.closed();
        return;
    }
    if (!p.ready) {
        if (in.back || in.confirm || in.left || in.right || in.tabPrev || in.tabNext) {
            p.t = std::max(p.t, rec::kPopIn);
            p.ready = true;
        } else if (p.t >= rec::kPopIn) {
            p.ready = true;
        }
        return;
    }
    if (in.back) {
        mui::playSound("SeList_cancel");
        p.closeAt = p.t;
        return;
    }
    const int pageNo = pageOf(p.sel), cell = p.sel % kPerPage, col = cell % kCols;
    if (in.tabPrev || in.tabNext) {
        turnPage(p, in.tabNext ? 1 : -1);
    } else if (in.right) {
        if (col == 0 && p.sel + 1 < kCount)
            ++p.sel, mui::playSound("SeList_cursor");
        else if (pageNo + 1 < kPages) {
            p.sel = std::min((pageNo + 1) * kPerPage + cell - col, static_cast<int>(kCount) - 1);
            mui::playSound("SeList_cursor");
        }
    } else if (in.left) {
        if (col == 1)
            --p.sel, mui::playSound("SeList_cursor");
        else if (pageNo > 0) {
            p.sel = (pageNo - 1) * kPerPage + cell + 1;
            mui::playSound("SeList_cursor");
        }
    } else if (in.up || in.down) {
        const int cells = std::min(static_cast<int>(kCount) - pageNo * kPerPage, kPerPage);
        const int rows = (cells + kCols - 1) / kCols;
        int row = (cell / kCols + (in.up ? rows - 1 : 1)) % rows;
        p.sel = pageNo * kPerPage + std::min(row * kCols + col, cells - 1);
        mui::playSound("SeList_cursor");
    }
    if (in.mouseValid) {
        p.hoverArrow = 0;
        for (int k = 0; k < kPerPage && pageNo * kPerPage + k < kCount; ++k) {
            const float x0 = kCellX[k % kCols], y0 = kCellTop + kCellPitch * static_cast<float>(k / kCols);
            ::kernel::touchpad::menuItem(x0, y0, x0 + kCellW, y0 + kCellPitch);
        }
        const int edge = rec::pageArrowAt(in.mouseX, in.mouseY, arrowY());
        if ((edge < 0 && pageNo > 0) || (edge > 0 && pageNo + 1 < kPages))
            p.hoverArrow = edge;
        if (in.mousePressed && p.hoverArrow != 0) {
            turnPage(p, p.hoverArrow);
        } else if (in.mouseMoved || in.mousePressed) {
            const int at = cellAt(pageNo, in.mouseX, in.mouseY);
            if (at >= 0 && at != p.sel) {
                p.sel = at;
                mui::playSound("SeList_cursor");
            }
        }
        if (in.mousePressed)
            for (const mui::LegendHit& h : p.legend)
                if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                    if (h.action == mui::LegendAction::Back) {
                        mui::playSound("SeList_cancel");
                        p.closeAt = p.t;
                    } else if (h.action == mui::LegendAction::Tabs) {
                        turnPage(p, 1);
                    }
                }
    }
    auto& m = ::kernel::platform::hostMenuMouse();
    if (m.wheel != 0) {
        turnPage(p, m.wheel > 0 ? -1 : 1);
        m.wheel = 0;
    }
}

inline void drawCell(int id, float x0, float y0, bool sel, std::uint32_t ink, const mui::DrawCtx& ctx) {
    const bool got = earned(id);
    const bool secret = kTable[id].secret && !got;
    const float cy = y0 + kCellPitch * 0.5f - 2.0f;
    const int coin = got ? static_cast<int>(kTable[id].tier) : kCoinLocked;
    drawCoin(coin, x0 + kCoinX, cy, kCoinSize, 1.0f, ctx);
    if (sel && ctx.cursor)
        ctx.cursor(x0 + kCursorX, cy, 1.0f, false, 1.0f);
    const float tx = x0 + kTextX, textW = kCellW - kTextX - 2.0f;
    const float dim = sel ? 1.0f : secret ? 0.4f : got ? 1.0f : 0.5f;
    const float descA = sel ? 1.0f : got ? 0.78f : dim, metaA = descA;
    const float line = descLine(), head = nameLine();
    const std::string name = nameOf(id);
    const std::string body = secret ? text("ach_secret_desc") : descOf(id);
    // A long language's text is set smaller rather than run into the next row (two lines at most) or column.
    float descH = line;
    std::vector<std::string> desc = mui::wrapBalanced(body, textW, descH);
    for (int shrink = 0; shrink < 4 && desc.size() > 2; ++shrink) {
        descH *= 0.93f;
        desc = mui::wrapBalanced(body, textW, descH);
    }
    const float nameW = mui::textWidth(name, head);
    const float nameH = nameW > textW ? head * textW / nameW : head;
    const std::string meta = secret ? std::string()
                             : got  ? tierName(kTable[id].tier) + " / " + dateText(store().date[id])
                                    : tierName(kTable[id].tier);
    const float total = nameH + descH * static_cast<float>(desc.size()) + (meta.empty() ? 0.0f : line);
    float y = cy - total * 0.5f + nameH * 0.5f;
    mui::drawText(name, tx, y, nameH, ink, mui::Align::Left, dim, ctx);
    y += nameH * 0.5f + descH * 0.5f;
    for (const std::string& l : desc) {
        mui::drawText(l, tx, y, descH, ink, mui::Align::Left, descA, ctx);
        y += descH;
    }
    y += (line - descH) * 0.5f;
    mui::drawText(meta, tx, y, line, ink, mui::Align::Left, metaA, ctx);
}

}  // namespace achievements

// runtime::frameBegin: a New Game (the play time starts again, not a Boss Rush's) ends the debug taint.
// Name invented: not in the binary
inline void aom_achievementsTick() {
    namespace ach = achievements;
    static std::int32_t was = 0;
    const std::int32_t now = vschedGameTime();
    if (now < was && now < 5 * 60 && !aom_bossRushRunning())
        ach::clearTaint();  // with the setting off too: the stats read the taint
    was = now;
    if (!ach::recording())
        return;
    ach::clearTick();
    ach::pollTick();
}

// One frame of the popup while show holds (else the queue waits), its card in makeCtx's context for an alpha.
// Name invented: not in the binary
template <typename MakeCtx> inline void aom_achievementsPopupStep(bool show, MakeCtx&& makeCtx) {
    namespace ach = achievements;
    namespace coop = ::kernel::platform::coop;
    if (!show)
        return;
    ach::Popup& p = ach::popup();
    if (p.id < 0) {
        if (p.gap > 0.0f) {
            p.gap -= records::frameStep();
            return;
        }
        if ((p.id = ach::takeQueued()) < 0)
            return;
        p.t = 0.0f;
        p.closeAt = -1.0f;
    }
    bossRush::wholeScreen();
    if (coop::view().split)
        return;
    p.t += records::frameStep();
    if (p.closeAt < 0.0f && p.t >= ach::kPopupShow)
        p.closeAt = p.t;
    if (p.closeAt >= 0.0f && p.t - p.closeAt >= records::kPopOut) {
        p = ach::Popup{};
        p.gap = ach::kPopupGap;
        return;
    }
    ach::drawPopupCard(p.id, makeCtx(records::popMotion(p.t, p.closeAt).alpha));
}

// The in-play seam (aom_coopDownHud): waits while the play shows anything else.
// Name invented: not in the binary
inline void aom_achievementsPopupFrame() {
    if (achievements::recording())
        aom_achievementsPopupStep(achievements::canShow(), [](float a) { return bossRush::overlayCtx(a); });
}

// Opens the page; `closed` runs when it is left.
// Name invented: not in the binary
inline void achievementsOpen(void (*closed)()) {
    using namespace achievements;
    load();
    Page& p = page();
    p.open = true;
    p.closed = closed;
    p.t = 0.0f;
    p.closeAt = -1.0f;
    p.ready = false;
    p.hoverArrow = 0;
    p.reader.poll(true);
    mui::playSound("SeList_decide");
}

// Name invented: not in the binary
inline bool achievementsIsOpen() {
    return achievements::page().open;
}

// Name invented: not in the binary
inline void achievementsInput() {
    achievements::Page& p = achievements::page();
    if (p.open)
        achievements::pageInput(p);
}

// The page in the game's window and letters: ink the menu's letter colour, win its window parts.
// Name invented: not in the binary
inline void achievementsDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                             std::uint32_t ink) {
    using namespace achievements;
    Page& p = page();
    if (!p.open)
        return;
    const records::PopMotion m = records::popMotion(p.t, p.closeAt);
    if (m.alpha <= 0.0f)
        return;
    mui::DrawCtx ctx = base;
    ctx.alpha *= m.alpha;
    mui::drawWindow(rec::kX0, rec::kY0, rec::kX1, rec::kY1, win, ink, ctx);
    mui::drawText(text("ach_title"), rec::kTitleX, rec::kTitleY, rec::titleLine(), ink, mui::Align::Left, 1.0f, ctx);
    int earnedCount = 0;
    for (int i = 0; i < kCount; ++i)
        earnedCount += earned(i) ? 1 : 0;
    mui::drawText(std::to_string(earnedCount) + "/" + std::to_string(static_cast<int>(kCount)), rec::kTabsRight,
                  rec::kTitleY, rec::headLine(), ink, mui::Align::Right, 1.0f, ctx);
    const int pageNo = pageOf(p.sel);
    for (int k = 0; k < kPerPage; ++k) {
        const int id = pageNo * kPerPage + k;
        if (id >= kCount)
            break;
        drawCell(id, kCellX[k % kCols], kCellTop + kCellPitch * static_cast<float>(k / kCols), id == p.sel, ink, ctx);
    }
    if (pageNo > 0)
        rec::drawPageArrow(-1, arrowY(), 1.0f, ctx, p.hoverArrow < 0);
    if (pageNo + 1 < kPages)
        rec::drawPageArrow(1, arrowY(), 1.0f, ctx, p.hoverArrow > 0);
    p.legend = mui::drawLegend({{mui::LegendAction::Tabs, text("ach_page"), {}}, pauseSaveUi::backItem()},
                               pauseSaveUi::kLegendY, ink, ctx);
}

namespace achievements {
// The pause menu the page was opened from, and its work word the page's end sets (as the Records page's).
struct PauseHost {
    std::uint32_t obj = 0, cls = 0;
    std::uintptr_t done = 0;
};
inline PauseHost& pauseHost() {
    static PauseHost h;
    return h;
}
inline void pauseClosed() {
    PauseHost& h = pauseHost();
    if (h.done != 0)
        *reinterpret_cast<std::uint32_t*>(h.done) = 1;
    h = PauseHost{};
}
}  // namespace achievements

// Name invented: not in the binary
inline void achievementsOpenPause(std::uint32_t obj, std::uint32_t cls, std::uintptr_t done) {
    achievements::pauseHost() = {obj, cls, done};
    achievementsOpen(&achievements::pauseClosed);
}

// Once per pause-script frame (pauseListDraw): the page's input and draw while the pause has it open.
// Name invented: not in the binary
inline void achievementsPauseFrame() {
    using namespace achievements;
    const PauseHost h = pauseHost();
    if (h.obj == 0 || !page().open)
        return;
    achievementsInput();
    if (!page().open)
        return;
    const std::uint32_t layer = pauseSaveUi::pauseListLayer(h.obj, h.cls);
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    achievementsDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(h.cls),
                     mui::partInk(it.n > 0 ? it.entry[0] : 0u, 0xFFFFFFu));
}

// Achievements is open over the pause list.
// Name invented: not in the binary
inline bool achievementsPauseOpen() {
    return achievements::pauseHost().obj != 0 && achievements::page().open;
}

}  // namespace gamecore
