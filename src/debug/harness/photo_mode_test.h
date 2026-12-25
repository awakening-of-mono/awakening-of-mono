#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Photo mode step 3 test: scripted input for photo mode, which
// reads port 0 once a display frame, frozen or not, where AOM_PAD_SCRIPT reaches only the game's VBlank. Test only.
//   AOM_PHOTO_PADS=<clock>:<token>[:<hold>][,...]  token: select, start, l1, r1, l2, r2, l3, r3, up, down, left,
//                  right, cross, circle, triangle, square, or lx|ly|rx|ry=<-1..1>, prefixed
//                  "p2." for port 2; hold in frames (1).
//   AOM_PHOTO_SHOTS=<prefix> and AOM_PHOTO_SHOT_AT=<clock>[,...]: the display frame at each clock saved as
//                  <prefix><clock>.png.
//   AOM_PHOTO_ALBUM_OPS=<clock>:<op>[,...]  op: dump (re-read the index), fav<N> (toggle favourite), del<N>
//                  (delete); N counts the album's list from 0, newest first. The index file is logged before and
//                  after each op.
// The clock is the pad's VBlank tick plus every frozen display frame so far: it agrees with AOM_PAD_SCRIPT's ticks
// until the first freeze and keeps counting while frozen.
#include <bgfx/bgfx.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../kernel/platform/game_freeze_backend.h"
#include "../../kernel/platform/photo_index_backend.h"
#include "../../kernel/sound/iop/sg2iop_state.h"
#include "../../manager/camera/camera_lws_slot_struct.h"
#include "../../gamecore/fade/fade_param_struct.h"
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/gamecore_cells_scalar.h"

namespace manager {
inline void* get_main_type_camera_lws_animation();  // camera/camera_lws_animation.h
}
namespace gamecore {
inline const char* aom_photoModeBlocked(int port);  // link/bridges/photo_mode.h
inline bool aom_photoModeOpen();
inline void* get_main_cameraman();         // camera/cameraman_manager.h
inline int32_t GAMEUTIL_get_player_obj();  // game_util/gameutil_queries.h
}  // namespace gamecore
inline int32_t is_playing_lws_movie_now_game_camera(void* cameraman);  // camera/game_camera.h

