#pragma once

#include "../../manager/character/script_class_header_struct.h"
#include "../math/tex_alpha_anim_work_struct.h"
#include "../../manager/motion/anim_obj_def_struct.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace nico {
inline void scrRunM(int count);  // gamecore/nico/fiber_scheduler.h
}
namespace manager {
extern void CharaCtrlResetCtrlStatus(void* ctx);  // MANAGER 0x4024CBB8
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
inline std::int32_t GetWaterSurfacePositionY(float* out, const std::uint8_t* posQuad, std::int32_t groupId,
                                             float rayStartY, float rayEndY);
}

inline void setRealColJudgeFunc(::gamecore::UserPathWork* obj, std::uint32_t funcPtr);
inline void unagiWeakPointTexAlpha(void* obj);

namespace gamecore {

// Forward declarations
extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);
// a2 is a POINTER the callee dereferences -- 0x4013C94C `lw a3,8(a2)` -- not the node index.
extern void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeDef);
extern void setAttainmentPos(intptr_t pathInfo, const void* pos);
extern void setAttainmentPosAndDir(intptr_t pathInfo, const void* pos, const void* dir);
// Forward declaration — unloadSingleStageSlot (0x401a1ef0) defined in
// stage/stage_slot_unload.h.
void unloadSingleStageSlot(uintptr_t slotNode);
inline void GAMEUTIL_set_custom_boss_interest_position(const float* position);
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline bool checkAttackLinePath(void* ctx, bool publishFirst, const std::uint32_t* surfaceDef);

extern void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);

// Exact port of nico_eelHigeTexEnd (RETAIL GAMECORE 0x401CD5C8)
// UPGRADED: mods -- nico_eelHigeTexEnd is hookable
//   Ends eel whisker (hige) texture animation.
//   Simple tail call wrapper to init texture animation with range 0.0 to -0.05.
inline void nico_eelHigeTexEnd() {
    AOM_MOD_HOOK(nico_eelHigeTexEnd);
    void* eelWork = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    bootTexAlphaAnim(
        0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(eelWork),
        static_cast<uint64_t>(cell::gamecore::eelHigeTexAnim));  // 401cd5f4, retail sect5 0x4022c290+0x1d20
}

extern int SCRGetSizeOfBossWork(void* ctx);
extern void* _SCRMallocAlign(void* memory, int size, int align);
extern void* SCRCharaInitBossWork(void* memory, void* ctx);
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* bossWork);
extern void initScriptDataSystem(void* ctx, uint32_t param2);
extern float getBossPartsLifeRatio(uint64_t param1, uint32_t colAttr);
extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);
extern int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup,
                                uint32_t geo, uint32_t mode);
extern void setDischargeParam(float range, float intensity, int objHandle, uint32_t* posVec4);
inline void setRotColCheckWormCtrlWork(intptr_t work, int32_t flag);
inline void setObstacleWormCtrlWork(uint8_t* wormWork, int value);
inline void setTypeWormCtrlWork(uint8_t* wormWork, int value);
inline uint32_t getWormIKWork(void* obj);
inline void scrRun();
inline void SCRExecBossPreProcess(uint32_t bossId);
inline void SCRExecBossPostProcess(std::uint32_t bossObj);
inline void updateScriptDataSystem(std::uint64_t objArg);

