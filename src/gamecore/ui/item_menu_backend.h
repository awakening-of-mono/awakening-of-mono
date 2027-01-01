#pragma once
// The pause Item list and the replay pause's list, reworked (PC upgrade, setting item_menu):
// grouped rows with round glyphs for the one-at-a-time masks and cloaks, a
// lock on the held weapon, and a side panel with the effect and Dormin's line. The game's list stays up (its state machine
// runs unchanged) with its parts hidden; every tick goes through the menu's own event callback or the game's select flags.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../omake/omake_item_rec_struct.h"
#include "../../kernel/pad/bindings_backend.h"
#include "../../kernel/pad/control_style_backend.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/sprite/alert_redraw_backend.h"
#include "../omake/restored_items_backend.h"

namespace manager {
inline void SpriteMenuSetDispFlagNoFade(uint8_t* menuObjPtr, int layerIndex, int enable);  // sprite/sprite_menu_ops.h
}

namespace gamecore {

inline bool itemMenuEnabled();
inline int aom_coopMenuPlayer();  // link/bridges/coop_second_pair.h
inline bool aom_coopSecondFromPack();
inline std::string coopCharacter(int player);  // link/bridges/coop_character.h
inline int getSelectWeapon();
std::int32_t getGameHardMode();  // save/save_data.h
void _omakeSelectFlagSet(int flagId);
extern int DldSysUndefSymbol;
inline void spriteMenuPadEventCb_linkimpl(std::uint32_t word, std::uint32_t obj, std::uint32_t work, std::uint32_t mask,
                                          std::uint32_t menuId);  // link/bridges/scr_sprite_chara_geometry_fwd.h

namespace itemMenu {

namespace mui = ::manager::menuui;
using ::kernel::ps2mem::ps2ptr;
using mui::kPopupListCursorRoom;
using mui::kPopupMarginX;
using mui::kPopupMarginY;
using pauseSaveUi::F;
using pauseSaveUi::W;

enum Group { kWeapons, kMasks, kCloaks, kOther, kGroups };
constexpr int kFlagNone = -1, kFlagWander = -2;
constexpr int kPauseState = 5, kReplayState = 14;

// A strip of Dormin's line: its caption page item<page> and row (ids, the words are the pack's); row -1: no such strip.
struct Strip {
    int page, row;
};
struct ItemDef {
    int flag;
    Group group;
    const char* effect;
    Strip strip[3];
};
// Each group in the plan's order; the group's first entries are the slot rows (None, Wander's Cloak) below.
inline constexpr ItemDef kItems[] = {
    {19, kWeapons, "item_effect_whistling_arrow", {{1, 3}, {1, 4}, {1, 5}}},
    {18, kWeapons, "item_effect_flash_arrow", {{6, 1}, {6, 2}, {6, 3}}},
    {20, kWeapons, "item_effect_harpoon", {{2, 1}, {2, 2}, {2, 3}}},
    {22, kWeapons, "item_effect_sun_sword", {{5, 1}, {5, 2}, {0, -1}}},
    {23, kWeapons, "item_effect_queen_sword", {{6, 4}, {6, 5}, {0, -1}}},
    {1, kMasks, "item_effect_shaman_mask", {{1, 0}, {1, 1}, {1, 2}}},
    {2, kMasks, "item_effect_mask_strength", {{1, 6}, {1, 7}, {2, 0}}},
    {3, kMasks, "item_effect_mask_power", {{2, 4}, {2, 5}, {2, 6}}},
    {4, kMasks, "item_effect_mask_titans", {{3, 2}, {3, 3}, {3, 4}}},
    {5, kCloaks, "item_effect_shaman_cloak", {{4, 0}, {4, 1}, {4, 2}}},
    {6, kCloaks, "item_effect_cloak_force", {{4, 6}, {4, 7}, {5, 0}}},
    {7, kCloaks, "item_effect_cloak_deception", {{5, 6}, {5, 7}, {6, 0}}},
    {24, kOther, "item_effect_cloth", {{5, 3}, {5, 4}, {5, 5}}},
    {26, kOther, "item_effect_fruit_map", {{3, 5}, {3, 6}, {3, 7}}},
    {27, kOther, "item_effect_lizard_stone", {{4, 3}, {4, 4}, {4, 5}}},
    {25, kOther, "item_effect_eye", {{2, 7}, {3, 0}, {3, 1}}},
};
inline const char* const kGroupHeads[kGroups] = {"item_group_weapons", "item_group_masks", "item_group_cloaks",
                                                 "item_group_other"};
// tex_wanda_cap_uk_item01's name hash, minus one (the text pack keys every language's line under each page).
constexpr std::uint32_t kCaptionPageBase = 0x44be72e1u;

struct Row {
    int flag = 0;  // or kFlagNone / kFlagWander
    Group group = kWeapons;
    const ItemDef* def = nullptr;
    bool radio = false, ticked = false, held = false;
    int menuId = -1;  // the game's row, -1 for a row the original list lacks
    std::string name;
};

struct Page {
    bool open = false, replay = false;
    bool closing = false;  // closed, its layer still fading out: the page draws as it was left and reads no input
    std::uint32_t obj = 0, cls = 0, itemLayer = 0;
    int listLayerNo = -1;
    int sel = 0;
    std::uint32_t offList = 0;  // bit per flag: a worn row this difficulty's list lacks, kept until the page closes
    bool wheelLatched = false;
    mui::MenuInputReader reader;
    std::vector<Row> rows;
    std::vector<mui::MouseRow> rects;
};
inline Page& page() {
    static Page p;
    return p;
}

inline bool diag() {
    static const bool on = [] {
        const char* v = std::getenv("AOM_DIAG_ITEM_MENU");
        return v != nullptr && *v != '\0' && *v != '0';
    }();
    return on;
}

inline std::uint32_t itemTable() {
    const std::uint32_t imp = ::kernel::xff_import::resolveImport("SH_ItemMenuDEFAULT");
    return (static_cast<std::uint32_t>(DldSysUndefSymbol) ^ imp) != 0 ? imp : 0u;
}

// The table's row of a flag (+0x18), its index; -1 when absent.
inline int tableRowOf(int flag, std::uint32_t& row) {
    const std::uint32_t table = itemTable();
    if (table == 0)
        return -1;
    const std::int32_t n = static_cast<std::int32_t>(ps2ptr<const ::kernel::SheetHeader>(table)->count);
    std::uint32_t r = W(table + 0x10u);
    for (std::int32_t i = 0; i < n; ++i, r += 0x20u)
        if (ps2ptr<const ::gamecore::ItemMenu>(r)->flagId == flag) {
            row = r;
            return i;
        }
    return -1;
}

inline std::uint32_t zeroHash() {
    static const std::uint32_t h =
        static_cast<std::uint32_t>(::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strZero)));
    return h;
}

