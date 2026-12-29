#pragma once
// The New Game popup (PC upgrade, settings player_character and skins): New
// Game's decide opens one popup of Difficulty (once the game is cleared), Character (with a character installed,
// characters/<name>/overlay.txt beside the exe) and Agro (with a coat besides Normal earned), each row only with two or
// more values (ui/new_game_popup_backend.h); with no row there is no popup and New Game starts as the original does.
// The title list, the logo and the copyright fade out before it and back in after it. Start saves player_character,
// switches the virtual disc's character slots at once (NicoOverlay::switchCharacter), gives the copy of the disc header
// the sheet file system read at boot (sheetFsLoadIndexTables) the changed pairs and rewrites the voice bank in SPU2
// RAM when it changed, sets the coat New Game starts with, then New Game goes on as its own decide does (Hard Mode's
// with Hard); Back returns with nothing changed. A title list of the host's (titleListOpen: the Co-op list,
// ui/title_coop_backend.h) is drawn on Bonus Material's list layer.
#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "../../kernel/io/character_voice_backend.h"
#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/io/skins_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/sound/spu2_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/sprite_menu_mouse_backend.h"
#include "menu_fade_backend.h"
#include "new_game_carry_backend.h"
#include "new_game_popup_backend.h"
#include "options_ui_strings.h"
#include "pause_save_ui_backend.h"
#include "skins_record_backend.h"

extern "C" int32_t sheetFsLanguageCode;

namespace manager {
inline int32_t mcGetGameClearFlag();  // save/mc_game_clear_flag.h
}

