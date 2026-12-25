#pragma once
// Photo mode's panel (PC feature, setting photo_mode): one fitted
// window in the screen's bottom-right quarter, laid out as the user's panel mockup, with the tabs Camera / Colour /
// Lens / Scene, two rows of two entries a page, and the button legend along the bottom. Built from the Options menu's
// pieces (options_ui_backend.h): its entry kinds and value text, its tab and entry inks and alphas, the cursor and
// level-bar parts of OPTION_TOP, its page arrow and its legend. In play no SPRITE_OPTION object exists, so the parts are
// read from the menu's resident definition (as initScriptSpriteMenuObj walks it) and drawn through part records of our
// own. Zoom and Camera Speed drive the photo camera; the image pass (link/bridges/photo_view.h,
// aom_photoImageFromPanel) reads Roll, the Colour and Lens values and the aspect ratio.
#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/pad/pad.h"
#include "../../kernel/platform/photo_camera_backend.h"
#include "../../manager/input/menu_back_button_backend.h"
#include "../../manager/sprite/menu_widgets_backend.h"
#include "../../manager/sprite/script_sprite_rec_struct.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"
#include "controller_alert_backend.h"
#include "options_ui_backend.h"

extern "C" int32_t sheetFsLanguageCode;

namespace kernel::photo_save {
inline bool request(int size);  // kernel/render/photo_save_backend.h
}

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;
namespace photoPanel {

namespace mui = ::manager::menuui;
namespace ou = optionsUi;
namespace PB = ::kernel::PadButton;
using ::kernel::ps2mem::ps2ptr;

enum Value : int {
    kZoom,
    kRoll,
    kSpeed,
    kAspect,
    kExposure,
    kContrast,
    kSaturation,
    kTemperature,
    kTint,
    kFilter,
    kBloom,
    kFog,
    kDof,
    kFocus,
    kVignette,
    kGrain,
    kHud,
    kWander,
    kAgro,
    kColossus,
    kSize,
    kPreset,
    kValueCount
};

inline std::array<int, kValueCount>& values() {
    static std::array<int, kValueCount> v{};
    return v;
}
template <int I> int getV() {
    return values()[I];
}
template <int I> void setV(int v) {
    values()[I] = v;
}

constexpr int kTabs = 4, kPerPage = 4;
inline const char* const kTabKeys[kTabs] = {"photo_tab_camera", "photo_tab_colour", "photo_tab_lens",
                                            "photo_tab_scene"};

// How an entry's value is drawn: the Options level bar, a centre line (two-way controls, neutral in the middle), one
// value between side triangles, or a pair of choices.
enum class Widget { Level, Centre, Arrows, Choice };

struct Item {
    int value;
    ou::Entry e;
    Widget w = Widget::Level;
    bool sign = false;      // its number shown with + and minus
    float mul = 1.0f;       // the number shown per stored step
    int mark = -1;          // a level bar's step marked underneath (100%)
    bool fastHold = false;  // a held change speeds up
};

template <int I> Item level(const char* name, int lo, int hi, int step, int def, const char* fmt, int mark = -1) {
    Item it{I, {}};
    it.e.name = name;
    it.e.kind = ou::Kind::Bar;
    it.e.lo = lo;
    it.e.hi = hi;
    it.e.step = step;
    it.e.def = def;
    it.e.fmt = fmt;
    it.e.getFn = &getV<I>;
    it.e.setFn = &setV<I>;
    it.mark = mark;
    return it;
}
// A two-way control of 21 steps, -10..10, neutral 0; step k shows k * mul.
template <int I> Item centre(const char* name, float mul, const char* fmt) {
    Item it = level<I>(name, -10, 10, 1, 0, fmt);
    it.w = Widget::Centre;
    it.sign = true;
    it.mul = mul;
    return it;
}
template <int I> Item list(const char* name, Widget w, std::vector<std::string> labels, int def) {
    Item it{I, {}};
    it.e.name = name;
    it.e.kind = w == Widget::Choice ? ou::Kind::Choice : ou::Kind::Arrows;
    it.e.labels = std::move(labels);
    it.e.def = def;
    it.e.getFn = &getV<I>;
    it.e.setFn = &setV<I>;
    it.w = w;
    return it;
}
inline Item roll() {
    Item it = level<kRoll>("photo_roll", -90, 90, 1, 0, "fmt_degrees");
    it.w = Widget::Arrows;
    it.sign = true;
    it.fastHold = true;
    return it;
}
inline Item focus() {
    Item it = level<kFocus>("photo_focus", 0, 0, 1, 5, "photo_fmt_metres");
    it.e.values = {"1", "2", "3", "5", "8", "12", "20", "30", "50", "80", "120", ""};
    it.e.labels.assign(it.e.values.size(), std::string());
    it.e.labels.back() = "\xE2\x88\x9E";  // infinity
    return it;
}
// HOST CHOICE: Zoom magnifies the frozen camera's view, 1x as it opened; 0.1 a step up to 1x, 0.2 up to 2x, 0.5 up to
// 4x, each step 11-25% more than the last.
constexpr float kZoomSteps[] = {0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.2f, 1.4f,
                                1.6f, 1.8f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f};
constexpr int kZoomCount = static_cast<int>(std::size(kZoomSteps)), kZoomOne = 5;
inline Item zoom() {
    Item it = level<kZoom>("photo_zoom", 0, 0, 1, kZoomOne, "fmt_times", kZoomOne);
    for (const float z : kZoomSteps) {
        char b[8];
        std::snprintf(b, sizeof b, "%.1f", static_cast<double>(z));
        it.e.values.emplace_back(b);
    }
    return it;
}
// The Zoom step nearest to magnification `z`, by ratio.
inline int zoomStep(float z) {
    int best = kZoomOne;
    float bestD = 1e30f;
    for (int k = 0; z > 0.0f && k < kZoomCount; ++k) {
        const float d = std::fabs(std::log(kZoomSteps[k] / z));
        if (d < bestD) {
            bestD = d;
            best = k;
        }
    }
    return best;
}
// Camera Speed: Slow, Normal, Fast between triangles, the same setting L3 cycles (the user's, 2026-12-01).
inline const char* const kSpeedKeys[] = {"photo_speed_slow", "photo_speed_normal", "photo_speed_fast"};
constexpr int kSpeedCount = static_cast<int>(std::size(kSpeedKeys)), kSpeedNormal = 1;
inline Item speed() {
    return list<kSpeed>("title_camera_speed", Widget::Arrows, {kSpeedKeys[0], kSpeedKeys[1], kSpeedKeys[2]},
                        kSpeedNormal);
}

// ---- filters added by mods (gamecore/ui/mod_photo_backend.h fills them) ----

// The game's own filters, Filter values 0..kBuiltinFilters - 1; a mod's follow in the order they were added.
constexpr int kBuiltinFilters = 6;
inline const char* const kBuiltinFilterIds[kBuiltinFilters] = {
    "none", "black_and_white", "sepia", "high_contrast", "warm", "cold"};
constexpr int kLangs = 6;  // en fr de it es ja, ou::curLang()'s order

// A mod's filter: one of the game's filters with the Colour tab's controls on top of the player's own.
struct ModFilter {
    std::string owner, id;
    std::array<std::string, kLangs> name;  // empty: the English one
    int base = 0;
    float exposureEv = 0.0f, contrast = 1.0f, saturation = 1.0f, temperature = 0.0f, tint = 0.0f;
};
struct ModContent {
    std::vector<ModFilter> filters;
    unsigned gen = 0;  // bumped on every change; the open panel re-reads its lists
};
inline ModContent& modContent() {
    static ModContent m;
    return m;
}
// The mod filter shown at Filter value v, or nullptr.
inline const ModFilter* modFilterAt(int v) {
    const std::vector<ModFilter>& f = modContent().filters;
    const int i = v - kBuiltinFilters;
    return i >= 0 && i < static_cast<int>(f.size()) ? &f[static_cast<std::size_t>(i)] : nullptr;
}
inline std::string modFilterKey(const ModFilter& f) {
    return f.owner + "/" + f.id;
}
// The Filter value of a mod filter "<mod>/<id>", or -1.
inline int modFilterValue(const std::string& key) {
    const std::vector<ModFilter>& f = modContent().filters;
    for (std::size_t i = 0; i < f.size(); ++i)
        if (modFilterKey(f[i]) == key)
            return kBuiltinFilters + static_cast<int>(i);
    return -1;
}
inline std::string modName(const std::array<std::string, kLangs>& n) {
    const int l = ou::curLang();
    return l >= 0 && l < kLangs && !n[static_cast<std::size_t>(l)].empty() ? n[static_cast<std::size_t>(l)] : n[0];
}

// Each tab's entries in page order, two to a row, the panel mockup's.
// The Filter entry's labels grow by one for each mod filter (syncModFilters).
inline std::vector<Item>* tabItemsAll() {
    static const std::vector<std::string> kOffOn = {"choice_off", "choice_on"};
    static std::vector<Item> s[kTabs] = {
        {zoom(), roll(), speed(),
         list<kAspect>("photo_aspect", Widget::Arrows,
                       {"photo_screen", "16:9", "4:3", "3:2", "1:1", "4:5", "9:16", "1.85:1", "2.39:1"}, 0)},
        {centre<kExposure>("photo_exposure", 0.2f, "photo_fmt_ev"),
         level<kContrast>("photo_contrast", 0, 200, 10, 100, "fmt_percent", 10),
         level<kSaturation>("photo_saturation", 0, 200, 10, 100, "fmt_percent", 10),
         centre<kTemperature>("photo_temperature", 10.0f, nullptr), centre<kTint>("photo_tint", 10.0f, nullptr),
         list<kFilter>("photo_filter", Widget::Arrows,
                       {"photo_none", "photo_filter_bw", "photo_filter_sepia", "photo_filter_contrast",
                        "photo_filter_warm", "photo_filter_cold"},
                       0)},
        {level<kBloom>("photo_bloom", 0, 200, 10, 100, "fmt_percent", 10),
         level<kFog>("photo_fog", 0, 200, 10, 100, "fmt_percent", 10),
         list<kDof>("photo_dof", Widget::Choice, kOffOn, 0), focus(),
         level<kVignette>("photo_vignette", 0, 100, 10, 0, "fmt_percent"),
         level<kGrain>("photo_grain", 0, 100, 10, 0, "fmt_percent")},
        {list<kHud>("photo_hud", Widget::Choice, kOffOn, 0), list<kWander>("photo_wander", Widget::Choice, kOffOn, 1),
         list<kAgro>("ng_agro", Widget::Choice, kOffOn, 1),
         list<kColossus>("photo_colossus", Widget::Choice, kOffOn, 1),
         list<kSize>("photo_size", Widget::Arrows, {"photo_screen", "2\xC3\x97", "4\xC3\x97"}, 0),
         list<kPreset>("photo_preset", Widget::Arrows, {"photo_none"}, 0)},
    };
    return s;
}
inline const std::vector<Item>& tabItems(int t) {
    return tabItemsAll()[t];
}
// The Filter entry's labels: the game's filters, then a placeholder per mod filter (valueText names it); a value past
// the list falls back to None.
inline void syncModFilters() {
    for (Item& it : tabItemsAll()[1])
        if (it.value == kFilter) {
            it.e.labels.resize(static_cast<std::size_t>(kBuiltinFilters));
            it.e.labels.resize(static_cast<std::size_t>(kBuiltinFilters) + modContent().filters.size(),
                               std::string("photo_none"));
            if (values()[kFilter] >= static_cast<int>(it.e.labels.size()))
                values()[kFilter] = 0;
        }
}

// A shown number: at most two decimals, trailing zeros dropped.
inline std::string number(float n) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", static_cast<double>(n));
    std::string s = b;
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    return s == "-0" ? "0" : s;
}
// An entry's value as text: the Options format, or a signed number in the entry's format.
inline std::string valueText(const Item& it, int v) {
    if (it.value == kFilter && v >= kBuiltinFilters) {
        const ModFilter* f = modFilterAt(v);
        return f != nullptr ? modName(f->name) : ou::tr("photo_none");
    }
    if (!it.sign)
        return ou::format(it.e, v);
    static const std::string kMinus = "\xE2\x88\x92";
    std::string s = number(std::fabs(static_cast<float>(v) * it.mul));
    if (v > 0)
        s = "+" + s;
    else if (v < 0)
        s = (mui::textWidth(kMinus, ou::rowLine()) > 0.0f ? kMinus : std::string("-")) + s;
    return it.e.fmt ? ou::fill(ou::tr(it.e.fmt), "n", s) : s;
}

