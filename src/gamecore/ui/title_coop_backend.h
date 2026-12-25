#pragma once
// The host rows of the title's main list (PC upgrades), under Load Game: Co-op (the Co-op game type, setting coop)
// and, while a mod is installed or developer mode is on, Mods.
// The list grows a row upwards per host row: the rows down to Load Game
// are drawn that many pitches higher (their part records' y, for the menu's draw only), the host rows take the places
// down to Load Game's, the rows under it keep theirs. The cursor, the pad's and the mouse's, runs over the rows in
// that order; on a host row the menu's own selection is Load Game's, whose lit state and cursor are drawn on the host
// row instead: the host rows' and Load Game's selection anims run apart from the menu's, as the pause list runs its
// Load row's (pauseSaveUi::RowAnim). Co-op's decide opens a list of New Game and Load Game on the title list's last
// rows, on TITLE_LAYOUT3 (titleListOpen, ui/title_character_backend.h). Either starts the co-op session
// (link/bridges/coop_session.h) and then goes on as the title's own New Game or Load Game; Back returns to the title
// list with nothing changed. Mods' decide opens the Mods page (ui/mods_page_backend.h) with the list and the logo
// hidden; leaving it returns to the list on the row. The cleared list's New Game (Hard Mode) row is not drawn and the
// cursor passes it by: Hard is chosen in the New Game popup (ui/title_character_backend.h), and the rows above it
// stand a pitch lower.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/sprite_menu_mouse_backend.h"
#include "options_ui_strings.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "mods_page_backend.h"
#include "pause_save_ui_backend.h"
#include "menu_fade_backend.h"
#include "title_character_backend.h"

namespace manager {
inline int32_t spriteMenuCursorPos(float* out, std::uint32_t layer,
                                   std::uint32_t cursor);  // sprite/sprite_menu_retail_engine.h
}

namespace gamecore {

inline void title_newfile_hard();                            // ui/title_menu_items.h
inline void title_loadfile();                                // same
inline void aom_coopSessionBegin(bool loading);              // link/bridges/coop_session.h
inline void aom_coopSessionEnd(const char* why);             // same
inline bool aom_coopJoin(std::uint32_t self, bool loading);  // link/bridges/coop_join.h
inline bool aom_coopJoinBossRush(std::uint32_t self);        // same
inline bool titleCharacterOpen();                            // ui/title_character_backend.h
inline bool titleListOpen(std::uint32_t obj, const std::vector<std::string>& labels,
                          void (*choose)(std::uint32_t self, int choice));
inline void titleListClose(std::uint32_t self);

namespace titleCoop {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using pauseSaveUi::F;
using pauseSaveUi::W;

constexpr std::uint32_t kMenuLayer = cell::gamecore::titleMenuLayer;  // the title list's layer number (titlemenu)
constexpr std::uint32_t kBonusState = cell::gamecore::titleBonusState;
constexpr std::uint32_t kPadOn = cell::gamecore::titlePadOn;        // titlemenu's first pass: the list takes the pad
constexpr std::uint32_t kLoadBusy = cell::gamecore::titleLoadBusy;  // title_loadfile's load-busy cell

// The host rows, in drawn order.
enum class Extra { Coop, Mods };
constexpr int kMaxExtra = 2;

struct State {
    std::uint32_t self = 0;
    bool selected = false;  // the cursor is on a host row
    int sel = -1;           // the cursor's slot in the drawn order (Rows::slots); -1 before the first frame
    bool modsRow = false;   // the Mods row is offered (decided as the list begins)
    bool page = false;      // the Mods page is open from the Mods row
    // The host rows' selection anims and Load Game's (the menu's own selection is Load Game's id on a host row).
    pauseSaveUi::RowAnim anim[kMaxExtra], proxy;
    std::uint32_t animsFor = 0;  // the layer the anims were set from
    // The menu's draw: the rows moved up and Load Game's fade, put back after it; the cursor hidden on a host row.
    int movedN = 0;
    std::uint32_t movedRec[16] = {};
    float movedY[16] = {};
    std::uint32_t hiddenRec = 0, hiddenFlags = 0, fadeEntry = 0;
    float fadeWas = 0.0f;
    // New Game (Hard Mode)'s parts, hidden for the menu's draw.
    int droppedN = 0;
    std::uint32_t droppedRec[4] = {}, droppedFlags[4] = {};
    // Frames the list's rows were drawn for the font text since it showed: its size is held from the first
    // (text_menu_backend's heldListItems), and before that the row's letters would be the art's size.
    int sizedFrames = 0;
};
inline State& state() {
    static State s;
    // Co-op's and Load Game's nodes at the first title; the Mods row's once it is offered (titleCoopBegin), so a
    // title without it uses the arena as before it.
    if (s.anim[0].node == 0) {
        const std::uintptr_t nodes = ::kernel::ps2mem::createPartition(0x40, 0x10);
        s.anim[0].node = static_cast<std::uint32_t>(nodes);
        s.proxy.node = static_cast<std::uint32_t>(nodes + 0x20);
    }
    return s;
}

inline float layoutY(std::uint32_t rec) {
    const State& s = state();
    for (int k = 0; k < s.movedN; ++k)  // the layout's y while the menu draws the rows moved
        if (s.movedRec[k] == rec)
            return s.movedY[k];
    return F(rec + 0x20);
}

struct Extras {
    int n = 0;
    Extra kind[kMaxExtra] = {};
};
inline Extras extras() {
    Extras e;
    e.kind[e.n++] = Extra::Coop;
    if (state().modsRow)
        e.kind[e.n++] = Extra::Mods;
    return e;
}
inline const char* labelOf(Extra k) {
    return k == Extra::Coop ? "title_coop" : "mods_title";
}

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}

// AOM_DIAG_TITLE_COOP=1: one line a frame of the Co-op row's draw.
inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_TITLE_COOP");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}

// The list's selectable rows (as pauseItems reads them, without its five-row limit), top to bottom, and where
// the host rows go: under Load Game (the row whose decide is title_loadfile), else under the last row.
struct Rows {
    static constexpr int kMax = 15;
    int n = 0;
    int id[kMax] = {};
    std::uint32_t entry[kMax] = {};
    bool isLoad[kMax] = {};
    float y[kMax] = {};  // the layout's y
    float left = 0.0f, right = 0.0f, pitch = 0.0f, lineH = 14.0f;
    int loadAt = -1;  // Load Game's row; the host rows are drawn down to its place, the rows down to it above them
    int hosts = 0;    // the host rows (listRows); 0 for another layer's rows
    // New Game (Hard Mode), left out of the rows: its menu id (-1: none) and the layout's y.
    int dropId = -1;
    float dropY = 0.0f;