namespace gamecore {

inline void gStatUnloadPlayerChara();             // gamestat/gstat_player_chara.h
inline void gStatLoadPlayerChara(int32_t param);  // same
inline void title_newfile();                      // ui/title_menu_items.h
inline void title_newfile_hard();                 // same
inline bool aom_skinsCoatEarned(int c);           // link/bridges/agro_coat.h
inline bool aom_skinsCoatChoose(int c);           // same
inline void aom_skinsCardCoatsRescan();           // same
inline bool titleExitOpen();                      // ui/title_exit_backend.h

// A slot of the title list as it is drawn, on screen (titleListSlot, ui/title_coop_backend.h).
struct TitleSlot {
    std::uint32_t entry = 0;  // the row's part entry
    float rowY = 0.0f, artLeft = 0.0f, bandLeft = 0.0f, bandRight = 0.0f, pitch = 0.0f;
    float lineH = 0.0f, textX = 0.0f, textY = 0.0f;
    std::uint32_t ink = 0xFFFFFFu;
    std::string lang;
    bool styled = false;
};
inline bool titleListSlot(std::uint32_t cls, int k, TitleSlot& o);
inline int titleListSlots(std::uint32_t cls);

namespace titleChar {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using pauseSaveUi::F;
using pauseSaveUi::W;

constexpr std::uint32_t kMenuLayer = cell::gamecore::titleMenuLayer;  // the title list's layer number (titlemenu)
constexpr std::uint32_t kBonusState = cell::gamecore::titleBonusState;
constexpr std::uint32_t kTitleWaitTime = cell::gamecore::titleWaitTime;

struct State {
    std::uint32_t self = 0;
    std::vector<std::string> rows;  // characterChoices, read when the title shows and at each New Game
    std::uint32_t scannedAt = 0;
    bool open = false;   // a host list is up on TITLE_LAYOUT3
    bool owned = false;  // TITLE_LAYOUT3 shows that list (open, or fading out after it)
    int choice = 0;      // the cursor over that list
    mui::MenuInputReader reader;
    // The New Game popup, what its Start and its Back go on to, and which of its rows are which (-1: not shown).
    ngPopup::OnePlayer popup;
    std::uint32_t popupSelf = 0;
    void (*popupGo)(std::uint32_t self, bool hard) = nullptr;
    void (*popupBack)(std::uint32_t self) = nullptr;
    int rowDiff = -1, rowChar = -1, rowCoat = -1, rowCarry = -1;
    // The Keep Progress From row (new_game_plus): the cleared saves, the one picked (-1: None) and their list.
    std::vector<ngCarry::Save> carrySaves;
    int carry = -1;
    ngCarry::List carryList;
    std::string popupTitle;
    std::vector<int> coats;            // the Agro row's values, agro_coat::Coat numbers
    Uint32 hiddenAt = 0;               // when the lists under the popup were told to fade out
    std::uint32_t waitLayers[2] = {};  // the layers the popup waits to fade out
    bool playerKnown = false;
    std::string playerFor;  // the character the loaded player segments (182-185) were read as
    int hiddenN = 0;        // TITLE_LAYOUT3's item parts, their fades kept while the menu draws them unseen
    std::uint32_t hidden[8] = {};
    float hiddenFade[8] = {};
    int sizedFrames = 0;  // frames TITLE_LAYOUT3's items were drawn for the font text since the list opened
    // TITLE_LAYOUT3's rows moved onto the title list's slots while the menu draws them, put back after it.
    int movedN = 0;
    std::uint32_t movedRec[8] = {};
    float movedX[8] = {}, movedY[8] = {};
    // The host list (titleListOpen): its rows' text, and what a choice does.
    std::vector<std::string> labels;
    void (*choose)(std::uint32_t self, int choice) = nullptr;
};
inline State& state() {
    static State s;
    return s;
}

inline void rescan(State& s) {
    s.rows = characterChoices();
    s.scannedAt = SDL_GetTicks();
}
inline bool offered() {
    return state().rows.size() > 1;
}

// The row's text in the menu text language (options_ui_strings.h), English when that cell is empty.
inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}
inline std::string current() {
    const std::string& c = ::kernel::nicoOverlay().character;
    return c.empty() ? std::string("wander") : c;
}

inline std::uint32_t listLayerNo() {
    return W(kMenuLayer);
}
// TITLE_LAYOUT3, Bonus Material's list (title_bonus): its layer number, -1 when the menu has none.
constexpr std::uint32_t kLayout3 = cell::gamecore::strTitleLayout3;  // "TITLE_LAYOUT3"
inline std::int32_t bonusLayerNo(std::uint32_t self) {
    return ::manager::SpriteMenuGetLayerNoByHashWithoutErrorCheck(
        ps2ptr<void>(self), ::kernel::MakeStrHashValue(ps2ptr<const char>(kLayout3)));
}
inline std::uint32_t bonusLayer(std::uint32_t self, std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::int32_t n = bonusLayerNo(self);
    return n < 0 ? 0u : clsObj->layers.addr + static_cast<std::uint32_t>(n) * 0x44u;
}
// The fade spriteMenuDrawLayer draws a layer's parts with: its own, dimmed while it is not the selected one.
inline float layerFade(std::uint32_t layer) {
    const float a = std::clamp(F(layer + 12), 0.0f, 1.0f);
    return ((W(layer + 8) >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
                   (W(layer + 0x38) & ::manager::kSpriteSelectCountMask) != 0
               ? a * 0.85f
               : a;
}

// The copy of the disc header's pairs the sheet file system keeps (sheetFsLoadIndexTables: the "stage"
// record, +0x14 its normal groups' 8-byte pairs, +0x18 a 40-byte row per tex group) takes the virtual disc's
// pairs at the header offsets the switch changed.
inline void refreshHeaderCopy(const std::vector<std::uint32_t>& offsets) {
    ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    const std::int32_t defs = sheetSegDefCount();
    const std::uint32_t table = W(cell::manager::sheetSegDefTable);
    std::uint32_t rec = 0;
    for (std::int32_t i = 0; i < defs && table != 0; ++i) {
        const std::uint32_t e = table + static_cast<std::uint32_t>(i) * 28u;
        if (W(e) != 0 && std::strcmp(ps2ptr<const char>(W(e)), "stage") == 0)
            rec = e;
    }
    if (rec == 0 || W(rec + 12) != o.grpCnt || W(rec + 16) != o.texGrpCnt) {
        std::fprintf(stderr, "[character] no header copy to update: the switch applies after a restart\n");
        return;
    }
    const std::uint32_t pairs = o.pairsOffset();
    // A stage segment already loaded keeps what it read: log those the switch reaches (stage data +0x10 is
    // its load count, stagemanager_loadstagecore).
    const std::int16_t* const segTable = ps2ptr<const std::int16_t>(W(rec + 8));
    for (std::int32_t seg = 0; seg < static_cast<std::int32_t>(W(rec + 4)); ++seg) {
        const std::uint16_t h = static_cast<std::uint16_t>(segTable[seg]);
        const std::uint32_t lo = (h & 0x8000u) ? pairs + 8u * o.grpCnt + 40u * (h & 0x7fffu) : pairs + 8u * h;
        const std::uint32_t hi = lo + ((h & 0x8000u) ? 40u : 8u);
        const bool reached =
            std::any_of(offsets.begin(), offsets.end(), [&](std::uint32_t at) { return at >= lo && at < hi; });
        const std::uint32_t* const sd = gcGetStageData(seg);
        if (reached && sd != nullptr && reinterpret_cast<const ::gamecore::StageData*>(sd)->refCount != 0)
            std::fprintf(stderr,
                         "[character] segment %d (%s %u) is loaded: it keeps the old character until loaded again\n",
                         seg, (h & 0x8000u) ? "tex" : "group", static_cast<unsigned>(h & 0x7fffu));
    }
    for (const std::uint32_t at : offsets) {
        std::uint8_t pair[8] = {};
        if (at < pairs || o.read(at, pair, 8) != 8)
            continue;
        const std::uint32_t rel = at - pairs;
        std::uint32_t dst = 0;
        if (rel < 8u * o.grpCnt)
            dst = W(rec + 20) + rel;
        else if (rel - 8u * o.grpCnt < 40u * o.texGrpCnt)
            dst = W(rec + 24) + (rel - 8u * o.grpCnt);
        if (dst != 0 && W(rec + 20) != 0)
            std::memcpy(ps2ptr<std::uint8_t>(dst), pair, 8);
    }
}

// com_v.bd as the virtual disc holds it in the language in force (character_voice_backend.h); empty when
// it cannot be read.
inline std::vector<std::uint8_t> voiceBank() {
    namespace ch = ::kernel::character;
    ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
    std::lock_guard<std::recursive_mutex> lock(o.mu);
    if (::kernel::nicoDisc().path.empty())
        return {};
    if (!o.haveHeader) {
        o.haveHeader = o.readHeader();
        o.nicoSize = ::kernel::nicoDisc().size();
    }
    if (!o.haveHeader || static_cast<std::uint32_t>(ch::kVoiceTex) >= o.texGrpCnt)
        return {};
    const std::uint32_t lang = static_cast<std::uint32_t>(std::clamp<std::int32_t>(sheetFsLanguageCode, 1, 5));
    std::uint32_t pair[2] = {};
    if (o.read(o.pairsOffset() + 8u * o.grpCnt + 40u * ch::kVoiceTex + 8u * (lang - 1u), pair, 8) != 8)
        return {};
    std::vector<std::uint8_t> blob(pair[1]);
    if (o.read(static_cast<std::uint64_t>(pair[0]) * 2048u, blob.data(), blob.size()) != blob.size())
        return {};
    size_t at = 0, n = 0;
    if (!ch::groupSubFileRange(blob.data(), blob.size(), ch::kVoiceFile, at, n))
        return {};
    return std::vector<std::uint8_t>(blob.begin() + static_cast<std::ptrdiff_t>(at),
                                     blob.begin() + static_cast<std::ptrdiff_t>(at + n));
}

// Segment 0 (tex group 0) is loaded once at boot and its banks sent to SPU2 RAM then, so a switch that
// changes com_v.bd writes the new bank over every copy of the old one there.
inline void swapVoiceBank(const std::vector<std::uint8_t>& from, const std::vector<std::uint8_t>& to) {
    namespace spu = ::kernel::spu2;
    if (from.empty() || from.size() != to.size() || from == to || from.size() > spu::kRamBytes)
        return;
    const std::uint8_t* const ram = spu::state().ram;
    int swapped = 0;
    for (std::uint32_t a = 0; a + from.size() <= spu::kRamBytes; a += 8)
        if (std::memcmp(ram + a, from.data(), from.size()) == 0) {
            spu::ramWrite(a, to.data(), static_cast<std::uint32_t>(to.size()));
            std::fprintf(stderr, "[character] %s: SPU2 0x%06x rewritten (%zu bytes)\n", ::kernel::character::kVoiceFile,
                         a, to.size());
            ++swapped;
        }
    if (swapped == 0)
        std::fprintf(stderr, "[character] %s is not in SPU2 RAM: the voice changes at the next start\n",
                     ::kernel::character::kVoiceFile);
}

// The virtual disc plays as `name` from now on: the header copy and the voice bank follow. player_character is not
// written.
inline void switchInForce(const std::string& name) {
    if (name == current())
        return;
    const std::vector<std::uint8_t> voice = voiceBank();
    refreshHeaderCopy(::kernel::nicoOverlay().switchCharacter(name));
    swapVoiceBank(voice, voiceBank());
}

// The list's rows, in order.
inline int rowCount(const State& s) {
    return static_cast<int>(s.labels.size());
}
// The title list's slot of the list's first row: its last row on the title list's last.
inline int firstSlot(std::uint32_t cls, int rows) {
    return std::max(0, titleListSlots(cls) - rows);
}

// The popup's starting row: player_character's character, Wander when that one is not on the list.
inline int startRow(const State& s) {
    const std::string want = ::kernel::NicoOverlay::characterSetting();
    const auto at = std::find(s.rows.begin(), s.rows.end(), want.empty() ? std::string("wander") : want);
    return at == s.rows.end() ? 0 : static_cast<int>(at - s.rows.begin());
}

constexpr std::uint32_t kPopupDl = 15;  // the highest sprite priority: over the title list's letters

// The popups' frame on the title: the title menu's window parts and list cursor, over the title list's letters.
inline mui::DrawCtx popupCtx(std::uint32_t cls, float alpha) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    const std::uint32_t cursor = pauseSaveUi::cursorEntry(clsObj->layers.addr + listLayerNo() * 0x44u);
    mui::DrawCtx c;
    c.dl = kPopupDl;
    c.alpha = alpha;
    c.window = mui::windowParts(cls);
    c.cursor = [cursor, alpha](float x, float y, float a, bool flip, float scale) {
        mui::DrawCtx k;
        k.dl = kPopupDl;
        k.alpha = alpha;
        mui::drawPart(cursor, x, y, a, k, flip ? -scale : scale, scale);
    };
    c.valueArrow = mui::valueTriangleFor(cursor, kPopupDl, alpha);
    return c;
}

inline void drawCharacterPopup(State& s, std::uint32_t cls) {
    s.popup.draw(popupCtx(cls, 1.0f - s.carryList.alpha()), 0xFFFFFFu);
    if (s.carryList.isOpen())
        s.carryList.draw(popupCtx(cls, 1.0f), 0xFFFFFFu);
}

// TITLE_LOGO's layer number.
inline std::uint32_t logoLayerNo(std::uint32_t self) {
    return static_cast<std::uint32_t>(
        SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strTitleLogo))));
}
// A layer of the title menu has faded out (hidden, or its fade at 0).
inline bool layerGone(std::uint32_t self, std::uint32_t no) {
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self)));
    if (cls == 0 || no == 0xffffffffu)
        return true;
    const std::uint32_t layer = W(cls) + no * 0x44u;
    return (W(layer + 8) & ::manager::kSpriteLayerStateMask) == 0 || F(layer + 12) <= 0.0f;
}
// HOST CHOICE: the longest the popup waits for the lists under it to fade out.
constexpr Uint32 kHideWaitMs = 600;

