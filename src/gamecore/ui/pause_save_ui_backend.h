#pragma once
// Pause and save screens (PC upgrade, setting options_ui):
// the flat centred legend on the gameplay pause list and the load and save
// lists, Load in the gameplay pause list, and Delete on the load and save lists. Built on the host menu
// widgets (manager/sprite/menu_widgets_backend.h).
//
// Load from the pause menu runs the game's own routes: the load screen (SPRITE_LOAD) picks the file;
// Yes leaves the game as Quit Game does (GAME_CANCEL, st_gameflow's state 3); st_opflow, before its
// title, then starts the title's Load Game (title_loadfile) and the load screen takes the chosen page,
// card port and file without input. The title's own load path does the rest (GAME_LOADSTART).
//
// Delete is the card manager's own mcDeleteGameData, run as card-I/O command 7 of mcCardIoScript;
// the list then re-reads the card as a page switch does. It is offered with and without pc_save_ui
// (the card is the host folder either way).
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/memory/heap_link.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/platform/coop_hint_backend.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/sprite_menu_mouse_backend.h"
#include "../../manager/sprite/title_polish_backend.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "../../kernel/memory/malloc_alloc_struct.h"
#include "../boot/gc_global_var_struct.h"
#include "memory_card_work_struct.h"
#include "../stage/stage_data_struct.h"
#include "options_ui_strings.h"
#include "save_character_backend.h"
#include "save_mods_popup_backend.h"
#include "save_pages_backend.h"

int getGameClearCnt();
namespace gamecore {
inline std::vector<std::string> aom_coopShrineChoices(int player);    // link/bridges/coop_shrine.h
inline std::string aom_coopShrineCurrent(int player);                 // link/bridges/coop_shrine.h
inline void aom_coopShrinePick(int player, const std::string& name);  // link/bridges/coop_shrine.h
}  // namespace gamecore
extern "C" {
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash);
}

namespace manager {
inline float spriteMenuEvalKeyTrack(std::uint32_t node, std::uint32_t keys,
                                    int32_t count);  // sprite/sprite_menu_retail_engine.h
}  // namespace manager

namespace gamecore {

inline bool optionsUiEnabled();  // ui/options_ui_backend.h
inline int GetNumOmakeItem();    // omake/omake_menu.h
inline void title_loadfile();    // ui/title_menu_items.h
inline void scrRun();            // script/scr_condition.h
inline void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5,
                                    void* p6);          // boot/boot_scripts.h
void sheetMgrLoadSegmentIndex(int, int, int*);          // link/bridges/gamecore_forwarders.h
void sheetMgrUnloadSegmentIndex(int, int, int*);        // link/bridges/gamecore_forwarders.h
inline std::uint32_t* gcGetStageData(int stageNumber);  // stage/stage_manager.h
inline void recordsPauseFrame();                        // ui/colossus_records_backend.h
inline void statsPauseFrame();                          // ui/stats_ui_backend.h
inline void achievementsPauseFrame();                   // ui/achievements_ui_backend.h
inline void skinsWindowPauseFrame();                    // ui/skins_window_backend.h
inline void photoAlbumPauseFrame();                     // ui/colossus_records_backend.h
inline bool recordsPauseOpen();                         // ui/colossus_records_backend.h
inline bool statsPauseOpen();                           // ui/stats_ui_backend.h
inline bool achievementsPauseOpen();                    // ui/achievements_ui_backend.h
inline bool skinsWindowOffered();
inline bool skinsWindowIsOpen();
inline void itemMenuAfterPost(std::uint32_t obj, std::uint32_t cls, std::uint32_t state);  // ui/item_menu_backend.h
inline void itemMenuPauseDraw();
inline bool itemMenuPauseOpen();  // ui/item_menu_backend.h
inline bool pauseItemRowOffered();

// The pause Load window's gap right of the pause list (29 px at 1280x960), as height: 29 / (960 / 448).
constexpr float kBelowPauseList = 13.5f;
// The top of the pages opened over the pause list (Items, Load, Skins): the pause list window's top plus
// kBelowPauseList, set each pause draw.
// Name invented: not in the binary
inline float& pausePageTop() {
    static float top = -205.0f;
    return top;
}

namespace records {
// The fade every game popup has, which the Records page and Boss Rush's results share (user decision): the sprite-menu
// layer's type-0 linear alpha fade (spriteMenuLayerFadeStep), in seconds of the menus' frame step (gcGlobalVar+0x170).
constexpr float kPopIn = 0.2f, kPopOut = 0.2f;
}  // namespace records

// The strings this upgrade adds: rows of the Options strings table (options_ui_strings.h), drawn in the
// menu text language as the Options menu's are.
namespace pauseSaveText {
constexpr const char* kLoad = "Load Game";

// The row's text in `lang`, English when that cell is empty; the key when there is no row.
inline std::string text(const char* key, const std::string& lang) {
    static const char* const kLangs[6] = {"en", "fr", "de", "it", "es", "ja"};
    int col = 0;
    for (int i = 0; i < 6; ++i)
        if (lang == kLangs[i])
            col = i;
    for (const optionsUi::StringRow& r : optionsUi::kStringRows)
        if (std::strcmp(r.key, key) == 0)
            return (r.text[col] && *r.text[col]) ? r.text[col] : r.text[0];
    return key;
}
// ... in the menu text language.
inline std::string text(const char* key) {
    return text(key, ::manager::menuui::menuTextLanguage());
}
}  // namespace pauseSaveText

// A character's name in the menu text language (its title_char_name_ row), the folder's name where it has none.
// Name invented: not in the binary
inline std::string characterName(const std::string& name) {
    const std::string key = "title_char_name_" + name;
    const std::string shown = pauseSaveText::text(key.c_str());
    return shown == key ? name : shown;
}

namespace pauseSaveUi {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using MenuLayerRec = ::manager::SpriteMenuLayer;
using MenuPartParam = ::manager::SpriteMenuPartsParam;
using MenuPartDef = ::manager::SpriteMenuPartsDef;

inline std::uint32_t W(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline float F(std::uint32_t a) {
    return *ps2ptr<float>(a);
}

using mui::kLegendY;

// padManagerData bit numbers of the menu's Back and of the other face button (4 Triangle, 5 Circle):
// back_button, which menuBackButtonApply writes into the menu control button context.
inline int backBit() {
    return ::kernel::platform::backIsCircle() ? 5 : 4;
}
inline int otherBit() {
    return backBit() == 4 ? 5 : 4;
}

// The face button's picture on the last-used device: the pad's, or the menus' key for it (Back's, else the
// other face button's).
inline std::string faceToken(int bit) {
    if (mui::padShown())
        return bit == 4 ? "TRIANGLE" : "CIRCLE";
    return mui::inputToken(bit == backBit() ? ::kernel::platform::menuBackKey() : ::kernel::platform::menuOtherKey());
}
inline mui::LegendItem confirmItem() {
    return {mui::LegendAction::Confirm, pauseSaveText::text("legend_confirm"), {}};
}
inline mui::LegendItem backItem() {
    return {mui::LegendAction::Back, pauseSaveText::text("legend_back"), {}};
}

// This frame's edge of the other face button in the menu pad word (padManagerData +8, the word
// spriteMenuPost tests its decide and cancel bits in).
inline bool otherPressed() {
    const std::uint32_t trig = ::manager::padManagerData()->state.pressed;
    return ((trig >> otherBit()) & 1u) != 0;
}

// ... of Square: Change Character on the save list, Mods on the load lists.
inline bool squarePressed() {
    return ((::manager::padManagerData()->state.pressed >> 7) & 1u) != 0;
}
inline mui::LegendItem squareItem(const char* label) {
    return {mui::LegendAction::Custom,
            pauseSaveText::text(label),
            {mui::padShown() ? std::string("SQUARE")
                             : mui::inputToken(::kernel::platform::keyForPadButton(::kernel::PadButton::SQUARE))}};
}

// The layer record of a menu's layer named by the PS2 string at str; 0 when the menu has none.
inline std::uint32_t layerRec(std::uint32_t obj, std::uint32_t cls, std::uint32_t str) {
    return savePageLayer(obj, cls, str);
}

// The 28-byte entry of a layer's cursor part (flags 4, not hidden); 0 when it has none.
inline std::uint32_t cursorEntry(std::uint32_t layer) {
    if (layer == 0)
        return 0;
    for (std::int32_t i = 0;
         i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
                                       ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t e = ps2ptr<MenuLayerRec>(layer)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        if ((ps2ptr<MenuPartDef>(W(e))->flags & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) ==
            ::manager::kMenuPartCursor)
            return e;
    }
    return 0;
}

inline mui::DrawCtx ctxFor(std::uint32_t layer, float alpha, std::uint32_t cursor) {
    mui::DrawCtx c;
    c.dl = layer != 0 ? (ps2ptr<MenuLayerRec>(layer)->state >> ::manager::kSpriteLayerPriorityShift) &
                            ::manager::kSpriteLayerPriorityMask
                      : 4u;
    c.alpha = alpha;
    const std::uint32_t dl = c.dl;
    c.cursor = [cursor, dl, alpha](float x, float y, float a, bool flip, float scale) {
        mui::DrawCtx k;
        k.dl = dl;
        k.alpha = alpha;
        mui::drawPart(cursor, x, y, a, k, flip ? -scale : scale, scale);
    };
    c.valueArrow = mui::valueTriangleFor(cursor, dl, alpha);
    return c;
}

// The menu's selected layer when it is another than `list` and shown (a question or alert over the list):
// the extent of its shown parts.
inline bool popupExtent(std::uint32_t cls, std::uint32_t list, mui::MouseRow& box) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    if (static_cast<std::uint32_t>(clsObj->selectLayer) == 0xffffffffu)
        return false;
    const std::uint32_t ly = clsObj->layers.addr + static_cast<std::uint32_t>(clsObj->selectLayer) * 68u;
    if (ly == list || (ps2ptr<MenuLayerRec>(ly)->state & ::manager::kSpriteLayerStateMask) == 0)
        return false;
    float fitted[4];
    if (mui::alertExtent(cls, ly, fitted)) {
        box = {fitted[0], fitted[1], fitted[2], fitted[3]};
        return true;
    }
    const float ox = ps2ptr<MenuLayerRec>(ly)->posX, oy = ps2ptr<MenuLayerRec>(ly)->posY + savePageLayerYOff(ly);
    bool any = false;
    for (std::int32_t i = 0;
         i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(ly)->state >> ::manager::kSpriteLayerPartCountShift) &
                                       ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t e = ps2ptr<MenuLayerRec>(ly)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t r = W(e);
        float w = 0.0f, h = 0.0f;
        mui::partSize(e, w, h);
        if ((ps2ptr<MenuPartDef>(r)->flags & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) != 0 ||
            w <= 0.0f || h <= 0.0f)
            continue;
        const mui::MouseRow p{
            ox + ps2ptr<MenuPartDef>(r)->posX - w * 0.5f, oy + ps2ptr<MenuPartDef>(r)->posY - h * 0.5f,
            ox + ps2ptr<MenuPartDef>(r)->posX + w * 0.5f, oy + ps2ptr<MenuPartDef>(r)->posY + h * 0.5f};
        box = any ? mui::MouseRow{std::min(box.x0, p.x0), std::min(box.y0, p.y0), std::max(box.x1, p.x1),
                                  std::max(box.y1, p.y1)}
                  : p;
        any = true;
    }
    return any;
}

// ---- the load and save lists: popup, Delete, legend ----

constexpr int kActDelete = 1, kActPauseLoad = 2, kActCharacterP1 = 3, kActLoad = 4;

struct ListUi {
    mui::MenuInputReader reader;
    mui::MenuInput in;
    mui::YesNoPopup popup;
    mui::ChoicePopup choose;  // co-op: Change Character
    saveMods::Popup mods;     // the load lists: a save's mods, and the question when some are missing
    std::vector<std::string> chooseNames;
    std::string p1Pick;
    int action = 0, file = -1;
    int answer = 0;    // 1 Yes, 2 No: taken by the list's state
    int cooldown = 0;  // frames the menu's own pad stays off after an answer
    bool deleting = false;
};
inline ListUi& listUi() {
    static ListUi u;
    return u;
}

// The menu pad word's edges (padManagerData +8) as host menu input: a menu player 2's pad drives reads pad 2,
// which the host reader (the first controller, the keyboard) does not.
inline mui::MenuInput padWordInput() {
    const std::uint32_t t = ::manager::padManagerData()->state.pressed;
    auto on = [t](int bit) { return ((t >> bit) & 1u) != 0; };
    mui::MenuInput in;
    in.up = on(12);
    in.right = on(13);
    in.down = on(14);
    in.left = on(15);
    in.confirm = on(6);
    in.back = on(backBit());
    in.restore = on(otherBit());
    in.start = on(11);
    return in;
}

// The player the save menu's pray belongs to (co-op), else -1.
inline int coopSaver() {
    return ::kernel::platform::coop::playerObject(1) != 0 ? ::kernel::platform::coop::hints().saver : -1;
}

// A character's row: "Play as <name>", the name from its title_char_name_ row, else the folder's name.
inline std::string characterRow(const std::string& name) {
    std::string s = pauseSaveText::text("title_char_play_as");
    const std::size_t at = s.find("{name}");
    if (at != std::string::npos)
        s.replace(at, 6, characterName(name));
    return s;
}

inline std::string fillN(std::string s, int n) {
    const std::size_t at = s.find("{n}");
    if (at != std::string::npos)
        s.replace(at, 3, std::to_string(n));
    return s;
}

}  // namespace pauseSaveUi

// When the load or save screen opens.
// Name invented: not in the binary
inline void saveScreenOpen() {
    auto& u = pauseSaveUi::listUi();
    u.in = u.reader.poll(true);
    u.answer = 0;
    u.cooldown = 0;
    u.deleting = false;
    u.action = 0;
    u.file = -1;
    u.popup = ::manager::menuui::YesNoPopup();
    u.choose = ::manager::menuui::ChoicePopup();
    u.mods = saveMods::Popup();
    u.p1Pick.clear();
}

