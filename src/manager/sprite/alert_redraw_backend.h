#pragma once
// The game's windowed alerts and pause-type lists redrawn at their fitted size (PC upgrade): for
// one class DRAW a layer with a row of tier alert or list in the popup layer table has its parts hidden (flag 0x800,
// which spriteMenuDrawLayer skips), the window, text, choices and cursor are then drawn through drawPopup, and the
// meter, the icon and the checkboxes, which stay parts, are drawn over the window. A layer with no row, or with a string
// or font its pack lacks, draws as the art.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../../kernel/memory/ps2_memory.h"
#include "../save/mc_main_data_info_struct.h"
#include "../../gamecore/save/omake_stat_struct.h"
#include "menu_widgets_backend.h"
#include "text_font_backend.h"

namespace gamecore {
// ui/pause_save_ui_backend.h: the pause list's host rows put among rows and ids, and the selected row.
inline void pauseListHostRows(std::uint32_t layer, std::vector<::manager::menuui::PopupRow>& rows,
                              std::vector<int>& ids, int& sel);
// ui/item_menu_backend.h: the name values of every item the original item list scrolls through.
inline std::vector<int> itemMenuSlotValues(std::uint32_t layer);
// ui/pause_save_ui_backend.h: the legend line of the menu's selected layer.
inline void menuLegendDraw(std::uint32_t cls);
}  // namespace gamecore

namespace manager {
inline void spriteMenuDrawLayer(std::uint32_t layer, float fade);  // sprite_menu_retail_engine.h

namespace menuui {
namespace alertredraw {

inline std::uint32_t W(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}
inline float F(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<float>(a);
}
inline std::int32_t partCount(std::uint32_t layer) {
    return static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                     ::manager::kSpriteLayerPartCountMask);
}
inline std::uint32_t partEntry(std::uint32_t layer, std::int32_t i) {
    return W(layer + 4) + static_cast<std::uint32_t>(i) * 28u;
}
inline std::uint32_t entryOfHash(std::uint32_t layer, std::uint32_t hash) {
    for (std::int32_t i = 0; i < partCount(layer); ++i)
        if (W(W(partEntry(layer, i)) + 4) == hash)
            return partEntry(layer, i);
    return 0;
}

// The y the layer draws at below 448 lines (spriteMenuDrawLayer's offset).
inline float layerYOff(std::uint32_t layer) {
    return ::kernel::getDrawScreenHeight() < 448 ? static_cast<float>(static_cast<std::int32_t>(W(W(layer) + 8)))
                                                 : 0.0f;
}

// A time value as the game's clock digits (spriteMenuDrawTime's sums, without its leading slash); centi: the part's
// flag 0x8000, hundredths instead of frames.
inline std::string timeText(std::int32_t value, bool centi) {
    if (value == 0)
        return "--:--:--";
    std::int32_t t = centi ? value : value / 60;
    const bool negative = t < 0;
    t = std::abs(t);
    t = std::min(t, centi ? 5999999 : 3599999);
    const std::int32_t q = centi ? t / 100 : t / 60;
    char buf[32];
    if (centi)
        std::snprintf(buf, sizeof(buf), "%s%d:%02d:%02d", negative ? "-" : "", (q / 60) % 100, q % 60, t % 100);
    else
        std::snprintf(buf, sizeof(buf), "%s%d:%02d:%02d", negative ? "-" : "", q / 60, q % 60, t % 60);
    return buf;
}

// A part's +0xC as the game's clock digits.
inline std::string timeText(std::uint32_t rec) {
    return timeText(static_cast<std::int32_t>(W(rec + 12)), ((W(rec + 16) >> 15) & 1u) != 0);
}

// A part entry's alpha as the draw reads it: its fade times its alpha byte (0x80 opaque).
inline float entryAlpha(std::uint32_t entry) {
    return F(entry + 16) * static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(entry + 0x14)))) /
           128.0f;
}

// The alpha an unselected selectable part settles at: its key track's first value (spriteMenuUpdatePartAnims's state
// 1) times its alpha byte; negative without a track.
inline float entryRest(std::uint32_t entry) {
    const std::uint32_t node = W(entry + 4);
    if (node == 0 || W(node) == 0)
        return -1.0f;
    return F(W(node) + 4) * static_cast<float>(static_cast<std::uint8_t>(static_cast<std::int32_t>(F(entry + 0x14)))) /
           128.0f;
}

inline void replaceToken(std::string& s, const char* token, const std::string& with) {
    const std::string t(token);
    for (std::size_t at = s.find(t); at != std::string::npos; at = s.find(t, at + with.size()))
        s.replace(at, t.size(), with);
}

