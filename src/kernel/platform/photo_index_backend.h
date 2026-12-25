#pragma once
// The photo album's index (PC feature, photo mode): every photo Save Photo
// wrote, kept in photo_album.txt inside the Screenshots folder with a thumbnail in its thumbnails/ subfolder. Only
// photos in the index are listed; other PNGs in the folder are not. Host files only, no game memory. The index is
// touched on the main thread only; thumbnails are written by the save's worker.
//
// photo_album.txt, version 1: the header line, then one tab-separated line per photo, oldest first:
//   AOM photo album 1
//   <file>\t<YYYY-MM-DD HH:MM:SS taken>\t<width>\t<height>\t<favourite 0|1>
#include <SDL.h>
#include <bimg/bimg.h>
#include <bx/allocator.h>
#include <bx/error.h>
#include <bx/file.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include "../save/mc_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace photo_index {

struct Entry {
    std::string file;   // photo_YYYY-MM-DD_HH-MM-SS[_N].png, in folder()
    std::string taken;  // YYYY-MM-DD HH:MM:SS, local time
    std::uint32_t w = 0, h = 0;
    bool favourite = false;
};

inline constexpr const char* kHeader = "AOM photo album 1";
inline constexpr const char* kIndexName = "photo_album.txt";
inline constexpr const char* kThumbDir = "thumbnails";
// HOST CHOICE: the thumbnail box (the album's 4:3 grid slot at 1280 x 960); the photo is fitted whole in it.
inline constexpr std::uint32_t kThumbW = 320, kThumbH = 240;

inline std::string utf8(const std::filesystem::path& p) {
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

// Screenshots beside the saves; AOM_PHOTO_DIR (setting or environment) in its place.
inline std::filesystem::path folder() {
    if (const char* d = ::kernel::platform::setting("AOM_PHOTO_DIR"); d != nullptr && *d != '\0')
        return std::filesystem::u8path(d);
    const std::filesystem::path saves = mcHostBase();
    return saves.has_parent_path() ? saves.parent_path() / "Screenshots" : std::filesystem::path("Screenshots");
}

inline std::filesystem::path photoPath(const std::string& file) {
    return folder() / std::filesystem::u8path(file);
}
inline std::filesystem::path thumbPath(const std::string& file) {
    return folder() / kThumbDir / std::filesystem::u8path(file);
}

// A name Save Photo could have written: no folder part, so a hand-edited index cannot reach outside the folder.
inline bool validName(const std::string& f) {
    return f.size() > 10 && f.compare(0, 6, "photo_") == 0 && f.compare(f.size() - 4, 4, ".png") == 0 &&
           f.find_first_of("/\\:\t") == std::string::npos && f.find("..") == std::string::npos;
}

struct State {
    std::string dir;  // the folder the entries were read from
    bool loaded = false;
    std::vector<Entry> entries;  // oldest first, as in the file
};
inline State& state() {
    static State s;
    return s;
}

inline bool save() {
    State& s = state();
    std::error_code ec;
    const std::filesystem::path dir = folder();
    std::filesystem::create_directories(dir, ec);
    const std::filesystem::path path = dir / kIndexName, tmp = dir / (std::string(kIndexName) + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        out << kHeader << '\n';
        for (const Entry& e : s.entries)
            out << e.file << '\t' << e.taken << '\t' << e.w << '\t' << e.h << '\t' << (e.favourite ? 1 : 0) << '\n';
        if (!out.flush())
            return false;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        SDL_Log("[photo-index] could not write %s: %s", utf8(path).c_str(), ec.message().c_str());
        return false;
    }
    return true;
}

inline bool parseLine(const std::string& line, Entry& e) {
    std::vector<std::string> f;
    std::size_t at = 0;
    for (;;) {
        const std::size_t t = line.find('\t', at);
        f.push_back(line.substr(at, t == std::string::npos ? std::string::npos : t - at));
        if (t == std::string::npos)
            break;
        at = t + 1;
    }
    if (f.size() != 5 || !validName(f[0]) || f[1].size() != 19 || (f[4] != "0" && f[4] != "1"))
        return false;
    char* end = nullptr;
    const unsigned long w = std::strtoul(f[2].c_str(), &end, 10);
    if (*end != '\0' || w == 0 || w > 65535)
        return false;
    const unsigned long h = std::strtoul(f[3].c_str(), &end, 10);
    if (*end != '\0' || h == 0 || h > 65535)
        return false;
    e = {f[0], f[1], static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h), f[4] == "1"};
    return true;
}