    int slots() const { return n + hosts; }
    // The host row at a slot, or -1.
    int hostAt(int slot) const { return slot > loadAt && slot <= loadAt + hosts ? slot - loadAt - 1 : -1; }
    int hostSlot(int k) const { return loadAt + 1 + k; }
    // The row at a slot, -1 for a host row.
    int rowAt(int slot) const { return slot <= loadAt ? slot : (hostAt(slot) >= 0 ? -1 : slot - hosts); }
    int slotOf(int row) const { return row <= loadAt ? row : row + hosts; }
    float drawnY(int row) const {
        if (row > loadAt)
            return y[row];
        const int up = hosts - (dropId >= 0 && y[row] < dropY ? 1 : 0);
        return y[row] - pitch * static_cast<float>(up);
    }
    float hostY(int k) const { return y[loadAt] - pitch * static_cast<float>(hosts - 1 - k); }
    float slotY(int slot) const { return rowAt(slot) < 0 ? hostY(hostAt(slot)) : drawnY(rowAt(slot)); }
};
// A part record's y as laid out (the title list's draw moves its rows; titleCoopDrawBegin).
inline float layoutY(std::uint32_t rec);

inline Rows rowsOf(std::uint32_t layer) {
    namespace nr = ::kernel::name_registry;
    Rows r;
    if (layer == 0)
        return r;
    const std::int32_t parts = static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask);
    for (std::int32_t i = 0; i < parts && r.dropId < 0; ++i) {
        const std::uint32_t rec = W(W(layer + 4) + static_cast<std::uint32_t>(i) * 28u);
        if ((W(rec + 16) & (::manager::kMenuPartDisabled | ::manager::kMenuPartSelectable)) ==
                ::manager::kMenuPartSelectable &&
            W(rec + 24) == 0xffffffffu && nr::functionOf(W(rec + 0x5C)) == nr::fn::gamecore::title_newfile_hard) {
            r.dropId = static_cast<int>(W(rec + 20));
            r.dropY = layoutY(rec);
        }
    }
    for (std::int32_t i = 0; i < parts && r.n < Rows::kMax; ++i) {
        const std::uint32_t e = W(layer + 4) + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t rec = W(e);
        if ((W(rec + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                            ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(rec + 24) != 0xffffffffu || static_cast<int>(W(rec + 20)) == r.dropId)
            continue;
        float w = 0.0f, h = 0.0f;
        mui::partSize(e, w, h);
        const float l = F(rec + 0x1C) - w * 0.5f, rt = F(rec + 0x1C) + w * 0.5f;
        r.left = r.n == 0 ? l : std::min(r.left, l);
        r.right = r.n == 0 ? rt : std::max(r.right, rt);
        if (h > 0.0f)
            r.lineH = h;
        const bool load = nr::functionOf(W(rec + 0x5C)) == nr::fn::gamecore::title_loadfile;
        // One row per menu id: a row of several parts (the cleared list's New Game (Hard Mode)) is one item to
        // the menu, its letters starting at its leftmost part's.
        const int id = static_cast<int>(W(rec + 20));
        int at = 0;
        while (at < r.n && r.id[at] != id)
            ++at;
        if (at < r.n) {
            r.isLoad[at] = r.isLoad[at] || load;
            float w0 = 0.0f, h0 = 0.0f;
            mui::partSize(r.entry[at], w0, h0);
            if (l < F(W(r.entry[at]) + 0x1C) - w0 * 0.5f)
                r.entry[at] = e;
            continue;
        }
        r.id[r.n] = id;
        r.entry[r.n] = e;
        r.isLoad[r.n] = load;
        r.y[r.n] = layoutY(rec);
        ++r.n;
    }
    for (int a = 1; a < r.n; ++a)
        for (int b = a; b > 0 && r.y[b] < r.y[b - 1]; --b) {
            std::swap(r.y[b], r.y[b - 1]);
            std::swap(r.id[b], r.id[b - 1]);
            std::swap(r.entry[b], r.entry[b - 1]);
            std::swap(r.isLoad[b], r.isLoad[b - 1]);
        }
    for (int k = 1; k < r.n; ++k) {
        const float d = r.y[k] - r.y[k - 1];
        if (d > 0.5f && (r.pitch == 0.0f || d < r.pitch))
            r.pitch = d;
    }
    if (r.pitch == 0.0f)
        r.pitch = r.lineH + 3.0f;
    for (int k = 0; k < r.n && r.loadAt < 0; ++k)
        if (r.isLoad[k])
            r.loadAt = k;
    if (r.loadAt < 0)
        r.loadAt = r.n - 1;
    return r;
}
// The title list's rows with its host rows.
inline Rows listRows(std::uint32_t layer) {
    Rows r = rowsOf(layer);
    if (r.n > 0)
        r.hosts = extras().n;
    return r;
}

inline std::uint32_t listLayerNo() {
    return W(kMenuLayer);
}
inline std::uint32_t listLayer(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::int32_t n = static_cast<std::int32_t>(listLayerNo());
    return n < 0 ? 0u : clsObj->layers.addr + static_cast<std::uint32_t>(n) * 0x44u;
}

// The menu's selected id on a layer (layer +0x38 bits 11..20).
inline int selectedId(std::uint32_t layer) {
    return static_cast<int>((W(layer + 0x38) >> ::manager::kSpriteSelectIdShift) & ::manager::kSpriteSelectIdMask);
}
inline void setSelectedId(std::uint32_t layer, int id) {
    const std::uint32_t sw = layer + 0x38u;
    *ps2ptr<std::uint32_t>(sw) =
        (W(sw) & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
        ((static_cast<std::uint32_t>(id) & ::manager::kSpriteSelectIdMask) << ::manager::kSpriteSelectIdShift);
}

// The title list is the menu's selected layer, and its selection is a row (the menu lights it).
inline bool listSelected(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t layer = listLayer(cls);
    return layer != 0 && static_cast<std::uint32_t>(clsObj->selectLayer) == listLayerNo() &&
           (W(layer + 0x38) & ::manager::kSpriteSelectModeMask) == 0;
}
// ... and takes the pad.
inline bool listLive(std::uint32_t cls) {
    return listSelected(cls) && W(kPadOn) == 1 && W(kBonusState) == 0 && W(kLoadBusy) == 0 && !titleCharacterOpen();
}

// The list's row under the menu's selection.
inline int menuRow(const Rows& r, std::uint32_t layer) {
    const int id = selectedId(layer);
    for (int k = 0; k < r.n; ++k)
        if (r.id[k] == id)
            return k;
    return 0;
}

// A choice on the Co-op list: the popups (New Game's difficulty, then the two-player popup), then the title's New Game
// or Load Game; leaving them returns to the Co-op list on that choice. Both co-op difficulties play on the game's Hard
// Mode (Co-op Hard adds coop_colossus_hp and the extra sigils), open without a clear.
inline void choose(std::uint32_t self, int choice) {
    const bool loading = choice != 0;
    aom_coopSessionBegin(loading);
    if (!aom_coopJoin(self, loading)) {
        if (titleListOpen(self, {text("title_coop_new_game"), text("title_coop_load_game")}, &choose))
            titleChar::state().choice = choice;
        else
            titleListClose(self);
        return;
    }
    if (!loading) {
        title_newfile_hard();
        return;
    }
    SpriteMenuSetDispFlag(self, titleChar::logoLayerNo(self), 1);  // the load list comes up over the title as its own
    titleListClose(self);
    title_loadfile();
}

// The Mods page has closed: the title list again, on the Mods row.
inline void pageClosed() {
    State& s = state();
    s.page = false;
    SpriteMenuSetDispFlag(s.self,
                          SpriteMenuGetLayerNoByHash(
                              s.self, ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strTitleLogo))),
                          1);
    const std::uintptr_t list = static_cast<std::uintptr_t>(static_cast<std::intptr_t>(listLayerNo()));
    SpriteMenuSetDispFlag(s.self, list, 1);
    SpriteMenuSetLayer(s.self, list);
}

// The title list's rows for the mouse, in the drawn order (the host rows under Load Game), each the band of its
// pitch across the items.
inline ::manager::menuui::MouseRowsFn& chainedRows() {
    static ::manager::menuui::MouseRowsFn f = nullptr;
    return f;
}
inline bool mouseRows(std::uint32_t obj, std::uint32_t cls, std::uint32_t layer, std::vector<mui::MouseRow>& rows,
                      int& cur) {
    const State& s = state();
    if (obj != s.self || layer != listLayer(cls) || W(kBonusState) != 0 || s.page) {
        const ::manager::menuui::MouseRowsFn next = chainedRows();
        return next != nullptr && next(obj, cls, layer, rows, cur);
    }
    const Rows r = listRows(layer);
    if (r.n == 0)
        return false;
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    for (int k = 0; k < r.slots(); ++k) {
        const float y = r.slotY(k);
        rows.push_back({ox + r.left, oy + y - r.pitch * 0.5f, ox + r.right, oy + y + r.pitch * 0.5f});
    }
    cur = s.sel >= 0 ? std::min(s.sel, r.slots() - 1) : r.slotOf(menuRow(r, layer));
    return true;
}
inline const bool kMouseRows = (chainedRows() = mui::mouseRowsOverride(), mui::mouseRowsOverride() = &mouseRows, true);

}  // namespace titleCoop

