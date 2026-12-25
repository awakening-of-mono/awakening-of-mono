#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math_constants.h"  // IdentityQuaternion
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/ui/param_menu_struct.h"
#include "../path/user_path_work_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../ai/perception_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"
#include "gaze_ctrl_work_struct.h"
#include "../../manager/animation/gaze_ik_work_struct.h"
#include "scr_eye_sheet_struct.h"

extern "C" void texScaleClut(uint8_t* texObj, const float rgbaScale[4]);

namespace kernel {
int GetLimitationQuaternion(float* out, const float* q,
                            float maxAngle);  // KERNEL 0x400108F0, 0 = copied through / 1 = clamped
}

namespace gamecore {

inline uint32_t& g_gazeToolEnabled =
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::gazeToolEnabled));
inline uint32_t* g_gazeToolPos =
    ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::gazeToolPos));

// Exact port of setObjGazeCtrlWork (PREVIEW GAMECORE 0x401E9360):
// UPGRADED: mods -- setObjGazeCtrlWork is hookable
//   Clears any existing object-linked sub-work at +0x34/+0x40, stores the new
//   object handle at +0x30, and if nonzero links object data +0x118 back into
//   the gaze sub-work.
inline void setObjGazeCtrlWork(int gazeCtrlWork, intptr_t obj) {
    AOM_MOD_HOOK(setObjGazeCtrlWork, gazeCtrlWork, obj);
    GazeCtrlWork* const gaze = ::kernel::ps2mem::ps2ptr<GazeCtrlWork>(static_cast<std::uint32_t>(gazeCtrlWork));
    if (static_cast<int32_t>(gaze->linked) != 0) {
        gaze->linked = 0;
        ::manager::DeleteTwoWayLink(gazeCtrlWork + static_cast<int>(offsetof(GazeCtrlWork, link34)));
    }

    gaze->obj = static_cast<uint32_t>(static_cast<int32_t>(obj));
    if (obj != 0) {
        uint8_t* objData = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::manager::AddTwoWayLinkNext(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(objData + offsetof(::manager::LayoutClass, vColLinks))),
            gazeCtrlWork + static_cast<int>(offsetof(GazeCtrlWork, link34)));
        gaze->linked = 1;
    }
}

// Exact port of deleteGazeCtrlWork (PREVIEW GAMECORE 0x401E92F8):
// UPGRADED: mods -- deleteGazeCtrlWork is hookable
//   Clears gaze control work pointer at +0x40 and calls cleanup if non-zero.
//   Tail-calls DeleteTwoWayLink with param+0x34 when clearing.
inline void deleteGazeCtrlWork(int gazeCtrlWork) {
    AOM_MOD_HOOK(deleteGazeCtrlWork, gazeCtrlWork);
    GazeCtrlWork* const gaze = ::kernel::ps2mem::ps2ptr<GazeCtrlWork>(static_cast<std::uint32_t>(gazeCtrlWork));
    int ptr = static_cast<int>(gaze->linked);
    if (ptr != 0) {
        gaze->linked = 0;
        ::manager::DeleteTwoWayLink(gazeCtrlWork + static_cast<int>(offsetof(GazeCtrlWork, link34)));
    }
}

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* work);
std::int32_t execCondition(std::uint64_t ctx, std::uint64_t entryLink);  // GAMECORE 0x401FA890

