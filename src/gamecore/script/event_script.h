#pragma once

#include "../nico/nico_common_decls.h"
#include "event_script_class_struct.h"
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"

namespace gamecore {

inline float GetCurrentGameAnimeTimeScaleRatio();  // 0x4010B7F8, ui/time_attack.h

// GetGeometryPointerCharColAttr -- PREVIEW MANAGER 0x40242F60 (exact symbol; retail

// Exact port of coliJudgeNotWater (PREVIEW GAMECORE 0x40208378):
// UPGRADED: mods -- coliJudgeNotWater is hookable
inline int32_t coliJudgeNotWater(void* rec, void* userArg) {
    AOM_MOD_HOOK(coliJudgeNotWater, rec, userArg);
    const uint64_t attr = *::kernel::ps2mem::ps2ptr<const uint64_t>(
        static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(rec))));
    return (attr & ::manager::kCollisionAttrMaterialMask) != ::manager::kCollisionMaterialWater1Top;
}

// Exact port of getEventScriptClass (PREVIEW GAMECORE 0x402085D8):
// UPGRADED: mods -- getEventScriptClass is hookable
inline intptr_t getEventScriptClass(intptr_t obj) {
    AOM_MOD_HOOK(getEventScriptClass, obj);
    intptr_t result = obj + 0x20;
    char marker = static_cast<char>(reinterpret_cast<const ::kernel::IsysObj*>(obj)->type);
    if (marker != ' ') {
        result = 0;
    }
    return result;
}

inline void scrRun();
// Exact port of nico_defaultAI (RETAIL GAMECORE 0x4010B3D8)
// UPGRADED: mods -- nico_defaultAI is hookable
inline void nico_defaultAI() {
    AOM_MOD_HOOK(nico_defaultAI);
    do {
        ::gamecore::scrRun();  // 0x4010a968  jal 0x00187200
    } while (true);  // 0x4010a970  beq zero,zero,0x4010a968 — loops onto the jal
}

inline void scrRun();
// Exact port of nico_volatileDefaultAI (RETAIL GAMECORE 0x4010B3F0)
// UPGRADED: mods -- nico_volatileDefaultAI is hookable
inline void nico_volatileDefaultAI() {
    AOM_MOD_HOOK(nico_volatileDefaultAI);
    // Call scheduler/thread function (retail: jal 0x001945e8)
    ::gamecore::scrRun();  // retail 0x001945e8 = NICO script VM yield (same as scrRun)

    // Infinite loop back to the function call
    while (true) {
        ::gamecore::scrRun();
    }
}

inline void scrRun();
// Exact port of nico_ResetScriptCtrlAI (PREVIEW GAMECORE 0x4010A998)
// UPGRADED: mods -- nico_ResetScriptCtrlAI is hookable
inline void nico_ResetScriptCtrlAI() {
    AOM_MOD_HOOK(nico_ResetScriptCtrlAI);
    do {
        void* obj =
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));  // 0x0001c5d8
        ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);  // 0x0004cc88 = MANAGER 0x4024CC88
        ::gamecore::scrRun();                               // 0x00187200 — yield each frame
    } while (true);
}

inline void scrRun();
// Exact port of nico_updatescript (PREVIEW GAMECORE 0x4013E320):
// UPGRADED: mods -- nico_updatescript is hookable
inline void nico_updatescript() {
    AOM_MOD_HOOK(nico_updatescript);
    // Block-scope externs to avoid conflicts with extern "C" versions
    extern float& gcGameInvDelta;

    intptr_t obj =
        static_cast<intptr_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::manager::LayoutClass* const objDataObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* objData = reinterpret_cast<uint8_t*>(objDataObj);
    do {
        ::manager::UpdateLayoutClassPastSimpleGeometry(objDataObj);
        ::manager::UpdateLayoutClassParentGeometry(objDataObj, 0, 0);
        ::manager::UpdateLayoutClassSimpleGeometry(objData, gcGameInvDelta);
        ::manager::FlushCollisionWork(obj);  // finalize update
        ::gamecore::scrRun();                // yield to scheduler
    } while (true);
}

// Exact port of initEventScriptObj (PREVIEW GAMECORE 0x40208628)
// UPGRADED: mods -- initEventScriptObj is hookable
inline void initEventScriptObj(uint64_t obj, uint32_t* initData, void* partition) {
    AOM_MOD_HOOK(initEventScriptObj, obj, initData, partition);
    // sect 5 base 0x40208DF0 + 0x1D88 = 0x4020AB78; the global is that base + 0x10.
    static constexpr uint32_t kEventScriptObjBase = cell::gamecore::eventScriptObjDef;

    // 40208654: *(base + 0x10) = initData[0]
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(kEventScriptObjBase + 0x10u)) = *initData;

    // 40208650: initScriptObj(obj, base, <forwarded a2>)
    ::manager::initScriptObj(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)),
                             ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(kEventScriptObjBase)),
                             static_cast<uint32_t>(reinterpret_cast<uintptr_t>(partition)));

    // The work area is obj+0x20 when the object is an event-script object, else 0.
    int eventClass = static_cast<int>(obj) + 0x20;
    if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(static_cast<int>(obj)))->type !=
        ::kernel::kEventScriptObj) {
        eventClass = 0;
    }

    // Store config values to work area
    ::kernel::ps2mem::ps2ptr<EventScriptClass>(static_cast<std::uint32_t>(eventClass))->scriptFunc = initData[1];
    ::kernel::ps2mem::ps2ptr<EventScriptClass>(static_cast<std::uint32_t>(eventClass))->stageArea =
        static_cast<std::int32_t>(initData[2]);
}

}  // namespace gamecore

#include "../nico/nico_character_attr.h"