// titlemenu, once the list is up: the title menu started again, so a co-op session has ended. The Mods row is
// offered while a mod is installed (listed, whatever its state) or developer mode is on.
// Name invented: not in the binary
inline void titleCoopBegin(std::uint32_t self) {
    using namespace titleCoop;
    aom_coopSessionEnd("title");
    State& s = state();
    s.self = self;
    s.selected = false;
    s.sel = -1;
    s.animsFor = 0;
    s.page = false;
    const bool mods = !::kernel::platform::modsStatus().empty() || ::kernel::platform::modsDeveloperMode();
    if (mods != s.modsRow)
        std::fprintf(stderr, "[mods-page] title list: the Mods row is %s\n", mods ? "shown" : "not shown");
    s.modsRow = mods;
    if (s.modsRow && s.anim[1].node == 0)
        s.anim[1].node = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x20, 0x10));
}

// A slot of the title list as it is drawn (the host rows under Load Game): the row's part entry (Load Game's for a
// host row), its centre y, its art's left edge, its mouse band and its text set as the list's rows are
// (pauseRowTextStyle), all on screen. The host lists on TITLE_LAYOUT3 (ui/title_character_backend.h) set their rows
// on these slots.
// Name invented: not in the binary
inline bool titleListSlot(std::uint32_t cls, int k, TitleSlot& o) {
    using namespace titleCoop;
    const std::uint32_t layer = listLayer(cls);
    const Rows r = listRows(layer);
    if (r.n == 0 || k < 0 || k >= r.slots())
        return false;
    const int row = r.rowAt(k);
    o.entry = r.entry[row < 0 ? r.loadAt : row];
    const float y = r.slotY(k);
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    float w = 0.0f, h = 0.0f;
    mui::partSize(o.entry, w, h);
    o.rowY = oy + y;
    o.artLeft = ox + F(W(o.entry) + 0x1C) - w * 0.5f;
    o.bandLeft = ox + r.left;
    o.bandRight = ox + r.right;
    o.pitch = r.pitch;
    o.lang = pauseSaveUi::pauseRowLanguage();
    o.ink = mui::partInk(o.entry, 0xFFFFFFu);
    // The rows pauseRowTextStyle sizes the letters from (it holds six), where the menu draws them.
    pauseSaveUi::PauseItems style;
    const int first = std::clamp(r.loadAt - 2, 0, std::max(0, r.n - 6));
    style.n = std::min(r.n, 6);
    for (int j = 0; j < style.n; ++j) {
        style.id[j] = r.id[first + j];
        style.entry[j] = r.entry[first + j];
        style.y[j] = r.drawnY(first + j);
    }
    style.left = r.left;
    style.right = r.right;
    style.pitch = r.pitch;
    style.lineH = r.lineH;
    float lineH = 0.0f, ty = 0.0f, tx = 0.0f;
    o.styled = pauseSaveUi::pauseRowTextStyle(style, o.entry, y, ox, oy, o.lang, lineH, ty, tx);
    if (!o.styled) {
        lineH = r.lineH;
        ty = y;
        tx = r.left;
    }
    o.lineH = lineH;
    o.textX = ox + tx;
    o.textY = oy + ty;
    return true;
}

