#pragma once
// AOM_DIAG_CHIPSTREAM: the map chips the stream asks for. Once a map grid is up, its cells' area groups (tile
// type, own pair, rectangle list, seesOutside) are dumped; then every render frame each cell layer that goes from
// idle (0) or no-file (5) to requested (1) or loading (2) is logged with the stream corner, the pair in force and
// terrain_far's widen, and every state change of a corner-set cell (x and z 48..53) is logged.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <SDL.h>
#include "../kernel/memory/ps2_memory.h"
#include "debug_hooks_backend.h"

namespace kernel::platform {
inline int* terrainFarStreamCentre();
inline int& terrainFarApplied();
inline int& terrainFarPs2Reach();
inline bool terrainFarPastPs2Background(int x, int z, int cx, int cz);
}  // namespace kernel::platform

namespace aom::dbg {

inline void chipStreamProbeTick() {
    static unsigned frame = 0;
    ++frame;
    if (!AOM_DBG_ON(DiagChipstream))
        return;
    using ::kernel::ps2mem::ps2ptr;
    auto rd = [](std::uint32_t a) { return *ps2ptr<std::int32_t>(a); };
    static std::uint32_t s_table = 0;
    static std::vector<std::uint8_t> s_prev;
    const std::uint32_t table = static_cast<std::uint32_t>(rd(cell::gamecore::stageChipTable));
    const int w = rd(cell::gamecore::stageChipCountX), h = rd(cell::gamecore::stageChipCountZ);
    if (table == 0 || w <= 0 || h <= 0 || w > 256 || h > 256) {
        s_table = 0;
        return;
    }
    auto chip = [&](int x, int z) { return table + static_cast<std::uint32_t>((z * w + x) * 0x18); };
    if (table != s_table) {
        s_table = table;
        s_prev.assign(static_cast<std::size_t>(w * h * 2), 0xFF);
        std::vector<std::uint32_t> groups;
        SDL_Log("[chip-stream] f=%u grid %dx%d at 0x%08x, default pair %d/%d", frame, w, h, table,
                rd(cell::gamecore::seamlessHighModelDispDistDefault),
                rd(cell::gamecore::seamlessMiddleModelDispDistDefault));
        for (int z = 0; z < h; ++z) {
            std::string ty, gr, so;
            for (int x = 0; x < w; ++x) {
                const std::uint32_t g = static_cast<std::uint32_t>(rd(chip(x, z) + 0x10));
                const int s = rd(chip(x, z) + 0x14);
                if (g == 0) {
                    ty += '.';
                    gr += '.';
                } else {
                    std::size_t k = 0;
                    while (k < groups.size() && groups[k] != g)
                        ++k;
                    if (k == groups.size())
                        groups.push_back(g);
                    ty += static_cast<char>('0' + (rd(g) & 7));
                    static const char kId[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
                    gr += k < 62 ? kId[k] : '#';
                }
                so += s != 0 ? '*' : '.';
            }
            SDL_Log("[chip-stream] row %02d type %s group %s sees %s", z, ty.c_str(), gr.c_str(), so.c_str());
        }
        for (std::size_t k = 0; k < groups.size(); ++k) {
            const std::uint32_t g = groups[k];
            const int n = rd(g + 0x14);
            const std::uint32_t rects = static_cast<std::uint32_t>(rd(g + 0x18));
            std::string rs;
            for (int i = 0; i < n && i < 64 && rects != 0; ++i) {
                const std::int16_t* r = ps2ptr<std::int16_t>(rects + static_cast<std::uint32_t>(i * 12));
                char b[64];
                std::snprintf(b, sizeof b, " (%d,%d %dx%d s%d)", r[0], r[1], r[2], r[3],
                              rd(rects + static_cast<std::uint32_t>(i * 12 + 8)));
                rs += b;
            }
            SDL_Log("[chip-stream] group %zu at 0x%08x type %d cell (%d,%d) pair %d/%d rects %d:%s", k, g, rd(g),
                    rd(g + 4), rd(g + 8), rd(g + 0xC), rd(g + 0x10), n, rs.c_str());
        }
    }
    const int* c = ::kernel::platform::terrainFarStreamCentre();
    for (int z = 0; z < h; ++z)
        for (int x = 0; x < w; ++x)
            for (int layer = 0; layer < 2; ++layer) {
                const std::uint8_t st = static_cast<std::uint8_t>(rd(chip(x, z) + 8 + 4 * layer) & 0xF);
                std::uint8_t& was = s_prev[static_cast<std::size_t>((z * w + x) * 2 + layer)];
                if (st == was)
                    continue;
                const bool corner = x >= 48 && x <= 53 && z >= 48 && z <= 53;
                const bool request = (was == 0 || was == 5) && (st == 1 || st == 2);
                if (was != 0xFF && (request || corner))
                    SDL_Log("[chip-stream] f=%u layer %d (%d,%d) %d->%d corner (%d,%d) pair %d/%d widen %d reach %d "
                            "past %d%s",
                            frame, layer, x, z, was, st, c[0], c[1], rd(cell::gamecore::seamlessHighModelDispDist),
                            rd(cell::gamecore::seamlessMiddleModelDispDist), ::kernel::platform::terrainFarApplied(),
                            ::kernel::platform::terrainFarPs2Reach(),
                            ::kernel::platform::terrainFarPastPs2Background(x, z, c[0], c[1]) ? 1 : 0,
                            corner ? " CORNER" : "");
                was = st;
            }
}

}  // namespace aom::dbg
