#pragma once
#include "../manager_cells_scalar.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include "../geometry/layout_class_struct.h"

// iosInverseMatrix (KERNEL 0x4000CA08) — global-ns rigid-inverse body in link_bridges.h
// (same spelling render/layout_sort_packet.h declares). The type-1 worker inverts in place
// (binary delay slot @0x402bf77c sets a1 = a0).
void iosInverseMatrix(uint8_t* dst, const uint8_t* src);

namespace manager {

// 0x402C04E8 / 0x402C0538 / 0x402C0588 (three byte-identical binary copies): game_util/interp_cntrl.h,
// which is included inside namespace manager.
inline void cleanupCallbackData(int32_t objPtr);

int32_t GetScriptAnimationWindParam(::manager::ScriptAnimationWindParam* outParams,
                                    const ::manager::ScriptAnimationWindGeometryPointer* subObjData);
int32_t ScriptAnimationObjOfJudgeVolumeObject(int32_t* volumeOut,
                                              int32_t obj);  // 0x40289020

// The three per-type wind-emitter UPDATE WORKERS are symtab-absent locals (each reached
// only through a 6-insn thunk below that zeroes a1 and tail-jumps with a0=work,
// f12=dt pass-through).
// UNRECOVERABLE: cross-pool arg order (a0,a1 vs f12) is undecidable on PS2 EABI;
// (int32, int32, float) chosen — the thunks below are the only call sites and agree.

// Exact port of windUpdateVolume (PREVIEW MANAGER 0x402C0B20)
// Name invented: not in the binary
// UPGRADED: mods -- windUpdateVolume is hookable
inline void windUpdateVolume(int32_t work, int32_t forceCenter, float dt) {
    AOM_MOD_HOOK(windUpdateVolume, work, forceCenter, dt);
    ::manager::WindEmitterJudgeVolume* const e =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterJudgeVolume>(static_cast<uint32_t>(work));
    ::manager::WindEmitter& w = e->header;
    if (w.active == 1) {  // bne @0x402c0b48
        const uintptr_t desc0 = static_cast<uintptr_t>(w.windResource.addr);
        const float dur = reinterpret_cast<const ::manager::SWindEffectData*>(desc0)->duration;
        if (0.0f < dur) {  // bc1fl @0x402c0b60
            const float elapsed = ::vu0::ps2_fadd(w.elapsed, dt);
            w.elapsed = elapsed;  // bc1f delay slot: always
            if (dur < elapsed)    // bc1f @0x402c0b74
                w.active = 0;
        }
    }
    if (w.active != 1)
        return;  // s3 reload + bnel @0x402c0b88
    const int32_t volObj = e->volumeObj;
    if (volObj == 0)
        return;  // beql @0x402c0b94
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(volObj)))));  // jal @0x402c0b9c
    alignas(16) int32_t volBuf[24] = {};                                          // sp+0x00..0x5F frame area
    const int32_t hasVol = ScriptAnimationObjOfJudgeVolumeObject(volBuf, volObj);
    if (hasVol == 1) {                                                          // bne @0x402c0bb4
        w.windParam.strength = *reinterpret_cast<const float*>(&volBuf[0x17]);  // lwc1 f0,92(sp) delay slot
    }
    w.windParam.innerRadius = 0.0f;  // swc1 @0x402c0bc4
    w.windParam.outerRadius = 0.0f;  // swc1 @0x402c0bc8
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutClass* const lcA = lc;
    std::memcpy(w.windParam.position, ps2ptr<uint8_t>(lcA->posPtr.addr),
                16);  // lq/sq @0x402c0bd0
    std::memcpy(w.windParam.quaternion, ps2ptr<uint8_t>(lcA->quatPtr.addr),
                16);                                 // lq/sq @0x402c0bdc
    std::memcpy(w.windParam.scale, lcA->scale, 16);  // lq v1,144(s2)
    const uintptr_t desc = static_cast<uintptr_t>(w.windResource.addr);
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->centerFollowsEmitter == 1 ||
        forceCenter == 1) {  // beql/bnel @0x402c0bf4/fc
        // sq a0,176(s0): the SAME pos quad register — equal to the fresh *(work+0x70).
        std::memcpy(w.center, w.windParam.position, 16);
    }
    ::vu0::store(w.direction, ::vu0::quat_axis_z(::vu0::load(w.windParam.quaternion)));  // 0x402c0c10..48
    const float speed =
        ::vu0::ps2_fmul(w.windParam.strength, reinterpret_cast<const ::manager::SWindEffectData*>(desc)->speedScale);
    w.speed = speed;                                                                     // swc1 @0x402c0c5c
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->velocityMode == 0) {  // bnel @0x402c0c64
        ::vu0::store(w.velocity, ::vu0::vmulbc_xyz_x(::vu0::load(w.direction), ::vu0::qmtc2(speed)));
    }
}

