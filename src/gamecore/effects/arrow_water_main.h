#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"
#include "../script/geometry_work_block.h"
#include "../script/guard_ai_tasks.h"
#include "../script/r1_alert.h"
#include "../path/user_path_work_ex.h"
#include "../horse/calculate_steering_rotation.h"
#include "../locomotion/calc_prog_rot_ratio.h"
#include "../nico/nico_common.h"
#include "../path/path_work_accessors.h"
#include "../nico/nico_script_funcs.h"
#include "discharge.h"
#include "special_effect_manager.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "arrow_water_work_struct.h"

#ifndef fallen_effects_manager_imports_DECLARED
#define fallen_effects_manager_imports_DECLARED
#endif

namespace gamecore {

// Exact port of arrowWaterUpdateSlot (RETAIL GAMECORE 0x40153448)
// Name invented: not in the binary
// UPGRADED: mods -- arrowWaterUpdateSlot is hookable
inline void arrowWaterUpdateSlot(SpecialEffectParticle* particleObj, int32_t index) {
    AOM_MOD_HOOK(arrowWaterUpdateSlot, particleObj, index);
    using namespace vu0;

    // 40153450/5c: sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x7250.
    uint8_t* const table =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));
    ArrowWaterSlot* const slot = reinterpret_cast<ArrowWaterSlot*>(table + index * 20);  // 4015346c/84/9c

    alignas(16) float rotAxis[4];
    alignas(16) float axisRotQuat[4];
    alignas(16) float rotOffset[4];
    alignas(16) float offsetXZ[4];

    // 40153490 (delay slot of the jal): a0 = slot[+0x08], the object handle.
    const int32_t handle = slot->handle;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));  // 4015348c

    if (layout == 0) {  // 40153498
        // ---- release path (40153698..401536D0) -------------------------------
        // Linear scan of all 25 slots for the first holding this handle; a2 is the
        // counter tested `slti v0,a2,25`, v1 the byte offset that names the slot.
        for (int32_t i = 0; i < 25; ++i) {  // 401536b0..cc
            ArrowWaterSlot* const e = reinterpret_cast<ArrowWaterSlot*>(table + i * 20);
            if (e->handle != handle) {  // 401536b4
                continue;
            }
            e->enabled = 0;   // 40153680
            e->handle = 0;    // 40153684
            e->timer = 0.0f;  // 40153688
            e->onWater = 1;   // 40153690 (delay,
                              //   always)
            break;            // 4015368c
        }
        return;
    }

    if (slot->onWater == 0) {  // 401534a0/a4
        return;
    }

    // 401534b4: f20 = 0.0f (the comparison zero below).
    std::memset(rotAxis, 0, 16);                       // 401534ac/b0/b4/b8
    rotAxis[1] = 1.0f;                                 // 401534c0/c4/d0 (delay,
                                                       //   always -> axis = +Y)
    ::manager::UpdateLayoutClassPastGeometry(layout);  // 401534c8/cc

    // 401534d8/dc: bc1f, so 401534e0 (`lwc1 f1,4(sp)`) runs on BOTH paths and only the
    // negate at 401534e4 is conditional.
    float axisY = rotAxis[1];
    if (particleObj->headingSin < 0.0f) {  // 401534d4/d8
        axisY = -axisY;                    // 401534e4
    }
    // 401534f8 is the jal's delay slot: it lands BEFORE the callee reads the axis.
    rotAxis[1] = axisY;
    ::kernel::SetQuaternionByCosineAxisRotateVWithNoRegularize(axisRotQuat,               // 401534ec a0 = out quat
                                                               rotAxis,                   // 401534f0 a1 = axis
                                                               particleObj->headingCos);  // 401534e8 f12 = cos

    // 401534fc/500/508: sq the new quaternion into *(layout+0x13C).
    uint8_t* quat = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr))));
    std::memcpy(quat, axisRotQuat, 16);

    // ---- build (x, 0, z, 0) at sp+32 from the owner's edit-work floats ---------
    // 40153524's `ld` reads sp+48 BEFORE 40153530 writes sp+56, so the two halves are
    // moved in this order and never overlap.
    SpecialEffectSysWork* const owner = particleObj->owner.get();  // 4015350c
    {
        const SpecialEffectEditData* const src = owner->editData.get();  // 40153510
        offsetXZ[1] = 0.0f;                                              // 40153518
        offsetXZ[0] = src->offsetX;                                      // 40153514/1c
    }
    std::memcpy(rotOffset, offsetXZ, 8);  // 40153524/34
    {
        const SpecialEffectEditData* const src = owner->editData.get();  // 40153520
        offsetXZ[3] = 0.0f;                                              // 4015352c
        offsetXZ[2] = src->offsetZ;                                      // 40153528/30
    }
    std::memcpy(&rotOffset[2], &offsetXZ[2], 8);  // 40153538/3c

    // ---- rotate that offset by the quaternion (40153540..401535B8) -------------
    {
        quat = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr))));  // 40153540
        const vec4f vf0c = VF00;      // VF00 = (0,0,0,1)
        vec4f vf8 = load(rotOffset);  // 40153544
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 40153548
        vec4f vf11 = load(quat);                                             // 4015354c
        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 40153550
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 40153554
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 40153558
        vec4f acc = vopmula(vf11, vf12);                 // 4015355c
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // 40153560
        // STALE ACC deliberately reused -- no vopmula between the two vmadds.
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // 64
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // 68
        acc = vopmula(vf11, vf10);  // 4015356c
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 70
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // 74
        acc = vopmula(vf13, vf12);  // 40153578
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // 7c
        acc = vopmula(vf15, vf12);  // 40153580
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 40153584
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // 40153588
        vf17 = vmove_yz(vf17, vf14);       // 4015358c
        vf14 = vmove_y(vf14, vf16);        // 40153590
        vf16 = vmove_y(vf16, vf15);        // 40153594
        vf15 = vmove_y(vf15, vf17);        // 40153598
        vf14 = vmove_z(vf14, vf15);        // 4015359c
        vf15 = vmove_z(vf15, vf16);        // 401535a0
        vf16 = vmove_z(vf16, vf17);        // 401535a4
        acc = vmulabc_x(vf14, vf8);        // 401535a8
        acc = vmaddabc_y(acc, vf15, vf8);  // 401535ac
        acc = vmaddabc_z(acc, vf16, vf8);  // 401535b0
        vf10 = vmaddbc_w(acc, vf0c, vf8);  // 401535b4
        store(rotOffset, vf10);            // 401535b8
    }

    // 401535BC..D4: *(layout+0x134) = particle[+0x20] - rotated offset.
    {
        uint8_t* const pos = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->posPtr.addr))));  // c0
        vec4f vf5 = load(particleObj->pos);                                                             // 401535bc/c8
        vec4f vf6 = load(rotOffset);                                                                    // 401535c4/cc
        vf5 = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w};  // 401535d0 vsub.xyz
        store(pos, vf5);                                             // 401535d4
    }

    // ---- quaternion -> 3x3 basis, written as rows 0..2 of *(layout+0x158) ------
    // Same block again (401535E4..40153640) but with NO mat*vec tail: vf14/15/16 are
    // stored directly and row 3 is the position with w forced to 1.
    {
        ::kernel::Mat4* const mat = layout->nodeMatrices2.get();  // d8
        quat = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr))));  // dc
        uint8_t* const pos = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->posPtr.addr))));  // e0
        const vec4f vf0c = VF00;
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 401535e4
        vec4f vf11 = load(quat);                                             // 401535e8
        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 401535ec
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 401535f0
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 401535f4
        vec4f acc = vopmula(vf11, vf12);                 // 401535f8
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // 401535fc
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // 600
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // 604
        acc = vopmula(vf11, vf10);  // 40153608
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 60c
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // 610
        acc = vopmula(vf13, vf12);  // 40153614
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // 618
        acc = vopmula(vf15, vf12);  // 4015361c
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 40153620
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // 40153624
        vf17 = vmove_yz(vf17, vf14);  // 40153628
        vf14 = vmove_y(vf14, vf16);   // 4015362c
        vf16 = vmove_y(vf16, vf15);   // 40153630
        vf15 = vmove_y(vf15, vf17);   // 40153634
        vf14 = vmove_z(vf14, vf15);   // 40153638
        vf15 = vmove_z(vf15, vf16);   // 4015363c
        vf16 = vmove_z(vf16, vf17);   // 40153640
        store(mat->m[0], vf14);       // 40153644
        store(mat->m[1], vf15);       // 40153648
        store(mat->m[2], vf16);       // 4015364c
        vec4f vf4 = load(pos);        // 40153650
        vf4 = vmove_w(vf4, vf0c);     // 40153654 -> w = 1.0f
        store(mat->m[3], vf4);        // 40153658
    }

    ::manager::UpdateLayoutClassGeometry(layout);  // 4015365c/60
}

