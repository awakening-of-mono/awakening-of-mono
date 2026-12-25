#pragma once

#include "../../kernel/isys/xff_import_backend.h"
#include <cstdint>
#include "../../kernel/kernel.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include "walk_packed_blocks_variant.h"
#include <cstring>
#include "../boss/boss_status_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "glow_slot_struct.h"
#include "blood_particle_struct.h"
#include "../boss/weak_point_hit_record_struct.h"

namespace manager {
inline void setBossDeathEffect(int param1, int param2, float param3);
}

// Exact port of findClosestSkinnedVertex (RETAIL GAMECORE 0x4014CE60), unnamed FUN_4014ce60
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40147390 -- returns 1 when a vertex was picked; setBossDeathEffect gets f12 = 0x3D4CCCCC
// effect_death also loads a3 and t0 (0x4014DD28 / 0x4014DD34); this body never reads them.
// UPGRADED: mods -- findClosestSkinnedVertex is hookable
inline int findClosestSkinnedVertex(uint8_t* charaClass, uint8_t* vertices, uint8_t* targetPos) {
    AOM_MOD_HOOK(findClosestSkinnedVertex, charaClass, vertices, targetPos);
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(charaClass));
    const std::uint32_t vtx = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(vertices));
    const float* const target = reinterpret_cast<const float*>(targetPos);
    std::uint32_t f[0x94 / 4] = {};
    f[0x84 / 4] = cls;                                                      // 4014ce90
    f[0x10 / 4] = vtx;                                                      // 4014ce94
    f[0x8C / 4] = 0;                                                        // 4014ce98 selected
    float best = 50.0f;                                                     // 4014ce9c f20
    f[0x88 / 4] = *::kernel::ps2mem::ps2ptr<std::uint32_t>((vtx + 0x50u));  // 4014ceac

    for (std::uint32_t ent = *::kernel::ps2mem::ps2ptr<std::uint32_t>((vtx + 0x60u));
         *::kernel::ps2mem::ps2ptr<std::uint32_t>(ent) != 0; ent += 0x20u) {  // 4014d120
        f[0x90 / 4] = *::kernel::ps2mem::ps2ptr<std::uint32_t>((ent + 0x10u)) +
                      *::kernel::ps2mem::ps2ptr<std::uint32_t>(ent);  // 4014cedc end
        const std::uint32_t layout =
            f[0x88 / 4] + ((*::kernel::ps2mem::ps2ptr<std::uint32_t>((ent + 8u)) * 9u) << 5);  // 4014cee0
        if (((*::kernel::ps2mem::ps2ptr<std::uint64_t>(layout + 0x18u) >> 17) & 1u) == 0) {
            continue;  // 4014cef4
        }
        std::uint32_t cur = *::kernel::ps2mem::ps2ptr<std::uint32_t>((ent + 0x10u));  // 4014cec4
        for (;;) {
            cur = ::walkPackedBlocksVariant(&f[0], &f[0x80 / 4], cur, layout);  // 4014cf04
            for (std::uint32_t v = 0; v < f[0x80 / 4]; ++v) {                   // 4014d0c4
                const std::uint32_t rec = f[0] + (v << 4);
                const std::int32_t nBones =
                    static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>((rec + 12u)));    // 4014cf54
                f[0x50 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>(rec));  // 4014cf64..a8
                f[0x54 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>((rec + 4u)));
                f[0x5C / 4] = 0;
                f[0x58 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>((rec + 8u)));
                for (int i = 0; i < 4; ++i)
                    f[0x40 / 4 + i] = f[0x50 / 4 + i];               // 4014cf7c..bc
                const std::uint32_t posRec = f[0x0C / 4] + v * 12u;  // 4014cf90
                f[0x70 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>(posRec));
                f[0x74 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>((posRec + 4u)));
                f[0x7C / 4] = __builtin_bit_cast(std::uint32_t, 1.0f);  // 4014cfa8 f2
                f[0x78 / 4] = __builtin_bit_cast(std::uint32_t, *::kernel::ps2mem::ps2ptr<float>((posRec + 8u)));
                for (int i = 0; i < 4; ++i)
                    f[0x60 / 4 + i] = f[0x70 / 4 + i];                      // 4014cfb0..ec
                ::vu0::store(&f[0x50 / 4], ::vu0::VF00);                    // 4014cfc0 sqc2 vf0
                const ::vu0::vec4f boneWeight = ::vu0::load(&f[0x40 / 4]);  // 4014cfc4
                const ::vu0::vec4i bone = ::vu0::vftoi0(boneWeight);        // 4014cfc8
                const ::vu0::vec4f weight = ::vu0::vsub(boneWeight, ::vu0::vitof0(bone));
                f[0x20 / 4] = static_cast<std::uint32_t>(bone.x);  // 4014cfd4
                f[0x24 / 4] = static_cast<std::uint32_t>(bone.y);
                f[0x28 / 4] = static_cast<std::uint32_t>(bone.z);
                f[0x2C / 4] = static_cast<std::uint32_t>(bone.w);
                ::vu0::store(&f[0x30 / 4], weight);                        // 4014cfd8
                ::vu0::vec4f acc = ::vu0::vsub(::vu0::VF00, ::vu0::VF00);  // 4014cfdc vf24
                if (nBones > 0) {                                          // 4014cfe4
                    const std::uint32_t mats =
                        *::kernel::ps2mem::ps2ptr<std::uint32_t>((f[0x84 / 4] + 0x160u));  // 4014cffc
                    for (std::int32_t b = 0; b < nBones; ++b) {                            // 4014d064
                        const std::uint32_t m = mats + (f[0x20 / 4 + b] << 6);
                        acc = ::vu0::load(&f[0x50 / 4]);                     // 4014d020
                        const ::vu0::vec4f pos = ::vu0::load(&f[0x60 / 4]);  // 4014d024
                        const ::vu0::vec4f r0{
                            *::kernel::ps2mem::ps2ptr<float>(m), *::kernel::ps2mem::ps2ptr<float>((m + 4u)),
                            *::kernel::ps2mem::ps2ptr<float>((m + 8u)), *::kernel::ps2mem::ps2ptr<float>((m + 12u))};
                        const ::vu0::vec4f r1{
                            *::kernel::ps2mem::ps2ptr<float>((m + 16u)), *::kernel::ps2mem::ps2ptr<float>((m + 20u)),
                            *::kernel::ps2mem::ps2ptr<float>((m + 24u)), *::kernel::ps2mem::ps2ptr<float>((m + 28u))};
                        const ::vu0::vec4f r2{
                            *::kernel::ps2mem::ps2ptr<float>((m + 32u)), *::kernel::ps2mem::ps2ptr<float>((m + 36u)),
                            *::kernel::ps2mem::ps2ptr<float>((m + 40u)), *::kernel::ps2mem::ps2ptr<float>((m + 44u))};
                        const ::vu0::vec4f r3{
                            *::kernel::ps2mem::ps2ptr<float>((m + 48u)), *::kernel::ps2mem::ps2ptr<float>((m + 52u)),
                            *::kernel::ps2mem::ps2ptr<float>((m + 56u)), *::kernel::ps2mem::ps2ptr<float>((m + 60u))};
                        const float w = __builtin_bit_cast(float, f[0x30 / 4 + b]);  // 4014d014
                        const ::vu0::vec4f skinned = ::vu0::vmulbc_x(                // 4014d040..80
                            ::vu0::mat4_mul_vec4(r0, r1, r2, r3, pos), ::vu0::vec4f{w, 0.0f, 0.0f, 0.0f});
                        acc = ::vu0::vadd(acc, skinned);  // 4014d054
                        ::vu0::store(&f[0x50 / 4], acc);  // 4014d058
                    }
                }
                const ::vu0::vec4f d = ::vu0::vsub(  // 4014d070
                    acc, ::vu0::vec4f{target[0], target[1], target[2], target[3]});
                const ::vu0::vec4f sq = ::vu0::vmul(d, d);     // 4014d074 .xyz
                const float lenSq = ::vu0::detail_vu0::vuAdd(  // 4014d078 / ac
                    ::vu0::detail_vu0::vuAdd(sq.x, sq.y), sq.z);
                const float dist = ::vu0::vsqrt(lenSq);  // 4014d080..b8
                if (dist < best) {                       // 4014d094
                    best = dist;
                    f[0x8C / 4] = f[0x08 / 4] + ((v * *::kernel::ps2mem::ps2ptr<std::uint32_t>((layout + 0x1Cu)))
                                                 << 2);  // 4014d0ac..e8
                }
            }
            if ((*::kernel::ps2mem::ps2ptr<std::uint8_t>(cur + 3u) & ::kernel::gsp1::VIF_UNPACK) ==
                ::kernel::gsp1::VIF_UNPACK) {  // 4014d0d0
                continue;
            }
            bool found = false;
            for (cur += 4u; cur < f[0x90 / 4]; cur += 4u) {  // 4014d0e8..4014d110
                if ((*::kernel::ps2mem::ps2ptr<std::uint8_t>(cur + 3u) & ::kernel::gsp1::VIF_UNPACK) ==
                    ::kernel::gsp1::VIF_UNPACK) {
                    found = true;
                    break;
                }
            }
            if (!found)
                break;
        }
    }

    if (f[0x8C / 4] == 0)  // 4014d130
        return 0;
    const std::uint32_t word = *::kernel::ps2mem::ps2ptr<std::uint32_t>(f[0x8C / 4]);
    ::manager::setBossDeathEffect(static_cast<int>(word & 0xFFFFu),  // 4014d14c
                                  static_cast<int>(word >> 16), __builtin_bit_cast(float, 0x3D4CCCCCu));
    return 1;  // 4014d154
}

