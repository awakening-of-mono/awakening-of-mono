#pragma once
// On-screen touch controls: fingers to port 0's buttons and sticks, the
// layout they are tested against and what is visible. Android only; elsewhere AOM_TOUCH_PAD=1 turns it on for tests.
//
// Lengths are layout units: the approved picture is 1600x900 and a unit is the safe area's height / 900.
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../platform/host_menu_mouse_backend.h"
#include "../platform/settings_backend.h"
#include "bindings_backend.h"
#include "pad.h"
#include "touch_feed_backend.h"

namespace kernel {
namespace touchpad {

enum ButtonId : int {
    kL2,
    kL1,
    kDpad,
    kL3,
    kSelect,
    kStart,
    kR3,
    kR2,
    kR1,
    kTriangle,
    kSquare,
    kCircle,
    kCross,
    kButtons
};

struct ButtonDef {
    const char* key;    // its name in touch_layout
    std::uint16_t bit;  // 0: the D-pad
    float cx, cy, w;    // the approved picture's centre and width
    float artW, artH;   // the picture's shape
};
inline constexpr ButtonDef kDefs[kButtons] = {
    {"l2", PadButton::L2, 106, 76, 126, 290, 200},
    {"l1", PadButton::L1, 106, 196, 126, 290, 200},
    {"dpad", 0, 126, 390, 176, 180, 190},
    {"l3", PadButton::L3, 126, 560, 92, 180, 170},
    {"select", PadButton::SELECT, 216, 80, 74, 200, 200},
    {"start", PadButton::START, 1384, 80, 74, 200, 190},
    {"r3", PadButton::R3, 1274, 78, 92, 180, 170},
    {"r2", PadButton::R2, 1494, 76, 126, 290, 200},
    {"r1", PadButton::R1, 1494, 196, 126, 290, 200},
    {"triangle", PadButton::TRIANGLE, 1384, 326, 106, 200, 190},
    {"square", PadButton::SQUARE, 1274, 434, 106, 200, 190},
    {"circle", PadButton::CIRCLE, 1494, 434, 106, 200, 190},
    {"cross", PadButton::CROSS, 1384, 542, 106, 200, 190},
};

inline constexpr float kFrameW = 1600.0f, kFrameH = 900.0f, kMinFrameW = 1200.0f;
inline constexpr float kStickRestX = 300.0f, kStickRestY = 700.0f;
inline constexpr float kStickTravel = 78.0f, kAimTravel = 92.0f, kAimSlop = 14.0f;
inline constexpr float kLockSlide = 150.0f, kLockAt = 0.75f * kLockSlide;
inline constexpr float kLockReach = 120.0f, kLockH = 112.0f;  // the lock place: from the button out to its end
inline constexpr float kMinHit = 80.0f, kDragSlop = 12.0f;
inline constexpr std::uint32_t kHideMs = 2000, kFadeMs = 250, kMinPressMs = 60;
inline constexpr int kButtonSizeMin = 70, kButtonSizeMax = 150, kAllSizeMin = 70, kAllSizeMax = 130;
inline constexpr int kOpacityMin = 10, kOpacityMax = 100, kOpacityDefault = 50;

// A button's place: distances from the edges (or the middle line) it hangs from.
struct Place {
    char h = 'L';  // L, R
    char v = 'T';  // T, C, B
    float dx = 0, dy = 0;
    int size = 100;
};
inline Place defaultPlace(int b) {
    const ButtonDef& d = kDefs[b];
    Place p;
    p.h = d.cx < kFrameW * 0.5f ? 'L' : 'R';
    p.dx = p.h == 'L' ? d.cx : kFrameW - d.cx;
    p.v = d.cy < 300.0f ? 'T' : 'C';
    p.dy = p.v == 'T' ? d.cy : d.cy - kFrameH * 0.5f;
    return p;
}

struct Layout {
    Place at[kButtons];
    int size = 100;
    int opacity = kOpacityDefault;
    Layout() {
        for (int b = 0; b < kButtons; ++b)
            at[b] = defaultPlace(b);
    }
};

inline std::string layoutText(const Layout& l) {
    std::string s;
    for (int b = 0; b < kButtons; ++b) {
        const Place d = defaultPlace(b);
        const Place& p = l.at[b];
        if (p.h == d.h && p.v == d.v && p.dx == d.dx && p.dy == d.dy && p.size == d.size)
            continue;
        char t[96];
        std::snprintf(t, sizeof(t), "%s%s %c%d %c%d %d", s.empty() ? "" : ", ", kDefs[b].key, p.h,
                      static_cast<int>(std::lround(p.dx)), p.v, static_cast<int>(std::lround(p.dy)), p.size);
        s += t;
    }
    return s;
}
inline void layoutParse(const char* s, Layout& l) {
    while (s && *s) {
        char key[16] = {}, h = 0, v = 0;
        int dx = 0, dy = 0, size = 0;
        if (std::sscanf(s, " %15[a-z0-9] %c%d %c%d %d", key, &h, &dx, &v, &dy, &size) == 6 && (h == 'L' || h == 'R') &&
            (v == 'T' || v == 'C' || v == 'B'))
            for (int b = 0; b < kButtons; ++b)
                if (std::string(kDefs[b].key) == key)
                    l.at[b] = {h, v, static_cast<float>(dx), static_cast<float>(dy),
                               std::clamp(size, kButtonSizeMin, kButtonSizeMax)};
        while (*s && *s != ',')
            ++s;
        if (*s)
            ++s;
    }
}

enum class Role { None, Button, Stick, Camera };
struct Finger {
    SDL_FingerID id = 0;
    float x = 0, y = 0, x0 = 0, y0 = 0;  // window units
    float camX = 0, camY = 0;            // where the camera drag was last read
    Role role = Role::None;
    int button = -1;
    bool pad = false;      // the pad's, not the menus'
    bool primary = false;  // the finger SDL also sends as a mouse
    bool noLock = false;   // it took a locked button over: locks again only after sliding back
    bool dragging = false;
};

// What the game side knows, set once a frame (link/bridges/touch_pad.h).
struct Host {
    bool controller = false;  // a controller is attached
    bool coop = false;
    bool setup = false;                        // the first start's screens
    bool freePlay = false;                     // the player has control: no menu, title, cutscene or load
    bool photo = false;                        // photo mode is open
    bool aiming = false;                       // Attack holds the weapon's sight
    bool aimRight = false;                     // the sight reads the right stick
    bool (*windowAt)(float, float) = nullptr;  // a debug or mod window lies there
    float inset[4] = {0, 0, 0, 0};             // the display's unsafe left, top, right, bottom, window units
};

// A clickable item of the menu on screen, in sprite coordinates.
struct MenuItem {
    float x0, y0, x1, y1;
    std::uint32_t at;
};

struct Pad {
    Layout layout;
    std::uint32_t seenSettings = ~0u;
    bool on = true, ticks = true;  // touch_controls, touch_vibration
    Host host;
    int winW = 0, winH = 0;
    std::vector<Finger> fingers;
    std::uint32_t lastTouch = 0;
    std::uint32_t pressedAt[kButtons] = {}, pressedPoll[kButtons] = {};
    bool linger[kButtons] = {};
    std::uint16_t dpadBits = 0;  // the arms the D-pad finger is on
    int locked = -1;             // the button Grab was locked on
    float camVX = 0, camVY = 0;
    std::uint64_t lastFrame = 0;
    int tickQueue = 0;          // touch ticks to play
    MenuItem list{};            // the pause list's window (menuList)
    bool aside[kButtons] = {};  // yieldToList
    float dpadDrop = 0.0f;      // the same: the D-pad's way down, window pixels
    bool heldMouse = false;
    std::vector<MenuItem> items;
    bool (*toSprite)(float, float, float&, float&) = nullptr;  // window units to sprite coordinates

