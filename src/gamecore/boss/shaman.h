#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include "../path/user_path_work_struct.h"
#include <cstring>
#include <cmath>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "shaman_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace kernel {
float iosGetATan2fExact(float y, float x);
float iosGetRandom();
}

namespace manager {
::manager::AnimationClass* GetAnimationClass(uint8_t* obj);
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
inline void CharaCtrlResetCtrlStatus(void* objOrLayoutPtr);                                    // 0x4024CBB8
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);  // 0x40280198
}

inline std::int32_t getPointPosFromEvent(int pathInfo, int16_t eventId, void* outPos);  // 0x401DB708
extern "C" void _SCRStartLWS(uint64_t handle, int32_t frame, int32_t mode, int32_t flags);

namespace gamecore {

inline void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
inline uint32_t getLastPassagePointIdx(::gamecore::UserPathWork* pathWork);
inline uint32_t getLastPassageAreaIdx(::gamecore::UserPathWork* pathWork);

std::uintptr_t getEditWorkInitData(std::uint32_t obj);  // MANAGER 0x402E2388 bridge
void* GetSCRCharaAIWorkPtr(void* obj);
void allResetLineAttr(intptr_t scrWork);
void setEventLinePrio(uint64_t scrWork, int16_t lineId, int16_t priority);
void setEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attrBits);
void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr);
void updateHumanCtrlWork(uint8_t* arg0, uint8_t* arg1, uint8_t* arg2);
// 0x401DF3E0 is `jr ra` / `sw a1,4(a0)`: a0 is a pointer, a1 a 32-bit word.
void _setExecBaseMoveWork(void* baseMoveWork, std::uint32_t value);
void updateGazeIKWork(::manager::CharacterClass* aiWork, const float* src);
bool getWayFinish(int pathWorkRaw);  // scr_condition/way_finish_flags_and_fall_rock_counter.h
float calcProgRotRatio(float angle, float motionRotLimit, float animeDelta, float rotLimit,
                       float rotInterpTime);  // locomotion/calc_prog_rot_ratio.h
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);

// Exact port of nico_shamanStart (RETAIL GAMECORE 0x40196038)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40188B10 -- shaman work sized for the retail path work
// (+0x30); a third zeroed word follows the two at +0x3CB0
// UPGRADED: mods -- nico_shamanStart is hookable
inline void nico_shamanStart() {
    AOM_MOD_HOOK(nico_shamanStart);
    std::uintptr_t obj = ::kernel::isysGetThisSubThread();
    // 0x40003BF0 iosCreatePartition(a0=parent partition, a1=size).
    std::uintptr_t handle = static_cast<std::uintptr_t>(
        static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, static_cast<size_t>(0x3cf3))));

    ::manager::ScriptCharacterClass* aiwork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    aiwork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    aiwork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t allocated =
        reinterpret_cast<std::uintptr_t>(_SCRMallocAlign(reinterpret_cast<void*>(handle), 0x3cc0, 0x10));
    aiwork->aiWork.addr = static_cast<uint32_t>(allocated);
    ShamanWork* const shaman = reinterpret_cast<ShamanWork*>(allocated);

    std::uintptr_t path = reinterpret_cast<std::uintptr_t>(&shaman->path);
    std::uintptr_t ctrl = reinterpret_cast<std::uintptr_t>(shaman->humanCtrl);

    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    uint32_t regionInfo = static_cast<uint32_t>(
        getEditWorkInitData(reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->editWorkDef));
    shaman->editWorkInitData = regionInfo;

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));

    createUserPathWork(5.0f, 10.0f, obj, path, 0);  // f12=0x40a00000, f13=0x41200000

    uint8_t range[16]{};
    std::memset(range, 0, 0x10);
    *reinterpret_cast<float*>(range + 0xc) = 1.0f;  // 0x3f800000

    setAttainRangeData(0.0f, 1.0f, 3.1415925f, 10.0f, path, range);  // 0x3f800000, 0x40490fda, 0x41200000
    setCreateTempAttain(path, 0);

    uint8_t posBuffer[16]{};
    ::getPointPosFromEvent(static_cast<int>(path), static_cast<std::int16_t>(0), posBuffer);
    setAttainmentPos(path, posBuffer);

    data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    createHumanCtrlWork(obj, ctrl, reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->moveCtrlParamRef, path);
    setAttainModePathWork(path, 0);
    _setExecBaseMoveWork(reinterpret_cast<void*>(ctrl), 1u);
    setDashHumanCtrlWork(ctrl, 1);
    setUserPathMode(path, 0);

    shaman->endCameraStarted = 0;
    shaman->spellWait = 0.0f;
    shaman->turnRequest = 0;

    ::manager::CharacterClass* objData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    setExecGazeIKWork(objData, 1);

    objData = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    setGoingAngleGazeIKWork(objData, 80.0f);  // 0x40188cc0

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCharacterPathWork), 0);
    // delete-callback entry, from nico_shamanStart @0x40188CD4
    scrRunM(1);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::nico_shamanMain))),
                                reinterpret_cast<void*>(allocated));
    // script entry, nico_shamanStart @0x40188CEC
}

