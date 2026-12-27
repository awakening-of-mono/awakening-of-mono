#pragma once
// Split-screen co-op (PC upgrade, setting coop): the area settings per half. st_stageboundary (the world-layout
// chip under the camera: stage light, chip fog, fog target with its 120-frame ease), st_fogcolman (fog-col volumes
// around the camera: fog, the area fs-effect record, the underwater flag) and effectSet (glare, DOF, blur targets)
// keep their state in global cells. While split each player has its own copy: P2's is live from the opening of a P2
// frame's display window to the next frameBegin.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../kernel_cells_scalar.h"
#include "../render/gs_hw_fields.h"
#include "../render/ios_dc_struct.h"
#include "coop_view_backend.h"
#include "coop_postfx_backend.h"

namespace kernel {
namespace platform {
namespace coop {

struct AreaCell {
    std::uint32_t addr, size;
};
inline constexpr AreaCell kAreaCells[] = {
    {cell::gamecore::stageBoundaryPlayerCtx, 0x40},
    // setLightParam / initSubsystemNames / InitStageLightColMan
    {cell::manager::specularity, 4},
    {cell::manager::lightSrcHpb0, 0x30},
    {cell::manager::lightSrcCol0, 0x50},
    {cell::manager::lightDir0, 0x80},
    {cell::manager::lightColManWork + 0xF0u, 0x150},
    // the fog blocks foginterp eases, its timer, the underwater flag (getFogUnderWater), the chip default fog
    {cell::manager::fogTargetParams, 0x50},
    {cell::manager::fogInterpTimer, 4},
    {cell::manager::debugUtilityDeltaTime + 0x648u, 4},
    {cell::manager::fogColMan + 0x40u, 0x40},
    // graphSetFogParam's colour, factors and offset, iosSetClearColor's components
    {cell::manager::genv + 0x0Cu, 0x18},
    {cell::kernel::screenClearColor, 12},
    // fsEffectApply's outputs
    {cell::manager::bossEffectBlurLevel, 4},
    {cell::manager::bossEffectColorR, 12},
    {cell::manager::bossEffectBlendRatio, 8},
    {cell::manager::depthOfFieldSw, 16},
    {cell::manager::cameraBlurSw, 20},
    {cell::manager::blurZBase, 24},
    {cell::manager::mBlur, 4},
    {cell::manager::refBlurLevel, 4},
    {cell::manager::isInWater, 32},
    {cell::manager::shadowIntensity, 4},
    {cell::manager::solarFlareSw, 4},
    {cell::manager::solarFlareSamplePix, 28},
    {cell::manager::zFogDivide, 4},
};
inline constexpr std::uint32_t areaBytes() {
    std::uint32_t n = 4;  // the fog-col manager's default latch, +0x90 bit 0x20
    for (const AreaCell& c : kAreaCells)
        n += c.size;
    return n;
}
inline constexpr std::uint32_t kAreaBytes = areaBytes();
inline constexpr std::uint32_t kFogColLatch = 0x20u;

struct AreaState {
    bool p2Valid = false;
    bool swapped = false;
    std::uint8_t p1[kAreaBytes] = {};
    std::uint8_t p2[kAreaBytes] = {};
};
inline AreaState& areaState() {
    static AreaState s;
    return s;
}

inline std::uint32_t& fogColFlags() {
    return *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::fogColMan + 0x90u));
}
inline void areaCellsSave(std::uint8_t* out) {
    for (const AreaCell& c : kAreaCells) {
        std::memcpy(out, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(c.addr)), c.size);
        out += c.size;
    }
    const std::uint32_t latch = fogColFlags() & kFogColLatch;
    std::memcpy(out, &latch, 4);
}
inline void areaCellsLoad(const std::uint8_t* in) {
    for (const AreaCell& c : kAreaCells) {
        std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(c.addr)), in, c.size);
        in += c.size;
    }
    std::uint32_t latch = 0;
    std::memcpy(&latch, in, 4);
    fogColFlags() = (fogColFlags() & ~kFogColLatch) | (latch & kFogColLatch);
}

// The display window opened for a P2 frame: P2's area set goes live; on the first split frame it starts as P1's.
inline void areaEnter() {
    AreaState& s = areaState();
    const ViewState& v = view();
    if (s.swapped || !v.split || v.player == 0 || !v.open)
        return;
    areaCellsSave(s.p1);
    if (s.p2Valid)
        areaCellsLoad(s.p2);
    s.swapped = true;
}

// runtime::frameBegin, after the last frame's replay: P1's set is live again. A frame that was not split drops
// P2's set.
inline void areaLeave() {
    AreaState& s = areaState();
    if (s.swapped) {
        areaCellsSave(s.p2);
        s.p2Valid = true;
        areaCellsLoad(s.p1);
        s.swapped = false;
    }
    if (!view().split)
        s.p2Valid = false;
}

