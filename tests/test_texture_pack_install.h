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
    int method = -1;  // other than deflate's and none's, with the bytes `packed`
    Bytes packed;
    std::uint64_t claimed = 0;  // 0: the true size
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
        if (f.method >= 0) {
            body = f.packed;
        } else if (f.deflate) {
            std::size_t n = 0;
            void* p = tdefl_compress_mem_to_heap(f.data.data(), f.data.size(), &n, TDEFL_DEFAULT_MAX_PROBES);
            body.assign(static_cast<unsigned char*>(p), static_cast<unsigned char*>(p) + n);
            mz_free(p);
        }
        const std::uint32_t crc = static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, f.data.data(), f.data.size()));
        const std::uint64_t at = base + z.size();
        const std::uint32_t flags = f.flags | (f.descriptor ? 8u : 0u),
                            method = f.method >= 0 ? static_cast<std::uint32_t>(f.method)
                                     : f.deflate   ? 8
                                                   : 0;
        const std::uint64_t says = f.claimed != 0 ? f.claimed : f.data.size();
        put(z, 0x04034B50u, 4);
        put(z, 20, 2);
        put(z, flags, 2);
        put(z, method, 2);
        put(z, 0, 4);
        put(z, f.descriptor ? 0 : crc, 4);
        put(z, f.descriptor ? 0 : body.size(), 4);
        put(z, f.descriptor ? 0 : says, 4);
        put(z, f.name.size(), 2);
        put(z, 0, 2);
        put(z, f.name);
        put(z, body);
        if (f.descriptor) {
            put(z, 0x08074B50u, 4);
            put(z, crc, 4);
            put(z, body.size(), 4);
            put(z, says, 4);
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
                put(extra, says, 8);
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
        put(dir, f.zip64 ? 0xFFFFFFFFu : says, 4);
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
// packedText(), packed by 7-Zip 24.09 and, for Zstandard, Python 3.14: the method, its name, the bytes.
struct Packed {
    std::uint16_t method;
    const char* name;
    const char* hex;
};
static const Packed kPacked[] = {
    {9, "Deflate64",
     "e5c9d90dc3201405d156f02625529696c0069ecde2050cb41f8532b87f333af7aa58d976c98eac02fbdf1c3649eac5e0055e"
     "e0a521895dda64b7c45569f9ae9dd743757b91f0022ff0d2907cfa6ca84fd6e9dedf74d6e3a7d58ae0055ee0a52149fa1a8a"
     "d583b80c49fdad7d1b4f8383177881978664118ff174628cdef0d10691ebe9ec39bcc00bbc34249389bc4c97e713152766fe"
     "ac1d9c15f0022ff0d290fc00"},
    {12, "BZip2",
     "425a683931415926535945c1c296000a5d11807e67ffffff80400258e50a52180030000000c001800000014aa93f540680f5"
     "34fd53464cd400a550a681ea610326d4c8c9a68a34a8e6a3bd462a3151b146b51e2a30a32a3351b2a39a8d2a3151851b146b"
     "51b946546547ea8cd462a3213051daa3828c946551828daa35d466a3351c947ed461828d1460a3828dd51aca3551caa3a147"
     "1a8f951e6a3451af728fba8e951d251eb51a9462a3e5474947551dca31a8d4a38d46ca8dd28dea385462a3b547551c651f4a"
     "3528c6a3bd47651daa309471a8cd4774a37a8d2a36d474ca35a8ec51db51b1477ca3aa8f2a8d8a319464a36d466a3451e728"
     "cd46d51b2a39546fa8fa51951c2a37a8e0a3d251f151c6a3328e2a3d947351928cb451baa39d479547da8d6a3860a37a8d14"
     "777b4a3e2a36a8faa8c28c4a3451eb51c946da8db28f6a8ff17724538509045c1c2960"},
    {14, "LZMA",
     "180905005d00180000003a1a08ce76fdacb62efb8dad2c2194e610b752bcebb3ba880b3af342cc91662abd61205712477c89"
     "333caccedcef70eb65701b9c2b66a2ab42b5be84c2008535a51fc8f508e3409c9534b9e048823e36c56092a1c117357d0166"
     "a69dc33c3983724c6061a7cc27ddda703e5a860aa622663da4cbc6046649459c46c0d739812a9eea1a73e0dc81b6d57847a2"
     "492a463f0448fd8742c227965b53909a5bead8404578faf3ffe7d4a000"},
    {93, "Zstd",
     "28b52ffd0058ad040022081b1970c70e4477817fb2fd15114104f8ffff8f4075c90c3cf51f5ecbda0ba8b16d7ea18e29a6c2"
     "55a8932ef731429783c4b68500ecd186772b169c7f313b389b03e3cdb7b345978f2e79634dfa25138167825a5172c0de0a1e"
     "88910641413f23cf38ade2792d95c309324fab180c00cb7b16f9d2aee53d8b8cd9aee53dab7869ebf29e05c76cebf29e15bf"
     "b47fbc6785de9631"},
    {95, "XZ",
     "fd377a585a0000016922de36020021010100000052402b6ee0176f00a45d003a1a08ce76fdacb62efb8dad2c2194e610b752"
     "bcebb3ba880b3af342cc91662abd61205712477c89333caccedcef70eb65701b9c2b66a2ab42b5be84c2008535a51fc8f508"
     "e3409c9534b9e048823e36c56092a1c117357d0166a69dc33c3983724c6061a7cc27ddda703e5a860aa622663da4cbc60466"
     "49459c46c0d739812a9eea1a73e0dc81b6d57847a2492a463f0448fd8742c227965b53909a5bead83fff4fecaa00cf799f17"
     "0001bc01f02e00002e5388273e300d8b020000000001595a"},
    {98, "PPMd",
     "070073f26f2ceb30459deb63a5c114ede91675685efde33c970b367b00000620a8a6f86bc8ce9b5a9537560da8a7e52622ea"
     "71100e2e000005d47b1075db8959cbe298edd2c027f4f9fc6aebb82de94068c0000003c2bb4210ffc37f550f48ef01e35071"
     "dd52cddd7361e72c9c0016f21da968c352190b2cb15bc350726ac38fc1878e187127c0480c829ce099c3c82fc771e69b0bc3"
     "5353f7d8eb453e775e2d01adbfca50c100"},
};
static Bytes packedText() {
    const std::string line = "the wind over the bridge, ";
    Bytes b(6000);
    for (std::size_t i = 0; i < b.size(); ++i)
        b[i] = static_cast<unsigned char>(line[i % 26] ^ static_cast<char>(i / 1000));
    return b;
}
static Bytes fromHex(const std::string& hex) {
    Bytes b;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2)
        b.push_back(static_cast<unsigned char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
    return b;
}
static In packedIn(const std::string& name, std::uint16_t method) {
    In in{name, packedText()};
    for (const Packed& p : kPacked)
        if (p.method == method)
            in.packed = fromHex(p.hex);
    in.method = method;
    return in;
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
    TEST("texpack: Deflate64, BZip2, LZMA, Zstandard, XZ and PPMd files unpack byte for byte");
    {
        std::vector<In> in;
        for (const Packed& p : kPacked)
            in.push_back(packedIn(tex(p.method), p.method));
        const ti::Why w = b.add(makeZip(in), "methods.zip");
        bool same = w == ti::Why::None;
        for (const Packed& p : kPacked)
            same = same && b.read(fs::path("methods") / tex(p.method)) == packedText();
        fs::remove_all(b.packs / "methods");
        CHECK(same && b.clean(), ti::whyText(w));
    }
    TEST("texpack: each method: cut at every byte, changed at every byte, and a false size");
    {
        std::string bad;
        for (const Packed& p : kPacked) {
            const In good = packedIn(tex(1), p.method);
            const auto unpack = [&](const In& in, std::uint64_t most) {
                const Bytes z = makeZip({in});
                kp::ZipSource s;
                s.size = z.size();
                s.read = [&](std::uint64_t at, void* to, std::size_t n) {
                    if (at > z.size() || n > z.size() - at)
                        return std::size_t{0};
                    if (n != 0)
                        std::memcpy(to, z.data() + at, n);
                    return n;
                };
                std::vector<kp::ZipEntry> files;
                kp::ZipStatus st = kp::zipList(s, [](const std::string&) { return true; }, files);
                std::uint64_t made = 0;
                if (st == kp::ZipStatus::Ok)
                    st = kp::zipUnpackEntry(s, files[0], [&](const void*, std::size_t n) {
                        made += n;
                        return true;
                    });
                return made > most ? kp::ZipStatus::Ok : st;
            };
            for (std::size_t i = 0; i < good.packed.size(); ++i) {
                In cut = good, changed = good;
                cut.packed.resize(i);
                changed.packed[i] ^= 0x10;
                // The last bytes of some methods say nothing about the file: it is whole without them, or it is refused.
                if (unpack(cut, 6000) == kp::ZipStatus::Ok && i + 16 < good.packed.size())
                    bad += std::string(p.name) + " cut at " + std::to_string(i) + "; ";
                unpack(changed, 6000);
            }
            for (const std::uint64_t claimed : {1ull, 5999ull, 6001ull, 1ull << 30}) {
                In lie = good;
                lie.claimed = claimed;
                if (unpack(lie, claimed) != kp::ZipStatus::Damaged)
                    bad += std::string(p.name) + " as " + std::to_string(claimed) + " bytes; ";
            }
        }
        CHECK(bad.empty(), bad.c_str());
    }
    TEST("texpack: a dictionary past the limit says so, and one larger than its file is no reason to refuse it");
    {
        const auto patched = [&](std::uint16_t method, std::vector<std::pair<std::size_t, int>> bytes) {
            In in = packedIn(tex(1), method);
            for (const auto& [at, v] : bytes)
                in.packed[at] = static_cast<unsigned char>(v);
            return in;
        };
        In lzma = patched(14, {{5, 0xFF}, {6, 0xFF}, {7, 0xFF}, {8, 0xFF}});
        const ti::Why smallFile = b.add(makeZip({lzma}), "ok.zip");
        fs::remove_all(b.packs / "ok");
        lzma.claimed = 1ull << 30;
        const ti::Why largeFile = b.add(makeZip({lzma}), "a.zip");
        In xz = patched(95, {{16, 40}});
        const std::uint32_t crc = static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, xz.packed.data() + 12, 8));
        for (int i = 0; i < 4; ++i)
            xz.packed[20 + i] = static_cast<unsigned char>(crc >> (8 * i));
        const ti::Why xzWhy = b.add(makeZip({xz}), "a.zip");
        const ti::Why zstd = b.add(makeZip({patched(93, {{5, 0xF8}})}), "a.zip");
        const ti::Why ppmd = b.add(makeZip({patched(98, {{0, 0xF7}, {1, 0x0F}})}), "ok.zip");  // 256 MB
        fs::remove_all(b.packs / "ok");
        CHECK(smallFile == ti::Why::None && largeFile == ti::Why::NeedsMemory && xzWhy == ti::Why::NeedsMemory &&
                  zstd == ti::Why::NeedsMemory && ppmd == ti::Why::None && b.list() == first && b.clean(),
              (std::string(ti::whyText(smallFile)) + ", " + ti::whyText(largeFile) + ", " + ti::whyText(xzWhy) + ", " +
               ti::whyText(zstd) + ", " + ti::whyText(ppmd))
                  .c_str());
    }
    TEST("texpack: another method, encryption, a split archive, a .7z and a .rar are named, not called damaged");
    {
        In unknown = packedIn(tex(1), 14);
        unknown.method = 97;
        In secret{tex(2), small};
        secret.flags = 1;
        Bytes last = makeZip({{tex(1), small}}), part = last, other = noise(5000, 1);
        last[last.size() - 25 + 4] = 1;  // the number of the end record's disk
        part.resize(part.size() / 2);
        const ti::Why w[] = {
            b.add(makeZip({unknown}), "a.zip"), b.add(makeZip({secret}), "a.zip"), b.add(last, "a.zip"),
            b.add(part, "a.zip.001"),
            b.add(makeZip({{tex(1), small}, {"readme.txt", small, true, false, false, 0, 0, 1}}), "ok.zip")};
        fs::remove_all(b.packs / "ok");
        const std::string seven = "7z\xBC\xAF\x27\x1C", rar = "Rar!\x1A\x07";
        std::copy(seven.begin(), seven.end(), other.begin());
        const ti::Why w7 = b.add(other, "a.zip");
        std::copy(rar.begin(), rar.end(), other.begin());
        const ti::Why wr = b.add(other, "a.rar");
        CHECK(w[0] == ti::Why::Unsupported && w[1] == ti::Why::Unsupported && w[2] == ti::Why::Unsupported &&
                  w[3] == ti::Why::Unsupported && w[4] == ti::Why::None && w7 == ti::Why::OtherArchive &&
                  wr == ti::Why::OtherArchive && b.list() == first && b.clean(),
              (std::string(ti::whyText(w[0])) + ", " + ti::whyText(w[1]) + ", " + ti::whyText(w[2]) + ", " +
               ti::whyText(w[3]) + ", " + ti::whyText(w[4]))
                  .c_str());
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
    TEST("texpack: paths out of the pack, drives and links refuse the archive");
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
        for (const In& in : {link, reparse})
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
