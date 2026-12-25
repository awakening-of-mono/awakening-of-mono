#pragma once
// Exact port of AI_GetGeometryPointerOfLayout (PREVIEW GAMECORE 0x40189F60):

#include <cstdint>
#include <cstring>
#include "../../../kernel/math/vu0_intrinsics.h"
#include "../../../kernel/kernel_decls.h"
#include "../../../link/extern_c_forward_decls.h"
#include "../../../kernel/math/ios_math_constants.h"  // ::XUnitVector, ::YUnitVector

// The clip call's callee and its two predicates, named by the relocations at 0x4018A13C..0x4018A160
// (bodies: manager/collision/clip_collision_direct_callback.h); spelled as the canonical declarations are.
namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
int32_t AI_JudgeNotCharaObjFunc(uint32_t obj);     // 0x4018C448
uint32_t AI_JudgeColAttrFunc(int32_t collResult);  // 0x4018C468

// Exact port of AI_GetGeometryPointerOfLayout (PREVIEW GAMECORE 0x40189F60)
// UPGRADED: mods -- AI_GetGeometryPointerOfLayout is hookable
inline int AI_GetGeometryPointerOfLayout(uint8_t* outGeometry, uint8_t* layoutPtr, uint8_t* nodePtr, float angleStart,
                                         float angleEnd, float radiusScale) {
    AOM_MOD_HOOK(AI_GetGeometryPointerOfLayout, outGeometry, layoutPtr, nodePtr, angleStart, angleEnd, radiusScale);
    using namespace vu0;

    // Saved registers: s0-s4, ra, f20-f24
    uint8_t* s2_nodePtr = nodePtr;
    uint8_t* s3_layoutPtr = layoutPtr;
    uint8_t* s4_outGeometry = outGeometry;
    float f21_angleDelta = angleEnd - angleStart;  // sub.s f21,f21,f23 in jal delay slot
    float f23_angleStart = angleStart;
    float f24_radiusScale = radiusScale;

    uint32_t sp0;
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    alignas(16) uint8_t sp50[0x50];
    alignas(16) float spA0[4];
    alignas(16) float spB0[4];
    uint8_t* s1_quat = reinterpret_cast<uint8_t*>(spA0);

    // Call 0x4001c5d8 isysGetThisSubThread
    ::kernel::isysGetThisSubThread();

    // Build quaternion at sp+160
    // GetDifferencialQuaternionWithNoRegularize(sp+160, s2, YUnit@0x40033050, XUnit@0x40033040)
    ::kernel::GetDifferencialQuaternionWithNoRegularize(
        reinterpret_cast<float*>(s1_quat), reinterpret_cast<const float*>(s2_nodePtr),
        reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(::YUnitVector)),
        reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(::XUnitVector)));

    const float f22_pi = 0x1.921fb4p+1f;

    // Two calls to iosGetRandom (relocs 0x40189FDC / 0x40189FE4), second result used
    ::kernel::iosGetRandom();
    float f20_trig = ::kernel::iosGetRandom();

    // Arithmetic with f20, f21, f22, f23
    const float f1_scale = 0x1.0p+15f;  // 0x47000000 = 32768.0f
    f21_angleDelta = f21_angleDelta * f20_trig;
    f20_trig = f20_trig * f22_pi;
    f23_angleStart = f23_angleStart + f21_angleDelta;
    f20_trig = f20_trig * f1_scale;
    f20_trig = ::vu0::ps2_div(f20_trig, f22_pi);

    // Convert to int16
    int16_t s0_angleInt = static_cast<int16_t>(f20_trig);

    // Table sin/cos lookups
    float sinResult = ::kernel::iosGetTableSin(s0_angleInt);  // 0x4018A020
    sinResult = sinResult * f23_angleStart;
    spB0[1] = 0.0f;  // sp+180 = 0

    float cosResult = ::kernel::iosGetTableCos(s0_angleInt);  // 0x4018A034
    cosResult = cosResult * f23_angleStart;
    spB0[3] = 0.0f;  // sp+188 = 0

    // Build direction vector at sp+176
    uint8_t* v0_dir = reinterpret_cast<uint8_t*>(spB0);
    spB0[0] = sinResult;  // x
    spB0[2] = cosResult;  // z

    const vec4f vf0c = VF00;  // vf0 = (0,0,0,1)

    vec4f vf8 = load(v0_dir);  // lqc2 vf8,0(v0)

    vec4f vf12 = vf0c;
    vf12 = {vf0c.x + vf0c.w, vf0c.y + vf0c.w, vf0c.z + vf0c.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0 -> (1,1,1)

    vec4f vf11 = load(s1_quat);  // lqc2 vf11,0(s1)

    vec4f vf14 = vf0c, vf15 = vf0c, vf16 = vf0c;
    vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0c).w};  // vmr32.w vf14,vf0 -> .w = vf0.x = 0
    vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0c).w};  // vmr32.w vf15,vf0
    vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0c).w};  // vmr32.w vf16,vf0

    vec4f acc = vopmula(vf11, vf12);  // vopmula.xyz ACC,vf11,vf12
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf11 = {t.x, t.y, t.z, vf11.w};
    }  // vmadd.xyz vf11,vf0,vf0

    // STALE ACC deliberately reused -- no vopmula is issued between the two vmadds.
    vec4f vf10;
    {
        vec4f t = vmadd(acc, vf11, vf12);
        vf10 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf10,vf11,vf12

    vec4f vf13;
    {
        vec4f t = vmul(vf11, vf10);
        vf13 = {t.x, t.y, t.z, 0.0f};
    }  // vmul.xyz vf13,vf11,vf10

    acc = vopmula(vf11, vf10);  // vopmula.xyz ACC,vf11,vf10
    {
        vec4f t = vmaddbc_w(acc, vf10, vf11);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmaddbc.xyz.w vf15,vf10,vf11
    {
        vec4f t = vmsubbc_w(acc, vf10, vf11);
        vf16 = {t.x, t.y, t.z, vf16.w};
    }  // vmsubbc.xyz.w vf16,vf10,vf11

    acc = vopmula(vf13, vf12);  // vopmula.xyz ACC,vf13,vf12
    vec4f vf17;
    {
        vec4f t = vmadd(acc, vf13, vf12);
        vf17 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf17,vf13,vf12

    acc = vopmula(vf15, vf12);  // vopmula.xyz ACC,vf15,vf12
    {
        vec4f t = vmadd(acc, vf0c, vf0c);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmadd.xyz vf15,vf0,vf0

    {
        vec4f t = vsub(vf12, vf17);
        vf14 = {t.x, t.y, t.z, vf14.w};
    }  // vsub.xyz vf14,vf12,vf17

    // Field-masked transpose permute (0x4018A094..0x4018A0AC).  vf17 is scratch; the y
    // group rotates vf14<-vf16<-vf15<-vf14 and the z group vf14<-vf15<-vf16<-vf14, and
    // .x / .w of all three are left untouched.
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // basis * vf8 -- xyzw-masked, so the .w lanes planted by the vmr32.w triple are read.
    acc = vmulabc_x(vf14, vf8);        // vmulabc.xyzw.x   ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);  // vmaddabc.xyzw.y  ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);  // vmaddabc.xyzw.z  ACC,vf16,vf8
    vf10 = vmaddbc_w(acc, vf0c, vf8);  // vmaddbc.xyzw.w   vf10,vf0,vf8

    // sqc2 vf10,0(v0) - store back to sp+176
    store(v0_dir, vf10);

    // ===== More VU0 vector operations =====
    uint8_t* a1_pos1 = reinterpret_cast<uint8_t*>(sp10);

    vec4f vf5 = load(s3_layoutPtr);
    vec4f vf6 = load(v0_dir);
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(a1_pos1, vf5);

    // lq v1,16(sp); sq v1,32(sp) - copy position1 to position2
    std::memcpy(sp20, sp10, 16);

    uint8_t* a0_offset = reinterpret_cast<uint8_t*>(sp40);

    vf5 = load(s2_nodePtr);
    vf5.x = vf5.x * f24_radiusScale;
    vf5.y = vf5.y * f24_radiusScale;
    vf5.z = vf5.z * f24_radiusScale;
    vf5.w = vf5.w * f24_radiusScale;
    store(a0_offset, vf5);

    // neg.s f24,f24 - negate radius
    f24_radiusScale = -f24_radiusScale;

    uint8_t* v0_pos3 = reinterpret_cast<uint8_t*>(sp30);

    // Repeat with negated value
    vf5 = load(s2_nodePtr);
    vf5.x = vf5.x * f24_radiusScale;
    vf5.y = vf5.y * f24_radiusScale;
    vf5.z = vf5.z * f24_radiusScale;
    vf5.w = vf5.w * f24_radiusScale;
    store(v0_pos3, vf5);

    vf5 = load(a1_pos1);
    vf6 = load(v0_pos3);
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(a1_pos1, vf5);

    uint8_t* a2_pos2 = reinterpret_cast<uint8_t*>(sp20);

    vf5 = load(a2_pos2);
    vf6 = load(a0_offset);
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(a2_pos2, vf5);

    // 0x4018A13C..0x4018A164, the same nine-argument call as updateEntityCollisionProbe:
    //   a3 = gcGlobalVar+0x2AC = 0x402092AC, t0 = AI_JudgeNotCharaObjFunc, t1 = t2 = 0,
    //   t3 = AI_JudgeColAttrFunc, 0(sp) = 0.  The HI16s carry: 0x4019 + -15288 = 0x4018C448.
    uint8_t* a0_outBuf = sp50;
    sp0 = 0;  // 4018a164 sw zero,0(sp)
    const int64_t result = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(a0_outBuf), reinterpret_cast<float*>(a1_pos1), reinterpret_cast<float*>(a2_pos2),
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
        reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeNotCharaObjFunc), nullptr, nullptr,
        reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::AI_JudgeColAttrFunc), nullptr);

    // beq v0,zero,epilogue - if result == 0, skip copy
    if (result != 0) {
        // Copy 64 bytes from sp+80 to outGeometry
        const uint64_t* src = reinterpret_cast<const uint64_t*>(sp50);
        uint64_t* dst = reinterpret_cast<uint64_t*>(s4_outGeometry);
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        dst[4] = src[4];
        dst[5] = src[5];
        dst[6] = src[6];
        dst[7] = src[7];
    }

    // 0x4018a170 `daddu v0,s4,zero` in the hit arm: the return is the geometry buffer, not the clip flag.
    return result != 0 ? static_cast<int>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s4_outGeometry))) : 0;
}

}  // namespace gamecore