// The title list's slots as drawn, its host rows among them.
// Name invented: not in the binary
inline int titleListSlots(std::uint32_t cls) {
    return titleCoop::listRows(titleCoop::listLayer(cls)).slots();
}

// The Mods page is open from the title list's Mods row: the menu takes no pad.
// Name invented: not in the binary
inline bool titleExtraPageOpen() {
    const titleCoop::State& s = titleCoop::state();
    return s.page && s.self != 0 && pauseSaveUi::W(titleCoop::kBonusState) == 0;
}

// The decide of Load Game while the cursor is on a host row (spriteMenuPartDecideCb): the Co-op list or the Mods
// page opens instead of the row's own decide.
// Name invented: not in the binary
inline bool titleCoopDecide(std::uint32_t obj) {
    using namespace titleCoop;
    State& s = state();
    if (obj != s.self || !s.selected || W(kBonusState) != 0 || titleCharacterOpen() || s.page)
        return false;
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(obj)));
    const Rows r = listRows(listLayer(cls));
    const int k = r.hostAt(s.sel);
    if (k < 0)
        return false;
    if (extras().kind[k] == Extra::Coop)
        return titleListOpen(obj, {text("title_coop_new_game"), text("title_coop_load_game")}, &choose);
    SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(static_cast<std::intptr_t>(listLayerNo())), 0);
    SpriteMenuSetDispFlag(
        obj,
        SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strTitleLogo))),
        0);
    s.page = true;
    modsPageOpen(&pageClosed, true);
    return true;
}

