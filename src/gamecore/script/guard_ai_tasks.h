#pragma once
#include "../../kernel/memory/ps2_memory.h"
#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint — the reloc-named
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../boss/guard_work_struct.h"
#include "../../manager/character/script_class_header_struct.h"
// KERNEL constants initMotionCollisionWork passes (leaf
// header, no further includes).

#include <cstdint>
#include <cstring>
#include "../stage/stage_layout_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {

void _setExecBaseMoveWork(void* baseMoveWork, std::uint32_t value);

extern "C" {}

// Plain C++ linkage (NOT extern "C"): each of these binds by its gamecore-namespaced
// mangled name to a real definition elsewhere in this namespace. An extern "C" spelling
// here would give a flat, unmangled symbol that does not match those definitions.
extern void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr);
extern void setAttainRangeData(float innerRadius, float outerRadius, float halfArcAngle, float rangeHeight,
                               std::intptr_t pathInfo, const void* rangeData);
extern void setCreateTempAttain(std::intptr_t pathInfo, uint32_t attain);
extern void setAttainModePathWork(std::intptr_t pathInfo, uint32_t mode);
extern void setUserPathMode(int userPathWork, uint32_t mode);

// GAMECORE 0x4014F110, defined out of line.
void guardMainCommon(std::int32_t selfAddr, std::uint32_t* outWayFinished, std::uintptr_t userPathWork,
                     std::uintptr_t humanCtrlWork, float angleParam, float scaleParam, std::uintptr_t stackParam);

inline void guardDamageMain(void* obj, uint32_t frontCtrlDef, uint32_t backCtrlDef);

inline void updateHumanCtrlWork(std::uint8_t* arg0, std::uint8_t* arg1, std::uint8_t* arg2);

// Exact port of initMotionCollisionWork (RETAIL GAMECORE 0x40154D78), unnamed FUN_40154d78
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F0C0 -- the sword parents to Guard_A_LeftHand at the offset point in .data 0x4022FAD0
// UPGRADED: mods -- initMotionCollisionWork is hookable
inline void initMotionCollisionWork(std::uintptr_t charaObj) {
    AOM_MOD_HOOK(initMotionCollisionWork, charaObj);
    static thread_local const std::uintptr_t s_work = ::kernel::ps2mem::createPartition(0x60, 0x10);
    uint8_t* const work = reinterpret_cast<uint8_t*>(s_work);   // sp+0, 64 bytes the callee fills
    float* const offset = reinterpret_cast<float*>(work + 64);  // sp+64
    std::memcpy(offset, reinterpret_cast<const void*>(&guardHandFocusOfs()),
                16);  // 40154d98/a0 ld
    const uint32_t skelFocusDef = ::kernel::xff_import::importedRecordField(
        "SkelFocusDef_Guard_A_LeftHand", offsetof(::manager::SkelFocusDef, focusNode));
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(work), static_cast<std::int32_t>(charaObj),
        static_cast<std::int32_t>(skelFocusDef), const_cast<float*>(::IdentityQuaternion), offset);  // 40154db4
    const uint32_t endSwordObj =
        ::kernel::xff_import::importedRecordField("GameObject_END_SWORD", offsetof(::gamecore::GameObject, loadedObj));
    ::manager::ParentLayoutObj(static_cast<std::int32_t>(endSwordObj),
                               reinterpret_cast<::manager::GeometryPointer*>(work));  // 40154dc8
}

