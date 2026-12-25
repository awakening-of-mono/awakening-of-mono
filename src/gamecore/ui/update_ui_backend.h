#pragma once
// The updater on screen (PC upgrade, settings check_updates, prerelease_updates and skipped_update): the new version's
// card, the release's notes, the download and what can go wrong with it. One window at a time stands either over the
// title menu, its lists hidden, once per start and only when nothing else is open there (ui/title_records_backend.h), or
// over Options after Check Now (ui/options_ui_backend.h). What it shows follows kernel::platform::update::status(), read
// once a frame.
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/pad/touch_pad_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/platform/update_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "colossus_records_backend.h"
#include "crash_report_backend.h"
#include "new_game_popup_backend.h"
#include "options_ui_backend.h"
#include "title_character_backend.h"

namespace aom {
namespace dbg {
inline bool debugToolOwnsMouse();  // debug/frame_hooks.h
}
}  // namespace aom

namespace gamecore {

namespace updateUi {

namespace mui = ::manager::menuui;
namespace up = ::kernel::platform::update;
using crashUi::kInk;
using crashUi::kSmallLine;
using crashUi::px;
using crashUi::py;
using optionsUi::fill;
using optionsUi::tr;
using up::Fail;
using up::State;

// ---- what the updater says ----

#if defined(__ANDROID__) && AOM_ANDROID_APK
constexpr bool kAndroid = true;
#else
constexpr bool kAndroid = false;
#endif

// AOM_UPDATE_SCREEN_TEST=<state>,<fail>,<android 0 or 1>,<release 0 or 1> (debug-tools builds): an open window shows this
// state, by its number in update_backend.h, in place of the updater's own once there is a release.
struct Test {
    bool on = false;
    int state = 0, fail = 0, android = 0, release = 1;
};
inline const Test& testMode() {
    static const Test t = [] {
        Test r;
#if AOM_DEBUG_TOOLS
        const char* v = std::getenv("AOM_UPDATE_SCREEN_TEST");
        r.on = v && std::sscanf(v, "%d,%d,%d,%d", &r.state, &r.fail, &r.android, &r.release) >= 2;
#endif
        return r;
    }();
    return t;
}
inline bool android() {
    return kAndroid || testMode().android != 0;
}

inline up::Status now() {
    up::Status s = up::status();
    if (const Test& t = testMode(); t.on && s.release) {
        s.state = static_cast<State>(t.state);
        s.fail = static_cast<Fail>(t.fail);
        s.total = s.release->size;
        s.mustAllow = true;
        s.done = s.state == State::Downloading ? s.total * 43 / 100 : s.total;
        if (t.release == 0)
            s.release = nullptr;
    }
    return s;
}

inline bool settingOn(const char* env, bool def) {
    const char* v = ::kernel::platform::setting(env);
    return v && *v ? std::atoi(v) != 0 : def;
}
inline up::Channel channel() {
    return settingOn("AOM_PRERELEASE_UPDATES", false) ? up::Channel::PreRelease : up::Channel::Stable;
}

// Decimal megabytes, as a phone's or a store's sizes.
inline std::uint64_t megabytes(std::uint64_t bytes, bool up) {
    return std::max<std::uint64_t>(1, (bytes + (up ? 999999u : 500000u)) / 1000000u);
}
inline std::string sizeText(std::uint64_t bytes, bool up = false) {
    return fill(tr("size_mb"), "n", std::to_string(megabytes(bytes, up)));
}

// ---- the popups ----

enum class Act { None, Update, Later, Skip, Notes, Cancel, Install, Allow, Retry, Page };

struct Popup {
    std::string text;
    std::vector<std::pair<std::string, Act>> rows;
    Act back = Act::None;
    float part = -1.0f;  // the meter's full part, 0..1; negative: no meter
    std::string left, right;
};

inline std::string lines(std::initializer_list<const char*> keys) {
    std::string s;
    for (const char* k : keys)
        s += (s.empty() ? "" : "\n") + tr(k);
    return s;
}

// crashUi::drawPanel's `black` for windows as dark as 0.92 and 0.88 of black: over the title's bright picture
// mui::drawFill lays half the alpha it is given.
constexpr float kOfferBlack = 1.34f, kNotesBlack = 1.26f;

constexpr float kMeterW = 250.0f, kMeterH = 9.0f, kMeterGap = 5.0f, kMeterRoom = 260.0f;

// The meter: a rounded bar, white rim over a dark shadow, its inside full up to `part`.
inline void drawMeter(float cx, float y, float part, const mui::DrawCtx& c) {
    mui::DisplayMap dm;
    if (!mui::displayMap(dm))
        return;
    static bgfx::TextureHandle s_tex = BGFX_INVALID_HANDLE;
    static int s_w = 0, s_h = 0, s_step = -1;
    const int w = std::clamp(static_cast<int>(std::lround(kMeterW * dm.sx())), 1, 4096),
              h = std::clamp(static_cast<int>(std::lround(kMeterH * dm.sy())), 1, 256);
    const int step = static_cast<int>(std::lround(std::clamp(part, 0.0f, 1.0f) * (kMeterW - 2.0f)));
    if (w != s_w || h != s_h) {
        if (bgfx::isValid(s_tex))
            bgfx::destroy(s_tex);
        s_tex = bgfx::createTexture2D(static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h), false, 1,
                                      bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        s_w = w;
        s_h = h;
        s_step = -1;
    }
    if (step != s_step) {
        s_step = step;
        // Whether x, y is in the bar's outline pulled in by `in`: units as wide as they are tall, 8 high.
        const float aspect = kMeterW * dm.sx() / dm.sy();
        auto inside = [aspect](float x, float y, float in) {
            constexpr float kH = 8.0f, kR = 4.0f;
            const float r = kR - in, dx = std::max(0.0f, std::max(kR - x, x - (aspect - kR))),
                        dy = std::max(0.0f, std::max(kR - y, y - (kH - kR)));
            return dx * dx + dy * dy <= r * r;
        };
        constexpr int kSub = 3;
        const bgfx::Memory* const mem = bgfx::alloc(static_cast<std::uint32_t>(w * h * 4));
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                int n = 0, sum[3] = {};
                for (int k = 0; k < kSub * kSub; ++k) {
                    const float x = (static_cast<float>(i) + (static_cast<float>(k % kSub) + 0.5f) / kSub) /
                                    static_cast<float>(w) * aspect;
                    const float yy = (static_cast<float>(j) + (static_cast<float>(k / kSub) + 0.5f) / kSub) /
                                     static_cast<float>(h) * kMeterH;
                    std::uint32_t rgb = 0;
                    if (inside(x, yy, 1.0f))
                        rgb = x / aspect * kMeterW <= 1.0f + static_cast<float>(step) ? 0xE2DED2u : 0x212121u;
                    else if (inside(x, yy, 0.0f))
                        rgb = 0xFFFFFFu;
                    else if (inside(x, yy - 1.0f, 0.0f))
                        rgb = 0x282828u;
                    else
                        continue;
                    ++n;
                    for (int b = 0; b < 3; ++b)
                        sum[b] += static_cast<int>((rgb >> (16 - 8 * b)) & 0xFFu);
                }
                std::uint8_t* const o = mem->data + (static_cast<std::size_t>(j) * w + i) * 4;
                for (int b = 0; b < 3; ++b)
                    o[b] = static_cast<std::uint8_t>(n ? sum[b] / n : 0);
                o[3] = static_cast<std::uint8_t>(n * 255 / (kSub * kSub));
            }
        bgfx::updateTexture2D(s_tex, 0, 0, 0, 0, static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h), mem);
    }
    mui::drawTexture(s_tex, cx - kMeterW * 0.5f, y, cx + kMeterW * 0.5f, y + kMeterH, 1.0f, c);
}