// What the camera reads from the panel: the magnification of the frozen camera's view.
inline float zoomFactor() {
    return kZoomSteps[std::clamp(values()[kZoom], 0, kZoomCount - 1)];
}
// The frozen camera's view angle in degrees (0 unknown), which a version 1 preset's Field of View is read against.
inline float& openedViewDeg() {
    static float d = 0.0f;
    return d;
}
inline float speedScale() {
    return std::exp2(static_cast<float>(values()[kSpeed] - 2));
}

// ---- presets ----

// HOST CHOICE: a preset keeps every value but the hiding toggles (HUD, Wander, Agro, Colossus) and the Preset entry;
// the camera's place is not a panel value. Each preset is one settings line,
//   photo_preset_<n> = version=2; number=<k>; zoom=5; roll=0; ...
// shown as "Preset <k>" in the menu's language (name=<text> in place of number= is shown as written). Missing fields
// load at their defaults and are not written back; unknown fields and versions are read for the fields they share.
// Version 1 kept fov=<degrees> in place of zoom: with no zoom= it loads as the Zoom step nearest that angle against the
// frozen camera's own, as the Field of View showed it, and is written back as it was until the preset is overwritten.
// A mod filter is saved as filter_mod=<mod>/<id> beside its place in the list, and loads as None while that mod's
// filter is not there. Mods' presets (mod_photo_backend.h) follow the player's in the list; they can be loaded and
// saved as new, never overwritten or deleted, and are never written to the settings.
constexpr int kMaxPresets = 20, kPresetVersion = 2;
constexpr const char* kPresetPrefix = "photo_preset_";
struct PresetField {
    int value;
    const char* key;
};
inline constexpr PresetField kPresetFields[] = {
    {kZoom, "zoom"},         {kRoll, "roll"},         {kSpeed, "speed"},           {kAspect, "aspect"},
    {kExposure, "exposure"}, {kContrast, "contrast"}, {kSaturation, "saturation"}, {kTemperature, "temperature"},
    {kTint, "tint"},         {kFilter, "filter"},     {kBloom, "bloom"},           {kFog, "fog"},
    {kDof, "dof"},           {kFocus, "focus"},       {kVignette, "vignette"},     {kGrain, "grain"},
    {kSize, "size"},
};

