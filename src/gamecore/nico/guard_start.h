#pragma once

#include "nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../boss/guard_work_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../stage/stage_layout_struct.h"

namespace manager {
inline void RequestCharacterMotionShiftFunc(void* obj, uint32_t callbackFunc);  // character_class_motion_direction.h
}

namespace gamecore {

// Exact port of nico_guardAStart (RETAIL GAMECORE 0x401553A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F6E0 -- guard work sized for the retail path work;
// the work is allocated from the new partition, not from the object
// UPGRADED: mods -- nico_guardAStart is hookable
inline void nico_guardAStart() {
    AOM_MOD_HOOK(nico_guardAStart);
    auto obj = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    auto work_size =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3ce3)));
    // GetScriptCharacterClass(uintptr_t) → void*; cast to uintptr_t for offset arithmetic
    ::manager::ScriptCharacterClass* aiwork =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(reinterpret_cast<void*>(obj)));
    aiwork->ownedMemory = static_cast<uint32_t>(work_size);
    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));
    aiwork = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(reinterpret_cast<void*>(obj)));
    // _SCRMallocAlign(void*, int, int) → void*
    std::uintptr_t allocated =
        reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(reinterpret_cast<void*>(work_size), 0x3cb0, 0x10));
    aiwork->aiWork.addr = static_cast<uint32_t>(allocated);
    std::uintptr_t path = allocated + 0x10;
    ::gamecore::UserPathWork* const pathObj = reinterpret_cast<::gamecore::UserPathWork*>(path);
    std::uintptr_t ctrl = allocated + 0x3c70;
    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    createUserPathWork(5.0f, 10.0f, obj, path, 0);  // f12=0x40a00000, f13=0x41200000
    uint8_t range[16]{};
    std::memset(range, 0, 0x10);
    *reinterpret_cast<uint32_t*>(range + 0xc) = 0x3f800000;
    // f12=0.0f, f13=0x3f000000, f14=0x40490fda (one ULP below float pi), f15=0x41200000.
    setAttainRangeData(0.0f, 0.5f, 3.1415925f, 10.0f, path, range);
    setCreateTempAttain(static_cast<intptr_t>(path), 0);
    std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    createHumanCtrlWork(obj, ctrl, reinterpret_cast<const ::manager::ScriptClassHeader*>(setup)->moveCtrlParamRef,
                        path);
    setAttainModePathWork(static_cast<std::intptr_t>(path), 0);
    setFollowModePathWork(pathObj, 1);
    _setExecBaseMoveWork(reinterpret_cast<void*>(ctrl), 1u);
    setUserPathMode(path, kUserPathModeAttain);
    ::manager::CharacterClass* obj_data =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4014f828
    setExecGazeIKWork(obj_data, 1);
    obj_data = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4014f83c
    setGoingAngleGazeIKWork(obj_data, 80.0f);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::initPathWorkFromAIWork), 0u);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskPathControlGaze))),
                                reinterpret_cast<void*>(allocated));  // 40155534 a1 = s3, the work
}