// Full split: the shadow-effect handshake is per player. A frame's shadow-effect surfaces set shadowEffectFlag,
// bossDeathEffectEnd turns it into bossEffectFlags bit 1 and the next frame draws that layer and its blur by it; run
// for both players in one frame, each pass read the other's. Bit 0 (the boss death effect) stays shared. shadowGate is
// one too: shadowReset sets it, shadowDraw blends the cast shadows while it is set and clears it, and the other half's
// post passes run after this frame's own.
struct ViewFlags {
    std::uint32_t boss[kMaxPlayers] = {};
    std::uint32_t shadow[kMaxPlayers] = {};
    std::uint32_t gate[kMaxPlayers] = {};
    int live = 0;
};
inline ViewFlags& viewFlags() {
    static ViewFlags f;
    return f;
}
inline void viewFlagsUse(int player) {
    ViewFlags& f = viewFlags();
    if (player == f.live)
        return;
    std::uint32_t& boss =
        *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::bossEffectFlags));
    std::uint32_t& shadow =
        *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::shadowEffectFlag));
    std::uint32_t& gate = *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::shadowGate));
    f.boss[f.live] = boss & ~1u;
    f.shadow[f.live] = shadow;
    f.gate[f.live] = gate;
    boss = (boss & 1u) | f.boss[player];
    shadow = f.shadow[player];
    gate = f.gate[player];
    f.live = player;
}

// The packets a replay reads from game memory that hold the area's fog colour: FOGCOL in each work buffer's layer
// init packet (graphSetFogParam) and each screen DC's clear colour (iosSetClearColor), which reflectionBegin clears
// its target with too.
struct FogPackets {
    static constexpr std::uint32_t kBuffers = 2, kLayerPacketStride = 0xB0u, kDcStride = 400u;
    std::uint64_t fogCol[kBuffers] = {};
    std::uint64_t clearRgbaq[kBuffers] = {};
    std::uint8_t clearRgb[kBuffers][3] = {};

    static std::uint64_t& fogColReg(std::uint32_t buf) {
        return *reinterpret_cast<std::uint64_t*>(
            static_cast<std::uintptr_t>(cell::manager::graphLayerFogColorReg + buf * kLayerPacketStride));
    }
    // Null while the DC has no clear sprite.
    static IosDC* clearingDc(std::uint32_t buf) {
        const std::uint32_t base = static_cast<std::uint32_t>(screenDCArray());
        if (base == 0)
            return nullptr;
        IosDC* const dc = ps2mem::ps2ptr<IosDC>(base + buf * kDcStride);
        return (dc->flagsLo & 1) != 0 ? dc : nullptr;
    }
    void save() {
        for (std::uint32_t b = 0; b < kBuffers; ++b) {
            fogCol[b] = fogColReg(b);
            if (const IosDC* const dc = clearingDc(b)) {
                clearRgbaq[b] = dc->clearRgbaq;
                clearRgb[b][0] = dc->clearR;
                clearRgb[b][1] = dc->clearG;
                clearRgb[b][2] = dc->clearB;
            }
        }
    }
    void restore() const {
        for (std::uint32_t b = 0; b < kBuffers; ++b) {
            fogColReg(b) = fogCol[b];
            if (IosDC* const dc = clearingDc(b)) {
                dc->clearRgbaq = clearRgbaq[b];
                dc->clearR = clearRgb[b][0];
                dc->clearG = clearRgb[b][1];
                dc->clearB = clearRgb[b][2];
            }
        }
    }
    // Both buffers take the live area set's colours: the queued chains name the buffer of their own tick.
    static void takeLiveSet() {
        const std::uint32_t* const fog =
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(cell::manager::genv + 0x0Cu));
        const std::uint32_t* const clear =
            reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::screenClearColor));
        const std::uint64_t fogRgb = static_cast<std::uint64_t>(fog[0]) | (static_cast<std::uint64_t>(fog[1]) << 8) |
                                     (static_cast<std::uint64_t>(fog[2]) << 16);
        const std::uint64_t clearColor = static_cast<std::uint64_t>(clear[0] & 0xFFu) |
                                         (static_cast<std::uint64_t>(clear[1] & 0xFFu) << gsp1::RGBAQ_G_SHIFT) |
                                         (static_cast<std::uint64_t>(clear[2] & 0xFFu) << gsp1::RGBAQ_B_SHIFT);
        for (std::uint32_t b = 0; b < kBuffers; ++b) {
            fogColReg(b) = fogRgb;
            if (IosDC* const dc = clearingDc(b)) {
                dc->clearRgbaq = (dc->clearRgbaq & ~0xFFFFFFull) | clearColor;
                dc->clearR = static_cast<std::uint8_t>(clear[0]);
                dc->clearG = static_cast<std::uint8_t>(clear[1]);
                dc->clearB = static_cast<std::uint8_t>(clear[2]);
            }
        }
    }
};

