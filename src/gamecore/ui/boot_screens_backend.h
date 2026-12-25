#pragma once
#include "../../manager/manager_cells_scalar.h"
// Boot screens (PC upgrade, setting options_ui).
// The first-start screen runs in chooseLangScript's place of the
// PAL language menu's loop: the common segment (0) is loaded under the boot's language code, the Options
// menu's own object (SPRITE_OPTION) is started and shows OPTION_BG with this screen in its menu's place
// (the language list, then Control Style in the chosen language), and the segment is unloaded again so
// commonDataLoad loads it under the chosen language. The publisher screen draws the retail wording as font
// text on black, faded with the SCEI_LOGO layer the original state machine still drives. skip_intro_logo
// leaves the publisher screen out.
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/pad/control_style_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "crash_report_backend.h"
#include "options_ui_backend.h"
#include "options_ui_strings.h"

namespace manager {
inline void check_free_camera_region(int32_t* regionPtr);  // camera/camera_region.h
}

namespace gamecore {

extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);
inline void scrRun();
inline void _SCRStartSpriteMenuAnim(std::uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);
extern void sheetMgrLoadSegmentIndex(int, int, int*);    // link/bridges/gamecore_forwarders.h
extern void sheetMgrUnloadSegmentIndex(int, int, int*);  // same
extern std::uint32_t* g_stageDataBase;

namespace bootScreens {

namespace mui = ::manager::menuui;
namespace kb = ::kernel::bindings;
using ::kernel::ps2mem::ps2ptr;

constexpr std::uint32_t kSelLang =
    cell::gamecore::selectLanguage;  // chooseLangScript's chosen code, setSelectLanguageCode's source
constexpr std::uint32_t kInk = 0xFFFFFFu, kDimInk = 0xA0A0A0u;
constexpr float kDim = 0.6f;

// The string for key in language l (kLangCodes' order), English when that cell is empty.
inline std::string str(const char* key, int l) {
    for (const optionsUi::StringRow& r : optionsUi::kStringRows)
        if (std::strcmp(r.key, key) == 0) {
            const char* t = r.text[l];
            return optionsUi::plainTokens((t && *t) ? t : r.text[0]);
        }
    return key;
}

inline const char* langCode(int l) {
    return optionsUi::kLangCodes[l];
}

// The list's first cursor: text_language "ja", or system_language "ja" (or PS2 number 0), is 日本語 (a first
// confirm keeps the Japanese text: any other choice clears text_language), else the original menu's
// systemConfLang mapping (EN FR DE IT ES order).
inline int systemLanguageCursor() {
    const char* t = ::kernel::platform::setting("AOM_TEXT_LANGUAGE");
    if (t && SDL_strcasecmp(t, "ja") == 0)
        return 5;
    const char* v = ::kernel::platform::setting("AOM_SYSTEM_LANGUAGE");
    if (v && (std::strcmp(v, "ja") == 0 || std::strcmp(v, "0") == 0))
        return 5;
    switch (::kernel::platform::systemConfLang()) {
    case ::kSysLangFrench:
        return 1;
    case ::kSysLangGerman:
        return 2;
    case ::kSysLangItalian:
        return 3;
    case ::kSysLangSpanish:
        return 4;
    default:
        return 0;
    }
}

// The card's saved language is already chosen: the borrowed screen shows the report step alone.
inline bool& reportOnly() {
    static bool on = false;
    return on;
}

// selectLanguage's code as an index of kLangCodes.
inline int chosenLanguage() {
    const char* t = ::kernel::platform::setting("AOM_TEXT_LANGUAGE");
    for (int i = 0; i < 6; ++i)
        if (t && SDL_strcasecmp(t, optionsUi::kLangCodes[i]) == 0)
            return i;
    static constexpr int kIndex[6] = {0, 0, 1, 4, 2, 3};
    const std::int32_t code = *ps2ptr<std::int32_t>(kSelLang);
    return code >= 1 && code <= 5 ? kIndex[code] : 0;
}

class FirstStart {
public:
    // obj / cls: the SPRITE_OPTION menu object whose OPTION_BG is up.
    void open(std::uintptr_t obj, std::uintptr_t cls) {
        const std::uint32_t top = layer(obj, cls, "OPTION_TOP");
        bg_ = layer(obj, cls, "OPTION_BG");
        dl_ = top ? (ps2ptr<::manager::SpriteMenuLayer>(top)->state >> ::manager::kSpriteLayerPriorityShift) &
                        ::manager::kSpriteLayerPriorityMask
                  : 4u;
        cursor_ = part(top, "OPTIONS_MENU_CURSOR");
        lang_ = systemLanguageCursor();
        style_ = kb::kStyleOriginal;
        step_ = 0;
        window_ = mui::windowParts(static_cast<std::uint32_t>(cls));
        if (reportOnly())
            openReport();
        in_.poll(true);
        ::kernel::platform::hostMenuOwnsMouse() = true;
    }