// titlemenu, after the menu's POST each frame: the cursor over the rows and the host rows, the host rows' and Load
// Game's selection anims; or the Mods page's input.
// Name invented: not in the binary
inline void titleCoopAfterPost(std::uint32_t /*self*/, std::uint32_t cls, float dt) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    using namespace titleCoop;
    State& s = state();
    if (titleExtraPageOpen()) {
        titleWaitTime() = 30.0f;
        if (modsPageIsOpen())
            modsPageInput();
        else
            pageClosed();
        return;
    }
    const std::uint32_t layer = listLayer(cls);
    const Rows r = listRows(layer);
    if (r.n == 0)
        return;
    const Extras h = extras();
    if (listLive(cls)) {
        // Back at the list from the title's Load Game without a load: the session it started ends.
        if (::kernel::platform::coopSession())
            aom_coopSessionEnd("load left");
        const int menuAt = r.slotOf(menuRow(r, layer));
        if (s.sel < 0 || s.sel >= r.slots())
            s.sel = menuAt;
        const std::uint32_t mask = clsObj->padEvent;
        if ((mask & ::manager::kMenuPadUp) != 0)
            s.sel = (s.sel + r.slots() - 1) % r.slots();
        else if ((mask & ::manager::kMenuPadDown) != 0)
            s.sel = (s.sel + 1) % r.slots();
        else if (r.hostAt(s.sel) < 0)
            s.sel = menuAt;  // the menu moved by itself (its default item)
        const bool onHost = r.hostAt(s.sel) >= 0;
        if (diag() && onHost != s.selected)
            std::printf("[title-coop] cursor %s %s (slot %d of %d)\n", onHost ? "on" : "off",
                        onHost ? labelOf(h.kind[r.hostAt(s.sel)]) : "host rows", s.sel, r.slots());
        s.selected = onHost;
        const int row = r.rowAt(s.sel);
        setSelectedId(layer, r.id[row < 0 ? r.loadAt : row]);
    }
    const std::uint32_t load = r.entry[r.loadAt];
    if (s.animsFor != layer && W(load + 4) != 0) {
        for (int k = 0; k < h.n; ++k)
            pauseSaveUi::rowAnimCopy(s.anim[k], load);
        pauseSaveUi::rowAnimCopy(s.proxy, load);
        // The host rows start unlit: another row's fade while Load Game is the default item.
        for (int k = 0; k < r.n; ++k)
            if (k != menuRow(r, layer)) {
                for (int j = 0; j < h.n; ++j)
                    s.anim[j].fade = F(r.entry[k] + 16);
                break;
            }
        s.animsFor = layer;
    }
    // While the Co-op list is up the rows keep their lit state: the list fades out with its cursor on Co-op.
    if (s.animsFor != layer || titleCharacterOpen())
        return;
    const bool on = listSelected(cls) && W(kBonusState) == 0;
    const int at = s.selected ? r.hostAt(s.sel) : -1;
    for (int k = 0; k < h.n; ++k)
        pauseSaveUi::rowAnimStep(s.anim[k], on && at == k, dt);
    pauseSaveUi::rowAnimStep(s.proxy, on && !s.selected && r.id[r.loadAt] == selectedId(layer), dt);
}