inline void setupLwsAndTextures(std::uintptr_t effectWorkAddr,
                                std::uintptr_t geoPtr);  // 0x40146910 (global scope)

namespace gamecore {

// Forward declarations for boot_weakpoint_effect dependencies
extern int gcCreateScriptObj(void* func, void* context, int size, int flags1, int flags2, int priority, void* param);

// Exact port of getBloodEffectEnableFlag (PREVIEW GAMECORE 0x40148038)
// UPGRADED: mods -- getBloodEffectEnableFlag is hookable
inline void* getBloodEffectEnableFlag() {
    AOM_MOD_HOOK(getBloodEffectEnableFlag);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::bloodEffectEnableFlag));
}

// Exact port of bossBloodParamGetter0 (PREVIEW GAMECORE 0x40148048)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter0 is hookable
// The boss-blood param menu's item 0 getter (R_MIPS_32 cell 0x40209E74): `lui v0,0x4021 /
// jr ra / addiu v0,v0,-25040` returns its value cell.
inline int32_t bossBloodParamGetter0() {
    AOM_MOD_HOOK(bossBloodParamGetter0);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF12);
}

// Exact port of bossBloodParamGetter1 (PREVIEW GAMECORE 0x40148058)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter1 is hookable
// Item 1 getter (R_MIPS_32 cell 0x40209EAC): `addiu v0,v0,-25036` in the delay slot.
inline int32_t bossBloodParamGetter1() {
    AOM_MOD_HOOK(bossBloodParamGetter1);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF13);
}