    // One frame of input and drawing; true once a language and a control style are chosen.
    bool frame() {
        const bool done = update(withPadHistory(in_.poll()));
        draw();
        ::kernel::debug::markFirstScreenReached();
        return done;
    }

    // While OPTION_BG fades out: drawn, no input.
    void fading() { draw(); }

    void close() { ::kernel::platform::hostMenuOwnsMouse() = false; }

    std::uint32_t bgLayer() const { return bg_; }

private:
    static constexpr float kTitleY = -150.0f, kListY0 = -100.0f, kListPitch = 30.0f;
    static float listLine() { return ::manager::textRoleLine(::manager::TextRole::Row); }
    static constexpr float kColX[2] = {-230.0f, 25.0f};
    static constexpr float kColW = 205.0f, kNameY = -55.0f, kDescY = -44.0f, kDescH = 64.0f;
    static constexpr float kNoteY = 152.0f;

    static float listY(int i) { return kListY0 + kListPitch * static_cast<float>(i); }

    static float descLine() { return ::manager::textRoleLine(::manager::TextRole::Small); }

    // The two style columns: each as wide as its name and its description's lines, the pair centred kPairGap apart.
    struct StyleCols {
        float x[2] = {kColX[0], kColX[1]}, w[2] = {kColW, kColW};
        std::vector<std::string> lines[2];
    };
    static constexpr float kPairGap = 40.0f;
    StyleCols styleCols() const {
        static const char* const kChoice[2] = {"choice_original", "choice_modern"};
        static const char* const kLine[2] = {"line_control_style_original", "line_control_style_modern"};
        StyleCols s;
        const std::string lang = langCode(lang_);
        for (int i = 0; i < 2; ++i) {
            s.lines[i] = mui::wrapBalanced(str(kLine[i], lang_), kColW, descLine(), lang);
            s.w[i] = std::max(0.0f, mui::textWidth(str(kChoice[i], lang_), listLine(), lang));
            for (const std::string& l : s.lines[i])
                s.w[i] = std::max(s.w[i], mui::textWidth(l, descLine(), lang));
        }
        s.x[0] = -(s.w[0] + kPairGap + s.w[1]) * 0.5f;
        s.x[1] = s.x[0] + s.w[0] + kPairGap;
        return s;
    }

    static std::uint32_t layer(std::uintptr_t obj, std::uintptr_t cls, const char* name) {
        const std::uintptr_t n = SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(name));
        if (static_cast<std::int32_t>(n) < 0)
            return 0;
        return *ps2ptr<std::uint32_t>(cls) + static_cast<std::uint32_t>(n) * 0x44u;
    }
    static std::uint32_t part(std::uint32_t lay, const char* name) {
        if (lay == 0)
            return 0;
        const std::uint32_t h = ::kernel::MakeStrHashValue(name);
        const std::int32_t n = static_cast<std::int32_t>(
            (ps2ptr<::manager::SpriteMenuLayer>(lay)->state >> ::manager::kSpriteLayerPartCountShift) &
            ::manager::kSpriteLayerPartCountMask);
        for (std::int32_t j = 0; j < n; ++j) {
            const std::uint32_t e =
                ps2ptr<::manager::SpriteMenuLayer>(lay)->parts.addr + static_cast<std::uint32_t>(j) * 28u;
            if (ps2ptr<::manager::SpriteMenuPartsDef>(*ps2ptr<std::uint32_t>(e))->hash == h)
                return e;
        }
        return 0;
    }