    bool editing = false;
    int selected = -1;
    float sizeBox[4] = {0, 0, 0, 0};  // the size box's rectangle, window units; empty when none
};
inline Pad& pad() {
    static Pad p;
    return p;
}

inline bool built() {
#ifdef __ANDROID__
    return true;
#else
    static const bool on = [] {
        const char* v = std::getenv("AOM_TOUCH_PAD");
        return v && std::atoi(v) != 0;
    }();
    return on;
#endif
}

inline int settingNumber(const char* env, int fallback, int lo, int hi) {
    const char* v = ::kernel::platform::setting(env);
    return v && *v ? std::clamp(std::atoi(v), lo, hi) : fallback;
}
inline void readSettings() {
    Pad& p = pad();
    if (p.seenSettings == ::kernel::platform::settingsGeneration())
        return;
    p.seenSettings = ::kernel::platform::settingsGeneration();
    p.on = settingNumber("AOM_TOUCH_CONTROLS", 1, 0, 1) != 0;
    p.ticks = settingNumber("AOM_TOUCH_VIBRATION", 1, 0, 1) != 0;
    Layout l;
    layoutParse(::kernel::platform::setting("AOM_TOUCH_LAYOUT"), l);
    l.size = settingNumber("AOM_TOUCH_SIZE", 100, kAllSizeMin, kAllSizeMax);
    l.opacity = settingNumber("AOM_TOUCH_OPACITY", kOpacityDefault, kOpacityMin, kOpacityMax);
    p.layout = l;
}

struct Area {
    float x = 0, y = 0, w = 0, h = 0, k = 1;
};
inline Area area() {
    const Pad& p = pad();
    Area a;
    a.x = p.host.inset[0];
    a.y = p.host.inset[1];
    a.w = std::max(1.0f, static_cast<float>(p.winW) - p.host.inset[0] - p.host.inset[2]);
    a.h = std::max(1.0f, static_cast<float>(p.winH) - p.host.inset[1] - p.host.inset[3]);
    a.k = std::min(a.h / kFrameH, a.w / kMinFrameW);
    return a;
}

struct Box {
    float cx = 0, cy = 0, w = 0, h = 0;
};
inline Box homeBox(int b) {
    const Pad& p = pad();
    const Area a = area();
    const Place& at = p.layout.at[b];
    Box r;
    r.w = kDefs[b].w * a.k * static_cast<float>(p.layout.size * at.size) / 10000.0f;
    r.h = r.w * kDefs[b].artH / kDefs[b].artW;
    r.cx = at.h == 'L' ? a.x + at.dx * a.k : a.x + a.w - at.dx * a.k;
    r.cy = at.v == 'T' ? a.y + at.dy * a.k : at.v == 'B' ? a.y + a.h - at.dy * a.k : a.y + a.h * 0.5f + at.dy * a.k;
    r.cx = std::clamp(r.cx, a.x + r.w * 0.5f, std::max(a.x + r.w * 0.5f, a.x + a.w - r.w * 0.5f));
    if (b == kDpad)
        r.cy += p.dpadDrop;
    r.cy = std::clamp(r.cy, a.y + r.h * 0.5f, std::max(a.y + r.h * 0.5f, a.y + a.h - r.h * 0.5f));
    return r;
}
// The way Grab slides to its lock: toward the middle of the screen.
inline float lockSide(int b) {
    const Area a = area();
    return homeBox(b).cx > a.x + a.w * 0.5f ? -1.0f : 1.0f;
}

inline int buttonOfAction(int action) {
    const std::uint16_t bit = ::kernel::bindings::padButtonForAction(action, 0);
    for (int b = 0; b < kButtons && bit != 0; ++b)
        if (kDefs[b].bit == bit)
            return b;
    return -1;
}

inline Finger* fingerOn(int b) {
    for (Finger& f : pad().fingers)
        if (f.role == Role::Button && f.button == b)
            return &f;
    return nullptr;
}
inline Finger* fingerAs(Role r) {
    for (Finger& f : pad().fingers)
        if (f.role == r)
            return &f;
    return nullptr;
}

// How far below its button the lock sits: level with it, or a row down or up where other buttons are in the way (R2
// has R3 and Start beside it).
inline float lockDrop(int b) {
    const float k = area().k;
    const Box home = homeBox(b);
    const float slot = home.cx + lockSide(b) * kLockSlide * k, outer = slot + lockSide(b) * kLockReach * k;
    const float x0 = std::min(outer, slot) - (outer < slot ? 0.0f : home.w * 0.5f);
    const float x1 = std::max(outer, slot) + (outer < slot ? home.w * 0.5f : 0.0f);
    const float row = (kLockH + 6.0f) * k, hh = kLockH * 0.5f * k;
    for (const float d : {0.0f, row, -row, 2.0f * row, -2.0f * row}) {
        const float y = home.cy + d;
        bool clear = y - hh >= 0.0f && y + hh <= area().y + area().h;
        for (int o = 0; o < kButtons && clear; ++o) {
            const Box r = homeBox(o);
            clear = o == b || r.cx + r.w * 0.5f <= x0 || r.cx - r.w * 0.5f >= x1 || r.cy + r.h * 0.5f <= y - hh ||
                    r.cy - r.h * 0.5f >= y + hh;
        }
        if (clear)
            return d;
    }
    return 0.0f;
}
// How far (0..1) the Grab button lies along its slide now.
inline float lockSlideOf(int b) {
    const Pad& p = pad();
    if (Finger* f = fingerOn(b); f && b == buttonOfAction(::kernel::bindings::kGrab) && p.host.freePlay) {
        const float base = f->noLock ? 1.0f : 0.0f;
        return std::clamp(base + (f->x - f->x0) * lockSide(b) / (kLockSlide * area().k), 0.0f, 1.0f);
    }
    return p.locked == b ? 1.0f : 0.0f;
}
// Where the button is drawn and touched now.
inline Box boxOf(int b) {
    Box r = homeBox(b);
    if (const float t = lockSlideOf(b); t > 0.0f) {
        r.cx += t * lockSide(b) * kLockSlide * area().k;
        r.cy += t * lockDrop(b);
    }
    return r;
}

inline bool menuUp() {
    return ::kernel::platform::hostMenuWantsMouse() && !pad().host.photo;
}

inline int buttonAt(float x, float y) {
    const float k = area().k;
    int best = -1;
    float bestD = 0;
    for (int b = 0; b < kButtons; ++b)
        for (int place = 0; place < (pad().locked == b ? 2 : 1); ++place) {
            if (pad().aside[b])
                continue;
            const Box r = place == 0 ? boxOf(b) : homeBox(b);
            const float hw = std::max(r.w, kMinHit * k) * 0.5f, hh = std::max(r.h, kMinHit * k) * 0.5f;
            if (std::fabs(x - r.cx) > hw || std::fabs(y - r.cy) > hh)
                continue;
            const float d = std::hypot(x - r.cx, y - r.cy);
            if (best < 0 || d < bestD) {
                best = b;
                bestD = d;
            }
        }
    return best;
}

// The menus publish what a finger can press on them, each frame it is drawn or read.
inline void menuItem(float x0, float y0, float x1, float y1) {
    if (!feed().active && !pad().editing)
        return;
    std::vector<MenuItem>& v = pad().items;
    const std::uint32_t now = SDL_GetTicks();
    for (MenuItem& i : v)
        if (i.x0 == x0 && i.y0 == y0 && i.x1 == x1 && i.y1 == y1) {
            i.at = now;
            return;
        }
    v.push_back({x0, y0, x1, y1, now});
}
// The pause list's window, each frame it is open. Where the pad would lie on it (a 4:3 display) the D-pad moves below
// it and the buttons the pause has no use for step aside.
inline void menuList(const float (&w)[4]) {
    if (feed().active)
        pad().list = {w[0], w[1], w[2], w[3], SDL_GetTicks()};
}
inline void yieldToList() {
    Pad& p = pad();
    std::fill(std::begin(p.aside), std::end(p.aside), false);
    p.dpadDrop = 0.0f;
    if (p.list.at == 0 || SDL_GetTicks() - p.list.at > 150 || p.editing || !p.toSprite)
        return;
    for (const int b : {kL2, kL1, kDpad, kL3, kSelect, kR3, kR2, kR1}) {
        const Box r = homeBox(b);
        const float top = r.cy - r.h * 0.5f;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (!p.toSprite(r.cx - r.w * 0.5f, top, x0, y0) || !p.toSprite(r.cx + r.w * 0.5f, top + r.h, x1, y1) ||
            x0 >= p.list.x1 || x1 <= p.list.x0 || y0 >= p.list.y1 || y1 <= p.list.y0)
            continue;
        if (b == kDpad)
            p.dpadDrop = (p.list.y1 - y0) * r.h / (y1 - y0);
        else
            p.aside[b] = true;
    }
}
inline bool menuItemAt(float x, float y) {
    Pad& p = pad();
    float sx = 0, sy = 0;
    if (!p.toSprite || !p.toSprite(x, y, sx, sy))
        return false;
    const std::uint32_t now = SDL_GetTicks();
    for (const MenuItem& i : p.items)
        if (now - i.at <= 150 && sx >= i.x0 && sx <= i.x1 && sy >= i.y0 && sy <= i.y1)
            return true;
    return false;
}

inline bool logOn() {
    static const bool on = std::getenv("AOM_TOUCH_LOG") != nullptr;
    return on;
}

inline void dropLock(const char* why) {
    Pad& p = pad();
    if (p.locked < 0)
        return;
    if (logOn())
        SDL_Log("[touch] lock dropped: %s", why);
    p.locked = -1;
}

inline void save(const char* key, const std::string& v) {
    ::kernel::platform::SettingsBackend::get().save(key, v);
}
inline void saveLayout() {
    const Layout l = pad().layout;
    save("touch_layout", layoutText(l));
    save("touch_size", std::to_string(l.size));
    save("touch_opacity", std::to_string(l.opacity));
}

inline std::uint16_t dpadArm(float dx, float dy, float half) {
    if (std::hypot(dx, dy) < half * 0.2f)
        return 0;
    if (std::fabs(dx) > std::fabs(dy))
        return dx < 0 ? PadButton::LEFT : PadButton::RIGHT;
    return dy < 0 ? PadButton::UP : PadButton::DOWN;
}

inline void press(Finger& f, int b) {
    Pad& p = pad();
    f.role = Role::Button;
    f.button = b;
    p.pressedAt[b] = SDL_GetTicks();
    p.pressedPoll[b] = feed().polls;
    p.linger[b] = true;
    ++p.tickQueue;
    if (p.locked == b) {
        f.noLock = true;
        // Held at home, the button starts from home.
        if (std::fabs(f.x - homeBox(b).cx) < std::fabs(f.x - boxOf(b).cx))
            f.noLock = false;
        p.locked = -1;
    }
    if (logOn())
        SDL_Log("[touch] poll %u press %s", static_cast<unsigned>(feed().polls), kDefs[b].key);
}

// An empty spot: the stick on the left half, the camera on the right.
inline void takeStick(Finger& f) {
    const Area a = area();
    const Role r = f.x < a.x + a.w * 0.5f ? Role::Stick : Role::Camera;
    if (!fingerAs(r))
        f.role = r;
}

inline void editDown(Finger& f);
inline void editMove(Finger& f);
inline void editUp(Finger& f);

inline void fingerDown(Finger f) {
    Pad& p = pad();
    f.x0 = f.camX = f.x;
    f.y0 = f.camY = f.y;
    f.primary = p.fingers.empty();
    p.lastTouch = SDL_GetTicks();
    const bool window = p.host.windowAt && p.host.windowAt(f.x, f.y);
    if (!window && (feed().active || p.editing)) {
        ::kernel::bindings::lastDeviceCell() = ::kernel::bindings::kDevicePad;
        if (p.editing) {
            editDown(f);
        } else if (!menuUp()) {
            f.pad = true;
            if (const int b = buttonAt(f.x, f.y); b >= 0)
                press(f, b);
            else
                takeStick(f);
        } else if (!menuItemAt(f.x, f.y)) {
            if (const int b = buttonAt(f.x, f.y); b >= 0) {
                f.pad = true;
                press(f, b);
            } else if (feed().mapUp()) {
                f.pad = true;
                takeStick(f);
            }
        }
    }
    p.fingers.push_back(f);
}

inline void fingerUp(SDL_FingerID id) {
    Pad& p = pad();
    for (std::size_t i = 0; i < p.fingers.size(); ++i) {
        Finger f = p.fingers[i];
        if (f.id != id)
            continue;
        p.lastTouch = SDL_GetTicks();
        if (p.editing)
            editUp(f);
        const bool lock = f.role == Role::Button && !f.noLock && lockSlideOf(f.button) >= kLockAt / kLockSlide;
        p.fingers.erase(p.fingers.begin() + static_cast<std::ptrdiff_t>(i));
        if (lock) {
            p.locked = f.button;
            if (logOn())
                SDL_Log("[touch] poll %u locked %s", static_cast<unsigned>(feed().polls), kDefs[f.button].key);
        }
        return;
    }
}

inline void fingerMove(SDL_FingerID id, float x, float y) {
    Pad& p = pad();
    for (Finger& f : p.fingers) {
        if (f.id != id)
            continue;
        const bool was = f.role == Role::Button && lockSlideOf(f.button) >= kLockAt / kLockSlide;
        f.x = x;
        f.y = y;
        if (p.editing)
            editMove(f);
        if (f.role != Role::Button)
            return;
        const float slide = lockSlideOf(f.button);
        if (f.noLock && slide < 0.5f) {
            f.noLock = false;
            f.x0 = f.x - slide * lockSide(f.button) * kLockSlide * area().k;
        }
        if (!was && !f.noLock && slide >= kLockAt / kLockSlide)
            ++p.tickQueue;
        return;
    }
}

inline void releaseAll(const char* why) {
    Pad& p = pad();
    p.fingers.clear();
    std::fill(std::begin(p.linger), std::end(p.linger), false);
    dropLock(why);
}

inline void onEvent(const SDL_Event& e) {
    Pad& p = pad();
    if (!built())
        return;
    switch (e.type) {
    case SDL_MOUSEBUTTONDOWN:
        feed().ownsMouse = e.button.which == SDL_TOUCH_MOUSEID;
        ::kernel::platform::hostMenuMouse().tapped = feed().ownsMouse;
        if (p.heldMouse)
            ::kernel::platform::hostMenuMouseHeldBack() = p.heldMouse = false;
        break;
    case SDL_MOUSEMOTION:
        if (e.motion.which != SDL_TOUCH_MOUSEID)
            feed().ownsMouse = false;
        break;
    case SDL_FINGERDOWN: {
        Finger f;
        f.id = e.tfinger.fingerId;
        f.x = e.tfinger.x * static_cast<float>(p.winW);
        f.y = e.tfinger.y * static_cast<float>(p.winH);
        fingerDown(f);
        break;
    }
    case SDL_FINGERMOTION:
        fingerMove(e.tfinger.fingerId, e.tfinger.x * static_cast<float>(p.winW),
                   e.tfinger.y * static_cast<float>(p.winH));
        break;
    case SDL_FINGERUP:
        fingerUp(e.tfinger.fingerId);
        break;
    case SDL_APP_WILLENTERBACKGROUND:
        releaseAll("background");
        break;
    default:
        break;
    }
}

// A drag to the right stick: the mouse camera's curve (PadSystem::mouseAxis) with layout units a 60 Hz field for
// counts, so Camera Speed and the invert options apply to it.
inline std::uint8_t camAxis(float v) {
    if (std::fabs(v) < 0.02f)
        return 128;
    const float d = std::copysign(PAD_DEADZONE + 0.02f + (1.0f - PAD_DEADZONE - 0.02f) * std::fabs(v), v);
    return static_cast<std::uint8_t>(std::clamp(128.0f + d * 127.0f, 0.0f, 255.0f));
}
inline std::uint8_t stickAxis(float v) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(128.0f + v * 127.0f), 0l, 255l));
}

