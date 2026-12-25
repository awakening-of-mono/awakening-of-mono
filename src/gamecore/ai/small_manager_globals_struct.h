#pragma once

#include <cstddef>
#include <cstdint>

struct SmallManagerGlobals {
    uint8_t pad_0000[0x09d8];
    uint32_t poolALowMemory;  // guess
    uint8_t pad_09dc[0x09e4];
    uint32_t proximityLoadDone;  // guess
    uint32_t proximityGeoDone;   // guess
    uint32_t proximityAccept;    // guess
    uint32_t active;             // guess
    uint32_t systemLock;
};
static_assert(offsetof(SmallManagerGlobals, poolALowMemory) == 0x9D8);
static_assert(offsetof(SmallManagerGlobals, proximityLoadDone) == 0x13C0);
static_assert(offsetof(SmallManagerGlobals, proximityGeoDone) == 0x13C4);
static_assert(offsetof(SmallManagerGlobals, proximityAccept) == 0x13C8);
static_assert(offsetof(SmallManagerGlobals, active) == 0x13CC);
static_assert(offsetof(SmallManagerGlobals, systemLock) == 0x13D0);
