#pragma once
// Save pages (PC upgrade, setting pc_save_ui): each page is
// its own card folder (kernel::mcHostPage). On the load and save file lists and on the load screen's
// "No save data", D-pad left/right (the menu's 0x10/0x20 pad bits) or a push of the left stick switch
// page (the load screen's "No save data" only to pages holding save data); the state machines then re-read
// the card as their own slot choice does. The slot selector is not drawn, and the file list's window takes its place,
// one row taller, with the page bar in that row.
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/sprite/alert_redraw_backend.h"
#include "../../manager/sprite/sprite_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../../manager/sprite/text_font_backend.h"
#include "../../manager/sprite/text_roles_backend.h"
#include "../../manager/sprite/text_menu_backend.h"
#include "save_character_backend.h"

namespace kernel {
uint32_t MakeStrHashValue(const char* str);
}
namespace manager {
inline int32_t sePlaySystemSound(int32_t seId);
inline void SpriteMenuSetSpriteObjectParam(int32_t spriteObj, int32_t paramsStruct);
inline void spriteCalcQuadCorners(float* output, const float* input, int32_t selector);
inline void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                             float angle, uint32_t layerIndex, uint32_t cornerSelector);
}
extern "C" {
uintptr_t SpriteMenuGetLayerNoByHash(uintptr_t mgr, uintptr_t hash);
}

namespace gamecore {

// The page step this frame: -1 left, +1 right, 0 none. The stick counts once per push: past half its
// travel from the centre, and again only after it has come back within a quarter.
// Name invented: not in the binary
inline int32_t savePageStep(std::uint32_t cls) {
    static bool s_stickHeld = false;
    const std::uint32_t pad = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(cls)->padEvent;
    int32_t step = (pad & ::manager::kMenuPadLeft) != 0 ? -1 : (pad & ::manager::kMenuPadRight) != 0 ? 1 : 0;
    const int32_t lx = static_cast<int32_t>(::manager::padManagerData()->state.leftStickX) - 0x80;
    if (s_stickHeld) {
        s_stickHeld = std::abs(lx) >= 0x20;
    } else if (std::abs(lx) >= 0x40) {
        s_stickHeld = true;
        if (step == 0)
            step = lx < 0 ? -1 : 1;
    }
    return step;
}

// Whether a page holds save data: its main data file, named as the binary names both the save
// directory and the file in it (MANAGER .data 0x403293C8).
// Name invented: not in the binary
inline bool savePageHasSaves(int32_t page) {
    const char* const name = ::kernel::ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName);
    std::error_code ec;
    return std::filesystem::is_regular_file(::kernel::mcHostPageRoot(page) / name / name, ec);
}

// The page `step` away from the current one, wrapping; with savedOnly the next one that holds save data
// in that direction, or 0 when no other page does.
// Name invented: not in the binary
inline int32_t savePageTarget(int32_t step, bool savedOnly) {
    const int32_t n = ::kernel::mcHostPageCount();
    for (int32_t k = 1; k < n; ++k) {
        const int32_t p = ((::kernel::mcHostPage() - 1 + k * step) % n + n) % n + 1;
        if (!savedOnly || savePageHasSaves(p))
            return p;
    }
    return 0;
}

// True when this frame switched the page (pc_save_ui on and a step): the caller re-reads the card. The
// load screen's "No save data" passes savedOnly, so it skips pages without save data.
// Name invented: not in the binary
inline bool savePageSwitch(std::uint32_t cls, bool savedOnly) {
    if (!::kernel::platform::pcSaveUiEnabled())
        return false;
    const int32_t step = savePageStep(cls);
    if (step == 0)
        return false;
    const int32_t page = savePageTarget(step, savedOnly);
    if (page == 0)
        return false;
    ::kernel::mcHostSetPage(page);
    ::manager::sePlaySystemSound(
        static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_cursor"))));
    return true;
}

// True from a page switch until the list state has taken the card's re-read (command 3): the list
// stays on screen meanwhile, and its entries are refilled in place.
// Name invented: not in the binary
inline bool& savePageReading() {
    static bool reading = false;
    return reading;
}

// The page the load screen opens on: the current (last used) page when it holds save data, else the
// nearest one that does, the lower first on a tie; unchanged when no page does.
// Name invented: not in the binary
inline void savePageLoadOpen() {
    savePageReading() = false;
    if (!::kernel::platform::pcSaveUiEnabled())
        return;
    const int32_t n = ::kernel::mcHostPageCount(), page = ::kernel::mcHostPage();
    if (savePageHasSaves(page))
        return;
    for (int32_t d = 1; d < n; ++d) {
        for (const int32_t p : {page - d, page + d}) {
            if (p >= 1 && p <= n && savePageHasSaves(p)) {
                ::kernel::mcHostSetPage(p);
                return;
            }
        }
    }
}

// The bar's label: line height in display lines, gap to the list box, room between label and arrows.
inline float savePageBarLine() {
    return ::manager::textFontLine(::manager::textRoleLine(::manager::TextRole::Row),
                                   ::manager::textLanguage(::manager::textmenu::gameLanguage()));
}
// The bar's row in the list window, in entry rows: the window grows by kSavePageBarRows, and the bar
// sits kSavePageBarAbove rows above the first entry (a quarter row more room on each side of it).
constexpr float kSavePageBarRows = 1.5f;
constexpr float kSavePageBarAbove = 1.25f;
constexpr float kSavePageBarSpace = 10.0f;
// Half the 640x512 PAL display in sprite coordinates: a part parked beyond it is not part of a window.
constexpr float kSavePageHalfW = 320.0f;
constexpr float kSavePageHalfH = 256.0f;

// The language's save.page string ("{N}/{TOTAL}") with the page numbers in; "{N}/{TOTAL}" when the pack
// has no such string.
// Name invented: not in the binary
inline std::string savePageLabel(const std::string& lang) {
    const ::manager::TextPack* p = ::manager::textPack(lang);
    std::string s;
    if (p) {
        const auto it = p->strings.find(::manager::textNamedKey("save.page"));
        if (it != p->strings.end())
            s = it->second;
    }
    if (s.empty())
        s = "{N}/{TOTAL}";
    auto put = [&s](const char* token, int32_t v) {
        const std::string t(token);
        for (std::size_t at = s.find(t); at != std::string::npos; at = s.find(t))
            s.replace(at, t.size(), std::to_string(v));
    };
    // While the card is read again the rows are still the old page's: the label stays with them.
    static int32_t shown = 0;
    if (!savePageReading() || shown == 0)
        shown = ::kernel::mcHostPage();
    put("{N}", shown);
    put("{TOTAL}", ::kernel::mcHostPageCount());
    return s;
}

// The record of the menu layer named by the PS2 string at str; 0 when the menu has none.
// Name invented: not in the binary
inline std::uint32_t savePageLayer(std::uint32_t obj, std::uint32_t cls, std::uint32_t str) {
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t n = static_cast<std::int32_t>(
        ::SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(ps2ptr<const char>(str))));
    return n < 0 ? 0u : *ps2ptr<std::uint32_t>(cls) + static_cast<std::uint32_t>(n) * 0x44u;
}