struct Preset {
    int number = 0;
    std::string name;
    std::array<int, kValueCount> v{};
    std::array<bool, kValueCount> has{};
    std::string filterMod;  // "<mod>/<id>" when the filter is a mod's
    int fovDeg = 0;         // a version 1 preset's fov=, degrees; 0 none
    bool fromMod = false;
    std::string owner, id;                  // a mod's preset
    std::array<std::string, kLangs> names;  // a mod's preset's name; empty: the English one
};
// The list the Preset entry shows: the player's, then the mods'.
inline std::vector<Preset>& presets() {
    static std::vector<Preset> p;
    return p;
}
// Every mod's presets, in the order they were added.
inline std::vector<Preset>& modPresets() {
    static std::vector<Preset> p;
    return p;
}
inline int playerPresetCount() {
    return static_cast<int>(
        std::count_if(presets().begin(), presets().end(), [](const Preset& p) { return !p.fromMod; }));
}

inline const Item* itemOf(int value) {
    for (int t = 0; t < kTabs; ++t)
        for (const Item& it : tabItems(t))
            if (it.value == value)
                return &it;
    return nullptr;
}

inline std::string presetName(int i) {
    const Preset& p = presets()[static_cast<std::size_t>(i)];
    if (p.fromMod)
        return modName(p.names);
    return p.name.empty() ? ou::fill(ou::tr("photo_preset_name"), "n", std::to_string(p.number)) : p.name;
}

inline std::string encodePreset(const Preset& p) {
    std::string s = "version=" + std::to_string(kPresetVersion);
    s += p.name.empty() ? "; number=" + std::to_string(p.number) : "; name=" + p.name;
    for (const PresetField& f : kPresetFields)
        if (p.has[static_cast<std::size_t>(f.value)])
            s += std::string("; ") + f.key + "=" + std::to_string(p.v[static_cast<std::size_t>(f.value)]);
        else if (f.value == kZoom && p.fovDeg > 0)
            s += "; fov=" + std::to_string(p.fovDeg);
    if (!p.filterMod.empty())
        s += "; filter_mod=" + p.filterMod;
    return s;
}

inline Preset decodePreset(const std::string& text) {
    Preset p;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t end = std::min(text.find(';', at), text.size());
        const std::string field = ::kernel::platform::SettingsBackend::trim(text.substr(at, end - at));
        at = end + 1;
        const std::size_t eq = field.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string k = ::kernel::platform::SettingsBackend::trim(field.substr(0, eq));
        const std::string v = ::kernel::platform::SettingsBackend::trim(field.substr(eq + 1));
        if (k == "name") {
            p.name = v;
            continue;
        }
        if (k == "filter_mod") {
            p.filterMod = v;
            continue;
        }
        char* stop = nullptr;
        const long n = std::strtol(v.c_str(), &stop, 10);
        if (v.empty() || *stop != '\0')
            continue;
        if (k == "number")
            p.number = static_cast<int>(n);
        if (k == "fov")
            p.fovDeg = static_cast<int>(n);
        for (const PresetField& f : kPresetFields)
            if (k == f.key) {
                p.v[static_cast<std::size_t>(f.value)] = static_cast<int>(n);
                p.has[static_cast<std::size_t>(f.value)] = true;
            }
    }
    return p;
}

// The smallest "Preset <k>" number no preset uses.
inline int freePresetNumber() {
    for (int k = 1;; ++k)
        if (std::none_of(presets().begin(), presets().end(),
                         [k](const Preset& p) { return p.name.empty() && p.number == k; }))
            return k;
}

// The presets in the settings, in photo_preset_<n> order, at most kMaxPresets; then the mods'.
inline void readPresets() {
    ::kernel::platform::SettingsBackend& sb = ::kernel::platform::SettingsBackend::get();
    std::vector<std::pair<long, std::string>> lines;
    const std::size_t plen = std::strlen(kPresetPrefix);
    for (const auto& kv : sb.values)
        if (kv.first.compare(0, plen, kPresetPrefix) == 0)
            lines.emplace_back(std::strtol(kv.first.c_str() + plen, nullptr, 10), kv.second);
    std::sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    presets().clear();
    for (const auto& l : lines) {
        if (static_cast<int>(presets().size()) >= kMaxPresets)
            break;
        Preset p = decodePreset(l.second);
        if (p.name.empty() && p.number <= 0)
            p.number = freePresetNumber();
        presets().push_back(p);
    }
    presets().insert(presets().end(), modPresets().begin(), modPresets().end());
}

// The player's presets written as photo_preset_1.. in order; lines past the last are removed.
inline void writePresets() {
    const int count = playerPresetCount();
    ::kernel::platform::SettingsBackend& sb = ::kernel::platform::SettingsBackend::get();
    std::vector<std::string> stale;
    const std::size_t plen = std::strlen(kPresetPrefix);
    for (const auto& kv : sb.values)
        if (kv.first.compare(0, plen, kPresetPrefix) == 0 &&
            std::strtol(kv.first.c_str() + plen, nullptr, 10) > static_cast<long>(count))
            stale.push_back(kv.first);
    for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
        const std::string key = kPresetPrefix + std::to_string(i + 1);
        const std::string line = encodePreset(presets()[i]);
        const char* old = sb.familyValue(key);
        if (old == nullptr || line != old)
            sb.save(key.c_str(), line);
    }
    for (const std::string& k : stale)
        sb.erase(k.c_str());
}

inline Preset capturePreset() {
    Preset p;
    for (const PresetField& f : kPresetFields) {
        p.v[static_cast<std::size_t>(f.value)] = values()[f.value];
        p.has[static_cast<std::size_t>(f.value)] = true;
    }
    if (const ModFilter* mf = modFilterAt(values()[kFilter]))
        p.filterMod = modFilterKey(*mf);
    return p;
}

// Every stored value at once, each kept inside its entry's range and steps; a missing one at its default, a version 1
// preset's Zoom from its Field of View.
inline void applyPreset(const Preset& p) {
    for (const PresetField& f : kPresetFields) {
        const Item* it = itemOf(f.value);
        if (it == nullptr)
            continue;
        const std::size_t i = static_cast<std::size_t>(f.value);
        const int lo = ou::minV(it->e), hi = ou::maxV(it->e), step = ou::stepV(it->e);
        int v = p.has[i] ? p.v[i] : it->e.def;
        if (!p.has[i] && f.value == kZoom && p.fovDeg > 0 && openedViewDeg() > 0.0f) {
            constexpr float kHalfDegToRad = 3.14159265f / 360.0f;
            v = zoomStep(std::tan(openedViewDeg() * kHalfDegToRad) /
                         std::tan(static_cast<float>(p.fovDeg) * kHalfDegToRad));
        }
        v = std::clamp(v, lo, hi);
        v = lo + (v - lo) / step * step;
        values()[f.value] = v;
    }
    if (!p.filterMod.empty()) {
        const int v = modFilterValue(p.filterMod);
        values()[kFilter] = v >= 0 ? v : 0;
        if (v < 0)
            SDL_Log("[photo-panel] preset's filter %s is not loaded: None", p.filterMod.c_str());
    } else if (values()[kFilter] >= kBuiltinFilters) {
        values()[kFilter] = 0;
    }
}

// ---- the Options menu's parts, from SPRITE_OPTION's definition ----

struct Art {
    bool tried = false;
    std::uint32_t cursor = 0, bar = 0, titlePart = 0, valuePart = 0;
    mui::WindowParts window;
    std::uint32_t dl = 4;
    std::uint32_t titleInk = 0xD0D0D0u, valueInk = 0xFFFFFFu;
};