// Exact port of nico_shamanMain (RETAIL GAMECORE 0x401958C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40188410 -- shaman work +0x30 and character class
// offsets; reaching a last passage point whose record +0x1C is 1 starts the end-camera LWS once
// (latched at +0x3CB0), the turn runs only while a guard's way is unfinished, a set +0x3CB8 turns at
// once and is cleared with the Dormin freeze, and degrees become radians by one pi/180 multiply
// UPGRADED: mods -- nico_shamanMain is hookable
inline void nico_shamanMain(std::uintptr_t shamanWorkAddr) {
    AOM_MOD_HOOK(nico_shamanMain, shamanWorkAddr);
    using namespace vu0;
    std::uint32_t* const endingFlowShamanStat = &::endingFlowShamanStat();

    ShamanWork* const shaman = reinterpret_cast<ShamanWork*>(shamanWorkAddr);
    const std::uintptr_t self = reinterpret_cast<std::uintptr_t>(&shaman->path);  // s5 / s6
    ::gamecore::UserPathWork* const selfObj = reinterpret_cast<::gamecore::UserPathWork*>(self);
    const std::uintptr_t thisObj =
        static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));  // s4
    *endingFlowShamanStat = 1;

    float kTurnEpsilon;
    {
        const std::uint32_t bits = 0x3db2b8c2u;
        std::memcpy(&kTurnEpsilon, &bits, sizeof(bits));
    }
    float kDegToRad;
    {
        const std::uint32_t bits = 0x3c8efa35u;  // pi / 180
        std::memcpy(&kDegToRad, &bits, sizeof(bits));
    }

    for (;;) {
        const uint32_t dorminObj = ::kernel::xff_import::importedRecordField(
            "GameObject_DORMIN_P", offsetof(::gamecore::GameObject, loadedObj));  // sp+80
        const int32_t dorminLayout = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dorminObj)))));  // s8
        ::manager::LayoutClass* const dorminLayoutObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(dorminLayout));
        const int32_t thisLayout = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisObj)))));  // s7
        ::manager::LayoutClass* const thisLayoutObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(thisLayout));

        allResetLineAttr(static_cast<intptr_t>(self));

        const float* dorminPos =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(dorminLayoutObj->posPtr.addr));
        const float posX = dorminPos[0];
        const float offZ = std::fabs(dorminPos[2] - -2690.0f);

        // Two-sided 5-unit-banded event-line priority/attribute scan.
        for (int32_t i = 0; i < 2; ++i) {
            uint32_t band =
                static_cast<uint32_t>(static_cast<int32_t>(ps2_div(offZ + static_cast<float>(i + 1) * 5.0f, 5.0f)));
            if (band < 0xeu) {
                setEventLinePrio(self, static_cast<int16_t>(band), 0x81);
                setEventLinePrio(self, static_cast<int16_t>(band + 100), 0x81);
            }
            band = static_cast<uint32_t>(static_cast<int32_t>(ps2_div(offZ - static_cast<float>(i) * 5.0f, 5.0f)));
            if (band < 0xeu) {
                setEventLinePrio(self, static_cast<int16_t>(band), 0x81);
                setEventLinePrio(self, static_cast<int16_t>(band + 100), 0x81);
                if (posX < 2698.0f) {
                    setEventLineAttr(self, static_cast<int16_t>(band), 4);
                } else if (2702.0f < posX) {
                    setEventLineAttr(self, static_cast<int16_t>(band + 100), 4);
                }
            }
        }

        const uint32_t dorminObj2 = ::kernel::xff_import::importedRecordField(
            "GameObject_DORMIN_P", offsetof(::gamecore::GameObject, loadedObj));             // s1
        const uint32_t thisObj32 = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s0
        ::manager::CharaCtrlResetAllScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(thisObj32)));
        updateUserPathWork(static_cast<std::uintptr_t>(thisObj32), self);
        updateHumanCtrlWork(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(thisObj32)), shaman->humanCtrl,
                            reinterpret_cast<uint8_t*>(self));
        ::manager::CharacterClass* const charClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisObj32)));
        ::manager::LayoutClass* const dorminLayout2 = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dorminObj2))))));
        updateGazeIKWork(charClass,
                         ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(dorminLayout2->posPtr.addr)));

        if (shaman->endCameraStarted == 0 &&
            getPointDataByAreaIdx(selfObj, getLastPassagePointIdx(selfObj),
                                  static_cast<int32_t>(getLastPassageAreaIdx(selfObj))) != nullptr) {
            const ::gamecore::UserPathPointData* const last =
                static_cast<const ::gamecore::UserPathPointData*>(getPointDataByAreaIdx(
                    selfObj, getLastPassagePointIdx(selfObj), static_cast<int32_t>(getLastPassageAreaIdx(selfObj))));
            const int32_t kind = last->eventId;
            if (kind == 1) {
                shaman->endCameraStarted = kind;
                ::_SCRStartLWS(
                    static_cast<uint64_t>(::kernel::xff_import::importedRecordField(
                        "GameObject_END_PLAYABLE1_END_CAM_TRIGGER", offsetof(::gamecore::GameObject, loadedObj))),
                    -1, 4, 0);
                *endingFlowShamanStat = 2;
            }
        }

        // The spell countdown at +0x3CB4 runs only while no spell motion plays.
        if (0.0f < shaman->spellWait) {
            auto motion = [thisObj]() -> int32_t {
                return *::kernel::ps2mem::ps2ptr<int32_t>(reinterpret_cast<uintptr_t>(
                    ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(thisObj))));
            };
            if (static_cast<int32_t>(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("MotionKind_SHAMAN_SPELL_START"))) != motion() &&
                static_cast<int32_t>(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("MotionKind_SHAMAN_SPELL_LOOP"))) != motion() &&
                static_cast<int32_t>(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("MotionKind_SHAMAN_SPELL_END"))) != motion()) {
                float t = shaman->spellWait - gcGlobal()->animeDelta;
                shaman->spellWait = t;
                if (t <= 0.0f) {
                    t = 0.0f;
                }
                shaman->spellWait = t;
            }
        }

        {
            const void* aiWorkA =
                GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(::kernel::xff_import::importedRecordField(
                    "GameObject_GUARD_A_P", offsetof(::gamecore::GameObject, loadedObj))));
            const void* aiWorkB =
                GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(::kernel::xff_import::importedRecordField(
                    "GameObject_GUARD_B_P", offsetof(::gamecore::GameObject, loadedObj))));
            const bool guardBusy = !getWayFinish(static_cast<int32_t>(reinterpret_cast<uintptr_t>(aiWorkA)) + 0x10) ||
                                   !getWayFinish(static_cast<int32_t>(reinterpret_cast<uintptr_t>(aiWorkB)) + 0x10);

            auto distXZ = [](int32_t layoutA, int32_t layoutB) -> float {
                const float* a = reinterpret_cast<const float*>(static_cast<uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutA))
                        ->posPtr.addr));
                const float* b = reinterpret_cast<const float*>(static_cast<uintptr_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutB))
                        ->posPtr.addr));
                const float dx = a[0] - b[0];
                const float dz = a[2] - b[2];
                return vsqrt(dx * dx + dz * dz);
            };

            bool turn = false;
            if (guardBusy) {
                const float* const rec =
                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(shaman->editWorkInitData));
                if (shaman->turnRequest != 0) {
                    turn = true;
                } else if (shaman->spellWait <= 0.0f && distXZ(dorminLayout, thisLayout) <= rec[0]) {
                    turn = true;
                } else {
                    const int32_t guardC =
                        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                            ::kernel::ps2mem::ps2ptr<uint8_t>(::kernel::xff_import::importedRecordField(
                                "GameObject_GUARD_C_P", offsetof(::gamecore::GameObject, loadedObj))))));
                    if (distXZ(dorminLayout, guardC) <= rec[3]) {
                        turn = true;
                    } else {
                        const float* const rec2 =
                            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(shaman->editWorkInitData));
                        const int32_t guardE =
                            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(::kernel::xff_import::importedRecordField(
                                    "GameObject_GUARD_E_P", offsetof(::gamecore::GameObject, loadedObj))))));
                        turn = distXZ(dorminLayout, guardE) <= rec2[3];
                    }
                }
            }

            if (turn) {
                // Facing toward Dormin in this object's frame (rows of its quaternion, row 3 = its position).
                const float* const quat =
                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(thisLayoutObj->quatPtr.addr));
                vec4f r0, r1, r2;
                quat_matrix_rows(load(quat), r0, r1, r2);
                const vec4f p = vmove_w(
                    load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(thisLayoutObj->posPtr.addr))),
                    VF00);
                vec4f negT = vmulbc_xyz_x(p, vsubbc_w(VF00, VF00));
                negT.w = vsub(negT, negT).w;
                const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
                const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
                const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
                vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
                inv3.w = vsub(inv3, inv3).w;
                inv3.w = vadd(inv3, VF00).w;
                vec4f dir = mat4_mul_vec4(inv0, inv1, inv2, inv3,
                                          load(::kernel::ps2mem::ps2ptr<const float>(
                                              static_cast<std::uint32_t>(dorminLayoutObj->posPtr.addr))));
                dir.y = 0.0f;
                dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));
                const float angle = ::kernel::iosGetATan2fExact(dir.x, dir.z);

                if (std::fabs(angle) < kTurnEpsilon) {
                    const float* const rec =
                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(shaman->editWorkInitData));
                    const float rnd = ::kernel::iosGetRandom();
                    shaman->spellWait = rec[1] + rnd * rec[2];
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        reinterpret_cast<void*>(thisObj),
                        ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRShamanSpell",
                                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit)));
                } else {
                    const uintptr_t anim = static_cast<uintptr_t>(
                        static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(reinterpret_cast<uintptr_t>(
                            ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(thisObj))))));
                    ::manager::CharacterClass* const cc2 =
                        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisObj)));
                    const float ratio = calcProgRotRatio(
                        angle,
                        static_cast<float>(reinterpret_cast<const ::manager::MotionKind*>(anim)->rotationLimit) *
                            kDegToRad,
                        gcGlobal()->animeDelta, cc2->rotationLimit * kDegToRad,
                        reinterpret_cast<const ::manager::MotionKind*>(anim)->rotationInterpTime);
                    if (0.0f < angle) {
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            reinterpret_cast<void*>(thisObj),
                            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoR",
                                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
                        SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(thisObj), ratio);
                    } else if (angle < 0.0f) {
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            reinterpret_cast<void*>(thisObj),
                            ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRGoL",
                                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)));
                        SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(thisObj), -ratio);
                    }
                }
            }
        }

        {
            const uintptr_t addr =
                reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(thisObj)));
            if (static_cast<int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                    "MotionKind_SHAMAN_SPELL_LOOP"))) == *::kernel::ps2mem::ps2ptr<int32_t>(addr)) {
                ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dorminObj)),
                    static_cast<int>(::kernel::xff_import::importedRecordField(
                        "ScriptCtrlDef_SCRDorminFreeze", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
                shaman->turnRequest = 0;
            }
        }

        ::kernel::isysGetThisSubThread();
        scrRunM(1);
    }
}

}  // namespace gamecore