// Exact port of bossBloodParamGetter2 (PREVIEW GAMECORE 0x40148068)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter2 is hookable
// Item 2 getter (R_MIPS_32 cell 0x40209EE4): `addiu v0,v0,-25032` in the delay slot.
inline int32_t bossBloodParamGetter2() {
    AOM_MOD_HOOK(bossBloodParamGetter2);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF14);
}

// Exact port of bossBloodParamGetter3 (PREVIEW GAMECORE 0x40148078)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter3 is hookable
// Item 3 getter (R_MIPS_32 cell 0x40209F1C): `addiu v0,v0,-25056` in the delay slot.
inline int32_t bossBloodParamGetter3() {
    AOM_MOD_HOOK(bossBloodParamGetter3);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF15);
}

// Exact port of bossBloodParamGetter4 (PREVIEW GAMECORE 0x40148088)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter4 is hookable
// Item 4 getter (R_MIPS_32 cell 0x40209F54): `addiu v0,v0,-25052` in the delay slot.
inline int32_t bossBloodParamGetter4() {
    AOM_MOD_HOOK(bossBloodParamGetter4);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF16);
}

// Exact port of bossBloodParamGetter5 (PREVIEW GAMECORE 0x40148098)
// Name invented: not in the binary
// UPGRADED: mods -- bossBloodParamGetter5 is hookable
// Item 5 getter (R_MIPS_32 cell 0x40209F8C): `addiu v0,v0,-25048` in the delay slot.
inline int32_t bossBloodParamGetter5() {
    AOM_MOD_HOOK(bossBloodParamGetter5);
    return static_cast<int32_t>(cell::gamecore::bloodEmitParamF17);
}