// A part param of our own (SpriteMenuPartsParam, 28 bytes) for part definition `rec`, as the menu's create fills
// one: no texture yet (SpriteMenuSetSpriteObjectParam takes it from the definition's sheet), fade 1, the part's alpha.
inline std::uint32_t partParam(std::uint32_t rec) {
    static const std::uintptr_t s_pool = ::kernel::ps2mem::createPartition(32u * 28u, 0x10);
    static int s_used = 0;
    if (rec == 0 || s_used >= 32)
        return 0;
    const std::uint32_t e = static_cast<std::uint32_t>(s_pool) + static_cast<std::uint32_t>(s_used++) * 28u;
    ::manager::SpriteMenuPartsParam* const p = ps2ptr<::manager::SpriteMenuPartsParam>(e);
    std::memset(p, 0, sizeof(*p));
    p->partsDef = rec;
    p->fade = 1.0f;
    p->alpha = ps2ptr<::manager::SpriteMenuPartsDef>(rec)->colorA;
    p->menuFlags = 0x40100000u;
    return e;
}

inline Art& art() {
    static Art a;
    if (a.tried)
        return a;
    a.tried = true;
    namespace xi = ::kernel::xff_import;
    const std::uint32_t at = xi::resolveImport("ScriptSpriteMenuObjDef_SPRITE_OPTION");
    const std::uint32_t def = at != 0 ? xi::rd32(at) : 0u;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    auto ref = [&](std::uint32_t where, std::uint32_t off) -> std::uint32_t {
        const std::uint32_t b = xi::rd32(where) & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t o = b ? xi::rd32(where - b) : 0u;
        return (o != 0 && o != undef) ? xi::rd32(o + off) : 0u;
    };
    std::uint32_t layers = 0;
    int layerCount = 0;
    if (def != 0) {
        const std::uint32_t langRef = def + static_cast<std::uint32_t>(::sheetFsLanguageCode) * 4u;
        layers = ref(langRef, 16);
        layerCount = static_cast<int>(ref(langRef, 12));
        a.dl = ps2ptr<::manager::ScriptSpriteMenuObjDef>(def)->layerIndex & 0xfu;
    }
    static const std::uint32_t kWindow[9] = {0x9a568d80u, 0xdbdc597fu, 0xc3fd5ad6u, 0x9a568d79u, 0xdbdc5978u,
                                             0xc3fd5acfu, 0x9a568d6eu, 0xdbdc596du, 0xc3fd5ac4u};  // MAKEWINDOW_TL.._BR
    const std::uint32_t top = ::kernel::MakeStrHashValue("OPTION_TOP");
    const std::uint32_t want[4] = {
        ::kernel::MakeStrHashValue("OPTIONS_MENU_CURSOR"), ::kernel::MakeStrHashValue("OPTIONS_SLIDER_CAMCONTSPEED"),
        ::kernel::MakeStrHashValue("OPTIONS_BRIGHTNESS"), ::kernel::MakeStrHashValue("OPTIONS_VIBE_ON")};
    std::uint32_t found[4] = {}, win[9] = {};
    for (int i = 0; i < layerCount && i < 256; ++i) {
        const std::uint32_t rec = layers + static_cast<std::uint32_t>(i) * 24u;
        const std::uint32_t parts = ref(rec, 16);
        const int n = static_cast<int>(ref(rec, 12));
        const bool isTop = ps2ptr<::manager::SpriteMenuLayerDef>(rec)->hash == top;
        std::uint32_t layerWin[9] = {};
        for (int j = 0; j < n && j < 1024; ++j) {
            const std::uint32_t p = parts + static_cast<std::uint32_t>(j) * 128u;
            const std::uint32_t h = ps2ptr<::manager::SpriteMenuPartsDef>(p)->hash;
            for (int k = 0; k < 4; ++k)
                if (isTop && h == want[k] && found[k] == 0)
                    found[k] = p;
            for (int k = 0; k < 9; ++k)
                if (h == kWindow[k] && layerWin[k] == 0)
                    layerWin[k] = p;
        }
        if (win[0] == 0 && std::all_of(std::begin(layerWin), std::end(layerWin), [](std::uint32_t v) { return v; }))
            std::copy(std::begin(layerWin), std::end(layerWin), std::begin(win));
    }
    a.cursor = partParam(found[0]);
    a.bar = partParam(found[1]);
    a.titlePart = partParam(found[2]);
    a.valuePart = partParam(found[3]);
    if (win[0] != 0)
        for (int k = 0; k < 9; ++k)
            a.window.e[k] = partParam(win[k]);
    if (!a.window.ok() && controllerAlert::menuClass() != 0)
        a.window = mui::windowParts(controllerAlert::menuClass());
    a.titleInk = mui::partInk(a.titlePart, 0xD0D0D0u);
    a.valueInk = mui::partInk(a.valuePart, 0xFFFFFFu);
    SDL_Log("[photo-panel] SPRITE_OPTION def 0x%08x, %d layers, dl %u: cursor %s, level bar %s, window %s (%s)", def,
            layerCount, a.dl, a.cursor ? "found" : "missing", a.bar ? "found" : "missing",
            a.window.ok() ? "found" : "missing", win[0] != 0 ? "the menu's" : "the controller alert's");
    return a;
}

// ---- state ----

struct State {
    bool preview = false, entered = false;
    int tab = 0, pendingTab = -1;
    int sel[kTabs] = {};
    float gridAlpha = 1.0f;
    std::uint16_t was = 0;
    std::uint16_t repeatBit = 0;
    Uint32 repeatAt = 0, repeatSince = 0, lastTicks = 0;
    // The Preset entry, entered: 0 chooses the preset, 1 chooses what to do with it.
    int presetStage = 0, presetAction = 0;
    const char* notice = nullptr;  // "Preset saved" and the like, shown from noticeAt
    Uint32 noticeAt = 0;
    unsigned modGen = 0;  // modContent().gen the lists were read at
};
inline State& state() {
    static State s;
    return s;
}

// Photo mode opened on a camera of view angle `viewDeg` (degrees; 0 when unknown): every value at its default, the
// Camera tab's first entry.
inline void open(float viewDeg) {
    State& s = state();
    s = State{};
    s.lastTicks = SDL_GetTicks();
    for (int t = 0; t < kTabs; ++t)
        for (const Item& it : tabItems(t))
            values()[it.value] = it.e.def;
    openedViewDeg() = viewDeg;
    s.was = 0xffffu;  // a button still down from before counts as held
    syncModFilters();
    readPresets();
    s.modGen = modContent().gen;
    SDL_Log("[photo-panel] open: %d preset(s); values %s", static_cast<int>(presets().size()),
            encodePreset(capturePreset()).c_str());
    art();
}

// ---- the Preset entry ----

enum PresetAction : int { kLoad, kSaveNew, kOverwrite, kDelete };
inline const char* const kPresetActionKeys[] = {"photo_preset_load", "photo_preset_save_new", "photo_preset_overwrite",
                                                "photo_preset_delete"};

// What the chosen preset offers: Save as New while there is room, the rest for a saved preset; a mod's preset is
// only loaded or saved as new.
inline std::vector<int> presetActions() {
    std::vector<int> a;
    const int sel = values()[kPreset];
    const bool saved = sel > 0 && sel <= static_cast<int>(presets().size()), room = playerPresetCount() < kMaxPresets;
    const bool mine = saved && !presets()[static_cast<std::size_t>(sel - 1)].fromMod;
    if (saved)
        a.push_back(kLoad);
    if (room)
        a.push_back(kSaveNew);
    if (mine) {
        a.push_back(kOverwrite);
        a.push_back(kDelete);
    }
    return a;
}

inline void notice(const char* key) {
    state().notice = key;
    state().noticeAt = SDL_GetTicks();
}

