#pragma once
// The wind under a roof (PC upgrade, setting roof_wind; no PS2 equivalent). The last colossus's area script starts the
// wind sheets WIND_CLOUD and WIND_PARTICLE on SANCTUARY_ENV2, which rides on Wander, and nothing tests what is over
// him, so the wind blows inside the tunnel under the south platform and under the overhangs. With the setting on, two
// vertical rays into the world collision each tick, up from Wander and down onto him, decide whether a roof is within
// kRoofReach over him (the collision is one-sided: an overhang may have only its upper face); the two sheets' emitters
// fade out over kFadeSeconds of game time while one is, and back in after. Characters (a colossus he is under) do not
// count. Only their drawn alpha changes: the emitters run, and the area script switches the wind, as on the PS2.
#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/settings_backend.h"
#include "../collision/collision_point_struct.h"
#include "../geometry/layout_class_struct.h"
#include "particle_effect_struct.h"

namespace manager {
struct CharacterClass;
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
inline int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                           int32_t (*filterCb)(void*, void*),
                                           int32_t (*preCb)(void*, void*, void*, void*, float),
                                           int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                           void* userArg);
}  // namespace manager

namespace manager::roof_wind {

inline constexpr float kRoofFrom = 1.0f;   // above Wander's place, clear of the ground he stands on
inline constexpr float kRoofReach = 8.0f;  // the highest roof that still counts, above Wander's place
inline constexpr float kFadeSeconds = 0.5f;

struct State {
    float fade = 1.0f;  // the wind sheets' drawn alpha, 0 under a roof
    bool roof = false;
    float upY = 0.0f, downY = 0.0f;  // the hits of the two rays, 0 for none
};
inline State& state() {
    static State s;
    return s;
}

// A WIND_CLOUD or WIND_PARTICLE emitter that follows SANCTUARY_ENV2 (its geometry object or one of that object's
// parents); the two sheets are in other areas' packs too.
inline bool isRoofWind(const ParticleEmitter* e, const SParticleSheetData* sheet) {
    if (sheet == nullptr || sheet->name.addr == 0)
        return false;
    const char* const n = sheet->name.get();
    if (std::strcmp(n, "WIND_CLOUD") != 0 && std::strcmp(n, "WIND_PARTICLE") != 0)
        return false;
    std::int32_t obj = e->geometryPointer.object;
    for (int up = 0; up < 4 && obj != 0; ++up) {
        LayoutClass* const lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
        if (lc == nullptr)
            return false;
        if (lc->name.addr != 0 && std::strcmp(lc->name.get(), "SANCTUARY_ENV2") == 0)
            return true;
        obj = lc->hasGeometryPointer ? lc->geometryPointer.object : 0;
    }
    return false;
}

inline std::int32_t notCharacter(void* obj, void*) {
    return GetCharacterClass(static_cast<std::uint8_t*>(obj)) == nullptr ? 1 : 0;
}

inline bool ray(std::int32_t group, const float* p, float fromY, float toY, float& hitY) {
    alignas(16) float from[4] = {p[0], p[1] + fromY, p[2], 1.0f};
    alignas(16) float to[4] = {p[0], p[1] + toY, p[2], 1.0f};
    alignas(16) CollisionPoint hit{};
    const bool h = ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(&hit), from, to, group, &notCharacter,
                                               nullptr, nullptr, nullptr, nullptr) != 0;
    hitY = h ? hit.hitPoint[1] : 0.0f;
    return h;
}

// Once a tick, from doit_particle_manager: worldGroup is the world collision group, dt the tick's game time.
inline void tick(std::int32_t worldGroup, std::int32_t playerObj, float dt) {
    State& s = state();
    if (!::kernel::platform::roofWindOn()) {
        s.fade = 1.0f;
        s.roof = false;
        return;
    }
    s.roof = false;
    LayoutClass* const lc =
        playerObj != 0 ? GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(playerObj)))
                       : nullptr;
    if (lc != nullptr && lc->posPtr.addr != 0 && worldGroup != 0) {
        const float* const p = lc->posPtr.get();
        const bool up = ray(worldGroup, p, kRoofFrom, kRoofReach, s.upY);
        const bool down = ray(worldGroup, p, kRoofReach, kRoofFrom, s.downY);
        s.roof = up || down;
    }
    const float step = dt > 0.0f ? dt / kFadeSeconds : 0.0f;
    s.fade = s.roof ? (s.fade > step ? s.fade - step : 0.0f) : (s.fade + step < 1.0f ? s.fade + step : 1.0f);
}

// While a wind sheet's emitter is drawn, its alpha is scaled by the fade, then put back bit for bit.
class Scope {
public:
    Scope(ParticleEmitter* e, const SParticleSheetData* sheet) {
        const float f = state().fade;
        if (f >= 1.0f || e == nullptr || !isRoofWind(e, sheet))
            return;
        emitter_ = e;
        base_ = e->alphaBase;
        scale_ = e->alphaScale;
        e->alphaBase = base_ * f;
        e->alphaScale = scale_ * f;
        hidden_ = !(f > 0.0f);
    }
    ~Scope() {
        if (emitter_ == nullptr)
            return;
        emitter_->alphaBase = base_;
        emitter_->alphaScale = scale_;
    }
    bool hidden() const { return hidden_; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    ParticleEmitter* emitter_ = nullptr;
    float base_ = 0.0f, scale_ = 0.0f;
    bool hidden_ = false;
};

}  // namespace manager::roof_wind
