#pragma once
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/geometry/camera_target_params_struct.h"
#include "../../manager/camera/camera_context_struct.h"
#include "game_camera_struct.h"
#include "camera_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include <cstring>  // std::memset / std::memcpy -- DebugUpdateCameraPursueTarget's
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "camera_control_block_struct.h"
// 401061F4 `jal memset` and the 40106200..18 copy
#include "../../kernel/math/vu0_intrinsics.h"  // ::vu0 -- DebugUpdateCameraPursueTarget's COP2 blocks

namespace gamecore {

inline bool DebugGetGlobalDiffWith2ndController(uint8_t* outDiff);

// Exact port of DebugGetCameraWithManual (RETAIL GAMECORE 0x401E47F8)
// UPGRADED: mods -- DebugGetCameraWithManual is hookable
inline void DebugGetCameraWithManual(float* outPos, float* outTarget, const float* basePos, float* ioYaw,
                                     float* ioPitch) {
    AOM_MOD_HOOK(DebugGetCameraWithManual, outPos, outTarget, basePos, ioYaw, ioPitch);
    float buf1[4];  // sp+0x00
    float buf2[4];  // sp+0x10

    const float yaw = ioYaw[0];      // 401e480c
    const float pitch = ioPitch[0];  // 401e4810

    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(buf1), yaw, pitch);

    outPos[0] = basePos[0];
    outPos[1] = basePos[1];
    outPos[2] = basePos[2];
    outPos[3] = basePos[3];

    const bool ctrl2 = DebugGetGlobalDiffWith2ndController(reinterpret_cast<uint8_t*>(buf2));

    const float distXZSq = buf2[0] * buf2[0] + buf2[2] * buf2[2];

    float& accum = debugManualCameraAccum();
    const float& gcTick = gcGlobal()->systemDelta;

    if (0.7999999523162842f < distXZSq) {
        accum = accum + gcTick;  // 401e4890 add.s / 401e4898 swc1
    } else {
        accum = 1.0f;  // 401e48a0..401e48ac
    }

    // 401e48b4..401e48cc  scale = gcTick * 30.0f * accum   (0x41f00000 = 30.0f)
    const float scale = (gcTick * 30.0f) * accum;

    // 401e48d0..401e48dc  vmulbc.xyz.x -- buf2.xyz *= scale, w untouched
    buf2[0] *= scale;
    buf2[1] *= scale;
    buf2[2] *= scale;

    // 401e48e0..401e48ec  vadd.xyz -- outPos.xyz += buf2.xyz, outPos.w untouched
    outPos[0] += buf2[0];
    outPos[1] += buf2[1];
    outPos[2] += buf2[2];

