#pragma once
#include <cstdint>
#include "../../manager/particle/particle_effect_struct.h"

namespace gamecore {

// The gamecore:: definition init_weakpoint_effect's callers demand lives here.

// initNicoEntity: concrete void(int*,long) signature (Ghidra typed it variadic).
#ifndef initNicoEntity_DECLARED
#define initNicoEntity_DECLARED
void initNicoEntity(int* obj, std::int32_t flag);
#endif
// The 8x0x78 weakpoint slot block: anonymous GAMECORE .bss (XFF sym_idx=4, sect=11), addend
// 0x6700 on both bodies below -- NOBITS base 0x4020FA00 + 0x6700 = 0x40216100.

// Exact port of reset_weakpoint_effect_slots (PREVIEW GAMECORE 0x40146848)
// the weakpoint-slot reset/re-seed pass.
// UPGRADED: mods -- reset_weakpoint_effect_slots is hookable
void reset_weakpoint_effect_slots() {                // 0x40146848
    AOM_MOD_HOOK(reset_weakpoint_effect_slots);
    GlowSlot* slotBase = glowSlots();                // .bss+0x6700
    for (int slotIdx = 0; slotIdx < 8; ++slotIdx) {  // t2 = 0..7, t0 += 0x78
        GlowSlot* slot = slotBase + slotIdx;         // t0
        GlowEmitter* subArray = slot->emitter1C;     // a2 (advances +0x10)
        for (int e = 3; e >= 0; --e) {               // t1 = 3..0
            if (subArray->emitterId != 0) {          // beql v0,zero
                subArray->emitterId = 0;
                subArray->emitter = 0;
                subArray->state = 0;  // a2[0/4/8]
            }
            slot->lightLws = 0;                         // sw zero,108(t0)
            bool anyActive = false;                     // 4-entry scan @ slot+0x1c
            const GlowEmitter* scan = slot->emitter1C;  // a0
            for (int s = 0; s < 4; ++s) {               // a3 = 0..3
                if (scan->emitterId != 0) {
                    anyActive = true;
                    break;
                }  // bne v0,zero -> skip
                ++scan;
            }
            if (!anyActive) {                                      // all four zero
                slot->state = 0;                                   // sw zero,4(a1)
                slot->updateTime = gcGlobal()->gameTime;           // swc1 f0,24(a1), gcGlobalVar+0x178
                slot->slotIndex = static_cast<uint32_t>(slotIdx);  // sw t2,8(a1)
                slot->active = 0;
                *reinterpret_cast<uint32_t*>(&slot->strength) = 0;
                slot->curStrength = 0;  // sw zero,12/16/20(a1)
            }
            ++subArray;  // a2 += 0x10
        }
    }
}

// Exact port of init_weakpoint_effect (PREVIEW GAMECORE 0x40147D38).
// UPGRADED: mods -- init_weakpoint_effect is hookable
void init_weakpoint_effect() {  // 0x40147D38
    AOM_MOD_HOOK(init_weakpoint_effect);
    GlowSlot* slot = glowSlots();  // s0 = .bss+0x6700

    for (int slotsLeft = 7; slotsLeft >= 0; --slotsLeft, ++slot) {  // s1 = 7..0, s0 += 0x78
        initNicoEntity(reinterpret_cast<int*>(slot), 1);            // 40147d84 jal 0x40146ba8

        const uint32_t sheet[2] = {
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_CONTACT")),
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_CONTACT"))};

        if (slot->hitEmitter.emitterId == 0)
            continue;  // 40147db4 beq v0,zero

        ::manager::SetGeometryPointerGlobalState(
            &reinterpret_cast<::manager::ParticleEmitter*>(  // 40147dc0 jal 0x400ac800
                 static_cast<uintptr_t>(static_cast<uint32_t>(slot->hitEmitter.emitter)))
                 ->geometryPointer,
            reinterpret_cast<const uint32_t*>(::ZeroPoint),            // a1 = reloc name='ZeroPoint'
            reinterpret_cast<const uint32_t*>(::IdentityQuaternion));  // a2 = reloc name='IdentityQuaternion'

        int h0 = ::manager::get_particle_effect_id_from_sheet(  // 40147dd4 jal 0x400b9320
            static_cast<int>(sheet[slot->effectType]));
        ::manager::stop_particle_emitter_geometry_pointer_reference(  // 40147de0 jal 0x400b90d8
            h0, slot->hitEmitter.emitterId);

        int h1 = ::manager::get_particle_effect_id_from_sheet(               // 40147df4 jal 0x400b9320
            static_cast<int>(sheet[slot->effectType]));                      // re-read: 40147de8 lw v1,0(s0)
        ::manager::end_particle_emitter(h1, slot->hitEmitter.emitterId, 0);  // 40147e04 jal 0x400b91b0

        slot->hitEmitter.state = 3;                                                    // 40147e0c sw s2,100(s0)
        slot->hitEmitter.owner = static_cast<int>(reinterpret_cast<uintptr_t>(slot));  // 40147e10 sw s0,104(s0)
    }

    reset_weakpoint_effect_slots();  // 40147e20 jal 0x40146848
    weakpointEffectEnable() = 1;     // 40147e50 sw v0,-24580(v1)
}

// Exact port of end_weakpoint_effect (RETAIL GAMECORE 0x4014DBC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40147E98 -- returns at once unless the active flag is set
// UPGRADED: mods -- end_weakpoint_effect is hookable
// init_weakpoint_effect's slot loop without the reset pass, then the active flag cleared.
void end_weakpoint_effect() {
    AOM_MOD_HOOK(end_weakpoint_effect);
    if (weakpointEffectEnable() == 0)
        return;
    GlowSlot* slot = glowSlots();  // s0 = .bss+0x6700

    for (int slotsLeft = 7; slotsLeft >= 0; --slotsLeft, ++slot) {  // s1 = 7..0, s0 += 0x78
        initNicoEntity(reinterpret_cast<int*>(slot), 1);            // 40147ee4 jal 0x40146ba8

        const uint32_t sheet[2] = {::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                       "SParticleSheetData_S_WEAKNESS_CONTACT")),  // 40147ef0 lw v0,0(s6)
                                   ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                       "SParticleSheetData_S_TRIGGER_CONTACT"))};  // 40147ef4 lw v1,0(s5)

        if (slot->hitEmitter.emitterId == 0)
            continue;  // 40147f14 beq v0,zero

        ::manager::SetGeometryPointerGlobalState(
            &reinterpret_cast<::manager::ParticleEmitter*>(  // 40147f20 jal 0x400ac800
                 static_cast<uintptr_t>(static_cast<uint32_t>(slot->hitEmitter.emitter)))
                 ->geometryPointer,
            reinterpret_cast<const uint32_t*>(::ZeroPoint), reinterpret_cast<const uint32_t*>(::IdentityQuaternion));

        int h0 = ::manager::get_particle_effect_id_from_sheet(  // 40147f34 jal 0x400b9320
            static_cast<int>(sheet[slot->effectType]));
        ::manager::stop_particle_emitter_geometry_pointer_reference(  // 40147f40 jal 0x400b90d8
            h0, slot->hitEmitter.emitterId);

        int h1 = ::manager::get_particle_effect_id_from_sheet(  // 40147f54 jal 0x400b9320
            static_cast<int>(sheet[slot->effectType]));
        ::manager::end_particle_emitter(h1, slot->hitEmitter.emitterId, 0);  // 40147f64 jal 0x400b91b0

        slot->hitEmitter.state = 3;                                                    // 40147f6c sw s2,100(s0)
        slot->hitEmitter.owner = static_cast<int>(reinterpret_cast<uintptr_t>(slot));  // 40147f70 sw s0,104(s0)
    }

    weakpointEffectEnable() = 0;  // 40147fa4 sw zero,-24580(v0)
}

