// Photo mode's opening and camera controls (PC feature, setting photo_mode; no PS2 equivalent): Select in play
// freezes the game (kernel/platform/game_freeze_backend.h) and starts the photo camera at the game camera's eye and
// direction (photo_view.h); Select again releases both and the game resumes on its next frame. In local co-op
// (photo_mode_coop) either player's Select opens it from that player's camera, full screen, and only that player
// drives and closes it.
#pragma once
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <cmath>
#include <cstdint>
#include "../../gamecore/gameflow/gameflow_state.h"
#include "../../kernel/platform/game_freeze_backend.h"
#include "../../kernel/platform/photo_camera_backend.h"
#include "../../gamecore/ui/photo_panel_backend.h"
#include "../../kernel/render/photo_save_backend.h"
#include "../../manager/audio/photo_shutter_backend.h"

namespace gamecore {
namespace photo_mode {

struct State {
    bool open = false;
    int port = 0;           // the player who opened it
    bool cutscene = false;  // opened in an in-engine cutscene: the camera starts at the cutscene's, P1's view
    bool selectWas[2] = {};
    // The split view as the frozen frame left it, put back after each photo frame.
    struct View {
        bool split, full, picture, pictureShow, closedThisFrame;
        float pictureFade;
        int player;
    } view = {};
};
inline State& state() {
    static State s;
    return s;
}

// HOST CHOICE: at full stick, per 1/60 s: 0.5 units moved (30 a second; the radius is 154.5) at Camera Speed Fast,
// 2 radians a second turned at every speed.
inline constexpr float kMove = 0.5f, kTurn = 2.0f / 60.0f;
inline constexpr float kPitchLimit = 1.553f;  // about 89 degrees

}  // namespace photo_mode

// An in-engine cutscene: __gameMode holds bit 0 alone (every demo
// flow and the LWS camera's demo cuts set it; the title's movie adds bits 1 and 4) and the main game camera plays an
// LWS movie. The shrine's save menu holds bit 0 with the camera in play, so it stays refused.
inline bool aom_photoModeCutscene() {
    if (::__gameMode() != 1)
        return false;
    void* const cameraman = get_main_cameraman();
    return cameraman != nullptr && ::is_playing_lws_movie_now_game_camera(cameraman) != 0;
}

// Returns the first check that fails, or nullptr.
inline const char* aom_photoModeBlocked(int port) {
    if (!::kernel::platform::photoMode())
        return "photo_mode 0";
    if (::kernel::platform::isFrozen())
        return "already frozen";
    // The opening's ride (st_opflow's OP1) plays at boot under the title's flag, before the title menu: it is a cutscene
    // like the others until st_opflow raises opflowOpDeleteReq at its end. The title menu and its movie stay refused.
    if (::titleMenuOpen() != 0 && (::opflowOpDeleteReq() != 0 || !aom_photoModeCutscene()))
        return "title";
    // A cutscene opens under any game flow state (the ending's 4, a shrine return's 5, a retry's 6, an active demo's 7),
    // with the game paused under it (the shrine return's), through its fades and its demo bars sliding in or out, and
    // with no player: its camera is the LWS movie's. The ending also runs its play under state 4, Malus's death to the
    // title.
    const bool cutscene = aom_photoModeCutscene();
    if (::gameflowState() != 0 && ::gameflowState() != kGameflowEnding && !cutscene)
        return "game flow";
    if (gcGlobal()->pauseGame != 0 && !cutscene)
        return "paused (pause menu, load or hold)";
    if (::__gameMode() != 0 && !cutscene)
        return "demo, menu or movie";
    const ::gamecore::FadeParam* const bars = demoBarFadeParam();
    if (!cutscene && (::screenFadeValue() != 0.0f || bars->currentValue != bars->targetValue))
        return "fade";
    if ((GAMEUTIL_get_player_obj() == 0 && !cutscene) || ::stageReloadRequest() != -1 || gcGlobal()->curStage < 0)
        return "no player in the stage";
    if (::gstatTimeAttackMode() != 0)
        return "time attack";
    if (aom_bossRushRunning())
        return "boss rush";
    // Online play, once it exists, is refused here, beside co-op.
    if (::kernel::platform::coopOn()) {
        if (!::kernel::platform::photoModeCoop())
            return "co-op (photo_mode_coop 0)";
        if (port == 1 &&
            (::kernel::platform::coop::playerObject(1) == 0 || ::kernel::platform::coop::view().cameraObj == 0))
            return "no player 2";
    } else if (port != 0) {
        return "port 2 without co-op";
    }
    return nullptr;
}

inline bool aom_photoModeOpen() {
    return photo_mode::state().open;
}

// runtime::presentPhotoFrame, after the draw pass: the panel and its legend, on a view of their own over the
// presented frame (kPanelView): over all of the scene, under the debug lines, the menu pointer and ImGui's windows.
// Their sprites go straight to that view; a game sprite's own GS packet is marked host drawn, and with the reglist
// cursor (packetPtr) cleared a host quad marks no packet of the pass's. The window blends by the frame's alpha
// ((Cs - Cd) * Ad + Cd), which the scene leaves uneven (the near character's differs from the land's), so the view
// first sets it to kPanelAlpha everywhere.
// The view GsVramBackend leaves to gsFlushRects, for which nothing queues a rect: it is ordered after kPresent and
// before the debug lines (254), the menu pointer and ImGui (255). Not ImGui's: a view has one transform a frame, and
// the pixel projection of any ImGui window (the performance overlay) would put the panel and the album off the screen.
inline constexpr bgfx::ViewId kPanelView = 2;
// HOST CHOICE: the panel mockup's window opacity, 0.62.
inline constexpr std::uint8_t kPanelAlpha = 158;
inline void aom_photoPanelAlpha(bgfx::ProgramHandle program) {
    if (!bgfx::isValid(program) || bgfx::getAvailTransientVertexBuffer(6, ::render::Vertex::layout) < 6)
        return;
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
    ::render::Vertex* const v = reinterpret_cast<::render::Vertex*>(tvb.data);
    const float xy[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 6; ++i)
        v[i] = {xy[i][0], xy[i][1], 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, static_cast<std::uint32_t>(kPanelAlpha) << 24};
    float identity[16];
    bx::mtxIdentity(identity);
    bgfx::setTransform(identity);
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_A);
    bgfx::submit(kPanelView, program);
}
// Save Photo's flash: white over the whole picture at `alpha`, after the panel.
inline void aom_photoFlash(bgfx::ProgramHandle program, float alpha) {
    if (alpha <= 0.0f || !bgfx::isValid(program) ||
        bgfx::getAvailTransientVertexBuffer(6, ::render::Vertex::layout) < 6)
        return;
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, ::render::Vertex::layout);
    ::render::Vertex* const v = reinterpret_cast<::render::Vertex*>(tvb.data);
    const float xy[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    const std::uint32_t a = static_cast<std::uint32_t>(std::lround(std::fmin(1.0f, alpha) * 255.0f));
    for (int i = 0; i < 6; ++i)
        v[i] = {xy[i][0], xy[i][1], 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, (a << 24) | 0x00FFFFFFu};
    float identity[16];
    bx::mtxIdentity(identity);
    bgfx::setTransform(identity);
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_BLEND_ALPHA);
    bgfx::submit(kPanelView, program);
}
inline void aom_photoPanelDraw() {
    if (!photo_mode::state().open)
        return;
    // The display is read before this view draws over the window: the photo has no panel, legend, flash or line.
    if (::kernel::photo_save::capture(kPanelView)) {
        ::manager::photo_shutter::play();
        aom_photoTrophyCheck();
        stats::count(&stats::Store::photos);
    }
    const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
    float identity[16];
    bx::mtxIdentity(identity);
    bgfx::setViewFrameBuffer(kPanelView, BGFX_INVALID_HANDLE);
    std::uint16_t x = 0, y = 0, w = 0, h = 0;
    gv.overlayRect(x, y, w, h);
    bgfx::setViewRect(kPanelView, x, y, w, h);
    bgfx::setViewClear(kPanelView, BGFX_CLEAR_NONE);
    bgfx::setViewMode(kPanelView, bgfx::ViewMode::Sequential);
    bgfx::setViewTransform(kPanelView, identity, identity);
    ::manager::SpriteBackend& sb = ::manager::getSpriteBackend();
    aom_photoPanelAlpha(sb.colorProgram);
    ::kernel::GsReglist* const rec = ::kernel::ps2mem::ps2ptr<::kernel::GsReglist>(::gsRegListState());
    const std::uint32_t kept = rec->packetPtr;
    const bgfx::ViewId view = sb.viewId;
    rec->packetPtr = 0;
    sb.viewId = kPanelView;
    sb.markHostPacket = true;
    ++sb.sideReach;  // the panel sits at the window's bottom right, past the 4:3 frame's scissor on a wide window
    photoPanel::draw();
    photoPanel::drawSavedLine(::kernel::photo_save::savedAlpha());
    --sb.sideReach;
    sb.markHostPacket = false;
    sb.viewId = view;
    rec->packetPtr = kept;
    aom_photoFlash(sb.colorProgram, ::kernel::photo_save::flashAlpha());
}

