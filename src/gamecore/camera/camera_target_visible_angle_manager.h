#pragma once

#include "camera_decls.h"
#include "camera_control_block_struct.h"
#include "camera_target_approach_struct.h"

namespace gamecore {
// Exact port of begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager (RETAIL GAMECORE 0x401DC2A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401BDD88 -- the reference yaw is at +0xA94
// (GAMECORE 0x401BDD88 .. 0x401BDFAC, 138 instructions).
// UPGRADED: mods -- begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager is hookable
// UNRECOVERABLE: the two floats' POSITION relative to the four pointers.  EABI draws GPR and FP
// argument registers from independent pools, so (float,float,ptr,ptr,ptr,ptr) and
// (ptr,ptr,ptr,ptr,float,float) compile to byte-identical PS2 code.  CHOICE: floats first, which
// is this function's own pre-existing spelling and what its sibling isCandidateWithinExclusionZone
// already uses.  The pools are NOT independent on x64, so any future change moves every call site.
// RETURN int32_t: 0 only via 0x401BDF70 (`daddu v0,zero,zero`, reached from the `bltz` at
// 0x401BDE08), and 1 on both success paths.
//
// THE CANDIDATE ARRAY IS THE STACK FRAME'S FIRST 0x50 BYTES: a1 = sp at 0x401BDDF0 / 0x401BDDFC
// and every index is `sll v0,idx,2 / addu sp,v0 / lw` -- twenty 4-byte PS2 pointers -- while the
// count lives at sp+0x50 (a0 = sp+80 at 0x401BDD90, zeroed at 0x401BDDD8).
//
// BRANCH KINDS that carry the logic:
//   0x401BDE14 `beq a0,s7` is PLAIN, so its delay slot `daddu s1,v0,zero` ALWAYS runs -- the
//     selected index is captured before the count==1 shortcut.
//   0x401BDE38 `bne s0,s2` is PLAIN and its delay slot `sll v1,s1,2` ALWAYS runs, which is why
//     the prev!=next arm still has &candidates[sel] in v1 after s1 has been overwritten.
//   0x401BDEC8 `beq v0,s7` jumps to 0x401BDF0C, ONE INSTRUCTION PAST 0x401BDF08, because its own
//     always-run delay slot already performed that `sll v0,s1,2`.
//   0x401BDF00 `bc1fl` is LIKELY: `daddu s1,s2,zero` runs only when diffPrev is NOT less than
//     diffNext, i.e. the neighbour with the smaller yaw difference wins.
//   0x401BDF2C `bnel v0,a0` is LIKELY: its `lw v1,0(s0)` delay slot loads the chosen candidate
//     only on the arm that needs it.
inline int32_t begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager(float yawIn, float pitchIn,
                                                                                  float* yawOut, float* pitchOut,
                                                                                  std::uint8_t* visAngleMgr,
                                                                                  std::uint8_t* gameCam) {
    AOM_MOD_HOOK(begin_and_update_get_yaw_pitch_camera_target_visible_angle_manager, yawIn, pitchIn, yawOut, pitchOut,
                 visAngleMgr, gameCam);
    ::gamecore::CameraControlBlock* const gameCamObj = reinterpret_cast<::gamecore::CameraControlBlock*>(gameCam);
    // The reference yaw the neighbour tests are measured from.
    const float refYaw = gameCamObj->defaultAngle.visibleYawCntrl.currentAngle;
    *yawOut = yawIn;      // 401bdde4 swc1 f21,0(v0)
    *pitchOut = pitchIn;  // 401bdde8 swc1 f22,0(a1)

    std::int32_t count = 0;        // 401bddd8 sw zero,80(sp)
    std::uint8_t* candidates[20];  // sp+0x00..0x4F

    collectActiveEntriesByFlag(&count, candidates, visAngleMgr);  // 401bddec
    int32_t sel = selectNearestCameraCandidate(count, candidates, reinterpret_cast<uintptr_t>(visAngleMgr),
                                               reinterpret_cast<uintptr_t>(gameCam));  // 401bde00
    if (sel < 0) {
        return 0;  // 401bde08 -> 401bdf70
    }

    if (count != 1) {            // 401bde14
        int32_t prev = sel - 1;  // 401bde1c
        int32_t next = sel + 1;  // 401bde20
        if (!(next < count))
            next = 0;  // 401bde30 movz
        if (prev < 0)
            prev = count - 1;  // 401bde34 movn

        const std::uint8_t* const cSel = candidates[sel];
        const std::uint8_t* const cPrev = candidates[prev];
        const std::uint8_t* const cNext = candidates[next];
        const float ySel = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(cSel)->yaw;
        const float yPrev = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(cPrev)->yaw;
        const float yNext = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(cNext)->yaw;

        if (prev == next) {
            // 401bde40..401bde70 -- exactly two candidates, so both neighbours are the same one.
            const int32_t between = ::manager::GAMEUTIL_is_between_yaw_and_yaw(refYaw, ySel,
                                                                               yNext);  // 401bde60
            // 401bde68 `xori v0,v0,1` then 401bde70 `movn s1,s2,v0`: take the neighbour when the
            // reference yaw is NOT between the two.
            if ((between ^ 1) != 0)
                sel = next;
        } else {
            sel = next;                                                                                  // 401bde78
            if (::manager::GAMEUTIL_is_between_yaw_and_yaw(refYaw, ySel, yPrev) != 1) {                  // 401bde98
                sel = prev;                                                                              // 401bdeb8
                if (::manager::GAMEUTIL_is_between_yaw_and_yaw(refYaw, ySel, yNext) != 1) {              // 401bdec0
                    const float diffPrev = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(yPrev, ySel);  // 401bdedc
                    const float diffNext = ::manager::GAMEUTIL_get_difference_yaw_and_yaw(yNext, ySel);  // 401bdef4
                    if (!(diffPrev < diffNext))
                        sel = next;  // 401bdefc / 401bdf00
                }
            }
        }
    }

    std::uint8_t* const chosen = candidates[sel];  // 401bdf10 / 401bdf18
    const uint32_t excluded = isCandidateWithinExclusionZone(yawIn, pitchIn, reinterpret_cast<uintptr_t>(chosen),
                                                             reinterpret_cast<uintptr_t>(visAngleMgr),
                                                             reinterpret_cast<uintptr_t>(gameCam));  // 401bdf20
    if (excluded == 1) {
        // 401bdf34..401bdf40: the manager keeps the yaw it already holds.
        *yawOut = reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldYaw;
        return 1;  // v0 is still 1
    }

    // 401bdf48..401bdf68: publish the chosen candidate and raise the manager's active flag.
    const float candYaw = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(chosen)->yaw;      // 401bdf4c
    const float candPitch = reinterpret_cast<const ::gamecore::CameraTargetVisibleAngle*>(chosen)->pitch;  // 401bdf54
    reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldYaw = candYaw;  // 401bdf50
    reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->unused_heldPitch =
        candPitch;                                                        // 401bdf58
    *yawOut = candYaw;                                                    // 401bdf60
    reinterpret_cast<::gamecore::CameraTargetVisibleAngleManager*>(visAngleMgr)->heldAngleValid = 1;  // 401bdf68
    return 1;                                                             // 401bdf48 v0 = 1
}

}  // namespace gamecore
