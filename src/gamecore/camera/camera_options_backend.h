#pragma once
#include "../gamecore_cells_scalar.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/coop_options_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/pad/bindings_backend.h"
#include "camera_control_block_struct.h"

namespace gamecore {

// PC enhancement (AOM_CAM_NO_RECENTER=1 or the debug menu turns it on): the follow camera turns only
// from the right stick: no step back to the default angle, no follow-rot lead turn, no motion-driven
// direction reset, and a lost-camera warp keeps the current angles. Off by default, the game's behaviour.
// The camera and aim state below is kept per co-op player: each player's camera updates in that
// player's context (coop_context_backend.h), so one player's stick never steers the other's hold. Player 2
// reads its own options (p2_cam_no_recenter, p2_cam_aim_turns_player; empty: player 1's).
struct CameraOptionsBackend {
    static int player() { return ::kernel::platform::coop::activePlayer(); }

    static constexpr int kPlayers = ::kernel::platform::coop::kMaxPlayers;

    // The active player's flag, re-read whenever SettingsBackend::save() has run since the last read. `seen`
    // holds the generation read plus one (0: never read). An empty setting reads as `def`.
    static bool& flag(const char* env, const char* p2Key, std::uint32_t (&seen)[kPlayers], bool (&on)[kPlayers],
                      bool def = false) {
        const int p = player();
        if (seen[p] != ::kernel::platform::settingsGeneration() + 1u) {
            seen[p] = ::kernel::platform::settingsGeneration() + 1u;
            const char* e = p == 1 ? ::kernel::platform::coop::p2Setting(p2Key) : nullptr;
            if (e == nullptr)
                e = ::kernel::platform::setting(env);
            on[p] = e != nullptr && *e != '\0' ? std::strcmp(e, "0") != 0 : def;
        }
        return on[p];
    }

    static bool& noRecenter() {
        static bool on[::kernel::platform::coop::kMaxPlayers] = {};
        static std::uint32_t seen[kPlayers] = {};
        return flag("AOM_CAM_NO_RECENTER", "p2_cam_no_recenter", seen, on);
    }

    // True during the title's attract ride (st_opflow sets opflowAdvertiseDemoStat to 1, the horse, or 2, the
    // kite, and clears it after): no player is in control, so the camera options do not apply.
    static bool attractRide() { return ::opflowAdvertiseDemoStat() != 0; }

    // Online co-op: this machine's player is in the hub (link/bridges/net_world.h), to be looked at from all sides.
    static bool& inHub() {
        static bool on = false;
        return on;
    }

    // noRecenter() or the hub, except during the attract ride, which keeps the game's recentering.
    static bool recenterOff() { return (noRecenter() || (inHub() && player() == 0)) && !attractRide(); }

    // PC enhancement (AOM_CAM_TURN_WITH_COLOSSUS, on unless 0; Options "Turn with Colossus"): while the camera
    // target holds or stands on a colossus, the follow camera's yaw turns with the colossus's root
    // (camera_colossus_turn_backend.h). Independent of noRecenter().
    static bool& turnWithColossus() {
        static bool on[::kernel::platform::coop::kMaxPlayers] = {};
        static std::uint32_t seen[kPlayers] = {};
        return flag("AOM_CAM_TURN_WITH_COLOSSUS", "p2_cam_turn_with_colossus", seen, on, true);
    }

    // recenterOff(), except while the active camera parameter's base direction kind (+0x8C, read by
    // get_base_default_direction) is 7, the sight-on aim, whose default angle turns the camera with the aim.
    static bool holdsAngles(const ::gamecore::CameraControlBlock* controlBlock) {
        if (!recenterOff())
            return false;
        return controlBlock->commonParam->baseDirectionKind != 7;
    }

    // PC enhancement (AOM_CAM_AIM_TURNS_PLAYER=1 or the debug menu): entering an aim (sword, bow, harpoon)
    // starts the aim at the camera's yaw and pitch, so the sight-on camera (kind 7) does not swing round
    // behind the player: on foot the player turns to it; riding, the rider turns in the saddle to it (the bow
    // and harpoon through their side poses; the sword, whose poses have none, as far as its twist limits, and
    // Agro turns the rest), and the camera holds its yaw (AimHold). Independent of noRecenter(). Off by default.
    static bool& aimTurnsPlayer() {
        static bool on[::kernel::platform::coop::kMaxPlayers] = {};
        static std::uint32_t seen[kPlayers] = {};
        return flag("AOM_CAM_AIM_TURNS_PLAYER", "p2_cam_aim_turns_player", seen, on);
    }

