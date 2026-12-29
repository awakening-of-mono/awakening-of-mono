#pragma once
// New Game+ (PC upgrade, setting new_game_plus): the New Game popup's Keep Progress From row. Its list holds every save
// on the card, on every page, of a game cleared at least once; the new game takes from the one picked what the game's
// own ending keeps when it starts a cleared game over (st_gameflow, state 4: the most health and grip, flags 217 to
// 232, the item bits and the clear count), on the difficulty the popup chose. The Time Attack bests come along only on
// the save's own difficulty: the block does not say which difficulty they were made on.
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "../../manager/save/mc_main_data_info_struct.h"
#include "../../manager/sprite/alert_redraw_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../save/checkpoint_save_image_struct.h"
#include "../save/omake_stat_struct.h"
#include "colossus_records_backend.h"
#include "new_game_popup_backend.h"
#include "pause_save_ui_backend.h"
#include "save_character_backend.h"

namespace gamecore {

inline float getPlayerMaxHp();                                   // player/player_hp_grip_power.h
inline float getPlayerMaxGrip();                                 // same
inline void setPlayerHp(float hp);                               // same
inline void setPlayerMaxHp(float val);                           // player/player_vitals.h
inline void setPlayerMaxGrip(float val);                         // same
inline void setPlayerGrip(float val);                            // same
void _gameFlagSet(int bit_index);                                // gamestat/game_flags.h
inline int newGameCarryItemCount(const std::uint8_t* getFlags);  // ui/item_menu_backend.h

namespace ngCarry {

namespace mui = ::manager::menuui;

constexpr int kFirstKeptFlag = 217, kEndKeptFlag = 233;  // st_gameflow's loop over the ending
constexpr int kMaxHpWork = 0x0B, kMaxGripWork = 0x0C;    // getPlayerMaxHp, getPlayerMaxGrip
constexpr std::size_t kGetAt = cell::gamecore::omakeGetFlags - cell::gamecore::omakeStat;
constexpr std::size_t kSelectAt = cell::gamecore::omakeSelectFlags - cell::gamecore::omakeStat;
constexpr std::size_t kGetBytes = kSelectAt - kGetAt, kSelectBytes = 10;

struct Save {
    int page = 0, slot = 0;
    OmakeStat stat{};
    float maxHp = 0.0f, maxGrip = 0.0f;
    bool kept[kEndKeptFlag - kFirstKeptFlag] = {};
    std::string character, look;
    int coat = 0;  // agro_coat::Coat's numbers: 0 Normal, 1 Brown, 2 White, 3 ICO
    int items = 0;
};

inline bool bitOf(const std::uint8_t* bits, int id) {
    return ((bits[id >> 3] >> (id & 7)) & 1u) != 0;
}

// The coat the SELECT bits wear, in the order the horse loaders scan them (agro_coat::current).
inline int coatOf(const std::uint8_t* select) {
    return bitOf(select, 8) ? 2 : bitOf(select, 9) ? 1 : bitOf(select, 10) ? 3 : 0;
}

inline float workFloat(const CheckpointSaveImage& image, int word) {
    float v = 0.0f;
    std::memcpy(&v, image.gameWork + static_cast<std::size_t>(word) * 4u, sizeof v);
    return std::isfinite(v) ? v : 0.0f;
}

inline std::uint32_t hashOf(const CheckpointSaveImage& image) {
    static_assert(sizeof(CheckpointSaveImage) == saveCharacter::kImageBytes);
    const std::uint8_t* const b = reinterpret_cast<const std::uint8_t*>(&image);
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < sizeof image; ++i)
        h = (h ^ b[i]) * 16777619u;
    return h;
}

// Who played a save and its look, from character.dat beside it, as saveCharacter::resolve and boundRiderLook read the
// current page's.
inline void readCharacter(const std::vector<saveCharacter::Record>& records, std::uint32_t hash, Save& s) {
    namespace D = saveCharacter;
    if (!D::hasRecord(records, s.slot)) {
        s.character = D::inForce();
        return;
    }
    const D::Record& r = records[static_cast<std::size_t>(s.slot)];
    s.character = "wander";
    if (r.version < 1 || r.version > D::kVersion || r.hash != hash || r.name[0] == '\0' ||
        std::memchr(r.name, 0, D::kNameBytes) == nullptr)
        return;
    s.character = r.name;
    if (r.version == D::kVersion)
        s.look = D::lookName(r.riderLook);
}

// Every save of a cleared game, in the load list's order: page by page, file by file.
inline std::vector<Save> scan() {
    using ::kernel::ps2mem::ps2ptr;
    std::vector<Save> out;
    const char* const name = ps2ptr<const char>(cell::manager::mcSaveDirName);
    const char* const magic = ps2ptr<const char>(cell::manager::mcStatMagic);
    if (name[0] == '\0')
        return out;
    std::vector<std::filesystem::path> cards;
    if (::kernel::platform::pcSaveUiEnabled())
        for (std::int32_t p = 1; p <= ::kernel::mcHostPageCount(); ++p)
            cards.push_back(::kernel::mcHostPageRoot(p));
    else
        cards.push_back(::kernel::mcHostCardBase());
    constexpr std::streamoff kRecordBase = 0x800;  // mcGetMainDataInfoWorker's records
    for (std::size_t p = 0; p < cards.size(); ++p) {
        std::ifstream in(cards[p] / name / name, std::ios::binary);
        std::vector<saveCharacter::Record> records;
        for (int slot = 0; in && slot < saveCharacter::kSlots; ++slot) {
            ::manager::McGameData rec{};
            in.seekg(kRecordBase + saveCharacter::kSlotPitch * slot);
            if (!in.read(reinterpret_cast<char*>(&rec), sizeof rec))
                break;
            if (rec.valid == 0 || std::strncmp(rec.magic, magic, sizeof rec.magic) != 0 ||
                std::strncmp(rec.magicTail, magic, sizeof rec.magicTail) != 0)
                continue;
            CheckpointSaveImage image;
            in.seekg(saveCharacter::kSlotBase + saveCharacter::kSlotPitch * slot);
            if (!in.read(reinterpret_cast<char*>(&image), sizeof image))
                break;
            if (image.omakeStat.gameClearCnt <= 0)
                continue;
            if (records.empty()) {
                records.assign(saveCharacter::kSlots, saveCharacter::Record{});
                std::ifstream who(cards[p] / name / "character.dat", std::ios::binary);
                if (who)
                    who.read(reinterpret_cast<char*>(records.data()),
                             static_cast<std::streamsize>(sizeof(saveCharacter::Record) * records.size()));
            }
            Save s;
            s.page = static_cast<int>(p) + 1;
            s.slot = slot;
            s.stat = image.omakeStat;
            s.maxHp = workFloat(image, kMaxHpWork);
            s.maxGrip = workFloat(image, kMaxGripWork);
            for (int f = kFirstKeptFlag; f < kEndKeptFlag; ++f)
                s.kept[f - kFirstKeptFlag] = bitOf(image.gameFlags, f);
            const std::uint8_t* const stat = reinterpret_cast<const std::uint8_t*>(&s.stat);
            s.coat = coatOf(stat + kSelectAt);
            s.items = newGameCarryItemCount(stat + kGetAt);
            readCharacter(records, hashOf(image), s);
            out.push_back(std::move(s));
        }
    }
    return out;
}

// What the next new game takes over, from the popup's Start to st_opflow's omakeStatInit.
struct Pending {
    bool armed = false;
    Save save;
};
inline Pending& pending() {
    static Pending p;
    return p;
}

inline std::string fill(std::string s, const std::string& token, const std::string& value) {
    const std::size_t at = s.find(token);
    if (at != std::string::npos)
        s.replace(at, token.size(), value);
    return s;
}

inline std::string timeOf(const Save& s) {
    return mui::alertredraw::timeText(s.stat.savedGameTime, false);
}

// The Keep Progress From row's value for a save.
inline std::string label(const Save& s) {
    return pauseSaveText::text(s.stat.gameHardMode != 0 ? "records_mode_hard" : "records_mode_normal") + ", " +
           timeOf(s);
}

// What comes along, under the popup's rows.
inline std::string note(const Save& s) {
    std::string items;
    if (s.items > 0)
        items = (mui::menuTextLanguage() == "ja" ? "\xE3\x80\x81" : ", ") +
                fill(pauseSaveText::text(s.items == 1 ? "ng_carry_item" : "ng_carry_items"), "{n}",
                     std::to_string(s.items));
    return fill(pauseSaveText::text(::kernel::platform::skins() ? "ng_carried_over" : "ng_carried_over_no_skins"),
                "{items}", items);
}

// The place and the colossi defeated, in the save list's own words (alertredraw::fileRowOfRecord).
inline void placeAndCount(const Save& s, std::string& place, std::string& count) {
    const ::manager::TextPack* pack = ::manager::textPack(mui::menuTextLanguage());
    const auto text = [&](const std::string& id) -> std::string {
        const auto pc = pack->layerPcText.find(id);
        if (::manager::textmenu::saveUiOn() && pc != pack->layerPcText.end())
            return pc->second;
        const auto t = pack->layerText.find(id);
        return t != pack->layerText.end() ? t->second : std::string();
    };
    if (pack != nullptr) {
        const auto key = pack->layerValues.find("place:" + std::to_string(s.stat.savedPlaceId));
        if (key != pack->layerValues.end())
            place = text(key->second);
        count = fill(text("file.defeated"), "{COUNT}", std::to_string(s.stat.bossClearCnt));
    }
    if (place.empty())
        place = std::to_string(s.slot + 1);
}

// The Keep Progress From row's list: None, then the saves, each with its place, count, time, clear number, difficulty
// letter and character, over the popup, which it fades across.
class List {
public:
    static constexpr int kCancelled = -2;

