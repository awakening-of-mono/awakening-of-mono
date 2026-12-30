#pragma once
// The tabbed Options menu (PC upgrade, setting options_ui).
// optionMenuScript runs it in place of its state machine: the menu object, OPTION_BG and its fades, the
// loop and the hand-back stay the script's own; OPTION_TOP is never shown, and its parts (the cursor,
// the camera-speed slider, the brightness notches) are drawn where this menu puts them. The original
// entries edit the option menu's work (0x4023BB08) and apply through its setter table at once, and
// leaving writes them all with optionWorkWriteToSetters as the original does, so the option block a
// memory card saves is what the original menu would leave. PC entries go through their backends'
// setters and aom_settings.ini. Strings: options_ui_strings.h (tools/generate_options_strings.py).
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../kernel/pad/control_style_backend.h"
#include "../../kernel/platform/coop_options_backend.h"
#include "../../kernel/platform/frame_rate_backend.h"
#include "../../kernel/platform/host_menu_mouse_backend.h"
#include "../../kernel/platform/renderer_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/platform/window_backend.h"
#include "../../kernel/render/gs_vram_backend.h"
#include "../../manager/input/menu_back_button_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/tex/texture_enhance_backend.h"
#include "../stage/terrain_settings_backend.h"
#include "menu_fade_backend.h"
#include "options_ui_strings.h"
#include "subtitle_font_ui_backend.h"
#include "texture_pack_ui_backend.h"
#include "touch_layout_editor_backend.h"

namespace gamecore {

inline void modsPageOpen(void (*closed)(), bool askRestart);  // ui/mods_page_backend.h
inline bool modsPageIsOpen();                                 // same
inline void modsPageInput();                                  // same
inline void modsPageDraw(const ::manager::menuui::DrawCtx& base, const ::manager::menuui::WindowParts& win,
                         std::uint32_t ink);  // same

inline bool problemReportOn();                                           // ui/crash_report_backend.h
inline void problemReportOpen();                                         // same
inline void problemReportClose();                                        // same
inline bool problemReportIsOpen();                                       // same
inline void problemReportInput(const ::manager::menuui::MenuInput& in);  // same
inline void problemReportDraw(const ::manager::menuui::DrawCtx& c);      // same

inline bool updatesOn();                                                 // ui/update_ui_backend.h
inline void updateOptionsOpen();                                         // same
inline void updateOptionsClose();                                        // same
inline bool updateOptionsIsOpen();                                       // same
inline void updateOptionsInput(const ::manager::menuui::MenuInput& in);  // same
inline void updateOptionsDraw(const ::manager::menuui::DrawCtx& c);      // same

namespace optionsUi {

namespace mui = ::manager::menuui;
namespace kb = ::kernel::bindings;
using ::kernel::ps2mem::ps2ptr;

constexpr std::uint32_t kMenuWork =
    cell::gamecore::optionMenuWork;  // the menu's copy of the options (optionWorkReadFromGetters)
constexpr std::uint32_t kSetters = cell::gamecore::optionSetterTable;  // its setter table

// The option block as optionFlagInit first left it: optionMenuParamSetDefault's values, the original
// entries' defaults.
inline std::array<std::int32_t, 34>& bootDefaults() {
    static std::array<std::int32_t, 34> d{};
    return d;
}
inline bool& haveBootDefaults() {
    static bool b = false;
    return b;
}

inline std::int32_t& cell(int off) {
    return *ps2ptr<std::int32_t>(kMenuWork + static_cast<std::uint32_t>(off));
}
inline void applyCell(int setter, int off) {
    aomcc_optionSetter_exec(*ps2ptr<std::uint32_t>(kSetters + static_cast<std::uint32_t>(setter) * 4u), cell(off));
}

inline void save(const char* key, const std::string& v) {
    ::kernel::platform::SettingsBackend::get().save(key, v);
}

// ---- strings ----

inline const char* const kLangCodes[6] = {"en", "fr", "de", "it", "es", "ja"};

// system_language as the menu found it: Japanese has no PAL data, so choosing it puts back this value
// rather than keep the PAL language the arrows stepped through on the way.
inline std::string& systemLanguageAtOpen() {
    static std::string v;
    return v;
}

// The string language, taken once a frame (Menu::frame): kStringRows' column.
inline int& curLang() {
    static int l = 0;
    return l;
}
inline int menuLangIndex() {
    const std::string l = mui::menuTextLanguage();
    for (int i = 0; i < 6; ++i)
        if (l == kLangCodes[i])
            return i;
    return 0;
}

// A {NAME} the button-picture source draws (textmenu::kIconCells and the stick pictures); any other
// {NAME} is written out as its name, since one unknown token leaves the whole string undrawn.
inline bool drawableToken(const std::string& t) {
    static const char* const kTokens[] = {"CROSS",     "TRIANGLE",   "CIRCLE", "SQUARE", "L1",       "R1",
                                          "DPAD_LEFT", "DPAD_RIGHT", "START",  "ANALOG", "ANALOG_L", "ANALOG_R"};
    for (const char* k : kTokens)
        if (t == k)
            return true;
    return false;
}
inline std::string plainTokens(std::string s) {
    for (std::size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        const std::size_t j = s.find('}', i);
        if (j == std::string::npos)
            break;
        const std::string name = s.substr(i + 1, j - i - 1);
        const bool upper = !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
            return std::isupper(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) ||
                   c == '_';
        });
        if (upper && !drawableToken(name))
            s.replace(i, j - i + 1, name);
    }
    return s;
}

// The string for key in the menu's language (English when that cell is empty); the key itself when the
// table has no such row.
inline std::string tr(const char* key) {
    for (const StringRow& r : kStringRows)
        if (std::strcmp(r.key, key) == 0) {
            const char* t = r.text[curLang()];
            return plainTokens((t && *t) ? t : r.text[0]);
        }
    return key;
}
inline std::string fill(std::string s, const char* name, const std::string& value) {
    const std::string tok = std::string("{") + name + "}";
    for (std::size_t i = s.find(tok); i != std::string::npos; i = s.find(tok, i + value.size()))
        s.replace(i, tok.size(), value);
    return s;
}
inline bool isToken(const std::string& l) {
    return l.size() > 2 && l.front() == '{' && l.back() == '}';
}

// ---- entries ----

enum class Kind { Choice, Arrows, Bar, Notches, Sub };

constexpr int kRowsPerPage = 6;  // a column's entries on one page; Entry::row counts on across pages

// One entry; every text field is a string key. Choice / Arrows: value = the choice's index, labels a
// key or a "{TOKEN}" picture each. Bar: an index into values, or lo..hi by step when values is empty;
// a step with a non-empty label shows that key instead of its value.
// Notches: 0..16 as the original sliders.
struct Entry {
    const char* name = "";
    Kind kind = Kind::Choice;
    int tab = 0, col = 0, row = 0;
    std::vector<std::string> labels;
    std::vector<std::string> values;  // ini values, one per choice or bar step
    int lo = 0, hi = 1, step = 1;
    int def = 0;
    const char* key = nullptr;
    const char* fmt = nullptr;                      // a bar's number format ("fmt_percent", "fmt_times")
    int cellOff = -1, setter = -1, bootIndex = -1;  // an original entry: menu work cell, setter, option index
    int (*getFn)() = nullptr;
    void (*setFn)(int) = nullptr;
    void (*resetFn)() = nullptr;
    int (*defFn)() = nullptr;
    bool (*enabledFn)() = nullptr;
    bool (*choiceEnabled)(int) = nullptr;
    const char* dimLine = nullptr;  // the info panel's line while enabledFn is false (else info_needs_hd_text)
    bool original = false, graphics = false;
    const char* perf = nullptr;  // "info_perf_low" / "_medium" / "_high"
    bool (*restartFn)() = nullptr;
    const char* desc = "";
    std::vector<std::string> choiceDesc;  // per choice
    const char* barLine = nullptr;        // a bar's line under the description
    std::string (*fact)(int) = nullptr;   // a live fact for the info panel
    const char* sample = nullptr;         // the info panel draws this line at the entry's size
    float sampleH = 0.0f;                 // ... at value% of this line height
    bool arrows = false;                  // a bar shown as one value between side triangles (HUD Position)
    bool locked = false;                  // drawn dim and never selected: another player's setting shown here
};

inline int minV(const Entry& e) {
    return (e.kind == Kind::Bar && e.values.empty()) ? e.lo : 0;
}
inline int maxV(const Entry& e) {
    switch (e.kind) {
    case Kind::Choice:
    case Kind::Arrows:
        return static_cast<int>(e.labels.size()) - 1;
    case Kind::Notches:
        return 16;
    case Kind::Bar:
        return e.values.empty() ? e.hi : static_cast<int>(e.values.size()) - 1;
    default:
        return 0;
    }
}
inline int stepV(const Entry& e) {
    return (e.kind == Kind::Bar && e.values.empty()) ? e.step : 1;
}

inline int defaultOf(const Entry& e) {
    if (e.defFn)
        return e.defFn();
    if (e.bootIndex >= 0 && haveBootDefaults())
        return bootDefaults()[static_cast<std::size_t>(e.bootIndex)];
    return e.def;
}

inline int get(const Entry& e) {
    int v = e.def;
    if (e.getFn) {
        v = e.getFn();
    } else if (e.cellOff >= 0) {
        v = cell(e.cellOff);
    } else if (e.key) {
        const char* raw = mui::settingRaw(e.key);
        if (!raw || !*raw) {
            v = defaultOf(e);
        } else if (!e.values.empty()) {
            const double x = std::atof(raw);
            double best = 1e30;
            for (std::size_t i = 0; i < e.values.size(); ++i) {
                const double d = std::abs(std::atof(e.values[i].c_str()) - x);
                if (d < best) {
                    best = d;
                    v = static_cast<int>(i);
                }
            }
        } else {
            v = std::atoi(raw);
        }
    }
    return std::max(minV(e), std::min(maxV(e), v));
}

inline void markGraphicsCustom() {
    save("graphics_preset", "3");
}

inline void set(const Entry& e, int v) {
    v = std::max(minV(e), std::min(maxV(e), v));
    if (e.setFn) {
        e.setFn(v);
    } else if (e.cellOff >= 0) {
        cell(e.cellOff) = v;
        applyCell(e.setter, e.cellOff);
    } else if (e.key) {
        save(e.key, e.values.empty() ? std::to_string(v) : e.values[static_cast<std::size_t>(v)]);
    }
    if (e.graphics)
        markGraphicsCustom();
}

inline void reset(const Entry& e) {
    if (e.kind == Kind::Sub)
        return;
    if (e.resetFn) {
        e.resetFn();
    } else if (e.key && !e.setFn) {
        save(e.key, "");
    } else {
        const int d = defaultOf(e);
        if (e.setFn)
            e.setFn(d);
        else if (e.cellOff >= 0) {
            cell(e.cellOff) = d;
            applyCell(e.setter, e.cellOff);
        }
    }
}

inline bool enabled(const Entry& e) {
    return !e.locked && (!e.enabledFn || e.enabledFn());
}
inline bool choiceOk(const Entry& e, int v) {
    return !e.choiceEnabled || e.choiceEnabled(v);
}

// A choice's or a bar value's text.
inline std::string format(const Entry& e, int v) {
    if (e.kind == Kind::Choice || e.kind == Kind::Arrows) {
        const std::string& l = e.labels[static_cast<std::size_t>(v)];
        return isToken(l) ? l : tr(l.c_str());
    }
    const std::size_t i = static_cast<std::size_t>(v);
    if (e.kind == Kind::Bar && i < e.labels.size() && !e.labels[i].empty())
        return tr(e.labels[i].c_str());
    const std::string n = (e.kind == Kind::Bar && !e.values.empty()) ? e.values[i] : std::to_string(v);
    return e.fmt ? fill(tr(e.fmt), "n", n) : n;
}

// Tab 5, Controls P2, shows in co-op only, beside Controls (then Controls P1).
constexpr int kTabs = 6;
constexpr int kTabControlsP2 = 5;
inline const char* const kTabKeys[kTabs] = {"tab_general", "tab_controls", "tab_graphics",
                                            "tab_display", "tab_audio",    "tab_controls_p2"};
inline bool coopTabs() {
    return ::kernel::platform::coopOn();
}
// The tabs shown, in bar order.
inline int tabsShown(int (&order)[kTabs]) {
    int n = 0;
    order[n++] = 0;
    order[n++] = 1;
    if (coopTabs())
        order[n++] = kTabControlsP2;
    for (int t = 2; t < kTabControlsP2; ++t)
        order[n++] = t;
    return n;
}
inline const char* tabKey(int t) {
    return t == 1 && coopTabs() ? "tab_controls_p1" : kTabKeys[t];
}
// The player a Controls tab's entries belong to.
inline int tabPlayer(int t) {
    return t == kTabControlsP2 ? 1 : 0;
}

// The Bindings rows, in the retail Button Configuration's order (Previous Weapon before Next Weapon),
// then the keyboard-only rows.
inline constexpr int kBindRows[] = {kb::kJump,           kb::kAction,     kb::kHorseControl,
                                    kb::kAttack,         kb::kGrab,       kb::kViewColossus,
                                    kb::kPreviousWeapon, kb::kNextWeapon, kb::kCenterCamera,
                                    kb::kCameraZoom,     kb::kForward,    kb::kBack,
                                    kb::kLeft,           kb::kRight,      kb::kWalk,
                                    kb::kCameraUp,       kb::kCameraDown, kb::kCameraLeft,
                                    kb::kCameraRight,    kb::kL3,         kb::kR3};
constexpr int kBindPage0 = kb::kPadActionCount;
constexpr int kBindPage1 = static_cast<int>(sizeof(kBindRows) / sizeof(kBindRows[0])) - kBindPage0;
inline const char* bindRowKey(int action) {
    switch (action) {
    case kb::kJump:
        return "bind_act_jump";
    case kb::kAction:
        return "bind_act_action";
    case kb::kHorseControl:
        return "bind_act_horse_control";
    case kb::kAttack:
        return "bind_act_attack";
    case kb::kGrab:
        return "bind_act_grab";
    case kb::kViewColossus:
        return "bind_act_view_colossus";
    case kb::kNextWeapon:
        return "bind_act_weapon_next";
    case kb::kPreviousWeapon:
        return "bind_act_weapon_prev";
    case kb::kCenterCamera:
        return "bind_act_camera_reset";
    case kb::kCameraZoom:
        return "bind_act_camera_zoom";
    case kb::kForward:
        return "bind_act_forward";
    case kb::kBack:
        return "bind_act_back";
    case kb::kLeft:
        return "bind_act_left";
    case kb::kRight:
        return "bind_act_right";
    case kb::kWalk:
        return "bind_act_walk";
    case kb::kCameraUp:
        return "bind_act_camera_up";
    case kb::kCameraDown:
        return "bind_act_camera_down";
    case kb::kCameraLeft:
        return "bind_act_camera_left";
    case kb::kCameraRight:
        return "bind_act_camera_right";
    case kb::kL3:
        return "L3";
    case kb::kR3:
        return "R3";
    default:
        return "";
    }
}

// A pad bit (kb::PadBit) as a picture token.
inline std::string padBitToken(std::uint32_t bit) {
    switch (bit) {
    case kb::PadBit::CROSS:
        return "CROSS";
    case kb::PadBit::CIRCLE:
        return "CIRCLE";
    case kb::PadBit::TRIANGLE:
        return "TRIANGLE";
    case kb::PadBit::SQUARE:
        return "SQUARE";
    case kb::PadBit::L1:
        return "L1";
    case kb::PadBit::R1:
        return "R1";
    case kb::PadBit::L2:
        return ::manager::spriteremaster::enabled() ? "L2" : "CAP:L2";
    case kb::PadBit::R2:
        return ::manager::spriteremaster::enabled() ? "R2" : "CAP:R2";
    case kb::PadBit::L3:
        return ::manager::spriteremaster::enabled() ? "L3" : "CAP:L3";
    case kb::PadBit::R3:
        return ::manager::spriteremaster::enabled() ? "R3" : "CAP:R3";
    case kb::PadBit::LEFT:
        return "DPAD_LEFT";
    case kb::PadBit::RIGHT:
        return "DPAD_RIGHT";
    case kb::PadBit::UP:
        return "CAP:\xE2\x86\x91";
    case kb::PadBit::DOWN:
        return "CAP:\xE2\x86\x93";
    default:
        return "";
    }
}

inline int systemLanguageIndex() {
    const char* v = mui::settingRaw("system_language");
    for (int i = 0; i < 5; ++i)
        if (v && std::strcmp(v, kLangCodes[i]) == 0)
            return i;
    return 0;
}

inline std::vector<Entry>& entries();

