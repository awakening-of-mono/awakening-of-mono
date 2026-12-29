// Co-op split view (PC upgrade, setting coop; no PS2 equivalent): P2's cameraman, made and
// employed the way initCameraSystemAndManager makes the main one, and the frame's view player.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/camera/game_camera_struct.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>
#include <SDL.h>
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/coop_area_backend.h"
#include "../../gamecore/player/coop_player_backend.h"

namespace gamecore {

namespace coop_view_detail {

inline constexpr std::uintptr_t kCameramanManager =
    cell::gamecore::cameramanManagerAddr;  // +0 main index, +8 the 5 slots

inline std::int32_t slotOf(std::uint32_t cameraman) {
    const std::int32_t* const mgr = reinterpret_cast<const std::int32_t*>(kCameramanManager);
    for (std::int32_t i = 0; cameraman != 0 && i < 5; ++i)
        if (static_cast<std::uint32_t>(mgr[2 + i]) == cameraman)
            return i;
    return -1;
}

// The player P2's cameraman films: P2, or online the first other player there is; 0 with none.
inline int secondPlayer() {
    namespace C = ::kernel::platform::coop;
    for (int p = 1; p < C::kMaxPlayers; ++p)
        if (C::playerObject(p) != 0)
            return p;
    return 0;
}

// That player's record names its own cameraman.
inline bool secondCameraman() {
    const int p = secondPlayer();
    const CoopRecord& r = coopRecords()[p];
    return ::kernel::platform::coopOn() && p != 0 && r.ownCameraman &&
           r.cameraman == ::kernel::platform::coop::view().slot && r.cameraman >= 0;
}

}  // namespace coop_view_detail

// doit_cameraman_manager, before it walks the slots: makes P2's cameraman on the first frame P2 is
// registered and points it at P2 on every registration.
inline void aom_coopViewEnsureCameraman() {
    namespace C = ::kernel::platform::coop;
    namespace D = coop_view_detail;
    if (!::kernel::platform::coopOn())
        return;
    C::ViewState& v = C::view();
    const int second = D::secondPlayer();
    const std::uint32_t p2 = second != 0 ? C::playerObject(second) : 0u;
    if (p2 == 0 || C::state().active != 0) {
        v.target = 0;
        return;
    }
    if (v.cameraman != 0 && D::slotOf(v.cameraman) < 0) {
        SDL_Log("[coop-view] P2 cameraman 0x%08x no longer employed", v.cameraman);
        v.cameraman = v.cameraObj = 0;
        v.slot = -1;
        v.viewCtxValid = false;
    }
    if (v.cameraman == 0) {
        if (*reinterpret_cast<const std::int32_t*>(D::kCameramanManager) < 0)
            return;
        void* w = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::getDrawScreenWidth()));
        void* h = reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::getDrawScreenHeight()));
        void* cm = create_cameraman(
            45.0f, ::kernel::rootPtn,
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraMoveColiGroup)),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), w, h);
        if (cm == nullptr) {
            SDL_Log("[coop-view] P2 cameraman: create_cameraman failed");
            return;
        }
        const std::uint32_t camObj = *static_cast<const std::uint32_t*>(cm);
        const std::int32_t clip = *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(camObj) + 0x250);
        const std::int32_t scissor0 = ::cullingScreenSize();
        ::manager::set_scissor_screen_size(clip, 0, scissor0, scissor0);
        const std::int32_t scissor1 = ::scissoringScreenSize();
        ::manager::set_scissor_screen_size(clip, 1, scissor1, scissor1);
        ::manager::update_clip_screen(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(clip))));
        const std::int32_t slot = employ_cameraman(cm);
        if (slot < 0) {
            SDL_Log("[coop-view] P2 cameraman: no free cameraman slot");
            return;
        }
        v.cameraman = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cm));
        v.cameraObj = camObj;
        v.slot = slot;
        v.viewCtxValid = false;
        SDL_Log("[coop-view] P2 cameraman 0x%08x camera obj 0x%08x in slot %d", v.cameraman, camObj, slot);
    }
    // Every further player shares it, so that no context but player 1's reaches player 1's camera.
    for (int p = second + 1; p < C::kMaxPlayers; ++p)
        if (C::playerObject(p) != 0)
            coopSetCameraman(p, v.slot);
    const CoopRecord& r = coopRecords()[second];
    if (v.target != p2 || !r.ownCameraman || r.cameraman != v.slot) {
        coopSetCameraman(second, v.slot);
        char* const cm = reinterpret_cast<char*>(static_cast<std::uintptr_t>(v.cameraman));
        ::change_camera_target(cm, static_cast<std::int32_t>(p2));
        ::reset_game_camera(cm + 0x20);  // get_game_camera(cm) 0x401C5388
        v.target = p2;
        SDL_Log("[coop-view] P2 cameraman slot %d targets 0x%08x", v.slot, p2);
    }
}

