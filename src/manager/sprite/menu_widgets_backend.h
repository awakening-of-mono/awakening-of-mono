#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
// Host menu widgets (PC upgrade, setting options_ui): the
// pieces a host-drawn menu shares with the others that grow one (Options, and later the pause and save
// screens). Menu input read from the keyboard, the gamepad and the mouse with the last-used device;
// font text, button pictures and runtime keycaps drawn in sprite coordinates (the display's centre is
// the origin, as SpriteBackend::draw places a quad); the flat centred button legend; the Yes / No popup.
#include <bgfx/bgfx.h>
#include <SDL.h>
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include "../../kernel/platform/android_lifecycle_backend.h"
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/pad/pad_devices_backend.h"
#include "../../kernel/pad/touch_pad_backend.h"
#include "../../debug/harness/pad_script.h"
#include "../../kernel/platform/settings_backend.h"
#include "../input/menu_back_button_backend.h"
#include "sprite_backend.h"
#include "text_font_backend.h"
#include "text_roles_backend.h"
#include "text_menu_backend.h"

namespace manager {
inline int32_t sePlaySystemSound(int32_t seId);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);
inline void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);
inline void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                             float angle, uint32_t layerIndex, uint32_t cornerSelector);
inline float spriteMenuEvalKeyTrack(std::uint32_t node, std::uint32_t keys,
                                    int32_t count);  // sprite/sprite_menu_retail_engine.h

namespace menuui {

// ---- settings and sounds ----

// A setting by its ini key (the environment's AOM_<KEY> wins, as for every setting).
inline const char* settingRaw(const char* key) {
    std::string env = "AOM_";
    for (const char* p = key; *p; ++p)
        env += static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
    return ::kernel::platform::setting(env.c_str());
}
inline int settingInt(const char* key, int def) {
    const char* v = settingRaw(key);
    return (v && *v) ? std::atoi(v) : def;
}
inline float settingFloat(const char* key, float def) {
    const char* v = settingRaw(key);
    return (v && *v) ? static_cast<float>(std::atof(v)) : def;
}

inline void playSound(const char* seList) {
    ::manager::sePlaySystemSound(
        static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(seList))));
}

// ---- input ----

// The legend and the Bindings screen show the device the player pressed a button on last
// (kernel::bindings::lastDevice, kept by the pad poll).
inline bool padShown() {
    return ::kernel::bindings::lastDevice() == ::kernel::bindings::kDevicePad;
}

// The keyboard's tab keys: Q left, E right, in the keyboard's place like W A S D, whatever pad buttons
// their actions sit on (Modern puts Action, E, on L1 and Horse Control, Q, on R1). Page Up / Page Down
// when Back's key has been bound onto Q or E.
inline std::uint32_t menuTabKey(int dir) {
    const std::uint32_t back = ::kernel::platform::menuBackKey();
    if (back != SDL_SCANCODE_Q && back != SDL_SCANCODE_E)
        return dir < 0 ? SDL_SCANCODE_Q : SDL_SCANCODE_E;
    return dir < 0 ? SDL_SCANCODE_PAGEUP : SDL_SCANCODE_PAGEDOWN;
}

// Whether a bindings input code (a scancode, a mouse button; not the wheel) is held now.
inline bool inputHeld(std::uint32_t code) {
    namespace kb = ::kernel::bindings;
    if (code > 0 && code < SDL_NUM_SCANCODES) {
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        return ks && ks[code] != 0;
    }
    if (code > kb::kMouse && code <= kb::kMouse + 8)
        return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(code - kb::kMouse)) != 0;
    return false;
}

// A bindings input code as a picture token (keycap, mouse or wheel picture); empty for none.
inline std::string inputToken(std::uint32_t code) {
    namespace kb = ::kernel::bindings;
    if (code == kb::kWheelUp)
        return "WHEEL_UP";
    if (code == kb::kWheelDown)
        return "WHEEL_DOWN";
    if (code > kb::kMouse && code <= kb::kMouse + 8) {
        static const char* const kMice[] = {"MOUSE_L", "MOUSE_M", "MOUSE_R", "MOUSE_X1", "MOUSE_X2"};
        const std::uint32_t n = code - kb::kMouse;
        return n <= 5 ? std::string(kMice[n - 1]) : "CAP:M" + std::to_string(n);
    }
    if (code > 0 && code < SDL_NUM_SCANCODES)
        return "KEY:" + std::to_string(code);
    return "";
}

struct MenuInput {
    bool up = false, down = false, left = false, right = false;  // with key repeat
    bool confirm = false, back = false, restore = false, start = false;
    bool tabPrev = false, tabNext = false;
    bool mouseValid = false, mouseMoved = false;
    bool mousePressed = false, mouseDown = false, mouseReleased = false;
    float mouseX = 0.0f, mouseY = 0.0f;  // sprite coordinates
};

inline SDL_GameController* menuController() {
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return nullptr;
    // Single player: the pad port 0 follows, the one that pressed last (runtime::hostPadFollowActive).
    if (!::kernel::platform::coopOn() && ::kernel::bindings::lastPadInstanceCell() >= 0)
        if (SDL_GameController* c = SDL_GameControllerFromInstanceID(::kernel::bindings::lastPadInstanceCell()))
            if (SDL_GameControllerGetAttached(c))
                return c;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!::kernel::pad_devices::isPad(i))
            continue;
        if (SDL_GameController* c = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i)))
            return c;
    }
    return nullptr;
}

// The display's 4:3 rect in host pixels, the frame size and origin as SpriteBackend::draw maps a quad:
// host x = vx + (x + orgX) / fbW * vw.
struct DisplayMap {
    float vx = 0, vy = 0, vw = 0, vh = 0, winW = 0, winH = 0, fbW = 640, fbH = 512, orgX = 320, orgY = 256;
    float sx() const { return vw / fbW; }
    float sy() const { return vh / fbH; }
};
inline bool displayMap(DisplayMap& m) {
    if (!::kernel::GsPath1Backend::displayRect(m.vx, m.vy, m.vw, m.vh, m.winW, m.winH))
        return false;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    m.fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
    m.fbH = static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
    m.orgX = 2048.0f - static_cast<float>(gsv.displayOffset & 0xFFFF) / 16.0f;
    m.orgY = 2048.0f - static_cast<float>((gsv.displayOffset >> 32) & 0xFFFF) / 16.0f;
    return m.vw > 0 && m.vh > 0 && m.fbW > 0 && m.fbH > 0;
}

// Window pixel (x, y) of a winW x winH window to sprite coordinates (the display's centre the origin). inside: the
// picture is shown there; false in the bars beside it.
inline bool windowToSprite(float x, float y, int winW, int winH, float& sx, float& sy, bool& inside) {
    DisplayMap dm;
    if (winW <= 0 || winH <= 0 || !displayMap(dm))
        return false;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    float hx = x * dm.winW / static_cast<float>(winW), hy = y * dm.winH / static_cast<float>(winH);
    inside = true;
    if (gsv.active && gsv.presentOwn && gsv.winW != 0 && gsv.winH != 0)
        inside = gsv.displayPixelAt(x * gsv.winW / static_cast<float>(winW), y * gsv.winH / static_cast<float>(winH),
                                    hx, hy);
    sx = (hx - dm.vx) / dm.vw * dm.fbW - dm.orgX;
    sy = (hy - dm.vy) / dm.vh * dm.fbH - dm.orgY;
    return true;
}

