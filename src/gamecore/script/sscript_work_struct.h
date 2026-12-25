#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The .bss cell sScriptWork that getSScriptWork returns; updateSScriptSystem fills it each tick.
struct SScriptWork {
    std::int32_t playerObj;     // the first member of gcGlobalVar::playerGroup  // guess
    std::int32_t playerLayout;  // GetLayoutClass(playerObj)  // guess
};
static_assert(offsetof(SScriptWork, playerObj) == 0x0);
static_assert(offsetof(SScriptWork, playerLayout) == 0x4);

}  // namespace gamecore