// One cameraman's LWS movie was ended on `slot`: the other player's, playing the same slot, forgets the next cut as
// well, or it would boot that cut from data the end is about to free.
// Name invented: not in the binary
inline void aom_coopEndLwsChain(std::uint32_t slot) {
    if (!coop_view_detail::secondCameraman())
        return;
    const std::uint32_t* const mgr = reinterpret_cast<const std::uint32_t*>(coop_view_detail::kCameramanManager);
    for (int i = 0; i < 5; ++i) {
        if (mgr[2 + i] == 0)
            continue;
        void* const cm = reinterpret_cast<void*>(static_cast<std::uintptr_t>(mgr[2 + i]));
        LwsAnimeModeBase& movie = static_cast<GameCamera*>(::get_game_camera(cm))->lwsMovie;
        if (movie.lwsAnimation.addr == slot)
            movie.bootByScript = 0;
    }
}

// The player whose context a cameraman's update runs in: secondPlayer for P2's, else 0; -1 for P2's while P2 is not
// registered (despawned), whose target and per-player record are gone until the respawn retargets it.
inline int aom_coopCameramanPlayer(std::int32_t slot) {
    namespace C = ::kernel::platform::coop;
    if (C::view().cameraman == 0 || slot != C::view().slot)
        return 0;
    const int second = coop_view_detail::secondPlayer();
    if (second == 0)
        return -1;
    return coop_view_detail::secondCameraman() ? second : 0;
}

// doit_cameraman_manager's context update, after P1's: on a P2 frame the context takes P2's camera, and P2's area
// set goes live (coop_area_backend.h).
inline void aom_coopViewOpenWindow(std::uint8_t* ctx) {
    namespace C = ::kernel::platform::coop;
    C::ViewState& v = C::view();
    if (ctx == nullptr || !coop_view_detail::secondCameraman())
        return;
    if (v.player == 0) {
        // Full split: P2's context for P2's half, P1's back for the rest of the tick.
        if (!v.full)
            return;
        C::openWindow(ctx);
        {
            const C::Scope scope(1);
            ::manager::update_camera_context(ctx, static_cast<std::uint8_t*>(get_main_cameraman_camera_obj()));
        }
        C::keepViewCtx();
        return;
    }
    C::openWindow(ctx);
    C::areaEnter();
    const C::Scope scope(v.player);
    ::manager::update_camera_context(ctx, static_cast<std::uint8_t*>(get_main_cameraman_camera_obj()));
}

// Full split: the other half's draw passes, each run in
// the same task just beside this frame's own, into the other half's queue.

// updateFrameTimersAndCounters, after texTransResolve resolved one half's texture requests: the other half's, from
// an empty VRAM, so each half's display list uploads every texture it reads (the halves replay one after the other).
inline void aom_coopResolveOtherHalf() {
    namespace C = ::kernel::platform::coop;
    if (!C::view().full)
        return;
    auto& mesh = ::manager::getGsMeshBackend();
    mesh.useSlot(1 - mesh.activeSlot);
    ::manager::vramReset();
    ::manager::texReleasePendingTransfers();
    ::manager::texTransResolve();
    const std::int32_t n = ::texSlotCountCell();
    for (std::int32_t i = 0; i < n; ++i) {
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(::texSlotArrayACell()))[i] = 0;
        ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(::texSlotArrayBCell()))[i] = 0;
    }
    mesh.clearParkedTexLists();
}