// Reads one frame of menu input. reset: the state seen now counts as held, so a button still down from
// the press that opened the menu does nothing.
class MenuInputReader {
public:
    MenuInput poll(bool reset = false) {
        MenuInput in;
        const Uint32 now = SDL_GetTicks();
        bool cur[kCount] = {};
        const Uint8* ks = SDL_GetKeyboardState(nullptr);
        SDL_GameController* pad = menuController();
        auto key = [&](SDL_Scancode sc) { return ks && ks[sc] != 0; };
        // Co-op: any pad drives any menu, each attached pad read.
        std::vector<SDL_GameController*> pads;
        if (::kernel::platform::coopOn() && SDL_WasInit(SDL_INIT_GAMECONTROLLER)) {
            for (int i = 0; i < SDL_NumJoysticks(); ++i)
                if (::kernel::pad_devices::isPad(i))
                    if (SDL_GameController* c = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i)))
                        pads.push_back(c);
        } else if (pad != nullptr) {
            pads.push_back(pad);
        }
        auto btn = [&](SDL_GameControllerButton b) {
            for (SDL_GameController* c : pads)
                if (::kernel::padclaim::button(c, b))
                    return true;
            return false;
        };
        auto axis = [&](SDL_GameControllerAxis a) {
            float v = 0.0f;
            for (SDL_GameController* c : pads) {
                const float f = static_cast<float>(::kernel::padclaim::axis(c, a)) / 32767.0f;
                if (std::fabs(f) > std::fabs(v))
                    v = f;
            }
            return v;
        };
        const bool circleBack = ::kernel::platform::backIsCircle();
        const float lx = axis(SDL_CONTROLLER_AXIS_LEFTX), ly = axis(SDL_CONTROLLER_AXIS_LEFTY);
        cur[kUp] = key(SDL_SCANCODE_UP) || key(SDL_SCANCODE_W);
        cur[kDown] = key(SDL_SCANCODE_DOWN) || key(SDL_SCANCODE_S);
        cur[kLeft] = key(SDL_SCANCODE_LEFT) || key(SDL_SCANCODE_A);
        cur[kRight] = key(SDL_SCANCODE_RIGHT) || key(SDL_SCANCODE_D);
        cur[kConfirm] = key(SDL_SCANCODE_RETURN) || key(SDL_SCANCODE_KP_ENTER);
        cur[kBack] = inputHeld(::kernel::platform::keyForPadButton(::kernel::platform::menuBackPadButton())) ||
                     key(SDL_SCANCODE_BACKSPACE);
        cur[kRestore] = inputHeld(::kernel::platform::menuOtherKey());
        cur[kTabPrev] = inputHeld(menuTabKey(-1));
        cur[kTabNext] = inputHeld(menuTabKey(1));
        cur[kPadUp] = btn(SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -0.5f;
        cur[kPadDown] = btn(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > 0.5f;
        cur[kPadLeft] = btn(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -0.5f;
        cur[kPadRight] = btn(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > 0.5f;
        cur[kPadConfirm] = btn(SDL_CONTROLLER_BUTTON_A);
        cur[kPadBack] = btn(circleBack ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_Y);
        cur[kPadRestore] = btn(circleBack ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_B);
        cur[kPadStart] = btn(SDL_CONTROLLER_BUTTON_START) || key(SDL_SCANCODE_ESCAPE);  // Esc is Start (pad.h)
#if defined(__ANDROID__) && AOM_ANDROID_APK
        cur[kPadStart] = cur[kPadStart] || ::kernel::padclaim::androidBack(
                                               ::kernel::platform::androidBackHeld(SDL_GetKeyboardState(nullptr)));
#endif
        cur[kPadTabPrev] = btn(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        cur[kPadTabNext] = btn(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        // A scripted press, or a press a host feature or a test makes through the pad driver (HostPadPress).
        const std::uint16_t hostBits = static_cast<std::uint16_t>(
            (::kernel::hostPadPress().ticks != 0 ? ::kernel::hostPadPress().bits : 0) | ::kernel::touchpad::heldBits());
        if (const std::uint16_t s =
                static_cast<std::uint16_t>(::aom::dbg::padScriptHeld() | hostBits |
                                           (::kernel::platform::coopOn() ? ::aom::dbg::padScriptHeld(1) : 0))) {
            namespace PB = ::kernel::PadButton;
            auto held = [s](std::uint16_t bit) { return (s & bit) != 0; };
            cur[kPadUp] = cur[kPadUp] || held(PB::UP);
            cur[kPadDown] = cur[kPadDown] || held(PB::DOWN);
            cur[kPadLeft] = cur[kPadLeft] || held(PB::LEFT);
            cur[kPadRight] = cur[kPadRight] || held(PB::RIGHT);
            cur[kPadConfirm] = cur[kPadConfirm] || held(PB::CROSS);
            cur[kPadBack] = cur[kPadBack] || held(circleBack ? PB::CIRCLE : PB::TRIANGLE);
            cur[kPadRestore] = cur[kPadRestore] || held(circleBack ? PB::TRIANGLE : PB::CIRCLE);
            cur[kPadStart] = cur[kPadStart] || held(PB::START);
            cur[kPadTabPrev] = cur[kPadTabPrev] || held(PB::L1);
            cur[kPadTabNext] = cur[kPadTabNext] || held(PB::R1);
        }

        // A host menu reading its input keeps the mouse free and the pointer drawn, as a sprite menu does.
        ::kernel::platform::spriteMenuTouch();
        if (reset) {
            std::copy(cur, cur + kCount, prev_);
            mousePrev_ = ::kernel::platform::hostMenuMouse().left;
            haveMouse_ = false;
            return in;
        }

        auto edge = [&](int i) { return cur[i] && !prev_[i]; };
        // A role's key and pad button are one press: Steam's desktop layout types the key for a Steam Deck's button, a
        // frame or so after the pad reports it, and two edges would step twice, or open an option and close it.
        auto press = [&](int i, int j) { return (cur[i] || cur[j]) && !prev_[i] && !prev_[j]; };
        // Directions: once on the press, then every 90 ms after 350 ms held.
        auto rep = [&](int i, int j) {
            const bool held = cur[i] || cur[j];
            const int d = i;
            if (!held) {
                heldSince_[d] = 0;
                return false;
            }
            if (press(i, j)) {
                heldSince_[d] = now;
                nextRep_[d] = now + 350;
                return true;
            }
            if (heldSince_[d] != 0 && static_cast<Sint32>(now - nextRep_[d]) >= 0) {
                nextRep_[d] = now + 90;
                return true;
            }
            return false;
        };
        in.up = rep(kUp, kPadUp);
        in.down = rep(kDown, kPadDown);
        in.left = rep(kLeft, kPadLeft);
        in.right = rep(kRight, kPadRight);
        in.confirm = press(kConfirm, kPadConfirm);
        in.back = press(kBack, kPadBack);
        in.restore = press(kRestore, kPadRestore);
        in.start = edge(kPadStart);
        in.tabPrev = press(kTabPrev, kPadTabPrev);
        in.tabNext = press(kTabNext, kPadTabNext);

        // Mouse: this frame's sample. A press in the bars beside the picture is none; a drag goes on into them.
        const ::kernel::platform::HostMenuMouse& hm = ::kernel::platform::hostMenuMouse();
        bool inside = false;
        if (hm.valid && windowToSprite(static_cast<float>(hm.x), static_cast<float>(hm.y), hm.winW, hm.winH, in.mouseX,
                                       in.mouseY, inside)) {
            in.mouseValid = true;
            in.mouseMoved = haveMouse_ && (hm.x != lastMx_ || hm.y != lastMy_);
            haveMouse_ = true;
            lastMx_ = hm.x;
            lastMy_ = hm.y;
        }
        const bool down = hm.left && in.mouseValid;
        in.mouseDown = down;
        in.mousePressed = down && !mousePrev_ && inside;
        in.mouseReleased = !down && mousePrev_;
        mousePrev_ = down;
        std::copy(cur, cur + kCount, prev_);
        return in;
    }

private:
    enum {
        kUp,
        kDown,
        kLeft,
        kRight,
        kConfirm,
        kBack,
        kRestore,
        kTabPrev,
        kTabNext,
        kPadUp,
        kPadDown,
        kPadLeft,
        kPadRight,
        kPadConfirm,
        kPadBack,
        kPadRestore,
        kPadStart,
        kPadTabPrev,
        kPadTabNext,
        kCount
    };
    bool prev_[kCount] = {};
    Uint32 heldSince_[kCount] = {};
    Uint32 nextRep_[kCount] = {};
    bool mousePrev_ = false, haveMouse_ = false;
    int lastMx_ = 0, lastMy_ = 0;
};

// ---- drawing ----

// The game's alert window: the nine MAKEWINDOW parts (tex_menu_window; corners kept, edges and centre stretched)
// that frame the game's own questions (SAVE_START_ALERT, DATALOAD_ALERT, GAMEEND_ALERT, BUTTON_SELECT_WINDOW).
struct WindowParts {
    uint32_t e[9] = {};  // TL TC TR ML MC MR BL BC BR (28-byte layer entries)
    uint32_t pulse = 0;  // the menu's selectable part a popup's choices take their selection anim from; 0: none
    bool ok() const {
        for (uint32_t v : e)
            if (v == 0)
                return false;
        return true;
    }
};

// Where a menu draws: its display-list layer (a sprite-menu layer's priority) and the alpha it fades with.
struct DrawCtx {
    uint32_t dl = 4;
    float alpha = 1.0f;
    // Draws the menu's cursor picture centred at x, y (flip: pointing the other way), or nothing.
    std::function<void(float x, float y, float alpha, bool flip, float scale)> cursor;
    // A value's side triangle, placed as `cursor` is (valueTriangleFor); none: the cursor picture.
    std::function<void(float x, float y, float alpha, bool flip, float scale)> valueArrow;
    // OPTIONS_SLIDER_CAMCONTSPEED's layer entry, for drawLevelBar; 0: none.
    uint32_t levelBar = 0;
    // The menu's window parts popups are framed with (windowParts); none: a plain dark panel.
    WindowParts window;
    // Black under the window parts, whose art passes about half of what lies behind it: for a popup over a page of
    // text. The game's own menus keep their art's translucency.
    bool windowBacked = false;
    uint32_t tint = 0;  // drawPart: 0xRRGGBB over a white part; 0: the part's own colour
};

inline Sprite quadSprite(float alpha) {
    Sprite s{};
    s.red = s.green = s.blue = s.alpha = 0x80;
    s.fade = std::clamp(alpha, 0.0f, 1.0f);
    s.s1 = 1.0f;
    s.t1 = 1.0f;
    s.scaleX = s.scaleY = 1.0f;
    s.renderWord = (1ULL << 40) | (1ULL << 46) | (1ULL << 48);  // alpha blend, ST
    return s;
}

// A texture over x0..x1 x y0..y1 (sprite coordinates); flip mirrors it left to right.
inline void drawTexture(bgfx::TextureHandle tex, float x0, float y0, float x1, float y1, float alpha,
                        const DrawCtx& ctx, bool flip = false) {
    if (!bgfx::isValid(tex) || alpha <= 0.0f)
        return;
    Sprite s = quadSprite(alpha * ctx.alpha);
    if (flip) {
        s.s0 = 1.0f;
        s.s1 = 0.0f;
    }
    const float quad[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    ++getSpriteBackend().autofitExempt;
    ::kernel::iosDlPushLayer(static_cast<int32_t>(ctx.dl) + 25);
    getSpriteBackend().draw(s, tex, quad);
    ::kernel::iosDlPopLayer();
    --getSpriteBackend().autofitExempt;
}

// An untextured quad in rgb (0xRRGGBB) at opacity alpha.
inline void drawFill(float x0, float y0, float x1, float y1, uint32_t rgb, float alpha, const DrawCtx& ctx) {
    if (alpha <= 0.0f)
        return;
    Sprite s = quadSprite(1.0f);
    s.red = static_cast<uint8_t>(rgb >> 16);
    s.green = static_cast<uint8_t>(rgb >> 8);
    s.blue = static_cast<uint8_t>(rgb);
    s.alpha = 0x80;
    s.fade = std::clamp(alpha * ctx.alpha * 0.5f, 0.0f, 1.0f);  // an untextured quad doubles its alpha
    const float quad[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    ++getSpriteBackend().autofitExempt;
    ::kernel::iosDlPushLayer(static_cast<int32_t>(ctx.dl) + 25);
    getSpriteBackend().draw(s, BGFX_INVALID_HANDLE, quad);
    ::kernel::iosDlPopLayer();
    --getSpriteBackend().autofitExempt;
}

// A sprite-menu part (its 28-byte layer entry) drawn centred at x, y in sprite coordinates, as
// spriteMenuDrawLayer draws a part with the layer unmoved.
inline void drawPart(uint32_t entry, float x, float y, float alpha, const DrawCtx& ctx, float scaleX = 1.0f,
                     float scaleY = 1.0f) {
    if (entry == 0 || alpha * ctx.alpha <= 0.0f)
        return;
    Sprite* const spr = static_cast<Sprite*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return;
    const auto sp = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr)));
    SpriteMenuSetSpriteObjectParam(sp, static_cast<int32_t>(entry));
    spr->fade = 1.0f;
    spr->posX = x;
    spr->posY = y;
    spr->scaleX *= scaleX;
    spr->scaleY *= scaleY;
    if (ctx.tint != 0) {
        spr->red = static_cast<uint8_t>(((ctx.tint >> 16) & 0xffu) * 128u / 255u);
        spr->green = static_cast<uint8_t>(((ctx.tint >> 8) & 0xffu) * 128u / 255u);
        spr->blue = static_cast<uint8_t>((ctx.tint & 0xffu) * 128u / 255u);
    }
    ++getSpriteBackend().autofitExempt;
    spriteDrawSprite(spr, 0.0f, 0.0f, alpha * ctx.alpha, 0x00ffffffu, 1.0f, 1.0f, 0.0f, ctx.dl, 4);
    --getSpriteBackend().autofitExempt;
    ::kernel::iosFree(spr);
}

// A part's width and height at scale 1 (its texture rect times its own scale); 0 when unreadable.
inline void partSize(uint32_t entry, float& w, float& h) {
    w = h = 0.0f;
    if (entry == 0)
        return;
    const uint32_t rec = *::kernel::ps2mem::ps2ptr<uint32_t>(entry);
    w = std::abs(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->uv[2] *
                 ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->scaleX);
    h = std::abs(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->uv[3] *
                 ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->scaleY);
}

// The colour of a part's letters in its art (textmenu::inkOf); fallback when unreadable.
inline uint32_t partInk(uint32_t entry, uint32_t fallback) {
    if (entry == 0)
        return fallback;
    Sprite* const spr = static_cast<Sprite*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return fallback;
    SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr))),
                                   static_cast<int32_t>(entry));
    const uint32_t tex = static_cast<uint32_t>(spr->texture);
    ::kernel::iosFree(spr);
    const uint32_t rec = *::kernel::ps2mem::ps2ptr<uint32_t>(entry);
    auto F = [](uint32_t a) { return static_cast<int>(*::kernel::ps2mem::ps2ptr<float>(a) + 0.5f); };
    if (tex == 0 || textmenu::residentPixels(tex) == nullptr)
        return fallback;
    return textmenu::inkOf(tex, F(rec + 0x2C), F(rec + 0x30), F(rec + 0x34), F(rec + 0x38));
}

// The box of a part's opaque texels: texels from its rect's top left (x0, y0 inclusive, x1, y1 exclusive). False
// when its art is not resident or holds nothing.
inline bool partInkBox(uint32_t entry, int& x0, int& y0, int& x1, int& y1) {
    if (entry == 0)
        return false;
    Sprite* const spr = static_cast<Sprite*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return false;
    SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr))),
                                   static_cast<int32_t>(entry));
    const uint32_t tex = static_cast<uint32_t>(spr->texture);
    ::kernel::iosFree(spr);
    const NtoTexture* const t = tex != 0 ? textmenu::residentPixels(tex) : nullptr;
    if (!t)
        return false;
    const uint32_t rec = *::kernel::ps2mem::ps2ptr<uint32_t>(entry);
    auto F = [](uint32_t a) { return static_cast<int>(*::kernel::ps2mem::ps2ptr<float>(a) + 0.5f); };
    const int u = F(rec + 0x2C), v = F(rec + 0x30), w = F(rec + 0x34), h = F(rec + 0x38);
    const int W = static_cast<int>(t->width), H = static_cast<int>(t->height);
    // The ink is the bright, mostly opaque texels, as inkOf reads them: a cursor's soft shadow is not its shape.
    auto at = [&](int x, int y) { return &t->rgba[(static_cast<size_t>(y) * W + x) * 4]; };
    auto lum = [](const uint8_t* c) { return (c[0] * 299 + c[1] * 587 + c[2] * 114) / 1000; };
    int maxA = 0, maxL = 0;
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            maxA = std::max(maxA, static_cast<int>(at(x, y)[3]));
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            if (at(x, y)[3] * 2 >= maxA)
                maxL = std::max(maxL, lum(at(x, y)));
    x0 = y0 = 1 << 20;
    x1 = y1 = -1;
    for (int y = std::max(0, v); y < std::min(H, v + h); ++y)
        for (int x = std::max(0, u); x < std::min(W, u + w); ++x)
            if (maxA > 0 && at(x, y)[3] * 2 >= maxA && lum(at(x, y)) * 10 >= maxL * 7) {
                x0 = std::min(x0, x - u);
                y0 = std::min(y0, y - v);
                x1 = std::max(x1, x - u + 1);
                y1 = std::max(y1, y - v + 1);
            }
    return x1 > x0 && y1 > y0;
}

// A part's texels a..b (from its rect's left edge) and rows c..d (from its top; d <= c: all of them) drawn centred
// at x, y, stretched along x by sx and along y by sy.
inline void drawPartSlice(uint32_t entry, float x, float y, float a, float b, float sx, float alpha, const DrawCtx& ctx,
                          float c = 0.0f, float d = 0.0f, float sy = 1.0f) {
    if (entry == 0 || alpha * ctx.alpha <= 0.0f)
        return;
    Sprite* const spr = static_cast<Sprite*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return;
    SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr))),
                                   static_cast<int32_t>(entry));
    const float w = spr->texWidth, h = spr->texHeight;
    a = std::max(0.0f, a);
    b = std::min(w, b);
    if (d <= c) {
        c = 0.0f;
        d = h;
    }
    c = std::max(0.0f, c);
    d = std::min(h, d);
    if (b > a && d > c) {
        spriteSetTextureCoordinateUV(spr, static_cast<float>(spr->u0) + a, static_cast<float>(spr->v0) + c, b - a,
                                     d - c);
        spr->fade = 1.0f;
        spr->posX = x;
        spr->posY = y;
        spr->scaleX *= sx;
        spr->scaleY *= sy;
        ++getSpriteBackend().autofitExempt;
        spriteDrawSprite(spr, 0.0f, 0.0f, alpha * ctx.alpha, 0x00ffffffu, 1.0f, 1.0f, 0.0f, ctx.dl, 4);
        --getSpriteBackend().autofitExempt;
    }
    ::kernel::iosFree(spr);
}

