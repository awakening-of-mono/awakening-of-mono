#pragma once

#include <cstdint>
#include <cstring>  // memcpy (bit-exact epsilon load)
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"   // vu0::load/store/vec4f for GetWindVector
#include "../../link/extern_c_forward_decls.h"  // extern "C" collectWindZones
#include "../effects/wind_emitter_struct.h"

#include "../character/interp_character_motion_quat.h"  // manager::vu0_ports::interpCharacterMotionQuat (:30)

namespace manager {

namespace dyncoll_b31 {
inline void evalWindZoneElementVector(void* out, std::int32_t entry, std::int32_t vsrc, float strength, float lengthSq);
}  // namespace dyncoll_b31

inline float* GetWindVector(float* outLength, std::int32_t windGeoPtr) {
    using namespace vu0;

    std::int32_t count = collectWindZones(windGeoPtr);
    std::uint8_t* const bss = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(cell::manager::bossDeathEffectPos));  // MANAGER .bss (sect 13)
    std::uint8_t* const accumAddr = bss + 0x27B0;

    // ZeroVector: reloc @0x4011030c (image space).
    vec4f defaultVec = load(::ZeroVector);
    store(accumAddr, defaultVec);

    float lerpFactor = 1.0f;       // f21
    float minIntensity = 0.0f;     // f20 — region MINIMUM intensity (see banner)
    std::int32_t prevRegion = -1;  // a3

    if (!(count <= 0)) {
        {
            std::int32_t i = 0;
            const WindZoneHit* elem;
            float f12;                // f12 — element intensity operand of evalWindZoneElementVector
            std::int32_t regionFlag;  // s0 = *(*(zoneObj+4)+0) — region sort key
            std::int32_t zoneObj;     // a1 @0x4011034c/0x401103d8 — wind-zone object handle

            // --- First element ---
            elem = reinterpret_cast<const WindZoneHit*>(bss + 0x29D0);
            {
                std::int32_t slot = elem->slot;
                zoneObj = ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windEmitterPool)[slot];
                std::int32_t kindRec = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<std::uint32_t>(zoneObj))
                        ->windResource.addr);
                regionFlag = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(kindRec));
            }

            if (regionFlag != -1) {
                minIntensity = elem->intensity;
                f12 = minIntensity;
            } else {
                // f20 = MIN(f20, f12): bc1tl @0x4011036c (LIKELY — see banner)
                f12 = elem->intensity;
                if (f12 < minIntensity) {
                    minIntensity = f12;
                }
            }

            {
                float elemParam8 = elem->lengthSq;
                vec4f windVec;
                dyncoll_b31::evalWindZoneElementVector(
                    &windVec, zoneObj, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(elem->direction)),
                    f12, elemParam8);
                vec4f acc = load(accumAddr);
                acc.x += windVec.x * lerpFactor;
                acc.y += windVec.y * lerpFactor;
                acc.z += windVec.z * lerpFactor;
                store(accumAddr, acc);
            }

            i++;
            if (!(i >= count)) {
                prevRegion = regionFlag;

                for (;;) {
                    elem = reinterpret_cast<const WindZoneHit*>(bss + 0x29D0 + i * 32);

                    {
                        // 0x401103cc..0x401103e0 — same 32-bit `lw` chain as above
                        std::int32_t slot = elem->slot;
                        zoneObj = ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::windEmitterPool)[slot];
                        std::int32_t kindRec = static_cast<std::int32_t>(
                            ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<std::uint32_t>(zoneObj))
                                ->windResource.addr);
                        regionFlag = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(kindRec));
                    }

                    if (regionFlag == prevRegion) {
                        // f20 = MIN(f20, f12): bc1tl @0x4011036c (LIKELY — see banner)
                        f12 = elem->intensity;
                        if (f12 < minIntensity) {
                            minIntensity = f12;
                        }
                    } else {
                        lerpFactor -= minIntensity;
                        // 0x401103f0/f4: 0x3a83126e — one ULP BELOW (float)0.001;
                        // loaded bit-exact, not as a literal
                        float eps;
                        {
                            const std::uint32_t epsBits = 0x3a83126eu;
                            std::memcpy(&eps, &epsBits, sizeof(eps));
                        }
                        if (lerpFactor < eps) {
                            break;
                        }
                        minIntensity = elem->intensity;
                        f12 = minIntensity;
                    }

                    {
                        // f13 = rec[8]; a2 = rec+0x10; a1 = zoneObj (single shared
                        // jal @0x4011037c in the binary)
                        float elemParam8 = elem->lengthSq;
                        vec4f windVec;
                        dyncoll_b31::evalWindZoneElementVector(
                            &windVec, zoneObj,
                            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(elem->direction)), f12,
                            elemParam8);
                        vec4f acc = load(accumAddr);
                        acc.x += windVec.x * lerpFactor;
                        acc.y += windVec.y * lerpFactor;
                        acc.z += windVec.z * lerpFactor;
                        store(accumAddr, acc);
                    }

                    if (i + 1 >= count) {
                        break;
                    }
                    prevRegion = regionFlag;
                    i++;
                }
            }
        }
    }
    if (outLength != nullptr) {
        vec4f acc = load(accumAddr);
        float dot3 = acc.x * acc.x + acc.y * acc.y + acc.z * acc.z;
        *outLength = ::vu0::ps2_sqrt(dot3);
    }
    // 0x40110448: addiu v0,s3,0x26E0 — return the global wind accumulator
    // pointer (v0), consumed by GetLayoutClassWindGeometry for every vector
    // read/store.
    return reinterpret_cast<float*>(accumAddr);
}

// Volatile external sink — a volatile store cannot be proven dead, so neither
// _dyncloseForceEmit nor its address-of ODR-uses can be eliminated.
volatile const void* _dynclose_force_emit_sink = nullptr;

// Externally-referenced (the orchestrator calls this from the wired-in TU); keeps
// the address-of ODR-uses below alive, forcing the inline COMDATs to emit.
void _dyncloseForceEmit() {
    static const void* const tbl[] = {
        reinterpret_cast<const void*>(static_cast<float* (*)(float*, std::int32_t)>(&::manager::GetWindVector)),
        reinterpret_cast<const void*>(
            static_cast<void (*)(std::uint8_t*, int*, float*)>(&::manager::vu0_ports::interpCharacterMotionQuat)),
    };
    for (const void* p : tbl) {
        _dynclose_force_emit_sink = p;
    }
}

}  // namespace manager
