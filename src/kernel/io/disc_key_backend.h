#pragma once
// Host sealed packs (no PS2 equivalent): the disc bytes a pack's index names as its key material.
#include <SDL.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../platform/data_location_backend.h"
#include "gameover_crypt_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {

// The bytes of e's span, read from the disc part it names; false when this disc has none there. Any thread.
inline bool discKeySpan(NicoDisc& disc, const gameover::Entry& e, std::vector<uint8_t>& out) {
    out.assign(static_cast<size_t>(e.size), 0);
    for (const NicoDisc::Part& p : disc.parts) {
        const std::string base = platform::dataPathToUtf8(NicoOverlay::u8p(p.path).filename());
        if (SDL_strcasecmp(base.c_str(), e.file.c_str()) == 0)
            return e.offset + e.size <= p.size && disc.read(p.start + e.offset, out.data(), out.size()) == out.size();
    }
    return false;
}

}  // namespace kernel
