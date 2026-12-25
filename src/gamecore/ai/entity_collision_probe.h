#pragma once
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "animal_ai_decls.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVectorInv
#include "../../manager/geometry/layout_class_struct.h"
#include "ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace manager {}
namespace gamecore {
inline void initSmallAnimalStateOnChange(std::uint8_t* gexWork);  // 0x4019D6B8
inline uint32_t StageManagerCheckAreaExist(const float* position);
inline bool SCRSetRootScaleRatio(void* obj, float scale);
}  // namespace gamecore
inline void initSmallAnimalAIParams(void* gexWork);         // 0x4019E1E0
inline void entityStateMachineDispatch(void* entity);       // 0x401AD538
inline void updateCharacterActionState(void* gexWork);      // 0x4019E4F8
inline void updateTimersAndBounds(std::uintptr_t gexAddr);  // 0x4019ECC8

// ClipCollisionDirectCallBack — MANAGER 0x402A7D28 (GAMECORE-view import 0x400A7D28).
namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);     // 0x4018C448
uint32_t AI_JudgeColAttrFunc(int32_t collResult);  // 0x4018C468
// The XFF-link bridge over manager::ParentLayoutObj (MANAGER 0x4026F5F0); body
// link/bridges/gamecore_to_manager.h, spelled verbatim so this file needs no include.
}  // namespace gamecore

// Exact port of updateEntityCollisionProbe (RETAIL GAMECORE 0x401B0840)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019EE60 -- waits for the player at work+0x44, skips the AI while gcGlobalVar+0x190 <= 0, and stores the float-sample flag at class +0x52C
// UPGRADED: mods -- updateEntityCollisionProbe is hookable
inline void updateEntityCollisionProbe(void* gexWorkRaw) {
    AOM_MOD_HOOK(updateEntityCollisionProbe, gexWorkRaw);
    using namespace vu0;
    std::uint8_t* const work = static_cast<std::uint8_t*>(gexWorkRaw);
    ::gamecore::GexWork* const workObj = reinterpret_cast<::gamecore::GexWork*>(work);
    bool inLoadedArea = true;
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());  // sp+144
    alignas(16) float downDir[4];
    alignas(16) float rayEnd[4];
    alignas(16) float rayStart[4];
    static thread_local const std::uintptr_t s_hitRecord = ::kernel::ps2mem::createPartition(0x50, 0x10);

    while (true) {
        ::manager::LayoutClass* const selfLayout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        for (;;) {
            const uint64_t player =
                ::gamecore::SCRGetFirstObj(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup));
            workObj->playerObj = static_cast<std::int32_t>(player);
            if (player != 0)
                break;
            ::gamecore::scrRun();
        }
        std::uint32_t selfObj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
        void* const selfPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj));
        ::manager::CharaCtrlResetAllScriptCtrlStatus(selfPtr);
        ::gamecore::SCRCharaTurnDirectInput(reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(selfObj)), 0.0f);
        ::gamecore::SCRSetRootScaleRatio(selfPtr, 1.0f);
        if (::gamecore::StageManagerCheckAreaExist(::kernel::ps2mem::ps2ptr<float>(selfLayout->posPtr.addr)) ==
            0) {  // beql: skip the AI
            inLoadedArea = false;
        } else {
            if (!inLoadedArea) {  // first frame back in a loaded area: re-seat on the ground below
                selfObj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
                ::manager::LayoutClass* const lc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
                vec4f vf14, vf15, vf16;
                quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<float>(lc->quatPtr.addr)), vf14, vf15,
                                 vf16);  // lw 316(v0); lqc2
                store(downDir, mat4_mul_vec4(vf14, vf15, vf16, VF00, load(::YUnitVectorInv)));
                std::memcpy(rayStart, ::kernel::ps2mem::ps2ptr<float>(lc->posPtr.addr), 16);
                std::memcpy(rayEnd, rayStart, 16);  // vadd.xyz keeps vf5.w
                rayEnd[0] = rayStart[0] + downDir[0];
                rayEnd[1] = rayStart[1] + downDir[1];
                rayEnd[2] = rayStart[2] + downDir[2];
                std::uint8_t* const hitRecord = reinterpret_cast<std::uint8_t*>(s_hitRecord);
                const int64_t res = ::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<int32_t*>(hitRecord), rayStart, rayEnd,
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
                    reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
                    reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);
                if (res != 0) {
                    ::manager::ParentLayoutObj(static_cast<std::int32_t>(selfObj),
                                               reinterpret_cast<::manager::GeometryPointer*>(hitRecord));
                } else {
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        reinterpret_cast<void*>(static_cast<std::uintptr_t>(selfObj)),
                        ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRFall",
                                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit)));
                }
            }
            inLoadedArea = true;
            if (0.0f < gcGlobal()->animeDelta) {  // 0x401B0A38
                ::initSmallAnimalAIParams(gexWorkRaw);
                ::entityStateMachineDispatch(gexWorkRaw);
                ::gamecore::initSmallAnimalStateOnChange(work);
                ::updateCharacterActionState(gexWorkRaw);
                selfObj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
                uint8_t* const cc = reinterpret_cast<uint8_t*>(
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj))));
                const int32_t sampled = ::gamecore::AI_OptFloatFrameSample(
                    static_cast<int32_t>(selfObj), reinterpret_cast<std::uint8_t*>(&workObj->optimize.active));
                *(cc + 0x52C) = sampled != 0 ? 1 : 0;
                ::updateTimersAndBounds(reinterpret_cast<std::uintptr_t>(gexWorkRaw));
            }
        }
        ::kernel::isysGetThisSubThread();
        ::nico::scrRunM(1);
    }
}
