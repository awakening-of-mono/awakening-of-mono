#pragma once
#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"
#include "../script/character_work_struct.h"

namespace manager {
// MANAGER 0x4023B2B0 (reloc vaddr=0x40172074 sym_idx=1 name='begin_motion_ik_interest').
struct MotionIkInterest;
void begin_motion_ik_interest(::manager::MotionIkInterest* ik);
// MANAGER 0x4023AAE8 (reloc vaddr=0x401720b0 sym_idx=842 name='doit_motion_ik_interest').
void doit_motion_ik_interest(::manager::MotionIkInterest* ik, uint8_t* a1State, uint8_t* param3, float threshold);
}

extern "C" inline float GetWeaponRange();  // GAMECORE 0x401B4A18

namespace gamecore {

inline uint32_t getWeaponAimTargetPos(std::uintptr_t outPos, int param2, uint64_t param3);

inline uint16_t getObjectType3Flags(int32_t objHandle);

// Exact port of getCurWeapon (PREVIEW GAMECORE 0x40170CD0)
// UPGRADED: mods -- getCurWeapon is hookable
inline std::int32_t getCurWeapon(void* playerObj) {
    AOM_MOD_HOOK(getCurWeapon, playerObj);
    ::gamecore::PlayerWork* aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(playerObj))));  // 0x40170cd8
    return aiWork->weaponType;  // 0x40170ce0  lw v0,112(v0)
}

// Exact port of nico_playerSetAttentionHeadActFlag (RETAIL GAMECORE 0x40179560)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170A48 -- character work offsets
// UPGRADED: mods -- nico_playerSetAttentionHeadActFlag is hookable
inline void nico_playerSetAttentionHeadActFlag(void* playerObj, uint32_t actFlag) {
    AOM_MOD_HOOK(nico_playerSetAttentionHeadActFlag, playerObj, actFlag);
    // a0 is playerObj: 0x40170a5c `jal GAMEUTIL_is_player_obj` has delay slot
    // 0x40170a60 `daddu s1,a1,zero` (it saves a1, leaving a0 = playerObj intact), and the same
    // value goes to GetSCRCharaAIWorkPtr at 0x40170a6c `daddu a0,s0,zero`.
    std::int32_t isPlayer =
        GAMEUTIL_is_player_obj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj)));
    if (isPlayer == 1) {
        ::gamecore::PlayerWork* aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(playerObj))));
        aiWork->attentionHeadActFlag = actFlag;
    }
}

// Exact port of nico_playerActForseStandReset (PREVIEW GAMECORE 0x40170B40).
// UPGRADED: mods -- nico_playerActForseStandReset is hookable
//
// UNRECOVERABLE: the ARITY of GAMEUTIL_is_player_obj. PS2 EABI draws GPR and FP argument
// registers from INDEPENDENT pools, so it takes either zero or one GPR argument, and both
// compile to the same binary. The delay slot at 0x40170B50 reads `daddu s0,a0,zero` — it
// copies a0 without clobbering it, so a0 is still live at the jal. That is evidence FOR
// the argument, not against it. The 1-arg declarations (horse/horse_common_decls.h) were right
// and the 0-arg ones were the defect. TIE-BREAKER: this function and its caller agree:
// both pass playerObj.
inline int nico_playerActForseStandReset(void* playerObj) {
    AOM_MOD_HOOK(nico_playerActForseStandReset, playerObj);
    if (GAMEUTIL_is_player_obj(  // 40170b4c jal
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj))) != 1)
        return 0;  // 40170b58 bne
    const uint32_t e = player_start_re::resolveImport("ScriptCtrlDef_SCRPlayerForceStand");
    SCRRequestMotionDirect(static_cast<std::uintptr_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj))),
                           static_cast<std::uintptr_t>(e ? player_start_re::rd32(e) : 0u));  // 40170b64 / b68
    ::CancelSwordEffect();  // 40170b6c -- the extern "C" faithful body for 0x401AD8B0
                            // (sword_effect.h); fully qualified so it
                            // cannot bind to a namespaced same-named wrapper.
    return 1;               // 40170b78
}

