#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Photo mode step 2 test: while the game is frozen, the photo
// camera draws from poses offset from the frozen game camera. Test only.
//   AOM_PHOTO_CAM=<dx,dy,dz,yawDeg,pitchDeg>[;<pose>...]  dx along the camera's level right, dy world up, dz along its
//                 level forward; yaw about world up, then pitch about the camera's right.
//   AOM_PHOTO_CAM_SHOTS=<prefix>  each pose holds AOM_PHOTO_CAM_HOLD (20) frozen frames; the shot is saved half way
//                 in as <prefix><k>.png, and at the hold's last frame when AOM_PHOTO_CAM_LAST is set.
//   AOM_PHOTO_IMG=<pose 0>|<pose 1>|...  the image pass's values during each pose, in place of the panel's:
//                 key=value;... with ev, con, sat, temp, tint, filter, bloom, fog, vig, grain, roll, aspect (width
//                 / height), dof (1: on), focus (world units; 0: infinity), force (1: run the pass although every
//                 value is neutral). An empty pose is all neutral.
// Each pose is logged as the AOM_FREECAM_POSE that gives the game's own picture from it, and the photo camera takes
// that pose at the logged precision.
#include <bgfx/bgfx.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include "../../kernel/platform/game_freeze_backend.h"
#include "../../kernel/platform/photo_camera_backend.h"
#include "../../kernel/render/photo_image_backend.h"
#include "../../manager/camera/camera_context_struct.h"

namespace gamecore {
inline void aom_photoCameraStart();    // link/bridges/photo_view.h
inline void aom_photoSceneDefaults();  // link/bridges/photo_view.h
}

namespace aom::dbg {

struct PhotoCamTest {
    bool parsed = false;
    int n = 0;
    float pose[32][5] = {};
    char prefix[512] = {};
    unsigned hold = 20;
    bool last = false;
    int cur = -1;
};
inline PhotoCamTest& photoCamTest() {
    static PhotoCamTest t;
    if (!t.parsed) {
        t.parsed = true;
        if (const char* s = std::getenv("AOM_PHOTO_CAM")) {
            const char* p = s;
            while (*p != '\0' && t.n < 32) {
                float* q = t.pose[t.n];
                if (std::sscanf(p, "%f,%f,%f,%f,%f", &q[0], &q[1], &q[2], &q[3], &q[4]) < 3)
                    break;
                ++t.n;
                const char* e = std::strchr(p, ';');
                if (e == nullptr)
                    break;
                p = e + 1;
            }
        }
        if (const char* s = std::getenv("AOM_PHOTO_CAM_SHOTS"))
            std::snprintf(t.prefix, sizeof(t.prefix), "%s", s);
        if (const char* s = std::getenv("AOM_PHOTO_CAM_HOLD"))
            t.hold = static_cast<unsigned>(std::atoi(s) > 2 ? std::atoi(s) : 20);
        t.last = std::getenv("AOM_PHOTO_CAM_LAST") != nullptr;
        if (t.n > 0)
            std::fprintf(stderr, "[photo-cam] %d poses, hold %u, shots '%s'\n", t.n, t.hold, t.prefix);
    }
    return t;
}

// The frozen view `v` (row vectors, p * V) moved by pose `q`: the eye and the free camera's yaw and pitch.
inline void photoCamTestPose(const float* v, const float* q, float eye[3], float& yawDeg, float& pitchDeg) {
    const float d2r = 0.017453292519943295f;
    float ax[3][3];  // ax[j] = view axis j in world
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
            ax[j][i] = v[i * 4 + j];
    for (int i = 0; i < 3; ++i)
        eye[i] = -(v[12] * v[i * 4 + 0] + v[13] * v[i * 4 + 1] + v[14] * v[i * 4 + 2]);
    auto level = [](const float* a, float o[3]) {
        const float l = std::sqrt(a[0] * a[0] + a[2] * a[2]);
        o[0] = l > 1e-6f ? a[0] / l : 0.0f;
        o[1] = 0.0f;
        o[2] = l > 1e-6f ? a[2] / l : 0.0f;
    };
    float r[3], fw[3];
    level(ax[0], r);
    level(ax[2], fw);
    for (int i = 0; i < 3; ++i)
        eye[i] += q[0] * r[i] + q[2] * fw[i];
    eye[1] += q[1];
    const float cy = std::cos(q[3] * d2r), sy = std::sin(q[3] * d2r);
    for (auto& a : ax) {
        const float x = a[0], z = a[2];
        a[0] = x * cy + z * sy;
        a[2] = -x * sy + z * cy;
    }
    const float cp = std::cos(q[4] * d2r), sp = std::sin(q[4] * d2r), s = ax[1][1] >= 0.0f ? 1.0f : -1.0f;
    float w[3];
    for (int i = 0; i < 3; ++i)
        w[i] = ax[2][i] * cp + s * ax[1][i] * sp;
    yawDeg = std::atan2(w[0], w[2]) * 57.29578f;
    pitchDeg = std::asin(w[1] < -1.0f ? -1.0f : (w[1] > 1.0f ? 1.0f : w[1])) * 57.29578f;
}

// A frozen display frame, before its present: the pose of this frame, and its shot.
inline void photoCamTestFrame() {
    PhotoCamTest& t = photoCamTest();
    if (t.n == 0)
        return;
    const std::uint64_t f = ::kernel::platform::gameFreeze().frozenFrames;
    int k = static_cast<int>((f - 1) / t.hold);
    if (k >= t.n)
        k = t.n - 1;
    ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    if (k != t.cur) {
        t.cur = k;
        const std::uint8_t* const ctx =
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(::manager::g_cameraContextArray[0]));
        if (ctx == nullptr)
            return;
        float eye[3], yaw = 0.0f, pitch = 0.0f;
        photoCamTestPose(reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix, t.pose[k], eye, yaw,
                         pitch);
        char fc[160];
        std::snprintf(fc, sizeof(fc), "%.3f,%.3f,%.3f,%.2f,%.2f", eye[0], eye[1], eye[2], yaw, pitch);
        float yawDeg = 0.0f, pitchDeg = 0.0f;
        if (!pc.on) {
            ::gamecore::aom_photoCameraStart();
            ::gamecore::aom_photoSceneDefaults();
        }
        std::sscanf(fc, "%f,%f,%f,%f,%f", &pc.want[0], &pc.want[1], &pc.want[2], &yawDeg, &pitchDeg);
        const float kD2R = 0.017453292519943295f;  // as freeCamSeedFromEnv takes AOM_FREECAM_POSE
        pc.yaw = yawDeg * kD2R;
        pc.pitch = pitchDeg * kD2R;
        pc.on = true;
        const float* q = t.pose[k];
        std::fprintf(stderr, "[photo-cam] pose %d (%.1f,%.1f,%.1f yaw %.1f pitch %.1f) freecam %s\n", k, q[0], q[1],
                     q[2], q[3], q[4], fc);
    }
    if (t.prefix[0] == '\0' || f / t.hold >= static_cast<std::uint64_t>(t.n) + (t.last ? 1u : 0u))
        return;
    const bool mid = f % t.hold == t.hold / 2 && f / t.hold < static_cast<std::uint64_t>(t.n);
    const bool end = t.last && f % t.hold == 0 && f > 0;
    if (!mid && !end)
        return;
    static char path[600];
    std::snprintf(path, sizeof(path), "%s%u%s.png", t.prefix, static_cast<unsigned>(mid ? f / t.hold : f / t.hold - 1),
                  mid ? "" : "_last");
    bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
    const float* const c = pc.centre;
    const float r = std::sqrt((pc.eye[0] - c[0]) * (pc.eye[0] - c[0]) + (pc.eye[1] - c[1]) * (pc.eye[1] - c[1]) +
                              (pc.eye[2] - c[2]) * (pc.eye[2] - c[2]));
    std::fprintf(stderr, "[photo-cam] shot %s eye (%.3f, %.3f, %.3f) want (%.3f, %.3f, %.3f) %.2f from Wander\n", path,
                 pc.eye[0], pc.eye[1], pc.eye[2], pc.want[0], pc.want[1], pc.want[2], r);
}

