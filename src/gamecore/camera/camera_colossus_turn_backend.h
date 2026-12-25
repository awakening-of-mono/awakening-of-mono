#pragma once
#include <cmath>
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
#include "camera_options_backend.h"
#include "game_camera_struct.h"

namespace manager {
::manager::LayoutClass* GetLayoutClass(std::uint8_t* obj);
inline void GAMEUTIL_get_local_directionX(float* outDir, std::int32_t obj);
inline void GAMEUTIL_get_local_directionZ(float* outDir, std::int32_t obj);
inline float GAMEUTIL_get_yaw_by_direction(const float* dir);
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
inline float GAMEUTIL_increase_yaw(float yaw, float delta, int* outChanged);
inline void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
}  // namespace manager
namespace gamecore {
inline std::int32_t GAMEUTIL_get_boss_obj();
inline bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents);
inline void CAM_get_camera_position_by_look_at(float distance, float* camPosOut, const float* direction,
                                               const float* lookAtPos);
}  // namespace gamecore
inline std::uint32_t CAM_get_target_obj(const void* obj);

namespace gamecore {

// PC enhancement (CameraOptionsBackend::turnWithColossus): while the camera target holds or stands on a
// colossus, followEyeSolverMain adds the colossus's root yaw change since the last camera frame to the yaw
// the follow camera starts from (control block camData[1]), so the view turns with the colossus's body.
// The root's yaw does not sway with the surface held. It applies in the follow, interest-reset and manual
// (right stick) modes, where the stick adds to it; every other mode (reset / warp, look-around, View
// Colossus, object interest, the LWS cutscene cameras), the sight-on aim (param base direction 7) and the
// attract ride only advance the tracked yaw, so resuming does not jump. Per co-op player.
struct CameraColossusTurnBackend {
    // A root axis closer to vertical than this (its horizontal length) gives no yaw.
    static constexpr float kMinHorizontal = 0.35f;
    // A larger change in one camera frame is a new placement (a warp, a reset pose), not a turn.
    static constexpr float kMaxTurn = 0.35f;

    struct Track {
        bool valid = false;
        std::int32_t boss = 0;
        float yawZ = 0.0f, yawX = 0.0f;
        float horizZ = 0.0f, horizX = 0.0f;
    };
    static Track& track() {
        static Track s[CameraOptionsBackend::kPlayers];
        return s[CameraOptionsBackend::player()];
    }

    static void reset() { track().valid = false; }

    // The target's geometry pointer (what it holds or stands on) names an object of a colossus.
    static bool onColossus(std::int32_t target) {
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(target)));
        if (lc == nullptr)
            return false;
        const ::manager::GeometryPointer& g = lc->geometryPointer;
        if (g.state < ::manager::kGeoPtrObjectNode || g.state > ::manager::kGeoPtrCollisionZNormal || g.object == 0)
            return false;
        return ::gamecore::GAMEUTIL_is_boss_obj(g.object, 1);
    }

    static void axisYaw(const float* axis, float* yaw, float* horiz) {
        alignas(16) float flat[4] = {axis[0], 0.0f, axis[2], 0.0f};
        *horiz = std::sqrt(flat[0] * flat[0] + flat[2] * flat[2]);
        *yaw = 0.0f;
        if (*horiz < kMinHorizontal)
            return;
        flat[0] /= *horiz;
        flat[2] /= *horiz;
        *yaw = ::manager::GAMEUTIL_get_yaw_by_direction(flat);
    }

    static void step(::gamecore::CameraControlBlock* controlBlock, std::int32_t mode) {
        Track& t = track();
        if (!CameraOptionsBackend::turnWithColossus() || CameraOptionsBackend::attractRide()) {
            t.valid = false;
            return;
        }
        const std::int32_t target = static_cast<std::int32_t>(::CAM_get_target_obj(&controlBlock->camTarget));
        const std::int32_t boss = ::gamecore::GAMEUTIL_get_boss_obj();
        if (target == 0 || boss == 0 || !onColossus(target)) {
            t.valid = false;
            return;
        }
        alignas(16) float axisZ[4], axisX[4];
        ::manager::GAMEUTIL_get_local_directionZ(axisZ, boss);
        ::manager::GAMEUTIL_get_local_directionX(axisX, boss);
        Track now;
        now.valid = true;
        now.boss = boss;
        axisYaw(axisZ, &now.yawZ, &now.horizZ);
        axisYaw(axisX, &now.yawX, &now.horizX);
        float turn = 0.0f;
        if (t.valid && t.boss == boss) {
            const float hz = std::fmin(t.horizZ, now.horizZ);
            const float hx = std::fmin(t.horizX, now.horizX);
            if (hz >= hx && hz >= kMinHorizontal)
                turn = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(t.yawZ, now.yawZ);
            else if (hx > hz && hx >= kMinHorizontal)
                turn = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(t.yawX, now.yawX);
            if (std::fabs(turn) > kMaxTurn)
                turn = 0.0f;
        }
        t = now;
        if (turn == 0.0f)
            return;
        if (mode != kGameCameraModeNormal && mode != kGameCameraModeInterestDirReset && mode != kGameCameraModeManual)
            return;
        if (controlBlock->commonParam->baseDirectionKind == 7 || CameraOptionsBackend::aimingWithRightStick())
            return;
        ::gamecore::CameraData& cd = controlBlock->camData[1];
        cd.yaw = ::manager::GAMEUTIL_increase_yaw(cd.yaw, turn, nullptr);
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(cd.direction), cd.yaw, cd.pitch);
        ::gamecore::CAM_get_camera_position_by_look_at(cd.distance, cd.position, cd.direction, cd.lookAt);
    }
};

}  // namespace gamecore
