#pragma once
// Split-screen co-op (PC upgrade, setting coop): graphFrameFinish's passes per half. It runs in the
// fade task, after st_disp gave P1's camera context back, and the glare easing and the camera blur
// carry state from the last frame, which while split is the other player's.
#include <cstdint>
#include <cstring>
#include <limits>
#include "../../link/data_cells.h"
#include "coop_view_backend.h"

namespace kernel {
namespace platform {
namespace coop {

struct PostCell {
    std::uint32_t addr, size;
};
// The glare/sun-flare easing (solarFlareBloomLadder: blur alpha; solar level, flare RGB, glow) and
// cameraBlur's last look-at, 8-frame intensity history and blur distance.
inline constexpr PostCell kPostCells[] = {{cell::manager::solarFlareFeedbackAlpha, 4},
                                          {cell::manager::solarFlareGhostAlpha, 20},
                                          {cell::manager::cameraBlurSavedLookAt, 48},
                                          {cell::manager::blurDistArray, 4}};
inline constexpr std::uint32_t kPostBytes = 76;
inline constexpr std::uint32_t kBlurDistCell = cell::manager::blurDistArray;

struct PostState {
    bool p2Valid = false;
    std::uint8_t p1[kPostBytes] = {};
    std::uint8_t p2[kPostBytes] = {};
};
inline PostState& postState() {
    static PostState s;
    return s;
}

inline void postCellsSave(std::uint8_t* out) {
    for (const PostCell& c : kPostCells) {
        std::memcpy(out, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(c.addr)), c.size);
        out += c.size;
    }
}
inline void postCellsLoad(const std::uint8_t* in) {
    for (const PostCell& c : kPostCells) {
        std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(c.addr)), in, c.size);
        in += c.size;
    }
}

// Around graphFrameFinish: on P2's frame, P2's camera context and P2's post cells are live inside it.
// P2's cells start as P1's easing, with a blur distance no blur base equals, so cameraBlur's own reset
// branch takes P2's look-at first.
struct PostFxScope {
    bool swapped = false, opened = false;
    PostFxScope() {
        ViewState& v = view();
        PostState& s = postState();
        if (!v.split) {
            s.p2Valid = false;
            return;
        }
        if (v.player == 0)
            return;
        if (!v.otherView) {
            openReplayWindow();
            if (!v.replay)
                return;
            opened = true;
        }
        postCellsSave(s.p1);
        if (s.p2Valid) {
            postCellsLoad(s.p2);
        } else {
            *reinterpret_cast<float*>(static_cast<std::uintptr_t>(kBlurDistCell)) =
                std::numeric_limits<float>::quiet_NaN();
        }
        swapped = true;
    }
    ~PostFxScope() {
        if (!swapped)
            return;
        PostState& s = postState();
        postCellsSave(s.p2);
        s.p2Valid = true;
        postCellsLoad(s.p1);
        if (opened)
            closeReplayWindow();
    }
    PostFxScope(const PostFxScope&) = delete;
    PostFxScope& operator=(const PostFxScope&) = delete;
};

}  // namespace coop
}  // namespace platform
}  // namespace kernel
