#pragma once
// Online co-op (setting online; no PS2 equivalent): each player's horse in its colour (kernel/platform/
// horse_colour_backend.h). A draw of a horse's skin or hair takes a copy of its texture with the shades moved into the
// colour's range; the saddle and the bridle have textures of their own and stay. Game memory is not touched.
#include <algorithm>
#include <cstdint>
#include <string>

#include <bgfx/bgfx.h>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/horse_colour_backend.h"
#include "model_renderer.h"

inline bool aom_horseColourAny();                       // link/bridges/net_look.h
inline int aom_horseColourOf(std::uint32_t layoutObj);  // same: of the player whose horse draws, 0: its own

namespace manager {
namespace horsecoat {

// The shades of the texture's texels, from its darkest to its lightest, on the range dark to light.
inline void recolour(NtoTexture& t, const std::uint8_t (&dark)[3], const std::uint8_t (&light)[3]) {
    const auto shade = [](const std::uint8_t* p) { return (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8; };
    int lo = 255, hi = 0;
    for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4)
        if (t.rgba[i + 3] != 0) {
            const int s = shade(&t.rgba[i]);
            lo = std::min(lo, s);
            hi = std::max(hi, s);
        }
    const int span = std::max(1, hi - lo);
    for (std::vector<std::uint8_t>* v : {&t.rgba, &t.mips})
        for (std::size_t i = 0; i + 3 < v->size(); i += 4) {
            const int s = std::clamp(shade(&(*v)[i]) - lo, 0, span);
            for (int c = 0; c < 3; ++c)
                (*v)[i + static_cast<std::size_t>(c)] =
                    static_cast<std::uint8_t>(dark[c] + (light[c] - dark[c]) * s / span);
        }
}

// The texture this draw shows in place of the one named `name` (NTO2 at `nto`, `size` bytes, CLUT `clut` of 64 bytes),
// or none.
inline bgfx::TextureHandle pick(std::uint32_t layoutObj, const std::string& name, std::uint32_t nto, std::uint32_t size,
                                const std::uint8_t* clut) {
    const bool skin = name.compare(0, 14, "SB_horse_skin_") == 0, hair = name.compare(0, 10, "horse_hair") == 0;
    if ((!skin && !hair) || size == 0 || !::kernel::ps2mem::isMapped(nto, size))
        return BGFX_INVALID_HANDLE;
    const int colour = aom_horseColourOf(layoutObj);
    if (colour <= 0 || colour >= ::kernel::platform::kHorseColourCount)
        return BGFX_INVALID_HANDLE;
    std::string key = name + '\n' + static_cast<char>(colour);
    if (clut != nullptr)
        key.append(reinterpret_cast<const char*>(clut), 64);
    const ::kernel::platform::HorseColour& c = ::kernel::platform::kHorseColours[colour];
    return ModelRenderer::recolouredTexture(key, ::kernel::ps2mem::ps2ptr<std::uint8_t>(nto), size, clut,
                                            [&](NtoTexture& t) {
                                                if (skin)
                                                    recolour(t, c.dark, c.light);
                                                else
                                                    recolour(t, c.maneDark, c.maneLight);
                                            });
}

}  // namespace horsecoat
}  // namespace manager
