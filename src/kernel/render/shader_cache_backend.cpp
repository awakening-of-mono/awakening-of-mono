#include "shader_cache_backend.h"
#include "../platform/data_location_backend.h"
#include "../platform/settings_backend.h"

#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bx/hash.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace aom {
namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kMagic = 0x43534F41u;  // "AOSC"
constexpr uint32_t kVersion = 1;
// The file's payload; beyond it the entries this run did not use are dropped first. AOM_SHADER_CACHE_KB overrides.
constexpr uint64_t kCapBytes = 64ull << 20;
constexpr uint32_t kEntryMax = 8u << 20;
// Vulkan's VkPipelineCacheHeaderVersionOne leads every pipeline cache blob: headerSize, headerVersion (1), vendorID,
// deviceID, then the driver's pipelineCacheUUID at byte 16.
constexpr uint32_t kVkHeaderSize = 32;
constexpr uint32_t kVkUuidAt = 16;

struct FileHeader {
    uint32_t magic, version, renderer;
    uint16_t vendor, device;
    uint32_t generation, count;
    uint8_t driver[16];  // Vulkan: the pipelineCacheUUID the entries were made with
    uint64_t check;      // of the bytes above
};
struct EntryHeader {
    uint64_t id;
    uint32_t size, generation;  // generation: the last run that used the entry
    uint64_t check;             // of the entry's bytes
};
static_assert(sizeof(FileHeader) == 48 && sizeof(EntryHeader) == 24, "file layout");

using Blob = std::shared_ptr<const std::vector<uint8_t>>;
struct Entry {
    Blob data;
    uint64_t check;
    uint32_t generation;
    bool verified;  // its bytes matched check (tested at the first use, before bgfx is told it exists)
};

struct State {
    std::mutex m;
    bool open = false;
    bool enabled = false;  // a file is in use
    bool trace = false;
    bool failed = false;  // a write failed: no more tries this run
    std::filesystem::path path;
    const char* name = nullptr;
    uint32_t renderer = 0;
    uint16_t vendor = 0, device = 0;
    uint32_t generation = 1;
    uint8_t driver[16] = {};
    bool driverKnown = false;
    uint64_t cap = kCapBytes;
    std::unordered_map<uint64_t, Entry> entries;
    uint64_t bytes = 0;
    bool dirty = false;
    Clock::time_point firstDirty{}, lastDirty{};
    uint64_t pendingId = 0;
    Blob pending;
    uint64_t probeId = 0;
    Clock::time_point probeAt{};
    bool probing = false;
    uint32_t asked = 0, found = 0, stored = 0, unchanged = 0, refused = 0, writes = 0;
    uint32_t made = 0;
    double madeMs = 0.0, madeMaxMs = 0.0;
    std::thread writer;
    std::condition_variable cv;
    bool stop = false;
    std::mutex io;  // one file write at a time
};

// Never destroyed: the writer thread may still hold it while the process exits.
State& state() {
    static State* s = new State();
    return *s;
}

uint64_t checkOf(const void* p, size_t n) {
    bx::HashMurmur3_64 h;
    h.begin(0x414F4D53u);
    h.add(p, static_cast<int32_t>(n));
    return h.end();
}

