#pragma once
// Mods step 5b: the host parts of a mod fight's entry and end,
// in main.cpp's unity build. The title's Custom Colossi list (a plain host list over the
// title's own, drawn in its window and letters, shown only while a mod has registered a fight), the armed entry a
// mod reads once the game is in play, the Reminiscence route of a loaded-save entry, and the results popup drawn as
// Boss Rush's kill card is. No ported body changes: the title list rides a host hook on renderClearTimeDigits, which
// titlemenu calls once a frame before its draw.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_hook_lua_backend.h"

namespace gamecore {
inline void title_loadfile();  // ui/title_menu_items.h
namespace mod_fight {

using ::kernel::ps2mem::ps2ptr;
namespace mui = ::manager::menuui;

enum class Entry { Title = 0, Save = 1 };

struct Fight {
    std::string id, name, info;
    Entry entry = Entry::Title;
    float hp = 0, grip = 0;  // the title entry's stats; a loaded save keeps its own
};

// The title list's input: the menus' reader plus a press a host feature or a test makes through the pad driver.
struct Input {
    mui::MenuInputReader reader;
    bool reset = true;
    std::uint16_t prevBits = 0;
};
struct Edges {
    bool up = false, down = false, confirm = false, back = false, open = false;
};

struct Results {
    std::string title;
    std::vector<std::string> lines;
    float timeout = 20.0f;
    bool open = false;
    int shown = 0;  // results popups shown since boot
};

struct Ui {
    std::vector<Fight> fights;
    bool hookOn = false;
    bool open = false, tookPad = false;
    int sel = 0;
    int armed = -1;  // a chosen fight, until the mod takes it in play
    bool skipOpening = false;
    Input titleIn, resultsIn;
    Results res;
    int titleFrames = 0;
};
inline Ui& ui() {
    static Ui u;
    return u;
}

inline Edges readEdges(Input& in) {
    namespace PB = ::kernel::PadButton;
    Edges e;
    const mui::MenuInput m = in.reader.poll(in.reset);
    const std::uint16_t bits = ::kernel::hostPadPress().ticks != 0 ? ::kernel::hostPadPress().bits : 0;
    const std::uint16_t down = in.reset ? 0 : static_cast<std::uint16_t>(bits & ~in.prevBits);
    in.prevBits = bits;
    in.reset = false;
    e.up = m.up || (down & PB::UP) != 0;
    e.down = m.down || (down & PB::DOWN) != 0;
    e.confirm = m.confirm || (down & PB::CROSS) != 0;
    e.back = m.back || (down & PB::CIRCLE) != 0;
    e.open = m.tabNext || (down & PB::R1) != 0;  // Triangle on the title's list starts its demo
    return e;
}

inline std::int32_t& cellW(std::uint32_t a) {
    return *ps2ptr<std::int32_t>(a);
}

// ------------------------------------------------ the title's Custom Colossi list

inline std::string statsText(const Fight& f) {
    if (f.entry == Entry::Save)
        return "From a loaded game, with its stats";
    char buf[96];
    std::snprintf(buf, sizeof buf, "Life %.0f   Grip %.0f", f.hp, f.grip);
    return buf;
}

// The list may show only over the title's own main list at rest: the same test the Achievements popup makes.
inline bool titleListAtRest(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t no = static_cast<std::uint32_t>(cellW(cell::gamecore::titleMenuLayer));
    const std::uint32_t layer = clsObj->layers.addr + no * 0x44u;
    const std::uint32_t shown = static_cast<std::uint32_t>(cellW(layer + 8)) & ::manager::kSpriteLayerStateMask;
    return cellW(cell::gamecore::titleBonusState) == 0 && static_cast<std::uint32_t>(clsObj->selectLayer) == no &&
           shown >= 1 && shown <= 3 && ps2ptr<::manager::SpriteMenuLayer>(layer)->fade >= 0.99f &&
           cellW(cell::gamecore::titleDemoFinishFlag) == 0 && cellW(cell::gamecore::titleLoadBusy) == 0 &&
           cellW(cell::gamecore::titleLoadFileDoneFlag) == 0 && getFadeValue() == 0.0f && !titleCharacterOpen() &&
           !titleBossRushResultOpen();
}

// The title's own list gets the pad back once the press that closed this one is released: a cross still held
// would otherwise reach whichever title item its cursor is on.
inline void closeList(Ui& u) {
    u.open = false;
}
inline void returnPad(Ui& u) {
    namespace PB = ::kernel::PadButton;
    if (!u.open && u.tookPad && (::manager::padManagerData()->state.held & (PB::CROSS | PB::CIRCLE)) == 0) {
        cellW(cell::gamecore::titlePadOn) = 1;
        u.tookPad = false;
    }
}

inline void chooseFight(Ui& u, int i) {
    closeList(u);
    u.armed = i;
    const Fight& f = u.fights[static_cast<std::size_t>(i)];
    std::fprintf(stderr, "[mod-fight] title list: %s chosen (%s entry)\n", f.id.c_str(),
                 f.entry == Entry::Title ? "title" : "loaded-save");
    if (f.entry == Entry::Title) {
        // A New Game with no opening: the mod moves the player to its fight once in play.
        u.skipOpening = true;
        title_newfile();
    } else {
        // The title's own Load Game, as its list item and the co-op join start it; the mod takes over once in play.
        title_loadfile();
    }
}

inline void drawTitleList(Ui& u, std::uint32_t cls, std::uint32_t layer) {
    mui::DrawCtx ctx = pauseSaveUi::ctxFor(layer, 1.0f, pauseSaveUi::cursorEntry(layer));
    ctx.window = mui::windowParts(cls);
    const std::uint32_t ink = 0xFFFFFFu;
    if (!u.open) {
        mui::DrawCtx c = pauseSaveUi::ctxFor(layer, 1.0f, 0);
        std::string hint = "R1: Custom Colossi";
        if (u.armed >= 0 && u.fights[static_cast<std::size_t>(u.armed)].entry == Entry::Save)
            hint = "Load a game to fight " + u.fights[static_cast<std::size_t>(u.armed)].name;
        mui::drawText(hint, 0.0f, 206.0f, ::manager::textRoleLine(::manager::TextRole::Small), ink, mui::Align::Centre,
                      0.8f, c);
        return;
    }
    std::vector<mui::PopupRow> rows;
    for (const Fight& f : u.fights) {
        mui::PopupRow r;
        r.text = f.name + "  -  " + statsText(f);
        rows.push_back(r);
    }
    mui::drawPopup("Custom Colossi", rows, u.sel, ink, ctx);
}

// renderClearTimeDigits(alpha): once a title frame, inside titlemenu's loop after its input and before its draw.
inline bool hookTitleFrame(::kernel::platform::modhook::Frame&) {
    Ui& u = ui();
    if (u.fights.empty())
        return false;
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
    if (cls == 0)
        return false;
    ++u.titleFrames;
    returnPad(u);
    const bool rest = titleListAtRest(cls) || u.open;
    if (!rest) {
        u.titleIn.reset = true;
        return false;
    }
    ::manager::SpriteMenuClass* const clsObj = ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t layer =
        clsObj->layers.addr + static_cast<std::uint32_t>(cellW(cell::gamecore::titleMenuLayer)) * 0x44u;
    const Edges e = readEdges(u.titleIn);
    // The title's attract wait does not run down while this list is open or has just armed a fight, as the Bonus
    // menu and the Records page hold it: the title's own list never saw these presses.
    if (u.open || e.open)
        titleWaitTime() = 30.0f;
    if (u.open && (u.titleIn.prevBits != 0 || e.confirm || e.back || e.up || e.down))
        std::fprintf(stderr, "[mod-fight] title list input: bits 0x%04x confirm %d back %d up %d down %d\n",
                     u.titleIn.prevBits, e.confirm, e.back, e.up, e.down);
    if (!u.open) {
        if (e.open && cellW(cell::gamecore::titlePadOn) == 1) {
            u.open = true;
            u.sel = std::clamp(u.sel, 0, static_cast<int>(u.fights.size()) - 1);
            cellW(cell::gamecore::titlePadOn) = 0;  // the title's list takes no pad while this one is open
            u.tookPad = true;
            mui::playSound("SeList_decide");
            std::fprintf(stderr, "[mod-fight] title list open, %d fights\n", static_cast<int>(u.fights.size()));
        }
    } else if (e.back) {
        closeList(u);
        mui::playSound("SeList_cancel");
    } else if (e.up || e.down) {
        const int n = static_cast<int>(u.fights.size());
        u.sel = (u.sel + (e.down ? 1 : n - 1)) % n;
        mui::playSound("SeList_cursor");
    } else if (e.confirm) {
        mui::playSound("SeList_decide");
        titleWaitTime() = 30.0f;
        chooseFight(u, u.sel);
        return false;
    }
    drawTitleList(u, cls, layer);
    return false;
}

// st_opflow's New Game asks aom_bossRushSkipOpening; a title-list fight answers yes once.
inline bool skipOpeningOnce() {
    Ui& u = ui();
    const bool skip = u.skipOpening;
    u.skipOpening = false;
    return skip;
}

inline void registerFight(const Fight& f) {
    Ui& u = ui();
    for (Fight& g : u.fights)
        if (g.id == f.id) {
            g = f;
            return;
        }
    u.fights.push_back(f);
    aom_hostSkipOpeningFn() = &skipOpeningOnce;
    if (!u.hookOn)
        u.hookOn = ::kernel::platform::modHooksSetHost("renderClearTimeDigits", &hookTitleFrame);
}

// ------------------------------------------------ the results popup, in play

constexpr float kResultsMinShow = 1.0f;

inline void drawResults(const Results& r, float t, float closeAt) {
    const records::PopMotion m = records::popMotion(t, closeAt);
    if (m.alpha <= 0.0f)
        return;
    const mui::DrawCtx ctx = bossRush::overlayCtx(m.alpha);
    std::vector<mui::PopupRow> rows;
    for (const std::string& line : r.lines) {
        mui::PopupRow row;
        row.text = line;
        rows.push_back(row);
    }
    mui::drawPopup(r.title, rows, -1, 0xFFFFFFu, ctx);
}

// On a host script fiber: drawn each frame until a confirm after kResultsMinShow, or the timeout.
inline void resultsEntry(void*) {
    Ui& u = ui();
    Results& r = u.res;
    u.resultsIn.reset = true;
    float t = 0.0f, closeAt = -1.0f;
    for (;;) {
        // In play the pad is the game's: its pad manager's presses of port 0 this frame, as st_gameflow's pause reads
        // them, plus the host menus' keys and controller.
        namespace PB = ::kernel::PadButton;
        const mui::MenuInput m = u.resultsIn.reader.poll(u.resultsIn.reset);
        const std::uint32_t pressed = u.resultsIn.reset ? 0u : ::manager::padManagerData()->state.pressed;
        u.resultsIn.reset = false;
        const bool confirm = m.confirm || m.back || (pressed & (PB::CROSS | PB::CIRCLE)) != 0;
        if (closeAt < 0.0f && (t >= r.timeout || (t >= kResultsMinShow && confirm))) {
            closeAt = t;
            if (t < r.timeout)
                mui::playSound("SeList_decide");
            std::fprintf(stderr, "[mod-fight] results close at %.2f s (%s)\n", t, t >= r.timeout ? "timed" : "pressed");
        }
        if (closeAt >= 0.0f && t - closeAt >= records::kPopOut)
            break;
        drawResults(r, t, closeAt);
        bossRush::wholeScreen();
        scrRun();
        t += records::frameStep();
    }
    r.open = false;
}

inline bool openResults(const std::string& title, const std::vector<std::string>& lines, float timeout,
                        std::string& err) {
    Ui& u = ui();
    if (u.res.open) {
        err = "the results are already open";
        return false;
    }
    u.res.title = title;
    u.res.lines = lines;
    u.res.timeout = timeout > 0.0f ? timeout : 20.0f;
    u.res.open = true;
    ++u.res.shown;
    std::fprintf(stderr, "[mod-fight] results: %s", title.c_str());
    for (const std::string& l : lines)
        std::fprintf(stderr, " | %s", l.c_str());
    std::fprintf(stderr, "\n");
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&resultsEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x10000, 0, 8, nullptr);
    return true;
}

// ------------------------------------------------ the Reminiscence route of a loaded-save entry

// What Time Attack's Reminiscence does before its jump, with the save's max HP and grip kept: the player's
// checkpoint stored, then held while the mode is on; the story's boss state set aside until the end restores it.
inline void reminiscenceBegin() {
    const float mh = getPlayerMaxHp(), mg = getPlayerMaxGrip();
    gStatCheckPointSave();
    ::gstatTimeAttackMode() = 1;
    ::gstatKaisouMode() = 1;
    gStatInitNotOmakeInit();
    setPlayerMaxHp(mh);
    setPlayerMaxGrip(mg);
    std::fprintf(stderr, "[mod-fight] reminiscence begun: max hp %.1f grip %.1f\n", mh, mg);
}

}  // namespace mod_fight
}  // namespace gamecore
