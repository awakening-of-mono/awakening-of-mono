#pragma once
// Split-screen co-op (PC upgrade, setting coop): the player a hint belongs to, so that it shows only in that
// player's half with that player's button pictures, and the player whose pray opened the shrine's save menu.
#include <cstdint>
#include "../../gamecore/demo/scr_event_demo_manager_struct.h"
#include <cstdio>
#include "../memory/ps2_memory.h"
#include "coop_context_backend.h"
#include "coop_view_backend.h"

namespace kernel {
namespace platform {
namespace coop {

// createScrEventDemoManager's two 0x58-byte slots; +0 the manager object, +0x54 its caption task.
inline constexpr int kEventDemoSlots = 2;
inline constexpr std::uint32_t kEventDemoSlotSize = 0x58u;
inline constexpr int kHintStrips = 8;
inline constexpr int kHintReady = 16;

struct HintState {
    int slotOwner[kEventDemoSlots] = {-1, -1};  // -1: shown to both players
    struct Strip {
        std::uint32_t tex = 0, row = 0;
        int owner = -1;
    } strips[kHintStrips];
    int nextStrip = 0;
    std::int32_t ready[kHintReady] = {};  // caption sheets whose conditions hold for player 2 this frame
    int readyCount = 0;
    int saver = -1;  // the player whose pray opened the save menu; -1 none
};

inline HintState& hints() {
    static HintState s;
    return s;
}

// The event scripts' check for player 2, before player 1's pass (link/bridges/coop_hints.h).
inline void clearHintReady() {
    hints().readyCount = 0;
}

inline void noteHintReady(std::int32_t sheet) {
    HintState& h = hints();
    if (h.readyCount < kHintReady)
        h.ready[h.readyCount++] = sheet;
}

// A caption-only event demo (a hint) of caption sheet `sheet` took slot `slot`: it belongs to the player whose
// context started it (a player's own thread, a colossus tagged to its target, the event scripts' pass for that
// player), or to both when player 1's pass started one whose conditions held for player 2 too this frame. An
// event demo with an LWS is a cutscene, shown whole.
inline int noteEventDemo(int slot, bool captionOnly, std::int32_t sheet) {
    if (slot < 0 || slot >= kEventDemoSlots)
        return -1;
    HintState& h = hints();
    int owner = (captionOnly && playerObject(1) != 0) ? activePlayer() : -1;
    if (owner == 0)
        for (int i = 0; i < h.readyCount; ++i)
            if (h.ready[i] == sheet)
                owner = -1;
    h.slotOwner[slot] = owner;
    return owner;
}

// The other player's context asked for the demo slot `slot` already holds (its condition held for both, as a
// script of an area both stand in that tests no player in particular): it is shown to both.
inline void noteEventDemoAgain(int slot) {
    if (slot < 0 || slot >= kEventDemoSlots || playerObject(1) == 0)
        return;
    int& owner = hints().slotOwner[slot];
    if (owner >= 0 && owner != activePlayer()) {
        std::fprintf(stderr, "[coop-hint] event demo slot %d: player %d's context asks for it too -> both halves\n",
                     slot, activePlayer() + 1);
        owner = -1;
    }
}

// The owner of the event demo whose caption task (slot +0x54) is `task`; -1 when none holds it.
inline int ownerOfCaptionTask(std::uint32_t task) {
    if (task == 0 || playerObject(1) == 0)
        return -1;
    for (int i = 0; i < kEventDemoSlots; ++i) {
        const std::uint32_t slot = cell::gamecore::eventDemoSlots + static_cast<std::uint32_t>(i) * kEventDemoSlotSize;
        if (*ps2mem::ps2ptr<std::uint32_t>(slot) != 0 &&
            static_cast<std::uint32_t>(ps2mem::ps2ptr<const ::gamecore::ScrEventDemoManager>(slot)->captionTask) ==
                task)
            return hints().slotOwner[i];
    }
    return -1;
}

// A line owned by `owner` is left out of the other player's half, and every line of a whole-screen frame of the
// pause's held picture, which already shows it in its half. Online a line owned by a remote player is never drawn.
inline bool hiddenInView(int owner) {
    const bool hidden = (view().picture && !view().split) ||
                        (owner >= 0 && view().split && !view().full && viewPlayer() != owner) || isRemote(owner);
    static unsigned s_logged = 0;  // one line per (owner, split, view player, hidden)
    const unsigned bit =
        owner < 0 ? 0u : 1u << ((owner & 1) * 8 + (view().split ? 4 : 0) + (viewPlayer() & 1) * 2 + (hidden ? 1 : 0));
    if (bit != 0 && (s_logged & bit) == 0) {
        s_logged |= bit;
        std::fprintf(stderr, "[coop-hint] player %d's hint line, frame of %s: %s\n", owner + 1,
                     view().split ? (viewPlayer() == 0 ? "player 1's half" : "player 2's half") : "the whole screen",
                     hidden ? "left out" : "drawn");
    }
    return hidden;
}

// The caption strip (texture object, row) drawn this frame and whose it is, for its button pictures.
inline void noteStrip(std::uint32_t tex, std::uint32_t row, int owner) {
    HintState& h = hints();
    for (HintState::Strip& s : h.strips)
        if (s.tex == tex && s.row == row) {
            s.owner = owner;
            return;
        }
    if (owner < 0)
        return;
    h.strips[h.nextStrip] = {tex, row, owner};
    h.nextStrip = (h.nextStrip + 1) % kHintStrips;
}

inline int stripOwner(std::uint32_t tex, std::uint32_t row) {
    for (const HintState::Strip& s : hints().strips)
        if (s.tex == tex && s.row == row)
            return s.owner;
    return -1;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