// The lists under the popup fade out (the title list and the logo, as the Mods page hides them; the copyright note is
// drawn with the logo); the popup shows once they have.
inline void hideTitle(State& s, std::uint32_t self, bool list) {
    const std::uint32_t logo = logoLayerNo(self);
    if (list)
        SpriteMenuSetDispFlag(self, listLayerNo(), 0);
    SpriteMenuSetDispFlag(self, logo, 0);
    s.waitLayers[0] = list ? listLayerNo() : 0xffffffffu;
    s.waitLayers[1] = logo;
    s.hiddenAt = SDL_GetTicks();
}
// ... and back after it.
inline void showTitle(std::uint32_t self, bool list) {
    SpriteMenuSetDispFlag(self, logoLayerNo(self), 1);
    if (list) {
        SpriteMenuSetDispFlag(self, listLayerNo(), 1);
        SpriteMenuSetLayer(self, listLayerNo());
    }
}

// The popup's rows: Difficulty (with `difficulty`, once the game is cleared: Hard Mode is unlocked), Character (a
// second character installed) and Agro (skins, a coat besides Normal earned or held by a save on the card; only
// those coats), each only with two or more values, then Keep Progress From, apart (new_game_plus, one-player New
// Game, with a save of a cleared game; it shows with its one value). Character starts on player_character's, Agro on
// Normal.
inline std::vector<ngPopup::Row> popupRows(State& s, bool difficulty) {
    std::vector<ngPopup::Row> rows;
    s.rowDiff = s.rowChar = s.rowCoat = s.rowCarry = -1;
    s.coats.clear();
    s.carry = -1;
    s.carrySaves.clear();
    if (difficulty && ::kernel::platform::newGamePlus())
        s.carrySaves = ngCarry::scan();
    if (difficulty && (::manager::mcGetGameClearFlag() != 0 || !s.carrySaves.empty())) {
        s.rowDiff = static_cast<int>(rows.size());
        rows.push_back({text("ng_difficulty"), {text("records_mode_normal"), text("records_mode_hard")}, 0});
    }
    rescan(s);
    if (s.rows.size() > 1) {
        ngPopup::Row r{text("ng_character"), {}, startRow(s)};
        for (const std::string& c : s.rows)
            r.values.push_back(characterName(c));
        s.rowChar = static_cast<int>(rows.size());
        rows.push_back(r);
    }
    static const char* const kCoatKeys[4] = {"skins_coat_normal", "skins_coat_brown", "skins_coat_white",
                                             "skins_coat_ico"};
    aom_skinsCardCoatsRescan();
    ngPopup::Row coat{text("ng_agro"), {}, 0};
    for (int c = 0; c < 4; ++c)
        if (c == 0 || aom_skinsCoatEarned(c)) {
            s.coats.push_back(c);
            coat.values.push_back(text(kCoatKeys[c]));
        }
    if (::kernel::platform::skins() && coat.values.size() > 1) {
        s.rowCoat = static_cast<int>(rows.size());
        rows.push_back(coat);
    }
    if (!s.carrySaves.empty()) {
        s.rowCarry = static_cast<int>(rows.size());
        rows.push_back({text("ng_carry_over"), {text("ng_carry_nothing")}, 0, true, ngPopup::kStartGap});
    }
    return rows;
}

