#pragma once
#include "../player_common_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../collision/boss_search_collision_effect_work_struct.h"

namespace manager {
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
}  // namespace manager

namespace gamecore {

// Exact port of SCRConditionWeaponHitAttr (RETAIL GAMECORE 0x402209B0)
// UPGRADED: mods -- SCRConditionWeaponHitAttr is hookable
inline int SCRConditionWeaponHitAttr(void* scriptObj, void* a1, void* a2, void* a3,
                                     uint64_t attrMask,        // t0 -> s1
                                     uint64_t expectedAttr) {  // t1 -> s0, all 64 bits (daddu, beq, xor)
    AOM_MOD_HOOK(SCRConditionWeaponHitAttr, scriptObj, a1, a2, a3, attrMask, expectedAttr);
    ::gamecore::SCRDataCtrlWork* work = ::gamecore::getSCRDataCtrlWork(scriptObj);

    // 402209dc / 402209fc `lw a0,16504(v0)`, loaded in each jal's delay slot as getPlayerWeaponHitAttr's
    // a0, which that callee forwards to GetSCRCharaAIWorkPtr.
    uint64_t hitAttr = ::gamecore::getPlayerWeaponHitAttr(work->playerObj.addr);

    // 402209c8: expected == -1 takes the mirror path, which returns "any bit set".
    if (expectedAttr == ~uint64_t{0}) {
        uint64_t masked = hitAttr & attrMask;
        return (masked != 0) ? 1 : 0;  // 40220a04 sltu v0,zero,v0
    }

    uint64_t masked = hitAttr & attrMask;
    return (masked == expectedAttr) ? 1 : 0;  // 402209e4 xor v0,s0,v0; 402209ec sltiu v0,v0,1
}

// Exact port of smoothEffectAlpha (PREVIEW GAMECORE 0x401ACA08), unnamed FUN_401aca08
// Name invented: not in the binary
// UPGRADED: mods -- smoothEffectAlpha is hookable
//   The per-frame body of the "boss_search_collision_effect" script, called by
//   weaponFrameUpdateLoop below at 0x401acb90 (`jal 0x401aca08`, one argument, sect=1 local).
//
// UNRECOVERABLE: 0x401ACA08 HAS NO NAME IN THE BINARY, and `smoothEffectAlpha` is a CHOICE,
//   not a derived fact.  Exact lookup in all 13 XFF symbol tables under tools/ returns no
//   entry at this address; in the preview GAMECORE table it sits in the 0x29B0 gap between
//   bosslifebar_script (0x401AAAC0) and nico_swordstart (0x401AD470), 0x1F48 past the
//   symbol below it, so a "nearest symbol at or below" attribution is vacuous here.  Its one
//   caller reaches it through a sect=1 LOCAL relocation, which carries no symbol name, so
//   unlike this body's two callees (named by their imports' relocs) there is nothing left to
//   read.  Tie-breaker for keeping the spelling: every existing reference in the tree
//   already uses it.
inline std::uint32_t smoothEffectAlpha(std::uintptr_t work) {
    AOM_MOD_HOOK(smoothEffectAlpha, work);
    ::gamecore::BossSearchCollisionEffectWork* const ew =
        reinterpret_cast<::gamecore::BossSearchCollisionEffectWork*>(work);
    bool settled = false;  // 0x401aca1c daddu s4,zero,zero

    // 0x401aca50-5c + the ldl/ldr (sp+0x17..0x10) / sdl/sdr (sp+0x07..0x00) pair: the
    // two loaded sheet words are spilled at sp+0x10/0x14 and copied down to sp+0/sp+4;
    // s3 (0x401acad0 daddu s3,sp,zero) then walks sp+0, sp+4 — one word per iteration.
    const std::uintptr_t sheetCursor[2] = {
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION_SUB")),  // sp+0x10 -> sp+0
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION")),  // sp+0x14 -> sp+4
    };

    const float rate = collisionGlowSpeed();  // 0x401aca3c
    const float f3 = 0.0f;                    // 0x401aca48 mtc1 zero,f3
    float alpha = ew->alpha;                  // 0x401aca40 current
    const float targetAlpha = ew->fade;       // 0x401aca44 target

    float alphaStep = (targetAlpha - alpha) * rate;
    alpha = alpha + alphaStep;
    const float overshoot = alpha - targetAlpha;

    // 0x401aca84 `swc1 f1,8(s1)` is the delay slot of a plain BC1F (0x45000009 has rt=0 ->
    // nd=0, NOT branch-likely), so the advanced value is stored on BOTH arms.
    ew->alpha = alpha;
    if (overshoot < f3) {  // 0x401aca7c/80 c.olt.s f2,f3 ; bc1f
        // 0x401aca98 is 0x4503000A -> rt=3 -> nd=1,tf=1 = BC1TL: the delay slot
        // `swc1 f4,8(s1)` is NULLIFIED when the branch is not taken, so the snap-to-target
        // happens ONLY inside tolerance.  at = 0xBC23D70A = -(float)0.01 exactly.
        if (-0.01f < overshoot) {
            ew->alpha = targetAlpha;  // 0x401aca9c (BC1TL delay slot)
            settled = true;           // 0x401acac4 addiu s4,zero,1
        }
        // not taken -> 0x401acaa0 `beq zero,zero,0x401acac8` jumps PAST the s4 = 1.
    } else {                          // 0x401acaa8
        if (overshoot < 0.01f) {      // 0x401acab4 c.olt.s f2,f0 ; bc1f (plain)
            ew->alpha = targetAlpha;  // 0x401acac0
            settled = true;           // 0x401acac4
        }
    }

    const float f20 = 1.0f;  // 0x401acac8/cc
    // 0x401acad4 s0 = s1+96 ; 0x401acad8 s2 = 1 ; 0x401acb18 bgez s2 with the
    // `addiu s0,s0,8` delay slot -> exactly two iterations, cursor +4 each.
    std::uint32_t* slot = &ew->emitters[0].emitterId;
    for (std::int32_t slotsLeft = 1, i = 0; slotsLeft >= 0; --slotsLeft, ++i, slot += 2) {
        if (slot[0] == 0)
            continue;
        // 0x401acaec-f8  a0 = *(s0+4) + 0xD0 ; a1 = s1+0x10
        ::manager::CopyGeometryPointer(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                           static_cast<std::uint32_t>(static_cast<std::uintptr_t>(slot[1]) + 0xD0)),
                                       &ew->hitGeometry);
        // 0x401acafc-0c  f12 = f20 - *(float*)(s1+8) ; a0 = *(s3) ; a1 = *(s0)
        ::manager::set_npe_blend_ratio_particle_emitter(f20 - ew->alpha, sheetCursor[i], slot[0]);
    }