inline std::string text(const char* key) {
    return pauseSaveText::text(key);
}

// The default cloak row's text (the game has no name for it) for the character of the player who paused: player 2's
// own in a co-op pair of two characters, else the one in force. A character with an item_outfit_<name> row names
// its own outfit (Mono: her dress); any other, and Wander, show Wander's.
inline std::string outfitText(const char* prefix, const char* wanderKey) {
    std::string who = aom_coopMenuPlayer() == 1 && aom_coopSecondFromPack() ? coopCharacter(1)
                                                                            : ::kernel::nicoOverlay().characterName();
    for (char& c : who)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (!who.empty() && who != "wander") {
        const std::string key = prefix + who;
        const std::string shown = text(key.c_str());
        if (shown != key)
            return shown;
    }
    return text(wanderKey);
}

// The table row's name in the menu language, through the sprite list's own value table.
inline std::string rowName(int rowIndex, const std::string& lang) {
    for (const std::string& l : {lang, std::string("en")}) {
        const ::manager::TextPack* const pack = ::manager::textPack(l);
        if (pack == nullptr)
            continue;
        const auto key = pack->layerValues.find("item:" + std::to_string(rowIndex));
        if (key == pack->layerValues.end())
            continue;
        const auto s = pack->layerText.find(key->second);
        if (s != pack->layerText.end())
            return s->second;
    }
    return {};
}

// Dormin's line: the item's strips joined, each strip's own line marks as spaces.
inline std::string dorminLine(const ItemDef& def, const std::string& lang) {
    std::string out;
    const ::manager::TextPack* const pack = ::manager::textPack(lang);
    if (pack == nullptr)
        return out;
    for (const Strip& st : def.strip) {
        if (st.row < 0)
            continue;
        const auto s = pack->strings.find(
            ::manager::textCaptionKey(kCaptionPageBase + static_cast<std::uint32_t>(st.page), st.row));
        if (s == pack->strings.end())
            return {};
        std::string strip = s->second;
        std::replace(strip.begin(), strip.end(), '\n', ' ');
        if (!out.empty())
            out += ' ';
        out += strip;
    }
    return out;
}

// {GRAB}, {ACTION}, {VIEW}, {CENTER} as the picture of the action's current binding on the last-used device.
inline std::string buttonTokens(std::string s, int player) {
    namespace kb = ::kernel::bindings;
    namespace tm = ::manager::textmenu;
    if (s.find('{') == std::string::npos)
        return s;
    static const struct {
        const char* name;
        int action;
    } kTokens[] = {{"{GRAB}", kb::kGrab},
                   {"{ACTION}", kb::kAction},
                   {"{VIEW}", kb::kViewColossus},
                   {"{CENTER}", kb::kCenterCamera}};
    kb::PadLayout live;
    kb::readPlayerLayout(live, player);
    for (const auto& t : kTokens) {
        std::size_t at = s.find(t.name);
        if (at == std::string::npos)
            continue;
        std::string picture;
        if (!mui::padShown()) {
            picture = mui::inputToken(kb::keyBinding(t.action));
            std::replace(picture.begin(), picture.end(), ':', '_');
        }
        if (picture.empty()) {
            const char* pad = tm::padBitPicture(live[t.action]);
            picture = *pad ? pad : "SELECT";
        }
        for (; at != std::string::npos; at = s.find(t.name, at + picture.size() + 2))
            s.replace(at, std::strlen(t.name), "{" + picture + "}");
    }
    return s;
}

inline const ItemDef* defOf(int flag) {
    for (const ItemDef& d : kItems)
        if (d.flag == flag)
            return &d;
    return nullptr;
}

inline std::string effectLine(const Row& r, int player) {
    if (r.flag == kFlagNone)
        return text("item_effect_none");
    if (r.flag == kFlagWander)
        return outfitText("item_effect_outfit_", "item_effect_wander");
    // With the setting off the Mask of Power is a copy of the Mask of Strength.
    const char* key = r.flag == 3 && !::kernel::platform::restoredItems() ? "item_effect_mask_strength" : r.def->effect;
    // Modern opens the parachute with Action alone (modernGrabSkipsParachute).
    if (r.flag == 24 && ::kernel::bindings::controlStyle(player) == ::kernel::bindings::kStyleModern)
        key = "item_effect_cloth_modern";
    return buttonTokens(text(key), player);
}