// One layer's redraw: everything drawPopup takes, and the parts that stay.
struct View {
    const TextPackLayer* row = nullptr;
    std::string message;
    std::vector<PopupRow> rows;
    std::vector<int> ids;              // the game's id of each row, display order
    std::vector<std::uint32_t> boxes;  // a list's checkbox part of each row, display order
    int sel = -1;                      // the selected row, display order
    uint32_t ink = 0xFFFFFFu;
    PopupContent content;
    float meterX = 0.0f, meterY = 0.0f;  // the centre of the meter's parts, layer space
    float iconX = 0.0f, iconY = 0.0f;    // the icon's centre, layer space
    std::uint32_t cursor = 0;
    std::uint32_t icon = 0;
    float bottom = 0.0f;
};

inline const TextPackLayer* rowOf(const TextPack& pack, std::uint32_t cls, std::uint32_t layer) {
    const auto holds = [cls](std::uint32_t hash) {
        for (std::uint32_t i = 0; i < W(cls + 4); ++i)
            if (W(W(W(cls) + i * 68u) + 4) == hash)
                return true;
        return false;
    };
    const TextPackLayer* row = textPackLayer(pack, W(W(layer) + 4), holds);
    return row != nullptr && (row->tier == "alert" || row->tier == "list" || row->tier == "boot") ? row : nullptr;
}

// A choice's part of a kind: the one of the row's content whose selectable id is id; 0 when it has none.
inline std::uint32_t choicePart(const TextPackLayer& row, std::uint32_t layer, const char* kind, int id) {
    for (const TextPackLayerContent& c : row.content) {
        const std::uint32_t e = c.kind == kind && c.part != 0 ? entryOfHash(layer, c.part) : 0u;
        if (e != 0 && static_cast<std::int32_t>(W(W(e) + 20)) == id)
            return e;
    }
    return 0;
}

// A host string a mode draws in place of a table string (Boss Rush's End Time Attack row), by the string's id; an
// empty string: the table's. nullptr: none.
using LayerTextFn = std::string (*)(const std::string& id);
// Name invented: not in the binary
inline LayerTextFn& hostLayerText() {
    static LayerTextFn f = nullptr;
    return f;
}

// A string of the table in the wording in force, its tokens filled from the layer's parts; false when a token has no
// value.
inline bool layerString(const TextPack& pack, const TextPackLayer& row, std::uint32_t layer, const std::string& id,
                        std::string& out) {
    const auto pc = pack.layerPcText.find(id);
    std::string host = hostLayerText() != nullptr ? hostLayerText()(id) : std::string();
    if (!host.empty()) {
        out = std::move(host);
    } else if (textmenu::saveUiOn() && pc != pack.layerPcText.end()) {
        out = pc->second;
    } else {
        const auto t = pack.layerText.find(id);
        if (t == pack.layerText.end())
            return false;
        out = t->second;
    }
    for (const TextPackLayerContent& c : row.content) {
        if (c.forId != id)
            continue;
        const std::uint32_t e = c.part != 0 ? entryOfHash(layer, c.part) : 0u;
        if (e == 0 && c.absentValue < 0)
            return false;
        const std::int32_t value = e != 0 ? static_cast<std::int32_t>(W(W(e) + 12)) : c.absentValue;
        if (c.kind == "slot")
            replaceToken(out, "{SLOT}", std::to_string(value + 1));
        else if (c.kind == "kb")
            replaceToken(out, "{KB}", std::to_string(value));
        else if (c.kind == "count")
            replaceToken(out, "{COUNT}", std::to_string(value));
        else if (c.kind == "time" && e != 0) {
            // A time that ends its line is a table row: drawPopup lines it up with the others (label, tab, time).
            const std::size_t at = out.rfind("{TIME}");
            if (at != std::string::npos && at + 6 == out.size()) {
                out.erase(at);
                while (!out.empty() && out.back() == ' ')
                    out.pop_back();
                out += "\t" + timeText(W(e));
            } else {
                replaceToken(out, "{TIME}", timeText(W(e)));
            }
        }
    }
    return out.find('{') == std::string::npos;
}