inline void aom_photoModeLogView(const char* when) {
    if (!::kernel::platform::coopOn())
        return;
    const ::kernel::platform::coop::ViewState& v = ::kernel::platform::coop::view();
    SDL_Log("[photo-mode] %s: co-op view split %d full %d player %d frame %u", when, v.split ? 1 : 0, v.full ? 1 : 0,
            v.player, v.frame);
}

// Player 2 starts from P2's camera object and centres the radius on P2. In a cutscene either player starts from the
// cutscene's camera with the radius centred on its eye, as Wander may be far from the scene or out of it.
inline void aom_photoModeStart(int port) {
    ::kernel::platform::freeze();
    photo_mode::State& s = photo_mode::state();
    s.cutscene = aom_photoModeCutscene();
    const bool p2 = port == 1 && !s.cutscene;
    const std::uint8_t* const cam =
        p2 ? ::kernel::ps2mem::ps2ptr<const std::uint8_t>(::kernel::platform::coop::view().cameraObj)
           : static_cast<const std::uint8_t*>(get_main_cameraman_camera_obj());
    if (s.cutscene)
        aom_photoCameraStartFrom(cam, 0, true);
    else if (p2)
        aom_photoCameraStartFrom(cam, ::kernel::platform::coop::playerObject(1));
    else
        aom_photoCameraStart();
    ::kernel::platform::photoCamera().on = true;
    // The frozen camera's view angle (ClipScreen::viewAngle, degrees), for a preset's old Field of View.
    const ::manager::ClipScreen* const cs = cam != nullptr
                                                ? ::kernel::ps2mem::ps2ptr<const ::manager::ClipScreen>(
                                                      reinterpret_cast<const ::manager::CameraObj*>(cam)->clipScreen)
                                                : nullptr;
    photoPanel::open(cs != nullptr ? cs->viewAngle : 0.0f);
    ::kernel::platform::photoCamera().zoom = 1.0f;
    s.open = true;
    s.port = port;
    const auto& pc = ::kernel::platform::photoCamera();
    SDL_Log("[photo-mode] open by player %d%s: eye (%.3f, %.3f, %.3f) yaw %.2f pitch %.2f roll %.2f deg, radius centre "
            "(%.3f, %.3f, %.3f)",
            port + 1, s.cutscene ? " in a cutscene" : "", static_cast<double>(pc.eye[0]),
            static_cast<double>(pc.eye[1]), static_cast<double>(pc.eye[2]), static_cast<double>(pc.yaw),
            static_cast<double>(pc.pitch), static_cast<double>(pc.roll) * 57.29578, static_cast<double>(pc.centre[0]),
            static_cast<double>(pc.centre[1]), static_cast<double>(pc.centre[2]));
    aom_photoModeLogView("open");
}

