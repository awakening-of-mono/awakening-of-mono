#pragma once

// Exact port of ExchangeLWQuaternion (PREVIEW MANAGER 0x402af6d0):
// UPGRADED: mods -- ExchangeLWQuaternion is hookable
inline void ExchangeLWQuaternion(uint8_t* output, const uint8_t* quatInput) {
    AOM_MOD_HOOK(ExchangeLWQuaternion, output, quatInput);
    using namespace vu0;

    // Stack frame: 48 bytes
    uint8_t stackQuat[16];

    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stackQuat), -32768, ::YUnitVector);

    // lqc2 vf11,0(s0)=input ; lqc2 vf12,0(sp)=spQ
    vec4f vf11 = load(quatInput);
    vec4f vf12 = load(stackQuat);

    // vmul.xyzw vf13,vf11,vf12 ; vaddbc.x.y ; vaddbc.x.z -> vf13.x = dot3, vf13.w = w1*w2
    vec4f vf13 = vmul(vf11, vf12);
    vf13.x = vf13.x + vf13.y;  // vaddbc.x.y vf13,vf13,vf13
    vf13.x = vf13.x + vf13.z;  // vaddbc.x.z vf13,vf13,vf13
    // vsubbc.w.x vf13,vf13,vf13 -> w = w1*w2 - dot3 (quaternion-product scalar)
    vf13.w = vf13.w - vf13.x;

    // vmulbc.xyz.w vf14,vf12,vf11 ; vmulbc.xyz.w vf15,vf11,vf12
    vec4f vf14 = vmulbc_w(vf12, vf11);  // vf12.xyz * vf11.w
    vec4f vf15 = vmulbc_w(vf11, vf12);  // vf11.xyz * vf12.w

    // vopmula.xyz ACC,vf12,vf11 ; vopmsub.xyz vf16,vf11,vf12 -> cross(vf12,vf11)
    vec4f vf16 = cross3(vf12, vf11);

    // vadd.xyz vf13,vf14,vf15 ; vadd.xyz vf13,vf13,vf16  (.xyz dest mask — w kept)
    vf13.x = vf14.x + vf15.x + vf16.x;
    vf13.y = vf14.y + vf15.y + vf16.y;
    vf13.z = vf14.z + vf15.z + vf16.z;

    // sqc2 vf13,0(s1)
    store(output, vf13);
}