    // PC enhancement (AOM_AIM_RIGHT_STICK=1, the Options menu's Aim Stick, or the Modern Control Style): the
    // sight-on aim (bow, sword, harpoon) reads the right stick instead of the left, and while it does the
    // camera gets no right-stick input. Off by default.
    static bool& aimRightStick() {
        static bool on[::kernel::platform::coop::kMaxPlayers] = {};
        static std::uint32_t seen[kPlayers] = {};
        return flag("AOM_AIM_RIGHT_STICK", "p2_aim_right_stick", seen, on);
    }

    // True while the active player's sight-on aim last read the right stick (updateWeaponSightState).
    static bool& aimingWithRightStick() {
        static bool s[::kernel::platform::coop::kMaxPlayers] = {};
        return s[player()];
    }

    // The active camera parameter's base direction kind (+0x8C) as last seen by entersAimKind; -1 before the
    // first.
    static std::int32_t& aimKind() {
        static std::int32_t kind[kPlayers] = {-1, -1, -1, -1};
        static_assert(kPlayers == 4, "aimKind's initialiser names every player slot");
        return kind[player()];
    }

    // True on the frame the active camera parameter's base direction kind (+0x8C) becomes 7, the sight-on
    // aim: the button press (the sword's raise comes before begin_nico_sight_on, the bow's does not).
    // Tracked whether or not the option is on.
    static bool entersAimKind(const ::gamecore::CameraControlBlock* controlBlock) {
        const std::int32_t kind = controlBlock->commonParam->baseDirectionKind;
        const bool entered = kind == 7 && aimKind() != 7;
        aimKind() = kind;
        return entered;
    }

    // The game camera's yaw / pitch (control block +0xD0 / +0xD4) at its last default-direction update, the
    // angles begin_nico_sight_on starts the aim from.
    struct CameraAngles {
        bool valid = false;
        float yaw = 0.0f;
        float pitch = 0.0f;
    };
    static CameraAngles& cameraAngles() {
        static CameraAngles s[::kernel::platform::coop::kMaxPlayers];
        return s[player()];
    }

    // Riding, the camera keeps the yaw it had at the press instead of turning to the aim (the sword's, raised
    // after the press), until the right stick moves the camera, the aim moves more than `aimEpsilon` from where
    // it started (`armed` once begin_nico_sight_on has set `aimYaw`), or the aim camera ends.
    struct AimHold {
        bool active = false;
        bool armed = false;
        float yaw = 0.0f;
        float aimYaw = 0.0f;
    };
    static AimHold& aimHold() {
        static AimHold s[::kernel::platform::coop::kMaxPlayers];
        return s[player()];
    }
    static constexpr float aimEpsilon = 0x1.1df46ap-6f;  // 1 degree (0x3C8EFA35, the game's own angle epsilon)

    // Set by begin_nico_sight_on when, on foot, it leaves the body to the aim's own turn instead of setting its
    // facing: an aim whose sight work +0x294 is 2 rotates the body to the merge yaw +0x280 every frame
    // (doit_nico_sight_on), which springs from the facing to the aim. The aim camera's entry, later the same frame
    // (the bow, the harpoon), then does not set the facing either; it clears the flag. The sword's raise puts its
    // entry first, so its begin_nico_sight_on does not set it.
    static bool& aimTurnsBody() {
        static bool s[::kernel::platform::coop::kMaxPlayers];
        return s[player()];
    }

    // PC enhancement (AOM_CAM_SWAP_INVERT, on unless 0): the free camera's Normal / Reverse options
    // swap meanings, so Normal moves the view the way a modern game does.
    static bool& swapInvert() {
        static bool on = true;
        static std::uint32_t seen = ~0u;
        if (seen != ::kernel::platform::settingsGeneration()) {
            seen = ::kernel::platform::settingsGeneration();
            const char* e = ::kernel::platform::setting("AOM_CAM_SWAP_INVERT");
            on = e == nullptr || *e == '\0' || std::strcmp(e, "0") != 0;
        }
        return on;
    }

