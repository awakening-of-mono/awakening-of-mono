#pragma once
#include "camera_collision_decls.h"
#include "../../path/point_data_by_area_idx.h"
#include "../../path/user_path_work_struct.h"

namespace gamecore {

// Exact port of cameraPathDirectionCompare (RETAIL GAMECORE 0x401FAE18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DBE38 -- user path work offsets; a twelfth argument
// keeps the best (smallest) off-angle dot, so a better off-angle candidate replaces the held one
// UPGRADED: mods -- cameraPathDirectionCompare is hookable
// The R5900 0xFFFFFFFF reset value (most negative finite) is spelled -FLT_MAX.
inline void cameraPathDirectionCompare(::gamecore::UserPathWork* pathWork, uint32_t pointIdx, uint32_t areaIdx,
                                       uint32_t lineNo, uint32_t* outPointIdx, uint32_t* outLineNo,
                                       uint32_t* outAreaIdx, int32_t* candidateCount, int32_t* held,
                                       const float* fromPos, const float* targetPos, float* bestDot) {
    AOM_MOD_HOOK(cameraPathDirectionCompare, pathWork, pointIdx, areaIdx, lineNo, outPointIdx, outLineNo, outAreaIdx,
                 candidateCount, held, fromPos, targetPos, bestDot);
    using namespace vu0;

    ::gamecore::UserPathWork* const work = pathWork;
    vec4f delta1 = vsub(load(targetPos), load(fromPos));
    void* resolved = getPointDataByAreaIdx(pathWork, pointIdx, static_cast<int32_t>(areaIdx));
    vec4f delta2 = vsub(load(reinterpret_cast<const float*>(resolved)), load(fromPos));
    if (work->angleStabilizeY != 0) {
        delta1.y = 0.0f;
        delta2.y = 0.0f;
    }
    const float dot = dot3(normalize3(delta1), normalize3(delta2));
    const float threshold = work->routeMinCos;

    if (dot <= threshold) {
        if (*held != 0) {
            *candidateCount = 0;
            *held = 0;
        }
        outPointIdx[*candidateCount] = pointIdx;
        outLineNo[*candidateCount] = lineNo;
        outAreaIdx[*candidateCount] = areaIdx;
        *candidateCount = *candidateCount + 1;
        *held = 0;
        *bestDot = -3.4028235e38f;
        return;
    }
    if (*candidateCount != 0) {
        if (*held == 0) {
            return;
        }
        if (!(dot < *bestDot)) {
            return;
        }
    }
    *candidateCount = 0;
    outPointIdx[0] = pointIdx;
    outLineNo[*candidateCount] = lineNo;
    outAreaIdx[*candidateCount] = areaIdx;
    *bestDot = dot;
    *candidateCount = *candidateCount + 1;
    *held = 1;
}

}  // namespace gamecore
