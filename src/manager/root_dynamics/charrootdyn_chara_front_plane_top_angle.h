#pragma once

void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);
float GetTurnYAngleFromGlobalDir(const float* quat,
                                 const float* refDir);  // 0x402af280 (geometry/geometry_pointer/space_transform.h)

// Exact port of charrootdyn_getCharaFront_PlaneTopDifferenceXZAngle (PREVIEW MANAGER 0x4025DE98)
// UPGRADED: mods -- charrootdyn_getCharaFront_PlaneTopDifferenceXZAngle is hookable
inline float charrootdyn_getCharaFront_PlaneTopDifferenceXZAngle(uint8_t* dir, uint8_t* dirZ, uint8_t* dirY) {
    AOM_MOD_HOOK(charrootdyn_getCharaFront_PlaneTopDifferenceXZAngle, dir, dirZ, dirY);
    using namespace vu0;

    alignas(16) float quat[4];
    alignas(16) float refDir[4];

    GetPlaneZTopYPlaneCoordQuaternion(quat, reinterpret_cast<const float*>(dirZ));

    // 0x400adeb4-0x400adeec: build dir's rotated Z-axis into sp+16.
    vec4f vf4 = load(dir);       // (x,y,z,w)
    vec4f vf5 = vmul(vf4, vf4);  // (x^2,y^2,z^2,w^2)
    vec4f vf6 = vmr32(vf4);      // (y,z,w,x)
    vec4f vf7 = vmul(vf6, vf4);  // (xy,yz,zw,wx)
    vf6 = vmr32(vf6);            // (z,w,x,y)
    vec4f vf8 = vmul(vf6, vf4);  // (xz,wy,xz,wy)
    vf6.z = VF00.z - vf5.x;      // vsubbc.z.x vf6,vf0,vf5
    vf6.z = vf6.z - vf5.y;       // vsubbc.z.y vf6,vf6,vf5
    vf6.y = vf7.y + vf7.w;       // vaddbc.y.w vf6,vf7,vf7
    vf6.x = vf8.x - vf8.y;       // vsubbc.x.y vf6,vf8,vf8
    vf6.w = VF00.w - VF00.w;     // vsub.w vf6,vf0,vf0  (= 0)
    vf5.w = VF00.w + VF00.w;     // vadd.w vf5,vf0,vf0  (= 2)
    vf6.x = vf6.x * vf5.w;       // vmulbc.xyz.w vf6,vf6,vf5
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;  // vaddbc.z.w vf6,vf6,vf0  (+1)
    store(refDir, vf6);

    // 0x400adef0: return GetTurnYAngleFromGlobalDir(sp, sp+16).
    return GetTurnYAngleFromGlobalDir(quat, refDir);
}
