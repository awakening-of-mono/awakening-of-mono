#pragma once
#include "player_loop_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
extern void end_nico_sight_on(int sightWorkPtr);  // nico/sight_on.h
void* GetSCRCharaAIWorkPtr(void* obj);

namespace player_start_re {

// Exact port of updatePlayerStruggle (RETAIL GAMECORE 0x40174268)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016C670 -- character class / work offsets; the struggle weight and limit are +0x44 / +0x48 of the work's parameter block
// UPGRADED: mods -- updatePlayerStruggle is hookable
inline void updatePlayerStruggle(std::uint32_t aiworkRaw) {
    AOM_MOD_HOOK(updatePlayerStruggle, aiworkRaw);
    ::gamecore::PlayerWork* const aiwork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiworkRaw);
    using ::kernel::ps2mem::ps2ptr;
    namespace L = plh_link;
    const std::uint64_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    float aimX = 0.0f, aimZ = 0.0f;
    L::GAMEUTIL_get_1p_left_analog_input(&aimX, &aimZ);  // sp+0, sp+4

    std::uint32_t faintMode = resolveImport("ControlMode_PLAYER_FAINT");
    std::uint32_t faintVal = faintMode ? rd32(faintMode) : 0;  // *(ControlMode_PLAYER_FAINT)
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));

    if (faintVal != cc->controlMode) {  // not fainting -> reset
        aiwork->struggleAimX = aimX;
        aiwork->struggleAimZ = aimZ;
        aiwork->struggleCount = 0;
        reinterpret_cast<std::int32_t&>(aiwork->struggleAccum) = 0;
        return;
    }

    // X flick: opposite sign to last-X and |X| > 0.7
    if (aimX * aiwork->struggleAimX <= 0.0f && std::fabs(aimX) > 0.7f) {  // 0x3f333333
        aiwork->struggleCount += 1;
        aiwork->struggleAimX = aimX;
        aiwork->struggleAimZ = aimZ;
    }
    // Z flick: opposite sign to last-Z and |Z| > 0.7
    if (aiwork->struggleAimZ * aimZ <= 0.0f && std::fabs(aimZ) > 0.7f) {
        aiwork->struggleCount += 1;
        aiwork->struggleAimX = aimX;
        aiwork->struggleAimZ = aimZ;
    }

    // Face buttons: *(padManagerData+8); the decoded operand is the stale import.
    const std::uint32_t pad = ::manager::padManagerData()->state.pressed;
    if (pad & ::kernel::kIosPadCross)
        aiwork->struggleCount += 1;
    if (pad & ::kernel::kIosPadTriangle)
        aiwork->struggleCount += 1;
    if (pad & ::kernel::kIosPadSquare)
        aiwork->struggleCount += 1;
    if (pad & ::kernel::kIosPadCircle)
        aiwork->struggleCount += 1;

    // Decay accumulate: aiwork[0x118] += *(f)(gcGlobalVar+0x180).
    // (The counter is NOT folded into the stored accumulator — only into the
    //  compare temp below.)
    const float gv180 = gcGlobal()->gameDelta;
    const float counterF = static_cast<float>(aiwork->struggleCount);
    aiwork->struggleAccum = aiwork->struggleAccum + gv180;

    ::gamecore::PlayerEditWorkInitData* pd = aiwork->editWorkInitData.get();
    float w = pd->playerInputCntTime;  // f2
    float lim = pd->playerFaintTime;   // f3
    float cmp = aiwork->struggleAccum + counterF * w;
    if (!(lim < cmp)) {  // bc1t (lim<cmp) -> skip; else fire
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRPlayerFaintLoop",
                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));  // *(*def+4)
    }
}