// A value's side triangle, pointing right, iw x ih art texels: white like the cursor it sits beside, a texel per
// square in the original art's steps, or a clean edge with the UI sprite remaster on (as its cursor is drawn).
inline bgfx::TextureHandle valueTriangleTexture(int iw, int ih, bool clean) {
    static std::unordered_map<uint32_t, bgfx::TextureHandle> s_tex;
    const uint32_t key = (static_cast<uint32_t>(iw) << 16) | (static_cast<uint32_t>(ih) << 1) | (clean ? 1u : 0u);
    if (auto it = s_tex.find(key); it != s_tex.end())
        return it->second;
    constexpr int K = 8, kSub = 4;  // texture pixels a texel (one texel of clear border), samples a pixel side
    const int W = (iw + 2) * K, H = (ih + 2) * K;
    const float half = static_cast<float>(ih) * 0.5f;
    auto inside = [&](float x, float y) {
        if (y < 0.0f || y >= static_cast<float>(ih) || x < 0.0f)
            return false;
        if (!clean) {
            const float yc = std::floor(y) + 0.5f;
            return x < std::round(static_cast<float>(iw) * (1.0f - std::abs(yc - half) / half));
        }
        return x <= static_cast<float>(iw) * (1.0f - std::abs(y - half) / half);
    };
    std::vector<uint8_t> rgba(static_cast<size_t>(W) * H * 4, 0);
    for (int py = 0; py < H; ++py)
        for (int px = 0; px < W; ++px) {
            int n = 0;
            for (int j = 0; j < kSub; ++j)
                for (int i = 0; i < kSub; ++i)
                    n += inside((px + (i + 0.5f) / kSub) / K - 1.0f, (py + (j + 0.5f) / kSub) / K - 1.0f) ? 1 : 0;
            uint8_t* o = &rgba[(static_cast<size_t>(py) * W + px) * 4];
            o[0] = o[1] = o[2] = 255;
            o[3] = static_cast<uint8_t>(n * 255 / (kSub * kSub));
        }
    const bgfx::TextureHandle t = bgfx::createTexture2D(
        static_cast<uint16_t>(W), static_cast<uint16_t>(H), false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, bgfx::copy(rgba.data(), static_cast<uint32_t>(rgba.size())));
    s_tex[key] = t;
    return t;
}

// The triangle beside a value, over the box the cursor part's ink fills when it is drawn centred at x, y
// (flip: pointing left, the box mirrored about x), so it is as wide and tall as the cursor.
inline void drawValueTriangle(uint32_t cursor, float x, float y, float alpha, const DrawCtx& ctx, bool flip,
                              float scale) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float pw = 0.0f, ph = 0.0f;
    partSize(cursor, pw, ph);
    if (!partInkBox(cursor, x0, y0, x1, y1) || pw <= 0.0f || ph <= 0.0f)
        return;
    const uint32_t rec = *::kernel::ps2mem::ps2ptr<uint32_t>(cursor);
    const float sx = std::abs(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->scaleX) * scale,
                sy = std::abs(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->scaleY) * scale;
    const float rw = pw * scale / sx, rh = ph * scale / sy;  // the rect, texels
    float l = x + (static_cast<float>(x0 - 1) - rw * 0.5f) * sx, r = x + (static_cast<float>(x1 + 1) - rw * 0.5f) * sx;
    if (flip) {
        const float t = l;
        l = 2.0f * x - r;
        r = 2.0f * x - t;
    }
    const float top = y + (static_cast<float>(y0 - 1) - rh * 0.5f) * sy,
                bottom = y + (static_cast<float>(y1 + 1) - rh * 0.5f) * sy;
    const bgfx::TextureHandle t = valueTriangleTexture(x1 - x0, y1 - y0, spriteremaster::enabled());
    drawTexture(t, l, top, r, bottom, alpha, ctx, flip);
}

// DrawCtx::valueArrow for a menu whose cursor part is `cursor`, on display list dl at the menu's alpha.
inline std::function<void(float, float, float, bool, float)> valueTriangleFor(uint32_t cursor, uint32_t dl,
                                                                              float base) {
    return [cursor, dl, base](float x, float y, float a, bool flip, float scale) {
        DrawCtx k;
        k.dl = dl;
        k.alpha = base;
        drawValueTriangle(cursor, x, y, a, k, flip, scale);
    };
}

// OPTIONS_SLIDER_CAMCONTSPEED's art: 11 blocks growing left to right, block k over texels 2 + 10k .. 9 + 10k, each
// cut with the texel of gap either side (10k + 1 .. 10k + 11).
constexpr int kLevelArtBlocks = 11;
constexpr float kLevelArtPitch = 10.0f;

// The level bar's width (the art's) and its scale along x (its texels to sprite units); 112 and 1 when unreadable.
inline float levelBarWidth(uint32_t bar) {
    float w = 0.0f, h = 0.0f;
    partSize(bar, w, h);
    return w > 0.0f ? w : 112.0f;
}
inline float levelBarScale(uint32_t bar) {
    if (bar == 0)
        return 1.0f;
    const float s = std::abs(
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(*::kernel::ps2mem::ps2ptr<uint32_t>(bar))->scaleX);
    return s > 0.0f ? s : 1.0f;
}
// A bar of n values: n blocks over the art's width, one a value. Block j's pitch and centre from the bar's left edge.
inline float levelPitch(uint32_t bar, int n) {
    return (levelBarWidth(bar) - 2.0f * levelBarScale(bar)) / static_cast<float>(std::max(1, n));
}
// The value a click at x (sprite units from the bar's left edge) picks: the block under it.
inline int levelValueAt(uint32_t bar, float x, int n) {
    const float j = (x - levelBarScale(bar)) / levelPitch(bar, n);
    return std::clamp(static_cast<int>(std::floor(j)), 0, std::max(0, n - 1));
}
// The level bar art's blocks, in texel rows from its rect's top: all stand on `bottom`, the smallest is `low` rows
// tall and the tallest starts at `top`. False while its texture is not resident.
struct LevelArtRows {
    int top = 0, bottom = 0, low = 0, rows = 0;
};
inline bool levelArtRows(uint32_t bar, LevelArtRows& out) {
    static std::unordered_map<uint32_t, LevelArtRows> s_rows;
    if (auto it = s_rows.find(bar); it != s_rows.end()) {
        out = it->second;
        return true;
    }
    Sprite* const spr = static_cast<Sprite*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return false;
    SpriteMenuSetSpriteObjectParam(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spr))),
                                   static_cast<int32_t>(bar));
    const uint32_t tex = static_cast<uint32_t>(spr->texture);
    ::kernel::iosFree(spr);
    const NtoTexture* const t = tex != 0 ? textmenu::residentPixels(tex) : nullptr;
    if (!t)
        return false;
    const uint32_t rec = *::kernel::ps2mem::ps2ptr<uint32_t>(bar);
    auto F = [](uint32_t a) { return static_cast<int>(*::kernel::ps2mem::ps2ptr<float>(a) + 0.5f); };
    const int u = F(rec + 0x2C), v = F(rec + 0x30), h = F(rec + 0x38);
    const int W = static_cast<int>(t->width), H = static_cast<int>(t->height);
    auto alphaAt = [&](int x, int y) {
        return (x >= 0 && x < W && y >= 0 && y < H)
                   ? static_cast<int>(t->rgba[(static_cast<size_t>(y) * W + x) * 4 + 3])
                   : 0;
    };
    // A block's ink rows: the opaque run that ends lowest in its middle column.
    auto block = [&](int k, int& y0, int& y1) {
        const int cx = u + static_cast<int>(kLevelArtPitch) * k + 1 + static_cast<int>(kLevelArtPitch) / 2;
        int maxA = 0;
        for (int y = 0; y < h; ++y)
            maxA = std::max(maxA, alphaAt(cx, v + y));
        y0 = y1 = -1;
        for (int y = h - 1; y >= 0 && maxA > 0; --y) {
            const bool ink = alphaAt(cx, v + y) * 2 >= maxA;
            if (ink && y1 < 0)
                y1 = y + 1;
            if (!ink && y1 >= 0) {
                y0 = y + 1;
                break;
            }
            if (ink && y == 0)
                y0 = 0;
        }
        return y1 > y0 && y0 >= 0;
    };
    int lo0 = 0, lo1 = 0, hi0 = 0, hi1 = 0;
    if (!block(0, lo0, lo1) || !block(kLevelArtBlocks - 1, hi0, hi1) || lo1 != hi1 || hi1 - hi0 <= lo1 - lo0)
        return false;
    out.top = hi0;
    out.bottom = hi1;
    out.low = lo1 - lo0;
    out.rows = h;
    s_rows[bar] = out;
    return true;
}

// The level bar of n values drawn from its left edge x at centre line y, block j over the pitch; those up to `lit`
// at litA, the rest at dimA. Block j is the art's tallest block cut down to a height rising evenly from the art's
// smallest (j = 0) to its tallest (j = n - 1), on the art's base line; while the art is unreadable, the art's block
// of the same growth (stage j / (n - 1) of its 11). width: the bar's width when narrower than the art's (0: the art's).
inline void drawLevelBar(uint32_t bar, float x, float y, int n, int lit, float litA, float dimA, const DrawCtx& ctx,
                         float width = 0.0f) {
    if (bar == 0 || n <= 0)
        return;
    const float s = levelBarScale(bar);
    const float pitch = width > 0.0f ? (width - 2.0f * s) / static_cast<float>(std::max(1, n)) : levelPitch(bar, n);
    LevelArtRows r;
    const bool even = levelArtRows(bar, r);
    float pw = 0.0f, ph = 0.0f;
    partSize(bar, pw, ph);
    const float sy = r.rows > 0 ? ph / static_cast<float>(r.rows) : 1.0f;
    for (int j = 0; j < n; ++j) {
        const float t = n > 1 ? static_cast<float>(j) / static_cast<float>(n - 1) : 1.0f;
        const float cx = x + s + pitch * (static_cast<float>(j) + 0.5f), sx = pitch / (kLevelArtPitch * s);
        const float alpha = j <= lit ? litA : dimA;
        if (even) {
            const float tall = static_cast<float>(r.bottom - r.top);
            const float rows = static_cast<float>(r.low) + (tall - static_cast<float>(r.low)) * t;
            const float a = kLevelArtPitch * static_cast<float>(kLevelArtBlocks - 1) + 1.0f;
            const float cy = y + (static_cast<float>(r.bottom) - rows * 0.5f - static_cast<float>(r.rows) * 0.5f) * sy;
            drawPartSlice(bar, cx, cy, a, a + kLevelArtPitch, sx, alpha, ctx, static_cast<float>(r.top),
                          static_cast<float>(r.bottom), rows / tall);
            continue;
        }
        const int k = static_cast<int>(std::lround(t * (kLevelArtBlocks - 1)));
        const float a = kLevelArtPitch * static_cast<float>(k) + 1.0f;
        drawPartSlice(bar, cx, y, a, a + kLevelArtPitch, sx, alpha, ctx);
    }
}

// A centre line of n values (the photo panel's two-way controls): a thin track of width w from x at centre line y, a
// mark at the neutral value `mid`, a lit segment from the neutral value to `v`, and a knob at `v`.
inline void drawCentreLine(float x, float y, float w, int n, int mid, int v, uint32_t ink, float litA, float dimA,
                           const DrawCtx& ctx) {
    if (n < 2)
        return;
    auto at = [&](int k) { return x + w * static_cast<float>(k) / static_cast<float>(n - 1); };
    constexpr float kTrackH = 1.0f, kMarkW = 0.8f, kMarkH = 6.0f, kFillH = 2.0f, kKnobW = 1.6f, kKnobH = 9.6f;
    drawFill(x, y - kTrackH * 0.5f, x + w, y + kTrackH * 0.5f, ink, dimA * 0.8f, ctx);
    const float m = at(mid), p = at(v);
    drawFill(m - kMarkW * 0.5f, y - kMarkH * 0.5f, m + kMarkW * 0.5f, y + kMarkH * 0.5f, ink, dimA, ctx);
    if (v != mid)
        drawFill(std::min(m, p), y - kFillH * 0.5f, std::max(m, p), y + kFillH * 0.5f, ink, litA, ctx);
    drawFill(p - kKnobW * 0.5f, y - kKnobH * 0.5f, p + kKnobW * 0.5f, y + kKnobH * 0.5f, ink, litA, ctx);
}

// The language a host menu's strings are in and drawn with (its pack's menu font): text_language, else
// the language the game booted in; English when that is not one of the menu's six.
inline std::string menuTextLanguage() {
    static const char* const kLangs[] = {"en", "fr", "de", "it", "es", "ja"};
    const std::string l = textLanguage(textmenu::gameLanguage());
    for (const char* k : kLangs)
        if (l == k)
            return l;
    return "en";
}

// lineH here and below is in Libertinus: these functions take it to the drawing font's (textFontLine).
// A string's advance in display x units at line height lineH; -1 when it cannot be measured.
inline float textWidth(const std::string& s, float lineH, const std::string& lang = menuTextLanguage()) {
    DisplayMap dm;
    if (s.empty())
        return 0.0f;
    if (!displayMap(dm))
        return -1.0f;
    float w = textStringWidth(s, lang, textFontLine(lineH, lang), true);
    if (w < 0.0f && lang != "ja")
        w = textStringWidth(s, "ja", textFontLine(lineH, "ja"), true);
    return w < 0.0f ? -1.0f : w * dm.sy() / dm.sx();
}

enum class Align { Left, Centre, Right };

// One line of font text, its line centred on y, at line height lineH (display lines), from x as align
// says. Returns its width in display x units (0 when nothing was drawn).
inline float drawText(const std::string& s, float x, float y, float lineH, uint32_t ink, Align align, float alpha,
                      const DrawCtx& ctx, const std::string& lang = menuTextLanguage()) {
    DisplayMap dm;
    if (s.empty() || !displayMap(dm))
        return 0.0f;
    const float sx = dm.sx(), sy = dm.sy();
    const float px = textFontLine(lineH, lang);
    float wBox = textStringWidth(s, lang, px, true);
    if (wBox <= 0.0f && lang != "ja") {
        // A Latin menu font lacks the kana and kanji: such a string is drawn in the Japanese one.
        wBox = textStringWidth(s, "ja", textFontLine(lineH, "ja"), true);
        if (wBox > 0.0f)
            return drawText(s, x, y, lineH, ink, align, alpha, ctx, "ja");
    }
    if (wBox <= 0.0f)
        return 0.0f;
    const float boxW = wBox + px * 0.3f, boxH = px * 1.5f;
    const float dispW = boxW * sy / sx;
    const bgfx::TextureHandle tex =
        textTextureString(s, lang, static_cast<int>(boxW + 0.5f), static_cast<int>(boxH + 0.5f), sy, px,
                          ink & 0xFFFFFFu, false, true, 0.6f, 0);
    if (!bgfx::isValid(tex))
        return 0.0f;
    const float x0 = align == Align::Left     ? x - px * 0.15f * sy / sx
                     : align == Align::Centre ? x - dispW * 0.5f
                                              : x - dispW + px * 0.15f * sy / sx;
    drawTexture(tex, x0, y - boxH * 0.5f, x0 + dispW, y + boxH * 0.5f, alpha, ctx);
    return wBox * sy / sx;
}