// runtime::presentPhotoFrame, after the hold is taken and before frameBegin: one full-screen view, with the opener's
// area set (light, fog, glare cells, coop_area_backend.h) live. The cells are game memory, which the hold puts back
// after the frame; the view state is host state, put back by aom_photoModeViewEnd.
inline void aom_photoModeViewBegin() {
    namespace C = ::kernel::platform::coop;
    if (!::kernel::platform::coopOn())
        return;
    C::ViewState& v = C::view();
    photo_mode::State& s = photo_mode::state();
    s.view = {v.split, v.full, v.picture, v.pictureShow, v.closedThisFrame, v.pictureFade, v.player};
    v.split = v.full = v.picture = v.pictureShow = false;
    v.closedThisFrame = false;  // or dlSwap's replay window puts P2's saved context over the photo camera
    v.pictureFade = 0.0f;
    v.player = 0;
    if (::kernel::platform::photoCamera().passes == 0)
        SDL_Log("[photo-mode] photo frames draw one full-screen view (the split was %d, view player %d)",
                s.view.split ? 1 : 0, s.view.player);
    C::AreaState& a = C::areaState();
    const bool p2 = s.port == 1 && !s.cutscene;
    if (p2 && !a.swapped && a.p2Valid)
        C::areaCellsLoad(a.p2);
    else if (!p2 && a.swapped)
        C::areaCellsLoad(a.p1);
}
inline void aom_photoModeViewEnd() {
    if (!::kernel::platform::coopOn())
        return;
    ::kernel::platform::coop::ViewState& v = ::kernel::platform::coop::view();
    const photo_mode::State::View& k = photo_mode::state().view;
    v.split = k.split;
    v.full = k.full;
    v.picture = k.picture;
    v.pictureShow = k.pictureShow;
    v.closedThisFrame = k.closedThisFrame;
    v.pictureFade = k.pictureFade;
    v.player = k.player;
}