// Exact port of windUpdateBox (PREVIEW MANAGER 0x402BF5A0)
// Name invented: not in the binary
// UPGRADED: mods -- windUpdateBox is hookable
inline void windUpdateBox(int32_t work, int32_t forceCenter, float dt) {
    AOM_MOD_HOOK(windUpdateBox, work, forceCenter, dt);
    ::manager::WindEmitterBox* const e =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterBox>(static_cast<uint32_t>(work));
    ::manager::WindEmitter& w = e->header;
    int32_t state = w.active;
    if (state == 1) {  // bne @0x402bf5c4
        const uintptr_t desc0 = static_cast<uintptr_t>(w.windResource.addr);
        const float dur = reinterpret_cast<const ::manager::SWindEffectData*>(desc0)->duration;
        if (0.0f < dur) {  // bc1f @0x402bf5dc
            const float elapsed = ::vu0::ps2_fadd(w.elapsed, dt);
            w.elapsed = elapsed;  // bc1f delay slot: always
            if (dur < elapsed) {  // bc1f @0x402bf5f0
                w.active = 0;
                state = 0;
            }
        }
    }
    if (state != 1)
        return;                             // bne @0x402bf604
    if (w.geometryPointerReference == 1) {  // bne @0x402bf610
        GetScriptAnimationWindParam(&w.windParam, &w.windGeometryPointer);
    }
    const uintptr_t desc = static_cast<uintptr_t>(w.windResource.addr);
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->centerFollowsEmitter == 1 ||
        forceCenter == 1) {  // beql/bne @0x402bf638/40
        std::memcpy(w.center, w.windParam.position, 16);
    }
    ::vu0::store(w.direction, ::vu0::quat_axis_z(::vu0::load(w.windParam.quaternion)));  // 0x402bf658..90
    const float speed =
        ::vu0::ps2_fmul(w.windParam.strength, reinterpret_cast<const ::manager::SWindEffectData*>(desc)->speedScale);
    w.speed = speed;                                                                     // swc1 @0x402bf6a4
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->velocityMode == 0) {  // bne @0x402bf6ac
        ::vu0::store(w.velocity, ::vu0::vmulbc_xyz_x(::vu0::load(w.direction), ::vu0::qmtc2(speed)));
    }
    if (w.geometryPointerReference != 1)
        return;  // bne @0x402bf6d0
    const int32_t obj = ::manager::GetGeometryPointerObject(&w.windGeometryPointer.geometryPointer);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    {
        ::vu0::vec4f r0, r1, r2;
        ::vu0::quat_matrix_rows(::vu0::load(w.windParam.quaternion), r0, r1, r2);
        uint8_t* const m = reinterpret_cast<uint8_t*>(e->invMatrix);
        ::vu0::store(m, r0);
        ::vu0::store(m + 0x10, r1);
        ::vu0::store(m + 0x20, r2);
        ::vu0::store(m + 0x30, ::vu0::vmove_w(::vu0::load(w.center), ::vu0::VF00));  // vmove.w vf4,vf0
        ::iosInverseMatrix(m, m);  // jal @0x402bf778, a1 = a0 in the delay slot
    }
    {
        const ::vu0::vec4f e0 = ::vu0::vmulbc_xyz_x(::vu0::load(lc->scale), ::vu0::qmtc2(w.windParam.innerRadius));
        ::vu0::store(e->innerRadii, e0);
        const ::vu0::vec4f e1 = ::vu0::vmulbc_xyz_x(e0, ::vu0::qmtc2(w.windParam.outerRadius));
        ::vu0::store(e->outerRadii, e1);
        ::vu0::vec4f sq = ::vu0::vmul(e1, e1);  // vmul.xyz; w is not read
        sq.x = ::vu0::vaddbc_y(sq, sq).x;
        sq.x = ::vu0::vaddbc_z(sq, sq).x;
        e->outerRadiiLengthSq = sq.x;  // swc1 @0x402bf7d0
    }
}

