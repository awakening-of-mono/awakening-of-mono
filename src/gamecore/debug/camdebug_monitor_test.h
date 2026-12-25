#pragma once
#include "../gameflow/gameflow_scr_decls.h"
#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector, ::IdentityQuaternion — KERNEL geometry
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
// constants, preview 0x40033030 / 0x40032FF0
// (global scope, extern "C", no namespace)
#include "../../kernel/memory/ps2_memory.h"   // ::kernel::ps2mem::ps2ptr — low-RAM shadow
#include "../../manager/input/pad_history.h"  // ::manager::padManagerData —

// Targets of the five address-spelled aliases retired below.  GLOBAL scope on purpose: the
// `namespace manager` block further down sits INSIDE `namespace gamecore`, so it declares
// gamecore::manager::* and reaches none of this file's `::manager::` call sites.
namespace manager {
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);  // 0x4026CC98
int32_t GetClothDynamics(int32_t objHandle, float dt, float param2, int32_t targetParam,
                         int32_t flagParam);  // 0x402B1928
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat,
                                             const float* pos);              // 0x4025DF08
void SetCharacterObjDemoCutFinishFlag(int obj, int flag);                    // 0x402535B8
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);  // 0x4026F968
}  // namespace manager

namespace gamecore {

// Forward declarations for camera test functions

inline void DebugSetHorsePositionWithTargetOfs(void* cameraState, void* targetOffset);

// Exact port of camdebug_for_monitortest (PREVIEW GAMECORE 0x40107400)
// UPGRADED: mods -- camdebug_for_monitortest is hookable
inline void camdebug_for_monitortest() {
    AOM_MOD_HOOK(camdebug_for_monitortest);
    void* cameraManager = get_main_cameraman();  // 40107408
    const int32_t cameraTarget =                 // 40107410
        get_cur_camera_target(static_cast<const char*>(cameraManager));

    const ::manager::PadManagerChannel* pad = ::manager::padManagerData();  // 40107418/1c
    if ((pad[1].state.held & ::kernel::kIosPadR2) == 0)
        return;  // 40107424/28
    if ((pad[1].state.pressed & ::kernel::kIosPadCross) == 0)
        return;  // 40107434/38

    DebugSetHorsePositionWithTargetOfs(  // 4010744c
        ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(cameraTarget)),
        ::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(cell::gamecore::debugHorseTargetOfs)));  // 40107440/48
}

namespace manager {
extern void CallLayoutObjDebugResetFunc(int32_t obj);
extern void ForceUnparentLayoutObj(int32_t obj);
}

// External function declarations
extern "C" {}

void initLayoutCharObj(int* obj, std::int32_t flag);