    // sel: the save picked before, -1 for None.
    void open(const std::vector<Save>& saves, int sel, bool characters) {
        rows_.clear();
        rows_.push_back({pauseSaveText::text("ng_carry_nothing"), {}, {}, {}, false, {}});
        for (const Save& s : saves) {
            Row r;
            placeAndCount(s, r.place, r.count);
            r.time = "/ " + timeOf(s);
            r.clears = std::to_string(std::clamp(s.stat.gameClearCnt + 1, 2, 99));  // the save list's own number
            r.hard = s.stat.gameHardMode != 0;
            if (characters)
                r.character = characterName(s.character);
            rows_.push_back(std::move(r));
        }
        sel_ = std::clamp(sel + 1, 0, static_cast<int>(rows_.size()) - 1);
        open_ = true;
        t_ = 0.0f;
        closeAt_ = -1.0f;
        hits_.clear();
        reader_.poll(true);
    }
    bool isOpen() const { return open_; }
    float alpha() const { return open_ ? records::popMotion(t_, closeAt_).alpha : 0.0f; }

    // One frame of the open list. True once, as it closes: `picked` is then the save's index, -1 for None,
    // kCancelled for Back.
    bool update(int& picked) {
        const mui::MenuInput in = reader_.poll(false);
        t_ += records::frameStep();
        if (closeAt_ >= 0.0f) {
            open_ = t_ - closeAt_ < records::kPopOut;
            return false;
        }
        const int n = static_cast<int>(rows_.size());
        const int first = sel_ / kPerPage * kPerPage;
        int next = sel_;
        if (in.up || in.down)
            next = (sel_ + (in.up ? n - 1 : 1)) % n;
        else if ((in.left || in.right) && pages() > 1)
            next = std::min(((sel_ / kPerPage + (in.left ? pages() - 1 : 1)) % pages()) * kPerPage, n - 1);
        bool pressed = false;
        const int hover = ngPopup::ruledListHover(in, hits_, sel_ - first, pressed);
        if (hover >= 0)
            next = first + hover;
        if (next != sel_) {
            sel_ = next;
            mui::playSound("SeList_cursor");
        } else if (in.confirm || pressed) {
            mui::playSound("SeList_decide");
            picked = sel_ - 1;
            closeAt_ = t_;
            return true;
        } else if (in.back) {
            mui::playSound("SeList_cancel");
            picked = kCancelled;
            closeAt_ = t_;
            return true;
        }
        return false;
    }