// Once per frame at the top of the load or save screen's loop: reads the host menu input and steps the
// popup. True while the menu's own pad must stay off (the popup is open, or has just been answered).
// Name invented: not in the binary
inline bool saveScreenFrame() {
    auto& u = pauseSaveUi::listUi();
    u.in = u.reader.poll(false);
    if (::kernel::platform::coop::padBlockPlayer() > 0)
        u.in = pauseSaveUi::padWordInput();
    if (u.choose.isOpen()) {
        u.choose.update(u.in);
        if (!u.choose.isOpen() && !u.popup.isOpen())
            u.cooldown = 2;
        return true;
    }
    if (u.mods.isOpen()) {
        u.mods.update(u.in);
        if (!u.mods.isOpen())
            u.cooldown = 2;
        return true;
    }
    if (u.popup.isOpen()) {
        u.popup.update(u.in);
        if (!u.popup.isOpen())
            u.cooldown = 2;
        return true;
    }
    if (u.cooldown > 0) {
        --u.cooldown;
        return true;
    }
    return false;
}

// Name invented: not in the binary
inline bool saveListPopupBusy() {
    const auto& u = pauseSaveUi::listUi();
    return u.popup.isOpen() || u.choose.isOpen() || u.mods.isOpen() || u.cooldown > 0;
}

// Change Character on the save list (co-op, a save menu a pray opened, more than one choice): Square.
// Name invented: not in the binary
inline bool saveListCharacterOffered() {
    const int saver = pauseSaveUi::coopSaver();
    return saver >= 0 && aom_coopShrineChoices(saver).size() > 1;
}

// Name invented: not in the binary
inline bool saveListCharacterPressed() {
    return pauseSaveUi::squarePressed() && saveListCharacterOffered();
}

// The saver's character list. Player 2's pick applies when the menu closes; player 1's, after a Yes to the
// save-and-load question, through the save the menu then makes.
// Name invented: not in the binary
inline void saveListAskCharacter() {
    using namespace pauseSaveUi;
    auto& u = listUi();
    const int saver = coopSaver();
    if (saver < 0)
        return;
    u.reader.poll(true);
    u.chooseNames = aom_coopShrineChoices(saver);
    std::vector<std::string> rows;
    int sel = 0;
    const std::string current = aom_coopShrineCurrent(saver);
    for (std::size_t k = 0; k < u.chooseNames.size(); ++k) {
        rows.push_back(characterRow(u.chooseNames[k]));
        if (u.chooseNames[k] == current)
            sel = static_cast<int>(k);
    }
    u.choose.open(fillN(pauseSaveText::text("coop_char_choose"), saver + 1), std::move(rows), sel, [saver](int k) {
        auto& v = listUi();
        if (k < 0 || static_cast<std::size_t>(k) >= v.chooseNames.size())
            return;
        const std::string name = v.chooseNames[static_cast<std::size_t>(k)];
        if (saver == 1 || name == aom_coopShrineCurrent(0)) {
            aom_coopShrinePick(saver, name);
            return;
        }
        v.p1Pick = name;
        v.action = kActCharacterP1;
        v.answer = 0;
        v.popup.open(pauseSaveText::text("coop_char_p1_reload"), pauseSaveText::text("popup_yes"),
                     pauseSaveText::text("popup_no"), [](bool yes) {
                         auto& w = listUi();
                         if (yes)
                             aom_coopShrinePick(0, w.p1Pick);
                         w.action = 0;
                     });
    });
}

// Load decided on `file`, outside a co-op session: true when its character is not available, and an alert naming it
// is then over the list; the save is untouched and no load starts.
// Name invented: not in the binary
inline bool saveListCharacterMissing(std::int32_t file) {
    if (::kernel::platform::coopSession())
        return false;
    const std::string name = saveCharacterOf(file);
    const std::vector<std::string> available = characterChoices();
    if (std::find(available.begin(), available.end(), name) != available.end())
        return false;
    auto& u = pauseSaveUi::listUi();
    u.reader.poll(true);
    std::string message = pauseSaveText::text("save_char_missing");
    const std::size_t at = message.find("{name}");
    if (at != std::string::npos)
        message.replace(at, 6, characterName(name));
    SDL_Log("[save-character] load of file %d refused: %s is not available", static_cast<int>(file), name.c_str());
    ::manager::menuui::playSound("SeList_cancel2");
    u.choose.open(std::move(message), {pauseSaveText::text("popup_ok")}, 0, [](int) {});
    return true;
}

// Opens the Yes / No popup for an action on a file of the list.
// Name invented: not in the binary
inline void saveListAsk(int action, int file, std::string message) {
    auto& u = pauseSaveUi::listUi();
    u.reader.poll(true);
    u.action = action;
    u.file = file;
    u.answer = 0;
    u.popup.open(std::move(message), pauseSaveText::text("popup_yes"), pauseSaveText::text("popup_no"),
                 [](bool yes) { pauseSaveUi::listUi().answer = yes ? 1 : 2; });
}

// The action answered Yes, once (0 for none), with its file.
// Name invented: not in the binary
inline int saveListTakeYes(std::int32_t& file) {
    auto& u = pauseSaveUi::listUi();
    const int a = u.answer == 1 ? u.action : 0;
    if (u.answer != 0) {
        file = u.file;
        u.answer = 0;
        u.action = 0;
    }
    return a;
}

// Delete pressed on a list this frame (options_ui).
// Name invented: not in the binary
inline bool saveListDeletePressed() {
    return optionsUiEnabled() && pauseSaveUi::otherPressed();
}

// What a save's row names at its right: its character, while the list names them.
// Name invented: not in the binary
inline std::string saveListRowName(int file) {
    const SaveCharacterList& l = saveCharacterList();
    if (!l.names || file < 0 || file >= saveCharacter::kSlots || l.name[file].empty())
        return {};
    return characterName(l.name[file]);
}
// ... and after it, the mark of a save some of whose mods are not on.
// Name invented: not in the binary
inline std::string saveListRowMark(int file) {
    return file >= 0 && file < saveCharacter::kSlots && saveCharacterList().mods[file] == 2
               ? pauseSaveText::text("save_mods_missing")
               : std::string();
}

// Name invented: not in the binary
inline bool saveListRowLabeled(int file) {
    return !saveListRowName(file).empty() || !saveListRowMark(file).empty();
}

// What a question's file row gains for file `file`: what the list's row has after its own parts.
// Name invented: not in the binary
inline std::string saveFileRowCharacter(std::int32_t file, bool mark = true) {
    std::string out;
    for (const std::string& s : {saveListRowName(file), mark ? saveListRowMark(file) : std::string()})
        if (!s.empty())
            out += ::manager::menuui::alertredraw::kFileRowGap + s;
    return out;
}

// The file's row as a question names it: false when the menus' language has no text for it.
// Name invented: not in the binary
inline bool saveQuestionRow(std::uint32_t work, std::int32_t file, bool mark, std::string& row) {
    const ::manager::TextPack* const pack = ::manager::textPack(::manager::menuui::menuTextLanguage());
    if (pack == nullptr || !::manager::menuui::alertredraw::fileRowOfRecord(
                               *pack, work + 0x110u + static_cast<std::uint32_t>(file) * 0x98u, row))
        return false;
    row += saveFileRowCharacter(file, mark);
    return true;
}

// Mods on the load lists: Square, on a save that records some.
// Name invented: not in the binary
inline bool saveListModsOffered(std::int32_t file) {
    return optionsUiEnabled() && file >= 0 && file < saveCharacter::kSlots && saveCharacterList().mods[file] != 0;
}

namespace pauseSaveUi {
// The save's mods as the popup's rows; missingOnly: those that are not on.
inline std::vector<saveMods::Popup::Shown> modRows(std::int32_t file, bool missingOnly) {
    std::vector<saveMods::Popup::Shown> out;
    for (const saveMods::Row& r : saveCharacter::modRows(file)) {
        if (missingOnly && r.state == saveMods::State::On)
            continue;
        std::string version = pauseSaveText::text("mods_version");
        if (const std::size_t at = version.find("{v}"); at != std::string::npos)
            version.replace(at, 3, r.version);
        const char* const state = r.state == saveMods::State::On             ? "save_mods_on"
                                  : r.state == saveMods::State::TurnedOff    ? "save_mods_off"
                                  : r.state == saveMods::State::NotInstalled ? "save_mods_not_installed"
                                                                             : "save_mods_other_version";
        out.push_back({saveMods::drawable(r.name), r.id, saveMods::drawable(version), pauseSaveText::text(state),
                       r.state != saveMods::State::On});
    }
    return out;
}
}  // namespace pauseSaveUi

// Name invented: not in the binary
inline void saveListShowMods(std::int32_t file) {
    auto& u = pauseSaveUi::listUi();
    auto rows = pauseSaveUi::modRows(file, false);
    if (rows.empty())
        return;
    u.reader.poll(true);
    ::manager::menuui::playSound("SeList_decide");
    SDL_Log("[save-mods] list: the mods of file %d shown (%zu)", static_cast<int>(file) + 1, rows.size());
    u.mods.open(pauseSaveText::text("save_mods_title"), std::move(rows), {pauseSaveText::text("popup_ok")}, 0,
                [](int) {});
}

// Load decided on `file` with some of its mods not on: true, and one question, which names them, stands in for the
// list's own (from the pause it keeps the warning about unsaved progress). Its Yes is `action`.
// Name invented: not in the binary
inline bool saveListAskMissingMods(std::uint32_t work, std::int32_t file, int action) {
    if (!optionsUiEnabled())
        return false;
    auto rows = pauseSaveUi::modRows(file, true);
    if (rows.empty())
        return false;
    std::string message = pauseSaveText::text("save_mods_missing_q"), row;
    if (action == pauseSaveUi::kActPauseLoad)
        message += "\n" + pauseSaveText::text("save_mods_unsaved");
    if (saveQuestionRow(work, file, false, row))
        message += "\n" + row;
    auto& u = pauseSaveUi::listUi();
    u.reader.poll(true);
    u.action = action;
    u.file = file;
    u.answer = 0;
    SDL_Log("[save-mods] load of file %d asks: %zu mod(s) missing", static_cast<int>(file) + 1, rows.size());
    ::manager::menuui::playSound("SeList_decide");
    u.mods.open(std::move(message), std::move(rows),
                {pauseSaveText::text("save_mods_load_without"), pauseSaveText::text("mods_cancel")}, 1, [](int k) {
                    SDL_Log("[save-mods] answered: %s", k == 0 ? "load without them" : "cancel");
                    pauseSaveUi::listUi().answer = k == 0 ? 1 : 2;
                });
    return true;
}

// The question names the file by its row, as the load question does; else by its number.
// Name invented: not in the binary
inline std::string saveDeleteQuestion(std::uint32_t work, std::int32_t file) {
    if (std::string row; saveQuestionRow(work, file, true, row))
        return pauseSaveText::text("save_delete_entry_q") + "\n" + row;
    std::string s = pauseSaveText::text("save_delete_q");
    const std::size_t at = s.find("{N}");
    if (at != std::string::npos)
        s.replace(at, 3, std::to_string(file + 1));
    return s;
}

// Starts card-I/O command 7 on file `file` of the selected port.
// Name invented: not in the binary
inline void saveDeleteStart(MemoryCardWork* w, std::int32_t file) {
    pauseSaveUi::listUi().deleting = true;
    w->selectedFile = file;
    w->ioCommand = 7;
    w->cardChanged = 0;
    w->commandDone = 0;
}

// While a delete runs: true. Once its card command is done the list re-reads the card as a page switch
// does, so the list state's savePageReading branch refills it.
// Name invented: not in the binary
inline bool saveDeleteStep(MemoryCardWork* w) {
    auto& u = pauseSaveUi::listUi();
    if (!u.deleting)
        return false;
    if (w->commandDone == 0)
        return true;
    u.deleting = false;
    saveCharacterClear(w->selectedFile);
    savePageReading() = true;
    w->cardChanged = 0;
    w->ioCommand = 3;
    w->commandDone = 0;
    return true;
}

// The record of the menu's selected layer, shown; 0 when it has none.
// Name invented: not in the binary
inline std::uint32_t selectedShownLayer(std::uint32_t cls) {
    using namespace pauseSaveUi;
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    if (static_cast<std::uint32_t>(clsObj->selectLayer) == 0xffffffffu)
        return 0;
    const std::uint32_t ly = clsObj->layers.addr + static_cast<std::uint32_t>(clsObj->selectLayer) * 68u;
    return (ps2ptr<MenuLayerRec>(ly)->state & ::manager::kSpriteLayerStateMask) != 0 ? ly : 0u;
}

// What the selected layer answers, from each layer's pad handling: bit 0 Confirm, bit 1 Back. 0: it takes no input, or
// its screen draws its own legend (the pause menu's layers: pauseListDraw).
// Name invented: not in the binary
inline int menuLegendButtons(std::uint32_t cls, std::uint32_t ly, bool redrawn) {
    using namespace pauseSaveUi;
    constexpr int kConfirm = 1, kBoth = 3;
    const std::uint32_t name = ps2ptr<::manager::SpriteMenuLayerDef>(W(ly))->hash;
    if (!redrawn) {
        const auto named = [name](std::uint32_t str) {
            return static_cast<std::uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(str))) == name;
        };
        return named(cell::gamecore::strGameOver) || named(cell::gamecore::strTimeAttackOverMenu) ||
                       named(cell::gamecore::strReplayOver)
                   ? kConfirm
                   : 0;
    }
    const ::manager::TextPack* const pack = ::manager::textPack(mui::menuTextLanguage());
    const ::manager::TextPackLayer* const row = pack != nullptr ? mui::alertredraw::rowOf(*pack, cls, ly) : nullptr;
    if (row == nullptr || row->menu == "SPRITE_PAUSE")
        return 0;
    for (const ::manager::TextPackLayerContent& c : row->content)
        if (c.kind == "meter")
            return 0;  // a progress window: nothing reads the pad until it is done
    if (row->tier == "boot")
        return row->choices.empty() ? 0 : kConfirm;
    if (row->tier == "list")
        return kBoth;
    if (row->layer == "TITLE_BONUS_ALERT")
        return 0;
    if (row->layer == "GAME_END_ALERT" || row->layer == "BACKHOME_NO_MEMOCA" || row->layer == "BONUS_MV_50HZ_OUT")
        return kConfirm;
    // Back leaves this question only once a save has been made or refused (the save state machine's state 2).
    if (row->layer == "SAVE_START_ALERT")
        return *ps2ptr<std::int32_t>(cell::gamecore::mcNoContinue) != 0 ? kBoth : kConfirm;
    return kBoth;
}