// Each photo frame, after the panel's values are read: AOM_PHOTO_IMG's values for the current pose.
inline void photoImageTestOverride() {
    static const char* const s_env = std::getenv("AOM_PHOTO_IMG");
    if (s_env == nullptr)
        return;
    const PhotoCamTest& t = photoCamTest();
    const std::uint64_t f = ::kernel::platform::gameFreeze().frozenFrames;
    const unsigned k = static_cast<unsigned>(f > 0 ? (f - 1) / t.hold : 0);
    const char* p = s_env;
    for (unsigned i = 0; i < k; ++i) {
        const char* e = std::strchr(p, '|');
        if (e == nullptr)
            break;
        p = e + 1;
    }
    ::kernel::PhotoImage& img = ::kernel::photoImage();
    const std::uint32_t seed = img.seed;
    img = ::kernel::PhotoImage{};
    img.seed = seed;
    img.frame = true;
    while (*p != '\0' && *p != '|') {
        char key[16] = {};
        float v = 0.0f;
        if (std::sscanf(p, "%15[a-z]=%f", key, &v) == 2) {
            const std::string_view kk(key);
            if (kk == "ev")
                img.exposureEv = v;
            else if (kk == "con")
                img.contrast = v;
            else if (kk == "sat")
                img.saturation = v;
            else if (kk == "temp")
                img.temperature = v;
            else if (kk == "tint")
                img.tint = v;
            else if (kk == "filter")
                img.filter = static_cast<int>(v);
            else if (kk == "bloom")
                img.bloom = v;
            else if (kk == "fog")
                img.fog = v;
            else if (kk == "vig")
                img.vignette = v;
            else if (kk == "grain")
                img.grain = v;
            else if (kk == "roll")
                img.rollDeg = v;
            else if (kk == "aspect")
                img.aspect = v;
            else if (kk == "dof")
                img.dof = v != 0.0f;
            else if (kk == "focus")
                img.focusInv = v > 0.0f ? 1.0f / v : 0.0f;
            else if (kk == "force")
                img.forcePass = v != 0.0f;
        }
        while (*p != '\0' && *p != '|' && *p != ';')
            ++p;
        if (*p == ';')
            ++p;
    }
}

}  // namespace aom::dbg
#endif  // AOM_DEBUG_TOOLS