// A Popup in the game's alert window, in the middle of the screen.
class PopupWindow {
public:
    void reset() {
        sel_ = 0;
        laid_ = {};
    }

    Act update(const Popup& p, const mui::MenuInput& in) {
        const int n = static_cast<int>(p.rows.size()), was = sel_;
        if (n > 1 && (in.up || in.left))
            sel_ = (sel_ + n - 1) % n;
        else if (n > 1 && (in.down || in.right))
            sel_ = (sel_ + 1) % n;
        int at = -1;
        if (in.mouseValid)
            for (int k = 0; k < n && k < static_cast<int>(laid_.rows.size()); ++k)
                if (const mui::PopupLaid::Rect& r = laid_.rows[static_cast<std::size_t>(k)];
                    in.mouseX >= r.x0 && in.mouseX < r.x1 && in.mouseY >= r.y0 && in.mouseY < r.y1)
                    at = k;
        if (at >= 0 && (in.mouseMoved || in.mousePressed))
            sel_ = at;
        if (sel_ != was)
            mui::playSound("SeList_cursor");
        if (n > 0 && (in.confirm || (in.mousePressed && at >= 0))) {
            mui::playSound("SeList_decide");
            return p.rows[static_cast<std::size_t>(sel_)].second;
        }
        if (in.back && p.back != Act::None) {
            mui::playSound("SeList_cancel");
            return p.back;
        }
        return Act::None;
    }

