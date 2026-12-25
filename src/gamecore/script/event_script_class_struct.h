#pragma once

#include <cstddef>
#include <cstdint>
#include "../../manager/character/script_class_header_struct.h"

namespace gamecore {

// The class getEventScriptClass returns: the 0xA0-byte kind-0x20 object +0x20. createEventScriptObj and
// initEventScriptObj store the definition's second and third words at +0x70 / +0x74.
struct EventScriptClass {  // guess
    ::manager::ScriptClassHeader header;
    std::uint32_t scriptFunc;  // execSCRBaseFunc's function when the area matches  // guess
    std::int32_t stageArea;    // compared with the current stage area  // guess
    std::uint8_t pad78[0x8];
};
static_assert(offsetof(EventScriptClass, header) == 0x0);
static_assert(offsetof(EventScriptClass, scriptFunc) == 0x70);
static_assert(offsetof(EventScriptClass, stageArea) == 0x74);
static_assert(sizeof(EventScriptClass) == 0x80);

}  // namespace gamecore