// Exact port of initGuardCEWork (RETAIL GAMECORE 0x40154A18)
// Name invented: not in the binary
// UPGRADED: mods -- initGuardCEWork is hookable
//   UNRECOVERABLE: the relative ORDER of the pointer and float parameters of createUserPathWork,
//   setAttainRangeData and setGoingAngleGazeIKWork.  PS2 EABI draws GPR and FP arguments from
//   independent pools, so no argument order is derivable from the instruction stream.  CHOICE:
//   whatever the existing call sites already agree on -- floats first (as raw bit patterns) for
//   createUserPathWork and setAttainRangeData, pointer first for setGoingAngleGazeIKWork.  That
//   is exactly what nico_guardAStart above already chose, and the choice is
//   recorded at script/guard_ai_tasks.h and nico_common_decls.h.
//
//   ABI: a0 is READ at 0x40154A2C (`daddu s3,a0,zero`) before anything writes it -> arity 1.
//   v0 is never set on the exit path -> void.
//
//   HOME: beside nico_guardAStart, whose declaration set this body needs
//   verbatim (nico_common_decls.h).  gamecore_active.h pulls the nico headers
//   at :45, so this definition precedes both of its callers.
inline void initGuardCEWork(void* guardWork) {
    AOM_MOD_HOOK(initGuardCEWork, guardWork);
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(guardWork);          // s3, 0x40154a2c
    const std::uintptr_t path = work + offsetof(::gamecore::GuardCEWork, path);       // s0, 0x40154a34
    const std::uintptr_t ctrl = work + offsetof(::gamecore::GuardCEWork, humanCtrl);  // s2, 0x40154a68

    const std::uintptr_t obj =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));  // 0x40154a38

    // f12 = 0x40A00000 (5.0f) @0x40154a4c/50, f13 = f20 = 0x41200000 (10.0f) @0x40154a40/44/58,
    // a0 = obj, a1 = path, a2 = 0.
    createUserPathWork(5.0f, 10.0f, obj, path, 0);  // 0x40154a64

    uint8_t range[16]{};
    std::memset(range, 0, 0x10);                             // 0x40154a74
    *reinterpret_cast<uint32_t*>(range + 0xc) = 0x3f800000;  // 0x40154aa8 (delay)

    // f12 = 0.0f @0x40154a94, f13 = 1.0f @0x40154a7c/80/9c, f14 = 0x40490FDA (PI) @0x40154a84/88/8c,
    // f15 = f20 = 10.0f @0x40154a90; a0 = path, a1 = range.
    // 0x40490FDA is one ULP BELOW float pi (3.14159274f encodes to 0x40490FDB).
    setAttainRangeData(0.0f, 1.0f, 3.1415925f, 10.0f, path, range);  // 0x40154aa4
    setCreateTempAttain(static_cast<intptr_t>(path), 0);             // 0x40154ab0

    // 0x40154ab8/bc `lw v1,0(&GameObject_END_SWORD)` then 0x40154ac4 `lw a0,8(v1)`.
    ::manager::LayoutClass* const swordLayout = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::xff_import::importedRecordField(
            "GameObject_END_SWORD", offsetof(::gamecore::GameObject, loadedObj)))));  // 0x40154ac0
    setAttainmentPos(
        static_cast<std::intptr_t>(path),
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(swordLayout->posPtr.addr)));  // 0x40154acc

    const std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 0x40154ad4
    createHumanCtrlWork(obj, ctrl, reinterpret_cast<const ::manager::ScriptClassHeader*>(setup)->moveCtrlParamRef,
                        path);                                   // 0x40154ae8
    setAttainModePathWork(static_cast<std::intptr_t>(path), 0);  // 0x40154af4
    _setExecBaseMoveWork(reinterpret_cast<void*>(ctrl), 1u);     // 0x40154b00
    setDashHumanCtrlWork(static_cast<int>(ctrl), 1);             // 0x40154b0c
    setUserPathMode(path, kUserPathModeAttain);                  // 0x40154b18

    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40154b20
    setExecGazeIKWork(charClass, 1);                                                                  // 0x40154b2c
    charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40154b34
    // 0x40154b3c/40 `lui at,0x42a0 / mtc1 at,f12` -- f12 = 80.0f.
    setGoingAngleGazeIKWork(charClass, 80.0f);  // 0x40154b44

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteAIUserPathWork),
        0u);  // 0x40154b58

    guardSwordPickedUp() = 0;                                               // 0x40154b68
    guardSwordPickupLatch() = 0;                                            // 0x40154b6c
    reinterpret_cast<::gamecore::GuardCEWork*>(work)->swordPickupSent = 0;  // 0x40154b74
}

// Exact port of SCRGuardSwordPickupEnd (RETAIL GAMECORE 0x40154D58)
// UPGRADED: mods -- SCRGuardSwordPickupEnd is hookable
inline void SCRGuardSwordPickupEnd(int32_t obj) {
    AOM_MOD_HOOK(SCRGuardSwordPickupEnd, obj);
    ::manager::RequestCharacterMotionShiftFunc(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::guardSwordPickupEndCallback));
}

// Exact port of guardSwordPickupEndCallback (RETAIL GAMECORE 0x40154DE0)
// Name invented: not in the binary
// UPGRADED: mods -- guardSwordPickupEndCallback is hookable
// The two cells initGuardCEWork clears and the guard path-move reads (.data sect 5 +0x130C/+0x1310).
inline void guardSwordPickupEndCallback() {
    AOM_MOD_HOOK(guardSwordPickupEndCallback);
    guardSwordPickedUp() = 1;
    guardSwordPickupLatch() = 0;
}

}  // namespace gamecore