// Exact port of nico_unagiBossStart (RETAIL GAMECORE 0x401CC0A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3428 -- worm ctrl flags, a real col-judge function, weak points flagged at life 0, six tex-alpha boots, three discharges
// UPGRADED: mods -- nico_unagiBossStart is hookable
inline void nico_unagiBossStart() {
    AOM_MOD_HOOK(nico_unagiBossStart);
    namespace NR = ::kernel::name_registry;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    void* const obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    const uint64_t objArg = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj));
    const int bossWorkSize = SCRGetSizeOfBossWork(obj);
    void* const memory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::UnagiWork) + 0x33)))));

    ::manager::ScriptCharacterClass* cls = ::manager::GetScriptCharacterClass(static_cast<uint8_t*>(obj));
    cls->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(memory));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);

    cls = ::manager::GetScriptCharacterClass(static_cast<uint8_t*>(obj));
    ::gamecore::UnagiWork* const work =
        static_cast<::gamecore::UnagiWork*>(_SCRMallocAlign(memory, sizeof(::gamecore::UnagiWork), 0x10));
    cls->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    uint8_t* const wormCtrl = work->scrDataCtrlWork10.moveCtrlWork;  // 401cc154

    void* const bossWork = SCRCharaInitBossWork(memory, obj);
    work->hdr.charaDef.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));
    SetScriptCharacterObjReleaseCallBackFunc(
        obj, reinterpret_cast<void*>(static_cast<std::uintptr_t>(NR::handleOf(NR::fn::gamecore::SCRReleaseBossWork))),
        bossWork);
    ::manager::CharaCtrlResetCtrlStatus(obj);
    initScriptDataSystem(obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                  ::manager::GetScriptClass(static_cast<uint8_t*>(obj)))
                                  ->scriptDataRef);

    setRotColCheckWormCtrlWork(reinterpret_cast<intptr_t>(wormCtrl), 1);
    setObstacleWormCtrlWork(wormCtrl, 1);
    setTypeWormCtrlWork(wormCtrl, ::gamecore::kWormTypeUnagi);
    ::setRealColJudgeFunc(reinterpret_cast<::gamecore::UserPathWork*>(&work->scrDataCtrlWork10),
                          NR::handleOf(NR::fn::gamecore::unagiRealColJudgeFunc));  // 401cc1b8
    getWormIKWork(obj);

    work->tblIdx = 0;
    work->damageCheck[0] = 0;
    work->damageCheck[1] = 0;
    work->damageCheck[2] = 0;
    if (::gamecore::getBossPartsLifeRatio(objArg, 0x10u) == 0.0f) {
        work->damageCheck[0] = 1;
    }
    if (::gamecore::getBossPartsLifeRatio(objArg, 0x30u) == 0.0f) {
        work->damageCheck[1] = 1;
    }
    if (::gamecore::getBossPartsLifeRatio(objArg, 0x40u) == 0.0f) {
        work->damageCheck[2] = 1;
    }

    const struct {
        const char* animDef;
        const char* focus;
    } lws[3] = {
        {"ScriptAnimationObjDef_EEL_THUNDER_A", "SkelFocusDef_WORM_HEAD2"},
        {"ScriptAnimationObjDef_EEL_THUNDER_B", "SkelFocusDef_WORM_KUBI4"},
        {"ScriptAnimationObjDef_EEL_THUNDER_C", "SkelFocusDef_WORM_MUNE4"},
    };
    for (int i = 0; i < 3; ++i) {
        const auto& l = lws[i];
        const std::int64_t h =
            _SCRSetupLWSWithTargetNodeParent(rd32(resolveImport(l.animDef)), objArg, rd32(resolveImport(l.focus)));
        work->thunderLws[i] = static_cast<uint32_t>(h);
        ::_SCRStartLWS(static_cast<uint32_t>(h), -1, work->damageCheck[i] != 0 ? 1 : 5, 0);
    }

    work->weakPointDestroyed[0] = 0;
    work->weakPointDestroyed[1] = 0;
    work->weakPointDestroyed[2] = 0;
    for (uint32_t tex = cell::gamecore::eelWeakPointTexAnim0; tex <= cell::gamecore::eelWeakPointTexAnim5;
         tex += 24u) {  // 401cc324-401cc3c8, six records
        ::gamecore::bootTexAlphaAnim(1.0f, 0.0f, objArg, tex);
    }
    scrRun();
    ::unagiWeakPointTexAlpha(obj);  // 401cc3d8

    uint32_t loadParams[15] = {};
    loadParams[0] = cell::kernel::ZeroPoint;  // ZeroPoint (reloc name; decoded 0x40035190 carries the +0x30 skew)
    loadParams[1] = cell::kernel::ZeroPoint;  // ZeroPoint
    loadParams[2] = cell::kernel::IdentityQuaternion;  // IdentityQuaternion
    loadParams[7] = 1;
    loadParams[11] = 1;
    for (int i = 0; i < 3; ++i) {  // 401cc3f8 s1 = 2, bgez after the decrement
        const uint32_t h = static_cast<uint32_t>(
            loadObj_linkimpl(rd32(resolveImport("GameObject_EEL_DISCHARGE")), loadParams, ::kernel::rootPtn,
                             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                 &gcGlobal()->rootScriptGroup)) /* gcGlobalVar+0x280 */,
                             0, 4));
        work->dischargeObj[i] = h;
        const uint32_t target = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj))->posPtr.addr;
        setDischargeParam(0.0f, 0.0f, static_cast<int>(h), ::kernel::ps2mem::ps2ptr<uint32_t>(target));
    }

    ::manager::SetScriptObjDeleteCallBackFunc(static_cast<uint8_t*>(obj),
                                              NR::handleOf(NR::fn::gamecore::terminateUnagiDischargeHandles), 0u);
    ::kernel::isysJumpSubThread(
        reinterpret_cast<void*>(static_cast<uintptr_t>(NR::handleOf(NR::fn::gamecore::unagiBossMainThread))), work);
}

}  // namespace gamecore