inline void runPresetAction(int action) {
    int& sel = values()[kPreset];
    std::vector<Preset>& ps = presets();
    switch (action) {
    case kLoad:
        applyPreset(ps[static_cast<std::size_t>(sel - 1)]);
        notice("photo_preset_loaded");
        SDL_Log("[photo-panel] values now %s", encodePreset(capturePreset()).c_str());
        break;
    case kSaveNew: {
        Preset p = capturePreset();
        p.number = freePresetNumber();
        const int at = playerPresetCount();
        ps.insert(ps.begin() + at, p);
        sel = at + 1;
        writePresets();
        notice("photo_preset_saved");
        break;
    }
    case kOverwrite: {
        Preset& p = ps[static_cast<std::size_t>(sel - 1)];
        const Preset c = capturePreset();
        p.v = c.v;
        p.has = c.has;
        writePresets();
        notice("photo_preset_saved");
        break;
    }
    case kDelete:
        ps.erase(ps.begin() + (sel - 1));
        sel = std::min(sel, static_cast<int>(ps.size()));
        writePresets();
        notice("photo_preset_deleted");
        break;
    }
    SDL_Log("[photo-panel] preset %s: %d preset(s), %s chosen", kPresetActionKeys[action], static_cast<int>(ps.size()),
            sel > 0 ? encodePreset(ps[static_cast<std::size_t>(sel - 1)]).c_str() : "none");
}

// The Preset entry while entered: Left / Right choose the preset (None and the saved ones), Confirm offers what to do
// with it, Left / Right choose that, Confirm does it and goes back to the preset; Back goes back a step.
inline void presetInput(std::uint16_t press, int d) {
    State& s = state();
    const bool back = (press & ::kernel::platform::menuBackPadButton()) != 0;
    int& sel = values()[kPreset];
    if (s.presetStage == 0) {
        if (back) {
            s.entered = false;
        } else if ((press & PB::CROSS) != 0) {
            if (!presetActions().empty()) {
                s.presetStage = 1;
                s.presetAction = 0;
            }
        } else if (d != 0) {
            const int to = std::clamp(sel + d, 0, static_cast<int>(presets().size()));
            if (to != sel) {
                sel = to;
                SDL_Log("[photo-panel] preset chosen: %s", to > 0 ? presetName(to - 1).c_str() : "none");
            }
        }
        return;
    }
    const std::vector<int> acts = presetActions();
    if (back || acts.empty()) {
        s.presetStage = 0;
    } else if ((press & PB::CROSS) != 0) {
        runPresetAction(acts[static_cast<std::size_t>(std::min(s.presetAction, static_cast<int>(acts.size()) - 1))]);
        s.presetStage = 0;
    } else if (d != 0) {
        s.presetAction = std::clamp(s.presetAction + d, 0, static_cast<int>(acts.size()) - 1);
    }
}

inline int pageOf(int k) {
    return k / kPerPage;
}
inline int colOf(int k) {
    return k % 2;
}
inline int rowOf(int k) {
    return (k % kPerPage) / 2;
}
inline int pages(int t) {
    return (static_cast<int>(tabItems(t).size()) + kPerPage - 1) / kPerPage;
}
// The entry at page p, row r, column c, or the page's last entry before it; -1 when the page is empty.
inline int landing(int t, int p, int c, int r) {
    const int n = static_cast<int>(tabItems(t).size());
    const int k = std::min(p * kPerPage + r * 2 + c, n - 1);
    return k >= p * kPerPage ? k : -1;
}

// ---- input ----

// HOST CHOICE: a held D-pad direction repeats; held a second, a fastHold entry then moves kFastSteps a repeat.
constexpr Uint32 kRepeatDelayMs = 400, kRepeatMs = 80, kFastAfterMs = 1000;
constexpr int kFastSteps = 5;

inline void moveH(int d) {
    State& s = state();
    const int t = s.tab, k = s.sel[t];
    const int p = pageOf(k), c = colOf(k), r = rowOf(k);
    const int n = static_cast<int>(tabItems(t).size());
    int to = -1;
    if (c + d >= 0 && c + d <= 1 && p * kPerPage + r * 2 + c + d < n)
        to = p * kPerPage + r * 2 + c + d;
    else if (p + d >= 0 && p + d < pages(t))
        to = landing(t, p + d, d > 0 ? 0 : 1, r);
    if (to >= 0)
        s.sel[t] = to;
}
inline void moveV(int d) {
    State& s = state();
    const int t = s.tab, k = s.sel[t];
    const int r = rowOf(k) + d;
    if (r < 0 || r > 1)
        return;
    const int to = pageOf(k) * kPerPage + r * 2 + colOf(k);
    if (to < static_cast<int>(tabItems(t).size()))
        s.sel[t] = to;
}
inline void changeTab(int d) {
    State& s = state();
    const int base = s.pendingTab >= 0 ? s.pendingTab : s.tab;
    s.pendingTab = (base + d + kTabs) % kTabs;
    s.entered = false;
}

// Once a display frame while photo mode is open: `held` is the opener's buttons (PadButton bits, set = down). The
// D-pad chooses (as in Options: Confirm enters an entry, Left / Right then change it, Confirm or Back leaves), L1 / R1
// change tab, Triangle shows and hides the panel, L3 cycles Camera Speed. The sticks and L2 / R2 stay the camera's.
inline void input(std::uint16_t held) {
    State& s = state();
    if (s.modGen != modContent().gen) {
        // A mod was turned on, off or reloaded while open: its filters and presets come and go.
        s.modGen = modContent().gen;
        syncModFilters();
        readPresets();
        values()[kPreset] = std::min(values()[kPreset], static_cast<int>(presets().size()));
        s.presetStage = 0;
    }
    const Uint32 now = SDL_GetTicks();
    const float dt = std::min(0.1f, static_cast<float>(now - s.lastTicks) / 1000.0f);
    s.lastTicks = now;
    const float rate = dt / 0.15f;  // Options' column fade
    if (s.pendingTab >= 0) {
        s.gridAlpha -= rate;
        if (s.gridAlpha <= 0.0f) {
            s.gridAlpha = 0.0f;
            s.tab = s.pendingTab;
            s.pendingTab = -1;
        }
    } else if (s.gridAlpha < 1.0f) {
        s.gridAlpha = std::min(1.0f, s.gridAlpha + rate);
    }
    std::uint16_t press = static_cast<std::uint16_t>(held & ~s.was);
    s.was = held;
    constexpr std::uint16_t kDirs = PB::UP | PB::DOWN | PB::LEFT | PB::RIGHT;
    bool held1s = false;
    if ((press & kDirs) != 0) {
        s.repeatBit = static_cast<std::uint16_t>(press & kDirs);
        s.repeatAt = now + kRepeatDelayMs;
        s.repeatSince = now;
    } else if (s.repeatBit != 0 && (held & s.repeatBit) == s.repeatBit && now >= s.repeatAt) {
        press = static_cast<std::uint16_t>(press | s.repeatBit);
        s.repeatAt = now + kRepeatMs;
        held1s = now - s.repeatSince >= kFastAfterMs;
    } else if ((held & s.repeatBit) != s.repeatBit) {
        s.repeatBit = 0;
    }
    if ((press & PB::SQUARE) != 0 && !s.entered)
        ::kernel::photo_save::request(values()[kSize]);
    if ((press & PB::L3) != 0) {
        values()[kSpeed] = (std::clamp(values()[kSpeed], 0, kSpeedCount - 1) + 1) % kSpeedCount;
        SDL_Log("[photo-panel] L3: camera speed %s", kSpeedKeys[values()[kSpeed]]);
    }
    if ((press & PB::TRIANGLE) != 0 && !(s.entered && ::kernel::platform::menuBackPadButton() == PB::TRIANGLE)) {
        s.preview = !s.preview;
        SDL_Log("[photo-panel] preview %s", s.preview ? "on (panel and legend hidden)" : "off");
        return;
    }
    if (s.preview)
        return;
    if ((press & (PB::L1 | PB::R1)) != 0) {
        changeTab((press & PB::R1) != 0 ? 1 : -1);
        return;
    }
    if (s.pendingTab >= 0)
        return;
    const Item& it = tabItems(s.tab)[static_cast<std::size_t>(s.sel[s.tab])];
    if (s.entered && it.value == kPreset) {
        presetInput(press, ((press & PB::RIGHT) != 0 ? 1 : 0) - ((press & PB::LEFT) != 0 ? 1 : 0));
        return;
    }
    if (s.entered) {
        if ((press & (PB::CROSS | ::kernel::platform::menuBackPadButton())) != 0) {
            s.entered = false;
            return;
        }
        const int d = (((press & PB::RIGHT) != 0 ? 1 : 0) - ((press & PB::LEFT) != 0 ? 1 : 0)) *
                      (it.fastHold && held1s ? kFastSteps : 1);
        if (d != 0) {
            const int v = ou::get(it.e), n = std::clamp(v + d * ou::stepV(it.e), ou::minV(it.e), ou::maxV(it.e));
            if (n != v) {
                ou::set(it.e, n);
                SDL_Log("[photo-panel] %s = %d", it.e.name, n);
            }
        }
        return;
    }
    if ((press & PB::CROSS) != 0) {
        s.entered = true;
        s.presetStage = 0;
        return;
    }
    const int k0 = s.sel[s.tab];
    if ((press & PB::UP) != 0)
        moveV(-1);
    else if ((press & PB::DOWN) != 0)
        moveV(1);
    else if ((press & PB::LEFT) != 0)
        moveH(-1);
    else if ((press & PB::RIGHT) != 0)
        moveH(1);
    if (s.sel[s.tab] != k0)
        SDL_Log("[photo-panel] tab %d entry %d (page %d)", s.tab, s.sel[s.tab], pageOf(s.sel[s.tab]));
}