    void draw(const Popup& p, const mui::DrawCtx& c) {
        mui::PopupContent at;
        at.placed = true;
        if (p.part >= 0.0f) {
            at.w = kMeterRoom;
            at.h = kMeterH + kMeterGap + kSmallLine;
        }
        std::vector<mui::PopupRow> rows;
        for (const auto& r : p.rows)
            rows.push_back(mui::PopupRow{r.first});
        laid_ =
            mui::drawPopup(p.text, rows, rows.empty() ? -1 : sel_, kInk, c, mui::popupBottomAbove(mui::kLegendY), at);
        if (p.part < 0.0f)
            return;
        const float cx = (laid_.content.x0 + laid_.content.x1) * 0.5f, y = laid_.content.y0;
        const float side = kMeterW * 0.5f - 2.0f, textY = y + kMeterH + kMeterGap + kSmallLine * 0.5f;
        drawMeter(cx, y, p.part, c);
        mui::drawText(p.left, cx - side, textY, kSmallLine, kInk, mui::Align::Left, 1.0f, c);
        mui::drawText(p.right, cx + side, textY, kSmallLine, kInk, mui::Align::Right, 1.0f, c);
    }

private:
    int sel_ = 0;
    mui::PopupLaid laid_;
};

// ---- What's New ----

// One line of Markdown as plain text: emphasis and code marks go, a link is its label, a bare one its address.
inline std::string plainMarkdown(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
        const char ch = s[i];
        if (ch == '\\' && i + 1 < s.size() && std::ispunct(static_cast<unsigned char>(s[i + 1]))) {
            out += s[i + 1];
            i += 2;
            continue;
        }
        if (ch == '*' || ch == '`') {
            const std::size_t n = ch == '*' && s.compare(i, 2, "**") == 0 ? 2 : 1;
            const std::size_t end = s.find(s.substr(i, n), i + n);
            if (end != std::string::npos && end > i + n && s[i + n] != ' ' && s[end - 1] != ' ') {
                const std::string in = s.substr(i + n, end - i - n);
                out += ch == '`' ? in : plainMarkdown(in);
                i = end + n;
                continue;
            }
        } else if (ch == '[') {
            const std::size_t mid = s.find("](", i), end = mid == std::string::npos ? mid : s.find(')', mid);
            if (end != std::string::npos) {
                out += plainMarkdown(s.substr(i + 1, mid - i - 1));
                i = end + 1;
                continue;
            }
        } else if (ch == '<') {
            const std::size_t end = s.find('>', i);
            const std::size_t skip = s.compare(i + 1, 8, "https://") == 0  ? 8
                                     : s.compare(i + 1, 7, "http://") == 0 ? 7
                                                                           : 0;
            if (skip != 0 && end != std::string::npos) {
                out += s.substr(i + 1 + skip, end - i - 1 - skip);
                i = end + 1;
                continue;
            }
        }
        out += ch;
        ++i;
    }
    return out;
}

class NotesView {
public:
    void open(const up::Release& r) {
        title_ = fill(tr("update_notes_title"), "v", r.version);
        notes_ = r.notes;
        scroll_ = 0.0f;
        built_ = -1.0f;
        drag_ = Drag::None;
    }