    void draw(const mui::DrawCtx& base, std::uint32_t ink) {
        mui::DrawCtx ctx = base;
        ctx.alpha = base.alpha * alpha();
        if (!open_ || ctx.alpha <= 0.0f)
            return;
        constexpr float kLine = ngPopup::kLine;
        const float hardW = mui::textWidth("h", kLine);
        float placeW = 0, countW = 0, timeW = 0, clearW = 0, whoW = 0;
        for (const Row& r : rows_) {
            placeW = std::max(placeW, mui::textWidth(r.place, kLine));
            countW = std::max(countW, mui::textWidth(r.count, kLine));
            timeW = std::max(timeW, mui::textWidth(r.time, kLine));
            clearW = std::max(clearW, mui::textWidth(r.clears, kLine));
            whoW = std::max(whoW, mui::textWidth(r.character, kLine));
        }
        const float natural = mui::kPopupListCursorRoom + placeW + kGap + countW + kGap + timeW + kGap + clearW +
                              kHardGap + hardW + (whoW > 0.0f ? kGap + whoW : 0.0f);
        // A language whose columns are wider than a window: every column at one smaller scale.
        const float k = std::min(1.0f, mui::kPopupMaxTextW / natural), line = kLine * k;
        const int shown = std::min(kPerPage, static_cast<int>(rows_.size()));
        mui::PopupContent at;
        at.placed = true;
        at.w = natural * k;
        at.h = kLine * static_cast<float>(shown) + (pages() > 1 ? kPageGap + kLine : 0.0f);
        const mui::PopupLaid laid = mui::drawPopup(pauseSaveText::text("ng_carry_over"), {}, -1, ink, ctx,
                                                   mui::popupBottomAbove(mui::kLegendY), at);
        const float left = (laid.content.x0 + laid.content.x1 - at.w) * 0.5f;
        const float xPlace = left + mui::kPopupListCursorRoom * k, xCount = xPlace + (placeW + kGap) * k;
        const float xTime = xCount + (countW + kGap + timeW) * k, xClear = xTime + (kGap + clearW) * k;
        const float xHard = xClear + kHardGap * k, xWho = xHard + (hardW + kGap) * k;
        const int first = sel_ / kPerPage * kPerPage;
        const int n = std::min(kPerPage, static_cast<int>(rows_.size()) - first);
        hits_.clear();
        for (int i = 0; i < n; ++i) {
            const Row& r = rows_[static_cast<std::size_t>(first + i)];
            const float y = laid.content.y0 + kLine * (static_cast<float>(i) + 0.5f);
            const float a = first + i == sel_ ? 1.0f : ngPopup::kUnselected;
            mui::drawText(r.place, xPlace, y, line, ink, mui::Align::Left, a, ctx);
            mui::drawText(r.count, xCount, y, line, ink, mui::Align::Left, a, ctx);
            mui::drawText(r.time, xTime, y, line, ink, mui::Align::Right, a, ctx);
            mui::drawText(r.clears, xClear, y, line, kClearInk, mui::Align::Right, a, ctx);
            if (r.hard)
                mui::drawText("h", xHard, y, line, kHardInk, mui::Align::Left, a, ctx);
            mui::drawText(r.character, xWho, y, line, ink, mui::Align::Left, a, ctx);
            if (first + i == sel_ && ctx.cursor)
                ctx.cursor(xPlace - mui::kPopupListCursorX, y, 1.0f, false, 1.0f);
            hits_.push_back({left, y - kLine * 0.5f, left + at.w, y + kLine * 0.5f});
        }
        if (pages() > 1)
            mui::drawText(std::to_string(sel_ / kPerPage + 1) + " / " + std::to_string(pages()),
                          (laid.content.x0 + laid.content.x1) * 0.5f, laid.content.y1 - kLine * 0.5f, kLine, ink,
                          mui::Align::Centre, 1.0f, ctx);
        std::vector<mui::LegendItem> legend = {ngPopup::confirmItem(),
                                               ngPopup::backItem(mui::inputToken(::kernel::platform::menuBackKey())),
                                               ngPopup::directionItem(pauseSaveText::text("ng_choose"), true)};
        if (pages() > 1)
            legend.push_back(ngPopup::directionItem(pauseSaveText::text("save_legend_page"), false));
        mui::drawLegend(legend, pauseSaveUi::kLegendY, ink, ctx);
    }

private:
    static constexpr int kPerPage = 8;
    static constexpr float kGap = 12.0f, kHardGap = 4.0f, kPageGap = 6.0f;
    static constexpr std::uint32_t kClearInk = 0x62D6D6u, kHardInk = 0xF0A04Au;  // the save list's number and letter
    struct Row {
        std::string place, count, time, clears;
        bool hard = false;
        std::string character;
    };
    int pages() const { return (static_cast<int>(rows_.size()) + kPerPage - 1) / kPerPage; }