inline bool inUse() {
    const Pad& p = pad();
    return built() && p.on && !p.host.controller && !p.host.coop;
}

// AOM_TOUCH_LOG: what the pad holds, each time it changes (sticks in steps of 16).
inline void logChange() {
    static std::uint16_t s_bits = 0;
    static int s_stick[4] = {8, 8, 8, 8};
    const Feed& f = feed();
    int stick[4];
    for (int i = 0; i < 4; ++i)
        stick[i] = f.sticks[i] / 16;
    if (f.bits == s_bits && std::equal(stick, stick + 4, s_stick))
        return;
    s_bits = f.bits;
    std::copy(stick, stick + 4, s_stick);
    SDL_Log("[touch] poll %u bits %04x left %d,%d right %d,%d lock %d", static_cast<unsigned>(f.polls), f.bits,
            f.sticks[0], f.sticks[1], f.sticks[2], f.sticks[3], pad().locked);
}

// Once a host frame, after the window's events and before the menus' mouse sample.
inline void frame() {
    Pad& p = pad();
    Feed& out = feed();
    if (!built())
        return;
    readSettings();
    const std::uint32_t now = SDL_GetTicks();
    yieldToList();
    out.pictures = inUse();
    const bool active = out.pictures && !p.host.setup;
    if (active != out.active) {
        out.active = active;
        releaseAll(p.host.controller ? "controller" : p.host.coop ? "co-op" : p.host.setup ? "first start" : "off");
        p.lastTouch = now;
        if (active)
            ::kernel::bindings::lastDeviceCell() = ::kernel::bindings::kDevicePad;
        SDL_Log("[touch] pad %s", active ? "on" : "off");
    }
    if (p.locked >= 0) {
        if (menuUp())
            dropLock("menu");
        else if (!p.host.freePlay)
            dropLock(p.host.photo ? "photo mode" : "no control");
        else if (p.locked != buttonOfAction(::kernel::bindings::kGrab))
            dropLock("binding");
    }
    p.items.erase(std::remove_if(p.items.begin(), p.items.end(), [&](const MenuItem& i) { return now - i.at > 500; }),
                  p.items.end());

    out.bits = 0;
    std::fill(std::begin(out.sticks), std::end(out.sticks), std::uint8_t{128});
    const std::uint64_t t = SDL_GetPerformanceCounter();
    const float dt = std::clamp(
        static_cast<float>(static_cast<double>(t - p.lastFrame) / static_cast<double>(SDL_GetPerformanceFrequency())),
        0.001f, 0.1f);
    p.lastFrame = t;
    bool mouse = false;
    for (const Finger& f : p.fingers)
        mouse = mouse || (f.primary && f.pad);
    if (mouse && (active || p.editing))
        ::kernel::platform::hostMenuMouseHeldBack() = p.heldMouse = true;
    if (!active || p.editing)
        return;

    const Area a = area();
    if (menuUp() && !out.mapUp())
        for (Finger& f : p.fingers)
            if (f.role == Role::Stick || f.role == Role::Camera)
                f.role = Role::None;

    for (int b = 0; b < kButtons; ++b) {
        const Finger* f = fingerOn(b);
        if (b == kDpad) {
            const Box r = homeBox(b);
            if (f)
                p.dpadBits = dpadArm(f->x - r.cx, f->y - r.cy, r.w * 0.5f);
            else if (!p.linger[b])
                p.dpadBits = 0;
        }
        if (p.linger[b] && now - p.pressedAt[b] >= kMinPressMs && out.polls - p.pressedPoll[b] >= 2)
            p.linger[b] = false;
        if (f || p.linger[b] || p.locked == b)
            out.bits = static_cast<std::uint16_t>(out.bits | (b == kDpad ? p.dpadBits : kDefs[b].bit));
    }

    auto deflect = [&](const Finger& f, float travel, int axis) {
        float dx = (f.x - f.x0) / (travel * a.k), dy = (f.y - f.y0) / (travel * a.k);
        const float m = std::hypot(dx, dy);
        if (m > 1.0f) {
            dx /= m;
            dy /= m;
        }
        out.sticks[axis] = stickAxis(dx);
        out.sticks[axis + 1] = stickAxis(dy);
    };
    float vx = 0, vy = 0;
    if (Finger* c = fingerAs(Role::Camera)) {
        const float per = 1.0f / (a.k * dt * 60.0f * 12.0f);
        vx = std::clamp((c->x - c->camX) * per, -1.0f, 1.0f);
        vy = std::clamp((c->y - c->camY) * per, -1.0f, 1.0f);
        c->camX = c->x;
        c->camY = c->y;
    }
    // Touch reports and frames beat against each other; about 40 ms of smoothing keeps the turn even.
    const float s = 1.0f - std::exp(-dt / 0.04f);
    p.camVX += (vx - p.camVX) * s;
    p.camVY += (vy - p.camVY) * s;
    out.sticks[2] = camAxis(p.camVX);
    out.sticks[3] = camAxis(p.camVY);
    if (Finger* m = fingerAs(Role::Stick))
        deflect(*m, kStickTravel, 0);
    if (const Finger* f = fingerOn(buttonOfAction(::kernel::bindings::kAttack));
        f && p.host.aiming && std::hypot(f->x - f->x0, f->y - f->y0) > kAimSlop * a.k)
        deflect(*f, kAimTravel, p.host.aimRight ? 2 : 0);
    if (logOn())
        logChange();
}

