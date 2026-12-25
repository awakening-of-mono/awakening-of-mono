#pragma once

#include <cstdint>

extern "C" {

// Exact port of fltMaxVector (PREVIEW GAMECORE 0x4020F630)
inline const uint32_t fltMaxVector[8] = {
    0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF, 0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x42340000,  // 1,0,0,45.0f
};

// Exact port of chkTime2Int (PREVIEW GAMECORE 0x4020F828)
inline const uint32_t chkTime2Int[2] = {
    0x3D088888,  // 1/30 frame time (0x3D088888 == 0.0333333313f exactly)
    0x7FFFFFFF,  // quiet-NaN sentinel
};

inline const uint32_t reverseRad[2] = {
    0x40278D36,  // pi*5/6 == 2.6179938316f  (retail only)
    0x7FFFFFFF,  // quiet-NaN sentinel
};

// Exact port of compileday (PREVIEW GAMECORE 0x40208FF0)
inline const uint32_t compileday = cell::gamecore::strCompileDate;

// ============================================================================
// Exact port of gpfinishctr (PREVIEW GAMECORE 0x40208FF8)
//   GP finish counter — zero-initialized (identical in both images; citation only was retail).
// ============================================================================
inline const uint32_t gpfinishctr = 0x00000000;

// ============================================================================
// Exact port of playerEnableDeath (PREVIEW GAMECORE 0x402097B0)
//   Player death enable flag — initialized to 1 (identical in both images; citation only was retail).
// ============================================================================
inline const uint32_t playerEnableDeath = 0x00000001;

// Exact port of LOAD_AREA_STR (PREVIEW GAMECORE 0x40209860)
inline const uint32_t LOAD_AREA_STR = cell::gamecore::strNoAreaSpecified;

}  // extern "C"
