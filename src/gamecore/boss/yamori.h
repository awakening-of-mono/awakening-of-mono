#pragma once

#include <cstdint>
#include <cstring>
#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel.h"                   // kernel::iosCreatePartition, ::kernel::isysGetThisSubThread
#include "../../kernel/math/ios_math_constants.h"  // ZUnitVector, All1Vector, etc.
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2ptr
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/isys/strhash_resolve.h"     // kernel::xff2sym::resolveExternal / MakeStrHashValue
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/animation/gaze_ik_work_struct.h"

namespace gamecore {}
extern void _gcCreateChildScriptObj(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, int p5, int p6, uint32_t p7,
                                    void* p8);
extern int32_t getPassageNum(void* work);
namespace gamecore {
inline uintptr_t getPathColiGroup(uint32_t pathWork);
}  // 0x401D9A78
namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager
namespace gamecore {
uint32_t pathJudgeFunc(int32_t collResult);
inline void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);
}  // namespace gamecore
namespace gamecore {
extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);
}  // namespace gamecore

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}
namespace gamecore {}
namespace gamecore {
void* _SCRMallocAlign(void* context, int size, int align);
}
namespace gamecore {
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
}
namespace gamecore {
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
}
namespace gamecore {
extern int SCRGetSizeOfBossWork(void* obj);
}
namespace gamecore {
extern void* SCRCharaInitBossWork(void* memory, void* obj);
}

extern bool nico_GetCharacterAttackedFlag(void* param);
namespace gamecore {
extern uint64_t nico_GetCharacterAttackedGPAttr(void* param, uint64_t mask);
}

inline void computeBillboardRotation(void* selfObj, float* outPos, int32_t remapSector,
                                     int32_t useLastPlayerPos);  // ai/near_interest_small_animal.h

// Exact port of SCRFuncYamoriBSetAttainPointForWindAttack (RETAIL GAMECORE 0x401D3878)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5FE0 -- with 2 or 3 passages whose first leg is blocked the direction is straight down; the reach test is 3 x distance
// UPGRADED: mods -- SCRFuncYamoriBSetAttainPointForWindAttack is hookable
inline void SCRFuncYamoriBSetAttainPointForWindAttack(float pushDistance, uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttainPointForWindAttack, pushDistance, selfObj);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(selfObj)));
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    uint8_t* const ctrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(obj));
    if (aiWork->windAttainFixed != 0) {
        return;  // 401d38c0
    }
    const uint32_t ctrlAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(ctrl));
    auto layoutPos = [obj] {
        return load(ps2ptr<uint8_t>(::manager::GetLayoutClass(static_cast<uint8_t*>(obj))->posPtr.addr));
    };
    float* const point = aiWork->attainPoint;

    alignas(16) uint8_t hitRecord[0x50];
    alignas(16) float sp60[4];
    alignas(16) float sp70[4];
    alignas(16) float sp80[4];
    uint8_t* const dir = reinterpret_cast<uint8_t*>(sp60);
    bool haveDir = false;  // s3
    if (::gamecore::getPassageNum(ctrl) < 4 && !(::gamecore::getPassageNum(ctrl) < 2)) {
        float* const p0 = reinterpret_cast<float*>(::gamecore::getPassageWork(ctrl, 0));
        float* const p1 = reinterpret_cast<float*>(::gamecore::getPassageWork(ctrl, 1));
        const int32_t group = static_cast<int32_t>(::gamecore::getPathColiGroup(ctrlAddr));
        if (::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<int32_t*>(hitRecord), p0, p1, group, nullptr, nullptr, nullptr,
                reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc),
                nullptr) != 0) {                                      // 401d393c
            store(dir, vmulbc_x(load(::YUnitVector), qmtc2(-1.0f)));  // 401d3968, xyzw
            haveDir = true;
        }
    }
    if (!haveDir && ::gamecore::getPassageNum(ctrl) == 1) {  // 401d3978
        store(dir, vsub(load(point), layoutPos()));
        const vec4f d = load(dir);
        store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
        haveDir = true;
    }
    if (!haveDir) {
        return;
    }

    uint8_t* const off = reinterpret_cast<uint8_t*>(sp70);
    store(off, vmove_xyz(load(dir), vmulbc_x(load(dir), qmtc2(-pushDistance))));
    uint8_t* const end = reinterpret_cast<uint8_t*>(sp80);
    store(end, vmove_xyz(load(point), vadd(load(point), load(off))));
    *reinterpret_cast<float*>(dir + 12) = 1.0f;  // 401d3a20
    *reinterpret_cast<float*>(end + 12) = 1.0f;  // 401d3a28
    const int32_t group = static_cast<int32_t>(::gamecore::getPathColiGroup(ctrlAddr));
    if (::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(hitRecord), point, reinterpret_cast<float*>(end), group, nullptr, nullptr,
            nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::pathJudgeFunc), nullptr) != 0) {
        return;  // 401d3a58
    }
    const float reach = pushDistance * 3.0f;  // 401d3a70
    const vec4f d = vsub(load(point), layoutPos());
    if (vsqrt(dot3(d, d)) < reach) {
        aiWork->windAttainFixed = 1;
    }
    ::gamecore::setAttainmentPosAndDir(reinterpret_cast<intptr_t>(ctrl), end, dir);  // 401d3abc
}