// ---- Edit Layout -----------------------------------------------------------------------------------------------

inline void placeAt(int b, float cx, float cy) {
    const Area a = area();
    const Box r = homeBox(b);
    cx = std::clamp(cx, a.x + r.w * 0.5f, a.x + a.w - r.w * 0.5f) - a.x;
    cy = std::clamp(cy, a.y + r.h * 0.5f, a.y + a.h - r.h * 0.5f) - a.y;
    Place& at = pad().layout.at[b];
    at.h = cx < a.w * 0.5f ? 'L' : 'R';
    at.dx = std::round((at.h == 'L' ? cx : a.w - cx) / a.k);
    at.v = cy < a.h / 3.0f ? 'T' : cy > a.h * 2.0f / 3.0f ? 'B' : 'C';
    at.dy = std::round((at.v == 'T' ? cy : at.v == 'B' ? a.h - cy : cy - a.h * 0.5f) / a.k);
}

inline void editDown(Finger& f) {
    Pad& p = pad();
    const float* s = p.sizeBox;
    if (p.selected >= 0 && f.x >= s[0] && f.x <= s[2] && f.y >= s[1] && f.y <= s[3]) {
        f.pad = true;
        const float t = (f.x - s[0]) / (s[2] - s[0]);
        const int step = t < 1.0f / 3.0f ? -5 : t > 2.0f / 3.0f ? 5 : 0;
        int& size = p.layout.at[p.selected].size;
        const int next = std::clamp(size + step, kButtonSizeMin, kButtonSizeMax);
        if (next != size) {
            size = next;
            ++p.tickQueue;
            saveLayout();
        }
        return;
    }
    if (menuItemAt(f.x, f.y))
        return;
    const int b = buttonAt(f.x, f.y);
    f.button = b;
    f.pad = b >= 0;
    if (b < 0)
        p.selected = -1;
}
inline void editMove(Finger& f) {
    if (f.button < 0)
        return;
    const float k = area().k;
    if (!f.dragging && std::hypot(f.x - f.x0, f.y - f.y0) > kDragSlop * k) {
        f.dragging = true;
        const Box r = homeBox(f.button);
        f.camX = r.cx - f.x0;
        f.camY = r.cy - f.y0;
        pad().selected = -1;
    }
    if (f.dragging)
        placeAt(f.button, f.x + f.camX, f.y + f.camY);
}
inline void editUp(Finger& f) {
    if (f.button < 0)
        return;
    if (f.dragging)
        saveLayout();
    else
        pad().selected = f.button;
}

inline void restoreLayout() {
    Pad& p = pad();
    p.layout = Layout();
    p.selected = -1;
    saveLayout();
}

}  // namespace touchpad
}  // namespace kernel