// Exact port of initNicoEntity (PREVIEW GAMECORE 0x40146ba8), unnamed FUN_40146ba8 — initNicoEntity. 4-iteration loop
// Name invented: not in the binary
// UPGRADED: mods -- initNicoEntity is hookable

void initNicoEntity(int* obj, std::int32_t flag) {  // 0x40146ba8
    AOM_MOD_HOOK(initNicoEntity, obj, flag);
    int* rec = obj + 7;  // 40146c00 addiu s0,s1,28
    const uint32_t sheet[8] = {
        // sp+0 .. sp+28
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_BASE")),  // 40146bac/bd8 -> sp+0
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_PARTICLE")),  // 40146bb0/be0 -> sp+4
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_FLARE")),  // 40146bb4/be4 -> sp+8
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS")),  // 40146bb8/bf8 -> sp+12
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_BASE")),  // 40146bbc/be8 -> sp+16
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_PARTICLE")),  // 40146bc0/bec -> sp+20
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_FLARE")),  // 40146bc4/bf0 -> sp+24
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER")),  // 40146bc8/bf4 -> sp+28
    };
    for (int emitterIdx = 0; emitterIdx < 4; ++emitterIdx, rec += 4) {  // s2 = 0..3, s0 += 0x10
        if (rec[0] == 0)
            continue;                                       // 40146c8c beql v0,zero
        uint32_t effectIdx = sheet[*obj * 4 + emitterIdx];  // 40146cac..cc4 (= cd4..cec)
        if (flag != 0) {                                    // 40146c94 beq s3,zero
            ::manager::SetGeometryPointerGlobalState(
                &reinterpret_cast<::manager::ParticleEmitter*>(  // 40146ca4 jal 0x400ac800
                     static_cast<uintptr_t>(static_cast<uint32_t>(rec[1])))
                     ->geometryPointer,
                reinterpret_cast<const uint32_t*>(::ZeroPoint),            // a1 = reloc name='ZeroPoint'
                reinterpret_cast<const uint32_t*>(::IdentityQuaternion));  // a2 = reloc name='IdentityQuaternion'
            int h0 = ::manager::get_particle_effect_id_from_sheet(static_cast<int>(effectIdx));  // 40146cc0
            ::manager::stop_particle_emitter_geometry_pointer_reference(h0, rec[0]);             // 40146ccc
        }
        int h1 = ::manager::get_particle_effect_id_from_sheet(static_cast<int>(effectIdx));  // 40146ce8
        ::manager::end_particle_emitter(h1, rec[0], 0);                                      // 40146cf8
        rec[2] = 3;                                                                          // 40146d00 sw s4,8(s0)
        rec[3] = static_cast<int>(reinterpret_cast<uintptr_t>(obj));                         // 40146d04 sw s1,12(s0)
    }
}

}  // namespace gamecore