// The file row: place, count, time, then the clear number and the hard-mode letter where the game shows them, then
// fileRowCharacter while the load and save screens set it.
constexpr const char* kFileRowGap = "   ";
inline std::string& fileRowCharacter() {
    static std::string s;
    return s;
}
inline bool fileRow(const TextPack& pack, const TextPackLayer& row, std::uint32_t layer, std::string& out) {
    const auto partOf = [&](const char* kind) {
        for (const TextPackLayerContent& c : row.content)
            if (c.kind == kind && c.part != 0)
                return entryOfHash(layer, c.part);
        return std::uint32_t{0};
    };
    const std::uint32_t place = partOf("place");
    if (place == 0)
        return true;
    const auto key = pack.layerValues.find("place:" + std::to_string(static_cast<std::int32_t>(W(W(place) + 12))));
    if (key == pack.layerValues.end())
        return false;
    std::string name, count;
    if (!layerString(pack, row, layer, key->second, name) || !layerString(pack, row, layer, "file.defeated", count))
        return false;
    out = name + kFileRowGap + count;
    if (const std::uint32_t t = partOf("file_time"))
        out += std::string(kFileRowGap) + "/ " + timeText(W(t));
    if (const std::uint32_t n = partOf("file_number"))
        if ((static_cast<std::int32_t>(W(n + 24) << 4) >> 24) > 0)
            out += kFileRowGap + std::to_string(static_cast<std::int32_t>(W(W(n) + 12)));
    if (const std::uint32_t l = partOf("file_letter"))
        if (entryAlpha(l) > 0.0f)
            out += " h";
    out += fileRowCharacter();
    return true;
}

// fileRow for a file of a load or save list from its record (work + 0x110 + file * 0x98), as updateUIListEntries
// gives the load question's parts from the record's OmakeStat: place, count, time, clear number plus one, shown from
// 2, and the letter while gameHardMode is set. False when a string is missing.
inline bool fileRowOfRecord(const TextPack& pack, std::uint32_t rec, std::string& out) {
    const auto text = [&](const std::string& id, std::string& s) {
        const auto pc = pack.layerPcText.find(id);
        const auto t = pack.layerText.find(id);
        if (textmenu::saveUiOn() && pc != pack.layerPcText.end())
            s = pc->second;
        else if (t != pack.layerText.end())
            s = t->second;
        else
            return false;
        return true;
    };
    const ::gamecore::OmakeStat* const stat = reinterpret_cast<const ::gamecore::OmakeStat*>(
        ::kernel::ps2mem::ps2ptr<const ::manager::McGameData>(rec)->omakeData);
    const std::int32_t place = stat->savedPlaceId;
    const auto key = pack.layerValues.find("place:" + std::to_string(place));
    std::string name, count;
    if (key == pack.layerValues.end() || !text(key->second, name) || !text("file.defeated", count))
        return false;
    replaceToken(count, "{COUNT}", std::to_string(stat->bossClearCnt));
    out = name + kFileRowGap + count + kFileRowGap + "/ " + timeText(stat->savedGameTime, false);
    const std::int32_t number = std::clamp(stat->gameClearCnt + 1, 0, 99);
    if (number >= 2)
        out += kFileRowGap + std::to_string(number);
    if (stat->gameHardMode != 0)
        out += " h";
    return out.find('{') == std::string::npos;
}

// The union of the layer's parts of a kind, layer space, each by its art rect at its own scale; false when it has none.
inline bool kindBox(std::uint32_t layer, const TextPackLayer& row, const char* kind, float box[4]) {
    bool any = false;
    for (const TextPackLayerContent& c : row.content) {
        if (c.kind != kind || c.part == 0)
            continue;
        const std::uint32_t e = entryOfHash(layer, c.part);
        float w = 0.0f, h = 0.0f;
        partSize(e, w, h);
        // A filling bar (flag 0x200) stands at its left end, not its centre, and lies inside the frame.
        if (e == 0 || w <= 0.0f || h <= 0.0f || (W(W(e) + 16) & ::manager::kMenuPartGauge) != 0)
            continue;
        const float x = F(W(e) + 0x1C), y = F(W(e) + 0x20);
        box[0] = any ? std::min(box[0], x - w * 0.5f) : x - w * 0.5f;
        box[1] = any ? std::min(box[1], y - h * 0.5f) : y - h * 0.5f;
        box[2] = any ? std::max(box[2], x + w * 0.5f) : x + w * 0.5f;
        box[3] = any ? std::max(box[3], y + h * 0.5f) : y + h * 0.5f;
        any = true;
    }
    return any;
}

inline bool viewOf(std::uint32_t cls, std::uint32_t layer, View& v);
inline PopupPlan planOf(const View& v);

