// The disc's read-ahead worker (src/kernel/io/disc_read_ahead_backend.h) against a disc made up here.
// Build: cmake --build <dir> --target test_disc_read_ahead
// Run:   test_disc_read_ahead; exit 0 = pass, 1 = fail.

#include <atomic>
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

#include "../src/kernel/io/disc_read_ahead_backend.h"

using kernel::DiscReadAhead;
using namespace std::chrono_literals;

static int g_fail = 0, g_run = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        ++g_run;                                                                                                       \
        if (!(c)) {                                                                                                    \
            ++g_fail;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

static constexpr std::uint64_t kSize = 9 * 1024 * 1024 + 777;

static std::uint8_t at(std::uint64_t off) {
    return static_cast<std::uint8_t>((off * 2654435761u) >> 13);
}

static std::size_t readDisc(std::uint64_t off, void* dst, std::size_t n) {
    if (off >= kSize)
        return 0;
    n = static_cast<std::size_t>(std::min<std::uint64_t>(n, kSize - off));
    for (std::size_t i = 0; i < n; ++i)
        static_cast<std::uint8_t*>(dst)[i] = at(off + i);
    return n;
}

static bool same(std::uint64_t off, const std::vector<std::uint8_t>& v, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i)
        if (v[i] != at(off + i))
            return false;
    return true;
}

int main() {
    std::vector<std::uint8_t> buf(DiscReadAhead::kMaxWant);
    {
        std::atomic<int> reads{0};
        std::atomic<bool> largest{true};
        DiscReadAhead a([&](std::uint64_t off, void* dst, std::size_t n) {
            ++reads;
            if (n > DiscReadAhead::kBlock * DiscReadAhead::kRun)
                largest = false;
            return readDisc(off, dst, n);
        });
        CHECK(!a.copy(0, buf.data(), 1));
        // Requests all over the disc, the largest ones, and ones across block edges.
        std::mt19937 rng(130);
        for (int i = 0; i < 400; ++i) {
            const std::uint64_t n = i % 4 == 0 ? DiscReadAhead::kMaxWant : 1 + rng() % 200000;
            const std::uint64_t off = rng() % (kSize - n);
            a.want(off, n);
            CHECK(a.wait(off, n, 5s));
            CHECK(a.copy(off, buf.data(), static_cast<std::size_t>(n)));
            CHECK(same(off, buf, static_cast<std::size_t>(n)));
        }
        CHECK(largest);
        // What follows a request comes without being asked for, and is not read twice.
        a.want(5 * 1024 * 1024, 32768);
        const std::uint64_t next = 5 * 1024 * 1024 + DiscReadAhead::kAhead - DiscReadAhead::kBlock;
        CHECK(a.wait(next, 32768, 5s));
        const int before = reads;
        a.want(5 * 1024 * 1024, 32768);
        std::this_thread::sleep_for(20ms);
        CHECK(reads == before);
        CHECK(a.copy(next, buf.data(), 32768) && same(next, buf, 32768));
        // Past the largest request nothing starts.
        a.want(0, DiscReadAhead::kMaxWant + 1);
        CHECK(!a.wait(0, DiscReadAhead::kBlock, 20ms));
        // The disc's end: the bytes that are there, and no more.
        a.want(kSize - 100, 100);
        CHECK(a.wait(kSize - 100, 100, 5s));
        CHECK(a.copy(kSize - 100, buf.data(), 100) && same(kSize - 100, buf, 100));
        CHECK(!a.copy(kSize - 100, buf.data(), 101));
    }
    {
        // A read that fails ends the wait and copies nothing; the next request tries again.
        std::atomic<bool> broken{true};
        DiscReadAhead a(
            [&](std::uint64_t off, void* dst, std::size_t n) { return broken ? 0 : readDisc(off, dst, n); });
        a.want(1000, 5000);
        CHECK(a.wait(1000, 5000, 5s));
        CHECK(!a.copy(1000, buf.data(), 5000));
        broken = false;
        a.want(1000, 5000);
        CHECK(a.wait(1000, 5000, 5s));
        CHECK(a.copy(1000, buf.data(), 5000) && same(1000, buf, 5000));
    }
    {
        // A slow disk: the wait gives up at its limit, and a new request comes before the rest of the old one.
        std::atomic<std::uint64_t> last{0};
        DiscReadAhead a([&](std::uint64_t off, void* dst, std::size_t n) {
            std::this_thread::sleep_for(30ms);
            last = off;
            return readDisc(off, dst, n);
        });
        a.want(0, 1000);
        CHECK(!a.wait(0, 1000, 1ms));
        a.want(4 * 1024 * 1024, 1000);
        CHECK(a.wait(4 * 1024 * 1024, 1000, 5s));
        CHECK(last == 4 * 1024 * 1024);
    }  // and the destructor does not wait for the rest
    std::printf("%d checks, %d failed\n", g_run, g_fail);
    return g_fail == 0 ? 0 : 1;
}