// --- Retail-only functions ---

// Exact port of SCRYamoriBReadyToBreeze2 (RETAIL GAMECORE 0x401D3308):
// UPGRADED: mods -- SCRYamoriBReadyToBreeze2 is hookable
inline void SCRYamoriBReadyToBreeze2(void* param1) {
    AOM_MOD_HOOK(SCRYamoriBReadyToBreeze2, param1);
    ::manager::RequestCharacterMotionShiftFunc(
        param1, ::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::yamoriBReadyToBreeze2Shift));  // 0x401d331c tail call
}

// Exact port of SCRYamoriBReadyToBreeze (PREVIEW GAMECORE 0x401B5A60):
// UPGRADED: mods -- SCRYamoriBReadyToBreeze is hookable
inline void SCRYamoriBReadyToBreeze(void* param1) {
    AOM_MOD_HOOK(SCRYamoriBReadyToBreeze, param1);
    ::manager::RequestCharacterMotionShiftFunc(
        param1, ::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::chooseTargetPosition));  // 0x401b5a74 tail call
}

// Exact port of SCRFuncYamoriBDamageCheckInit (RETAIL GAMECORE 0x401D3328)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5AC0 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBDamageCheckInit is hookable
inline void SCRFuncYamoriBDamageCheckInit(void* obj) {
    AOM_MOD_HOOK(SCRFuncYamoriBDamageCheckInit, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    float* p = &aiWork->damageCheck[3];
    for (int remaining = 3; remaining >= 0; --remaining) {
        *p = -1.0f;
        --p;
    }
}

// Exact port of SCRYamoriBPulseStop (RETAIL GAMECORE 0x401D45A0)
// UPGRADED: mods -- SCRYamoriBPulseStop is hookable
inline void SCRYamoriBPulseStop(void* charaObj) {
    AOM_MOD_HOOK(SCRYamoriBPulseStop, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::yamoriBPulseStopShift));
}

// Exact port of SCRYamoriBPulseCharge (RETAIL GAMECORE 0x401D4580)
// UPGRADED: mods -- SCRYamoriBPulseCharge is hookable
inline void SCRYamoriBPulseCharge(void* charaObj) {
    AOM_MOD_HOOK(SCRYamoriBPulseCharge, charaObj);
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj,
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::yamoriBPulseChargeShift));  // 401d4594 tail call
}

// Exact port of nico_yamoriAllTexStart (RETAIL GAMECORE 0x401D44D8)
// UPGRADED: mods -- nico_yamoriAllTexStart is hookable
inline void nico_yamoriAllTexStart() {
    AOM_MOD_HOOK(nico_yamoriAllTexStart);
    const std::uintptr_t work =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    const float kF12Bits = 1.0f;            // 0x3F800000
    const float kF13Bits = 0x1.999998p-5f;  // 0x3D4CCCCC -- NOT 0.05f, which is 0x3D4CCCCD

    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, work,
                                 cell::gamecore::yamoriArmRightTexAnim);                           // jal @0x401D4518
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, work, cell::gamecore::yamoriArmLeftTexAnim);  // jal @0x401D4530
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, work,
                                 cell::gamecore::yamoriLegRightTexAnim);  // jal @0x401D4548
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, work,
                                 cell::gamecore::yamoriLegLeftTexAnim);  // tail j @0x401D4574
}

// Exact port of SCRYamori2BeginStand (PREVIEW GAMECORE 0x401B5A40)
// UPGRADED: mods -- SCRYamori2BeginStand is hookable
inline void SCRYamori2BeginStand(void* scriptCtx) {
    AOM_MOD_HOOK(SCRYamori2BeginStand, scriptCtx);
    ::manager::RequestCharacterMotionShiftFunc(
        scriptCtx, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopSoundCallback0));
}

// Exact port of SCRYamori2StartMogaki (PREVIEW GAMECORE 0x401B5A80)
// UPGRADED: mods -- SCRYamori2StartMogaki is hookable
// preview-only:
// Tail `j` @0x401b5a94 relocs R_MIPS_26 sym.sect=0 'RequestCharacterMotionShiftFunc'.
// a1 = 0x401B6E38, the next empty `jr ra` leaf: HI16 @0x401b5a84 addend 0x000b0000 +
// LO16 @0x401b5a8c addend 0x6e38 over symBase 0x40100000.
inline void SCRYamori2StartMogaki(void* scriptCtx) {
    AOM_MOD_HOOK(SCRYamori2StartMogaki, scriptCtx);
    ::manager::RequestCharacterMotionShiftFunc(
        scriptCtx, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopSoundCallback1));
}

#include "../nico/nico_common.h"
#include "../script/scr_func.h"

#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);