// Full split: the other player's area set is live for a draw pass run for that player (OtherViewScope) or for the
// replay of that player's half, which reads the fog colour and factors only then; what the scope leaves in it is kept
// as that player's, and the frame's set comes back.
struct OtherAreaScope {
    int other, flagsWere = 0;
    bool active = false;
    FogPackets packets;
    std::uint8_t keep[kAreaBytes];
    explicit OtherAreaScope(int o) : other(o) {
        AreaState& s = areaState();
        if (!view().full)
            return;
        flagsWere = viewFlags().live;
        viewFlagsUse(other);
        if ((other == 0 && !s.swapped) || (other == 1 && s.swapped))
            return;
        areaCellsSave(keep);
        if (other == 0)
            areaCellsLoad(s.p1);
        else if (s.p2Valid)
            areaCellsLoad(s.p2);
        packets.save();
        FogPackets::takeLiveSet();
        active = true;
    }
    ~OtherAreaScope() {
        if (view().full)
            viewFlagsUse(flagsWere);
        if (!active)
            return;
        AreaState& s = areaState();
        if (other == 0) {
            areaCellsSave(s.p1);
        } else {
            areaCellsSave(s.p2);
            s.p2Valid = true;
        }
        areaCellsLoad(keep);
        packets.restore();
    }
    OtherAreaScope(const OtherAreaScope&) = delete;
    OtherAreaScope& operator=(const OtherAreaScope&) = delete;
};

// st_fogcolman's camera: P2's while P2's area set is live.
inline void* areaCameraObj(void* mainCameraObj) {
    const ViewState& v = view();
    if (!areaState().swapped || v.cameraObj == 0)
        return mainCameraObj;
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(v.cameraObj));
}

// AOM_DIAG_COOPAREA: the area set the frame drew with (live until the next frameBegin) and the view player's eased
// glare. AOM_DIAG_COOPAREA_FROM / _TO bound the frames.
inline void areaDiag(unsigned frame) {
    static const std::int32_t from =
        std::getenv("AOM_DIAG_COOPAREA_FROM") ? std::atol(std::getenv("AOM_DIAG_COOPAREA_FROM")) : 0;
    static const std::int32_t to =
        std::getenv("AOM_DIAG_COOPAREA_TO") ? std::atol(std::getenv("AOM_DIAG_COOPAREA_TO")) : -1;
    if (static_cast<std::int32_t>(frame) < from || (to >= 0 && static_cast<std::int32_t>(frame) > to))
        return;
    auto f = [](std::uint32_t a) { return *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(a)); };
    auto i = [](std::uint32_t a) { return *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(a)); };
    const ViewState& v = view();
    const std::uint32_t cur = cell::manager::fogCurrentParams, tgt = cell::manager::fogTargetParams;
    const std::uint32_t amb = cell::manager::lightAmb, c0 = cell::manager::lightCol0;
    // The eased glare (solarFlareGhostAlpha and the final RGBA): P2's lives in the post-effect state outside
    // graphFrameFinish, after the 4-byte feedback alpha.
    std::int32_t glare[5];
    const PostState& ps = postState();
    if (v.player == 1 && ps.p2Valid)
        std::memcpy(glare, ps.p2 + 4, sizeof glare);
    else
        std::memcpy(glare,
                    reinterpret_cast<const void*>(static_cast<std::uintptr_t>(cell::manager::solarFlareGhostAlpha)),
                    sizeof glare);
    SDL_Log("[coop-area] f=%u view=P%d set=P%d chip=%d fog cur near=%.1f far=%.1f rgb=%d,%d,%d tgt far=%.1f "
            "rgb=%d,%d,%d timer=%d uw=%d light0=%.3f,%.3f,%.3f amb=%.3f,%.3f,%.3f solar sw=%d level=%d glow=%d "
            "rgb=%d,%d,%d dof=%d/%d eased=%d %d,%d,%d,%d rev=%d",
            frame, v.player + 1, areaState().swapped ? 2 : 1, i(cell::gamecore::stageBoundaryPlayerCtx + 0x20u),
            f(cur + 4), f(cur + 8), i(cur + 0x1C), i(cur + 0x20), i(cur + 0x24), f(tgt + 8), i(tgt + 0x1C),
            i(tgt + 0x20), i(tgt + 0x24), i(cell::manager::fogInterpTimer),
            i(cell::manager::debugUtilityDeltaTime + 0x648u), f(c0), f(c0 + 4), f(c0 + 8), f(amb), f(amb + 4),
            f(amb + 8), i(cell::manager::solarFlareSw), i(cell::manager::solarFlareSolarLevel),
            i(cell::manager::solarGlowLevel), i(cell::manager::solarFlareColorR), i(cell::manager::solarFlareColorG),
            i(cell::manager::solarFlareColorB), i(cell::manager::depthOfFieldSw), i(cell::manager::depthOfFieldLevel),
            glare[0], glare[1], glare[2], glare[3], glare[4], i(cell::kernel::sg2NicoReverbMode));
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
