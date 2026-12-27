// Texture packs from a .zip (src/manager/tex/texture_pack_install_backend.h) and the reader under them
// (src/kernel/platform/zip_unpack_backend.h). Included by test_kernel.cpp. The archives are written here field by field,
// so a damaged, hostile or zip64 one is exactly what it says.
#include "../src/manager/tex/texture_pack_install_backend.h"
#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace texpack_install_test {

namespace fs = std::filesystem;
namespace ti = manager::texinstall;
namespace kp = kernel::platform;
using Bytes = std::vector<unsigned char>;

struct In {
    std::string name;
    Bytes data;
    bool deflate = true, zip64 = false, descriptor = false;
    std::uint32_t attributes = 0, madeBy = 0, flags = 0;
};

static void put(Bytes& b, std::uint64_t v, int n) {
    for (int i = 0; i < n; ++i)
        b.push_back(static_cast<unsigned char>(v >> (8 * i)));
}
static void put(Bytes& b, const Bytes& d) {
    b.insert(b.end(), d.begin(), d.end());
}
static void put(Bytes& b, const std::string& d) {
    b.insert(b.end(), d.begin(), d.end());
}

// `base`: where the archive's first byte sits, for an archive that is the far end of a larger one.
static Bytes makeZip(const std::vector<In>& files, bool end64 = false, std::uint64_t base = 0) {
    Bytes z, dir;
    for (const In& f : files) {
        Bytes body = f.data;
        if (f.deflate) {
            std::size_t n = 0;
            void* p = tdefl_compress_mem_to_heap(f.data.data(), f.data.size(), &n, TDEFL_DEFAULT_MAX_PROBES);
            body.assign(static_cast<unsigned char*>(p), static_cast<unsigned char*>(p) + n);
            mz_free(p);
        }
        const std::uint32_t crc = static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, f.data.data(), f.data.size()));
        const std::uint64_t at = base + z.size();
        const std::uint32_t flags = f.flags | (f.descriptor ? 8u : 0u), method = f.deflate ? 8 : 0;
        put(z, 0x04034B50u, 4);
        put(z, 20, 2);
        put(z, flags, 2);
        put(z, method, 2);
        put(z, 0, 4);
        put(z, f.descriptor ? 0 : crc, 4);
        put(z, f.descriptor ? 0 : body.size(), 4);
        put(z, f.descriptor ? 0 : f.data.size(), 4);
        put(z, f.name.size(), 2);
        put(z, 0, 2);
        put(z, f.name);
        put(z, body);
        if (f.descriptor) {
            put(z, 0x08074B50u, 4);
            put(z, crc, 4);
            put(z, body.size(), 4);
            put(z, f.data.size(), 4);
        }
        const bool far = f.zip64 || at >= 0xFFFFFFFFu;
        Bytes extra;
        if (far) {
            put(extra, 0x7075, 2);  // another field first
            put(extra, 3, 2);
            put(extra, 0, 3);
            put(extra, 1, 2);
            put(extra, f.zip64 ? 24 : 8, 2);
            if (f.zip64) {
                put(extra, f.data.size(), 8);
                put(extra, body.size(), 8);
            }
            put(extra, at, 8);
        }
        put(dir, 0x02014B50u, 4);
        put(dir, f.madeBy << 8 | 20, 2);
        put(dir, 20, 2);
        put(dir, flags, 2);
        put(dir, method, 2);
        put(dir, 0, 4);
        put(dir, crc, 4);
        put(dir, f.zip64 ? 0xFFFFFFFFu : body.size(), 4);
        put(dir, f.zip64 ? 0xFFFFFFFFu : f.data.size(), 4);
        put(dir, f.name.size(), 2);
        put(dir, extra.size(), 2);
        put(dir, 0, 2);
        put(dir, 0, 4);
        put(dir, f.attributes, 4);
        put(dir, far ? 0xFFFFFFFFu : at, 4);
        put(dir, f.name);
        put(dir, extra);
    }
    const std::uint64_t dirAt = base + z.size();
    put(z, dir);
    if (end64) {
        const std::uint64_t at = base + z.size();
        put(z, 0x06064B50u, 4);
        put(z, 44, 8);
        put(z, 45, 2);
        put(z, 45, 2);
        put(z, 0, 8);
        put(z, files.size(), 8);
        put(z, files.size(), 8);
        put(z, dir.size(), 8);
        put(z, dirAt, 8);
        put(z, 0x07064B50u, 4);
        put(z, 0, 4);
        put(z, at, 8);
        put(z, 1, 4);
    }
    put(z, 0x06054B50u, 4);
    put(z, 0, 4);
    put(z, end64 ? 0xFFFFu : files.size(), 2);
    put(z, end64 ? 0xFFFFu : files.size(), 2);
    put(z, end64 ? 0xFFFFFFFFu : dir.size(), 4);
    put(z, end64 ? 0xFFFFFFFFu : dirAt, 4);
    put(z, 3, 2);
    put(z, std::string("end"));
    return z;
}