// Exact port of nico_playerBeginHoistSword (RETAIL GAMECORE 0x401796B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170B98 -- character work offsets
// UPGRADED: mods -- nico_playerBeginHoistSword is hookable
inline void nico_playerBeginHoistSword(void* playerObj) {
    AOM_MOD_HOOK(nico_playerBeginHoistSword, playerObj);
    int aiWorkAddr = static_cast<int>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(playerObj)));  // 0x40170bb4
    void* aiWorkPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(aiWorkAddr));  // 0x40170bbc daddu s1,v0
    player_start_re::configureSightControlParams(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj)),
        static_cast<uint32_t>(static_cast<std::uintptr_t>(static_cast<uint32_t>(aiWorkAddr))));
    float weaponRange = ::GetWeaponRange();
    begin_nico_sight_on(weaponRange,
                        static_cast<uint32_t>(static_cast<std::uintptr_t>(static_cast<uint32_t>(aiWorkAddr))) +
                            static_cast<int>(offsetof(::gamecore::PlayerWork, sightOn190)),
                        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(playerObj)),
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                            &gcGlobal()->worldColiGroup)));  // reloc 0x40170ba8 -> gcGlobalVar
}

// Exact port of nico_returnPlayerRidingFlag (RETAIL GAMECORE 0x401798C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170D90 -- character work offsets
// UPGRADED: mods -- nico_returnPlayerRidingFlag is hookable
inline int32_t nico_returnPlayerRidingFlag(void* playerObj) {
    AOM_MOD_HOOK(nico_returnPlayerRidingFlag, playerObj);
    ::gamecore::PlayerWork* aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(playerObj))));
    return aiWork->ridingFlag;
}

