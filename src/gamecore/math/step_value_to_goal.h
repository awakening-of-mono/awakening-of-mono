#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

// Unknown GAMECORE functions in 0x4013cxxx range

// Forward declarations for external dependencies
namespace manager {
inline void* texSearchMopByName(const char* name);
}  // 0x4022CD88
namespace manager {
void texScaleClutAlpha(uint8_t* texObj, float scale);
}

// Exact port of stepValueToGoal (PREVIEW GAMECORE 0x4013C1E8)
// Name invented: not in the binary
// UPGRADED: mods -- stepValueToGoal is hookable
//   Steps animWork[1] toward animWork[2] by animWork[3], applying the value
//   through texScaleClutAlpha and yielding each intermediate script frame.
inline void stepValueToGoal(uint32_t* animWork) {
    AOM_MOD_HOOK(stepValueToGoal, animWork);
    uint64_t target =
        reinterpret_cast<uint64_t>(::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(animWork[4])));
    float* fparam_1 = reinterpret_cast<float*>(animWork);
    float step = fparam_1[3];
    float current = fparam_1[1];
    float goal = fparam_1[2];

    if (0.0f < step) {
        if (current < goal) {
            current += step;
            bool reached = false;
            while (current <= goal) {
                fparam_1[1] = current;
                ::manager::texScaleClutAlpha(reinterpret_cast<uint8_t*>(target), current);
                ::gamecore::scrRun();
                current = fparam_1[1];
                goal = fparam_1[2];
                if (goal <= current) {
                    reached = true;
                    break;
                }
                current += fparam_1[3];
            }
            if (!reached) {
                fparam_1[1] = goal;
                current = goal;
            }
        }
    } else if (0.0f <= step) {
        // 0x4013c288 `lwc1 f12,8(s0)` (=goal) fires in this branch's delay slot -- the
        // variadic swallowed this as a 1-arg call; f12=goal was always the second argument.
        animWork[1] = animWork[2];
        ::manager::texScaleClutAlpha(reinterpret_cast<uint8_t*>(target), goal);
        animWork[0] = 0;
        return;
    } else if (goal < current) {
        current += step;
        bool reached = false;
        while (goal <= current) {
            fparam_1[1] = current;
            ::manager::texScaleClutAlpha(reinterpret_cast<uint8_t*>(target), current);
            ::gamecore::scrRun();
            current = fparam_1[1];
            goal = fparam_1[2];
            if (current <= goal) {
                reached = true;
                break;
            }
            current += fparam_1[3];
        }
        if (!reached) {
            fparam_1[1] = goal;
            current = goal;
        }
    }

    ::manager::texScaleClutAlpha(reinterpret_cast<uint8_t*>(target), current);
    animWork[0] = 0;
}