// A save picked on the Keep Progress From list (-1: None): the rows take its values, or their own first ones back.
inline void pickCarry(State& s, int pick) {
    s.carry = pick;
    std::vector<ngPopup::Row>& rows = s.popup.rows();
    const ngCarry::Save* const save = pick >= 0 ? &s.carrySaves[static_cast<std::size_t>(pick)] : nullptr;
    rows[static_cast<std::size_t>(s.rowCarry)].values = {save ? ngCarry::label(*save) : text("ng_carry_nothing")};
    if (s.rowDiff >= 0)
        rows[static_cast<std::size_t>(s.rowDiff)].cur = save && save->stat.gameHardMode != 0 ? 1 : 0;
    if (s.rowChar >= 0) {
        const auto at = save ? std::find(s.rows.begin(), s.rows.end(), save->character) : s.rows.end();
        rows[static_cast<std::size_t>(s.rowChar)].cur =
            at != s.rows.end() ? static_cast<int>(at - s.rows.begin()) : startRow(s);
    }
    if (s.rowCoat >= 0) {
        const auto at = std::find(s.coats.begin(), s.coats.end(), save ? save->coat : 0);
        rows[static_cast<std::size_t>(s.rowCoat)].cur =
            at != s.coats.end() ? static_cast<int>(at - s.coats.begin()) : 0;
    }
    s.popup.setTitle(save ? text("ng_new_game_plus") : s.popupTitle);
}