// The y offset spriteMenuDrawLayer adds to a layer on a screen under 448 lines.
// Name invented: not in the binary
inline float savePageLayerYOff(std::uint32_t layer) {
    using ::kernel::ps2mem::ps2ptr;
    if (::kernel::getDrawScreenHeight() >= 448)
        return 0.0f;
    return static_cast<float>(
        static_cast<std::int32_t>(ps2ptr<::manager::SpriteMenuLayerDef>(*ps2ptr<std::uint32_t>(layer))->yOffset));
}

// The extent of a layer's window frame in sprite coordinates (the origin is the display's centre), as
// spriteMenuDrawLayer places it with the layer unscaled and unrotated: its undecorated parts (flags 0,
// no selection, text or number) whose centre is on the display; false when it has none.
// Name invented: not in the binary
inline bool savePageLayerBox(std::uint32_t layer, float box[4]) {
    using ::kernel::ps2mem::ps2ptr;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) { return *ps2ptr<float>(a); };
    // The sprite lives in PS2 memory: SpriteMenuSetSpriteObjectParam takes its 32-bit address.
    ::manager::Sprite& spr = *static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    const auto sp = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&spr)));
    bool any = false;
    const float ox = F(layer + 28), oy = F(layer + 32) + savePageLayerYOff(layer);
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = W(layer + 4) + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t rec = W(entry);
        if (W(rec + 16) != 0)
            continue;
        ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(entry));
        float c[12];
        ::manager::spriteCalcQuadCorners(c, reinterpret_cast<const float*>(&spr),
                                         static_cast<std::int32_t>(W(rec + 112)));
        if (std::abs(ox + spr.posX) > kSavePageHalfW || std::abs(oy + spr.posY) > kSavePageHalfH)
            continue;
        for (int k = 0; k < 4; ++k) {
            const float x = ox + spr.posX + c[3 * k], y = oy + spr.posY + c[3 * k + 1];
            box[0] = any ? std::min(box[0], x) : x;
            box[1] = any ? std::min(box[1], y) : y;
            box[2] = any ? std::max(box[2], x) : x;
            box[3] = any ? std::max(box[3], y) : y;
            any = true;
        }
    }
    ::kernel::iosFree(&spr);
    return any;
}

// The file-list layout with pc_save_ui, for one menu draw: the slot selector is not drawn; the file
// list's window grows kSavePageBarRows entry rows at the top (its top frame row moves up by that, its
// middle row stretches by it), and the list with its button hints moves so that the grown window's top is where
// the selector's box was; the page bar goes in the new row. Everything drawn until savePageLayoutEnd
// stays out of auto fit's HUD rule (SpriteBackend::autofitExempt). savePageLayoutEnd puts every layer
// and part back, so the menu's own state never sees the change.
struct SavePageLayout {
    static constexpr int kMaxFrame = 16;
    std::uint32_t slot = 0, slotFlags = 0;
    std::uint32_t list = 0, hints = 0;
    bool exempt = false;  // holds SpriteBackend::autofitExempt until savePageLayoutEnd
    float listY = 0.0f, hintsY = 0.0f;
    float row = 0.0f;         // the list's entry pitch; 0: the window did not grow
    float firstEntry = 0.0f;  // the first entry's y, relative to the list layer
    int frameN = 0;
    std::uint32_t frame[kMaxFrame] = {};
    float frameY[kMaxFrame] = {}, frameScaleY[kMaxFrame] = {};
    // The window widened leftwards for the characters (player_character): the list layer's x and its frame parts'.
    std::uint32_t wideList = 0;
    float wideX = 0.0f, wideW = 0.0f;  // wideW: how far it moved
    int wideN = 0;
    std::uint32_t wideFrame[kMaxFrame] = {};
    float wideFrameX[kMaxFrame] = {}, wideFrameScaleX[kMaxFrame] = {};
    // The columns with pc_save_ui (saveListColumnsBegin): the window's left and right edges, sprite coordinates, and
    // the Hard letter parts it moved.
    bool columns = false;
    float colX0 = 0.0f, colX1 = 0.0f;
    int letterN = 0;
    std::uint32_t letter[saveCharacter::kSlots] = {};
    float letterX[saveCharacter::kSlots] = {};
};

