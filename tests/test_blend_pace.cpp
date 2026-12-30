// The middle step of the in-between pictures (blend_pace_backend.h): when pictures are drawn between the full rate and
// one a tick, and at which interval.
// Build: cmake --build <dir> --target test_blend_pace ; exit code 0 = all pass.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../src/kernel/render/blend_pace_backend.h"

using kernel::BlendPace;

static int failed = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++failed;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

static constexpr float kField = 16.6833f, kPass = 6.0f;

static bool near(float a, float b) {
    return std::fabs(a - b) < 0.01f;
}

// GPU ms a picture by the timer, every 20th tick of a ride along the cliffs (165 Hz, Vulkan, a GTX 1650).
static const float kRide[] = {5.9f,  6.4f,  8.0f,  8.0f,  8.4f,  8.7f,  8.3f,  8.8f,  9.6f,  9.5f,  9.5f,  10.3f, 9.7f,
                              9.9f,  10.2f, 10.0f, 10.1f, 10.8f, 9.9f,  9.2f,  9.5f,  9.5f,  9.5f,  10.5f, 9.9f,  9.5f,
                              10.3f, 10.1f, 10.5f, 10.9f, 11.2f, 10.5f, 11.1f, 10.0f, 10.6f, 11.1f, 10.8f, 9.8f,  10.4f,
                              9.7f,  9.7f,  10.4f, 9.6f,  9.3f,  9.8f,  9.0f,  9.1f,  10.2f, 9.5f,  9.5f,  10.1f, 10.0f,
                              9.3f,  9.9f,  10.3f, 9.8f,  10.1f, 10.0f, 9.4f,  9.5f,  9.1f,  8.9f,  9.1f,  10.0f, 9.8f,
                              10.2f, 9.8f,  9.0f,  9.1f,  10.2f, 10.2f, 10.0f, 9.4f,  9.0f,  9.1f,  10.1f};

struct Ride {
    float onShare = 0.0f, unseen = 0.0f, fps = 0.0f;
    int starts = 0;
};
// kRide, tick by tick, on a GPU that needs `factor` times what its timer says: a frame call waits until the picture
// before the last is done, as bgfx's does.
static Ride ride(float factor, float scale) {
    const int ticks = static_cast<int>(sizeof(kRide) / sizeof(kRide[0])) * 20;
    BlendPace p;
    Ride r;
    double loop = 0.0, slot = 0.0, gpu = 0.0, gpuBefore = 0.0, field = 0.0;
    int pictures = 0, on = 0, unseen = 0;
    unsigned seed = 1;
    const auto random = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return static_cast<double>((seed >> 16) & 1023u) / 1023.0;
    };
    for (int i = 0; i < ticks; ++pictures) {
        double start = std::max(loop, field + kField), at = start;
        if (p.on) {
            const double period = p.periodMs, was = slot;
            slot = was == 0.0 || loop > was + 2.0 * period ? loop : was + period;
            if (was != 0.0)
                p.noteStart(static_cast<float>(loop - was - period));
            start = std::max(loop, slot);
            at = slot;
        } else {
            slot = 0.0;
        }
        const int due = std::min(4, static_cast<int>((at - field) / kField + 1e-6));
        const double cost = kRide[std::min(i, ticks - 1) / 20] * scale;
        for (int d = 0; d < due; ++d, ++i) {
            const bool was = p.on;
            on += was ? 1 : 0;
            r.starts +=
                p.update(true, false, 165.0f, static_cast<float>(cost * (0.94 + 0.12 * random())), kField, kPass) &&
                !was;
        }
        field += due * static_cast<double>(kField);
        unseen += std::max(due - 1, 0);
        double hand = start + (due > 0 ? kPass * due : 1.5) + (random() > 0.98 ? 4.0 * random() : 0.0);
        if (p.on)
            hand = std::max(hand, at + p.handOverMs(kPass));
        loop = std::max(hand, gpuBefore);
        gpuBefore = gpu;
        gpu = std::max(gpu, loop) + cost * factor;
    }
    r.onShare = static_cast<float>(on) / static_cast<float>(ticks);
    r.unseen = static_cast<float>(unseen) / static_cast<float>(ticks);
    r.fps = static_cast<float>(pictures * 1000.0 / loop);
    return r;
}

