#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../camera/camera_control_block_struct.h"

namespace gamecore {

struct StatusManager;
int32_t getCurStatus(const StatusManager& sm);
void GAMEUTIL_doit_status_manager(float dt, StatusManager& sm, int32_t newStatus, int forceReset);

// Exact port of checkTargetingAngleStatus (RETAIL GAMECORE 0x401DB670)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BD158 -- the -40 degree limit is 0xBF32B8C2, one ulp from preview
// UPGRADED: mods -- checkTargetingAngleStatus is hookable
// Checks status conditions, angle threshold, and dot product sign.
// Sets status via GAMEUTIL_doit_status_manager based on checks.
//
// UNRECOVERABLE: f12 (dt) is a genuine 6th argument -- 401bd1a4 `mov.s f20,f12`
// captures the INCOMING f12 before anything else touches it, f20 is untouched
// for the rest of the function (only spilled/reloaded around the call at
// 401bd198/401bd278, a callee-saved register), and it feeds the third jal's f12
// unmodified at 401bd254. The PS2 EABI draws GPR (a0..t0) and FP (dt)
// arguments from independent pools, so dt's ordering relative to the five GPR
// parameters cannot be recovered from the disassembly. CHOICE: appended as a
// trailing parameter so the five GPR parameters keep their a0..t0
// bindings; tie-breaker: nothing calls this function today (gamecore_active.h:637
// activated it as dead code), so no existing call site constrains the choice.
inline void checkTargetingAngleStatus(uint32_t targetApproach, void* cameraWork, uint8_t* gameCam, void* cameraman,
                                      void* unreadT0, float dt) {
    AOM_MOD_HOOK(checkTargetingAngleStatus, targetApproach, cameraWork, gameCam, cameraman, unreadT0, dt);
    ::gamecore::StatusManager* const statusMgrObj = ::kernel::ps2mem::ps2ptr<::gamecore::StatusManager>(targetApproach);
    ::gamecore::CameraControlBlock* const cameraWorkObj = reinterpret_cast<::gamecore::CameraControlBlock*>(cameraWork);
    using namespace vu0;

    float stack_b0[12];  // 48 bytes
    float stack_80[4];
    float stack_70[4];

    float* camPos;

    int64_t rayResult = ::act_approach_judge_ray_check_camera_target_approach(
        stack_b0, stack_80, stack_70, ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(targetApproach)),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraWork)), cameraman);
    uint64_t newStatus = 0;

    if (rayResult == 0) {
        // 401bd1b0: a0 = s0 = the incoming a0 (targetApproach), NOT cameraWork.
        const int64_t curStatus = ::gamecore::getCurStatus(*statusMgrObj);
        // 401bd1c4 (branch delay slot, unconditional): a1 = s4 + 0x60 = cameraWork + 0x60.
        camPos = &cameraWorkObj->camData[0].position[0];

        newStatus = [&]() -> uint64_t {
            if (curStatus != 1) {
                float angle = cameraWorkObj->camData[0].pitch;
                if (angle <= ::vu0::detail_vu0::bitsToFloat(0xBF32B8C2u)) {
                    return 1;
                }

                // VU0: Compute two vectors and their dot product
                vec4f pos = load(camPos);
                vec4f v80 = load(stack_80);
                vec4f diff1 = vsub(pos, v80);

                vec4f v70 = load(stack_70);
                vec4f diff2 = vsub(pos, v70);

                // Zero out w components
                float stack_50[4];
                float stack_60[4];
                store(stack_60, diff1);
                store(stack_50, diff2);
                stack_60[1] = 0.0f;
                stack_50[1] = 0.0f;

                // Reload and compute dot product
                vec4f v60 = load(stack_60);
                vec4f v50 = load(stack_50);
                vec4f prod = vmul(v60, v50);

                // Sum components: vaddabc + vmaddabc + vmaddbc pattern
                // This sums x, y, z components into one scalar
                float dotResult = prod.x + prod.y + prod.z;

                if (dotResult > 0.0f) {
                    return 0;
                }
            }
            return 1;
        }();
    }
    // 401bd258: GAMEUTIL_doit_status_manager(dt=f12(=f20, the incoming dt forwarded unmodified),
    // sm=a0(=s0=targetApproach), newStatus=a1(=s3=newStatus), forceReset=a2(=0, hardcoded in the jal's
    // delay slot `daddu a2,zero,zero`).
    ::gamecore::GAMEUTIL_doit_status_manager(dt, *statusMgrObj, static_cast<int32_t>(newStatus), 0);
}

// Exact port of isTargetLostAngleOverLimit (PREVIEW GAMECORE 0x401BD570)
// Name invented: not in the binary
// UPGRADED: mods -- isTargetLostAngleOverLimit is hookable
//   Checks if field at offset 0 equals 2, and if so, checks if the float at offset 36
//   is greater than -1.05 (approximately -60 degrees). Returns 1 if both conditions true, 0 otherwise.
inline int32_t isTargetLostAngleOverLimit(uintptr_t obj) {
    AOM_MOD_HOOK(isTargetLostAngleOverLimit, obj);
    uint32_t v0;
    uint32_t v1;

    v0 = static_cast<uint32_t>(reinterpret_cast<::gamecore::CameraTargetLostAngle*>(obj)->attr);
    v1 = 2;
    if (v0 != v1) {
        v0 = 0;
    } else {
        v0 = 0;  // delay slot always executes
        float pitch = reinterpret_cast<::gamecore::CameraTargetLostAngle*>(obj)->pitch;

        // Build constant -1.05 (approximately)
        uint32_t at = 0xBF86;
        at = (at << 16) | 0x0A91;  // at = 0xBF860A91
        float lostPitchLimit = *reinterpret_cast<float*>(&at);

        if (pitch <= lostPitchLimit) {
            v0 = 1;  // delay slot
        } else {
            v0 = 0;
        }
    }
    return static_cast<int32_t>(v0);
}

}  // namespace gamecore