// After graphFrameInit: graphFrameInit's per-layer DL setup again, in the other half: glReset's GS register reset
// packet in layers 0..31, then each layer's init packet.
inline void aom_coopOtherViewLayers() {
    namespace C = ::kernel::platform::coop;
    if (!C::view().full)
        return;
    const C::OtherViewScope other(1 - C::view().player);
    for (std::int32_t i = 0; i < 32; ++i) {
        ::kernel::iosDlPushLayer(i);
        ::kernel::iosDlChainTailCurrent(static_cast<std::int32_t>(cell::manager::glResetRegPacket));
        ::kernel::iosDlPopLayer();
    }
    for (std::int32_t i = 0; i < ::kernel::iosDlGetLayerNum(); ++i) {
        ::kernel::iosDlPushLayer(i);
        (void)::kernel::iosDlChainTailCurrent(::kernel::iosDlGetWorkBufId() * 0xb0 +
                                              static_cast<std::int32_t>(cell::manager::graphLayerInitPackets));
        ::kernel::iosDlPopLayer();
    }
}

inline std::vector<std::pair<::manager::DispModelClass*, std::uint32_t>>& otherViewPackets() {
    static std::vector<std::pair<::manager::DispModelClass*, std::uint32_t>> v;
    return v;
}

inline void aom_photoParticleCamera();  // photo_view.h

// Full split: what the particle simulation and its frame init made of the frame's camera, made again from the live
// camera context for the other half's draw pass, and put back after it: the matrices that turn the cards to the
// camera, the packet matrices (ptclmanFrameInit), and each emitter's distance, depth, distance fade and LOD step.
struct OtherParticleCamera {
    struct EmitterKeep {
        ::manager::ParticleEmitter* emitter;
        float cameraDistance, cameraDepth, distanceFade, alphaScale;
        std::int32_t effectIndex;
    };
    ::manager::GlobalXformBlock xform;
    std::uint32_t frameToggle, frameBuffer;

    static std::uint32_t& cell(std::uint32_t addr) { return *::kernel::ps2mem::ps2ptr<std::uint32_t>(addr); }
    static std::vector<EmitterKeep>& emitters() {
        static std::vector<EmitterKeep> v;
        return v;
    }
    OtherParticleCamera() {
        std::memcpy(&xform, ::globalXformMatrix(), sizeof(xform));
        frameToggle = cell(::cell::manager::ptclmanFrameToggleCell);
        frameBuffer = cell(::cell::manager::ptclmanFrameBufferCell);
        aom_photoParticleCamera();
        ::manager::ptclmanFrameInit();

        emitters().clear();
        const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
        std::int32_t last = 0;
        for (std::int32_t o = ::kernel::isysGroupForFirst(::cell::manager::particleGeodispGroup); o != 0;
             o = ::kernel::isysGroupForNext(o)) {
            last = o;
            ::kernel::ps2mem::Ptr32<::manager::ParticleEmitterList> e{
                cell(static_cast<std::uint32_t>(::manager::get_top_emitter_list_from_particle_geodisp(o)))};
            for (; e; e = e->next) {
                ::manager::ParticleEmitter& em = e->emitter;
                emitters().push_back(
                    {&em, em.cameraDistance, em.cameraDepth, em.distanceFade, em.alphaScale, em.effectIndex});
                const float d[3] = {em.position[0] - ctx->position[0], em.position[1] - ctx->position[1],
                                    em.position[2] - ctx->position[2]};
                em.cameraDistance = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                em.cameraDepth =
                    std::fabs(d[0] * ctx->direction[0] + d[1] * ctx->direction[1] + d[2] * ctx->direction[2]);
                const std::int32_t emitter = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&em));
                const std::int32_t lod = static_cast<std::int32_t>(e->effectSheet->mainLod.addr);
                ::manager::emitterLodFade(emitter, lod);
                ::manager::emitterLodSelect(emitter, lod);
            }
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
    }
    ~OtherParticleCamera() {
        for (const EmitterKeep& k : emitters()) {
            k.emitter->cameraDistance = k.cameraDistance;
            k.emitter->cameraDepth = k.cameraDepth;
            k.emitter->distanceFade = k.distanceFade;
            k.emitter->alphaScale = k.alphaScale;
            k.emitter->effectIndex = k.effectIndex;
        }
        cell(::cell::manager::ptclmanFrameToggleCell) = frameToggle;
        cell(::cell::manager::ptclmanFrameBufferCell) = frameBuffer;
        std::memcpy(::globalXformMatrix(), &xform, sizeof(xform));
    }
    OtherParticleCamera(const OtherParticleCamera&) = delete;
    OtherParticleCamera& operator=(const OtherParticleCamera&) = delete;
};

