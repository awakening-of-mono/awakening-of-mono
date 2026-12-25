#ifndef AOM_PLAYER_SCRMOTION_HORSE_RE_H
#define AOM_PLAYER_SCRMOTION_HORSE_RE_H

#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

// ---------------------------------------------------------------------------
// In-TU callee forward-decls (exact EE-derived signatures).
// ---------------------------------------------------------------------------
extern "C" {
// MANAGER 0x4024CD00 — a0=character object, a1=ctrl-status value.
// MANAGER 0x4023A4B0 — a0=object; sw zero,0(a0).
void aom_ly_constructor_motion_ik_base(std::uintptr_t obj);
// MANAGER 0x402092A0 — f12=threshold, f13=param2, a0=ctrl (object+0x10).
void aom_ly_constructor_double_spring_interp_cntrl3D(float threshold, float param2, std::uintptr_t ctrl);
}

namespace gamecore {

void* GetSCRCharaAIWorkPtr(void* obj);  // 0x401872F0, gamecore/script/scr_chara_ai_work_ptr.h

// Exact port of SCRRequestMotionDirect (PREVIEW GAMECORE 0x4013CAF8):
// UPGRADED: mods -- SCRRequestMotionDirect is hookable
inline void SCRRequestMotionDirect(std::uintptr_t obj, std::uintptr_t motion) {
    AOM_MOD_HOOK(SCRRequestMotionDirect, obj, motion);
    if (motion == 0) {
        return;  // beq a1,zero
    }
    std::uint32_t status = reinterpret_cast<const ::gamecore::ScriptCtrlDef*>(motion)->statusBit;  // lw a1,4(a1)
    ::manager::CharaCtrlSetScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
                                            status);  // tail j 0x4024CD00
}

// Exact port of SCRPlayableCharaTurnDirectInput (RETAIL GAMECORE 0x40142478)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013C818 -- character class offsets
// UPGRADED: mods -- SCRPlayableCharaTurnDirectInput is hookable
inline void SCRPlayableCharaTurnDirectInput(std::uintptr_t obj, float turnAmount) {
    AOM_MOD_HOOK(SCRPlayableCharaTurnDirectInput, obj, turnAmount);
    ::manager::CharacterClass* cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    std::uint64_t flags = cc->controlDef.padButtonFlags;
    cc->controlDef.padStickX = turnAmount;
    flags |= ::manager::kCharaPadDirectInput;
    cc->controlDef.padButtonFlags = flags;
}

// Exact port of setHorseForceScriptKey (RETAIL GAMECORE 0x4015B930)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154D20 -- character work offsets (horse tail)
// UPGRADED: mods -- setHorseForceScriptKey is hookable
inline void setHorseForceScriptKey(std::uintptr_t obj, std::uintptr_t keyData) {
    AOM_MOD_HOOK(setHorseForceScriptKey, obj, keyData);
    std::uintptr_t aiWork = reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));
    if (keyData == 0) {
        return;
    }
    std::int32_t key =
        static_cast<std::int32_t>(reinterpret_cast<const ::gamecore::ScriptCtrlDef*>(keyData)->statusBit);
    std::uint64_t* flags = &reinterpret_cast<HorseWork*>(aiWork)->forceScriptKey;
    *flags |= (1ULL << (static_cast<std::uint32_t>(key) & 63));  // dsllv + or
}

}  // namespace gamecore

#endif  // AOM_PLAYER_SCRMOTION_HORSE_RE_H
