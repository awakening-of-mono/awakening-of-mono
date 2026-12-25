#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/vec.h"
#include "../../kernel/math/ios_matrix.h"  // kernel::Mat4, kernel::iosApplyRotMatrix (0x4000C940)
#include <cstdint>
#include <cstring>
#include "cameraman_struct.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "camera_control_block_struct.h"

// Forward declarations for dependencies (to be ported separately)
namespace manager {
inline void iosRotMatrixAxis(float* outMat, const float* axis, int32_t selector, float angleRad);  // 0x402AD650
}

extern "C" int32_t get_base_default_direction(void* outDir, int32_t* a1, int32_t* a2, int32_t unreadA3,
                                              void* controlBlockRaw, int32_t unreadA5, int32_t unreadA6, void* data);
inline uint32_t CAM_get_target_obj(const void* obj);
namespace manager {
inline void GetCharacterClassControlFrontDirection(float* outDir, const ::manager::CharacterClass* cc);  // 0x40241DB8
inline int32_t GAMEUTIL_is_yaw_pitch_get_direction(const float* dir);                                    // 0x40206470
inline void GAMEUTIL_act_axis_rot_root_quaternion_abs(uint8_t* object, const float* axis, float angleRad);
inline int32_t GAMEUTIL_get_yaw_pitch_by_direction(float* yaw, float* pitch, const float* dir);
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2);
}  // namespace manager
extern "C" std::int64_t GAMEUTIL_is_player_obj(std::uint32_t obj);
#include "camera_options_backend.h"

