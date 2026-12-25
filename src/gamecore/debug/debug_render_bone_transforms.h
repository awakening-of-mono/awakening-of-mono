#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

extern "C" uintptr_t glGetZTest();
extern "C" void debugLineObjectSetup(const float arr[4]);
extern "C" void GetEulerYXZFromQuaternion(float dst[4], const float src[4]);
extern "C" void iosScaleMatrixV(float* dst, const float* a, const float* b);
extern "C" void debugLineObjectCreateAndSetAttributreIfChange(int, uintptr_t, float, float, float, float, int);
extern "C" void debugLineObjectSetMatrix(float* mtx);
extern "C" void debugLineObjectDisp(int);

// Exact port of debugRenderBoneTransforms (RETAIL GAMECORE 0x401015F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40101560 -- the retail draw-switch cell and character class offsets
inline void debugRenderBoneTransforms(void* obj) {
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    const ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 4010162c
    if (*::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::gamecore::statusMode)) == 0 ||
        cc == nullptr)
        return;  // 40101640 / 40101648
    const uint32_t boneSet = static_cast<const uint32_t>(cc->skeleton);
    if (boneSet == 0)
        return;                                      // 40101654
    uint32_t rec = ps2ptr<::manager::SkeletonRec>(boneSet)->nodes;  // sp+368

    // 4-byte PS2 cells throughout: the bone tables are reached through `lw`.
    const ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(obj);  // 40101668, not null-tested
    int32_t count = lc->nbNodes;
    const ::kernel::Mat4* pos = lc->nodeMatrices2.get();  // s2
    uint32_t quat = lc->nodeQuats.addr;                   // s4

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    ::kernel::iosDlPushLayer(23);
    --count;
    const uintptr_t zTest = glGetZTest();                                                    // sp+372
    alignas(16) float scaleVec[4] = {0x1.999998p-5f, 0x1.999998p-5f, 0x1.999998p-5f, 1.0f};  // 0x3D4CCCCC
    debugLineObjectSetup(scaleVec);

    constexpr float kPi = 0x1.921fb4p+1f;  // 0x40490FDA
    const auto toAngle = [&](float rad) {  // mul 32768, div pi, cvt.w.s, then sll/negate/sra
        return static_cast<int16_t>(-::vu0::ps2_cvt_w_s(::vu0::ps2_div(rad * 32768.0f, kPi)));
    };
    const auto drawAxis = [&](vec4f q, float r, float g, float bl) {
        alignas(16) float m[16];
        vec4f r0, r1, r2;
        quat_matrix_rows(q, r0, r1, r2);
        vec4f t = load(pos->m[3]);
        t.w = 1.0f;
        store(m + 0, r0);
        store(m + 4, r1);
        store(m + 8, r2);
        store(m + 12, t);
        iosScaleMatrixV(m, m, scaleVec);
        debugLineObjectCreateAndSetAttributreIfChange(1, zTest, r, g, bl, 1.0f, 0);
        debugLineObjectSetMatrix(m);
        debugLineObjectDisp(7);
    };

    while (count != -1) {
        // 40101738..58: the table index at rec+0x38 picks *(lc+0x154) + idx*16, else the object's quaternion.
        const int32_t idx = ps2ptr<::manager::SkeletonNode>(rec)->parent;
        const uint32_t src = idx >= 0 ? lc->nodeQuats.addr + static_cast<uint32_t>(idx) * 16u : lc->quatPtr.addr;
        vec4f bone = load(ps2ptr<uint8_t>(src));  // sp+16
        const vec4f conj = {-bone.x, -bone.y, -bone.z, bone.w};
        alignas(16) float delta[4];
        store(delta, quat_mul(load(ps2ptr<uint8_t>(quat)), conj));  // sp+48
        alignas(16) float euler[4];
        GetEulerYXZFromQuaternion(euler, delta);  // sp+64

        alignas(16) float rot[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, -16384, ::XUnitVector);
        drawAxis(quat_mul(load(rot), bone), 1.0f, 0.0f, 0.0f);
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, toAngle(euler[1]), ::YUnitVector);
        bone = quat_mul(load(rot), bone);

        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, -16384, ::YUnitVector);
        drawAxis(quat_mul(load(rot), bone), 0.0f, 1.0f, 0.0f);
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, toAngle(euler[0]), ::XUnitVector);
        bone = quat_mul(load(rot), bone);

        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, 0, ::XUnitVector);
        drawAxis(quat_mul(load(rot), bone), 0.0f, 0.0f, 1.0f);
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, toAngle(euler[2]), ::ZUnitVector);
        bone = quat_mul(load(rot), bone);  // 40101c78, the result is not read again

        --count;
        ++pos;
        rec += 64;
        quat += 16;
    }
    ::kernel::iosDlPopLayer();  // 40101c9c
}