double msBetween(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

const char* fileName(bgfx::RendererType::Enum r) {
    switch (r) {
    case bgfx::RendererType::Vulkan:
        return "vulkan";
    case bgfx::RendererType::OpenGLES:
        return "gles";
    case bgfx::RendererType::OpenGL:
        return "gl";
    default:
        return nullptr;  // D3D11 and Noop never ask; D3D12 is not offered
    }
}

bool sameDriver(const State& s, const std::vector<uint8_t>& d) {
    return d.size() >= kVkHeaderSize && std::memcmp(d.data() + kVkUuidAt, s.driver, 16) == 0;
}

void dropEntry(State& s, std::unordered_map<uint64_t, Entry>::iterator it) {
    s.bytes -= it->second.data->size();
    s.entries.erase(it);
}

void markDirty(State& s) {
    const Clock::time_point t = Clock::now();
    if (!s.dirty)
        s.firstDirty = t;
    s.dirty = true;
    s.lastDirty = t;
}

// The file as it is on disk, or nothing: a short, unreadable or foreign file is ignored whole (the next write
// replaces it).
void load(State& s) {
    const Clock::time_point t0 = Clock::now();
    const std::string shown = kernel::platform::dataPathToUtf8(s.path);
    std::FILE* f = kernel::platform::dataOpen(s.path, "rb");
    if (!f) {
        SDL_Log("[shader-cache] %s: none yet", shown.c_str());
        return;
    }
    std::vector<uint8_t> buf;
    bool readOk = std::fseek(f, 0, SEEK_END) == 0;
    const long size = readOk ? std::ftell(f) : -1;
    readOk =
        readOk && size >= 0 && static_cast<uint64_t>(size) <= s.cap + (16u << 20) && std::fseek(f, 0, SEEK_SET) == 0;
    if (readOk) {
        buf.resize(static_cast<size_t>(size));
        readOk = buf.empty() || std::fread(buf.data(), 1, buf.size(), f) == buf.size();
    }
    std::fclose(f);
    const char* why = nullptr;
    FileHeader h{};
    if (!readOk)
        why = "unreadable or over the size limit";
    else if (buf.size() < sizeof h)
        why = "short";
    if (!why) {
        std::memcpy(&h, buf.data(), sizeof h);
        if (h.magic != kMagic || h.version != kVersion || h.check != checkOf(&h, offsetof(FileHeader, check)))
            why = "not a cache file of this version";
        else if (h.renderer != s.renderer || h.vendor != s.vendor || h.device != s.device)
            why = "made on another renderer or GPU";
    }
    std::unordered_map<uint64_t, Entry> entries;
    uint64_t bytes = 0;
    size_t at = sizeof h;
    for (uint32_t i = 0; !why && i < h.count; ++i) {
        EntryHeader e{};
        if (buf.size() - at < sizeof e) {
            why = "short";
            break;
        }
        std::memcpy(&e, buf.data() + at, sizeof e);
        at += sizeof e;
        if (e.size == 0 || e.size > kEntryMax || buf.size() - at < e.size) {
            why = "short";
            break;
        }
        auto blob = std::make_shared<std::vector<uint8_t>>(buf.begin() + at, buf.begin() + at + e.size);
        at += e.size;
        bytes += e.size;
        entries[e.id] = Entry{std::move(blob), e.check, e.generation, false};
    }
    if (!why && at != buf.size())
        why = "longer than its entries";
    if (why) {
        SDL_Log("[shader-cache] %s: %s, ignored (rebuilt as shaders are made)", shown.c_str(), why);
        return;
    }
    s.entries = std::move(entries);
    s.bytes = bytes;
    s.generation = h.generation + 1;
    std::memcpy(s.driver, h.driver, sizeof s.driver);
    SDL_Log("[shader-cache] %s: %zu entries, %.2f MB, read in %.1f ms", shown.c_str(), s.entries.size(),
            static_cast<double>(s.bytes) / (1 << 20), msBetween(t0, Clock::now()));
}

// Writes the entries to <file>.tmp and renames it over the file. Beyond the cap the entries used longest ago go.
void flush(State& s) {
    std::lock_guard<std::mutex> io(s.io);
    std::vector<std::pair<uint64_t, Entry>> snap;
    FileHeader h{};
    std::filesystem::path path;
    {
        std::lock_guard<std::mutex> lk(s.m);
        if (!s.enabled || !s.dirty || s.failed)
            return;
        s.dirty = false;
        snap.assign(s.entries.begin(), s.entries.end());
        h.magic = kMagic;
        h.version = kVersion;
        h.renderer = s.renderer;
        h.vendor = s.vendor;
        h.device = s.device;
        h.generation = s.generation;
        std::memcpy(h.driver, s.driver, sizeof h.driver);
        path = s.path;
    }
    const Clock::time_point t0 = Clock::now();
    std::sort(snap.begin(), snap.end(), [](const auto& a, const auto& b) {
        return a.second.generation != b.second.generation ? a.second.generation > b.second.generation
                                                          : a.first < b.first;
    });
    uint64_t total = 0;
    size_t keep = 0;
    for (; keep < snap.size() && total + snap[keep].second.data->size() <= s.cap; ++keep)
        total += snap[keep].second.data->size();
    if (keep < snap.size()) {
        std::lock_guard<std::mutex> lk(s.m);
        for (size_t i = keep; i < snap.size(); ++i) {
            auto it = s.entries.find(snap[i].first);
            if (it != s.entries.end() && it->second.data == snap[i].second.data)
                dropEntry(s, it);
        }
        SDL_Log("[shader-cache] over %llu KB: %zu entries used longest ago dropped",
                static_cast<unsigned long long>(s.cap >> 10), snap.size() - keep);
        snap.resize(keep);
    }
    h.count = static_cast<uint32_t>(snap.size());
    h.check = checkOf(&h, offsetof(FileHeader, check));
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    std::FILE* f = kernel::platform::dataOpen(tmp, "wb");
    bool ok = f != nullptr && std::fwrite(&h, sizeof h, 1, f) == 1;
    for (size_t i = 0; ok && i < snap.size(); ++i) {
        const Entry& e = snap[i].second;
        const EntryHeader eh{snap[i].first, static_cast<uint32_t>(e.data->size()), e.generation, e.check};
        ok = std::fwrite(&eh, sizeof eh, 1, f) == 1 &&
             std::fwrite(e.data->data(), 1, e.data->size(), f) == e.data->size();
    }
    if (f) {
        ok = std::fflush(f) == 0 && ok;
#ifdef _WIN32
        ok = _commit(_fileno(f)) == 0 && ok;
#else
        ok = fsync(fileno(f)) == 0 && ok;
#endif
        ok = std::fclose(f) == 0 && ok;
    }
    std::error_code ec;
    if (ok)
        std::filesystem::rename(tmp, path, ec);
    if (!ok || ec) {
        std::filesystem::remove(tmp, ec);
        std::lock_guard<std::mutex> lk(s.m);
        s.failed = true;
        SDL_Log("[shader-cache] cannot write %s: the cache stays in memory this run",
                kernel::platform::dataPathToUtf8(path).c_str());
        return;
    }
    std::lock_guard<std::mutex> lk(s.m);
    ++s.writes;
    SDL_Log("[shader-cache] wrote %u entries, %.2f MB in %.1f ms", h.count, static_cast<double>(total) / (1 << 20),
            msBetween(t0, Clock::now()));
}

// A write waits until no new entry came for 3 s, or 30 s after the first unwritten one.
void writerLoop() {
    State& s = state();
    std::unique_lock<std::mutex> lk(s.m);
    while (!s.stop) {
        s.cv.wait_for(lk, std::chrono::seconds(1));
        if (s.stop || !s.dirty || s.failed)
            continue;
        const Clock::time_point t = Clock::now();
        if (t - s.lastDirty < std::chrono::seconds(3) && t - s.firstDirty < std::chrono::seconds(30))
            continue;
        lk.unlock();
        flush(s);
        lk.lock();
    }
}

// The first Vulkan blob of a run names the driver; entries another driver made are dropped.
void noteVulkanDriver(State& s, const uint8_t* d, uint32_t n) {
    if (s.driverKnown || n < kVkHeaderSize)
        return;
    uint32_t headerSize = 0, headerVersion = 0;
    std::memcpy(&headerSize, d, 4);
    std::memcpy(&headerVersion, d + 4, 4);
    if (headerSize < kVkHeaderSize || headerVersion != 1)
        return;
    s.driverKnown = true;
    if (std::memcmp(s.driver, d + kVkUuidAt, 16) == 0)
        return;
    std::memcpy(s.driver, d + kVkUuidAt, 16);
    size_t dropped = 0;
    for (auto it = s.entries.begin(); it != s.entries.end();) {
        if (sameDriver(s, *it->second.data)) {
            ++it;
            continue;
        }
        auto next = std::next(it);
        dropEntry(s, it);
        it = next;
        ++dropped;
    }
    if (dropped > 0) {
        SDL_Log("[shader-cache] the Vulkan driver changed: %zu entries dropped", dropped);
        markDirty(s);
    }
}

// bgfx's own programs (debug text, clear quads) are made inside bgfx::init, after the caps are set: the first
// callback opens the file when that comes before shaderCacheOpen.
void openLocked(State& s) {
    if (s.open)
        return;
    s.open = true;
    s.trace = std::getenv("AOM_SHADER_CACHE_TRACE") != nullptr;
    const bgfx::Caps* caps = bgfx::getCaps();
    s.name = caps ? fileName(caps->rendererType) : nullptr;
    if (s.name == nullptr)
        return;
    s.renderer = static_cast<uint32_t>(caps->rendererType);
    s.vendor = caps->vendorId;
    s.device = caps->deviceId;
    if (const char* kb = std::getenv("AOM_SHADER_CACHE_KB"); kb && std::atoi(kb) > 0)
        s.cap = static_cast<uint64_t>(std::atoi(kb)) << 10;
    const std::string& settings = kernel::platform::SettingsBackend::get().path;
    const char* env = std::getenv("AOM_SHADER_CACHE");
    if (env && std::strcmp(env, "0") == 0) {
        SDL_Log("[shader-cache] off (AOM_SHADER_CACHE=0)");
        return;
    }
    if (settings.empty())
        return;
    s.path = kernel::platform::dataPathFromUtf8(settings.c_str()).parent_path() /
             (std::string("aom_shader_cache_") + s.name + ".bin");
    s.enabled = true;
    load(s);
    s.stop = false;
    s.writer = std::thread(writerLoop);
}

}  // namespace

