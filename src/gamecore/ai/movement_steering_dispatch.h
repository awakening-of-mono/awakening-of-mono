#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ZeroVector / YUnitVector / ZUnitVector / All1Vector
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom / iosGetACosfExact

// The kite path-work state functions updateKitePassageWork (0x40195FD0) runs each frame.  The
// sect=0 DATA imports below decode +0x10 stale; the relocation NAMES are used.

namespace kernel {
inline void GetDifferencialQuaternionWithNoRegularize(float* out, const float* a, const float* b,
                                                      const float* fallbackAxis);  // 0x4000FEC8
}
inline std::int32_t validateHangPointGeometry(::gamecore::KiteWork* kite);  // 0x4018FE68

namespace gamecore {

inline std::int32_t Kite_CmpPathPoint(const std::int32_t* a, const std::int32_t* b);  // 0x4019BE28
inline void Kite_StartEventCheck(std::int32_t* work, std::int32_t eventId);           // 0x4019C0A8
inline void Kite_EndEventCheck(KiteEventCheck* kiteWork);                             // 0x4019C0C0
inline float AI_GetRandomRange(float minVal, float maxVal);                           // 0x4018B0A8
inline void AI_GetRandomVelocity(float minVel, float maxVel, float scale, float duration, float* outVel, float* timer,
                                 float* elapsed);  // 0x4018B008

}  // namespace gamecore