    if (!ctrl2) {
        // 401e48f4/4900: the retail reloc names padManagerData; the decoded 0x400228A0 is
        // the retail stale operand.
        const ::manager::PadManagerChannel* const padManagerData = ::manager::padManagerData();
        const uint8_t rawX = padManagerData[1].state.rightStickX;  // 401e490c lbu v1,4078(v0)
        const uint8_t rawY = padManagerData[1].state.rightStickY;  // 401e4910 lbu a0,4079(v0)

        // 401e4914..401e4954  0x42ff0000 = 127.5f, 0x3f800000 = 1.0f
        float nx = static_cast<float>(rawX) / 127.5f - 1.0f;  // f6
        float ny = static_cast<float>(rawY) / 127.5f - 1.0f;  // f5
        const float r2 = nx * nx + ny * ny;                   // f2

        if (r2 < 0.15999996662139893f) {
            ny = 0.0f;  // 401e4968 mtc1 zero,f5
            nx = 0.0f;  // 401e4970 mov.s f6,f5  (delay slot of the jump to 0x401e4ae8)
        } else {
            const float len = ::vu0::ps2_sqrt(r2);        // 401e4978 sqrt.s f0,f2 (R5900: fd = sqrt(ft))
            const float inv = ::vu0::ps2_div(1.0f, len);  // 401e4984 div.s f1,f4,f0
            const float dy = ny * inv;                    // 401e498c f2
            const float dx = nx * inv;                    // 401e4994 f1
            if (1.0f < len) {
                nx = dx;  // 401e4998
                ny = dy;  // 401e49a0
            } else {
                // 401e49ac..401e49c8  f3 = |dx|, f4 = |dy| (bc1tl, delay nullified when
                // not taken -- so the neg only happens for a negative value).
                float adx = dx;
                if (adx < 0.0f)
                    adx = -adx;
                float ady = dy;
                if (ady < 0.0f)
                    ady = -ady;

                // 401e49d0..401e49e4  0x3ecccccc = 0.39999998f
                const float thrY = ady * 0.3999999761581421f;  // f8
                const float thrX = adx * 0.3999999761581421f;  // f2

                // ---- X axis, 401e49cc..401e4a58 ----
                // The threshold test uses the RAW nx (sign-folded), the ramp uses |dx|.
                const bool xUnder = (nx < 0.0f) ? (-nx < thrX) : (nx < thrX);
                float rx;
                if (xUnder) {
                    rx = 0.0f;  // 401e4a58
                } else {
                    const float g = ::vu0::ps2_div(adx, (adx - thrX));  // 401e4a08 / 401e4a20
                    const float t = (nx < 0.0f) ? ((-nx) - thrX) : (nx - thrX);
                    const float sign = (nx < 0.0f) ? -1.0f : 1.0f;  // f7, 0xbf80 / 0x3f80
                    rx = sign * (t * g);                            // 401e4a4c / 401e4a54
                }

                // ---- Y axis, 401e4a5c..401e4ae4 (same shape, f2 carries the sign) ----
                const bool yUnder = (ny < 0.0f) ? (-ny < thrY) : (ny < thrY);
                float ry;
                if (yUnder) {
                    ry = 0.0f;  // 401e4ae0
                } else {
                    const float g = ::vu0::ps2_div(ady, (ady - thrY));  // 401e4a90 / 401e4aa8
                    const float t = (ny < 0.0f) ? ((-ny) - thrY) : (ny - thrY);
                    const float sign = (ny < 0.0f) ? -1.0f : 1.0f;
                    ry = sign * (t * g);  // 401e4ad4 / 401e4adc
                }

                nx = rx;  // 401e4a68 mov.s f6,f1 (delay slot, always executed)
                ny = ry;  // 401e4ae4 mov.s f5,f0
            }
        }

        // 401e4ae8..401e4b14  sign-preserving square: f2 = nx*|nx|, f4 = ny*|ny|
        const float xSq = (nx < 0.0f) ? (nx * -nx) : (nx * nx);
        const float ySq = (ny < 0.0f) ? (ny * -ny) : (ny * ny);

        // 401e4b18..401e4b54  0x3fc00000 = 1.5f; the two bias cells are the reloc-proven
        // 0x4022E338 / 0x4022E33C, and the tick is gcGlobalVar+0x170 again.
        const float& biasX = debugManualCameraBiasX();
        const float& biasY = debugManualCameraBiasY();

        ioYaw[0] = ioYaw[0] + ((xSq * 1.5f) * gcTick + biasX);  // 401e4b50 / 401e4b54

        const float newPitch = ioPitch[0] + ((-(ySq * 1.5f)) * gcTick + biasY);  // 401e4b6c
        ioPitch[0] = newPitch;                                                   // 401e4b78 (delay slot)

        // 401e4b70..401e4be4  clamp to +/-0x3fc70d21.
        constexpr float kPitchLimit = 1.5550881624221802f;
        bool clamp;
        if (newPitch < 0.0f) {
            clamp = (newPitch <= -kPitchLimit);  // 401e4b88 c.ole.s ; bc1tl -> 0x401e4bbc
        } else {
            clamp = (kPitchLimit <= newPitch);  // 401e4bac c.ole.s ; bc1f  -> end
        }
        if (clamp) {
            // 401e4b90 / 401e4bb8 re-load *ioPitch, 401e4bcc tests its sign.
            const float reread = ioPitch[0];
            ioPitch[0] = (reread < 0.0f) ? -kPitchLimit : kPitchLimit;
        }
    }

    // 401e4be8..401e4bf4  vf5 = outPos, vf6 = buf1, vadd.xyz, sqc2 -> outTarget.
    // The store is a full quadword, so outTarget.w receives outPos.w unchanged.
    outTarget[0] = outPos[0] + buf1[0];
    outTarget[1] = outPos[1] + buf1[1];
    outTarget[2] = outPos[2] + buf1[2];
    outTarget[3] = outPos[3];
}

// get_game_camera_cur_mode -- PREVIEW 0x401CDA58 (retail twin 0x401EBA98; both symbol tables
}  // namespace gamecore
inline int32_t get_game_camera_cur_mode(const char* gameCam);
namespace gamecore {

// Exact port of CAM_is_need_obstacle_avoid_ofst (RETAIL GAMECORE 0x401E1C58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C3000 -- retail game-camera link +0x2C44 and obstacle-avoid word +0x2AC8
// UPGRADED: mods -- CAM_is_need_obstacle_avoid_ofst is hookable
inline int32_t CAM_is_need_obstacle_avoid_ofst(void* cameraObj) {
    AOM_MOD_HOOK(CAM_is_need_obstacle_avoid_ofst, cameraObj);
    int32_t mode = ::get_game_camera_cur_mode(reinterpret_cast<const char*>(cameraObj));

    if (mode != kGameCameraModeNormal) {
        return 0;
    }

    void* subObj = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<::gamecore::GameCamera*>(cameraObj)->ctrl2C44.modeParam));
    int32_t flagA = static_cast<::gamecore::SCameraNormalModeParam*>(subObj)->obstacleAvoidRotEnable;

    if (flagA != mode) {  // mode == 1 here
        return 0;
    }

    // The control block's obstacle-avoid controller, word +0xC.
    int32_t flagB = static_cast<::gamecore::GameCamera*>(cameraObj)->controlBlock.obstacleAvoidCntrl.heightRose;

    return (flagB == flagA) ? mode : 0;
}