    // Buttons as the game's own menus take them, from port 0's pad history (+8 pressed this frame, +0x10
    // auto-repeat): the pad, the keyboard's fixed menu keys and bindings all arrive there. The host
    // reader gives the mouse only.
    static mui::MenuInput withPadHistory(mui::MenuInput in) {
        const ::manager::PadManagerChannel* const h = ::manager::padManagerData();
        const std::uint32_t pressed = h->state.pressed;
        const std::uint32_t repeat = pressed | h->state.repeat;
        auto bit = [](std::uint32_t b) { return 1u << b; };
        in.up = (repeat & bit(kb::PadBit::UP)) != 0;
        in.down = (repeat & bit(kb::PadBit::DOWN)) != 0;
        in.left = (repeat & bit(kb::PadBit::LEFT)) != 0;
        in.right = (repeat & bit(kb::PadBit::RIGHT)) != 0;
        in.confirm = (pressed & bit(kb::PadBit::CROSS)) != 0;
        in.back = (pressed & bit(::kernel::platform::backIsCircle() ? kb::PadBit::CIRCLE : kb::PadBit::TRIANGLE)) != 0;
        in.restore = in.start = in.tabPrev = in.tabNext = false;
        return in;
    }

    void move(int& cur, int n, int d) {
        cur = (cur + d + n) % n;
        mui::playSound("SeList_cursor");
    }

    float nameWidth(int i) const {
        static const char* const kNames[6] = {"choice_lang_english", "choice_lang_french",  "choice_lang_german",
                                              "choice_lang_italian", "choice_lang_spanish", "choice_lang_japanese"};
        return std::max(0.0f, mui::textWidth(str(kNames[i], i), listLine(), langCode(i)));
    }

    // The report step, when the last run's report is due.
    bool openReport() {
        const ::kernel::debug::CrashReport* const r = crashUi::due();
        if (r == nullptr)
            return false;
        optionsUi::curLang() = lang_ = chosenLanguage();
        report_.open(*r);
        step_ = 2;
        return true;
    }

    bool update(const mui::MenuInput& in) {
        if (step_ == 2)
            return report_.update(in);
        if (step_ == 0) {
            if (in.up)
                move(lang_, 6, -1);
            if (in.down)
                move(lang_, 6, 1);
            bool pick = in.confirm;
            if (in.mouseValid)
                for (int i = 0; i < 6; ++i)
                    if (std::abs(in.mouseX) < nameWidth(i) * 0.5f + 20.0f &&
                        std::abs(in.mouseY - listY(i)) < kListPitch * 0.5f) {
                        if (in.mouseMoved && lang_ != i)
                            move(lang_, 6, i - lang_);
                        pick = pick || (in.mousePressed && lang_ == i);
                    }
            if (pick) {
                mui::playSound("SeList_decide");
                step_ = 1;
                style_ = kb::kStyleOriginal;
            }
            return false;
        }
        if (in.left || in.right)
            move(style_, 2, 1);
        bool pick = in.confirm;
        const StyleCols cols = styleCols();
        if (in.mouseValid)
            for (int i = 0; i < 2; ++i)
                if (in.mouseX > cols.x[i] - 20.0f && in.mouseX < cols.x[i] + cols.w[i] && in.mouseY > kNameY - 14.0f &&
                    in.mouseY < kDescY + kDescH) {
                    if (in.mouseMoved && style_ != i)
                        move(style_, 2, 1);
                    pick = pick || (in.mousePressed && style_ == i);
                }
        if (in.back) {
            mui::playSound("SeList_cancel");
            step_ = 0;
        } else if (pick) {
            mui::playSound("SeList_decide");
            finish();
            return !openReport();
        }
        return false;
    }