// Exact port of windUpdateDir (PREVIEW MANAGER 0x402C09C8)
// Name invented: not in the binary
// UPGRADED: mods -- windUpdateDir is hookable
inline void windUpdateDir(int32_t work, int32_t forceCenter, float dt) {
    AOM_MOD_HOOK(windUpdateDir, work, forceCenter, dt);
    ::manager::WindEmitterSphere* const e =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitterSphere>(static_cast<uint32_t>(work));
    ::manager::WindEmitter& w = e->header;
    int32_t state = w.active;
    if (state == 1) {  // bne @0x402c09ec
        const uintptr_t desc0 = static_cast<uintptr_t>(w.windResource.addr);
        const float dur = reinterpret_cast<const ::manager::SWindEffectData*>(desc0)->duration;
        if (0.0f < dur) {  // bc1f @0x402c0a04
            const float elapsed = ::vu0::ps2_fadd(w.elapsed, dt);
            w.elapsed = elapsed;  // bc1f delay slot: always
            if (dur < elapsed) {  // bc1f @0x402c0a18
                w.active = 0;
                state = 0;
            }
        }
    }
    if (state != 1)
        return;                             // bnel @0x402c0a2c
    if (w.geometryPointerReference == 1) {  // bne @0x402c0a38
        GetScriptAnimationWindParam(&w.windParam, &w.windGeometryPointer);
    }
    const uintptr_t desc = static_cast<uintptr_t>(w.windResource.addr);
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->centerFollowsEmitter == 1 ||
        forceCenter == 1) {  // beql/bne @0x402c0a54/5c
        std::memcpy(w.center, w.windParam.position, 16);
    }
    ::vu0::store(w.direction, ::vu0::quat_axis_z(::vu0::load(w.windParam.quaternion)));  // 0x402c0a74..ac
    const float speed =
        ::vu0::ps2_fmul(w.windParam.strength, reinterpret_cast<const ::manager::SWindEffectData*>(desc)->speedScale);
    w.speed = speed;                                                                     // swc1 @0x402c0ac0
    if (reinterpret_cast<const ::manager::SWindEffectData*>(desc)->velocityMode == 0) {  // bnel @0x402c0ac8
        ::vu0::store(w.velocity, ::vu0::vmulbc_xyz_x(::vu0::load(w.direction), ::vu0::qmtc2(speed)));
    }
    const float r0 = w.windParam.innerRadius;
    e->innerRadiusSq = ::vu0::ps2_fmul(r0, r0);  // swc1 @0x402c0af0
    const float r1 = w.windParam.outerRadius;
    e->outerRadiusSq = ::vu0::ps2_fmul(r1, r1);  // swc1 @0x402c0afc
}