inline bool hardChosen(const State& s) {
    return s.rowDiff >= 0 && s.popup.rows()[static_cast<std::size_t>(s.rowDiff)].cur == 1;
}

// One frame of the popup and of the Keep Progress From list over it.
inline void stepPopup(State& s) {
    if (s.carryList.isOpen()) {
        int pick = ngCarry::List::kCancelled;
        if (s.carryList.update(pick) && pick != ngCarry::List::kCancelled)
            pickCarry(s, pick);
        s.popup.resume();
    } else {
        s.popup.update();
        if (s.popup.isOpen() && s.popup.takeAction() == s.rowCarry && s.rowCarry >= 0)
            s.carryList.open(s.carrySaves, s.carry, s.rows.size() > 1);
    }
    if (s.carry < 0) {
        s.popup.setNote({}, {}, false);
        return;
    }
    const ngCarry::Save& save = s.carrySaves[static_cast<std::size_t>(s.carry)];
    s.popup.setNote(ngCarry::note(save), text("ng_carry_best_empty"), hardChosen(s) != (save.stat.gameHardMode != 0));
}

// Start with a save to carry over: st_opflow takes it at omakeStatInit (newGameCarryApply), and the rider wears its
// look, for another character than the save's only once that one has earned it.
inline void armCarry(State& s, const std::string& character) {
    ngCarry::Pending& p = ngCarry::pending();
    p.armed = s.carry >= 0;
    if (!p.armed)
        return;
    p.save = s.carrySaves[static_cast<std::size_t>(s.carry)];
    const std::string& look = p.save.look;
    const bool earned =
        character == p.save.character || look.empty() ||
        (look == "clean" ? skins_record::untouchedUnlocked(character) : skins_record::possessedUnlocked(character));
    ::kernel::riderLookChoice() = earned ? look : std::string();
    ::kernel::skinsCacheEnsure(::kernel::riderLook());
}

// Opens the list on Bonus Material's layer, TITLE_LAYOUT3, as title_bonus opens it: the title list hidden,
// TITLE_LAYOUT3 shown and selected, so its fade, its rows' selection anims and its cursor are the menu's own.
inline bool openOnLayout3(State& s, std::uint32_t obj, int rows) {
    const std::int32_t l3 = bonusLayerNo(obj);
    const std::uint32_t layer =
        bonusLayer(obj, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(obj))));
    if (layer == 0 || pauseSaveUi::pauseItems(layer, false).n < rows)
        return false;
    s.open = true;
    s.owned = true;
    s.sizedFrames = 0;
    ps2ptr<::manager::SpriteMenuLayer>(layer)->selectFlags &=
        ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift);
    SpriteMenuSetDispFlag(obj, listLayerNo(), 0);
    SpriteMenuSetDispFlag(obj, static_cast<std::uintptr_t>(l3), 1);
    SpriteMenuSetLayer(obj, static_cast<std::uintptr_t>(l3));
    s.reader.poll(true);
    return true;
}

// Back to the title list, as the bonus state 1 Back returns.
inline void closeToTitleList(State& s, std::uint32_t self) {
    s.open = false;
    SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(bonusLayerNo(self)), 0);
    SpriteMenuSetDispFlag(self, listLayerNo(), 1);
    SpriteMenuSetLayer(self, listLayerNo());
    s.reader.poll(true);
}

// The list's rows for the mouse, on the title list's rows where they are drawn.
inline ::manager::menuui::MouseRowsFn& chainedRows() {
    static ::manager::menuui::MouseRowsFn f = nullptr;
    return f;
}
inline bool mouseRows(std::uint32_t obj, std::uint32_t cls, std::uint32_t layer, std::vector<mui::MouseRow>& rows,
                      int& cur) {
    const State& s = state();
    if (obj != s.self || !s.open || layer != bonusLayer(obj, cls)) {
        const ::manager::menuui::MouseRowsFn next = chainedRows();
        return next != nullptr && next(obj, cls, layer, rows, cur);
    }
    const int n = std::min(rowCount(s), pauseSaveUi::pauseItems(layer, false).n);
    const int first = firstSlot(cls, n);
    for (int k = 0; k < n; ++k) {
        TitleSlot slot;
        if (!titleListSlot(cls, first + k, slot))
            return false;
        rows.push_back({slot.bandLeft, slot.rowY - slot.pitch * 0.5f, slot.bandRight, slot.rowY + slot.pitch * 0.5f});
    }
    cur = std::clamp(s.choice, 0, std::max(0, n - 1));
    return n > 0;
}
inline const bool kMouseRows = (chainedRows() = mui::mouseRowsOverride(), mui::mouseRowsOverride() = &mouseRows, true);

}  // namespace titleChar

// titlemenu, once the list is up: the installed characters are read again (one can be installed while the
// game runs).
// Name invented: not in the binary
inline void titleCharacterBegin(std::uint32_t self) {
    using namespace titleChar;
    State& s = state();
    rescan(s);
    if (!s.playerKnown) {
        s.playerKnown = true;
        s.playerFor = current();
    }
    s.self = self;
    s.open = false;
    s.owned = false;
    s.hiddenN = 0;
    s.reader.poll(true);
}