// Exact port of effect_blood_init (PREVIEW GAMECORE 0x40147868)
// UPGRADED: mods -- effect_blood_init is hookable
inline int effect_blood_init(int partition, int particleCount, float f12, float f13, float f14, float f15, float f16,
                             float f17) {
    AOM_MOD_HOOK(effect_blood_init, partition, particleCount, f12, f13, f14, f15, f16, f17);
    extern int32_t& g_bloodParticleCount;  // 0x40209E2C
    extern float& g_bloodEmitParam_f12;    // 0x40209E30
    extern float& g_bloodEmitParam_f13;    // 0x40209E34
    extern float& g_bloodEmitParam_f14;    // 0x40209E38
    extern float& g_bloodEmitParam_f15;    // 0x40209E20
    extern float& g_bloodEmitParam_f16;    // 0x40209E24
    extern float& g_bloodEmitParam_f17;    // 0x40209E28

    int blk = static_cast<int>(reinterpret_cast<intptr_t>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(partition), static_cast<size_t>(particleCount * 0x30), 0x10)));

    // Store the 6 emitter floats + count into the blood-effect global block.
    g_bloodEmitParam_f14 = f14;
    g_bloodEmitParam_f17 = f17;
    g_bloodEmitParam_f15 = f15;
    g_bloodEmitParam_f16 = f16;
    g_bloodParticleCount = particleCount;
    g_bloodEmitParam_f12 = f12;
    g_bloodEmitParam_f13 = f13;

    // Zero the status/texture word (+0x24) of every 0x30-byte particle entry.
    if (particleCount > 0) {
        for (int i = particleCount; i != 0; --i) {
            reinterpret_cast<BloodParticle*>(static_cast<intptr_t>(blk))[particleCount - i].texturePtr = 0;
        }
    }

    // a0 = GAMECORE .bss+0x66C0, a1 = InitialGeometryPointer (DATA import, by reloc name).
    ::manager::CopyGeometryPointer(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(cell::gamecore::bloodGeometryPointer),
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(cell::manager::InitialGeometryPointer));
    return blk;
}

// Exact port of effect_blood_free (PREVIEW GAMECORE 0x40147968)
// UPGRADED: mods -- effect_blood_free is hookable
inline void effect_blood_free(void* pool) {
    AOM_MOD_HOOK(effect_blood_free, pool);
    ::kernel::iosFree(pool);
}

// Exact port of getEffectBloodWorkSize (PREVIEW GAMECORE 0x40147AF8)
// UPGRADED: mods -- getEffectBloodWorkSize is hookable
int getEffectBloodWorkSize(int particleCount) {
    AOM_MOD_HOOK(getEffectBloodWorkSize, particleCount);
    return particleCount * 0x30 + 0x33;
}

}  // namespace gamecore
namespace manager {
inline void* fsEffectCreateSetScriptSheetSeg(int32_t, void* passThrough,
                                             uint32_t* scriptSheetPtr);  // asset/sheet_fs_init.h
}  // namespace manager
namespace gamecore {
int bossStatGetActiveBoss();  // boss/boss_state.h

// Exact port of effect_death (RETAIL GAMECORE 0x4014DCE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40147FB0 -- when a vertex is picked, creates the death FS effect from the active boss row +0x40
// UPGRADED: mods -- effect_death is hookable
extern "C" inline void effect_death(uint32_t obj) {
    AOM_MOD_HOOK(effect_death, obj);
    float pos[4];  // sp+0x00..0x0F

    ::manager::LayoutClass* const layoutClassObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4014dcf8
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(layoutClassObj);

    ::manager::GetGeometryPointerPosition(pos,
                                          ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                              cell::gamecore::bloodGeometryPointer));  // .bss+0x6E50, 4014dd0c

    int32_t rec = static_cast<int32_t>(layoutClassObj->dispBlock.addr);
    int32_t modelAddr = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(rec))->model.addr);  // 4014dd24
    int32_t vtxData = static_cast<int32_t>(                                                            // 4014dd2c
        ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(modelAddr))->entry);

    if (::findClosestSkinnedVertex(  // 4014dd30
            layoutClass, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(vtxData))),
            reinterpret_cast<uint8_t*>(pos)) == 0)
        return;
    ::gamecore::BossStatus* const row = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(
        static_cast<std::uint32_t>(bossStatGetActiveBoss()));  // 4014dd40
    ::manager::fsEffectCreateSetScriptSheetSeg(static_cast<int32_t>(::kernel::rootPtn),
                                               reinterpret_cast<void*>(static_cast<uintptr_t>(obj)),
                                               &row->deathEffectSheet.word);  // 4014dd54
}

