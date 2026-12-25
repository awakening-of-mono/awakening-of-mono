#pragma once

#include "../character/character_class_struct.h"

namespace manager {
// Exact port of CalcRootFitting (RETAIL MANAGER 0x402676A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40262150 -- root fitting is enabled by class-def bit 5, not a global
// UPGRADED: mods -- CalcRootFitting is hookable
// UNRECOVERABLE: the ORDER in which the three GPR arguments and the two FP
//   arguments appear in the C signature. The prologue (0x400B2150..0x400B2180)
//   captures a0/a1/a2 and f12/f13 and reads neither a3 nor t0, so the COUNTS are
//   derived; but PS2 EABI draws GPRs and FP registers from independent pools, so
//   f(u32,u32,u8*,float,float) and any interleaving of those five compile to
//   byte-identical PS2 code. CHOICE (not a derived fact): all three GPRs first,
//   then both floats. Tie-breaker: it is what every existing call site and
//   declaration already uses (get_chara_root_dynamics_subtree.h, link_bridges.h) — and the host pools are NOT independent, so every site
//   must agree with whichever order is chosen.
// ===========================================================================
void CalcRootFitting(std::uint32_t a, std::uint32_t b, std::uint8_t* obj, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(CalcRootFitting, a, b, obj, deltaTime, invDeltaTime);
    // jal 0x2419e0 GetCharacterClass(a0)
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(a)))));
    std::memset(&cc->suspensionRootDelta, 0, 4);
    const std::uint32_t shiftHead = static_cast<std::uint32_t>(cc->skeleton);
    std::uint8_t* flagAry = ::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(static_cast<std::uint32_t>(cc->expressionLocalHeightDiffs)));
    std::int32_t n = 0;  // daddu a0,zero
    if (shiftHead != 0)
        n = ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(shiftHead)->ikCount;  // lw a0,32(a1)
    // addiu a0,-1; beql a0,-1 skip; loop {*v1 = 0; v1 += 4}
    for (std::int32_t i = n - 1; i != -1; --i) {
        std::memset(flagAry, 0, 4);
        flagAry += 4;
    }
    const std::uint32_t classDef = cc->classDef;
    if (((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(classDef)->charFlags >> 5) & 1u) != 0) {
        // TAIL j 0x2617a0 (0x400b2204) — a0=s0, a1=s1, a2=s2, f12=f20, f13=f21,
        // i.e. all five incoming arguments pass straight through.  a3 is never
        // staged by this tail call and the worker never reads it, nor a2.
        terrainFitWorkDispatcher(static_cast<std::int32_t>(a), static_cast<std::int32_t>(b), deltaTime, invDeltaTime);
        return;
    }
    // else branch (0x400b2210): SECOND GetCharacterClass jal (faithful),
    // regularize, then TAIL j 0x10018 CopyMultiQuaternion (KERNEL) =
    // boneCnt 16-byte-quad copies (§C-verified inline form).
    ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(a)))));  // jal 0x2419e0
    const std::uint32_t matAry = cc2->snapNodeQuaternions;
    const std::int16_t boneCnt = cc2->layout.nbNodes;  // lh a1,436(s0)
    regularizeMatAry(
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(matAry))),
        boneCnt);  // jal 0x242ab8
    const std::uint32_t dst = static_cast<std::uint32_t>(cc2->fkNodeQuaternions);
    for (std::int32_t i = 0; i < boneCnt; ++i) {  // j 0x10018 (lq/sq)
        std::memcpy(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                        static_cast<std::uint32_t>(dst + static_cast<std::uint32_t>(i) * 16u)),
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(
                        static_cast<std::uint32_t>(matAry + static_cast<std::uint32_t>(i) * 16u)),
                    16);
    }
    // f12/f13 are live only on the root-fitting arm above (the tail call to the
    // worker); this arm is the `j 0x40010018` CopyMultiQuaternion tail, which the
    // binary reaches with f20/f21 already restored from the stack and unread.
}
}  // namespace manager