    // The original menu's choice (its callback's code table: EN 1, FR 2, DE 4, IT 5, ES 3); 日本語 boots
    // English with Japanese font text.
    void finish() {
        static constexpr std::int32_t kCode[6] = {1, 2, 4, 5, 3, 1};
        *ps2ptr<std::int32_t>(kSelLang) = kCode[lang_];
        ::kernel::platform::SettingsBackend& s = ::kernel::platform::SettingsBackend::get();
        if (lang_ == 5) {
            s.save("text_language", "ja");
        } else {
            s.save("text_language", "");
            s.save("system_language", langCode(lang_));
        }
        const bool styled = kb::setControlStyle(style_);
        SDL_Log("[boot-screens] first start: language %s (code %d), control style %s%s", langCode(lang_), kCode[lang_],
                kb::styleName(style_), styled ? "" : " NOT APPLIED (no default layout loaded)");
    }

    void draw() {
        mui::DrawCtx c;
        c.dl = dl_;
        c.alpha = bg_ ? std::clamp(ps2ptr<::manager::SpriteMenuLayer>(bg_)->fade, 0.0f, 1.0f) : 1.0f;
        if (c.alpha <= 0.0f)
            return;
        ::gamecore::optionsUi::drawLayerSides(bg_, c);
        if (step_ == 2) {
            c.window = window_;
            c.cursor = [this, c](float x, float y, float a, bool, float scale) {
                mui::drawPart(cursor_, x, y, a, c, scale, scale);
            };
            optionsUi::curLang() = lang_;
            report_.draw(c);
            return;
        }
        const std::string lang = langCode(lang_);
        std::vector<mui::LegendItem> legend;
        if (step_ == 0) {
            static const char* const kNames[6] = {"choice_lang_english", "choice_lang_french",  "choice_lang_german",
                                                  "choice_lang_italian", "choice_lang_spanish", "choice_lang_japanese"};
            mui::drawText(str("title_language", lang_), 0.0f, kTitleY,
                          ::manager::textRoleLine(::manager::TextRole::Display), kInk, mui::Align::Centre, 1.0f, c,
                          lang);
            for (int i = 0; i < 6; ++i) {
                const bool sel = i == lang_;
                mui::drawText(str(kNames[i], i), 0.0f, listY(i), listLine(), sel ? kInk : kDimInk, mui::Align::Centre,
                              sel ? 1.0f : kDim, c, langCode(i));
                if (sel)
                    mui::drawPart(cursor_, -nameWidth(i) * 0.5f - 9.0f, listY(i), 1.0f, c);
            }
            legend = {{mui::LegendAction::Confirm, str("legend_confirm", lang_), {}}};
        } else {
            mui::drawText(str("title_control_style", lang_), 0.0f, kTitleY,
                          ::manager::textRoleLine(::manager::TextRole::Display), kInk, mui::Align::Centre, 1.0f, c,
                          lang);
            static const char* const kChoice[2] = {"choice_original", "choice_modern"};
            static const char* const kLine[2] = {"line_control_style_original", "line_control_style_modern"};
            const StyleCols cols = styleCols();
            for (int i = 0; i < 2; ++i) {
                const bool sel = i == style_;
                const float a = sel ? 1.0f : kDim;
                const std::uint32_t ink = sel ? kInk : kDimInk;
                const float x = cols.x[i];
                mui::drawText(str(kChoice[i], lang_), x, kNameY, listLine(), ink, mui::Align::Left, a, c, lang);
                if (sel)
                    mui::drawPart(cursor_, x - 9.0f, kNameY, 1.0f, c);
                if (cols.lines[i].empty()) {
                    mui::drawTextBlock(str(kLine[i], lang_), x, kDescY, kColW, kDescH, descLine(), ink, a, c, lang);
                    continue;
                }
                // As drawTextBlock places them: the block of lines centred in the description's box.
                const float n = static_cast<float>(cols.lines[i].size());
                float y = kDescY + (kDescH - n * descLine()) * 0.5f + descLine() * 0.5f;
                for (const std::string& l : cols.lines[i]) {
                    mui::drawText(l, x, y, descLine(), ink, mui::Align::Left, a, c, lang);
                    y += descLine();
                }
            }
            legend = {{mui::LegendAction::Confirm, str("legend_confirm", lang_), {}},
                      {mui::LegendAction::Back, str("legend_back", lang_), {}}};
        }
        mui::drawText(str("boot_change_later", lang_), 0.0f, kNoteY,
                      ::manager::textRoleLine(::manager::TextRole::Small), kDimInk, mui::Align::Centre, 1.0f, c, lang);
        mui::drawLegend(legend, mui::kLegendY, kDimInk, c, lang);
    }

