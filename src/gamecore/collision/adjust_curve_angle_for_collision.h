#pragma once

#include <cstdint>
#include <cstdlib>
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"

int32_t chkCurveCollision(float scale, int32_t baseMoveWork);

namespace gamecore {

// Forward declaration of function from path/point_data_by_area_idx.h.  That file defines
// getLineDataByAreaIdx INSIDE `namespace gamecore` (see its SCOPE note), which is the scope this
// declaration has always spelled -- so it names the real body rather than a phantom.
void* getLineDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);

// Exact port of adjustCurveAngleForCollision (PREVIEW GAMECORE 0x401DF828)
// UPGRADED: mods -- adjustCurveAngleForCollision is hookable
// UNRECOVERABLE: a0's position among the floats (independent PS2 GPR/FP pools).  CHOICE = a0
// first, the tie-breaker being all four call sites (horse/check_arc_angle_threshold.h,
// character/character_turn_angle.h, character/character_turn_angles_and_collision.h,
// character/character_motion_direction.h) and the declaration in check_arc_angle_threshold.h.
//   result == 2 and angle > 0: add 0xC0C90FDA (-2*PI)   [401df890..401df8ac]
//   result == 3 and angle < 0: add 0x40C90FDA (+2*PI)   [401df868..401df888]
inline float adjustCurveAngleForCollision(uint8_t* obj, float angle, float baseMoveWork, float scale) {
    AOM_MOD_HOOK(adjustCurveAngleForCollision, obj, angle, baseMoveWork, scale);
    if (baseMoveWork < std::abs(angle)) {  // 401df83c c.olt.s f13,f0
        int32_t curveHit = ::chkCurveCollision(scale, static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));
        if (curveHit == 2) {
            if (0.0f < angle) {                   // 401df894 c.olt.s f0,f20
                angle = angle + -0x1.921fb4p+2f;  // 401df8a0 0xC0C90FDA = -2*PI
            }
        } else if ((curveHit == 3) && (angle < 0.0f)) {  // 401df86c c.olt.s f20,f0
            angle = angle + 0x1.921fb4p+2f;              // 401df878 0x40C90FDA = +2*PI
        }
    }
    return angle;  // 401df8b0 mov.s f0,f20
}

// Exact port of calcDownSpeedRatio (PREVIEW GAMECORE 0x401DF8C8)
// UPGRADED: mods -- calcDownSpeedRatio is hookable
inline float calcDownSpeedRatio(float speedOver, float speedGradient, float deltaTime) {
    AOM_MOD_HOOK(calcDownSpeedRatio, speedOver, speedGradient, deltaTime);
    const float gradient = speedGradient;             // 401df8d4 mov.s f2,f13
    const float excess = speedOver - 0x1.47ae14p-8f;  // 401df8dc sub.s f12,f12,f1
    float ratio = 0.0f;                               // 401df8e8 delay slot: runs on BOTH arms
    if (0.0f < excess) {                              // 401df8e0/e4 c.olt.s + bc1f
        const float denom = (-gradient) * deltaTime;  // 401df8ec neg.s ; 401df8f8 mul.s
        ratio = ::vu0::ps2_div(excess, denom);        // 401df904 div.s
        if (1.0f <= ratio) {                          // 401df908 c.ole.s f1,f13
            ratio = 1.0f;                             // 401df910 bc1tl delay slot (taken only)
        } else {
            ratio = ratio * 0x1.ccccccp-1f;  // 401df920 mul.s f13,f13,f0
        }
    }
    return ratio;  // 401df928 mov.s f0,f13
}

// Exact port of _initMovePathWork (PREVIEW GAMECORE 0x401DFCB0):
// UPGRADED: mods -- _initMovePathWork is hookable
// UNRECOVERABLE: Argument order. PS2 EABI draws GPR (a0-a3) and FP (f12-f15) from
// independent pools, so f(ptr, ptr, float) and f(float, int, ptr) compile to
// byte-identical code. Host x64 pools are NOT independent — every call site must
// agree. Tie-breaker: match binary register usage (a0, a1, f12) and keep call
// sites consistent with binary evidence.
inline void _initMovePathWork(uint8_t* baseMoveWork, ::gamecore::MovePathWork* pathOut, float reachRadius) {
    AOM_MOD_HOOK(_initMovePathWork, baseMoveWork, pathOut, reachRadius);
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(baseMoveWork);
    ::gamecore::UserPathWork* passageRef =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(tmp->pathWork.addr));

    pathOut->reachRadius = reachRadius;
    pathOut->passage0HasRadius = 0u;
    pathOut->passage1HasRadius = 0u;

    // Check first passage line data
    int passage1 = reinterpret_cast<std::int32_t&>(tmp->passageWork[0].addr);
    if (passage1 != 0) {
        uint16_t lineIdx1 = static_cast<uint16_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PassageWork>(static_cast<std::uint32_t>(passage1))->lineIdx);
        uint32_t areaIdx1 = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PassageWork>(static_cast<std::uint32_t>(passage1))->areaIdx);
        uint8_t* lineData = static_cast<uint8_t*>(getLineDataByAreaIdx(passageRef, lineIdx1, areaIdx1));

        if (lineData != 0) {
            uint16_t lineFlags = reinterpret_cast<UserPathLineData*>(lineData)->priority;
            if (lineFlags > 0x80) {
                pathOut->passage0HasRadius = 1;
                float lineRadius = reinterpret_cast<UserPathLineData*>(lineData)->width;
                pathOut->reachRadius = lineRadius;

                // Clamp to minimum of 1.0
                if (lineRadius < 1.0f) {
                    pathOut->reachRadius = 1.0f;
                }
            }
        }
    }

    // Check second passage line data
    int passage2 = reinterpret_cast<std::int32_t&>(tmp->passageWork[1].addr);
    if (passage2 != 0) {
        uint16_t lineIdx2 = static_cast<uint16_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PassageWork>(static_cast<std::uint32_t>(passage2))->lineIdx);
        uint32_t areaIdx2 = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PassageWork>(static_cast<std::uint32_t>(passage2))->areaIdx);
        // 401dfd44 `jal 0x401DAFF0` = getLineDataByAreaIdx -> `void*` (same callee as above).
        uint8_t* lineData = static_cast<uint8_t*>(getLineDataByAreaIdx(passageRef, lineIdx2, areaIdx2));

        if (lineData != 0) {
            uint16_t lineFlags = reinterpret_cast<UserPathLineData*>(lineData)->priority;
            if (lineFlags > 0x80) {
                float lineRadius2 = reinterpret_cast<UserPathLineData*>(lineData)->width;

                // Clamp to minimum of 1.0
                float clampedRadius = (lineRadius2 >= 1.0f) ? lineRadius2 : 1.0f;

                pathOut->passage1HasRadius = 1;

                if (clampedRadius < pathOut->reachRadius) {
                    pathOut->reachRadius = clampedRadius;
                }
            }
        }
    }
}

}  // namespace gamecore