// Read once per folder. A missing index is empty; a corrupt or other-version one is rebuilt empty; entries whose
// photo is gone are dropped with their thumbnail.
inline State& load() {
    State& s = state();
    const std::filesystem::path dir = folder();
    const std::string key = utf8(dir);
    if (s.loaded && s.dir == key)
        return s;
    s.loaded = true;
    s.dir = key;
    s.entries.clear();
    const std::filesystem::path path = dir / kIndexName;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return s;
    std::string line;
    bool bad = !std::getline(in, line);
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    if (!bad && line != kHeader) {
        SDL_Log("[photo-index] %s: unknown header '%.40s', the index is rebuilt empty", utf8(path).c_str(),
                line.c_str());
        in.close();
        save();
        return s;
    }
    int lineNo = 1;
    while (!bad && std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        Entry e;
        if (!parseLine(line, e))
            bad = true;
        else
            s.entries.push_back(std::move(e));
    }
    in.close();
    if (bad) {
        SDL_Log("[photo-index] %s: corrupt at line %d, the index is rebuilt empty", utf8(path).c_str(), lineNo);
        s.entries.clear();
        save();
        return s;
    }
    std::error_code ec;
    const std::size_t before = s.entries.size();
    s.entries.erase(std::remove_if(s.entries.begin(), s.entries.end(),
                                   [&](const Entry& e) {
                                       if (std::filesystem::exists(photoPath(e.file), ec))
                                           return false;
                                       SDL_Log("[photo-index] %s is gone, its entry dropped", e.file.c_str());
                                       std::filesystem::remove(thumbPath(e.file), ec);
                                       return true;
                                   }),
                    s.entries.end());
    if (s.entries.size() != before)
        save();
    SDL_Log("[photo-index] %s: %zu photos", utf8(path).c_str(), s.entries.size());
    return s;
}

// Newest first (by the time taken; photos of the same second in the order saved); favourites only when asked.
inline std::vector<Entry> list(bool favouritesOnly = false) {
    const State& s = load();
    std::vector<Entry> out;
    for (auto it = s.entries.rbegin(); it != s.entries.rend(); ++it)
        if (!favouritesOnly || it->favourite)
            out.push_back(*it);
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.taken > b.taken; });
    return out;
}

// Save Photo, once the photo is written: its entry, unfavoured.
inline bool add(const std::string& file, const std::string& taken, std::uint32_t w, std::uint32_t h) {
    State& s = load();
    if (!validName(file))
        return false;
    s.entries.erase(std::remove_if(s.entries.begin(), s.entries.end(), [&](const Entry& e) { return e.file == file; }),
                    s.entries.end());
    s.entries.push_back({file, taken, w, h, false});
    SDL_Log("[photo-index] added %s (%s, %ux%u)", file.c_str(), taken.c_str(), w, h);
    return save();
}

inline Entry* find(const std::string& file) {
    State& s = load();
    for (Entry& e : s.entries)
        if (e.file == file)
            return &e;
    return nullptr;
}

// The new favourite flag, saved; false when the photo is not in the index.
inline bool toggleFavourite(const std::string& file) {
    Entry* const e = find(file);
    if (e == nullptr)
        return false;
    e->favourite = !e->favourite;
    SDL_Log("[photo-index] %s favourite %d", file.c_str(), e->favourite ? 1 : 0);
    save();
    return e->favourite;
}

// The photo, its thumbnail and its entry. False when the photo is not in the index.
inline bool remove(const std::string& file) {
    State& s = load();
    if (find(file) == nullptr)
        return false;
    std::error_code ec;
    std::filesystem::remove(photoPath(file), ec);
    std::filesystem::remove(thumbPath(file), ec);
    s.entries.erase(std::remove_if(s.entries.begin(), s.entries.end(), [&](const Entry& e) { return e.file == file; }),
                    s.entries.end());
    SDL_Log("[photo-index] deleted %s", file.c_str());
    return save();
}

