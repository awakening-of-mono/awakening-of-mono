// When a machine too slow for match or unlimited runs as with 60 (catch_up_backend.h), and when it stops.
// Build: cmake --build <dir> --target test_catch_up ; exit code 0 = all pass.
#include <algorithm>
#include <cstdio>

#include "../src/kernel/platform/catch_up_backend.h"

using kernel::platform::CatchUp;

static int failed = 0;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            ++failed;                                                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                   \
        }                                                                                                              \
    } while (0)

static constexpr float kField = 16.6833f;

// A machine whose shown pass takes `shown` ms and whose unseen one `unseen`, for `ms`: the pictures it shows a second.
static float play(CatchUp& c, float ms, float shown, float unseen, float gpu, int* turns = nullptr) {
    float t = 0.0f, behind = 0.0f, since = kField;
    int pictures = 0;
    while (t < ms) {
        const bool was = c.on;
        const bool on = c.update(since, kField, gpu);
        if (turns != nullptr && on != was)
            ++*turns;
        const int due = on ? 1 : std::max(1, std::min(4, static_cast<int>(behind / kField)));
        since = shown + unseen * static_cast<float>(due - 1);
        for (int i = 1; i < due; ++i)
            c.notePass(unseen, 0.0f, false, true);
        c.notePass(shown, 0.0f, true, true);
        since = std::max(since, kField * static_cast<float>(due));
        behind = on ? 0.0f : std::max(0.0f, std::min(behind, 4.0f * kField) + since - static_cast<float>(due) * kField);
        t += since;
        ++pictures;
    }
    return static_cast<float>(pictures) * 1000.0f / t;
}

int main() {
    {
        // Fast enough: never.
        CatchUp c;
        CHECK(play(c, 60000.0f, 12.0f, 9.0f, 8.0f) > 59.0f && !c.on);
    }
    {
        // A pass just over a field, and the four-passes-a-picture case of a slow machine in split screen: as fast as 60.
        CatchUp just, slow;
        CHECK(play(just, 60000.0f, 18.0f, 17.5f, 8.0f) > 50.0f);
        CHECK(play(slow, 60000.0f, 70.0f, 65.0f, 60.0f) > 13.0f && slow.on);
    }
    {
        // The slow part ends: back within seconds.
        CatchUp c;
        play(c, 5000.0f, 25.0f, 24.0f, 8.0f);
        CHECK(c.on);
        play(c, 6000.0f, 9.0f, 8.0f, 8.0f);
        CHECK(!c.on);
    }
    {
        // One pass a field fits but the paced loop does not: the tries get rare.
        CatchUp c;
        int turns = 0;
        for (int i = 0; i < 300; ++i)
            play(c, 1000.0f, c.on ? 12.0f : 20.0f, 19.0f, 8.0f, &turns);
        CHECK(turns >= 2 && turns <= 20);
    }
    {
        // A load is not a slow machine.
        CatchUp c;
        for (int i = 0; i < 20; ++i) {
            c.notePass(100.0f, 0.0f, false, true);
            c.notePass(900.0f, 0.0f, true, true);
            CHECK(!c.update(3000.0f, kField, 8.0f));
        }
    }
    {
        // Four passes a picture that take over a second together are one.
        CatchUp c;
        CHECK(play(c, 20000.0f, 350.0f, 340.0f, 60.0f) > 2.5f && c.on);
    }
    {
        // Only the graphics card is too slow: 18 to 20 ms a picture, a pass of 5 ms, every fifth or eighth one unseen. As
        // it was, unless the unseen passes draw too (split screen) and so cost the card a picture each.
        for (const int every : {5, 8}) {
            CatchUp c, split;
            for (int i = 0; i < 4000; ++i) {
                const bool late = i % every == 0;
                for (CatchUp* p : {&c, &split}) {
                    if (late)
                        p->notePass(4.0f, 14.0f, false, p == &split);
                    p->notePass(5.0f, 14.0f, true, true);
                    p->update(late ? 37.0f : 19.0f, kField, 18.0f);
                }
                CHECK(!c.on);
            }
            CHECK(split.on || every == 8);
        }
    }
    std::printf(failed == 0 ? "ok\n" : "%d failed\n", failed);
    return failed == 0 ? 0 : 1;
}