// ---- drawing ----

// HOST CHOICE: the layout in sprite units, from the panel mockup (1280 x 960 over the 512 x 512 display: x px / 2.5,
// y px / 1.875): a window 14.4 in from the screen's right edge and 43.2 up from its bottom, the legend on a line 16.8
// up from the bottom, padding 14.4 across and 10.6 down (inside the mockup's border), two 92-wide columns 11.2 apart.
// An entry's name and value start 8.4 into its column, the cursor 9 before the name; a bar or centre line is 60 wide
// with its number after it, a list value sits between triangles 80.8 apart, an OFF/ON pair is centred in the column.
// What does not fit shrinks by the popup standard's fit rule: the tab line as one, an entry's name, and a value too
// wide for its room by itself. Each side padding holds a page arrow's lane: the arrow kPageArrowGap clear of the
// window art's frame line (kFrameIn inside its edge, measured at 1920 x 1080) and of the content (the left column's
// cursor reaches past its column), Options' gap of half the arrow's height; the padding grows to fit the lane.
constexpr float kEdgeX = 14.4f, kEdgeY = 43.2f, kLegendUp = 16.8f;
constexpr float kPadX = 14.4f, kPadY = 10.6f;
constexpr float kColW = 92.0f, kColGap = 11.2f, kIndent = 8.4f, kCursorDx = 9.0f;
// An entry: its name line 12.3 tall, 4.3 apart from its value line 13.9 tall; rows 7.5 apart.
constexpr float kTabRowH = 13.9f, kHeadGap = 8.5f, kNameHalf = 6.15f, kValueDy = 17.4f, kEntryH = 30.4f;
constexpr float kPitch = kEntryH + 7.5f, kTabToRow = kTabRowH * 0.5f + kHeadGap + kNameHalf;
constexpr float kIconH = 15.0f, kTabGap = 7.2f;
constexpr float kBarW = 60.0f, kMinBarW = 40.0f, kArrowsW = 80.8f, kArrowInset = 3.0f, kArrowRoom = 8.0f,
                kOnOffGap = 18.8f;
constexpr float kMarkW = 2.4f, kMarkH = 2.1f, kMarkGap = 2.0f;
constexpr float kPageArrowH = 10.0f, kPageArrowGap = kPageArrowH * 0.5f, kFrameIn = 2.0f;
constexpr float kPageArrowW = static_cast<float>(ou::kPageArrowShapeW) * kPageArrowH / ou::kPageArrowShapeH;

struct Layout {
    float x0, y0, x1, y1;  // the window
    float padX;            // its side padding
    float colX[2];         // the columns' left edges
    float tabY, rowY;      // the tab line's and the first row's name centres
    float tabScale;        // the tab line's shrink (1: its role size)
    float legendY;
};

inline float fitScale(float want, float room) {
    return want > room && want > 0.0f ? room / want : 1.0f;
}

inline std::string tabToken(int d) {
    if (mui::padShown())
        return d < 0 ? "L1" : "R1";
    const std::string t = mui::inputToken(::kernel::platform::keyForPadButton(d < 0 ? PB::L1 : PB::R1));
    return t.empty() ? (d < 0 ? "L1" : "R1") : t;
}

inline float tabLine() {
    return ::manager::textRoleLine(::manager::TextRole::Option);
}
inline float tabsWidth(float scale) {
    float w = mui::iconWidth(tabToken(-1), kIconH * scale) + mui::iconWidth(tabToken(1), kIconH * scale) +
              2.0f * kTabGap * scale;
    for (int t = 0; t < kTabs; ++t)
        w += std::max(0.0f, mui::textWidth(ou::tr(kTabKeys[t]), tabLine() * scale)) + (t ? kTabGap * scale : 0.0f);
    return w;
}

inline Layout layout() {
    float right = 320.0f, bottom = 256.0f;
    mui::DisplayMap dm;
    if (mui::displayMap(dm)) {
        right = (dm.winW - dm.vx) / dm.vw * dm.fbW - dm.orgX;
        bottom = (dm.winH - dm.vy) / dm.vh * dm.fbH - dm.orgY;
    }
    float cursorW = 0.0f, cursorH = 0.0f;
    mui::partSize(art().cursor, cursorW, cursorH);
    const float cursorOut = std::max(0.0f, kCursorDx + cursorW * 0.5f - kIndent);
    Layout l;
    l.padX = std::max(kPadX, kFrameIn + 2.0f * kPageArrowGap + kPageArrowW + cursorOut);
    l.x1 = right - kEdgeX;
    l.x0 = l.x1 - (2.0f * l.padX + 2.0f * kColW + kColGap);
    l.y1 = bottom - kEdgeY;
    l.y0 = l.y1 - (2.0f * kPadY + kTabRowH + kHeadGap + kPitch + kEntryH);
    l.legendY = bottom - kLegendUp;
    l.tabScale = fitScale(tabsWidth(1.0f), 2.0f * kColW + kColGap);
    l.colX[0] = l.x0 + l.padX;
    l.colX[1] = l.colX[0] + kColW + kColGap;
    l.tabY = l.y0 + kPadY + kTabRowH * 0.5f;
    l.rowY = l.tabY + kTabToRow;
    return l;
}

inline mui::DrawCtx ctx() {
    const Art& a = art();
    mui::DrawCtx c;
    c.dl = a.dl;
    c.alpha = 1.0f;
    c.window = a.window;
    const std::uint32_t cur = a.cursor, dl = a.dl;
    c.cursor = [cur, dl](float x, float y, float al, bool flip, float scale) {
        mui::DrawCtx k;
        k.dl = dl;
        mui::drawPart(cur, x, y, al, k, flip ? -scale : scale, scale);
    };
    c.valueArrow = mui::valueTriangleFor(cur, dl, 1.0f);
    c.levelBar = a.bar;
    return c;
}