// Exact port of nico_yamori2Start (RETAIL GAMECORE 0x401D1D88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4C50 -- boots the BREATH_CHARGE LWS at the head (+0x41CC) and jumps to the attack counter loop
// UPGRADED: mods -- nico_yamori2Start is hookable
inline void nico_yamori2Start() {
    AOM_MOD_HOOK(nico_yamori2Start);
    // SCRCharaInitBossWork, SetScriptCharacterObjReleaseCallBackFunc, initScriptDataSystem:
    // all declared at global scope above.
    std::uintptr_t obj = static_cast<std::uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    uint32_t bossWorkSize = static_cast<uint32_t>(::gamecore::SCRGetSizeOfBossWork(reinterpret_cast<void*>(obj)));
    std::uintptr_t handle = static_cast<std::uintptr_t>(kernel::iosCreatePartition(
        ::kernel::rootPtn,
        static_cast<size_t>(bossWorkSize + sizeof(::gamecore::Yamori2Work) + 0x33)));  // 401b4c84

    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(handle);

    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(obj));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    std::uintptr_t allocated = reinterpret_cast<std::uintptr_t>(
        ::gamecore::_SCRMallocAlign(reinterpret_cast<void*>(handle), sizeof(::gamecore::Yamori2Work), 0x10));
    objWork->aiWork.addr = static_cast<std::uint32_t>(allocated);  // 401b4cd0 sw s0,4384(s3)
    ::gamecore::Yamori2Work* const work = reinterpret_cast<::gamecore::Yamori2Work*>(allocated);

    void* bossWork = ::gamecore::SCRCharaInitBossWork(reinterpret_cast<void*>(handle), reinterpret_cast<void*>(obj));
    work->hdr.charaDef.addr =  // 401b4ce0 sw v0,0(s0)
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    ::gamecore::SetScriptCharacterObjReleaseCallBackFunc(
        reinterpret_cast<void*>(obj),
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        reinterpret_cast<void*>(bossWork));
    ::manager::CharaCtrlResetCtrlStatus(reinterpret_cast<void*>(obj));

    const std::int64_t lws = _SCRSetupLWSWithTargetNodeParent(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptAnimationObjDef_YAMORI_B_BREATH_CHARGE")),
        static_cast<std::uint64_t>(obj),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_HEAD")));  // 401d1e44
    work->breathChargeLws = static_cast<uint32_t>(lws);
    ::_SCRStartLWS(static_cast<uint32_t>(lws), -1, 1, 0);  // 401d1e5c

    work->calcPosOffset = 0.0f;
    work->breathVolume = 0;
    work->randomOn = 0;
    work->useRandomRadius2 = 0;
    work->randomRadius[0] = 0.0f;
    work->randomRadius[1] = 0.0f;
    work->bellyDamage = 0;
    work->bellyDamageProgress = yamori2Work41A4Init();
    work->bellyDamageParam = 0.0f;

    std::uintptr_t setup = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    gamecore::initScriptDataSystem(reinterpret_cast<void*>(obj),
                                   reinterpret_cast<const ::manager::ScriptClassHeader*>(setup)->scriptDataRef);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::runBossAttackCounterLoop))),
                                reinterpret_cast<void*>(allocated));  // 401d1ec4
}