// Bytes that deflate can only partly pack, so both of its block kinds and long matches come up.
static Bytes noise(std::size_t n, std::uint32_t seed) {
    Bytes b(n);
    for (std::size_t i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        b[i] = (i / 70000) % 2 ? static_cast<unsigned char>(i / 900) : static_cast<unsigned char>(seed >> 24);
    }
    return b;
}
static std::string tex(int i, const char* ext = ".png") {
    char s[96];
    std::snprintf(s, sizeof s, "%016x-%016x-%08x%s", 0xABC000 + i, 0xDEF000 + i, 0x5993, ext);
    return s;
}

struct Bench {
    fs::path root, packs;

    std::shared_ptr<ti::Job> job(const Bytes& zip, const std::string& name,
                                 const std::function<std::uint64_t(const ti::Job&)>& more = {}) {
        const fs::path p = root / "in.zip";
        std::FILE* f = kp::dataOpen(p, "wb");
        std::fwrite(zip.data(), 1, zip.size(), f);
        std::fclose(f);
        auto j = std::make_shared<ti::Job>();
        j->file.reset(kp::dataOpen(p, "rb"), [](std::FILE* q) { std::fclose(q); });
        j->fileName = name;
        ti::inspect(*j, packs, more);
        return j;
    }
    static void go(ti::Job& j, const fs::path& packs) {
        j.cancel = false;
        ti::unpack(j, packs);
    }
    ti::Why add(const Bytes& zip, const std::string& name) {
        const auto j = job(zip, name);
        if (j->why == ti::Why::None)
            go(*j, packs);
        return j->why;
    }
    // Every file under texture_packs, '/'-separated, sorted, with a space between.
    std::string list() const {
        std::vector<std::string> v;
        for (const auto& e : fs::recursive_directory_iterator(packs))
            if (!e.is_directory())
                v.push_back(kp::dataPathToUtf8(fs::relative(e.path(), packs).generic_string()));
        std::sort(v.begin(), v.end());
        std::string s;
        for (const std::string& n : v)
            s += (s.empty() ? "" : " ") + n;
        return s;
    }
    bool clean() const { return !fs::exists(packs / ti::kWorkFolder); }
    Bytes read(const fs::path& p) const {
        std::FILE* f = kp::dataOpen(packs / p, "rb");
        Bytes b;
        if (f == nullptr)
            return b;
        unsigned char buf[4096];
        for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
            b.insert(b.end(), buf, buf + n);
        std::fclose(f);
        return b;
    }
};

static void setFree(const char* v) {
#ifdef _WIN32
    _putenv_s("AOM_TEXPACK_FAKE_FREE", v);
#else
    setenv("AOM_TEXPACK_FAKE_FREE", v, 1);
#endif
}

static bool linkFolder(const fs::path& to, const fs::path& link) {
#ifdef _WIN32
    const std::wstring c = L"cmd /c mklink /J \"" + link.wstring() + L"\" \"" + to.wstring() + L"\" >nul";
    return _wsystem(c.c_str()) == 0;
#else
    std::error_code ec;
    fs::create_directory_symlink(to, link, ec);
    return !ec;
#endif
}

