#pragma once
// PC enhancement (particle_lag_smooth).
// An emitter that follows a geometry pointer reads its node's pose from the previous tick (emitterQuatToAxis), so
// it and the particles that follow it trail the node by one tick of the node's motion. A tick of two VBlanks makes
// that two ticks for one frame, and the cards jump back the next: OP1's near fog, 14 units in front of the camera,
// blinks. While such an emitter is drawn, it and its following particles are moved forward by the motion the
// longer tick added, then put back bit for bit, so the game state never sees the move. Host state only.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/render/camera_interp_backend.h"
#include "particle_effect_struct.h"

namespace manager {

struct ParticleLagSmooth {
    static bool on() { return ::kernel::platform::particleLagSmoothOn(); }

    // The game time step of this tick and the one before, and the shortest of the last kHistory ticks (one
    // VBlank's step at the game's current speed).
    static constexpr int kHistory = 60;
    float dtCur = 0.0f, dtPrev = 0.0f;
    float history[kHistory] = {};
    int historyCount = 0, historyAt = 0;

    void noteTick(float dt) {
        dtPrev = dtCur;
        dtCur = dt;
        history[historyAt] = dt;
        historyAt = (historyAt + 1) % kHistory;
        if (historyCount < kHistory)
            ++historyCount;
    }
    float unitStep() const {
        float u = dtCur;
        for (int i = 0; i < historyCount; ++i)
            if (history[i] > 0.0f && history[i] < u)
                u = history[i];
        return u;
    }
};
inline ParticleLagSmooth& particleLagSmooth() {
    static ParticleLagSmooth s;
    return s;
}

inline void emitterLodFade(int32_t emitterRaw, int32_t lodTableRaw);  // particle_system.h

// Moves a node-following emitter and its following particles (attachMode 2 and 3, stepParticle's "follow the
// emitter" arm) by the node motion of the tick beyond one VBlank, estimated from the emitter's last move
// (position - prevPosition over the previous tick), and takes its distance fade (emitterLodFade) at the moved
// distance from `camPos`. Restored on destruction.
class ParticleLagShift {
public:
    ParticleLagShift(std::int32_t emitterRaw, std::int32_t lodTableRaw, const ParticleEffect* fx, const float* camPos) {
        ParticleEmitter* const e = ::kernel::ps2mem::ps2ptr<ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
        if (!ParticleLagSmooth::on() || camPos == nullptr || e == nullptr || fx == nullptr ||
            e->geometryPointerReference != 1 || static_cast<std::uint32_t>(fx->attachMode - 2) >= 2u)
            return;
        const ParticleLagSmooth& s = particleLagSmooth();
        const float unit = s.unitStep();
        if (!(s.dtPrev > 0.0f) || !(unit > 0.0f) || !(s.dtCur > unit * 1.25f))
            return;
        const float k = (s.dtCur - unit) / s.dtPrev;
        float d[3], last2 = 0.0f;
        for (int i = 0; i < 3; ++i) {
            const float m = e->position[i] - e->prevPosition[i];
            last2 += m * m;
            d[i] = m * k;
        }
        // A cut moves the node, not motion to carry forward: the long tick at a cut would throw the cards.
        if (!(std::sqrt(last2) <= ::kernel::CameraInterp::kCutMove))
            return;
        emitter_ = e;
        std::memcpy(savedEmitter_, e->position, sizeof savedEmitter_);
        for (int i = 0; i < 3; ++i)
            e->position[i] += d[i];
        const std::uint32_t n = static_cast<std::uint32_t>(e->particles.count);
        std::uint32_t visited = 0;
        for (ParticleRecord* p = e->particles.head.get(); p != nullptr && visited < n; p = p->next.get(), ++visited) {
            Saved sv{p, {p->pos[0], p->pos[1], p->pos[2]}};
            saved_.push_back(sv);
            for (int i = 0; i < 3; ++i)
                p->pos[i] += d[i];
        }
        savedDistance_ = e->cameraDistance;
        savedFade_ = e->distanceFade;
        savedAlpha_ = e->alphaScale;
        float r2 = 0.0f;
        for (int i = 0; i < 3; ++i)
            r2 += (e->position[i] - camPos[i]) * (e->position[i] - camPos[i]);
        e->cameraDistance = std::sqrt(r2);
        emitterLodFade(emitterRaw, lodTableRaw);
    }
    ~ParticleLagShift() {
        if (emitter_ == nullptr)
            return;
        std::memcpy(emitter_->position, savedEmitter_, sizeof savedEmitter_);
        for (const Saved& sv : saved_)
            std::memcpy(sv.p->pos, sv.pos, sizeof sv.pos);
        emitter_->cameraDistance = savedDistance_;
        emitter_->distanceFade = savedFade_;
        emitter_->alphaScale = savedAlpha_;
    }
    ParticleLagShift(const ParticleLagShift&) = delete;
    ParticleLagShift& operator=(const ParticleLagShift&) = delete;

private:
    struct Saved {
        ParticleRecord* p;
        float pos[3];
    };
    ParticleEmitter* emitter_ = nullptr;
    float savedEmitter_[4] = {};
    float savedDistance_ = 0.0f, savedFade_ = 0.0f, savedAlpha_ = 0.0f;
    std::vector<Saved> saved_;
};

}  // namespace manager
