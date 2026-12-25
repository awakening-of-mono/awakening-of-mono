// Co-op split view (PC upgrade, setting coop; no PS2 equivalent): the second 3D sound listener.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../../kernel/sound/snd_sep_player_struct.h"
#include <SDL.h>
#include "coop_view.h"

namespace gamecore {
inline void* testGetCamPos(void* outQuad, std::uint8_t* matDst);  // debug/camdebug_monitor_test.h
}
namespace manager {
void sound3DCalc(std::uint8_t* seSlot, float* emitterPos, float* camPos, float* camMatrix);
}

namespace coop_audio_detail {

// AOM_DIAG_COOPAUDIO (a test tool): 1 logs each 3D voice's volume and pan from both cameras and the one
// played; p1 logs the same but plays P1's, as without the second listener.
inline int diagMode() {
    static int s = -1;
    if (s < 0) {
        const char* v = std::getenv("AOM_DIAG_COOPAUDIO");
        s = (v == nullptr || *v == 0 || *v == '0') ? 0 : (std::strcmp(v, "p1") == 0 ? 2 : 1);
    }
    return s;
}

// A voice's first tick, then every 10th frame.
inline bool logThis(const std::uint8_t* seSlot, std::uint32_t frame) {
    static std::uint32_t lastNode[32] = {};
    const std::uint32_t i =
        (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(seSlot)) - cell::kernel::sndSepRecBase) / 112u;
    const std::uint32_t node =
        static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SndSepPlayer*>(seSlot)->node);
    if (i < 32 && lastNode[i] != node) {
        lastNode[i] = node;
        return true;
    }
    return frame % 10u == 0;
}

inline bool& inProbe() {
    static bool b = false;
    return b;
}

// The faithful result for one camera, on a copy of the record: {volume 0..127, pan 1..127}.
inline void probe(const std::uint8_t* seSlot, const float* emitterPos, const float* pos, const std::uint8_t* mtx,
                  int& vol, float& pan) {
    alignas(16) std::uint8_t rec[112];
    alignas(16) float e[4], p[4];
    alignas(16) std::uint8_t m[64];
    std::memcpy(rec, seSlot, sizeof rec);
    std::memcpy(e, emitterPos, sizeof e);
    std::memcpy(p, pos, sizeof p);
    std::memcpy(m, mtx, sizeof m);
    inProbe() = true;
    ::manager::sound3DCalc(rec, e, p, reinterpret_cast<float*>(m));
    inProbe() = false;
    vol = *reinterpret_cast<const std::int16_t*>(rec + 0x28);
    pan = *reinterpret_cast<const float*>(rec + 0x24);
}

}  // namespace coop_audio_detail

// sound3DCalc, before its distance: while the screen is split and P2 has its own cameraman, swaps in P2's
// camera position and matrix when P2's camera is nearer the emitter, so the faithful volume and pan are
// P2's. One voice either way: a sound near both players is not doubled.
inline void aom_coopSoundListener(std::uint8_t* seSlot, const float* emitterPos, float* camPos, float* camMatrix) {
    namespace C = ::kernel::platform::coop;
    namespace D = coop_audio_detail;
    if (D::inProbe() || !::kernel::platform::coopOn() || !C::view().split || C::state().active != 0 ||
        !::gamecore::coop_view_detail::secondCameraman())
        return;
    alignas(16) float pos2[4];
    alignas(16) std::uint8_t mtx2[64];
    {
        const C::Scope scope(1);
        if (::gamecore::testGetCamPos(pos2, mtx2) == nullptr)
            return;
    }
    const auto distSq = [emitterPos](const float* cam) {
        const float dx = emitterPos[0] - cam[0], dy = emitterPos[1] - cam[1], dz = emitterPos[2] - cam[2];
        return dx * dx + dy * dy + dz * dz;
    };
    const float d1 = distSq(camPos), d2 = distSq(pos2);
    const bool second = d2 < d1 && D::diagMode() != 2;
    if (D::diagMode() != 0 && D::logThis(seSlot, C::view().frame)) {
        int v1 = 0, v2 = 0;
        float p1 = 0.0f, p2 = 0.0f;
        D::probe(seSlot, emitterPos, camPos, reinterpret_cast<const std::uint8_t*>(camMatrix), v1, p1);
        D::probe(seSlot, emitterPos, pos2, mtx2, v2, p2);
        SDL_Log("[coop-audio] f=%u rec=0x%08x node=0x%08x at (%.1f,%.1f,%.1f) P1 d=%.1f vol=%d pan=%.0f | P2 d=%.1f "
                "vol=%d pan=%.0f -> P%d",
                C::view().frame, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(seSlot)),
                static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SndSepPlayer*>(seSlot)->node),
                emitterPos[0], emitterPos[1], emitterPos[2], SDL_sqrtf(d1), v1, p1, SDL_sqrtf(d2), v2, p2,
                second ? 2 : 1);
    }
    if (!second)
        return;
    std::memcpy(camPos, pos2, sizeof pos2);
    std::memcpy(camMatrix, mtx2, sizeof mtx2);
}
