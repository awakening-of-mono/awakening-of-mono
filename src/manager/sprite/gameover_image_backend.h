#pragma once
// Host re-rendered game-over images (PC upgrade, gameover_images):
// the cached image of a game_over_bg_ texture (kernel/io/gameover_pack_backend.h) as an alpha-only texture with its
// mips, read on a worker thread the first time the texture is drawn; until it is ready, and when there is none,
// SpriteBackend::draw keeps the original.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "../../kernel/io/gameover_pack_backend.h"
#include "../../kernel/platform/detached_worker_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/render/gs_path1_backend.h"
#include "sprite_remaster_backend.h"
#include "../tex/nto_header_struct.h"

extern "C" int32_t texObjListHead;  // 0x4030fd54

namespace manager {
namespace gameoverart {

// gameover_images: 0 the original textures, else (the default) the re-rendered images. Re-read after a save.
inline bool on() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != ::kernel::platform::settingsGeneration()) {
        seen = ::kernel::platform::settingsGeneration();
        const char* v = ::kernel::platform::setting("AOM_GAMEOVER_IMAGES");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

struct Image {
    bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
    uint32_t w = 0, h = 0;
};

struct Job {
    std::string name;
    uint32_t maxSize = 0;
    bool alphaOnly = true;
    // Set by the worker: the levels (largest first), packed, or empty when the image could not be made.
    std::vector<uint8_t> levels;
    uint32_t w = 0, h = 0, count = 0;
};

struct Slot {
    enum class State { Loading, Ready, None } state = State::Loading;
    Image image;
    int missing = 0;  // ticks the texture has been out of the game's list
    bool drawnEarly = false;
};

struct Cache {
    std::mutex mu;
    std::vector<std::shared_ptr<Job>> finished;  // the worker's results, taken on the render thread
    std::map<std::string, Slot> slots;
};

inline Cache& cache() {
    static Cache c;
    return c;
}

// The image's alpha, halved by 2 x 2 averages while it is past maxSize, then its mip chain down to 1 x 1.
inline bool decode(Job& job) {
    const std::filesystem::path path = ::kernel::gameover::cachedImage(job.name);
    if (path.empty())
        return false;
    std::vector<uint8_t> a;
    if (!::kernel::gameover::readFile(path, a) || a.size() < 12 || std::memcmp(a.data(), "GOA8", 4) != 0)
        return false;
    uint32_t w = 0, h = 0;
    std::memcpy(&w, a.data() + 4, 4);
    std::memcpy(&h, a.data() + 8, 4);
    if (w == 0 || h == 0 || a.size() != 12 + static_cast<size_t>(w) * h)
        return false;
    a.erase(a.begin(), a.begin() + 12);
    auto halve = [](const std::vector<uint8_t>& src, uint32_t sw, uint32_t sh, uint32_t& dw, uint32_t& dh) {
        dw = std::max(1u, sw / 2);
        dh = std::max(1u, sh / 2);
        std::vector<uint8_t> d(static_cast<size_t>(dw) * dh);
        for (uint32_t y = 0; y < dh; ++y)
            for (uint32_t x = 0; x < dw; ++x) {
                const uint32_t x0 = std::min(sw - 1, x * 2), x1 = std::min(sw - 1, x * 2 + 1);
                const uint32_t y0 = std::min(sh - 1, y * 2), y1 = std::min(sh - 1, y * 2 + 1);
                const uint32_t s = src[static_cast<size_t>(y0) * sw + x0] + src[static_cast<size_t>(y0) * sw + x1] +
                                   src[static_cast<size_t>(y1) * sw + x0] + src[static_cast<size_t>(y1) * sw + x1];
                d[static_cast<size_t>(y) * dw + x] = static_cast<uint8_t>((s + 2) / 4);
            }
        return d;
    };
    while (job.maxSize > 0 && (w > job.maxSize || h > job.maxSize)) {
        uint32_t nw, nh;
        a = halve(a, w, h, nw, nh);
        w = nw;
        h = nh;
    }
    job.w = w;
    job.h = h;
    job.count = 0;
    std::vector<uint8_t> level = a;
    uint32_t lw = w, lh = h;
    for (;;) {
        if (job.alphaOnly) {
            job.levels.insert(job.levels.end(), level.begin(), level.end());
        } else {
            const size_t at = job.levels.size();
            job.levels.resize(at + level.size() * 4, 0);
            for (size_t i = 0; i < level.size(); ++i)
                job.levels[at + i * 4 + 3] = level[i];
        }
        ++job.count;
        if (lw == 1 && lh == 1)
            break;
        uint32_t nw, nh;
        level = halve(level, lw, lh, nw, nh);
        lw = nw;
        lh = nh;
    }
    return true;
}

inline int worker(void* p) {
    std::shared_ptr<Job> job = *static_cast<std::shared_ptr<Job>*>(p);
    delete static_cast<std::shared_ptr<Job>*>(p);
    const uint64_t t0 = SDL_GetPerformanceCounter();
    if (!decode(*job))
        job->levels.clear();
    const double ms = 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                      static_cast<double>(SDL_GetPerformanceFrequency());
    std::fprintf(stderr, "[gameover] %s: %s (%.0f ms)\n", job->name.c_str(),
                 job->levels.empty() ? "no re-rendered image, the original is drawn" : "re-rendered image ready", ms);
    std::fflush(stderr);
    {
        std::lock_guard<std::mutex> lock(cache().mu);
        cache().finished.push_back(std::move(job));
    }
    --::kernel::platform::detachedWorkers();
    return 0;
}

// The texture's name in its NTO2 header without the file's ".nto".
inline std::string nameAt(uint32_t addr) {
    namespace pm = ::kernel::ps2mem;
    std::string s;
    while (addr != 0 && s.size() < 63 && pm::isMapped(addr + static_cast<uint32_t>(s.size()), 1)) {
        const char c = *pm::ps2ptr<const char>(addr + static_cast<uint32_t>(s.size()));
        if (c == '\0' || c == '.')
            break;
        s += c;
    }
    return s;
}

// Upload what the workers finished. Bytes: an A8 image takes its width x height, a third more for its mips.
inline void collect() {
    Cache& c = cache();
    std::vector<std::shared_ptr<Job>> done;
    {
        std::lock_guard<std::mutex> lock(c.mu);
        done.swap(c.finished);
    }
    for (const std::shared_ptr<Job>& j : done) {
        auto it = c.slots.find(j->name);
        if (it == c.slots.end())
            continue;  // released while it loaded
        Slot& s = it->second;
        if (j->levels.empty() || j->w > 0xFFFFu || j->h > 0xFFFFu) {
            s.state = Slot::State::None;
            continue;
        }
        const bgfx::Memory* mem = bgfx::copy(j->levels.data(), static_cast<uint32_t>(j->levels.size()));
        s.image.handle = bgfx::createTexture2D(static_cast<uint16_t>(j->w), static_cast<uint16_t>(j->h), j->count > 1,
                                               1, j->alphaOnly ? bgfx::TextureFormat::A8 : bgfx::TextureFormat::RGBA8,
                                               BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP, mem);
        s.image.w = j->w;
        s.image.h = j->h;
        s.state = bgfx::isValid(s.image.handle) ? Slot::State::Ready : Slot::State::None;
        std::fprintf(stderr, "[gameover] %s: %ux%u %s texture, %zu bytes with its mips\n", j->name.c_str(), j->w, j->h,
                     j->alphaOnly ? "A8" : "RGBA8", j->levels.size());
        std::fflush(stderr);
    }
}

inline void load(const std::string& name) {
    Cache& c = cache();
    if (c.slots.count(name))
        return;
    Slot& s = c.slots[name];
    auto job = std::make_shared<Job>();
    job->name = name;
    const bgfx::Caps* caps = bgfx::getCaps();
    job->maxSize = caps->limits.maxTextureSize;
    job->alphaOnly = (caps->formats[bgfx::TextureFormat::A8] & BGFX_CAPS_FORMAT_TEXTURE_2D) != 0;
    auto* arg = new std::shared_ptr<Job>(job);
    ++::kernel::platform::detachedWorkers();
    SDL_Thread* t = SDL_CreateThread(worker, "gameover-image", arg);
    if (!t) {
        --::kernel::platform::detachedWorkers();
        delete arg;
        s.state = Slot::State::None;
        return;
    }
    SDL_DetachThread(t);
}

// Once a frame, before the tick: the image of every game_over_bg_ texture the game holds now (texObjListHead's list,
// as texSearchMopByName walks it: a fight's stage loads its colossus's), and the default's, is made ahead of any game
// over, so the screen shows it on its first frame; one whose texture has left the list for a second is released. With
// gameover_images off, all are released.
inline void tick() {
    namespace pm = ::kernel::ps2mem;
    Cache& c = cache();
    collect();
    static uint32_t n = 0;
    if (n++ % 5 != 0)
        return;
    std::set<std::string> want;
    if (on() && !::kernel::gameover::packIndex().empty()) {
        want.insert("game_over_bg_default");
        uint32_t node = static_cast<uint32_t>(::texObjListHead);
        for (int guard = 0; node != 0 && guard < 8192 && pm::isMapped(node, 16); ++guard) {
            const uint32_t mop = pm::ps2ptr<const ::manager::TexListNode>(node)->clutRecord;
            const uint32_t texObj =
                pm::isMapped(mop + 40u, 4) ? pm::ps2ptr<const ::manager::TexClutRecord>(mop)->texObject : 0u;
            const std::string name = nameAt(spriteremaster::ntoNameAddr(texObj));
            if (name.compare(0, 13, "game_over_bg_") == 0)
                want.insert(name);
            node = pm::ps2ptr<const ::manager::TexListNode>(node)->next;
        }
    }
    for (const std::string& name : want)
        if (::kernel::gameover::packEntry(name)) {
            load(name);
            c.slots[name].missing = 0;
        }
    for (auto it = c.slots.begin(); it != c.slots.end();) {
        if (!want.count(it->first) && ++it->second.missing >= 12) {
            if (bgfx::isValid(it->second.image.handle))
                bgfx::destroy(it->second.image.handle);
            it = c.slots.erase(it);
        } else {
            ++it;
        }
    }
}

// The re-rendered image for the texture whose header name is at nameAddr, or nullptr when it has none or is not yet
// made (tick starts it; a texture it has not seen starts here).
inline const Image* forName(uint32_t nameAddr) {
    if (!on())
        return nullptr;
    const std::string name = nameAt(nameAddr);
    if (name.empty() || !::kernel::gameover::packEntry(name))
        return nullptr;
    collect();
    Cache& c = cache();
    auto it = c.slots.find(name);
    if (it == c.slots.end()) {
        load(name);
        c.slots[name].drawnEarly = true;
        std::fprintf(stderr, "[gameover] %s: drawn before its image was made; the original shows meanwhile\n",
                     name.c_str());
        return nullptr;
    }
    it->second.missing = 0;
    if (it->second.state == Slot::State::Loading && !it->second.drawnEarly) {
        it->second.drawnEarly = true;
        std::fprintf(stderr, "[gameover] %s: drawn before its image was made; the original shows meanwhile\n",
                     name.c_str());
    }
    return it->second.state == Slot::State::Ready ? &it->second.image : nullptr;
}

}  // namespace gameoverart
}  // namespace manager
