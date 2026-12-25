#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_mode_status_struct.h"

inline void computeBillboardRotation(void* selfObj, float* outPos, int32_t remapSector, int32_t useLastPlayerPos);
namespace gamecore {
struct GazeCtrlWork;
inline void setPosGazeCtrlWork(GazeCtrlWork* work, const float* pos);  // animation/gaze_ctrl_work_setters.h
SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline void setAttainmentPosAndDirAndLock(intptr_t pathInfo, const void* pos, const void* dir);
}
inline uint32_t arrowFilter(int32_t collResult);  // demo/arrow_manager.h

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}

// Exact port of SCRFuncYamoriBSetAttackPosAndGazePosMain (RETAIL GAMECORE 0x401D3CD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6388 -- reference position 0x40233580; the ray filters through arrowFilter
// UPGRADED: mods -- SCRFuncYamoriBSetAttackPosAndGazePosMain is hookable
// Arguments: a0 obj, a1/a2 forwarded to computeBillboardRotation, f12 timer reload, f13 reach, f14 lift,
// sp+0 the script-record reference of the ScriptCtrlDef to raise when the timer runs out.
inline void SCRFuncYamoriBSetAttackPosAndGazePosMain(void* obj, int32_t billboardA2, int32_t billboardA3, float reload,
                                                     float reach, float lift, uint32_t ctrlRef) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttackPosAndGazePosMain, obj, billboardA2, billboardA3, reload, reach, lift, ctrlRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::gamecore::Yamori2Work* const aiWork =
        static_cast<::gamecore::Yamori2Work*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    ::gamecore::SCRDataCtrlWork* const ctrl = ::gamecore::getSCRDataCtrlWork(obj);
    ::manager::CharacterClass* const cls = ::manager::GetCharacterClass(static_cast<uint8_t*>(obj));

    alignas(16) float attackBase[4];
    alignas(16) float billboardPos[4];
    alignas(16) uint8_t hitRecord[0x50];
    alignas(16) float sp80[4];
    std::memcpy(attackBase, reinterpret_cast<const void*>(&yamoriAttackPosBase()),
                16);                                                        // 401d3d4c/54
    computeBillboardRotation(obj, billboardPos, billboardA2, billboardA3);  // 401d3d68

    auto targetPos = [ctrl] { return load(ps2ptr<uint8_t>(ctrl->playerLayout->posPtr.addr)); };
    uint8_t* const attack = reinterpret_cast<uint8_t*>(sp80);
    store(attack, vsub(load(attackBase), targetPos()));
    *reinterpret_cast<uint32_t*>(attack + 4) = 0;  // 401d3d90
    vec4f a = load(attack);
    a = vmove_xyz(a, vmulq(a, vrsqrt(VF00.w, dot3(a, a))));
    a = vmove_xyz(a, vmulbc_x(a, qmtc2(reach)));  // 401d3dc4
    store(attack, vmove_xyz(a, vadd(a, targetPos())));
    *reinterpret_cast<float*>(attack + 12) = 1.0f;
    *reinterpret_cast<float*>(attack + 4) += lift;  // 401d3df4

    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
    const int64_t hit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(ps2ptr<uint8_t>(layout->posPtr.addr)),
        reinterpret_cast<float*>(attack),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)) /* gcGlobalVar+0x230 */,
        nullptr, nullptr, nullptr, reinterpret_cast<int32_t (*)(void*, void*)>(&arrowFilter), nullptr);  // 401d3e2c
    if (hit != 0) {
        ::gamecore::setPosGazeCtrlWork(&ctrl->gazeCtrlWork, billboardPos);
        aiWork->useRandomRadius2 = 0;
    } else {
        ::gamecore::setPosGazeCtrlWork(&ctrl->gazeCtrlWork, reinterpret_cast<const float*>(attack));
        aiWork->useRandomRadius2 = 1;
    }

    float* const timer = &aiWork->attackPosTimer;
    if (ctrl->moveAttainFlag != 0) {
        float t = *timer;
        if (t <= 0.0f) {  // 401d3e78
            // 401d3e84..ee0: resolve the record reference at ctrlRef.
            const uint32_t word = *ps2ptr<uint32_t>(ctrlRef);
            const uint32_t off = word & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t base = off != 0 ? *ps2ptr<uint32_t>(ctrlRef - off) : 0u;
            uint32_t entry = 0;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
                entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        ((word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                            ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (entry != 0) {
                ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<::gamecore::ScriptCtrlDef>(entry)->statusBit);
            }
            t = reload;
        }
        *timer = t - gcGlobal()->gameDelta;  // gcGlobalVar+0x180
    } else if (::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_YAMORI2_ATTACK")) !=
               cls->controlMode) {
        *timer = 0.0f;  // 401d3f24
    }
}

// Exact port of SCRFuncYamoriBSetAttainPos (RETAIL GAMECORE 0x401D4020)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B66D0 -- the reference position is the retail cell 0x40233590
// UPGRADED: mods -- SCRFuncYamoriBSetAttainPos is hookable
inline void SCRFuncYamoriBSetAttainPos(uint8_t* selfObj, uint8_t* unread, uint8_t* useLastPlayerPos) {
    AOM_MOD_HOOK(SCRFuncYamoriBSetAttainPos, selfObj, unread, useLastPlayerPos);
    using namespace vu0;
    uint8_t* const ctrlWork = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(selfObj));

    alignas(16) float pos[4];
    alignas(16) float billboardPos[4];
    alignas(16) float dir[4];
    std::memcpy(pos, reinterpret_cast<const void*>(&yamoriAttainPosBase()),
                16);  // 401d4054/5c
    computeBillboardRotation(selfObj, billboardPos, 1,
                             static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(useLastPlayerPos)));  // 401d4070

    store(dir, vsub(load(billboardPos), load(pos)));
    dir[1] = 0.0f;  // 401d408c
    const vec4f d = load(dir);
    store(dir, vmove_xyz(d, vmulq(d, vrsqrt(VF00.w, dot3(d, d)))));
    dir[3] = 1.0f;  // 401d40c8
    ::gamecore::setAttainmentPosAndDirAndLock(reinterpret_cast<intptr_t>(ctrlWork), pos, dir);
}