namespace gamecore {
extern uint64_t nico_GetCharacterAttackedGPAttr(void* param, uint64_t attr);
}

#include "../nico/nico_common.h"
#include "../script/scr_func.h"

#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===

#include "../ai/small_manager_node_list.h"
// Exact port of nico_eelAllTexEnd (RETAIL GAMECORE 0x401CCE98)
// UPGRADED: mods -- nico_eelAllTexEnd is hookable
inline void nico_eelAllTexEnd() {
    AOM_MOD_HOOK(nico_eelAllTexEnd);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim0));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim1));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim2));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim3));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim4));
    ::gamecore::bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<uintptr_t>(thisThread),
                                 static_cast<uint64_t>(cell::gamecore::eelWeakPointTexAnim5));
}

// Exact port of SCRFuncUnagiThunder (RETAIL GAMECORE 0x401CC4E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3788 -- each weak point is flagged when its parts life ratio is 0, not by the attacked GP attribute
// UPGRADED: mods -- SCRFuncUnagiThunder is hookable
inline void SCRFuncUnagiThunder(float thunderHeight, uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncUnagiThunder, thunderHeight, selfObj);
    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(
        GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<uintptr_t>(selfObj))));

    if (::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj))) != nullptr) {
        if (::gamecore::getBossPartsLifeRatio(selfObj, 0x10u) == 0.0f) {
            aiWork->damageCheck[0] = 1;
        }
        if (::gamecore::getBossPartsLifeRatio(selfObj, 0x30u) == 0.0f) {
            aiWork->damageCheck[1] = 1;
        }
        if (::gamecore::getBossPartsLifeRatio(selfObj, 0x40u) == 0.0f) {
            aiWork->damageCheck[2] = 1;
        }
    }

    float nodePos[4];  // Position vector from SCRGetCharNodePos

    ::gamecore::SCRGetCharNodePos(nodePos, selfObj,
                                  ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::xff_import::rd32(
                                      ::kernel::xff_import::resolveImport("SkelFocusDef_WORM_HEAD2")))));
    float nodeY = nodePos[1];  // Y component at offset +4 (0x2c from stack base)
    if ((thunderHeight < nodeY) || (aiWork->damageCheck[0] != 0)) {
        uint32_t lws_h1 = aiWork->thunderLws[0];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h1 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h1));
        if (cls_h1->playMode != 1) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h1), -1, static_cast<uint32_t>(1), static_cast<uint32_t>(0));
        }
    } else {
        uint32_t lws_h1 = aiWork->thunderLws[0];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h1 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h1));
        if (cls_h1->playMode != 5) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h1), -1, static_cast<uint32_t>(5), static_cast<uint32_t>(0));
        }
    }

    ::gamecore::SCRGetCharNodePos(nodePos, selfObj,
                                  ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::xff_import::rd32(
                                      ::kernel::xff_import::resolveImport("SkelFocusDef_WORM_KUBI4")))));
    nodeY = nodePos[1];
    if ((thunderHeight < nodeY) || (aiWork->damageCheck[1] != 0)) {
        uint32_t lws_h2 = aiWork->thunderLws[1];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h2 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h2));
        if (cls_h2->playMode != 1) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h2), -1, static_cast<uint32_t>(1), static_cast<uint32_t>(0));
        }
    } else {
        uint32_t lws_h2 = aiWork->thunderLws[1];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h2 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h2));
        if (cls_h2->playMode != 5) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h2), -1, static_cast<uint32_t>(5), static_cast<uint32_t>(0));
        }
    }

    ::gamecore::SCRGetCharNodePos(nodePos, selfObj,
                                  ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::xff_import::rd32(
                                      ::kernel::xff_import::resolveImport("SkelFocusDef_WORM_MUNE4")))));
    nodeY = nodePos[1];
    if ((thunderHeight < nodeY) || (aiWork->damageCheck[2] != 0)) {
        uint32_t lws_h3 = aiWork->thunderLws[2];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h3 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h3));
        if (cls_h3->playMode != 1) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h3), -1, static_cast<uint32_t>(1), static_cast<uint32_t>(0));
        }
    } else {
        uint32_t lws_h3 = aiWork->thunderLws[2];
        // The jal's delay slot loads the handle; the play-state test reads the class it returns.
        ::manager::ScriptAnimationClass* const cls_h3 =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws_h3));
        if (cls_h3->playMode != 5) {
            ::_SCRStartLWS(static_cast<uint32_t>(lws_h3), -1, static_cast<uint32_t>(5), static_cast<uint32_t>(0));
        }
    }
}