// Exact port of spawnFallenEffectParticles (RETAIL GAMECORE 0x401518D0)
// Name invented: not in the binary
// UPGRADED: mods -- spawnFallenEffectParticles is hookable
//   UNRECOVERABLE: the relative ORDER of the pointer and float parameters of iosGetSinCosf.
//   PS2 EABI draws GPR and FP arguments from independent pools.  CHOICE: pointer first
//   (`iosGetSinCosf(float* out, float rad)`), which is the canonical body's shape
//   (kernel/math/ios_math.h:452) and what this file's own two other call sites (:509, :555)
//   already use.
inline void spawnFallenEffectParticles(uint8_t* particle) {
    AOM_MOD_HOOK(spawnFallenEffectParticles, particle);
    SpecialEffectParticle* const particleObj = reinterpret_cast<SpecialEffectParticle*>(particle);

    std::int32_t spawned = 0;                                        // 401518e0
    SpecialEffectSysWork* ownerSys = particleObj->owner.get();       // 40151908
    const SpecialEffectEditData* params = ownerSys->editData.get();  // 4015190c

    // 40151914/18: the pass limit is a FLOAT compared against the int counter widened by
    // `mtc1`/`cvt.s.w`, so the comparison is done in float here too.
    if (static_cast<float>(spawned) < params->spawnCount) {
        std::int32_t* const freeHead = &ownerSys->freeNode;  // 4015191c (delay)
        const float zero = static_cast<float>(spawned);      // f21, 40151920
        alignas(16) float jitter[4];                         // s5 = sp+0x10

        SpecialEffectNode* node = reinterpret_cast<SpecialEffectNode*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(*freeHead)));  // 40151928
        for (;;) {
            if (node == nullptr) {  // 40151930
                break;
            }
            const float* const anchorPos = particleObj->pos;                                     // 4015193c (delay)
            const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();  // 40151938
            ownerSys = particleObj->owner.get();                                                 // 40151940
            // 40151944/50 lq/sq: the camera quad is copied to sp+0x00 and read straight back.
            const float* const camPos = camCtx->position;
            params = ownerSys->editData.get();         // 40151948
            const float radius = params->spawnRadius;  // 4015194c
            const float radiusSq = radius * radius;    // 40151954

            const float dx = camPos[0] - anchorPos[0];  // 40151960 (.xyzw)
            const float dy = camPos[1] - anchorPos[1];
            const float dz = camPos[2] - anchorPos[2];
            const float distSq = dx * dx + dy * dy + dz * dz;  // 40151964-70

            const float one = 1.0f;  // f20, 4015197c/80

            if (distSq < radiusSq) {  // 40151978/88
                // 40151990-9c: f12 = *(s1+4), f13 = 0.0f, f14 = 1.0f, f15 = *(a0+0xFC),
                // f16 = *(a0+0x100).
                float lifetime = ::gamecore::AI_GetInterRatio(particleObj->randomFactor, zero, one, ownerSys->sizeMin,
                                                              ownerSys->sizeMax);  // 40151998
                lifetime = lifetime + zero;                                        // 401519a8

                // 401519a0/ac: pop this particle off the emitter's free list.
                *freeHead = node->next;
                node->active = 1;                                                                        // 401519b0
                node->next = 0;                                                                          // 401519b4
                node->particle = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(particle));  // 401519b8

                SpecialEffectSysWork* const obj2 = particleObj->owner.get();        // 401519bc
                const SpecialEffectEditData* const params2 = obj2->editData.get();  // 401519c0
                node->scale = lifetime;                                             // 401519c8
                node->scaleSpeed = params2->nodeStartScaleSpeed;                    // 401519c4/d0 (delay)

                float* const dst = node->pos;
                if (spawned == 0) {  // 401519cc
                    // 401519d4/dc: one 128-bit copy of the anchor quad, all four lanes.
                    dst[0] = anchorPos[0];
                    dst[1] = anchorPos[1];
                    dst[2] = anchorPos[2];
                    dst[3] = anchorPos[3];
                } else {
                    const float r1 = ::kernel::iosGetRandom();                      // 401519e0
                    SpecialEffectSysWork* const objA = particleObj->owner.get();    // 401519e8
                    const SpecialEffectEditData* const pr1 = objA->editData.get();  // 401519f0
                    jitter[1] = zero;                                               // 401519fc
                    jitter[0] = ((r1 + r1) - one) * pr1->jitter;                    // 401519ec/f8/a00/a08
                    const float r2 = ::kernel::iosGetRandom();                      // 40151a04
                    SpecialEffectSysWork* const objB = particleObj->owner.get();    // 40151a10
                    const SpecialEffectEditData* const pr2 = objB->editData.get();  // 40151a14
                    jitter[3] = zero;                                               // 40151a20
                    jitter[2] = ((r2 + r2) - one) * pr2->jitter;                    // 40151a0c/18/24/28
                    dst[0] = anchorPos[0] + jitter[0];
                    dst[1] = anchorPos[1] + jitter[1];
                    dst[2] = anchorPos[2] + jitter[2];
                    dst[3] = anchorPos[3];
                }

                const float r3 = ::kernel::iosGetRandom();  // 40151a3c
                // 40151a44/48 build 0x40C90FDA; `6.283185f` round-trips to exactly that word.
                ::kernel::iosGetSinCosf(node->sinCos,
                                        r3 * 6.283185f);  // 40151a50/54/58
                ownerSys = particleObj->owner.get();      // 40151a5c
            }

            spawned += 1;                       // 40151a60
            params = ownerSys->editData.get();  // 40151a64
            if (!(static_cast<float>(spawned) < params->spawnCount)) {
                break;  // 40151a70/74/78
            }
            node = reinterpret_cast<SpecialEffectNode*>(
                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(*freeHead)));  // 40151a7c (delay)
        }
    }

    if (spawned > 0) {                                           // 40151a80 blez
        const std::int32_t burst = particleObj->burstCount + 1;  // 40151a88/8c
        particleObj->burstCount = burst;                         // 40151a90
        const float burstF = static_cast<float>(burst);          // 40151a94/98
        params = ownerSys->editData.get();                       // 40151a9c
        if (params->burstLimit <= burstF) {                      // 40151aa0/a4/a8
            particleObj->distanceTravelled = 0.0f;               // 40151aac (delay)
            particleObj->burstCount = 0;                         // 40151acc (delay)
        } else if (particleObj->speed < params->spawnSpeed) {    // 40151ab0/b4/b8/bc
            particleObj->distanceTravelled = 0.0f;               // 40151ac4
            particleObj->burstCount = 0;                         // 40151acc (delay)
        } else {
            particleObj->distanceTravelled =
                particleObj->distanceTravelled * params->burstTravelScale;  // 40151ac0/d0/d4/d8
        }
    }
}

