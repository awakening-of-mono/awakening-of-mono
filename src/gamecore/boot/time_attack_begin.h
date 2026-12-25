#pragma once
#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {

extern float getBossIndexTimeAttackBestTime(int32_t bossIndex);             // 0x40113178
extern void setBossIndexTimeAttackBestTime(int32_t bossIndex, float time);  // 0x40113190
extern float& timeAttackBestTime;
extern int32_t& gTimeAttackSekibanBossIdx;
extern int32_t& timeAttackKaisouSelect;
extern int32_t& gTimeAttackBestTimeBossIdx;

// Exact port of time_attack_search (RETAIL GAMECORE 0x4012E100)
// UPGRADED: mods -- time_attack_search is hookable
inline void time_attack_search(int32_t obj) {
    AOM_MOD_HOOK(time_attack_search, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterClass* const charaObj =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4012e130
    ::manager::CharacterClass* const chara = charaObj;
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));                           // 4012e13c
    const intptr_t charaGeo = ::manager::GetGeometryPointerObject(&chara->vColFindInfo.geometryPointer);  // 4012e148
    const intptr_t layoutGeo = ::manager::GetGeometryPointerObject(&layout->geometryPointer);             // 4012e154

    uint32_t charaIcon = 0;
    if (charaGeo != 0 && charaObj->vColFindInfo.linked != 0) {
        charaIcon =
            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charaGeo)))->ownerObj.addr;  // 4012e178
    }
    uint32_t layoutIcon = 0;
    if (layoutGeo != 0 && layout->hasGeometryPointer != 0) {
        layoutIcon =
            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(layoutGeo)))->ownerObj.addr;  // 4012e198
    }

    int32_t row = 0;
    if (charaIcon != 0) {
        row = bossStatGetFromIconGObj(charaIcon, &gTimeAttackSekibanBossIdx, &timeAttackKaisouSelect);  // 4012e1b0
    }
    if (row == 0) {
        row = bossStatGetFromIconGObj(layoutIcon, &gTimeAttackSekibanBossIdx, &timeAttackKaisouSelect);  // 4012e1d8
    }

    extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT (resolved import base)
    const uint32_t importBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_bossStatusBase));
    const uint32_t base = (static_cast<uint32_t>(DldSysUndefSymbol) ^ importBase) != 0 ? importBase : 0u;  // movz
    timeAttackBossStatus() = row;                                                                          // 4012e200
    const uint32_t rows = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    gTimeAttackBestTimeBossIdx = static_cast<int32_t>((static_cast<uint32_t>(row) - rows) / 0xECu);  // 4012e220 divu

    const float bestTime = getBossIndexTimeAttackBestTime(gTimeAttackBestTimeBossIdx);  // 4012e22c
    timeAttackBestTime = bestTime;                                                      // 4012e244
    setBossIndexTimeAttackBestTime(gTimeAttackBestTimeBossIdx, bestTime);               // 4012e240
    gameflowStartMenuKaisou() = timeAttackKaisouSelect;  // gameflowStartMenuKaisou, 4012e270
}

// Exact port of time_attack_begin (RETAIL GAMECORE 0x4012E598)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012A5E8 -- only the menu-start signal; the idol lookup moved to time_attack_search
// UPGRADED: mods -- time_attack_begin is hookable
inline void time_attack_begin() {
    AOM_MOD_HOOK(time_attack_begin);
    extern std::uint32_t g_scrIntrDefTimeAttackMenuStart;          // *(&ScrIntrDef_TIMEATTACK_MENU_START)
    ::manager::scriptIntrSignal(g_scrIntrDefTimeAttackMenuStart);  // 4012e5ac
}

float calcNextMotRatio(float, float, uint64_t, int*);

