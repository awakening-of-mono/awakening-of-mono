#pragma once
// The game side of the Lua `photo` table,
// in main.cpp's unity build, after link_bridges.h (photo_mode.h, photo_panel_backend.h). It checks a mod's filter or preset
// against the panel's own entries and puts it in photoPanel::modContent() / modPresets(), which the panel and the
// image pass read. No ported body changes.
#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

#include "../../kernel/platform/mod_photo_lua_backend.h"

namespace gamecore {
namespace mod_photo {

namespace pp = photoPanel;
using ::kernel::platform::PhotoCall;
using ::kernel::platform::PhotoField;

// HOST CHOICE: limits that keep the lists usable; ids as the mods' other content ids.
constexpr std::size_t kMaxFilters = 32, kMaxPresets = 32, kMaxNameBytes = 64, kMaxIdBytes = 32;
inline const char* const kLangCodes[pp::kLangs] = {"en", "fr", "de", "it", "es", "ja"};

inline bool fail(PhotoCall& c, const std::string& why) {
    c.err = why;
    return false;
}

inline bool readId(PhotoCall& c, std::string& id) {
    for (const PhotoField& f : c.fields)
        if (f.key == "id") {
            if (f.kind != PhotoField::String)
                return fail(c, "id is a text");
            id = f.str;
        }
    if (id.empty() || id.size() > kMaxIdBytes)
        return fail(c, "id is 1 to 32 letters a-z, digits and _");
    for (const char ch : id)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'))
            return fail(c, "id is 1 to 32 letters a-z, digits and _ ('" + id + "')");
    return true;
}

// The display name: one text for every language, or a table with at least "en".
inline bool readNames(PhotoCall& c, std::array<std::string, pp::kLangs>& out) {
    if (c.names.empty())
        return fail(c, "name is missing");
    for (const auto& n : c.names) {
        if (n.second.empty() || n.second.size() > kMaxNameBytes)
            return fail(c, "a name is 1 to 64 bytes of text");
        if (n.first.empty()) {
            out.fill(n.second);
            continue;
        }
        int l = -1;
        for (int i = 0; i < pp::kLangs; ++i)
            if (n.first == kLangCodes[i])
                l = i;
        if (l < 0)
            return fail(c, "name's language '" + n.first + "' is not one of en fr de it es ja");
        out[static_cast<std::size_t>(l)] = n.second;
    }
    if (out[0].empty())
        return fail(c, "name needs an \"en\" text, shown where a language has none");
    return true;
}

inline bool number(PhotoCall& c, const PhotoField& f, double lo, double hi, double& v) {
    if (f.kind != PhotoField::Number || !std::isfinite(f.num))
        return fail(c, "'" + f.key + "' is a number");
    if (f.num < lo || f.num > hi)
        return fail(c, "'" + f.key + "' is " + pp::number(static_cast<float>(f.num)) + ", outside " +
                           pp::number(static_cast<float>(lo)) + " to " + pp::number(static_cast<float>(hi)));
    v = f.num;
    return true;
}

inline int builtinFilter(const std::string& s) {
    for (int i = 0; i < pp::kBuiltinFilters; ++i)
        if (s == pp::kBuiltinFilterIds[i])
            return i;
    return -1;
}

inline bool taken(const std::string& owner, const std::string& id, bool filter) {
    if (filter) {
        for (const pp::ModFilter& f : pp::modContent().filters)
            if (f.owner == owner && f.id == id)
                return true;
    } else {
        for (const pp::Preset& p : pp::modPresets())
            if (p.owner == owner && p.id == id)
                return true;
    }
    return false;
}

inline bool addFilter(PhotoCall& c) {
    pp::ModFilter mf;
    mf.owner = c.owner;
    if (!readId(c, mf.id) || !readNames(c, mf.name))
        return false;
    for (const PhotoField& f : c.fields) {
        double v = 0;
        if (f.key == "id")
            continue;
        if (f.key == "base") {
            if (f.kind != PhotoField::String || (mf.base = builtinFilter(f.str)) < 0)
                return fail(c, "base is one of none, black_and_white, sepia, high_contrast, warm, cold");
        } else if (f.key == "exposure") {
            if (!number(c, f, -2, 2, v))
                return false;
            mf.exposureEv = static_cast<float>(v);
        } else if (f.key == "contrast" || f.key == "saturation") {
            if (!number(c, f, 0, 200, v))
                return false;
            (f.key == "contrast" ? mf.contrast : mf.saturation) = static_cast<float>(v / 100.0);
        } else if (f.key == "temperature" || f.key == "tint") {
            if (!number(c, f, -100, 100, v))
                return false;
            (f.key == "temperature" ? mf.temperature : mf.tint) = static_cast<float>(v / 100.0);
        } else {
            return fail(c, "a filter has no field '" + f.key + "'");
        }
    }
    if (taken(c.owner, mf.id, true))
        return fail(c, "this mod already added a filter '" + mf.id + "'");
    if (pp::modContent().filters.size() >= kMaxFilters)
        return fail(c, "photo mode holds at most 32 mod filters");
    pp::modContent().filters.push_back(mf);
    ++pp::modContent().gen;
    SDL_Log("[mod-photo] %s: filter %s \"%s\" added (base %s, ev %.2f, contrast %.2f, saturation %.2f, temperature "
            "%.2f, tint %.2f)",
            c.owner.c_str(), mf.id.c_str(), mf.name[0].c_str(), pp::kBuiltinFilterIds[mf.base],
            static_cast<double>(mf.exposureEv), static_cast<double>(mf.contrast), static_cast<double>(mf.saturation),
            static_cast<double>(mf.temperature), static_cast<double>(mf.tint));
    return true;
}

// The index of `x` in a list of numbers, or -1.
inline int indexOf(double x, std::initializer_list<double> list) {
    int i = 0;
    for (const double v : list) {
        if (std::fabs(x - v) < 1e-6)
            return i;
        ++i;
    }
    return -1;
}

// One preset field in the panel's units into its stored value.
inline bool presetField(PhotoCall& c, const PhotoField& f, pp::Preset& p) {
    double v = 0;
    int out = 0, value = -1;
    auto step = [](double x, double s) { return static_cast<int>(std::lround(x / s)); };
    if (f.key == "zoom") {
        if (!number(c, f, 0.5, 4, v))
            return false;
        value = pp::kZoom, out = pp::zoomStep(static_cast<float>(v));
    } else if (f.key == "roll") {
        if (!number(c, f, -90, 90, v))
            return false;
        value = pp::kRoll, out = step(v, 1);
    } else if (f.key == "speed") {
        if (f.kind != PhotoField::Number || (out = indexOf(f.num, {0.25, 0.5, 1, 2, 4})) < 0)
            return fail(c, "speed is 0.25, 0.5, 1, 2 or 4");
        value = pp::kSpeed;
    } else if (f.key == "aspect") {
        static const char* const kAspects[] = {"screen", "16:9", "4:3",    "3:2",   "1:1",
                                               "4:5",    "9:16", "1.85:1", "2.39:1"};
        out = -1;
        for (int i = 0; i < 9 && f.kind == PhotoField::String; ++i)
            if (f.str == kAspects[i])
                out = i;
        if (out < 0)
            return fail(c, "aspect is screen, 16:9, 4:3, 3:2, 1:1, 4:5, 9:16, 1.85:1 or 2.39:1");
        value = pp::kAspect;
    } else if (f.key == "exposure") {
        if (!number(c, f, -2, 2, v))
            return false;
        value = pp::kExposure, out = step(v, 0.2);
    } else if (f.key == "contrast" || f.key == "saturation" || f.key == "bloom" || f.key == "fog") {
        if (!number(c, f, 0, 200, v))
            return false;
        value = f.key == "contrast"     ? pp::kContrast
                : f.key == "saturation" ? pp::kSaturation
                : f.key == "bloom"      ? pp::kBloom
                                        : pp::kFog;
        out = step(v, 10) * 10;
    } else if (f.key == "temperature" || f.key == "tint") {
        if (!number(c, f, -100, 100, v))
            return false;
        value = f.key == "temperature" ? pp::kTemperature : pp::kTint, out = step(v, 10);
    } else if (f.key == "vignette" || f.key == "grain") {
        if (!number(c, f, 0, 100, v))
            return false;
        value = f.key == "vignette" ? pp::kVignette : pp::kGrain, out = step(v, 10) * 10;
    } else if (f.key == "dof") {
        if (f.kind != PhotoField::Boolean)
            return fail(c, "dof is true or false");
        value = pp::kDof, out = f.num != 0 ? 1 : 0;
    } else if (f.key == "focus") {
        const bool inf = (f.kind == PhotoField::String && f.str == "infinity") ||
                         (f.kind == PhotoField::Number && std::isinf(f.num) && f.num > 0);
        out = inf ? 11 : f.kind == PhotoField::Number ? indexOf(f.num, {1, 2, 3, 5, 8, 12, 20, 30, 50, 80, 120}) : -1;
        if (out < 0)
            return fail(c, "focus is 1, 2, 3, 5, 8, 12, 20, 30, 50, 80 or 120 metres, or \"infinity\"");
        value = pp::kFocus;
    } else if (f.key == "size") {
        if (f.kind != PhotoField::Number || (out = indexOf(f.num, {1, 2, 4})) < 0)
            return fail(c, "size is 1, 2 or 4");
        value = pp::kSize;
    } else if (f.key == "filter") {
        if (f.kind != PhotoField::String)
            return fail(c, "filter is a text");
        out = builtinFilter(f.str);
        if (out < 0) {
            const std::string key = f.str.find('/') != std::string::npos ? f.str : c.owner + "/" + f.str;
            if (f.str.find('/') == std::string::npos && !taken(c.owner, f.str, true))
                return fail(c, "filter '" + f.str +
                                   "' is neither the game's (none, black_and_white, sepia, high_contrast, warm, cold) "
                                   "nor one this mod added before the preset");
            p.filterMod = key;
            out = 0;
        }
        value = pp::kFilter;
    } else {
        return fail(c, "a preset has no field '" + f.key + "'");
    }
    p.v[static_cast<std::size_t>(value)] = out;
    p.has[static_cast<std::size_t>(value)] = true;
    return true;
}

inline bool addPreset(PhotoCall& c) {
    pp::Preset p;
    p.fromMod = true;
    p.owner = c.owner;
    if (!readId(c, p.id) || !readNames(c, p.names))
        return false;
    for (const PhotoField& f : c.fields)
        if (f.key != "id" && !presetField(c, f, p))
            return false;
    if (taken(c.owner, p.id, false))
        return fail(c, "this mod already added a preset '" + p.id + "'");
    if (pp::modPresets().size() >= kMaxPresets)
        return fail(c, "photo mode holds at most 32 mod presets");
    pp::modPresets().push_back(p);
    ++pp::modContent().gen;
    SDL_Log("[mod-photo] %s: preset %s \"%s\" added: %s", c.owner.c_str(), p.id.c_str(), p.names[0].c_str(),
            pp::encodePreset(p).c_str());
    return true;
}

inline void forget(const std::string& owner) {
    std::vector<pp::ModFilter>& f = pp::modContent().filters;
    std::vector<pp::Preset>& p = pp::modPresets();
    const std::size_t was = f.size() + p.size();
    f.erase(std::remove_if(f.begin(), f.end(), [&](const pp::ModFilter& x) { return x.owner == owner; }), f.end());
    p.erase(std::remove_if(p.begin(), p.end(), [&](const pp::Preset& x) { return x.owner == owner; }), p.end());
    if (f.size() + p.size() != was)
        ++pp::modContent().gen;
}

inline bool dispatch(PhotoCall& c) {
    if (c.op == "add_filter")
        return addFilter(c);
    if (c.op == "add_preset")
        return addPreset(c);
    if (c.op == "is_open") {
        c.out = aom_photoModeOpen();
        return true;
    }
    if (c.op == "forget") {
        forget(c.owner);
        return true;
    }
    return fail(c, "unknown request " + c.op);
}

}  // namespace mod_photo
}  // namespace gamecore