void shaderCacheOpen() {
    State& s = state();
    std::lock_guard<std::mutex> lk(s.m);
    openLocked(s);
}

void shaderCacheClose() {
    State& s = state();
    {
        std::lock_guard<std::mutex> lk(s.m);
        if (!s.open)
            return;
        s.stop = true;
    }
    s.cv.notify_all();
    if (s.writer.joinable())
        s.writer.join();
    flush(s);
    std::lock_guard<std::mutex> lk(s.m);
    if (s.name != nullptr && s.asked > 0)
        SDL_Log("[shader-cache] %s: %u asked, %u found, %u stored, %u unchanged, %u refused; %u made in %.0f ms "
                "(longest %.1f ms); %zu entries, %.2f MB, %u file writes",
                s.name, s.asked, s.found, s.stored, s.unchanged, s.refused, s.made, s.madeMs, s.madeMaxMs,
                s.entries.size(), static_cast<double>(s.bytes) / (1 << 20), s.writes);
    s.entries.clear();
    s.pending.reset();
    s.bytes = 0;
    s.open = s.enabled = s.failed = s.dirty = s.driverKnown = s.probing = false;
    s.generation = 1;
    std::memset(s.driver, 0, sizeof s.driver);
    s.cap = kCapBytes;
    s.asked = s.found = s.stored = s.unchanged = s.refused = s.writes = s.made = 0;
    s.madeMs = s.madeMaxMs = 0.0;
}