// Exact port of taskPathControlGaze (RETAIL GAMECORE 0x40155560), unnamed FUN_40155560
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F898 -- guard work +0x30 and the per-frame guardDamageMain
// UPGRADED: mods -- taskPathControlGaze is hookable
inline void taskPathControlGaze(std::uintptr_t guardWorkAddr) {
    AOM_MOD_HOOK(taskPathControlGaze, guardWorkAddr);
    const std::uintptr_t path = guardWorkAddr + 0x10;
    const std::uintptr_t ctrl = guardWorkAddr + 0x3c70;
    const std::uintptr_t base = ::kernel::isysGetThisSubThread();
    uint32_t scratch[4]{};
    while (true) {
        std::uintptr_t obj = ::kernel::isysGetThisSubThread();
        uint32_t current = ::kernel::xff_import::importedRecordField("GameObject_DORMIN_P",
                                                                     offsetof(::gamecore::GameObject, loadedObj));
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));
        updateUserPathWork(obj, path);
        updateHumanCtrlWork(reinterpret_cast<std::uint8_t*>(obj), reinterpret_cast<std::uint8_t*>(ctrl),
                            reinterpret_cast<std::uint8_t*>(path));
        ::manager::CharacterClass* obj_data =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::manager::LayoutClass* layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
        ::gamecore::updateGazeIKWork(
            obj_data, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr)));
        guardDamageMain(
            reinterpret_cast<void*>(base),
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardADamageFront")),
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardADamageBack")));
        if (::kernel::xff_import::importedRecordField("GameObject_SHAMAN_P",
                                                      offsetof(::gamecore::GameObject, loadedObj)) != 0 &&
            ::kernel::xff_import::importedRecordField("GameObject_DORMIN_P",
                                                      offsetof(::gamecore::GameObject, loadedObj)) != 0) {
            guardMainCommon(static_cast<std::int32_t>(base), scratch, path, ctrl, 0.0f, 1.5f,
                            static_cast<std::uintptr_t>(::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardAssume"))));
        }
        ::kernel::isysGetThisSubThread();
        scrRunM(1);
    }
}

void deleteAIPathWork(void* scriptObj);  // defined below

// Exact port of setupPathControlWork (RETAIL GAMECORE 0x401556A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014F9C0 -- script control work offsets
// UPGRADED: mods -- setupPathControlWork is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
// relative order of the pointer and float parameters of createUserPathWork, setAttainRangeData
// and setGoingAngleGazeIKWork is not decidable from this code — `f(ptr, float)` and
// `f(float, ptr)` compile to the same PS2 instructions.  CHOICE, with its tie-breaker: keep
// whatever the existing call sites already agree on — floats first for setAttainRangeData
// (:355), pointer first for setGoingAngleGazeIKWork (which has exactly one call site, here,
// and one declaration that says pointer first).  On the x64 host the pools are NOT
// independent, so every call site must follow the choice.
// createUserPathWork is floats-first too, on the same tie-breaker: eight of its nine live
// call sites spell it that way, and the one body (path/user_path_work.h) was converged onto
// them.  Same registers, same values either way: a0=obj, a1=path, a2=0, f12=5.0f, f13=10.0f.
//
// ⚠ NOTE THE SCOPE OF THE MARKER ABOVE: it covers argument ORDER only.  Which POOL each
// parameter arrives in is NOT undecidable, and the callees settle it -- setAttainRangeData
// (preview 0x401d9da8) stores its four scalars with `swc1 f12..f15` and reads no GPR but a0
// and a1, and createUserPathWork's callers load f12/f13 with `mtc1`.  So the scalars below are
// FLOATS and are spelled as float literals; they used to be carried as bit patterns to match
// `uint32_t` declarations that were themselves the defect (corrected 2026-09-04).
// The constants: 0x40a00000 = 5.0f and 0x41200000 = 10.0f at 4014f9f4/4014f9e8;
// 0x3f800000 = 1.0f, 0x40490fda = 3.1415925f and 0x41200000 = 10.0f at 4014fa20/fa28/f9e8.
// 0x40490fda is one ULP BELOW float pi -- 3.14159274f encodes to 0x40490FDB, so it is wrong.
inline void setupPathControlWork(std::uintptr_t guardWorkAddr) {
    AOM_MOD_HOOK(setupPathControlWork, guardWorkAddr);
    std::uintptr_t path = guardWorkAddr + 0x10;
    ::gamecore::UserPathWork* const pathObj = reinterpret_cast<::gamecore::UserPathWork*>(path);
    std::uintptr_t obj = ::kernel::isysGetThisSubThread();
    createUserPathWork(5.0f, 10.0f, obj, path, 0);  // f12=0x40a00000, f13=0x41200000, a0/a1/a2
    uint8_t range[16]{};
    std::memset(range, 0, 0x10);
    *reinterpret_cast<uint32_t*>(range + 0xc) = 0x3f800000;
    setAttainRangeData(0.0f, 1.0f, 3.1415925f, 10.0f, path, range);  // 0x3f800000, 0x40490fda, 0x41200000
    setCreateTempAttain(path, 0);
    std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    createHumanCtrlWork(obj, guardWorkAddr + 0x10 + sizeof(::gamecore::UserPathWork),
                        reinterpret_cast<::manager::ScriptClassHeader*>(setup)->moveCtrlParamRef, path);
    setAttainModePathWork(path, 0);
    setFollowModePathWork(pathObj, 1);
    _setExecBaseMoveWork(reinterpret_cast<void*>(guardWorkAddr + 0x10 + sizeof(::gamecore::UserPathWork)), 1u);
    setUserPathMode(path, 0);
    setExecGazeIKWork(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))),
                      1u);  // 4014faa8/fab4
    // 4014fac4 `lui at,0x42a0 / mtc1 at,f12` = 80.0f in the FP pool, a0 = the work at 4014fad0.
    setGoingAngleGazeIKWork(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))),
                            80.0f);  // 4014fabc/fac4/facc
    // 0x4014FB08 is deleteAIPathWork's PS2 entry, not a host pointer: the one body of this
    // callee takes the callback as uint32_t, which a host function pointer cannot survive.
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteAIPathWork),
        0u);  // 4014fad4+fadc
}