    mui::MenuInputReader in_;
    std::uint32_t bg_ = 0, cursor_ = 0, dl_ = 4;
    int lang_ = 0, style_ = 0, step_ = 0;  // step: language, control style, the last run's report
    mui::WindowParts window_;
    crashUi::ReportScreen report_;
};

inline FirstStart& firstStart() {
    static FirstStart s;
    return s;
}
inline bool& firstStartActive() {
    static bool on = false;
    return on;
}

// sheetMgrLoadSegmentIndex / sheetMgrUnloadSegmentIndex on the common segment, waited for as
// languageMenuLoad waits, the calling menu object (self, cls) drawn meanwhile.
inline void commonSegment(bool load, std::uint32_t self, std::uintptr_t cls) {
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    int* const status = reinterpret_cast<int*>(s_status);
    const int base = static_cast<int>(reinterpret_cast<std::uintptr_t>(g_stageDataBase));
    if (load)
        sheetMgrLoadSegmentIndex(base, 0, status);
    else
        sheetMgrUnloadSegmentIndex(base, 0, status);
    while (static_cast<std::uint32_t>(*status - 0xDEAF) >= 2u) {
        aomcc_spriteMenu_execPost(ps2ptr<::manager::SpriteMenuClass>(cls)->postFunc, self, 0, 0, 0,
                                  gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(ps2ptr<::manager::SpriteMenuClass>(cls)->drawFunc, self);
        scrRun();
    }
}

// The common segment's collision_attribute_table_def seg-init (init_col_attr_table_segment) has no
// delete word, since the game never unloads that segment: its camera regions keep rows of the pages
// commonSegment(false) frees, and its once-only guard (the table cell) would keep them through
// commonDataLoad's reload. Each region's layout object, the region and the table are released and both
// cells cleared, so the reload builds them again.
inline void releaseColAttrRegions() {
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t& count = colAttrCamRegionCount();
    std::int32_t& table = reinterpret_cast<std::int32_t&>(colAttrCamRegionTable());
    if (table == 0)
        return;
    for (std::int32_t i = 0; i < count; ++i) {
        std::int32_t* const cell = ps2ptr<std::int32_t>(static_cast<std::uint32_t>(table + i * 4));
        if (*cell != 0)
            ::kernel::isysRequestDeleteObj(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(*cell + 0x10)));
        ::manager::check_free_camera_region(cell);
    }
    ::kernel::iosFree(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(table)));
    table = 0;
    count = 0;
}

}  // namespace bootScreens

// optionMenuScript's step while the first-start screen owns the SPRITE_OPTION object (optionsUiStep
// hands it over): work[3] 1 shows OPTION_BG, 2 runs the screen, 3 waits for OPTION_BG's fade-out; 1 ends
// the script.
// Name invented: not in the binary
inline bool bootFirstStartActive() {
    return bootScreens::firstStartActive();
}
// Name invented: not in the binary
inline uint32_t bootFirstStartStep(std::uintptr_t obj, std::uintptr_t cls, std::uint32_t* work) {
    using ::kernel::ps2mem::ps2ptr;
    bootScreens::FirstStart& s = bootScreens::firstStart();
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto layerOf = [&](const char* name) { return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(name)); };
    static Uint32 s_leaveAt = 0;
    switch (work[3]) {
    case 1:
        ::manager::SpriteMenuSetLayerPriorityAllLayer(static_cast<int32_t>(obj), 4);
        ::manager::SpriteMenuSetLayerPriority(o, static_cast<int>(layerOf("OPTION_BG")), 3u);
        SpriteMenuSetDispFlag(obj, layerOf("OPTION_BG"), 1);
        s.open(obj, cls);
        work[3] = 2;
        return 0;
    case 2:
        if (s.frame()) {
            SpriteMenuSetDispFlag(obj, layerOf("OPTION_BG"), 0);
            work[3] = 3;
            s_leaveAt = SDL_GetTicks();
        }
        return 0;
    case 3: {
        s.fading();
        const std::uint32_t bg = s.bgLayer();
        const bool faded =
            bg == 0 || (ps2ptr<::manager::SpriteMenuLayer>(bg)->state & ::manager::kSpriteLayerStateMask) == 0;
        if (!faded && SDL_GetTicks() - s_leaveAt < 2000u)
            return 0;
        s.close();
        work[3] = 0;
        return 1;
    }
    default:
        return 0;
    }
}