// A list that opens beside another one (the items beside the pause list) keeps clear of it, since the other's text, one
// display list up, would show through this window: moved right as far as the other's window needs, or, where that would
// leave the display (the menus' display is 512 wide), below it.
inline void keepClearOfLists(std::uint32_t cls, std::uint32_t layer, View& v) {
    constexpr float kGap = 6.0f, kRight = 248.0f;
    const PopupPlan p = planOf(v);
    float shift = 0.0f, below = 0.0f;
    for (std::uint32_t i = 0; i < W(cls + 4); ++i) {
        const std::uint32_t other = W(cls) + i * 68u;
        View o;
        if (other == layer || (W(other + 8) & ::manager::kSpriteLayerStateMask) == 0 || !viewOf(cls, other, o) ||
            o.row->tier != "list")
            continue;
        const PopupLaid q = planOf(o).laid;
        if (q.y1 > p.laid.y0 && q.y0 < p.laid.y1 && q.x0 < p.laid.x0 && q.x1 + kGap > p.laid.x0) {
            shift = std::max(shift, q.x1 + kGap - p.laid.x0);
            below = std::max(below, q.y1 + kGap - p.laid.y0);
        }
    }
    if (p.laid.x1 + shift <= kRight)
        v.content.left += shift;
    else
        v.content.cy += below;
}