// Exact port of arrowWaterSpawnSlot (RETAIL GAMECORE 0x40153700)
// Name invented: not in the binary
// UPGRADED: mods -- arrowWaterSpawnSlot is hookable
inline void arrowWaterSpawnSlot(SpecialEffectParticle* particleObj, int32_t index) {
    AOM_MOD_HOOK(arrowWaterSpawnSlot, particleObj, index);
    using namespace vu0;

    // 40153718/20: sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x7258 = table+0x08.
    const int32_t handle = *::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(cell::gamecore::arrowWaterHandles) + index * 20));
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));  // 40153728
    // No null test on the result -- 4015372c is a bare nop.

    alignas(16) float rotForward[4];
    alignas(16) float rotOffset[4];
    alignas(16) float offsetXZ[4];

    store(particleObj->velocity, VF00);     // 40153730/34
    store(particleObj->jitterForce, VF00);  // 40153738/3c
    particleObj->jitterPeriod = 0.0f;       // 40153744
    particleObj->jitterActive = 1;          // 40153740/48
    particleObj->jitterTimer = 0.0f;        // 40153750
    particleObj->distanceTravelled = 0.0f;  // 4015375c
    particleObj->alpha = 1.0f;              // 40153754/58/60
    particleObj->speed = 0.0f;              // 40153764
    particleObj->burstCount = 0;            // 40153768
    particleObj->spin = 0.0f;               // 4015376c

    // ---- build (x, 0, z, 0) at sp+16 from the owner's edit-work floats ---------
    SpecialEffectSysWork* const owner = particleObj->owner.get();  // 40153770
    {
        const SpecialEffectEditData* const src = owner->editData.get();  // 40153774
        offsetXZ[1] = 0.0f;                                              // 4015377c
        offsetXZ[0] = src->offsetX;                                      // 40153778/80
    }
    std::memcpy(rotOffset, offsetXZ, 8);  // 40153788/98
    {
        const SpecialEffectEditData* const src = owner->editData.get();  // 40153784
        offsetXZ[3] = 0.0f;                                              // 40153790
        offsetXZ[2] = src->offsetZ;                                      // 4015378c/94
    }
    std::memcpy(&rotOffset[2], &offsetXZ[2], 8);  // 4015379c/a0

    // ---- rotate that offset by the object's quaternion (401537A4..4015381C) ----
    {
        uint8_t* const quat = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr))));  // a4
        const vec4f vf0c = VF00;
        vec4f vf8 = load(rotOffset);  // 401537a8
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 401537ac
        vec4f vf11 = load(quat);                                             // 401537b0
        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 401537b4
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 401537b8
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 401537bc
        vec4f acc = vopmula(vf11, vf12);                 // 401537c0
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // 401537c4
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // c8
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // cc
        acc = vopmula(vf11, vf10);  // 401537d0
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // d4
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // d8
        acc = vopmula(vf13, vf12);  // 401537dc
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // e0
        acc = vopmula(vf15, vf12);  // 401537e4
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 401537e8
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // 401537ec
        vf17 = vmove_yz(vf17, vf14);       // 401537f0
        vf14 = vmove_y(vf14, vf16);        // 401537f4
        vf16 = vmove_y(vf16, vf15);        // 401537f8
        vf15 = vmove_y(vf15, vf17);        // 401537fc
        vf14 = vmove_z(vf14, vf15);        // 40153800
        vf15 = vmove_z(vf15, vf16);        // 40153804
        vf16 = vmove_z(vf16, vf17);        // 40153808
        acc = vmulabc_x(vf14, vf8);        // 4015380c
        acc = vmaddabc_y(acc, vf15, vf8);  // 40153810
        acc = vmaddabc_z(acc, vf16, vf8);  // 40153814
        vf10 = vmaddbc_w(acc, vf0c, vf8);  // 40153818
        store(rotOffset, vf10);            // 4015381c
    }

    // 40153820..4015384C: particle[+0x40] = objectPos + rotated; +0x20 gets a copy.
    {
        uint8_t* const pos = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->posPtr.addr))));  // 20
        vec4f vf5 = load(pos);                                                                          // 4015382c
        vec4f vf6 = load(rotOffset);                                                                    // 40153830
        vf5 = {vf5.x + vf6.x, vf5.y + vf6.y, vf5.z + vf6.z, vf5.w};  // 40153834 vadd.xyz
        store(particleObj->spawnPos, vf5);                           // 40153838
    }
    std::memcpy(particleObj->pos, particleObj->spawnPos, 16);  // 4015383c/4c (lq/sq)

    // ---- rotate ZUnitVector by the same quaternion into sp+0 -------------------
    {
        // Retail KERNEL ZUnitVector (0x40035150) = (0, 0, 1, 0) -- see the note above
        // for why the recorded 0x00035180 is +0x30 stale.
        uint8_t* const quat = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr))));  // 50
        const vec4f vf0c = VF00;
        vec4f vf8 = load(::ZUnitVector);  // 40153854
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 40153858
        vec4f vf11 = load(quat);                                             // 4015385c
        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 40153860
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 40153864
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 40153868
        vec4f acc = vopmula(vf11, vf12);                 // 4015386c
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // 40153870
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // 874
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // 878
        acc = vopmula(vf11, vf10);  // 4015387c
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 880
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // 884
        acc = vopmula(vf13, vf12);  // 40153888
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // 88c
        acc = vopmula(vf15, vf12);  // 40153890
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 40153894
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // 40153898
        vf17 = vmove_yz(vf17, vf14);       // 4015389c
        vf14 = vmove_y(vf14, vf16);        // 401538a0
        vf16 = vmove_y(vf16, vf15);        // 401538a4
        vf15 = vmove_y(vf15, vf17);        // 401538a8
        vf14 = vmove_z(vf14, vf15);        // 401538ac
        vf15 = vmove_z(vf15, vf16);        // 401538b0
        vf16 = vmove_z(vf16, vf17);        // 401538b4
        acc = vmulabc_x(vf14, vf8);        // 401538b8
        acc = vmaddabc_y(acc, vf15, vf8);  // 401538bc
        acc = vmaddabc_z(acc, vf16, vf8);  // 401538c0
        vf10 = vmaddbc_w(acc, vf0c, vf8);  // 401538c4
        store(rotForward, vf10);           // 401538c8
    }

    const float fwdX = -rotForward[0];   // 401538cc/d4 neg.s
    const float fwdZ = rotForward[2];    // 401538d0
    particleObj->unused_texOffsetU = 0;  // 401538d8
    particleObj->headingCos = fwdZ;      // 401538dc
    particleObj->unused_texOffsetV = 0;  // 401538e0
    particleObj->spin = 0.0f;            // 401538e4
    particleObj->headingSin = fwdX;      // 401538ec (delay, always)
    // f12 is the FIRST float argument and iosGetATan2fExact(y, x) takes y first.
    const float heading = ::kernel::iosGetATan2fExact(fwdX, fwdZ);  // 401538e8
    // 401538F8 is the jal's delay slot, so the store lands BEFORE the callee runs.
    particleObj->heading = heading;
    spawnFallenEffectParticles(reinterpret_cast<uint8_t*>(particleObj));  // 401538f0/f4
}