// One entry: its name (Heading) over its value (Option, as Options' values), the cursor beside the chosen one.
inline void drawEntry(const Layout& l, const Item& it, int k, bool isSel, float a, const mui::DrawCtx& c) {
    const Art& ar = art();
    const State& s = state();
    const ou::Entry& e = it.e;
    const float col = l.colX[colOf(k)], x = col + kIndent;
    const float ty = l.rowY + static_cast<float>(rowOf(k)) * kPitch, vy = ty + kValueDy;
    const float nameLine = ::manager::textRoleLine(::manager::TextRole::Heading), line = ou::rowLine();
    // The Preset entry choosing what to do: the preset's name in the entry name's place, the action as its value.
    const bool isPreset = it.value == kPreset, presetActing = isPreset && isSel && s.entered && s.presetStage == 1;
    const std::string name = presetActing && values()[kPreset] > 0 ? presetName(values()[kPreset] - 1) : ou::tr(e.name);
    mui::drawText(name, x, ty, nameLine * fitScale(mui::textWidth(name, nameLine), col + kColW - x), ar.titleInk,
                  mui::Align::Left, (isSel ? 1.0f : 0.75f) * a, c);
    if (isSel)
        mui::drawPart(ar.cursor, x - kCursorDx, ty, a, c);
    // The Preset entry's labels hold only None, so ou::get would clamp the chosen preset to it.
    const int v = it.value == kPreset ? values()[kPreset] : ou::get(e);
    const float lit = (s.entered && isSel ? 1.0f : 0.9f) * a;
    // A bar is kBarW wide, or narrower so its widest number still ends inside the column.
    float numW = 0.0f;
    for (int j = ou::minV(e); j <= ou::maxV(e); j += ou::stepV(e))
        numW = std::max(numW, mui::textWidth(valueText(it, j), line));
    const float barW = std::clamp(col + kColW - x - ou::kLevelNumGap - numW, kMinBarW, kBarW);
    const float numX = x + barW + ou::kLevelNumGap;
    // A number may run into the gap between the columns, never into the right page arrow's lane.
    const float numRight = col + kColW + (colOf(k) == 0 ? kColGap : 0.0f);
    auto numText = [&](const std::string& t) {
        mui::drawText(t, numX, vy, line * fitScale(mui::textWidth(t, line), numRight - numX), ar.valueInk,
                      mui::Align::Left, lit, c);
    };
    switch (it.w) {
    case Widget::Choice: {
        const float w0 = std::max(0.0f, mui::textWidth(ou::format(e, 0), line));
        const float w1 = std::max(0.0f, mui::textWidth(ou::format(e, 1), line));
        const float left = col + kColW * 0.5f - (w0 + kOnOffGap + w1) * 0.5f;
        for (int j = 0; j <= 1; ++j)
            mui::drawText(ou::format(e, j), j ? left + w0 + kOnOffGap : left, vy, line, ar.valueInk, mui::Align::Left,
                          j == v ? lit : 0.4f * a, c);
        break;
    }
    case Widget::Arrows: {
        const float aa = (s.entered && isSel ? 1.0f : 0.6f) * a;
        int at = v, last = ou::maxV(e);
        std::string t;
        if (presetActing) {
            const std::vector<int> acts = presetActions();
            last = static_cast<int>(acts.size()) - 1;
            at = std::clamp(s.presetAction, 0, std::max(0, last));
            t = last >= 0 ? ou::tr(kPresetActionKeys[acts[static_cast<std::size_t>(at)]]) : std::string();
        } else if (isPreset) {
            last = static_cast<int>(presets().size());
            t = v > 0 && v <= last ? presetName(v - 1) : ou::tr("photo_none");
        } else {
            t = valueText(it, v);
        }
        if (at > ou::minV(e))
            c.valueArrow(x + kArrowInset, vy, aa, true, 1.0f);
        if (at < last)
            c.valueArrow(x + kArrowsW - kArrowInset, vy, aa, false, 1.0f);
        mui::drawText(t, x + kArrowsW * 0.5f, vy,
                      line * fitScale(mui::textWidth(t, line), kArrowsW - 2.0f * kArrowRoom), ar.valueInk,
                      mui::Align::Centre, lit, c);
        break;
    }
    case Widget::Level: {
        const int n = (ou::maxV(e) - ou::minV(e)) / ou::stepV(e) + 1, j = (v - ou::minV(e)) / ou::stepV(e);
        mui::drawLevelBar(ar.bar, x, vy, n, j, lit, lit * 0.3f, c, barW);
        if (it.mark >= 0) {
            // A small rising mark under the step: a narrow top row, then kMarkW.
            float pw = 0.0f, ph = 0.0f;
            mui::partSize(ar.bar, pw, ph);
            const float s1 = mui::levelBarScale(ar.bar);
            const float mx = x + s1 + (barW - 2.0f * s1) / static_cast<float>(n) * (static_cast<float>(it.mark) + 0.5f);
            const float my = vy + ph * 0.5f + kMarkGap;
            mui::drawFill(mx - 0.4f, my, mx + 0.4f, my + kMarkH * 0.5f, ar.valueInk, lit, c);
            mui::drawFill(mx - kMarkW * 0.5f, my + kMarkH * 0.5f, mx + kMarkW * 0.5f, my + kMarkH, ar.valueInk, lit, c);
        }
        numText(valueText(it, v));
        break;
    }
    case Widget::Centre:
        mui::drawCentreLine(x, vy, barW, ou::maxV(e) - ou::minV(e) + 1, -ou::minV(e), v - ou::minV(e), ar.valueInk, lit,
                            lit * 0.45f, c);
        numText(valueText(it, v));
        break;
    }
}

// Options' page arrow (pageArrowTexture), pulsing, in its lane of the window's side padding where a page exists that
// way.
inline void drawPageArrow(const Layout& l, int d, float alpha, const mui::DrawCtx& c) {
    const bgfx::TextureHandle t = ou::pageArrowTexture();
    if (!bgfx::isValid(t))
        return;
    const float phase = static_cast<float>(SDL_GetTicks() % 1400u) / 1400.0f * 6.2831853f;
    const float a = 0.7f + 0.3f * (0.5f + 0.5f * std::cos(phase));
    const float u = kPageArrowH / static_cast<float>(ou::kPageArrowShapeH);
    const float hw = static_cast<float>(ou::kPageArrowTexW) * 0.5f * u,
                hh = static_cast<float>(ou::kPageArrowTexH) * 0.5f * u;
    const float in = kFrameIn + kPageArrowGap + kPageArrowW * 0.5f;
    const float cx = d < 0 ? l.x0 + in : l.x1 - in;
    const float cy = l.rowY - kNameHalf + (kPitch + kEntryH) * 0.5f;
    mui::drawTexture(t, cx - hw, cy - hh, cx + hw, cy + hh, alpha * a, c, d < 0);
}