int main() {
    {
        // Only while the full rate is held off, and only once a picture was measured.
        BlendPace p;
        CHECK(!p.update(false, false, 165.0f, 6.0f, kField, kPass));
        CHECK(!p.update(true, false, 165.0f, -1.0f, kField, kPass));
        CHECK(!p.update(true, false, 0.0f, 9.0f, kField, kPass));
    }
    {
        // VSync off: what the picture costs and a little more, never shorter than a refresh or the tick's own work.
        BlendPace p;
        CHECK(p.update(true, false, 165.0f, 9.3f, kField, kPass) && near(p.periodMs, 9.3f * BlendPace::kLoad));
        BlendPace fast;
        CHECK(fast.update(true, false, 165.0f, 3.0f, kField, 2.0f) && near(fast.periodMs, 1000.0f / 165.0f));
        CHECK(near(p.handOverMs(6.0f), 6.0f) && near(p.handOverMs(12.0f), p.periodMs - BlendPace::kPassGap));
        BlendPace cpu;
        CHECK(cpu.update(true, false, 165.0f, 6.5f, kField, 11.0f) && near(cpu.periodMs, 7.7f));
    }
    {
        // VSync on: whole refreshes, two at least.
        BlendPace p;
        CHECK(p.update(true, true, 165.0f, 9.3f, kField, kPass) && near(p.periodMs, 2000.0f / 165.0f));
        BlendPace q;
        CHECK(q.update(true, true, 240.0f, 6.0f, kField, kPass) && near(q.periodMs, 2000.0f / 240.0f));
        CHECK(q.update(true, true, 240.0f, 9.0f, kField, kPass) && near(q.periodMs, 3000.0f / 240.0f));
        // Back to the shorter one only with something to spare.
        CHECK(q.update(true, true, 240.0f, 7.4f, kField, kPass) && near(q.periodMs, 3000.0f / 240.0f));
        CHECK(q.update(true, true, 240.0f, 6.9f, kField, kPass) && near(q.periodMs, 2000.0f / 240.0f));
        // A 60, 75, 100 or 120 Hz display has no whole number of refreshes in between.
        for (const float hz : {60.0f, 75.0f, 100.0f, 120.0f}) {
            BlendPace none;
            CHECK(!none.update(true, true, hz, 9.3f, kField, kPass));
        }
    }
    {
        // A GPU without room for more than a picture a tick.
        BlendPace p;
        for (const float ms : {13.2f, 16.0f, 17.0f, 30.0f}) {
            CHECK(!p.update(true, false, 165.0f, ms, kField, kPass));
            CHECK(!p.update(true, true, 165.0f, ms, kField, kPass));
        }
    }
    {
        // The interval stands still while the cost wavers, and follows a real change.
        BlendPace p;
        p.update(true, false, 165.0f, 9.0f, kField, kPass);
        const float was = p.periodMs;
        for (int i = 0; i < 100; ++i)
            CHECK(p.update(true, false, 165.0f, i % 2 ? 8.7f : 9.3f, kField, kPass) && p.periodMs == was);
        CHECK(p.update(true, false, 165.0f, 11.0f, kField, kPass) && p.periodMs > was);
    }
    {
        // A cost at the edge does not switch it on and off: a stop rests.
        BlendPace p;
        int changes = 0;
        bool last = false;
        for (int i = 0; i < 1200; ++i) {
            const bool on = p.update(true, false, 165.0f, i % 10 < 5 ? 12.0f : 14.8f, kField, kPass);
            changes += on != last ? 1 : 0;
            last = on;
        }
        CHECK(changes <= 10);
    }
    {
        // A renderer whose pictures take 1.28 times what the timer says: the interval grows until they start on time.
        BlendPace p;
        constexpr float kNeed = 10.4f * 1.28f;
        float sum = 0.0f, lag = 0.0f, worst = 0.0f;
        for (int i = 0; i < 6000; ++i) {
            CHECK(p.update(true, false, 165.0f, 10.4f, kField, kPass));
            lag = std::max(0.0f, lag + kNeed - p.periodMs);
            p.noteStart(lag);
            worst = std::max(worst, i >= 1000 ? lag : 0.0f);
            sum += p.periodMs;
        }
        // Never a whole picture behind, which would lose a tick.
        CHECK(p.periodMs > kNeed * 0.95f && worst < kNeed && sum / 6000.0f < kNeed * 1.05f);
    }
    {
        // After one stop it starts again within seconds; a start that does not last makes the next one wait longer.
        BlendPace p;
        for (int i = 0; i < 1000; ++i)
            p.update(true, false, 165.0f, 11.0f, kField, kPass);
        CHECK(!p.update(true, false, 165.0f, 15.0f, kField, kPass));
        int rest[3] = {};
        for (int& n : rest) {
            while (!p.update(true, false, 165.0f, 11.0f, kField, kPass))
                ++n;
            p.update(true, false, 165.0f, 15.0f, kField, kPass);
        }
        CHECK(rest[0] <= 130 && rest[1] > rest[0] && rest[2] > rest[1]);
    }
    {
        // VSync on at the edge of two refreshes: no start that ends at once.
        BlendPace p;
        int starts = 0;
        for (int i = 0; i < 6000; ++i) {
            const bool was = p.on;
            starts += p.update(true, true, 165.0f, i % 7 < 3 ? 10.6f : 11.1f, kField, kPass) && !was ? 1 : 0;
        }
        CHECK(starts == 0);
    }
    // The ride: on nearly all the way, no tick lost, whatever share of the cost the timer sees. 1.33 is the recorded one.
    for (const float factor : {1.0f, 1.2f, 1.33f}) {
        const Ride r = ride(factor, 1.0f);
        std::printf("ride x%.2f: %.1f pictures a second, on %.0f%%, %d starts, unseen %.1f%%\n", factor, r.fps,
                    r.onShare * 100.0f, r.starts, r.unseen * 100.0f);
        CHECK(r.onShare > 0.85f && r.unseen < 0.005f && r.fps > 70.0f && r.starts <= 3);
    }
    {
        // A GPU without room for it: hardly ever on, and not on and off all the time.
        const Ride r = ride(1.05f, 1.8f);
        CHECK(r.onShare < 0.15f && r.starts <= 2);
    }
    std::printf(failed == 0 ? "ok\n" : "%d failed\n", failed);
    return failed == 0 ? 0 : 1;
}