namespace aom::dbg {

struct PhotoModeTest {
    struct Press {
        std::uint32_t at, hold;
        std::uint16_t bit;
        int stick;  // -1: a button; else LX, LY, RX, RY
        float value;
        int port;  // 0, or 1 for a token prefixed "p2."
    };
    bool parsed = false;
    std::vector<Press> presses;
    std::vector<std::uint32_t> shots;
    struct AlbumOp {
        std::uint32_t at;
        char op[16];
    };
    std::vector<AlbumOp> albumOps;
    char prefix[512] = {};
    std::uint32_t frozenTotal = 0;
};
inline PhotoModeTest& photoModeTest() {
    static PhotoModeTest t;
    if (t.parsed)
        return t;
    t.parsed = true;
    namespace PB = ::kernel::PadButton;
    if (const char* s = std::getenv("AOM_PHOTO_PADS")) {
        const char* p = s;
        while (*p != '\0') {
            unsigned at = 0, hold = 1;
            char name[16] = {};
            float v = 0.0f;
            PhotoModeTest::Press q{};
            if (std::sscanf(p, "%u:%15[a-z0-9.]", &at, name) == 2) {
                const char* rest = std::strchr(p, ':') + 1 + std::strlen(name);
                int port = 0;
                if (std::strncmp(name, "p2.", 3) == 0) {
                    port = 1;
                    std::memmove(name, name + 3, std::strlen(name + 3) + 1);
                }
                if (*rest == '=') {
                    v = static_cast<float>(std::atof(rest + 1));
                    rest = std::strpbrk(rest, ":,");
                    rest = rest ? rest : "";
                }
                if (*rest == ':')
                    hold = static_cast<unsigned>(std::atoi(rest + 1));
                static const char* const kSticks[] = {"lx", "ly", "rx", "ry"};
                q = {at, hold > 0 ? hold : 1u, 0, -1, v, port};
                for (int i = 0; i < 4; ++i)
                    if (std::strcmp(name, kSticks[i]) == 0)
                        q.stick = i;
                if (std::strcmp(name, "select") == 0)
                    q.bit = PB::SELECT;
                else if (std::strcmp(name, "l2") == 0)
                    q.bit = PB::L2;
                else if (std::strcmp(name, "r2") == 0)
                    q.bit = PB::R2;
                else if (std::strcmp(name, "l3") == 0)
                    q.bit = PB::L3;
                else if (std::strcmp(name, "r3") == 0)
                    q.bit = PB::R3;
                static const struct {
                    const char* name;
                    std::uint16_t bit;
                } kButtons[] = {
                    {"up", PB::UP},         {"down", PB::DOWN},     {"left", PB::LEFT},   {"right", PB::RIGHT},
                    {"l1", PB::L1},         {"r1", PB::R1},         {"cross", PB::CROSS}, {"triangle", PB::TRIANGLE},
                    {"square", PB::SQUARE}, {"circle", PB::CIRCLE}, {"start", PB::START}};
                for (const auto& b : kButtons)
                    if (std::strcmp(name, b.name) == 0)
                        q.bit = b.bit;
                if (q.bit != 0 || q.stick >= 0)
                    t.presses.push_back(q);
            }
            const char* e = std::strchr(p, ',');
            if (e == nullptr)
                break;
            p = e + 1;
        }
    }
    if (const char* s = std::getenv("AOM_PHOTO_SHOTS"))
        std::snprintf(t.prefix, sizeof(t.prefix), "%s", s);
    if (const char* s = std::getenv("AOM_PHOTO_SHOT_AT"))
        for (const char* p = s; *p != '\0';) {
            t.shots.push_back(static_cast<std::uint32_t>(std::strtoul(p, nullptr, 10)));
            const char* e = std::strchr(p, ',');
            if (e == nullptr)
                break;
            p = e + 1;
        }
    if (const char* s = std::getenv("AOM_PHOTO_ALBUM_OPS"))
        for (const char* p = s; *p != '\0';) {
            PhotoModeTest::AlbumOp o{};
            if (std::sscanf(p, "%u:%15[a-z0-9]", &o.at, o.op) == 2)
                t.albumOps.push_back(o);
            const char* e = std::strchr(p, ',');
            if (e == nullptr)
                break;
            p = e + 1;
        }
    if (!t.presses.empty() || !t.shots.empty() || !t.albumOps.empty())
        std::fprintf(stderr, "[photo-test] %zu presses, %zu shots '%s'\n", t.presses.size(), t.shots.size(), t.prefix);
    return t;
}

// AOM_PHOTO_PROBE=<n>: every n clocks, whether Select would open photo mode now and, if not, the first check that
// fails, with the cutscene state those checks read.
inline void photoModeProbe(std::uint32_t clock) {
    static const long every = std::getenv("AOM_PHOTO_PROBE") ? std::atol(std::getenv("AOM_PHOTO_PROBE")) : 0;
    if (every <= 0 || clock % static_cast<std::uint32_t>(every) != 0 || ::gamecore::aom_photoModeOpen())
        return;
    const char* const why = ::gamecore::aom_photoModeBlocked(0);
    const ::gamecore::FadeParam* const bars = demoBarFadeParam();
    void* const cameraman = ::gamecore::get_main_cameraman();
    SDL_Log("[photo-probe] clock %u: %s (pause %d gameMode %u flow %d fade %.2f bars %.2f->%.2f lws %d title %d "
            "op1 end %d player 0x%x stage %d reload %d)",
            clock, why != nullptr ? why : "opens", static_cast<int>(gcGlobal()->pauseGame),
            static_cast<unsigned>(::__gameMode()), static_cast<int>(::gameflowState()),
            static_cast<double>(::screenFadeValue()), static_cast<double>(bars->currentValue),
            static_cast<double>(bars->targetValue),
            cameraman != nullptr ? ::is_playing_lws_movie_now_game_camera(cameraman) : -1,
            static_cast<int>(::titleMenuOpen()), static_cast<int>(::opflowOpDeleteReq()),
            static_cast<unsigned>(::gamecore::GAMEUTIL_get_player_obj()), static_cast<int>(gcGlobal()->curStage),
            static_cast<int>(::stageReloadRequest()));
}

// Once a display frame, before photo mode reads the ports: the scripted presses and sticks at this frame's clock, and
// its shot.
inline void photoModeTestInput(std::uint16_t* held, float (*stick)[4]) {
    photoModeProbe(::kernel::pad_backend_detail::tickCount() + photoModeTest().frozenTotal);
    PhotoModeTest& t = photoModeTest();
    if (t.presses.empty() && t.shots.empty() && t.albumOps.empty())
        return;
    const std::uint32_t clock = ::kernel::pad_backend_detail::tickCount() + t.frozenTotal;
    for (const PhotoModeTest::AlbumOp& o : t.albumOps) {
        if (o.at != clock)
            continue;
        namespace pi = ::kernel::photo_index;
        auto logIndex = [](const char* when) {
            std::ifstream in(pi::folder() / pi::kIndexName, std::ios::binary);
            std::stringstream ss;
            ss << in.rdbuf();
            SDL_Log("[photo-test] index %s:\n%s", when, ss.str().c_str());
        };
        logIndex("before");
        if (std::strcmp(o.op, "dump") == 0)
            pi::state().loaded = false;
        const std::vector<pi::Entry> list = pi::list();
        const unsigned n = static_cast<unsigned>(std::strtoul(o.op + 3, nullptr, 10));
        const bool fav = std::strncmp(o.op, "fav", 3) == 0, del = std::strncmp(o.op, "del", 3) == 0;
        if ((fav || del) && n < list.size()) {
            const bool r = fav ? pi::toggleFavourite(list[n].file) : pi::remove(list[n].file);
            SDL_Log("[photo-test] clock %u: %s %s -> %d", clock, o.op, list[n].file.c_str(), r ? 1 : 0);
        }
        for (const pi::Entry& e : pi::list(true))
            SDL_Log("[photo-test] favourite: %s", e.file.c_str());
        logIndex("after");
    }
    for (const PhotoModeTest::Press& q : t.presses) {
        if (clock < q.at || clock >= q.at + q.hold)
            continue;
        if (q.stick >= 0)
            stick[q.port][q.stick] = q.value;
        else
            held[q.port] = static_cast<std::uint16_t>(held[q.port] | q.bit);
        if (clock == q.at)
            SDL_Log("[photo-test] clock %u (pad tick %u): port %d %s bits 0x%04x value %.2f for %u", clock,
                    ::kernel::pad_backend_detail::tickCount(), q.port + 1, q.stick >= 0 ? "stick" : "button", q.bit,
                    static_cast<double>(q.value), q.hold);
    }
    for (const std::uint32_t at : t.shots)
        if (at == clock && t.prefix[0] != '\0') {
            static char path[600];
            std::snprintf(path, sizeof(path), "%s%u.png", t.prefix, clock);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
            SDL_Log("[photo-test] shot %s (%s)", path, ::kernel::platform::isFrozen() ? "frozen" : "running");
        }
}
// After photo mode's frame: a display frame that will run no GP pass advances the clock here.
inline void photoModeTestEnd() {
    if (::kernel::platform::isFrozen())
        ++photoModeTest().frozenTotal;
}

// AOM_PHOTO_CUT_LOG=<n>: every n GP passes, the cutscene's clocks and the streamed sound's place, keyed by the GP pass
// count, so a run frozen in a cutscene compares line for line with one that was not:
// game and anime time, the main LWS camera's frame, the SPU2's sample count and
// each keyed stream voice's ring offset and NAX.
inline void photoCutLogPass() {
    static const long every = std::getenv("AOM_PHOTO_CUT_LOG") ? std::atol(std::getenv("AOM_PHOTO_CUT_LOG")) : 0;
    static std::uint64_t passes = 0;
    const ::kernel::platform::GameFreeze& f = ::kernel::platform::gameFreeze();
    if (f.frozen && !f.stepping)
        return;  // a photo frame's frameEnd: no game pass
    ++passes;
    if (every <= 0 || passes % static_cast<std::uint64_t>(every) != 0)
        return;
    const ::manager::CameraLwsSlot* const lws =
        static_cast<const ::manager::CameraLwsSlot*>(::manager::get_main_type_camera_lws_animation());
    char voices[256] = {};
    int n = 0;
    ::kernel::sg2iopm1::Module& m = ::kernel::sg2iopm1::module();
    for (int core = 0; core < 2; ++core)
        for (int v = 0; v < 24; ++v) {
            const ::kernel::sg2iopm1::StreamVoice& sv = m.record7218[core * 24 + v];
            if (sv.state == 0 || n > 200)
                continue;
            const std::uint32_t nax = ::kernel::sceSdGetAddr(static_cast<std::uint16_t>(core | (v << 1) | 0x2240));
            n += std::snprintf(voices + n, sizeof(voices) - static_cast<std::size_t>(n), " %d:%x:%x", core * 24 + v,
                               static_cast<unsigned>(sv.offset), static_cast<unsigned>(nax));
        }
    std::fprintf(stderr,
                 "[photo-cut] pass %llu tick %u game %.4f anime %.4f lws %.3f spu2 %llu mode %u bars %.3f stream%s\n",
                 static_cast<unsigned long long>(passes), ::kernel::pad_backend_detail::tickCount(),
                 static_cast<double>(gcGlobal()->gameTime), static_cast<double>(gcGlobal()->animeTime),
                 lws != nullptr ? static_cast<double>(lws->animationClass.animationFrame) : -1.0,
                 static_cast<unsigned long long>(::kernel::spu2::state().ticks), static_cast<unsigned>(::__gameMode()),
                 static_cast<double>(::demoBarFadeValue()), n > 0 ? voices : " none");
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
