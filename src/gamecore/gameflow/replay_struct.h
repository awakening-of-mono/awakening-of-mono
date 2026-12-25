#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

enum ReplayCloseFlags : std::int32_t {
    kReplayCloseIn = 0x2,       // guess
    kReplayClosePause = 0x4,    // guess
    kReplayCloseRetry = 0x8,    // guess
    kReplayCloseEnd = 0x10,     // guess
    kReplayCloseOver = 0x40,    // guess
    kReplayCloseOverBg = 0x80,  // guess
};

// Replay::phase, named from the handler that writes or acts on each value. 0, 5, 6 and 12 have no writer.
enum ReplayPhase : std::int32_t {
    kReplayPhaseInMenu = 1,       // ReplayInScriptBegin
    kReplayPhasePauseMenu = 2,    // ReplayPauseScriptBegin; every "No" returns here
    kReplayPhaseRetryMenu = 3,    // Retry picked; replayRetryBegin
    kReplayPhaseEndMenu = 4,      // End (kaisou) picked; replayEndBegin
    kReplayPhaseOverMenu = 7,     // ReplayGameOverScriptBegin, replayOverAlertBegin
    kReplayPhaseRetryChosen = 8,  // "Yes" on the retry / in menu, Retry on the over menu
    kReplayPhaseClosePause = 9,   // Continue, cancel or Start: the pause menu closes
    kReplayPhaseBackToOver = 10,  // "No" on the end menu opened from the over menu
    kReplayPhaseEndChosen = 11,   // "Yes" on the end menu
    kReplayPhaseInDeclined = 13,  // "No" or cancel on the in menu
    kReplayPhaseItemSelect = 14,  // the omake item checkbox list
    kReplayPhaseItemReload = 15,  // waiting for st_pausemenu_load_omake_chara
    kReplayPhaseOptions = 16,     // OptionMenuStart runs to completion
};

// g_Replay, 0x20 bytes by its retail symbol size.
struct Replay {
    std::int32_t pauseScriptThread;  // guess
    std::int32_t phase;              // guess
    std::int32_t inOverMenu;         // guess
    std::int32_t closeFlags;         // guess
    std::uint8_t pad10[0x8];
    std::int32_t unused_18;        // only zeroed
    std::int32_t pauseLayerIndex;  // guess
};

static_assert(sizeof(Replay) == 0x20);
static_assert(offsetof(Replay, pauseScriptThread) == 0x00);
static_assert(offsetof(Replay, phase) == 0x04);
static_assert(offsetof(Replay, inOverMenu) == 0x08);
static_assert(offsetof(Replay, closeFlags) == 0x0C);
static_assert(offsetof(Replay, unused_18) == 0x18);
static_assert(offsetof(Replay, pauseLayerIndex) == 0x1C);

}  // namespace gamecore

inline ::gamecore::Replay* g_Replay() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::Replay>(cell::gamecore::g_Replay);
}