    // True when the player leaves it.
    bool update(const mui::MenuInput& in) {
        const float was = scroll_;
        ::kernel::platform::HostMenuMouse& m = ::kernel::platform::hostMenuMouse();
        scroll_ += kPitch * static_cast<float>((in.down ? 1 : 0) - (in.up ? 1 : 0) - 3 * m.wheel);
        m.wheel = 0;
        if (in.mousePressed && in.mouseY >= kAreaTop && in.mouseY < kAreaTop + kAreaH && std::abs(in.mouseX) < half_) {
            drag_ = in.mouseX > half_ - 14.0f ? Drag::Bar : Drag::Text;
            dragY_ = in.mouseY;
            dragFrom_ = scroll_;
        }
        if (!in.mouseDown)
            drag_ = Drag::None;
        if (drag_ == Drag::Text)
            scroll_ = dragFrom_ + dragY_ - in.mouseY;
        else if (drag_ == Drag::Bar)
            scroll_ = (in.mouseY - kAreaTop) / kAreaH * (maxScroll() + kAreaH) - kAreaH * 0.5f;
        if (drag_ != Drag::None)
            scroll_ = std::round(scroll_ / kPitch) * kPitch;
        scroll_ = std::clamp(scroll_, 0.0f, maxScroll());
        if (scroll_ != was && drag_ == Drag::None)
            mui::playSound("SeList_cursor");
        if (in.back)
            mui::playSound("SeList_cancel");
        return in.back;
    }

    void draw(const mui::DrawCtx& c) {
        const float w = crashUi::windowWidth(px(1060)), x0 = -w * 0.5f;
        if (built_ != w)
            build(w);
        half_ = -x0;
        ++::manager::getSpriteBackend().sideReach;
        crashUi::drawPanel(x0, kTop, -x0, kBottom, kNotesBlack, c);
        crashUi::text(title_, 0.0f, kTop + py(36), crashUi::kTitleLine, kInk, mui::Align::Centre, 1.0f, c);
        for (const Line& l : lines_)
            if (const float y = l.y - scroll_; y > -0.5f && y + kPitch < kAreaH + 0.5f) {
                const float x = x0 + kPadX, mid = kAreaTop + y + kPitch * 0.5f;
                if (l.bullet)
                    mui::drawText("\xE2\x80\xA2", x, mid, kSmallLine, kInk, mui::Align::Left, 1.0f, c, "en");
                mui::drawText(l.text, x + l.indent, mid, kSmallLine, l.head ? crashUi::kDescInk : kInk,
                              mui::Align::Left, 1.0f, c, "en");
            }
        if (const float all = maxScroll() + kAreaH; all > kAreaH + 0.5f) {
            const float x = -x0 - 7.0f, y0 = kAreaTop + kAreaH * scroll_ / all;
            mui::drawFill(x - 1.0f, kAreaTop, x + 1.0f, kAreaTop + kAreaH, kInk, 0.4f, c);
            mui::drawFill(x - 1.5f, y0, x + 1.5f, y0 + kAreaH * kAreaH / all, kInk, 1.4f, c);
        }
        --::manager::getSpriteBackend().sideReach;
        ::kernel::touchpad::menuItem(x0, kAreaTop, -x0, kAreaTop + kAreaH);  // a finger there scrolls
    }

private:
    static constexpr float kTop = py(34 - 360), kBottom = py(624 - 360), kPitch = py(25), kSection = py(12),
                           kAreaTop = kTop + py(66), kAreaH = kPitch * 20.0f, kPadX = px(30), kBarRoom = px(24),
                           kIndent = 11.0f;
    enum class Drag { None, Text, Bar };
    struct Line {
        std::string text;
        float y = 0.0f, indent = 0.0f;
        bool head = false, bullet = false;
    };

    float maxScroll() const { return std::max(0.0f, std::ceil((height_ - kAreaH) / kPitch) * kPitch); }

    // A letter the menu font lacks would leave its whole line undrawn.
    static std::string drawable(const std::string& s) {
        if (mui::textWidth(s, kSmallLine, "en") >= 0.0f)
            return s;
        std::string out;
        for (std::size_t i = 0, n = 0; i < s.size(); i += n) {
            n = mui::utf8Len(static_cast<unsigned char>(s[i]));
            const std::string one = s.substr(i, n);
            if (one != "{" && one != "}" && mui::textWidth(one, kSmallLine, "en") >= 0.0f)
                out += one;
        }
        return out;
    }