// The height drawTextBlock needs to draw s at line height lineH in a w-wide box without shrinking it;
// 0 when it cannot be measured. Cached: the line balancing behind it costs milliseconds a call, and
// the Options info panel asks every frame.
inline float textBlockHeight(const std::string& s, float w, float lineH, const std::string& lang = menuTextLanguage()) {
    DisplayMap dm;
    if (s.empty() || !displayMap(dm))
        return 0.0f;
    static std::unordered_map<std::string, float> s_cache;
    const std::string key = lang + '\x1f' + std::to_string(w) + '\x1f' + std::to_string(lineH) + '\x1f' +
                            std::to_string(dm.sx()) + '\x1f' + std::to_string(dm.sy()) + '\x1f' + s;
    if (const auto it = s_cache.find(key); it != s_cache.end())
        return it->second;
    const int boxW = static_cast<int>(w * dm.sx() / dm.sy() + 0.5f);
    float h = textStringWrappedHeight(s, lang, boxW, dm.sy(), textFontLine(lineH, lang), true, 0);
    if (h <= 0.0f && lang != "ja")
        h = textStringWrappedHeight(s, "ja", boxW, dm.sy(), textFontLine(lineH, "ja"), true, 0);
    if (h <= 0.0f)
        return 0.0f;
    const float out = std::ceil(h) + 1.0f;
    // A {TOKEN} picture's width follows the pad in use, so a string holding one is measured each time.
    if (s.find('{') == std::string::npos) {
        if (s_cache.size() > 512)
            s_cache.clear();
        s_cache.emplace(key, out);
    }
    return out;
}

// The width drawTextBlock's lines take when s is wrapped into a w-wide box at line height lineH, no more than w: a box
// this wide draws the same lines, so a window can hug them. 0 when it cannot be measured.
inline float textBlockWidth(const std::string& s, float w, float lineH, const std::string& lang = menuTextLanguage()) {
    DisplayMap dm;
    if (s.empty() || !displayMap(dm))
        return 0.0f;
    static std::unordered_map<std::string, float> s_cache;
    const std::string key = lang + '\x1f' + std::to_string(w) + '\x1f' + std::to_string(lineH) + '\x1f' +
                            std::to_string(dm.sx()) + '\x1f' + std::to_string(dm.sy()) + '\x1f' + s;
    if (const auto it = s_cache.find(key); it != s_cache.end())
        return it->second;
    const int boxW = static_cast<int>(w * dm.sx() / dm.sy() + 0.5f);
    float bw = textStringWrappedWidth(s, lang, boxW, dm.sy(), textFontLine(lineH, lang), true, 0);
    if (bw <= 0.0f && lang != "ja")
        bw = textStringWrappedWidth(s, "ja", boxW, dm.sy(), textFontLine(lineH, "ja"), true, 0);
    // One display unit over the measure keeps the box's rounding from losing the widest line's last pixel.
    const float out = bw > 0.0f ? std::min(w, std::ceil(bw * dm.sy() / dm.sx()) + 1.0f) : 0.0f;
    if (s_cache.size() > 512)
        s_cache.clear();
    s_cache.emplace(key, out);
    return out;
}

// Text wrapped into a box (x0, y0 its top left, w x h display units), each line starting at the left.
inline void drawTextBlock(const std::string& s, float x0, float y0, float w, float h, float lineH, uint32_t ink,
                          float alpha, const DrawCtx& ctx, const std::string& lang = menuTextLanguage()) {
    DisplayMap dm;
    if (s.empty() || !displayMap(dm))
        return;
    const float sx = dm.sx(), sy = dm.sy();
    const int boxW = static_cast<int>(w * sx / sy + 0.5f), boxH = static_cast<int>(h + 0.5f);
    bgfx::TextureHandle tex =
        textTextureString(s, lang, boxW, boxH, sy, textFontLine(lineH, lang), ink & 0xFFFFFFu, true, true, 1.0f, 0);
    if (!bgfx::isValid(tex) && lang != "ja")
        tex =
            textTextureString(s, "ja", boxW, boxH, sy, textFontLine(lineH, "ja"), ink & 0xFFFFFFu, true, true, 1.0f, 0);
    drawTexture(tex, x0, y0, x0 + w, y0 + h, alpha, ctx);
}

// drawTextBlock in a box as tall as the text needs; returns that height (0 when nothing was drawn).
inline float drawTextFlow(const std::string& s, float x0, float y0, float w, float lineH, uint32_t ink, float alpha,
                          const DrawCtx& ctx, const std::string& lang = menuTextLanguage()) {
    const float h = textBlockHeight(s, w, lineH, lang);
    if (h <= 0.0f)
        return 0.0f;
    drawTextBlock(s, x0, y0, w, h, lineH, ink, alpha, ctx, lang);
    return h;
}

// ---- button pictures and keycaps ----

// A picture token: a tex_button_icon_set cell ("CROSS", "L1", ... textmenu::kIconCells, ANALOG_L/R), a
// pad family picture ("XB_A", "NS_B", "GC_A", ... textmenu::padFamilyIcon), a
// keycap "KEY:<scancode>" (the key's name in the keyboard's own layout) or "CAP:<text>" (a cap with that
// text: L2, R3, ...), or a mouse picture "MOUSE_L" / "MOUSE_R" / "MOUSE_M" / "MOUSE_X1" / "MOUSE_X2" /
// "WHEEL_UP" / "WHEEL_DOWN".
inline std::string keyName(int scancode) {
    const SDL_Keycode k = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(scancode));
    std::string n = SDL_GetKeyName(k);
    if (n == "Return")
        n = "Enter";
    else if (n == "Escape")
        n = "Esc";
    else if (n.empty())
        n = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));
    return n;
}

// A keyboard key: a rounded cap in the button pictures' colours (the L1 picture's face, its lit top and
// left edge, its dark bottom and right edge), square for one character and wider for a longer name, with
// the label white in the shared pack's plain sans, centred on the face. Drawn at twice the pictures'
// texel size. sprite_remaster on: the approved keycap (spriteremaster::keycapPicture) at the same width.
inline bool keycapIcon(const std::string& label, TextIcon& out) {
    TextIcon base;
    const TextPack* sans = textPack(textmenu::kShared);
    if (!sans || !textmenu::iconSourceArt("L1", base) || base.w < 8 || base.h < 8)
        return false;
    const float capRatio = textLineCapRatio(sans->font);
    if (capRatio <= 0)
        return false;
    auto at = [&](int x, int y) { return &base.rgba[(static_cast<size_t>(y) * base.w + x) * 4]; };
    const uint8_t* lit = at(1, base.h / 2);
    const uint8_t* face = at(2, base.h / 2);
    const uint8_t* dark = at(base.w - 2, base.h / 2);
    constexpr int kScale = 2;
    const int H = base.h * kScale, margin = kScale, litW = kScale, darkW = 2 * kScale, radius = 3 * kScale;
    const int padX = 5 * kScale;
    const float nominal = 9.0f * kScale * capRatio;
    const TextRaster probe = textRasterize(sans->font, label, 1024, H, 1.0f, nominal, false);
    if (!probe.valid())
        return false;
    int ink0 = probe.w, ink1 = -1;
    for (int y = 0; y < probe.h; ++y)
        for (int x = 0; x < probe.w; ++x)
            if (probe.rgba[(static_cast<size_t>(y) * probe.w + x) * 4 + 3] > 0) {
                ink0 = std::min(ink0, x);
                ink1 = std::max(ink1, x);
            }
    if (ink1 < 0)
        return false;
    const int W = std::max(H, (ink1 - ink0 + 1) + 2 * padX + litW + darkW + 2 * margin);
    if (spriteremaster::enabled() && spriteremaster::keycapPicture(label, W * 20.0f / H, sans->font, out))
        return true;
    out.w = W;
    out.h = H;
    out.rgba.assign(static_cast<size_t>(W) * H * 4, 0);

    // Rounded rects in pixel units; a sample point is inside when within the rect and its corner circles.
    auto inside = [](float x, float y, float x0, float y0, float x1, float y1, float r) {
        if (x < x0 || x > x1 || y < y0 || y > y1)
            return false;
        const float cx = std::clamp(x, x0 + r, x1 - r), cy = std::clamp(y, y0 + r, y1 - r);
        return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
    };
    const float x0 = static_cast<float>(margin), y0 = static_cast<float>(margin);
    const float x1 = static_cast<float>(W - margin), y1 = static_cast<float>(H - margin),
                r = static_cast<float>(radius);
    constexpr int kSub = 4;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            float acc[3] = {0, 0, 0};
            int n = 0;
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx) {
                    const float px = x + (sx + 0.5f) / kSub, py = y + (sy + 0.5f) / kSub;
                    if (!inside(px, py, x0, y0, x1, y1, r))
                        continue;
                    const uint8_t* c = face;
                    if (!inside(px, py, x0, y0, x1 - darkW, y1 - darkW, r))
                        c = dark;
                    else if (!inside(px, py, x0 + litW, y0 + litW, x1, y1, r))
                        c = lit;
                    for (int k = 0; k < 3; ++k)
                        acc[k] += c[k];
                    ++n;
                }
            if (n == 0)
                continue;
            uint8_t* d = &out.rgba[(static_cast<size_t>(y) * W + x) * 4];
            for (int k = 0; k < 3; ++k)
                d[k] = static_cast<uint8_t>(acc[k] / n + 0.5f);
            d[3] = static_cast<uint8_t>(255 * n / (kSub * kSub));
        }

    const int faceX0 = margin + litW, faceY0 = margin + litW;
    const int faceW = W - 2 * margin - litW - darkW, faceH = H - 2 * margin - litW - darkW;
    const TextRaster t = textRasterize(sans->font, label, faceW, faceH, 1.0f, nominal, false);
    if (!t.valid() || t.w != faceW || t.h != faceH)
        return false;
    int tx0 = faceW, ty0 = faceH, tx1 = -1, ty1 = -1;
    for (int y = 0; y < faceH; ++y)
        for (int x = 0; x < faceW; ++x)
            if (t.rgba[(static_cast<size_t>(y) * faceW + x) * 4 + 3] > 0) {
                tx0 = std::min(tx0, x);
                tx1 = std::max(tx1, x);
                ty0 = std::min(ty0, y);
                ty1 = std::max(ty1, y);
            }
    if (tx1 < 0)
        return false;
    const int dx = faceX0 + (faceW - (tx0 + tx1 + 1)) / 2, dy = faceY0 + (faceH - (ty0 + ty1 + 1)) / 2;
    for (int y = 0; y < faceH; ++y)
        for (int x = 0; x < faceW; ++x) {
            const uint8_t* src = &t.rgba[(static_cast<size_t>(y) * faceW + x) * 4];
            const int ox = x + dx, oy = y + dy;
            if (src[3] == 0 || ox < 0 || oy < 0 || ox >= W || oy >= H)
                continue;
            uint8_t* d = &out.rgba[(static_cast<size_t>(oy) * W + ox) * 4];
            const float a = src[3] / 255.0f, ad = d[3] / 255.0f, ao = a + ad * (1 - a);
            for (int c = 0; c < 3; ++c)
                d[c] = static_cast<uint8_t>(ao > 0 ? (src[c] * a + d[c] * ad * (1 - a)) / ao + 0.5f : 0.0f);
            d[3] = static_cast<uint8_t>(ao * 255 + 0.5f);
        }
    return true;
}

// A mouse drawn in the L1 picture's light face colour: the body's outline, the named button filled; the
// wheel tokens fill the wheel and add an arrow above or below the mouse. sprite_remaster on: the approved mouse.
inline bool mouseIcon(const std::string& token, TextIcon& out) {
    const TextPack* sans = textPack(textmenu::kShared);
    if (spriteremaster::enabled() && sans && spriteremaster::buttonPicture(token, sans->font, out))
        return true;
    const int W = 16, H = 20;
    out.w = W;
    out.h = H;
    out.rgba.assign(static_cast<size_t>(W) * H * 4, 0);
    auto put = [&](int x, int y, uint8_t a) {
        if (x < 0 || y < 0 || x >= W || y >= H)
            return;
        uint8_t* d = &out.rgba[(static_cast<size_t>(y) * W + x) * 4];
        d[0] = d[1] = d[2] = 0xE8;
        d[3] = std::max(d[3], a);
    };
    const float cx = 7.5f, top = 3.0f, bot = 18.0f, rx = 6.5f;
    auto inside = [&](float x, float y) {
        const float ry = (bot - top) * 0.5f, cy = (top + bot) * 0.5f;
        const float nx = (x - cx) / rx, ny = (y - cy) / ry;
        return nx * nx + ny * ny <= 1.0f;
    };
    const float split = top + 6.0f;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float fx = x + 0.5f, fy = y + 0.5f;
            if (!inside(fx, fy))
                continue;
            const bool edge = !inside(fx - 1, fy) || !inside(fx + 1, fy) || !inside(fx, fy - 1) || !inside(fx, fy + 1);
            bool fill = false;
            if (fy < split) {
                if (token == "MOUSE_L")
                    fill = fx < cx - 0.5f;
                else if (token == "MOUSE_R")
                    fill = fx > cx + 0.5f;
                else if (token == "MOUSE_M" || token == "WHEEL_UP" || token == "WHEEL_DOWN")
                    fill = std::abs(fx - cx) < 1.5f;
            } else if (token == "MOUSE_X1" || token == "MOUSE_X2") {
                fill = (token == "MOUSE_X1" ? fx < cx - 3.5f : fx > cx + 3.5f) && fy < split + 5.0f;
            }
            const bool line = std::abs(fy - split) < 0.5f || (fy < split && std::abs(fx - cx) < 0.5f);
            if (edge || fill || line)
                put(x, y, 0xFF);
        }
    if (token == "WHEEL_UP" || token == "WHEEL_DOWN") {
        const bool up = token == "WHEEL_UP";
        for (int k = 0; k < 3; ++k)
            for (int x = -k; x <= k; ++x)
                put(14 + x, up ? 1 + k : H - 2 - k, 0xFF);
    }
    return true;
}