// Exact port of SCRFuncUnagiSetPlayerGazePos (RETAIL GAMECORE 0x401CD0D8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3EA0 -- character work offsets
// UPGRADED: mods -- SCRFuncUnagiSetPlayerGazePos is hookable
inline void SCRFuncUnagiSetPlayerGazePos(void* obj) {
    AOM_MOD_HOOK(SCRFuncUnagiSetPlayerGazePos, obj);
    ::gamecore::UnagiWork* const aiWork =
        static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cd0e0: a0 forwarded
    ::gamecore::GAMEUTIL_set_custom_boss_interest_position(aiWork->attackPos[2]);
    ::gamecore::GAMEUTIL_set_auto_get_flag_boss_interest_position(0);
}

inline void setSelfColAndNearMinDist(::gamecore::UserPathWork* obj, float minDist, int32_t config);
inline void setReductionCosUserPathWork(::gamecore::UserPathWork* pathWork, float angle);
namespace gamecore {
inline void setPassageWideRayPathWork(uint8_t* work, int value);
}

// Exact port of SCRFuncUnagiResetSelfColiForPath (RETAIL GAMECORE 0x401CD068)
// UPGRADED: mods -- SCRFuncUnagiResetSelfColiForPath is hookable
inline void SCRFuncUnagiResetSelfColiForPath(void* obj) {
    AOM_MOD_HOOK(SCRFuncUnagiResetSelfColiForPath, obj);
    ::gamecore::UnagiWork* const aiWork =
        static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));          // 401cd078: a0 forwarded
    uint8_t* pathWork = reinterpret_cast<uint8_t*>(&aiWork->scrDataCtrlWork10);  // 401cd08c
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);

    // 401cd084/88: rodata 0x40233318 holds 0x7FFFFFFF — the R5900 most-positive float, host
    // equivalent FLT_MAX.
    const float noNearMinDistLimit = 3.4028235e38f;

    setSelfColAndNearMinDist(pathWorkObj, noNearMinDistLimit, 0);  // 401cd094
    ::gamecore::setPassageWideRayPathWork(pathWork, 0);            // 401cd0a0
    setReductionCosUserPathWork(pathWorkObj, 0x1.921fb4p+1f);      // 401cd0b4
    ::gamecore::setObstacleWormCtrlWork(                           // 401cd0d0
        aiWork->scrDataCtrlWork10.moveCtrlWork,
        0);  // 401cd0bc
}