// Exact port of nico_playerIK_attention_chest (RETAIL GAMECORE 0x4017B1B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172010 -- character work offsets
// UPGRADED: mods -- nico_playerIK_attention_chest is hookable
inline void nico_playerIK_attention_chest(uint64_t nicoObj) {
    AOM_MOD_HOOK(nico_playerIK_attention_chest, nicoObj);
    uint32_t playerObj = *reinterpret_cast<uint32_t*>(nicoObj);

    int64_t objType3 =
        static_cast<int64_t>(getObjectType3Flags(static_cast<int32_t>(playerObj)));  // 0x40172030 -> 0x401730E8

    uint64_t aiWork = static_cast<uint64_t>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(playerObj))));
    int ikInterest = static_cast<int>(aiWork) + static_cast<int>(offsetof(::gamecore::PlayerWork, attentionChest));

    // The sp+0 slot is ONE 16-byte cell, not four independent locals: 0x4017209c `sq v1,0(sp)`
    // writes all 16 bytes at once and 0x401720b4 passes `sp` itself as a2. Made an array so the
    // 16-byte extent is real rather than an assumption about adjacent locals' layout.
    uint32_t aimTargetPos[4] = {0, 0, 0, 0};

    bool tookBeginPath = false;
    if (objType3 == 2) {
        const int64_t aimFound = static_cast<int64_t>(
            getWeaponAimTargetPos(reinterpret_cast<std::uintptr_t>(aimTargetPos), static_cast<int>(aiWork),
                                  static_cast<uint64_t>(playerObj)));  // 0x40172060 -> 0x40173118
        if (aimFound == 1) {
            ::manager::begin_motion_ik_interest(
                reinterpret_cast<::manager::MotionIkInterest*>(static_cast<std::uintptr_t>(ikInterest)));  // 0x4023B2B0
            tookBeginPath = true;
        }
    }

    if (!tookBeginPath) {
        ::manager::request_end_motion_ik_interest(ikInterest);  // 0x4023B340

        const uint32_t* zeroPoint = reinterpret_cast<const uint32_t*>(::ZeroPoint);
        aimTargetPos[0] = zeroPoint[0];  // 0.0f
        aimTargetPos[1] = zeroPoint[1];  // 0.0f
        aimTargetPos[2] = zeroPoint[2];  // 0.0f
        aimTargetPos[3] = zeroPoint[3];  // 1.0f  (w = 1 => a POINT)
    }

    // UNRECOVERABLE: the ORDER of the f12 float relative to the three GPR arguments. PS2 EABI
    // draws GPR and FP argument registers from independent pools, so
    // `f(float, int, uint64_t, void*)` and `f(int, uint64_t, void*, float)` compile to
    // byte-identical PS2 code; no disassembly can distinguish them. The GPR order among themselves
    // IS recovered (a0, a1, a2 above) — only the float's position is undecidable.
    // CHOICE: keep the float FIRST. Tie-breaker: the only other in-tree call site of THIS callee,
    // player/player_control.h:209, already writes it first, and the sole declaration in scope is
    // arity 0 so it constrains nothing — float-first is therefore the spelling under which every
    // call site of doit_motion_ik_interest agrees. The pools are NOT independent on x64, so do not
    // change it here without changing that site in the same edit.
    // ✅ TIE-BREAKER RE-AUDITED 2026-08-11 (wave 20) AND IT IS SOUND: a tie-breaker citing a
    // DIFFERENT function's call sites is itself a defect (corrected twice in this campaign), so the
    // cited line was re-read. player/player_control.h:211 is
    //   `doit_motion_ik_interest(uRam40100210, ikInterest, nicoObj, &aimTargetPos);`
    // — a call site of THIS callee, with the float-position argument first. Nothing outside
    // doit_motion_ik_interest's own call graph is used to settle the order.
    // ⚠ BUT THE CITED SITE'S VALUE IS WRONG WHERE THIS ONE'S IS RIGHT — flagged so the coming
    // harmonisation goes in the correct direction. That site's first argument is spelled
    // `uRam40100210`, the BARE-MODULE-BASE artifact (GAMECORE base 0x40100000 + gcGlobalVar's
    // sym.addr 0x210) — the very defect that was fixed HERE on 2026-08-10 by taking this site's own
    // relocation (vaddr=0x401720a8 R_MIPS_LO16 sym_idx=449 name='gcGlobalVar' truetarget=0x40209180,
    // instruction `lwc1 f12,-28288(v0)` with v0 = 0x40210000). The ORDER is what the tie-breaker
    // borrows from player_control.h:211; its ADDRESS must NOT be borrowed. When the two sites are
    // brought into one edit, player_control.h:211 moves to 0x40209180 — resolved from its OWN
    // relocation, since the mapping of this family is PER SITE — and this site does not change.
    // Recorded in crossFileNeeded.
    // ✅ ARGUMENT TYPE FIX 2026-08-31 — mapped from the binary's register allocation
    // (comment :1371-1375): a0=ikInterest, a1=nicoObj, a2=&aimTargetPos, f12=*(float*)0x40209180.
    // The previous revision had the first arg dereferenced as a float value, while the
    // signature expects pointers in the first three positions.
    ::manager::doit_motion_ik_interest(
        reinterpret_cast<::manager::MotionIkInterest*>(static_cast<uintptr_t>(ikInterest)),
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(nicoObj)), reinterpret_cast<uint8_t*>(&aimTargetPos[0]),
        gcGlobal()->gameDelta);
}

void* nico_playerGetExpression(void* obj);        // 0x40170B00, player_aiwork_leaves.h
void* nico_playerGetExpressionChange(void* obj);  // 0x40170B20, player_aiwork_leaves.h

}  // namespace gamecore

#include "../horse/horse_common.h"
#include "player_common.h"
// === end transitional wrapper ===