inline bool fontTokenIcon(const std::string& token, TextIcon& out) {
    if (token.rfind("KEY_", 0) == 0)
        return keycapIcon(keyName(std::atoi(token.c_str() + 4)), out);
    if (token.rfind("CAP_", 0) == 0)
        return keycapIcon(token.substr(4), out);
    return mouseIcon(token, out);
}
inline const bool kFontTokenIcons = (textmenu::iconExtra() = &fontTokenIcon, true);

struct IconTex {
    bgfx::TextureHandle tex = BGFX_INVALID_HANDLE;
    int w = 0, h = 0;
};

// A picture token as a texture, made once; a pad button as the pad shown draws it (textmenu::padToken).
inline IconTex iconTexture(const std::string& written) {
    const std::string token = textmenu::padToken(written);
    static std::unordered_map<std::string, IconTex> s_tex;
    static uint32_t s_epoch = 0;
    if (spriteremaster::epoch() != s_epoch) {
        s_epoch = spriteremaster::epoch();
        for (const auto& kv : s_tex)
            spriteremaster::retire(kv.second.tex);
        s_tex.clear();
    }
    const auto it = s_tex.find(token);
    if (it != s_tex.end())
        return it->second;
    TextIcon ic;
    bool ok = false;
    if (token.rfind("KEY:", 0) == 0)
        ok = keycapIcon(keyName(std::atoi(token.c_str() + 4)), ic);
    else if (token.rfind("CAP:", 0) == 0)
        ok = keycapIcon(token.substr(4), ic);
    else if (token.rfind("MOUSE_", 0) == 0 || token.rfind("WHEEL_", 0) == 0)
        ok = mouseIcon(token, ic);
    else
        ok = textmenu::iconSource(token, ic);
    if (!ok || ic.w <= 0 || ic.h <= 0)
        return {};
    if (textmenu::iconsReadyHook) {
        void (*const hook)() = textmenu::iconsReadyHook;
        textmenu::iconsReadyHook = nullptr;
        hook();
    }
    if (token.rfind("DPAD_", 0) == 0) {
        // The D-pad's arms are near black (0x1B-0x5D): lifted to mid grey so they read on a dark menu, the
        // pressed arm's white outline kept.
        for (size_t i = 0; i + 3 < ic.rgba.size(); i += 4)
            if (ic.rgba[i + 3] != 0 && ic.rgba[i] < 0xC0)
                for (int c = 0; c < 3; ++c)
                    ic.rgba[i + c] = static_cast<uint8_t>(std::min(0xFF, ic.rgba[i + c] + 0x50));
    }
    IconTex t;
    t.w = ic.w;
    t.h = ic.h;
    t.tex = bgfx::createTexture2D(static_cast<uint16_t>(ic.w), static_cast<uint16_t>(ic.h), false, 1,
                                  bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                  bgfx::copy(ic.rgba.data(), static_cast<uint32_t>(ic.rgba.size())));
    s_tex[token] = t;
    return t;
}

// A picture token drawn h display lines tall from x (its left edge), centred on y; returns its width
// (0 when the picture is not available yet).
inline float drawIcon(const std::string& token, float x, float y, float h, float alpha, const DrawCtx& ctx) {
    const IconTex t = iconTexture(token);
    if (!bgfx::isValid(t.tex))
        return 0.0f;
    const float w = h * static_cast<float>(t.w) / static_cast<float>(t.h);
    drawTexture(t.tex, x, y - h * 0.5f, x + w, y + h * 0.5f, alpha, ctx);
    return w;
}
inline float iconWidth(const std::string& token, float h) {
    const IconTex t = iconTexture(token);
    return bgfx::isValid(t.tex) ? h * static_cast<float>(t.w) / static_cast<float>(t.h) : 0.0f;
}

// ---- legend ----

enum class LegendAction { Confirm, Back, Restore, Tabs, Custom, Remove };  // Remove: Custom, with a click of its own

struct LegendItem {
    LegendAction action = LegendAction::Custom;
    std::string label;
    std::vector<std::string> tokens;  // Custom: the pictures to show
    int slashAfter = -1;              // a "/" between this picture and the next (a key or a button); -1: none
};

// Where a legend item was drawn, for a click on it.
struct LegendHit {
    LegendAction action;
    float x0, y0, x1, y1;
};

// The pictures an action shows on the last-used device.
inline std::vector<std::string> legendTokens(const LegendItem& it) {
    const bool pad = padShown();
    const bool circleBack = ::kernel::platform::backIsCircle();
    switch (it.action) {
    case LegendAction::Confirm:
        return {pad ? "CROSS" : "KEY:" + std::to_string(SDL_SCANCODE_RETURN)};
    case LegendAction::Back:
        if (pad)
            return {circleBack ? "CIRCLE" : "TRIANGLE"};
        return {inputToken(::kernel::platform::menuBackKey())};
    case LegendAction::Restore:
        if (pad)
            return {circleBack ? "TRIANGLE" : "CIRCLE"};
        return {inputToken(::kernel::platform::menuOtherKey())};
    case LegendAction::Tabs:
        if (pad)
            return {"L1", "R1"};
        return {inputToken(menuTabKey(-1)), inputToken(menuTabKey(1))};
    default:
        return it.tokens;
    }
}

// The legend line of every menu and popup, centred on this y.
constexpr float kLegendY = 184.0f;

constexpr float kLegendGap = 22.0f, kLegendIconGap = 2.0f, kLegendLabelGap = 5.0f, kLegendIconH = 17.0f,
                kLegendSlashGap = 3.0f;
// The widest a legend line is drawn, the widest popup window's (the screen is 512 across): a wider one is drawn
// smaller, all of it alike.
constexpr float kLegendMaxW = 500.0f;

// The items a legend shows: an item whose button the pad shown lacks is left out (textmenu::padLacks).
inline std::vector<LegendItem> legendShown(const std::vector<LegendItem>& items) {
    std::vector<LegendItem> out;
    for (const LegendItem& it : items) {
        const std::vector<std::string> tokens = legendTokens(it);
        if (std::none_of(tokens.begin(), tokens.end(), [](const std::string& t) { return textmenu::padLacks(t); }))
            out.push_back(it);
    }
    return out;
}

// The width drawLegend gives items in lang at `scale` (1: the legend's own size).
inline float legendWidth(const std::vector<LegendItem>& all, const std::string& lang, float scale = 1.0f) {
    const std::vector<LegendItem> items = legendShown(all);
    const float lineH = textRoleLine(TextRole::Legend) * scale, iconH = kLegendIconH * scale;
    const float slashW = std::max(0.0f, textWidth("/", lineH, lang)) + 2.0f * kLegendSlashGap * scale;
    float total = 0.0f;
    for (size_t i = 0; i < items.size(); ++i) {
        const std::vector<std::string> tokens = legendTokens(items[i]);
        for (size_t k = 0; k < tokens.size(); ++k)
            total += iconWidth(tokens[k], iconH) + (k ? kLegendIconGap * scale : 0.0f) +
                     (static_cast<int>(k) == items[i].slashAfter && k + 1 < tokens.size() ? slashW : 0.0f);
        total += (kLegendLabelGap + (i ? kLegendGap : 0.0f)) * scale +
                 std::max(0.0f, textWidth(items[i].label, lineH, lang));
    }
    return total;
}

// The scale drawLegend draws items at in lang: 1, or less to keep the line within kLegendMaxW.
inline float legendScale(const std::vector<LegendItem>& items, const std::string& lang) {
    const float w = legendWidth(items, lang);
    return w > kLegendMaxW ? kLegendMaxW / w : 1.0f;
}

// One flat line centred on x = 0 at y: each item its pictures then its label, items kLegendGap apart. Nothing with
// button_legends off (nothing else moves).
inline std::vector<LegendHit> drawLegend(const std::vector<LegendItem>& all, float y, uint32_t ink, const DrawCtx& ctx,
                                         const std::string& lang = menuTextLanguage()) {
    if (!::kernel::platform::buttonLegendsOn())
        return {};
    const std::vector<LegendItem> items = legendShown(all);
    const float scale = legendScale(items, lang);
    const float kIconGap = kLegendIconGap * scale, kLabelGap = kLegendLabelGap * scale, iconH = kLegendIconH * scale,
                kGap = kLegendGap * scale, lineH = textRoleLine(TextRole::Legend) * scale;
    const float slashW = std::max(0.0f, textWidth("/", lineH, lang)) + 2.0f * kLegendSlashGap * scale;
    struct Laid {
        std::vector<std::string> tokens;
        float iconsW = 0, labelW = 0;
    };
    std::vector<Laid> laid;
    float total = 0.0f;
    for (const LegendItem& it : items) {
        Laid l;
        l.tokens = legendTokens(it);
        for (size_t k = 0; k < l.tokens.size(); ++k)
            l.iconsW += iconWidth(l.tokens[k], iconH) + (k ? kIconGap : 0.0f) +
                        (static_cast<int>(k) == it.slashAfter && k + 1 < l.tokens.size() ? slashW : 0.0f);
        l.labelW = std::max(0.0f, textWidth(it.label, lineH, lang));
        total += l.iconsW + kLabelGap + l.labelW + (laid.empty() ? 0.0f : kGap);
        laid.push_back(std::move(l));
    }
    std::vector<LegendHit> hits;
    float x = -total * 0.5f;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i)
            x += kGap;
        const float x0 = x;
        for (size_t k = 0; k < laid[i].tokens.size(); ++k) {
            if (k)
                x += kIconGap;
            x += drawIcon(laid[i].tokens[k], x, y, iconH, 1.0f, ctx);
            if (static_cast<int>(k) == items[i].slashAfter && k + 1 < laid[i].tokens.size()) {
                drawText("/", x + slashW * 0.5f, y, lineH, ink, Align::Centre, 0.7f, ctx, lang);
                x += slashW;
            }
        }
        x += kLabelGap;
        drawText(items[i].label, x, y, lineH, ink, Align::Left, 1.0f, ctx, lang);
        x += laid[i].labelW;
        hits.push_back({items[i].action, x0, y - iconH * 0.5f, x, y + iconH * 0.5f});
        ::kernel::touchpad::menuItem(x0, y - iconH * 0.5f, x, y + iconH * 0.5f);
    }
    return hits;
}

// ---- popups ----

