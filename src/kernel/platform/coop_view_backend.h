#pragma once
// Split-screen co-op (PC upgrade, setting coop): which player's view this frame renders, and the
// display window in which the camera context holds that player's camera.
// Without a split the view player stays 0 and no
// window opens.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include "coop_context_backend.h"
#include "../../manager/sprite/sprite_menu_layer_struct.h"

namespace kernel {
namespace platform {
namespace coop {

inline constexpr std::uint32_t kCameraContextSize = 0x6A0u;  // create_camera_context
inline constexpr int kSplitSettleFrames = 30;

// The split is local co-op's alone: kLocalPlayers halves, player 1 on even frames and player 2 on odd ones. Online
// each machine draws one full-screen view of its own player.
static_assert(kLocalPlayers == 2, "the split view draws two halves, by frame parity");

struct ViewState {
    bool split = false;
    int player = 0;  // the player this frame renders (0 or 1)
    int settled = 0;
    int hold = 0;                            // frames the screen stays whole whatever drives it (the controller alert)
    bool resume = false;                     // a pause or the alert took the split off: it comes back without settling
    bool riseBack = false;                   // this pause's map camera has started back down
    const std::uint8_t* pauseMap = nullptr;  // pauseMapRun's frame; +0x14 the MAP_ALL layer's fade
    bool holdPicture = false;                // the hold is the controller alert's: it draws over the held picture
    bool picture = false;                    // a pause holds the split picture (GsVramBackend::Picture)
    bool pictureShow = false;                // this frame draws over it, on the whole screen
    float pictureFade = 0.0f;
    float bars = 0.0f;  // last frame's demo-bar cover (link/bridges/coop_view.h)
    std::uint32_t frame = 0;
    // P2's cameraman (link/bridges/coop_view.h).
    std::uint32_t cameraman = 0, cameraObj = 0, target = 0;
    std::int32_t slot = -1;
    // The display window: P1's context kept while the live one holds the view player's.
    std::uint8_t* ctx = nullptr;
    bool open = false;
    bool viewCtxValid = false;
    bool closedThisFrame = false;  // st_disp closed a window this frame: viewCtx is this frame's view
    bool replay = false;           // the frame's render holds viewCtx in the live context
    // coop_split_render = full: this frame draws both halves. The tick runs as an alternate-mode frame of `player`;
    // each draw pass also runs once for the other player (OtherViewScope), into that half's own queue.
    bool full = false;
    int route = -1;          // the half the draws queued now belong to; -1 both
    bool otherView = false;  // inside an OtherViewScope
    alignas(16) std::uint8_t simCtx[kCameraContextSize] = {};
    alignas(16) std::uint8_t viewCtx[kCameraContextSize] = {};
    alignas(16) std::uint8_t replaySave[kCameraContextSize] = {};
};

inline ViewState& view() {
    static ViewState v;
    return v;
}

// The player this frame renders, while that player is still registered.
inline int viewPlayer() {
    const int p = view().player;
    return (p != 0 && playerObject(p) == 0) ? 0 : p;
}

// Each half updates every other frame while split, so its HUD steps two frames' time.
inline float hudDtScale() {
    return view().split ? 2.0f : 1.0f;
}

// The context simulation reads: P1's kept copy while the window is open, else the live one.
inline std::uint8_t* simCameraContext(std::uint8_t* live) {
    const ViewState& v = view();
    return v.open ? const_cast<std::uint8_t*>(v.simCtx) : live;
}

// After P1's context update: keep it and load the view player's last context, which the caller then
// updates from that player's camera.
inline void openWindow(std::uint8_t* ctx) {
    ViewState& v = view();
    if (v.open || ctx == nullptr)
        return;
    std::memcpy(v.simCtx, ctx, kCameraContextSize);
    if (v.viewCtxValid)
        std::memcpy(ctx, v.viewCtx, kCameraContextSize);
    v.ctx = ctx;
    v.open = true;
}

// Keeps the view player's context for its next frame and gives P1's back.
inline void closeWindow() {
    ViewState& v = view();
    if (!v.open)
        return;
    std::memcpy(v.viewCtx, v.ctx, kCameraContextSize);
    v.viewCtxValid = true;
    std::memcpy(v.ctx, v.simCtx, kCameraContextSize);
    v.open = false;
    v.closedThisFrame = true;
}

// The frame's render after the scheduler tick (runtime::frameEnd's view 0 camera, then dlSwap's GS
// replay) reads the live camera context, which st_disp gave back to P1: from here to
// closeReplayWindow it holds the view player's context again.
inline void openReplayWindow() {
    ViewState& v = view();
    if (!v.closedThisFrame || v.replay || v.open || v.ctx == nullptr)
        return;
    std::memcpy(v.replaySave, v.ctx, kCameraContextSize);
    std::memcpy(v.ctx, v.viewCtx, kCameraContextSize);
    v.replay = true;
}

inline void closeReplayWindow() {
    ViewState& v = view();
    if (!v.replay)
        return;
    std::memcpy(v.ctx, v.replaySave, kCameraContextSize);
    v.replay = false;
}

// Full split, a P1 frame: P2's context of this frame, computed after P1's and given back at once, so the other
// half's passes draw from it while the tick keeps P1's.
inline void keepViewCtx() {
    ViewState& v = view();
    if (!v.open)
        return;
    std::memcpy(v.viewCtx, v.ctx, kCameraContextSize);
    v.viewCtxValid = true;
    std::memcpy(v.ctx, v.simCtx, kCameraContextSize);
    v.open = false;
}

// Full split: the half the draws queued in the scope go to.
struct DrawRoute {
    int saved;
    explicit DrawRoute(int half) : saved(view().route) { view().route = view().full ? half : -1; }
    ~DrawRoute() { view().route = saved; }
    DrawRoute(const DrawRoute&) = delete;
    DrawRoute& operator=(const DrawRoute&) = delete;
};

// Full split: a draw pass run for `other`, the player this frame does not render: that player is the view player,
// the live camera context is that player's, and the draws go to that player's half.
struct OtherViewScope {
    int savedPlayer, savedRoute;
    bool swapped = false;
    alignas(16) std::uint8_t keep[kCameraContextSize];
    explicit OtherViewScope(int other) {
        ViewState& v = view();
        savedPlayer = v.player;
        savedRoute = v.route;
        v.player = other;
        v.route = other;
        v.otherView = true;
        const std::uint8_t* src = nullptr;
        if (other != 0)
            src = v.viewCtxValid ? v.viewCtx : nullptr;
        else
            src = v.open ? v.simCtx : (v.replay ? v.replaySave : nullptr);
        if (src != nullptr && v.ctx != nullptr) {
            std::memcpy(keep, v.ctx, kCameraContextSize);
            std::memcpy(v.ctx, src, kCameraContextSize);
            swapped = true;
        }
    }
    ~OtherViewScope() {
        ViewState& v = view();
        if (swapped)
            std::memcpy(v.ctx, keep, kCameraContextSize);
        v.player = savedPlayer;
        v.route = savedRoute;
        v.otherView = false;
    }
    OtherViewScope(const OtherViewScope&) = delete;
    OtherViewScope& operator=(const OtherViewScope&) = delete;
};

// A per-view draw pass: with full split, run for the other player first, then for this frame's; else once.
template <typename Fn> inline void forEachView(Fn&& fn) {
    ViewState& v = view();
    if (!v.full) {
        fn();
        return;
    }
    {
        const OtherViewScope other(1 - v.player);
        fn();
    }
    const DrawRoute route(v.player);
    fn();
}

// A HUD body projecting through the live camera context (spriteweaponsight): on a frame that renders
// another player, holds that player's context for the scope, also after st_disp gave P1's back.
struct ViewCameraScope {
    bool held = false;
    ViewCameraScope() {
        const ViewState& v = view();
        if (viewPlayer() == 0 || v.open || v.replay || v.otherView)
            return;
        openReplayWindow();
        held = view().replay;
    }
    ~ViewCameraScope() {
        if (held)
            closeReplayWindow();
    }
    ViewCameraScope(const ViewCameraScope&) = delete;
    ViewCameraScope& operator=(const ViewCameraScope&) = delete;
};

// Runs fn() once in the context of every registered player other than `except`.
template <typename Fn> inline void forEachOtherPlayer(int except, Fn&& fn) {
    for (int p = 0; p < kMaxPlayers; ++p) {
        if (p == except || (p != 0 && playerObject(p) == 0))
            continue;
        const Scope scope(p);
        fn();
    }
}

// The mutable state of one sprite-menu object (type 33, class at +0x90), kept per player: each layer
// record past its two pointers (+8..+0x43), each part entry past its rec / node pointers (+8..+0x1B),
// each part anim node's state / time / value (+8..+0x13).
struct MenuStates {
    std::uint32_t obj = 0;
    int live = 0;
    bool have[kMaxPlayers] = {};
    std::vector<std::uint8_t> saved[kMaxPlayers];
};

inline MenuStates& lifeMenuStates() {
    static MenuStates m;
    return m;
}

inline void copyMenuState(std::uint32_t obj, std::vector<std::uint8_t>& buf, bool save) {
    const auto W = [](std::uint32_t a) {
        return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(a));
    };
    std::size_t at = 0;
    const auto move = [&](std::uint32_t addr, std::size_t n) {
        std::uint8_t* const p = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(addr));
        if (save) {
            buf.resize(at + n);
            std::memcpy(buf.data() + at, p, n);
        } else if (at + n <= buf.size()) {
            std::memcpy(p, buf.data() + at, n);
        }
        at += n;
    };
    const std::uint32_t cls = obj + 0x90u;
    if (save)
        buf.clear();
    const std::int32_t layers = static_cast<std::int32_t>(W(cls + 4));
    for (std::int32_t i = 0; i < layers; ++i) {
        const std::uint32_t layer = W(cls) + static_cast<std::uint32_t>(i) * 68u;
        const std::int32_t parts = static_cast<std::int32_t>((W(layer + 8) >> ::manager::kSpriteLayerPartCountShift) &
                                                             ::manager::kSpriteLayerPartCountMask);
        const std::uint32_t entries = W(layer + 4);
        move(layer + 8, 60);
        for (std::int32_t j = 0; j < parts; ++j) {
            const std::uint32_t entry = entries + static_cast<std::uint32_t>(j) * 28u;
            const std::uint32_t node = W(entry + 4);
            move(entry + 8, 20);
            if (node != 0)
                move(node + 8, 12);
        }
    }
}

// The object's thread starts (once per object): every copy is dropped.
inline void resetMenuStates(MenuStates& m) {
    m.obj = 0;
}

// Makes `player`'s copy of the menu object's state live. A player without a copy takes the live state as
// it stands.
inline void useMenuStateOf(MenuStates& m, std::uint32_t obj, int player) {
    if (m.obj != obj) {
        m.obj = obj;
        m.live = 0;
        for (int p = 0; p < kMaxPlayers; ++p)
            m.have[p] = false;
    }
    if (player == m.live || obj == 0)
        return;
    copyMenuState(obj, m.saved[m.live], true);
    m.have[m.live] = true;
    if (m.have[player])
        copyMenuState(obj, m.saved[player], false);
    m.live = player;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