namespace gamecore {
float SCRGetXZAngle(void* vectorPtr);
}
// Exact port of SCRFuncYamoriBSendFallKey (RETAIL GAMECORE 0x401D1FE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4E78 -- degrees by one multiply by 0x42652EE0 (180/pi)
// UPGRADED: mods -- SCRFuncYamoriBSendFallKey is hookable
// RETAIL-LAYOUT: character class offsets
inline void SCRFuncYamoriBSendFallKey(uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncYamoriBSendFallKey, selfObj);
    using namespace vu0;

    ::manager::CharacterClass* charaClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));

    alignas(16) float mat[16];     // sp+16..sp+79
    alignas(16) float localUp[4];  // sp+0

    // 0x401b4e94..0x401b4f04: the quaternion at +0x460 as rows sp+16/32/48, row 4 = vf0.
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(charaClass->rootQuaternion), r0, r1, r2);
        store(mat + 0, r0);
        store(mat + 4, r1);
        store(mat + 8, r2);
        store(mat + 12, VF00);
    }
    // 0x401b4f0c..0x401b4f7c: the rigid inverse in place (vsubbc.x.w is vf0.x - vf0.w = -1).
    {
        vec4f vf28 = vmulbc_xyz_x(load(mat + 12), vsubbc_w(VF00, VF00));
        vf28.w = vsub(vf28, vf28).w;
        const vec4i t0 = load_i(mat + 0), t1 = load_i(mat + 4), t2 = load_i(mat + 8);
        const vec4i t3 = load_i(&VF00);
        const vec4i t4 = pextlw(t1, t0), t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2), t7 = pextuw(t3, t2);
        store_i(mat + 0, pcpyld(t6, t4));
        store_i(mat + 4, pcpyud(t4, t6));
        store_i(mat + 8, pcpyld(t7, t5));
        vec4f acc = vmulabc_x(load(mat + 0), vf28);
        acc = vmaddabc_y(acc, load(mat + 4), vf28);
        acc = vmaddabc_z(acc, load(mat + 8), vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vsub(vf29, vf29).w;
        vf29.w = vadd(vf29, VF00).w;
        store(mat + 12, vf29);
    }

    // 0x401b4f80 reloc names YUnitVector (the decoded 0x40033060 is the stale +0x10 import address).
    store(localUp, mat4_mul_vec4(load(mat + 0), load(mat + 4), load(mat + 8), load(mat + 12), load(::YUnitVector)));
    localUp[1] = 0.0f;
    const vec4f v = load(localUp);
    store(localUp, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));  // 0x401b4fc8 vrsqrt Q,vf0w,vf7w
    float upAngleDeg = ::gamecore::SCRGetXZAngle(localUp);
    upAngleDeg = upAngleDeg * 0x1.ca5dc0p+5f;  // 0x42652EE0, 401d215c

    const char* key;
    if (((upAngleDeg < 0.0f) ? -upAngleDeg : upAngleDeg) <= 22.5f) {  // 0x401b5010 abs.s / c.ole.s 22.5
        key = ((::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)))
                    ->parentColAttr &
                ::manager::kCollisionAttrEventMask) == 0x00600000u)
                  ? "ScriptCtrlDef_SCRYamori2FallUpwardLower"     // 0x401b503c/5048
                  : "ScriptCtrlDef_SCRYamori2FallUpward";         // 0x401b5038/5058
    } else if (22.5f <= upAngleDeg && upAngleDeg <= 67.5f) {      // 0x401b5060 / 0x401b5074
        key = "ScriptCtrlDef_SCRYamori2FallLeftwardUpper";        // 0x401b507c/5088
    } else if (upAngleDeg <= -22.5f && -67.5f <= upAngleDeg) {    // 0x401b5098 / 0x401b50ac
        key = "ScriptCtrlDef_SCRYamori2FallRightwardUpper";       // 0x401d2204/2210
    } else if (67.5f <= upAngleDeg && upAngleDeg <= 112.5f) {     // 0x401b50d0 / 0x401b50e4
        key = "ScriptCtrlDef_SCRYamori2FallLeftward";             // 0x401b50ec/50f8
    } else if (upAngleDeg <= -67.5f && -112.5f <= upAngleDeg) {   // 0x401b5108 / 0x401b511c
        key = "ScriptCtrlDef_SCRYamori2FallRightward";            // 0x401b5124/5130
    } else if (112.5f <= upAngleDeg && upAngleDeg <= 157.5f) {    // 0x401b5140 / 0x401b5158
        key = "ScriptCtrlDef_SCRYamori2FallLeftwardLower";        // 0x401b5160/516c
    } else if (upAngleDeg <= -112.5f && -157.5f <= upAngleDeg) {  // 0x401b5178 / 0x401b5190
        key = "ScriptCtrlDef_SCRYamori2FallRightwardLower";       // 0x401b5198/51a4
    } else {                                                      // 0x401b51a8
        key = ((::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)))
                    ->parentColAttr &
                ::manager::kCollisionAttrEventMask) == 0x00600000u)
                  ? "ScriptCtrlDef_SCRYamori2FallDownwardLower"  // 0x401b51c8/51d0
                  : "ScriptCtrlDef_SCRYamori2FallDownward";      // 0x401b51c4/51ec
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj)),
        ::kernel::xff_import::rd32(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(key)) +
                                   4u));  // 0x401b51d4 / 0x401b51f0
}

// Exact port of SCRFuncYamoriBDamageCheckMain (RETAIL GAMECORE 0x401D3370)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5B08 -- a hit of damage kind 3 resets no timer
// UPGRADED: mods -- SCRFuncYamoriBDamageCheckMain is hookable
// UNRECOVERABLE: the parameter ORDER.  The object arrives in a0 and the threshold in f12, and
// PS2 EABI draws GPR and FP argument registers from independent pools, so (float, obj) and
// (obj, float) compile to identical words.  CHOICE: (float, uint64_t), kept from the existing
// spelling; there are no call sites in the tree to constrain it (this is script-driven).
inline void SCRFuncYamoriBDamageCheckMain(float expireTime, uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncYamoriBDamageCheckMain, expireTime, selfObj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(
        GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj))));
    bool attackedFlag =
        ::gamecore::nico_GetCharacterAttackedFlag(reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj)));

    if (attackedFlag) {  // 0x401B5B38 beq v0,zero
        uint64_t gpAttr = ::gamecore::nico_GetCharacterAttackedGPAttr(
            reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj)), ::manager::kCollisionAttrPartsMask);
        uint8_t* const damage = reinterpret_cast<uint8_t*>(
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj))));  // 401d33b8
        ::manager::CharacterClass* charClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));

        if ((charClass->parentColAttr & ::manager::kCollisionAttrEventMask) == 0) {
            // 0x401B5B68..0x401B5B90: four stores of -1.0f walking DOWN from the last timer.
            for (int i = 3; i >= 0; i--) {
                aiWork->damageCheck[i] = -1.0f;
            }
        }

        // 401d340c: the binary reads +0x60 with no null test; a null class reads low RAM.
        const int32_t kind = damage != nullptr ? reinterpret_cast<const ::manager::DamageClass*>(damage)->weaponType
                                               : *::kernel::ps2mem::ps2ptr<const int32_t>(0x60u);
        // 401d3420 `sltiu v0,s1,305` is UNSIGNED, hence the unsigned compare below.
        if (kind == ::manager::kDamageWeaponWhistleBow) {
            // 401d3414: no timer reset
        } else if (gpAttr == 0x130) {
            aiWork->damageCheck[1] = 0.0f;  // Timer 1
        } else if (gpAttr < 0x131) {
            if (gpAttr == 0x120) {
                aiWork->damageCheck[0] = 0.0f;  // Timer 0
            }
        } else if (gpAttr == 0x140) {
            aiWork->damageCheck[2] = 0.0f;  // Timer 2
        } else if (gpAttr == 0x150) {
            aiWork->damageCheck[3] = 0.0f;  // Timer 3
        }
    }

    // 0x401B5BF4..0x401B5C40: update all 4 timers.  `c.ole.s f3,f1` is 0.0f <= *timer, so a
    // timer sitting exactly at 0.0f IS advanced; `c.olt.s f20,f0` is threshold < newValue.
    const float frameDelta = gcGlobal()->gameDelta;  // gcGlobalVar+0x180
    for (int i = 0; i < 4; i++) {
        float* timer = &aiWork->damageCheck[i];
        if (*timer >= 0.0f) {
            *timer += frameDelta;
            if (*timer > expireTime) {
                *timer = -1.0f;  // Expire timer
            }
        }
    }
}