// Exact port of arrowWaterProbeSurface (RETAIL GAMECORE 0x40153910)
// Name invented: not in the binary
// UPGRADED: mods -- arrowWaterProbeSurface is hookable
inline int32_t arrowWaterProbeSurface(SpecialEffectParticle* particleObj, int32_t index) {
    AOM_MOD_HOOK(arrowWaterProbeSurface, particleObj, index);
    using namespace vu0;

    // 40153928/30: sect 11 (NOBITS) base 0x40233F80 + LO16 addend 0x7258 = table+0x08.
    const int32_t handle = *::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(cell::gamecore::arrowWaterHandles) + index * 20));
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(handle)));  // 4015393c

    if (layout == 0) {  // 40153948
        // v0 still holds GetLayoutClass's 0 all the way through the epilogue.
        return 0;
    }

    alignas(16) float probePoint[4];
    alignas(16) float rotJitter[4];
    alignas(16) float waterOut[4];

    SpecialEffectSysWork* const owner = particleObj->owner.get();  // 40153950/88
    // 4015395c / 40153994 are the jals' delay slots: f20 is loaded BEFORE the call
    // and iosGetRandom preserves it (callee-saved).
    {
        const SpecialEffectEditData* const src = owner->editData.get();  // 40153954
        const float extent = src->offsetX;                               // 4015395c
        // bc1f at 40153974 -- 40153978 (`mov.s f3,f20`) runs on BOTH paths and only
        // the negate at 4015397c is conditional.
        const float r = ::kernel::iosGetRandom();               // 40153958
        rotJitter[0] = ((r - 0.5f) < 0.0f) ? -extent : extent;  // 40153960..80
        rotJitter[1] = 0.0f;                                    // 40153984
    }
    {
        const SpecialEffectEditData* const src = particleObj->owner->editData.get();  // 40153988/8c
        const float extent = src->offsetZ;                                            // 40153994
        const float r = ::kernel::iosGetRandom();                                     // 40153990
        rotJitter[2] = ((r - 0.5f) < 0.0f) ? -extent : extent;                        // 40153998..bc
        rotJitter[3] = 0.0f;                                                          // 401539c0
    }

    // ---- rotate the jittered offset by the object's quaternion ----------------
    {
        uint8_t* const quat =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(layout->quatPtr.addr)));  // c4
        const vec4f vf0c = VF00;
        vec4f vf8 = load(rotJitter);  // 401539c8
        vec4f vf12 = vf0c;
        vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // 401539cc
        vec4f vf11 = load(quat);                                             // 401539d0
        vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // 401539d4
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // 401539d8
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // 401539dc
        vec4f acc = vopmula(vf11, vf12);                 // 401539e0
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }  // 401539e4
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }  // 9e8
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }  // 9ec
        acc = vopmula(vf11, vf10);  // 401539f0
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 9f4
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }  // 9f8
        acc = vopmula(vf13, vf12);  // 401539fc
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }  // a00
        acc = vopmula(vf15, vf12);  // 40153a04
        {
            vec4f t = vmadd(acc, vf0c, vf0c);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }  // 40153a08
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }  // 40153a0c
        vf17 = vmove_yz(vf17, vf14);       // 40153a10
        vf14 = vmove_y(vf14, vf16);        // 40153a14
        vf16 = vmove_y(vf16, vf15);        // 40153a18
        vf15 = vmove_y(vf15, vf17);        // 40153a1c
        vf14 = vmove_z(vf14, vf15);        // 40153a20
        vf15 = vmove_z(vf15, vf16);        // 40153a24
        vf16 = vmove_z(vf16, vf17);        // 40153a28
        acc = vmulabc_x(vf14, vf8);        // 40153a2c
        acc = vmaddabc_y(acc, vf15, vf8);  // 40153a30
        acc = vmaddabc_z(acc, vf16, vf8);  // 40153a34
        vf10 = vmaddbc_w(acc, vf0c, vf8);  // 40153a38
        store(rotJitter, vf10);            // 40153a3c
    }

    // 40153A40..54: probe point = particle[+0x20] + the rotated jitter.
    {
        vec4f vf5 = load(particleObj->pos);                          // 40153a40/48
        vec4f vf6 = load(rotJitter);                                 // 40153a44/4c
        vf5 = {vf5.x + vf6.x, vf5.y + vf6.y, vf5.z + vf6.z, vf5.w};  // 40153a50 vadd.xyz
        store(probePoint, vf5);                                      // 40153a54
    }

    const float kEps = 0x1.999998p-4f;    // 40153a58/5c = 0x3DCCCCCC
    const float y = particleObj->pos[1];  // 40153a64
    // 40153a80 is the jal's delay slot, so f12 = y + kEps is in place at entry.
    return ::manager::GetWaterSurfacePositionY(
        waterOut,                                                                             // 40153a70 a0 = out
        reinterpret_cast<const uint8_t*>(probePoint),                                         // 40153a78 a1 = point
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),  // 40153a68/6c a2 = group
        y + kEps,                                                                             // 40153a80 f12
        y - kEps);                                                                            // 40153a74 f13
}