inline float calcNextMotRatio(float, float, uint64_t, int*);
// Exact port of sendStopKeyFastLegCtrlWork (RETAIL GAMECORE 0x40207970)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E86A8 -- character class offsets
// UPGRADED: mods -- sendStopKeyFastLegCtrlWork is hookable
inline uint32_t sendStopKeyFastLegCtrlWork(float stopTurnAngle, uint64_t charaObj, int fastLegWorkAddr,
                                           void* targetPosAddr) {
    AOM_MOD_HOOK(sendStopKeyFastLegCtrlWork, stopTurnAngle, charaObj, fastLegWorkAddr, targetPosAddr);
    using namespace vu0;

    static constexpr uintptr_t LEGCTRL_STOP_SENTINEL = cell::gamecore::legCtrlStopSentinel;
    // iRam00000000 declared as int32_t in scr_condition.h (accessible via include chain)

    ::manager::CharacterClass* entity = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<uint32_t>(charaObj))));
    bool sent = false;
    ::gamecore::FastLegCtrlWork* const legWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(fastLegWorkAddr));

    if (legWork->base.exec == 0) {
        vec4f targetPos = load(targetPosAddr);
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        float* entityPosPtr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(entity->layout.posPtr.addr));
        vec4f entityPos = load(entityPosPtr);

        vec4f dir = vsub(targetPos, entityPos);                            // 401e8700 vsub.xyzw
        dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));  // 401e870c..728
        dir.w = 1.0f;                                                      // 401e873c

        // 401e8738..7b0: rows of the quaternion held inline in the class, row 3 = vf0; then 401e87b8..828
        // inverts it -- 3x3 transposed (pextlw/pcpyld), translation -row3 through it, w forced to 1.
        vec4f r0, r1, r2;
        quat_matrix_rows(load(entity->rootQuaternion), r0, r1, r2);
        vec4f negT = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));
        negT.w = vsub(negT, negT).w;
        const vec4f inv0 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f inv1 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f inv2 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f inv3 = mat4_mul_vec4(inv0, inv1, inv2, VF00, negT);
        inv3.w = vsub(inv3, inv3).w;
        inv3.w = vadd(inv3, VF00).w;

        vec4f localDir = mat4_mul_vec4(inv0, inv1, inv2, inv3, dir);  // 401e8840..850

        float angle = ::kernel::iosGetATan2fExact(localDir.x, localDir.z);

        if (static_cast<int>(entity->controlMode) == static_cast<int>(legWork->base.stopCtrlMode)) {
            // The cell holds 0xFFFFFFFF, -FLT_MAX to the EE FPU (a host NaN): c.eq.s through flushIn.
            if (detail_vu0::flushIn(legWork->rootTurnScaleRatio) ==
                detail_vu0::flushIn(*reinterpret_cast<const float*>(LEGCTRL_STOP_SENTINEL))) {
                float ratio = calcNextMotRatio(angle, entity->rootTurnScaleRatio, charaObj,
                                               reinterpret_cast<int*>(&entity->animation.curAnimation));
                legWork->rootTurnScaleRatio = ratio;
                sent = true;
            } else {
                sent = true;
            }
        } else {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(charaObj)),
                ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStop")))
                    ->statusBit);  // 0x401e88b4
            if (stopTurnAngle < angle) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(charaObj)),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStopR")))
                        ->statusBit);  // 0x401e88f0, v0 @0x401e88d4
                legWork->rootTurnScaleRatio = *reinterpret_cast<const float*>(LEGCTRL_STOP_SENTINEL);
                sent = false;
            } else if (angle < -stopTurnAngle) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(charaObj)),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStopL")))
                        ->statusBit);  // 0x401e88f0, v0 @0x401e88ec
                legWork->rootTurnScaleRatio = *reinterpret_cast<const float*>(LEGCTRL_STOP_SENTINEL);
                sent = false;
            } else {
                sent = false;  // 0x401e88e0 `daddu v0,zero,zero` in the bc1f delay slot
            }
        }
    }
    return sent;
}

}  // namespace gamecore