// The layer's redraw, read from its table row and this frame's part values; false: it keeps the art.
inline bool viewOf(std::uint32_t cls, std::uint32_t layer, View& v) {
    const TextPack* const pack = textPack(menuTextLanguage());
    if (pack == nullptr)
        return false;
    v.row = rowOf(*pack, cls, layer);
    if (v.row == nullptr)
        return false;
    const TextPackLayer& row = *v.row;
    for (const std::string& id : row.messages) {
        std::string s;
        if (!layerString(*pack, row, layer, id, s))
            return false;
        v.message += (v.message.empty() ? "" : "\n") + s;
    }
    std::string file;
    if (!fileRow(*pack, row, layer, file))
        return false;
    if (!file.empty())
        v.message += (v.message.empty() ? "" : "\n") + file;
    std::string measured = v.message;
    std::replace(measured.begin(), measured.end(), '\t', ' ');
    if (!v.message.empty() && textWidth(measured, kPopupBodyLine) <= 0.0f)
        return false;

    const bool list = row.tier == "list";
    const std::int32_t selId = static_cast<std::int32_t>(W(layer + 0x38) << 11) >> 22;
    for (const TextPackLayerChoice& c : row.choices) {
        std::uint32_t entry = 0;
        for (std::int32_t i = 0; i < partCount(layer) && entry == 0; ++i) {
            const std::uint32_t r = W(partEntry(layer, i));
            if ((W(r + 16) & ::manager::kMenuPartSelectable) != 0 && W(r + 24) == 0xffffffffu &&
                static_cast<std::int32_t>(W(r + 20)) == c.id)
                entry = partEntry(layer, i);
        }
        // SpriteMenuSetMenuDispFlag hides a list's row (the items not found yet); the rest close up.
        if (list && entry != 0 && (W(W(entry) + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled)) != 0)
            continue;
        std::string id = c.text;
        if (id.empty() && !c.values.empty()) {
            const std::uint32_t named = choicePart(row, layer, c.values.c_str(), c.id);
            const auto key = pack->layerValues.find(
                c.values + ":" + std::to_string(named != 0 ? static_cast<std::int32_t>(W(W(named) + 12)) : -1));
            if (key == pack->layerValues.end())
                return false;
            id = key->second;
        }
        std::string s;
        if (entry == 0 || !layerString(*pack, row, layer, id, s) || textWidth(s, kPopupBodyLine) <= 0.0f)
            return false;
        PopupRow r{s};
        if (list)
            r.lineH = textRoleLine(TextRole::Row);
        if (list && v.rows.empty() && !c.values.empty())
            for (const int value : ::gamecore::itemMenuSlotValues(layer)) {
                const auto key = pack->layerValues.find(c.values + ":" + std::to_string(value));
                std::string other;
                if (key != pack->layerValues.end() && layerString(*pack, row, layer, key->second, other))
                    v.content.rowsW = std::max(v.content.rowsW, textWidth(other, r.lineH));
            }
        r.gameFade = entryAlpha(entry);
        r.gameRest = entryRest(entry);
        if (c.id == selId)
            v.sel = static_cast<int>(v.rows.size());
        if (v.rows.empty())
            v.ink = partInk(entry, v.ink);
        v.rows.push_back(r);
        v.ids.push_back(c.id);
        v.boxes.push_back(list ? choicePart(row, layer, "checkbox", c.id) : 0u);
    }
    if (list && v.rows.empty())
        return false;
    for (const TextPackLayerContent& c : row.content)
        if (c.kind == "host_rows")
            ::gamecore::pauseListHostRows(layer, v.rows, v.ids, v.sel);
    v.content.choices = !v.rows.empty();
    v.content.side = !row.sideX.empty();

    float box[4];
    if (kindBox(layer, row, "meter", box)) {
        v.content.w = box[2] - box[0];
        v.content.h = box[3] - box[1];
        v.meterX = (box[0] + box[2]) * 0.5f;
        v.meterY = (box[1] + box[3]) * 0.5f;
    }
    for (const TextPackLayerContent& c : row.content)
        if (c.kind == "icon" && c.part != 0)
            v.icon = entryOfHash(layer, c.part);
    if (v.icon != 0) {
        // The boss icon is one linked item, whose size is in the item and not in the part (scale 0).
        v.content.leadW = 64.0f;
        v.content.leadH = 64.0f;
        v.iconX = F(W(v.icon) + 0x1C);
        v.iconY = F(W(v.icon) + 0x20);
    }
    if (v.rows.empty()) {
        for (std::int32_t i = 0; i < partCount(layer); ++i) {
            const std::uint32_t r = W(partEntry(layer, i));
            bool declared = false;
            for (const TextPackLayerContent& c : row.content)
                declared = declared || c.part == W(r + 4);
            // The nine frame parts are in every windowed layer, under one name each.
            const WindowParts win = windowParts(cls);
            for (const std::uint32_t e : win.e)
                declared = declared || (e != 0 && W(W(e) + 4) == W(r + 4));
            if (W(r + 16) != 0 || declared)
                continue;
            float w = 0.0f, h = 0.0f;
            partSize(partEntry(layer, i), w, h);
            if (h > 10.0f) {  // a line of letters, not one of the window's 10 x 10 corners or its edges
                v.ink = partInk(partEntry(layer, i), v.ink);
                break;
            }
        }
    }
    for (std::int32_t i = 0; i < partCount(layer) && v.cursor == 0; ++i)
        if ((W(W(partEntry(layer, i)) + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) ==
            ::manager::kMenuPartCursor)
            v.cursor = partEntry(layer, i);
    // The German and Spanish MEMOCA_ERROR have choices but no cursor part: any layer of the menu lends its own.
    for (std::uint32_t l = 0; l < W(cls + 4) && v.cursor == 0 && !v.rows.empty(); ++l) {
        const std::uint32_t other = W(cls) + l * 68u;
        for (std::int32_t i = 0; i < partCount(other) && v.cursor == 0; ++i)
            if ((W(W(partEntry(other, i)) + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) ==
                ::manager::kMenuPartCursor)
                v.cursor = partEntry(other, i);
    }
    v.content.placed = true;
    v.content.cx = F(layer + 28) + row.cx;
    v.content.edge = row.growDown || list ? PopupContent::Edge::Top : PopupContent::Edge::Bottom;
    v.content.cy = F(layer + 32) + layerYOff(layer) + (row.growDown || list ? row.top : row.bottom);
    if (list) {
        v.content.list = true;
        v.content.left = F(layer + 28) + row.left;
        v.content.pitch = row.pitch;
        // A checkbox and its name are linked items, which stand at their left edge (the table's left takes the part as
        // centred): the row starts at the checkbox, and the name keeps its distance from it.
        for (std::size_t k = 0; k < v.boxes.size(); ++k) {
            const std::uint32_t name = choicePart(row, layer, "item", v.ids[k]);
            if (v.boxes[k] == 0 || name == 0)
                continue;
            v.content.left = F(layer + 28) + F(W(v.boxes[k]) + 0x1C);
            v.content.rowLead = F(W(name) + 0x1C) - F(W(v.boxes[k]) + 0x1C);
            keepClearOfLists(cls, layer, v);
            break;
        }
    }
    return true;
}

// How far up the game-over lists (GAME_OVER, TIMEATTACK_OVER, REPLAY_OVER) draw so that their last row clears the legend
// line (0 when it already does, and for any other layer); parts, when given, receives the list's part records: the rows
// and the cursor beside them, not the layer's heading.
inline float overListShift(std::uint32_t layer, std::vector<std::uint32_t>* parts = nullptr) {
    static const std::uint32_t kNames[] = {::kernel::MakeStrHashValue("GAME_OVER"),
                                           ::kernel::MakeStrHashValue("TIMEATTACK_OVER"),
                                           ::kernel::MakeStrHashValue("REPLAY_OVER")};
    constexpr float kBand = 12.0f;
    if (std::find(std::begin(kNames), std::end(kNames), W(W(layer) + 4)) == std::end(kNames))
        return 0.0f;
    bool any = false;
    float top = 0.0f, last = 0.0f;
    for (std::int32_t i = 0; i < partCount(layer); ++i) {
        const std::uint32_t r = W(partEntry(layer, i));
        if ((W(r + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartDisabled |
                          ::manager::kMenuPartSelectable)) != ::manager::kMenuPartSelectable ||
            W(r + 24) != 0xffffffffu)
            continue;
        top = any ? std::min(top, F(r + 0x20)) : F(r + 0x20);
        last = any ? std::max(last, F(r + 0x20)) : F(r + 0x20);
        any = true;
    }
    if (!any)
        return 0.0f;
    const float bottom = F(layer + 32) + layerYOff(layer) + last + kPopupBodyLine * 0.5f;
    const float shift = std::min(0.0f, popupBottomAbove(kLegendY) - bottom);
    if (parts != nullptr && shift < 0.0f)
        for (std::int32_t i = 0; i < partCount(layer); ++i) {
            const std::uint32_t r = W(partEntry(layer, i));
            if (F(r + 0x20) >= top - kBand && F(r + 0x20) <= last + kBand)
                parts->push_back(r);
        }
    return shift;
}

inline std::uint32_t firstLayerHash(std::uint32_t cls) {
    return W(cls) != 0 && W(cls + 4) != 0 ? W(W(W(cls)) + 4) : 0u;
}
inline std::uint32_t contAlertHash() {
    static const std::uint32_t h = ::kernel::MakeStrHashValue("CONT_ALERT");
    return h;
}
// The controller alert's menu, drawn every frame from before the boot check and never freed: the boot menu has no
// window art, and this is the game's window that is loaded then.
inline std::uint32_t& contAlertClass() {
    static std::uint32_t cls = 0;
    return cls;
}
inline WindowParts windowOf(std::uint32_t cls, const TextPackLayer& row) {
    const WindowParts own = windowParts(cls);
    if (own.ok() || row.tier != "boot" || contAlertClass() == 0 || firstLayerHash(contAlertClass()) != contAlertHash())
        return own;
    return windowParts(contAlertClass());
}

inline PopupPlan planOf(const View& v) {
    return popupPlan(v.message, v.rows, v.content.choices, v.content, popupBottomAbove(kLegendY));
}

// The kept parts of one kind, or the one part named, drawn by the game's own layer draw, moved so that (fromX, fromY)
// lands on (toX, toY).
inline void drawKept(std::uint32_t layer, const TextPackLayer& row, const char* kind, float fromX, float fromY,
                     float toX, float toY, std::uint32_t onePart = 0) {
    const std::int32_t n = partCount(layer);
    std::vector<std::uint32_t> flags(static_cast<std::size_t>(n));
    for (std::int32_t i = 0; i < n; ++i) {
        const std::uint32_t r = W(partEntry(layer, i));
        flags[static_cast<std::size_t>(i)] = W(r + 16);
        bool keep = r == onePart;
        for (const TextPackLayerContent& c : row.content)
            keep = keep || (onePart == 0 && c.kind == kind && c.part != 0 && c.part == W(r + 4));
        if (!keep)
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(r)->flags =
                flags[static_cast<std::size_t>(i)] | ::manager::kMenuPartHidden;
    }
    float& ox = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->posX;
    float& oy = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->posY;
    const float x = ox, y = oy;
    ox = toX - fromX;
    oy = toY - fromY - layerYOff(layer);
    spriteMenuDrawLayer(layer, 1.0f);
    ox = x;
    oy = y;
    for (std::int32_t i = 0; i < n; ++i)
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(W(partEntry(layer, i)))->flags =
            flags[static_cast<std::size_t>(i)];
}

}  // namespace alertredraw

// The layers one class DRAW redraws, and the flags of the parts it hid.
struct AlertRedraw {
    struct Layer {
        std::uint32_t layer = 0;
        alertredraw::View view;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> hidden;  // part record, its flags
    };
    std::vector<Layer> layers;
    std::vector<std::pair<std::uint32_t, float>> moved;  // part record, its y
    std::uint32_t cls = 0;
};

// A layer a host page has taken over (the Item menu's ITEM_CHECKBOX): its parts are not drawn; nullptr: none.
using LayerHiddenFn = bool (*)(std::uint32_t cls, std::uint32_t layer);
// Name invented: not in the binary
inline LayerHiddenFn& hostHiddenLayer() {
    static LayerHiddenFn f = nullptr;
    return f;
}

// One part a host mode leaves out of its layer (Boss Rush's remaining time): not drawn; nullptr: none.
using PartHiddenFn = bool (*)(std::uint32_t layer, std::uint32_t part);
// Name invented: not in the binary
inline PartHiddenFn& hostHiddenPart() {
    static PartHiddenFn f = nullptr;
    return f;
}

// Before the class DRAW: hides the parts of each shown layer with a table row.
// Name invented: not in the binary
inline void alertRedrawBegin(std::uint32_t cls, AlertRedraw& red) {
    namespace ar = alertredraw;
    if (cls != 0 && hostHiddenPart() != nullptr) {
        for (std::uint32_t i = 0; i < ar::W(cls + 4); ++i) {
            const std::uint32_t layer = ar::W(cls) + i * 68u;
            AlertRedraw::Layer l;
            l.layer = layer;
            for (std::int32_t k = 0; k < ar::partCount(layer); ++k) {
                const std::uint32_t r = ar::W(ar::partEntry(layer, k));
                if (!hostHiddenPart()(layer, r))
                    continue;
                l.hidden.push_back({r, ar::W(r + 16)});
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(r)->flags =
                    ar::W(r + 16) | ::manager::kMenuPartHidden;
            }
            if (!l.hidden.empty())
                red.layers.push_back(std::move(l));
        }
    }
    if (cls != 0 && hostHiddenLayer() != nullptr) {
        red.cls = cls;
        for (std::uint32_t i = 0; i < ar::W(cls + 4); ++i) {
            const std::uint32_t layer = ar::W(cls) + i * 68u;
            if (!hostHiddenLayer()(cls, layer))
                continue;
            AlertRedraw::Layer l;
            l.layer = layer;
            for (std::int32_t k = 0; k < ar::partCount(layer); ++k) {
                const std::uint32_t r = ar::W(ar::partEntry(layer, k));
                l.hidden.push_back({r, ar::W(r + 16)});
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(r)->flags =
                    ar::W(r + 16) | ::manager::kMenuPartHidden;
            }
            red.layers.push_back(std::move(l));
        }
    }
    if (cls == 0)
        return;
    if (ar::firstLayerHash(cls) == ar::contAlertHash())
        ar::contAlertClass() = cls;
    red.cls = cls;
    for (std::uint32_t i = 0; i < ar::W(cls + 4); ++i) {
        const std::uint32_t layer = ar::W(cls) + i * 68u;
        std::vector<std::uint32_t> parts;
        const float shift =
            (ar::W(layer + 8) & ::manager::kSpriteLayerStateMask) != 0 ? ar::overListShift(layer, &parts) : 0.0f;
        for (const std::uint32_t r : parts) {
            red.moved.push_back({r, ar::F(r + 0x20)});
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(r)->posY = ar::F(r + 0x20) + shift;
        }
    }
    // All views first: a list's view reads the rows of the list beside it, which hiding would take away.
    for (std::uint32_t i = 0; i < ar::W(cls + 4); ++i) {
        const std::uint32_t layer = ar::W(cls) + i * 68u;
        if ((ar::W(layer + 8) & ::manager::kSpriteLayerStateMask) == 0 ||
            (hostHiddenLayer() != nullptr && hostHiddenLayer()(cls, layer)))
            continue;
        ar::View v;
        if (!ar::viewOf(cls, layer, v))
            continue;
        AlertRedraw::Layer l;
        l.layer = layer;
        l.view = std::move(v);
        red.layers.push_back(std::move(l));
    }
    for (AlertRedraw::Layer& l : red.layers) {
        if (l.view.row == nullptr)  // a host-hidden layer, hidden above
            continue;
        for (std::int32_t k = 0; k < ar::partCount(l.layer); ++k) {
            const std::uint32_t r = ar::W(ar::partEntry(l.layer, k));
            bool keep = false;
            for (const TextPackLayerContent& c : l.view.row->content)
                keep = keep || (c.kind == "dim" && c.part == ar::W(r + 4));
            if (keep)
                continue;
            l.hidden.push_back({r, ar::W(r + 16)});
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(r)->flags =
                ar::W(r + 16) | ::manager::kMenuPartHidden;
        }
    }
}

// After the class DRAW: puts the flags back, then draws each hidden layer, in class order, over everything the class
// drew.
// Name invented: not in the binary
inline void alertRedrawEnd(const AlertRedraw& red) {
    namespace ar = alertredraw;
    for (const auto& m : red.moved)
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(m.first)->posY = m.second;
    for (auto l = red.layers.rbegin(); l != red.layers.rend(); ++l)
        for (auto h = l->hidden.rbegin(); h != l->hidden.rend(); ++h)
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsDef>(h->first)->flags = h->second;
    for (const AlertRedraw::Layer& l : red.layers) {
        if (l.view.row == nullptr)
            continue;
        const std::uint32_t lf = ar::W(l.layer + 8);
        const float alpha = layerDrawAlpha(l.layer);
        DrawCtx ctx;
        ctx.dl = (lf >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask;
        ctx.alpha = alpha;
        ctx.window = ar::windowOf(red.cls, *l.view.row);
        const std::uint32_t cursor = l.view.cursor;
        const std::uint32_t dl = ctx.dl;
        ctx.cursor = [cursor, dl, alpha](float x, float y, float a, bool flip, float scale) {
            DrawCtx k;
            k.dl = dl;
            k.alpha = alpha;
            drawPart(cursor, x, y, a, k, flip ? -scale : scale, scale);
        };
        const PopupLaid laid = drawPopup(l.view.message, l.view.rows, l.view.sel, l.view.ink, ctx,
                                         popupBottomAbove(kLegendY), l.view.content);
        if (textmenu::probeOn()) {
            static std::string s_last;
            char buf[256];
            std::snprintf(buf, sizeof(buf), "%s/%s origin=(%.1f,%.1f) window=(%.1f,%.1f,%.1f,%.1f) rows=%d sel=%d",
                          l.view.row->menu.c_str(), l.view.row->layer.c_str(), ar::F(l.layer + 28), ar::F(l.layer + 32),
                          laid.x0, laid.y0, laid.x1, laid.y1, static_cast<int>(l.view.rows.size()), l.view.sel);
            if (s_last != buf) {
                s_last = buf;
                SDL_Log("[popup-redraw] %s", buf);
            }
        }
        if (l.view.content.h > 0.0f)
            ar::drawKept(l.layer, *l.view.row, "meter", l.view.meterX, l.view.meterY,
                         (laid.content.x0 + laid.content.x1) * 0.5f, (laid.content.y0 + laid.content.y1) * 0.5f);
        if (l.view.icon != 0)
            ar::drawKept(l.layer, *l.view.row, "icon", l.view.iconX, l.view.iconY, (laid.lead.x0 + laid.lead.x1) * 0.5f,
                         (laid.lead.y0 + laid.lead.y1) * 0.5f);
        for (std::size_t k = 0; k < l.view.boxes.size() && k < laid.rows.size(); ++k) {
            const std::uint32_t rec = l.view.boxes[k] != 0 ? ar::W(l.view.boxes[k]) : 0u;
            if (rec != 0)
                ar::drawKept(l.layer, *l.view.row, "checkbox", ar::F(rec + 0x1C), ar::F(rec + 0x20),
                             l.view.content.left, (laid.rows[k].y0 + laid.rows[k].y1) * 0.5f, rec);
        }
    }
    if (red.cls != 0)
        ::gamecore::menuLegendDraw(red.cls);
}

// A redrawn layer's window, for what stays clear of it (the legend); false for any other layer.
// Name invented: not in the binary
inline bool alertExtent(std::uint32_t cls, std::uint32_t layer, float box[4]) {
    alertredraw::View v;
    if (!alertredraw::viewOf(cls, layer, v))
        return false;
    const PopupPlan p = alertredraw::planOf(v);
    box[0] = p.laid.x0;
    box[1] = p.laid.y0;
    box[2] = p.laid.x1;
    box[3] = p.laid.y1;
    return true;
}

// A redrawn layer's choices for the mouse: x0, y0, x1, y1 of each in the order the pad steps through, the game's id order
// (a list's display order, which holds the host rows), and the index of the selected id; false for any other layer.
// Name invented: not in the binary
inline bool alertMouseRows(std::uint32_t cls, std::uint32_t layer, std::vector<std::array<float, 4>>& rows, int& cur) {
    alertredraw::View v;
    if (!alertredraw::viewOf(cls, layer, v))
        return false;
    const PopupPlan p = alertredraw::planOf(v);
    std::vector<int> order(v.ids.size());
    for (std::size_t k = 0; k < order.size(); ++k)
        order[k] = static_cast<int>(k);
    if (!v.content.list)
        std::sort(order.begin(), order.end(), [&](int a, int b) { return v.ids[a] < v.ids[b]; });
    cur = -1;
    for (const int k : order) {
        if (k == v.sel)
            cur = static_cast<int>(rows.size());
        const PopupLaid::Rect& r = p.laid.rows[static_cast<std::size_t>(k)];
        rows.push_back({r.x0, r.y0, r.x1, r.y1});
    }
    return true;
}

}  // namespace menuui
}  // namespace manager