// The first-start screen, from the CHOOSE_LANGUAGE menu object (self, its class cls) with every layer
// hidden; returns once a language and a control style are chosen and the screen has faded out, the
// language's code stored where the original menu's callback stores it.
// Name invented: not in the binary
inline void bootFirstStartScreen(std::uint32_t self, std::uintptr_t cls) {
    using ::kernel::ps2mem::ps2ptr;
    namespace bs = bootScreens;
    bs::commonSegment(true, self, cls);
    const std::uint32_t def =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_OPTION"));
    static const std::uintptr_t s_done = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::int32_t* const done = reinterpret_cast<std::int32_t*>(s_done);
    *done = 0;
    bs::firstStartActive() = true;
    _SCRStartSpriteMenuAnim(def, 0, nullptr, done, nullptr, nullptr);
    while (*done == 0) {
        aomcc_spriteMenu_execPost(ps2ptr<::manager::SpriteMenuClass>(cls)->postFunc, self, 0, 0, 0,
                                  gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(ps2ptr<::manager::SpriteMenuClass>(cls)->drawFunc, self);
        scrRun();
    }
    bs::firstStartActive() = false;
    bs::commonSegment(false, self, cls);
    bs::releaseColAttrRegions();
}

// bootChooseLangScript: whether a report is due, so the language menu's object is wanted although the card may hold a
// language. With none due this start has reached its first screen.
// Name invented: not in the binary
inline bool crashReportBorrowsLanguageMenu(bool languageSaved) {
    const bool due = optionsUiEnabled() && crashReportDue();
    bootScreens::reportOnly() = due && languageSaved;
    if (!due)
        ::kernel::debug::markFirstScreenReached();
    return due;
}

// skip_intro_logo (with options_ui): the boot sequence leaves the publisher screen out.
// Name invented: not in the binary
inline bool bootSkipIntroLogo() {
    const char* v = ::kernel::platform::setting("AOM_SKIP_INTRO_LOGO");
    return optionsUiEnabled() && v && std::strcmp(v, "1") == 0;
}

// The publisher screen's text on black at the SCEI_LOGO layer's fade (slot: the layer's 0x44-byte record),
// drawn on the layer's display list in the preview's sans.
// Name invented: not in the binary
inline void bootDrawPublisherScreen(std::uint32_t slot) {
    namespace bs = bootScreens;
    namespace mui = ::manager::menuui;
    using ::kernel::ps2mem::ps2ptr;
    const float fade = slot ? std::clamp(ps2ptr<::manager::SpriteMenuLayer>(slot)->fade, 0.0f, 1.0f) : 1.0f;
    mui::DrawCtx c;
    c.dl = slot ? (ps2ptr<::manager::SpriteMenuLayer>(slot)->state >> ::manager::kSpriteLayerPriorityShift) &
                      ::manager::kSpriteLayerPriorityMask
                : 4u;
    c.alpha = fade;
    mui::drawFill(-1024.0f, -1024.0f, 1024.0f, 1024.0f, 0x000000u, 1.0f, mui::DrawCtx{c.dl, 1.0f, {}});
    const int l = optionsUi::menuLangIndex();
    const std::string lang = ::manager::textmenu::kShared;
    mui::drawText(bs::str("logo_publisher", l), 0.0f, -10.5f, 25.0f, 0xFFFFFFu, mui::Align::Centre, 1.0f, c, lang);
    // The preview draws both lines in one size; the retail picture's "PRESENTS" is 0.78 of the company line.
    mui::drawText(bs::str("logo_presents", l), 0.0f, 15.5f, 25.0f * 0.78f, 0xFFFFFFu, mui::Align::Centre, 1.0f, c,
                  lang);
}

}  // namespace gamecore
