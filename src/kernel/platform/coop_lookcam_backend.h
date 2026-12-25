#pragma once
// Split-screen co-op (PC upgrade, setting coop): the colossus look-at camera (the boss subjective LWS
// camera) belongs to the player whose chord booted it. It is the one main-type LWS slot, which every
// cameraman would take; while it has an owner, the main-type query answers "none" in any other player's
// context, so that player's cameraman keeps its game camera and only the owner's half shows the look.
#include <cstdint>
#include "coop_context_backend.h"
#include "settings_backend.h"

namespace kernel {
namespace platform {
namespace coop {

struct LookCam {
    int owner = -1;          // the player whose chord booted the slot; -1 none
    std::uint32_t slot = 0;  // the LWS slot it took
    std::int32_t res = 0;    // the slot's resource word at the boot
};

inline LookCam& lookCam() {
    static LookCam s;
    return s;
}

// The owned slot, while it still holds the resource its owner booted.
inline bool lookCamLive() {
    const LookCam& l = lookCam();
    return l.owner >= 0 && l.slot != 0 &&
           *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(l.slot)) == l.res;
}

// True when `slot` is the look-at camera of a player other than the live context's.
inline bool lookCamHidden(const void* slot) {
    if (slot == nullptr || !coopOn() || !lookCamLive())
        return false;
    return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(slot)) == lookCam().slot &&
           activePlayer() != lookCam().owner;
}

// The owned slot is hidden in the live context.
inline bool lookCamHiddenNow() {
    return coopOn() && lookCamLive() && activePlayer() != lookCam().owner;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