    void build(float w) {
        enum class Block { None, Head, Bullet, Text };
        struct Part {
            Block kind;
            std::string text;
            bool gap;
        };
        std::vector<Part> parts;
        bool blank = true;
        for (std::size_t at = 0; at < notes_.size();) {
            const std::size_t end = std::min(notes_.find('\n', at), notes_.size());
            std::string s = notes_.substr(at, end - at);
            at = end + 1;
            for (char& ch : s)
                if (static_cast<unsigned char>(ch) < 0x20)
                    ch = ' ';
            const std::size_t from = s.find_first_not_of(' ');
            if (from == std::string::npos) {
                blank = true;
                continue;
            }
            s = s.substr(from, s.find_last_not_of(' ') + 1 - from);
            const std::size_t hashes = s.find_first_not_of('#');
            Block kind = Block::Text;
            if (hashes != 0 && hashes != std::string::npos && s[hashes] == ' ') {
                kind = Block::Head;
                s = s.substr(hashes + 1);
            } else if (s.size() > 2 && (s[0] == '-' || s[0] == '*' || s[0] == '+') && s[1] == ' ') {
                kind = Block::Bullet;
                s = s.substr(2);
            }
            const Block before = parts.empty() ? Block::None : parts.back().kind;
            // A paragraph or a list item goes on in the next line.
            if (kind == Block::Text && !blank && (before == Block::Text || before == Block::Bullet))
                parts.back().text += " " + s;
            else
                parts.push_back({kind, s,
                                 before != Block::None && before != Block::Head &&
                                     (kind != Block::Bullet || before != Block::Bullet)});
            blank = false;
        }
        built_ = w;
        lines_.clear();
        float y = 0.0f;
        for (const Part& p : parts) {
            y += p.gap ? kSection : 0.0f;
            const float indent = p.kind == Block::Bullet ? kIndent : 0.0f;
            bool first = true;
            for (std::string& l : mui::wrapLines(drawable(plainMarkdown(p.text)), w - 2.0f * kPadX - kBarRoom - indent,
                                                 kSmallLine, "en")) {
                lines_.push_back({std::move(l), y, indent, p.kind == Block::Head, first && p.kind == Block::Bullet});
                first = false;
                y += kPitch;
            }
        }
        height_ = y;
    }

    std::string title_, notes_;
    std::vector<Line> lines_;
    float scroll_ = 0.0f, height_ = 0.0f, built_ = -1.0f, half_ = 0.0f;
    Drag drag_ = Drag::None;
    float dragY_ = 0.0f, dragFrom_ = 0.0f;
};

// ---- the windows, one after another ----

enum class Screen { Offer, Notes, Popup };

class Windows {
public:
    enum class Host { None, Title, Options };

    Host host() const { return host_; }

    // The card for a version the start's own check found.
    bool due() const {
        if (asked() || host_ != Host::None || !settingOn("AOM_CHECK_UPDATES", true))
            return false;
        const up::Status s = up::status();
        const char* const skipped = ::kernel::platform::setting("AOM_SKIPPED_UPDATE");
        return s.automatic && s.state == State::Available && s.release && !(skipped && s.release->version == skipped);
    }

    void open(Host host, bool check) {
        *this = Windows();
        asked() = true;
        host_ = host;
        todo_ = check && !up::status().downloaded ? Todo::Check : Todo::None;
        reader_.poll(true);
        take();
    }
    void close() {
        up::cancel();
        host_ = Host::None;
        closing_ = false;
    }
    bool closing() const { return closing_; }

    void update() { update(reader_.poll(false)); }
    void update(mui::MenuInput in) {
        run();
        take();
        if (closing_ || leaving_)
            return;
        if (page_.waiting) {
            if (page_.poll() != 0)
                closing_ = true;
            return;
        }
        if (in.mousePressed)
            for (const mui::LegendHit& h : legend_)
                if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                    in.mousePressed = false;
                    in.back = in.back || h.action == mui::LegendAction::Back;
                    in.confirm = in.confirm || h.action == mui::LegendAction::Confirm;
                }
        if (page_.notice.update(in))
            return;
        if (todo_ == Todo::Download || todo_ == Todo::Install)
            return;
        if (screen_ == Screen::Notes) {
            if (view_.update(in))
                notes_ = false;
        } else if (screen_ == Screen::Offer) {
            static constexpr Act kActs[4] = {Act::Update, Act::Later, Act::Skip, Act::Notes};
            const int k = card_.update(in);
            if (k >= 0)
                mui::playSound("SeList_decide");
            else if (in.back)
                mui::playSound("SeList_cancel");
            if (k >= 0 || in.back)
                act(k >= 0 ? kActs[k] : Act::Later);
        } else {
            act(window_.update(popup_, in));
        }
    }

    void draw(mui::DrawCtx c) {
        c.windowBacked = host_ == Host::Options;
        std::vector<mui::LegendItem> items;
        const mui::LegendItem confirm{mui::LegendAction::Confirm, tr("legend_confirm"), {}},
            back{mui::LegendAction::Back, tr("legend_back"), {}};
        const bool notice = page_.notice.isOpen();
        if (screen_ == Screen::Notes) {
            view_.draw(c);
            items = {ngPopup::directionItem(tr("update_scroll"), true), back};
        } else if (screen_ == Screen::Offer) {
            card_.draw(c, notice);
            items = {confirm, back};
        } else {
            if (!notice)
                window_.draw(popup_, c);
            if (!popup_.rows.empty())
                items.push_back(confirm);
            if (popup_.rows.size() > 1 || popup_.back == Act::Cancel)
                items.push_back(back);
        }
        if (notice) {
            mui::DrawCtx over = c;
            over.windowBacked = true;
            page_.notice.draw(over, kInk, mui::popupBottomAbove(mui::kLegendY));
            items = {confirm};
        }
        legend_ = items.empty() ? std::vector<mui::LegendHit>{}
                                : mui::drawLegend(items, mui::kLegendY, kInk, c, crashUi::lang());
    }