// Render Scale's notch for a percent: the nearest one.
inline int renderScaleNotch(int pct) {
    const auto& n = ::kernel::GsVramBackend::kRenderScaleNotches;
    int best = 0;
    for (int i = 1; i < static_cast<int>(sizeof(n) / sizeof(n[0])); ++i)
        if (std::abs(n[i] - pct) < std::abs(n[best] - pct))
            best = i;
    return best;
}

// The live settings a Graphics entry changes in place. toDefault clears the setting rather than save it.
inline void setAntialiasing(int m, bool toDefault = false) {
    ::kernel::PostAa::mode() = toDefault ? static_cast<int>(::kernel::PostAa::kOff) : m;
    save("antialiasing", toDefault ? "" : ::kernel::PostAa::settingValue(m));
}
inline void setMotionBlur(bool on, bool toDefault = false) {
    ::kernel::platform::motionBlurOn() = toDefault || on;
    save("motion_blur", toDefault ? "" : (on ? "1" : "0"));
}
inline void setReminiscence43(bool on, bool toDefault = false) {
    ::kernel::GsVramBackend::reminiscence43() = toDefault || on;
    save("reminiscence_43", toDefault ? "" : (on ? "1" : "0"));
}
inline void setFarTint(bool on, bool toDefault = false) {
    ::kernel::platform::farTintOn() = toDefault || on;
    save("far_tint", toDefault ? "" : (on ? "1" : "0"));
}
// effects_scale: empty (Full), 3 (High), 2 (Low), as GsVramBackend::readSettings reads it.
inline int effectsDetailIndex() {
    const char* raw = mui::settingRaw("effects_scale");
    const float v = raw && *raw ? std::strtof(raw, nullptr) : 0.0f;
    return !std::isfinite(v) || v < 1.0f ? 0 : v <= 2.0f ? 2 : 1;
}

// Preset: Original as the PS2 draws it (every enhancement off; Far Glare on, the PS2's look past its reach; Render
// Scale 100, terrain 0, Motion Blur on); Enhanced the settings' defaults; Ultra Render Scale
// 200, terrain at its maximum, SMAA, Sharp filtering at 16x, the rest on; every preset sets
// Effects Detail Full; Custom leaves the entries as they are. Texture Pack and Texture Upscale choose
// content, not quality: no preset changes them. Nor soft shadows, at the user's choice.
inline void applyPreset(int p) {
    save("graphics_preset", std::to_string(p));
    if (p == 3)
        return;
    const bool def = p == 1;
    const char* const onOff[] = {
        "smooth_shadows",     "soft_particles",  "smooth_depth_haze",   "fog_order_crossfade",    "cape_collision",
        "eye_glow",           "smooth_dissolve", "particle_lag_smooth", "scenery_fade",           "lod_crossfade",
        "possessed_eye_glow", "roof_wind",       "lying_still",         "cam_turn_with_colossus", "colossus_fur"};
    for (const char* k : onOff)
        save(k, def ? "" : p == 0 ? "0" : "1");
    // Not part of Ultra: Original turns them off, Enhanced returns them to their defaults, Ultra leaves them.
    if (p != 2)
        for (const char* k : {"shadow_follow_sun", "shadow_distance_fade"})
            save(k, def ? "" : "0");
    save("fog_order_crossfade_quality", "");
    save("particle_resolution", "");
    ::kernel::GsVramBackend::setRenderScale(p == 2 ? 200 : 100);
    if (def)
        save("render_scale", "");
    setTerrainDetail(p == 0 ? 0 : ::kernel::platform::kTerrainDetailMax, def);
    setTerrainFar(p == 0 ? 0 : ::kernel::platform::kTerrainFarMax, def);
    setAntialiasing(p == 2 ? ::kernel::PostAa::kSmaa : ::kernel::PostAa::kOff, def);
    setMotionBlur(true, def);
    setFarTint(true, def);
    save("effects_scale", "");
    save("texture_filter", def ? "" : p == 0 ? "0" : "1");
    save("texture_anisotropy", def ? "" : p == 0 ? "0" : "16");
}

inline Entry* findEntry(const char* name) {
    for (Entry& e : entries())
        if (std::strcmp(e.name, name) == 0)
            return &e;
    return nullptr;
}

// Texture Pack's choices: Off, then the packs installed, read when the menu opens; a pack in force that
// is not among them (a path) is listed last, so the entry shows it.
inline void refreshTexturePacks() {
    Entry* e = findEntry("title_texture_pack");
    if (!e)
        return;
    e->labels.assign(1, "choice_off");
    for (const std::string& n : ::manager::texenh::packNames())
        e->labels.push_back(n);
    const std::string& cur = ::manager::texenh::packChoice();
    if (!cur.empty() && std::find(e->labels.begin() + 1, e->labels.end(), cur) == e->labels.end())
        e->labels.push_back(cur);
    e->choiceDesc.assign(e->labels.size(), "line_texture_pack_on");
    e->choiceDesc[0] = "line_texture_pack_off";
}
inline int texturePackIndex() {
    const Entry* e = findEntry("title_texture_pack");
    const std::string& cur = ::manager::texenh::packChoice();
    if (!e || cur.empty())
        return 0;
    const auto it = std::find(e->labels.begin() + 1, e->labels.end(), cur);
    return it == e->labels.end() ? 0 : static_cast<int>(it - e->labels.begin());
}
inline void setTexturePackIndex(int i) {
    const Entry* e = findEntry("title_texture_pack");
    if (e && i >= 0 && static_cast<std::size_t>(i) < e->labels.size())
        ::manager::texenh::setPack(i == 0 ? std::string() : e->labels[static_cast<std::size_t>(i)]);
}

// Subtitle Font's choices: Macondo, Almendra, Lato, then the player's fonts, read when the menu opens, as Texture
// Pack's; a subtitle_font in force that is not among them (its file gone or unreadable) is listed last, so the entry
// shows it.
inline bool& subtitleFontGone() {
    static bool s = false;
    return s;
}
inline void refreshSubtitleFonts() {
    Entry* e = findEntry("title_subtitle_font");
    if (!e)
        return;
    e->labels = {"choice_font_macondo", "choice_font_almendra", "choice_font_lato"};
    e->values = {"macondo", "almendra", "lato"};
    for (const ::manager::TextPlayerFont& f : ::manager::textPlayerFonts()) {
        e->labels.push_back(f.label);
        e->values.push_back(f.file);
    }
    const std::string cur = ::manager::textSubtitleFontChoice();
    subtitleFontGone() = std::find(e->values.begin(), e->values.end(), cur) == e->values.end();
    if (subtitleFontGone()) {
        e->labels.push_back(cur);
        e->values.push_back(cur);
    }
    e->choiceDesc = {"line_subtitle_font_macondo", "line_subtitle_font_almendra", "line_subtitle_font_lato"};
    e->choiceDesc.resize(e->labels.size(), "line_subtitle_font_own");
}
inline int subtitleFontIndex() {
    const Entry* e = findEntry("title_subtitle_font");
    if (!e)
        return 0;
    const auto it = std::find(e->values.begin(), e->values.end(), ::manager::textSubtitleFontChoice());
    return it == e->values.end() ? 0 : static_cast<int>(it - e->values.begin());
}
inline void saveSubtitleFont(const std::string& value) {
    save("subtitle_font", value);
}
inline void setSubtitleFontIndex(int i) {
    const Entry* e = findEntry("title_subtitle_font");
    if (e && i >= 0 && static_cast<std::size_t>(i) < e->values.size())
        saveSubtitleFont(e->values[static_cast<std::size_t>(i)]);
}
// The name the list shows a player's font file by; the file's own when it is not listed.
inline std::string subtitleFontLabel(const std::string& file) {
    const Entry* e = findEntry("title_subtitle_font");
    if (!e)
        return file;
    const auto it = std::find(e->values.begin(), e->values.end(), file);
    return it == e->values.end() ? file : e->labels[static_cast<std::size_t>(it - e->values.begin())];
}

inline const char* const kTextureUpscaleValues[8] = {"",      "xbrz2", "xbrz3",    "xbrz4",
                                                     "xbrz5", "xbrz6", "lanczos2", "lanczos4"};
inline int textureUpscaleIndex() {
    std::string v;
    for (const char c : ::manager::texenh::upscaleChoice())
        if (!std::isspace(static_cast<unsigned char>(c)))
            v += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (int i = 1; i < 8; ++i)
        if (v == kTextureUpscaleValues[i])
            return i;
    return 0;
}

// Player 2's Controls (co-op): the p2_* keys; an empty key reads player 1's value. Its camera options live
// in its option cells (coop_options_backend.h) once it is registered.
namespace p2 {
namespace coop = ::kernel::platform::coop;
inline const char* const kMouseSensitivity[9] = {"0.25", "0.35", "0.5", "0.71", "1", "1.41", "2", "2.83", "4"};
template <int Word> inline int cameraGet() {
    return coop::p2CameraValue(Word);
}
template <int Word> inline void cameraSet(int v) {
    coop::setP2CameraValue(Word, v);
}
inline int flagOf(const char* p2Key, const char* p1Key, int def = 0) {
    const char* v = coop::p2Setting(p2Key);
    if (!v)
        v = mui::settingRaw(p1Key);
    return (v && *v) ? (std::strcmp(v, "0") != 0 ? 1 : 0) : def;
}
inline int vibrationGet() {
    const char* v = coop::p2Setting("p2_vibration");
    return v ? (std::atoi(v) != 0 ? 1 : 0) : (cell(0x18) != 0 ? 1 : 0);
}
inline int mouseSensitivityGet() {
    const char* v = coop::p2Setting("p2_mouse_sensitivity");
    if (!v)
        v = mui::settingRaw("mouse_sensitivity");
    const double x = (v && *v) ? std::atof(v) : 1.0;
    int best = 4;
    for (int i = 0; i < 9; ++i)
        if (std::abs(std::atof(kMouseSensitivity[i]) - x) < std::abs(std::atof(kMouseSensitivity[best]) - x))
            best = i;
    return best;
}
}  // namespace p2

// Controls P2's entries: Controls' own, bound to player 2's settings. The Back Button acts in the menus,
// which both players share, so P2's tab shows player 1's value, locked.
inline void addPlayer2Controls(std::vector<Entry>& v) {
    namespace coop = ::kernel::platform::coop;
    const std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (v[i].tab != 1 || std::strstr(v[i].name, "_touch_"))  // the touch pad is off in co-op
            continue;
        Entry e = v[i];
        e.tab = kTabControlsP2;
        const std::string name = e.name;
        if (name == "title_back_button") {
            e.locked = true;
            e.setFn = nullptr;
            e.resetFn = nullptr;
        } else if (name == "title_control_style") {
            e.getFn = [] { return kb::controlStyle(1); };
            e.setFn = [](int i) { kb::setControlStyle(i, 1); };
            e.resetFn = [] { kb::setControlStyle(kb::kStyleOriginal, 1); };
            e.choiceEnabled = [](int i) { return i != kb::kStyleCustom || kb::hasCustomStyle(1); };
        } else if (name == "title_controller_light") {
            e.key = "p2_controller_light";
        } else if (name == "title_vibration") {
            e.getFn = [] { return p2::vibrationGet(); };
            e.setFn = [](int i) { save("p2_vibration", i ? "1" : "0"); };
        } else if (name == "title_mouse_sensitivity") {
            e.key = nullptr;
            e.getFn = [] { return p2::mouseSensitivityGet(); };
            e.setFn = [](int i) { save("p2_mouse_sensitivity", p2::kMouseSensitivity[i]); };
        } else if (name == "title_camera_speed") {
            e.getFn = p2::cameraGet<coop::kFreeRatio>;
            e.setFn = p2::cameraSet<coop::kFreeRatio>;
        } else if (name == "title_cam_vertical") {
            e.getFn = p2::cameraGet<coop::kFreeUD>;
            e.setFn = p2::cameraSet<coop::kFreeUD>;
        } else if (name == "title_cam_horizontal") {
            e.getFn = p2::cameraGet<coop::kFreeLR>;
            e.setFn = p2::cameraSet<coop::kFreeLR>;
        } else if (name == "title_aim_vertical") {
            e.getFn = p2::cameraGet<coop::kSightUD>;
            e.setFn = p2::cameraSet<coop::kSightUD>;
        } else if (name == "title_aim_horizontal") {
            e.getFn = p2::cameraGet<coop::kSightLR>;
            e.setFn = p2::cameraSet<coop::kSightLR>;
        } else if (name == "title_camera_recentering") {
            e.key = nullptr;
            e.getFn = [] { return p2::flagOf("p2_cam_no_recenter", "cam_no_recenter"); };
            e.setFn = [](int i) { save("p2_cam_no_recenter", i ? "1" : "0"); };
        } else if (name == "title_turn_with_colossus") {
            e.key = nullptr;
            e.getFn = [] { return p2::flagOf("p2_cam_turn_with_colossus", "cam_turn_with_colossus", 1); };
            e.setFn = [](int i) { save("p2_cam_turn_with_colossus", i ? "1" : "0"); };
        } else if (name == "title_aim_follows_camera") {
            e.key = nullptr;
            e.getFn = [] { return p2::flagOf("p2_cam_aim_turns_player", "cam_aim_turns_player"); };
            e.setFn = [](int i) { save("p2_cam_aim_turns_player", i ? "1" : "0"); };
        } else if (name == "title_aim_stick") {
            e.key = nullptr;
            e.getFn = [] { return p2::flagOf("p2_aim_right_stick", "aim_right_stick"); };
            e.setFn = [](int i) { save("p2_aim_right_stick", i ? "1" : "0"); };
        } else if (e.kind != Kind::Sub) {
            continue;  // an entry with no player 2 copy
        }
        v.push_back(std::move(e));
    }
}