// The first selectable part of a sprite-menu class with a selection key track; 0 when it has none.
inline uint32_t pulsePart(uint32_t cls) {
    auto W = [](uint32_t a) { return *::kernel::ps2mem::ps2ptr<uint32_t>(a); };
    const int32_t layers = static_cast<int32_t>(W(cls + 4));
    for (int32_t i = 0; i < layers && i < 256; ++i) {
        const uint32_t lay = W(cls) + static_cast<uint32_t>(i) * 0x44u;
        const int32_t n = static_cast<int32_t>((W(lay + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const uint32_t e = W(lay + 4) + static_cast<uint32_t>(j) * 28u;
            const uint32_t r = W(e), node = W(e + 4);
            if ((W(r + 16) & ::manager::kMenuPartSelectable) != 0 && W(r + 24) == 0xffffffffu && node != 0 &&
                W(node) != 0 && (W(node + 8) & ::manager::kPartAnimKeyCountMask) != 0)
                return e;
        }
    }
    return 0;
}

// The first layer of a sprite-menu class (cls: the class block, its layers at +0 and their count at +4) that
// holds all nine window parts; none when the menu has no window.
inline WindowParts windowParts(uint32_t cls) {
    static const uint32_t kHash[9] = {0x9a568d80u, 0xdbdc597fu, 0xc3fd5ad6u, 0x9a568d79u, 0xdbdc5978u,
                                      0xc3fd5acfu, 0x9a568d6eu, 0xdbdc596du, 0xc3fd5ac4u};  // "MAKEWINDOW_TL".."_BR"
    auto W = [](uint32_t a) { return *::kernel::ps2mem::ps2ptr<uint32_t>(a); };
    if (cls == 0 || W(cls) == 0)
        return {};
    const int32_t layers = static_cast<int32_t>(W(cls + 4));
    for (int32_t i = 0; i < layers && i < 256; ++i) {
        const uint32_t lay = W(cls) + static_cast<uint32_t>(i) * 0x44u;
        WindowParts w;
        const int32_t n = static_cast<int32_t>((W(lay + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                               ::manager::kSpriteLayerPartCountMask);
        for (int32_t j = 0; j < n; ++j) {
            const uint32_t e = W(lay + 4) + static_cast<uint32_t>(j) * 28u;
            const uint32_t h = W(W(e) + 4);
            for (int k = 0; k < 9; ++k)
                if (h == kHash[k] && w.e[k] == 0)
                    w.e[k] = e;
        }
        if (w.ok()) {
            w.pulse = pulsePart(cls);
            return w;
        }
    }
    return {};
}

// The game's window over x0..x1 x y0..y1 as its alert layers lay it out: the corners at their size, the edges
// and the centre stretched between them. Without window parts, a dark panel with a rule above and below.
inline void drawWindow(float x0, float y0, float x1, float y1, const WindowParts& w, uint32_t ink, const DrawCtx& ctx) {
    if (!w.ok()) {
        drawFill(x0, y0, x1, y1, 0x000000, 0.92f, ctx);
        drawFill(x0, y0, x1, y0 + 1.0f, ink, 0.5f, ctx);
        drawFill(x0, y1 - 1.0f, x1, y1, ink, 0.5f, ctx);
        return;
    }
    if (ctx.windowBacked) {
        constexpr float kInset = 2.0f;  // stays inside the corner parts' rounding
        drawFill(x0 + kInset, y0 + kInset, x1 - kInset, y1 - kInset, 0x000000, 2.0f, ctx);  // 2: opaque
    }
    float cw = 0.0f, ch = 0.0f;
    partSize(w.e[0], cw, ch);
    if (cw <= 0.0f || ch <= 0.0f)
        cw = ch = 10.0f;
    const float xs[3] = {x0 + cw * 0.5f, (x0 + x1) * 0.5f, x1 - cw * 0.5f};
    const float ys[3] = {y0 + ch * 0.5f, (y0 + y1) * 0.5f, y1 - ch * 0.5f};
    const float ws[3] = {cw, std::max(0.0f, x1 - x0 - 2.0f * cw), cw};
    const float hs[3] = {ch, std::max(0.0f, y1 - y0 - 2.0f * ch), ch};
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) {
            const uint32_t e = w.e[r * 3 + c];
            float pw = 0.0f, ph = 0.0f;
            partSize(e, pw, ph);
            if (pw <= 0.0f || ph <= 0.0f || ws[c] <= 0.0f || hs[r] <= 0.0f)
                continue;
            // A quad as wide as the 4:3 frame counts as a backdrop and is carried on to the window's sides.
            const int n = ws[c] > 500.0f ? 2 : 1;
            for (int k = 0; k < n; ++k) {
                const float x = xs[c] + ws[c] * ((static_cast<float>(k) + 0.5f) / static_cast<float>(n) - 0.5f);
                const float out = std::min(0.0f, x + 256.0f);  // its middle left of the 4:3 frame
                getSpriteBackend().quadShiftX += out;
                drawPart(e, x - out, ys[r], 1.0f, ctx, ws[c] / static_cast<float>(n) / pw, hs[r] / ph);
                getSpriteBackend().quadShiftX -= out;
            }
        }
}

// Byte length of the UTF-8 sequence that starts with c.
inline size_t utf8Len(unsigned char c) {
    return c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
}

// s broken into lines no wider than maxW at line height lineH: at spaces, else (a word wider than a line, or
// text without spaces) between characters; a '\n' always breaks. wrapLinesBy measures with width(t), a string's
// advance as textWidth gives it.
template <class Width> std::vector<std::string> wrapLinesBy(const std::string& s, float maxW, const Width& width) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        const size_t nl = s.find('\n', start);
        const std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        std::string line;
        size_t i = 0;
        while (i < para.size()) {
            size_t j = para.find(' ', i);
            if (j == std::string::npos)
                j = para.size();
            const std::string word = para.substr(i, j - i);
            const std::string joined = line.empty() ? word : line + " " + word;
            if (width(joined) <= maxW) {
                line = joined;
            } else {
                if (!line.empty())
                    out.push_back(line);
                std::string piece;
                for (size_t k = 0; k < word.size();) {
                    const size_t n = std::min(utf8Len(static_cast<unsigned char>(word[k])), word.size() - k);
                    const std::string next = piece + word.substr(k, n);
                    if (!piece.empty() && width(next) > maxW) {
                        out.push_back(piece);
                        piece = word.substr(k, n);
                    } else {
                        piece = next;
                    }
                    k += n;
                }
                line = piece;
            }
            i = j + 1;
        }
        out.push_back(line);
        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
    return out;
}
inline std::vector<std::string> wrapLines(const std::string& s, float maxW, float lineH,
                                          const std::string& lang = menuTextLanguage()) {
    return wrapLinesBy(s, maxW, [&](const std::string& t) { return textWidth(t, lineH, lang); });
}

// wrapLines with the breaks chosen, not first-fit: as few lines, the breaks at a sentence or clause end where the lines
// stay near even, else the lines balanced; never a clause's first word alone at a line's end or a single word alone on
// the last line. Japanese breaks between characters, never before closing or after opening punctuation. As many lines
// as wrapLines gives. wrapBalancedBy measures with width(t) and keeps nothing; wrapBalanced keeps its results.
template <class Width> std::vector<std::string> wrapBalancedBy(const std::string& s, float maxW, const Width& width) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        const size_t nl = s.find('\n', start);
        const std::string para = s.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        bool cjk = false;
        for (size_t i = 0; i < para.size(); i += utf8Len(static_cast<unsigned char>(para[i])))
            cjk = cjk || static_cast<unsigned char>(para[i]) >= 0xE2;
        std::vector<std::string> tok;
        if (cjk) {
            for (size_t i = 0; i < para.size();) {
                const size_t n = std::min(utf8Len(static_cast<unsigned char>(para[i])), para.size() - i);
                tok.push_back(para.substr(i, n));
                i += n;
            }
        } else {
            for (size_t i = 0; i <= para.size();) {
                size_t j = para.find(' ', i);
                if (j == std::string::npos)
                    j = para.size();
                if (j > i)
                    tok.push_back(para.substr(i, j - i));
                i = j + 1;
            }
        }
        const std::string joint = cjk ? "" : " ";
        // Tokens a..b-1 joined, outer spaces dropped. The DP asks for many b at one a, so the tokens joined from a are
        // kept and extended, each one's end noted.
        std::string run;
        std::vector<size_t> ends;
        size_t runA = std::string::npos;
        auto lineOf = [&](size_t a, size_t b) {
            if (a != runA) {
                runA = a;
                run.clear();
                ends.clear();
            }
            while (a + ends.size() < b) {
                if (!ends.empty())
                    run += joint;
                run += tok[a + ends.size()];
                ends.push_back(run.size());
            }
            const std::string_view l(run.data(), b > a ? ends[b - a - 1] : 0);
            const size_t x0 = l.find_first_not_of(' '), x1 = l.find_last_not_of(' ');
            return x0 == std::string_view::npos ? std::string() : std::string(l.substr(x0, x1 - x0 + 1));
        };
        const std::vector<std::string> greedy = wrapLinesBy(para, maxW, width);
        const size_t m = tok.size(), lines = greedy.size();
        bool fits = lines > 1 && m >= lines;
        for (const std::string& t : tok) {
            const float tw = width(t);
            fits = fits && tw >= 0.0f && tw <= maxW;
        }
        if (!fits) {
            out.insert(out.end(), greedy.begin(), greedy.end());
        } else {
            auto endsWith = [](const std::string& t, const char* const* set) {
                for (; *set; ++set) {
                    const size_t n = std::strlen(*set);
                    if (t.size() >= n && t.compare(t.size() - n, n, *set) == 0)
                        return true;
                }
                return false;
            };
            static const char* const kSentence[] = {".",    "?", "!", "\xE3\x80\x82", "\xEF\xBC\x9F", "\xEF\xBC\x81",
                                                    nullptr};
            static const char* const kClause[] = {",", ";", ":", "\xE3\x80\x81", nullptr};
            static const char* const kNoLineStart[] = {"\xE3\x80\x81",
                                                       "\xE3\x80\x82",
                                                       "\xEF\xBC\x9F",
                                                       "\xEF\xBC\x81",
                                                       "\xE3\x80\x8D",
                                                       "\xEF\xBC\x89",
                                                       "\xE3\x83\xBC",
                                                       "\xEF\xBC\x8C",
                                                       "?",
                                                       "!",
                                                       ".",
                                                       ",",
                                                       nullptr};
            static const char* const kNoLineEnd[] = {"\xE3\x80\x8C", "\xEF\xBC\x88", nullptr};
            auto clauseEnd = [&](const std::string& t) { return endsWith(t, kSentence) || endsWith(t, kClause); };
            // Break after token k (the line ends with tok[k]); its score is a bonus at a clause end, a penalty for a
            // clause's first word left at the line's end.
            auto breakScore = [&](size_t k) -> float {
                if (cjk && (endsWith(tok[k + 1], kNoLineStart) || endsWith(tok[k], kNoLineEnd)))
                    return 1e9f;
                if (endsWith(tok[k], kSentence))
                    return -0.08f;
                if (endsWith(tok[k], kClause))
                    return -0.04f;
                if (!cjk && k > 0 && clauseEnd(tok[k - 1]))
                    return 0.2f;
                return 0.0f;
            };
            // A break's score depends on its tokens alone: worked out once, not at each step of the DP.
            std::vector<float> score(m, 0.0f);
            for (size_t k = 0; k + 1 < m; ++k)
                score[k] = breakScore(k);
            float total = 0.0f;
            for (const std::string& t : tok)
                total += width(t);
            const float target = std::min(maxW, total / static_cast<float>(lines));
            std::vector<std::vector<float>> w(m + 1, std::vector<float>(m + 1, -1.0f));
            auto lineW = [&](size_t a, size_t b) {
                if (w[a][b] < 0.0f)
                    w[a][b] = width(lineOf(a, b));
                return w[a][b];
            };
            // best[i][n]: the least cost of tokens i.. in n lines.
            constexpr float kNone = 1e30f;
            std::vector<std::vector<float>> best(m + 1, std::vector<float>(lines + 1, kNone));
            std::vector<std::vector<size_t>> cut(m + 1, std::vector<size_t>(lines + 1, m));
            best[m][0] = 0.0f;
            for (size_t i = m; i-- > 0;)
                for (size_t n = 1; n <= lines; ++n)
                    for (size_t j = i + 1; j + (n - 1) <= m; ++j) {
                        if (best[j][n - 1] >= kNone)
                            continue;
                        const float lw = lineW(i, j);
                        if (lw > maxW)
                            break;
                        const float d = (target - lw) / maxW;
                        float c = d * d + best[j][n - 1];
                        if (j < m)
                            c += score[j - 1];
                        else if (n == 1 && lines > 1 && j - i == 1 && !cjk)
                            c += 0.1f;
                        if (c < best[i][n]) {
                            best[i][n] = c;
                            cut[i][n] = j;
                        }
                    }
            if (best[0][lines] >= 1e8f) {
                out.insert(out.end(), greedy.begin(), greedy.end());
            } else {
                for (size_t i = 0, n = lines; n > 0; --n) {
                    out.push_back(lineOf(i, cut[i][n]));
                    i = cut[i][n];
                }
            }
        }
        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
    return out;
}
inline std::vector<std::string> wrapBalanced(const std::string& s, float maxW, float lineH,
                                             const std::string& lang = menuTextLanguage()) {
    static std::unordered_map<std::string, std::vector<std::string>> s_cache;
    const std::string key = lang + '\x1f' + std::to_string(maxW) + '\x1f' + std::to_string(lineH) + '\x1f' + s;
    if (const auto it = s_cache.find(key); it != s_cache.end())
        return it->second;
    DisplayMap dm;
    if (!displayMap(dm))
        return wrapLines(s, maxW, lineH, lang);
    std::vector<std::string> out =
        wrapBalancedBy(s, maxW, [&](const std::string& t) { return textWidth(t, lineH, lang); });
    if (s_cache.size() > 512)
        s_cache.clear();
    s_cache[key] = out;
    return out;
}

// The Body role's line height, and the smaller note row's. Lines and rows of a popup sit this far apart.
constexpr float kPopupBodyLine = textRoleLine(TextRole::Body), kPopupNoteLine = textRoleLine(TextRole::Small);
constexpr uint32_t kPopupInkOfMessage = 0xFFFFFFFFu;
constexpr uint32_t kPopupWarnInk = 0xFFAA6Cu;  // a drawback, a mod that is missing or held

// A row of a popup under its question: a choice (the cursor rests on it) or a note.
struct PopupRow {
    std::string text;
    float lineH = kPopupBodyLine;
    float alpha = 1.0f;
    bool lit = false;      // not selected, it still draws at its full alpha
    float reserve = 0.0f;  // what the caller draws beside the text: room kept at each side of it
    uint32_t ink = kPopupInkOfMessage;
    float gap = 0.0f;        // extra space above the row
    float gameFade = -1.0f;  // this frame's alpha, as the game's own row runs it; negative: popupRowFades
    float gameRest = -1.0f;  // with gameFade: the alpha the row settles at unselected; negative: not known
};

// What a popup holds besides its text, and where it stands when not at a bottom.
struct PopupContent {
    float w = 0.0f, h = 0.0f;  // the caller draws this block, between the question and the rows (PopupLaid::content)
    bool placed = false;       // centred on cx, cy, instead of on the game's window with its bottom at `bottom`
    float cx = 0.0f, cy = 0.0f;
    enum class Edge { Centre, Bottom, Top } edge = Edge::Centre;  // placed: the part of the window at cy
    float leadW = 0.0f, leadH = 0.0f;  // the caller draws this block left of the question (PopupLaid::lead)
    bool side = false;                 // the rows stand on one line
    bool choices = false;              // room for the cursor beside the rows, whichever row it is on
    // A list: its rows left-aligned from left + rowLead, pitch apart, the cursor left of left, the window's top at cy
    // (edge Top) and hugging them from there.
    bool list = false;
    float left = 0.0f, pitch = 0.0f, rowLead = 0.0f;
    float rowsW = 0.0f;                  // a list that scrolls: its widest row, shown or not
    float belowW = 0.0f, belowH = 0.0f;  // the caller draws this block under the rows (PopupLaid::below)
};

// Where a popup was drawn: its window, its rows and its content block.
struct PopupLaid {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    struct Rect {
        float x0, y0, x1, y1;
    };
    std::vector<Rect> rows;
    Rect content{0, 0, 0, 0};
    Rect lead{0, 0, 0, 0};
    Rect below{0, 0, 0, 0};
};

// DATALOAD_ALERT's window (UK layout): its 10x10 MAKEWINDOW corners centred at x -164 / 166, y 99 / 183.
constexpr float kPopupGameX0 = -169.0f, kPopupGameX1 = 171.0f, kPopupGameTop = 94.0f;
constexpr float kPopupGameBottom = 188.0f;
// The widest window, and the text that fits in it within the side margins.
constexpr float kPopupMaxW = 500.0f, kPopupMarginX = 11.0f, kPopupMarginY = 10.0f;
constexpr float kPopupMaxTextW = kPopupMaxW - 2.0f * kPopupMarginX;

// The lowest a popup's window may reach so that a legend line centred on legendY shows below it.
inline float popupBottomAbove(float legendY) {
    return std::min(kPopupGameBottom, legendY - 14.0f);
}

// A sprite-menu layer's alpha as spriteMenuDrawLayer draws it (the fade and its dim).
inline float layerDrawAlpha(uint32_t layer) {
    const uint32_t flags = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state;
    const float a = std::clamp(::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->fade, 0.0f, 1.0f);
    return ((flags >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
                   (::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->selectFlags &
                    ::manager::kSpriteSelectCountMask) != 0
               ? a * 0.85f
               : a;
}

// A list row's selection anim, as spriteMenuSelectPartAnims and spriteMenuUpdatePartAnims run it for
// a selectable part: node is a 24-byte anim node (key track A of the part it copies), fade the part entry's
// +0x10 (the sprite's fade).
struct RowAnim {
    std::uint32_t node = 0;
    float fade = 1.0f;
};

// From the part entry `entry`'s anim node and fade.
inline void rowAnimCopy(RowAnim& a, std::uint32_t entry) {
    auto W = [](std::uint32_t at) { return *::kernel::ps2mem::ps2ptr<std::uint32_t>(at); };
    const std::uint32_t src = W(entry + 4);
    if (src == 0)
        return;
    for (std::uint32_t k = 0; k < 24u; k += 4u)
        *::kernel::ps2mem::ps2ptr<std::uint32_t>(a.node + k) = W(src + k);
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(a.node)->keyTrackB = 0;
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartAnim>(a.node)->next = 0;
    a.fade = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(entry)->fade;
}

// One frame of the row's anim (dt as the menu's POST takes it).
inline void rowAnimStep(RowAnim& a, bool selected, float dt) {
    auto Wr = [](std::uint32_t at) -> std::uint32_t& { return *::kernel::ps2mem::ps2ptr<std::uint32_t>(at); };
    auto Fr = [](std::uint32_t at) -> float& { return *::kernel::ps2mem::ps2ptr<float>(at); };
    const std::uint32_t n = a.node;
    if (!selected) {
        Wr(n + 8) =
            ((Wr(n + 8) & ~::manager::kPartAnimStepMask) | ::manager::kPartAnimRestart) & ~::manager::kPartAnimLoop;
    } else if (Wr(n) != 0 && ((Wr(n + 8) >> ::manager::kPartAnimStepShift) & ::manager::kPartAnimStepValueMask) == 0) {
        Wr(n + 12) = 0;
        Wr(n + 8) =
            (((Wr(n + 8) & ~::manager::kPartAnimStepMask) | ::manager::kPartAnimPlayA) & ~::manager::kPartAnimLoop) |
            ::manager::kPartAnimLoop;
    }
    constexpr float kStep = 0.05f;
    auto approach = [&]() {
        const float cur = a.fade, tgt = Fr(n + 16);
        const float d = ::vu0::ps2_fsub(cur, tgt);
        if (d < 0.0f ? (-kStep < d) : (d < kStep)) {
            a.fade = tgt;
            return true;
        }
        const float m = ::vu0::ps2_fsub(tgt, cur);
        a.fade = ::vu0::ps2_fadd(cur, m < 0.0f ? -kStep : (0.0f < m ? kStep : 0.0f));
        return false;
    };
    const std::uint32_t st = Wr(n + 8);
    switch ((st >> ::manager::kPartAnimStepShift) & ::manager::kPartAnimStepValueMask) {
    case ::manager::kPartAnimRestart >> ::manager::kPartAnimStepShift:
        Fr(n + 16) = selected ? 1.0f : (Wr(n) != 0 ? Fr(Wr(n) + 4) : 0.0f);
        Wr(n + 12) = 0;
        Wr(n + 8) = (st & ~::manager::kPartAnimStepMask) | ::manager::kPartAnimApproach;
        [[fallthrough]];
    case ::manager::kPartAnimApproach >> ::manager::kPartAnimStepShift:
        if (approach())
            Wr(n + 8) = Wr(n + 8) & ~::manager::kPartAnimStepMask;
        break;
    case ::manager::kPartAnimPlayA >> ::manager::kPartAnimStepShift:
        ::manager::spriteMenuEvalKeyTrack(n, Wr(n), static_cast<int32_t>(st & ::manager::kPartAnimKeyCountMask));
        approach();
        Fr(n + 12) = ::vu0::ps2_fadd(Fr(n + 12), dt);
        break;
    default:
        break;
    }
}

// The alpha of each choice of the open popup this frame: a host popup has no game row to read, so its rows run the
// key track of the menu's own selectable part (WindowParts::pulse). Only the track: that part's fade and alpha byte
// are its own (a load list's rows hold bytes of 0, 64 and 128). Without such a part, the selected row full and the
// others at half. Returns the unselected rows' resting alpha.
inline float popupRowFades(const WindowParts& w, int rows, int sel, float* out) {
    namespace pm = ::kernel::ps2mem;
    constexpr int kMax = 8;
    static RowAnim anims[kMax];
    static uint32_t source = 0;
    for (int k = 0; k < rows; ++k)
        out[k] = k == sel ? 1.0f : 0.5f;
    if (w.pulse == 0)
        return 0.5f;
    if (anims[0].node == 0) {
        const std::uintptr_t nodes = pm::createPartition(0x20 * kMax, 0x10);
        for (int k = 0; k < kMax; ++k)
            anims[k].node = static_cast<std::uint32_t>(nodes + 0x20u * static_cast<std::uintptr_t>(k));
    }
    const std::uint32_t src = pm::ps2ptr<::manager::SpriteMenuPartsParam>(w.pulse)->anim;
    if (source != w.pulse) {
        source = w.pulse;
        for (RowAnim& a : anims) {
            rowAnimCopy(a, w.pulse);
            pm::ps2ptr<::manager::SpriteMenuPartAnim>(a.node)->state &=
                ~(::manager::kPartAnimStepMask | ::manager::kPartAnimLoop);
            a.fade = 1.0f;
        }
    }
    const float frame = gcGlobal()->systemDelta;
    const float dt = frame > 0.0f && frame < 0.5f ? frame : 1.0f / 60.0f;
    for (int k = 0; k < rows && k < kMax; ++k) {
        // A menu can be freed and made again at the same address: the keys are always the live part's.
        *pm::ps2ptr<std::uint32_t>(anims[k].node) = *pm::ps2ptr<std::uint32_t>(src);
        std::uint32_t& st = pm::ps2ptr<::manager::SpriteMenuPartAnim>(anims[k].node)->state;
        st = (st & ~::manager::kPartAnimKeyCountMask) |
             (pm::ps2ptr<::manager::SpriteMenuPartAnim>(src)->state & ::manager::kPartAnimKeyCountMask);
        rowAnimStep(anims[k], k == sel, dt);
        out[k] = anims[k].fade;
    }
    const std::uint32_t keys = *pm::ps2ptr<std::uint32_t>(src);
    return keys != 0 ? pm::ps2ptr<::manager::SpriteMenuKey>(keys)->value : 0.0f;
}

// The selected row's alpha: the game's pulse runs from the unselected rows' rest up to full, so at its low point the
// selection does not show. Drawn in the upper half of that range instead, still pulsing.
inline float selectedRowFade(float fade, float rest) {
    if (rest < 0.0f || rest >= 1.0f)
        return fade;
    const float n = std::clamp((fade - rest) / (1.0f - rest), 0.0f, 1.0f);
    return rest + (1.0f - rest) * (0.5f + 0.5f * n);
}

// Side-by-side rows have the art's up arrow under the selected word, this far below the row's middle (BONUS_MV_50HZ_IN's
// art, measured: 31 pixels at 960 lines, a gap of 14 under the word). The arrow's ink is 3 either side of its centre.
constexpr float kPopupSideCursorDrop = 14.5f, kPopupSideCursorInk = 3.0f;
// A list's cursor (11 wide) is centred this far left of its row, in a column this wide; a list has no question, so it
// reads as a window at a smaller width than kMinW.
constexpr float kPopupListCursorX = 8.0f, kPopupListCursorRoom = 14.0f, kPopupListMinW = 80.0f;

// Where each thing of a popup goes, before anything is drawn: the rects the mouse and the legend read, and what
// drawPopup draws from.
struct PopupPlan {
    PopupLaid laid;
    std::vector<std::string> lines;
    float lineX = 0.0f, lineY = 0.0f;  // the first line's middle
    std::vector<float> rowX, rowY, rowW, rowLine;
    // A message with table rows ("label\tvalue"): each line's middle, and a row's value, drawn right-aligned at valueX
    // with its label left-aligned at labelX.
    bool table = false;
    std::vector<float> lineYs, lineHs;
    std::vector<std::string> values;
    float labelX = 0.0f, valueX = 0.0f;
};

// A message with table rows: the lines before them (a title, a little space below it), then the lead block beside the
// rows, labels left and values right-aligned in their own column, then the lines after them; each part centred on the
// window. Fills p.lines, p.values, p.lineYs (from the block's top, 0), p.labelX and p.valueX (from the centre, 0), the
// lead's rect (same frame); returns the block's width and height.
inline void popupTablePlan(PopupPlan& p, const std::string& message, const PopupContent& content, float& w, float& h) {
    constexpr float kPitch = kPopupBodyLine, kTitle = textRoleLine(TextRole::Title), kTitleGap = 6.0f, kLeadGap = 8.0f,
                    kColGap = 16.0f;
    std::vector<std::string> pre, post, labels, vals;
    size_t start = 0;
    for (;;) {
        const size_t nl = message.find('\n', start);
        const std::string para = message.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        const size_t tab = para.find('\t');
        if (tab != std::string::npos) {
            labels.push_back(para.substr(0, tab));
            vals.push_back(para.substr(tab + 1));
        } else {
            for (const std::string& l : wrapBalanced(para, kPopupMaxTextW, kPitch))
                (labels.empty() ? pre : post).push_back(l);
        }
        if (nl == std::string::npos)
            break;
        start = nl + 1;
    }
    float labelW = 0.0f, valueW = 0.0f;
    for (size_t k = 0; k < labels.size(); ++k) {
        labelW = std::max(labelW, textWidth(labels[k], kPitch));
        valueW = std::max(valueW, textWidth(vals[k], kPitch));
    }
    const float tableW = labelW + kColGap + valueW, tableH = kPitch * static_cast<float>(labels.size());
    const float leadSpace = content.leadW > 0.0f ? content.leadW + kLeadGap : 0.0f;
    const float midW = leadSpace + tableW, midH = std::max(tableH, content.leadH);
    w = midW;
    for (const auto* part : {&pre, &post})
        for (const std::string& l : *part)
            w = std::max(w, textWidth(l, part == &pre ? kTitle : kPitch));
    float y = 0.0f;
    for (const std::string& l : pre) {
        p.lines.push_back(l);
        p.values.emplace_back();
        p.lineHs.push_back(kTitle);
        p.lineYs.push_back(y + kTitle * 0.5f);
        y += kTitle;
    }
    if (!pre.empty())
        y += kTitleGap;
    const float x0 = -midW * 0.5f;
    p.laid.lead = {x0, y + (midH - content.leadH) * 0.5f, x0 + content.leadW, y + (midH + content.leadH) * 0.5f};
    p.labelX = x0 + leadSpace;
    p.valueX = p.labelX + tableW;
    for (size_t k = 0; k < labels.size(); ++k) {
        p.lines.push_back(labels[k]);
        p.values.push_back(vals[k]);
        p.lineHs.push_back(kPitch);
        p.lineYs.push_back(y + (midH - tableH) * 0.5f + kPitch * (static_cast<float>(k) + 0.5f));
    }
    y += midH;
    for (const std::string& l : post) {
        p.lines.push_back(l);
        p.values.emplace_back();
        p.lineHs.push_back(kPitch);
        p.lineYs.push_back(y + kPitch * 0.5f);
        y += kPitch;
    }
    h = y;
    p.table = true;
}

// The one popup layout: the window hugs the question, the rows and any declared content, within margins, up to
// kPopupMaxW. The window centred on the game's with its bottom at `bottom` (the game's, or higher), or placed by
// the content.
inline PopupPlan popupPlan(const std::string& message, const std::vector<PopupRow>& rows, bool choices,
                           const PopupContent& content, float bottom) {
    constexpr float kPitch = kPopupBodyLine, kRowsGap = 6.0f, kMinW = 120.0f;
    constexpr float kCursorRoom = 20.0f;  // the cursor is centred 10 left of its row's text
    constexpr float kLeadGap = 8.0f, kSideGap = 35.0f;
    PopupPlan p;
    if (content.list) {
        const float inset = kPopupMarginX + kPopupListCursorRoom;
        const float room = kPopupMaxW - inset - content.rowLead - kPopupMarginX;
        float rowsW = std::min(content.rowsW, room);
        for (const PopupRow& r : rows) {
            const float natural = std::max(0.0f, textWidth(r.text, r.lineH));
            p.rowLine.push_back(natural > room ? r.lineH * room / natural : r.lineH);
            p.rowW.push_back(std::min(natural, room));
            rowsW = std::max(rowsW, p.rowW.back());
        }
        PopupLaid& laid = p.laid;
        laid.x0 = content.left - inset;
        laid.x1 = laid.x0 +
                  std::clamp(std::ceil(inset + content.rowLead + rowsW + kPopupMarginX), kPopupListMinW, kPopupMaxW);
        const float listH = std::ceil(content.pitch * static_cast<float>(rows.size()) + 2.0f * kPopupMarginY);
        laid.y0 = std::min(content.cy, bottom - listH);
        laid.y1 = laid.y0 + listH;
        for (size_t k = 0; k < rows.size(); ++k) {
            const float mid = laid.y0 + kPopupMarginY + content.pitch * (static_cast<float>(k) + 0.5f);
            p.rowX.push_back(content.left + content.rowLead);
            p.rowY.push_back(mid);
            laid.rows.push_back({content.left - kPopupListCursorRoom, mid - content.pitch * 0.5f,
                                 laid.x1 - kPopupMarginX, mid + content.pitch * 0.5f});
        }
        return p;
    }
    const bool table = message.find('\t') != std::string::npos;
    float linesW = 0.0f, tableH = 0.0f;
    if (table)
        popupTablePlan(p, message, content, linesW, tableH);
    else if (!message.empty())
        p.lines = wrapBalanced(message, kPopupMaxTextW - (content.leadW > 0.0f ? content.leadW + kLeadGap : 0.0f),
                               kPopupBodyLine);
    for (const std::string& l : table ? std::vector<std::string>{} : p.lines)
        linesW = std::max(linesW, textWidth(l, kPopupBodyLine));
    const float leadSpace = content.leadW > 0.0f && !table ? content.leadW + kLeadGap : 0.0f;
    float textW = std::max(content.w, linesW + leadSpace);
    float rowsH = 0.0f, sideW = 0.0f;
    for (const PopupRow& r : rows) {
        const float room = kPopupMaxTextW - 2.0f * (r.reserve + (choices ? kCursorRoom : 0.0f));
        const float natural = std::max(0.0f, textWidth(r.text, r.lineH));
        p.rowLine.push_back(natural > room ? r.lineH * room / natural : r.lineH);
        p.rowW.push_back(std::min(natural, room));
        if (content.side) {
            sideW += p.rowW.back() + (sideW > 0.0f ? kSideGap : 0.0f);
            rowsH = kPitch * 0.5f + kPopupSideCursorDrop + kPopupSideCursorInk;
        } else {
            textW = std::max(textW, p.rowW.back() + (kPopupMaxTextW - room));
            rowsH += kPitch + r.gap;
        }
    }
    if (content.side)
        textW = std::max(textW, sideW + 2.0f * kCursorRoom);
    textW = std::max(textW, content.belowW);
    const float head = table ? tableH : std::max(kPitch * static_cast<float>(p.lines.size()), content.leadH);
    const bool anyHead = head > 0.0f;
    const float contentGap = content.h > 0.0f && anyHead ? kRowsGap : 0.0f;
    const float rowsGap = !rows.empty() && (anyHead || content.h > 0.0f) ? kRowsGap : 0.0f;
    const float belowGap = content.belowH > 0.0f ? kRowsGap : 0.0f;
    const float blockH = head + contentGap + content.h + rowsGap + rowsH + belowGap + content.belowH;
    const float w = std::clamp(std::ceil(textW + 2.0f * kPopupMarginX), kMinW, kPopupMaxW);
    const float h = std::ceil(blockH + 2.0f * kPopupMarginY);
    const float cx = content.placed ? content.cx : (kPopupGameX0 + kPopupGameX1) * 0.5f;
    PopupLaid& laid = p.laid;
    if (!content.placed)
        laid.y1 = std::min(kPopupGameBottom, bottom);
    else if (content.edge == PopupContent::Edge::Bottom)
        laid.y1 = content.cy;
    else if (content.edge == PopupContent::Edge::Top)
        laid.y1 = content.cy + h;
    else
        laid.y1 = content.cy + h * 0.5f;
    laid.y1 = std::min(laid.y1, bottom);
    laid.y0 = laid.y1 - h;
    laid.x0 = cx - w * 0.5f;
    laid.x1 = cx + w * 0.5f;
    float y = laid.y0 + (h - blockH) * 0.5f;
    const float linesLeft = cx - (linesW + leadSpace) * 0.5f;
    p.lineX = cx + leadSpace * 0.5f;
    p.lineY = y + (head - kPitch * static_cast<float>(p.lines.size())) * 0.5f + kPitch * 0.5f;
    if (table) {
        laid.lead = {cx + laid.lead.x0, y + laid.lead.y0, cx + laid.lead.x1, y + laid.lead.y1};
        for (float& ly : p.lineYs)
            ly += y;
        p.lineX = cx;
        p.labelX += cx;
        p.valueX += cx;
    } else {
        laid.lead = {linesLeft, y + (head - content.leadH) * 0.5f, linesLeft + content.leadW,
                     y + (head + content.leadH) * 0.5f};
    }
    y += head + contentGap;
    laid.content = {laid.x0 + kPopupMarginX, y, laid.x1 - kPopupMarginX, y + content.h};
    y += content.h + rowsGap;
    float sideX = cx - sideW * 0.5f;
    for (size_t k = 0; k < rows.size(); ++k) {
        y += content.side ? 0.0f : rows[k].gap;
        const float mid = y + kPitch * 0.5f;
        const float x = content.side ? sideX + p.rowW[k] * 0.5f : cx;
        p.rowX.push_back(x);
        p.rowY.push_back(mid);
        const float half = std::max(p.rowW[k] * 0.5f, 12.0f);
        laid.rows.push_back({x - half - 16.0f, mid - kPitch * 0.5f, x + half + 16.0f, mid + kPitch * 0.5f});
        if (content.side)
            sideX += p.rowW[k] + kSideGap;
        else
            y += kPitch;
    }
    y += belowGap;
    laid.below = {laid.x0 + kPopupMarginX, y, laid.x1 - kPopupMarginX, y + content.belowH};
    return p;
}

// popupPlan drawn: the question's lines centred, the rows 6 further down, the menu's cursor left of row sel, each
// choice at the game's selection alpha.
inline PopupLaid drawPopup(const std::string& message, const std::vector<PopupRow>& rows, int sel, uint32_t ink,
                           const DrawCtx& ctx, float bottom = kPopupGameBottom, const PopupContent& content = {}) {
    const PopupPlan p =
        popupPlan(message, rows, content.choices || (sel >= 0 && ctx.cursor != nullptr), content, bottom);
    drawWindow(p.laid.x0, p.laid.y0, p.laid.x1, p.laid.y1, ctx.window, ink, ctx);
    float y = p.lineY;
    for (size_t k = 0; k < p.lines.size(); ++k) {
        if (p.table && !p.values[k].empty()) {
            drawText(p.lines[k], p.labelX, p.lineYs[k], kPopupBodyLine, ink, Align::Left, 1.0f, ctx);
            drawText(p.values[k], p.valueX, p.lineYs[k], kPopupBodyLine, ink, Align::Right, 1.0f, ctx);
        } else {
            drawText(p.lines[k], p.lineX, p.table ? p.lineYs[k] : y, p.table ? p.lineHs[k] : kPopupBodyLine, ink,
                     Align::Centre, 1.0f, ctx);
        }
        y += kPopupBodyLine;
    }
    for (const PopupLaid::Rect& r : p.laid.rows)
        ::kernel::touchpad::menuItem(r.x0, r.y0, r.x1, r.y1);
    float fades[8];
    const int nFades = std::min(static_cast<int>(rows.size()), 8);
    float rest = -1.0f;
    if (sel >= 0 && (rows.empty() || rows[0].gameFade < 0.0f))
        rest = popupRowFades(ctx.window, nFades, sel, fades);
    for (size_t k = 0; k < rows.size(); ++k) {
        const int i = static_cast<int>(k);
        float fade = rows[k].gameFade >= 0.0f                              ? rows[k].gameFade
                     : sel < 0 || i >= nFades || (rows[k].lit && i != sel) ? 1.0f
                                                                           : fades[i];
        if (i == sel)
            fade = selectedRowFade(fade, rows[k].gameFade >= 0.0f ? rows[k].gameRest : rest);
        drawText(rows[k].text, p.rowX[k], p.rowY[k], p.rowLine[k],
                 rows[k].ink == kPopupInkOfMessage ? ink : rows[k].ink, content.list ? Align::Left : Align::Centre,
                 rows[k].alpha * fade, ctx);
        if (i == sel && ctx.cursor) {
            if (content.list)
                ctx.cursor(content.left - kPopupListCursorX, p.rowY[k], 1.0f, false, 1.0f);
            else if (content.side)
                ctx.cursor(p.rowX[k], p.rowY[k] + kPopupSideCursorDrop, 1.0f, false, 1.0f);
            else
                ctx.cursor(p.rowX[k] - p.rowW[k] * 0.5f - 10.0f, p.rowY[k], 1.0f, false, 1.0f);
        }
    }
    return p.laid;
}

// A question with Yes and No, the cursor starting on No unless told; Confirm answers, Back answers No. Drawn as the game
// draws its alerts (drawPopup).
class YesNoPopup {
public:
    void open(std::string message, std::string yes, std::string no, std::function<void(bool)> done,
              bool startYes = false) {
        message_ = std::move(message);
        yes_ = std::move(yes);
        no_ = std::move(no);
        done_ = std::move(done);
        choice_ = startYes ? 0 : 1;
        open_ = true;
        laid_ = PopupLaid{};
    }
    bool isOpen() const { return open_; }

    // Takes this frame's input while open (true): nothing under the popup should read it.
    bool update(const MenuInput& in) {
        if (!open_)
            return false;
        if (in.left || in.right || in.up || in.down) {
            choice_ ^= 1;
            playSound("SeList_cursor");
        }
        if (in.mouseValid && in.mouseMoved)
            for (int k = 0; k < 2; ++k)
                if (hit(k, in.mouseX, in.mouseY) && choice_ != k) {
                    choice_ = k;
                    playSound("SeList_cursor");
                }
        bool answer = false, answered = false;
        if (in.confirm || (in.mousePressed && hit(choice_, in.mouseX, in.mouseY))) {
            answer = choice_ == 0;
            answered = true;
            playSound("SeList_decide");
        } else if (in.back) {
            answered = true;
            playSound("SeList_cancel");
        }
        if (answered) {
            open_ = false;
            if (done_)
                done_(answer);
        }
        return true;
    }

    // bottom: the lowest the window may reach (popupBottomAbove the legend line).
    void draw(const DrawCtx& ctx, uint32_t ink, float bottom = kPopupGameBottom) const {
        if (!open_)
            return;
        laid_ = drawPopup(message_, {PopupRow{yes_}, PopupRow{no_}}, choice_, ink, ctx, bottom);
    }

private:
    bool hit(int k, float x, float y) const {
        if (static_cast<size_t>(k) >= laid_.rows.size())
            return false;
        const PopupLaid::Rect& r = laid_.rows[static_cast<size_t>(k)];
        return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1;
    }
    bool open_ = false;
    int choice_ = 1;  // 0 Yes, 1 No
    std::string message_, yes_, no_;
    std::function<void(bool)> done_;
    mutable PopupLaid laid_;
};

// A question over a list of choices, the cursor starting on `sel`; Confirm answers its index, Back -1. Drawn as
// the game draws its alerts (drawPopup).
class ChoicePopup {
public:
    void open(std::string message, std::vector<std::string> rows, int sel, std::function<void(int)> done) {
        message_ = std::move(message);
        rows_ = std::move(rows);
        done_ = std::move(done);
        choice_ = rows_.empty() ? 0 : std::clamp(sel, 0, static_cast<int>(rows_.size()) - 1);
        open_ = !rows_.empty();
        laid_ = PopupLaid{};
    }
    bool isOpen() const { return open_; }

    bool update(const MenuInput& in) {
        if (!open_)
            return false;
        const int n = static_cast<int>(rows_.size());
        if (in.up || in.left) {
            choice_ = (choice_ + n - 1) % n;
            playSound("SeList_cursor");
        } else if (in.down || in.right) {
            choice_ = (choice_ + 1) % n;
            playSound("SeList_cursor");
        }
        if (in.mouseValid && in.mouseMoved)
            for (int k = 0; k < n; ++k)
                if (hit(k, in.mouseX, in.mouseY) && choice_ != k) {
                    choice_ = k;
                    playSound("SeList_cursor");
                }
        int answer = -2;
        if (in.confirm || (in.mousePressed && hit(choice_, in.mouseX, in.mouseY))) {
            answer = choice_;
            playSound("SeList_decide");
        } else if (in.back) {
            answer = -1;
            playSound("SeList_cancel");
        }
        if (answer != -2) {
            open_ = false;
            if (done_)
                done_(answer);
        }
        return true;
    }

    void draw(const DrawCtx& ctx, uint32_t ink, float bottom = kPopupGameBottom) const {
        if (!open_)
            return;
        std::vector<PopupRow> rows;
        for (const std::string& r : rows_)
            rows.push_back(PopupRow{r});
        laid_ = drawPopup(message_, rows, choice_, ink, ctx, bottom);
    }

private:
    bool hit(int k, float x, float y) const {
        if (static_cast<size_t>(k) >= laid_.rows.size())
            return false;
        const PopupLaid::Rect& r = laid_.rows[static_cast<size_t>(k)];
        return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1;
    }
    bool open_ = false;
    int choice_ = 0;
    std::string message_;
    std::vector<std::string> rows_;
    std::function<void(int)> done_;
    mutable PopupLaid laid_;
};

}  // namespace menuui
}  // namespace manager