    return settled;  // 0x401acb20 daddu v0,s4,zero
}

// Exact port of weaponFrameUpdateLoop (PREVIEW GAMECORE 0x401ACB48), unnamed FUN_401acb48
// Name invented: not in the binary
// UPGRADED: mods -- weaponFrameUpdateLoop is hookable
// The fiber computeScalarLerpNormalizeChain spawns (0x401ACF74 gcCreateScriptObj, tag
// "boss_search_collision_effect"); a0 is its .bss work block. gcGlobalVar+0x178 is re-read on
// every pass.
inline void weaponFrameUpdateLoop(std::uint32_t workAddr) {
    AOM_MOD_HOOK(weaponFrameUpdateLoop, workAddr);
    using ::kernel::ps2mem::ps2ptr;
    ::gamecore::BossSearchCollisionEffectWork* const w = ps2ptr<::gamecore::BossSearchCollisionEffectWork>(workAddr);
    std::int32_t& active = reinterpret_cast<std::int32_t&>(w->active);
    float& fade = w->fade;
    float& stamp = w->stamp;

    stamp = gcGlobal()->gameTime;  // 0x401ACB80
    if (active != 0) {
        do {
            if (smoothEffectAlpha(reinterpret_cast<std::uintptr_t>(w)) == 0) {  // 0x401ACB90
                stamp = gcGlobal()->gameTime;                                   // 0x401ACBD8
            } else if (fade == 0.0f) {                                          // 0x401ACBA4 c.eq.s
                active = 0;                                                     // 0x401ACBB4
            } else if (collisionGlowTime() < gcGlobal()->gameTime - stamp) {    // 0x401ACBC4
                fade = 0.0f;                                                    // 0x401ACBCC
            }
            scrRun();  // 0x401ACBDC
        } while (active != 0);
    }

    const std::uint64_t sheets[2] = {
        // sp+0 / sp+4
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION_SUB")),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION")),
    };
    std::uint32_t* slot = &w->emitters[0].emitterId;
    for (int i = 0; i < 2; ++i, slot += 2) {  // 0x401ACC28..70
        if (slot[0] == 0)
            continue;
        const std::uint64_t id = ::manager::get_particle_effect_id_from_sheet(sheets[i]);
        if (::manager::is_loop_particle(reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(id))) == 0)
            continue;  // 0x401ACC3C
        ::manager::end_particle_emitter(
            static_cast<std::int32_t>(::manager::get_particle_effect_id_from_sheet(sheets[i])),
            static_cast<std::int32_t>(slot[0]), 0);  // 0x401ACC5C
    }

    active = 0;  // 0x401ACC74
    fade = 0.0f;
    w->alpha = 0.0f;
    stamp = gcGlobal()->gameTime;  // 0x401ACC90
    slot = &w->emitters[0].emitterId;
    for (int i = 0; i < 2; ++i, slot += 2) {  // 0x401ACC98..B0
        slot[0] = 0;
        slot[1] = 0;
    }
}

}  // namespace gamecore