// The redrawn popup of the menu over its list `list` at its strongest: selected and shown, or fading out with the
// selection already back on the list; 0 when none.
// Name invented: not in the binary
inline std::uint32_t popupOver(std::uint32_t cls, std::uint32_t list) {
    using namespace pauseSaveUi;
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    std::uint32_t best = 0;
    float strongest = 0.0f;
    for (std::int32_t i = 0; i < clsObj->layerCount; ++i) {
        const std::uint32_t ly = clsObj->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        float box[4];
        if (ly != list && (W(ly + 8) & ::manager::kSpriteLayerStateMask) != 0 && F(ly + 12) > strongest &&
            mui::alertExtent(cls, ly, box)) {
            best = ly;
            strongest = F(ly + 12);
        }
    }
    return best;
}

// A popup's own fade, 0 for no popup.
// Name invented: not in the binary
inline float popupFade(std::uint32_t popup) {
    return popup != 0 ? std::clamp(pauseSaveUi::F(popup + 12), 0.0f, 1.0f) : 0.0f;
}

// After the menu's redrawn layers: the legend line of the selected layer and of a popup still fading out behind it, each
// at its own layer's fade, the selected one's crossing the other's.
// Name invented: not in the binary
inline void menuLegendDraw(std::uint32_t cls) {
    using namespace pauseSaveUi;
    const std::uint32_t ly = selectedShownLayer(cls);
    const auto draw = [&](std::uint32_t layer, int buttons, float y, float alpha) {
        std::vector<mui::LegendItem> items = {confirmItem()};
        if ((buttons & 2) != 0)
            items.push_back(backItem());
        mui::drawLegend(items, y, 0xFFFFFFu, ctxFor(layer, alpha, 0));
    };
    float outgoing = 0.0f;
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    for (std::int32_t i = 0; i < clsObj->layerCount; ++i) {
        const std::uint32_t out = clsObj->layers.addr + static_cast<std::uint32_t>(i) * 68u;
        const std::uint32_t state = W(out + 8) & 0xfu;
        float box[4];
        if (out == ly || (state != 4 && state != 5) || F(out + 12) <= 0.0f || !mui::alertExtent(cls, out, box))
            continue;
        const int buttons = menuLegendButtons(cls, out, true);
        if (buttons == 0)
            continue;
        if (mui::hostHiddenLayer() == nullptr || !mui::hostHiddenLayer()(cls, out))  // a page in its place has its own
            draw(out, buttons, kLegendY, mui::layerDrawAlpha(out));
        outgoing = std::max(outgoing, popupFade(out));
    }
    if (ly == 0)
        return;
    float box[4];
    const bool redrawn = mui::alertExtent(cls, ly, box);
    const int buttons = menuLegendButtons(cls, ly, redrawn);
    const float alpha = mui::layerDrawAlpha(ly) * (1.0f - outgoing);
    if (buttons == 0 || alpha <= 0.0f)
        return;
    draw(ly, buttons, kLegendY, alpha);
}

// Whether the selected layer is one the redraw draws: its legend is menuLegendDraw's.
// Name invented: not in the binary
inline bool selectedLayerRedrawn(std::uint32_t cls) {
    using namespace pauseSaveUi;
    const std::uint32_t ly = selectedShownLayer(cls);
    float box[4];
    return ly != 0 && mui::alertExtent(cls, ly, box);
}

struct SaveLegendLayout {
    std::uint32_t manual = 0, manualFlags = 0, list = 0, cls = 0;
    bool show = false;
    bool load = false;   // a load list, not the save list
    bool popup = false;  // a question or alert of the menu is over the list
    ::manager::menuui::MouseRow popupBox;
    // The layers this draw shows or fades (the pause's load list fading), and their state and fade to put back.
    static constexpr int kMaxFaded = 24;
    int fadedN = 0;
    std::uint32_t faded[kMaxFaded] = {}, fadedState[kMaxFaded] = {};
    float fadedWas[kMaxFaded] = {};
};

inline void pauseLoadDrawBegin(std::uint32_t cls, SaveLegendLayout& l);                    // below
inline bool pauseLoadMode();                                                               // below
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);  // link_bridges.h

// Name invented: not in the binary
inline SaveLegendLayout saveLegendBegin(std::uint32_t obj, std::uint32_t cls, std::uint32_t listName) {
    using namespace pauseSaveUi;
    SaveLegendLayout l;
    ::manager::menuui::alertredraw::fileRowCharacter() =
        saveFileRowCharacter(ps2ptr<MemoryCardWork>(cell::gamecore::mcWork)->selectedFile);
    if (!optionsUiEnabled())
        return l;
    pauseLoadDrawBegin(cls, l);
    l.cls = cls;
    l.list = layerRec(obj, cls, listName);
    l.load = listName == cell::gamecore::strLoadfileSelect;
    l.popup = l.list != 0 && popupExtent(cls, l.list, l.popupBox);
    float box[4];
    if (pauseLoadMode() && l.list != 0 &&
        (ps2ptr<MenuLayerRec>(l.list)->state & ::manager::kSpriteLayerStateMask) != 0 &&
        savePageLayerBox(l.list, box)) {
        // pause_load: the pause list stays shown behind the load screen, so its window is opaque.
        constexpr float kInset = 2.0f;
        mui::drawFill(box[0] + kInset, box[1] + kInset, box[2] - kInset, box[3] - kInset, 0x000000, 2.0f,
                      ctxFor(l.list, mui::layerDrawAlpha(l.list), 0));
    }
    l.manual = layerRec(obj, cls, cell::gamecore::strButtonManual);  // "BUTTON_MANUAL"
    if (l.manual == 0)
        return l;
    l.manualFlags = ps2ptr<MenuLayerRec>(l.manual)->state;
    l.show = (l.manualFlags & ::manager::kSpriteLayerStateMask) != 0 && ps2ptr<MenuLayerRec>(l.manual)->fade > 0.0f;
    ps2ptr<MenuLayerRec>(l.manual)->state = l.manualFlags & ~::manager::kSpriteLayerStateMask;
    return l;
}

