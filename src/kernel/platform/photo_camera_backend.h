#pragma once
// The photo camera (PC feature, no PS2 equivalent; photo mode): while the game
// is frozen (game_freeze_backend.h) and the camera is on, each display frame runs only the game's draw pass, from
// this pose (link/bridges/photo_view.h, runtime::presentPhotoFrame). The pass's writes to game memory, GS local
// memory and the object manager are put back after every frame.
// The debug free camera (debug/camera/free_cam.h) composes its live frames through the same pose.
#include <cstdint>

namespace kernel {
namespace platform {

struct PhotoCamera {
    bool on = false;
    float eye[3] = {};               // the eye drawn from
    float yaw = 0.0f, pitch = 0.0f;  // radians: dir = (cos p sin y, sin p, cos p cos y), up +Y
    float roll = 0.0f;               // radians about dir: a cutscene camera's own roll, kept from the start; 0 in play
    float want[3] = {};              // the eye asked for; each photo pass places `eye` from it (aom_photoPlaceEye)
    float centre[3] = {};            // the radius's centre: Wander at the freeze, or a cutscene camera's eye
    float zoom = 1.0f;               // the frozen camera's view magnified (the panel's Zoom)
    bool held = false;               // the hold is taken (runtime::photoHoldBegin)
    std::uint64_t passes = 0;
};
// How far the eye may go from `centre`: the diameter of the largest drawn colossus, Phalanx's culling sphere
// (snake_C bound sphere 90.88 x its fight scale 0.85),
// so from anywhere on it the camera can stand clear of the whole body.
inline constexpr float kPhotoRadius = 2.0f * 90.88f * 0.85f;

inline PhotoCamera& photoCamera() {
    static PhotoCamera c;
    return c;
}

}  // namespace platform
}  // namespace kernel
