#pragma once

#include <cstdint>
#include <SDL.h>  // SDL_Log (skip-diagnostics in resolveDrawSlot)
#include "../../manager/geometry/cloth_mesh_backend.h"

extern "C" void playerSubDispHook(int32_t, int32_t, uint32_t);  // gamecore/player/weapon/arrow_pos_info.h
extern "C" void aom_renderProjectileTrail(int32_t ctx, int32_t obj, uint32_t node);  // link/bridges/draw_dispatch.h

namespace manager {

extern "C" void aom_dispLayoutObjModel(int64_t ctx, int64_t obj);             // glue -> DispLayoutObjModel
extern "C" void aom_clipLayoutObjModel(int32_t obj);                          // glue -> ClipLayoutObjModel
extern "C" void aom_calcLightLayoutObj(uint32_t objId, int64_t entry);        // 0x402721F8 CalcLightLayoutObj
extern "C" void aom_dispParticleGeodisp(int32_t ctx, int32_t obj);            // 0x402B8FA8
extern "C" void aom_clipParticleGeodisp(int32_t obj);                         // 0x402B8E30
extern "C" void aom_calcLightParticleGeodisp(uint32_t objId, int64_t entry);  // 0x402B8F00
extern "C" void aom_dispWithSwordBlur(int64_t ctx, int64_t obj);              // 0x401ADD20
extern "C" void aom_dispWithTorchBlur(int64_t ctx, int64_t obj);              // 0x401AE738

// Host glue, not a port (rule 4(b)): a +0xd0..+0xe0 PS2 code word to the host body it names.
inline void* resolveDrawSlot(uint32_t ps2addr) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2addr)) {
    case fn::manager::DispLayoutObjModel:  // 0x40272E88 — per-model mesh DRAW (-> GS->bgfx seam)
        return reinterpret_cast<void*>(&aom_dispLayoutObjModel);
    case fn::manager::ClipLayoutObjModel:  // 0x40271D90 — per-frame clip/update (sets disp+0x20 prio,
        return reinterpret_cast<void*>(&aom_clipLayoutObjModel);  // +0x30 depth)
    case fn::manager::CalcLightLayoutObj:  // 0x402721F8 — per-model light staging (-> ExecGlobalLightMan
        return reinterpret_cast<void*>(&aom_calcLightLayoutObj);  // worker; dir@disp+0x50.. color@+0x80 amb@+0xb0)
    case fn::gamecore::DispWithSwordBlur:                         // 0x401ADD20 -- the weapon's model, then its blur
        return reinterpret_cast<void*>(&aom_dispWithSwordBlur);
    case fn::gamecore::DispWithTorchBlur:  // 0x401AE738 -- the torch's model, then its blur
        return reinterpret_cast<void*>(&aom_dispWithTorchBlur);
    case fn::gamecore::playerSubDispHook:  // 0x40171C08 -- +0xd4 pre-draw hook, body is `jr ra`
        return reinterpret_cast<void*>(&::playerSubDispHook);
    case fn::gamecore::renderProjectileTrail:  // the arrow's +0xd4 pre-draw hook
        return reinterpret_cast<void*>(&aom_renderProjectileTrail);
    case fn::manager::disp_particle_geodisp:
        return reinterpret_cast<void*>(&aom_dispParticleGeodisp);
    case fn::manager::clip_particle_geodisp:
        return reinterpret_cast<void*>(&aom_clipParticleGeodisp);
    case fn::manager::calc_light_particle_geodisp:
        return reinterpret_cast<void*>(&aom_calcLightParticleGeodisp);
    default:
        break;
    }
    // On x64 a host CODE pointer can never fit a 32-bit slot, so a non-zero word here is a PS2
    // word, and calling it is an EXECUTE fault: it goes to name_registry::missingFunction.
    if (ps2addr != 0)
        ::kernel::name_registry::missingFunction("draw slot", ps2addr);
    return nullptr;
}

}  // namespace manager