private:
    enum class Todo { None, Check, Download, Install };

    // The updater takes nothing new until its last job has ended.
    void run() {
        const bool done = todo_ == Todo::Check      ? up::startCheck(false, channel())
                          : todo_ == Todo::Download ? up::startDownload()
                          : todo_ == Todo::Install  ? up::installAndRestart()
                                                    : false;
        if (done && todo_ == Todo::Install && !android())
            leaving_ = true;
        if (done)
            todo_ = Todo::None;
    }

    void act(Act a) {
        const up::Release* const r = status_.release.get();
        switch (a) {
        case Act::None:
            return;
        case Act::Update:
            if (!r->inGame)
                byHand_ = true;
            else if (status_.mustAllow)
                allow_ = true;
            else
                todo_ = Todo::Download;
            return;
        case Act::Notes:
            notes_ = true;
            view_.open(*r);
            return;
        case Act::Skip:
            ::kernel::platform::SettingsBackend::get().save("skipped_update", r->version);
            closing_ = true;
            return;
        case Act::Later:
            closing_ = true;
            return;
        case Act::Cancel:
            up::cancel();
            closing_ = status_.state != State::Downloading;
            return;
        case Act::Allow:
            if (status_.state != State::WaitingForPermission)
                todo_ = status_.downloaded ? Todo::Install : Todo::Download;
            return;
        case Act::Install:
            if (status_.state != State::WaitingForInstaller)
                todo_ = Todo::Install;
            return;
        case Act::Retry:
            todo_ = !r ? Todo::Check : status_.downloaded ? Todo::Install : Todo::Download;
            return;
        case Act::Page: {
            const std::string url = r ? r->page : up::releasesPage();
            page_.open([url](std::size_t) { return url; });
            return;
        }
        }
    }

    // This frame's status and the window for it.
    void take() {
        status_ = now();
        if (todo_ == Todo::Check) {
            status_ = {};
            status_.state = State::Checking;
        }
        if (status_.state != State::Available)
            notes_ = allow_ = byHand_ = false;
        const Screen was = screen_;
        const std::string text = popup_.text;
        screen_ = status_.state != State::Available || allow_ || byHand_ ? Screen::Popup
                  : notes_                                               ? Screen::Notes
                                                                         : Screen::Offer;
        if (screen_ == Screen::Popup)
            popup_ = popupFor(status_);
        else if (screen_ == Screen::Offer && (was != Screen::Offer || card_.choices.empty()))
            offer(*status_.release, was == Screen::Notes ? card_.sel : 0);
        if (screen_ != was || popup_.text != text)
            window_.reset();
    }

    void offer(const up::Release& r, int sel) {
        card_ = {};
        card_.title = fill(tr("update_title"), "v", r.version);
        card_.sub = fill(fill(tr(r.size ? "update_sub" : "update_sub_no_size"), "size", sizeText(r.size)), "have",
                         up::runningVersion());
        card_.choices = {{tr("update_now"), tr("update_kept")},
                         {tr("mods_later"), tr("update_later_desc")},
                         {tr("update_skip"), tr("update_skip_desc")},
                         {tr("update_notes"), tr("update_notes_desc")}};
        card_.sel = sel;
        card_.black = kOfferBlack;
    }

    Popup popupFor(const up::Status& s) const {
        const std::string v = s.release ? s.release->version : std::string();
        const std::string later = tr("mods_later"), retry = tr("update_retry"), page = tr("update_open_page"),
                          cancel = tr("mods_cancel"), ok = tr("popup_ok");
        auto choice = [&](const std::string& text, const std::string& first, Act act) {
            return Popup{fill(text, "v", v), {{first, act}, {later, Act::Later}}, Act::Later};
        };
        auto allow = [&] {
            return choice(lines({"update_allow", "update_allow_2", "update_allow_3"}), tr("update_open_settings"),
                          Act::Allow);
        };
        auto meter = [&](Popup p, std::uint64_t done, std::uint64_t total) {
            p.part = total ? static_cast<float>(static_cast<double>(std::min(done, total)) / static_cast<double>(total))
                           : 0.0f;
            p.left = fill(tr("fmt_percent"), "n", std::to_string(static_cast<int>(p.part * 100.0f)));
            const std::uint64_t mb = (std::min(done, total) + (done >= total ? 500000u : 0u)) / 1000000u;
            p.right = fill(fill(tr("update_progress"), "total", sizeText(total)), "done", std::to_string(mb));
            return p;
        };
        if (byHand_)
            return choice(lines({"update_cannot", "update_cannot_2"}), page, Act::Page);
        if (allow_ || (s.state == State::WaitingForPermission && s.mustAllow))
            return allow();
        // Allowed already: the wait for it is over in a moment.
        switch (s.state != State::WaitingForPermission ? s.state : s.downloaded ? State::Ready : State::Downloading) {
        case State::Downloading:
            return meter({fill(tr("update_downloading"), "v", v), {{cancel, Act::Cancel}}, Act::Cancel}, s.done,
                         s.total);
        case State::Verifying:
            return meter({lines({"update_verifying", "update_verifying_2"}), {}, Act::None}, s.total, s.total);
        case State::Ready:
        case State::WaitingForInstaller:
            if (android())
                return choice(lines({"update_ready", "update_android_2", "update_android_3", "update_kept"}),
                              tr("update_install"), Act::Install);
            return {fill(lines({"update_ready", "update_ready_2", "update_kept"}), "v", v),
                    {{tr("update_restart"), Act::Install}},
                    Act::None};
        case State::UpToDate:
            return {tr("update_latest") + "\n" + fill(tr("update_version"), "v", up::runningVersion()),
                    {{ok, Act::Later}},
                    Act::Later};
        case State::Idle:
        case State::Checking:
            return {tr("update_checking"), {{cancel, Act::Cancel}}, Act::Cancel};
        default:  // Failed, and a state this file does not know
            break;
        }
        switch (s.fail) {
        case Fail::Signature:
        case Fail::Damaged:
            return choice(lines({"update_unsafe", "update_nothing"}), retry, Act::Retry);
        case Fail::NoSpace:
            return choice(fill(lines({"update_space", "update_space_2"}), "size",
                               sizeText(s.release ? s.release->room : 0, true)),
                          retry, Act::Retry);
        case Fail::NotWritable:
        case Fail::NoPackage:
            return choice(lines({"update_cannot", "update_cannot_2"}), page, Act::Page);
        case Fail::NewerFormat:  // no version is known
            return choice(tr("update_cannot"), page, Act::Page);
        case Fail::NotAllowed:
            return allow();
        case Fail::Busy:
            return choice(lines({"update_busy", "update_busy_2"}), retry, Act::Retry);
        case Fail::Install:
            return choice(tr("update_nothing"), retry, Act::Retry);
        default:  // Offline, Untrusted, Server, and a failure this file does not know
            if (s.release)
                return choice(lines({"update_failed", "update_connection"}), retry, Act::Retry);
            return {lines({"update_check_failed", "update_connection"}), {{ok, Act::Later}}, Act::Later};
        }
    }

    // Once per start.
    static bool& asked() {
        static bool a = false;
        return a;
    }

    Host host_ = Host::None;
    Todo todo_ = Todo::None;
    bool notes_ = false, allow_ = false, byHand_ = false;  // over an available release
    bool closing_ = false, leaving_ = false;
    up::Status status_;
    Screen screen_ = Screen::Popup;
    Popup popup_;
    PopupWindow window_;
    crashUi::Card card_;
    NotesView view_;
    crashUi::Page page_;
    mui::MenuInputReader reader_;
    std::vector<mui::LegendHit> legend_;
};

