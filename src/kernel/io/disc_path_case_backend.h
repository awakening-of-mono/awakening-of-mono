#pragma once
// Host disc paths whose case differs from the request. A loop-mounted ISO9660 disc lists `nico.dat`
// (map=normal lowercases) where 7z extraction and the game keep `NICO.DAT`. Windows already matches
// names ignoring case, so this exists only off Windows.

#include <string>

#ifndef _WIN32
#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <unordered_map>
#include <vector>
#endif

namespace kernel {

#ifndef _WIN32
// One listing per directory, taken the first time a name in it is missed: the disc does not change.
struct DiscDirCache {
    std::mutex mu;
    std::unordered_map<std::string, std::vector<std::string>> names;
};

inline DiscDirCache& discDirCache() {
    static DiscDirCache c;
    return c;
}

inline bool discNameEqualNoCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z')
            x = static_cast<char>(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = static_cast<char>(y - 'A' + 'a');
        if (x != y)
            return false;
    }
    return true;
}
#endif

// `path` with each missing component replaced by the one entry of its directory that matches it ignoring
// ASCII case; empty when a component has no match or nothing needed replacing. Always empty on Windows.
inline std::string discPathNoCase(const std::string& path) {
#ifdef _WIN32
    (void)path;
    return {};
#else
    namespace fs = std::filesystem;
    std::string out;
    size_t pos = 0;
    if (!path.empty() && path[0] == '/') {
        out = "/";
        pos = 1;
    }
    bool changed = false;
    DiscDirCache& cache = discDirCache();
    while (pos <= path.size()) {
        size_t end = path.find('/', pos);
        if (end == std::string::npos)
            end = path.size();
        const std::string comp = path.substr(pos, end - pos);
        pos = end + 1;
        if (comp.empty() || comp == "." || comp == "..") {
            if (!comp.empty())
                out += (out.empty() || out.back() == '/' ? "" : "/") + comp;
            continue;
        }
        const std::string dir = out.empty() ? std::string(".") : out;
        const std::string sep = out.empty() || out.back() == '/' ? "" : "/";
        std::error_code ec;
        if (fs::exists(fs::path(out + sep + comp), ec)) {
            out += sep + comp;
            continue;
        }
        std::string match;
        {
            std::lock_guard<std::mutex> lock(cache.mu);
            auto it = cache.names.find(dir);
            if (it == cache.names.end()) {
                std::vector<std::string> list;
                for (fs::directory_iterator d(fs::path(dir), ec), e; !ec && d != e; d.increment(ec))
                    list.push_back(d->path().filename().string());
                it = cache.names.emplace(dir, std::move(list)).first;
            }
            for (const std::string& n : it->second)
                if (discNameEqualNoCase(n, comp)) {
                    match = n;
                    break;
                }
        }
        if (match.empty())
            return {};
        out += sep + match;
        changed = true;
    }
    return changed ? out : std::string();
#endif
}

// `path` as it exists on the host: itself, or its case-insensitive match off Windows when it is missing.
inline std::string discHostPath(const std::string& path) {
#ifndef _WIN32
    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::path(path), ec)) {
        std::string alt = discPathNoCase(path);
        if (!alt.empty())
            return alt;
    }
#endif
    return path;
}

}  // namespace kernel