// Exact port of SCRFuncUnagiSetSelfColiForPath (RETAIL GAMECORE 0x401CCFF0)
// UPGRADED: mods -- SCRFuncUnagiSetSelfColiForPath is hookable
inline void SCRFuncUnagiSetSelfColiForPath(void* obj) {
    AOM_MOD_HOOK(SCRFuncUnagiSetSelfColiForPath, obj);
    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cd000
    ::manager::CharacterClass* charClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 401cd00c
    uint8_t* pathWork = reinterpret_cast<uint8_t*>(&aiWork->scrDataCtrlWork10);                            // 401cd020
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);

    const int32_t selfCol = charClass->collisionObjs[1];

    setSelfColAndNearMinDist(pathWorkObj, 30.0f, selfCol);     // 401cd024
    ::gamecore::setPassageWideRayPathWork(pathWork, 1);        // 401cd030
    setReductionCosUserPathWork(pathWorkObj, 0x1.0c1522p+1f);  // 401cd044
    ::gamecore::setObstacleWormCtrlWork(                       // 401cd060
        aiWork->scrDataCtrlWork10.moveCtrlWork,
        1);  // 401cd04c
}

// Exact port of SCRFuncUnagiSetAttackParam0 (RETAIL GAMECORE 0x401CD100)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3EC8 -- character work offsets
// UPGRADED: mods -- SCRFuncUnagiSetAttackParam0 is hookable
inline void SCRFuncUnagiSetAttackParam0(void* obj, float attack0, float attack1, float attack2, float attack3) {
    AOM_MOD_HOOK(SCRFuncUnagiSetAttackParam0, obj, attack0, attack1, attack2, attack3);
    ::gamecore::UnagiWork* const aiWork =
        static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cd124: a0 forwarded
    aiWork->attackParam0[3] = attack3;
    aiWork->attackParam0[0] = attack0;
    aiWork->attackParam0[1] = attack1;
    aiWork->attackParam0[2] = attack2;
}

// Exact port of SCRFuncUnagiSetAttackParam1 (RETAIL GAMECORE 0x401CD158)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3F20 -- third attack length (f13); character work offsets
// UPGRADED: mods -- SCRFuncUnagiSetAttackParam1 is hookable
inline void SCRFuncUnagiSetAttackParam1(void* obj, float param1, float param2, float param3) {
    AOM_MOD_HOOK(SCRFuncUnagiSetAttackParam1, obj, param1, param2, param3);
    ::gamecore::UnagiWork* const aiWork =
        static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));  // 401cd174: a0 forwarded
    aiWork->attackParam1[0] = param3;
    aiWork->attackParam1[1] = param1;
    aiWork->attackParam1[2] = param2;
}

// Exact port of SCRConditionUnagiSelectAttackLine (RETAIL GAMECORE 0x401CD1A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3F58 -- tail-calls checkAttackLinePath (publish first, $t3 surface); character work offsets
// UPGRADED: mods -- SCRConditionUnagiSelectAttackLine is hookable
inline std::int32_t SCRConditionUnagiSelectAttackLine(void* selfObj, const std::uint32_t* surfaceDef) {
    AOM_MOD_HOOK(SCRConditionUnagiSelectAttackLine, selfObj, surfaceDef);
    uint32_t* counter = &static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(selfObj))->tblIdx;
    *counter = (*counter + 1) & 0x1f;
    return ::gamecore::checkAttackLinePath(selfObj, true, surfaceDef);
}