// st_disp, before this frame's DispDispObjGroupModel: the other player's scene, from that player's camera, in that
// player's area set. Nothing the pass advances once a frame advances here (the frame delta reads 0, the reflection
// phase and the particle display matrix come back), and effectSet keeps that player's last effect state. Each
// model's light packet pointer comes back too: a model drawn with a shared source's packet keeps pointing at it,
// and the frame's calcLightSortListObjs would scale that packet's ambient row a second time.
inline void aom_coopOtherViewDisp() {
    namespace C = ::kernel::platform::coop;
    if (!C::view().full)
        return;
    // reflectionBegin bakes the root DC's clear colour into the frame's packet, and that DC still holds the colour the
    // last frame, the other player's, gave it.
    C::FogPackets::takeLiveSet();
    const int other = 1 - C::view().player;
    const C::OtherViewScope view(other);
    const C::OtherAreaScope area(other);
    const OtherParticleCamera particles;
    float* const delta = &::graphFrameDelta();
    float* const phase = &::reflectionPhase();
    std::uint8_t* const pdm = ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::manager::particleDispMatrix);
    const float keepDelta = *delta, keepPhase = *phase;
    alignas(16) std::uint8_t keepPdm[0x40];
    std::memcpy(keepPdm, pdm, sizeof(keepPdm));
    *delta = 0.0f;
    ::manager::disp_particle_manager();
    std::vector<std::pair<::manager::DispModelClass*, std::uint32_t>>& packets = otherViewPackets();
    packets.clear();
    {
        const std::int32_t group =
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutDispObjGroup()));
        std::int32_t last = 0;
        for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
            last = o;
            ::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
            if (lc != nullptr && lc->dispBlock.addr != 0)
                packets.emplace_back(lc->dispBlock.get(), lc->dispBlock->currentPacket.addr);
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
    }
    {
        const C::Scope scope(other);
        ::manager::DispDispObjGroupModel(
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(get_main_cameraman_camera_obj())));
    }
    for (const auto& p : packets)
        p.first->currentPacket.addr = p.second;
    std::memcpy(pdm, keepPdm, sizeof(keepPdm));
    *phase = keepPhase;
    *delta = keepDelta;
}

// The fade task, after this frame's graphFrameFinish: the fade, the demo bars at their values of this frame, and
// the post passes, for the other half.
inline void aom_coopOtherViewFade(std::int32_t fadeLayer, float fade, float bars) {
    namespace C = ::kernel::platform::coop;
    if (!C::view().full)
        return;
    const int other = 1 - C::view().player;
    const C::OtherViewScope view(other);
    const C::OtherAreaScope area(other);
    ::manager::setFadeLayer(fadeLayer);
    ::manager::fadeScreen(fade);
    ::manager::drawDemoBar(bars, 27, 64);
    ::manager::graphFrameFinish();
}

// The 880-byte sprite records smallManagerLayoutUpdate takes from the heap, for the other half's draw-only pass:
// a host block made when the split first comes on in either mode, so the heap sees alternate mode's allocations.
inline std::uintptr_t& coopDrawScratchBlock() {
    static std::uintptr_t b = 0;
    return b;
}
inline std::uintptr_t aom_coopDrawScratch() {
    return coopDrawScratchBlock();
}