inline std::vector<mui::LegendItem> legend() {
    const State& s = state();
    const bool pad = mui::padShown();
    namespace kb = ::kernel::bindings;
    auto key = [&](std::uint16_t button, const char* padTok) {
        if (pad)
            return std::string(padTok);
        const std::string t = mui::inputToken(::kernel::platform::keyForPadButton(button));
        return t.empty() ? std::string(padTok) : t;
    };
    auto keys = [&](std::initializer_list<int> actions, const char* padTok) {
        std::vector<std::string> out;
        if (!pad)
            for (int a : actions) {
                const std::string t = mui::inputToken(kb::keyBinding(a));
                if (t.empty())
                    return std::vector<std::string>{padTok};
                out.push_back(t);
            }
        return out.empty() ? std::vector<std::string>{padTok} : out;
    };
    // Choose: one D-pad picture (the set has no plain cross; each picture is the pad with one arm marked).
    auto arrows = [&](bool upDown) {
        std::vector<std::string> out;
        if (pad) {
            if (upDown)
                return std::vector<std::string>{"DPAD_UP"};
            out = {"DPAD_LEFT", "DPAD_RIGHT"};
        } else {
            if (upDown)
                out = {"KEY:" + std::to_string(SDL_SCANCODE_UP), "KEY:" + std::to_string(SDL_SCANCODE_DOWN)};
            out.push_back("KEY:" + std::to_string(SDL_SCANCODE_LEFT));
            out.push_back("KEY:" + std::to_string(SDL_SCANCODE_RIGHT));
        }
        return out;
    };
    if (s.entered)
        return {{mui::LegendAction::Custom, ou::tr("legend_change"), arrows(false)},
                {mui::LegendAction::Confirm, ou::tr("popup_ok"), {}},
                {mui::LegendAction::Back, ou::tr("legend_back"), {}}};
    mui::LegendItem downUp{
        mui::LegendAction::Custom, ou::tr("photo_legend_down_up"), {key(PB::L2, "L2"), key(PB::R2, "R2")}};
    downUp.slashAfter = 0;
    const std::string speedName = ou::tr(kSpeedKeys[std::clamp(values()[kSpeed], 0, kSpeedCount - 1)]);
    return {{mui::LegendAction::Custom, ou::tr("photo_legend_choose"), arrows(true)},
            {mui::LegendAction::Custom, ou::tr("photo_legend_move"),
             keys({kb::kForward, kb::kLeft, kb::kBack, kb::kRight}, "ANALOG_L")},
            {mui::LegendAction::Custom, ou::tr("photo_legend_look"),
             keys({kb::kCameraUp, kb::kCameraLeft, kb::kCameraDown, kb::kCameraRight}, "ANALOG_R")},
            downUp,
            {mui::LegendAction::Custom, ou::fill(ou::tr("photo_legend_speed"), "n", speedName), {key(PB::L3, "L3")}},
            {mui::LegendAction::Custom, ou::tr("photo_legend_preview"), {key(PB::TRIANGLE, "TRIANGLE")}},
            {mui::LegendAction::Custom, ou::tr("photo_legend_save"), {key(PB::SQUARE, "SQUARE")}},
            {mui::LegendAction::Custom,
             ou::tr("photo_legend_close"),
             {pad ? std::string("SELECT") : "KEY:" + std::to_string(SDL_SCANCODE_TAB)}}};
}

// Each photo frame, after the draw pass: the window, its tabs and page, and the legend; nothing in preview.
inline void draw() {
    State& s = state();
    if (s.preview)
        return;
    ou::curLang() = ou::menuLangIndex();
    const Art& a = art();
    const mui::DrawCtx c = ctx();
    const Layout l = layout();
    mui::drawWindow(l.x0, l.y0, l.x1, l.y1, c.window, a.valueInk, c);
    const float line = tabLine() * l.tabScale, iconH = kIconH * l.tabScale, gap = kTabGap * l.tabScale;
    float x = (l.x0 + l.x1) * 0.5f - tabsWidth(l.tabScale) * 0.5f;
    // button_legends off: the tab pictures leave their room empty (the tabs do not move).
    const bool tabIcons = ::kernel::platform::buttonLegendsOn();
    x +=
        (tabIcons ? mui::drawIcon(tabToken(-1), x, l.tabY, iconH, 1.0f, c) : mui::iconWidth(tabToken(-1), iconH)) + gap;
    const int shown = s.pendingTab >= 0 ? s.pendingTab : s.tab;
    for (int t = 0; t < kTabs; ++t) {
        const std::string name = ou::tr(kTabKeys[t]);
        mui::drawText(name, x, l.tabY, line, a.titleInk, mui::Align::Left, t == shown ? 1.0f : 0.45f, c);
        x += std::max(0.0f, mui::textWidth(name, line)) + gap;
    }
    if (tabIcons)
        mui::drawIcon(tabToken(1), x, l.tabY, iconH, 1.0f, c);
    const std::vector<Item>& items = tabItems(s.tab);
    const int sel = s.sel[s.tab], p = pageOf(sel);
    for (int k = p * kPerPage; k < std::min(static_cast<int>(items.size()), (p + 1) * kPerPage); ++k)
        drawEntry(l, items[static_cast<std::size_t>(k)], k, k == sel, s.gridAlpha, c);
    if (!s.entered) {
        if (p > 0)
            drawPageArrow(l, -1, s.gridAlpha, c);
        if (p + 1 < pages(s.tab))
            drawPageArrow(l, 1, s.gridAlpha, c);
    }
    mui::drawLegend(legend(), l.legendY, a.valueInk, c);
    static bool s_logged = false;
    if (!s_logged) {
        s_logged = true;
        SDL_Log("[photo-panel] window %.1f..%.1f x %.1f..%.1f (%.1f x %.1f), tabs x%.2f, legend at %.1f",
                static_cast<double>(l.x0), static_cast<double>(l.x1), static_cast<double>(l.y0),
                static_cast<double>(l.y1), static_cast<double>(l.x1 - l.x0), static_cast<double>(l.y1 - l.y0),
                static_cast<double>(l.tabScale), static_cast<double>(l.legendY));
    }
}

// A short line at `alpha` (Save Photo's "Photo saved", a preset's "Preset saved"): centred near the top of the screen
// in a window fitted to it.
inline void drawNoticeLine(const char* key, float alpha) {
    if (alpha <= 0.0f)
        return;
    ou::curLang() = ou::menuLangIndex();
    const Art& a = art();
    mui::DrawCtx c = ctx();
    c.alpha = alpha;
    float left = -320.0f, right = 320.0f, top = -256.0f;
    mui::DisplayMap dm;
    if (mui::displayMap(dm)) {
        left = -dm.vx / dm.vw * dm.fbW - dm.orgX;
        right = (dm.winW - dm.vx) / dm.vw * dm.fbW - dm.orgX;
        top = -dm.vy / dm.vh * dm.fbH - dm.orgY;
    }
    // HOST CHOICE: the window's top kEdgeY below the screen's, padded as the panel's window.
    const std::string text = ou::tr(key);
    const float line = ::manager::textRoleLine(::manager::TextRole::Option);
    const float w = mui::textWidth(text, line) + 2.0f * kPadX, h = kTabRowH + 2.0f * kPadY;
    const float cx = (left + right) * 0.5f, y0 = top + kEdgeY;
    mui::drawWindow(cx - w * 0.5f, y0, cx + w * 0.5f, y0 + h, c.window, a.valueInk, c);
    mui::drawText(text, cx, y0 + h * 0.5f, line, a.valueInk, mui::Align::Centre, 1.0f, c);
}

// Save Photo's "Photo saved" line, shown in preview too; else a preset's line, timed as Save Photo's.
inline void drawSavedLine(float alpha) {
    if (alpha > 0.0f) {
        drawNoticeLine("photo_saved", alpha);
        return;
    }
    State& s = state();
    if (s.notice == nullptr)
        return;
    constexpr float kSeconds = 2.0f, kFade = 0.3f;  // kernel::photo_save's kSavedSeconds / kSavedFade
    const float t = static_cast<float>(SDL_GetTicks() - s.noticeAt) / 1000.0f;
    if (t >= kSeconds) {
        s.notice = nullptr;
        return;
    }
    drawNoticeLine(s.notice, std::min(1.0f, (kSeconds - t) / kFade));
}

}  // namespace photoPanel
}  // namespace gamecore