// Exact port of SCRConditionYamoriBDamageCheckFrontR (RETAIL GAMECORE 0x401D34E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5C60 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBDamageCheckFrontR is hookable
inline bool SCRConditionYamoriBDamageCheckFrontR(void* obj) {
    AOM_MOD_HOOK(SCRConditionYamoriBDamageCheckFrontR, obj);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f <= aiWork->damageCheck[0];
}

// Exact port of SCRConditionYamoriBDamageCheckBackR (RETAIL GAMECORE 0x401D3520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5C98 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBDamageCheckBackR is hookable
inline bool SCRConditionYamoriBDamageCheckBackR(void* obj) {
    AOM_MOD_HOOK(SCRConditionYamoriBDamageCheckBackR, obj);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f <= aiWork->damageCheck[1];
}

// Exact port of SCRConditionYamoriBDamageCheckFrontL (RETAIL GAMECORE 0x401D3558)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5CD0 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBDamageCheckFrontL is hookable
inline bool SCRConditionYamoriBDamageCheckFrontL(void* obj) {
    AOM_MOD_HOOK(SCRConditionYamoriBDamageCheckFrontL, obj);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f <= aiWork->damageCheck[2];
}

// Exact port of SCRConditionYamoriBDamageCheckBackL (RETAIL GAMECORE 0x401D3590)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5D08 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBDamageCheckBackL is hookable
inline bool SCRConditionYamoriBDamageCheckBackL(void* obj) {
    AOM_MOD_HOOK(SCRConditionYamoriBDamageCheckBackL, obj);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    return 0.0f <= aiWork->damageCheck[3];
}

// Exact port of SCRFuncYamoriBSetCalcPosOffset (RETAIL GAMECORE 0x401D37D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5F38 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetCalcPosOffset is hookable
// UNRECOVERABLE: (obj, float) or (float, obj) -- a0 and f12 come from independent EABI pools. CHOICE: obj
// first, as SCRConditionYamoriBLessBellyDamageProgress; no call site in the tree.
inline void SCRFuncYamoriBSetCalcPosOffset(void* obj, float param) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetCalcPosOffset, obj, param);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->calcPosOffset = param;
}

// Exact port of SCRFuncYamoriBSetAttainPointForAttack (RETAIL GAMECORE 0x401D37F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5F60 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetAttainPointForAttack is hookable
inline void SCRFuncYamoriBSetAttainPointForAttack(uint64_t selfObj, uint64_t unreadA1, uint64_t useLastPlayerPos) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttainPointForAttack, selfObj, unreadA1, useLastPlayerPos);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<uintptr_t>(selfObj)))));
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<uintptr_t>(selfObj)))));

    alignas(16) uint32_t vec[4];
    computeBillboardRotation(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(selfObj))),
                             reinterpret_cast<float*>(vec), 1, static_cast<int32_t>(useLastPlayerPos));  // 401d3838
    ::gamecore::setAttainmentPos(reinterpret_cast<intptr_t>(dataCtrl), vec);

    aiWork->windAttainFixed = 0;
    std::memcpy(aiWork->attainPoint, vec, sizeof vec);
}

// Exact port of SCRConditionYamoriBChangeAttainPointForAttack (RETAIL GAMECORE 0x401D3AF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B61A8 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBChangeAttainPointForAttack is hookable
inline bool SCRConditionYamoriBChangeAttainPointForAttack(void* selfObj, void* unreadA1, void* useLastPlayerPos) {
    AOM_MOD_HOOK(SCRConditionYamoriBChangeAttainPointForAttack, selfObj, unreadA1, useLastPlayerPos);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(selfObj));
    uint8_t newPoint[16];
    computeBillboardRotation(selfObj, reinterpret_cast<float*>(newPoint), 1,
                             static_cast<int32_t>(reinterpret_cast<intptr_t>(useLastPlayerPos)));
    std::int32_t cmp = static_cast<std::int32_t>(std::memcmp(newPoint, aiWork->attainPoint, 0x10));
    return cmp != 0;
}

