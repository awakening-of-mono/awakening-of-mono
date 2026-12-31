#pragma once
// The smaller levels of a texture pack's compressed files (PC only). A BC1, BC2, BC3 or BC7 .dds without them costs the
// GPU a cache miss at nearly every texel once it is drawn smaller than it is, so the ones the file does not hold itself
// are made here, once, and kept in kPreparedFolder inside the pack: they go when the pack goes, and the pack's own
// files are never written. A few tiny ones are made at each load instead (kBlocksAtLoad). A kept file names the source
// it was made from by hash, so a changed source makes it again.
// A graphics chip that samples no BC format takes ASTC 4x4 instead, the same size: for it the whole file is converted,
// every level, and kept in the same way (kAstcEnding). Item::toAstc says for which formats.
// A Preparation makes them for a whole pack on low-priority threads, while a menu shows how far it is
// (gamecore/ui/texture_pack_prepare_backend.h). A texture whose levels are not there is drawn without them.
#include <SDL.h>
#include <bimg/bimg.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

#include "texture_astc_encode_backend.h"
#include "texture_block_encode_backend.h"
#include "texture_pack_install_backend.h"
#include "xxhash.h"

namespace manager {
namespace texprep {

namespace fs = std::filesystem;
namespace kp = ::kernel::platform;
using texinstall::kPreparedFolder;
using texinstall::Why;

struct Source {
    bimg::TextureFormat::Enum fmt = bimg::TextureFormat::Count;
    uint32_t w = 0, h = 0;
    uint32_t own = 1;  // the levels the file holds, from the first
    bool astc = false;  // kept: every level, as ASTC 4x4; else the ones the file does not hold, in its format
};

inline bool blockFormat(bimg::TextureFormat::Enum f) {
    return f == bimg::TextureFormat::BC1 || f == bimg::TextureFormat::BC2 || f == bimg::TextureFormat::BC3 ||
           f == bimg::TextureFormat::BC7;
}
inline size_t levelBytes(bimg::TextureFormat::Enum f, uint32_t w, uint32_t h) {
    return static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * (f == bimg::TextureFormat::BC1 ? 8 : 16);
}
inline uint32_t fullChain(uint32_t w, uint32_t h) {
    uint32_t n = 1;
    for (uint32_t s = std::max(w, h); s > 1; s /= 2)
        ++n;
    return n;
}
inline size_t levelBytes(const Source& s, uint32_t lod) {
    return levelBytes(s.fmt, std::max(1u, s.w >> lod), std::max(1u, s.h >> lod));
}
inline size_t ownBytes(const Source& s) {
    size_t n = 0;
    for (uint32_t lod = 0; lod < s.own; ++lod)
        n += levelBytes(s, lod);
    return n;
}
// The levels the file does not hold.
inline size_t lowerBytes(const Source& s) {
    size_t n = 0;
    for (uint32_t lod = s.own; lod < fullChain(s.w, s.h); ++lod)
        n += levelBytes(s, lod);
    return n;
}

// What is kept of it.
inline size_t madeBytes(const Source& s) {
    size_t n = 0;
    for (uint32_t lod = 0; s.astc && lod < fullChain(s.w, s.h); ++lod)
        n += levelBytes(bimg::TextureFormat::ASTC4x4, std::max(1u, s.w >> lod), std::max(1u, s.h >> lod));
    return s.astc ? n : lowerBytes(s);
}

inline void encodeLevel(bimg::TextureFormat::Enum f, const uint8_t* rgba, uint32_t w, uint32_t h, uint8_t* out,
                        const std::atomic<bool>& cancel) {
    texblock::Block b;
    for (uint32_t y = 0; y < (h + 3) / 4 && !cancel; ++y)
        for (uint32_t x = 0; x < (w + 3) / 4; ++x) {
            texblock::readBlock(rgba, w, h, x, y, b);
            if (f == bimg::TextureFormat::BC7)
                texblock::encodeBc7(b, out);
            else if (f == bimg::TextureFormat::ASTC4x4)
                texastc::encode(b, out);
            else if (f == bimg::TextureFormat::BC3)
                texblock::encodeBc3(b, out);
            else if (f == bimg::TextureFormat::BC2)
                texblock::encodeBc2(b, out);
            else
                texblock::encodeBc1(b, out);
            out += f == bimg::TextureFormat::BC1 ? 8 : 16;
        }
}

// Decodes the level at `blocks`, w x h of format `f`, strip by strip: strip(rgba, y, rows), rows of w texels. Their alpha
// is on the host scale, as texenh::alphaBlocks leaves the file's own: doubled, at most 255. False: `cancel` was set.
template <class Strip>
inline bool eachStrip(bimg::TextureFormat::Enum f, uint32_t w, uint32_t h, const uint8_t* blocks,
                      const std::atomic<bool>& cancel, Strip strip) {
    static bx::DefaultAllocator s_alloc;
    constexpr uint32_t kRows = 32;
    const uint32_t wide = (w + 3) & ~3u;
    std::vector<uint8_t> px(static_cast<size_t>(wide) * kRows * 4);
    for (uint32_t y = 0; y < h; y += kRows) {
        if (cancel.load())
            return false;
        const uint32_t rows = std::min(kRows, h - y);
        bimg::imageDecodeToRgba8(&s_alloc, px.data(), blocks + levelBytes(f, w, y), wide, (rows + 3) & ~3u, wide * 4,
                                 f);
        for (uint32_t r = 1; r < rows && wide != w; ++r)
            std::memmove(&px[static_cast<size_t>(r) * w * 4], &px[static_cast<size_t>(r) * wide * 4],
                         static_cast<size_t>(w) * 4);
        if (f != bimg::TextureFormat::BC1)
            for (size_t i = 3; i < static_cast<size_t>(w) * rows * 4; i += 4)
                px[i] = static_cast<uint8_t>(std::min(255, px[i] * 2));
        strip(px.data(), y, rows);
    }
    return true;
}

// The ASTC blocks of a strip, `bc` the blocks of format `f` it was decoded from.
inline void stripToAstc(bimg::TextureFormat::Enum f, const uint8_t* rgba, uint32_t w, uint32_t rows, const uint8_t* bc,
                        uint8_t* out) {
    const size_t size = levelBytes(f, 4, 4);
    texblock::Block b;
    for (uint32_t y = 0; y < (rows + 3) / 4; ++y)
        for (uint32_t x = 0; x < (w + 3) / 4; ++x, bc += size, out += 16) {
            texblock::readBlock(rgba, w, rows, x, y, b);
            const uint8_t* const colours = bc + size - 8;
            // BC1 has four colours, no clear one, only while its first is the larger number.
            const bool four =
                f == bimg::TextureFormat::BC2 || f == bimg::TextureFormat::BC3 ||
                (f == bimg::TextureFormat::BC1 && (colours[0] | colours[1] << 8) > (colours[2] | colours[3] << 8));
            if (four && b.alphaMax - b.alphaMin <= 1)
                texastc::fromColours(colours, b.alphaMax, out);
            else
                texastc::encode(b, out);
        }
}

// The levels to keep for `s`, one after the other (madeBytes); the ones it does not hold are made from the smallest it
// does. `blocks`: its first level, as the pack stores it. Empty: `cancel` was set.
inline std::vector<uint8_t> makeLevels(const Source& s, const uint8_t* blocks, const std::atomic<bool>& cancel) {
    const bimg::TextureFormat::Enum to = s.astc ? bimg::TextureFormat::ASTC4x4 : s.fmt;
    std::vector<uint8_t> out(madeBytes(s)), level, next;
    uint8_t* at = out.data();
    uint32_t w = std::max(1u, s.w / 2), h = std::max(1u, s.h / 2);
    for (uint32_t lod = s.astc ? 0 : s.own - 1; lod < s.own; ++lod) {
        const uint32_t fromW = std::max(1u, s.w >> lod), fromH = std::max(1u, s.h >> lod);
        const bool last = lod + 1 == s.own && s.own < fullChain(s.w, s.h);
        size_t before = 0;
        for (uint32_t k = 0; k < lod; ++k)
            before += levelBytes(s, k);
        w = std::max(1u, fromW / 2);
        h = std::max(1u, fromH / 2);
        if (last)
            level.resize(static_cast<size_t>(w) * h * 4);
        const bool whole = eachStrip(
            s.fmt, fromW, fromH, blocks + before, cancel, [&](const uint8_t* rgba, uint32_t y, uint32_t rows) {
                if (s.astc)
                    stripToAstc(s.fmt, rgba, fromW, rows, blocks + before + levelBytes(s.fmt, fromW, y),
                                at + levelBytes(to, fromW, y));
                if (last && y / 2 < h)
                    texblock::halveLevel(rgba, fromW, rows, level.data() + static_cast<size_t>(y / 2) * w * 4);
            });
        if (!whole)
            return {};
        if (s.astc)
            at += levelBytes(to, fromW, fromH);
    }
    if (level.empty())
        return out;
    for (;;) {
        encodeLevel(to, level.data(), w, h, at, cancel);
        if (cancel)
            return {};
        at += levelBytes(to, w, h);
        if (w == 1 && h == 1)
            return out;
        const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
        next.resize(static_cast<size_t>(nw) * nh * 4);
        texblock::halveLevel(level.data(), w, h, next.data());
        level.swap(next);
        w = nw;
        h = nh;
    }
}

// ---- the kept files ----------------------------------------------------------------------------

struct Head {
    char magic[8];  // the last character counts the changes to what is made
    uint64_t sourceSize, sourceHash;
    int64_t sourceTime;
    uint32_t fmt, w, h, spare;
    uint64_t bytes, hash;
};
static_assert(sizeof(Head) == 64);
inline constexpr char kMagic[9] = "AOMLVLS1", kAstcMagic[9] = "AOMASTC1";
inline constexpr const char *kEnding = ".levels", *kAstcEnding = ".astc";

inline int64_t fileTime(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    return ec ? 0 : static_cast<int64_t>(t.time_since_epoch().count());
}
inline fs::path keptPath(const fs::path& prepared, const fs::path& source, bool astc = false) {
    fs::path name = source.filename();
    name += astc ? kAstcEnding : kEnding;
    return prepared / name;
}
inline bool sameSource(const Head& h, const Source& s) {
    return std::memcmp(h.magic, s.astc ? kAstcMagic : kMagic, 8) == 0 && h.fmt == static_cast<uint32_t>(s.fmt) &&
           h.w == s.w && h.h == s.h && h.bytes == madeBytes(s);
}

// What is kept for a source that `ofSource` knows by its head; empty when there is nothing, or it is stale or damaged.
template <class OfSource>
inline std::vector<uint8_t> readKeptOf(const fs::path& kept, const Source& s, OfSource ofSource) {
    std::vector<uint8_t> out;
    std::FILE* const f = kp::dataOpen(kept, "rb");
    if (!f)
        return out;
    Head h{};
    if (std::fread(&h, sizeof h, 1, f) == 1 && sameSource(h, s) && ofSource(h)) {
        out.resize(static_cast<size_t>(h.bytes));
        if (std::fread(out.data(), 1, out.size(), f) != out.size() || XXH3_64bits(out.data(), out.size()) != h.hash)
            out.clear();
    }
    std::fclose(f);
    return out;
}
// Of the source whose bytes are `file`.
inline std::vector<uint8_t> readKept(const fs::path& kept, const Source& s, const std::vector<uint8_t>& file) {
    return readKeptOf(kept, s, [&](const Head& h) { return h.sourceHash == XXH3_64bits(file.data(), file.size()); });
}

// Writes beside its place and moves it in, so a killed run leaves no half file there. A pack that was removed meanwhile
// is not made again: its folder must exist.
inline Why keep(texinstall::Writer& w, const fs::path& kept, const Head& h, const std::vector<uint8_t>& lower) {
    static std::atomic<uint32_t> s_serial{0};
    std::error_code ec;
    fs::create_directory(kept.parent_path(), ec);
    fs::path part = kept;
    part += "." + std::to_string(s_serial.fetch_add(1)) + ".part";
    errno = 0;
    bool ok = w.open(part) && w.write(&h, sizeof h) && w.write(lower.data(), lower.size());
    ok = w.close() && ok;
    const bool full = errno == ENOSPC;
    if (ok)
        fs::rename(part, kept, ec);
    if (ok && !ec)
        return Why::None;
    fs::remove(part, ec);
    return full ? Why::NoSpace : Why::Store;
}

// ---- a whole pack ------------------------------------------------------------------------------

struct Item {
    fs::path source, prepared;
    uint32_t toAstc = 0;  // bit f: a file in the BC format f is converted
};

// One preparation of a pack. The atomics are for a menu or a log while the threads work; `why` and `need` are theirs
// until `finished`. A failed or killed one leaves the pack working and what it made so far in place, and the next goes
// on from there; so does a cancelled one without `discard`.
struct Preparation {
    static constexpr int kSteps = 2;
    std::atomic<int> step{1};          // 1: finding what is missing; 2: making it
    std::atomic<int> permille{0};      // of the step
    std::atomic<bool> go{true};        // false: with files to make it waits here for a yes or `cancel`
    std::atomic<bool> waiting{false};  // it does
    std::atomic<bool> discard{false};  // set before `cancel`: nothing half prepared stays, from an earlier run neither
    std::atomic<bool> cancel{false}, finished{false};
    std::atomic<uint32_t> done{0}, total{0};  // files of step 2
    std::atomic<bool> converts{false};        // some of them are converted
    Why why = Why::None;
    uint64_t need = 0;  // NoSpace: the free bytes it takes
    uint32_t made = 0, missing = 0, kept = 0;
};

// A pack's file in a block format of whole blocks, one picture: its format, size and levels, and where the first
// starts. A level counts only when all of it is in the file, whatever the header says; false without the first.
inline bool blockSource(const uint8_t* head, size_t size, uint64_t fileSize, Source& s, uint32_t& offset) {
    bimg::ImageContainer ic;
    bx::Error err;
    if (size < 128 || std::memcmp(head, "DDS ", 4) != 0 ||
        !bimg::imageParse(ic, head, static_cast<uint32_t>(size), &err) || ic.m_cubeMap || ic.m_depth > 1 ||
        ic.m_numLayers > 1 || !blockFormat(ic.m_format) || ic.m_width % 4 != 0 || ic.m_height % 4 != 0 ||
        ic.m_width == 0 || ic.m_height == 0)
        return false;
    s = Source{ic.m_format, ic.m_width, ic.m_height, 0};
    offset = ic.m_offset;
    uint32_t flags, count;
    std::memcpy(&flags, head + 8, 4);
    std::memcpy(&count, head + 28, 4);
    // bimg reads the count only with the caps' mipmap bit, which some tools leave out.
    const uint32_t said = std::clamp<uint32_t>((flags & 0x20000) != 0 ? count : ic.m_numMips, 1, fullChain(s.w, s.h));
    for (uint64_t end = offset; s.own < said && (end += levelBytes(s, s.own)) <= fileSize;)
        ++s.own;
    return s.own != 0;
}

// So few blocks take less time than reading their file: a chain that ends at 4x4 lacks 2, one at 32x32 lacks 23.
inline constexpr size_t kBlocksAtLoad = 40;
inline bool madeAtLoad(const Source& s) {
    return lowerBytes(s) <= kBlocksAtLoad * levelBytes(s.fmt, 4, 4);
}

// It is one to convert, or the levels it lacks are ones to make and keep.
inline bool wanted(const uint8_t* head, size_t size, uint64_t fileSize, Source& s, uint32_t& offset,
                   uint32_t toAstc = 0) {
    if (!blockSource(head, size, fileSize, s, offset) || s.w > 16384 || s.h > 16384)
        return false;
    s.astc = (toAstc >> s.fmt & 1) != 0;
    return s.astc || !madeAtLoad(s);
}

// The converted levels of the pack's file `source`, without reading more of it than its head: that it has changed shows
// in its size or time, as in prepare(). Empty: it is none to convert, or not converted yet.
inline std::vector<uint8_t> readAstc(const fs::path& prepared, const fs::path& source, uint32_t toAstc, Source& s) {
    std::FILE* const f = kp::dataOpen(source, "rb");
    if (!f)
        return {};
    uint8_t head[256];
    const size_t n = std::fread(head, 1, sizeof head, f);
    std::fclose(f);
    std::error_code ec;
    const uint64_t size = fs::file_size(source, ec);
    uint32_t offset = 0;
    if (ec || !wanted(head, n, size, s, offset, toAstc) || !s.astc)
        return {};
    return readKeptOf(keptPath(prepared, source, true), s,
                      [&](const Head& h) { return h.sourceSize == size && h.sourceTime == fileTime(source); });
}
// What `s` lacks of its chain, of the file whose bytes are `file` and whose first level starts at `offset`. Empty:
// nothing, or it is not made yet. `prepared` empty: no folder.
inline std::vector<uint8_t> restOf(const Source& s, const std::vector<uint8_t>& file, uint32_t offset,
                                   const fs::path& prepared, const fs::path& source) {
    if (lowerBytes(s) == 0)
        return {};
    if (madeAtLoad(s))
        return makeLevels(s, file.data() + offset, false);
    return prepared.empty() ? std::vector<uint8_t>() : readKept(keptPath(prepared, source), s, file);
}
inline uint64_t keptBytes(const Source& s) {  // the room they take
    return (madeBytes(s) + sizeof(Head) + 4095) & ~4095ull;
}

// The whole file, and the head of what is kept for it but for the levels' own fields.
inline bool readSource(const fs::path& source, Head& h, std::vector<uint8_t>& file) {
    const std::shared_lock<std::shared_mutex> lock(texinstall::packFiles());
    std::error_code ec;
    h.sourceTime = fileTime(source);
    h.sourceSize = fs::file_size(source, ec);
    std::FILE* const f = ec ? nullptr : kp::dataOpen(source, "rb");
    if (!f)
        return false;
    file.resize(static_cast<size_t>(h.sourceSize));
    const bool ok = std::fread(file.data(), 1, file.size(), f) == file.size();
    std::fclose(f);
    h.sourceHash = XXH3_64bits(file.data(), file.size());
    return ok;
}

// Nobody plays meanwhile; low priority and the threads left over keep the system answering.
inline unsigned prepareThreads() {
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
#ifdef __ANDROID__
    return std::clamp(n / 2, 1u, 4u);
#else
    return std::clamp(n * 3 / 4, 1u, 12u);
#endif
}

// The files in work at once hold at most this many pixels, or are one: each takes about 3 bytes of memory a pixel, 4 to
// convert one.
#ifdef __ANDROID__
inline constexpr uint64_t kPixelsAtOnce = 64ull << 20;
#else
inline constexpr uint64_t kPixelsAtOnce = 256ull << 20;
#endif

// Deletes a folder of kept levels. Another program may hold a file of it for a moment.
inline void dropKept(const fs::path& prepared) {
    std::error_code ec;
    for (int k = 0; k < 20 && (k == 0 || fs::exists(prepared, ec)); ++k) {
        if (k != 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const std::unique_lock<std::shared_mutex> lock(texinstall::packFiles());
        fs::remove_all(prepared, ec);
    }
}

// Runs a preparation on this thread and `threads` - 1 more.
inline void prepare(Preparation& p, const std::vector<Item>& items, unsigned threads) {
    const auto t0 = std::chrono::steady_clock::now();
    struct Missing {
        const Item* item;
        Source s;
    };
    std::vector<Missing> missing;
    std::unordered_set<std::string> folders, names;
    uint64_t bytes = 0, pixels = 0;
    size_t seen = 0;
    for (size_t i = 0; i < items.size() && !p.cancel; ++i, ++seen) {
        p.permille = static_cast<int>(i * 1000 / items.size());
        const Item& it = items[i];
        const std::shared_lock<std::shared_mutex> lock(texinstall::packFiles());
        std::FILE* f = kp::dataOpen(it.source, "rb");
        if (!f)
            continue;
        uint8_t head[256];
        const size_t n = std::fread(head, 1, sizeof head, f);
        std::fclose(f);
        Source s;
        uint32_t offset = 0;
        std::error_code ec;
        const uint64_t sourceSize = fs::file_size(it.source, ec);
        if (ec || !wanted(head, n, sourceSize, s, offset, it.toAstc))
            continue;
        p.converts = p.converts || s.astc;
        const fs::path kept = keptPath(it.prepared, it.source, s.astc);
        folders.insert(kp::dataPathToUtf8(it.prepared));
        names.insert(kp::dataPathToUtf8(kept));
        Head h{};
        f = kp::dataOpen(kept, "rb");
        const bool have = f && std::fread(&h, sizeof h, 1, f) == 1 && sameSource(h, s) && h.sourceSize == sourceSize &&
                          h.sourceTime == fileTime(it.source) && fs::file_size(kept, ec) == sizeof h + h.bytes && !ec;
        if (f)
            std::fclose(f);
        if (have) {
            ++p.kept;
            continue;
        }
        missing.push_back({&it, s});
        bytes += keptBytes(s);
        pixels += static_cast<uint64_t>(s.w) * s.h;
    }
    p.missing = static_cast<uint32_t>(missing.size());
    // Levels of files that are gone, and what a killed run was writing.
    for (const std::string& dir : folders) {
        std::vector<fs::path> gone;
        std::error_code ec;
        for (fs::directory_iterator e(kp::dataPathFromUtf8(dir.c_str()), ec), end; !p.cancel && !ec && e != end;
             e.increment(ec))
            if (names.count(kp::dataPathToUtf8(e->path())) == 0)
                gone.push_back(e->path());
        for (const fs::path& g : gone)
            fs::remove(g, ec);
    }
    // The largest first: one of them alone at the end would keep every other thread waiting.
    std::stable_sort(missing.begin(), missing.end(), [](const Missing& a, const Missing& b) {
        return static_cast<uint64_t>(a.s.w) * a.s.h > static_cast<uint64_t>(b.s.w) * b.s.h;
    });
    p.total = p.missing;
    if (!missing.empty() && !p.go) {
        p.waiting = true;
        while (!p.go && !p.cancel)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        p.waiting = false;
    }
    if (!missing.empty() && !p.cancel) {
        p.need = bytes + texinstall::kSpareBytes;
        if (texinstall::freeBytes(missing[0].item->prepared.parent_path()) < p.need)
            p.why = Why::NoSpace;
    }
    if (!missing.empty() && !p.cancel && p.why == Why::None) {
        p.permille = 0;
        p.step = 2;
        std::atomic<size_t> next{0};
        std::atomic<uint64_t> done{0};
        std::mutex m;
        std::condition_variable room;
        uint64_t inWork = 0;
        std::atomic<uint32_t> made{0};
        std::atomic<int> stop{static_cast<int>(Why::None)};
        auto work = [&] {
            texinstall::Writer writer;
            for (size_t i = next.fetch_add(1); i < missing.size(); i = next.fetch_add(1)) {
                if (p.cancel || stop != static_cast<int>(Why::None))
                    return;
                const Item& it = *missing[i].item;
                const uint64_t px = static_cast<uint64_t>(missing[i].s.w) * missing[i].s.h;
                struct Room {
                    std::mutex& m;
                    std::condition_variable& cv;
                    uint64_t &inWork, px;
                    Room(std::mutex& mu, std::condition_variable& c, uint64_t& n, uint64_t p)
                        : m(mu), cv(c), inWork(n), px(p) {
                        std::unique_lock<std::mutex> lock(m);
                        cv.wait(lock, [&] { return inWork == 0 || inWork + px <= kPixelsAtOnce; });
                        inWork += px;
                    }
                    ~Room() {
                        {
                            const std::lock_guard<std::mutex> lock(m);
                            inWork -= px;
                        }
                        cv.notify_all();
                    }
                } held(m, room, inWork, px);
                Head h{};
                std::vector<uint8_t> file;
                Source s;
                uint32_t offset = 0;
                if (readSource(it.source, h, file) &&
                    wanted(file.data(), file.size(), file.size(), s, offset, it.toAstc)) {
                    const std::vector<uint8_t> lower = makeLevels(s, file.data() + offset, p.cancel);
                    if (lower.empty())
                        return;
                    std::memcpy(h.magic, s.astc ? kAstcMagic : kMagic, 8);
                    h.fmt = static_cast<uint32_t>(s.fmt);
                    h.w = s.w;
                    h.h = s.h;
                    h.bytes = lower.size();
                    h.hash = XXH3_64bits(lower.data(), lower.size());
                    const std::shared_lock<std::shared_mutex> lock(texinstall::packFiles());
                    if (const Why w = keep(writer, keptPath(it.prepared, it.source, s.astc), h, lower);
                        w == Why::None) {
                        ++made;
                    } else if (w == Why::NoSpace || made == 0) {  // else one file in use: the next preparation has it
                        stop = static_cast<int>(w);
                        return;
                    }
                }
                ++p.done;
                p.permille = static_cast<int>((done.fetch_add(px) + px) * 1000 / pixels);
            }
        };
        std::vector<std::thread> more;
        for (unsigned k = 1; k < threads; ++k)
            more.emplace_back([&] {
                SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
                work();
            });
        work();
        for (std::thread& t : more)
            t.join();
        p.made = made;
        p.why = static_cast<Why>(stop.load());
    }
    if (p.cancel) {
        p.why = Why::Cancelled;
        if (p.discard && (p.total != 0 || seen < items.size())) {
            for (const Item& it : items)
                folders.insert(kp::dataPathToUtf8(it.prepared));
            for (const std::string& dir : folders)
                dropKept(kp::dataPathFromUtf8(dir.c_str()));
        }
    }
    const auto ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    std::fprintf(stderr, "[texpack] %s: %u kept from before, %u of %u made, %s after %lld ms\n",
                 p.converts ? "converted files" : "smaller levels", p.kept, p.made, p.missing,
                 texinstall::whyText(p.why), static_cast<long long>(ms));
    p.finished = true;
}

// The room for what prepare() will make of an archive's files, from the first bytes of each: of the files of one
// texture only the one the loader takes counts, the first in its order (texenh::scanReplacements). One whose first
// bytes cannot be read, or not quickly, counts a third of its size, and all of it more where a format is converted.
inline uint64_t copiesOf(const texinstall::Job& j, uint32_t toAstc = 0) {
    std::vector<std::pair<std::vector<std::wstring>, size_t>> order(j.targets.size());
    for (size_t i = 0; i < order.size(); ++i) {
        for (const std::string& part : texinstall::pathParts(j.targets[i])) {
            std::wstring w = kp::dataPathFromUtf8(part.c_str()).wstring();
            for (wchar_t& c : w)
                c = static_cast<wchar_t>(std::towupper(c));
            order[i].first.push_back(std::move(w));
        }
        order[i].second = i;
    }
    std::sort(order.begin(), order.end());
    std::unordered_set<texpack::Key, texpack::KeyHash> taken;
    uint64_t bytes = 0;
    for (const auto& o : order) {
        const std::string& to = j.targets[o.second];
        texpack::Key k;
        if (j.cancel)
            break;
        if (!texpack::replacementFile(to.substr(to.rfind('/') + 1), k) || !taken.insert(k).second || to.size() < 4 ||
            texinstall::lower(to.substr(to.size() - 4)) != ".dds")
            continue;
        const kp::ZipEntry& e = j.files[o.second];
        uint8_t head[256];
        size_t n = 0;
        const kp::ZipStatus st =
            kp::zipSlowStart(e) ? kp::ZipStatus::Stopped : kp::zipUnpackEntry(j.zip, e, [&](const void* d, size_t got) {
                got = std::min(got, sizeof head - n);
                std::memcpy(head + n, d, got);
                n += got;
                return n < sizeof head && !j.cancel;
            });
        Source s;
        uint32_t offset = 0;
        if (n < sizeof head && st != kp::ZipStatus::Ok)
            bytes += (e.unpacked / 3 + (toAstc != 0 ? e.unpacked : 0) + 8191) & ~4095ull;
        else if (wanted(head, n, e.unpacked, s, offset, toAstc))
            bytes += keptBytes(s);
    }
    return bytes;
}

// Adds the pack of a job that inspect() passed: unpacked, then prepared with `p`, then put in place. `itemsOf`: the
// files of the pack in a folder.
inline void addPack(texinstall::Job& j, Preparation& p, const fs::path& packs,
                    const std::function<std::vector<Item>(const fs::path&)>& itemsOf) {
    texinstall::unpack(j, packs, [&](const fs::path& pack) {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
        prepare(p, itemsOf(pack), prepareThreads());
        if (p.why == Why::NoSpace)
            j.need = j.stored + p.need;
        return p.why == Why::None && p.made != p.missing ? Why::Store : p.why;
    });
}

// Starts a preparation on threads of its own; it ends by itself, or soon after `cancel`. `go`: Preparation::go.
inline std::shared_ptr<Preparation> startPreparation(std::vector<Item> items, bool go = true) {
    auto p = std::make_shared<Preparation>();
    p->go = go;
    std::thread([p, items = std::move(items)] {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
        prepare(*p, items, prepareThreads());
    }).detach();
    return p;
}

}  // namespace texprep
}  // namespace manager