// How much the file list's window grows to the left while it names characters (more past a row's clear number and
// hard-mode letter, saveListWidenBegin), and where the rows' time column ends (layer space, measured: 192.4 at its
// widest, Japanese). A row's label starts kSaveListLabelGap past its row's end and ends kSaveListLabelMargin inside
// the window.
constexpr float kSaveListCharacterW = 36.0f, kSaveListTimeRight = 196.0f;
constexpr float kSaveListLabelGap = 6.0f, kSaveListLabelMargin = 11.0f;

// Where each file's row of the list ends in sprite coordinates: its last shown part (the clear number and the
// hard-mode letter where the save has them), no nearer than the time column's end.
// Name invented: not in the binary
inline void saveListRowEnds(std::uint32_t list, float (&end)[saveCharacter::kSlots]) {
    using ::kernel::ps2mem::ps2ptr;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) { return *ps2ptr<float>(a); };
    const float ox = F(list + 28);
    for (float& e : end)
        e = ox + kSaveListTimeRight;
    ::manager::Sprite& spr = *static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    const auto sp = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&spr)));
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(list + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask);
         ++i) {
        const std::uint32_t entry = W(list + 4) + static_cast<std::uint32_t>(i) * 28u;
        const std::uint32_t rec = W(entry);
        const std::uint32_t flags = W(rec + 16);
        const std::int32_t file = static_cast<std::int32_t>(W(rec + 20));
        // The frame (flags 0), the cursor, a hidden part and one at alpha 0 (the letter of a Normal save) end no row.
        if (flags == 0 || (flags & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) != 0 || file < 0 ||
            file >= saveCharacter::kSlots || static_cast<std::uint8_t>(static_cast<std::int32_t>(F(entry + 0x14))) == 0)
            continue;
        ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(entry));
        float c[12];
        ::manager::spriteCalcQuadCorners(c, reinterpret_cast<const float*>(&spr),
                                         static_cast<std::int32_t>(W(rec + 112)));
        for (int k = 0; k < 4; ++k)
            end[file] = std::max(end[file], ox + spr.posX + c[3 * k]);
    }
    ::kernel::iosFree(&spr);
}

inline bool saveListRowLabeled(int file);  // ui/pause_save_ui_backend.h

// How far the last draw moved the file list from its layer's own place: the mouse reads the layer before the next
// draw moves it again. seq is the host frame of that draw.
struct SaveListDrawn {
    std::uint32_t list = 0, seq = 0;
    float dx = 0.0f, dy = 0.0f;
    float shiftX = 0.0f;   // the whole list moved across (pause_load's placement)
    bool columns = false;  // drawn with saveListColumnsBegin's window, x0..x1 before shiftX
    float x0 = 0.0f, x1 = 0.0f;
};
// Name invented: not in the binary
inline SaveListDrawn& saveListDrawn() {
    static SaveListDrawn d;
    return d;
}

// The page bar's arrows as last drawn, in sprite coordinates, for the mouse.
struct SavePageArrows {
    std::uint32_t list = 0, seq = 0;
    float x[2] = {0.0f, 0.0f};
    float y = 0.0f, halfW = 0.0f, halfH = 0.0f;
};
// Name invented: not in the binary
inline SavePageArrows& savePageArrows() {
    static SavePageArrows a;
    return a;
}

inline std::string saveListRowName(int file);  // ui/pause_save_ui_backend.h
inline std::string saveListRowMark(int file);  // ui/pause_save_ui_backend.h

// The file list's columns with pc_save_ui (playtest #92, the layout the user approved 2026-12-22), host px of a
// 1080-tall frame, scaled with the frame as the rows' text is: the cursor's ink this far in from the window's inner
// edge, the places after the cursor, the defeated count after the longest place, the clear numbers after the time,
// the Hard letters after them, the characters after the marks, the inner edge after the characters. The mods marks, on a
// page that has one, stand after the characters at the characters' own gap.
constexpr float kSaveListCursorIn = 20.0f, kSaveListPlaceGap = 10.0f, kSaveListCountGap = 40.0f;
constexpr float kSaveListMarkGap = 17.0f, kSaveListLetterGap = 11.0f, kSaveListCharacterGap = 34.0f;
constexpr float kSaveListEdgeGap = 26.0f;
// The window art's border: its inner edges this far inside its parts' box, display units (measured); the least room
// the window keeps from the display's edge.
constexpr float kSaveListInsetLeft = 1.1f, kSaveListInsetRight = 2.4f, kSaveListDisplayMargin = 8.0f;

