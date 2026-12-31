#pragma once
// The smaller levels the game makes for a texture pack (manager/tex/texture_pack_levels_backend.h).
#include "../src/manager/tex/texture_pack_levels_backend.h"

namespace texpack_levels_test {

namespace fs = std::filesystem;
namespace tp = manager::texprep;
namespace tb = manager::texblock;
namespace ti = manager::texinstall;
namespace kp = ::kernel::platform;
using Bytes = std::vector<uint8_t>;
using Format = bimg::TextureFormat::Enum;

struct Texel {
    uint8_t r, g, b, a;
};

static uint64_t copies(const ti::Job& j) {
    return tp::copiesOf(j);
}
static void put32(Bytes& b, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
// A .dds of one level, its texels from `at(x, y)`.
static Bytes dds(Format f, uint32_t w, uint32_t h, const std::function<Texel(uint32_t, uint32_t)>& at) {
    Bytes px;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const Texel t = at(x, y);
            px.insert(px.end(), {t.r, t.g, t.b, t.a});
        }
    Bytes b{'D', 'D', 'S', ' '};
    for (const uint32_t v : {124u, 0x81007u, h, w, static_cast<uint32_t>(tp::levelBytes(f, w, h)), 0u, 1u})
        put32(b, v);
    b.resize(76, 0);
    put32(b, 32);
    put32(b, 4);
    const char* const code = f == bimg::TextureFormat::BC7   ? "DX10"
                             : f == bimg::TextureFormat::BC3 ? "DXT5"
                             : f == bimg::TextureFormat::BC2 ? "DXT3"
                                                             : "DXT1";
    b.insert(b.end(), code, code + 4);
    b.resize(108, 0);
    put32(b, 0x1000);
    b.resize(128, 0);
    if (f == bimg::TextureFormat::BC7)
        for (const uint32_t v : {98u, 3u, 0u, 1u, 0u})
            put32(b, v);
    const size_t head = b.size();
    b.resize(head + tp::levelBytes(f, w, h));
    tp::encodeLevel(f, px.data(), w, h, b.data() + head, false);
    return b;
}
// The same with the levels below it, `levels` in all; the header says `said` of them.
static Bytes ddsChain(Format f, uint32_t w, uint32_t h, uint32_t levels, uint32_t said,
                      const std::function<Texel(uint32_t lod, uint32_t x, uint32_t y)>& at) {
    Bytes b = dds(f, w, h, [&](uint32_t x, uint32_t y) { return at(0, x, y); });
    const size_t head = b.size() - tp::levelBytes(f, w, h);
    for (uint32_t lod = 1; lod < levels; ++lod) {
        const Bytes one = dds(f, std::max(1u, w >> lod), std::max(1u, h >> lod),
                              [&](uint32_t x, uint32_t y) { return at(lod, x, y); });
        b.insert(b.end(), one.begin() + static_cast<std::ptrdiff_t>(head), one.end());
    }
    const uint32_t flags = 0xA1007u, caps = 0x401008u;
    std::memcpy(b.data() + 8, &flags, 4);
    std::memcpy(b.data() + 28, &said, 4);
    std::memcpy(b.data() + 108, &caps, 4);
    return b;
}
static void write(const fs::path& p, const Bytes& b) {
    std::FILE* const f = kp::dataOpen(p, "wb");
    std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}
static Bytes read(const fs::path& p) {
    std::error_code ec;
    Bytes b(static_cast<size_t>(fs::file_size(p, ec)));
    std::FILE* const f = ec ? nullptr : kp::dataOpen(p, "rb");
    if (!f)
        return {};
    b.resize(std::fread(b.data(), 1, b.size(), f));
    std::fclose(f);
    return b;
}
static Bytes keptOf(const tp::Item& it) {
    const Bytes file = read(it.source);
    tp::Source s;
    uint32_t offset = 0;
    return tp::wanted(file.data(), file.size(), file.size(), s, offset)
               ? tp::readKept(tp::keptPath(it.prepared, it.source), s, file)
               : Bytes{};
}
static size_t filesIn(const fs::path& dir) {
    std::error_code ec;
    size_t n = 0;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        ++n;
    return n;
}
// The RGBA8 texels of level `lod` (1: the first smaller one) of what is kept for `it`.
static Bytes level(const tp::Item& it, Format f, uint32_t w, uint32_t h, uint32_t lod) {
    static bx::DefaultAllocator s_alloc;
    const Bytes kept = keptOf(it);
    size_t at = 0;
    for (uint32_t k = 1;; ++k) {
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
        if (k == lod)
            break;
        at += tp::levelBytes(f, w, h);
    }
    if (at + tp::levelBytes(f, w, h) > kept.size())
        return {};
    const uint32_t bw = (w + 3) & ~3u, bh = (h + 3) & ~3u;
    Bytes px(static_cast<size_t>(bw) * bh * 4);
    bimg::imageDecodeToRgba8(&s_alloc, px.data(), kept.data() + at, bw, bh, bw * 4, f);
    return px;
}
static bool nearly(const Bytes& px, size_t texel, Texel t, int by) {
    const int want[4] = {t.r, t.g, t.b, t.a};
    if (px.size() < texel * 4 + 4)
        return false;
    for (int c = 0; c < 4; ++c)
        if (std::abs(px[texel * 4 + c] - want[c]) > by)
            return false;
    return true;
}

static void run() {
    const fs::path root =
        fs::temp_directory_path() / ("aom_levels_test_" + std::to_string(SDL_GetPerformanceCounter()));
    const fs::path packs = root / "texture_packs", pack = packs / "HD", prepared = pack / ti::kPreparedFolder;
    fs::create_directories(pack);
    constexpr Format kFormats[] = {bimg::TextureFormat::BC1, bimg::TextureFormat::BC2, bimg::TextureFormat::BC3,
                                   bimg::TextureFormat::BC7};
    auto picture = [](uint32_t x, uint32_t y) {
        return Texel{static_cast<uint8_t>(40 + x), static_cast<uint8_t>(200 - y),
                     static_cast<uint8_t>(60 + (x + y) / 2), 128};
    };
    std::vector<tp::Item> items;
    std::vector<Bytes> sources;
    for (int i = 0; i < 4; ++i) {
        items.push_back({pack / ("t" + std::to_string(i) + ".dds"), prepared});
        sources.push_back(dds(kFormats[i], 128, 64, picture));
        write(items[i].source, sources[i]);
    }

    TEST("texpack levels: every format gets its whole chain, close to the picture, and the pack's files stay");
    {
        tp::Preparation p;
        tp::prepare(p, items, 3);
        bool ok =
            p.finished && p.why == ti::Why::None && p.made == 4 && p.kept == 0 && p.step == 2 && p.permille == 1000;
        for (int i = 0; ok && i < 4; ++i) {
            const Bytes one = level(items[i], kFormats[i], 128, 64, 1);
            ok = keptOf(items[i]).size() == tp::lowerBytes({kFormats[i], 128, 64}) &&
                 read(items[i].source) == sources[i];
            for (uint32_t y = 0; ok && y < 32; ++y)
                for (uint32_t x = 0; ok && x < 64; ++x) {
                    Texel t = picture(x * 2, y * 2);
                    t.a = 255;
                    ok = nearly(one, y * 64 + x, t, i < 3 ? 12 : 6);
                }
        }
        CHECK(ok && filesIn(prepared) == 4, ti::whyText(p.why));
    }
    TEST("texpack levels: a second preparation makes nothing");
    {
        tp::Preparation p;
        tp::prepare(p, items, 2);
        CHECK(p.finished && p.made == 0 && p.missing == 0 && p.kept == 4, "made again");
    }
    TEST("texpack levels: a changed file is not given the old levels, and gets new ones");
    {
        const Bytes before = keptOf(items[3]);
        write(items[3].source, dds(kFormats[3], 128, 64, [](uint32_t, uint32_t) { return Texel{250, 10, 20, 128}; }));
        fs::last_write_time(items[3].source, fs::last_write_time(items[3].source) + std::chrono::seconds(5));
        const bool stale = keptOf(items[3]).empty();
        tp::Preparation p;
        tp::prepare(p, items, 2);
        CHECK(!before.empty() && stale && p.made == 1 && p.kept == 3 &&
                  nearly(level(items[3], kFormats[3], 128, 64, 3), 5, {250, 10, 20, 255}, 2),
              "stale levels");
    }
    TEST("texpack levels: a damaged file is not read, a cut one is made again");
    {
        const fs::path kept = tp::keptPath(prepared, items[2].source);
        const Bytes good = read(kept);
        Bytes bad = good;
        bad[bad.size() / 2] ^= 0x40;
        write(kept, bad);
        const bool refused = keptOf(items[2]).empty();
        bad = good;
        bad.resize(bad.size() / 2);
        write(kept, bad);
        tp::Preparation p;
        tp::prepare(p, items, 1);
        CHECK(refused && p.made == 1 && read(kept) == good, "damaged levels");
    }
    TEST("texpack levels: a killed preparation goes on where it was, and its half file goes");
    {
        fs::remove(tp::keptPath(prepared, items[0].source));
        fs::remove(tp::keptPath(prepared, items[1].source));
        write(prepared / "t0.dds.levels.7.part", Bytes(5000, 1));
        write(prepared / "gone.dds.levels", Bytes(500, 1));
        tp::Preparation p;
        tp::prepare(p, items, 2);
        CHECK(p.made == 2 && p.kept == 2 && filesIn(prepared) == 4, "not resumed");
    }
    TEST(
        "texpack levels: a cancel keeps what is made, leaves no half file, and the next one goes on; the player's leaves none");
    {
        fs::remove_all(prepared);
        std::vector<tp::Item> many = items;
        for (int i = 4; i < 40; ++i) {
            many.push_back({pack / ("t" + std::to_string(i) + ".dds"), prepared});
            write(many[i].source, dds(bimg::TextureFormat::BC7, 256, 256, picture));
        }
        const auto p = tp::startPreparation(many);
        while (!p->finished && (p->step != 2 || p->permille < 100))
            SDL_Delay(1);
        p->cancel = true;
        while (!p->finished)
            SDL_Delay(1);
        const uint32_t made = p->made;
        const size_t left = filesIn(prepared);
        bool whole = true;
        for (const tp::Item& it : many)
            whole = whole && (!fs::exists(tp::keptPath(prepared, it.source)) || !keptOf(it).empty());
        tp::Preparation again;
        tp::prepare(again, many, 2);
        CHECK(p->why == ti::Why::Cancelled && made > 0 && made < 40 && left == made && whole && again.kept == made &&
                  again.made == 40 - made && again.why == ti::Why::None,
              std::to_string(made).c_str());
        // A killed run's files beside the ones to make, then the player's cancel.
        for (size_t i = 5; i < many.size(); ++i)
            fs::remove(tp::keptPath(prepared, many[i].source));
        const auto q = tp::startPreparation(many);
        while (!q->finished && (q->step != 2 || q->permille < 100))
            SDL_Delay(1);
        q->discard = true;
        q->cancel = true;
        while (!q->finished)
            SDL_Delay(1);
        bool sourcesStay = q->why == ti::Why::Cancelled && q->kept == 5 && !fs::exists(prepared);
        for (const tp::Item& it : many)
            sourcesStay = sourcesStay && fs::exists(it.source);
        CHECK(sourcesStay, std::to_string(filesIn(prepared)).c_str());
        for (size_t i = 4; i < many.size(); ++i)
            fs::remove(many[i].source);
    }
    TEST("texpack levels: with files to make it waits for a yes, writes nothing before it, and a cancel ends the wait");
    {
        fs::remove_all(prepared);
        const auto waitFor = [](const std::atomic<bool>& b) {
            for (int k = 0; k < 5000 && !b; ++k)
                SDL_Delay(1);
            return b.load();
        };
        const auto no = tp::startPreparation(items, false);
        const bool asked = waitFor(no->waiting) && !no->finished && no->total == items.size() && !fs::exists(prepared);
        no->cancel = true;
        const bool ended = waitFor(no->finished) && no->why == ti::Why::Cancelled && !fs::exists(prepared);
        const auto yes = tp::startPreparation(items, false);
        waitFor(yes->waiting);
        yes->go = true;
        const bool made = waitFor(yes->finished) && yes->made == items.size() && yes->done == yes->total;
        const auto ready = tp::startPreparation(items, false);
        CHECK(asked && ended && made && waitFor(ready->finished) && ready->total == 0 && ready->kept == items.size(),
              "waiting");
    }
    TEST(
        "texpack levels: a pack is added prepared; a cancel, no space or a failed write while it is leaves all as it was");
    {
        texpack_install_test::Bench b;
        b.root = root / "add";
        b.packs = b.root / "texture_packs";
        fs::create_directories(b.packs);
        std::vector<texpack_install_test::In> in;
        for (int i = 0; i < 30; ++i)
            in.push_back(
                {texpack_install_test::tex(i, ".dds"), dds(bimg::TextureFormat::BC7, 256, 256, picture), false});
        const Bytes zip = texpack_install_test::makeZip(in);
        const auto itemsOf = [](const fs::path& folder) {
            std::vector<tp::Item> v;
            for (const auto& e : fs::directory_iterator(folder))
                if (e.path().extension() == ".dds")
                    v.push_back({e.path(), folder / ti::kPreparedFolder});
            return v;
        };
        const auto add = [&](const char* name, tp::Preparation& p, auto during) {
            const auto j = b.job(zip, name);
            j->cancel = false;
            std::thread t([&] { tp::addPack(*j, p, b.packs, itemsOf); });
            during(*j);
            t.join();
            return j->why;
        };
        const auto cancelIn = [](tp::Preparation& p) {
            return [&p](ti::Job& j) {
                while (p.step != 2 || p.done < 3)
                    std::this_thread::yield();
                j.cancel = true;
                p.cancel = true;
            };
        };
        const auto nothing = [](ti::Job&) {};
        tp::Preparation p1, p2, p3, p4, p5;
        bool ok = add("New.zip", p1, cancelIn(p1)) == ti::Why::Cancelled && b.list().empty() && b.clean();
        CHECK(ok, "cancel, nothing installed");
        ok = add("New.zip", p2, nothing) == ti::Why::None && b.clean() && p2.made == 30 &&
             filesIn(b.packs / "New" / ti::kPreparedFolder) == 30;
        tp::Preparation again;
        tp::prepare(again, itemsOf(b.packs / "New"), 2);
        CHECK(ok && again.kept == 30 && again.total == 0, "added, but not prepared");
        const std::string before = b.list();
        const auto time = fs::last_write_time(b.packs / "New" / ti::kPreparedFolder);
        const auto same = [&] {
            return b.clean() && b.list() == before &&
                   fs::last_write_time(b.packs / "New" / ti::kPreparedFolder) == time;
        };
        CHECK(add("New.zip", p3, cancelIn(p3)) == ti::Why::Cancelled && same(), "cancel, replacing");
        // The room goes between the first look and the preparation.
        const auto j = b.job(zip, "New.zip");
        const bool roomAtFirst = j->why == ti::Why::None;
        texpack_install_test::setFree("1000");
        j->cancel = false;
        tp::addPack(*j, p4, b.packs, itemsOf);
        texpack_install_test::setFree("");
        CHECK(roomAtFirst && j->why == ti::Why::NoSpace && j->need > j->stored + ti::kSpareBytes && same(), "no space");
        // A folder where one of the files should go.
        const auto blocked = [&](const fs::path& folder) {
            auto v = itemsOf(folder);
            fs::create_directories(tp::keptPath(v[7].prepared, v[7].source) / "x");
            return v;
        };
        const auto f = b.job(zip, "New.zip");
        f->cancel = false;
        tp::addPack(*f, p5, b.packs, blocked);
        CHECK(f->why == ti::Why::Store && same(), ti::whyText(f->why));
        // Room for the files, but not for what is made of them too.
        texpack_install_test::setFree(std::to_string(j->stored + ti::kSpareBytes + 4096).c_str());
        const auto both = b.job(zip, "New.zip", copies);
        texpack_install_test::setFree("");
        CHECK(both->why == ti::Why::NoSpace && same(), ti::whyText(both->why));
    }
    TEST("texpack levels: a file's own levels are used, and only the ones it lacks are made");
    {
        fs::remove_all(prepared);
        // Each own level its own colour, the alpha on the pack's scale.
        const auto colours = [](uint32_t lod, uint32_t, uint32_t) {
            return Texel{static_cast<uint8_t>(20 + lod * 20), static_cast<uint8_t>(250 - lod * 20), 60,
                         static_cast<uint8_t>(40 + lod * 8)};
        };
        const auto one = [&](const Bytes& file, uint32_t own, size_t kept, bool keptFile) {
            const tp::Item it{pack / "own.dds", prepared};
            write(it.source, file);
            fs::remove_all(prepared);
            tp::Source s;
            uint32_t at = 0;
            if (!tp::blockSource(file.data(), file.size(), file.size(), s, at) || s.own != own)
                return false;
            const bool before = tp::restOf(s, file, at, prepared, it.source).empty() == (kept == 0 || keptFile);
            tp::Preparation p;
            tp::prepare(p, {it}, 1);
            const Bytes rest = tp::restOf(s, file, at, prepared, it.source);
            return before && p.made == (keptFile ? 1u : 0u) && fs::exists(prepared) == keptFile &&
                   rest.size() == kept && read(it.source) == file &&
                   tp::ownBytes(s) + rest.size() == tp::levelBytes(s.fmt, s.w, s.h) + tp::lowerBytes({s.fmt, s.w, s.h});
        };
        std::string wrong;
        for (const Format f : kFormats) {
            const size_t block = tp::levelBytes(f, 4, 4);
            // 256 x 128: 9 levels; the seventh is 4 x 2.
            if (!one(ddsChain(f, 256, 128, 9, 9, colours), 9, 0, false))
                wrong += "whole ";
            if (!one(ddsChain(f, 256, 256, 7, 7, colours), 7, 2 * block, false))
                wrong += "to 4x4 ";
            if (!one(ddsChain(f, 256, 128, 2, 2, colours), 2, tp::lowerBytes({f, 256, 128, 2}), true))
                wrong += "two ";
            // The header says more than the file holds, or than there can be.
            if (!one(ddsChain(f, 256, 128, 2, 9, colours), 2, tp::lowerBytes({f, 256, 128, 2}), true))
                wrong += "false count ";
            if (!one(ddsChain(f, 256, 128, 9, 4000000000u, colours), 9, 0, false))
                wrong += "wild count ";
            Bytes cut = ddsChain(f, 256, 128, 9, 9, colours);
            cut.resize(cut.size() - block * 3 - 1);  // into the sixth level's 8 x 4: 9..7 are a block each
            tp::Source s;
            uint32_t at = 0;
            if (!tp::blockSource(cut.data(), cut.size(), cut.size(), s, at) || s.own != 5 ||
                !one(cut, 5, 5 * block, false))
                wrong += "cut " + std::to_string(s.own) + " ";
            cut.resize(at + tp::levelBytes(f, 256, 128) - 1);
            if (tp::blockSource(cut.data(), cut.size(), cut.size(), s, at))
                wrong += "first cut ";
        }
        fs::remove(pack / "own.dds");
        CHECK(wrong.empty(), wrong.c_str());
    }
    TEST("texpack levels: what is made below a file's own levels goes on from them, on the same alpha scale");
    {
        // Own level 1 has another colour than level 0, so what is below shows which one it came from.
        std::string wrong;
        static bx::DefaultAllocator s_alloc;
        for (const Format f : kFormats)
            for (const uint32_t w : {128u, 100u}) {
                const Bytes file = ddsChain(f, w, 60, 2, 2, [f](uint32_t lod, uint32_t, uint32_t) {
                    return lod == 0
                               ? Texel{200, 40, 40, 128}
                               : Texel{40, 200, 40, static_cast<uint8_t>(f == bimg::TextureFormat::BC1 ? 255 : 64)};
                });
                tp::Source s;
                uint32_t at = 0;
                tp::blockSource(file.data(), file.size(), file.size(), s, at);
                const std::vector<uint8_t> rest = tp::makeLevels(s, file.data() + at, false);
                const int alpha = f == bimg::TextureFormat::BC1 ? 255 : 128;
                Bytes px(64);
                bool ok = rest.size() == tp::lowerBytes(s);
                for (size_t b = 0; ok && b < rest.size(); b += tp::levelBytes(f, 4, 4)) {
                    bimg::imageDecodeToRgba8(&s_alloc, px.data(), rest.data() + b, 4, 4, 16, f);
                    for (int t = 0; ok && t < 16; ++t)
                        ok = std::abs(px[t * 4] - 40) < 9 && std::abs(px[t * 4 + 1] - 200) < 9 &&
                             std::abs(px[t * 4 + 3] - alpha) < 9;
                }
                if (!ok)
                    wrong += std::to_string(f) + "/" + std::to_string(w) + " ";
            }
        CHECK(wrong.empty(), wrong.c_str());
    }
    TEST("texpack levels: the estimate of an archive is what adding it takes, and a whole pack needs no more");
    {
        namespace t = texpack_install_test;
        t::Bench b;
        b.root = root / "estimate";
        b.packs = b.root / "texture_packs";
        fs::create_directories(b.packs);
        const auto colours = [](uint32_t lod, uint32_t, uint32_t) {
            return Texel{static_cast<uint8_t>(20 + lod * 20), 90, 60, 128};
        };
        const Format f = bimg::TextureFormat::BC7;
        const Bytes whole = ddsChain(f, 256, 256, 9, 9, colours), four = ddsChain(f, 256, 256, 7, 7, colours),
                    two = ddsChain(f, 512, 256, 2, 2, colours), none = ddsChain(f, 512, 512, 1, 1, colours);
        // The loader takes one file of a texture, the first by name: a/ before b/, and .dds before .png.
        const std::vector<t::In> mixed{{t::tex(1, ".dds"), whole},       {t::tex(2, ".dds"), four},
                                       {t::tex(3, ".dds"), two},         {t::tex(4, ".dds"), none, false},
                                       {"b/" + t::tex(5, ".dds"), none}, {"A/" + t::tex(5, ".dds"), four},
                                       {"b/" + t::tex(6, ".dds"), none}, {"c/" + t::tex(6, ".dds"), two},
                                       {t::tex(7), t::noise(5000, 3)},   {t::tex(8, ".dds"), t::noise(5000, 3)}};
        const auto look = [&](const Bytes& zip, const char* name) {
            write(b.root / "in.zip", zip);
            auto j = std::make_shared<ti::Job>();
            j->file.reset(kp::dataOpen(b.root / "in.zip", "rb"), [](std::FILE* q) { std::fclose(q); });
            j->fileName = name;
            ti::inspect(*j, b.packs, copies);
            return j;
        };
        const auto j = look(t::makeZip(mixed), "Mixed.zip");
        const uint64_t said = j->need - ti::kSpareBytes;
        const auto firsts = [](const fs::path& folder) {
            std::vector<tp::Item> v;
            for (const char* n : {"", "A/", "b/"})
                for (int i = 1; i < 9; ++i) {
                    const fs::path p = folder / n / t::tex(i, ".dds");
                    if (fs::exists(p) && !(std::string(n) == "b/" && i == 5))
                        v.push_back({p, folder / ti::kPreparedFolder});
                }
            return v;
        };
        j->cancel = false;
        tp::Preparation p;
        tp::addPack(*j, p, b.packs, firsts);
        uint64_t took = 0;
        for (const auto& e : fs::recursive_directory_iterator(b.packs / "Mixed"))
            if (!e.is_directory())
                took += (e.file_size() + 4095) & ~4095ull;
        CHECK(j->why == ti::Why::None && p.made == 3 && said == took,
              (std::to_string(said) + " said, " + std::to_string(took)).c_str());

        // As much room as the whole pack takes: it goes in, one that needs copies does not.
        const Bytes full = t::makeZip({{t::tex(1, ".dds"), whole}, {t::tex(2, ".dds"), four}}),
                    bare = t::makeZip({{t::tex(1, ".dds"), none}});
        const auto free = look(full, "Full.zip");
        t::setFree(std::to_string(free->need).c_str());
        const bool in = look(full, "Full.zip")->why == ti::Why::None && free->need == free->stored + ti::kSpareBytes;
        t::setFree(std::to_string(ti::kSpareBytes + ((none.size() + 4095) & ~4095ull)).c_str());
        const auto out = look(bare, "Bare.zip");
        t::setFree("");
        CHECK(in && out->why == ti::Why::NoSpace && !fs::exists(b.packs / "Full"), ti::whyText(out->why));
        // A damaged first part: counted, not trusted.
        Bytes bad = t::makeZip({{t::tex(1, ".dds"), none}});
        std::fill(bad.begin() + 80, bad.begin() + 120, static_cast<uint8_t>(0xFF));
        const auto odd = look(bad, "Bad.zip");
        CHECK(odd->need == odd->stored + ((none.size() / 3 + 8191) & ~4095ull) + ti::kSpareBytes, "damaged");
    }
    TEST("texpack levels: without the space nothing is written, and it says how much it takes");
    {
        fs::remove_all(prepared);
        texpack_install_test::setFree("1000");
        tp::Preparation p;
        tp::prepare(p, items, 2);
        texpack_install_test::setFree("");
        CHECK(p.finished && p.why == ti::Why::NoSpace && p.need > ti::kSpareBytes && p.made == 0 &&
                  !fs::exists(prepared) && read(items[0].source) == sources[0],
              ti::whyText(p.why));
    }
    TEST("texpack levels: a cut-out keeps how much of it is solid, and its edge takes no colour from clear texels");
    {
        // Leaves: green where solid, black where clear, solid on 3 of 8 columns.
        const tp::Item it{pack / "leaf.dds", prepared};
        write(it.source, dds(bimg::TextureFormat::BC7, 64, 64, [](uint32_t x, uint32_t) {
                  return x % 8 < 3 ? Texel{30, 160, 20, 128} : Texel{0, 0, 0, 0};
              }));
        tp::Preparation p;
        tp::prepare(p, {it}, 1);
        bool ok = p.made == 1;
        for (uint32_t lod = 1; ok && lod <= 6; ++lod) {
            const Bytes px = level(it, bimg::TextureFormat::BC7, 64, 64, lod);
            double cover = 0;
            for (size_t i = 0; i < px.size(); i += 4) {
                cover += px[i + 3] / 255.0;
                if (px[i + 3] > 64)
                    ok = ok && px[i + 1] > 120;
            }
            cover /= static_cast<double>(px.size()) / 4;
            ok = ok && std::abs(cover - 0.375) < 0.05;  // a block of colour and alpha apart has four alphas
        }
        CHECK(ok, "coverage or edge colour");
    }
    TEST("texpack levels: sizes that are no power of two, and what is left alone");
    {
        const tp::Item odd{pack / "odd.dds", prepared}, cut{pack / "cut.dds", prepared}, text{pack / "x.dds", prepared};
        write(odd.source, dds(bimg::TextureFormat::BC3, 100, 36, picture));
        Bytes half = dds(bimg::TextureFormat::BC3, 64, 64, picture);
        half.resize(half.size() / 2);
        write(cut.source, half);
        write(text.source, Bytes(400, 'x'));
        tp::Preparation p;
        tp::prepare(p, {odd, cut, text}, 1);
        CHECK(p.made == 1 && p.missing == 1 && p.why == ti::Why::None &&
                  keptOf(odd).size() == tp::lowerBytes({kFormats[2], 100, 36}) &&
                  nearly(level(odd, kFormats[2], 100, 36, 1), 0, {41, 199, 60, 255}, 12),
              ti::whyText(p.why));
    }
    TEST("texpack levels: removing the pack takes them too, also in the middle of a preparation");
    {
        std::vector<tp::Item> many = items;
        for (int i = 4; i < 40; ++i) {
            many.push_back({pack / ("t" + std::to_string(i) + ".dds"), prepared});
            write(many[i].source, dds(bimg::TextureFormat::BC7, 256, 256, picture));
        }
        const auto p = tp::startPreparation(many);
        while (!p->finished && (p->step != 2 || p->permille < 100))
            SDL_Delay(1);
        const bool busy = !p->finished;
        bool removed = false;
        ti::removePack(packs, "HD", [&](bool ok) { removed = ok; });
        while (!p->finished)
            SDL_Delay(1);
        CHECK(busy && removed && filesIn(packs) == 0, "left behind");
    }
    // The converted files, read back by Arm's own decoder (in bimg).
    constexpr uint32_t kToAstc = 1u << bimg::TextureFormat::BC1 | 1u << bimg::TextureFormat::BC2 |
                                 1u << bimg::TextureFormat::BC3 | 1u << bimg::TextureFormat::BC7;
    fs::create_directories(pack);
    static bx::DefaultAllocator s_alloc;
    const auto decoded = [&](Format f, const uint8_t* blocks, uint32_t w, uint32_t h) {
        Bytes px(static_cast<size_t>(w) * h * 4);
        bimg::imageDecodeToRgba8(&s_alloc, px.data(), blocks, w, h, w * 4, f);
        return px;
    };
    TEST(
        "texpack astc: a file of every format is converted whole, each level as the file or the BC preparation has it");
    {
        std::string wrong;
        // Hues that turn, and alpha that runs apart from them, flat, or cut out.
        for (const Format f : kFormats)
            for (int kind = 0; kind < 3; ++kind)
                for (const uint32_t own : {1u, 3u, 8u}) {
                    const auto at = [&](uint32_t lod, uint32_t x, uint32_t y) {
                        x <<= lod;
                        y <<= lod;
                        const uint8_t a = kind == 0 ? 128 : kind == 1 ? static_cast<uint8_t>(x) : (y & 64) ? 128 : 0;
                        return Texel{static_cast<uint8_t>(255 - 2 * y), static_cast<uint8_t>(x + y),
                                     static_cast<uint8_t>(2 * x),
                                     f == bimg::TextureFormat::BC1 && a ? uint8_t(255) : a};
                    };
                    const tp::Item it{pack / "c.dds", prepared, kToAstc};
                    const Bytes file = ddsChain(f, 128, 128, own, own, at);
                    write(it.source, file);
                    fs::remove_all(prepared);
                    tp::Preparation p, again;
                    tp::prepare(p, {it}, 1);
                    tp::prepare(again, {it}, 1);
                    tp::Source s;
                    const Bytes kept = tp::readAstc(prepared, it.source, kToAstc, s);
                    tp::Source bc;
                    uint32_t offset = 0;
                    tp::blockSource(file.data(), file.size(), file.size(), bc, offset);
                    const Bytes lower = tp::lowerBytes(bc) ? tp::makeLevels(bc, file.data() + offset, false) : Bytes{};
                    bool ok = p.made == 1 && p.converts && again.kept == 1 && again.total == 0 && s.astc &&
                              kept.size() == tp::madeBytes(s) && read(it.source) == file && filesIn(prepared) == 1;
                    size_t atKept = 0, atBc = offset, atLower = 0;
                    std::string where;
                    for (uint32_t lod = 0; ok && lod < 3; ++lod) {  // the smallest are all edges
                        const uint32_t n = 128 >> lod;
                        const Bytes got = decoded(bimg::TextureFormat::ASTC4x4, kept.data() + atKept, n, n);
                        Bytes want = decoded(f, lod < own ? file.data() + atBc : lower.data() + atLower, n, n);
                        double err = 0;
                        for (size_t i = 0; i < got.size(); ++i) {
                            int v = want[i];
                            if (i % 4 == 3 && lod < own && f != bimg::TextureFormat::BC1)
                                v = std::min(255, v * 2);
                            if (i % 4 == 3 && lod >= own && f == bimg::TextureFormat::BC1)
                                continue;  // half clear is something BC1 cannot say
                            const int solid = i % 4 == 3 ? 255 : std::min(255, want[i | 3] * 2);
                            err += (got[i] - v) * (got[i] - v) * solid / 255.0;
                        }
                        err = std::sqrt(err / static_cast<double>(got.size()));
                        if (err > 6.0)
                            where += " level " + std::to_string(lod) + " " + std::to_string(err);
                        atKept += tp::levelBytes(bimg::TextureFormat::ASTC4x4, n, n);
                        (lod < own ? atBc : atLower) += tp::levelBytes(f, n, n);
                    }
                    if (!ok || !where.empty())
                        wrong +=
                            std::to_string(f) + "/" + std::to_string(kind) + "/" + std::to_string(own) + where + "; ";
                }
        CHECK(wrong.empty(), wrong.c_str());
    }
    TEST("texpack astc: every block of one alpha keeps its four colours, and flat clear and solid blocks are exact");
    {
        std::string wrong;
        uint32_t seed = 7;
        const auto rnd = [&seed] { return seed = seed * 1664525u + 1013904223u, seed >> 16; };
        Bytes bc, astc;
        for (int i = 0; i < 4096; ++i) {
            const uint8_t alpha = static_cast<uint8_t>(i % 5 == 0 ? 0 : i % 5 == 1 ? 128 : rnd() % 129);
            uint8_t b[16] = {alpha, alpha};
            for (int k = 8; k < 16; ++k)
                b[k] = static_cast<uint8_t>(rnd());
            if (i % 7 == 0)
                std::memcpy(b + 10, b + 8, 2);
            bc.insert(bc.end(), b, b + 16);
        }
        const tp::Source s{bimg::TextureFormat::BC3, 256, 256, 1, true};
        astc = tp::makeLevels(s, bc.data(), false);
        const Bytes got = decoded(bimg::TextureFormat::ASTC4x4, astc.data(), 256, 256),
                    want = decoded(s.fmt, bc.data(), 256, 256);
        int colour = 0, alpha = 0;
        for (size_t i = 0; i < want.size(); ++i)
            if (i % 4 == 3)
                alpha = std::max(alpha, std::abs(got[i] - std::min(255, want[i] * 2)));
            else
                colour = std::max(colour, std::abs(got[i] - want[i]));
        CHECK(colour <= 3 && alpha == 0, (std::to_string(colour) + " " + std::to_string(alpha)).c_str());
    }
    TEST("texpack astc: a changed, cut or damaged one is not read, a half written one goes, and it is made again");
    {
        const tp::Item it{pack / "c.dds", prepared, kToAstc};
        const fs::path kept = tp::keptPath(prepared, it.source, true);
        const auto have = [&] {
            tp::Source s;
            return !tp::readAstc(prepared, it.source, kToAstc, s).empty();
        };
        const auto made = [&] {
            tp::Preparation p;
            tp::prepare(p, {it}, 1);
            return p.made == 1 && have() && filesIn(prepared) == 1;
        };
        write(it.source, dds(bimg::TextureFormat::BC3, 128, 64, picture));
        const bool first = made();
        const Bytes good = read(kept);
        Bytes bad = good;
        bad[bad.size() / 2] ^= 0x40;
        write(kept, bad);
        const bool damaged = have();
        bad = good;
        bad.resize(bad.size() - 100);
        write(kept, bad);
        write(prepared / "c.dds.astc.3.part", Bytes(5000, 1));
        write(prepared / "c.dds.levels", Bytes(500, 1));
        const bool cut = have(), second = made() && read(kept) == good;
        write(it.source, dds(bimg::TextureFormat::BC3, 128, 64, [](uint32_t, uint32_t) { return Texel{9, 9, 9, 9}; }));
        fs::last_write_time(it.source, fs::last_write_time(it.source) + std::chrono::seconds(5));
        const bool stale = have(), third = made() && read(kept) != good;
        CHECK(first && !damaged && !cut && second && !stale && third, "not remade");
        // On a graphics chip that takes the file as it is, its own preparation replaces it.
        tp::Preparation p;
        tp::prepare(p, {{it.source, prepared}}, 1);
        CHECK(p.made == 1 && !p.converts && filesIn(prepared) == 1 && fs::exists(tp::keptPath(prepared, it.source)),
              "both kept");
        fs::remove(it.source);
    }
    TEST("texpack astc: the estimate counts what is converted, a cancelled add leaves nothing, a done one is ready");
    {
        namespace t = texpack_install_test;
        t::Bench b;
        b.root = root / "astc";
        b.packs = b.root / "texture_packs";
        fs::create_directories(b.packs);
        std::vector<t::In> in;
        for (int i = 0; i < 24; ++i)
            in.push_back({t::tex(i, ".dds"),
                          i % 2 ? dds(bimg::TextureFormat::BC3, 256, 256, picture)
                                : ddsChain(bimg::TextureFormat::BC3, 256, 256, 9, 9,
                                           [&](uint32_t, uint32_t x, uint32_t y) { return picture(x, y); }),
                          false});
        const Bytes zip = t::makeZip(in);
        const auto itemsOf = [](const fs::path& folder) {
            std::vector<tp::Item> v;
            for (const auto& e : fs::directory_iterator(folder))
                if (e.path().extension() == ".dds")
                    v.push_back({e.path(), folder / ti::kPreparedFolder, kToAstc});
            return v;
        };
        const auto room = [](const ti::Job& j) { return tp::copiesOf(j, kToAstc); };
        const auto no = b.job(zip, "New.zip", room);
        no->cancel = false;
        tp::Preparation p1, p2, again;
        std::thread th([&] { tp::addPack(*no, p1, b.packs, itemsOf); });
        while (p1.step != 2 || p1.done < 3)
            std::this_thread::yield();
        no->cancel = true;
        p1.cancel = true;
        th.join();
        const bool nothing = no->why == ti::Why::Cancelled && b.list().empty() && b.clean();
        const auto yes = b.job(zip, "New.zip", room);
        const uint64_t said = yes->need - ti::kSpareBytes;
        yes->cancel = false;
        tp::addPack(*yes, p2, b.packs, itemsOf);
        uint64_t took = 0;
        for (const auto& e : fs::recursive_directory_iterator(b.packs / "New"))
            if (!e.is_directory())
                took += (e.file_size() + 4095) & ~4095ull;
        tp::prepare(again, itemsOf(b.packs / "New"), 1);
        CHECK(nothing && yes->why == ti::Why::None && p2.made == 24 && said == took && again.kept == 24 &&
                  again.total == 0,
              (std::to_string(said) + " said, " + std::to_string(took)).c_str());
    }
    std::error_code ec;
    fs::remove_all(root, ec);
}

}  // namespace texpack_levels_test