extern "C" std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                              std::int32_t subLink);

// Exact port of boot_weakpoint_hit_effect (PREVIEW GAMECORE 0x40147C58)
// UPGRADED: mods -- boot_weakpoint_hit_effect is hookable
// RE-ANCHORED TO PREVIEW 0x40147C58 2026-09-04.
inline void boot_weakpoint_hit_effect(int* weakPointRec) {
    AOM_MOD_HOOK(boot_weakpoint_hit_effect, weakPointRec);
    if (weakpointEffectEnable() == 0) {
        return;  // 40147c78 beq v1,zero,0x40147d1c
    }

    const WeakPointEffectParams* const params = reinterpret_cast<const WeakPointEffectParams*>(weakPointRec);
    int effectType = static_cast<int>(params->isTrigger);
    GlowSlot* slot = glowSlots() + static_cast<uint32_t>(params->kind);
    slot->effectType = effectType;  // 40147cbc sw a1,0(s0)

    // Check if effect is already initialized (s1 = s0 + 0x5C = &slot[0x17]).
    if (slot->hitEmitter.emitterId == 0) {  // 40147cc8 lw v1,0(s1) / 40147cdc bnel
        // Initialize effect.
        // Two entries, not four: the binary stages them at sp+16/sp+20 (0x40147cc0/c4) and
        // moves the 8 bytes to sp+0 with ldl/ldr + sdl/sdr, then indexes with weakPointRec[0] << 2.
        uint32_t effectTable[2] = {
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_CONTACT")),
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_CONTACT"))};
        uint32_t effectId = effectTable[effectType];

        const std::uint64_t effect = ::manager::get_particle_effect_id_from_sheet(effectId);  // 40147ce4
        const std::int32_t effectHandle =
            boot_particle_emitter(static_cast<std::int32_t>(effect),
                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&params->hitGeom)),
                                  static_cast<std::int32_t>(::kernel::name_registry::handleOf(
                                      ::kernel::name_registry::fn::gamecore::clearWeakpointHitEffectSlot)),
                                  static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(slot)));  // 40147cfc

        slot->hitEmitter.emitterId = effectHandle;
        slot->hitEmitter.state = 1;
        slot->hitEmitter.emitter = ::manager::get_particle_emitter_from_emitter_id(effectHandle);  // 40147d08
    }
}

// Exact port of effectClearDamageWork (PREVIEW GAMECORE 0x40148010):
// UPGRADED: mods -- effectClearDamageWork is hookable
inline void effectClearDamageWork() {
    AOM_MOD_HOOK(effectClearDamageWork);
    extern uint32_t& g_effectDamageWork;
    g_effectDamageWork = 0;
}