// Exact port of handleWeaponSelectionChange (RETAIL GAMECORE 0x401746E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016CAE8 -- obj arrives in a0; a weapon change ends a running sight-on; character work and gcGlobalVar offsets
// UPGRADED: mods -- handleWeaponSelectionChange is hookable
inline void handleWeaponSelectionChange(std::uint64_t obj, std::uint32_t aiwork) {
    AOM_MOD_HOOK(handleWeaponSelectionChange, obj, aiwork);
    ::gamecore::PlayerWork* const aiworkObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiwork);
    namespace L = plh_link;
    const std::uintptr_t ac = reinterpret_cast<std::uintptr_t>(
        ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    std::uint32_t changeList = resolveImport("SH_WeaponChangeMotList2DEFAULT");

    if (L::chkMotionList(::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(ac))
                             ->curAnimation.addr,
                         changeList) == 0) {  // 0x4016cb2c not in change motion
        aiworkObj->weaponChangeIconMax = 0;
        ::manager::CharacterClass* cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        std::int8_t gate = cc->motionShifted;  // lb +0x35c
        if (gate != 0 &&
            L::chkMotionList(static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(
                                                            static_cast<std::uint32_t>(ac))
                                                            ->lastMotion),
                             changeList) != 0 &&
            L::chkMotionList(::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(ac))
                                 ->curAnimation.addr,
                             changeList) == 0) {
            std::uint32_t oldW = static_cast<std::uint32_t>(aiworkObj->weaponType);   // a1 = old aiwork[0x70]
            aiworkObj->weaponType = static_cast<std::int32_t>(aiworkObj->weaponSet);  // aiwork[0x70] = aiwork[0x7c]
            L::clearLWSAndSetupWeapon(static_cast<std::uint32_t>(obj), oldW);         // tail j 0x40170370
        }
        return;
    }
    if (aiworkObj->weaponChangeIconMax != 0)
        return;  // 0x4016cb38 already handled

    const std::uint32_t pad = ::manager::padManagerData()->state.pressed;
    bool changed = false;
    std::uint32_t nextBit =
        rd32(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerControlButtonContext[1])));
    const std::uint32_t sightOn = aiwork + offsetof(::gamecore::PlayerWork, sightOn190);
    if (pad & (1u << (nextBit & 31))) {
        if (L::is_doing_nico_sight_on(sightOn) == 1)
            ::gamecore::end_nico_sight_on(static_cast<int>(sightOn));
        aiworkObj->weaponSet =
            static_cast<std::uint32_t>(L::selectWeaponNext(static_cast<std::int32_t>(aiworkObj->weaponSet)));
        changed = true;
    } else {
        std::uint32_t prevBit = rd32(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerControlButtonContext[0])));
        if (pad & (1u << (prevBit & 31))) {
            if (L::is_doing_nico_sight_on(sightOn) == 1)
                ::gamecore::end_nico_sight_on(static_cast<int>(sightOn));
            aiworkObj->weaponSet =
                static_cast<std::uint32_t>(L::selectWeaponBefore(static_cast<std::int32_t>(aiworkObj->weaponSet)));
            changed = true;
        }
    }

    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)),
        importedRecordField("ScriptCtrlDef_SCRPlayerWeaponChangeExec", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    if (changed) {
        std::uint32_t seExport = resolveImport("SeList_cursor");
        std::uint32_t seId = seExport ? rd32(seExport) : 0;  // a0 = *(SeList_cursor)
        L::sePlaySystemSound(seId);                          // tail j sePlaySystemSound
    }
}

// Exact port of afterMotOrientWeaponSelectionChange (RETAIL GAMECORE 0x4017A450)
// Name invented: not in the binary
// UPGRADED: mods -- afterMotOrientWeaponSelectionChange is hookable
inline void afterMotOrientWeaponSelectionChange(std::int32_t obj) {
    AOM_MOD_HOOK(afterMotOrientWeaponSelectionChange, obj);
    const std::uint32_t aiwork = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)))));
    handleWeaponSelectionChange(static_cast<std::uint64_t>(obj), aiwork);
}
}  // namespace player_start_re
}  // namespace gamecore