// Exact port of CAM_shuffle_lws_base_space_target_boss_interest_axis_X (PREVIEW GAMECORE 0x401c1818)
// UPGRADED: mods -- CAM_shuffle_lws_base_space_target_boss_interest_axis_X is hookable
inline void CAM_shuffle_lws_base_space_target_boss_interest_axis_X() {
    AOM_MOD_HOOK(CAM_shuffle_lws_base_space_target_boss_interest_axis_X);
    float r = ::kernel::iosGetRandom();
    // 401c1844/48: .data 0x4020A8E4, the flag camera_target_visibility.h reads at 401be628.
    bossInterestAxisXFlip() = (r < 0.5f) ? 1 : 0;
}

}  // namespace gamecore  -- closed so the declarations below land at GLOBAL scope; reopened after

namespace manager {
void iosInitKPrintfContext(float x, float y, float colorR, float colorG, float colorB, float colorA, void* ctx,
                           uint32_t alpha, uint32_t dynamics);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402ABC88
void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch);
int32_t GetRayVolumeUncollisionPointForCamera(float* outPoint, const float* startPos, const float* endPos,
                                              const float* refPos, float probeScale, int32_t fwd0,
                                              int32_t userArg);  // 0x402A3170
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);  // 0x402A7D28
extern std::uint32_t MotRootDyn_XZ;                  // sect=0 runtime-linked DATA import
struct CameraContext;
}  // namespace manager

inline uint32_t checkStateForActionFlags(int32_t collResult);