// Exact port of arrowWaterInit (RETAIL GAMECORE 0x40153AA0)
// UPGRADED: mods -- arrowWaterInit is hookable
inline void arrowWaterInit(uintptr_t effectObjAddr) {
    AOM_MOD_HOOK(arrowWaterInit, effectObjAddr);
    using namespace vu0;

    // getSpecialEffectObjWork: no local declaration -- see the file-wide note above.

    // 40153adc jal getSpecialEffectObjWork -- a0 is still the incoming effectObjAddr
    // (40153aa8 `daddu s0,a0,zero` only COPIES it; the jal's delay slot is
    // `addiu s6,zero,1`).  v0 is used as a base by 40153ae4 `daddu s2,v0,zero`.
    SpecialEffectObj* const effectObj = ::kernel::ps2mem::ps2ptr<SpecialEffectObj>(effectObjAddr);
    ArrowWaterWork* work = ::kernel::ps2mem::ps2ptr<ArrowWaterWork>(
        static_cast<uint32_t>(getSpecialEffectObjWork(static_cast<int>(effectObjAddr))));
    SpecialEffectSysWork* sys = &work->sysWork;  // 40153aec s3

    work->particles.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work->particleTable));  // 40153af0/f4
    work->sys.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sys));  // 40153b0c (delay slot,
                                                                               //   runs before the call)
    initGeometryWorkBlock(reinterpret_cast<uint32_t*>(sys), effectObjAddr);    // 40153b08

    int32_t count = sys->particleCount;  // 40153b10
    // 40153b14 re-reads work+4 AFTER the call -- not the value stored above.
    SpecialEffectParticle* base = work->particles.get();
    SpecialEffectNode* end = reinterpret_cast<SpecialEffectNode*>(base + count);  // 40153b18/24 s5 (count << 7)
    SpecialEffectParticle* p = base;                                              // 40153b28 s1
    work->nodes.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(end));   // 40153b2c

    // 40153b30/38: `lq v0,32(s0)` / `sq v0,0(sp)` -- a 16-byte bit copy of the
    // spawn origin from param+0x20 onto the frame, later read back as floats.
    alignas(16) float basePos[4];
    {
        const uint32_t* src = reinterpret_cast<const uint32_t*>(effectObj->pos);
        uint32_t* dst = reinterpret_cast<uint32_t*>(basePos);
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
    }
    const SpecialEffectDef* cfg = effectObj->def.get();  // 40153b34 v1
    const float minRadius = cfg->minRadius;              // 40153b40 f20
    const float maxRadius = cfg->maxRadius;              // 40153b3c f21

    // 40153abc s4 = 24, decremented at 40153b94 and tested by `bgez` at 40153bd0
    // => 25 passes, independent of `count`.
    for (int32_t i = 24; i >= 0; --i) {  // 40153b48 .. 40153bd4
        float* pos = p->pos;             // 40153b48 s0

        AI_GetRandomCircleOfsXZ(minRadius, maxRadius, reinterpret_cast<float*>(pos));

        // 40153b5c/60/64/68: vadd.xyz vf5,vf5,vf6 with vf5 = basePos and vf6 = pos,
        // then sqc2 vf5 -> pos.  The stored .w is basePos's, NOT pos's.
        vec4f origin = load(basePos);
        vec4f offset = load(pos);
        store(pos, vadd_xyz(origin, offset));

        // 40153b6c/7c/78: iosGetSinCosf(p+0x30, iosGetRandom() * 2*pi).  The callee
        // writes a full quadword { cos, sin, 0, 0 }.  0x40C90FDA == 6.283185f exactly.
        const float angle = ::kernel::iosGetRandom() * 6.283185f;
        ::kernel::iosGetSinCosf(&p->headingCos, angle);

        // 40153b84/8c: sqc2 vf0 -- vf0 is { 0, 0, 0, 1 }, NOT a zero fill.
        store(p->velocity, VF00);
        store(p->jitterForce, VF00);

        p->jitterActive = 1;          // 40153b90
        p->jitterPeriod = 0.0f;       // 40153b98
        p->jitterTimer = 0.0f;        // 40153b9c
        p->distanceTravelled = 0.0f;  // 40153ba0
        p->speed = 0.0f;              // 40153ba4
        p->burstCount = 0;            // 40153ba8
        p->alpha = 1.0f;              // 40153bac (f22)
        p->spin = 0.0f;               // 40153bb0

        // 40153bb4/bc: lq v0,0(s0) / sq v0,64(s1) -- 16-byte copy p+0x20 -> p+0x40
        {
            const uint32_t* src = reinterpret_cast<const uint32_t*>(p->pos);
            uint32_t* dst = reinterpret_cast<uint32_t*>(p->spawnPos);
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = src[3];
        }
        p->randomFactor = 0.0f;  // 40153bb8

        // 40153bc0 reads work+0 and 40153bc8 (the jal's delay slot) stores it,
        // both BEFORE iosGetRandom runs.
        p->owner = work->sys;
        p->distanceTravelled = ::kernel::iosGetRandom();  // 40153bc4/cc

        ++p;  // 40153bd4
    }

    // ---- node chain -------------------------------------------------------
    SpecialEffectNode* node = end;                                           // 40153bdc v1
    int32_t nodeCount = sys->nodeCount;                                      // 40153be0
    int32_t k = 0;                                                           // 40153be4 a2
    sys->freeNode = static_cast<int32_t>(reinterpret_cast<uintptr_t>(end));  // 40153bec (delay, always)

    if (nodeCount > 0) {  // 40153be8
        do {
            store(node->pos, VF00);              // 40153bf0
            node->next = 0;                      // 40153bf4
            SpecialEffectNode* next = node + 1;  // 40153bf8 a1
            node->active = 0;                    // 40153bfc
            node->alpha = 0.0f;                  // 40153c00
            node->scale = 0.0f;                  // 40153c04
            node->age = 0.0f;                    // 40153c08
            node->scaleSpeed = 0.0f;             // 40153c0c

            // 40153c10/14/18 compare the PRE-increment index; 40153c20 is the
            // delay slot of that `beq` and always runs.
            const bool hasNext = (k < sys->nodeCount - 1);
            ++k;
            if (hasNext) {
                node->next = static_cast<int32_t>(reinterpret_cast<uintptr_t>(next));  // 40153c28
            } else {
                node->next = 0;   // 40153c30
                next = node + 1;  // 40153c34
            }
            node = next;  // 40153c44 (delay, always)
        } while (k < sys->nodeCount);  // 40153c38/3c/40
    }

    // ---- slot table reset (25 entries, stride 20) -------------------------
    ArrowWaterSlot* slot = ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(
        static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));  // 40153c48/50
    for (int32_t s = 24; s >= 0; --s) {                                // 40153c54/58/6c
        slot->enabled = 0;                                             // 40153c5c
        slot->handle = 0;                                              // 40153c60
        slot->timer = 0.0f;                                            // 40153c64
        slot->onWater = 1;                                             // 40153c68 (a0 = 1)
        ++slot;                                                        // 40153c70
    }
    // +0x04 is deliberately NOT cleared here -- it is the field EnableArrowWater
    // leaves alone and arrowWaterMain latches from +0x00 each frame.
}