namespace pauseSaveUi {
// The file the list's cursor is on; -1 without a list.
inline std::int32_t selectedFile(std::uint32_t list) {
    return list == 0 ? -1 : static_cast<std::int32_t>(ps2ptr<MenuLayerRec>(list)->selectFlags << 11) >> 22;
}

// Each save's character at the right of its row, past the row's last part, in the window saveListWidenBegin widened,
// shrunk to its room when it is too long for it, at the row's own fade; with saveListColumnsBegin's columns, ending
// where they put the characters, at their scale. A mark for missing mods comes after it, at the list's full strength
// whatever row is selected.
inline void drawListCharacters(std::uint32_t list) {
    const SaveCharacterList& names = saveCharacterList();
    float box[4];
    if (list == 0 || !names.show || (ps2ptr<MenuLayerRec>(list)->state & ::manager::kSpriteLayerStateMask) == 0 ||
        ps2ptr<MenuLayerRec>(list)->fade <= 0.0f || !savePageLayerBox(list, box))
        return;
    float end[saveCharacter::kSlots];
    saveListRowEnds(list, end);
    float layerAlpha = std::clamp(ps2ptr<MenuLayerRec>(list)->fade, 0.0f, 1.0f);
    if (((ps2ptr<MenuLayerRec>(list)->state >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
        (ps2ptr<MenuLayerRec>(list)->selectFlags & ::manager::kSpriteSelectCountMask) != 0)
        layerAlpha *= 0.85f;  // spriteMenuDrawLayer's dim
    const float oy = ps2ptr<MenuLayerRec>(list)->posY + savePageLayerYOff(list);
    const ::manager::textmenu::FileListPlan& plan = ::manager::textmenu::fileListPlan();
    const bool columns = plan.list == list;
    const float right = columns ? ps2ptr<MenuLayerRec>(list)->posX + plan.labelRight : box[2] - kSaveListLabelMargin;
    const float line = ::manager::textRoleLine(::manager::TextRole::Row);
    const mui::DrawCtx ctx = ctxFor(list, layerAlpha, 0);
    for (std::int32_t i = 0;
         i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(list)->state >> ::manager::kSpriteLayerPartCountShift) &
                                       ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = ps2ptr<MenuLayerRec>(list)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t rec = W(entry);
        const std::int32_t file = static_cast<std::int32_t>(ps2ptr<MenuPartDef>(rec)->selectId);
        // Every part of a row names its file; only its place part (SP_POSn, 0x10) draws the name, once.
        if ((ps2ptr<MenuPartDef>(rec)->flags & (::manager::kMenuPartHidden | ::manager::kMenuPartLinked |
                                                ::manager::kMenuPartCursor | ::manager::kMenuPartSelectable)) !=
                (::manager::kMenuPartLinked | ::manager::kMenuPartSelectable) ||
            file < 0 || file >= saveCharacter::kSlots || !saveListRowLabeled(file))
            continue;
        const std::string shown = saveListRowName(file), mark = saveListRowMark(file);
        const float nameW = mui::textWidth(shown, line), markW = mui::textWidth(mark, line);
        const float gap = nameW > 0.0f && markW > 0.0f ? kSaveListLabelMargin : 0.0f;
        const float w = nameW + gap + markW;
        const float room = right - (end[file] + kSaveListLabelGap);
        const float a = ps2ptr<MenuPartParam>(entry)->fade *
                        static_cast<float>(
                            static_cast<std::uint8_t>(static_cast<std::int32_t>(ps2ptr<MenuPartParam>(entry)->alpha))) /
                        128.0f;
        const float at = columns ? line * plan.scale : w > room && w > 0.0f ? line * room / w : line;
        const float y = oy + ps2ptr<MenuPartDef>(rec)->posY;
        const float markRight = columns ? ps2ptr<MenuLayerRec>(list)->posX + plan.markRight : right;
        mui::drawText(shown, columns ? right : right - (gap + markW) * at / line, y, at, mui::partInk(entry, 0xFFFFFFu),
                      mui::Align::Right, a, ctx);
        mui::drawText(mark, markRight, y, at, mui::kPopupWarnInk, mui::Align::Right, 1.0f, ctx);
    }
}
}  // namespace pauseSaveUi

// The legend line (Delete and a load list's Mods with options_ui, Page with pc_save_ui) and the popup, after the menu's draw.
// Name invented: not in the binary
inline void saveLegendDraw(const SaveLegendLayout& l) {
    using namespace pauseSaveUi;
    auto& u = listUi();
    drawListCharacters(l.list);
    const std::uint32_t layer = l.list != 0 ? l.list : l.manual;
    const std::uint32_t overLayer = popupOver(l.cls, l.list);
    const bool redrawnPopup = l.popup && selectedLayerRedrawn(l.cls);
    if (l.show && (overLayer != 0 || !redrawnPopup)) {
        const float alpha = l.list != 0 ? mui::layerDrawAlpha(l.list) * (1.0f - popupFade(overLayer))
                                        : std::clamp(ps2ptr<MenuLayerRec>(l.manual)->fade, 0.0f, 1.0f);
        const mui::DrawCtx c = ctxFor(layer, alpha, 0);
        std::vector<mui::LegendItem> items;
        mui::LegendItem page{mui::LegendAction::Custom, pauseSaveText::text("save_legend_page"), {}};
        if (mui::padShown())
            page.tokens = {"DPAD_LEFT", "DPAD_RIGHT"};
        else
            page.tokens = {"KEY:" + std::to_string(SDL_SCANCODE_LEFT), "KEY:" + std::to_string(SDL_SCANCODE_RIGHT)};
        if (u.popup.isOpen() || u.choose.isOpen() || u.mods.isOpen() || (l.popup && !redrawnPopup)) {
            items = {{mui::LegendAction::Confirm, pauseSaveText::text("legend_confirm"), {}},
                     {mui::LegendAction::Back, pauseSaveText::text("legend_back"), {}}};
            if (u.mods.isOpen() && u.mods.pages() > 1)
                items.push_back(page);
        } else {
            items = {confirmItem(),
                     backItem(),
                     {mui::LegendAction::Custom, pauseSaveText::text("save_legend_delete"), {faceToken(otherBit())}}};
            if (saveListCharacterOffered())
                items.push_back(squareItem("coop_char_legend"));
            if (l.load && saveListModsOffered(selectedFile(l.list)))
                items.push_back(squareItem("mods_title"));
            if (::kernel::platform::pcSaveUiEnabled())
                items.push_back(page);
        }
        mui::drawLegend(items, kLegendY, 0xFFFFFFu, c);
    }
    if (u.choose.isOpen() && !u.popup.isOpen()) {
        mui::DrawCtx c = ctxFor(layer, 1.0f, cursorEntry(l.list));
        c.window = mui::windowParts(l.cls);
        u.choose.draw(c, 0xFFFFFFu, mui::popupBottomAbove(kLegendY));
    }
    if (u.mods.isOpen()) {
        mui::DrawCtx c = ctxFor(layer, 1.0f, cursorEntry(l.list));
        c.window = mui::windowParts(l.cls);
        u.mods.draw(c, 0xFFFFFFu, mui::popupBottomAbove(kLegendY));
    }
    if (u.popup.isOpen()) {
        mui::DrawCtx c = ctxFor(layer, 1.0f, cursorEntry(l.list));
        c.window = mui::windowParts(l.cls);
        u.popup.draw(c, 0xFFFFFFu, mui::popupBottomAbove(kLegendY));
    }
}

// Name invented: not in the binary
inline void saveLegendEnd(const SaveLegendLayout& l) {
    using namespace pauseSaveUi;
    ::manager::menuui::alertredraw::fileRowCharacter().clear();
    if (l.manual != 0)
        ps2ptr<MenuLayerRec>(l.manual)->state = l.manualFlags;
    for (int k = l.fadedN - 1; k >= 0; --k) {
        ps2ptr<MenuLayerRec>(l.faded[k])->state = l.fadedState[k];
        ps2ptr<MenuLayerRec>(l.faded[k])->fade = l.fadedWas[k];
    }
}

// ---- Load from the pause menu ----

namespace pauseSaveUi {
struct PauseLoad {
    bool mode = false;                        // the load screen was opened from the pause list
    bool armed = false;                       // a file was chosen: the pause closes as Quit Game does
    bool autoPort = false, autoFile = false;  // the title's load screen takes them without input
    bool quiet = false;                       // that load screen is not drawn until it asks something
    bool pending = false;                     // Load was decided: the pause script opens the screen
    bool segHeld = false;                     // this upgrade holds a reference on sheet segment 4
    bool scriptLive = false;                  // a load screen this upgrade started has not ended
    bool dimLive = false;                     // the load list's fade clock runs
    float dimT = 0.0f, dimCloseAt = -1.0f;    // seconds since it opened; when it began to close, < 0 while open
    // The load menu's layers shown at its last open draw and their fades: drawn again while it fades out.
    static constexpr int kMaxShown = 24;
    int shownN = 0;
    std::uint32_t shown[kMaxShown] = {};
    float shownFade[kMaxShown] = {};
    std::uintptr_t done = 0;
    std::int32_t page = 1, port = 0, file = -1;
};
inline PauseLoad& pauseLoad() {
    static PauseLoad p;
    return p;
}

// The pause's load list fades in and out with the popups' fade, over the undimmed pause map.

inline float loadFadeAlpha(const PauseLoad& p) {
    const float in = std::clamp(p.dimT / records::kPopIn, 0.0f, 1.0f);
    const float out =
        p.dimCloseAt < 0.0f ? 1.0f : 1.0f - std::clamp((p.dimT - p.dimCloseAt) / records::kPopOut, 0.0f, 1.0f);
    return std::min(in, out);
}

// Once per pause-script frame while the list's fade clock is live: advances it. Ends once its fade-out has played.
inline void loadDimFrame() {
    auto& p = pauseLoad();
    if (!p.dimLive)
        return;
    const float d = gcGlobal()->systemDelta;
    p.dimT += d > 0.0f && d < 0.5f ? d : 1.0f / 60.0f;
    const float a = loadFadeAlpha(p);
    if (p.dimCloseAt >= 0.0f && a <= 0.0f)
        p.dimLive = false;
}

// Sheet segment 4 is language segment 1: SPRITE_TITLE, SPRITE_LOAD and the title demo (st_opflow loads it
// only around the title). It is loaded with the sheet
// manager alone: stagemanager_loadstagecore's initstage would also create the title demo's objects.
constexpr int kLoadSegment = 4;

// The stage-core reference count (stage data +0x10) and a status word the sheet manager writes.
inline std::uint16_t loadSegmentRefs() {
    const std::uint32_t* const sd = gcGetStageData(kLoadSegment);
    return sd != nullptr ? reinterpret_cast<const ::gamecore::StageData*>(sd)->refCount : std::uint16_t{1};
}
inline int* sheetStatus() {
    static int* const s = reinterpret_cast<int*>(::kernel::ps2mem::createPartition(0x10, 0x10));
    return s;
}
// The pause menu drawn on each frame a segment wait holds the pause's script, whose loop then draws nothing; none for
// the title's waits.
struct WaitHost {
    std::uint32_t obj = 0, cls = 0;
};
inline WaitHost& waitHost() {
    static WaitHost h;
    return h;
}
struct WaitHostScope {
    WaitHostScope(std::uint32_t obj, std::uint32_t cls) { waitHost() = {obj, cls}; }
    ~WaitHostScope() { waitHost() = {}; }
};
inline void segmentWaitFrame();  // below
inline void sheetWait() {
    while (static_cast<std::uint32_t>(*sheetStatus() - 0xdeaf) > 1)
        segmentWaitFrame();
}

inline std::uint32_t garbageFree() {
    std::uint32_t freeBytes = 0;
    const std::uint32_t gb = W(::kernel::gbPtn);
    if (gb == 0)
        return 0;
    std::uint32_t block = ::kernel::heaplink::lnkAddr(ps2ptr<::kernel::MallocPtn>(gb)->firstBlock);
    for (int guard = 0; block != 0 && guard < 100000; ++guard) {
        if (((ps2ptr<::kernel::MallocAlloc>(block)->prevAllocAndFlags >> 24) & 1u) == 0)
            freeBytes += ::kernel::heaplink::lnkAddr(ps2ptr<::kernel::MallocAlloc>(block)->size);
        const std::uint32_t next = ::kernel::heaplink::lnkAddr(ps2ptr<::kernel::MallocAlloc>(block)->nextAlloc);
        if (next <= block)
            break;
        block = next;
    }
    return freeBytes;
}
}  // namespace pauseSaveUi

// Name invented: not in the binary
inline bool pauseLoadMode() {
    return pauseSaveUi::pauseLoad().mode;
}

// The file the pause's load screen chose: kept for the title's load.
// Name invented: not in the binary
inline void pauseLoadArm(std::int32_t port, std::int32_t file) {
    auto& p = pauseSaveUi::pauseLoad();
    p.armed = true;
    p.port = port;
    p.file = file;
    p.page = ::kernel::mcHostPage();
}

// The load screen's definition word; 0 when the menu is not resident.
// Name invented: not in the binary
inline std::uint32_t pauseLoadMenuDef() {
    const std::uint32_t at = ::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_LOAD");
    return at != 0 ? ::kernel::xff_import::rd32(at) : 0u;
}

namespace pauseSaveUi {
// Loads sheet segment 4 (from a script, at a yield point) when no stage core holds it; true when
// SPRITE_LOAD then resolves.
inline bool acquireLoadSegment(const char* who) {
    auto& p = pauseLoad();
    if (!p.segHeld && loadSegmentRefs() == 0) {
        const std::size_t root0 = ::kernel::iosGetMallocRootPtnRemainSize();
        const std::uint32_t gb0 = garbageFree();
        sheetMgrLoadSegmentIndex(0, kLoadSegment, sheetStatus());
        sheetWait();
        p.segHeld = true;
        SDL_Log("[pause-load] %s: segment 4 loaded; root heap free %zu -> %zu, garbage free %u -> %u, def 0x%08x", who,
                root0, static_cast<std::size_t>(::kernel::iosGetMallocRootPtnRemainSize()), gb0, garbageFree(),
                pauseLoadMenuDef());
    }
    return pauseLoadMenuDef() != 0;
}

// Drops the reference once the load screen's script has ended and its object is gone.
inline void releaseLoadSegment(const char* who) {
    auto& p = pauseLoad();
    if (!p.segHeld)
        return;
    int frames = 0;
    for (; p.scriptLive && frames < 600; ++frames)
        segmentWaitFrame();
    if (p.scriptLive)
        SDL_Log("[pause-load] %s: the load screen did not end in %d frames", who, frames);
    p.scriptLive = false;
    segmentWaitFrame();
    segmentWaitFrame();
    const std::size_t root0 = ::kernel::iosGetMallocRootPtnRemainSize();
    const std::uint32_t gb0 = garbageFree();
    sheetMgrUnloadSegmentIndex(0, kLoadSegment, sheetStatus());
    sheetWait();
    p.segHeld = false;
    SDL_Log("[pause-load] %s: segment 4 unloaded; root heap free %zu -> %zu, garbage free %u -> %u, def 0x%08x", who,
            root0, static_cast<std::size_t>(::kernel::iosGetMallocRootPtnRemainSize()), gb0, garbageFree(),
            pauseLoadMenuDef());
}
}  // namespace pauseSaveUi

// memoryCardLoadScript is ending (its menu draws no more).
// Name invented: not in the binary
inline void loadScreenEnded() {
    pauseSaveUi::pauseLoad().scriptLive = false;
}

// saveLegendBegin, while the pause's load menu is open: its layers drawn at the popups' fade. The layers shown are
// kept each draw; once Back has hidden them all, those are drawn in their place (put back by saveLegendEnd).
// Name invented: not in the binary
inline void pauseLoadDrawBegin(std::uint32_t cls, SaveLegendLayout& l) {
    using namespace pauseSaveUi;
    auto& p = pauseLoad();
    if (!p.mode || !p.dimLive)
        return;
    const ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(cls);
    int n = 0;
    std::uint32_t shown[PauseLoad::kMaxShown];
    float shownFade[PauseLoad::kMaxShown];
    for (std::int32_t i = 0; i < c->layerCount && n < PauseLoad::kMaxShown; ++i) {
        const std::uint32_t ly = c->layers.addr + static_cast<std::uint32_t>(i) * 0x44u;
        if ((ps2ptr<MenuLayerRec>(ly)->state & ::manager::kSpriteLayerStateMask) == 0 ||
            ps2ptr<MenuLayerRec>(ly)->fade <= 0.0f)
            continue;
        shown[n] = ly;
        shownFade[n++] = ps2ptr<MenuLayerRec>(ly)->fade;
    }
    if (n > 0) {
        p.shownN = n;
        std::copy(shown, shown + n, p.shown);
        std::copy(shownFade, shownFade + n, p.shownFade);
    }
    const float f = loadFadeAlpha(p);
    if (n > 0 && f >= 1.0f)
        return;
    for (int k = 0; k < p.shownN && l.fadedN < SaveLegendLayout::kMaxFaded; ++k) {
        MenuLayerRec* const ly = ps2ptr<MenuLayerRec>(p.shown[k]);
        l.faded[l.fadedN] = p.shown[k];
        l.fadedState[l.fadedN] = ly->state;
        l.fadedWas[l.fadedN++] = ly->fade;
        if ((ly->state & 0xfu) == 0)
            ly->state |= 5u;
        ly->fade = p.shownFade[k] * f;
    }
}

// After savePageLayoutBegin, while the pause's load screen is open: the file list (its window, page bar and rows)
// moved for this draw to the pages' place over the pause list, centred across the screen with its top at
// pausePageTop. pauseLoadPlaceEnd, before savePageLayoutEnd, puts it back.
struct PauseLoadPlace {
    std::uint32_t list = 0;
    float dx = 0.0f, dy = 0.0f;
};
// Name invented: not in the binary
inline PauseLoadPlace pauseLoadPlaceBegin(std::uint32_t self, std::uint32_t cls) {
    using ::kernel::ps2mem::ps2ptr;
    PauseLoadPlace pl;
    float box[4];
    const std::uint32_t list = savePageLayer(self, cls, cell::gamecore::strLoadfileSelect);
    if (!pauseLoadMode() || list == 0 || !savePageLayerBox(list, box))
        return pl;
    pl.list = list;
    pl.dx = -(box[0] + box[2]) * 0.5f;
    pl.dy = pausePageTop() - box[1];
    ps2ptr<::manager::SpriteMenuLayer>(list)->posX += pl.dx;
    ps2ptr<::manager::SpriteMenuLayer>(list)->posY += pl.dy;
    if (saveListDrawn().list == list) {
        saveListDrawn().shiftX = pl.dx;
        saveListDrawn().dy += pl.dy;
    }
    return pl;
}
// Name invented: not in the binary
inline void pauseLoadPlaceEnd(const PauseLoadPlace& pl) {
    using ::kernel::ps2mem::ps2ptr;
    if (pl.list == 0)
        return;
    ps2ptr<::manager::SpriteMenuLayer>(pl.list)->posX -= pl.dx;
    ps2ptr<::manager::SpriteMenuLayer>(pl.list)->posY -= pl.dy;
}

// memoryCardLoadScript, Back from the pause's load screen (its layers already hidden): the menu as last shown, drawn
// fading out before the script ends.
// Name invented: not in the binary
inline void pauseLoadFadeOut(std::uint32_t self, std::uint32_t cls) {
    using namespace pauseSaveUi;
    auto& p = pauseLoad();
    if (!p.mode || !p.dimLive || p.shownN == 0)
        return;
    if (p.dimCloseAt < 0.0f)
        p.dimCloseAt = p.dimT;
    const ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(cls);
    for (int frames = 0; frames < 120 && p.dimLive && loadFadeAlpha(p) > 0.0f; ++frames) {
        std::uint32_t state[PauseLoad::kMaxShown];
        float fade[PauseLoad::kMaxShown];
        for (int k = 0; k < p.shownN; ++k) {
            MenuLayerRec* const ly = ps2ptr<MenuLayerRec>(p.shown[k]);
            state[k] = ly->state;
            fade[k] = ly->fade;
            if ((ly->state & 0xfu) == 0)
                ly->state |= 5u;
            ly->fade = p.shownFade[k];
        }
        const SavePageLayout layout = savePageLayoutBegin(self, cls, cell::gamecore::strLoadfileSelect);
        const PauseLoadPlace place = pauseLoadPlaceBegin(self, cls);
        const SaveLegendLayout legend = saveLegendBegin(self, cls, cell::gamecore::strLoadfileSelect);
        aomcc_spriteMenu_execDraw(c->drawFunc, self);
        savePageBarDraw(layout);
        saveLegendDraw(legend);
        saveLegendEnd(legend);
        pauseLoadPlaceEnd(place);
        savePageLayoutEnd(layout);
        for (int k = p.shownN - 1; k >= 0; --k) {
            ps2ptr<MenuLayerRec>(p.shown[k])->state = state[k];
            ps2ptr<MenuLayerRec>(p.shown[k])->fade = fade[k];
        }
        ::gamecore::scrRun();
    }
    p.shownN = 0;
}

// The pause's load screen has closed: true when it chose a file (the pause then leaves as Quit Game).
// Name invented: not in the binary
inline bool pauseLoadClosed(std::uint32_t obj, std::uint32_t cls) {
    auto& p = pauseSaveUi::pauseLoad();
    if (!p.mode)
        return false;
    p.mode = false;
    if (p.dimLive && p.dimCloseAt < 0.0f)
        p.dimCloseAt = p.dimT;
    const pauseSaveUi::WaitHostScope host(obj, cls);
    pauseSaveUi::releaseLoadSegment("pause");
    return p.armed;
}

// The card port the title's load screen takes without input, once; -1 otherwise.
// Name invented: not in the binary
inline std::int32_t pauseLoadAutoPort() {
    auto& p = pauseSaveUi::pauseLoad();
    if (!p.autoPort)
        return -1;
    p.autoPort = false;
    return p.port;
}

// The file the title's load screen loads without input, once; -1 otherwise.
// Name invented: not in the binary
inline std::int32_t pauseLoadAutoFile() {
    auto& p = pauseSaveUi::pauseLoad();
    if (!p.autoFile)
        return -1;
    p.autoFile = false;
    return p.file;
}

// The title's load path is loading the file the pause chose (pauseLoadAtTitle): its load screen takes the file
// without input, so the load-wait map would show only a fragment of its zoom into the save (#3).
// Name invented: not in the binary
inline bool pauseLoadChosenAtTitle() {
    return pauseSaveUi::pauseLoad().autoFile;
}

// memoryCardLoadScript, each frame: true while the title's load screen loads the file the pause chose and asks nothing
// (`asking`: it waits on an alert's answer), so it is not drawn over the black screen; once it asks, it is drawn to its end.
// Name invented: not in the binary
inline bool pauseLoadMenuHidden(bool asking) {
    auto& p = pauseSaveUi::pauseLoad();
    if (asking)
        p.quiet = false;
    return p.quiet;
}

// Decide on Load: the pause script opens the load screen at its next pauseLoadService. `done` is the
// pause work word the screen's end sets (as the Options screen's).
// Name invented: not in the binary
inline void pauseLoadRequest(std::uintptr_t done) {
    auto& p = pauseSaveUi::pauseLoad();
    p.pending = true;
    p.done = done;
}

// Once per pause-script frame, outside the menu's callbacks: makes the load screen resident and opens it
// over the pause list (obj, cls: the pause menu, drawn through the wait). When it cannot be made resident, the done
// word returns the pause to its list.
// Name invented: not in the binary
inline void pauseLoadService(std::uint32_t obj, std::uint32_t cls) {
    auto& p = pauseSaveUi::pauseLoad();
    pauseSaveUi::loadDimFrame();
    if (!p.pending)
        return;
    p.pending = false;
    const pauseSaveUi::WaitHostScope host(obj, cls);
    if (!pauseSaveUi::acquireLoadSegment("pause")) {
        pauseSaveUi::releaseLoadSegment("pause");
        *reinterpret_cast<std::uint32_t*>(p.done) = 1;
        return;
    }
    p.mode = true;
    p.armed = false;
    p.scriptLive = true;
    p.dimLive = true;
    p.dimT = 0.0f;
    p.dimCloseAt = -1.0f;
    _SCRStartSpriteMenuAnim(pauseLoadMenuDef(), 0, nullptr, reinterpret_cast<void*>(p.done), nullptr, nullptr);
}

// st_opflow, before its first selector test: a file chosen through the pause's Load is loaded by the
// title's Load Game, with no title menu. Its end raises GAME_LOADSTART, which sets the selector
// (0x40238A50); a load that fails or is left clears the title's load-busy cell (0x4022DC5C) and the title
// runs as usual.
// Name invented: not in the binary
inline void pauseLoadAtTitle() {
    using ::kernel::ps2mem::ps2ptr;
    auto& p = pauseSaveUi::pauseLoad();
    if (!p.armed)
        return;
    p.armed = false;
    if (mcLoadScriptBusy() != 0)  // bootMemoryCardLoadScriptNoBlock's busy cell
        return;
    if (::kernel::platform::pcSaveUiEnabled())
        ::kernel::mcHostSetPage(p.page);
    if (!pauseSaveUi::acquireLoadSegment("title")) {
        pauseSaveUi::releaseLoadSegment("title");
        return;
    }
    p.autoPort = true;
    p.autoFile = true;
    SDL_Log("[pause-load] title load of page %d port %d file %d", static_cast<int>(p.page), static_cast<int>(p.port),
            static_cast<int>(p.file));
    p.scriptLive = true;
    p.quiet = true;
    title_loadfile();
    while (titleLoadBusy() != 0 && opflowSelector() == 0)
        ::gamecore::scrRun();
    p.autoPort = false;
    p.autoFile = false;
    p.quiet = false;
    pauseSaveUi::releaseLoadSegment("title");
}

// ---- the gameplay pause list ----

namespace pauseSaveUi {

// The pause list's items in display order, the host rows (Records, Stats, Achievements, Skins, Photos, Load) included
// before Quit Game (menu id 2, the id pauseMenuMainSelect ends the game on). id -1 is Load, -2 Records, -3 Achievements,
// -4 Skins, -5 Photos, -6 Stats.
struct PauseItems {
    int n = 0;
    int id[11] = {};
    std::uint32_t entry[11] = {};
    float y[11] = {};
    float left = 0.0f, pitch = 0.0f, lineH = 14.0f, right = 0.0f;
    int loadAt = -1, recordsAt = -1, statsAt = -1, achievementsAt = -1, skinsAt = -1, photosAt = -1;
    int quitAt = -1;  // Quit Game's row when there are host rows
    int hostN = 0;
};

inline PauseItems pauseItems(std::uint32_t layer, bool withLoad, bool withRecords = false, bool withStats = false,
                             bool withAchievements = false, bool withSkins = false, bool withPhotos = false) {
    PauseItems it;
    if (layer == 0)
        return it;
    struct Raw {
        int id;
        std::uint32_t entry;
        float y;
    } raw[5];
    int n = 0;
    bool haveLeft = false;
    for (std::int32_t i = 0;
         i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
                                       ::manager::kSpriteLayerPartCountMask) &&
         n < 5;
         ++i) {
        const std::uint32_t e = ps2ptr<MenuLayerRec>(layer)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t r = W(e);
        if ((ps2ptr<MenuPartDef>(r)->flags & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                                              ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            ps2ptr<MenuPartDef>(r)->subSelectId != 0xffffffffu)
            continue;
        raw[n++] = {static_cast<int>(ps2ptr<MenuPartDef>(r)->selectId), e, ps2ptr<MenuPartDef>(r)->posY};
        float w = 0.0f, h = 0.0f;
        mui::partSize(e, w, h);
        const float l = ps2ptr<MenuPartDef>(r)->posX - w * 0.5f;
        it.left = haveLeft ? std::min(it.left, l) : l;
        it.right = haveLeft ? std::max(it.right, ps2ptr<MenuPartDef>(r)->posX + w * 0.5f)
                            : ps2ptr<MenuPartDef>(r)->posX + w * 0.5f;
        if (h > 0.0f)
            it.lineH = h;
        haveLeft = true;
    }
    std::sort(raw, raw + n, [](const Raw& a, const Raw& b) { return a.y < b.y; });
    for (int k = 1; k < n; ++k) {
        const float d = raw[k].y - raw[k - 1].y;
        if (d > 0.5f && (it.pitch == 0.0f || d < it.pitch))
            it.pitch = d;
    }
    if (it.pitch == 0.0f)
        it.pitch = it.lineH + 3.0f;
    for (int k = 0; k < n; ++k) {
        if ((withLoad || withRecords || withStats || withAchievements || withSkins || withPhotos) && raw[k].id == 2 &&
            it.quitAt < 0) {
            auto host = [&](int id, int& at) {
                at = it.n;
                it.id[it.n] = id;
                it.entry[it.n] = 0;
                it.y[it.n] = raw[k].y + it.pitch * static_cast<float>(it.hostN);
                ++it.n;
                ++it.hostN;
            };
            if (withRecords)
                host(-2, it.recordsAt);
            if (withStats)
                host(-6, it.statsAt);
            if (withAchievements)
                host(-3, it.achievementsAt);
            if (withSkins)
                host(-4, it.skinsAt);
            if (withPhotos)
                host(-5, it.photosAt);
            if (withLoad)
                host(-1, it.loadAt);
            it.quitAt = it.n;
        }
        it.id[it.n] = raw[k].id;
        it.entry[it.n] = raw[k].entry;
        it.y[it.n] = raw[k].y + it.pitch * static_cast<float>(it.hostN);
        ++it.n;
    }
    return it;
}

using mui::RowAnim;
using mui::rowAnimCopy;
using mui::rowAnimStep;

struct PauseList {
    int sel = 0;
    bool loadSelected = false, recordsSelected = false, statsSelected = false, achievementsSelected = false,
         skinsSelected = false, photosSelected = false;
    mui::MenuInputReader reader;
    // The host rows' and Quit Game's (the menu's own selection is Quit Game's id while on a host row, so its
    // part anim would pulse there): run apart from the menu's, from Quit Game's part when the list opens.
    RowAnim load, quit, records, stats, achievements, skins, photos;
    bool animsSet = false;
};
inline PauseList& pauseList() {
    static PauseList l;
    if (l.load.node == 0) {
        const std::uintptr_t nodes = ::kernel::ps2mem::createPartition(0xC0, 0x10);
        l.load.node = static_cast<std::uint32_t>(nodes);
        l.quit.node = static_cast<std::uint32_t>(nodes + 0x20);
        l.records.node = static_cast<std::uint32_t>(nodes + 0x40);
        l.achievements.node = static_cast<std::uint32_t>(nodes + 0x60);
        l.skins.node = static_cast<std::uint32_t>(nodes + 0x80);
        l.photos.node = static_cast<std::uint32_t>(nodes + 0xA0);
    }
    return l;
}

// The pause list's layer record (MENU_LIST_ADD_ITEM while the Item row is offered, else
// MENU_LIST_NORMAL, as the pause bodies choose it) and its layer number.
inline std::uint32_t pauseListLayerNo(std::uint32_t obj) {
    return static_cast<std::uint32_t>(::SpriteMenuGetLayerNoByHash(
        obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(::gamecore::pauseItemRowOffered()
                                                               ? cell::gamecore::strMenuListAddItem
                                                               : cell::gamecore::strMenuListNormal))));
}
inline std::uint32_t pauseListLayer(std::uint32_t obj, std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::int32_t n = static_cast<std::int32_t>(pauseListLayerNo(obj));
    return n < 0 ? 0u : clsObj->layers.addr + static_cast<std::uint32_t>(n) * 0x44u;
}

// pause_load: a Load row (a port addition; the PS2 pause list has none).
inline bool pauseLoadOffered() {
    return optionsUiEnabled() && ::kernel::platform::pauseLoadEnabled() &&
           ::gamecore::gcGetStageData(kLoadSegment) != nullptr;
}

// colossus_records: a Records row over Load, with or without options_ui.
inline bool pauseRecordsOffered() {
    return ::kernel::platform::colossusRecords();
}

// stats: a Stats row after Records.
inline bool pauseStatsOffered() {
    return ::kernel::platform::stats();
}

// achievements: an Achievements row after Stats.
inline bool pauseAchievementsOffered() {
    return ::kernel::platform::achievements();
}

// skins: a Skins row after Achievements, once a skin is earned.
inline bool pauseSkinsOffered() {
    return ::gamecore::skinsWindowOffered();
}

// photo_album: a Photos row after Skins, which opens the photo album on My Photos.
inline bool pausePhotosOffered() {
    return ::kernel::platform::photoAlbum();
}

// The host list (its cursor, rows and window) runs while any host row is offered.
inline bool pauseHostListOn() {
    return optionsUiEnabled() || pauseRecordsOffered() || pauseStatsOffered() || pauseAchievementsOffered() ||
           pauseSkinsOffered() || pausePhotosOffered();
}

// The pause list's rows for the mouse: Load included, each the band of its pitch across the items.
inline bool pauseListMouseRows(std::uint32_t obj, std::uint32_t cls, std::uint32_t layer,
                               std::vector<mui::MouseRow>& rows, int& cur) {
    const SaveListDrawn& drawn = saveListDrawn();
    float box[4];
    if (drawn.list == layer && ::kernel::platform::hostMenuMouse().seq - drawn.seq <= 1u &&
        savePageLayerBox(layer, box)) {
        // The file list: each row where it was drawn, across the window.
        mui::mouseLayerRows(layer, rows, cur);
        const float x0 = drawn.columns ? drawn.x0 : box[0] + drawn.dx, x1 = drawn.columns ? drawn.x1 : box[2];
        for (mui::MouseRow& r : rows)
            r = {x0 + drawn.shiftX, r.y0 + drawn.dy, x1 + drawn.shiftX, r.y1 + drawn.dy};
        return true;
    }
    if (layer != pauseListLayer(obj, cls))
        return false;
    const PauseItems it = pauseItems(layer, pauseLoadOffered(), pauseRecordsOffered(), pauseStatsOffered(),
                                     pauseAchievementsOffered(), pauseSkinsOffered(), pausePhotosOffered());
    if (it.n == 0)
        return false;
    const float ox = ps2ptr<MenuLayerRec>(layer)->posX,
                oy = ps2ptr<MenuLayerRec>(layer)->posY + savePageLayerYOff(layer);
    for (int k = 0; k < it.n; ++k)
        rows.push_back({ox + it.left, oy + it.y[k] - it.pitch * 0.5f, ox + it.right, oy + it.y[k] + it.pitch * 0.5f});
    cur = std::clamp(pauseList().sel, 0, it.n - 1);
    return true;
}
inline const bool kPauseListMouseRows = (mui::mouseRowsOverride() = &pauseListMouseRows, true);

// A click on the file list's page arrow: the pad's left or right, which savePageStep reads.
inline bool saveListMouseClick(std::uint32_t layer, float x, float y, std::uint32_t& mask) {
    const SavePageArrows& a = savePageArrows();
    if (a.list != layer || ::kernel::platform::hostMenuMouse().seq - a.seq > 1u || std::abs(y - a.y) > a.halfH)
        return false;
    for (int side = 0; side < 2; ++side) {
        if (std::abs(x - a.x[side]) <= a.halfW) {
            mask = side == 0 ? 0x10u : 0x20u;
            return true;
        }
    }
    return false;
}
inline const bool kSaveListMouseClick = (mui::mouseClickOverride() = &saveListMouseClick, true);

// The language the pause list's rows read in: the font text's.
inline std::string pauseRowLanguage() {
    return ::manager::textLanguage(::manager::textmenu::gameLanguage());
}

// The title menu's own "Load Game" in lang (the cross-language groups of the font text packs).
inline std::string pauseLoadLabel(const std::string& lang) {
    if (const ::manager::TextPack* p = ::manager::textPack(lang)) {
        auto find = [&](const std::string& id) {
            const auto s = p->strings.find(::manager::textGroupKey(id));
            return s != p->strings.end() ? s->second : std::string();
        };
        if (lang == "ja") {
            if (std::string s = find("title.load_game"); !s.empty())
                return s;
        } else {
            for (const char* other : {"en", "fr", "de", "it", "es"})
                if (lang != other)
                    if (std::string s = find(std::string(other) + ":title.load_game"); !s.empty())
                        return s;
        }
    }
    return pauseSaveText::kLoad;
}

// The texture, its TexListDef hash and the rect of a part's cell; false when unreadable.
inline bool partCell(std::uint32_t entry, std::uint32_t& tex, std::uint32_t& hash, int (&uvwh)[4]) {
    if (entry == 0)
        return false;
    ::manager::Sprite* const spr = static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    if (!spr)
        return false;
    ::manager::SpriteMenuSetSpriteObjectParam(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spr))),
        static_cast<std::int32_t>(entry));
    tex = static_cast<std::uint32_t>(spr->texture);
    ::kernel::iosFree(spr);
    hash = tex != 0 ? ::manager::textmenu::hashForTexture(tex) : 0u;
    const std::uint32_t rec = W(entry);
    for (int k = 0; k < 4; ++k)
        uvwh[k] = static_cast<int>(ps2ptr<MenuPartDef>(rec)->uv[k] + 0.5f);
    return hash != 0;
}