// Exact port of updateEyeWork (RETAIL GAMECORE 0x40222070)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FF368 -- script control work offsets
// UPGRADED: mods -- updateEyeWork is hookable
inline void updateEyeWork(void* scrWork) {
    AOM_MOD_HOOK(updateEyeWork, scrWork);
    using namespace vu0;
    extern int32_t DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;

    ::gamecore::SCRDataCtrlWork* const ew = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getSCRDataCtrlWork(scrWork))));
    uint32_t& goal = ew->eyeDef.addr;
    uint32_t& cur = ew->eyeMode.addr;
    float& time = ew->eyeModeLapsedTime;
    const float dt = gcGlobal()->animeDelta;  // gcGlobalVar+0x190

    uint32_t table = 0;
    if (cur != 0u) {
        const uint32_t ref = cur + static_cast<uint32_t>(offsetof(SCREyeMode, orientRef));  // 401ff3b0, again 401ff418
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            table = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (cur != 0u && table != 0u) {
        const uint32_t finish = *ps2ptr<uint32_t>(::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH"));
        for (uint32_t row = table;; row += 12u) {
            uint32_t cond = 0;
            {
                const uint32_t ref = row;  // 401ff510
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    cond = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (cond == finish)
                break;
            if (ps2ptr<SCREyeOrient>(row)->startTime <= time &&
                execCondition(reinterpret_cast<std::uintptr_t>(scrWork), row) != 0) {
                uint32_t next = 0;
                {
                    const uint32_t ref = row + static_cast<uint32_t>(offsetof(SCREyeOrient, modeRef));  // 401ff4ac
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                        next = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                goal = next;
                break;
            }
        }
    }

    if (goal != cur) {
        if (cur == 0u) {
            uint32_t entry = 0;
            {
                const uint32_t ref = goal;  // 401ff598
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (entry != 0u) {
                float* quad = ew->eyeColorScale;
                for (;;) {
                    uint32_t head = 0;
                    {
                        const uint32_t ref = entry;  // 401ff65c
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                            head = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
                    }
                    if (head == 0u)
                        break;
                    std::memcpy(quad, ps2ptr<SCREyeStatus>(entry)->clutScale, 16);
                    entry += 24u;
                    quad += 4;
                }
            }
        }
        cur = goal;
        time = 0.0f;
    }

    if (cur == 0u)
        return;
    uint32_t entry = 0;
    {
        const uint32_t ref = cur;  // 401ff6b4
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (entry != 0u) {
        float* quad = ew->eyeColorScale;
        for (int32_t n = 0;;) {
            uint32_t head = 0;
            {
                const uint32_t ref = entry;  // 401ff838, again 401ff740
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    head = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
            }
            if (head == 0u)
                break;
            uint8_t* const tex = ::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::TexListDef>(head)->texture));
            const SCREyeStatus* const status = ps2ptr<SCREyeStatus>(entry);
            const vec4f target{status->clutScale[0], status->clutScale[1], status->clutScale[2], status->clutScale[3]};
            const float until = status->blendTime;
            if (time < until) {
                const vec4f q = load(quad);
                const float t = ::vu0::ps2_div(dt, until - time);
                store(quad, vadd(q, vmulbc_x(vsub(target, q), qmtc2(t))));
            } else {
                store(quad, target);
            }
            ::texScaleClut(tex, quad);
            quad += 4;
            if (++n >= 5)
                return;
            entry += 24u;
        }
    }
    time += dt;
}

// UNRECOVERABLE: GetScaleQuaternion draws f12 and a0/a1 from INDEPENDENT PS2 EABI pools, so
// (float, float*, const float*) and (float*, const float*, float) emit byte-identical PS2 code
// and the disassembly cannot order them.  CHOICE: scale first -- tie-breaker is the single
// existing definition, which every call site already uses.
void GetScaleQuaternion(float scale, float* out, const float* q);                   // GAMECORE 0x401EE748
void setExecGazeIKWork(::manager::CharacterClass* aiWork, std::uint32_t exec);      // GAMECORE 0x40205750
void setGazeModeGazeIKWork(::manager::CharacterClass* aiWork, std::uint32_t mode);  // GAMECORE 0x40205720
void setGazeDirGazeIKWork(::manager::CharacterClass* aiWork, const void* dirVec4);  // GAMECORE 0x402056E8
void updateGazeIKWork(::manager::CharacterClass* aiWork, const float* src);         // GAMECORE 0x40205768
extern std::int32_t equipmentInvisibilityCloak();
extern std::int32_t perceptionExec(std::uint64_t objectId, void* paramStruct, void* outResult, void* posTransform);
// Exact port of updateGazeCtrlWork (RETAIL GAMECORE 0x40208098)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E8DE8 -- script control work and character class offsets; gaze limit 0x3FB2B8C2
// UPGRADED: mods -- updateGazeCtrlWork is hookable
inline void updateGazeCtrlWork(void* ctx, uint32_t* gazeWork, void* passageWork, uint32_t* targetWork) {
    AOM_MOD_HOOK(updateGazeCtrlWork, ctx, gazeWork, passageWork, targetWork);
    ::gamecore::UserPathWork* const passageWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(passageWork);
    ::gamecore::GazeCtrlWork* const gaze = reinterpret_cast<::gamecore::GazeCtrlWork*>(gazeWork);
    ::gamecore::PerceptionWork* const perception = reinterpret_cast<::gamecore::PerceptionWork*>(targetWork);
    using namespace vu0;

    bool hasTarget = false;
    ::manager::CharacterClass* objData = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(reinterpret_cast<void*>(::manager::GetCharacterClass(
            reinterpret_cast<uint8_t*>(ctx)))));  // jal 0x400419e0, a0=ctx (forwarded from function param)

    ::gamecore::PassageWork* passWork0 = getPassageWork(passageWork, 0);
    ::gamecore::PassageWork* passWork1 = getPassageWork(passageWork, 1);

    ::manager::CharacterClass* objDataNum = objData;
    void* gazeIKWork = reinterpret_cast<void*>(static_cast<uintptr_t>(objDataNum->workModules[0]));
    if (gazeIKWork == nullptr) {
        return;
    }

    if (gaze->obj != 0) {
        if (gaze->linked == 0) {
            gaze->obj = 0;
        }
    }

    if (gaze->exec == 0) {
        setExecGazeIKWork(objData, 0);
        return;
    }

    if (gaze->birdMode != 0) {
        int dataCtrl = static_cast<int>(reinterpret_cast<uintptr_t>(::gamecore::getSCRDataCtrlWork(ctx)));
        ::gamecore::SCRDataCtrlWork* const dataCtrlObj =
            ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(static_cast<std::uint32_t>(dataCtrl));
        int subWorkBase = dataCtrl + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork);
        if (dataCtrlObj->ctrlType != ::gamecore::kMoveCtrlBird) {
            if (dataCtrlObj->ctrlType != ::gamecore::kMoveCtrlMulti) {
                return;
            }
            subWorkBase = dataCtrl + offsetof(::gamecore::SCRDataCtrlWork, secondMoveCtrlWork);
        }
        // The operand is the DATA IMPORT `IdentityQuaternion` (reloc name; its decoded address is the stale form).
        uint8_t* refQuat = reinterpret_cast<uint8_t*>(
            reinterpret_cast<::gamecore::BirdCtrlWork*>(static_cast<uintptr_t>(subWorkBase))->routeQuat);
        int check = std::memcmp(refQuat, IdentityQuaternion, 0x10);
        if (check != 0) {
            uint8_t quatBuf[16];
            GetScaleQuaternion(gaze->gazeCoff, reinterpret_cast<float*>(quatBuf),
                               reinterpret_cast<const float*>(refQuat));
            ::kernel::GetLimitationQuaternion(reinterpret_cast<float*>(quatBuf),
                                              reinterpret_cast<const float*>(quatBuf),
                                              0x1.657184p+0f);  // 0x3FB2B8C2

            uint32_t* srcQuat =
                ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(  // 401e8f0c lw v1,316(s2)
                    objDataNum->layout.quatPtr.addr));
            vec4f vf11 = load(quatBuf);
            vec4f vf12 = load(srcQuat);
            vec4f vf13 = quat_mul(vf12, vf11);
            store(quatBuf, vf13);

            vec4f qResult = load(quatBuf);
            vec4f qSq = vmul(qResult, qResult);
            vec4f qMr32 = vmr32(qResult);
            vec4f qProd1 = vmul(qMr32, qResult);
            qMr32 = vmr32(qMr32);
            vec4f qProd2 = vmul(qMr32, qResult);

            vec4f mtx;
            mtx.z = VF00.z - qSq.x;
            mtx.z = mtx.z - qSq.y;
            mtx.y = qProd1.y + qProd1.w;
            mtx.x = qProd2.x - qProd2.y;
            mtx.w = VF00.w - VF00.w;
            vec4f tmp = VF00;
            tmp.w = VF00.w + VF00.w;
            vec4f rotVec = mtx;
            rotVec.x = mtx.x * tmp.w;
            rotVec.y = mtx.y * tmp.w;
            rotVec.z = mtx.z * tmp.w;
            rotVec.z = rotVec.z + VF00.w;

            uint8_t rotVecBuf[16];
            store(rotVecBuf, rotVec);

            setExecGazeIKWork(objData, 1);
            setGazeModeGazeIKWork(objData, 1);
            setGazeDirGazeIKWork(objData, rotVecBuf);
            return;
        }
        setExecGazeIKWork(objData, 1);
        setGazeModeGazeIKWork(objData, 2);
        return;
    }

    setGazeModeGazeIKWork(objData, 0);

    uint32_t targetPos[4];  // declared once, outside both branches -- was re-declared inside
                            // each arm of the if/else below and went out of scope before its
                            // later uses (undeclared identifier past the if/else).
    if (gaze->validPos != 0) {
        uint32_t targetX, targetY, targetZ, targetW;
        if (gaze->obj != 0) {
            // 401e8ff0: `jal GetLayoutClass` -- a0 is `lw a0,48(s0)` = gaze->obj itself,
            // the value just tested by the enclosing `if`; nothing overwrites a0 between the
            // test (401e8fe4) and the call (dump_xff_reloc.py confirms the reloc-named callee).
            ::manager::LayoutClass* resolved = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(gaze->obj));
            const uint32_t* posData = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(resolved->posPtr.addr));
            targetX = posData[0];
            targetY = posData[1];
            targetZ = posData[2];
            targetW = posData[3];
        } else {
            const uint32_t* gazePos = reinterpret_cast<const uint32_t*>(gaze->pos);
            targetX = gazePos[0];
            targetY = gazePos[1];
            targetZ = gazePos[2];
            targetW = gazePos[3];
        }
        targetPos[0] = targetX;
        targetPos[1] = targetY;
        targetPos[2] = targetZ;
        targetPos[3] = targetW;
        hasTarget = true;
    } else {
        if (passWork0 != nullptr) {
            if (passWork1 == nullptr) {
                uint32_t* pw0 = reinterpret_cast<uint32_t*>(passWork0);
                targetPos[0] = pw0[0];
                targetPos[1] = pw0[1];
                targetPos[2] = pw0[2];
                targetPos[3] = pw0[3];
            } else {
                vec4f objPos = load(
                    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
                    // would carry the neighbouring field in its upper word.
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(objDataNum->layout.posPtr.addr)));
                vec4f pwPos = load(passWork0->pos);
                vec4f diff = vsub(objPos, pwPos);
                vec4f diffSq = vmove_xyz(diff, vmul(diff, diff));
                float distSq = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, diffSq), VF00, diffSq), VF00, diffSq)
                                   .w;  // vmulabc.w.x ; vmaddabc.w.y ; vmaddbc.w.z
                volatile float vwait;
                vwait = distSq;
                float dist = ::vu0::vsqrt(distSq);  // vsqrt Q,vf7w
                if (dist < gaze->nextDist) {
                    uint32_t* pw1 = reinterpret_cast<uint32_t*>(passWork1);
                    targetPos[0] = pw1[0];
                    targetPos[1] = pw1[1];
                    targetPos[2] = pw1[2];
                    targetPos[3] = pw1[3];
                } else {
                    uint32_t* pw0 = reinterpret_cast<uint32_t*>(passWork0);
                    targetPos[0] = pw0[0];
                    targetPos[1] = pw0[1];
                    targetPos[2] = pw0[2];
                    targetPos[3] = pw0[3];
                }
            }
        } else if (passageWorkObj->attainObj == 0) {
            const uint32_t* ikW = reinterpret_cast<const uint32_t*>(
                reinterpret_cast<::manager::GazeIKWork*>(static_cast<uintptr_t>(objDataNum->workModules[0]))
                    ->targetPos);
            targetPos[0] = ikW[0];
            targetPos[1] = ikW[1];
            targetPos[2] = ikW[2];
            targetPos[3] = ikW[3];
        } else {
            if (passageWorkObj->userPathMode != kUserPathModeAttain) {
                const uint32_t* ikW = reinterpret_cast<const uint32_t*>(
                    reinterpret_cast<::manager::GazeIKWork*>(static_cast<uintptr_t>(objDataNum->workModules[0]))
                        ->targetPos);
                targetPos[0] = ikW[0];
                targetPos[1] = ikW[1];
                targetPos[2] = ikW[2];
                targetPos[3] = ikW[3];
            } else {
                ::manager::LayoutClass* twData = reinterpret_cast<::manager::LayoutClass*>(
                    static_cast<uintptr_t>(perception->target));  // 401e900c lw a0,76(s3)
                const uint32_t* posData =
                    reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(twData->posPtr.addr));
                targetPos[0] = posData[0];
                targetPos[1] = posData[1];
                targetPos[2] = posData[2];
                targetPos[3] = posData[3];
            }
        }
        hasTarget = true;
    }

    ::manager::LayoutClass* twData =
        reinterpret_cast<::manager::LayoutClass*>(static_cast<uintptr_t>(perception->target));  // 401e900c lw a0,76(s3)

    if (gaze->viewJudge == 0) {
        vec4f targetVec = {*reinterpret_cast<float*>(targetPos), *reinterpret_cast<float*>(targetPos + 1),
                           *reinterpret_cast<float*>(targetPos + 2), *reinterpret_cast<float*>(targetPos + 3)};
        vec4f objPosVec = load(::kernel::ps2mem::ps2ptr<void>(twData->posPtr.addr));
        vec4f diff = vsub(targetVec, objPosVec);
        vec4f diffSq = vmove_xyz(diff, vmul(diff, diff));
        float distSq = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, diffSq), VF00, diffSq), VF00, diffSq)
                           .w;  // vmulabc.w.x ; vmaddabc.w.y ; vmaddbc.w.z
        volatile float vw;
        vw = distSq;
        float dist = ::vu0::vsqrt(distSq);  // vsqrt Q,vf7w

        if (dist < 0x1.999998p-4f) {  // 0x3DCCCCCC (401e90dc)
            std::int32_t cloakCheck = equipmentInvisibilityCloak();
            if (cloakCheck != 0) {
                setExecGazeIKWork(objData, 0);
            } else {
                setExecGazeIKWork(objData, 1);
            }
        } else {
            setExecGazeIKWork(objData, 1);
        }
        updateGazeIKWork(objData, reinterpret_cast<const float*>(targetPos));
    } else {
        vec4f targetVec = {*reinterpret_cast<float*>(targetPos), *reinterpret_cast<float*>(targetPos + 1),
                           *reinterpret_cast<float*>(targetPos + 2), *reinterpret_cast<float*>(targetPos + 3)};
        vec4f objPosVec = load(::kernel::ps2mem::ps2ptr<void>(twData->posPtr.addr));
        vec4f diff = vsub(targetVec, objPosVec);
        vec4f diffSq = vmove_xyz(diff, vmul(diff, diff));
        float distSq = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, diffSq), VF00, diffSq), VF00, diffSq)
                           .w;  // vmulabc.w.x ; vmaddabc.w.y ; vmaddbc.w.z
        volatile float vw;
        vw = distSq;
        float dist = ::vu0::vsqrt(distSq);  // vsqrt Q,vf7w

        if (dist >= 0x1.999998p-4f) {  // 0x3DCCCCCC (401e9164)
            if (hasTarget) {
                uint8_t tmpBuf[16];
                const std::uint64_t percObj = reinterpret_cast<std::uintptr_t>(ctx);
                perceptionExec(percObj, targetWork, tmpBuf, targetPos);
                std::int32_t pResult = perceptionExec(percObj, targetWork, tmpBuf, targetPos);
                if (pResult == 0) {
                    setExecGazeIKWork(objData, 0);
                } else {
                    setExecGazeIKWork(objData, 1);
                }
            } else {
                setExecGazeIKWork(objData, 1);
            }
            updateGazeIKWork(objData, reinterpret_cast<const float*>(targetPos));
        } else {
            float limitVal = perception->lostTimer;  // 4020842c lwc1 f1,40(s3)
            if (limitVal >= 0.0f) {
                setExecGazeIKWork(objData, 0);
            } else {
                std::int32_t cloakCheck = equipmentInvisibilityCloak();
                if (cloakCheck != 0) {
                    setExecGazeIKWork(objData, 0);
                } else {
                    setExecGazeIKWork(objData, 1);
                }
            }
            updateGazeIKWork(objData, reinterpret_cast<const float*>(targetWork));
        }
    }
}

}  // namespace gamecore