namespace manager {
CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace gamecore {

// Exact port of DebugUpdateCameraPursueTarget (RETAIL GAMECORE 0x40106420)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40105D60 -- retail character-class fields (+0x370, +0x358, +0x438, +0xE38); the two angle reads call iosGetATan2fExact2
// UPGRADED: mods -- DebugUpdateCameraPursueTarget is hookable
// RETURN: void. v0 at `jr ra` is a leftover the sole caller never reads (its `daddu s5,v0,zero` is
// the jal's delay slot). fptodp is the soft-double float->double promotion of a printf vararg, so
// `fptodp(x)` IS `static_cast<double>(x)`.
// STACK ALIASING -- load-bearing, do not "tidy" it into separate arrays.  a0 for
// ClipCollisionDirectCallBack is sp+112 and that callee's hit record spans out+0x00..0x4F, so
// sp+112..sp+191 is ONE 0x50 buffer that the earlier code uses as five separate quadwords.
// After the probe the body reads `lq v0,176(sp)` -- record+0x40, the hit position -- out of the
// slot that held the projected screen point before the call.
inline void DebugUpdateCameraPursueTarget(float* outEye, float* camTargetPos, int32_t camTarget, float* yawInOut,
                                          float* pitchInOut) {
    AOM_MOD_HOOK(DebugUpdateCameraPursueTarget, outEye, camTargetPos, camTarget, yawInOut, pitchInOut);
    using namespace ::vu0;

    // --- absolute cells (PS2 addresses are mapped 1:1) -------------------------------------
    float* const dbgPursueTargetVelocity = ::dbgPursueTargetVelocity();
    float* const dbgPursueFollowPoint = ::dbgPursueFollowPoint();
    float* const dbgPursueSmoothedTarget = ::dbgPursueSmoothedTarget();
    float* const dbgPursueLastTargetPos = ::dbgPursueLastTargetPos();
    float* const dbgPursueLastEyePos = ::dbgPursueLastEyePos();
    float* const dbgPursueEye = ::dbgPursueEye();
    float& dbgPursueFollowRatio = ::dbgPursueFollowRatio();
    int32_t& dbgPursueInterpStep = ::dbgPursueInterpStep();
    const ::manager::PadManagerChannel* const padManagerData = ::manager::padManagerData();

    // --- stack frame (sp-relative offsets kept in the names) --------------------------------
    alignas(16) uint8_t kctx[64] = {};  // sp+0x20..0x5F
    alignas(16) float targetPos[4];     // sp+0x60
    alignas(16) uint8_t rec[0x50];      // sp+0x70 .. sp+0xBF : see STACK ALIASING above
    float* const sp112 = reinterpret_cast<float*>(rec + 0x00);
    float* const sp128 = reinterpret_cast<float*>(rec + 0x10);
    float* const sp144 = reinterpret_cast<float*>(rec + 0x20);  // s3
    float* const clipPos = reinterpret_cast<float*>(rec + 0x30);
    float* const viewPos = reinterpret_cast<float*>(rec + 0x40);
    alignas(16) float eyePos[4];  // sp+0x10

    ::manager::iosInitKPrintfContext(100.0f, 0.0f, 0.5f, 1.0f, 0.5f, 1.0f, kctx, 0, 1);

    const char* const fmtInterpRatio =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strInterpRatioFmt));
    const char* const fmtFollowRatio =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strFollowRatioFmt));
    const char* const fmtOutOfFrame =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strOutOfFrame));
    const char* const fmtTargetMoving =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strTargetMovingFmt));

    // 40105E00..40105E20.  a2 = step*4 + step = step*5, i.e. the ratio in percent.
    bool isCharType4 = false;  // 40105E20 delay slot
    ::manager::kprintfContext(kctx, fmtInterpRatio, dbgPursueInterpStep * 5);

    // 40105E24..40105E84.  padManagerData word 0 is the button bitfield.
    float eyeDistance = 5.0f;  // 40105E30  0x40A00000
    const uint32_t pad = padManagerData->state.held;
    if ((pad & ::kernel::kIosPadUp) != 0) {  // 40105E3C
        dbgPursueInterpStep = dbgPursueInterpStep + 1;
    }
    int32_t step;
    if ((pad & ::kernel::kIosPadDown) != 0) {  // 40105E54
        dbgPursueInterpStep = dbgPursueInterpStep - 1;
        step = dbgPursueInterpStep;
    } else {
        step = dbgPursueInterpStep;  // 40105E58 delay slot
    }
    if (step < 0)
        step = 0;                                   // 40105E70/74 movn
    dbgPursueInterpStep = (step < 15) ? step : 14;  // 40105E78/7C/84

    // 40105E88..40105EE8.  Both sticks are unsigned bytes centred on 127.5.
    float stickY = 0.0f;                                                                 // 40105D7C
    if ((pad & 1) == 0) {                                                                // 40105E80
        stickY = static_cast<float>(padManagerData->state.rightStickY) / 127.5f - 1.0f;  // 40105E88..EA8
    }
    const float stickXRaw = static_cast<float>(padManagerData->state.rightStickX) / 127.5f - 1.0f;
    float stickX = -stickXRaw;                             // 40105EE0
    const float mag2 = stickX * stickX + stickY * stickY;  // 40105EE4/E8

    if (mag2 < 0x1.47ae1p-3f) {  // 40105EEC  0x3E23D708 = 0.15999997
        stickY = 0.0f;           // 40105EF8
        stickX = 0.0f;           // 40105F00 delay slot
    } else {
        const float len = ::vu0::ps2_sqrt(mag2);      // 40105F08 sqrt.s
        const float inv = ::vu0::ps2_div(1.0f, len);  // 40105F14
        const float nx = stickX * inv;                // 40105F24 delay slot
        const float ny = stickY * inv;                // 40105F1C
        if (1.0f < len) {                             // 40105F18/20
            stickX = nx;                              // 40105F28
            stickY = ny;                              // 40105F30 delay slot
        } else {
            // 40105F38..4010606C: a square dead-zone remap.  The bc1tl pairs annul their delay
            // slots when not taken, so each `neg` only runs for a negative value.
            float adx = nx;
            if (adx < 0.0f)
                adx = -adx;  // 40105F3C..44
            float ady = ny;
            if (ady < 0.0f)
                ady = -ady;                 // 40105F4C..54
            const float thrY = ady * 0.4f;  // 40105F68  0x3ECCCCCD = 0.40000001
            const float thrX = adx * 0.4f;  // 40105F70 delay slot

            // X.  The threshold test reads the RAW value sign-folded (f6 == -f21), the ramp
            // reads |nx| -- 40105F58 selects between `c.olt.s f6,f2` and `c.olt.s f21,f2`.
            float rx;
            const bool xUnder = (stickX < 0.0f) ? (stickXRaw < thrX) : (stickX < thrX);
            if (xUnder) {
                rx = 0.0f;  // 40105FE0
            } else {
                const float g = ::vu0::ps2_div(adx, (adx - thrX));     // 40105FA8
                const float sgn = (stickX < 0.0f) ? -1.0f : 1.0f;      // 40105F98 / 40105FB8
                const float base = (stickX < 0.0f) ? (-stickX - thrX)  // 40105FD0
                                                   : (stickX - thrX);  // 40105FC8
                rx = sgn * (base * g);                                 // 40105FD4/DC
            }
            stickX = rx;  // 40105FF0 delay slot

            // Y -- the same shape, 40105FE4..4010606C.
            float ry;
            const bool yUnder = (stickY < 0.0f) ? (-stickY < thrY) : (stickY < thrY);
            if (yUnder) {
                ry = 0.0f;  // 40106068
            } else {
                const float g2 = ::vu0::ps2_div(ady, (ady - thrY));     // 40106030
                const float sgn2 = (stickY < 0.0f) ? -1.0f : 1.0f;      // 40106020 / 40106040
                const float base2 = (stickY < 0.0f) ? (-stickY - thrY)  // 40106058
                                                    : (stickY - thrY);  // 40106050
                ry = sgn2 * (base2 * g2);                               // 4010605C/64
            }
            stickY = ry;  // 4010606C
        }
    }

    // 40106070..401060B4: square the stick with sign, then scale by 1.5.
    const float sqx = (stickX < 0.0f) ? (stickX * -stickX) : (stickX * stickX);  // 40106078..84
    const float sqy = (stickY < 0.0f) ? (stickY * -stickY) : (stickY * stickY);  // 40106090..9C
    stickY = sqy * 1.5f;                                                         // 401060AC  0x3FC00000
    stickX = sqx * 1.5f;                                                         // 401060B4 delay slot

    // 401060B0..401060E0: the eye distance defaults to 5.0 and is replaced by the layout's own
    // value when that is positive.  The dereference is unconditional in the binary too -- the
    // null guard on the layout class does not arrive until 40106134.
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)));  // 401060B0
    const int32_t attr = static_cast<const int32_t>(layout->cameraTargetParams.addr);                    // 401060B8
    if (0.0f < ::kernel::ps2mem::ps2ptr<const ::manager::CameraTargetParams>(static_cast<uint32_t>(attr))
                   ->cameraEyeDistance) {  // 401060C4
        ::manager::LayoutClass* const layout2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)));  // 401060D0
        const int32_t attr2 = static_cast<const int32_t>(layout2->cameraTargetParams.addr);
        eyeDistance = ::kernel::ps2mem::ps2ptr<const ::manager::CameraTargetParams>(static_cast<uint32_t>(attr2))
                          ->cameraEyeDistance;  // 401060DC
    }

    int32_t charaClassAddr = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)))));  // 401060E4 / 401060F4
    ::manager::CharacterClass* s4Obj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charaClassAddr));
    int32_t sp204 = camTarget;  // 401060E8 delay slot
    uint8_t* const targetLayout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget))));  // 401060F0 / 401060F8
    ::manager::LayoutClass* const s1Obj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(targetLayout));
    uint8_t* s2 = targetLayout;  // 40106108 delay slot

    if (s1Obj->hasGeometryPointer != 0) {                                                   // 40106100
        const int32_t geoA = ::manager::GetGeometryPointerObject(&s1Obj->geometryPointer);  // 4010610C
        ::manager::CharacterClass* const ccA =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoA)));  // 40106114
        if (ccA != 0) {                                                                                    // 4010611C
            isCharType4 = ccA->characterType == ::manager::kCharacterTypeColossus;
        }
    }

    if (targetLayout != 0) {  // 40106134
        // 4010613C..4010616C: cell.xyz = cell.xyz*0.95 + (layout+0x30).xyz*(1.0-0.95).
        // vf0.w is 1.0f, so the `vsubbc.w.x vf8,vf0,vf7` really is (1 - 0.95).
        {
            const vec4f vf7 = qmtc2(0.94999999f);  // 0x3F733333
            const vec4f vf8 = vsubbc_x(VF00, vf7);
            const vec4f vf5 = load(dbgPursueTargetVelocity);
            const vec4f vf6 = load(s1Obj->velocity);
            store(dbgPursueTargetVelocity, vmaddbc_xyz_w(vmulbc_xyz_x(vf5, vf7), vf6, vf8));
        }

        // 40106170..401062D8: pick the point the camera follows.
        bool loadQuad = false;  // the 401062B8/401062BC `lq v0,0(v1)` path
        int32_t quadSrc = 0;
        if (s1Obj->hasGeometryPointer == 0) {
            quadSrc = static_cast<const int32_t>(s1Obj->posPtr.addr);
            loadQuad = true;
        } else {
            const int32_t geoB = ::manager::GetGeometryPointerObject(&s1Obj->geometryPointer);  // 4010617C
            const int32_t ccB = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoB)))));  // 40106188
            ::manager::CharacterClass* const ccBObj =
                ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccB));
            if (ccB != 0 && ccBObj->characterType == ::manager::kCharacterTypeHorse) {
                charaClassAddr = ccB;
                s4Obj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                    static_cast<std::uint32_t>(charaClassAddr));                     // 401061A8
                sp204 = geoB;                                                        // 401061AC
                s2 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ccB));  // 401061B0
            }
            const ::manager::LayoutClass* const s2Layout = reinterpret_cast<const ::manager::LayoutClass*>(s2);
            if (s2Layout->hasGeometryPointer == 0) {                          // 401061B4
                quadSrc = static_cast<const int32_t>(s2Layout->posPtr.addr);  // 401062B8
                loadQuad = true;
            } else {
                ::manager::GetGeometryPointerPosition(
                    targetPos,
                    ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                        reinterpret_cast<uintptr_t>(&s2Layout->geometryPointer)));              // 401061C8
                if (charaClassAddr != 0) {                                                      // 401061D0
                    if (s4Obj->motRootDyn != static_cast<int32_t>(::manager::MotRootDyn_XZ)) {  // 401061E0
                        quadSrc = static_cast<const int32_t>(s1Obj->posPtr.addr);
                        loadQuad = true;
                    } else {
                        // 401061E8..40106218: build (0, height, 0, 0) at sp+112 exactly the way
                        // the binary does -- memset the quad at sp+128, plant the height at
                        // sp+132, then copy it down in two 64-bit halves.
                        std::memset(sp128, 0, 16);  // 401061F4
                        const int32_t motRes = s4Obj->skeleton;
                        const float height =
                            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<uint32_t>(motRes))
                                ->rootOffset[1];
                        std::memcpy(&sp112[2], &sp128[2], 8);  // 40106200 ld / 4010620C sd
                        sp128[1] = height;                     // 40106210 swc1 f0,132(sp)
                        std::memcpy(&sp112[0], &sp128[0], 8);  // 40106214 ld / 40106218 sd

                        const int32_t quatPtr = static_cast<const int32_t>(s2Layout->quatPtr.addr);
                        const vec4f vf8i = load(sp112);               // 40106220
                        const vec4f vf12 = vaddbc_xyz_w(VF00, VF00);  // 40106224
                        const vec4f quatv = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(quatPtr)));
                        vec4f vf14{}, vf15{}, vf16{};
                        vf14.w = VF00.x;
                        vf15.w = VF00.x;
                        vf16.w = VF00.x;                                    // 4010622C/30/34
                        vec4f acc = vopmula(quatv, vf12);                   // 40106238
                        const vec4f vf11 = {acc.x, acc.y, acc.z, quatv.w};  // 4010623C
                        const vec4f vf10 = vmadd_xyz(acc, vf11, vf12);      // 40106240
                        const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, vf11.w};  // 40106244
                        acc = vopmula(vf11, vf10);                                                       // 40106248
                        vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w,
                                vf15.w};  // 4010624C
                        vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w,
                                vf16.w};            // 40106250
                        acc = vopmula(vf13, vf12);  // 40106254
                        vec4f vf17 = {acc.x + vf13.x * vf12.x, acc.y + vf13.y * vf12.y, acc.z + vf13.z * vf12.z,
                                      vf13.w};                                               // 40106258
                        acc = vopmula(vf15, vf12);                                           // 4010625C
                        vf15 = {acc.x, acc.y, acc.z, vf15.w};                                // 40106260
                        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // 40106264
                        vf17 = vmove_yz(vf17, vf14);                                         // 40106268
                        vf14 = vmove_y(vf14, vf16);                                          // 4010626C
                        vf16 = vmove_y(vf16, vf15);                                          // 40106270
                        vf15 = vmove_y(vf15, vf17);                                          // 40106274
                        vf14 = vmove_z(vf14, vf15);                                          // 40106278
                        vf15 = vmove_z(vf15, vf16);                                          // 4010627C
                        vf16 = vmove_z(vf16, vf17);                                          // 40106280
                        acc = vmulabc_x(vf14, vf8i);                                         // 40106284
                        acc = vmaddabc_y(acc, vf15, vf8i);                                   // 40106288
                        acc = vmaddabc_z(acc, vf16, vf8i);                                   // 4010628C
                        store(sp112, vmaddbc_w(acc, VF00, vf8i));                            // 40106290/94
                        store(targetPos, vadd_xyz(load(targetPos), load(sp112)));            // 4010629C..A8
                    }
                }
            }
        }
        if (loadQuad) {
            const vec4f q = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(quadSrc)));
            store(targetPos, q);  // 401062C0 lq / 401062C8 sq
        }

        // 401062D8..40106330: snap the follow point when it has drifted more than 5 units.
        {
            const vec4f d = vsub(load(dbgPursueFollowPoint), load(targetPos));  // 401062E8
            const vec4f dsq = {d.x * d.x, d.y * d.y, d.z * d.z, d.w};           // 401062EC
            float distSq = dsq.x + dsq.y;                                       // 401062F0
            distSq += dsq.z;                                                    // 401062F4
            if (25.0f < distSq) {                                               // 40106308  0x41C80000
                const vec4f q = load(targetPos);                                // 40106314
                store(dbgPursueEye, q);                                         // 40106328
                dbgPursueFollowRatio = 1.0f;                                    // 4010632C
                store(dbgPursueFollowPoint, q);                                 // 40106330
            }
        }

        // 40106334..40106384: follow point += velocity * frameStep, then the delta to the
        // current position.
        const float frameStep = gcGlobal()->gameDelta;
        store(sp128, vmulbc_xyz_x(load(dbgPursueTargetVelocity), qmtc2(frameStep)));  // 40106358/5C
        store(sp112, vadd_xyz(load(dbgPursueFollowPoint), load(sp128)));              // 40106368/6C
        {
            const vec4f a = load(sp112);
            const vec4f b = load(targetPos);
            store(sp144, {a.x - b.x, a.y - b.y, a.z - b.z, a.w});  // 40106380/84
        }

        // 40106388..401063F8: blend the follow point toward the target, faster when far.
        {
            const vec4f s = load(sp144);
            const float len = vsqrt(dot3(s, s));                 // 4010638C..A4
            const float t = (1.0f < len) ? 0.29999998f           // 0x3E999999
                                         : (len * 0.29999998f);  // 401063C0..D8
            const vec4f vf7 = qmtc2(t);
            const vec4f vf8 = vsubbc_x(VF00, vf7);                                              // 401063EC
            store(sp112, vmaddbc_xyz_w(vmulbc_xyz_x(load(targetPos), vf7), load(sp112), vf8));  // 401063F0..F8
        }

        // 401063FC..40106478: publish the follow point, then project it to screen space through
        // the camera context's two matrices (+0x1A0 then +0xC0).
        store(dbgPursueFollowPoint, load(sp112));                                            // 401063FC/40C
        dbgPursueFollowPoint[3] = 1.0f;                                                      // 40106414
        const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();  // 40106410
        {
            const uint8_t* const m = reinterpret_cast<const uint8_t*>(camCtx->viewMatrix);
            store(viewPos, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48),
                                         load(targetPos)));  // 40106438..48
        }
        {
            const uint8_t* const m = reinterpret_cast<const uint8_t*>(camCtx->matrixC0);
            store(clipPos, mat4_mul_vec4(load(m), load(m + 16), load(m + 32), load(m + 48),
                                         load(viewPos)));  // 40106468..78
        }

        // 4010647C..401064D8: distance in screen space from (2048, 2048).
        const float projW = clipPos[3];
        float px = ::vu0::ps2_div(clipPos[0], projW) - 2048.0f;  // 4010647C  0x45000000
        if (px < 0.0f)
            px = -px;  // 401064A4/A8
        float py = ::vu0::ps2_div(clipPos[1], projW) - 2048.0f;
        if (py < 0.0f)
            py = -py;                                                 // 401064C4/C8
        const float screenDist = ::vu0::ps2_sqrt(px * px + py * py);  // 401064CC..D8

        // 401064DC..40106504: blend the smoothed follow point toward the raw one.
        {
            const vec4f vf7 = qmtc2(dbgPursueFollowRatio);
            const vec4f vf8 = vsubbc_x(VF00, vf7);  // 401064F8
            store(dbgPursueSmoothedTarget, vmaddbc_xyz_w(vmulbc_xyz_x(load(dbgPursueFollowPoint), vf7),
                                                         load(dbgPursueSmoothedTarget), vf8));  // 401064FC..504
        }

        // 40106508..40106560: "target is off screen" -- too far from the centre, or outside
        // [0.1, 1.1] of the eye distance in view depth.
        bool offScreen;
        if (30.0f < screenDist) {  // 40106510  0x41F00000
            offScreen = true;      // 40106558
        } else {
            offScreen = false;                                // 40106518
            const float viewZ = viewPos[2];                   // 40106528
            if (eyeDistance * 0x1.199998p+0f < viewZ) {       // 40106530  0x3F8CCCCC
                offScreen = true;                             // 40106538
            } else if (viewZ < eyeDistance * 0.099999994f) {  // 4010654C  0x3DCCCCCC
                offScreen = true;                             // 40106558
            }
        }

        // 40106560..40106590: "target is moving" -- |low-passed velocity|^2 over 0.25.
        float velLenSq;
        {
            const vec4f v = load(dbgPursueTargetVelocity);
            const vec4f sq = {v.x * v.x, v.y * v.y, v.z * v.z, v.w};  // 40106568
            velLenSq = sq.x + sq.y;                                   // 4010656C
            velLenSq += sq.z;                                         // 40106570
        }
        const bool s2moving = 0.25f < velLenSq;  // 40106584  0x3E800000

        // 40106594..40106608: the debug overlay.
        ::kernel::iosDlPushLayer(23);  // 40106598
        ::manager::kprintfContext(kctx, fmtFollowRatio,
                                  static_cast<double>(dbgPursueFollowRatio));  // 401065A4/BC
        if (offScreen) {                                                       // 401065C4
            ::manager::kprintfContext(kctx, fmtOutOfFrame);                    // 401065D4
        }
        if (s2moving) {  // 401065DC
            ::manager::kprintfContext(kctx, fmtTargetMoving,
                                      static_cast<double>(::vu0::ps2_sqrt(velLenSq)));  // 401065E4/E8/600
        }
        ::kernel::iosDlPopLayer();  // 40106608

        // 40106610..40106658: drive the follow blend toward 1 while the target is off screen or
        // moving, back toward 0 otherwise; clamped either way by the shared bc1tl at 40106654.
        if (offScreen || s2moving) {                           // 40106610/18
            const float v = dbgPursueFollowRatio + frameStep;  // 40106630
            dbgPursueFollowRatio = v;                          // 4010663C
            if (1.0f < v)
                dbgPursueFollowRatio = 1.0f;  // 40106634/58
        } else {
            const float v = dbgPursueFollowRatio - frameStep;  // 40106648
            dbgPursueFollowRatio = v;                          // 40106650
            if (v < 0.0f)
                dbgPursueFollowRatio = 0.0f;  // 4010664C/58
        }
    }

    // 40106668..40106678 -- also the s1 == 0 entry point.
    store(camTargetPos, load(dbgPursueSmoothedTarget));  // 40106674/78

    const float negEyeDist = -eyeDistance;  // 40106688 / 401066D8
    if (isCharType4) {                      // 40106680
        // 40106690..401066C8: seed the probe start from the current yaw/pitch.
        ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(sp112), *yawInOut,
                                                       *pitchInOut);            // 40106698
        store(sp112, vmulbc_xyz_x(load(sp112), qmtc2(negEyeDist)));             // 401066AC/B0
        store(dbgPursueLastEyePos, vadd_xyz(load(camTargetPos), load(sp112)));  // 401066C4/C8
    }

    // 401066E4..40106718.  t0 = gcGlobalVar + 0x2A8 (the layout-list params word), t1 = sp+204.
    ::manager::GetRayVolumeUncollisionPointForCamera(
        sp128,                                                                                     // a0
        dbgPursueLastEyePos,                                                                       // a1
        targetPos,                                                                                 // a2
        dbgPursueLastTargetPos,                                                                    // a3
        0.19999999f,                                                                               // f12  0x3E4CCCCC
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraMoveColiGroup)),  // t0
        sp204);                                                                                    // t1

    // 4010671C..4010676C: yaw/pitch of the vector from the probe result back to the target.
    {
        const vec4f a = load(camTargetPos);
        const vec4f b = load(sp128);
        store(sp144, {a.x - b.x, a.y - b.y, a.z - b.z, a.w});  // 40106728/2C
    }
    *yawInOut = ::kernel::iosGetATan2fExact2(sp144[0], sp144[2]);
    const float horiz = ::vu0::ps2_sqrt(sp144[0] * sp144[0] + sp144[2] * sp144[2]);  // 40106744..58
    *pitchInOut = ::kernel::iosGetATan2fExact2(sp144[1], horiz);

    // 40106770..40106810: integrate the stick, then clamp the pitch to +-1.5550884 rad.
    const float frameDelta = gcGlobal()->systemDelta;
    *yawInOut = *yawInOut + stickX * frameDelta;                       // 40106778..84
    const float newPitch = *pitchInOut + stickY * frameDelta;          // 40106790/94
    *pitchInOut = newPitch;                                            // 401067A0
    const float kPitchLimit = 0x1.8e1a42p+0f;                          // 0x3FC70D21 / 0xBFC70D21
    if ((newPitch < 0.0f) ? (newPitch <= -kPitchLimit)                 // 401067B0
                          : (kPitchLimit <= newPitch)) {               // 401067D4
        *pitchInOut = (newPitch < 0.0f) ? -kPitchLimit : kPitchLimit;  // 401067FC / 4010680C
    }

    // 40106814..4010686C: eye = target + normalize(dir(yaw,pitch)) * -eyeDistance.
    ::manager::GAMEUTIL_get_direction_by_yaw_pitch(reinterpret_cast<::vu0::vec4f*>(sp144), *yawInOut,
                                                   *pitchInOut);  // 4010681C
    {
        const vec4f v = load(sp144);
        store(sp144, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));  // 40106828..44
    }
    store(sp144, vmulbc_xyz_x(load(sp144), qmtc2(negEyeDist)));  // 40106854/58
    store(eyePos, vadd_xyz(load(camTargetPos), load(sp144)));    // 40106868/6C

    if (charaClassAddr != 0) {  // 40106870
        // 40106874..401068B4: sweep the eye against the world.  a3 is the layout-list entry for
        // this character's type, t3 the record callback at 0x40107500, everything else zero.
        const int16_t objType = s4Obj->characterType;
        const int32_t typeTable = s4Obj->characterTypeGroups;
        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(rec),                                           // a0 = sp+112
            camTargetPos,                                                              // a1
            eyePos,                                                                    // a2
            typeTable + objType * 4,                                                   // a3
            nullptr, nullptr, nullptr,                                                 // t0/t1/t2
            reinterpret_cast<int32_t (*)(void*, void*)>(&::checkStateForActionFlags),  // t3
            nullptr);                                                                  // 0(sp)
        if (hit != 0) {                                                                // 401068AC
            store(eyePos, load(viewPos));                                              // 401068B0 lq / 401068B4 sq
        }

        // 401068B8..4010691C: publish, then lerp the eye by the interp-ratio step and hand the
        // result to the caller.
        const vec4f eyeQ = load(eyePos);                                         // 401068BC
        const vec4f followQ = load(targetPos);                                   // 401068C8
        const float t = static_cast<float>(dbgPursueInterpStep) * 0.049999997f;  // 401068C0..F0
        store(dbgPursueLastTargetPos, followQ);                                  // 401068E4
        store(dbgPursueLastEyePos, eyeQ);                                        // 401068EC
        {
            const vec4f vf7 = qmtc2(t);
            const vec4f vf8 = vsubbc_x(VF00, vf7);  // 40106904
            store(dbgPursueEye,
                  vmaddbc_xyz_w(vmulbc_xyz_x(load(dbgPursueEye), vf7), load(eyePos), vf8));  // 40106908..10
        }
        store(outEye, load(dbgPursueEye));  // 40106914/1C
    }
}