uint32_t shaderCacheReadSize(uint64_t id) {
    State& s = state();
    std::lock_guard<std::mutex> lk(s.m);
    openLocked(s);
    ++s.asked;
    s.probeId = id;
    s.probeAt = Clock::now();
    s.probing = true;
    s.pending.reset();
    if (!s.enabled)
        return 0;
    auto it = s.entries.find(id);
    if (it == s.entries.end())
        return 0;
    Entry& e = it->second;
    if (!e.verified) {
        if (checkOf(e.data->data(), e.data->size()) != e.check) {
            SDL_Log("[shader-cache] entry %016llx: bad checksum, dropped", static_cast<unsigned long long>(id));
            ++s.refused;
            dropEntry(s, it);
            markDirty(s);
            return 0;
        }
        e.verified = true;
    }
    if (s.renderer == bgfx::RendererType::Vulkan && s.driverKnown && !sameDriver(s, *e.data)) {
        ++s.refused;
        dropEntry(s, it);
        markDirty(s);
        return 0;
    }
    e.generation = s.generation;
    s.pendingId = id;
    s.pending = e.data;
    ++s.found;
    return static_cast<uint32_t>(e.data->size());
}

bool shaderCacheRead(uint64_t id, void* data, uint32_t size) {
    State& s = state();
    std::lock_guard<std::mutex> lk(s.m);
    Blob b = s.pendingId == id ? std::move(s.pending) : Blob();
    s.pending.reset();
    if (!b || b->size() != size)
        return false;
    std::memcpy(data, b->data(), size);
    return true;
}

void shaderCacheWrite(uint64_t id, const void* data, uint32_t size) {
    const Clock::time_point t = Clock::now();
    State& s = state();
    std::lock_guard<std::mutex> lk(s.m);
    openLocked(s);
    if (s.probing && s.probeId == id) {
        const double ms = msBetween(s.probeAt, t);
        ++s.made;
        s.madeMs += ms;
        s.madeMaxMs = std::max(s.madeMaxMs, ms);
        if (s.trace)
            SDL_Log("[shader-cache] made %016llx in %.2f ms (%u B) at perf %llu", static_cast<unsigned long long>(id),
                    ms, size, static_cast<unsigned long long>(SDL_GetPerformanceCounter()));
    }
    s.probing = false;
    if (!s.enabled || size == 0 || size > kEntryMax)
        return;
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    if (s.renderer == bgfx::RendererType::Vulkan)
        noteVulkanDriver(s, bytes, size);
    auto it = s.entries.find(id);
    if (it != s.entries.end() && it->second.data->size() == size &&
        std::memcmp(it->second.data->data(), bytes, size) == 0) {
        it->second.generation = s.generation;
        ++s.unchanged;
        return;
    }
    if (it != s.entries.end())
        dropEntry(s, it);
    auto blob = std::make_shared<std::vector<uint8_t>>(bytes, bytes + size);
    const uint64_t check = checkOf(blob->data(), blob->size());
    s.entries[id] = Entry{std::move(blob), check, s.generation, true};
    s.bytes += size;
    ++s.stored;
    markDirty(s);
}

}  // namespace aom