inline std::vector<Entry>& entries() {
    static std::vector<Entry> s = [] {
        std::vector<Entry> v;
        auto add = [&](Entry e) { v.push_back(std::move(e)); };
        const std::vector<std::string> offOn = {"choice_off", "choice_on"};
        const std::vector<std::string> normInv = {"choice_normal", "choice_inverted"};
        const std::vector<std::string> origSmooth = {"choice_original", "choice_smooth"};
        const std::vector<std::string> zeroOne = {"0", "1"};

        // General
        {
            Entry e;
            e.name = "title_language";
            e.kind = Kind::Arrows;
            e.tab = 0, e.col = 0, e.row = 0;
            e.labels = {"choice_lang_english", "choice_lang_french",  "choice_lang_german",
                        "choice_lang_italian", "choice_lang_spanish", "choice_lang_japanese"};
            e.getFn = [] {
                const char* t = mui::settingRaw("text_language");
                for (int i = 0; i < 6; ++i)
                    if (t && std::strcmp(t, kLangCodes[i]) == 0)
                        return i;
                return systemLanguageIndex();
            };
            e.setFn = [](int i) {
                save("text_language", kLangCodes[i]);
                save("system_language", i < 5 ? std::string(kLangCodes[i]) : systemLanguageAtOpen());
            };
            e.resetFn = [] { save("text_language", ""); };
            e.defFn = [] { return systemLanguageIndex(); };
            e.desc = "desc_language";
            add(e);
        }
        auto sizeBar = [&](const char* name, const char* key, int row, int def, const char* desc, const char* sample) {
            Entry e;
            e.name = name;
            e.kind = Kind::Bar;
            e.tab = 0, e.col = 0, e.row = row;
            e.key = key;
            e.lo = 40, e.hi = 150, e.step = 10, e.def = def;
            e.fmt = "fmt_percent";
            e.desc = desc;
            e.sample = sample;
            e.sampleH = 16.0f;
            add(e);
        };
        sizeBar("title_subtitle_size", "subtitle_size", 3, 90, "desc_subtitle_size", "sample_subtitle");
        sizeBar("title_hint_size", "hint_size", 4, 100, "desc_hint_size", "sample_hint");
        {
            Entry e;
            e.name = "title_skip_intro_logo";
            e.tab = 0, e.col = 0, e.row = kRowsPerPage + 4;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "skip_intro_logo";
            e.desc = "desc_skip_intro_logo";
            e.choiceDesc = {"line_skip_intro_logo_off", "line_skip_intro_logo_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_interface_style";
            e.tab = 0, e.col = 0, e.row = 1;
            e.labels = {"choice_original", "choice_hd"};
            e.values = zeroOne;
            e.key = "sprite_remaster";
            e.def = 1;
            e.desc = "desc_interface_style";
            e.choiceDesc = {"line_interface_style_original", "line_interface_style_hd"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_map_art";
            e.tab = 0, e.col = 0, e.row = 2;
            e.labels = {"choice_original", "choice_hd"};
            e.values = zeroOne;
            e.key = "map_art";
            e.def = 1;
            e.desc = "desc_map_art";
            e.choiceDesc = {"line_map_art_original", "line_map_art_hd"};
            add(e);
        }
        auto pcExtra = [&](const char* name, const char* key, int col, int row, const char* desc, const char* lineOff,
                           const char* lineOn) {
            Entry e;
            e.name = name;
            e.tab = 0, e.col = col, e.row = row;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = key;
            e.def = 1;
            e.desc = desc;
            e.choiceDesc = {lineOff, lineOn};
            add(e);
        };
        pcExtra("title_colossus_records", "colossus_records", 1, 0, "desc_colossus_records",
                "line_colossus_records_off", "line_colossus_records_on");
        pcExtra("title_stats", "stats", 1, 1, "desc_stats", "line_stats_off", "line_stats_on");
        pcExtra("title_boss_rush", "boss_rush", 1, 3, "desc_boss_rush", "line_boss_rush_off", "line_boss_rush_on");
        pcExtra("title_achievements", "achievements", 1, 2, "desc_achievements", "line_achievements_off",
                "line_achievements_on");
        pcExtra("title_menu_fade", "menu_fade", 0, kRowsPerPage + 5, "desc_menu_fade", "line_menu_fade_off",
                "line_menu_fade_on");
        pcExtra("title_item_menu", "item_menu", 0, 5, "desc_item_menu", "line_item_menu_off", "line_item_menu_on");
        pcExtra("title_restored_items", "restored_items", 1, 4, "desc_restored_items", "line_restored_items_off",
                "line_restored_items_on");
        pcExtra("title_pause_load", "pause_load", 0, kRowsPerPage, "desc_pause_load", "line_pause_load_off",
                "line_pause_load_on");
        pcExtra("title_hang_sway", "hang_sway", 1, kRowsPerPage, "desc_hang_sway", "line_hang_sway_off",
                "line_hang_sway_on");
        pcExtra("title_button_legends", "button_legends", 0, kRowsPerPage + 1, "desc_button_legends",
                "line_button_legends_off", "line_button_legends_on");
        pcExtra("title_lying_still", "lying_still", 1, kRowsPerPage + 1, "desc_lying_still", "line_lying_still_off",
                "line_lying_still_on");
        pcExtra("title_sheathed_sword", "sheathed_sword", 0, 2 * kRowsPerPage, "desc_sheathed_sword",
                "line_sheathed_sword_off", "line_sheathed_sword_on");
        pcExtra("title_ta_any_difficulty", "ta_any_difficulty", 1, kRowsPerPage + 2, "desc_ta_any_difficulty",
                "line_ta_any_difficulty_off", "line_ta_any_difficulty_on");
        v.back().def = 0;  // off by default: off is the PS2's rule
        {
            // subtitle_font: the PAL caption font, Almendra, Lato or
            // a player's font; the choices are read when the menu opens (refreshSubtitleFonts).
            Entry e;
            e.name = "title_subtitle_font";
            e.kind = Kind::Arrows;
            e.tab = 0, e.col = 0, e.row = kRowsPerPage + 2;
            e.labels = {"choice_font_macondo", "choice_font_almendra", "choice_font_lato"};
            e.values = {"macondo", "almendra", "lato"};
            e.getFn = [] { return subtitleFontIndex(); };
            e.setFn = [](int i) { setSubtitleFontIndex(i); };
            e.resetFn = [] { save("subtitle_font", ""); };
            e.desc = "desc_subtitle_font";
            e.choiceDesc = {"line_subtitle_font_macondo", "line_subtitle_font_almendra", "line_subtitle_font_lato"};
            e.fact = [](int v) {
                const Entry* s = findEntry("title_subtitle_font");
                return s && subtitleFontGone() && static_cast<std::size_t>(v) + 1 == s->labels.size()
                           ? tr("info_own_font_missing")
                           : std::string();
            };
            add(e);
        }
        pcExtra("title_crash_reports", "crash_reports", 0, kRowsPerPage + 3, "desc_crash_reports", "line_crash_reports",
                "line_crash_reports");
        pcExtra("title_new_game_plus", "new_game_plus", 0, 2 * kRowsPerPage + 1, "desc_new_game_plus",
                "line_new_game_plus_off", "line_new_game_plus_on");
        if (updatesOn()) {
            pcExtra("title_check_updates", "check_updates", 1, kRowsPerPage + 3, "desc_check_updates",
                    "line_check_updates_off", "line_check_updates_on");
            pcExtra("title_prerelease_updates", "prerelease_updates", 1, kRowsPerPage + 4, "desc_prerelease_updates",
                    "line_prerelease_updates_off", "line_prerelease_updates_on");
            v.back().def = 0;
            Entry e;
            e.name = "title_check_now";
            e.kind = Kind::Sub;
            e.tab = 0, e.col = 1, e.row = kRowsPerPage + 5;
            // From the pause menu the restart would end the game unsaved.
            e.enabledFn = [] { return titleMenuOpen() != 0; };
            e.dimLine = "line_check_now_title";
            e.desc = "desc_check_now";
            add(e);
        }
        {
            Entry e;
            e.name = "title_mods";
            e.kind = Kind::Sub;
            e.tab = 0, e.col = 1, e.row = 5;
            e.desc = "desc_mods";
            add(e);
        }

        // Controls, left
        {
            Entry e;
            e.name = "title_control_style";
            e.kind = Kind::Arrows;
            e.tab = 1, e.col = 0, e.row = 0;
            e.labels = {"choice_original", "choice_modern", "choice_custom"};
            e.getFn = [] { return kb::controlStyle(); };
            e.setFn = [](int i) { kb::setControlStyle(i); };
            e.resetFn = [] { kb::setControlStyle(kb::kStyleOriginal); };
            e.choiceEnabled = [](int i) { return i != kb::kStyleCustom || kb::hasCustomStyle(); };
            e.desc = "desc_control_style";
            e.choiceDesc = {"line_control_style_original", "line_control_style_modern", "line_control_style_custom"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_bindings";
            e.kind = Kind::Sub;
            e.tab = 1, e.col = 0, e.row = 1;
            e.desc = "desc_bindings";
            add(e);
        }
        {
            Entry e;
            e.name = "title_back_button";
            e.tab = 1, e.col = 0, e.row = 4;
            e.labels = {"{TRIANGLE}", "{CIRCLE}"};
            e.getFn = [] { return ::kernel::platform::backIsCircle() ? 1 : 0; };
            e.setFn = [](int i) { save("back_button", i ? "circle" : "triangle"); };
            e.resetFn = [] { save("back_button", ""); };
            e.desc = "desc_back_button";
            e.choiceDesc = {"line_back_triangle", "line_back_circle"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_button_icons";
            e.kind = Kind::Arrows;
            e.tab = 1, e.col = 0, e.row = 5;
            e.labels = {"choice_auto", "choice_icons_playstation", "choice_icons_xbox", "choice_icons_nintendo",
                        "choice_icons_gamecube"};
            e.values = {"auto", "playstation", "xbox", "nintendo", "gamecube"};
            e.key = "button_icons";
            e.getFn = [] { return kb::buttonIconsChoice() + 1; };
            e.desc = "desc_button_icons";
            e.choiceDesc = {"line_button_icons_auto", "line_button_icons_fixed", "line_button_icons_fixed",
                            "line_button_icons_fixed", "line_button_icons_gamecube"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_vibration";
            e.tab = 1, e.col = 0, e.row = 2;
            e.labels = offOn;
            e.cellOff = 0x18, e.setter = 6, e.bootIndex = 17, e.def = 1;
            e.original = true;
            e.desc = "desc_vibration";
            e.choiceDesc = {"line_vibration_off", "line_vibration_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_mouse_sensitivity";
            e.kind = Kind::Bar;
            e.tab = 1, e.col = 1, e.row = 3;
            e.values = {"0.25", "0.35", "0.5", "0.71", "1", "1.41", "2", "2.83", "4"};
            e.fmt = "fmt_times";
            e.key = "mouse_sensitivity";
            e.def = 4;
            e.desc = "desc_mouse_sensitivity";
            add(e);
        }
        {
            Entry e;
            e.name = "title_camera_speed";
            e.kind = Kind::Bar;
            e.tab = 1, e.col = 1, e.row = 2;
            e.lo = 0, e.hi = 16, e.step = 1;
            e.cellOff = 0x4C, e.setter = 9, e.bootIndex = 20;
            e.original = true;
            e.desc = "desc_camera_speed";
            add(e);
        }
        // Controls, right
        auto invert = [&](const char* name, int col, int row, int off, int setter, int boot, const char* desc,
                          const char* lineNormal, const char* lineInverted) {
            Entry e;
            e.name = name;
            e.tab = 1, e.col = col, e.row = row;
            e.labels = normInv;
            e.cellOff = off, e.setter = setter, e.bootIndex = boot;
            e.original = true;
            e.desc = desc;
            e.choiceDesc = {lineNormal, lineInverted};
            add(e);
        };
        invert("title_cam_vertical", 1, 0, 0x44, 7, 18, "desc_cam_vertical", "line_cam_vertical_normal",
               "line_cam_vertical_inverted");
        invert("title_cam_horizontal", 1, 1, 0x48, 8, 19, "desc_cam_horizontal", "line_cam_horizontal_normal",
               "line_cam_horizontal_inverted");
        {
            Entry e;
            e.name = "title_camera_recentering";
            e.tab = 1, e.col = 1, e.row = 4;
            e.labels = {"choice_on", "choice_off"};
            e.values = zeroOne;
            e.key = "cam_no_recenter";
            e.desc = "desc_camera_recentering";
            e.choiceDesc = {"line_recenter_on", "line_recenter_off"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_turn_with_colossus";
            e.tab = 1, e.col = 1, e.row = 5;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "cam_turn_with_colossus";
            e.def = 1;
            e.desc = "desc_turn_with_colossus";
            e.choiceDesc = {"line_turn_with_colossus_off", "line_turn_with_colossus_on"};
            add(e);
        }
        invert("title_aim_vertical", 0, kRowsPerPage, 0x50, 10, 21, "desc_aim_vertical", "line_aim_vertical_normal",
               "line_aim_vertical_inverted");
        invert("title_aim_horizontal", 0, kRowsPerPage + 1, 0x54, 11, 22, "desc_aim_horizontal",
               "line_aim_horizontal_normal", "line_aim_horizontal_inverted");
        {
            Entry e;
            e.name = "title_aim_follows_camera";
            e.tab = 1, e.col = 1, e.row = kRowsPerPage;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "cam_aim_turns_player";
            e.desc = "desc_aim_follows_camera";
            e.choiceDesc = {"line_aim_follows_off", "line_aim_follows_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_aim_stick";
            e.tab = 1, e.col = 1, e.row = kRowsPerPage + 1;
            e.labels = {"bind_left_stick", "bind_right_stick"};
            e.values = zeroOne;
            e.key = "aim_right_stick";
            e.desc = "desc_aim_stick";
            e.choiceDesc = {"line_aim_stick_left", "line_aim_stick_right"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_controller_light";
            e.kind = Kind::Bar;
            e.tab = 1, e.col = 0, e.row = 3;
            e.lo = 0, e.hi = 100, e.step = 10, e.def = 100;
            e.labels = {"choice_off"};
            e.fmt = "fmt_percent";
            e.key = "controller_light";
            e.desc = "desc_controller_light";
            e.barLine = "line_controller_light_off";
            add(e);
        }
        if (::kernel::touchpad::built()) {
            Entry e;
            e.name = "title_touch_controls";
            e.tab = 1, e.col = 0, e.row = kRowsPerPage + 2;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "touch_controls";
            e.def = 1;
            e.desc = "desc_touch_controls";
            e.choiceDesc = {"line_touch_controls_off", "line_touch_controls_on"};
            add(e);

            const auto on = [] {
                const char* v = ::kernel::platform::setting("AOM_TOUCH_CONTROLS");
                return !(v && *v) || std::atoi(v) != 0;
            };
            Entry l;
            l.name = "title_touch_layout";
            l.kind = Kind::Sub;
            l.tab = 1, l.col = 0, l.row = kRowsPerPage + 3;
            l.enabledFn = on;
            l.dimLine = "info_needs_touch_controls";
            l.desc = "desc_touch_layout";
            add(l);

            Entry t;
            t.name = "title_touch_vibration";
            t.tab = 1, t.col = 0, t.row = kRowsPerPage + 4;
            t.labels = offOn;
            t.values = zeroOne;
            t.key = "touch_vibration";
            t.def = 1;
            t.enabledFn = on;
            t.dimLine = "info_needs_touch_controls";
            t.desc = "desc_touch_vibration";
            t.choiceDesc = {"line_touch_vibration_off", "line_touch_vibration_on"};
            add(t);
        }

        // Graphics
        {
            Entry e;
            e.name = "title_preset";
            e.kind = Kind::Arrows;
            e.tab = 2, e.col = 0, e.row = 0;
            e.labels = {"choice_original", "choice_enhanced", "choice_ultra", "choice_custom"};
            e.values = {"0", "1", "2", "3"};
            e.key = "graphics_preset";
            e.def = 1;
            e.setFn = [](int p) { applyPreset(p); };
            e.resetFn = [] { applyPreset(1); };
            e.desc = "desc_preset";
            e.choiceDesc = {"line_preset_original", "line_preset_enhanced", "line_preset_ultra", "line_preset_custom"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_render_scale";
            e.kind = Kind::Bar;
            e.tab = 2, e.col = 0, e.row = 1;
            for (const int pct : ::kernel::GsVramBackend::kRenderScaleNotches)
                e.values.push_back(std::to_string(pct));
            e.fmt = "fmt_percent";
            e.def = renderScaleNotch(100);
            e.getFn = [] { return renderScaleNotch(::kernel::GsVramBackend::renderScale()); };
            e.setFn = [](int i) {
                ::kernel::GsVramBackend::setRenderScale(::kernel::GsVramBackend::kRenderScaleNotches[i]);
            };
            e.resetFn = [] {
                ::kernel::GsVramBackend::setRenderScale(100);
                save("render_scale", "");
            };
            e.graphics = true;
            e.perf = "info_perf_high";
            e.desc = "desc_render_scale";
            e.fact = [](int) {
                const bgfx::Stats* st = bgfx::getStats();
                if (!st || st->width == 0 || st->height == 0)
                    return std::string();
                // drawSizeFor goes through fitDisplay, which notes the factor it applies; the frame's
                // own call owns that note.
                const float applied = ::kernel::GsVramBackend::supersampleApplied();
                std::uint32_t rw = 0, rh = 0;
                ::kernel::GsVramBackend::drawSizeFor(st->width, st->height, rw, rh);
                ::kernel::GsVramBackend::supersampleApplied() = applied;
                const bool full = ::kernel::platform::HostWindowBackend::get().isFullscreen();
                std::string s = tr(full ? "live_render_scale_fullscreen" : "live_render_scale");
                s = fill(s, "rw", std::to_string(rw));
                s = fill(s, "rh", std::to_string(rh));
                s = fill(s, "ww", std::to_string(st->width));
                return fill(s, "wh", std::to_string(st->height));
            };
            add(e);
        }
        {
            Entry e;
            e.name = "title_antialiasing";
            e.kind = Kind::Arrows;
            e.tab = 2, e.col = 1, e.row = 0;
            e.labels = {"choice_off", "choice_fxaa", "choice_smaa"};
            e.getFn = [] { return ::kernel::PostAa::mode(); };
            e.setFn = [](int m) { setAntialiasing(m); };
            e.resetFn = [] { setAntialiasing(0, true); };
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = "desc_antialiasing";
            e.choiceDesc = {"line_antialiasing_off", "line_antialiasing_fxaa", "line_antialiasing_smaa"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_terrain_detail";
            e.kind = Kind::Bar;
            e.tab = 2, e.col = 0, e.row = kRowsPerPage;
            e.lo = 0, e.hi = ::kernel::platform::kTerrainDetailMax, e.step = 1;
            e.labels = {"choice_detail_low", "choice_detail_medium", "choice_detail_high", "choice_detail_very_high",
                        "choice_ultra"};
            e.def = ::kernel::platform::kTerrainDetailDefault;
            e.getFn = [] { return ::kernel::platform::terrainDetailShift(); };
            e.setFn = [](int n) { setTerrainDetail(n); };
            e.resetFn = [] { setTerrainDetail(0, true); };
            e.graphics = true;
            e.perf = "info_perf_medium";
            e.desc = "desc_terrain_detail";
            e.barLine = "info_bar_min_original";
            add(e);
        }
        {
            Entry e;
            e.name = "title_terrain_distance";
            e.kind = Kind::Bar;
            e.tab = 2, e.col = 0, e.row = kRowsPerPage + 1;
            e.lo = 0, e.hi = ::kernel::platform::kTerrainFarMax, e.step = 1;
            e.labels = {"choice_dist_near", "choice_dist_medium", "choice_dist_far", "choice_dist_very_far",
                        "choice_dist_farthest"};
            e.def = ::kernel::platform::kTerrainFarDefault;
            e.getFn = [] { return ::kernel::platform::terrainFarCells(); };
            e.setFn = [](int n) { setTerrainFar(n); };
            e.resetFn = [] { setTerrainFar(0, true); };
            e.graphics = true;
            e.perf = "info_perf_medium";
            e.desc = "desc_terrain_distance";
            e.barLine = "info_bar_min_original";
            add(e);
        }
        auto smooth = [&](const char* name, const char* key, int col, int row, const std::vector<std::string>& labels,
                          const char* desc, const char* off, const char* on) {
            Entry e;
            e.name = name;
            e.tab = 2, e.col = col, e.row = row;
            e.labels = labels;
            e.values = zeroOne;
            e.key = key;
            e.def = 1;
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = desc;
            e.choiceDesc = {off, on};
            add(e);
        };
        smooth("title_shadows", "smooth_shadows", 1, kRowsPerPage, origSmooth, "desc_shadows", "line_shadows_original",
               "line_shadows_smooth");
        smooth("title_soft_particles", "soft_particles", 1, 3, offOn, "desc_soft_particles", "line_soft_particles_off",
               "line_soft_particles_on");
        auto colossus = [&](const char* name, const char* key, int row, int def, const std::vector<std::string>& labels,
                            const char* desc, const char* off, const char* on) {
            Entry e;
            e.name = name;
            e.tab = 2, e.col = 1, e.row = row;
            e.labels = labels;
            e.values = zeroOne;
            e.key = key;
            e.def = def;
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = desc;
            e.choiceDesc = {off, on};
            add(e);
        };
        colossus("title_colossus_shadows", "shadow_follow_sun", kRowsPerPage + 1, 0,
                 {"choice_original", "choice_follow_sun"}, "desc_colossus_shadows", "line_colossus_shadows_original",
                 "line_colossus_shadows_sun");
        colossus("title_colossus_fade", "shadow_distance_fade", kRowsPerPage + 2, 1, offOn, "desc_colossus_fade",
                 "line_colossus_fade_off", "line_colossus_fade_on");
        smooth("title_cape_collision", "cape_collision", 1, kRowsPerPage + 4, offOn, "desc_cape_collision",
               "line_cape_collision_off", "line_cape_collision_on");
        smooth("title_colossus_eye_glow", "eye_glow", 1, kRowsPerPage + 3, offOn, "desc_colossus_eye_glow",
               "line_colossus_eye_glow_off", "line_colossus_eye_glow_on");
        smooth("title_possessed_eye_glow", "possessed_eye_glow", 0, kRowsPerPage + 5, offOn, "desc_possessed_eye_glow",
               "line_possessed_eye_glow_off", "line_possessed_eye_glow_on");
        smooth("title_gameover_images", "gameover_images", 1, kRowsPerPage + 5,
               {"choice_original", "choice_rerendered"}, "desc_gameover_images", "line_gameover_images_original",
               "line_gameover_images_rerendered");
        smooth("title_smooth_dissolve", "smooth_dissolve", 1, 4, offOn, "desc_smooth_dissolve",
               "line_smooth_dissolve_off", "line_smooth_dissolve_on");
        smooth("title_haze", "smooth_depth_haze", 1, 5, origSmooth, "desc_haze", "line_haze_original",
               "line_haze_smooth");
        smooth("title_particle_lag", "particle_lag_smooth", 0, 2 * kRowsPerPage, offOn, "desc_particle_lag",
               "line_particle_lag_off", "line_particle_lag_on");
        smooth("title_roof_wind", "roof_wind", 0, 2 * kRowsPerPage + 1, offOn, "desc_roof_wind", "line_roof_wind_off",
               "line_roof_wind_on");
        smooth("title_scenery_fade", "scenery_fade", 1, 2 * kRowsPerPage, offOn, "desc_scenery_fade",
               "line_scenery_fade_off", "line_scenery_fade_on");
        smooth("title_lod_crossfade", "lod_crossfade", 1, 2 * kRowsPerPage + 1, offOn, "desc_lod_crossfade",
               "line_lod_crossfade_off", "line_lod_crossfade_on");
        {
            Entry e;
            e.name = "title_colossus_fur";
            e.tab = 2, e.col = 0, e.row = 2 * kRowsPerPage + 2;
            e.labels = {"choice_original", "choice_enhanced"};
            e.values = zeroOne;
            e.key = "colossus_fur";
            e.def = 0;
            e.graphics = true;
            e.perf = "info_perf_high";
            e.desc = "desc_colossus_fur";
            e.choiceDesc = {"line_colossus_fur_original", "line_colossus_fur_enhanced"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_fog_blending";
            e.tab = 2, e.col = 0, e.row = kRowsPerPage + 2;
            e.labels = {"choice_off", "choice_fast", "choice_full"};
            e.key = "fog_order_crossfade";
            e.def = 2;
            e.getFn = [] {
                if (mui::settingInt("fog_order_crossfade", 1) < 1)
                    return 0;
                const char* q = mui::settingRaw("fog_order_crossfade_quality");
                return q && std::strcmp(q, "fast") == 0 ? 1 : 2;
            };
            e.setFn = [](int i) {
                if (i == 0) {
                    save("fog_order_crossfade", "0");
                    return;
                }
                if (mui::settingInt("fog_order_crossfade", 1) < 1)
                    save("fog_order_crossfade", "1");
                save("fog_order_crossfade_quality", i == 1 ? "fast" : "");
            };
            e.resetFn = [] {
                save("fog_order_crossfade", "");
                save("fog_order_crossfade_quality", "");
            };
            e.graphics = true;
            e.perf = "info_perf_high";
            e.desc = "desc_fog_blending";
            e.choiceDesc = {"line_fog_blending_off", "line_fog_blending_fast", "line_fog_blending_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_motion_blur";
            e.tab = 2, e.col = 1, e.row = 2;
            e.labels = offOn;
            e.def = 1;
            e.getFn = [] { return ::kernel::platform::motionBlurOn() ? 1 : 0; };
            e.setFn = [](int i) { setMotionBlur(i != 0); };
            e.resetFn = [] { setMotionBlur(true, true); };
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = "desc_motion_blur";
            e.choiceDesc = {"line_motion_blur_off", "line_motion_blur_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_texture_filtering";
            e.tab = 2, e.col = 0, e.row = 2;
            e.labels = {"choice_original", "choice_sharp"};
            e.values = zeroOne;
            e.key = "texture_filter";
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = "desc_texture_filtering";
            e.choiceDesc = {"line_texture_filtering_original", "line_texture_filtering_sharp"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_anisotropy";
            e.kind = Kind::Arrows;
            e.tab = 2, e.col = 0, e.row = 3;
            e.labels = {"choice_off", "choice_aniso_2", "choice_aniso_4", "choice_aniso_8", "choice_aniso_16"};
            e.values = {"0", "2", "4", "8", "16"};
            e.key = "texture_anisotropy";
            e.enabledFn = [] { return mui::settingInt("texture_filter", 0) == 1; };
            e.dimLine = "info_needs_sharp_filtering";
            e.graphics = true;
            e.perf = "info_perf_medium";
            e.desc = "desc_anisotropy";
            e.choiceDesc = {"line_anisotropy_off", "line_anisotropy_on", "line_anisotropy_on", "line_anisotropy_on",
                            "line_anisotropy_on"};
            add(e);
        }
        // Texture Pack and Texture Upscale choose content: no preset sets them, and a change keeps the preset.
        {
            Entry e;
            e.name = "title_texture_pack";
            e.kind = Kind::Arrows;
            e.tab = 2, e.col = 0, e.row = 4;
            e.labels = {"choice_off"};
            e.choiceDesc = {"line_texture_pack_off"};
            e.getFn = [] { return texturePackIndex(); };
            e.setFn = [](int i) { setTexturePackIndex(i); };
            e.resetFn = [] { ::manager::texenh::setPack(""); };
            e.perf = "info_perf_medium";
            e.desc = "desc_texture_pack";
            add(e);
        }
        {
            Entry e;
            e.name = "title_texture_upscale";
            e.kind = Kind::Arrows;
            e.tab = 2, e.col = 0, e.row = 5;
            e.labels = {"choice_off",    "choice_xbrz_2", "choice_xbrz_3",    "choice_xbrz_4",
                        "choice_xbrz_5", "choice_xbrz_6", "choice_lanczos_2", "choice_lanczos_4"};
            e.getFn = [] { return textureUpscaleIndex(); };
            e.setFn = [](int i) { ::manager::texenh::setUpscale(kTextureUpscaleValues[i]); };
            e.resetFn = [] { ::manager::texenh::setUpscale(""); };
            e.perf = "info_perf_medium";
            e.desc = "desc_texture_upscale";
            e.choiceDesc = {"line_texture_upscale_off",     "line_texture_upscale_xbrz",   "line_texture_upscale_xbrz",
                            "line_texture_upscale_xbrz",    "line_texture_upscale_xbrz",   "line_texture_upscale_xbrz",
                            "line_texture_upscale_lanczos", "line_texture_upscale_lanczos"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_far_glare";
            e.tab = 2, e.col = 0, e.row = kRowsPerPage + 3;
            e.labels = offOn;
            e.def = 1;
            e.getFn = [] { return ::kernel::platform::farTintOn() ? 1 : 0; };
            e.setFn = [](int i) { setFarTint(i != 0); };
            e.resetFn = [] { setFarTint(true, true); };
            e.enabledFn = [] { return ::kernel::platform::terrainFarCells() > 0; };
            e.dimLine = "info_needs_terrain_distance";
            e.graphics = true;
            e.perf = "info_perf_low";
            e.desc = "desc_far_glare";
            e.choiceDesc = {"line_far_glare_off", "line_far_glare_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_effects_detail";
            e.tab = 2, e.col = 1, e.row = 1;
            e.labels = {"choice_full", "choice_high", "choice_low"};
            e.values = {"", "3", "2"};
            e.key = "effects_scale";
            e.getFn = [] { return effectsDetailIndex(); };
            e.graphics = true;
            e.perf = "info_perf_medium";
            e.desc = "desc_effects_detail";
            e.choiceDesc = {"line_effects_detail_full", "line_effects_detail_high", "line_effects_detail_low"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_particle_resolution";
            e.tab = 2, e.col = 0, e.row = kRowsPerPage + 4;
            e.labels = {"choice_full", "choice_half"};
            e.values = {"full", ""};
            e.def = 1;
            e.key = "particle_resolution";
            e.getFn = [] {
                const char* r = mui::settingRaw("particle_resolution");
                return r && std::strcmp(r, "full") == 0 ? 0 : 1;
            };
            e.graphics = true;
            e.perf = "info_perf_high";
            e.desc = "desc_particle_resolution";
            e.choiceDesc = {"line_particle_resolution_full", "line_particle_resolution_half"};
            add(e);
        }

        // Display
        {
            Entry e;
            e.name = "title_display_mode";
            e.tab = 3, e.col = 0, e.row = 0;
            e.labels = {"choice_window", "choice_fullscreen"};
            e.getFn = [] { return ::kernel::platform::HostWindowBackend::get().isFullscreen() ? 1 : 0; };
            e.setFn = [](int i) { ::kernel::platform::HostWindowBackend::get().setFullscreen(i == 1); };
            e.resetFn = [] { ::kernel::platform::HostWindowBackend::get().setFullscreen(false); };
            e.desc = "desc_display_mode";
            e.choiceDesc = {"line_display_window", "line_display_fullscreen"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_aspect_ratio";
            e.tab = 3, e.col = 1, e.row = 0;
            e.labels = {"choice_aspect_43", "choice_aspect_wide"};
            e.def = 1;
            e.getFn = [] { return ::kernel::GsVramBackend::autoFitSetting() ? 1 : 0; };
            e.setFn = [](int i) { ::kernel::GsVramBackend::setAutoFit(i == 1); };
            e.resetFn = [] { ::kernel::GsVramBackend::setAutoFit(true); };
            e.desc = "desc_aspect_ratio";
            e.choiceDesc = {"line_aspect_43", "line_aspect_wide"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_reminiscence_43";
            e.tab = 3, e.col = 1, e.row = 1;
            e.labels = offOn;
            e.def = 1;
            e.getFn = [] { return ::kernel::GsVramBackend::reminiscence43() ? 1 : 0; };
            e.setFn = [](int i) { setReminiscence43(i != 0); };
            e.resetFn = [] { setReminiscence43(true, true); };
            e.enabledFn = [] { return ::kernel::GsVramBackend::autoFitSetting(); };
            e.dimLine = "info_needs_wide_aspect";
            e.desc = "desc_reminiscence_43";
            e.choiceDesc = {"line_reminiscence_43_off", "line_reminiscence_43_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_hud_position";
            e.kind = Kind::Bar;
            e.tab = 3, e.col = 1, e.row = 2;
            e.lo = 0, e.hi = 100, e.step = 10, e.def = 100;
            e.fmt = "fmt_percent";
            e.key = "hud_position";
            e.arrows = true;
            e.enabledFn = [] { return ::kernel::GsVramBackend::autoFitSetting(); };
            e.dimLine = "info_needs_wide_aspect";
            e.desc = "desc_hud_position";
            e.barLine = "line_hud_position_min";
            add(e);
        }
        {
            Entry e;
            e.name = "title_hud_size";
            e.kind = Kind::Bar;
            e.tab = 3, e.col = 1, e.row = 3;
            e.lo = ::kernel::GsVramBackend::kHudSizeMin, e.hi = ::kernel::GsVramBackend::kHudSizeMax, e.step = 10;
            e.def = 100;
            e.fmt = "fmt_percent";
            e.key = "hud_size";
            e.desc = "desc_hud_size";
            add(e);
        }
        {
            Entry e;
            e.name = "title_hide_hud";
            e.tab = 3, e.col = 1, e.row = 4;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "hide_hud";
            e.desc = "desc_hide_hud";
            e.choiceDesc = {"line_hide_hud_off", "line_hide_hud_on"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_player_markers";
            e.tab = 3, e.col = 1, e.row = 5;
            e.labels = offOn;
            e.values = zeroOne;
            e.key = "player_markers";
            e.def = 1;
            e.desc = "desc_player_markers";
            e.choiceDesc = {"line_player_markers_off", "line_player_markers_on"};
            add(e);
        }
        {
            namespace rnd = ::kernel::platform::renderer;
            Entry e;
            e.name = "title_renderer";
            e.kind = Kind::Arrows;
            e.tab = 3, e.col = 0, e.row = 1;
            for (rnd::Choice c : rnd::choices()) {
                e.labels.push_back(c == rnd::Choice::Auto ? "choice_auto" : std::string("choice_") + rnd::iniValue(c));
                e.choiceDesc.push_back(c == rnd::Choice::Auto ? "line_renderer_auto" : "line_renderer_fixed");
            }
            e.getFn = [] {
                const auto& cs = rnd::choices();
                return static_cast<int>(std::find(cs.begin(), cs.end(), rnd::saved()) - cs.begin());
            };
            e.setFn = [](int i) { rnd::save(rnd::choices()[static_cast<std::size_t>(i)]); };
            e.resetFn = [] { rnd::save(rnd::Choice::Auto); };
            e.restartFn = [] { return true; };
            e.desc = "desc_renderer";
            e.fact = [](int) {
                return fill(tr("info_renderer_running"), "name", bgfx::getRendererName(bgfx::getRendererType()));
            };
            add(e);
        }
        {
            Entry e;
            e.name = "title_brightness";
            e.kind = Kind::Notches;
            e.tab = 3, e.col = 0, e.row = 4;
            e.cellOff = 0x00, e.setter = 0, e.bootIndex = 1;
            e.original = true;
            e.desc = "desc_brightness";
            add(e);
        }
        {
            Entry e;
            e.name = "title_frame_rate";
            e.kind = Kind::Arrows;
            e.tab = 3, e.col = 0, e.row = 2;
            e.labels = {"choice_fps_30", "choice_fps_60", "choice_fps_match", "choice_fps_unlimited"};
            e.def = static_cast<int>(::kernel::platform::kFrameRateDefault);
            e.getFn = [] { return static_cast<int>(::kernel::platform::frameRateLimit()); };
            e.setFn = [](int i) {
                static const char* const kValues[] = {"30", "60", "match", "unlimited"};
                save("frame_interpolation", "");
                save("frame_rate", kValues[i]);
            };
            e.resetFn = [] {
                save("frame_interpolation", "");
                save("frame_rate", "");
            };
            e.desc = "desc_frame_rate";
            e.choiceDesc = {"line_frame_rate_30", "line_frame_rate_60", "line_frame_rate_match",
                            "line_frame_rate_unlimited"};
            add(e);
        }
        {
            Entry e;
            e.name = "title_vsync";
            e.tab = 3, e.col = 0, e.row = 3;
            e.labels = offOn;
            e.values = zeroOne;
            e.def = 1;
            e.key = "vsync";
            e.desc = "desc_vsync";
            e.choiceDesc = {"line_vsync_off", "line_vsync_on"};
            add(e);
        }

        // Audio
        auto volume = [&](const char* name, const char* key, int col, int row, const char* desc) {
            Entry e;
            e.name = name;
            e.kind = Kind::Bar;
            e.tab = 4, e.col = col, e.row = row;
            e.lo = 0, e.hi = 100, e.step = 10, e.def = 100;
            e.fmt = "fmt_percent";
            e.key = key;
            e.desc = desc;
            add(e);
        };
        volume("title_volume_master", "volume_master", 0, 0, "desc_volume_master");
        volume("title_volume_music", "volume_music", 0, 1, "desc_volume_music");
        volume("title_volume_ambience", "volume_ambience", 0, 2, "desc_volume_ambience");
        volume("title_volume_effects", "volume_effects", 1, 0, "desc_volume_effects");
        volume("title_volume_reverb", "volume_reverb", 1, 1, "desc_volume_reverb");
        {
            Entry e;
            e.name = "title_sound";
            e.tab = 4, e.col = 1, e.row = 2;
            e.labels = {"choice_stereo", "choice_mono"};
            e.cellOff = 0x14, e.setter = 5, e.bootIndex = 3, e.def = 0;
            e.original = true;
            e.desc = "desc_sound";
            add(e);
        }
        addPlayer2Controls(v);
        return v;
    }();
    return s;
}

// ---- layout (sprite coordinates; the original first row's title is at y = -164) ----
// The tab bar sits as far below the frame's top as the legend sits above its bottom; the two columns,
// kColX[0] .. kColX[1] + kColW, are centred on x = 0.

constexpr float kTabY = -184.0f;
constexpr float kRow0 = -152.0f;
constexpr float kRowPitch = 53.0f;
constexpr float kValueDy = 21.0f;
constexpr float kColX[2] = {-205.0f, 25.0f};
constexpr float kColW = 180.0f;
constexpr float kChoiceW = 72.0f;
constexpr float kLevelNumGap = 8.0f;  // a level bar to its number
using mui::kLegendY;
inline float rowLine() {
    return ::manager::textRoleLine(::manager::TextRole::Option);
}

// Bindings screen
constexpr float kBindColX[3] = {-196.0f, -10.0f, 110.0f};
constexpr float kBindHeadY = -156.0f, kBindPitch = 28.0f;
constexpr Uint32 kHoldToCancelMs = 2000;

inline float titleY(const Entry& e) {
    return kRow0 + static_cast<float>(e.row % kRowsPerPage) * kRowPitch;
}
inline int pageOf(const Entry& e) {
    return e.row / kRowsPerPage;
}

// A window wider than the 4:3 display: OPTION_BG's (layer bg's) tiles laid on past both of its sides out to the
// window's edges, so the menu's background fills the window. The menu stays in the 4:3 centre.
inline void drawLayerSides(std::uint32_t bg, const mui::DrawCtx& c) {
    mui::DisplayMap dm;
    if (bg == 0 || !mui::displayMap(dm))
        return;
    const float left = -dm.vx / dm.vw * dm.fbW - dm.orgX, right = (dm.winW - dm.vx) / dm.vw * dm.fbW - dm.orgX;
    const float x0 = -dm.orgX, x1 = dm.fbW - dm.orgX, y0 = -dm.orgY, y1 = dm.fbH - dm.orgY;
    if (left >= x0 - 0.5f && right <= x1 + 0.5f)
        return;
    // The layer's full-size tiles (its bottom row is a shorter strip), cycled so the sides do not repeat
    // one tile.
    const int n =
        static_cast<int>((ps2ptr<::manager::SpriteMenuLayer>(bg)->state >> ::manager::kSpriteLayerPartCountShift) &
                         ::manager::kSpriteLayerPartCountMask);
    std::vector<std::uint32_t> tiles;
    float w = 0.0f, h = 0.0f;
    for (int j = 0; j < n; ++j) {
        const std::uint32_t e =
            ps2ptr<::manager::SpriteMenuLayer>(bg)->parts.addr + static_cast<std::uint32_t>(j) * 28u;
        float tw = 0.0f, th = 0.0f;
        mui::partSize(e, tw, th);
        if (tw * th > w * h + 0.5f) {
            tiles.clear();
            w = tw;
            h = th;
        }
        if (std::abs(tw - w) < 0.5f && std::abs(th - h) < 0.5f)
            tiles.push_back(e);
    }
    if (tiles.empty() || w < 1.0f || h < 1.0f)
        return;
    std::size_t k = 0;
    ++::manager::getSpriteBackend().sideReach;
    for (float y = y0; y < y1; y += h)
        for (int side = 0; side < 2; ++side)
            for (float x = side ? x1 : x0 - w; side ? x < right : x + w > left; x += side ? w : -w)
                mui::drawPart(tiles[k++ % tiles.size()], x + w * 0.5f, y + h * 0.5f, 1.0f, c);
    --::manager::getSpriteBackend().sideReach;
}

// The page arrow's picture: a white triangle pointing right, lit from the top and with a soft shadow down
// and right, as the menu's own cursor arrow is drawn; the triangle kPageArrowShapeW x kPageArrowShapeH texels
// in the middle of the texture. Made once.
constexpr int kPageArrowShapeW = 28, kPageArrowShapeH = 96, kPageArrowPad = 12;
constexpr int kPageArrowTexW = kPageArrowShapeW + 2 * kPageArrowPad,
              kPageArrowTexH = kPageArrowShapeH + 2 * kPageArrowPad;
inline bgfx::TextureHandle pageArrowTexture() {
    static bgfx::TextureHandle s_tex = BGFX_INVALID_HANDLE;
    if (bgfx::isValid(s_tex))
        return s_tex;
    constexpr int W = kPageArrowTexW, H = kPageArrowTexH;
    constexpr float sw = kPageArrowShapeW, sh = kPageArrowShapeH, pad = kPageArrowPad;
    auto inside = [&](float x, float y) {
        x -= pad;
        y -= pad;
        if (x < 0.0f || y < 0.0f || y > sh)
            return false;
        return x <= sw * (1.0f - std::abs(y - sh * 0.5f) / (sh * 0.5f));
    };
    constexpr int kSub = 4;
    auto cover = [&](float ox, float oy, int x, int y) {
        int n = 0;
        for (int j = 0; j < kSub; ++j)
            for (int i = 0; i < kSub; ++i)
                n += inside(x - ox + (i + 0.5f) / kSub, y - oy + (j + 0.5f) / kSub) ? 1 : 0;
        return static_cast<float>(n) / (kSub * kSub);
    };
    std::vector<float> cov(W * H), shade(W * H), tmp(W * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            cov[y * W + x] = cover(0.0f, 0.0f, x, y);
            shade[y * W + x] = cover(2.5f, 4.0f, x, y);
        }
    constexpr int kBlur = 2;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float t = 0.0f;
                for (int k = -kBlur; k <= kBlur; ++k)
                    t += shade[y * W + std::clamp(x + k, 0, W - 1)];
                tmp[y * W + x] = t / (2 * kBlur + 1);
            }
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                float t = 0.0f;
                for (int k = -kBlur; k <= kBlur; ++k)
                    t += tmp[std::clamp(y + k, 0, H - 1) * W + x];
                shade[y * W + x] = t / (2 * kBlur + 1);
            }
    }
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(W) * H * 4);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float c = cov[y * W + x], d = 0.55f * shade[y * W + x] * (1.0f - c), a = c + d;
            const float lit = 1.0f - 0.2f * std::clamp((y - pad) / sh, 0.0f, 1.0f);
            const float v = a > 0.0f ? c * lit / a : 0.0f;
            std::uint8_t* o = &rgba[(static_cast<std::size_t>(y) * W + x) * 4];
            o[0] = o[1] = o[2] = static_cast<std::uint8_t>(std::lround(255.0f * v));
            o[3] = static_cast<std::uint8_t>(std::lround(255.0f * std::clamp(a, 0.0f, 1.0f)));
        }
    s_tex = bgfx::createTexture2D(static_cast<std::uint16_t>(W), static_cast<std::uint16_t>(H), false, 1,
                                  bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP,
                                  bgfx::copy(rgba.data(), static_cast<std::uint32_t>(rgba.size())));
    return s_tex;
}

class Menu {
public:
    // ---- lifetime ----

    void open(std::uintptr_t obj, std::uintptr_t cls) {
        obj_ = obj;
        cls_ = static_cast<std::uint32_t>(cls);
        curLang() = menuLangIndex();
        const char* sysLang = mui::settingRaw("system_language");
        systemLanguageAtOpen() = sysLang ? sysLang : "";
        refreshTexturePacks();
        refreshSubtitleFonts();
        const std::uint32_t top = layer("OPTION_TOP");
        bg_ = layer("OPTION_BG");
        dl_ = top ? (ps2ptr<::manager::SpriteMenuLayer>(top)->state >> ::manager::kSpriteLayerPriorityShift) &
                        ::manager::kSpriteLayerPriorityMask
                  : 4u;
        cursor_ = part(top, "OPTIONS_MENU_CURSOR");
        bar_ = part(top, "OPTIONS_SLIDER_CAMCONTSPEED");
        thumb_ = part(top, "OPTIONS_SLIDER_CURSOR");
        sliderB_ = part(top, "OPTIONS_SLIDER_BRIGHTNESS");
        for (int k = 0; k < 16; ++k) {
            char n[32];
            std::snprintf(n, sizeof(n), "OPTION_BRIGHT_W%02d", k);
            notchOff_[k] = part(top, n);
            std::snprintf(n, sizeof(n), "OPTION_BRIGHT_C%02d", k);
            notchOn_[k] = part(top, n);
        }
        titleInk_ = mui::partInk(part(top, "OPTIONS_BRIGHTNESS"), 0xD0D0D0u);
        valueInk_ = mui::partInk(part(top, "OPTIONS_VIBE_ON"), 0xFFFFFFu);
        window_ = mui::windowParts(cls_);
        entered_ = false;
        bindings_ = false;
        capturing_ = false;
        dragging_ = -1;
        colAlpha_[0] = colAlpha_[1] = 1.0f;
        gridAlpha_ = 1.0f;
        pendingTab_ = -1;
        lastTicks_ = SDL_GetTicks();
        input_.poll(true);
        reportHeld_ = removeHeld_ = true;
        problemReportClose();
        updateOptionsClose();
        if (tab_ == kTabControlsP2 && !coopTabs())
            tab_ = 1;
        for (int t = 0; t < kTabs; ++t)
            if (sel_[t] < 0 || static_cast<std::size_t>(sel_[t]) >= entries().size() ||
                entries()[static_cast<std::size_t>(sel_[t])].tab != t)
                sel_[t] = firstOf(t, 0);
        ::kernel::platform::hostMenuOwnsMouse() = true;
    }

    // One frame while the menu is up; returns 1 to leave (back), 2 to leave and quit the caller (start).
    int frame() {
        curLang() = menuLangIndex();
        const float dt = tick();
        const mui::MenuInput in = input_.poll();
        animate(dt);
        hoverEdge_ = in.mouseValid && !popup_.isOpen() && !busyFlow() && !capturing_ ? edgeAt(in.mouseX, in.mouseY) : 0;
        int result = 0;
        const bool reportPressed = reportButtonPressed();
        const bool removePressed = removeButtonPressed();
        if (capturing_)
            captureInput();
        else if (problemReportIsOpen())
            problemReportInput(in);
        else if (updateOptionsIsOpen())
            updateOptionsInput(in);
        else if (popup_.isOpen())
            popup_.update(in);
        else if (FileChoiceFlow* busy = busyFlow())
            busy->update(in);
        else if (modsPageIsOpen())
            modsPageInput();
        else if (touchedit::state().open)
            touchEditInput(in);
        else if (bindings_)
            bindingsInput(in);
        else if (reportPressed && !entered_ && pendingTab_ < 0)
            problemReportOpen();
        else if (FileChoiceFlow* f = removePressed ? enteredFlow() : nullptr; f && f->canRemove())
            f->askRemove();
        else {
            publishItems();
            result = gridInput(in);
        }
        draw(1.0f);
        return result;
    }

    // While OPTION_BG fades out: the menu drawn, no input.
    void fading() {
        tick();
        draw(1.0f);
    }

    // Leaving: a capture still open is dropped.
    void close() {
        if (capturing_)
            endCapture();
    }

    std::uint32_t bgLayer() const { return bg_; }

private:
    // ---- sprite-menu lookups ----

    std::uint32_t layer(const char* name) const {
        const std::uintptr_t n = SpriteMenuGetLayerNoByHash(obj_, ::kernel::MakeStrHashValue(name));
        if (static_cast<std::int32_t>(n) < 0)
            return 0;
        return *ps2ptr<std::uint32_t>(cls_) + static_cast<std::uint32_t>(n) * 0x44u;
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

    // ---- state helpers ----

    float tick() {
        const Uint32 now = SDL_GetTicks();
        const float dt = std::min(0.1f, static_cast<float>(now - lastTicks_) / 1000.0f);
        lastTicks_ = now;
        return dt;
    }

    static int firstOf(int tab, int page) {
        int best = -1;
        for (std::size_t i = 0; i < entries().size(); ++i) {
            const Entry& e = entries()[i];
            if (e.tab != tab || pageOf(e) != page || e.locked)
                continue;
            if (best < 0 || e.col < entries()[best].col ||
                (e.col == entries()[best].col && e.row < entries()[best].row))
                best = static_cast<int>(i);
        }
        return best;
    }
    static int at(int tab, int page, int col, int row) {
        for (std::size_t i = 0; i < entries().size(); ++i) {
            const Entry& e = entries()[i];
            if (e.tab == tab && pageOf(e) == page && e.col == col && e.row % kRowsPerPage == row && !e.locked)
                return static_cast<int>(i);
        }
        return -1;
    }
    // The last row of a column on a page, -1 when it is empty.
    static int lastRow(int tab, int page, int col) {
        int r = -1;
        for (const Entry& e : entries())
            if (e.tab == tab && pageOf(e) == page && e.col == col && !e.locked)
                r = std::max(r, e.row % kRowsPerPage);
        return r;
    }
    static int pages(int tab) {
        int p = 0;
        for (const Entry& e : entries())
            if (e.tab == tab)
                p = std::max(p, pageOf(e) + 1);
        return p;
    }
    const Entry* selected() const {
        const int i = sel_[tab_];
        return i >= 0 ? &entries()[static_cast<std::size_t>(i)] : nullptr;
    }
    int page() const {
        const Entry* e = selected();
        return e ? pageOf(*e) : 0;
    }

    void animate(float dt) {
        const float rate = dt / 0.15f;
        const Entry* e = selected();
        for (int c = 0; c < 2; ++c) {
            const float target = (entered_ && e && e->col != c) ? 0.0f : 1.0f;
            colAlpha_[c] =
                target > colAlpha_[c] ? std::min(target, colAlpha_[c] + rate) : std::max(target, colAlpha_[c] - rate);
        }
        if (pendingTab_ >= 0) {
            gridAlpha_ -= rate;
            if (gridAlpha_ <= 0.0f) {
                gridAlpha_ = 0.0f;
                tab_ = pendingTab_;
                pendingTab_ = -1;
            }
        } else if (gridAlpha_ < 1.0f) {
            gridAlpha_ = std::min(1.0f, gridAlpha_ + rate);
        }
    }

    void changeTab(int d) {
        const int base = pendingTab_ >= 0 ? pendingTab_ : tab_;
        int order[kTabs];
        const int n = tabsShown(order);
        int at = 0;
        for (int k = 0; k < n; ++k)
            if (order[k] == base)
                at = k;
        pendingTab_ = order[(at + d + n) % n];
        entered_ = false;
        dragging_ = -1;
        mui::playSound("SeList_cursor");
    }
    void gotoTab(int t) {
        if (t == tab_ && pendingTab_ < 0)
            return;
        pendingTab_ = t;
        entered_ = false;
        dragging_ = -1;
        mui::playSound("SeList_cursor");
    }

    void select(int i) {
        if (i < 0 || i == sel_[tab_])
            return;
        sel_[tab_] = i;
        mui::playSound("SeList_cursor");
    }

    void step(const Entry& e, int dir) {
        if (!enabled(e))
            return;
        int v = get(e);
        int n = v;
        do {
            n += dir * stepV(e);
        } while (n >= minV(e) && n <= maxV(e) && !choiceOk(e, n));
        if (n < minV(e) || n > maxV(e) || n == v)
            return;
        set(e, n);
        mui::playSound("SeList_cursor");
    }

    // A dim entry can be entered to read its info panel (which says why it is dim); its value stays.
    void enter() {
        const Entry* e = selected();
        if (!e)
            return;
        mui::playSound("SeList_decide");
        if (e->kind == Kind::Sub && std::strcmp(e->name, "title_mods") == 0) {
            // The pause menu's Options too: its restart would end the game unsaved, so the page never asks here.
            modsPageOpen(nullptr, false);
            return;
        }
        if (e->kind == Kind::Sub && std::strcmp(e->name, "title_check_now") == 0) {
            if (enabled(*e))
                updateOptionsOpen();
            else
                entered_ = true;
            return;
        }
        if (e->kind == Kind::Sub && std::strcmp(e->name, "title_touch_layout") == 0) {
            if (enabled(*e)) {
                touchedit::open();
                showBackground(false);
            } else {
                entered_ = true;
            }
            return;
        }
        if (e->kind == Kind::Sub) {
            bindings_ = true;
            bindPlayer_ = tabPlayer(tab_);
            bindRow_ = 0;
            bindCol_ = 0;
            bindPage_ = 0;
            return;
        }
        entered_ = true;
    }

    // Edit Layout shows the picture behind the menu: the menu's own background goes while it is up.
    void showBackground(bool on) {
        SpriteMenuSetDispFlag(obj_, SpriteMenuGetLayerNoByHash(obj_, ::kernel::MakeStrHashValue("OPTION_BG")), on);
    }
    void touchEditInput(const mui::MenuInput& in) {
        if (!touchedit::input(in))
            return;
        touchedit::close();
        showBackground(true);
    }

    void askRestore() {
        std::string q = fill(tr("restore_q"), "tab", tr(tabKey(tab_)));
        if (tab_ == 1 || tab_ == 2 || tab_ == kTabControlsP2)
            q += " " + tr("restore_custom_kept");
        const int t = tab_;
        popup_.open(q, tr("popup_yes"), tr("popup_no"), [t](bool yes) {
            if (!yes)
                return;
            for (const Entry& e : entries())
                if (e.tab == t)
                    reset(e);
        });
    }

    // ---- input ----

    // Select, or P on the keyboard: "Report a Problem".
    bool reportButtonPressed() {
        const std::uint16_t script = static_cast<std::uint16_t>(
            ::aom::dbg::padScriptHeld() | (::kernel::hostPadPress().ticks != 0 ? ::kernel::hostPadPress().bits : 0));
        SDL_GameController* const pad = mui::menuController();
        const bool held = (script & ::kernel::PadButton::SELECT) != 0 || mui::inputHeld(SDL_SCANCODE_P) ||
                          (pad != nullptr && ::kernel::padclaim::button(pad, SDL_CONTROLLER_BUTTON_BACK));
        const bool pressed = held && !reportHeld_;
        reportHeld_ = held;
        return pressed && problemReportOn();
    }

    // Remove, on the entered Texture Pack or Subtitle Font: Square, or on the keyboard Delete (X where Delete goes back).
    static std::uint32_t removeKey() {
        return ::kernel::platform::menuBackKey() == SDL_SCANCODE_DELETE ? SDL_SCANCODE_X : SDL_SCANCODE_DELETE;
    }
    bool removeButtonPressed() {
        const std::uint16_t bits = static_cast<std::uint16_t>(
            ::aom::dbg::padScriptHeld() | (::kernel::hostPadPress().ticks != 0 ? ::kernel::hostPadPress().bits : 0) |
            ::kernel::touchpad::heldBits());
        SDL_GameController* const pad = mui::menuController();
        const bool held = (bits & ::kernel::PadButton::SQUARE) != 0 || mui::inputHeld(removeKey()) ||
                          (pad != nullptr && ::kernel::padclaim::button(pad, SDL_CONTROLLER_BUTTON_X));
        const bool pressed = held && !removeHeld_;
        removeHeld_ = held;
        return pressed;
    }
    // The entered entry's Add from File and Remove; nullptr: it has none.
    FileChoiceFlow* enteredFlow() {
        const Entry* e = selected();
        if (!entered_ || pendingTab_ >= 0 || !e)
            return nullptr;
        return std::strcmp(e->name, "title_texture_pack") == 0    ? static_cast<FileChoiceFlow*>(&texturePacks_)
               : std::strcmp(e->name, "title_subtitle_font") == 0 ? &subtitleFonts_
                                                                  : nullptr;
    }
    // The one with a popup up or work under way.
    FileChoiceFlow* busyFlow() {
        return texturePacks_.active()    ? static_cast<FileChoiceFlow*>(&texturePacks_)
               : subtitleFonts_.active() ? &subtitleFonts_
                                         : nullptr;
    }

    int gridInput(const mui::MenuInput& in) {
        if (in.start) {
            mui::playSound("SeList_cancel");
            return 2;
        }
        if (pendingTab_ >= 0)
            return 0;
        const Entry* e = selected();
        // Mouse: hover selects, a click enters (or picks a choice, an arrow, a bar position), a drag moves a bar.
        if (in.mouseValid) {
            if (dragging_ >= 0 && in.mouseDown) {
                barFromMouse(entries()[static_cast<std::size_t>(dragging_)], in.mouseX);
            } else {
                dragging_ = -1;
            }
            if (in.mousePressed) {
                if (const int hit = entered_ ? -1 : hitTab(in.mouseX, in.mouseY); hit >= 0) {
                    gotoTab(hit);
                    return 0;
                }
                if (const int dir = hitEdge(in.mouseX, in.mouseY); dir != 0) {
                    turnPage(dir);
                    return 0;
                }
                for (const mui::LegendHit& h : legendHits_)
                    if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1)
                        return legendAction(h.action);
                const int hit = hitEntry(in.mouseX, in.mouseY);
                if (hit >= 0) {
                    const Entry& he = entries()[static_cast<std::size_t>(hit)];
                    if (hit != sel_[tab_]) {
                        entered_ = false;
                        select(hit);
                    }
                    if (!entered_)
                        enter();
                    if (entered_ && enabled(he))
                        clickValue(he, in.mouseX, in.mouseY);
                    return 0;
                }
                if (entered_) {
                    entered_ = false;
                    mui::playSound("SeList_cancel");
                }
                return 0;
            }
            if (in.mouseMoved && !entered_ && dragging_ < 0) {
                const int hit = hitEntry(in.mouseX, in.mouseY);
                if (hit >= 0)
                    select(hit);
            }
        }
        if (entered_ && e) {
            if (FileChoiceFlow* f = in.restore ? enteredFlow() : nullptr) {
                f->add();
                return 0;
            }
            if (in.left)
                step(*e, -1);
            if (in.right)
                step(*e, 1);
            if (in.confirm) {
                entered_ = false;
                mui::playSound("SeList_decide");
            } else if (in.back) {
                entered_ = false;
                mui::playSound("SeList_cancel");
            }
            return 0;
        }
        if (in.tabPrev)
            changeTab(-1);
        else if (in.tabNext)
            changeTab(1);
        else if (in.restore)
            askRestore();
        else if (in.back) {
            mui::playSound("SeList_cancel");
            return 1;
        } else if (in.confirm)
            enter();
        else if (e && (in.up || in.down))
            moveVertical(*e, in.up ? -1 : 1);
        else if (e && (in.left || in.right))
            moveHorizontal(*e, in.left ? -1 : 1);
        return 0;
    }

    int legendAction(mui::LegendAction a) {
        switch (a) {
        case mui::LegendAction::Confirm:
            if (entered_) {
                entered_ = false;
                mui::playSound("SeList_decide");
            } else {
                enter();
            }
            return 0;
        case mui::LegendAction::Back:
            if (entered_) {
                entered_ = false;
                mui::playSound("SeList_cancel");
                return 0;
            }
            mui::playSound("SeList_cancel");
            return 1;
        case mui::LegendAction::Restore:
            if (FileChoiceFlow* f = enteredFlow())
                f->add();
            else
                askRestore();
            return 0;
        case mui::LegendAction::Remove:
            if (FileChoiceFlow* f = enteredFlow(); f && f->canRemove())
                f->askRemove();
            return 0;
        case mui::LegendAction::Tabs:
            changeTab(1);
            return 0;
        case mui::LegendAction::Custom:
            if (!entered_)
                problemReportOpen();
            return 0;
        default:
            return 0;
        }
    }

    // An empty or locked slot in a column (Controls P2's Back Button) is stepped over.
    void moveVertical(const Entry& e, int d) {
        for (int r = e.row % kRowsPerPage + d; r >= 0 && r < kRowsPerPage; r += d) {
            const int i = at(tab_, pageOf(e), e.col, r);
            if (i >= 0) {
                select(i);
                return;
            }
        }
    }
    void moveHorizontal(const Entry& e, int d) {
        const int other = e.col + d;
        if (other < 0 || other > 1) {
            turnPage(d);
            return;
        }
        const int last = lastRow(tab_, pageOf(e), other);
        if (last < 0) {  // the facing column is empty on this page
            turnPage(d);
            return;
        }
        int r = std::min(e.row % kRowsPerPage, last);
        while (r > 0 && at(tab_, pageOf(e), other, r) < 0)
            --r;
        select(at(tab_, pageOf(e), other, r));
    }
    // Right past the right column is the next page, left past the left column the previous one; the
    // cursor lands in the facing column on the same row.
    void turnPage(int d) {
        const Entry* e = selected();
        const int p = (e ? pageOf(*e) : 0) + d;
        if (p < 0 || p >= pages(tab_))
            return;
        const int col = d > 0 ? 0 : 1;
        const int row = e ? e->row % kRowsPerPage : 0;
        int i = -1;
        const int last = lastRow(tab_, p, col);
        if (last >= 0)
            i = at(tab_, p, col, std::min(row, last));
        if (i < 0)
            i = firstOf(tab_, p);
        entered_ = false;
        select(i);
    }

    // ---- mouse geometry ----

    int hitEntry(float x, float y) const {
        const int p = page();
        for (std::size_t i = 0; i < entries().size(); ++i) {
            const Entry& e = entries()[i];
            if (e.tab != tab_ || pageOf(e) != p || e.locked)
                continue;
            if (entered_ && selected() && e.col != selected()->col)
                continue;
            const float x0 = kColX[e.col] - 14.0f, ty = titleY(e);
            if (x >= x0 && x <= kColX[e.col] + kColW && y >= ty - 11.0f && y <= ty + kValueDy + 11.0f)
                return static_cast<int>(i);
        }
        return -1;
    }
    // What a finger can press on the page, for the on-screen touch pad to leave to the menu.
    void publishItems() const {
        namespace tp = ::kernel::touchpad;
        for (const Entry& e : entries())
            if (e.tab == tab_ && pageOf(e) == page() && !e.locked)
                tp::menuItem(kColX[e.col] - 14.0f, titleY(e) - 11.0f, kColX[e.col] + kColW,
                             titleY(e) + kValueDy + 11.0f);
        int order[kTabs];
        for (int k = 0, n = tabsShown(order); k < n; ++k)
            tp::menuItem(tabX(order[k]) - tabHalfW_[order[k]], kTabY - 11.0f, tabX(order[k]) + tabHalfW_[order[k]],
                         kTabY + 11.0f);
        for (int d = -1; d <= 1; d += 2)
            if (d < 0 ? page() > 0 : page() + 1 < pages(tab_))
                publishEdge(d);
    }
    void publishEdge(int d) const {
        const float w = kPageArrowShapeW * 0.5f * pageArrowScale() + 8.0f,
                    h = kPageArrowShapeH * 0.5f * pageArrowScale() + 8.0f;
        ::kernel::touchpad::menuItem(edgeX(d) - w, edgeY() - h, edgeX(d) + w, edgeY() + h);
    }
    float tabX(int t) const { return tabCentres_[t]; }
    int hitTab(float x, float y) const {
        if (std::abs(y - kTabY) > 11.0f)
            return -1;
        int order[kTabs];
        const int n = tabsShown(order);
        for (int k = 0; k < n; ++k)
            if (std::abs(x - tabX(order[k])) <= tabHalfW_[order[k]])
                return order[k];
        return -1;
    }
    // The page arrows: slender, about three cursor arrows tall (the cursor's ink is ~6.4 high), centred on
    // the columns a small gap past their content (the left column's cursor, the right column's right edge),
    // inside the 4:3 frame.
    static constexpr float kPageArrowH = 20.0f, kPageArrowGap = 10.0f;
    static float pageArrowScale() { return kPageArrowH / kPageArrowShapeH; }
    float edgeX(int d) const {
        const float hw = kPageArrowShapeW * 0.5f * pageArrowScale();
        return d < 0 ? kColX[0] - 14.0f - kPageArrowGap - hw : kColX[1] + kColW + kPageArrowGap + hw;
    }
    float edgeY() const { return (kRow0 + kRow0 + kRowPitch * (kRowsPerPage - 1) + kValueDy) * 0.5f; }
    // -1 / 1: the left / right arrow's box holds x, y.
    int edgeAt(float x, float y) const {
        const float u = pageArrowScale();
        if (std::abs(y - edgeY()) > kPageArrowShapeH * 0.5f * u + 8.0f)
            return 0;
        const float half = kPageArrowShapeW * 0.5f * u + 8.0f;
        if (std::abs(x - edgeX(-1)) < half)
            return -1;
        if (std::abs(x - edgeX(1)) < half)
            return 1;
        return 0;
    }
    int hitEdge(float x, float y) const {
        const int d = edgeAt(x, y), p = page();
        return (d < 0 && p > 0) || (d > 0 && p + 1 < pages(tab_)) ? d : 0;
    }
    // A page arrow pointing d (-1 left, 1 right); under the mouse it is full and a little larger, else it
    // pulses.
    void drawPageArrow(int d, float alpha, const mui::DrawCtx& c) const {
        const bgfx::TextureHandle t = pageArrowTexture();
        if (!bgfx::isValid(t))
            return;
        const bool hot = hoverEdge_ == d;
        const float phase = static_cast<float>(SDL_GetTicks() % 1400u) / 1400.0f * 6.2831853f;
        const float a = hot ? 1.0f : 0.7f + 0.3f * (0.5f + 0.5f * std::cos(phase));
        const float u = pageArrowScale() * (hot ? 1.1f : 1.0f);
        const float cx = edgeX(d), cy = edgeY();
        const float hw = kPageArrowTexW * 0.5f * u, hh = kPageArrowTexH * 0.5f * u;
        mui::drawTexture(t, cx - hw, cy - hh, cx + hw, cy + hh, alpha * a, c, d < 0);
    }

    // A slider is centred in its column, as the Arrows value is: a level bar with its number, or Brightness's
    // squares, whose first square's centre is barLeft + 5.
    float barLeft(const Entry& e) const {
        const float mid = kColX[e.col] + kColW * 0.5f;
        if (levelBar(e))
            return mid - (barWidth() + kLevelNumGap + levelNumW(e)) * 0.5f;
        return mid - notchPitch() * static_cast<float>(kBrightSquares - 1) * 0.5f - 5.0f;
    }
    // The choices keep their kChoiceW pitch, the row centred on the slider's centre line.
    float choiceLeft(const Entry& e) const {
        const std::string& last = e.labels[static_cast<std::size_t>(maxV(e))];
        const float w = isToken(last) ? mui::iconWidth(last.substr(1, last.size() - 2), 17.0f)
                                      : mui::textWidth(tr(last.c_str()), rowLine());
        const float span = kChoiceW * static_cast<float>(maxV(e)) + std::max(0.0f, w);
        return kColX[e.col] + kColW * 0.5f - span * 0.5f;
    }
    float barWidth() const {
        float w = 0, h = 0;
        mui::partSize(bar_, w, h);
        return w > 0.0f ? w : 112.0f;
    }
    void barFromMouse(const Entry& e, float x) {
        int v = 0;
        if (e.kind == Kind::Notches) {
            const int k = static_cast<int>(std::lround((x - barLeft(e) - 5.0f) / notchPitch()));
            v = std::clamp(k, 0, kBrightSquares - 1);
        } else {
            v = minV(e) + mui::levelValueAt(bar_, x - barLeft(e), steps(e)) * stepV(e);
        }
        if (v != get(e)) {
            set(e, v);
            mui::playSound("SeList_cursor");
        }
    }
    void clickValue(const Entry& e, float x, float y) {
        const float vy = titleY(e) + kValueDy;
        if (std::abs(y - vy) > 11.0f)
            return;
        switch (e.kind) {
        case Kind::Choice:
            for (int k = 0; k <= maxV(e); ++k) {
                const float cx = choiceLeft(e) + kChoiceW * static_cast<float>(k);
                if (x >= cx - 4.0f && x < cx + kChoiceW - 4.0f && choiceOk(e, k) && k != get(e)) {
                    set(e, k);
                    mui::playSound("SeList_cursor");
                }
            }
            break;
        case Kind::Arrows:
            if (x < kColX[e.col] + 24.0f)
                step(e, -1);
            else if (x > kColX[e.col] + kColW - 24.0f)
                step(e, 1);
            break;
        case Kind::Bar:
            if (!levelBar(e)) {
                if (x < kColX[e.col] + 24.0f)
                    step(e, -1);
                else if (x > kColX[e.col] + kColW - 24.0f)
                    step(e, 1);
                break;
            }
            dragging_ = static_cast<int>(&e - entries().data());
            barFromMouse(e, x);
            break;
        case Kind::Notches:
            dragging_ = static_cast<int>(&e - entries().data());
            barFromMouse(e, x);
            break;
        default:
            break;
        }
    }

    // ---- Bindings (kernel::bindings holds the layout; this is the screen) ----

    int bindRows() const { return bindPage_ == 0 ? kBindPage0 : kBindPage1; }
    int bindAction(int row) const { return kBindRows[(bindPage_ == 0 ? 0 : kBindPage0) + row]; }
    // Page 2's gamepad cells are the sticks and the stick buttons: shown, not rebindable.
    bool bindCellFixed(int col) const { return bindPage_ == 1 && col == 0; }
    float bindRowY(int r) const { return kBindHeadY + 28.0f + kBindPitch * static_cast<float>(r); }

    void bindingsInput(const mui::MenuInput& in) {
        if (in.back || in.start) {
            bindings_ = false;
            mui::playSound("SeList_cancel");
            return;
        }
        if (in.restore) {
            const int player = bindPlayer_;
            popup_.open(tr("restore_q_bindings"), tr("popup_yes"), tr("popup_no"), [player](bool yes) {
                if (yes)
                    kb::restoreOriginalBindings(player);
            });
            return;
        }
        for (int r = 0; r < bindRows(); ++r)
            ::kernel::touchpad::menuItem(kBindColX[1] - 14.0f, bindRowY(r) - kBindPitch * 0.5f, 270.0f,
                                         bindRowY(r) + kBindPitch * 0.5f);
        publishEdge(bindPage_ == 0 ? 1 : -1);
        if (in.mouseValid && (in.mousePressed || in.mouseMoved)) {
            if (in.mousePressed) {
                for (const mui::LegendHit& h : legendHits_)
                    if (in.mouseX >= h.x0 && in.mouseX <= h.x1 && in.mouseY >= h.y0 && in.mouseY <= h.y1) {
                        if (h.action == mui::LegendAction::Back) {
                            bindings_ = false;
                            mui::playSound("SeList_cancel");
                        } else if (h.action == mui::LegendAction::Confirm) {
                            beginBindCapture();
                        }
                        return;
                    }
                const int d = edgeAt(in.mouseX, in.mouseY);
                if ((d > 0 && bindPage_ == 0) || (d < 0 && bindPage_ == 1)) {
                    turnBindPage(d);
                    return;
                }
            }
            for (int r = 0; r < bindRows(); ++r)
                for (int k = 0; k < 2; ++k) {
                    const float x0 = kBindColX[k + 1] - 14.0f, x1 = k == 0 ? kBindColX[2] - 16.0f : 270.0f;
                    if (in.mouseX < x0 || in.mouseX > x1 || std::abs(in.mouseY - bindRowY(r)) > kBindPitch * 0.5f ||
                        bindCellFixed(k))
                        continue;
                    if (r != bindRow_ || k != bindCol_) {
                        bindRow_ = r;
                        bindCol_ = k;
                        mui::playSound("SeList_cursor");
                    }
                    if (in.mousePressed)
                        beginBindCapture();
                    return;
                }
        }
        if (in.confirm) {
            beginBindCapture();
        } else if (in.up && bindRow_ > 0) {
            --bindRow_;
            mui::playSound("SeList_cursor");
        } else if (in.down && bindRow_ + 1 < bindRows()) {
            ++bindRow_;
            mui::playSound("SeList_cursor");
        } else if (in.left || in.right) {
            const int c = bindCol_ + (in.left ? -1 : 1);
            if (c >= 0 && c <= 1 && !bindCellFixed(c)) {
                bindCol_ = c;
                mui::playSound("SeList_cursor");
            } else if (c > 1 && bindPage_ == 0) {
                turnBindPage(1);
            } else if (c < 1 && bindPage_ == 1) {
                turnBindPage(-1);
            }
        }
    }
    void turnBindPage(int d) {
        const int p = bindPage_ + d;
        if (p < 0 || p > 1)
            return;
        bindPage_ = p;
        bindCol_ = 1;
        bindRow_ = std::min(bindRow_, bindRows() - 1);
        mui::playSound("SeList_cursor");
    }

    // The "Press a button / key" popup. Keyboard and mouse stop reaching the game while it is open
    // (bindings::beginCapture); the pad column reads the pad's own buttons.
    void beginBindCapture() {
        if (bindCellFixed(bindCol_))
            return;
        mui::playSound("SeList_decide");
        capturing_ = true;
        capturePad_ = bindCol_ == 0;
        captureAction_ = bindAction(bindRow_);
        backHeldSince_ = 0;
        padPrev_ = ::kernel::getPadSystem().getWork(bindPlayer_).buttons | ::aom::dbg::padScriptHeld(bindPlayer_);
        kb::beginCapture();
    }
    void endCapture() {
        capturing_ = false;
        kb::cancelCapture();
    }
    void captureInput() {
        const std::uint32_t key = kb::takeCaptured();
        if (key == SDL_SCANCODE_ESCAPE) {
            endCapture();
            mui::playSound("SeList_cancel");
            return;
        }
        if (!capturePad_) {
            if (key == kb::kNone)
                return;
            if (kb::bindKey(captureAction_, key)) {
                endCapture();
                mui::playSound("SeList_decide");
            } else {
                kb::beginCapture();
                mui::playSound("SeList_cancel");  // a fixed key (Enter, Tab, Backspace, ...): refused
            }
            return;
        }
        if (key != kb::kNone)
            kb::beginCapture();  // the pad column takes pad buttons only
        const std::uint32_t cur =
            ::kernel::getPadSystem().getWork(bindPlayer_).buttons | ::aom::dbg::padScriptHeld(bindPlayer_);
        const std::uint32_t pressed = cur & ~padPrev_;
        padPrev_ = cur;
        const std::uint16_t back = ::kernel::platform::menuBackPadButton();
        const Uint32 now = SDL_GetTicks();
        if (pressed & back)
            backHeldSince_ = std::max<Uint32>(now, 1u);  // 0 means not held
        if (backHeldSince_ != 0) {
            if ((cur & back) == 0) {
                backHeldSince_ = 0;
                bindPadButton(back);  // a short press binds Back itself
                return;
            }
            if (now - backHeldSince_ >= kHoldToCancelMs) {
                endCapture();
                mui::playSound("SeList_cancel");
            }
            return;
        }
        const std::uint32_t other = pressed & ~static_cast<std::uint32_t>(back);
        if (other != 0)
            bindPadButton(static_cast<std::uint16_t>(other));
    }
    void bindPadButton(std::uint16_t padButtons) {
        const std::uint32_t bit = kb::padBitOfButton(padButtons);
        if (bit != 0xFFFFFFFFu && kb::bindPadSlot(captureAction_, bit, bindPlayer_)) {
            endCapture();
            mui::playSound("SeList_decide");
        } else {
            mui::playSound("SeList_cancel");  // Start / Select: refused
        }
    }

    // ---- drawing ----

    mui::DrawCtx ctx(float alpha) const {
        mui::DrawCtx c;
        c.dl = dl_;
        c.alpha = alpha * (bg_ ? std::clamp(ps2ptr<::manager::SpriteMenuLayer>(bg_)->fade, 0.0f, 1.0f) : 1.0f);
        c.window = window_;
        const std::uint32_t cur = cursor_;
        const std::uint32_t dl = dl_;
        const float base = c.alpha;
        c.cursor = [cur, dl, base](float x, float y, float a, bool flip, float scale) {
            mui::DrawCtx k;
            k.dl = dl;
            k.alpha = base;
            mui::drawPart(cur, x, y, a, k, flip ? -scale : scale, scale);
        };
        c.valueArrow = mui::valueTriangleFor(cur, dl, base);
        c.levelBar = bar_;
        return c;
    }

    void draw(float alpha) {
        mui::DrawCtx c = ctx(alpha);
        if (touchedit::state().open) {
            c.alpha = alpha;
            touchedit::draw(c, titleInk_, valueInk_);
            return;
        }
        if (c.alpha <= 0.0f)
            return;
        drawLayerSides(bg_, c);
        if (modsPageIsOpen()) {
            modsPageDraw(c, window_, valueInk_);
            return;
        }
        if (problemReportIsOpen()) {
            problemReportDraw(c);
            return;
        }
        if (updateOptionsIsOpen()) {
            updateOptionsDraw(c);
            return;
        }
        if (bindings_)
            drawBindings(c);
        else
            drawGrid(c);
        drawLegendLine(c);
        mui::DrawCtx over = c;
        over.windowBacked = true;
        popup_.draw(over, valueInk_, mui::popupBottomAbove(kLegendY));
        if (FileChoiceFlow* busy = busyFlow())
            busy->draw(over, valueInk_, mui::popupBottomAbove(kLegendY));
        if (capturing_)
            drawCapture(over);
    }

    void drawTabs(const mui::DrawCtx& c) {
        constexpr float kTabLine = ::manager::textRoleLine(::manager::TextRole::Title);
        float widths[kTabs], total = 0.0f;
        std::string names[kTabs];
        int order[kTabs];
        const int n = tabsShown(order);
        const float gap = n > 5 ? 12.0f : 22.0f;  // six tabs (co-op) fit the frame in French with the narrower gap
        for (int k = 0; k < n; ++k) {
            const int t = order[k];
            names[t] = tr(tabKey(t));
            widths[t] = std::max(0.0f, mui::textWidth(names[t], kTabLine));
            total += widths[t] + (k ? gap : 0.0f);
        }
        float x = -total * 0.5f;
        const int shown = pendingTab_ >= 0 ? pendingTab_ : tab_;
        for (int k = 0; k < n; ++k) {
            const int t = order[k];
            tabCentres_[t] = x + widths[t] * 0.5f;
            tabHalfW_[t] = widths[t] * 0.5f + gap * 0.5f;
            mui::drawText(names[t], x, kTabY, kTabLine, titleInk_, mui::Align::Left, t == shown ? 1.0f : 0.45f, c);
            x += widths[t] + gap;
        }
    }

    void drawGrid(const mui::DrawCtx& c) {
        drawTabs(c);
        const Entry* sel = selected();
        const int p = page();
        for (std::size_t i = 0; i < entries().size(); ++i) {
            const Entry& e = entries()[i];
            if (e.tab != tab_ || pageOf(e) != p)
                continue;
            const float a = gridAlpha_ * colAlpha_[e.col];
            if (a <= 0.0f)
                continue;
            drawEntry(e, a, &e == sel, c);
        }
        if (entered_ && sel)
            drawInfo(*sel, 1.0f - colAlpha_[1 - sel->col], c);
        if (!entered_) {
            if (p > 0)
                drawPageArrow(-1, gridAlpha_, c);
            if (p + 1 < pages(tab_))
                drawPageArrow(1, gridAlpha_, c);
        }
    }

    void drawEntry(const Entry& e, float a, bool isSel, const mui::DrawCtx& c) {
        const float x = kColX[e.col], ty = titleY(e), vy = ty + kValueDy;
        const bool on = enabled(e);
        const float dim = on ? 1.0f : 0.4f;
        const float title = (isSel ? 1.0f : 0.75f) * dim * a;
        mui::drawText(tr(e.name), x, ty, rowLine(), titleInk_, mui::Align::Left, title, c);
        if (isSel)
            mui::drawPart(cursor_, x - 9.0f, ty, a, c);
        const int v = get(e);
        const float lit = (entered_ && isSel ? 1.0f : 0.9f) * dim * a;
        switch (e.kind) {
        case Kind::Choice:
            for (int k = 0; k <= maxV(e); ++k) {
                const float cx = choiceLeft(e) + kChoiceW * static_cast<float>(k);
                const float ca = (k == v ? lit : 0.4f * dim * a) * (choiceOk(e, k) ? 1.0f : 0.5f);
                drawLabel(e.labels[static_cast<std::size_t>(k)], cx, vy, ca, c);
            }
            break;
        case Kind::Arrows:
            drawArrowsValue(e, v, vy, (entered_ && isSel ? 1.0f : 0.6f) * dim * a, lit, c);
            break;
        case Kind::Bar:
            if (!levelBar(e)) {
                drawArrowsValue(e, v, vy, (entered_ && isSel ? 1.0f : 0.6f) * dim * a, lit, c);
            } else {
                const float l = barLeft(e);
                mui::drawLevelBar(bar_, l, vy, steps(e), (v - minV(e)) / stepV(e), lit, lit * 0.3f, c);
                mui::drawText(format(e, v), l + barWidth() + kLevelNumGap, vy, rowLine(), valueInk_, mui::Align::Left,
                              lit, c);
            }
            break;
        case Kind::Notches:
            drawBrightness(e, v, vy, lit, c);
            break;
        case Kind::Sub:
            break;
        }
    }

    // A part's position in OPTION_TOP's layout, relative to OPTION_BRIGHT_C00 (the first square).
    float notchRelX(std::uint32_t entry) const {
        if (entry == 0 || notchOn_[0] == 0)
            return 0.0f;
        return ps2ptr<::manager::SpriteMenuPartsDef>(*ps2ptr<std::uint32_t>(entry))->posX -
               ps2ptr<::manager::SpriteMenuPartsDef>(*ps2ptr<std::uint32_t>(notchOn_[0]))->posX;
    }
    float notchRelY(std::uint32_t entry) const {
        if (entry == 0 || notchOn_[0] == 0)
            return 0.0f;
        return ps2ptr<::manager::SpriteMenuPartsDef>(*ps2ptr<std::uint32_t>(entry))->posY -
               ps2ptr<::manager::SpriteMenuPartsDef>(*ps2ptr<std::uint32_t>(notchOn_[0]))->posY;
    }
    // UPGRADED: options_ui -- 17 squares, the marker under the value's (the original's 16 put it on their edges)
    // OPTIONS_SLIDER_BRIGHTNESS's squares (C, then W over it, in the layer's draw order) at the original's pitch, one
    // more of the same art so each value 0..16 has its own; the ramp black to white even across the 17. The marker is
    // OPTIONS_SLIDER_CURSOR at the height spriteMenuCursorPos gives it.
    static constexpr int kBrightSquares = 17;
    void drawBrightness(const Entry& e, int v, float vy, float a, const mui::DrawCtx& c) const {
        const float ox = barLeft(e) + 5.0f, pitch = notchPitch();
        for (int k = 0; k < kBrightSquares; ++k) {
            const int art = std::min(k, 15);
            const float x = ox + pitch * static_cast<float>(k);
            const std::uint32_t g = static_cast<std::uint32_t>(std::lround(255.0 * k / (kBrightSquares - 1)));
            mui::DrawCtx t = c;
            t.tint = std::max(1u, (g << 16) | (g << 8) | g);
            mui::drawPart(notchOn_[15], x, vy + notchRelY(notchOn_[art]), a, t);
            mui::drawPart(notchOff_[art], x + notchRelX(notchOff_[art]) - notchRelX(notchOn_[art]),
                          vy + notchRelY(notchOff_[art]), a, c);
        }
        if (sliderB_ == 0 || thumb_ == 0)
            return;
        float x = 0, y = 0;
        thumbAt(sliderB_, ox + notchRelX(sliderB_), vy + notchRelY(sliderB_), 0.0f, x, y);
        mui::drawPart(thumb_, ox + pitch * static_cast<float>(std::clamp(v, 0, kBrightSquares - 1)), y, a, c);
    }

    // Where OPTIONS_SLIDER_CURSOR goes for the slider part `slider` drawn centred at cx, cy, at t (0..1) along
    // it, as spriteMenuCursorPos places a slider's cursor.
    void thumbAt(std::uint32_t slider, float cx, float cy, float t, float& outX, float& outY) const {
        outX = cx;
        outY = cy;
        if (slider == 0 || thumb_ == 0)
            return;
        auto F = [](std::uint32_t r, std::uint32_t off) { return *ps2ptr<float>(r + off); };
        const std::uint32_t s = *ps2ptr<std::uint32_t>(slider), k = *ps2ptr<std::uint32_t>(thumb_);
        float x = 0.0f, y = 0.0f;
        switch (static_cast<std::int32_t>(ps2ptr<::manager::SpriteMenuPartsDef>(s)->cursorSide)) {
        case 2:
            x += F(s, 36) * F(s, 52) * 0.5f + F(k, 52) * 0.5f * F(k, 36);
            break;
        case 0:
            y += -F(s, 40) * F(s, 56) * 0.5f - F(k, 56) * 0.5f * F(k, 40);
            break;
        case 3:
            y += F(s, 40) * F(s, 56) * 0.5f + F(k, 56) * 0.5f * F(k, 40);
            break;
        default:
            x += -F(s, 36) * F(s, 52) * 0.5f - F(k, 52) * 0.5f * F(k, 36);
            break;
        }
        x += F(s, 52) * t - F(s, 52) * 0.5f;
        outX = cx + x;
        outY = cy + y;
    }

    // A bar is the level bar (OPTIONS_SLIDER_CAMCONTSPEED, its value's number beside it), or with `arrows` one value
    // between side triangles.
    static bool levelBar(const Entry& e) {
        return e.kind == Kind::Bar && !e.arrows && steps(e) >= mui::kLevelArtBlocks;
    }
    // The widest of the bar's numbers, so the bar stays put as its value changes.
    static float levelNumW(const Entry& e) {
        float w = 0.0f;
        for (int v = minV(e); v <= maxV(e); v += stepV(e))
            w = std::max(w, mui::textWidth(format(e, v), rowLine()));
        return w;
    }
    static int steps(const Entry& e) { return (maxV(e) - minV(e)) / stepV(e) + 1; }
    float notchPitch() const {
        const float p = notchRelX(notchOn_[1]);
        return p > 0.0f ? p : 10.0f;
    }
    // One value centred in the column, a triangle each side (at alpha aa) where a step that way exists.
    void drawArrowsValue(const Entry& e, int v, float vy, float aa, float lit, const mui::DrawCtx& c) const {
        const float x = kColX[e.col];
        if (v > minV(e))
            c.valueArrow(x + 12.0f, vy, aa, true, 1.0f);
        if (v < maxV(e))
            c.valueArrow(x + kColW - 12.0f, vy, aa, false, 1.0f);
        // A language's name is drawn in that language's font.
        const std::string lang =
            std::strcmp(e.name, "title_language") == 0 ? std::string(kLangCodes[v]) : mui::menuTextLanguage();
        std::string text = format(e, v);
        if (v > 0 && std::strcmp(e.name, "title_texture_pack") == 0)
            text = shortName(text, kColW - 44.0f, rowLine());
        mui::drawText(text, x + kColW * 0.5f, vy, rowLine(), valueInk_, mui::Align::Centre, lit, c, lang);
    }

    void drawLabel(const std::string& l, float x, float y, float a, const mui::DrawCtx& c) const {
        if (isToken(l))
            mui::drawIcon(l.substr(1, l.size() - 2), x, y, 17.0f, a, c);
        else
            mui::drawText(tr(l.c_str()), x, y, rowLine(), valueInk_, mui::Align::Left, a, c);
    }

    // The entered entry's description, in the column the info panel takes over: each block as tall as its
    // text, at one line height.
    void drawInfo(const Entry& e, float a, const mui::DrawCtx& c) {
        if (a <= 0.0f)
            return;
        constexpr float kInfoLine = ::manager::textRoleLine(::manager::TextRole::Small), kGap = 4.0f, kSection = 10.0f;
        const float x = kColX[1 - e.col], w = kColW + 24.0f;
        float y = kRow0;
        mui::drawText(tr(e.name), x, y, ::manager::textRoleLine(::manager::TextRole::Title), titleInk_,
                      mui::Align::Left, a, c);
        y += 14.0f;
        y += mui::drawTextFlow(tr(e.desc), x, y, w, kInfoLine, valueInk_, a, c) + kSection;
        const int v = get(e);
        std::string line;
        if (!enabled(e))
            line = tr(e.dimLine ? e.dimLine : "info_needs_hd_text");
        else if (v < static_cast<int>(e.choiceDesc.size()))
            line = tr(e.choiceDesc[static_cast<std::size_t>(v)].c_str());
        else if (e.barLine && v == minV(e))
            line = tr(e.barLine);
        else if (e.kind != Kind::Sub)
            line = format(e, v);
        if (!line.empty())
            y += mui::drawTextFlow(line, x, y, w, kInfoLine, valueInk_, a, c) + kSection;
        auto infoLine = [&](const std::string& s) {
            if (!s.empty())
                y += mui::drawTextFlow(s, x, y, w, kInfoLine, valueInk_, a, c) + kGap;
        };
        if (e.kind != Kind::Sub) {
            const std::string def = format(e, std::max(minV(e), std::min(maxV(e), defaultOf(e))));
            infoLine(e.original ? fill(fill(tr("info_default"), "value", def), "tag", tr("info_tag_original"))
                                : fill(tr("info_default_plain"), "value", def));
        }
        if (e.perf)
            infoLine(fill(tr("info_performance"), "level", tr(e.perf)));
        if (e.restartFn && e.restartFn())
            infoLine(tr("info_applies_after_restart"));
        if (e.fact)
            infoLine(e.fact(v));
        if (e.sample && e.sampleH > 0.0f && enabled(e))
            mui::drawTextFlow(tr(e.sample), x, y + kGap, w, e.sampleH * static_cast<float>(v) / 100.0f, 0xFFFFFFu, a,
                              c);
    }

    void drawLegendLine(const mui::DrawCtx& c) {
        const std::string confirm = tr("legend_confirm"), back = tr("legend_back");
        std::vector<mui::LegendItem> items;
        const FileChoiceFlow* const busy = busyFlow();
        if (capturing_ || (busy && !busy->answerable())) {
            items.clear();
        } else if (popup_.isOpen() || busy) {
            items = {{mui::LegendAction::Confirm, confirm, {}}, {mui::LegendAction::Back, back, {}}};
        } else if (bindings_) {
            items = {{mui::LegendAction::Confirm, confirm, {}},
                     {mui::LegendAction::Back, back, {}},
                     {mui::LegendAction::Restore, tr("legend_restore_defaults"), {}}};
        } else if (entered_) {
            mui::LegendItem change{mui::LegendAction::Custom, tr("legend_change"), {}};
            if (mui::padShown())
                change.tokens = {"DPAD_LEFT", "DPAD_RIGHT"};
            else
                change.tokens = {"KEY:" + std::to_string(SDL_SCANCODE_LEFT),
                                 "KEY:" + std::to_string(SDL_SCANCODE_RIGHT)};
            items = {change, {mui::LegendAction::Confirm, confirm, {}}};
            if (const FileChoiceFlow* f = enteredFlow()) {
                items.push_back({mui::LegendAction::Restore, tr("mods_legend_add"), {}});
                if (f->canRemove())
                    items.push_back({mui::LegendAction::Remove,
                                     tr("texpack_legend_remove"),
                                     {mui::padShown() ? "SQUARE" : mui::inputToken(removeKey())}});
            }
            items.push_back({mui::LegendAction::Back, back, {}});
        } else {
            items = {{mui::LegendAction::Tabs, tr("legend_tabs"), {}},
                     {mui::LegendAction::Confirm, confirm, {}},
                     {mui::LegendAction::Back, back, {}},
                     {mui::LegendAction::Restore, tr("legend_restore_defaults"), {}}};
            if (problemReportOn())
                items.push_back({mui::LegendAction::Custom,
                                 tr("report_title"),
                                 {mui::padShown() ? "SELECT" : "KEY:" + std::to_string(SDL_SCANCODE_P)}});
        }
        legendHits_ = mui::drawLegend(items, kLegendY, valueInk_, c);
    }

    // A Bindings cell: its picture, or a text when it has none.
    void drawBindCell(const std::string& token, const std::string& text, float x, float y, float a,
                      const mui::DrawCtx& c) const {
        if (!token.empty() && mui::drawIcon(token, x, y, 17.0f, a, c) > 0.0f)
            return;
        mui::drawText(text, x, y, rowLine(), valueInk_, mui::Align::Left, a, c);
    }

    void drawBindings(const mui::DrawCtx& c) {
        const char* title = !coopTabs() ? "bind_title" : bindPlayer_ ? "bind_title_p2" : "bind_title_p1";
        mui::drawText(tr(title), 0.0f, kTabY, ::manager::textRoleLine(::manager::TextRole::Title), titleInk_,
                      mui::Align::Centre, 1.0f, c);
        const char* const heads[3] = {"bind_col_action", "bind_col_gamepad", "bind_col_keyboard_mouse"};
        for (int k = 0; k < 3; ++k)
            mui::drawText(tr(heads[k]), kBindColX[k], kBindHeadY, ::manager::textRoleLine(::manager::TextRole::Heading),
                          titleInk_, mui::Align::Left, 0.75f, c);
        for (int r = 0; r < bindRows(); ++r) {
            const int action = bindAction(r);
            const float y = bindRowY(r);
            const bool sel = r == bindRow_;
            mui::drawText(tr(bindRowKey(action)), kBindColX[0], y, rowLine(), valueInk_, mui::Align::Left,
                          sel ? 1.0f : 0.7f, c);
            for (int k = 0; k < 2; ++k) {
                const bool fixed = bindCellFixed(k);
                const bool on = sel && bindCol_ == k && !fixed;
                const float a = fixed ? 0.35f : on ? 1.0f : 0.6f;
                std::string token, text = tr("bind_unbound");
                if (k == 0 && !fixed) {
                    token = padBitToken(kb::playerPadSlot(action, bindPlayer_));
                } else if (k == 0) {
                    // L3 / R3: the pad's own picture of the button when it is not the PS2 one.
                    token = action == kb::kL3   ? padBitToken(kb::PadBit::L3)
                            : action == kb::kR3 ? padBitToken(kb::PadBit::R3)
                                                : std::string();
                    if (::manager::textmenu::padToken(token) == token)
                        token.clear();
                    text = action == kb::kL3     ? "L3"
                           : action == kb::kR3   ? "R3"
                           : action <= kb::kWalk ? tr("bind_left_stick")
                                                 : tr("bind_right_stick");
                } else {
                    token = mui::inputToken(kb::keyBinding(action));
                }
                drawBindCell(token, text, kBindColX[k + 1], y, a, c);
                if (on)
                    mui::drawPart(cursor_, kBindColX[k + 1] - 9.0f, y, 1.0f, c);
            }
        }
        drawPageArrow(bindPage_ == 0 ? 1 : -1, 1.0f, c);
    }

    void drawCapture(const mui::DrawCtx& c) const {
        const std::string action = tr(bindRowKey(captureAction_));
        const std::string cancel = capturePad_ ? fill(tr("bind_hold_to_cancel"), "button",
                                                      ::kernel::platform::backIsCircle() ? "{CIRCLE}" : "{TRIANGLE}")
                                               : fill(tr("bind_key_to_cancel"), "key", tr("key_esc"));
        // While the cancel button is down the hint pulses as a selected row does: it has to be held.
        float hintAlpha = 0.8f;
        if (backHeldSince_ != 0) {
            float fade = 1.0f;
            const float rest = mui::popupRowFades(c.window, 1, 0, &fade);
            hintAlpha = mui::selectedRowFade(fade, rest);
        }
        mui::drawPopup(fill(tr(capturePad_ ? "bind_press_button" : "bind_press_key"), "action", action),
                       {{cancel, mui::kPopupNoteLine, hintAlpha}}, -1, valueInk_, c, mui::popupBottomAbove(kLegendY));
    }

    std::uintptr_t obj_ = 0;
    std::uint32_t cls_ = 0, bg_ = 0, dl_ = 4;
    std::uint32_t cursor_ = 0, bar_ = 0, thumb_ = 0, sliderB_ = 0, notchOff_[16] = {}, notchOn_[16] = {};
    mui::WindowParts window_;
    std::uint32_t titleInk_ = 0xD0D0D0u, valueInk_ = 0xFFFFFFu;
    int tab_ = 0, pendingTab_ = -1;
    int sel_[kTabs] = {-1, -1, -1, -1, -1, -1};
    bool entered_ = false, bindings_ = false;
    bool reportHeld_ = true;  // Select / P last frame
    bool removeHeld_ = true;  // Square / Delete last frame
    int bindRow_ = 0, bindCol_ = 0, bindPage_ = 0, bindPlayer_ = 0;
    bool capturing_ = false, capturePad_ = false;
    int captureAction_ = 0;
    std::uint32_t padPrev_ = 0;
    Uint32 backHeldSince_ = 0;
    int dragging_ = -1;
    int hoverEdge_ = 0;
    float colAlpha_[2] = {1.0f, 1.0f}, gridAlpha_ = 1.0f;
    float tabCentres_[kTabs] = {}, tabHalfW_[kTabs] = {};
    Uint32 lastTicks_ = 0;
    mui::MenuInputReader input_;
    mui::YesNoPopup popup_;
    TexturePackFlow texturePacks_;
    SubtitleFontFlow subtitleFonts_;
    std::vector<mui::LegendHit> legendHits_;
};

inline Menu& menu() {
    static Menu m;
    return m;
}

}  // namespace optionsUi

// options_ui: on unless set to 0.
// Name invented: not in the binary
inline bool optionsUiEnabled() {
    const char* v = ::kernel::platform::setting("AOM_OPTIONS_UI");
    return !(v && std::strcmp(v, "0") == 0);
}

// optionFlagInit's first block: the original entries' defaults for Restore Defaults.
// Name invented: not in the binary
inline void optionsUiNoteDefaults() {
    if (optionsUi::haveBootDefaults())
        return;
    std::memcpy(optionsUi::bootDefaults().data(), _optionWorkPtr(0), sizeof(std::int32_t) * 34);
    optionsUi::haveBootDefaults() = true;
}

inline bool bootFirstStartActive();  // boot_screens_backend.h
inline uint32_t bootFirstStartStep(std::uintptr_t obj, std::uintptr_t cls, std::uint32_t* work);  // same

// optionMenuScript's step with options_ui: work[3] 1 sets up (OPTION_BG shown, OPTION_TOP never), 2 runs the
// menu, 3 waits for OPTION_BG's fade-out; returns 1 when the script should end, as optionMenuStateMachine.
// Leaving is the original's leave(): the setters written, and on Start the caller's quit word (work[7]) set as
// optionTopPadEvent sets it. The first-start screen (boot_screens_backend.h) borrows the object at boot.
// Name invented: not in the binary
inline uint32_t optionsUiStep(std::uintptr_t obj, std::uintptr_t cls, std::uint32_t* work) {
    using ::kernel::ps2mem::ps2ptr;
    if (bootFirstStartActive())
        return bootFirstStartStep(obj, cls, work);
    optionsUi::Menu& m = optionsUi::menu();
    std::uint8_t* const o = reinterpret_cast<std::uint8_t*>(obj);
    auto layerOf = [&](const char* name) { return SpriteMenuGetLayerNoByHash(obj, ::kernel::MakeStrHashValue(name)); };
    static Uint32 s_leaveAt = 0;
    static menuFade::Clock s_openClock, s_leaveClock;
    static float s_leaveFrom = 1.0f;
    // Leaving: the setters written and the quit word set, then OPTION_BG hidden for its fade-out.
    auto leave = [&]() {
        SpriteMenuSetDispFlag(obj, layerOf("OPTION_BG"), 0);
        work[3] = 3;
        s_leaveAt = SDL_GetTicks();
    };
    switch (work[3]) {
    case 1:
        ::manager::SpriteMenuSetLayerPriorityAllLayer(static_cast<int32_t>(obj), 4);
        ::manager::SpriteMenuSetLayerPriority(o, static_cast<int>(layerOf("OPTION_BG")), 3u);
        SpriteMenuSetDispFlag(obj, layerOf("OPTION_BG"), 1);
        m.open(obj, cls);
        work[3] = 2;
        s_openClock.start();
        return 0;
    case 2: {
        menuFadeOptionsIn(m.bgLayer(), s_openClock);
        const int r = m.frame();
        if (r != 0) {
            m.close();
            optionWorkWriteToSetters();
            if (r == 2 && work[7] != 0)
                *ps2ptr<std::uint32_t>(work[7]) = 1;
            if (::kernel::platform::menuFade() && m.bgLayer() != 0) {
                s_leaveClock.start();
                s_leaveFrom = std::clamp(ps2ptr<::manager::SpriteMenuLayer>(m.bgLayer())->fade, 0.0f, 1.0f);
                work[3] = 4;
            } else {
                leave();
            }
        }
        return 0;
    }
    case 4:
        // menu_fade: the menu drawn while OPTION_BG fades out, before the game hides it.
        if (menuFadeOptionsOut(m.bgLayer(), s_leaveClock, s_leaveFrom))
            leave();
        m.fading();
        return 0;
    case 3: {
        m.fading();
        const std::uint32_t bg = m.bgLayer();
        const bool faded =
            bg == 0 || (ps2ptr<::manager::SpriteMenuLayer>(bg)->state & ::manager::kSpriteLayerStateMask) == 0;
        if (!faded && SDL_GetTicks() - s_leaveAt < 2000u)
            return 0;
        ::kernel::platform::hostMenuOwnsMouse() = false;
        work[3] = 0;
        return 1;
    }
    default:
        return 0;
    }
}

}  // namespace gamecore