// Before the title's sprite-menu draw: the rows down to Load Game drawn a pitch higher per host row; Load Game's
// fade its own anim's; with a host row selected, the menu's cursor hidden.
// Name invented: not in the binary
inline void titleCoopDrawBegin(std::uint32_t cls) {
    using namespace titleCoop;
    State& s = state();
    s.hiddenRec = 0;
    s.fadeEntry = 0;
    s.movedN = 0;
    s.droppedN = 0;
    const std::uint32_t layer = listLayer(cls);
    const bool shown = W(kBonusState) == 0 || menuFade::fadingOut(layer);
    if (!shown || layer == 0 || F(layer + 12) <= 0.0f)
        s.sizedFrames = 0;
    else if (s.sizedFrames < 2)
        ++s.sizedFrames;
    if (!shown)
        return;
    const Rows r = listRows(layer);
    if (r.n == 0)
        return;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask) &&
                             s.movedN < 16;
         ++i) {
        const std::uint32_t rec = W(W(layer + 4) + static_cast<std::uint32_t>(i) * 28u);
        if ((W(rec + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                            ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(rec + 24) != 0xffffffffu)
            continue;
        if (static_cast<int>(W(rec + 20)) == r.dropId) {
            if (s.droppedN < 4) {
                s.droppedRec[s.droppedN] = rec;
                s.droppedFlags[s.droppedN] = W(rec + 16);
                ++s.droppedN;
                ps2ptr<::manager::SpriteMenuPartsDef>(rec)->flags = W(rec + 16) | ::manager::kMenuPartHidden;
            }
            continue;
        }
        int row = 0;
        while (row < r.n && r.id[row] != static_cast<int>(W(rec + 20)))
            ++row;
        if (row > r.loadAt)
            continue;
        const float y = F(rec + 0x20);
        s.movedRec[s.movedN] = rec;
        s.movedY[s.movedN] = y;
        ++s.movedN;
        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = y + r.drawnY(row) - r.y[row];
    }
    if (s.animsFor == layer) {
        s.fadeEntry = r.entry[r.loadAt];
        s.fadeWas = F(s.fadeEntry + 16);
        ps2ptr<::manager::SpriteMenuPartsParam>(s.fadeEntry)->fade = s.proxy.fade;
    }
    if (s.selected && (!titleCharacterOpen() || menuFade::fadingOut(layer)))
        if (const std::uint32_t cursor = pauseSaveUi::cursorEntry(layer); cursor != 0) {
            s.hiddenRec = W(cursor);
            s.hiddenFlags = W(s.hiddenRec + 16);
            ps2ptr<::manager::SpriteMenuPartsDef>(s.hiddenRec)->flags = s.hiddenFlags | ::manager::kMenuPartHidden;
        }
}

// After the title's sprite-menu draw: the menu put back, then the host rows down to Load Game's place, in the
// list's letters, each faded by its own selection anim as the menu fades its rows, with the list's cursor on the
// selected one; or the Mods page opened from its row.
// Name invented: not in the binary
inline void titleCoopDraw(std::uint32_t cls) {
    using namespace titleCoop;
    State& s = state();
    for (int k = 0; k < s.movedN; ++k)
        ps2ptr<::manager::SpriteMenuPartsDef>(s.movedRec[k])->posY = s.movedY[k];
    const bool moved = s.movedN > 0;
    s.movedN = 0;
    for (int k = 0; k < s.droppedN; ++k)
        ps2ptr<::manager::SpriteMenuPartsDef>(s.droppedRec[k])->flags = s.droppedFlags[k];
    s.droppedN = 0;
    if (s.hiddenRec != 0)
        ps2ptr<::manager::SpriteMenuPartsDef>(s.hiddenRec)->flags = s.hiddenFlags;
    if (s.fadeEntry != 0)
        ps2ptr<::manager::SpriteMenuPartsParam>(s.fadeEntry)->fade = s.fadeWas;
    const std::uint32_t layer = listLayer(cls);
    if (titleExtraPageOpen() && modsPageIsOpen()) {
        const pauseSaveUi::PauseItems top = pauseSaveUi::pauseItems(layer, false);
        modsPageDraw(pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer)), mui::windowParts(cls),
                     mui::partInk(top.n > 0 ? top.entry[0] : 0u, 0xFFFFFFu));
        return;
    }
    if (!moved || (W(kBonusState) != 0 && !menuFade::fadingOut(layer)))
        return;
    const float listAlpha = std::clamp(F(layer + 12), 0.0f, 1.0f);
    const Rows r = listRows(layer);
    if (listAlpha <= 0.0f || r.n == 0 || s.animsFor != layer || s.sizedFrames < 2) {
        if (diag())
            std::printf("[title-coop] draw skipped alpha=%.3f rows=%d anims=%d\n", listAlpha, r.n,
                        s.animsFor == layer ? 1 : 0);
        return;
    }
    const Extras h = extras();
    const std::uint32_t cursor = pauseSaveUi::cursorEntry(layer);
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    float fade = listAlpha;
    if (((W(layer + 8) >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
        (W(layer + 0x38) & ::manager::kSpriteSelectCountMask) != 0)
        fade = listAlpha * 0.85f;  // spriteMenuDrawLayer's dim
    const mui::DrawCtx ctx = pauseSaveUi::ctxFor(layer, fade, cursor);
    const int at = s.selected ? r.hostAt(s.sel) : -1;
    for (int k = 0; k < h.n; ++k) {
        TitleSlot slot;
        if (!titleListSlot(cls, r.hostSlot(k), slot))
            return;
        const std::uint32_t ref = slot.entry;
        const float partAlpha =
            static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(ref + 0x14)))) / 128.0f;
        const float rowY = r.hostY(k);
        const float a = s.anim[k].fade * partAlpha;
        mui::drawText(text(labelOf(h.kind[k])), slot.textX, slot.textY, slot.lineH, slot.ink, mui::Align::Left, a, ctx,
                      slot.lang);
        float cpos[2] = {};
        bool cursorDrawn = false;
        if (at == k && cursor != 0 && (!titleCharacterOpen() || menuFade::fadingOut(layer))) {
            // Where the menu puts its cursor beside Load Game, Load Game's part record at the host row's y.
            const std::uint32_t rec = W(ref);
            const float was = F(rec + 0x20);
            ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = rowY;
            cursorDrawn = ::manager::spriteMenuCursorPos(cpos, layer, W(cursor)) != 0;
            ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = was;
            if (cursorDrawn)
                mui::drawPart(cursor, ox + cpos[0], oy + cpos[1], 1.0f, ctx);
        }
        if (diag())
            std::printf("[title-coop] draw %s sel=%d on=%d fade=%.3f layer=%.3f a=%.3f lineH=%.2f x=%.2f y=%.2f "
                        "styled=%d proxy=%.3f cursor=%d\n",
                        labelOf(h.kind[k]), s.sel, at == k ? 1 : 0, s.anim[k].fade, fade, a, slot.lineH, slot.textX,
                        slot.textY, slot.styled ? 1 : 0, s.proxy.fade, cursorDrawn ? 1 : 0);
    }
}