// The file list's columns with pc_save_ui: the window hugs the shown page's text, laid out as the columns of
// FileListPlan (the font text takes them, text_menu_backend.h's fileListPiece; drawListCharacters the names), its
// centre where the window of saveListWidenBegin has it (pause_load centres it again); its left and right frame columns
// move and its middle stretches. False, and nothing moved, when a string or part is missing: the window then draws as
// saveListWidenBegin lays it out.
// Name invented: not in the binary
// UPGRADED: pc_save_ui -- the file list's window hugs the page's columns
inline bool saveListColumnsBegin(std::uint32_t list, SavePageLayout& l) {
    using ::kernel::ps2mem::ps2ptr;
    namespace tm = ::manager::textmenu;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *ps2ptr<float>(a); };
    const std::string lang = ::manager::textLanguage(tm::gameLanguage());
    const ::manager::TextPack* const pack = ::manager::textPack(lang);
    float vx, vy, vw, vh, winW, winH, box[4];
    if (pack == nullptr || !::kernel::GsPath1Backend::displayRect(vx, vy, vw, vh, winW, winH) ||
        !savePageLayerBox(list, box))
        return false;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    const float fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
    const float fbH = static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
    if (vw <= 0.0f || vh <= 0.0f)
        return false;
    const float k = (vh / fbH) / (vw / fbW), px = k * fbH / 1080.0f;
    const float ox = F(list + 28), yOff = savePageLayerYOff(list), oy = F(list + 32) + yOff;
    const float rowLine = ::manager::textRoleLine(::manager::TextRole::Row);
    const float line = ::manager::textFontLine(rowLine, lang);

    struct Row {
        bool place = false;
        std::string count, time, clear, letter;
        float placeW = 0.0f, letterArt = 0.0f;  // letterArt: the letter's art, drawn as it is (no string in the pack)
        std::uint32_t letterPart = 0;
    };
    Row rows[saveCharacter::kSlots];
    // The rows' part names: SP_POSn_child1, child3, child4, child5.
    const std::uint32_t tables[4] = {cell::gamecore::spritePosChild1Names, cell::gamecore::spritePosChild3Names,
                                     cell::gamecore::spritePosChild4Names, cell::gamecore::spritePosChild5Names};
    std::uint32_t names[4][10];
    for (int t = 0; t < 4; ++t)
        for (std::uint32_t n = 0; n < 10u; ++n)
            names[t][n] = ::kernel::MakeStrHashValue(ps2ptr<const char>(W(tables[t] + n * 4u)));
    auto named = [&](int t, std::uint32_t hash) { return std::find(names[t], names[t] + 10, hash) != names[t] + 10; };
    ::manager::Sprite& spr = *static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    const auto sp = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&spr)));
    float placeScale = 1.0f, minX = 0.0f, maxX = 0.0f;
    int frameN = 0;
    std::uint32_t frame[SavePageLayout::kMaxFrame] = {}, cursor = 0;
    bool ok = true;
    const std::int32_t parts = static_cast<std::int32_t>((W(list + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask);
    for (std::int32_t i = 0; i < parts && ok; ++i) {
        const std::uint32_t entry = W(list + 4) + static_cast<std::uint32_t>(i) * 28u, rec = W(entry);
        const std::uint32_t flags = W(rec + 16), hash = W(rec + 4);
        const std::int32_t file = static_cast<std::int32_t>(W(rec + 20));
        const bool shown = static_cast<std::uint8_t>(static_cast<std::int32_t>(F(entry + 0x14))) != 0;
        if (flags == 0) {
            if (std::abs(ox + F(rec + 0x1C)) > kSavePageHalfW || std::abs(oy + F(rec + 0x20)) > kSavePageHalfH)
                continue;
            if (frameN == SavePageLayout::kMaxFrame) {
                ok = false;
                break;
            }
            minX = frameN == 0 ? F(rec + 0x1C) : std::min(minX, F(rec + 0x1C));
            maxX = frameN == 0 ? F(rec + 0x1C) : std::max(maxX, F(rec + 0x1C));
            frame[frameN++] = rec;
            continue;
        }
        if ((flags & ::manager::kMenuPartHidden) != 0)
            continue;
        if ((flags & ::manager::kMenuPartCursor) != 0) {
            cursor = cursor == 0 ? entry : cursor;
            continue;
        }
        if (file < 0 || file >= saveCharacter::kSlots)
            continue;
        Row& r = rows[file];
        const std::int32_t value = static_cast<std::int32_t>(W(rec + 12));
        if ((flags & ::manager::kMenuPartLinked) != 0) {
            const auto id = pack->layerValues.find("place:" + std::to_string(value));
            std::string s;
            ok = id != pack->layerValues.end() && tm::groupTextById(id->second, "", s);
            r.place = true;
            r.placeW = ::manager::textStringWidth(s, lang, line, true) * k;
            placeScale = std::abs(F(rec + 0x28)) > 0.0f ? std::abs(F(rec + 0x28)) : 1.0f;
        } else if ((flags & ::manager::kMenuPartNumeric) != 0) {
            if (named(0, hash))
                ok = tm::groupTextById("file.defeated", std::to_string(value), r.count);
            else if (named(1, hash))
                r.time = "/ " + ::manager::menuui::alertredraw::timeText(rec);
            else if (named(2, hash) && shown && (static_cast<std::int32_t>(W(entry + 24) << 4) >> 24) > 0)
                r.clear = std::to_string(value);
        } else if (shown && named(3, hash)) {
            ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(entry));
            if (!tm::artTextOf(spr, r.letter))
                r.letterArt = spr.texWidth * std::abs(spr.scaleX);
            r.letterPart = rec;
        }
    }
    // The cursor's ink (inkBoxOf, as the font text's cells take theirs): its width, and where it starts in the art.
    float cursorInkW = 0.0f, cursorInk = 0.0f;
    if (ok && cursor != 0) {
        ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(cursor));
        const int tw = static_cast<int>(std::lround(spr.texWidth));
        const float w = spr.texWidth * spr.scaleX;
        tm::InkBox ib{};
        if (tw > 0 && tm::inkBoxOf(static_cast<std::uint32_t>(spr.texture), spr.u0, spr.v0, tw,
                                   static_cast<int>(std::lround(spr.texHeight)), ib)) {
            cursorInk = static_cast<float>(ib.x0) / static_cast<float>(tw);
            cursorInkW = static_cast<float>(ib.x1 - ib.x0) / static_cast<float>(tw) * w;
        } else {
            cursorInkW = w;
        }
    }
    ::kernel::iosFree(&spr);
    if (!ok || frameN == 0 || minX == maxX || cursor == 0)
        return false;

    auto width = [&](const std::string& s) {
        return s.empty() ? 0.0f : ::manager::textStringWidth(s, lang, line, true) * k;
    };
    float placeW = 0.0f, count = 0.0f, time = 0.0f, clear = 0.0f, letter = 0.0f, letterArt = 0.0f, label = 0.0f;
    float mark = 0.0f;
    for (int f = 0; f < saveCharacter::kSlots; ++f) {
        if (!rows[f].place)
            continue;
        placeW = std::max(placeW, rows[f].placeW);
        count = std::max(count, width(rows[f].count));
        time = std::max(time, width(rows[f].time));
        clear = std::max(clear, width(rows[f].clear));
        letter = std::max(letter, width(rows[f].letter));
        letterArt = std::max(letterArt, rows[f].letterArt);
        label = std::max(label, ::manager::menuui::textWidth(saveListRowName(f), rowLine));
        mark = std::max(mark, ::manager::menuui::textWidth(saveListRowMark(f), rowLine));
    }
    if (placeW <= 0.0f || count <= 0.0f)
        return false;
    // A letter drawn as its art keeps its art's width when the text shrinks (s).
    const bool letters = letter > 0.0f || letterArt > 0.0f, marks = clear > 0.0f || letters;
    const float markGap = mark > 0.0f && label > 0.0f ? kSaveListCharacterGap : 0.0f;
    const float gaps =
        (kSaveListCursorIn + kSaveListPlaceGap + kSaveListCountGap + (marks ? kSaveListMarkGap : 0.0f) +
         (clear > 0.0f && letters ? kSaveListLetterGap : 0.0f) + kSaveListCharacterGap + markGap + kSaveListEdgeGap) *
            px +
        cursorInkW + tm::kNumberAfterLabel + std::max(0.0f, letterArt - letter);
    const float text = placeW + count + time + clear + letter + label + mark;
    const float halfW = fbW * 0.5f - kSaveListDisplayMargin;
    const float most = 2.0f * halfW - kSaveListInsetLeft - kSaveListInsetRight;
    const float s = gaps + text > most ? std::max(0.5f, (most - gaps) / text) : 1.0f;

    // Layer space from here.
    const float boxL = box[0] - ox, boxR = box[2] - ox;
    const float outerW = gaps + text * s + kSaveListInsetLeft + kSaveListInsetRight;
    float centre = (boxL + boxR) * 0.5f - (saveCharacterList().show ? kSaveListCharacterW * 0.5f : 0.0f);
    const float lo = -halfW + outerW * 0.5f - ox, hi = halfW - outerW * 0.5f - ox;
    centre = lo > hi ? -ox : std::clamp(centre, lo, hi);
    const float newL = centre - outerW * 0.5f, newR = centre + outerW * 0.5f;
    tm::FileListPlan p;
    p.list = list;
    p.yOff = yOff;
    p.x0 = std::min(boxL, newL);
    p.x1 = std::max(boxR, newR);
    p.y0 = box[1] - oy;
    p.y1 = box[3] - oy;
    p.scale = s;
    p.nominal = line * placeScale * s;
    float x = newL + kSaveListInsetLeft + kSaveListCursorIn * px;
    p.cursorX = x;
    p.cursorInk = cursorInk;
    x += cursorInkW + kSaveListPlaceGap * px;
    p.nameX = x;
    x += placeW * s + kSaveListCountGap * px + count * s;
    p.countRight = x;
    x += tm::kNumberAfterLabel + time * s;
    if (marks)
        x += kSaveListMarkGap * px;
    if (clear > 0.0f) {
        x += clear * s;
        p.clearRight = x;
        if (letters)
            x += kSaveListLetterGap * px;
    }
    p.letterX = x;
    x += std::max(letter * s, letterArt) + kSaveListCharacterGap * px + label * s;
    p.labelRight = x;
    p.markRight = x + markGap * px + mark * s;

    const float dL = newL - boxL, dR = newR - boxR;
    l.wideN = frameN;
    for (int n = 0; n < frameN; ++n) {
        const std::uint32_t r = frame[n];
        l.wideFrame[n] = r;
        l.wideFrameX[n] = F(r + 0x1C);
        l.wideFrameScaleX[n] = F(r + 0x24);
        if (l.wideFrameX[n] == minX) {
            F(r + 0x1C) = minX + dL;
        } else if (l.wideFrameX[n] == maxX) {
            F(r + 0x1C) = maxX + dR;
        } else if (F(r + 0x34) > 0.0f) {
            F(r + 0x1C) = l.wideFrameX[n] + (dL + dR) * 0.5f;
            F(r + 0x24) = l.wideFrameScaleX[n] + (dR - dL) / F(r + 0x34);
        }
    }
    // A letter drawn as its art starts at letterX (its corner is its left edge); a font letter is placed by fileListPiece.
    l.letterN = 0;
    for (int f = 0; f < saveCharacter::kSlots; ++f)
        if (rows[f].letterPart != 0) {
            l.letter[l.letterN] = rows[f].letterPart;
            l.letterX[l.letterN++] = F(rows[f].letterPart + 0x1C);
            F(rows[f].letterPart + 0x1C) = p.letterX;
        }
    l.columns = true;
    l.colX0 = ox + newL;
    l.colX1 = ox + newR;
    tm::fileListPlan() = p;
    saveListDrawn() = {list, ::kernel::platform::hostMenuMouse().seq, 0.0f, 0.0f, 0.0f, true, l.colX0, l.colX1};
    return true;
}

