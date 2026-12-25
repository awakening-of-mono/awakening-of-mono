// The NICO.DAT virtual disc (src/kernel/io/nico_overlay_backend.h) against the files it reads.
// Build: cmake --build <dir> --target test_nico_disc
// Run:   test_nico_disc <retail NICO.DAT> <preview NICO.DAT>; exit 0 = pass, 1 = fail, 2 = a disc missing.

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "../src/kernel/io/nico_overlay_backend.h"

static int g_fail = 0, g_run = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        ++g_run;                                                                                                       \
        if (!(c)) {                                                                                                    \
            ++g_fail;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

static std::vector<char> readDirect(const std::string& path, uint64_t off, size_t n) {
    std::ifstream f(path, std::ios::binary);
    f.seekg(static_cast<std::streamoff>(off));
    std::vector<char> v(n);
    f.read(v.data(), static_cast<std::streamsize>(n));
    v.resize(static_cast<size_t>(f.gcount()));
    return v;
}

static std::vector<char> readStream(const std::string& nico, uint64_t off, size_t n) {
    kernel::NicoDiscStream f(nico);
    f.seekg(static_cast<std::streamoff>(off));
    std::vector<char> v(n);
    f.read(v.data(), static_cast<std::streamsize>(n));
    v.resize(static_cast<size_t>(f.gcount()));
    return v;
}

static uint64_t streamSize(const std::string& nico) {
    kernel::NicoDiscStream f(nico);
    f.seekg(0, std::ios::end);
    return static_cast<uint64_t>(f.tellg());
}

// count @0x2E, u16 table[count] @0x32, grpCnt, texGrpCnt, then (sector, size) pairs.
static void checkHeader(const std::string& nico, uint64_t total, uint32_t wantPairsAt) {
    const std::vector<char> h = readStream(nico, 0, 68 * 2048);
    CHECK(h.size() == 68 * 2048);
    if (h.size() != 68 * 2048)
        return;
    uint32_t count = 0, grpCnt = 0, texCnt = 0;
    std::memcpy(&count, h.data() + 0x2E, 4);
    const uint32_t at = 0x32 + 2 * count;
    std::memcpy(&grpCnt, h.data() + at, 4);
    std::memcpy(&texCnt, h.data() + at + 4, 4);
    const uint32_t pairsAt = at + 8;
    CHECK(pairsAt == wantPairsAt);
    CHECK(grpCnt > 0 && pairsAt + 8ull * (grpCnt + texCnt) <= h.size());
    uint32_t used = 0, bad = 0;
    uint64_t maxEnd = 0;
    for (uint32_t i = 0; i < grpCnt + texCnt && pairsAt + 8ull * i + 8 <= h.size(); ++i) {
        uint32_t sector = 0, size = 0;
        std::memcpy(&sector, h.data() + pairsAt + 8 * i, 4);
        std::memcpy(&size, h.data() + pairsAt + 8 * i + 4, 4);
        if (size == 0)
            continue;
        ++used;
        const uint64_t end = uint64_t(sector) * 2048 + size;
        if (sector < 68 || end > total)
            ++bad;
        maxEnd = end > maxEnd ? end : maxEnd;
    }
    CHECK(used > 0);
    CHECK(bad == 0);
    std::printf("  header: count=%u grpCnt=%u texGrpCnt=%u pairs@0x%X used=%u maxEnd=%llu\n", count, grpCnt, texCnt,
                pairsAt, used, static_cast<unsigned long long>(maxEnd));
}

static bool testRetail(const std::string& nico) {
    auto& disc = kernel::nicoDisc();
    if (!disc.open(nico))
        return false;
    std::printf("retail: %s\n", nico.c_str());
    CHECK(disc.bootElf == "SCES_533.26");
    CHECK(disc.parts.size() == 5);
    CHECK(disc.size() == 4609283560ull);
    CHECK(streamSize(nico) == 4609283560ull);
    for (size_t i = 1; i < disc.parts.size(); ++i) {
        const int failBefore = g_fail;
        const auto& prev = disc.parts[i - 1];
        const auto& cur = disc.parts[i];
        CHECK(cur.start == prev.start + prev.size);
        constexpr size_t kSide = 5000;  // not a sector multiple, so the read is unaligned both ends
        std::vector<char> want = readDirect(prev.path, prev.size - kSide, kSide);
        const std::vector<char> head = readDirect(cur.path, 0, kSide);
        want.insert(want.end(), head.begin(), head.end());
        CHECK(want.size() == 2 * kSide);
        CHECK(readStream(nico, cur.start - kSide, 2 * kSide) == want);
        std::vector<char> raw(2 * kSide);
        CHECK(disc.read(cur.start - kSide, raw.data(), raw.size()) == raw.size() && raw == want);
        std::printf("  boundary %zu at 0x%llX (%s|%s): %s\n", i, static_cast<unsigned long long>(cur.start),
                    prev.path.c_str(), cur.path.c_str(), g_fail == failBefore ? "ok" : "FAIL");
    }
    const auto& last = disc.parts.back();
    CHECK(readStream(nico, disc.size() - 100, 4096) == readDirect(last.path, last.size - 100, 4096));
    CHECK(readStream(nico, disc.size() - 100, 4096).size() == 100);
    checkHeader(nico, disc.size(), 0xF02);
    return true;
}

static bool testPreview(const std::string& nico) {
    auto& disc = kernel::nicoDisc();
    if (!disc.open(nico))
        return false;
    std::printf("preview: %s\n", nico.c_str());
    const uint64_t fileSize = static_cast<uint64_t>(std::filesystem::file_size(nico));
    CHECK(disc.bootElf == "SCPS_150.97");
    CHECK(disc.parts.size() == 1);
    CHECK(disc.size() == fileSize);
    CHECK(streamSize(nico) == fileSize);
    uint64_t x = 0x9E3779B97F4A7C15ull;
    int same = 0;
    for (int i = 0; i < 64; ++i) {
        x = x * 6364136223846793005ull + 1442695040888963407ull;
        const uint64_t off = (x >> 11) % fileSize;
        const size_t n = static_cast<size_t>(1 + (x & 0x3FFFF));
        if (readStream(nico, off, n) == readDirect(nico, off, n))
            ++same;
    }
    CHECK(same == 64);
    CHECK(readStream(nico, fileSize - 7, 4096) == readDirect(nico, fileSize - 7, 4096));
    CHECK(readStream(nico, 0, 68 * 2048) == readDirect(nico, 0, 68 * 2048));
    checkHeader(nico, disc.size(), 0xEA8);
    return true;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::printf("usage: test_nico_disc <retail NICO.DAT> <preview NICO.DAT>\n");
        return 2;
    }
    const std::string retail = argv[1], preview = argv[2];
    const bool r = testRetail(retail);
    const bool p = testPreview(preview);
    kernel::nicoDisc().close();
    std::printf("%d checks, %d failed\n", g_run, g_fail);
    if (g_fail)
        return 1;
    if (!r || !p) {
        std::printf("UNMEASURED: cannot open %s\n", !r ? retail.c_str() : preview.c_str());
        return 2;
    }
    return 0;
}
