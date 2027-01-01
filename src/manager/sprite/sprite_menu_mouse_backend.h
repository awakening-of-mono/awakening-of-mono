#pragma once
// The mouse on the game's own sprite menus (PC upgrade, setting options_ui): the title menu, the pause
// list and its popups, the load and save screens, any type-33 menu reading the pad. spriteMenuPost
// ORs the mask built here into the menu's pad mask, so the menu moves, decides and cancels through its
// own code (cursor sounds, callbacks): the pointer over an item steps the cursor to it a row a frame, a
// left click decides (on the item under it, else the current one), a right click cancels, and a wheel
// notch over the list steps up or down. While such a menu reads the pad the window lets go of the mouse
// (kernel/platform/host_menu_mouse_backend.h).
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "alert_redraw_backend.h"
#include "menu_widgets_backend.h"
#include "sprite_menu_class_struct.h"

namespace gamecore {
inline bool optionsUiEnabled();  // ui/options_ui_backend.h
}

namespace manager {
namespace menuui {

struct MouseRow {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// A layer whose rows are not its selectable parts in id order (the pause list with Load): fills its rows
// in cursor order and the row the cursor is on; false for any other layer.
using MouseRowsFn = bool (*)(std::uint32_t obj, std::uint32_t cls, std::uint32_t layer, std::vector<MouseRow>& rows,
                             int& cur);
inline MouseRowsFn& mouseRowsOverride() {
    static MouseRowsFn f = nullptr;
    return f;
}

// A left click on something of the layer's besides its rows: fills the pad bits it stands for; false for any other
// click.
using MouseClickFn = bool (*)(std::uint32_t layer, float x, float y, std::uint32_t& mask);
inline MouseClickFn& mouseClickOverride() {
    static MouseClickFn f = nullptr;
    return f;
}

// The pointer in sprite coordinates, from this frame's sample. inside: it is on the picture, not in the bars beside it.
inline bool mouseSpritePos(float& x, float& y, bool& inside) {
    const ::kernel::platform::HostMenuMouse& m = ::kernel::platform::hostMenuMouse();
    return m.valid && windowToSprite(static_cast<float>(m.x), static_cast<float>(m.y), m.winW, m.winH, x, y, inside);
}

// The y the layer draws at below 448 lines (spriteMenuDrawLayer's offset).
inline float mouseLayerYOff(std::uint32_t layer) {
    const auto W = [](std::uint32_t a) { return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a); };
    return ::kernel::getDrawScreenHeight() < 448 ? static_cast<float>(static_cast<std::int32_t>(W(W(layer) + 8)))
                                                 : 0.0f;
}

// The layer's selectable main items (flags 2, not hidden, no sub index) in id order, each the union of its
// parts' rects; cur the row of the selected id.
inline void mouseLayerRows(std::uint32_t layer, std::vector<MouseRow>& rows, int& cur) {
    using ::kernel::ps2mem::ps2ptr;
    const auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    const auto F = [](std::uint32_t a) { return *ps2ptr<float>(a); };
    const float ox = F(layer + 28), oy = F(layer + 32) + mouseLayerYOff(layer) + alertredraw::overListShift(layer);
    const std::int32_t sel = static_cast<std::int32_t>(W(layer + 0x38) << 11) >> 22;
    std::vector<std::pair<std::int32_t, MouseRow>> byId;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t e = W(layer + 4) + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t r = W(e);
        if ((W(r + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                          ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(r + 24) != 0xffffffffu)
            continue;
        float w = 0, h = 0;
        partSize(e, w, h);
        if (w <= 0 || h <= 0)
            continue;
        const std::int32_t id = static_cast<std::int32_t>(W(r + 20));
        const MouseRow rr{ox + F(r + 0x1C) - w * 0.5f, oy + F(r + 0x20) - h * 0.5f, ox + F(r + 0x1C) + w * 0.5f,
                          oy + F(r + 0x20) + h * 0.5f};
        auto it = std::find_if(byId.begin(), byId.end(), [id](const auto& p) { return p.first == id; });
        if (it == byId.end()) {
            byId.push_back({id, rr});
        } else {
            it->second.x0 = std::min(it->second.x0, rr.x0);
            it->second.y0 = std::min(it->second.y0, rr.y0);
            it->second.x1 = std::max(it->second.x1, rr.x1);
            it->second.y1 = std::max(it->second.y1, rr.y1);
        }
    }
    std::sort(byId.begin(), byId.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    cur = -1;
    for (const auto& p : byId) {
        if (p.first == sel)
            cur = static_cast<int>(rows.size());
        rows.push_back(p.second);
    }
}

inline bool mouseDiag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_MENU_MOUSE");
        return v && *v && *v != '0';
    }();
    return on;
}

struct MenuMouseState {
    std::uint32_t obj = 0, layerNo = 0xffffffffu;
    int target = -1, steps = 0;
    bool confirm = false;
    bool hasItems = false;  // some layer of the menu has selectable items (a menu, not a HUD)
    std::uint32_t seq = 0;
};

// The list the pointer was last over, for a wheel reader under the menu (the pause map's zoom).
struct MenuMouseListArea {
    MouseRow box;
    std::uint32_t seq = 0;
};
inline MenuMouseListArea& mouseListArea() {
    static MenuMouseListArea a;
    return a;
}

// Whether the pointer is over a sprite-menu list read this frame or the last.
inline bool mouseOverMenuList() {
    const auto& a = mouseListArea();
    const std::uint32_t seq = ::kernel::platform::hostMenuMouse().seq;
    float x = 0, y = 0;
    bool inside = false;
    return a.seq != 0 && seq - a.seq <= 1u && mouseSpritePos(x, y, inside) && inside && x >= a.box.x0 &&
           x <= a.box.x1 && y >= a.box.y0 && y <= a.box.y1;
}

// The last mask's up or down takes the selection to the row under the pointer: the steps on the way are no scrolling.
inline bool& mouseWalksRows() {
    static bool walks = false;
    return walks;
}

// Name invented: not in the binary
inline std::uint32_t spriteMenuMouseMask(std::uint32_t obj, std::uint32_t cls) {
    using ::kernel::ps2mem::ps2ptr;
    mouseWalksRows() = false;
    if (!::gamecore::optionsUiEnabled())
        return 0;
    const auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    ::manager::SpriteMenuClass* const clsObj = ps2ptr<::manager::SpriteMenuClass>(cls);
    ::kernel::platform::HostMenuMouse& m = ::kernel::platform::hostMenuMouse();
    static MenuMouseState s_state[8];
    MenuMouseState* st = nullptr;
    for (auto& s : s_state)
        if (s.obj == obj)
            st = &s;
    if (!st) {
        st = &s_state[0];
        for (auto& s : s_state)
            if (s.seq < st->seq)
                st = &s;
        *st = MenuMouseState{};
        st->obj = obj;
        for (std::uint32_t L = 0; L < static_cast<std::uint32_t>(clsObj->layerCount) && !st->hasItems; ++L) {
            const std::uint32_t ly = clsObj->layers.addr + L * 68u;
            for (std::uint32_t i = 0;
                 i < ((W(ly + 8) >> ::manager::kSpriteLayerPartCountShift) & ::manager::kSpriteLayerPartCountMask) &&
                 !st->hasItems;
                 ++i)
                st->hasItems = (W(W(W(ly + 4) + i * 28u) + 16) & 2u) != 0;
        }
    }
    st->seq = m.seq;
    if (!st->hasItems)
        return 0;
    ::kernel::platform::spriteMenuTouch();
    const std::uint32_t layerNo = static_cast<std::uint32_t>(clsObj->selectLayer);
    const std::uint32_t layer = clsObj->layers.addr + layerNo * 68u;
    if (st->layerNo != layerNo) {
        st->layerNo = layerNo;
        st->target = -1;
        st->confirm = false;
    }
    const bool mainMode = (W(layer + 0x38) & ::manager::kSpriteSelectModeMask) == 0;
    std::vector<MouseRow> rows;
    int cur = -1;
    std::vector<std::array<float, 4>> alertRows;
    MouseRowsFn over = mouseRowsOverride();
    if (alertMouseRows(cls, layer, alertRows, cur)) {
        for (const auto& r : alertRows)
            rows.push_back({r[0], r[1], r[2], r[3]});
    } else if (!over || !over(obj, cls, layer, rows, cur)) {
        mouseLayerRows(layer, rows, cur);
    }
    const int n = static_cast<int>(rows.size());

    float mx = 0, my = 0;
    bool inside = false;
    const bool have = mouseSpritePos(mx, my, inside);
    const bool leftPressed = have && inside && m.leftPressed;
    int hit = -1;
    MouseRow box{1e9f, 1e9f, -1e9f, -1e9f};
    for (int k = 0; k < n; ++k) {
        const MouseRow& r = rows[k];
        ::kernel::touchpad::menuItem(r.x0 - 4, r.y0 - 2, r.x1 + 4, r.y1 + 2);
        box = {std::min(box.x0, r.x0 - 4), std::min(box.y0, r.y0 - 2), std::max(box.x1, r.x1 + 4),
               std::max(box.y1, r.y1 + 2)};
        if (have && inside && mx >= r.x0 - 4 && mx <= r.x1 + 4 && my >= r.y0 - 2 && my <= r.y1 + 2)
            hit = k;
    }
    if (n > 0)
        mouseListArea() = {box, m.seq};

    std::uint32_t mask = 0;
    const bool padBusy =
        (clsObj->padEvent & (kMenuPadExtDecide | kMenuPadVertical | kMenuPadCancel | kMenuPadDecide)) != 0;
    if (padBusy) {
        st->target = -1;
        st->confirm = false;
    }
    if (have && m.moved && hit >= 0 && hit != cur && mainMode && !padBusy) {
        st->target = hit;
        st->steps = 0;
        st->confirm = false;
    }
    std::uint32_t clickBits = 0;
    const MouseClickFn click = mouseClickOverride();
    if (leftPressed && !padBusy && mainMode && click && click(layer, mx, my, clickBits)) {
        mask |= clickBits;
        st->target = -1;
        st->confirm = false;
    } else if (leftPressed && !padBusy) {
        if (hit >= 0 && hit != cur && mainMode) {
            st->target = hit;
            st->steps = 0;
            st->confirm = true;
        } else {
            mask |= kMenuPadDecide;
        }
    }
    if (have && m.rightPressed && !padBusy)
        mask |= kMenuPadCancel;
    if (have && inside && m.wheel != 0 && mainMode && n > 1 && !padBusy && mx >= box.x0 && mx <= box.x1 &&
        my >= box.y0 && my <= box.y1) {
        mask |= m.wheel > 0 ? kMenuPadUp : kMenuPadDown;
        m.wheel += m.wheel > 0 ? -1 : 1;
        st->target = -1;
    }
    if (st->target >= 0 && (mask & (kMenuPadVertical | kMenuPadCancel | kMenuPadDecide)) == 0) {
        if (st->target >= n || cur < 0 || !mainMode || ++st->steps > 2 * n) {
            st->target = -1;
            st->confirm = false;
        } else if (st->target == cur) {
            st->target = -1;
            if (st->confirm)
                mask |= kMenuPadDecide;
            st->confirm = false;
        } else {
            const int down = (st->target - cur + n) % n, up = (cur - st->target + n) % n;
            mask |= down <= up ? kMenuPadDown : kMenuPadUp;
            mouseWalksRows() = true;
        }
    }
    if (mouseDiag() && mask != 0)
        std::printf("[menu-mouse] obj=0x%08x layer=%u rows=%d cur=%d hit=%d at=(%.1f,%.1f) mask=0x%x\n",
                    static_cast<unsigned>(obj), static_cast<unsigned>(layerNo), n, cur, hit, mx, my,
                    static_cast<unsigned>(mask));
    return mask;
}

}  // namespace menuui
}  // namespace manager