// The window's right column stays and its left column and the rows move left: the middle column stretches between.
// Name invented: not in the binary
inline void saveListWidenBegin(std::uint32_t obj, std::uint32_t cls, std::uint32_t listName, SavePageLayout& l) {
    using ::kernel::ps2mem::ps2ptr;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *ps2ptr<float>(a); };
    // The names stay the old rows' until the re-read refills them (the card page has already switched).
    if (!savePageReading())
        saveCharacterListUpdate(cell::gamecore::mcWork);
    if (::kernel::platform::pcSaveUiEnabled()) {
        const std::uint32_t list = savePageLayer(obj, cls, listName);
        if (list != 0 && saveListColumnsBegin(list, l))
            return;
    }
    if (!saveCharacterList().show)
        return;
    const std::uint32_t list = savePageLayer(obj, cls, listName);
    if (list == 0)
        return;
    const float ox = F(list + 28), oy = F(list + 32) + savePageLayerYOff(list);
    float minX = 0.0f, maxX = 0.0f;
    const std::int32_t parts = static_cast<std::int32_t>((W(list + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask);
    for (std::int32_t i = 0; i < parts && l.wideN < SavePageLayout::kMaxFrame; ++i) {
        const std::uint32_t r = W(W(list + 4) + static_cast<std::uint32_t>(i) * 28u);
        if (W(r + 16) != 0 || std::abs(ox + F(r + 0x1C)) > kSavePageHalfW ||
            std::abs(oy + F(r + 0x20)) > kSavePageHalfH)
            continue;
        minX = l.wideN == 0 ? F(r + 0x1C) : std::min(minX, F(r + 0x1C));
        maxX = l.wideN == 0 ? F(r + 0x1C) : std::max(maxX, F(r + 0x1C));
        l.wideFrame[l.wideN++] = r;
    }
    if (l.wideN == 0 || minX == maxX) {
        l.wideN = 0;
        return;
    }
    // A labelled row's parts past the time column (a clear number, a Hard save's letter) widen the window by as much,
    // so its label keeps the room every label has; a mods mark widens it by its own width too.
    float end[saveCharacter::kSlots];
    saveListRowEnds(list, end);
    float wide = kSaveListCharacterW, mark = 0.0f;
    for (int f = 0; f < saveCharacter::kSlots; ++f) {
        if (saveListRowLabeled(f))
            wide = std::max(wide, kSaveListCharacterW + end[f] - (ox + kSaveListTimeRight));
        mark = std::max(
            mark, ::manager::menuui::textWidth(saveListRowMark(f), ::manager::textRoleLine(::manager::TextRole::Row)));
    }
    wide += mark;
    for (int k = 0; k < l.wideN; ++k) {
        const std::uint32_t r = l.wideFrame[k];
        l.wideFrameX[k] = F(r + 0x1C);
        l.wideFrameScaleX[k] = F(r + 0x24);
        if (l.wideFrameX[k] == maxX) {
            F(r + 0x1C) = maxX + wide;
        } else if (l.wideFrameX[k] != minX && F(r + 0x34) > 0.0f) {
            F(r + 0x1C) = l.wideFrameX[k] + wide * 0.5f;
            F(r + 0x24) = l.wideFrameScaleX[k] + wide / F(r + 0x34);
        }
    }
    l.wideList = list;
    l.wideX = ox;
    l.wideW = wide;
    F(list + 28) = ox - wide;
    saveListDrawn() = {list, ::kernel::platform::hostMenuMouse().seq, -wide, 0.0f};
}

// Name invented: not in the binary
inline SavePageLayout savePageLayoutBegin(std::uint32_t obj, std::uint32_t cls, std::uint32_t listName) {
    using ::kernel::ps2mem::ps2ptr;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) -> float& { return *ps2ptr<float>(a); };
    SavePageLayout l;
    saveListWidenBegin(obj, cls, listName, l);
    if (!::kernel::platform::pcSaveUiEnabled())
        return l;
    l.exempt = true;
    ++::manager::getSpriteBackend().autofitExempt;
    l.slot = savePageLayer(obj, cls, cell::gamecore::strSlotSelect);  // "SLOT_SELECT"
    l.list = savePageLayer(obj, cls, listName);
    l.hints = savePageLayer(obj, cls, cell::gamecore::strButtonManual);  // "BUTTON_MANUAL"
    float slotBox[4], listBox[4];
    float dy = 0.0f;
    if (l.slot != 0 && l.list != 0 && savePageLayerBox(l.slot, slotBox) && savePageLayerBox(l.list, listBox))
        dy = std::min(0.0f, slotBox[1] - listBox[1]);
    if (l.slot != 0) {
        l.slotFlags = W(l.slot + 8u);
        ps2ptr<::manager::SpriteMenuLayer>(l.slot)->state = l.slotFlags & ~::manager::kSpriteLayerStateMask;
    }
    if (l.list != 0) {
        // Part records: +0x10 flags, +0x20 y, +0x28 y scale, +0x38 texture height. Entries are the
        // selectable parts (flag 2) other than the cursor (flag 4); the frame is the flag-0 parts on display.
        const float ox = F(l.list + 28), oy = F(l.list + 32) + savePageLayerYOff(l.list);
        const std::int32_t parts = static_cast<std::int32_t>((W(l.list + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                             ::manager::kSpriteLayerPartCountMask);
        auto rec = [&](std::int32_t i) { return W(W(l.list + 4) + static_cast<std::uint32_t>(i) * 28u); };
        bool haveEntry = false;
        for (std::int32_t i = 0; i < parts; ++i) {
            const std::uint32_t r = rec(i), rf = W(r + 16);
            if ((rf & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor | ::manager::kMenuPartSelectable)) !=
                ::manager::kMenuPartSelectable)
                continue;
            const float y = F(r + 0x20);
            for (std::int32_t j = 0; j < parts; ++j) {
                const std::uint32_t r2 = rec(j);
                const float d = F(r2 + 0x20) - y;
                if ((W(r2 + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor |
                                   ::manager::kMenuPartSelectable)) == ::manager::kMenuPartSelectable &&
                    F(r2 + 0x1C) == F(r + 0x1C) && d > 0.5f && (l.row == 0.0f || d < l.row))
                    l.row = d;
            }
            l.firstEntry = haveEntry ? std::min(l.firstEntry, y) : y;
            haveEntry = true;
        }
        float top = 0.0f, bottom = 0.0f;
        bool haveFrame = false;
        for (std::int32_t i = 0; i < parts && l.row > 0.0f; ++i) {
            const std::uint32_t r = rec(i);
            if (W(r + 16) != 0 || std::abs(ox + F(r + 0x1C)) > kSavePageHalfW ||
                std::abs(oy + F(r + 0x20)) > kSavePageHalfH)
                continue;
            if (l.frameN == SavePageLayout::kMaxFrame) {
                l.row = 0.0f;
                break;
            }
            l.frame[l.frameN++] = r;
            top = haveFrame ? std::min(top, F(r + 0x20)) : F(r + 0x20);
            bottom = haveFrame ? std::max(bottom, F(r + 0x20)) : F(r + 0x20);
            haveFrame = true;
        }
        if (!haveFrame || top == bottom)
            l.row = 0.0f;
        if (l.row == 0.0f)
            l.frameN = 0;
        for (int k = 0; k < l.frameN; ++k) {
            const std::uint32_t r = l.frame[k];
            l.frameY[k] = F(r + 0x20);
            l.frameScaleY[k] = F(r + 0x28);
            if (l.frameY[k] == top) {
                F(r + 0x20) = l.frameY[k] - l.row * kSavePageBarRows;
            } else if (l.frameY[k] != bottom && F(r + 0x38) > 0.0f) {
                F(r + 0x20) = l.frameY[k] - l.row * kSavePageBarRows * 0.5f;
                F(r + 0x28) = l.frameScaleY[k] + l.row * kSavePageBarRows / F(r + 0x38);
            }
        }
        dy += l.row * kSavePageBarRows;
        l.listY = F(l.list + 32u);
        F(l.list + 32u) = l.listY + dy;
        saveListDrawn() = {l.list,
                           ::kernel::platform::hostMenuMouse().seq,
                           l.wideList == l.list ? -l.wideW : 0.0f,
                           dy,
                           0.0f,
                           l.columns,
                           l.colX0,
                           l.colX1};
    }
    if (l.hints != 0) {
        l.hintsY = F(l.hints + 32u);
        F(l.hints + 32u) = l.hintsY + dy;
    }
    return l;
}

// Name invented: not in the binary
inline void savePageLayoutEnd(const SavePageLayout& l) {
    using ::kernel::ps2mem::ps2ptr;
    if (l.wideList != 0)
        ps2ptr<::manager::SpriteMenuLayer>(l.wideList)->posX = l.wideX;
    for (int k = 0; k < l.wideN; ++k) {
        ps2ptr<::manager::SpriteMenuPartsDef>(l.wideFrame[k])->posX = l.wideFrameX[k];
        ps2ptr<::manager::SpriteMenuPartsDef>(l.wideFrame[k])->scaleX = l.wideFrameScaleX[k];
    }
    for (int k = 0; k < l.letterN; ++k)
        ps2ptr<::manager::SpriteMenuPartsDef>(l.letter[k])->posX = l.letterX[k];
    if (l.columns)
        ::manager::textmenu::fileListPlan() = {};
    if (l.exempt)
        --::manager::getSpriteBackend().autofitExempt;
    if (l.slot != 0)
        ps2ptr<::manager::SpriteMenuLayer>(l.slot)->state = l.slotFlags;
    if (l.list != 0)
        ps2ptr<::manager::SpriteMenuLayer>(l.list)->posY = l.listY;
    if (l.hints != 0)
        ps2ptr<::manager::SpriteMenuLayer>(l.hints)->posY = l.hintsY;
    for (int k = 0; k < l.frameN; ++k) {
        ps2ptr<::manager::SpriteMenuPartsDef>(l.frame[k])->posY = l.frameY[k];
        ps2ptr<::manager::SpriteMenuPartsDef>(l.frame[k])->scaleY = l.frameScaleY[k];
    }
}

// Draws the page bar in the grown window's top row, between savePageLayoutBegin and End, while the
// file list shows: the list's own cursor mirrored on the left, "N/TOTAL", the cursor on the right,
// fading with the list. The label is plain font text.
// Name invented: not in the binary
inline void savePageBarDraw(const SavePageLayout& l) {
    using ::kernel::ps2mem::ps2ptr;
    auto W = [](std::uint32_t a) { return *ps2ptr<std::uint32_t>(a); };
    auto F = [](std::uint32_t a) { return *ps2ptr<float>(a); };
    if (l.list == 0 || l.row == 0.0f || (W(l.list + 8) & ::manager::kSpriteLayerStateMask) == 0)
        return;
    const float alpha = F(l.list + 12);
    float box[4];
    if (alpha <= 0.0f || !savePageLayerBox(l.list, box))
        return;
    std::uint32_t cursor = 0;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>((W(l.list + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                           ::manager::kSpriteLayerPartCountMask) &&
                             cursor == 0;
         ++i) {
        const std::uint32_t entry = W(l.list + 4) + static_cast<std::uint32_t>(i) * 28u;
        if ((W(W(entry) + 16) & (::manager::kMenuPartHidden | ::manager::kMenuPartCursor)) ==
            ::manager::kMenuPartCursor)
            cursor = entry;
    }
    if (cursor == 0)
        return;
    const std::string lang = ::manager::textLanguage(::manager::textmenu::gameLanguage());
    const std::string label = savePageLabel(lang);
    const float barLine = savePageBarLine();
    const float labelW = ::manager::textStringWidth(label, lang, barLine, true);
    if (labelW <= 0.0f)
        return;

    ::manager::Sprite* const spr = static_cast<::manager::Sprite*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(::kernel::rootPtn), ::manager::SPRITE_OBJECT_SIZE, 16));
    const auto sp = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spr)));
    ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(cursor));
    const float arrowW = std::abs(spr->texWidth * spr->scaleX);
    const float textW = labelW + 2.0f, textH = barLine * 1.5f;
    const std::uint32_t dl =
        (W(l.list + 8) >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask;
    const float ox = F(l.list + 28), oy = F(l.list + 32) + savePageLayerYOff(l.list);
    const float cx = (box[0] + box[2]) * 0.5f, cy = oy + l.firstEntry - l.row * kSavePageBarAbove;
    SavePageArrows& arrows = savePageArrows();
    arrows.list = l.list;
    arrows.seq = ::kernel::platform::hostMenuMouse().seq;
    arrows.y = cy;
    arrows.halfW = arrowW * 0.5f + 4.0f;
    arrows.halfH = textH * 0.5f;
    // The cursor drawn as spriteMenuDrawLayer draws a part, centred (corner selector 4).
    for (int side = 0; side < 2; ++side) {
        ::manager::SpriteMenuSetSpriteObjectParam(sp, static_cast<std::int32_t>(cursor));
        const float x = side == 0 ? cx - textW * 0.5f - kSavePageBarSpace - arrowW * 0.5f
                                  : cx + textW * 0.5f + kSavePageBarSpace + arrowW * 0.5f;
        arrows.x[side] = x;
        spr->posX = x - ox;
        spr->posY = cy - oy;
        if (side == 0)
            spr->scaleX = -spr->scaleX;
        ::manager::spriteDrawSprite(spr, ox, oy, alpha, W(l.list + 36), F(l.list + 40), F(l.list + 44), F(l.list + 48),
                                    dl, 4);
    }
    ::kernel::iosFree(spr);

    float vx, vy, vw, vh, winW, winH;
    if (!::kernel::GsPath1Backend::displayRect(vx, vy, vw, vh, winW, winH))
        return;
    const ::kernel::GsVramBackend& gsv = ::kernel::getGsVramBackend();
    const float fbW = static_cast<float>(((gsv.displayScissor >> 16) & 0x7FF) + 1);
    const float fbH = static_cast<float>(((gsv.displayScissor >> 48) & 0x7FF) + 1);
    const float sx = vw / fbW, sy = vh / fbH;
    if (sx <= 0.0f || sy <= 0.0f)
        return;
    // Raster texels are square host pixels: the box is textH display lines tall.
    const bgfx::TextureHandle tex =
        ::manager::textTextureString(label, lang, static_cast<int>(textW * sx / sy + 0.5f),
                                     static_cast<int>(textH + 0.5f), sy, barLine, 0xFFFFFFu, false, true, 0.6f, 0);
    if (!bgfx::isValid(tex))
        return;
    ::manager::Sprite text{};
    text.red = text.green = text.blue = text.alpha = 0x80;
    text.fade = std::min(alpha, 1.0f);
    text.s1 = 1.0f;
    text.t1 = 1.0f;
    text.scaleX = text.scaleY = 1.0f;
    text.renderWord = (1ULL << 40) | (1ULL << 46) | (1ULL << 48);  // alpha blend, ST
    const float x0 = cx - textW * 0.5f, x1 = cx + textW * 0.5f;
    const float y0 = cy - textH * 0.5f, y1 = cy + textH * 0.5f;
    const float quad[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    ::kernel::iosDlPushLayer(static_cast<std::int32_t>(dl) + 25);
    ::manager::getSpriteBackend().draw(text, tex, quad);
    ::kernel::iosDlPopLayer();
}

}  // namespace gamecore