// The thumbnail's size: the photo fitted whole in kThumbW x kThumbH (never enlarged).
inline void thumbSize(std::uint32_t w, std::uint32_t h, std::uint32_t& tw, std::uint32_t& th) {
    const float k = std::min({1.0f, static_cast<float>(kThumbW) / static_cast<float>(w),
                              static_cast<float>(kThumbH) / static_cast<float>(h)});
    tw = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(static_cast<float>(w) * k)));
    th = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(static_cast<float>(h) * k)));
}

inline bool writePng(const std::filesystem::path& path, const std::uint8_t* rgba, std::uint32_t w, std::uint32_t h) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    bx::FileWriter writer;
    bx::Error err;
    if (!bx::open(&writer, bx::FilePath(utf8(path).c_str()), false, &err))
        return false;
    bimg::imageWritePng(&writer, w, h, w * 4u, rgba, bimg::TextureFormat::RGBA8, false, &err);
    bx::close(&writer);
    return err.isOk();
}

// The save's worker, after the photo: `rgba` (w x h, top-down) area-averaged to thumbSize and written to `path`
// (thumbPath, worked out on the main thread).
inline bool writeThumbnail(const std::filesystem::path& path, const std::uint8_t* rgba, std::uint32_t w,
                           std::uint32_t h) {
    std::uint32_t tw = 0, th = 0;
    thumbSize(w, h, tw, th);
    std::vector<std::uint8_t> out(static_cast<std::size_t>(tw) * th * 4u);
    const double kx = static_cast<double>(w) / tw, ky = static_cast<double>(h) / th;
    for (std::uint32_t y = 0; y < th; ++y) {
        const double y0 = y * ky, y1 = y0 + ky;
        for (std::uint32_t x = 0; x < tw; ++x) {
            const double x0 = x * kx, x1 = x0 + kx;
            double acc[4] = {}, total = 0.0;
            for (std::uint32_t sy = static_cast<std::uint32_t>(y0); sy < h && sy < y1; ++sy) {
                const double wy = std::min(y1, sy + 1.0) - std::max(y0, static_cast<double>(sy));
                for (std::uint32_t sx = static_cast<std::uint32_t>(x0); sx < w && sx < x1; ++sx) {
                    const double wgt = wy * (std::min(x1, sx + 1.0) - std::max(x0, static_cast<double>(sx)));
                    const std::uint8_t* const p = &rgba[(static_cast<std::size_t>(sy) * w + sx) * 4u];
                    for (int c = 0; c < 4; ++c)
                        acc[c] += p[c] * wgt;
                    total += wgt;
                }
            }
            std::uint8_t* const o = &out[(static_cast<std::size_t>(y) * tw + x) * 4u];
            for (int c = 0; c < 4; ++c)
                o[c] = static_cast<std::uint8_t>(std::clamp(std::lround(acc[c] / total), 0l, 255l));
        }
    }
    return writePng(path, out.data(), tw, th);
}

// A PNG decoded to RGBA8, top-down. For the album page's textures.
inline bool decode(const std::filesystem::path& path, std::vector<std::uint8_t>& rgba, std::uint32_t& w,
                   std::uint32_t& h) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f)
        return false;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(f.tellg()));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    static bx::DefaultAllocator s_alloc;
    bx::Error err;
    bimg::ImageContainer* const ic = bimg::imageParse(&s_alloc, bytes.data(), static_cast<std::uint32_t>(bytes.size()),
                                                      bimg::TextureFormat::RGBA8, &err);
    if (ic == nullptr)
        return false;
    w = ic->m_width;
    h = ic->m_height;
    bimg::ImageMip mip;
    const bool ok = w != 0 && h != 0 && bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
                    mip.m_size >= static_cast<std::size_t>(w) * h * 4;
    if (ok)
        rgba.assign(mip.m_data, mip.m_data + static_cast<std::size_t>(w) * h * 4);
    bimg::imageFree(ic);
    return ok;
}
inline bool loadThumbnail(const std::string& file, std::vector<std::uint8_t>& rgba, std::uint32_t& w,
                          std::uint32_t& h) {
    return validName(file) && decode(thumbPath(file), rgba, w, h);
}
inline bool loadPhoto(const std::string& file, std::vector<std::uint8_t>& rgba, std::uint32_t& w, std::uint32_t& h) {
    return validName(file) && decode(photoPath(file), rgba, w, h);
}

}  // namespace photo_index
}  // namespace kernel