// Font text set as the list's rows are: its line height (display lines, in Libertinus as mui::drawText takes it), the y
// to centre it on and the x its letters start at, for a row centred at rowY that takes the row `ref`'s art (ox, oy its
// layer's origin): the list's Row size, or the size the font text holds for the list once it has been drawn
// (text_menu_backend's heldListItems, keyed by the item's text and art box: only the boxes on this list's rows, since
// the same words elsewhere, the title's Options, are held at their own list's size), the line centred on the row, from
// the pen start the list's items share (else where the rows' art letters start, the lower median of the rows). False
// when the art cannot be read.
inline bool pauseRowTextStyle(const PauseItems& items, std::uint32_t ref, float rowY, float ox, float oy,
                              const std::string& lang, float& lineH, float& y, float& x) {
    namespace tm = ::manager::textmenu;
    const ::manager::TextPack* const pack = ::manager::textPack(lang);
    std::uint32_t tex = 0, hash = 0;
    int c[4] = {};
    if (!pack || !partCell(ref, tex, hash, c))
        return false;
    const std::string& font = pack->menuFont.empty() ? pack->font : pack->menuFont;
    const float r = ::manager::textLineCapRatio(font), a = ::manager::textAscentRatio(font);
    tm::InkBox ib{};
    if (!(r > 0) || !(a > 0) || !tm::inkBoxOf(tex, c[0], c[1], c[2], c[3], ib))
        return false;
    lineH = 0.0f;
    float heldStart = 0.0f;
    bool heldOneStart = false;
    for (int k = 0; k < items.n; ++k) {
        std::uint32_t t = 0, h = 0;
        int u[4] = {};
        if (items.entry[k] == 0 || !partCell(items.entry[k], t, h, u))
            continue;
        // The row's text as the font text holds it: the strings of the booted language's groups the cell is in.
        const std::string key = ::manager::textMenuKey(h, u[0], u[1], u[2], u[3]);
        std::vector<std::string> prefixes;
        const std::string boot = tm::gameLanguage();
        for (const ::manager::TextPackGroup& g : pack->groups) {
            const size_t colon = g.id.find(':');
            if ((colon == std::string::npos ? std::string("en") : g.id.substr(0, colon)) != boot)
                continue;
            const auto s = pack->strings.find(::manager::textGroupKey(g.id));
            if (s != pack->strings.end() &&
                std::any_of(g.cells.begin(), g.cells.end(), [&](const ::manager::TextPackCell& c) {
                    return ::manager::textMenuKey(c.hash, c.u, c.v, c.w, c.h) == key;
                }))
                prefixes.push_back(lang + "|" + s->second + "|");
        }
        const float cx = ox + ps2ptr<MenuPartDef>(W(items.entry[k]))->posX, cy = oy + items.y[k];
        for (const auto& held : tm::heldListItems()) {
            int b[4] = {};
            if (std::none_of(prefixes.begin(), prefixes.end(),
                             [&](const std::string& p) { return held.first.compare(0, p.size(), p) == 0; }) ||
                !(held.second.shared > 0) ||
                std::sscanf(held.first.c_str() + held.first.rfind('|') + 1, "%d,%d,%d,%d", &b[0], &b[1], &b[2],
                            &b[3]) != 4 ||
                std::abs((b[0] + b[2]) * 0.5f - cx) > items.pitch ||
                std::abs((b[1] + b[3]) * 0.5f - cy) > items.pitch * 0.5f)
                continue;
            if (!(lineH > 0) || held.second.shared < lineH) {
                lineH = held.second.shared;
                heldStart = held.second.start;
                heldOneStart = held.second.oneStart;
            }
        }
    }
    const float heldLineH = lineH / ::manager::textFontLine(1.0f, lang);
    if (heldLineH > 0 && heldOneStart) {
        lineH = heldLineH;
        y = rowY;
        x = heldStart - ox;
        return true;
    }
    const float sy = std::abs(ps2ptr<MenuPartDef>(W(ref))->scaleY);
    lineH = ::manager::textRoleLine(::manager::TextRole::Row) * sy;
    // Each row's letters' left edge; the lower median of the rows'.
    std::vector<float> lefts;
    for (int k = 0; k < items.n; ++k) {
        std::uint32_t t = 0, h = 0;
        int u[4] = {};
        tm::InkBox kb{};
        if (items.entry[k] == 0 || !partCell(items.entry[k], t, h, u) || !tm::inkBoxOf(t, u[0], u[1], u[2], u[3], kb))
            continue;
        float w = 0.0f, hh = 0.0f;
        mui::partSize(items.entry[k], w, hh);
        lefts.push_back(ps2ptr<MenuPartDef>(W(items.entry[k]))->posX - w * 0.5f +
                        (u[2] > 0 ? static_cast<float>(kb.x0) * w / static_cast<float>(u[2]) : 0.0f));
    }
    if (lefts.empty()) {
        float w = 0.0f, hh = 0.0f;
        mui::partSize(ref, w, hh);
        x = ps2ptr<MenuPartDef>(W(ref))->posX - w * 0.5f +
            (c[2] > 0 ? static_cast<float>(ib.x0) * w / static_cast<float>(c[2]) : 0.0f);
    } else {
        std::sort(lefts.begin(), lefts.end());
        x = lefts[(lefts.size() - 1) / 2];
    }
    if (heldLineH > 0)
        lineH = heldLineH;
    y = rowY;
    // The font rows start their letters 0.15 of a line left of their art's ink (measured, en and es).
    mui::DisplayMap dm;
    if (mui::displayMap(dm))
        x -= 0.15f * lineH * dm.sy() / dm.sx();
    return true;
}

}  // namespace pauseSaveUi