// The two-player popup over the title (link/bridges/coop_join.h). At its open the title's lists and the logo (the
// copyright note with it) fade out as Bonus Material hides the title list, leaving the scene behind. True: the title
// list was up.
// Name invented: not in the binary
inline bool titleCoopJoinHideLists(std::uint32_t self) {
    using namespace titleCoop;
    const std::int32_t list = static_cast<std::int32_t>(listLayerNo());
    if (list < 0)
        return false;
    const std::uint32_t st =
        W(listLayer(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)))) + 8) &
        ::manager::kSpriteLayerStateMask;
    SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(list), 0);
    const std::int32_t l3 = titleChar::bonusLayerNo(self);
    if (l3 >= 0)
        SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(l3), 0);
    SpriteMenuSetDispFlag(self, titleChar::logoLayerNo(self), 0);
    return st != 0 && st < 4;
}
// The title's lists and logo have faded out under the popup.
// Name invented: not in the binary
inline bool titleCoopJoinListsGone(std::uint32_t self) {
    const std::int32_t l3 = titleChar::bonusLayerNo(self);
    return titleChar::layerGone(self, titleCoop::listLayerNo()) &&
           titleChar::layerGone(self, titleChar::logoLayerNo(self)) &&
           (l3 < 0 || titleChar::layerGone(self, static_cast<std::uint32_t>(l3)));
}
// The popup was left: the logo comes back (the list it returns to shows itself).
// Name invented: not in the binary
inline void titleCoopJoinShowLogo(std::uint32_t self) {
    SpriteMenuSetDispFlag(self, titleChar::logoLayerNo(self), 1);
}