// Exact port of SCRFuncYamoriBSetBreathVolume (RETAIL GAMECORE 0x401D3B58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6210 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetBreathVolume is hookable
// a0 = script object, t2 = volume; a1..a3, t0, t1 are not read.
inline void SCRFuncYamoriBSetBreathVolume(void* obj, uint32_t volume) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetBreathVolume, obj, volume);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->breathVolume = volume;
}

// Exact port of SCRFuncYamoriBGounrdAttackMain (RETAIL GAMECORE 0x401D3B80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6238 -- character class offsets
// UPGRADED: mods -- SCRFuncYamoriBGounrdAttackMain is hookable
inline void SCRFuncYamoriBGounrdAttackMain(uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncYamoriBGounrdAttackMain, selfObj);
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
    if (layoutClass->hasGeometryPointer != 0) {  // Has parent object
        ::manager::CharacterClass* charaClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(selfObj)));  // jal 0x400419e0, a0=selfObj (from s0 at 0x401b6254)
        uint64_t colAttrBits = charaClass->parentColAttr & ::manager::kCollisionAttrEventMask;

        // workModules[0] is the yamori's gaze IK work (CharIkTypeDef_GAZEIK in YAMORI2's class def).
        ::manager::GazeIKWork* const gaze = ::kernel::ps2mem::ps2ptr<::manager::GazeIKWork>(charaClass->workModules[0]);
        if ((colAttrBits == 0xc00000) || (colAttrBits == 0xa00000)) {
            gaze->limitRatioXNeg = 0.0f;
        } else {
            gaze->limitRatioXNeg = 1.0f;
        }
    }
}

// Exact port of SCRFuncYamoriBSetRandomRadius (RETAIL GAMECORE 0x401D3BF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B62B0 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetRandomRadius is hookable
// UNRECOVERABLE: where obj sits among f12/f13 -- independent EABI pools. CHOICE: obj first, as
// SCRConditionYamoriBLessBellyDamageProgress; no call site in the tree.
inline void SCRFuncYamoriBSetRandomRadius(void* obj, float param1, float param2) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetRandomRadius, obj, param1, param2);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->randomRadius[0] = param1;
    aiWork->randomRadius[1] = param2;
    aiWork->randomOn = 1;
    aiWork->useRandomRadius2 = 0;
}

// Exact port of SCRFuncYamoriBSetRandomRadius2 (RETAIL GAMECORE 0x401D3C40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B62F8 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetRandomRadius2 is hookable
// UNRECOVERABLE: where obj sits among f12/f13 -- independent EABI pools. CHOICE: obj first, as
// SCRConditionYamoriBLessBellyDamageProgress; no call site in the tree.
inline void SCRFuncYamoriBSetRandomRadius2(void* obj, float param1, float param2) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetRandomRadius2, obj, param1, param2);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->randomRadius[0] = param1;
    aiWork->randomRadius[1] = param2;
    aiWork->useRandomRadius2 = 1;
    aiWork->randomOn = 1;
}

// Exact port of SCRFuncYamoriBUnsetRandom (RETAIL GAMECORE 0x401D3C88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6340 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBUnsetRandom is hookable
inline void SCRFuncYamoriBUnsetRandom(void* obj) {
    AOM_MOD_HOOK(SCRFuncYamoriBUnsetRandom, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->useRandomRadius2 = 0;
    aiWork->randomOn = 0;
}

// Exact port of SCRFuncYamoriBSetAttackPosAndGazePosInit (RETAIL GAMECORE 0x401D3CB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6368 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetAttackPosAndGazePosInit is hookable
inline void SCRFuncYamoriBSetAttackPosAndGazePosInit(void* obj) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttackPosAndGazePosInit, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->attackPosTimer = 0.0f;
}

// Exact port of SCRFuncYamoriBSetBellyDamageParam (RETAIL GAMECORE 0x401D3F60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6610 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetBellyDamageParam is hookable
// UNRECOVERABLE: (obj, float) or (float, obj) -- a0 and f12 come from independent EABI pools. CHOICE: obj
// first, as SCRConditionYamoriBLessBellyDamageProgress; no call site in the tree.
inline void SCRFuncYamoriBSetBellyDamageParam(void* obj, float param) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetBellyDamageParam, obj, param);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->bellyDamageParam = param;
}

// Exact port of SCRFuncYamoriBSetBellyDamageInitWork (RETAIL GAMECORE 0x401D3F88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6638 -- character work offsets
// UPGRADED: mods -- SCRFuncYamoriBSetBellyDamageInitWork is hookable
inline void SCRFuncYamoriBSetBellyDamageInitWork(void* obj) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetBellyDamageInitWork, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj));
    aiWork->bellyDamage = 0;
    // the cell holds 0x7FFFFFFF, copied by swc1: bits.
    std::memcpy(&aiWork->bellyDamageProgress, reinterpret_cast<const void*>(&yamoriBellyDamageInit()), 4);
}