    std::vector<Row> rows_;
    std::vector<mui::PopupLaid::Rect> hits_;
    int sel_ = 0;
    bool open_ = false;
    float t_ = 0.0f, closeAt_ = -1.0f;
    mui::MenuInputReader reader_;
};

}  // namespace ngCarry

// st_opflow's New Game, after omakeStatInit: the new game takes over the pending save's things, once.
// Name invented: not in the binary
inline void newGameCarryApply() {
    using namespace ngCarry;
    Pending& p = pending();
    if (!p.armed)
        return;
    p.armed = false;
    if (!::kernel::platform::newGamePlus() || ::kernel::platform::coopSession())
        return;
    const Save& s = p.save;
    OmakeStat* const live = ::kernel::ps2mem::ps2ptr<OmakeStat>(cell::gamecore::omakeStat);
    std::uint8_t* const to = reinterpret_cast<std::uint8_t*>(live);
    const std::uint8_t* const from = reinterpret_cast<const std::uint8_t*>(&s.stat);
    for (std::size_t i = 0; i < kGetBytes; ++i)
        to[kGetAt + i] |= from[kGetAt + i];
    std::memcpy(to + kSelectAt, from + kSelectAt, kSelectBytes);
    live->gameClearCnt = s.stat.gameClearCnt;
    const bool sameDifficulty = (live->gameHardMode != 0) == (s.stat.gameHardMode != 0);
    if (sameDifficulty)
        std::memcpy(live->pad30, s.stat.pad30, sizeof live->pad30);
    setPlayerMaxHp(s.maxHp);
    setPlayerMaxGrip(s.maxGrip);
    setPlayerHp(getPlayerMaxHp());
    setPlayerGrip(getPlayerMaxGrip());
    for (int f = kFirstKeptFlag; f < kEndKeptFlag; ++f)
        if (s.kept[f - kFirstKeptFlag])
            _gameFlagSet(f);
    SDL_Log("[new-game] carried over page %d file %d: health %.0f, grip %.0f, %d items, clears %d, bests %s, hard %d",
            s.page, s.slot + 1, getPlayerMaxHp(), getPlayerMaxGrip(), s.items, live->gameClearCnt,
            sameDifficulty ? "kept" : "empty", live->gameHardMode);
}

}  // namespace gamecore