// Exact port of DebugGetCameraWithPursue2 (PREVIEW GAMECORE 0x401075A8)
// UPGRADED: mods -- DebugGetCameraWithPursue2 is hookable
inline void DebugGetCameraWithPursue2(float* out1, float* out2, int32_t camTarget, float* param4, float* param5) {
    AOM_MOD_HOOK(DebugGetCameraWithPursue2, out1, out2, camTarget, param4, param5);
    if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget))) == 0) {
        ::manager::LayoutClass* layoutObj =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camTarget)));
        const float* pos = ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layoutObj->posPtr.addr));
        for (int i = 0; i < 4; ++i) {
            out2[i] = pos[i];
            out1[i] = pos[i];
        }
        out1[2] = out1[2] + 5.0f;
    } else {
        // 401075ec.  NOT a dead read: its v0 is what the delay slot at 40107610 captures.
        const uint64_t startCount = ::kernel::platform::iosGetTCountExtension();

        // 4010760c.  DebugUpdateCameraPursueTarget is `void`; the caller's a0..a3,t0 pass straight through.
        // param4/param5 are the yaw and pitch cells DebugUpdateCameraPursueTarget reads and writes
        // (`lwc1 f12,0(a3)` / `swc1 f0,0(s7)`).
        DebugUpdateCameraPursueTarget(out1, out2, camTarget, param4, param5);

        int32_t& counter = dbgPursueTimingSampleCount();
        float& accum = dbgPursueTimingAccum();
        const int32_t old = counter;
        counter = old + 1;
        if (old >= 11) {
            counter = 0;
            accum = 0.0f;
        }

        const uint64_t endCount = ::kernel::platform::iosGetTCountExtension();
        const float dt =
            ::kernel::iosGetSecondFromTCount(static_cast<int64_t>(endCount) - static_cast<int64_t>(startCount));
        accum = accum + dt * 60.0f * 100.0f;
    }
}
}  // namespace gamecore