// st_opflow, once the title has ended (New Game, Load Game): a loaded save's character comes into force
// (player_character is not written), then the player's segments (182-185, loaded once at
// boot by gStatLoadPlayerChara and kept through the title) are loaded again, as the ending does, when the
// character changed since they were read. Every other segment the character replaces is not loaded while the
// title shows, so the next load reads the switched pairs (refreshHeaderCopy logs any that is).
// Name invented: not in the binary
inline void titleCharacterReloadPlayer() {
    using namespace titleChar;
    State& s = state();
    std::string& pending = saveCharacterPending();
    if (!pending.empty()) {
        const std::vector<std::string> available = characterChoices();
        if (std::find(available.begin(), available.end(), pending) != available.end())
            switchInForce(pending);
        if (available.size() > 1)
            std::fprintf(stderr, "[character] the loaded save plays as %s\n", current().c_str());
        pending.clear();
    }
    const std::vector<std::uint32_t> look = ::kernel::riderLookApply();
    if (!look.empty())
        refreshHeaderCopy(look);
    if (!s.playerKnown || (s.playerFor == current() && look.empty()))
        return;
    std::fprintf(stderr, "[character] the player is loaded again: %s -> %s%s\n", s.playerFor.c_str(), current().c_str(),
                 look.empty() ? "" : " (rider look)");
    gStatUnloadPlayerChara();
    gStatLoadPlayerChara(45);
    s.playerFor = current();
}

// The character popup is up.
// Name invented: not in the binary
inline bool titleCharacterPopupOpen() {
    return titleChar::state().popup.isOpen();
}

// TITLE_LAYOUT3 shows a host list: open, or fading out after it closed.
// Name invented: not in the binary
inline bool titleListOwnsLayout3() {
    return titleChar::state().owned;
}

// A host list, the character popup or the exit question is up: the title list's own input is off.
// Name invented: not in the binary
inline bool titleCharacterOpen() {
    return titleChar::state().open || titleCharacterPopupOpen() || titleExitOpen();
}

// Before a new game of `self`'s: true when the New Game popup opened, headed `title`, Difficulty among its rows with
// `difficulty`; its Start runs `go` (Hard chosen or not) once it has faded out, its Back `back`. With `hideList` the
// title list fades out under it and comes back after Back; the logo always does. False when it has no row: there is no
// popup, and with Wander the only character Wander is in force.
// Name invented: not in the binary
inline bool titleCharacterAsk(std::uint32_t self, const std::string& title, bool difficulty, bool hideList,
                              void (*go)(std::uint32_t self, bool hard), void (*back)(std::uint32_t self)) {
    using namespace titleChar;
    State& s = state();
    std::vector<ngPopup::Row> rows = popupRows(s, difficulty);
    if (rows.empty()) {
        if (!offered())
            switchInForce("wander");
        return false;
    }
    s.popupSelf = self;
    s.popupGo = go;
    s.popupBack = back;
    s.popupTitle = title;
    ngCarry::pending().armed = false;
    s.popup.open(title, std::move(rows));
    hideTitle(s, self, hideList);
    SDL_Log("[new-game] popup '%s': difficulty %d, character %d, agro %d, saves to carry over %d", title.c_str(),
            s.rowDiff >= 0 ? 1 : 0, s.rowChar >= 0 ? 1 : 0, s.rowCoat >= 0 ? 1 : 0,
            static_cast<int>(s.carrySaves.size()));
    return true;
}

// The rows the New Game popup would show now (0: there is no popup).
// Name invented: not in the binary
inline int titleNewGameRows(bool difficulty) {
    titleChar::State& s = titleChar::state();
    const int n = static_cast<int>(titleChar::popupRows(s, difficulty).size());
    return n;
}

// One frame of the open popup's input; false while it is not open.
// Name invented: not in the binary
inline bool titleCharacterPopupStep() {
    using namespace titleChar;
    State& s = state();
    if (!s.popup.isOpen())
        return false;
    *ps2ptr<float>(kTitleWaitTime) = 30.0f;
    if (!s.popup.shown() && ((layerGone(s.popupSelf, s.waitLayers[0]) && layerGone(s.popupSelf, s.waitLayers[1])) ||
                             SDL_GetTicks() - s.hiddenAt >= kHideWaitMs))
        s.popup.show();
    stepPopup(s);
    if (s.popup.isOpen())
        return true;
    const std::vector<ngPopup::Row>& rows = s.popup.rows();
    if (s.popup.result() != ngPopup::OnePlayer::Result::Start) {
        SDL_Log("[new-game] popup: Back");
        if (s.popupBack != nullptr)
            s.popupBack(s.popupSelf);
        return true;
    }
    const bool hard = hardChosen(s);
    std::string name = "wander";
    if (s.rowChar >= 0) {
        name = s.rows[static_cast<std::size_t>(rows[static_cast<std::size_t>(s.rowChar)].cur)];
        ::kernel::platform::SettingsBackend::get().save("player_character", name);
    }
    switchInForce(name);
    armCarry(s, name);
    int coat = -1;
    if (s.rowCoat >= 0) {
        coat = s.coats[static_cast<std::size_t>(rows[static_cast<std::size_t>(s.rowCoat)].cur)];
        aom_skinsCoatChoose(coat);
    }
    SDL_Log("[new-game] popup: Start, %s, %s, coat %d", hard ? "hard" : "normal", name.c_str(), coat);
    s.popupGo(s.popupSelf, hard);
    return true;
}