// Exact port of boot_weakpoint_effect (PREVIEW GAMECORE 0x40147B58):
// UPGRADED: mods -- boot_weakpoint_effect is hookable
// UNRECOVERABLE: the C order of a0 against f12..f14 (EABI draws them from separate pools).
// CHOICE: the floats first, a0 last, the order every caller already spells.
inline void boot_weakpoint_effect(float strength, float lightRangeScale, float lightIntensityScale,
                                  uint32_t* weakPointRec) {
    AOM_MOD_HOOK(boot_weakpoint_effect, strength, lightRangeScale, lightIntensityScale, weakPointRec);
    // .bss+0x6700 (40147b94/98, sect-11 HI16/LO16) + weakPointRec[1] * 0x78.
    const WeakPointEffectParams* const params = reinterpret_cast<const WeakPointEffectParams*>(weakPointRec);
    GlowSlot* workPtr = glowSlots() + static_cast<uint32_t>(params->kind);

    if (weakpointEffectEnable() != 0) {  // 40147b80
        if (workPtr->active == 0) {
            // Only boot if strength is non-zero
            if (strength != 0.0f) {
                // Initialize effect slot
                uint32_t baseId = params->isTrigger;
                workPtr->active = 1;  // Mark as active
                workPtr->effectType = static_cast<int32_t>(baseId);
                workPtr->slotIndex = static_cast<uint32_t>(params->kind);

                // Initialize effect object: jal 0x40146910 (setupLwsAndTextures)
                ::setupLwsAndTextures(reinterpret_cast<std::uintptr_t>(workPtr),
                                      reinterpret_cast<std::uintptr_t>(&params->hitGeom));
                gcCreateScriptObj(
                    reinterpret_cast<void*>(static_cast<intptr_t>(::kernel::name_registry::handleOf(
                        ::kernel::name_registry::fn::gamecore::runScriptStateMachine))),
                    reinterpret_cast<uint32_t*>(workPtr), ::kernel::rootPtn, 0x1000, 0, 8,
                    reinterpret_cast<void*>(static_cast<intptr_t>(cell::gamecore::strBootWeakpointEffect)));

                // 40147c14: the time stamp is gcGlobalVar+0x178 (0x40209178).
                uint32_t timeValue = *reinterpret_cast<uint32_t*>(&gcGlobal()->gameTime);
                workPtr->lightIntensityScale = lightIntensityScale;  // 40147c18 swc1 f21,116(s0)
                *reinterpret_cast<uint32_t*>(&workPtr->updateTime) = timeValue;
                workPtr->strength = strength;                // 40147c20 swc1 f20,16(s0)
                workPtr->lightRangeScale = lightRangeScale;  // 40147c28 swc1 f22,112(s0)
            }
        } else {
            // Effect already active, update parameters
            workPtr->strength = strength;
            *reinterpret_cast<uint32_t*>(&workPtr->updateTime) =
                *reinterpret_cast<uint32_t*>(&gcGlobal()->gameTime);  // game-seconds stamp (see above)
        }
    }
}

// Exact port of clearSlotResetOwner (PREVIEW GAMECORE 0x401480F8), unnamed FUN_401480f8
// Name invented: not in the binary
// UPGRADED: mods -- clearSlotResetOwner is hookable
// Particle emitter release callback (boot_particle_emitter a2 at 0x40146B4C); a0 = the emitter's
// a3, a PS2 address.  owner and owner+8 are read in delay slots (0x40148110, 0x40148128), so on
// every path; owner+0x18 takes gcGlobalVar+0x178 (0x40209178).
inline void clearSlotResetOwner(std::uint32_t slotAddr) {
    AOM_MOD_HOOK(clearSlotResetOwner, slotAddr);
    GlowEmitter* slot = ::kernel::ps2mem::ps2ptr<GlowEmitter>(slotAddr);
    const std::uint32_t ownerAddr = static_cast<std::uint32_t>(slot->owner);
    if (slot->emitterId != 0) {
        slot->state = 0;
        slot->emitterId = 0;
        slot->emitter = 0;
    }
    GlowSlot* owner = ::kernel::ps2mem::ps2ptr<GlowSlot>(ownerAddr);
    const std::uint32_t obj = owner->lightLws;
    const std::uint32_t saved = owner->slotIndex;
    if (obj != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(obj));
        owner->lightLws = 0;
    }
    for (int i = 0; i < 4; ++i) {
        if (owner->emitter1C[i].emitterId != 0)
            return;
    }
    owner->slotIndex = saved;
    owner->state = 0;
    owner->active = 0;
    reinterpret_cast<std::uint32_t&>(owner->strength) = 0;
    owner->curStrength = 0;
    reinterpret_cast<std::uint32_t&>(owner->updateTime) = *reinterpret_cast<std::uint32_t*>(&gcGlobal()->gameTime);
}

// Exact port of clearWeakpointHitEffectSlot (PREVIEW GAMECORE 0x401482D0), unnamed FUN_401482d0
// Name invented: not in the binary
// UPGRADED: mods -- clearWeakpointHitEffectSlot is hookable
// Particle emitter release callback (boot_particle_emitter a2 at 0x40147CFC); a0 = the
// boot_weakpoint_hit_effect slot, a PS2 address.
inline void clearWeakpointHitEffectSlot(std::uint32_t slotAddr) {
    AOM_MOD_HOOK(clearWeakpointHitEffectSlot, slotAddr);
    GlowEmitter* p = &::kernel::ps2mem::ps2ptr<GlowSlot>(slotAddr)->hitEmitter;
    if (p->emitterId != 0) {
        p->state = 0;
        p->emitterId = 0;
        p->emitter = 0;
    }
}

}  // namespace gamecore

#include "../horse/horse_common.h"
// === end transitional wrapper ===
