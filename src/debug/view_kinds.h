#pragma once
// view_kinds.h -- per-pass GPU split for AOM_FRAME_TIMING_VIEWS (host debug tooling). The replay
// tags each bgfx view it uses with what it draws (GsVramBackend::endReplay); the tags are kept per
// submitted bgfx frame, because a view's timer result arrives frames later and the replay reuses
// view ids for other passes every frame. frame_timing.h joins them to bgfx's per-view GPU times.
#include <cstdint>
#include <cstring>

namespace aom::dbg {

enum ViewKind : uint8_t {
    kVkOther = 0,  // untagged: ImGui, debug lines, views not used by the replay
    kVkDisplay,    // GS draws into the display buffer
    kVkRegion,     // GS draws into an offscreen GS frame buffer at the host scale
    kVkRegionPs2,  // the same, held at the PS2's pixel count (blur_ps2_res)
    kVkDestCopy,   // viewWithCopy: a copy of a target a draw reads back (path-1 destination reads)
    kVkSoftDepth,  // soft_particles: the target's depth blitted for a soft card
    kVkHazeDepth,  // smooth_depth_haze: the same for a haze plane
    kVkFrameCopy,  // iosCopyFrameBuffer: the display copied into a GS frame (feedback blur)
    kVkXfade,      // fog_order_crossfade copies and composite
    kVkMeshCopy,   // auto fit: a wide region's 4:3 centre copied for a VU1 model
    kVkDump,       // AOM_GSVRAM_DUMP
    kVkPostAa,     // FXAA / SMAA passes
    kVkPresent,    // the display scaled into the backbuffer
    kVkBloom,      // AOM_BLOOM
    kVkHostPass,   // GsVramBackend::hostView: smooth_shadows' horizontal kernel
    kVkPtclDepth,  // particle_resolution half: the scene depth reduced for the particle buffer
    kVkPtcl,       // the particle cards drawn into it
    kVkPtclComp,   // its composite onto the display
    kVkPtclMix,    // a crossfading layer's particle buffers mixed
    kVkCount
};

inline const char* viewKindName(int k) {
    static const char* const n[kVkCount] = {"other",      "display",    "region",     "region_ps2", "dest_copy",
                                            "soft_depth", "haze_depth", "frame_copy", "xfade",      "mesh_copy",
                                            "dump",       "post_aa",    "present",    "bloom",      "host_pass",
                                            "ptcl_depth", "ptcl",       "ptcl_comp",  "ptcl_mix"};
    return k >= 0 && k < kVkCount ? n[k] : "?";
}

struct ViewKindFrame {
    uint32_t frameNum = ~0u;
    uint8_t kind[256] = {};
    uint32_t px[256] = {};     // target pixels of a copy view (0 for draw views)
    uint32_t draws[256] = {};  // AOM_DBG_DRAW submits in the view
};

struct ViewKinds {
    static constexpr int kRing = 16;
    ViewKindFrame pending;
    ViewKindFrame ring[kRing];
};

inline ViewKinds& viewKinds() {
    static ViewKinds v;
    return v;
}

inline void viewKindReset() {
    ViewKindFrame& p = viewKinds().pending;
    std::memset(p.kind, 0, sizeof(p.kind));
    std::memset(p.px, 0, sizeof(p.px));
    std::memset(p.draws, 0, sizeof(p.draws));
}

inline void viewKindSet(uint16_t view, uint8_t kind, uint32_t px = 0) {
    if (view < 256) {
        viewKinds().pending.kind[view] = kind;
        viewKinds().pending.px[view] += px;
    }
}

// After bgfx::frame(): the tags of the frame it returned the number of.
inline void viewKindCommit(uint32_t frameNum, const unsigned* draws) {
    ViewKinds& v = viewKinds();
    v.pending.frameNum = frameNum;
    if (draws)
        for (int i = 0; i < 256; ++i)
            v.pending.draws[i] = draws[i];
    v.ring[frameNum % ViewKinds::kRing] = v.pending;
    viewKindReset();
}

inline const ViewKindFrame* viewKindFrame(uint32_t frameNum) {
    const ViewKindFrame& f = viewKinds().ring[frameNum % ViewKinds::kRing];
    return f.frameNum == frameNum ? &f : nullptr;
}

}  // namespace aom::dbg