// A frame of titlemenu's loop with no pad while the join screen waits in its fiber: the menu's POST (the lists'
// fade) and its draw, as title_options keeps it drawn.
// Name invented: not in the binary
inline void titleCoopJoinFrame(std::uint32_t self) {
    using namespace titleCoop;
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    if (cls == 0)
        return;
    if (getFadeValue() == 0.0f)
        aomcc_spriteMenu_execPost(
            clsObj->postFunc, self, 0, 0, 0,
            F(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->systemDelta))));
    const std::uint32_t logo = static_cast<std::uint32_t>(
        SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strTitleLogo))));
    if (diag()) {
        const std::int32_t l3 = titleChar::bonusLayerNo(self);
        const std::uint32_t list = listLayer(cls),
                            co = l3 < 0 ? 0u : clsObj->layers.addr + static_cast<std::uint32_t>(l3) * 0x44u;
        std::printf("[title-coop] join frame fade=%.3f logo=%.3f list st=%u a=%.3f coop-list st=%u a=%.3f\n",
                    getFadeValue(), F(clsObj->layers.addr + logo * 0x44u + 0x0C),
                    list ? W(list + 8) & ::manager::kSpriteLayerStateMask : 0u, list ? F(list + 12) : 0.0f,
                    co ? W(co + 8) & ::manager::kSpriteLayerStateMask : 0u, co ? F(co + 12) : 0.0f);
    }
    renderClearTimeDigits(F(clsObj->layers.addr + logo * 0x44u + 0x0C));
    titleVersionBegin();
    menuFadeTitleDrawBegin(self, cls);
    titleCharacterDrawBegin(cls);
    titleCoopDrawBegin(cls);
    titleRecordsDrawBegin(cls);
    aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
    titleCharacterDraw(cls);
    titleCoopDraw(cls);
    titleRecordsDraw(cls);
    menuFadeTitleDrawEnd();
    titleVersionDraw(clsObj->layers.addr + listLayerNo() * 0x44u);
}

}  // namespace gamecore