inline Windows& windows() {
    static Windows w;
    return w;
}

// ---- over the title menu ----

struct Title {
    std::uint32_t self = 0;
    Uint32 hiddenAt = 0;  // when its lists and logo were told to fade out
    bool shown = false;   // they have, and the window is up
    float t = 0.0f, closeAt = -1.0f;
};
inline Title& title() {
    static Title t;
    return t;
}

}  // namespace updateUi

// main, once the settings can be read: the start's own check, on the updater's thread.
// Name invented: not in the binary
inline void updateCheckAtStart() {
    namespace uu = updateUi;
    bool attended = !crashUi::unattended();
#if !AOM_GITHUB_REPORTS
    attended = attended || std::getenv("AOM_UPDATE_URL") != nullptr;  // a developer's test server
#endif
    if (attended && uu::settingOn("AOM_CHECK_UPDATES", true))
        uu::up::startCheck(true, uu::channel());
}

// A window of the updater is over the title menu: the list takes no pad.
// Name invented: not in the binary
inline bool titleUpdateOpen() {
    return updateUi::windows().host() == updateUi::Windows::Host::Title;
}

// titlemenu's frame while one is: its input, and at its end the title's list and logo back.
// Name invented: not in the binary
inline void titleUpdateInput() {
    using namespace updateUi;
    Title& t = title();
    Windows& w = windows();
    titleWaitTime() = 30.0f;
    if (!t.shown) {
        t.shown = (titleChar::layerGone(t.self, titleChar::listLayerNo()) &&
                   titleChar::layerGone(t.self, titleChar::logoLayerNo(t.self))) ||
                  SDL_GetTicks() - t.hiddenAt >= titleChar::kHideWaitMs;
        return;
    }
    t.t += records::frameStep();
    w.update();
    if (t.closeAt < 0.0f && w.closing())
        t.closeAt = t.t;
    if (t.closeAt < 0.0f || t.t - t.closeAt < records::kPopOut)
        return;
    w.close();
    titleChar::showTitle(t.self, true);
}