// Exact port of getWindEmitterX (PREVIEW MANAGER 0x402C05D8)
// Name invented: not in the binary
// UPGRADED: mods -- getWindEmitterX is hookable
//   Symtab-absent thunk: a1=0; tail j 0x402C09C8 (R_MIPS_26 @0x402c05e8).
inline void getWindEmitterX(int32_t work, float dt) {
    AOM_MOD_HOOK(getWindEmitterX, work, dt);
    windUpdateDir(work, 0, dt);
}

// Exact port of getWindEmitterY (PREVIEW MANAGER 0x402C05F0)
// Name invented: not in the binary
// UPGRADED: mods -- getWindEmitterY is hookable
//   Symtab-absent thunk: a1=0; tail j 0x402BF5A0 (R_MIPS_26 @0x402c0600).
inline void getWindEmitterY(int32_t work, float dt) {
    AOM_MOD_HOOK(getWindEmitterY, work, dt);
    windUpdateBox(work, 0, dt);
}

// Exact port of getWindEmitterZ (PREVIEW MANAGER 0x402C0608)
// Name invented: not in the binary
// UPGRADED: mods -- getWindEmitterZ is hookable
//   Symtab-absent thunk: a1=0; tail j 0x402C0B20 (R_MIPS_26 @0x402c0618).
inline void getWindEmitterZ(int32_t work, float dt) {
    AOM_MOD_HOOK(getWindEmitterZ, work, dt);
    windUpdateVolume(work, 0, dt);
}

// Exact port of doit_wind_manager (PREVIEW MANAGER 0x402BFB18)
// UPGRADED: mods -- doit_wind_manager is hookable
inline void doit_wind_manager(float deltaTime) {
    AOM_MOD_HOOK(doit_wind_manager, deltaTime);
    int32_t* pool = reinterpret_cast<int32_t*>(&windEmitterPool());

    // AOM_DIAG_WIND_POOL: probe pool occupancy at ticks 1 and 600
    if (AOM_DBG_ON(DiagWindPool)) {
        static int tick = 0;
        tick++;
        if (tick == 1 || tick == 600) {
            int occupied = 0;
            for (int i = 0; i < 80; i++) {
                if (pool[i] != 0)
                    occupied++;
            }
            AOM_DBG_ERR("[WIND_POOL] tick=%d occupied=%d/80\n", tick, occupied);
            std::fflush(stderr);
        }
    }

    for (int32_t i = 0; i < 80; i++, pool++) {  // slti/bne @0x4010fbf8
        int32_t work = *pool;                   // lw a0,0(s1)
        if (work == 0)
            continue;  // beql @0x4010fb4c
        int32_t type = ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<uint32_t>(work))->type;
        if (type == 0)
            getWindEmitterX(work, deltaTime);  // jal @0x4010fb60
        else if (type == 1)
            getWindEmitterY(work, deltaTime);  // jal @0x4010fb78
        else
            getWindEmitterZ(work, deltaTime);  // jal @0x4010fb88
        work = *pool;                          // slot refetch @0x4010fb6c/84/90
        // Binary order: lw *(work+0xA0) THEN beql work==0 — with work==0 the flag read
        // hits zeroed PS2 low RAM (reads 0), so null-first is observationally identical
        // and host-safe.
        if (work == 0)
            continue;  // beql @0x4010fba0
        const ::manager::WindEmitter* const w =
            ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<uint32_t>(work));
        if (w->active != 0)
            continue;    // bne @0x4010fb98
        type = w->type;  // lw @0x4010fba8
        // Three byte-identical free bodies -> ONE canonical port (see wind_emitter.h):
        if (type == 0)
            cleanupCallbackData(work);  // jal 0x402C04E8 @0x4010fbb4
        else if (type == 1)
            cleanupCallbackData(work);  // jal 0x402C0538 @0x4010fbd0
        else
            cleanupCallbackData(work);                                                    // jal 0x402C0588 @0x4010fbe0
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*pool)));  // jal @0x4010fbe8
        *pool = 0;                                                                        // sw zero @0x4010fbf0
    }
}

}  // namespace manager

#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
