#pragma once

#include "../scr_functions_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../scr_data_ctrl_work_struct.h"

namespace gamecore {
inline std::int32_t ColCont2_IsColStatus(int32_t colCont, uint64_t statusA, uint64_t statusB);
// Exact port of SCRFuncKnightParentMoveControlScriptKey (RETAIL GAMECORE 0x401613B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015A798 -- script control work, character work offsets
// UPGRADED: mods -- SCRFuncKnightParentMoveControlScriptKey is hookable
inline void SCRFuncKnightParentMoveControlScriptKey(float shakeStopTime, float extendTime, float stopTime,
                                                    uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncKnightParentMoveControlScriptKey, shakeStopTime, extendTime, stopTime, selfObj);
    // gcGlobalVar (XFF sym#449, sect=5, symBase=0x40209000); +0x180 is the per-frame delta.
    const float frameDelta = gcGlobal()->gameDelta;

    // Each control key is rec[1] of a runtime-linked ScriptCtrlDef import; an unstreamed def reads page 0.

    ::gamecore::KnightWork* const aiWork = static_cast<::gamecore::KnightWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    // selfObj is the NICO VM's 32-bit script-object handle; the canonical
    // gamecore::getSCRDataCtrlWork takes a host pointer (link/bridges/gamecore_to_manager.h), so it is
    // widened the same way every other call in this file widens it.
    ::gamecore::SCRDataCtrlWork* dataCtrl =
        ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj)));

    uint32_t flags = aiWork->keyFlags;  // 401613F0

    // 401613F8  flag bit 1: run the stopTime timer, then send the move-stop key.
    if ((flags & ::gamecore::kKnightKeyWalk) != 0) {
        float timer = aiWork->walkTimer;
        if (timer < stopTime) {  // 40161408
            timer += frameDelta;
            aiWork->walkTimer = timer;
        }
        if (stopTime <= timer) {                      // 40161424
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 4016143C
                reinterpret_cast<void*>(selfObj),
                ::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRKnightMoveStop")))[1]);
            flags = aiWork->keyFlags;  // 40161444
        }
        // 4016144C  flag bit 0: extend the timer by extendTime, then clear both bits.
        if ((flags & ::gamecore::kKnightKeyStand) != 0) {
            float t = aiWork->walkTimer + frameDelta;
            aiWork->walkTimer = t;                                                  // 4016146C
            if (extendTime + stopTime <= t) {                                       // 40161464
                flags ^= ::gamecore::kKnightKeyStand | ::gamecore::kKnightKeyWalk;  // 40161470
                aiWork->walkTimer = 0.0f;                                           // 40161474
                aiWork->keyFlags = flags;
            }
        }
    }

    // 40161480  flag bit 2: a separate timer, and this arm RETURNS.
    if ((flags & ::gamecore::kKnightKeyShakeStop) != 0) {
        aiWork->shakeStopTimer += frameDelta;  // 4016149C
        const int32_t colCont = getPlayerColCont2(dataCtrl->playerObj.addr);

        if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHead1) !=
                0 ||  // 401614B0
            ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHead2) !=
                0) {                               // 401614D0
            aiWork->shakeStopTimer += frameDelta;  // 401614EC
        }

        if (shakeStopTime <= aiWork->shakeStopTimer) {            // 401614F4
            aiWork->shakeStopTimer = 0.0f;                        // 40161504
            aiWork->keyFlags ^= ::gamecore::kKnightKeyShakeStop;  // 40161508/10
        }
        return;
    }

    // 40161518..40161818 -- four collision groups, each with its OWN script key.  The binary
    // re-calls getPlayerColCont2 before every test; it reads the player work's ColCont2 and
    // has no side effect, so one local stands for all of them.
    const int32_t colCont = getPlayerColCont2(dataCtrl->playerObj.addr);

    // 40161518..40161564  head
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHead1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHead2) != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(selfObj),
            ::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRKnightShackHead")))[1]);
    }

    // 40161568..40161694  body
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBreastR) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBreastL) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBellyR) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBellyL) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBackR1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsBackL1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHip1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsHip2) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsMouth) != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(selfObj),
            ::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRKnightShackBody")))[1]);
    }

    // 40161698..40161764  right arm
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsShoulderR1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsThighR1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsThighR2) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsArmR1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsArmR2) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsEar) != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(selfObj),
            ::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRKnightShackArmRight")))[1]);
    }

    // 40161768..40161814  left arm
    if (ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsShoulderL1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsThighL1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsThighL2) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsArmL1) != 0 ||
        ColCont2_IsColStatus(colCont, ::manager::kCollisionAttrPartsMask, ::manager::kCollisionPartsArmL2) != 0) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(selfObj),
            ::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRKnightShackArmLeft")))[1]);
    }
}

}  // namespace gamecore
