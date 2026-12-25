#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../character/script_class_struct.h"
#include "../geometry/script_obj_def_struct.h"

namespace manager {

// The isys kind-0x1D object CreateLwsDemoOrientManagerObj creates with base size 0xC0. letter is the one
// isysInitISYSLetterObj stores; origin..currentEntry is the SetDemoMotionOrientInfo / GetDemoOrientNext record;
// groupB8 is the isys group InitLwsDemoOrientManagerObj initialises.
struct LwsDemoOrientManagerObj {
    ::kernel::IsysObj header;
    std::uint32_t letter;  // guess
    ScriptClassHeader scriptClassHeader20;
    float origin[4];  // SetDemoMotionOrientInfo copies the geo data quad here (ZeroPoint without one)  // guess
    std::int32_t entryTable;     // guess
    std::uint32_t currentEntry;  // guess
    std::uint8_t padA8[0x8];
    std::int32_t cutFinishFlag;
    float elapsedTime;  // guess
    std::uint8_t groupB8[0x8];
};
static_assert(offsetof(LwsDemoOrientManagerObj, header) == 0x00);
static_assert(offsetof(LwsDemoOrientManagerObj, letter) == 0x1C);
static_assert(offsetof(LwsDemoOrientManagerObj, scriptClassHeader20) == 0x20);
static_assert(offsetof(LwsDemoOrientManagerObj, origin) == 0x90);
static_assert(offsetof(LwsDemoOrientManagerObj, entryTable) == 0xA0);
static_assert(offsetof(LwsDemoOrientManagerObj, currentEntry) == 0xA4);
static_assert(offsetof(LwsDemoOrientManagerObj, padA8) == 0xA8);
static_assert(offsetof(LwsDemoOrientManagerObj, cutFinishFlag) == 0xB0);
static_assert(offsetof(LwsDemoOrientManagerObj, elapsedTime) == 0xB4);
static_assert(offsetof(LwsDemoOrientManagerObj, groupB8) == 0xB8);
static_assert(sizeof(LwsDemoOrientManagerObj) == 0xC0);

// The block StartLwsDemoManager builds for CreateLwsDemoOrientManagerObj; InitLwsDemoOrientManagerObj hands the two
// trailing words to SetDemoMotionOrientInfo.
struct LwsDemoOrientManagerCreateParam {  // guess
    ScriptObjDef script;
    std::int32_t geoHandle;  // guess
    std::int32_t geoData;    // guess
};
static_assert(offsetof(LwsDemoOrientManagerCreateParam, script) == 0x0);
static_assert(offsetof(LwsDemoOrientManagerCreateParam, geoHandle) == 0x24);
static_assert(offsetof(LwsDemoOrientManagerCreateParam, geoData) == 0x28);
static_assert(sizeof(LwsDemoOrientManagerCreateParam) == 0x2C);

}  // namespace manager