// An item of either difficulty's list, or one of the two the original never lists.
inline bool listedAnywhere(int flag) {
    return (flag != restoredItems::kTitansFlag && flag != restoredItems::kEyeFlag) || restoredItemListed(flag);
}

// An item no difficulty's list but this port's gives a save: a restored one, or with new_game_plus the other list's.
inline bool listedBeyond(int flag) {
    return restoredItemListed(flag) || (::kernel::platform::newGamePlus() && listedAnywhere(flag));
}

// Owned and in this difficulty's list, or with new_game_plus an item carried over from the other one's; or a mask or
// cloak being worn that the list lacks: the game wears it in either difficulty, so the group's selection is that row.
inline bool rowOffered(const ItemDef& d, std::uint32_t slot, std::uint32_t& offList) {
    if (_omakeGetFlagChk(static_cast<std::uint32_t>(d.flag)) != 0 && (slot != zeroHash() || listedBeyond(d.flag)))
        return true;
    const std::uint32_t bit = 1u << d.flag;
    if ((d.group == kMasks || d.group == kCloaks) && _omakeSelectFlagChk(d.flag) != 0)
        offList |= bit;
    return (offList & bit) != 0;
}

// The rows of this frame, in the player's scope (co-op: the player who paused).
inline std::vector<Row> buildRows(std::uint32_t obj, int player, std::uint32_t& offList) {
    const ::kernel::platform::coop::Scope owner(player);
    std::vector<Row> rows;
    const bool hard = getGameHardMode() != 0;
    const std::string lang = mui::menuTextLanguage();
    const std::uint32_t checkbox = static_cast<std::uint32_t>(
        ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
    for (int g = 0; g < kGroups; ++g) {
        std::vector<Row> group;
        for (const ItemDef& d : kItems) {
            if (d.group != g)
                continue;
            std::uint32_t row = 0;
            const int index = tableRowOf(d.flag, row);
            if (index < 0)
                continue;
            const std::uint32_t slot = W(row + (hard ? 8u : 4u));
            if (!rowOffered(d, slot, offList))
                continue;
            Row r;
            r.flag = d.flag;
            r.group = d.group;
            r.def = &d;
            r.radio = g == kMasks || g == kCloaks;
            r.ticked = _omakeSelectFlagChk(d.flag) != 0;
            const std::uint32_t link = W(row + 0x1Cu);
            r.held = link != 0 && r.ticked &&
                     ((link >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) ==
                         static_cast<std::uint32_t>(getSelectWeapon());
            r.menuId = slot == zeroHash()
                           ? -1
                           : static_cast<int>(::manager::SpriteMenuGetMenuIdByHash(
                                 ps2ptr<std::uint8_t>(obj), static_cast<int>(checkbox), static_cast<int>(slot)));
            r.name = rowName(index, lang);
            group.push_back(std::move(r));
        }
        if (group.empty() && g != kMasks && g != kCloaks)
            continue;
        if (g == kMasks || g == kCloaks) {
            Row none;
            none.flag = g == kMasks ? kFlagNone : kFlagWander;
            none.group = static_cast<Group>(g);
            none.radio = true;
            bool any = false;
            for (const int f : g == kMasks ? std::vector<int>{1, 2, 3, 4} : std::vector<int>{5, 6, 7})
                any = any || _omakeSelectFlagChk(f) != 0;
            none.ticked = !any;
            none.name = g == kMasks ? text("item_none") : outfitText("item_outfit_", "item_wanders_cloak");
            group.insert(group.begin(), std::move(none));
        }
        rows.insert(rows.end(), group.begin(), group.end());
    }
    return rows;
}

inline std::uint32_t omakeBytes(std::uint32_t base) {
    return *ps2ptr<std::uint32_t>(base);
}

// Ticks a row: through the list's event callback for a row the game has, else the game's own flags.
inline void decide(const Row& r) {
    Page& p = page();
    if (diag())
        std::printf("[item-menu] decide flag %d ticked %d held %d menuId %d\n", r.flag, r.ticked, r.held, r.menuId);
    if (r.held) {
        mui::playSound("SeList_beep_test");
        return;
    }
    mui::playSound("SeList_decide");
    if (r.radio && r.ticked)
        return;
    if (r.flag == kFlagNone || r.flag == kFlagWander) {
        const ::kernel::platform::coop::Scope owner(aom_coopMenuPlayer());
        for (const int f : r.flag == kFlagNone ? std::vector<int>{1, 2, 3, 4} : std::vector<int>{5, 6, 7})
            if (_omakeSelectFlagChk(f) != 0)
                _omakeSelectFlagCls(f);
    } else if (r.menuId >= 0) {
        ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(p.cls);
        spriteMenuPadEventCb_linkimpl(c->padEventCb, p.obj, c->param, 1u, static_cast<std::uint32_t>(r.menuId));
    } else {
        const ::kernel::platform::coop::Scope owner(aom_coopMenuPlayer());
        if (r.ticked)
            _omakeSelectFlagCls(r.flag);
        else
            _omakeSelectFlagSet(r.flag);
    }
    if (diag())
        std::printf("[item-menu] flags now get=%08x select=%08x\n", omakeBytes(cell::gamecore::omakeGetFlags),
                    omakeBytes(cell::gamecore::omakeSelectFlags));
}

inline void close() {
    Page& p = page();
    ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(p.cls);
    mui::playSound("SeList_cancel");
    p.open = false;
    p.closing = !p.rows.empty();
    c->selectLayer = -1;
    if (p.listLayerNo >= 0)
        ::manager::SpriteMenuSetDispFlagNoFade(ps2ptr<std::uint8_t>(p.obj), p.listLayerNo, 1);
    spriteMenuPadEventCb_linkimpl(c->padEventCb, p.obj, c->param, 2u, 0u);
}

// This frame's rows, the cursor kept on them; input while the page is open.
inline void stepInput(Page& p, bool reset) {
    ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(p.cls);
    c->selectLayer = -1;  // the POST reads no pad while the page has the list
    p.rows = buildRows(p.obj, aom_coopMenuPlayer(), p.offList);
    if (p.rows.empty()) {
        close();
        return;
    }
    p.sel = std::clamp(p.sel, 0, static_cast<int>(p.rows.size()) - 1);
    const mui::MenuInput in = p.reader.poll(reset);
    if (reset)
        return;
    int hover = -1;
    for (std::size_t k = 0; k < p.rects.size(); ++k) {
        const mui::MouseRow& rc = p.rects[k];
        ::kernel::touchpad::menuItem(rc.x0, rc.y0, rc.x1, rc.y1);
        if (in.mouseX >= rc.x0 && in.mouseX <= rc.x1 && in.mouseY >= rc.y0 && in.mouseY <= rc.y1)
            hover = static_cast<int>(k);
    }
    if (in.mouseValid && in.mouseMoved && hover >= 0 && hover != p.sel) {
        p.sel = hover;
        mui::playSound("SeList_cursor");
    }
    auto& m = ::kernel::platform::hostMenuMouse();
    int dir = in.up ? -1 : in.down ? 1 : 0;
    if (m.wheel != 0 && hover >= 0) {
        dir = m.wheel > 0 ? -1 : 1;
        m.wheel += m.wheel > 0 ? -1 : 1;
    }
    if (dir != 0) {
        const int n = static_cast<int>(p.rows.size());
        p.sel = (p.sel + n + dir) % n;
        mui::playSound("SeList_cursor");
    }
    if (in.confirm || (in.mousePressed && hover >= 0 && hover == p.sel)) {
        decide(p.rows[static_cast<std::size_t>(p.sel)]);
        return;
    }
    if (in.back || m.rightPressed)
        close();
}

// Sprite-coordinate sizes. Row and pitch are the popup standard's list (Row on a pitch of 17, as the pause rows).
constexpr float kRowLine = ::manager::textRoleLine(::manager::TextRole::Row);
constexpr float kHeadLine = ::manager::textRoleLine(::manager::TextRole::Heading);
constexpr float kEffectLine = ::manager::textRoleLine(::manager::TextRole::Option);
constexpr float kQuoteLine = ::manager::textRoleLine(::manager::TextRole::Small);
constexpr float kPitch = 17.0f, kGroupGap = 3.0f, kGlyph = 11.0f, kGlyphGap = 5.0f, kLockW = 10.0f, kLockGap = 4.0f;
constexpr float kPanelGap = 6.0f, kPanelBlockGap = 6.0f, kPanelMaxText = 232.0f, kPanelMinText = 110.0f;
constexpr float kDisplayW = 496.0f, kLegendClear = 14.0f, kTop = -205.0f;
constexpr std::uint32_t kQuoteInk = 0xACACACu;

enum Glyph { kBoxOff, kBoxOn, kRadioOff, kRadioOn, kLock, kMoreUp, kMoreDown, kGlyphCount };

// The list's glyphs, drawn once at 4x their size (white, straight alpha).
inline bgfx::TextureHandle glyphTexture(Glyph g) {
    static bgfx::TextureHandle tex[kGlyphCount];
    static bool made[kGlyphCount] = {};
    if (!made[g]) {
        made[g] = true;
        constexpr int N = 44;
        std::vector<std::uint8_t> a(static_cast<std::size_t>(N) * N * 4);
        const float c = (N - 1) * 0.5f;
        auto cover = [&](int x, int y) -> float {
            const float dx = x - c, dy = y - c;
            const float d = std::sqrt(dx * dx + dy * dy);
            const auto ring = [&](float inner, float outer) {
                return std::clamp(std::min(d - inner + 0.5f, outer - d + 0.5f), 0.0f, 1.0f);
            };
            const auto box = [&](float h) { return std::max(std::abs(dx), std::abs(dy)) <= h; };
            switch (g) {
            case kBoxOff:
                return box(20.0f) && !box(15.0f) ? 1.0f : 0.0f;
            case kBoxOn:
                return (box(20.0f) && !box(15.0f)) || box(9.0f) ? 1.0f : 0.0f;
            case kRadioOff:
                return ring(14.5f, 20.0f);
            case kRadioOn:
                return std::max(ring(14.5f, 20.0f), std::clamp(9.5f - d, 0.0f, 1.0f));
            case kLock: {
                const float bx = std::abs(dx), by = dy - 8.0f;
                const bool body = bx <= 17.0f && std::abs(by) <= 13.0f;
                const float sy = dy - (-8.0f);
                const float s = std::sqrt(bx * bx + (sy < 0.0f ? sy * sy : 0.0f));
                const bool shackle = dy <= -8.0f && dy >= -21.0f && s >= 7.0f && s <= 12.0f;
                return body || (bx >= 7.0f && bx <= 12.0f && std::abs(dy + 4.0f) <= 4.0f) || shackle ? 1.0f : 0.0f;
            }
            case kMoreUp:
            case kMoreDown: {
                const float down = (g == kMoreDown ? dy : -dy) + 10.0f;  // 0 at the base, 20 at the point
                return down < 0.0f ? 0.0f : std::clamp(20.0f - down - std::abs(dx) + 0.5f, 0.0f, 1.0f);
            }
            default:
                return 0.0f;
            }
        };
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                std::uint8_t* const p = &a[(static_cast<std::size_t>(y) * N + x) * 4];
                p[0] = p[1] = p[2] = 0xFF;
                p[3] = static_cast<std::uint8_t>(cover(x, y) * 255.0f + 0.5f);
            }
        tex[g] = bgfx::createTexture2D(N, N, false, 1, bgfx::TextureFormat::RGBA8,
                                       BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                       bgfx::copy(a.data(), static_cast<std::uint32_t>(a.size())));
    }
    return tex[g];
}

inline void drawGlyph(Glyph g, float x, float y, float size, float alpha, const mui::DrawCtx& ctx) {
    mui::drawTexture(glyphTexture(g), x, y - size * 0.5f, x + size, y + size * 0.5f, alpha, ctx);
}

inline void draw(Page& p) {
    const std::string lang = mui::menuTextLanguage();
    const int player = aom_coopMenuPlayer();
    mui::DrawCtx ctx = pauseSaveUi::ctxFor(p.itemLayer, std::clamp(F(p.itemLayer + 12), 0.0f, 1.0f),
                                           pauseSaveUi::cursorEntry(p.itemLayer));
    ctx.window = mui::windowParts(p.cls);
    ctx.windowBacked = true;  // opaque over the pause list behind
    const std::uint32_t ink = 0xFFFFFFu;

    float nameW = 0.0f, headW = 0.0f, panelOuterMax = 0.0f;
    std::vector<std::string> effects(p.rows.size()), quotes(p.rows.size());
    for (std::size_t k = 0; k < p.rows.size(); ++k) {
        const Row& r = p.rows[k];
        nameW = std::max(nameW, mui::textWidth(r.name, kRowLine, lang));
        effects[k] = effectLine(r, player);
        if (r.def != nullptr)
            quotes[k] = dorminLine(*r.def, lang);
    }
    for (int g = 0; g < kGroups; ++g)
        headW = std::max(headW, mui::textWidth(text(kGroupHeads[g]), kHeadLine, lang));
    const float rowLeft = kPopupListCursorRoom + kGlyph + kGlyphGap;
    const float listW = std::ceil(2.0f * kPopupMarginX + std::max(rowLeft + nameW + kLockGap + kLockW, headW));
    float textCap = std::min(kPanelMaxText, kDisplayW * 0.5f - kPanelGap * 0.5f - 2.0f * kPopupMarginX);
    textCap = std::max(textCap, kPanelMinText);

    // The panel hugs its lines: a block wider than the cap wraps into balanced lines narrower than the cap, and once
    // the effect wraps the quote wraps to its width, so neither leaves the other a gap.
    auto panelTextW = [&](std::size_t k) {
        const float effectW = mui::textBlockWidth(effects[k], textCap, kEffectLine, lang);
        const bool wrapped = mui::textWidth(effects[k], kEffectLine, lang) > effectW;
        const float quoteCap = wrapped ? std::max(effectW, kPanelMinText) : textCap;
        const float quoteW = quotes[k].empty() ? 0.0f : mui::textBlockWidth(quotes[k], quoteCap, kQuoteLine, lang);
        return std::clamp(std::max(effectW, quoteW), kPanelMinText, textCap);
    };
    for (std::size_t k = 0; k < p.rows.size(); ++k)
        panelOuterMax = std::max(panelOuterMax, panelTextW(k) + 2.0f * kPopupMarginX);

    float gaps = 2.0f * kPopupMarginY;
    int lines = static_cast<int>(p.rows.size());
    Group last = kGroups;
    for (const Row& r : p.rows) {
        if (r.group != last) {
            ++lines;
            gaps += last == kGroups ? 0.0f : kGroupGap;
            last = r.group;
        }
    }
    // A list too tall for the room over the legend sets its lines closer.
    const float pitch =
        std::min(kPitch, (pauseSaveUi::kLegendY - kLegendClear - kTop - gaps) / static_cast<float>(std::max(lines, 1)));
    const float listH = gaps + static_cast<float>(lines) * pitch;
    // The gap between the list and the panel on the screen's centre line. The top: the pause page's at pausePageTop,
    // just under the pause list window's top; the replay page's (no list above it) at kTop. Either is raised only as
    // far as a list needs to clear the legend, never above kTop.
    const float x1 = -kPanelGap * 0.5f, x0 = x1 - listW;
    const float y0 =
        std::max(kTop, std::min(p.replay ? kTop : pausePageTop(), pauseSaveUi::kLegendY - kLegendClear - listH));
    const float y1 = y0 + listH;
    mui::drawWindow(x0, y0, x1, y1, ctx.window, ink, ctx);

    float fade = 1.0f;
    const float rest = mui::popupRowFades(ctx.window, 1, 0, &fade);
    const float selectedAlpha = mui::selectedRowFade(fade, rest);
    const float restAlpha = rest >= 0.0f && rest < 1.0f ? rest : 0.5f;

    p.rects.assign(p.rows.size(), mui::MouseRow{});
    const float glyphX = x0 + kPopupMarginX + kPopupListCursorRoom;
    float y = y0 + kPopupMarginY;
    last = kGroups;
    for (std::size_t k = 0; k < p.rows.size(); ++k) {
        const Row& r = p.rows[k];
        if (r.group != last) {
            y += last == kGroups ? 0.0f : kGroupGap;
            mui::drawText(text(kGroupHeads[r.group]), x0 + kPopupMarginX, y + pitch * 0.5f, kHeadLine, ink,
                          mui::Align::Left, 0.7f, ctx, lang);
            y += pitch;
            last = r.group;
        }
        const float mid = y + pitch * 0.5f;
        const bool selected = static_cast<int>(k) == p.sel;
        const float a = selected ? selectedAlpha : restAlpha;
        const Glyph glyph = r.radio ? (r.ticked ? kRadioOn : kRadioOff) : (r.ticked ? kBoxOn : kBoxOff);
        drawGlyph(glyph, glyphX, mid, kGlyph, a, ctx);
        mui::drawText(r.name, glyphX + kGlyph + kGlyphGap, mid, kRowLine, ink, mui::Align::Left, a, ctx, lang);
        if (r.held)
            drawGlyph(kLock, x1 - kPopupMarginX - kLockW, mid, kLockW, a, ctx);
        if (selected && ctx.cursor)
            ctx.cursor(glyphX - mui::kPopupListCursorX, mid, 1.0f, false, 1.0f);
        p.rects[k] = {x0 + kPopupMarginX, y, x1 - kPopupMarginX, y + pitch};
        y += pitch;
    }

    const std::size_t s = static_cast<std::size_t>(p.sel);
    const float textW = panelTextW(s);
    const float hE = mui::textBlockHeight(effects[s], textW, kEffectLine, lang);
    const float hQ = quotes[s].empty() ? 0.0f : mui::textBlockHeight(quotes[s], textW, kQuoteLine, lang);
    const float panelX = x1 + kPanelGap;
    const float panelH = 2.0f * kPopupMarginY + hE + (hQ > 0.0f ? kPanelBlockGap + hQ : 0.0f);
    mui::drawWindow(panelX, y0, panelX + textW + 2.0f * kPopupMarginX, y0 + panelH, ctx.window, ink, ctx);
    const float tx = panelX + kPopupMarginX;
    float ty = y0 + kPopupMarginY;
    mui::drawTextBlock(effects[s], tx, ty, textW, hE, kEffectLine, ink, 1.0f, ctx, lang);
    if (hQ > 0.0f) {
        ty += hE + kPanelBlockGap;
        mui::drawTextBlock(quotes[s], tx, ty, textW, hQ, kQuoteLine, kQuoteInk, 1.0f, ctx, lang);
    }

    const std::vector<mui::LegendItem> legend = {pauseSaveUi::confirmItem(), pauseSaveUi::backItem()};
    mui::drawLegend(legend, pauseSaveUi::kLegendY, ink, ctx);
}

inline bool hiddenLayer(std::uint32_t cls, std::uint32_t layer) {
    const Page& p = page();
    return (p.open || p.closing) && p.cls == cls && p.itemLayer == layer;
}
inline const bool kHiddenLayer = (::manager::menuui::hostHiddenLayer() = &hiddenLayer, true);

// Ends the closing page with its layer's fade, or when another menu runs.
inline void stepClosing(Page& p, std::uint32_t cls) {
    if (p.closing && (p.cls != cls || (W(p.itemLayer + 8) & ::manager::kSpriteLayerStateMask) == 0))
        p.closing = false;
}

inline void openPage(std::uint32_t obj, std::uint32_t cls, bool replay) {
    Page& p = page();
    ::manager::SpriteMenuClass* const c = ps2ptr<::manager::SpriteMenuClass>(cls);
    p.obj = obj;
    p.cls = cls;
    p.replay = replay;
    const std::uint32_t checkbox = static_cast<std::uint32_t>(
        ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
    const int itemNo = static_cast<int>(::SpriteMenuGetLayerNoByHash(obj, checkbox));
    p.itemLayer = c->layers.addr + static_cast<std::uint32_t>(itemNo) * 68u;
    p.listLayerNo = replay ? static_cast<int>(::SpriteMenuGetLayerNoByHash(
                                 obj, static_cast<std::uint32_t>(::kernel::MakeStrHashValue(
                                          ps2ptr<const char>(cell::gamecore::strReplayPauseAddItem)))))
                           : static_cast<int>(pauseSaveUi::pauseListLayerNo(obj));
    if (replay && p.listLayerNo >= 0)  // the pause list stays shown behind the page
        ::manager::SpriteMenuSetDispFlagNoFade(ps2ptr<std::uint8_t>(obj), p.listLayerNo, 0);
    p.sel = 0;
    p.offList = 0;
    p.rects.clear();
    p.open = true;
    p.closing = false;
    if (diag())
        std::printf("[item-menu] open (%s), itemLayer 0x%08x, list layer %d, get=%08x select=%08x hard=%d\n",
                    replay ? "replay" : "pause", p.itemLayer, p.listLayerNo, omakeBytes(cell::gamecore::omakeGetFlags),
                    omakeBytes(cell::gamecore::omakeSelectFlags), getGameHardMode() != 0 ? 1 : 0);
    stepInput(p, true);
    // A row of the original list the game's own selection points at opens the cursor there.
    const std::int32_t selected = static_cast<std::int32_t>(W(p.itemLayer + 0x38) << 11) >> 22;
    for (std::size_t k = 0; k < p.rows.size(); ++k)
        if (p.rows[k].menuId == selected)
            p.sel = static_cast<int>(k);
}

// The original list (item_menu off) once the player owns an item its difficulty's table has no slot for: its slots show
// the owned items, the difficulty's own first and in their order, and scroll when there are more items than slots.
struct SlotList {
    struct Slot {
        int menuId;
        std::uint32_t parts, name;
    };
    struct Item {
        int order, row, flag;
        std::uint32_t link;
    };
    std::uint32_t obj = 0, cls = 0;
    int top = 0, sel = 0;
    std::vector<Slot> slots;
    std::vector<Item> items;

    // The menu that runs this frame: another one's slots are forgotten.
    void follow(std::uint32_t menu, std::uint32_t menuCls) {
        if (obj != menu)
            obj = 0;
        cls = menuCls;
    }
};
inline SlotList& slotList() {
    static SlotList s;
    return s;
}

inline bool ownsBeyondList() {
    const bool hard = getGameHardMode() != 0;
    for (const ItemDef& d : kItems) {
        std::uint32_t row = 0;
        if (listedBeyond(d.flag) && _omakeGetFlagChk(static_cast<std::uint32_t>(d.flag)) != 0 &&
            tableRowOf(d.flag, row) >= 0 && W(row + (hard ? 8u : 4u)) == zeroHash())
            return true;
    }
    return false;
}

inline std::uint32_t checkboxHash() {
    return static_cast<std::uint32_t>(
        ::kernel::MakeStrHashValue(ps2ptr<const char>(cell::gamecore::strOmakeItemCheckbox)));
}

inline void readSlots(SlotList& s, std::uint32_t obj) {
    const bool hard = getGameHardMode() != 0;
    s.obj = obj;
    s.slots.clear();
    s.items.clear();
    for (const ItemDef& d : kItems) {
        std::uint32_t row = 0;
        const int index = tableRowOf(d.flag, row);
        if (index < 0)
            continue;
        const std::uint32_t name = W(row + (hard ? 8u : 4u));
        const bool own = name != zeroHash();
        int order = 0x100 + index;
        if (own) {
            order = static_cast<int>(::manager::SpriteMenuGetMenuIdByHash(
                ps2ptr<std::uint8_t>(obj), static_cast<int>(checkboxHash()), static_cast<int>(name)));
            s.slots.push_back({order, W(row + (hard ? 0x10u : 0xCu)), name});
        }
        if (_omakeGetFlagChk(static_cast<std::uint32_t>(d.flag)) != 0 && (own || listedBeyond(d.flag)))
            s.items.push_back({order, index, d.flag, W(row + 0x1Cu)});
    }
    std::sort(s.slots.begin(), s.slots.end(), [](const auto& a, const auto& b) { return a.menuId < b.menuId; });
    std::sort(s.items.begin(), s.items.end(), [](const auto& a, const auto& b) { return a.order < b.order; });
}

inline void fillSlots(const SlotList& s) {
    std::uint8_t* const menu = ps2ptr<std::uint8_t>(s.obj);
    const int layerNo = static_cast<int>(::SpriteMenuGetLayerNoByHash(s.obj, checkboxHash()));
    for (std::size_t k = 0; k < s.slots.size(); ++k) {
        const std::size_t at = static_cast<std::size_t>(s.top) + k;
        const bool shown = at < s.items.size();
        ::manager::SpriteMenuSetMenuDispFlag(menu, layerNo, s.slots[k].menuId, shown ? 1 : 0);
        if (!shown)
            continue;
        ::manager::SpriteMenuSetPartsDefValueByHash(menu, checkboxHash(), s.slots[k].parts, s.items[at].row);
        ::manager::SpriteMenuSetCheckBoxByHash(menu, checkboxHash(), s.slots[k].name,
                                               static_cast<int>(_omakeSelectFlagChk(s.items[at].flag)));
    }
}

// The menu's Up at the first slot and Down at the last one, which it has just taken around to the other end.
inline void scrollSlots(SlotList& s, ::manager::SpriteMenuClass* c, std::uint32_t layer) {
    const int slots = static_cast<int>(s.slots.size()), n = static_cast<int>(s.items.size());
    const int id = static_cast<std::int32_t>(W(layer + 0x38) << 11) >> 22;
    int sel = 0;
    for (int k = 0; k < slots; ++k)
        if (s.slots[static_cast<std::size_t>(k)].menuId == id)
            sel = k;
    const bool up = (c->padEvent & ::manager::kMenuPadUp) != 0;
    if (n > slots && (up || (c->padEvent & ::manager::kMenuPadDown) != 0) && !mui::mouseWalksRows() &&
        s.sel == (up ? 0 : slots - 1)) {
        const int last = n - slots;
        const bool around = s.top == (up ? 0 : last);
        s.top = around ? (up ? last : 0) : s.top + (up ? -1 : 1);
        sel = up == around ? slots - 1 : 0;
        ::manager::SpriteMenuSetSelectMenuId(ps2ptr<std::uint8_t>(s.obj),
                                             static_cast<std::uint32_t>(s.slots[static_cast<std::size_t>(sel)].menuId));
    }
    s.sel = sel;
}

inline void drawMore(const SlotList& s) {
    const int slots = static_cast<int>(s.slots.size()), n = static_cast<int>(s.items.size());
    if (s.obj == 0 || n <= slots || itemMenuEnabled())
        return;
    const std::uint32_t layer = ps2ptr<::manager::SpriteMenuClass>(s.cls)->layers.addr +
                                static_cast<std::uint32_t>(::SpriteMenuGetLayerNoByHash(s.obj, checkboxHash())) * 68u;
    float box[4];
    if ((W(layer + 8) & ::manager::kSpriteLayerStateMask) == 0 || !mui::alertExtent(s.cls, layer, box))
        return;
    constexpr float kSize = 10.0f;
    const float x = (box[0] + box[2] - kSize) * 0.5f;
    const mui::DrawCtx ctx = pauseSaveUi::ctxFor(layer, mui::layerDrawAlpha(layer), 0);
    if (s.top > 0)
        drawGlyph(kMoreUp, x, box[1] + 6.0f, kSize, 1.0f, ctx);
    if (s.top + slots < n)
        drawGlyph(kMoreDown, x, box[3] - 6.0f, kSize, 1.0f, ctx);
}

}  // namespace itemMenu

// SetItemMenuDisp, and each frame the original list is open: false when its table's own slots hold every item owned.
// Name invented: not in the binary
inline bool itemMenuSlotsShow(std::uint32_t obj) {
    using namespace itemMenu;
    SlotList& s = slotList();
    if (itemMenuEnabled() || !ownsBeyondList()) {
        s.obj = 0;
        return false;
    }
    readSlots(s, obj);
    ::manager::SpriteMenuClass* const c = ::GetSpriteMenuClass(obj);
    const std::uint32_t layer =
        c->layers.addr + static_cast<std::uint32_t>(::SpriteMenuGetLayerNoByHash(obj, checkboxHash())) * 68u;
    if ((W(layer + 8) & ::manager::kSpriteLayerStateMask) == ::manager::kSpriteLayerFadeInRequest) {  // it opens
        s.top = s.sel = 0;
        ::manager::SpriteMenuSetSelectMenuId(ps2ptr<std::uint8_t>(obj), 0);
    } else {
        scrollSlots(s, c, layer);
    }
    fillSlots(s);
    return true;
}

// The name values of every item those slots scroll through, for a window that keeps its width; none for another layer.
// Name invented: not in the binary
inline std::vector<int> itemMenuSlotValues(std::uint32_t layer) {
    using namespace itemMenu;
    const SlotList& s = slotList();
    std::vector<int> values;
    if (s.obj != 0 && s.items.size() > s.slots.size() && !itemMenuEnabled() && W(W(layer) + 4) == checkboxHash())
        for (const SlotList::Item& it : s.items)
            values.push_back(it.row);
    return values;
}

// SelectOmakeItem over those slots: the item under menuId, ticked and unticked by the game's own rule.
// Name invented: not in the binary
inline bool itemMenuSlotsSelect(std::uint32_t obj, int menuId) {
    using namespace itemMenu;
    SlotList& s = slotList();
    if (itemMenuEnabled() || s.obj != obj || !ownsBeyondList())
        return false;
    for (std::size_t k = 0; k < s.slots.size() && s.top + k < s.items.size(); ++k) {
        if (s.slots[k].menuId != menuId)
            continue;
        const SlotList::Item& it = s.items[s.top + k];
        if (_omakeSelectFlagChk(it.flag) == 0)
            _omakeSelectFlagSet(it.flag);
        else if (((it.link >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) !=
                 static_cast<std::uint32_t>(getSelectWeapon()))
            _omakeSelectFlagCls(it.flag);
        if (diag())
            std::printf("[item-menu] slot %d flag %d select=%08x\n", menuId, it.flag,
                        omakeBytes(cell::gamecore::omakeSelectFlags));
    }
    fillSlots(s);
    return true;
}

// Name invented: not in the binary
inline bool itemMenuOwnsBeyondList() {
    return itemMenu::ownsBeyondList();
}

// The items a save's GET flags hold, of both difficulties (new_game_carry_backend.h).
// Name invented: not in the binary
inline int newGameCarryItemCount(const std::uint8_t* getFlags) {
    int n = 0;
    for (const itemMenu::ItemDef& d : itemMenu::kItems)
        if (((getFlags[d.flag >> 3] >> (d.flag & 7)) & 1) != 0 && itemMenu::listedAnywhere(d.flag))
            ++n;
    return n;
}

// Name invented: not in the binary
inline bool itemMenuEnabled() {
    return ::kernel::platform::itemMenu();
}

// The pause list's Item row. item_menu: always, since the mask and cloak groups always have their default rows. Off: the
// original's rule, or an item only this port gives.
inline bool pauseItemRowOffered() {
    return itemMenuEnabled() || (::getGameClearCnt() > 0 && GetNumOmakeItem() > 0) || itemMenuOwnsBeyondList();
}

// After the pause menu's POST (state 5 is the item list).
// Name invented: not in the binary
inline void itemMenuAfterPost(std::uint32_t obj, std::uint32_t cls, std::uint32_t state) {
    using namespace itemMenu;
    Page& p = page();
    stepClosing(p, cls);
    slotList().follow(obj, cls);
    if (p.open) {
        if (p.replay)
            return;
        stepInput(p, false);
        return;
    }
    if (state != static_cast<std::uint32_t>(kPauseState))
        return;
    if (itemMenuEnabled()) {
        openPage(obj, cls, false);
    } else {
        const ::kernel::platform::coop::Scope owner(aom_coopMenuPlayer());
        itemMenuSlotsShow(obj);
    }
}

// The Item page is open over the pause list.
// Name invented: not in the binary
inline bool itemMenuPauseOpen() {
    return itemMenu::page().open && !itemMenu::page().replay;
}

// The pause menu's draw, once per frame (pauseListDraw).
// Name invented: not in the binary
inline void itemMenuPauseDraw() {
    using namespace itemMenu;
    drawMore(slotList());
    Page& p = page();
    if ((p.open || p.closing) && !p.replay)
        draw(p);
}

// The replay pause's frame, after its step and draw: opening, input and the page.
// Name invented: not in the binary
inline void itemMenuReplayFrame(std::uint32_t obj, std::uint32_t cls, std::int32_t state) {
    using namespace itemMenu;
    Page& p = page();
    stepClosing(p, cls);
    if (!p.open && state == kReplayState && itemMenuEnabled())
        openPage(obj, cls, true);
    slotList().follow(obj, cls);
    drawMore(slotList());
    if (!p.replay)
        return;
    if (p.open)
        stepInput(p, false);
    if (p.open || p.closing)
        draw(p);
}

}  // namespace gamecore
