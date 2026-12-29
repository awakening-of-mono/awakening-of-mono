#pragma once
// The map's art (PC upgrade, map_art): the map, its paper and its clouds drawn from Sad Origami's pictures in
// assets/map/ instead of the game's textures, and the map's icons from the game's own texels without filtering. The
// pictures are read on a worker thread when the map is first drawn, the game's shown until then, and freed after it.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/io/gameover_pack_backend.h"
#include "../../kernel/platform/data_location_backend.h"
#include "../../kernel/platform/detached_worker_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../tex/texture_block_encode_backend.h"
#include "sprite_remaster_backend.h"

namespace manager {
namespace mapart {

// map_art (empty: on), re-read after a save.
inline bool enabled() {
    static bool on = true;
    static uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        const char* v = ::kernel::platform::setting("AOM_MAP_ART");
        on = !(v && std::strcmp(v, "0") == 0);
    }
    return on;
}

// The textures' header names; assets/map/<name>.dds holds each page's picture with all its mips, its alpha on the
// host's scale.
constexpr const char* kPages[] = {"map_all", "map_bg", "smoke_rend_set"};
constexpr const char* kIcons[] = {"boss_icon_set", "gex_icon", "save_tower_icon", "fruit_icon"};
// CHOICE: the largest side of a picture the renderer cannot sample compressed (4 bytes a texel instead of 1).
constexpr uint32_t kMaxPlainSize = 2048;
// Draws queued for the last frames still hold the handles, so nothing is freed sooner.
constexpr uint32_t kKeepFrames = 120;

struct Picture {
    bgfx::TextureFormat::Enum format = bgfx::TextureFormat::Unknown;
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> levels;  // largest first, down to 1 x 1
};

struct State {
    std::mutex mu;
    bool finished = false;  // the worker's, with made
    Picture made[std::size(kPages)];
    bool asked = false, loaded = false;
    uint32_t unseen = 0;  // ticks since the map was last drawn
    bgfx::TextureHandle handle[std::size(kPages)];
    State() {
        for (bgfx::TextureHandle& h : handle)
            h = BGFX_INVALID_HANDLE;
    }
};
// Never destroyed: a worker may outlive static destruction.
inline State& state() {
    static State* const s = new State;
    return *s;
}

inline bool read(const char* name, Picture& out) {
    char* const base = SDL_GetBasePath();
    const std::filesystem::path dir = ::kernel::platform::dataPathFromUtf8(base ? base : "");
    SDL_free(base);
    std::vector<uint8_t> file;
    bimg::ImageContainer ic;
    bx::Error err;
    if (!::kernel::gameover::readFile(dir / "assets" / "map" / (std::string(name) + ".dds"), file) ||
        !bimg::imageParse(ic, file.data(), static_cast<uint32_t>(file.size()), &err) || ic.m_width != ic.m_height)
        return false;
    const bgfx::Caps* const caps = bgfx::getCaps();
    out.format = static_cast<bgfx::TextureFormat::Enum>(ic.m_format);
    const bool sampled = (caps->formats[out.format] & BGFX_CAPS_FORMAT_TEXTURE_2D) != 0;
    const uint32_t most = sampled ? caps->limits.maxTextureSize : std::min(kMaxPlainSize, caps->limits.maxTextureSize);
    uint8_t lod = 0;
    while ((ic.m_width >> lod) > most)
        ++lod;
    bimg::ImageMip mip;
    if (!bimg::imageGetRawData(ic, 0, lod, file.data(), static_cast<uint32_t>(file.size()), mip))
        return false;
    out.w = mip.m_width;
    out.h = mip.m_height;
    if (sampled) {
        out.levels.assign(file.begin() + (mip.m_data - file.data()), file.end());
        return true;
    }
    static bx::DefaultAllocator s_alloc;
    out.format = bgfx::TextureFormat::RGBA8;
    out.levels.resize(static_cast<size_t>(out.w) * out.h * 4);
    bimg::imageDecodeToRgba8(&s_alloc, out.levels.data(), mip.m_data, out.w, out.h, out.w * 4, mip.m_format);
    size_t from = 0;
    for (uint32_t s = out.w; s > 1; s /= 2) {
        const size_t to = out.levels.size();
        out.levels.resize(to + static_cast<size_t>(s / 2) * (s / 2) * 4);
        texblock::halveLevel(out.levels.data() + from, s, s, out.levels.data() + to);
        from = to;
    }
    return true;
}

inline int worker(void*) {
    const uint64_t t0 = SDL_GetPerformanceCounter();
    Picture made[std::size(kPages)];
    for (size_t i = 0; i < std::size(kPages); ++i)
        if (!read(kPages[i], made[i])) {
            made[i] = {};
            std::fprintf(stderr, "[map-art] no picture for %s, the original is drawn\n", kPages[i]);
        }
    std::fprintf(stderr, "[map-art] read in %.0f ms\n",
                 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                     static_cast<double>(SDL_GetPerformanceFrequency()));
    {
        State& s = state();
        std::lock_guard<std::mutex> lock(s.mu);
        std::move(std::begin(made), std::end(made), std::begin(s.made));
        s.finished = true;
    }
    --::kernel::platform::detachedWorkers();
    return 0;
}

inline void load() {
    State& s = state();
    s.asked = true;
    ++::kernel::platform::detachedWorkers();
    SDL_Thread* const t = SDL_CreateThread(worker, "map-art", nullptr);
    if (t)
        SDL_DetachThread(t);
    else
        --::kernel::platform::detachedWorkers();
}

// Once a frame, before the tick. paused: the game is, so the map may come back from behind a menu.
inline void tick(bool paused) {
    State& s = state();
    if (!s.asked)
        return;
    {
        std::lock_guard<std::mutex> lock(s.mu);
        if (s.finished) {
            for (size_t i = 0; i < std::size(kPages); ++i) {
                Picture& p = s.made[i];
                if (p.levels.empty())
                    continue;
                auto* const bytes = new std::vector<uint8_t>(std::move(p.levels));
                std::fprintf(stderr, "[map-art] %s: %ux%u %s, %zu bytes with its mips\n", kPages[i], p.w, p.h,
                             bimg::getName(static_cast<bimg::TextureFormat::Enum>(p.format)), bytes->size());
                s.handle[i] = bgfx::createTexture2D(
                    static_cast<uint16_t>(p.w), static_cast<uint16_t>(p.h), true, 1, p.format, BGFX_SAMPLER_NONE,
                    bgfx::makeRef(
                        bytes->data(), static_cast<uint32_t>(bytes->size()),
                        [](void*, void* v) { delete static_cast<std::vector<uint8_t>*>(v); }, bytes));
                p = {};
            }
            s.finished = false;
            s.loaded = true;
        }
    }
    if (++s.unseen <= kKeepFrames || (paused && enabled()) || !s.loaded)
        return;
    for (bgfx::TextureHandle& h : s.handle) {
        if (bgfx::isValid(h))
            bgfx::destroy(h);
        h = BGFX_INVALID_HANDLE;
    }
    s.asked = s.loaded = false;
    std::fprintf(stderr, "[map-art] freed\n");
}

// Called by SpriteBackend::draw with a quad's texture. A page's picture replaces it under the same normalised UVs and
// sampler; an icon on a map (onMap) keeps its texture and loses the filter. Menus draw the colossus icons too, smooth.
// A texture pack's picture stays, and so does an icon texture_upscale has smoothed.
inline void swap(uint32_t texObj, bool onMap, bgfx::TextureHandle& tex, uint32_t& sampler) {
    if (!enabled())
        return;
    const uint32_t name = spriteremaster::ntoNameAddr(texObj);
    if (name == 0)
        return;
    for (size_t i = 0; i < std::size(kPages); ++i) {
        if (!spriteremaster::namedAs(name, kPages[i]))
            continue;
        if (spriteremaster::shownFromPack(tex))
            return;
        State& s = state();
        s.unseen = 0;
        if (!s.asked)
            load();
        if (bgfx::isValid(s.handle[i]))
            tex = s.handle[i];
        return;
    }
    if (!onMap)
        return;
    for (const char* icon : kIcons)
        if (spriteremaster::namedAs(name, icon)) {
            for (const LoadedTextureInfo& e : loadedTextures())
                if (e.handle.idx == tex.idx && std::strcmp(e.source, "sprite") == 0)
                    sampler |= BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT | BGFX_SAMPLER_MIP_POINT;
            return;
        }
}

}  // namespace mapart
}  // namespace manager