// The pause map's zoom stick byte with the mouse wheel (options_ui, the mouse free and not over the pause
// list): a notch holds the stick full up (zoom in) or down for six frames.
// Name invented: not in the binary
inline std::uint8_t pauseMapZoomStick(std::uint8_t stick) {
    static int hold = 0, dir = 0;
    ::kernel::touchpad::feed().mapPoll = ::kernel::touchpad::feed().polls;
    if (!optionsUiEnabled())
        return stick;
    auto& m = ::kernel::platform::hostMenuMouse();
    if (m.wheel != 0 && !::manager::menuui::mouseOverMenuList()) {
        dir = m.wheel > 0 ? 1 : -1;
        hold = 6 * std::abs(m.wheel);
        m.wheel = 0;
        if (::manager::menuui::mouseDiag())
            std::printf("[menu-mouse] map zoom %s\n", dir > 0 ? "in" : "out");
    }
    if (hold <= 0)
        return stick;
    --hold;
    return dir > 0 ? std::uint8_t{0} : std::uint8_t{255};
}

// The redrawn pause list's rows (alert_redraw_backend.h): Records and Load put before Quit Game as pauseItems orders
// them, Quit Game on its own anim while the menu's selection stands on it for a host row, and the cursor's row.
// Name invented: not in the binary
inline void pauseListHostRows(std::uint32_t layer, std::vector<::manager::menuui::PopupRow>& rows,
                              std::vector<int>& ids, int& sel) {
    using namespace pauseSaveUi;
    if (!pauseHostListOn())
        return;
    const PauseItems it = pauseItems(layer, pauseLoadOffered(), pauseRecordsOffered(), pauseStatsOffered(),
                                     pauseAchievementsOffered(), pauseSkinsOffered(), pausePhotosOffered());
    if (it.quitAt < 0)
        return;
    const auto& l = pauseList();
    const std::uint32_t quit = it.entry[it.quitAt];
    // As spriteMenuDrawLayer draws a part: its fade times its entry's alpha byte (0x80 opaque).
    const float byte =
        static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(ps2ptr<MenuPartParam>(quit)->alpha))) /
        128.0f;
    const std::string lang = pauseRowLanguage();
    const auto quitRow = std::find(ids.begin(), ids.end(), 2);
    const float rest = quitRow != ids.end() ? rows[static_cast<std::size_t>(quitRow - ids.begin())].gameRest : -1.0f;
    std::vector<mui::PopupRow> outRows;
    std::vector<int> outIds;
    for (int k = 0; k < it.n; ++k) {
        if (it.id[k] < 0) {
            mui::PopupRow r{it.id[k] == -1   ? pauseLoadLabel(lang)
                            : it.id[k] == -2 ? pauseSaveText::text("records_title")
                            : it.id[k] == -6 ? pauseSaveText::text("title_stats")
                            : it.id[k] == -4 ? pauseSaveText::text("skins_title")
                            : it.id[k] == -5 ? pauseSaveText::text("pause_photos")
                                             : pauseSaveText::text("ach_title")};
            r.gameFade = (l.animsSet ? (it.id[k] == -1   ? l.load.fade
                                        : it.id[k] == -2 ? l.records.fade
                                        : it.id[k] == -6 ? l.stats.fade
                                        : it.id[k] == -4 ? l.skins.fade
                                        : it.id[k] == -5 ? l.photos.fade
                                                         : l.achievements.fade)
                                     : ps2ptr<MenuPartParam>(quit)->fade) *
                         byte;
            r.gameRest = rest;
            outRows.push_back(r);
            outIds.push_back(it.id[k]);
            continue;
        }
        const auto at = std::find(ids.begin(), ids.end(), it.id[k]);
        if (at == ids.end())
            continue;
        mui::PopupRow r = rows[static_cast<std::size_t>(at - ids.begin())];
        if (it.id[k] == 2 && l.animsSet)
            r.gameFade = l.quit.fade * byte;
        outRows.push_back(r);
        outIds.push_back(it.id[k]);
    }
    rows = std::move(outRows);
    ids = std::move(outIds);
    sel = std::clamp(l.sel, 0, static_cast<int>(rows.size()) - 1);
}

// When the pause list opens.
// Name invented: not in the binary
inline void pauseListOpen() {
    auto& l = pauseSaveUi::pauseList();
    l.sel = 0;
    l.loadSelected = false;
    l.recordsSelected = false;
    l.statsSelected = false;
    l.achievementsSelected = false;
    l.skinsSelected = false;
    l.photosSelected = false;
    l.animsSet = false;
    l.reader.poll(true);
}

// After the pause menu's POST each frame (options_ui or colossus_records; dt as the POST took it): the cursor
// over the host list (its host rows included) from the menu's up / down, and the menu's own selection set to the
// item under it (Quit Game's id while on a host row), so decide sounds and dispatch as the menu does.
// Name invented: not in the binary
inline void pauseListAfterPost(std::uint32_t obj, std::uint32_t cls, std::uint32_t state, float dt) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    using namespace pauseSaveUi;
    itemMenuAfterPost(obj, cls, state);
    auto& l = pauseList();
    l.reader.poll(false);
    l.loadSelected = false;
    l.recordsSelected = false;
    l.statsSelected = false;
    l.achievementsSelected = false;
    l.skinsSelected = false;
    l.photosSelected = false;
    if (!pauseHostListOn())
        return;
    const std::uint32_t layerNo = pauseListLayerNo(obj);
    if (static_cast<std::int32_t>(layerNo) < 0)
        return;
    const std::uint32_t layer = clsObj->layers.addr + layerNo * 0x44u;
    const PauseItems it = pauseItems(layer, pauseLoadOffered(), pauseRecordsOffered(), pauseStatsOffered(),
                                     pauseAchievementsOffered(), pauseSkinsOffered(), pausePhotosOffered());
    if (it.n == 0)
        return;
    if (static_cast<std::uint32_t>(clsObj->selectLayer) == layerNo) {
        l.sel = std::clamp(l.sel, 0, it.n - 1);
        const std::uint32_t mask = clsObj->padEvent;
        if (state == 2) {
            if ((mask & ::manager::kMenuPadUp) != 0)
                l.sel = (l.sel + it.n - 1) % it.n;
            else if ((mask & ::manager::kMenuPadDown) != 0)
                l.sel = (l.sel + 1) % it.n;
        }
        const int id = it.id[l.sel] < 0 ? 2 : it.id[l.sel];
        MenuLayerRec* const lay = ps2ptr<MenuLayerRec>(layer);
        lay->selectFlags =
            (lay->selectFlags & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
            ((static_cast<std::uint32_t>(id) & ::manager::kSpriteSelectIdMask) << ::manager::kSpriteSelectIdShift);
        l.loadSelected = it.id[l.sel] == -1;
        l.recordsSelected = it.id[l.sel] == -2;
        l.statsSelected = it.id[l.sel] == -6;
        l.achievementsSelected = it.id[l.sel] == -3;
        l.skinsSelected = it.id[l.sel] == -4;
        l.photosSelected = it.id[l.sel] == -5;
    }
    if (it.quitAt < 0)
        return;
    const std::uint32_t quit = it.entry[it.quitAt];
    if (!l.animsSet && ps2ptr<MenuPartParam>(quit)->anim != 0) {
        rowAnimCopy(l.load, quit);
        rowAnimCopy(l.quit, quit);
        rowAnimCopy(l.records, quit);
        if (l.stats.node != 0)
            rowAnimCopy(l.stats, quit);
        rowAnimCopy(l.achievements, quit);
        rowAnimCopy(l.skins, quit);
        rowAnimCopy(l.photos, quit);
        l.animsSet = true;
    }
    if (!l.animsSet)
        return;
    const bool listSelected = static_cast<std::uint32_t>(clsObj->selectLayer) == layerNo &&
                              (ps2ptr<MenuLayerRec>(layer)->selectFlags & ::manager::kSpriteSelectModeMask) == 0;
    rowAnimStep(l.load, listSelected && l.loadSelected, dt);
    rowAnimStep(l.records, listSelected && l.recordsSelected, dt);
    if (l.stats.node == 0 && pauseStatsOffered()) {  // off, no node: the arena stays as it is without the row
        l.stats.node = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x20, 0x10));
        rowAnimCopy(l.stats, quit);
    }
    if (l.stats.node != 0)
        rowAnimStep(l.stats, listSelected && l.statsSelected, dt);
    rowAnimStep(l.achievements, listSelected && l.achievementsSelected, dt);
    rowAnimStep(l.skins, listSelected && l.skinsSelected, dt);
    rowAnimStep(l.photos, listSelected && l.photosSelected, dt);
    rowAnimStep(l.quit, listSelected && it.id[std::clamp(l.sel, 0, it.n - 1)] == 2, dt);
}