// Name invented: not in the binary
inline void titleCharacterGoNewGame(std::uint32_t /*self*/, bool hard) {
    if (hard)
        title_newfile_hard();
    else
        title_newfile();
}

// Name invented: not in the binary
inline void titleCharacterBackToList(std::uint32_t self) {
    titleChar::showTitle(self, true);
}

// New Game's decide (spriteMenuPartDecideCb, title_newfile or title_newfile_hard): true when the New Game popup
// opened in its place.
// Name invented: not in the binary
inline bool titleCharacterNewGame(std::uint32_t obj, bool /*hard*/) {
    using namespace titleChar;
    State& s = state();
    if (obj != s.self || titleCharacterOpen() || W(kBonusState) != 0)
        return false;
    return titleCharacterAsk(obj, text("title_coop_new_game"), true, true, &titleCharacterGoNewGame,
                             &titleCharacterBackToList);
}

// Another owner's list in the character list's place, its rows `labels`, the cursor on the first: a choice
// closes it and calls `choose`; Back returns to the title list. False when TITLE_LAYOUT3 cannot hold it.
// Name invented: not in the binary
inline bool titleListOpen(std::uint32_t obj, const std::vector<std::string>& labels,
                          void (*choose)(std::uint32_t self, int choice)) {
    using namespace titleChar;
    State& s = state();
    if (obj != s.self || s.open || W(kBonusState) != 0 || labels.empty() || choose == nullptr)
        return false;
    if (!openOnLayout3(s, obj, static_cast<int>(labels.size())))
        return false;
    s.labels = labels;
    s.choose = choose;
    s.choice = 0;
    return true;
}

// Closes the list to the title list, as Back does, after a choice that went on and came back or goes on from the
// title list. The list closed at that choice, so the fade is told: TITLE_LAYOUT3 does not fade out.
// Name invented: not in the binary
inline void titleListClose(std::uint32_t self) {
    menuFade::title().listChosen = true;
    titleChar::closeToTitleList(titleChar::state(), self);
}

// titlemenu, after the menu's POST each frame: the character popup's input, or the host list's; that list's row is
// the selected item of TITLE_LAYOUT3. Back returns as the bonus state 1 Back does.
// Name invented: not in the binary
inline void titleCharacterAfterPost(std::uint32_t self, std::uint32_t cls, float /*dt*/) {
    using namespace titleChar;
    State& s = state();
    const mui::MenuInput in = s.reader.poll(false);
    if (titleCharacterPopupStep())
        return;
    const std::uint32_t layer = bonusLayer(self, cls);
    if (!s.open || layer == 0)
        return;
    *ps2ptr<float>(kTitleWaitTime) = 30.0f;
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    const int n = std::min(rowCount(s), it.n);
    s.choice = std::clamp(s.choice, 0, n - 1);
    if (in.up || in.down) {
        s.choice = (s.choice + (in.up ? n - 1 : 1)) % n;
        mui::playSound("SeList_cursor");
    } else if (in.confirm) {
        mui::playSound("SeList_decide");
        s.open = false;
        s.choose(self, s.choice);
        return;
    } else if (in.back) {
        mui::playSound("SeList_cancel");
        closeToTitleList(s, self);
        return;
    }
    const std::uint32_t sw = layer + 0x38u;
    *ps2ptr<std::uint32_t>(sw) = (W(sw) & ~(::manager::kSpriteSelectIdMask << ::manager::kSpriteSelectIdShift)) |
                                 ((static_cast<std::uint32_t>(it.id[s.choice]) & ::manager::kSpriteSelectIdMask)
                                  << ::manager::kSpriteSelectIdShift);
}