// Exact port of arrowWaterMain (RETAIL GAMECORE 0x40153CB0)
// UPGRADED: mods -- arrowWaterMain is hookable
inline void arrowWaterMain(uintptr_t effectObjAddr) {
    AOM_MOD_HOOK(arrowWaterMain, effectObjAddr);
    // 40153ce0: a0 is still the incoming effectObjAddr at the call (40153cb8 `daddu s7,a0,zero`
    // only COPIES it; the jal's delay slot is `daddu s3,zero,zero`).  v0 is used as a base
    // by 40153cec `lw s2,0(v0)`.
    ArrowWaterWork* work = ::kernel::ps2mem::ps2ptr<ArrowWaterWork>(
        static_cast<uint32_t>(getSpecialEffectObjWork(static_cast<int>(effectObjAddr))));
    const SpecialEffectDef* cfg = ::kernel::ps2mem::ps2ptr<SpecialEffectObj>(effectObjAddr)->def.get();  // 40153ce8 v1
    SpecialEffectSysWork* sys = work->sys.get();                                                         // 40153cec s2
    SpecialEffectNode* nodeBase = work->nodes.get();                                                     // 40153cf4 s8
    uintptr_t editWork = getEditWorkInitData(cfg->editWorkDef);  // 40153cf0/f8 s4
    const SpecialEffectEditData* editObj =
        ::kernel::ps2mem::ps2ptr<const SpecialEffectEditData>(static_cast<uint32_t>(editWork));
    SpecialEffectParticle* partBase = work->particles.get();  // 40153cfc s6
    SpecialEffectNode* node = nodeBase;                       // 40153d08 s5

    int32_t count = sys->particleCount;  // 40153d00
    sys->activeCount = 0;                // 40153d0c
    sys->nodeDrawCount = 0;              // 40153d14 (delay, always)

    // ---- pass A: spawn into every armed-and-unlatched slot -----------------
    if (count > 0) {  // 40153d10
        ArrowWaterSlot* slot =
            ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));
        SpecialEffectParticle* part = partBase;  // 40153d1c s1
        int32_t i = 0;                           // 40153ce4 s3
        do {
            // 40153d28..40: v1 = (slot[+0x00] != 0) && (slot[+0x04] == 0)
            const bool armed = (slot->enabled != 0) && (slot->wasEnabled == 0);
            if (armed) {                       // 40153d44
                arrowWaterSpawnSlot(part, i);  // 40153d50/4c/54
                count = sys->particleCount;    // 40153d58 (reload)
            }
            ++i;     // 40153d48 or 40153d5c
            ++part;  // 40153d60
            ++slot;  // 40153d6c (delay, always)
        } while (i < count);  // 40153d64/68
    }

    // 40153d74 / 40153d98 both put sys back in a1 before the call.
    sampleGeometryPositions(effectObjAddr, reinterpret_cast<int32_t*>(sys),
                            reinterpret_cast<uintptr_t>(partBase));  // 40153da4

    // ---- copy the six edit-work floats into the system block --------------
    sys->sizeMin = editObj->sizeMin;                // 40153dac/b4
    count = sys->particleCount;                     // 40153db0
    int32_t cursor = sys->probeCursor;              // 40153db8 s0
    sys->sizeMax = editObj->sizeMax;                // 40153dc0/c8
    sys->jitterStrength = editObj->jitterStrength;  // 40153dcc/d0
    sys->drag = editObj->drag;                      // 40153dd4/d8
    sys->forceScale = editObj->forceScale;          // 40153ddc/e0
    sys->returnPull = editObj->returnPull;          // 40153dec (delay)

    // ---- pass B: advance the round-robin cursor to the first LATCHED slot --
    // Runs at most one helper call and then leaves the loop entirely
    // (0x40153D90 `beq zero,zero,0x40153E40`).
    if (count > 0) {  // 40153de8
        uint8_t* table = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));
        const int32_t limit = count;                     // t0 / a2
        for (int32_t j = 0; j < limit; ++j, ++cursor) {  // 40153e30..3c
            if (cursor >= limit) {                       // 40153df8/e00 movz
                cursor = 0;
            }
            ArrowWaterSlot* e = reinterpret_cast<ArrowWaterSlot*>(table + cursor * 20);  // 40153e04..14
            if (e->enabled == 0) {                                                       // 40153e18/1c
                continue;
            }
            if (e->onWater == 0) {  // 40153e24/28
                continue;
            }
            // 40153e2c (delay) a0 = cursor*128; 40153d78/80: a0 += partBase, a1 = cursor
            const int32_t r = arrowWaterProbeSurface(partBase + cursor, cursor);  // 40153d7c
            e->onWater = r;                                                       // 40153d88
            sys->probeCursor = cursor + 1;                                        // 40153d84/8c
            count = sys->particleCount;                                           // 40153d94 (delay)
            break;                                                                // 40153d90
        }
    }

    // ---- pass C: per-particle update for every armed slot ------------------
    {
        SpecialEffectParticle* part = partBase;  // 40153e40 s0
        int32_t k = 0;                           // 40153e48 (delay, always)
        if (count > 0) {                         // 40153e44
            ArrowWaterSlot* slot =
                ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));
            do {
                const bool armed = (slot->enabled != 0);  // 40153e58/5c
                ++slot;                                   // 40153e60 (delay, always)
                if (armed) {
                    ::updateAttractionForces(reinterpret_cast<int32_t*>(part));  // 40153e64
                    arrowWaterUpdateSlot(part, k);                               // 40153e70/6c/74
                    count = sys->particleCount;                                  // 40153e7c
                    sys->activeCount = sys->activeCount + 1;                     // 40153e78/80/84
                }
                ++k;     // 40153e88
                ++part;  // 40153e94 (delay, always)
            } while (k < count);  // 40153e8c/90
        }
    }

    // ---- pass D: node chain update -----------------------------------------
    if (sys->nodeCount > 0) {                             // 40153e98/9c
        int32_t* hdr = &sys->nodeCount;                   // 40153ea4 s0
        uint8_t* arg = reinterpret_cast<uint8_t*>(node);  // 40153ea8 a1
        int32_t m = 0;                                    // 40153ea0 (delay, always)
        do {
            ++node;                                                      // 40153eb0
            updateTimedWorkBlock(reinterpret_cast<uint8_t*>(hdr), arg);  // 40153eb4/b8
            ++m;                                                         // 40153ebc (delay)
            arg = reinterpret_cast<uint8_t*>(node);                      // 40153ecc (delay, always)
        } while (m < *hdr);  // 40153ec0/c4/c8
    }

    // ---- render ------------------------------------------------------------
    renderParticleEffectsVariant(
        static_cast<int32_t>(effectObjAddr), static_cast<int32_t>(reinterpret_cast<uintptr_t>(sys)),
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(partBase)), static_cast<int64_t>(editWork),
        reinterpret_cast<const uint8_t*>(nodeBase));  // 40153ed0..e4

    // ---- latch every slot and advance its timer ----------------------------
    ArrowWaterSlot* slot = ::kernel::ps2mem::ps2ptr<ArrowWaterSlot>(
        static_cast<std::uint32_t>(cell::gamecore::arrowWaterSlots));  // 40153ee8/f0
    for (int32_t t = 24; t >= 0; --t) {                                // 40153ef8/f1c/f20
        const int32_t armed = slot->enabled;                           // 40153f00
        slot->wasEnabled = armed;                                      // 40153f08 (delay, ALWAYS
                                                                       //   -- writes 0 too)
        if (armed != 0) {                                              // 40153f04
            slot->timer = slot->timer + gcGlobal()->animeDelta;        // 40153f0c/10/14/18
        }
        ++slot;  // 40153f24
    }
}

}  // namespace gamecore