// Decide on the pause list lands on Load.
// Name invented: not in the binary
inline bool pauseListLoadSelected() {
    return optionsUiEnabled() && pauseSaveUi::pauseList().loadSelected;
}

// ... on Records, Stats, Achievements, Skins or Photos: pauseMenuMainSelect's branch for a host page; recordsOpenPause
// opens the right one.
// Name invented: not in the binary
inline bool pauseListRecordsSelected() {
    const auto& l = pauseSaveUi::pauseList();
    return (pauseSaveUi::pauseRecordsOffered() && l.recordsSelected) ||
           (pauseSaveUi::pauseStatsOffered() && l.statsSelected) ||
           (pauseSaveUi::pauseAchievementsOffered() && l.achievementsSelected) ||
           (pauseSaveUi::pauseSkinsOffered() && l.skinsSelected) ||
           (pauseSaveUi::pausePhotosOffered() && l.photosSelected);
}

// ... on Photos.
// Name invented: not in the binary
inline bool pauseListPhotosSelected() {
    return pauseSaveUi::pausePhotosOffered() && pauseSaveUi::pauseList().photosSelected;
}

// ... on Skins.
// Name invented: not in the binary
inline bool pauseListSkinsSelected() {
    return pauseSaveUi::pauseSkinsOffered() && pauseSaveUi::pauseList().skinsSelected;
}

// ... on Stats.
// Name invented: not in the binary
inline bool pauseListStatsSelected() {
    return pauseSaveUi::pauseStatsOffered() && pauseSaveUi::pauseList().statsSelected;
}

// ... on Achievements.
// Name invented: not in the binary
inline bool pauseListAchievementsSelected() {
    return pauseSaveUi::pauseAchievementsOffered() && pauseSaveUi::pauseList().achievementsSelected;
}

// One pause-list draw (options_ui or colossus_records): Quit Game moves down for the host rows, the original button
// hints on the list's right are hidden, and the menu's cursor is hidden while on a host row (pauseListDraw
// draws it there).
struct PauseListLayout {
    static constexpr int kMaxHidden = 48;
    std::uint32_t layer = 0, cls = 0;
    bool redrawn = false;  // the class DRAW redraws the list (alertRedrawBegin), host rows and all
    pauseSaveUi::PauseItems items;
    std::uint32_t quitRec = 0;
    float quitY = 0.0f;
    std::uint32_t quitEntry = 0;  // Quit Game's part entry, its fade the row anim's while drawn
    float quitFade = 0.0f;
    std::uint32_t cursor = 0;
    bool popup = false;  // the Quit Game question (or the bonus items) is over the list
    ::manager::menuui::MouseRow popupBox;
    int hiddenN = 0;
    std::uint32_t hidden[kMaxHidden] = {};
    std::uint32_t hiddenFlags[kMaxHidden] = {};
    std::string loadLabel, loadLang;
    float loadLineH = 0.0f, loadY = 0.0f, loadX = 0.0f;  // the label's line height, centre y and left x (layer)
    std::string recordsLabel, statsLabel, achievementsLabel, skinsLabel, photosLabel;
    float recordsLineH = 0.0f, recordsY = 0.0f, recordsX = 0.0f;
    float statsLineH = 0.0f, statsY = 0.0f, statsX = 0.0f;
    float achievementsLineH = 0.0f, achievementsY = 0.0f, achievementsX = 0.0f;
    float skinsLineH = 0.0f, skinsY = 0.0f, skinsX = 0.0f;
    float photosLineH = 0.0f, photosY = 0.0f, photosX = 0.0f;
    int movedN = 0;  // the window's parts moved or stretched to wrap the Load row
    std::uint32_t moved[kMaxHidden] = {};
    float movedX[kMaxHidden] = {}, movedY[kMaxHidden] = {}, movedScaleX[kMaxHidden] = {}, movedScaleY[kMaxHidden] = {};
};

// Name invented: not in the binary
inline PauseListLayout pauseListLayoutBegin(std::uint32_t obj, std::uint32_t cls) {
    using namespace pauseSaveUi;
    PauseListLayout l;
    l.layer = pauseListLayer(obj, cls);
    l.cls = cls;
    if (l.layer == 0 || (ps2ptr<MenuLayerRec>(l.layer)->state & ::manager::kSpriteLayerStateMask) == 0)
        return PauseListLayout{};
    // A redrawn list takes the host legend whether or not it has host rows.
    float redrawnBox[4];
    l.redrawn = mui::alertExtent(cls, l.layer, redrawnBox);
    if (!l.redrawn && !pauseHostListOn())
        return PauseListLayout{};
    l.items = pauseItems(l.layer, pauseLoadOffered(), pauseRecordsOffered(), pauseStatsOffered(),
                         pauseAchievementsOffered(), pauseSkinsOffered(), pausePhotosOffered());
    l.cursor = cursorEntry(l.layer);
    l.popup = popupExtent(cls, l.layer, l.popupBox);
    if (l.redrawn)
        return l;
    auto hide = [&](std::uint32_t rec) {
        if (l.hiddenN == PauseListLayout::kMaxHidden)
            return;
        l.hidden[l.hiddenN] = rec;
        l.hiddenFlags[l.hiddenN] = ps2ptr<MenuPartDef>(rec)->flags;
        ++l.hiddenN;
        ps2ptr<MenuPartDef>(rec)->flags = ps2ptr<MenuPartDef>(rec)->flags | ::manager::kMenuPartHidden;
    };
    if (l.items.quitAt >= 0) {
        const std::uint32_t quit = l.items.entry[l.items.quitAt];
        l.quitRec = W(quit);
        l.quitY = ps2ptr<MenuPartDef>(l.quitRec)->posY;
        ps2ptr<MenuPartDef>(l.quitRec)->posY = l.items.y[l.items.quitAt];
        if (pauseList().animsSet) {
            l.quitEntry = quit;
            l.quitFade = ps2ptr<MenuPartParam>(quit)->fade;
            ps2ptr<MenuPartParam>(quit)->fade = pauseList().quit.fade;
        }
    }
    // The hints: button pictures, and the items' font page, right of the items.
    std::uint32_t itemTex = 0;
    ::manager::Sprite* const spr = static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    const auto sp = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spr)));
    auto texOf = [&](std::uint32_t entry) {
        ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(entry));
        return static_cast<std::uint32_t>(spr->texture);
    };
    for (int k = 0; k < l.items.n && itemTex == 0; ++k)
        if (l.items.entry[k] != 0)
            itemTex = texOf(l.items.entry[k]);
    for (std::int32_t i = 0;
         i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(l.layer)->state >> ::manager::kSpriteLayerPartCountShift) &
                                       ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t e = ps2ptr<MenuLayerRec>(l.layer)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t r = W(e);
        const std::uint32_t rf = ps2ptr<MenuPartDef>(r)->flags;
        if ((rf & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor | ::manager::kMenuPartSelectable)) != 0 ||
            ps2ptr<MenuPartDef>(r)->posX <= l.items.right)
            continue;
        const std::uint32_t tex = texOf(e);
        if (tex != 0 &&
            (tex == itemTex || ::manager::textmenu::hashForTexture(tex) == ::manager::textmenu::kButtonIconSet))
            hide(r);
    }
    ::kernel::iosFree(spr);
    if ((pauseList().loadSelected || pauseList().recordsSelected || pauseList().statsSelected ||
         pauseList().achievementsSelected || pauseList().skinsSelected || pauseList().photosSelected) &&
        l.cursor != 0)
        hide(W(l.cursor));
    // The window (a nine-part frame around the items) grows to wrap the host rows: their rows taller (its
    // stretched middle row taller, its bottom row lower) and, when a host row's label runs past it, wider by as
    // much, keeping its left margin on the right (its stretched middle column wider, its right column further
    // right).
    if (l.items.hostN > 0) {
        const std::uint32_t ref = l.items.entry[l.items.quitAt];
        l.loadLang = pauseRowLanguage();
        auto style = [&](int at, float& lineH, float& y, float& x) {
            if (!pauseRowTextStyle(l.items, ref, l.items.y[at], ps2ptr<MenuLayerRec>(l.layer)->posX,
                                   ps2ptr<MenuLayerRec>(l.layer)->posY + savePageLayerYOff(l.layer), l.loadLang, lineH,
                                   y, x)) {
                lineH = l.items.lineH;
                y = l.items.y[at];
                x = l.items.left;
            }
        };
        if (l.items.loadAt >= 0) {
            l.loadLabel = pauseLoadLabel(l.loadLang);
            style(l.items.loadAt, l.loadLineH, l.loadY, l.loadX);
        }
        if (l.items.recordsAt >= 0) {
            l.recordsLabel = pauseSaveText::text("records_title");
            style(l.items.recordsAt, l.recordsLineH, l.recordsY, l.recordsX);
        }
        if (l.items.statsAt >= 0) {
            l.statsLabel = pauseSaveText::text("title_stats");
            style(l.items.statsAt, l.statsLineH, l.statsY, l.statsX);
        }
        if (l.items.achievementsAt >= 0) {
            l.achievementsLabel = pauseSaveText::text("ach_title");
            style(l.items.achievementsAt, l.achievementsLineH, l.achievementsY, l.achievementsX);
        }
        if (l.items.skinsAt >= 0) {
            l.skinsLabel = pauseSaveText::text("skins_title");
            style(l.items.skinsAt, l.skinsLineH, l.skinsY, l.skinsX);
        }
        if (l.items.photosAt >= 0) {
            l.photosLabel = pauseSaveText::text("pause_photos");
            style(l.items.photosAt, l.photosLineH, l.photosY, l.photosX);
        }
        std::uint32_t frame[PauseListLayout::kMaxHidden];
        int frameN = 0;
        float midY = 0.0f, midH = 0.0f, midX = 0.0f, midW = 0.0f, frameL = 1e9f, frameR = -1e9f;
        constexpr float kMargin = 40.0f;
        for (std::int32_t i = 0; i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(l.layer)->state >>
                                                                ::manager::kSpriteLayerPartCountShift) &
                                                               ::manager::kSpriteLayerPartCountMask) &&
                                 frameN < PauseListLayout::kMaxHidden;
             ++i) {
            const std::uint32_t e = ps2ptr<MenuLayerRec>(l.layer)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
            const std::uint32_t r = W(e);
            float w = 0.0f, h = 0.0f;
            mui::partSize(e, w, h);
            if ((ps2ptr<MenuPartDef>(r)->flags &
                 (::manager::kMenuPartHidden | ::manager::kMenuPartCursor | ::manager::kMenuPartSelectable)) != 0 ||
                ps2ptr<MenuPartDef>(r)->posX - w * 0.5f > l.items.right + kMargin ||
                ps2ptr<MenuPartDef>(r)->posX + w * 0.5f < l.items.left - kMargin ||
                ps2ptr<MenuPartDef>(r)->posY + h * 0.5f < l.items.y[0] - l.items.pitch ||
                ps2ptr<MenuPartDef>(r)->posY - h * 0.5f > l.items.y[l.items.n - 1] + l.items.pitch)
                continue;
            frame[frameN++] = r;
            frameL = std::min(frameL, ps2ptr<MenuPartDef>(r)->posX - w * 0.5f);
            frameR = std::max(frameR, ps2ptr<MenuPartDef>(r)->posX + w * 0.5f);
            if (std::abs(ps2ptr<MenuPartDef>(r)->scaleY) > 1.0f && h > midH) {
                midH = h;
                midY = ps2ptr<MenuPartDef>(r)->posY;
            }
            if (std::abs(ps2ptr<MenuPartDef>(r)->scaleX) > 1.0f && w > midW) {
                midW = w;
                midX = ps2ptr<MenuPartDef>(r)->posX;
            }
        }
        const float labelW = std::max(
            {l.items.loadAt >= 0 ? mui::textWidth(l.loadLabel, l.loadLineH, l.loadLang) : 0.0f,
             l.items.statsAt >= 0 ? mui::textWidth(l.statsLabel, l.statsLineH, l.loadLang) : 0.0f,
             std::max(
                 l.items.recordsAt >= 0 ? mui::textWidth(l.recordsLabel, l.recordsLineH, l.loadLang) : 0.0f,
                 std::max(l.items.achievementsAt >= 0
                              ? mui::textWidth(l.achievementsLabel, l.achievementsLineH, l.loadLang)
                              : 0.0f,
                          std::max(l.items.skinsAt >= 0 ? mui::textWidth(l.skinsLabel, l.skinsLineH, l.loadLang) : 0.0f,
                                   l.items.photosAt >= 0 ? mui::textWidth(l.photosLabel, l.photosLineH, l.loadLang)
                                                         : 0.0f)))});
        const float labelX = l.items.loadAt >= 0           ? l.loadX
                             : l.items.recordsAt >= 0      ? l.recordsX
                             : l.items.statsAt >= 0        ? l.statsX
                             : l.items.achievementsAt >= 0 ? l.achievementsX
                             : l.items.skinsAt >= 0        ? l.skinsX
                                                           : l.photosX;
        const float dx =
            labelW > 0.0f && midW > 0.0f ? std::max(0.0f, labelX + labelW + (l.items.left - frameL) - frameR) : 0.0f;
        const float grow = l.items.pitch * static_cast<float>(l.items.hostN);
        for (int k = 0; k < frameN && midH > 0.0f && l.movedN < PauseListLayout::kMaxHidden; ++k) {
            const std::uint32_t r = frame[k];
            const float x = ps2ptr<MenuPartDef>(r)->posX, y = ps2ptr<MenuPartDef>(r)->posY,
                        sx = ps2ptr<MenuPartDef>(r)->scaleX, sy = ps2ptr<MenuPartDef>(r)->scaleY;
            const bool midRow = std::abs(y - midY) < 0.5f && std::abs(sy) > 1.0f;
            const bool midCol = dx > 0.0f && std::abs(x - midX) < 0.5f && std::abs(sx) > 1.0f;
            const bool rightCol = dx > 0.0f && x > midX + 0.5f;
            if (!midRow && y <= midY && !midCol && !rightCol)
                continue;
            l.moved[l.movedN] = r;
            l.movedX[l.movedN] = x;
            l.movedY[l.movedN] = y;
            l.movedScaleX[l.movedN] = sx;
            l.movedScaleY[l.movedN] = sy;
            ++l.movedN;
            if (midRow) {
                ps2ptr<MenuPartDef>(r)->scaleY = sy * (midH + grow) / midH;
                ps2ptr<MenuPartDef>(r)->posY = y + grow * 0.5f;
            } else if (y > midY) {
                ps2ptr<MenuPartDef>(r)->posY = y + grow;
            }
            if (midCol) {
                ps2ptr<MenuPartDef>(r)->scaleX = sx * (midW + dx) / midW;
                ps2ptr<MenuPartDef>(r)->posX = x + dx * 0.5f;
            } else if (rightCol) {
                ps2ptr<MenuPartDef>(r)->posX = x + dx;
            }
        }
    }
    return l;
}