// runtime::frameBegin: gives back a window left open, then picks this frame's view player. A frame
// may be split when nothing holds the game (pause flag clear) and it is gameplay or a demo handing
// back to it: __gameMode bit 0 clear with no demo bars (screen fades included, so both halves fade
// together), or the demo bars retracting. Split comes on at once on a near-black frame, else after
// kSplitSettleFrames such frames, and goes off at once. Pausing to the map (P1's pause-rise camera, game camera
// +0x3750, state 1) holds the last split picture: while the map fades in (shown from half the begin
// interpolation time, its layer fade at pauseMapRun's frame +0x14) and fades out again (the end request, state
// 2) the whole screen draws the map over the picture, and P1's camera stays where it was (doit_camera_pause_rise).
// Once the map has faded out the split comes back, without settling, behind the picture, so both halves and their
// glare feedback are rebuilt by the first frame the game runs, which shows them. The controller alert draws over
// the picture the same way. A split the pause or the alert took off otherwise comes back on the first frame the
// game runs again.
inline void aom_coopViewFrameBegin() {
    namespace C = ::kernel::platform::coop;
    C::ViewState& v = C::view();
    C::closeReplayWindow();
    C::closeWindow();
    v.closedThisFrame = false;
    v.full = false;
    v.route = -1;
    if (!::kernel::platform::coopOn()) {
        v.picture = v.pictureShow = false;
        return;
    }
    ++v.frame;
    if (C::localPlayers() < 2) {
        if (v.split)
            SDL_Log("[coop-view] split off at frame %u: one local player", v.frame);
        v.split = v.picture = v.pictureShow = v.resume = false;
        v.player = v.settled = 0;
        return;
    }
    bool driven = false, black = false, held = false, riseUp = false, holding = false, faded = false;
    float mapFade = 0.0f;
    std::int32_t pausedDiag = 0, riseDiag = -1;
    float riseTimeDiag = 0.0f, mapFadeDiag = -1.0f;
    if (coop_view_detail::secondCameraman()) {
        const std::int32_t paused = gcGlobal()->pauseGame;
        const std::int32_t gameMode = ::__gameMode();
        const float fade = screenFadeValue();   // getFadeValue
        const float bars = demoBarFadeValue();  // 1 - getDemoBarFade
        const bool barsRetracting = bars > 0.0f && bars < v.bars;
        const bool play = ((gameMode & 1) == 0 && bars == 0.0f) || barsRetracting;
        driven = paused == 0 && play;
        held = paused != 0 && play;
        if (held) {
            const std::int32_t* const rise = reinterpret_cast<const std::int32_t*>(
                static_cast<const ::gamecore::GameCamera*>(::get_game_camera(get_main_cameraman()))->pauseRise);
            v.riseBack = v.riseBack || rise[0] == 2;
            const float riseTime = *reinterpret_cast<const float*>(&rise[1]);
            mapFade = v.pauseMap ? *reinterpret_cast<const float*>(v.pauseMap + 0x14) : 1.0f;
            riseUp =
                rise[0] == 1 && (riseTime < get_begin_interp_finish_time_camera_pause_rise() * 0.5f || mapFade < 1.0f);
            mapFadeDiag = mapFade;
            riseDiag = rise[0];
            riseTimeDiag = riseTime;
        }
        pausedDiag = paused;
        black = fade >= 0.9f;
        faded = fade > 0.0f;
        v.bars = bars;
    }
    const bool alert = v.hold > 0 && v.holdPicture;
    v.holdPicture = false;
    if (v.hold > 0) {
        --v.hold;
        held = held || driven;
        driven = riseUp = false;
        holding = true;
    }
    if (!held)
        v.riseBack = false;
    if (!driven && !held)
        v.resume = false;
    else if (v.split && !driven)
        v.resume = true;
    const bool mapGone = v.riseBack && mapFade <= 0.0f;
    // A screen fade (leaving to the title) is not in the picture: the game's frames show again.
    if (driven || (!held && !alert) || (mapGone && faded))
        v.picture = false;
    else if (v.split && (alert || (riseUp && !v.riseBack)))
        v.picture = true;
    const bool back = v.resume && (driven || (mapGone && !holding && !faded));
    v.settled = driven ? v.settled + 1 : 0;
    const bool split = back || (driven && (v.split || black || v.settled >= C::kSplitSettleFrames));
    if (driven)
        v.resume = false;
    if (split && coopDrawScratchBlock() == 0)
        coopDrawScratchBlock() = ::kernel::ps2mem::createPartition(880, 16);
    if (split != v.split)
        SDL_Log("[coop-view] split %s at frame %u", split ? "on" : "off", v.frame);
    v.split = split;
    v.pictureShow = v.picture && !split && (alert || riseUp || v.riseBack);
    v.pictureFade = v.pictureShow && !alert ? mapFade : 0.0f;
    v.player = split ? static_cast<int>(v.frame & 1u) : 0;
    v.full = split && !v.picture && ::kernel::platform::coopSplitFull();
    if (v.full)
        C::viewFlagsUse(v.player);
    // AOM_DIAG_COOPVIEW: the split decision of every frame the game is held.
    static const bool diag = std::getenv("AOM_DIAG_COOPVIEW") != nullptr;
    if (diag && (pausedDiag != 0 || holding || back))
        SDL_Log("[coop-view-frame] f=%u paused=%d rise=%d t=%.3f map=%.3f riseUp=%d back=%d split=%d player=%d "
                "picture=%d show=%d",
                v.frame, pausedDiag, riseDiag, riseTimeDiag, mapFadeDiag, riseUp ? 1 : 0, back ? 1 : 0, split ? 1 : 0,
                v.player, v.picture ? 1 : 0, v.pictureShow ? 1 : 0);
}

}  // namespace gamecore