// Exact port of SCRConditionUnagiCheckAttackLine (RETAIL GAMECORE 0x401CD250)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B3F90 -- an unpublished line check, else the target within 7.0 (XZ) of the line centre; character work offsets
// UPGRADED: mods -- SCRConditionUnagiCheckAttackLine is hookable
inline std::int32_t SCRConditionUnagiCheckAttackLine(void* selfObj, const std::uint32_t* surfaceDef) {
    AOM_MOD_HOOK(SCRConditionUnagiCheckAttackLine, selfObj, surfaceDef);
    using namespace vu0;
    const ::gamecore::UnagiWork* const aiWork =
        static_cast<const ::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(selfObj));
    ::gamecore::SCRDataCtrlWork* const ctrl = ::gamecore::getSCRDataCtrlWork(selfObj);
    if (::gamecore::checkAttackLinePath(selfObj, false, surfaceDef) != 0) {
        return 1;
    }
    const std::uint8_t* const target =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(ctrl->playerLayout->posPtr.addr));
    const vec4f d = vsub(load(aiWork->attackPos[2]), load(target));
    return vsqrt(d.x * d.x + d.z * d.z) < 7.0f ? 1 : 0;
}

namespace gamecore {
inline void dischargeTerm(std::uint8_t* discharge_obj);
void unloadObj(int objHandle);
}  // namespace gamecore

// Exact port of unagiWeakPointTexAlpha (RETAIL GAMECORE 0x401CCC68)
// Name invented: not in the binary
inline void unagiWeakPointTexAlpha(void* obj) {
    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(obj));
    const struct {
        uint32_t partAttr;
        uint32_t texA;
        uint32_t texB;
    } parts[3] = {
        {0x10u, cell::gamecore::eelWeakPointTexAnim0, cell::gamecore::eelWeakPointTexAnim1},
        {0x30u, cell::gamecore::eelWeakPointTexAnim2, cell::gamecore::eelWeakPointTexAnim3},
        {0x40u, cell::gamecore::eelWeakPointTexAnim4, cell::gamecore::eelWeakPointTexAnim5},
    };
    for (int i = 0; i < 3; ++i) {
        const auto& p = parts[i];
        std::int32_t* const done = &aiWork->weakPointDestroyed[i];
        if (*done != 0) {
            continue;
        }
        float alpha =
            ::gamecore::getBossPartsLifeRatio(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj)), p.partAttr);
        if (alpha == 0.0f) {
            *done = 1;
        } else {
            alpha = alpha * 0.5f + 0.5f;
        }
        if (::kernel::ps2mem::ps2ptr<const ::gamecore::TexAlphaAnimWork>(p.texA)->goalAlpha != alpha) {
            ::gamecore::bootTexAlphaAnim(alpha, -0x1.999998p-5f, reinterpret_cast<std::uintptr_t>(obj), p.texA);
        }
        if (::kernel::ps2mem::ps2ptr<const ::gamecore::TexAlphaAnimWork>(p.texB)->goalAlpha != alpha) {
            ::gamecore::bootTexAlphaAnim(alpha, -0x1.999998p-5f, reinterpret_cast<std::uintptr_t>(obj), p.texB);
        }
    }
}

// Exact port of terminateUnagiDischargeHandles (RETAIL GAMECORE 0x401CCFA0)
// Name invented: not in the binary
inline void terminateUnagiDischargeHandles(void* scriptObj) {
    ::gamecore::UnagiWork* const aiWork = static_cast<::gamecore::UnagiWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    uint32_t* handle = aiWork->dischargeObj;
    for (int32_t i = 2; i >= 0; --i) {
        const uint32_t value = *handle;
        ::gamecore::dischargeTerm(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(value)));
        ::gamecore::unloadObj(static_cast<int>(value));
        ++handle;
    }
}

// Exact port of unagiRealColJudgeFunc (RETAIL GAMECORE 0x401CCF68)
// Name invented: not in the binary
inline bool unagiRealColJudgeFunc(int32_t collResult) {
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attrAdr));
    return (flags & ::manager::kCollisionAttrActionMask) != ::manager::kCollisionActGripWall;
}

