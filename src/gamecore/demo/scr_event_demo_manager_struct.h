#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

// RETAIL event demo slot: the two-entry table createScrEventDemoManager fills and passes to its
// script object. 0x58 from the table stride and scrDemoInit's 176-byte clear of both entries.
namespace gamecore {

struct ScrEventDemoManager {
    std::int32_t scriptObj;  // guess
    std::int32_t obj;      // guess
    std::int32_t lws;      // guess
    std::int32_t lwsMode;  // guess
    std::int32_t lwsDone;  // guess
    std::int32_t bgm;  // guess
    std::int32_t bgmWork;     // guess
    std::int32_t bgmStopped;  // guess
    std::int32_t flagId;  // guess
    std::int32_t clsFlagId;  // guess
    float duration;  // guess
    float elapsed;   // guess
    std::int32_t activeFlagId;  // guess
    std::int32_t condList;    // guess
    std::int32_t spawnChild;  // guess
    std::int32_t captionReady;       // guess
    std::int32_t captionFinished;    // guess
    std::int32_t managerDeleted;     // guess
    std::int32_t gateFlags;          // guess
    std::int32_t eyeCameraDisabled;  // guess
    std::int32_t skipped;            // guess
    std::int32_t captionTask;  // guess
};
static_assert(offsetof(ScrEventDemoManager, scriptObj) == 0x00);
static_assert(offsetof(ScrEventDemoManager, obj) == 0x04);
static_assert(offsetof(ScrEventDemoManager, lws) == 0x08);
static_assert(offsetof(ScrEventDemoManager, lwsMode) == 0x0C);
static_assert(offsetof(ScrEventDemoManager, lwsDone) == 0x10);
static_assert(offsetof(ScrEventDemoManager, bgm) == 0x14);
static_assert(offsetof(ScrEventDemoManager, bgmWork) == 0x18);
static_assert(offsetof(ScrEventDemoManager, bgmStopped) == 0x1C);
static_assert(offsetof(ScrEventDemoManager, flagId) == 0x20);
static_assert(offsetof(ScrEventDemoManager, clsFlagId) == 0x24);
static_assert(offsetof(ScrEventDemoManager, duration) == 0x28);
static_assert(offsetof(ScrEventDemoManager, elapsed) == 0x2C);
static_assert(offsetof(ScrEventDemoManager, activeFlagId) == 0x30);
static_assert(offsetof(ScrEventDemoManager, condList) == 0x34);
static_assert(offsetof(ScrEventDemoManager, spawnChild) == 0x38);
static_assert(offsetof(ScrEventDemoManager, captionReady) == 0x3C);
static_assert(offsetof(ScrEventDemoManager, captionFinished) == 0x40);
static_assert(offsetof(ScrEventDemoManager, managerDeleted) == 0x44);
static_assert(offsetof(ScrEventDemoManager, gateFlags) == 0x48);
static_assert(offsetof(ScrEventDemoManager, eyeCameraDisabled) == 0x4C);
static_assert(offsetof(ScrEventDemoManager, skipped) == 0x50);
static_assert(offsetof(ScrEventDemoManager, captionTask) == 0x54);
static_assert(sizeof(ScrEventDemoManager) == 0x58);  // stride `addiu s0,s0,88`; scrDemoInit clears 176 = 2 x 0x58

}  // namespace gamecore

inline ::gamecore::ScrEventDemoManager* eventDemoSlots() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::ScrEventDemoManager>(cell::gamecore::eventDemoSlots);
}