// The host rows' labels and the cursor beside the selected one, and the legend line (not while a page with its own
// is over the list: the Item page, the load screen, Skins, Records, Stats, Achievements, the photo album).
// Name invented: not in the binary
inline void pauseListRowsDraw(const PauseListLayout& l) {
    using namespace pauseSaveUi;
    if (l.layer == 0)
        return;
    float window[4] = {1e9f, 1e9f, -1e9f, -1e9f};
    {
        // The window as drawn: its shown parts, or the host redraw's own layout of it.
        const float ox = ps2ptr<MenuLayerRec>(l.layer)->posX,
                    oy = ps2ptr<MenuLayerRec>(l.layer)->posY + savePageLayerYOff(l.layer);
        for (std::int32_t i = 0; i < static_cast<std::int32_t>((ps2ptr<MenuLayerRec>(l.layer)->state >>
                                                                ::manager::kSpriteLayerPartCountShift) &
                                                               ::manager::kSpriteLayerPartCountMask);
             ++i) {
            const std::uint32_t e = ps2ptr<MenuLayerRec>(l.layer)->parts.addr + static_cast<std::uint32_t>(i) * 28u;
            if ((ps2ptr<MenuPartDef>(W(e))->flags &
                 (::manager::kMenuPartHidden | ::manager::kMenuPartCursor | ::manager::kMenuPartSelectable)) != 0)
                continue;
            float w = 0.0f, h = 0.0f;
            mui::partSize(e, w, h);
            const float x = ox + ps2ptr<MenuPartDef>(W(e))->posX, y = oy + ps2ptr<MenuPartDef>(W(e))->posY;
            window[0] = std::min(window[0], x - w * 0.5f);
            window[1] = std::min(window[1], y - h * 0.5f);
            window[2] = std::max(window[2], x + w * 0.5f);
            window[3] = std::max(window[3], y + h * 0.5f);
        }
        float redrawn[4];
        if (l.redrawn && mui::alertExtent(l.cls, l.layer, redrawn))
            std::copy(redrawn, redrawn + 4, window);
        if (window[1] < 1e8f)
            pausePageTop() = window[1] + kBelowPauseList;
    }
    const float alpha = std::clamp(ps2ptr<MenuLayerRec>(l.layer)->fade, 0.0f, 1.0f);
    if (alpha <= 0.0f)
        return;
    if (!::kernel::platform::hostMenuOwnsMouse())
        ::kernel::touchpad::menuList(window);
    const float ox = ps2ptr<MenuLayerRec>(l.layer)->posX,
                oy = ps2ptr<MenuLayerRec>(l.layer)->posY + savePageLayerYOff(l.layer);
    float fade = alpha;
    if (((ps2ptr<MenuLayerRec>(l.layer)->state >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
        (ps2ptr<MenuLayerRec>(l.layer)->selectFlags & ::manager::kSpriteSelectCountMask) != 0)
        fade = alpha * 0.85f;  // spriteMenuDrawLayer's dim
    const mui::DrawCtx c = ctxFor(l.layer, fade, l.cursor);
    if (l.items.quitAt >= 0 && !l.redrawn) {
        const std::uint32_t quit = l.items.entry[l.items.quitAt];
        const std::uint32_t ink = mui::partInk(quit, 0xFFFFFFu);
        auto row = [&](int at, const std::string& label, float lineH, float ty, float tx, const RowAnim& anim,
                       bool selected) {
            if (at < 0)
                return;
            const float y = oy + l.items.y[at];
            // As spriteMenuDrawLayer draws a part: its fade times its entry's alpha byte (0x80 opaque).
            const float rowAlpha = (pauseList().animsSet ? anim.fade : ps2ptr<MenuPartParam>(quit)->fade) *
                                   static_cast<float>(static_cast<std::uint8_t>(
                                       static_cast<std::int32_t>(ps2ptr<MenuPartParam>(quit)->alpha))) /
                                   128.0f;
            mui::drawText(label, ox + tx, oy + ty, lineH, ink, mui::Align::Left, rowAlpha, c, l.loadLang);
            if (selected && l.cursor != 0) {
                float cw = 0.0f, ch = 0.0f;
                mui::partSize(l.cursor, cw, ch);
                mui::drawPart(l.cursor, ox + l.items.left - cw * 0.5f, y, 1.0f, c);
            }
        };
        row(l.items.loadAt, l.loadLabel, l.loadLineH, l.loadY, l.loadX, pauseList().load, pauseList().loadSelected);
        row(l.items.recordsAt, l.recordsLabel, l.recordsLineH, l.recordsY, l.recordsX, pauseList().records,
            pauseList().recordsSelected);
        row(l.items.statsAt, l.statsLabel, l.statsLineH, l.statsY, l.statsX, pauseList().stats,
            pauseList().statsSelected);
        row(l.items.achievementsAt, l.achievementsLabel, l.achievementsLineH, l.achievementsY, l.achievementsX,
            pauseList().achievements, pauseList().achievementsSelected);
        row(l.items.skinsAt, l.skinsLabel, l.skinsLineH, l.skinsY, l.skinsX, pauseList().skins,
            pauseList().skinsSelected);
        row(l.items.photosAt, l.photosLabel, l.photosLineH, l.photosY, l.photosX, pauseList().photos,
            pauseList().photosSelected);
    }
    std::vector<mui::LegendItem> items = {confirmItem(), backItem()};
    const std::uint32_t overLayer = popupOver(l.cls, l.layer);
    const std::uint32_t ink = mui::partInk(l.items.n > 0 ? l.items.entry[0] : 0, 0xFFFFFFu);
    if (overLayer != 0)
        mui::drawLegend(items, kLegendY, ink, ctxFor(overLayer, mui::layerDrawAlpha(overLayer), 0));
    const bool popupItems = l.popup && overLayer == 0;
    const bool pad = mui::padShown();
    if (!popupItems && pad) {
        items.push_back({mui::LegendAction::Custom, pauseSaveText::text("pause_legend_map_move"), {"ANALOG_L"}});
        items.push_back({mui::LegendAction::Custom, pauseSaveText::text("pause_legend_zoom"), {"ANALOG_R"}});
    } else if (!popupItems) {
        namespace kb = ::kernel::bindings;
        mui::LegendItem move{mui::LegendAction::Custom, pauseSaveText::text("pause_legend_map_move"), {}};
        for (const int a : {kb::kForward, kb::kLeft, kb::kBack, kb::kRight})
            if (const std::string t = mui::inputToken(kb::keyBinding(a)); !t.empty())
                move.tokens.push_back(t);
        items.push_back(move);
        // The wheel zooms only with options_ui (pauseMapZoomStick); without it the camera keys hold the stick.
        mui::LegendItem zoom{mui::LegendAction::Custom, pauseSaveText::text("pause_legend_zoom"), {}};
        if (optionsUiEnabled())
            zoom.tokens = {"WHEEL_UP", "WHEEL_DOWN"};
        else
            for (const int a : {kb::kCameraUp, kb::kCameraDown})
                if (const std::string t = mui::inputToken(kb::keyBinding(a)); !t.empty())
                    zoom.tokens.push_back(t);
        if (!zoom.tokens.empty())
            items.push_back(zoom);
    }
    const float listAlpha = fade * (1.0f - popupFade(overLayer));
    if (listAlpha > 0.0f && !itemMenuPauseOpen() && !pauseLoadMode() && !skinsWindowIsOpen() && !recordsPauseOpen() &&
        !statsPauseOpen() && !achievementsPauseOpen())
        mui::drawLegend(items, kLegendY, ink, ctxFor(l.layer, listAlpha, l.cursor));
}

// After the menu's draw: the host pages that run in the pause, the list's host rows, then the Skins window and the Item
// page over them.
// Name invented: not in the binary
inline void pauseListDraw(const PauseListLayout& l) {
    recordsPauseFrame();
    statsPauseFrame();
    achievementsPauseFrame();
    photoAlbumPauseFrame();
    pauseListRowsDraw(l);
    skinsWindowPauseFrame();
    itemMenuPauseDraw();
}

// Name invented: not in the binary
inline void pauseListLayoutEnd(const PauseListLayout& l) {
    using namespace pauseSaveUi;
    using ::kernel::ps2mem::ps2ptr;
    if (l.quitRec != 0)
        ps2ptr<MenuPartDef>(l.quitRec)->posY = l.quitY;
    if (l.quitEntry != 0)
        ps2ptr<MenuPartParam>(l.quitEntry)->fade = l.quitFade;
    for (int k = l.hiddenN - 1; k >= 0; --k)
        ps2ptr<MenuPartDef>(l.hidden[k])->flags = l.hiddenFlags[k];
    for (int k = 0; k < l.movedN; ++k) {
        ps2ptr<MenuPartDef>(l.moved[k])->posX = l.movedX[k];
        ps2ptr<MenuPartDef>(l.moved[k])->posY = l.movedY[k];
        ps2ptr<MenuPartDef>(l.moved[k])->scaleX = l.movedScaleX[k];
        ps2ptr<MenuPartDef>(l.moved[k])->scaleY = l.movedScaleY[k];
    }
}

namespace pauseSaveUi {
// One frame of a segment wait: waitHost's pause menu drawn as pauseMenuScript's loop draws it, then the yield.
inline void segmentWaitFrame() {
    const WaitHost h = waitHost();
    if (h.obj != 0 && h.cls != 0) {
        const PauseListLayout layout = pauseListLayoutBegin(h.obj, h.cls);
        aomcc_spriteMenu_execDraw(ps2ptr<::manager::SpriteMenuClass>(h.cls)->drawFunc, h.obj);
        pauseListDraw(layout);
        pauseListLayoutEnd(layout);
    }
    ::gamecore::scrRun();
}

// The caption line st_dispcaption drew last: its table's status cell, its DL layer and its fade.
struct CaptionLegendNote {
    std::uint32_t statusCell = 0, layer = 0;
    float alpha = 0.0f;
};
inline CaptionLegendNote& captionLegendNote() {
    static CaptionLegendNote n;
    return n;
}
}  // namespace pauseSaveUi

// st_dispcaption, each frame it draws its line (node: its table's node): the strongest line of the table.
// Name invented: not in the binary
inline void aom_captionLineDrawn(std::uint32_t node, std::uint32_t layer, float alpha) {
    pauseSaveUi::CaptionLegendNote& n = pauseSaveUi::captionLegendNote();
    const std::uint32_t cell = ::kernel::ps2mem::ps2ptr<std::uint32_t>(node)[2];
    if (cell != n.statusCell || alpha >= n.alpha)
        n = {cell, layer, alpha};
}

// st_gameflow's wait on each first-clear caption after the ending (statusCell: the table's): the legend line of an
// OK popup, as the caption goes on at the menu's decide or cancel, on the caption's layer at its fade.
// Name invented: not in the binary
inline void aom_endingCaptionLegend(std::uint32_t statusCell) {
    namespace mui = ::manager::menuui;
    pauseSaveUi::CaptionLegendNote& n = pauseSaveUi::captionLegendNote();
    const pauseSaveUi::CaptionLegendNote shown = n;
    n = {};
    if (!optionsUiEnabled() || shown.statusCell != statusCell || shown.alpha <= 0.0f)
        return;
    mui::DrawCtx c;
    c.dl = shown.layer;
    c.alpha = std::min(shown.alpha, 1.0f);
    mui::drawLegend({pauseSaveUi::confirmItem()}, pauseSaveUi::kLegendY, 0xFFFFFFu, c);
}

}  // namespace gamecore

#include "item_menu_backend.h"