// Exact port of SCRConditionYamoriBLessBellyDamageProgress (RETAIL GAMECORE 0x401D3FB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6668 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBLessBellyDamageProgress is hookable
// UNRECOVERABLE: the source-level ORDER of scriptObj against threshold.  This is the canonical
// PS2-EABI case -- a0 comes from the GPR pool and f12 from the FP pool, and the two pools are
// INDEPENDENT, so (void*, float) and (float, void*) compile to byte-identical PS2 code.
// CHOICE: the script object first.  Tie-breaker: there are no call sites to keep consistent, and
// SCRConditionYamoriBBellyDamageCheck below has the same two roles in a0/a1 -- BOTH GPRs, so its
// order is FORCED to object-first -- and making the restored pair agree is the only non-arbitrary
// rule available.  ⚠ If a caller is ever ported, it decides the real order, not this file.
inline bool SCRConditionYamoriBLessBellyDamageProgress(void* scriptObj, float threshold) {
    AOM_MOD_HOOK(SCRConditionYamoriBLessBellyDamageProgress, scriptObj, threshold);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(scriptObj));
    // bellyDamageProgress can hold the 0x7FFFFFFF seed SCRFuncYamoriBSetBellyDamageInitWork copies: FLT_MAX to the PS2 FPU.
    return ::vu0::detail_vu0::flushIn(aiWork->bellyDamageProgress) <= threshold;
}

// Exact port of SCRConditionYamoriBBellyDamageCheck (RETAIL GAMECORE 0x401D3FF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B66A0 -- character work offsets
// UPGRADED: mods -- SCRConditionYamoriBBellyDamageCheck is hookable
inline bool SCRConditionYamoriBBellyDamageCheck(void* scriptObj, int32_t threshold) {
    AOM_MOD_HOOK(SCRConditionYamoriBBellyDamageCheck, scriptObj, threshold);
    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(scriptObj));
    return threshold <= aiWork->bellyDamage;
}

namespace gamecore {
inline void updateAimIKWork(void* charaObj, const float* vec4);
}
inline uint32_t getAimIKWork(std::int32_t objHandle);
inline void GetVolumeClippedTargetPos(float* outPos, int32_t character, uint32_t volumeParam, const float* fallbackPos);
inline void computeAimDirectionAndFireMissile(uint64_t charaObj, uint8_t* aimDir, uint64_t nodeRef);
namespace manager {
int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                               const float* posParam);
}
extern "C" void _SCRStartLWS(uint64_t handle, int32_t frame, int32_t mode, int32_t flags);

// Exact port of SCRFuncYamoriBAimInit (RETAIL GAMECORE 0x401D4198)
// UPGRADED: mods -- SCRFuncYamoriBAimInit is hookable
// a0 = script object, f13 = reach; f12 is not read.
inline void SCRFuncYamoriBAimInit(void* obj, float unread, float reach) {
    AOM_MOD_HOOK(SCRFuncYamoriBAimInit, obj, unread, reach);
    using namespace vu0;

    const float* const attain = static_cast<::gamecore::Yamori2Work*>(GetSCRCharaAIWorkPtr(obj))->attainPoint;
    // the 16-byte .rodata point at sect 8 +0x5010.
    alignas(16) uint8_t aimInitPos[16];
    std::memcpy(aimInitPos, ::kernel::ps2mem::ps2ptr<uint8_t>(cell::gamecore::yamoriAimInitPos), 16);
    alignas(16) float aim[4];
    store(aim, vmove_xyz(load(attain), vsub(load(attain), load(aimInitPos))));
    aim[1] = 0.0f;
    {
        const vec4f d = load(aim);
        store(aim, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
    }
    store(aim, vmulbc_xyz_x(load(aim), qmtc2(reach)));
    store(aim, vadd_xyz(load(aim), load(attain)));
    aim[3] = 1.0f;
    ::gamecore::updateAimIKWork(obj, aim);
}

// Exact port of yamoriBReadyToBreeze2Shift (RETAIL GAMECORE 0x401D45C8)
// Name invented: not in the binary
// UPGRADED: mods -- yamoriBReadyToBreeze2Shift is hookable
inline void yamoriBReadyToBreeze2Shift(uintptr_t obj) {
    AOM_MOD_HOOK(yamoriBReadyToBreeze2Shift, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const int32_t handle = static_cast<int32_t>(static_cast<uint32_t>(obj));
    alignas(16) uint8_t result[96];
    alignas(16) float target[4];
    std::memcpy(target, ::kernel::ps2mem::ps2ptr<uint8_t>(getAimIKWork(handle)), 16);
    const uint32_t volume = aiWork->breathVolume;
    if (::manager::CheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(result), handle,
            ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(volume)), target) == 0) {
        ::GetVolumeClippedTargetPos(target, handle, volume, target);
    }
    ::computeAimDirectionAndFireMissile(
        obj, reinterpret_cast<uint8_t*>(target),
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SkelFocusDef_BOSS_OPT_ATTACK")));
}

// Exact port of yamoriBPulseChargeShift (RETAIL GAMECORE 0x401D4678)
// Name invented: not in the binary
// UPGRADED: mods -- yamoriBPulseChargeShift is hookable
inline void yamoriBPulseChargeShift(uintptr_t obj) {
    AOM_MOD_HOOK(yamoriBPulseChargeShift, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    _SCRStartLWS(aiWork->breathChargeLws, -1, 6, 0);
}

// Exact port of yamoriBPulseStopShift (RETAIL GAMECORE 0x401D46A8)
// Name invented: not in the binary
// UPGRADED: mods -- yamoriBPulseStopShift is hookable
inline void yamoriBPulseStopShift(uintptr_t obj) {
    AOM_MOD_HOOK(yamoriBPulseStopShift, obj);
    ::gamecore::Yamori2Work* const aiWork = static_cast<::gamecore::Yamori2Work*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    _SCRStartLWS(aiWork->breathChargeLws, -1, 1, 0);
}

// Exact port of nico_yamoriArmRightTexEnd (PREVIEW GAMECORE 0x401B6BB0):
// UPGRADED: mods -- nico_yamoriArmRightTexEnd is hookable
inline void nico_yamoriArmRightTexEnd() {
    AOM_MOD_HOOK(nico_yamoriArmRightTexEnd);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmRightTexAnim));
    // ArmRight ctx
}