static void run() {
    Bench b;
    b.root = fs::temp_directory_path() / ("aom_texpack_test_" + std::to_string(SDL_GetPerformanceCounter()));
    b.packs = b.root / "texture_packs";
    fs::create_directories(b.packs);
    const Bytes big = noise(900000, 7), small = noise(300, 9), none;

    TEST("texpack: stored, deflated, empty and data-descriptor files unpack byte for byte");
    {
        const ti::Why w = b.add(makeZip({{"readme.txt", small},
                                         {tex(1), big},
                                         {tex(2, ".dds"), big, false},
                                         {tex(3), none},
                                         {"sub/" + tex(4, ".PNG"), small, true, false, true}}),
                                "HD Stone (1).zip");
        CHECK(w == ti::Why::None && b.clean() && b.read(fs::path("HD Stone") / tex(1)) == big &&
                  b.read(fs::path("HD Stone") / tex(2, ".dds")) == big &&
                  b.read(fs::path("HD Stone") / "sub" / tex(4, ".PNG")) == small &&
                  fs::file_size(b.packs / "HD Stone" / tex(3)) == 0 && !fs::exists(b.packs / "HD Stone/readme.txt"),
              (std::string(ti::whyText(w)) + ": " + b.list()).c_str());
    }
    const std::string first = b.list();

    TEST("texpack: a zip64 archive, its sizes and offsets in the extra field");
    {
        const ti::Why w = b.add(makeZip({{tex(1), big, true, true}, {tex(2), small, false, true}}, true), "z64.zip");
        CHECK(w == ti::Why::None && b.read(fs::path("z64") / tex(1)) == big &&
                  b.read(fs::path("z64") / tex(2)) == small,
              ti::whyText(w));
    }
    TEST("texpack: a file and the directory past 4 GB");
    {
        constexpr std::uint64_t kFar = 5ull << 30;
        const Bytes tail = makeZip({{tex(1), big}, {tex(2), small, false}}, true, kFar);
        kp::ZipSource z;
        z.size = kFar + tail.size();
        std::size_t largest = 0;
        z.read = [&](std::uint64_t at, void* to, std::size_t n) {
            largest = std::max(largest, n);
            unsigned char* const p = static_cast<unsigned char*>(to);
            for (std::size_t i = 0; i < n; ++i)
                p[i] = at + i < kFar ? 0 : tail[static_cast<std::size_t>(at + i - kFar)];
            return n;
        };
        std::vector<kp::ZipEntry> files;
        const kp::ZipStatus st = kp::zipList(z, [](const std::string&) { return true; }, files);
        Bytes got;
        const kp::ZipStatus un = files.size() != 2 ? kp::ZipStatus::Damaged
                                                   : kp::zipUnpackEntry(z, files[0], [&](const void* d, std::size_t n) {
                                                         const unsigned char* p = static_cast<const unsigned char*>(d);
                                                         got.insert(got.end(), p, p + n);
                                                         return true;
                                                     });
        CHECK(st == kp::ZipStatus::Ok && un == kp::ZipStatus::Ok && files[0].local == kFar && got == big &&
                  largest <= 256 * 1024,
              "not read, or read in pieces over 256 KB");
    }
    fs::remove_all(b.packs / "z64");

    TEST("texpack: damaged archives: a flipped byte, a cut end, a wrong size, a directory outside the file");
    {
        Bytes flip = makeZip({{tex(1), big}});
        flip[4000] ^= 0x55;
        Bytes flipStored = makeZip({{tex(1), big, false}});
        flipStored[4000] ^= 0x55;
        Bytes cut = makeZip({{tex(1), big}});
        cut.resize(cut.size() / 2);
        Bytes size = makeZip({{tex(1), big}});
        size[size.size() - 25 - 46 - tex(1).size() + 24] ^= 1;  // the directory's unpacked size
        Bytes far = makeZip({{tex(1), big}});
        far[far.size() - 25 + 19] = 0x7F;
        const ti::Why w[] = {b.add(flip, "a.zip"), b.add(flipStored, "a.zip"), b.add(cut, "a.zip"),
                             b.add(size, "a.zip"), b.add(far, "a.zip")};
        const bool all = std::all_of(std::begin(w), std::end(w), [](ti::Why x) { return x == ti::Why::Damaged; });
        CHECK(all && b.list() == first && b.clean(), b.list().c_str());
    }
    TEST("texpack: every truncation and 4000 single-byte changes end in a clean refusal or a whole pack");
    {
        const Bytes good = makeZip({{"a/" + tex(1), noise(5000, 3)}, {"a/" + tex(2), small, true, true}}, true);
        bool ok = true;
        std::uint32_t seed = 11;
        for (std::size_t i = 0; ok && i < good.size() + 4000; ++i) {
            Bytes z = good;
            if (i < good.size()) {
                z.resize(i);
            } else {
                seed = seed * 1664525u + 1013904223u;
                z[(seed >> 8) % z.size()] ^= static_cast<unsigned char>(1u << (seed & 7));
            }
            kp::ZipSource s;
            s.size = z.size();
            s.read = [&](std::uint64_t at, void* to, std::size_t n) {
                if (at > z.size() || n > z.size() - at)
                    ok = false;
                else if (n != 0)
                    std::memcpy(to, z.data() + at, n);
                return n;
            };
            std::vector<kp::ZipEntry> files;
            if (kp::zipList(s, [](const std::string&) { return true; }, files) != kp::ZipStatus::Ok)
                continue;
            for (const kp::ZipEntry& e : files) {
                std::uint64_t n = 0;
                kp::zipUnpackEntry(s, e, [&](const void*, std::size_t k) {
                    n += k;
                    return true;
                });
                ok = ok && n <= std::max(e.unpacked, e.packed);
            }
        }
        CHECK(ok, "a read outside the archive, or more bytes than an entry says");
    }
    TEST("texpack: not a zip, and a zip with nothing the game can use");
    {
        const ti::Why text = b.add(noise(5000, 1), "notes.zip"), empty = b.add(none, "empty.zip"),
                      photos = b.add(makeZip({{"IMG_0001.png", big}, {"model.dds", small}, {tex(1, ".txt"), small}}),
                                     "photos.zip"),
                      bare = b.add(makeZip({}), "bare.zip");
        CHECK(text == ti::Why::NotZip && empty == ti::Why::NotZip && photos == ti::Why::NoTextures &&
                  bare == ti::Why::NoTextures && b.list() == first && b.clean(),
              b.list().c_str());
    }
    TEST("texpack: paths out of the pack, drives, links and encrypted files refuse the archive");
    {
        const char* const kBad[] = {"../", "a/../../", "/", "\\", "C:/", "C:", "a/.. /", "a\\..\\..\\", "a//", "a/./"};
        bool all = true;
        for (const char* p : kBad)
            all = all && b.add(makeZip({{tex(1), small}, {p + tex(2), small}}), "bad.zip") == ti::Why::NotAllowed;
        all = all && b.add(makeZip({{tex(1), small}, {"../evil.txt", small}}), "bad.zip") == ti::Why::NotAllowed;
        In link{tex(2), small};
        link.madeBy = 3;
        link.attributes = 0120777u << 16;
        In reparse{tex(2), small};
        reparse.attributes = 0x400;
        In secret{tex(2), small};
        secret.flags = 1;
        for (const In& in : {link, reparse, secret})
            all = all && b.add(makeZip({{tex(1), small}, in}), "bad.zip") == ti::Why::NotAllowed;
        In plain{tex(2), small};
        plain.madeBy = 3;
        plain.attributes = 0100644u << 16;
        const bool kept = b.add(makeZip({plain}), "ok.zip") == ti::Why::None;
        fs::remove_all(b.packs / "ok");
        std::size_t outside = 0;
        for ([[maybe_unused]] const auto& e : fs::directory_iterator(b.root))
            ++outside;  // in.zip and texture_packs
        CHECK(all && kept && outside == 2 && b.list() == first && b.clean(), b.list().c_str());
    }
    TEST("texpack: every usual nesting ends as files the loader reads, dumps and duplicates left out");
    {
        auto layout = [&](const std::vector<std::string>& names) {
            std::vector<In> in;
            for (const std::string& n : names)
                in.push_back({n, small});
            const ti::Why w = b.add(makeZip(in), "n.zip");
            const std::string all = w == ti::Why::None ? b.list() : ti::whyText(w);
            fs::remove_all(b.packs / "n");
            const std::size_t at = all.find("n/");
            return at == std::string::npos ? all : all.substr(at);
        };
        const std::string t1 = tex(1), t2 = tex(2);
        const std::string flat = "n/" + t1 + " n/" + t2;
        const bool ok = layout({t1, t2}) == flat && layout({"Pack/" + t1, "Pack/" + t2}) == flat &&
                        layout({"SCES-53326/replacements/" + t1, "SCES-53326/replacements/" + t2,
                                "SCES-53326/dumps/" + tex(3)}) == flat &&
                        layout({"Pack v2/textures/SCES-53326/Replacements/" + t1,
                                "Pack v2/textures/SCES-53326/Replacements/" + t2}) == flat &&
                        layout({"./replacements/" + t1, "./replacements/" + t2}) == flat &&
                        layout({"P\\replacements\\" + t1, "P\\replacements\\" + t2}) == flat &&
                        layout({"A/replacements/" + t1, "B/replacements/" + t2}) == "n/A/" + t1 + " n/B/" + t2 &&
                        layout({"P/x/" + t1, "P/X/" + t1, "P/x:y?/" + t2}) == "n/x/" + t1 + " n/x_y_/" + t2;
        CHECK(ok, layout({"P/x/" + t1, "P/X/" + t1, "P/x:y?/" + t2}).c_str());
    }
    TEST("texpack: the pack's name");
    {
        const char* const kNames[][3] = {{"HD Stone and Grass.zip", "SCES-53326", "HD Stone and Grass"},
                                         {"HD Stone (2).ZIP", "", "HD Stone"},
                                         {"SCES-53326.zip", "Sotc HD", "Sotc HD"},
                                         {"textures.zip", "replacements", "textures"},
                                         {"1700000001.zip", "Sotc HD", "Sotc HD"},
                                         {"", "", "Texture Pack"},
                                         {"..zip", "", "Texture Pack"},
                                         {"..\\..\\x/ev:il{CROSS}.zip", "", "ev_il_CROSS_"},
                                         {"con.zip", "", "_con"},
                                         {".adding.zip", "", "adding"},
                                         {"\xE7\x9F\xB3\xFF.zip", "", "\xE7\x9F\xB3_"},
                                         {"v1.2. .zip", "", "v1.2"}};
        std::string wrong;
        for (const auto& n : kNames)
            if (ti::packName(n[0], n[1]) != n[2])
                wrong += std::string(n[0]) + " -> " + ti::packName(n[0], n[1]) + "; ";
        CHECK(wrong.empty() && ti::packName(std::string(300, 'a') + ".zip", "").size() == 48, wrong.c_str());
    }
    TEST("texpack: replacing keeps the old pack on a damaged archive, a cancel and a no");
    {
        Bytes flip = makeZip({{tex(5), big}, {tex(6), big}});
        flip[flip.size() / 2 + 3000] ^= 0x55;
        const ti::Why damaged = b.add(flip, "hd stone.zip");
        const bool kept = b.list() == first && b.clean();
        const auto j = b.job(makeZip({{tex(5), big}, {tex(6), big}}), "hd stone.zip");
        const bool known = j->installed == "HD Stone";
        j->cancel = true;
        ti::unpack(*j, b.packs);
        const bool cancelled = j->why == ti::Why::Cancelled && b.list() == first && b.clean();
        const auto no = b.job(makeZip({{tex(5), big}}), "HD Stone.zip");
        ti::discard(*no, b.packs);
        CHECK(damaged == ti::Why::Damaged && kept && known && cancelled && b.list() == first && b.clean(),
              b.list().c_str());
    }
    TEST("texpack: a cancel midway through one large file");
    {
        std::vector<In> in;
        for (int i = 0; i < 40; ++i)
            in.push_back({tex(i), big, false});
        const auto j = b.job(makeZip(in), "mid.zip");
        j->cancel = false;
        std::thread t([&] { ti::unpack(*j, b.packs); });
        while (j->permille.load() < 100 && !j->finished && j->why == ti::Why::None)
            std::this_thread::yield();
        const bool taken = !j->cancel.exchange(true);
        t.join();
        CHECK(taken && j->why == ti::Why::Cancelled && j->permille.load() < 1000 && b.list() == first && b.clean(),
              std::to_string(j->permille.load()).c_str());
    }
    TEST("texpack: not enough space says how much, before anything is written");
    {
        setFree("1000000");
        const auto j = b.job(makeZip({{tex(1), big}}), "big.zip");
        setFree("");
        CHECK(j->why == ti::Why::NoSpace && j->need > big.size() && j->need < big.size() + ti::kSpareBytes + 8192 &&
                  b.list() == first && b.clean(),
              ti::whyText(j->why));
    }
    TEST("texpack: replacing puts the new pack in the old one's place");
    {
        const ti::Why w = b.add(makeZip({{tex(9), small}}), "hd stone.zip");
        CHECK(w == ti::Why::None && b.clean() && b.list() == "hd stone/" + tex(9), b.list().c_str());
    }
    TEST("texpack: a killed run's leftovers go, and a pack caught between the two renames comes back");
    {
        const fs::path work = b.packs / ti::kWorkFolder;
        fs::create_directories(work / "new" / "sub");
        fs::create_directories(work / "old");
        fs::rename(b.packs / "hd stone", work / "old" / "hd stone");
        ti::cleanAtStart(b.packs);
        const bool back = b.list().find("hd stone/" + tex(9)) == 0;
        for (int k = 0; k < 200 && !b.clean(); ++k)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        CHECK(back && b.clean() && b.list() == "hd stone/" + tex(9), b.list().c_str());
    }
    TEST("texpack: only a pack in the game's own folder is removed, and never through a link");
    {
        const fs::path outside = b.root / "outside";
        fs::create_directories(outside);
        std::FILE* f = kp::dataOpen(outside / tex(1), "wb");
        std::fclose(f);
        const bool made = linkFolder(outside, b.packs / "linked") && linkFolder(outside, b.packs / "hd stone" / "in");
        const std::uint64_t bytes = ti::packBytes(b.packs / "hd stone");
        const std::string bad[] = {"",       ".",       "..",           "../outside", kp::dataPathToUtf8(outside),
                                   "linked", "missing", ti::kWorkFolder};
        bool refused = true;
        for (const std::string& n : bad) {
            bool ok = true;
            ti::removePack(b.packs, n, [&](bool r) { ok = r; });
            refused = refused && !ok && !ti::removable(b.packs, n);
        }
        bool removed = false;
        ti::removePack(b.packs, "hd stone", [&](bool r) { removed = r; });
        // A link in the packs folder that is replaced goes itself; what it points at stays.
        const ti::Why over = b.add(makeZip({{tex(2), small}}), "linked.zip");
        CHECK(made && refused && removed && bytes == small.size() && over == ti::Why::None && b.clean() &&
                  !fs::exists(b.packs / "hd stone") && b.list() == "linked/" + tex(2) && fs::exists(outside / tex(1)),
              (std::to_string(bytes) + " " + b.list()).c_str());
    }
#ifndef _WIN32
    TEST("texpack: an archive that comes as a pipe is copied first, and the copy goes");
    {
        const fs::path pipe = b.root / "pipe";
        const Bytes z = makeZip({{tex(1), big}, {tex(2), small}});
        auto piped = [&](const Bytes& data) {
            mkfifo(pipe.c_str(), 0600);
            std::thread feed([&] {
                std::FILE* f = std::fopen(pipe.c_str(), "wb");
                std::fwrite(data.data(), 1, data.size(), f);
                std::fclose(f);
            });
            auto j = std::make_shared<ti::Job>();
            j->file.reset(std::fopen(pipe.c_str(), "rb"), [](std::FILE* q) { std::fclose(q); });
            j->fileName = "piped.zip";
            j->fileSize = data.size();
            ti::inspect(*j, b.packs);
            if (j->why == ti::Why::None)
                Bench::go(*j, b.packs);
            feed.join();
            fs::remove(pipe);
            return j;
        };
        const auto good = piped(z);
        const bool whole = good->why == ti::Why::None && good->copied && b.read(fs::path("piped") / tex(1)) == big;
        fs::remove_all(b.packs / "piped");
        const auto text = piped(small);
        CHECK(whole && text->why == ti::Why::NotZip && b.clean() && b.list() == "linked/" + tex(2),
              ti::whyText(good->why));
    }
#endif
    std::error_code ec;
    fs::remove_all(b.root, ec);
}

}  // namespace texpack_install_test
