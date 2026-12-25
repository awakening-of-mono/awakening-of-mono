#pragma once

#include <cstdint>
#include "particle_effect_struct.h"
#include "roof_wind_backend.h"

namespace manager {

inline void calcParticleEmitterDispPos(uint8_t* a0, uint8_t* a1, uint8_t* a2, uint8_t* a3, uint8_t* t0);
extern void disp_particle_emitter(int64_t state, int64_t lodAddr, int64_t subLod);

// Exact port of particleQsortCompare (RETAIL MANAGER 0x402C8058)
// Name invented: not in the binary
// UPGRADED: mods -- particleQsortCompare is hookable
// It NEVER returns 0: the delay slot of `bc1t` at 0x402C806C sets v0 = 1 unconditionally and the
// fall-through overwrites it with -1, so equal keys compare as greater.
inline int particleQsortCompare(const void* a, const void* b) {
    AOM_MOD_HOOK(particleQsortCompare, a, b);
    ::manager::ParticleEmitterList* const ea = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(
        static_cast<std::uint32_t>(*reinterpret_cast<const uint32_t*>(a)));
    ::manager::ParticleEmitterList* const eb = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(
        static_cast<std::uint32_t>(*reinterpret_cast<const uint32_t*>(b)));
    const float fa = ea->emitter.cameraDepth;  // lwc1 f1,324(a2)
    const float fb = eb->emitter.cameraDepth;
    return (fa < fb) ? 1 : -1;
}

// Exact port of dispParticleEmitterIfReady (PREVIEW MANAGER 0x402BA7D0)
// Name invented: not in the binary
// UPGRADED: roof_wind -- the wind sheets are drawn faded, or not at all, while a roof is over Wander
// UPGRADED: mods -- dispParticleEmitterIfReady is hookable
inline void dispParticleEmitterIfReady(int32_t obj, int32_t fwd_a3, int32_t fwd_t0) {
    AOM_MOD_HOOK(dispParticleEmitterIfReady, obj, fwd_a3, fwd_t0);
    // 4010a7d4-4010a7ec: prologue, s1=obj, s0=obj+16 (state)
    const uint32_t state = static_cast<uint32_t>(obj) + 16u;
    ::manager::ParticleEmitter* const stateObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(state);

    // 4010a7f4-4010a800: v0=*obj, a1=*(v0+0x48), a2=*(a1+0xd4) in the delay slot -- a LOAD
    const SParticleSheetData* const baseObj =
        ::kernel::ps2mem::ps2ptr<ParticleEmitterList>(static_cast<uint32_t>(obj))->effectSheet.get();
    const uint32_t field48 = baseObj->mainLod.addr;
    ::manager::ParticleEffectLod* const field48Obj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(field48);
    const uint32_t paramD4 = field48Obj->effects.addr;

    calcParticleEmitterDispPos(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(state)),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(field48)),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(paramD4)),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fwd_a3)),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(fwd_t0)));

    // 4010a804-4010a80c: v1=*(state+0x164), compare with 1
    const uint32_t checkValue = static_cast<const uint32_t>(stateObj->needDisp);

    if (checkValue == 1u) {
        // 4010a814-4010a830: tail-call disp_particle_emitter(state, *(baseObj+0x48), *(baseObj+0x4c))
        const uint32_t mainLod = baseObj->mainLod.addr;
        const uint32_t subLod = baseObj->subLod.addr;
        const ::manager::roof_wind::Scope roofWind(stateObj, baseObj);
        if (!roofWind.hidden())
            disp_particle_emitter(static_cast<int64_t>(state), static_cast<int64_t>(mainLod),
                                  static_cast<int64_t>(subLod));
        // Tail call - does not return here
    }

    // 4010a838-4010a848: normal return (epilogue)
}

}  // namespace manager
