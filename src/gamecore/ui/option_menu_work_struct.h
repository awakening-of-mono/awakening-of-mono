#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

// The 40 bytes optionWorkWriteToSetters copies to gcGlobalVar playerControlButtonContext; each word is
// named by the _optionWorkSet index (or key setter) it feeds.
struct OptionMenuButtonContext {   // guess
    std::int32_t option15;         // guess
    std::int32_t option16;         // guess
    std::int32_t option8;          // guess
    std::int32_t option10;         // guess
    std::int32_t option9;          // guess
    std::int32_t option11;         // guess
    std::int32_t option7;          // guess
    std::int32_t bossInterestKey;  // guess
    std::int32_t zoomKey;          // guess
    std::int32_t interestKey;      // guess
};
static_assert(offsetof(OptionMenuButtonContext, option15) == 0x0);
static_assert(offsetof(OptionMenuButtonContext, option16) == 0x4);
static_assert(offsetof(OptionMenuButtonContext, option8) == 0x8);
static_assert(offsetof(OptionMenuButtonContext, option10) == 0xC);
static_assert(offsetof(OptionMenuButtonContext, option9) == 0x10);
static_assert(offsetof(OptionMenuButtonContext, option11) == 0x14);
static_assert(offsetof(OptionMenuButtonContext, option7) == 0x18);
static_assert(offsetof(OptionMenuButtonContext, bossInterestKey) == 0x1C);
static_assert(offsetof(OptionMenuButtonContext, zoomKey) == 0x20);
static_assert(offsetof(OptionMenuButtonContext, interestKey) == 0x24);
static_assert(sizeof(OptionMenuButtonContext) == 0x28);

// The optionMenuWork cell: optionWorkReadFromGetters fills it from the twelve getters and the button context.
struct OptionMenuWork {               // guess
    std::int32_t getterValues[7];     // getter/setter table entries 0..6  // guess
    OptionMenuButtonContext buttons;  // guess
    std::int32_t getterValuesB[5];    // getter/setter table entries 7..11  // guess
};
static_assert(offsetof(OptionMenuWork, getterValues) == 0x0);
static_assert(offsetof(OptionMenuWork, buttons) == 0x1C);
static_assert(offsetof(OptionMenuWork, getterValuesB) == 0x44);
static_assert(sizeof(OptionMenuWork) == 0x58);

}  // namespace gamecore