// titlemenu's draw. `atRest`: the title's own list is up and nothing is over it, so a version found may be shown.
// Name invented: not in the binary
inline void titleUpdateDraw(std::uint32_t self, std::uint32_t cls, bool atRest) {
    using namespace updateUi;
    Title& t = title();
    Windows& w = windows();
    if (atRest && w.due() && !::aom::dbg::debugToolOwnsMouse()) {
        optionsUi::curLang() = optionsUi::menuLangIndex();
        w.open(Windows::Host::Title, false);
        t = Title();
        t.self = self;
        t.hiddenAt = SDL_GetTicks();
        SpriteMenuSetDispFlag(self, titleChar::listLayerNo(), 0);
        SpriteMenuSetDispFlag(self, titleChar::logoLayerNo(self), 0);
        std::fprintf(stderr, "[update-ui] title: the new version's window opens\n");
    }
    if (titleUpdateOpen() && t.shown)
        w.draw(titleChar::popupCtx(cls, records::popMotion(t.t, t.closeAt).alpha));
}

// The title menu begins again: a window it was left with is gone.
// Name invented: not in the binary
inline void titleUpdateBegin() {
    if (titleUpdateOpen())
        updateUi::windows().close();
}

// options_ui_backend.h's way to Check Now's windows.
// Name invented: not in the binary
inline bool updatesOn() {
    return ::kernel::platform::update::enabled();
}
// Name invented: not in the binary
inline void updateOptionsOpen() {
    updateUi::windows().open(updateUi::Windows::Host::Options, true);
}
// Name invented: not in the binary
inline bool updateOptionsIsOpen() {
    return updateUi::windows().host() == updateUi::Windows::Host::Options;
}
// Name invented: not in the binary
inline void updateOptionsClose() {
    if (updateOptionsIsOpen())
        updateUi::windows().close();
}
// Name invented: not in the binary
inline void updateOptionsInput(const ::manager::menuui::MenuInput& in) {
    updateUi::Windows& w = updateUi::windows();
    w.update(in);
    if (w.closing())
        w.close();
}
// Name invented: not in the binary
inline void updateOptionsDraw(const ::manager::menuui::DrawCtx& c) {
    updateUi::windows().draw(c);
}

}  // namespace gamecore
