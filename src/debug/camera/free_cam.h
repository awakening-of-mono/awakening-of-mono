#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace aom {

struct FreeCam {
    float x = 0.0f, y = 0.0f, z = 0.0f;  // eye position (world frame)
    float yaw = 0.0f, pitch = 0.0f;      // radians (yaw about +Y, pitch up/down)
    bool enabled = false;                // set true at boot when AOM_FREE_CAM is on
    bool inited = false;                 // seeded from the char/scene on the first camera frame
    bool streamAtCam = false;            // the stage streaming and area queries follow the free camera
};

inline FreeCam& freeCam() {
    static FreeCam fc;
    return fc;
}

inline void freeCamSeedFromEnv() {
    const char* p = std::getenv("AOM_FREECAM_POSE");
    if (!p)
        return;
    float x = 0, y = 0, z = 0, yawDeg = 0, pitchDeg = 0;
    if (std::sscanf(p, "%f,%f,%f,%f,%f", &x, &y, &z, &yawDeg, &pitchDeg) >= 3) {
        FreeCam& c = freeCam();
        const float kD2R = 0.017453292519943295f;
        c.x = x;
        c.y = y;
        c.z = z;
        c.yaw = yawDeg * kD2R;
        c.pitch = pitchDeg * kD2R;
        const float kPitchLim = 1.553f;
        if (c.pitch > kPitchLim)
            c.pitch = kPitchLim;
        if (c.pitch < -kPitchLim)
            c.pitch = -kPitchLim;
        c.inited = true;  // the first switch-on starts here, not at the game camera
    }
}

// Forward (look-direction) unit vector from the current yaw/pitch.
inline void freeCamForward(float out[3]) {
    const FreeCam& c = freeCam();
    const float cp = std::cos(c.pitch), sp = std::sin(c.pitch);
    const float cy = std::cos(c.yaw), sy = std::sin(c.yaw);
    out[0] = cp * sy;
    out[1] = sp;
    out[2] = cp * cy;
}

// Per-frame input poll. Call once per frame in the main loop, BEFORE the camera
// matrix is built (so the camera block reads the updated eye/look this frame).
inline void freeCamUpdate() {
    FreeCam& c = freeCam();
    if (!c.enabled)
        return;

    int mdx = 0, mdy = 0;
    SDL_GetRelativeMouseState(&mdx, &mdy);
    if (SDL_GetRelativeMouseMode() == SDL_TRUE) {
        const float sens = 0.0025f;
        c.yaw += static_cast<float>(mdx) * sens;  // inverted mouse left/right (yaw)
        c.pitch -= static_cast<float>(mdy) * sens;
        const float kPitchLim = 1.553f;  // ~89 deg, avoid gimbal flip at straight up/down
        if (c.pitch > kPitchLim)
            c.pitch = kPitchLim;
        if (c.pitch < -kPitchLim)
            c.pitch = -kPitchLim;
    }

    const float cp = std::cos(c.pitch), sp = std::sin(c.pitch);
    const float cy = std::cos(c.yaw), sy = std::sin(c.yaw);
    const float fwd[3] = {cp * sy, sp, cp * cy};  // forward
    const float right[3] = {cy, 0.0f, -sy};       // right (horizontal)

    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    float speed = 1.0f;
    if (const char* s = std::getenv("AOM_FREECAM_SPEED")) {
        float v = static_cast<float>(std::atof(s));
        if (v > 0.0f)
            speed = v;
    }
    if (ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT])
        speed *= 2.0f;  // Shift = faster
    if (ks[SDL_SCANCODE_LCTRL] || ks[SDL_SCANCODE_RCTRL])
        speed *= 0.05f;  // Ctrl  = precision-slow (held)

    float mv[3] = {0.0f, 0.0f, 0.0f};
    if (ks[SDL_SCANCODE_W]) {
        mv[0] += fwd[0];
        mv[1] += fwd[1];
        mv[2] += fwd[2];
    }
    if (ks[SDL_SCANCODE_S]) {
        mv[0] -= fwd[0];
        mv[1] -= fwd[1];
        mv[2] -= fwd[2];
    }
    if (ks[SDL_SCANCODE_D]) {
        mv[0] += right[0];
        mv[2] += right[2];
    }
    if (ks[SDL_SCANCODE_A]) {
        mv[0] -= right[0];
        mv[2] -= right[2];
    }
    if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_E])
        mv[1] += 1.0f;  // up
    if (ks[SDL_SCANCODE_LALT] || ks[SDL_SCANCODE_Q])
        mv[1] -= 1.0f;  // down (LAlt replaces Ctrl)
    // AOM_FREECAM_AUTOFWD=<yaw per frame, radians>: fly forward on its own, for a scripted stream run.
    if (std::getenv("AOM_FREECAM_AUTOFWD")) {
        mv[0] += fwd[0];
        mv[2] += fwd[2];
        c.yaw += static_cast<float>(std::atof(std::getenv("AOM_FREECAM_AUTOFWD")));
    }

    c.x += mv[0] * speed;
    c.y += mv[1] * speed;
    c.z += mv[2] * speed;
}

}  // namespace aom
#endif  // AOM_DEBUG_TOOLS