    // PC enhancement (mouse_look, on unless 0): the captured mouse turns the free camera (mode 6) by angle,
    // kMouseLookDegPerCount * mouse_sensitivity per count, with no stick border, inertia or top speed; the stick
    // still turns it as on the PS2. `dx` / `dy` are this camera frame's counts (takeMouseLook); `yawMoved` /
    // `pitchMoved` the turn they made, in radians, which updateStateWithXZDistance leaves out of the speed a mode
    // change carries on (applyDebugCameraVelocity), so the camera stops when the mouse stops.
    static constexpr float kMouseLookDegPerCount = 0.06f;
    struct MouseLook {
        float dx = 0.0f;
        float dy = 0.0f;
        float yawMoved = 0.0f;
        float pitchMoved = 0.0f;
    };
    static MouseLook& mouseLook() {
        static MouseLook s[::kernel::platform::coop::kMaxPlayers];
        return s[player()];
    }

    // Once per camera frame (followEyeSolverMain): this frame's counts are the ones the host banked since the last
    // take, so none is lost or counted twice however the ticks and the display frames fall. While the aim reads
    // the right stick the host puts the mouse on the stick instead, for the aim.
    static void takeMouseLook() {
        MouseLook& m = mouseLook();
        ::kernel::bindings::MouseLookBank& bank = ::kernel::bindings::mouseLookBank(player());
        bank.toStick = aimingWithRightStick();
        m.dx = bank.x;
        m.dy = bank.y;
        m.yawMoved = m.pitchMoved = 0.0f;
        bank.x = bank.y = 0.0f;
        bank.polls = 0;
    }

    // The mouse moved this camera frame, the free camera's mode test (followEyeModeDetect) takes it as the stick.
    static bool mouseLookMoves() { return mouseLook().dx != 0.0f || mouseLook().dy != 0.0f; }

    // This frame's mouse turn in radians, signed as the free camera turns the stick under its reverse flags (the
    // game's Normal / Reverse and swapInvert): a count right turns the way the stick pushed right does.
    static float mouseLookYaw(std::int32_t reverseYaw) {
        const float r = mouseLook().dx * mouseLookRadPerCount();
        return reverseYaw == 1 ? r : -r;
    }
    static float mouseLookPitch(std::int32_t reversePitch) {
        const float r = mouseLook().dy * mouseLookRadPerCount();
        return reversePitch == 1 ? -r : r;
    }
    static float mouseLookRadPerCount() {
        return kMouseLookDegPerCount * 0.017453292f * ::kernel::bindings::mouseSensitivity(player());
    }

    // The pitch steers back to the held pitch instead of to the default pitch, so a view-cut / obstacle /
    // approach move (or a drop off a ledge) does not leave it stuck. The hold starts at the pitch of the
    // first follow frame; after stick pitch input (`settling`), `target` follows the pitch until it stops moving.
    struct PitchHold {
        bool held = false;
        bool settling = false;
        bool valid = false;
        float last = 0.0f;
        float target = 0.0f;
    };
    static PitchHold& pitchHold() {
        static PitchHold s[::kernel::platform::coop::kMaxPlayers];
        return s[player()];
    }

    // The title menu (its list and every list or popup over it) decides with Cross. A zoom key on Cross (the
    // Modern Control Style's Camera Zoom) would zoom the title camera on every choice, so
    // is_view_angle_zoom_game_camera does not read it while the menu is open, nor after a choice closes it
    // (title_newfile clears titleMenuOpen on the press) until Cross is let go. A zoom key on any other button
    // zooms the title camera as on the PS2.
    static bool titleMenuTakesZoomKey(bool zoomHeld) {
        constexpr std::uint32_t kCrossBit = 6;  // kernel::bindings::PadBit::CROSS
        static bool held[::kernel::platform::coop::kMaxPlayers] = {};
        bool& latch = held[player()];
        if (::zoomKey() != kCrossBit)
            latch = false;
        else if (titleMenuOpen() != 0)
            latch = true;
        else if (!zoomHeld)
            latch = false;
        return latch;
    }
};

}  // namespace gamecore