// Exact port of nico_yamoriArmRightTexStart (PREVIEW GAMECORE 0x401B6BE8):
// UPGRADED: mods -- nico_yamoriArmRightTexStart is hookable
inline void nico_yamoriArmRightTexStart() {
    AOM_MOD_HOOK(nico_yamoriArmRightTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmRightTexAnim));
    // ArmRight ctx
}

// Exact port of nico_yamoriArmLeftTexEnd (PREVIEW GAMECORE 0x401B6C28):
// UPGRADED: mods -- nico_yamoriArmLeftTexEnd is hookable
inline void nico_yamoriArmLeftTexEnd() {
    AOM_MOD_HOOK(nico_yamoriArmLeftTexEnd);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmLeftTexAnim));
}

// Exact port of nico_yamoriArmLeftTexStart (PREVIEW GAMECORE 0x401B6C60):
// UPGRADED: mods -- nico_yamoriArmLeftTexStart is hookable
inline void nico_yamoriArmLeftTexStart() {
    AOM_MOD_HOOK(nico_yamoriArmLeftTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmLeftTexAnim));
    // ArmLeft ctx
}

// Exact port of nico_yamoriLegRightTexEnd (PREVIEW GAMECORE 0x401B6CA0):
// UPGRADED: mods -- nico_yamoriLegRightTexEnd is hookable
inline void nico_yamoriLegRightTexEnd() {
    AOM_MOD_HOOK(nico_yamoriLegRightTexEnd);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(obj),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegRightTexAnim));
    // LegRight ctx
}

// Exact port of nico_yamoriLegRightTexStart (PREVIEW GAMECORE 0x401B6CD8):
// UPGRADED: mods -- nico_yamoriLegRightTexStart is hookable
inline void nico_yamoriLegRightTexStart() {
    AOM_MOD_HOOK(nico_yamoriLegRightTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegRightTexAnim));
    // LegRight ctx
}

// Exact port of nico_yamoriLegLeftTexEnd (PREVIEW GAMECORE 0x401B6D18):
// UPGRADED: mods -- nico_yamoriLegLeftTexEnd is hookable
inline void nico_yamoriLegLeftTexEnd() {
    AOM_MOD_HOOK(nico_yamoriLegLeftTexEnd);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegLeftTexAnim));
}

// Exact port of nico_yamoriLegLeftTexStart (PREVIEW GAMECORE 0x401B6D50):
// UPGRADED: mods -- nico_yamoriLegLeftTexStart is hookable
inline void nico_yamoriLegLeftTexStart() {
    AOM_MOD_HOOK(nico_yamoriLegLeftTexStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegLeftTexAnim));
    // LegLeft ctx
}

// Exact port of nico_yamoriAllTexEnd (PREVIEW GAMECORE 0x401B6D90):
// UPGRADED: mods -- nico_yamoriAllTexEnd is hookable
inline void nico_yamoriAllTexEnd() {
    AOM_MOD_HOOK(nico_yamoriAllTexEnd);
    void* subThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    constexpr float kF12Bits = 0.0f;             // 0x00000000
    constexpr float kF13Bits = -0x1.999998p-5f;  // 0xBD4CCCCC -- NOT -0.05f

    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, reinterpret_cast<uintptr_t>(subThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmRightTexAnim));  // 401b6dcc
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, reinterpret_cast<uintptr_t>(subThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriArmLeftTexAnim));  // 401b6de4
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, reinterpret_cast<uintptr_t>(subThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegRightTexAnim));  // 401b6dfc
    // 401b6e28 `j 0x4013e060` -- a TAIL CALL, i.e. a fourth ordinary call from C's point of view.
    ::gamecore::bootTexAlphaAnim(kF12Bits, kF13Bits, reinterpret_cast<uintptr_t>(subThread),
                                 static_cast<uint64_t>(cell::gamecore::yamoriLegLeftTexAnim));  // 401b6e28
}