// Exact port of unagiBossMainThread (RETAIL GAMECORE 0x401CBE00)
// Name invented: not in the binary
// UPGRADED: mods -- unagiBossMainThread is hookable
inline void unagiBossMainThread(uint32_t* work) {
    AOM_MOD_HOOK(unagiBossMainThread, work);
    ::gamecore::UnagiWork* const wk = reinterpret_cast<::gamecore::UnagiWork*>(work);
    void* const self = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    // sp+0 keeps the last found position across frames; the binary leaves it uninitialised, the host zeroes it.
    alignas(16) float foundPos[4] = {};
    alignas(16) float dischargePos[4] = {};
    alignas(16) float probePos[4] = {};
    alignas(16) float waterOut[4] = {};
    for (;;) {
        void* const obj = reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
        ::gamecore::SCRExecBossPreProcess(work[0]);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);
        ::gamecore::updateScriptDataSystem(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(obj)));

        uint32_t* discharge = wk->dischargeObj;  // s5
        for (int k = 0; k < 3; ++k, ++discharge) {
            const uint32_t lws = wk->thunderLws[k];
            if (::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws))->playMode == 1) {
                ::gamecore::setDischargeParam(0.0f, 0.0f, static_cast<int>(*discharge),
                                              reinterpret_cast<uint32_t*>(foundPos));
                continue;
            }
            ::manager::ScriptAnimationClass* const cls =
                ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws));
            const ::manager::AnimationDefClass* const list =
                ::kernel::ps2mem::ps2ptr<::manager::AnimationDefClass>(static_cast<uint32_t>(cls->animDefClass));
            const int32_t count = static_cast<int32_t>(list->elementCount);
            for (int32_t i = 0; i < count; ++i) {  // 401cbee8
                const uint32_t node = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(cls->entryObjs) +
                                                                          static_cast<uint32_t>(i) * 8u);
                if (node == 0) {
                    continue;
                }
                const int32_t type =
                    ::kernel::ps2mem::ps2ptr<::manager::AnimationDefElement>(list->elements)[i].trackType;
                if (type != 10 && type != 3 && type != 13 && type != 43) {
                    continue;
                }
                ::manager::LayoutClass* const layout =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(node));
                std::memcpy(foundPos, ::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr), 16);
                break;  // 401cbf6c bne a2,zero
            }

            constexpr float kRange = 6.0f;  // 0x40C00000
            std::memcpy(probePos, foundPos, 16);
            std::memcpy(dischargePos, foundPos, 16);
            const float y = probePos[1];
            float t = 0.0f;
            if (::manager::GetWaterSurfacePositionY(waterOut, reinterpret_cast<const uint8_t*>(probePos),
                                                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                                        &gcGlobal()->worldColiGroup)),  // gcGlobalVar+0x230
                                                    y + kRange, y - kRange) != 0) {
                const float waterY = waterOut[0];
                dischargePos[1] = waterY;
                const float d = std::fabs(waterY - probePos[1]);
                if (!(kRange < d)) {
                    t = ::vu0::ps2_div(kRange - d, kRange);
                }
            }
            ::gamecore::setDischargeParam(kRange, ::vu0::ps2_sqrt(t), static_cast<int>(*discharge),
                                          reinterpret_cast<uint32_t*>(dischargePos));  // 401cc010
        }

        if (::manager::GetDamageClass(static_cast<uint8_t*>(self)) != nullptr) {  // 401cc044
            const uint64_t gp = ::gamecore::nico_GetCharacterAttackedGPAttr(self, ::manager::kCollisionAttrPartsMask);
            if (gp == 0x10 || gp == 0x30 || gp == 0x40) {
                unagiWeakPointTexAlpha(self);
            }
        }
        ::kernel::isysGetThisSubThread();
        ::gamecore::SCRExecBossPostProcess(work[0]);
        ::nico::scrRunM(1);
    }
}