// Before the title's sprite-menu draw: TITLE_LAYOUT3's items are drawn unseen while it shows the
// character list; its other parts, the cursor among them, are drawn as the menu draws them. The list gives
// TITLE_LAYOUT3 back once it has faded out after the list closed, or once Bonus Material takes it.
// Name invented: not in the binary
inline void titleCharacterDrawBegin(std::uint32_t cls) {
    using namespace titleChar;
    State& s = state();
    s.hiddenN = 0;
    const std::uint32_t layer = s.owned ? bonusLayer(s.self, cls) : 0u;
    if (layer == 0 || W(kBonusState) != 0 || (!s.open && (W(layer + 8) & ::manager::kSpriteLayerStateMask) == 0)) {
        s.owned = false;
        return;
    }
    const float layerAlpha = layerFade(layer);
    if (layerAlpha > 0.0f && s.sizedFrames < 2)
        ++s.sizedFrames;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask) &&
                             s.hiddenN < 8;
         ++i) {
        const std::uint32_t e = W(layer + 4) + static_cast<std::uint32_t>(i) * 28u;
        if ((W(W(e) + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                             ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(W(e) + 24) != 0xffffffffu)
            continue;
        s.hidden[s.hiddenN] = e;
        s.hiddenFade[s.hiddenN] = F(e + 16);
        ++s.hiddenN;
        // GS alpha 1 of 255, not 0: the sprite backend drops a 0-alpha quad, and the font text then never sizes
        // the rows as it sizes Bonus Material's (heldListItems).
        const float drawn =
            layerAlpha * static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(e + 0x14))));
        ps2ptr<::manager::SpriteMenuPartsParam>(e)->fade = drawn > 0.0f ? std::min(1.0f, 1.5f / drawn) : 0.0f;
    }
    // The list's rows on the title list's rows: each row's art starts where the title row's does, so the
    // menu's cursor and the rows' letters sit as the title list's.
    s.movedN = 0;
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    const int first = firstSlot(cls, std::min(rowCount(s), it.n));
    for (int k = 0; k < rowCount(s) && k < it.n && s.movedN < 8; ++k) {
        TitleSlot slot;
        if (!titleListSlot(cls, first + k, slot))
            break;
        const std::uint32_t rec = W(it.entry[k]);
        float w = 0.0f, h = 0.0f;
        mui::partSize(it.entry[k], w, h);
        s.movedRec[s.movedN] = rec;
        s.movedX[s.movedN] = F(rec + 0x1C);
        s.movedY[s.movedN] = F(rec + 0x20);
        ++s.movedN;
        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posX = slot.artLeft - ox + w * 0.5f;
        ps2ptr<::manager::SpriteMenuPartsDef>(rec)->posY = slot.rowY - oy;
    }
}

// After it: the items' fades back, and the characters on TITLE_LAYOUT3's rows, each drawn as
// spriteMenuDrawLayer draws the row's part (the layer's fade, dimmed when not selected; the part's fade and
// alpha byte), in the font text the rows read in and the title list's colour.
// Name invented: not in the binary
inline void titleCharacterDraw(std::uint32_t cls) {
    ::manager::SpriteMenuClass* const clsObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls);
    using namespace titleChar;
    State& s = state();
    if (s.popup.isOpen())
        drawCharacterPopup(s, cls);
    const int hiddenN = s.hiddenN;
    s.hiddenN = 0;
    for (int k = 0; k < hiddenN; ++k)
        ps2ptr<::manager::SpriteMenuPartsParam>(s.hidden[k])->fade = s.hiddenFade[k];
    for (int k = 0; k < s.movedN; ++k) {
        ps2ptr<::manager::SpriteMenuPartsDef>(s.movedRec[k])->posX = s.movedX[k];
        ps2ptr<::manager::SpriteMenuPartsDef>(s.movedRec[k])->posY = s.movedY[k];
    }
    s.movedN = 0;
    if (hiddenN == 0)
        return;
    const std::uint32_t layer = bonusLayer(s.self, cls);
    const float alpha = layerFade(layer);
    // The rows' size is held from the first frame the font text saw their items drawn: none before it.
    if (alpha <= 0.0f || s.sizedFrames < 2)
        return;
    const pauseSaveUi::PauseItems it = pauseSaveUi::pauseItems(layer, false);
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    const std::string lang = pauseSaveUi::pauseRowLanguage();
    const mui::DrawCtx ctx = pauseSaveUi::ctxFor(layer, alpha, 0);
    // In the title list's letters (New Game's art, white), not TITLE_LAYOUT3's: Bonus Material's art is grey
    // (0xE5-0xE9), and these rows are title options.
    const pauseSaveUi::PauseItems top = pauseSaveUi::pauseItems(clsObj->layers.addr + listLayerNo() * 0x44u, false);
    const std::uint32_t ink = mui::partInk(top.n > 0 ? top.entry[0] : it.entry[0], 0xFFFFFFu);
    const int first = firstSlot(cls, std::min(rowCount(s), it.n));
    for (int k = 0; k < rowCount(s) && k < it.n; ++k) {
        const std::uint32_t ref = it.entry[k];
        float fade = 0.0f;
        for (int h = 0; h < hiddenN; ++h)
            if (s.hidden[h] == ref)
                fade = s.hiddenFade[h];
        const float a =
            fade * static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(ref + 0x14)))) / 128.0f;
        const std::string& label = s.labels[static_cast<std::size_t>(k)];
        // On the title list's row: its letters, size and ink.
        if (TitleSlot slot; titleListSlot(cls, first + k, slot)) {
            mui::drawText(label, slot.textX, slot.textY, slot.lineH, slot.ink, mui::Align::Left, a, ctx, slot.lang);
            continue;
        }
        float lineH = 0.0f, y = 0.0f, x = 0.0f;
        if (!pauseSaveUi::pauseRowTextStyle(it, ref, it.y[k], ox, oy, lang, lineH, y, x)) {
            lineH = it.lineH;
            y = it.y[k];
            x = it.left;
        }
        mui::drawText(label, ox + x, oy + y, lineH, ink, mui::Align::Left, a, ctx, lang);
    }
}

}  // namespace gamecore