namespace gamecore {
inline int32_t GAMEUTIL_get_riding_horse_object(uint32_t obj);

inline int CAM_get_camera_space_axisXY(void* outAxisX, void* outAxisY, const void* basisIn, float angle);

// Exact port of cameraDirectionBlend (RETAIL GAMECORE 0x401D7690), unnamed FUN_401b9b40
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B9B40 -- the CAM target is at +0x23C
// UPGRADED: AOM_CAM_AIM_TURNS_PLAYER -- when the direction kind becomes 7 (aim) the player on foot is set facing the camera's yaw unless begin_nico_sight_on left the turn to the aim; riding, the default direction keeps the camera's yaw until the stick or the aim moves
// UPGRADED: mouse_look -- the mouse turning the camera ends the riding aim's yaw hold as the stick does
// UPGRADED: mods -- cameraDirectionBlend is hookable
inline void cameraDirectionBlend(uint8_t* out_dir, uint8_t* camera_workRaw, uint8_t* collision_state) {
    AOM_MOD_HOOK(cameraDirectionBlend, out_dir, camera_workRaw, collision_state);
    ::gamecore::CameraDefaultAngle* const camera_work =
        reinterpret_cast<::gamecore::CameraDefaultAngle*>(camera_workRaw);
    ::gamecore::CameraControlBlock* const collision_stateObj =
        reinterpret_cast<::gamecore::CameraControlBlock*>(collision_state);
    using namespace vu0;

    using Opt = ::gamecore::CameraOptionsBackend;
    const bool entersAim = Opt::entersAimKind(collision_stateObj);
    if (Opt::aimTurnsPlayer()) {
        const float camYaw = collision_stateObj->camData[1].yaw;
        Opt::cameraAngles() = {true, camYaw, collision_stateObj->camData[1].pitch};
        if (Opt::aimKind() != 7)
            Opt::aimHold() = {};
        if (entersAim) {
            const uint32_t player =
                ::CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&collision_stateObj->camTarget));
            if (::GAMEUTIL_is_player_obj(player) == 1) {
                if (GAMEUTIL_get_riding_horse_object(player) == 0) {
                    if (!Opt::aimTurnsBody())
                        ::manager::GAMEUTIL_act_axis_rot_root_quaternion_abs(::kernel::ps2mem::ps2ptr<uint8_t>(player),
                                                                             ::YUnitVector, camYaw);
                    Opt::aimTurnsBody() = false;
                } else {
                    Opt::aimHold().active = true;
                    Opt::aimHold().yaw = camYaw;
                }
            }
        }
        if (collision_stateObj->yawInput != 0.0f || collision_stateObj->pitchInput != 0.0f || Opt::mouseLookMoves())
            Opt::aimHold().active = false;
    }

    uint8_t* const prevDefaultDir = reinterpret_cast<uint8_t*>(&camera_work->prevBaseDefaultDir[0]);  // 401B9B60

    const int32_t baseDir = ::get_base_default_direction(
        out_dir,                   // a0
        &camera_work->unused_780,  // a1
        &camera_work->unused_7B0,  // t0
        static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&camera_work->unused_790[0]))),  // a2, unread
        collision_state,                                                                            // sp+0
        static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&camera_work->unused_7A0[0]))),  // a3, unread
        static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&camera_work->unused_7C0[0]))),  // t1, unread
        collision_stateObj->commonParam.get());                                                     // t3

    if (baseDir == 0) {  // 401B9B8C
        const uint32_t targetObj =
            ::CAM_get_target_obj(reinterpret_cast<std::uint8_t*>(&collision_stateObj->camTarget));
        ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)));  // 401B9B9C
        if (cc != 0) {                                                             // 401B9BB0
            ::manager::GetCharacterClassControlFrontDirection(                     // 401B9BB8
                reinterpret_cast<float*>(out_dir), cc);
        } else {
            // 401B9BC8/CC  lq/sq from the cell the 401B9BA4/A8 HI16/LO16 pair names,
            // ZUnitVectorInv.  A preview DATA import's decoded operand is +0x10 STALE, so the
            // true cell is 0x400330B0 = (0,0,-1,0); 0x400330C0 is ZDirVector = (0,0,1,1).
            std::memcpy(out_dir, ::ZUnitVectorInv, 16);
        }
    }

    // 401B9BD0/E0.  `bnel v0,zero` -> skip the whole block when the direction is already usable.
    if (::manager::GAMEUTIL_is_yaw_pitch_get_direction(reinterpret_cast<const float*>(out_dir)) == 0) {
        alignas(16) float tmp[4];  // sp+0x10

        vec4f vf7;
        vf7.x = vf7.y = vf7.z = vf7.w = 0.5f;

        vec4f vf5 = load(out_dir);         // 401B9BF4
        vec4f vf6 = load(prevDefaultDir);  // 401B9BF8

        vec4f vf8 = VF00;
        vf8.w = VF00.w - vf7.x;  // 401B9BFC  1.0 - 0.5

        vec4f acc;  // 401B9C00
        acc.x = vf5.x * vf7.x;
        acc.y = vf5.y * vf7.x;
        acc.z = vf5.z * vf7.x;
        vf5.x = acc.x + vf6.x * vf8.w;  // 401B9C04
        vf5.y = acc.y + vf6.y * vf8.w;
        vf5.z = acc.z + vf6.z * vf8.w;
        store(tmp, vf5);  // 401B9C08, all four lanes

        vf5 = load(tmp);            // 401B9C0C
        vec4f sq = vmul(vf5, vf5);  // 401B9C10  vmul.xyz
        // 401B9C14/18/1C -- the three .w-lane multiply-accumulates against vf0.w = 1.0.
        const float lenSq = sq.x + sq.y + sq.z;
        const float q = vrsqrt(VF00.w, lenSq);  // 401B9C20/24
        vf5.x *= q;                             // 401B9C28  vmulq.xyz
        vf5.y *= q;
        vf5.z *= q;
        store(tmp, vf5);  // 401B9C2C

        // 401B9C30/3C.  == 1 keeps the normalized blend; anything else falls back to the
        // camera_work+0x50 vector (the LIKELY delay slot at 401B9C40 is the fallback load).
        if (::manager::GAMEUTIL_is_yaw_pitch_get_direction(tmp) == 1) {
            std::memcpy(out_dir, tmp, 16);  // 401B9C44/48
        } else {
            std::memcpy(out_dir, prevDefaultDir, 16);  // 401B9C40/48
        }
    }

    if (Opt::aimTurnsPlayer() && Opt::aimHold().active) {
        float yaw = 0.0f;
        float pitch = 0.0f;
        ::manager::GAMEUTIL_get_yaw_pitch_by_direction(&yaw, &pitch, reinterpret_cast<const float*>(out_dir));
        const float moved = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(Opt::aimHold().aimYaw, yaw);
        if (Opt::aimHold().armed && (moved > Opt::aimEpsilon || moved < -Opt::aimEpsilon))
            Opt::aimHold().active = false;
        else
            ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<vu0::vec4f*>(out_dir), Opt::aimHold().yaw,
                                                           pitch);
    }

    // 401B9C4C/54  sq v0,80(s2) -- reached from both exits.
    std::memcpy(prevDefaultDir, out_dir, 16);
}

}  // namespace gamecore
