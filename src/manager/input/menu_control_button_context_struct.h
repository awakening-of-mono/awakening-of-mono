#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The 13-byte table the cell menuControlButtonMap points at (MenuControlButtonContext_control_europe by default):
// one padManagerData bit number per menu action, as the sprite menus' pad read and its helpers test them.
struct MenuControlButtonContext {
    std::int8_t decide;
    std::int8_t cancel;
    std::int8_t move[4];  // left, right, up, down in a horizontal menu; up, down, left, right in a vertical one
    std::int8_t r1;
    std::int8_t l1;
    std::int8_t start;
    std::int8_t select;
    std::int8_t anyDecide;
    std::int8_t horseChange1;  // spriteMenuObjPadChangeHorse's result 1
    std::int8_t horseChange2;  // its result 2
};
static_assert(offsetof(MenuControlButtonContext, cancel) == 0x1);
static_assert(offsetof(MenuControlButtonContext, r1) == 0x6);
static_assert(offsetof(MenuControlButtonContext, anyDecide) == 0xA);
static_assert(offsetof(MenuControlButtonContext, horseChange1) == 0xB);
static_assert(offsetof(MenuControlButtonContext, horseChange2) == 0xC);
static_assert(sizeof(MenuControlButtonContext) == 0xD);

}  // namespace manager