// Exact port of deleteAIPathWork (PREVIEW GAMECORE 0x4014FB08)
// Name invented: not in the binary
// UPGRADED: mods -- deleteAIPathWork is hookable
//   Deletes the user path work at AIWork+0x10.
// a0 is the deleted script object, forwarded untouched into the 0x4014FB10 jal.
inline void deleteAIPathWork(void* scriptObj) {
    AOM_MOD_HOOK(deleteAIPathWork, scriptObj);
    std::uintptr_t ai = reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(scriptObj));
    ::gamecore::deleteUserPathWork(static_cast<int>(ai + 0x10));
}

// Exact port of taskGuardMainLoop (RETAIL GAMECORE 0x401559D8), unnamed FUN_401559d8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014FCC8 -- guard work +0x30 and the per-frame guardDamageMain
// UPGRADED: mods -- taskGuardMainLoop is hookable
inline void taskGuardMainLoop(std::uintptr_t guardWorkAddr) {
    AOM_MOD_HOOK(taskGuardMainLoop, guardWorkAddr);
    const std::uintptr_t path = guardWorkAddr + 0x10;
    const std::uintptr_t ctrl = guardWorkAddr + 0x3c70;
    const std::uintptr_t base = ::kernel::isysGetThisSubThread();
    uint32_t scratch[4]{};
    while (true) {
        std::uintptr_t obj = ::kernel::isysGetThisSubThread();
        uint32_t current = ::kernel::xff_import::importedRecordField("GameObject_DORMIN_P",
                                                                     offsetof(::gamecore::GameObject, loadedObj));
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));
        updateUserPathWork(obj, path);
        updateHumanCtrlWork(reinterpret_cast<std::uint8_t*>(obj), reinterpret_cast<std::uint8_t*>(ctrl),
                            reinterpret_cast<std::uint8_t*>(path));
        ::manager::CharacterClass* obj_data =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::manager::LayoutClass* layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
        ::gamecore::updateGazeIKWork(
            obj_data, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layout->posPtr.addr)));
        guardDamageMain(reinterpret_cast<void*>(base),
                        reinterpret_cast<const ::gamecore::GuardBDWork*>(guardWorkAddr)->damageFrontCtrl,
                        reinterpret_cast<const ::gamecore::GuardBDWork*>(guardWorkAddr)->damageBackCtrl);
        if (::kernel::xff_import::importedRecordField("GameObject_SHAMAN_P",
                                                      offsetof(::gamecore::GameObject, loadedObj)) != 0 &&
            ::kernel::xff_import::importedRecordField("GameObject_DORMIN_P",
                                                      offsetof(::gamecore::GameObject, loadedObj)) != 0) {
            guardMainCommon(static_cast<std::int32_t>(base), scratch, path, ctrl,
                            reinterpret_cast<const ::gamecore::GuardBDWork*>(guardWorkAddr)->turnAngle, 1.5f,
                            static_cast<std::uintptr_t>(::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardAttack"))));
        }
        ::kernel::isysGetThisSubThread();
        scrRunM(1);
    }
}

// Exact port of deleteAIUserPathWork (PREVIEW GAMECORE 0x4014F080)
// Name invented: not in the binary
// UPGRADED: mods -- deleteAIUserPathWork is hookable
// Calls GetSCRCharaAIWorkPtr, adds 0x10 to the returned work pointer, and
// tail-calls deleteUserPathWork (0x401d9d58).
// a0 is the deleted script object, forwarded untouched into the 0x4014F088 jal.
inline void deleteAIUserPathWork(void* scriptObj) {
    AOM_MOD_HOOK(deleteAIUserPathWork, scriptObj);
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(scriptObj);
    void* target = reinterpret_cast<void*>(reinterpret_cast<uint8_t*>(aiWork) + 0x10);
    ::gamecore::deleteUserPathWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(target)));
}

// Exact port of initPathWorkFromAIWork (PREVIEW GAMECORE 0x4014F9A0)
// Name invented: not in the binary
// UPGRADED: mods -- initPathWorkFromAIWork is hookable
// Gets AI work pointer at +0x10 and tail-calls deleteUserPathWork.
// a0 is the deleted script object, forwarded untouched into the 0x4014F9A8 jal.
inline void initPathWorkFromAIWork(void* scriptObj) {
    AOM_MOD_HOOK(initPathWorkFromAIWork, scriptObj);
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(scriptObj);
    void* target = reinterpret_cast<void*>(reinterpret_cast<uint8_t*>(aiWork) + 0x10);
    ::gamecore::deleteUserPathWork(static_cast<int>(reinterpret_cast<std::uintptr_t>(target)));
}

}  // namespace gamecore
