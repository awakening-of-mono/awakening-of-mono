#pragma once
#include "../../../kernel/math/ios_math_constants.h"

namespace manager {
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);
// Exact port of GetGeometryPointerVirtualSurfacePlane (PREVIEW MANAGER 0x402AC558) -- the full RE is
// UPGRADED: mods -- GetGeometryPointerVirtualSurfacePlane is hookable
uint32_t GetGeometryPointerVirtualSurfacePlane(uint8_t* output, ::manager::GeometryPointer* param1) {
    AOM_MOD_HOOK(GetGeometryPointerVirtualSurfacePlane, output, param1);
    bool hasPlane = false;                    // daddu s3,zero [delay]
    const std::int32_t type = param1->state;  // lw v1,48(s1)
    float posBuf[4];                          // sp+16 / sp+0
    if (type >= 2) {
        if (type == 9) {
            // ---- case 9 (0x400fc5f8..0x400fc660) ----
            // jal 0x2abc88 GetGeometryPointerPosition(sp+0, geo)
            float pos0[4];
            ::manager::GetGeometryPointerPosition(pos0, param1);
            // jal 0x2b3190 GetClothQuaternion(sp+16, *(geo+0), *(geo+4), 0,
            //   f12=*(f32)(geo+8))
            float quat[4];
            float t;
            std::memcpy(&t, &param1->s, 4);  // lwc1 f12,8(s1)
            ::manager::GetClothQuaternion(quat,
                                          param1->object,        // lw a1,0(s1)
                                          param1->parentNodeId,  // lw a2,4(s1)
                                          0, t);                 // a3 = 0
            const float qx = quat[0], qy = quat[1], qz = quat[2], qw = quat[3];
            float yAxis[4];
            yAxis[0] = 2.0f * (qx * qy + qz * qw);
            yAxis[1] = 1.0f - 2.0f * (qx * qx + qz * qz);
            yAxis[2] = 2.0f * (qy * qz - qw * qx);
            yAxis[3] = 0.0f;
            std::memcpy(output, yAxis, 16);  // sqc2 vf6,0(s2)
            // jal 0x2ae130 CompletePlaneD(output, sp+0 position)
            CompletePlaneD(reinterpret_cast<float*>(output), pos0);
            return hasPlane;  // v0 = s3 (= 0)
        }
        if (type < 6) {
            std::uint8_t* collGp = reinterpret_cast<std::uint8_t*>(param1);  // daddu a0,s1 [delay]
            const std::uint8_t* src;
            // block-scope extern — see the decl-block note on GetCollisionDBPlane.
            if (collGp != nullptr) {
                // jal 0x2a04d0 GetCollisionDBPlane(geo) -> v0 (plane slot)
                src = GetCollisionDBPlane(collGp);
            } else {
                src = reinterpret_cast<const std::uint8_t*>(::YUnitVector);  // dead arm
            }
            std::memcpy(output, src, 16);  // lq v0; sq 0(s2)
            hasPlane = true;               // addiu s3,zero,1
            return hasPlane;               // v0 = s3
        }
        // types 6,7,8 and >= 10 fall through to the default arm
        // (b 0x400fc670 with a1 = s1; s0 = sp+16 staged in the beq delay).
    }
    // ---- default arm (0x400fc668..0x400fc690): types <2, 6..8, >=10 ----
    ::manager::GetGeometryPointerPosition(posBuf, param1);     // jal 0x2abc88
    std::memcpy(output, ::YUnitVector, 16);                    // *(0x40033060) [delay]
    CompletePlaneD(reinterpret_cast<float*>(output), posBuf);  // jal 0x2ae130
    return hasPlane;                                           // v0 = s3 (= 0)
}
}  // namespace manager
