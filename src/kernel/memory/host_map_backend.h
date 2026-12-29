#pragma once
// Android: what the system's Java runtime (ART) holds below 2 GB, read from /proc/self/maps, and whether the next start
// of the device can place it elsewhere. ART draws one address below kArtRandomEnd per device start; it places the
// large-object space and then the JIT cache there or behind the reservation of its main space, whichever is higher.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace kernel {
namespace ps2mem {
namespace hostmap {

struct Span {
    std::uintptr_t lo, hi;
    std::string name;
};

inline constexpr std::uintptr_t kArtRandomEnd = 0x40000000u;
inline constexpr std::uintptr_t kLowEnd = 0x80000000u;

inline bool isMainSpace(const Span& s) {
    return s.name.find("main space") != std::string::npos || s.name.find("Bump pointer space 1") != std::string::npos;
}
// The older collector's main space.
inline bool isRegionSpace(const Span& s) {
    return isMainSpace(s) && s.name.find("region space") != std::string::npos;
}
inline bool isLargeObjectSpace(const Span& s) {
    return s.name.find("large object space") != std::string::npos;
}
inline bool isJitCache(const Span& s) {
    return s.name.find("jit") != std::string::npos;
}

// The mappings below 2 GB, neighbours of one name joined.
inline std::vector<Span> parse(const std::string& maps) {
    std::vector<Span> out;
    for (std::size_t at = 0; at < maps.size();) {
        std::size_t end = maps.find('\n', at);
        if (end == std::string::npos)
            end = maps.size();
        const std::string line = maps.substr(at, end - at);
        at = end + 1;
        unsigned long long lo = 0, hi = 0;
        int name = 0;
        if (std::sscanf(line.c_str(), "%llx-%llx %*s %*s %*s %*s %n", &lo, &hi, &name) != 2 || lo >= kLowEnd)
            continue;
        std::string n = name > 0 && static_cast<std::size_t>(name) < line.size() ? line.substr(name) : "unnamed";
        if (!out.empty() && out.back().hi == lo && out.back().name == n)
            out.back().hi = static_cast<std::uintptr_t>(hi);
        else
            out.push_back({static_cast<std::uintptr_t>(lo), static_cast<std::uintptr_t>(hi), std::move(n)});
    }
    return out;
}

inline std::vector<Span> read() {
    std::string text;
    if (std::FILE* f = std::fopen("/proc/self/maps", "r")) {
        char buf[4096];
        for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
            text.append(buf, n);
        std::fclose(f);
    }
    return parse(text);
}

inline const Span* find(const std::vector<Span>& spans, std::uintptr_t lo, std::uintptr_t hi) {
    for (const Span& s : spans)
        if (s.lo < hi && s.hi > lo)
            return &s;
    return nullptr;
}

// "512m", "256M", "536870912" -> bytes, 0 when unreadable.
inline std::uint64_t heapBytes(const char* v) {
    char* end = nullptr;
    const std::uint64_t n = std::strtoull(v, &end, 10);
    const char u = end != v ? *end : 0;
    return u == 'k' || u == 'K' ? n << 10 : u == 'm' || u == 'M' ? n << 20 : u == 'g' || u == 'G' ? n << 30 : n;
}

// The regions of one layout, as [lo, hi).
struct Need {
    std::uintptr_t lo, hi;
};

// True when every layout is blocked by a space ART puts in the same place at each start of the device.
inline bool sameAtEveryStart(const std::vector<Span>& spans, const std::vector<std::vector<Need>>& layouts,
                             std::uint64_t heapSize) {
    const auto main = std::find_if(spans.begin(), spans.end(), isMainSpace);
    if (main == spans.end() || heapSize == 0 || (main->lo != 0x02000000u && main->lo != 0x12C00000u))
        return false;
    // The region space reserves the heap size twice.
    const std::uint64_t reserved = isRegionSpace(*main) ? 2 * heapSize : heapSize;
    const std::uint64_t behindMain = main->lo + reserved;
    const auto fixed = [&](const Span& s, const Need& n) {
        if (&s == &*main)
            return true;
        if (!isLargeObjectSpace(s) && !isJitCache(s))
            return false;
        if (behindMain >= kArtRandomEnd)
            return true;
        // Wherever the draw puts it, a large-object space this long reaches the end of the drawn range. Close to that
        // end it is a bad draw: the space's first objects lie where the game's memory must be.
        return isLargeObjectSpace(s) && n.lo == kArtRandomEnd && behindMain + (s.hi - s.lo) > kArtRandomEnd &&
               kArtRandomEnd - s.lo > 0x01000000u;
    };
    for (const std::vector<Need>& layout : layouts) {
        bool blocked = false;
        for (const Need& n : layout)
            for (const Span& s : spans)
                blocked = blocked || (s.lo < n.hi && s.hi > n.lo && fixed(s, n));
        if (!blocked)
            return false;
    }
    return !layouts.empty();
}

}  // namespace hostmap
}  // namespace ps2mem
}  // namespace kernel