inline void aom_photoModeStop() {
    ::kernel::platform::photoCamera().on = false;
    ::kernel::platform::photoCamera().zoom = 1.0f;
    ::kernel::platform::photoCamera().roll = 0.0f;
    ::kernel::platform::unfreeze();
    photo_mode::state().open = false;
    ::kernel::photo_save::close();
    const auto& pc = ::kernel::platform::photoCamera();
    SDL_Log("[photo-mode] close: eye (%.3f, %.3f, %.3f)", static_cast<double>(pc.eye[0]),
            static_cast<double>(pc.eye[1]), static_cast<double>(pc.eye[2]));
    aom_photoModeLogView("close");
}

// Once a display frame before the freeze is applied: `heldPorts[p]` is port p's buttons (PadButton bits, set =
// down) and `sticks[p]` its thresholded sticks LX, LY, RX, RY (-1..1, Y down); `frameScale` is this frame in 1/60 s.
// While open only the opener's port is read.
inline void aom_photoModeFrame(const std::uint16_t* heldPorts, const float (*sticks)[4], float frameScale) {
    ::manager::photo_shutter::surveyTick();
    ::manager::photo_shutter::pump();
    photo_mode::State& s = photo_mode::state();
    if (s.open && !::kernel::platform::isFrozen()) {  // another tool released the freeze
        ::kernel::platform::photoCamera().on = false;
        ::kernel::platform::photoCamera().roll = 0.0f;
        s.open = false;
    }
    // What was down when photo mode closed reaches the game only once let go and pressed again: a Start held through
    // the close does not skip the cutscene, a Cross does not confirm (padSysTickProc reads it released).
    std::uint16_t* const heldBack = ::kernel::hostPadHeldBack();
    int pressedPort = -1;
    for (int p = 0; p < 2; ++p) {
        heldBack[p] = static_cast<std::uint16_t>(heldBack[p] & heldPorts[p]);
        const bool select = (heldPorts[p] & ::kernel::PadButton::SELECT) != 0;
        if (select && !s.selectWas[p] && pressedPort < 0 && (!s.open || p == s.port))
            pressedPort = p;
        s.selectWas[p] = select;
    }
    if (pressedPort >= 0) {
        const ::gamecore::FadeParam* const bars = demoBarFadeParam();
        SDL_Log("[photo-mode] Select: pause %d gameMode %d flow %d fade %.2f bars %.2f->%.2f lws %d title %d ta %d",
                static_cast<int>(gcGlobal()->pauseGame), static_cast<int>(::__gameMode()),
                static_cast<int>(::gameflowState()), static_cast<double>(::screenFadeValue()),
                static_cast<double>(bars->currentValue), static_cast<double>(bars->targetValue),
                get_main_cameraman() != nullptr ? ::is_playing_lws_movie_now_game_camera(get_main_cameraman()) : -1,
                static_cast<int>(::titleMenuOpen()), static_cast<int>(::gstatTimeAttackMode()));
        if (s.open) {
            aom_photoModeStop();
            for (int p = 0; p < 2; ++p)
                heldBack[p] = heldPorts[p];
            if (heldBack[0] != 0 || heldBack[1] != 0)
                SDL_Log("[photo-mode] held back from the game until let go: 0x%04x 0x%04x", heldBack[0], heldBack[1]);
        } else if (const char* why = aom_photoModeBlocked(pressedPort)) {
            SDL_Log("[photo-mode] Select (player %d) ignored: %s", pressedPort + 1, why);
        } else {
            aom_photoModeStart(pressedPort);
        }
        return;
    }
    if (!s.open)
        return;
    const std::uint16_t held = heldPorts[s.port];
    const float* const stick = sticks[s.port];
    photoPanel::input(held);
    ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    pc.zoom = photoPanel::zoomFactor();
    pc.yaw += stick[2] * photo_mode::kTurn * frameScale;
    pc.pitch -= stick[3] * photo_mode::kTurn * frameScale;
    pc.pitch = std::fmax(-photo_mode::kPitchLimit, std::fmin(photo_mode::kPitchLimit, pc.pitch));
    const float cp = std::cos(pc.pitch), sp = std::sin(pc.pitch);
    const float cy = std::cos(pc.yaw), sy = std::sin(pc.yaw);
    const float fwd[3] = {cp * sy, sp, cp * cy};
    const float right[3] = {cy, 0.0f, -sy};
    const float m = photo_mode::kMove * frameScale * photoPanel::speedScale();
    const float up =
        ((held & ::kernel::PadButton::R2) != 0 ? 1.0f : 0.0f) - ((held & ::kernel::PadButton::L2) != 0 ? 1.0f : 0.0f);
    // From the placed eye, so a move stopped by a wall or the radius does not build up behind it.
    for (int i = 0; i < 3; ++i)
        pc.want[i] = pc.eye[i] + (fwd[i] * -stick[1] + right[i] * stick[0]) * m;
    pc.want[1] += up * m;
}

}  // namespace gamecore
