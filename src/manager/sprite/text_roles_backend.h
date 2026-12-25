#pragma once
// Menu text sizes (PC upgrade): a size comes from a
// role, never from a texture page or a literal. Captions, hint plates and the staff roll keep their own settings.
#include <string>
#include <unordered_map>

#include "text_font_backend.h"

namespace manager {

enum class TextRole { Display, Title, Row, Option, Body, Legend, Heading, Small, Table };

// A role's line height in Libertinus Sans Bold, the menu font of the PAL packs, in display lines.
constexpr float textRoleLine(TextRole r) {
    return r == TextRole::Display   ? 24.0f
           : r == TextRole::Option  ? 16.0f
           : r == TextRole::Legend  ? 15.0f
           : r == TextRole::Heading ? 14.0f
           : r == TextRole::Small   ? 13.0f
           : r == TextRole::Table   ? 12.0f
                                    : 18.0f;
}

// A line height in Libertinus as lang's menu font's: the same capital height ('H', line over cap height). Only here
// does a role meet a font. The shared pack (mul) sizes its letters from its own art, so it is left as it is.
inline float textFontLine(float line, const std::string& lang) {
    static std::unordered_map<std::string, float> s_factor;
    if (lang == "mul")
        return line;
    const auto it = s_factor.find(lang);
    if (it != s_factor.end())
        return line * it->second;
    const TextPack* const p = textPack(lang);
    const TextPack* const en = textPack("en");
    if (!p || !en)
        return line;
    const float r = textLineCapRatio(p->menuFont.empty() ? p->font : p->menuFont);
    const float base = textLineCapRatio(en->menuFont.empty() ? en->font : en->menuFont);
    const float k = r > 0 && base > 0 ? r / base : 1.0f;
    s_factor[lang] = k;
    return line * k;
}

}  // namespace manager