// Exact port of DebugSetHorsePositionWithTargetOfs (RETAIL GAMECORE 0x40105940)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40105280 -- character class offsets
// UPGRADED: mods -- DebugSetHorsePositionWithTargetOfs is hookable
inline void DebugSetHorsePositionWithTargetOfs(void* cameraState, void* targetOffset) {
    AOM_MOD_HOOK(DebugSetHorsePositionWithTargetOfs, cameraState, targetOffset);
    // VU0 vector addition
    int32_t camObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraState));
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj)));

    float* basePos = ::kernel::ps2mem::ps2ptr<float>(  // 401052a8 lw v1,308(v0)
        layoutClass->posPtr.addr);
    float* offset = reinterpret_cast<float*>(targetOffset);

    // Add vectors (VU0: lqc2 + vadd.xyz + sqc2)
    float resultPos[4];
    resultPos[0] = basePos[0] + offset[0];
    resultPos[1] = basePos[1] + offset[1];
    resultPos[2] = basePos[2] + offset[2];
    resultPos[3] = basePos[3] + offset[3];

    // Iterate through group 0x4020926C
    uintptr_t iter = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    int32_t currentObj = 0;

    if (iter != 0) {
        currentObj = iter;

        while (true) {
            // Process object
            ::manager::ForceUnparentLayoutObj(currentObj);
            ::manager::CallLayoutObjDebugResetFunc(currentObj);
            ::gamecore::initLayoutCharObj(
                reinterpret_cast<int*>(static_cast<uintptr_t>(static_cast<uint32_t>(currentObj))), 0);

            ::manager::LayoutClass* const objLayoutClassObj =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj)));
            uint8_t* objLayoutClass = reinterpret_cast<uint8_t*>(objLayoutClassObj);

            if (objLayoutClass != 0) {
                // Store position data at +0x134 (16 bytes)
                uint32_t* destPos = ::kernel::ps2mem::ps2ptr<uint32_t>(  // 40105320 lw a1,308(s1)
                    objLayoutClassObj->posPtr.addr);
                std::memcpy(destPos, resultPos, 16);

                // Store position data at +0x40 (16 bytes)
                std::memcpy(objLayoutClassObj->rootPos, resultPos, 16);

                // 0x40105330 `lq v1,0(s4)` / 0x40105338 `sq v1,48(s1)`: 16 bytes from ZeroVector
                // (reloc sym_idx=3984, TRUE 0x40033030) stored at +0x30.
                std::memcpy(objLayoutClassObj->velocity, ::ZeroVector, 16);

                // Check character class
                ::manager::CharacterClass* const charClassObj =
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj)));
                uint8_t* const charClass = reinterpret_cast<uint8_t*>(charClassObj);

                if (charClass == nullptr) {
                    ::manager::UpdateLayoutClassSimpleGeometry(objLayoutClass, 100.0f);
                    ::manager::GetClothDynamics(currentObj, 0.01f, 100.0f, 1, 0);
                    ::manager::UpdateLayoutClassPastSimpleGeometry(objLayoutClassObj);
                } else {
                    // Has character class path
                    ::manager::UpdateCharacterClassGeometry(charClass);

                    ::manager::LayoutClass* const lcBase = objLayoutClassObj;
                    const float* quat = ::kernel::ps2mem::ps2ptr<const float>(  // 40105358 lw a2,316(s1)
                        lcBase->quatPtr.addr);
                    const float* pos = ::kernel::ps2mem::ps2ptr<const float>(  // 4010535c lw a3,308(s1)
                        lcBase->posPtr.addr);
                    ::manager::charrootdyn_getRegularColFinderPosition(&charClassObj->collisionFinderPos[0], charClass,
                                                                       quat, pos);

                    ::manager::UpdateCharacterClassPastGeometry(charClassObj);
                    // 0x40105378 a0=s2, a1=1.
                    ::manager::SetCharacterObjDemoCutFinishFlag(currentObj, 1);
                }

                ::manager::SetLayoutClassRootQuaternion(objLayoutClass, ::IdentityQuaternion);
            }

            // Next iteration
            iter = ::kernel::isysGroupForNext(iter);
            if (iter == 0)
                break;
            currentObj = iter;  // Host returns objDataPtr directly
        }
    }

    if (currentObj != 0) {                       // 401053e0 beq s2,zero
        ::kernel::isysGroupForExit(currentObj);  // 401053e8
    }
}

// Global new camera debug state (retail-only)
struct NewCameraDebugState {
    char padding_0x00[0xd0];
    uint64_t timestamp1;  // +0xd0: timer value 1
    uint64_t timestamp2;  // +0xd8: timer value 2
};

// Exact port of testGetCamPos (PREVIEW GAMECORE 0x4010A500)
// UPGRADED: mods -- testGetCamPos is hookable
inline void* testGetCamPos(void* outQuad, uint8_t* matDst) {
    AOM_MOD_HOOK(testGetCamPos, outQuad, matDst);
    void* const cameraObj = ::gamecore::get_main_cameraman_camera_obj();  // 4010a51c

    const void* sourcePos;
    if (cameraObj != nullptr) {  // 4010a530
        ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(  // 4010a538
                ::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(cameraObj)))));
        // The binary dereferences lc unconditionally; lc == 0 is a real outcome of
        // GetLayoutClass, so route the sub-64KB reads through the low-RAM shadow rather than
        // adding a guard the PS2 does not have.
        const int32_t mat = static_cast<int32_t>(lc->nodeMatrices2.addr);  // 4010a54c
        ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(matDst),
                                *reinterpret_cast<const ::kernel::Mat4*>(reinterpret_cast<uint8_t*>(  // 4010a548
                                    static_cast<uintptr_t>(static_cast<uint32_t>(mat)))));
        const uint32_t pos = lc->posPtr.addr;                    // 4010a550
        sourcePos = ::kernel::ps2mem::ps2ptr<const float>(pos);  // 4010a558 lq
    } else {
        sourcePos = ::ZeroVector;  // 4010a560 lq
    }

    std::memcpy(outQuad, sourcePos, 16);  // 4010a564 sq
    return cameraObj;                     // 4010a568
}

// Forward declarations for script attainment functions
SCRDataCtrlWork* getSCRDataCtrlWork(void* scriptContext);                  // Get script data control work
void setAttainmentPosAndDirPos(void* target, void* srcPos, void* srcDir);  // Set attainment position and direction
void setAttainmentPos(void* dataCtrlWork, void* pos);                      // Set attainment position

}  // namespace gamecore