namespace manager {
struct CameraContext;
}
namespace manager {
CameraContext* iosgluGetCameraContext();
}  // 0x40213570 — no arguments

namespace gamecore {

// Exact port of initGazeTool (PREVIEW GAMECORE 0x401E93D8):
// UPGRADED: mods -- initGazeTool is hookable
inline void initGazeTool() {
    AOM_MOD_HOOK(initGazeTool);
    const ::manager::CameraContext* playerObj = ::manager::iosgluGetCameraContext();
    const float* basePos = playerObj->position;
    const float* forward = playerObj->direction;
    float* gazeToolPos = reinterpret_cast<float*>(::gamecore::g_gazeToolPos);

    gazeToolPos[0] = basePos[0] + forward[0] * 15.0f;
    gazeToolPos[1] = basePos[1] + forward[1] * 15.0f;
    gazeToolPos[2] = basePos[2] + forward[2] * 15.0f;
    gazeToolPos[3] = 1.0f;

    constexpr uintptr_t kGazeToolMenu = cell::gamecore::gazeToolMenu;
    ::manager::createParamMenu(reinterpret_cast<::manager::ParamMenu*>(kGazeToolMenu), 0);
    ::manager::cursorLockParamMenu(static_cast<int32_t>(kGazeToolMenu), 1);
}

// Exact port of chkGazeTool (PREVIEW GAMECORE 0x401E94C8)
// UPGRADED: mods -- chkGazeTool is hookable
inline uint32_t chkGazeTool() {
    AOM_MOD_HOOK(chkGazeTool);
    return ::gamecore::g_gazeToolEnabled;
}

// Exact port of getGazeToolPos (PREVIEW GAMECORE 0x401E94D8):
// UPGRADED: mods -- getGazeToolPos is hookable
inline void getGazeToolPos(uint32_t* outPos) {
    AOM_MOD_HOOK(getGazeToolPos, outPos);
    outPos[0] = ::gamecore::g_gazeToolPos[0];
    outPos[1] = ::gamecore::g_gazeToolPos[1];
    outPos[2] = ::gamecore::g_gazeToolPos[2];
    outPos[3] = ::gamecore::g_gazeToolPos[3];
}

}  // namespace gamecore

#include "gaze_ctrl_work_setters.h"
#include "gaze_ik_work.h"

#include "../boss/bird.h"
// === end transitional wrapper ===
