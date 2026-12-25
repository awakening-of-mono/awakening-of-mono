#pragma once

//   RotX90Quaternion:  RETAIL ONLY, 0x400350E0 -- see its note below.

extern "C" {

// Exact port of ZeroVector (PREVIEW KERNEL 0x40033030)
inline const float ZeroVector[4] = {0.0f, 0.0f, 0.0f, 0.0f};

// Exact port of XUnitVector (PREVIEW KERNEL 0x40033040)
inline const float XUnitVector[4] = {1.0f, 0.0f, 0.0f, 0.0f};

// Exact port of YUnitVector (PREVIEW KERNEL 0x40033050)
inline const float YUnitVector[4] = {0.0f, 1.0f, 0.0f, 0.0f};

// Exact port of ZUnitVector (PREVIEW KERNEL 0x40033060)
inline const float ZUnitVector[4] = {0.0f, 0.0f, 1.0f, 0.0f};

// Exact port of ZeroPoint (PREVIEW KERNEL 0x40033070)
inline const float ZeroPoint[4] = {0.0f, 0.0f, 0.0f, 1.0f};

// Exact port of All1Vector (PREVIEW KERNEL 0x40033080)
inline const float All1Vector[4] = {1.0f, 1.0f, 1.0f, 1.0f};

// Exact port of XUnitVectorInv (PREVIEW KERNEL 0x40033090)
inline const float XUnitVectorInv[4] = {-1.0f, 0.0f, 0.0f, 0.0f};

// Exact port of YUnitVectorInv (PREVIEW KERNEL 0x400330A0)
inline const float YUnitVectorInv[4] = {0.0f, -1.0f, 0.0f, 0.0f};

// Exact port of ZUnitVectorInv (PREVIEW KERNEL 0x400330B0)
inline const float ZUnitVectorInv[4] = {0.0f, 0.0f, -1.0f, 0.0f};

// Exact port of ZDirVector (PREVIEW KERNEL 0x400330C0)
inline const float ZDirVector[4] = {0.0f, 0.0f, 1.0f, 1.0f};

// Exact port of XUnitPoint (PREVIEW KERNEL 0x400330D0)
inline const float XUnitPoint[4] = {1.0f, 0.0f, 0.0f, 1.0f};

// Exact port of YUnitPoint (PREVIEW KERNEL 0x400330E0)
inline const float YUnitPoint[4] = {0.0f, 1.0f, 0.0f, 1.0f};

// Exact port of ZUnitPoint (PREVIEW KERNEL 0x400330F0)
inline const float ZUnitPoint[4] = {0.0f, 0.0f, 1.0f, 1.0f};

// Exact port of XUnitPointInv (PREVIEW KERNEL 0x40033100)
inline const float XUnitPointInv[4] = {-1.0f, 0.0f, 0.0f, 1.0f};

// Exact port of YUnitPointInv (PREVIEW KERNEL 0x40033110)
inline const float YUnitPointInv[4] = {0.0f, -1.0f, 0.0f, 1.0f};

// Exact port of ZUnitPointInv (PREVIEW KERNEL 0x40033120)
inline const float ZUnitPointInv[4] = {0.0f, 0.0f, -1.0f, 1.0f};

// Exact port of UnitMatrix (PREVIEW KERNEL 0x40032FB0)
inline const float UnitMatrix[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                     0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

// Exact port of IdentityQuaternion (PREVIEW KERNEL 0x40032FF0)
inline const float IdentityQuaternion[4] = {0.0f, 0.0f, 0.0f, 1.0f};

// RotX90Quaternion — RETAIL ONLY (retail 0x400350E0).  There is no `RotX90Quaternion` in the
inline const float RotX90Quaternion[4] = {-0.707106781f, 0.0f, 0.0f, 0.707106781f};

}  // extern "C"

#include "../sound/pan_tbl.h"
