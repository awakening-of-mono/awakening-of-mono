#pragma once
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::UnitMatrix
#include "../../kernel/kernel_decls.h"
#include "../../manager/render/gl.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
inline void DispLayoutObjModel(int64_t camObj, int64_t obj);
inline int32_t GetResetCameraFlagForDisplay();
inline void CompletePlaneD(float* plane, const float* point);
inline float GetPointDistanceFromPlane(const float* plane, const float* point);
inline void iosgluGetViewCoordPosition(float* output, const float* input);
}  // namespace manager
namespace render {
inline void debugDrawVisualizationStub();
}

// Exact port of DispWithSwordBlur (RETAIL GAMECORE 0x401C2AD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ADD20 -- the previous-frame matrix is lc(ctx)+0x16C (not +0x158 times +0x168), texture coordinates divide by the draw screen size, and each strip starts at the far point
// UPGRADED: mods -- DispWithSwordBlur is hookable
// The weapon's display callback: the model, then a 10-step fan of GL triangle strips sweeping the
// blade (points +0.05 and -0.55 on z in the blade bone at lc(obj)+0x15c) from where it is to where
// lc(ctx)'s matrix puts it, rotated about their common axis, textured from the frame at the
// blade's own screen position.
inline void DispWithSwordBlur(int64_t ctx, int64_t obj) {
    AOM_MOD_HOOK(DispWithSwordBlur, ctx, obj);
    using namespace ::vu0;
    using detail_vu0::vuAdd;
    using detail_vu0::vuMadd;
    using detail_vu0::vuMsub;
    using detail_vu0::vuMul;
    using detail_vu0::vuSub;
    ::manager::DispLayoutObjModel(ctx, obj);
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // s2
    ::manager::LayoutClass* const lcCtx =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));  // s0
    if (::manager::GetResetCameraFlagForDisplay() != 0)
        return;
    const float near = 0x1.999998p-5f;  // 0x3D4CCCCC
    const float far = -0x1.199998p-1f;  // 0xBF0CCCCC
    ::glEnable(kGlCapTexture);
    ::glEnable(kGlCapFixedTexCoord);
    ::glDisable(kGlCapDepthWrite);
    ::glEnable(kGlCapBlend);
    ::glDisable(kGlCapPolygonSmooth);
    ::glLoadMatrixf(::UnitMatrix);

    alignas(16) float prevFrameMtx[16];
    alignas(16) float nearPrev[4];
    alignas(16) float farPrev[4];
    alignas(16) float nearNow[4];
    alignas(16) float farNow[4];
    alignas(16) float nearLocal[4];
    alignas(16) float farLocal[4];
    alignas(16) float bladeDirNow[4];
    alignas(16) float bladeDirPrev[4];
    alignas(16) float sweepAxis[4];
    alignas(16) float nearMid[4];
    alignas(16) float farMid[4];
    alignas(16) float plane[4];
    alignas(16) float sp100[4];
    alignas(16) float center[4];
    alignas(16) float sweepQuat[4];
    alignas(16) float axisRotQuat[4];
    alignas(16) float prevNearVert[4];
    alignas(16) float prevFarVert[4];
    alignas(16) float nearUV[4];
    alignas(16) float farUV[4];
    alignas(16) float nearRel[4];
    alignas(16) float farRel[4];
    alignas(16) float nearVert[4];
    alignas(16) float farVert[4];
    // Each matrix-vector product is vmulabc.x / vmaddabc.y / vmaddabc.z / vmaddbc.w.
    // prevFrameMtx: the inverse of lc(obj)+0x168 (rotation transposed, translation -R^T t), then
    // lc(ctx)+0x16C times it, then rows 0..2 scaled by lc(obj)+0x90.
    {
        const uint8_t* const m = ::kernel::ps2mem::ps2ptr<uint8_t>(lcObj->nodeMatrices20.addr);
        const vec4f t = load(m + 48);
        const float neg = vuSub(VF00.x, VF00.w);  // vsubbc.x.w vf25,vf0,vf0
        vec4f vf28 = {vuMul(t.x, neg), vuMul(t.y, neg), vuMul(t.z, neg), 0.0f};
        const vec4f r0 = load(m), r1 = load(m + 16), r2 = load(m + 32);
        vec4f inv[4] = {{r0.x, r1.x, r2.x, 0.0f}, {r0.y, r1.y, r2.y, 0.0f}, {r0.z, r1.z, r2.z, 0.0f}, {}};
        vec4f acc = vmulabc_x(inv[0], vf28);
        acc = vmaddabc_y(acc, inv[1], vf28);
        acc = vmaddabc_z(acc, inv[2], vf28);
        inv[3] = vmaddbc_w(acc, VF00, vf28);
        inv[3].w = vuAdd(vuSub(inv[3].w, inv[3].w), VF00.w);  // vsub.w / vadd.w vf29
        vec4f c[4];
        load_matrix4x4(c, ::kernel::ps2mem::ps2ptr<uint8_t>(lcCtx->nodeMatrices40.addr));
        for (int k = 0; k < 4; ++k)
            store(&prevFrameMtx[k * 4],
                  vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(c[0], inv[k]), c[1], inv[k]), c[2], inv[k]), c[3], inv[k]));
    }
    ::kernel::iosScaleMatrixV(*reinterpret_cast<::kernel::Mat4*>(prevFrameMtx),
                              *reinterpret_cast<const ::kernel::Mat4*>(prevFrameMtx), &lcObj->scale[0]);
    ::kernel::iosDlPushLayer(23);
    *reinterpret_cast<vec4f*>(nearLocal) = {0.0f, 0.0f, near, 1.0f};
    *reinterpret_cast<vec4f*>(farLocal) = {0.0f, 0.0f, far, 1.0f};
    ::render::debugDrawVisualizationStub();
    ::glZOffset(0x1.0ccccp+0f);  // 0x3F866666

    vec4f bone[4], prevM[4];
    load_matrix4x4(bone, ::kernel::ps2mem::ps2ptr<uint8_t>(lcObj->nodeMatrices4.addr));
    load_matrix4x4(prevM, prevFrameMtx);
    store(nearNow, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(bone[0], load(nearLocal)), bone[1], load(nearLocal)),
                                        bone[2], load(nearLocal)),
                             bone[3], load(nearLocal)));  // s6: near point now
    store(farNow, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(bone[0], load(farLocal)), bone[1], load(farLocal)), bone[2],
                                       load(farLocal)),
                            bone[3], load(farLocal)));  // s5: far point now
    store(nearPrev, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(prevM[0], load(nearLocal)), prevM[1], load(nearLocal)),
                                         prevM[2], load(nearLocal)),
                              prevM[3], load(nearLocal)));  // s2: near point before
    store(farPrev, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(prevM[0], load(farLocal)), prevM[1], load(farLocal)),
                                        prevM[2], load(farLocal)),
                             prevM[3], load(farLocal)));  // s3: far point before
    // vsub.xyz then the vrsqrt normalise of x, y, z; w is the first operand's.
    {  // the blade now
        vec4f v = load(farNow);
        const vec4f f = load(nearNow);
        v = {vuSub(v.x, f.x), vuSub(v.y, f.y), vuSub(v.z, f.z), v.w};
        const vec4f sq = vmul(v, v);
        float len = vuMul(VF00.w, sq.x);
        len = vuMadd(len, VF00.w, sq.y);
        len = vuMadd(len, VF00.w, sq.z);
        const float q = vrsqrt(VF00.w, len);
        store(bladeDirNow, {vuMul(v.x, q), vuMul(v.y, q), vuMul(v.z, q), v.w});
    }
    {  // the blade before
        vec4f v = load(farPrev);
        const vec4f f = load(nearPrev);
        v = {vuSub(v.x, f.x), vuSub(v.y, f.y), vuSub(v.z, f.z), v.w};
        const vec4f sq = vmul(v, v);
        float len = vuMul(VF00.w, sq.x);
        len = vuMadd(len, VF00.w, sq.y);
        len = vuMadd(len, VF00.w, sq.z);
        const float q = vrsqrt(VF00.w, len);
        store(bladeDirPrev, {vuMul(v.x, q), vuMul(v.y, q), vuMul(v.z, q), v.w});
    }
    float cosAngle;
    {  // vaddbc.x.w vf7 = 1; vmul.xyz; vaddabc.x.x; vmaddabc.x.y; vmaddbc.x.z
        const vec4f u = load(bladeDirNow), v = load(bladeDirPrev);
        const float one = vuAdd(VF00.x, VF00.w);
        cosAngle = vuAdd(VF00.x, vuMul(u.x, v.x));
        cosAngle = vuMadd(cosAngle, one, vuMul(u.y, v.y));
        cosAngle = vuMadd(cosAngle, one, vuMul(u.z, v.z));
    }
    const float angle = ::kernel::iosGetACosfExact(cosAngle);
    {  // the sweep axis: vopmula ACC,u,v / vopmsub fd,v,u / vsub.w
        const vec4f c = vopmsub(vopmula(load(bladeDirNow), load(bladeDirPrev)), load(bladeDirPrev), load(bladeDirNow));
        store(sweepAxis, vec4f{c.x, c.y, c.z, 0.0f});
    }
    {  // mid of the near points
        const vec4f a5 = load(nearPrev), a6 = load(nearNow);
        const float h = 0.5f, rest = vuSub(VF00.w, h);
        store(nearMid, {vuMadd(vuMul(a5.x, h), a6.x, rest), vuMadd(vuMul(a5.y, h), a6.y, rest),
                        vuMadd(vuMul(a5.z, h), a6.z, rest), a5.w});
    }
    {  // mid of the far points
        const vec4f a5 = load(farPrev), a6 = load(farNow);
        const float h = 0.5f, rest = vuSub(VF00.w, h);
        store(farMid, {vuMadd(vuMul(a5.x, h), a6.x, rest), vuMadd(vuMul(a5.y, h), a6.y, rest),
                       vuMadd(vuMul(a5.z, h), a6.z, rest), a5.w});
    }
    {
        vec4f v = load(nearNow);
        const vec4f f = load(nearPrev);
        v = {vuSub(v.x, f.x), vuSub(v.y, f.y), vuSub(v.z, f.z), v.w};
        const vec4f sq = vmul(v, v);
        float len = vuMul(VF00.w, sq.x);
        len = vuMadd(len, VF00.w, sq.y);
        len = vuMadd(len, VF00.w, sq.z);
        const float q = vrsqrt(VF00.w, len);
        store(plane, {vuMul(v.x, q), vuMul(v.y, q), vuMul(v.z, q), v.w});
    }
    ::manager::CompletePlaneD(plane, nearMid);
    {
        vec4f v = load(farNow);
        const vec4f f = load(farPrev);
        v = {vuSub(v.x, f.x), vuSub(v.y, f.y), vuSub(v.z, f.z), v.w};
        const vec4f sq = vmul(v, v);
        float len = vuMul(VF00.w, sq.x);
        len = vuMadd(len, VF00.w, sq.y);
        len = vuMadd(len, VF00.w, sq.z);
        const float q = vrsqrt(VF00.w, len);
        store(sp100, {vuMul(v.x, q), vuMul(v.y, q), vuMul(v.z, q), v.w});
    }
    {  // vopmula ACC,u,v / vopmsub fd,v,u / vsub.w
        const vec4f c = vopmsub(vopmula(load(sp100), load(sweepAxis)), load(sweepAxis), load(sp100));
        store(sp100, vec4f{c.x, c.y, c.z, 0.0f});
    }
    float along;  // f20
    {             // vaddbc.x.w vf7 = 1; vmul.xyz; vaddabc.x.x; vmaddabc.x.y; vmaddbc.x.z
        const vec4f u = load(plane), v = load(sp100);
        const float one = vuAdd(VF00.x, VF00.w);
        along = vuAdd(VF00.x, vuMul(u.x, v.x));
        along = vuMadd(along, one, vuMul(u.y, v.y));
        along = vuMadd(along, one, vuMul(u.z, v.z));
    }
    const bool sweep = (along < 0.0f) ? (along < -0x1.0624dcp-10f) : (0x1.0624dcp-10f < along);
    if (sweep) {
        float t = ::manager::GetPointDistanceFromPlane(plane, farMid);
        t = ps2_div(-t, along);
        const vec4f perp = vmulbc_x(load(sp100), {t, 0.0f, 0.0f, 0.0f});
        store(sp100, perp);
        const vec4f mid = load(farMid);
        store(center, {vuAdd(mid.x, perp.x), vuAdd(mid.y, perp.y), vuAdd(mid.z, perp.z), mid.w});  // centre
        std::memset(sweepQuat, 0, 16);
        sweepQuat[3] = 1.0f;  // the running quaternion: identity
        const float turn = ps2_div(ps2_fmul(ps2_fmul(angle, 0x1.999998p-4f), 32768.0f), 3.1415925f);
        const int16_t step = static_cast<int16_t>(-ps2_cvt_w_s(turn));
        ::kernel::SetQuaternionByAxisRotateV(axisRotQuat, step, sweepAxis);
        {
            const vec4f v = load(nearNow), c = load(center);
            store(nearRel, {vuSub(v.x, c.x), vuSub(v.y, c.y), vuSub(v.z, c.z), v.w});
        }
        {
            const vec4f v = load(farNow), c = load(center);
            store(farRel, {vuSub(v.x, c.x), vuSub(v.y, c.y), vuSub(v.z, c.z), v.w});
        }
        // Texture coordinates: the screen position of each end, (x + 256) * 256 / width and
        // (y + 224) * 256 / height.
        for (const int k : {0, 1}) {
            float* const o = k == 0 ? nearUV : farUV;
            ::manager::iosgluGetViewCoordPosition(o, k == 0 ? nearNow : farNow);
            o[0] =
                ps2_div(ps2_fmul(ps2_fadd(o[0], 256.0f), 256.0f), static_cast<float>(::kernel::getDrawScreenWidth()));
            o[1] =
                ps2_div(ps2_fmul(ps2_fadd(o[1], 224.0f), 256.0f), static_cast<float>(::kernel::getDrawScreenHeight()));
        }
        for (int32_t i = 0; i < 10; ++i) {
            // The quaternion at sweepQuat as a rotation matrix (the binary's VU0 expansion), applied to
            // each end relative to the centre.
            {
                const vec4f v = load(nearRel);
                vec4f vf18 = load(center);
                vf18.w = VF00.w;
                const vec4f vf12 = {vuAdd(VF00.x, VF00.w), vuAdd(VF00.y, VF00.w), vuAdd(VF00.z, VF00.w), 0.0f};
                vec4f vf11 = load(sweepQuat);
                vec4f vf14 = {0, 0, 0, VF00.x}, vf15 = {0, 0, 0, VF00.x}, vf16 = {0, 0, 0, VF00.x};
                vec4f acc = vopmula(vf11, vf12);
                vf11 = {vuMadd(acc.x, VF00.x, VF00.x), vuMadd(acc.y, VF00.y, VF00.y), vuMadd(acc.z, VF00.z, VF00.z),
                        vf11.w};
                const vec4f vf10 = {vuMadd(acc.x, vf11.x, vf12.x), vuMadd(acc.y, vf11.y, vf12.y),
                                    vuMadd(acc.z, vf11.z, vf12.z), 0.0f};
                const vec4f vf13 = {vuMul(vf11.x, vf10.x), vuMul(vf11.y, vf10.y), vuMul(vf11.z, vf10.z), 0.0f};
                acc = vopmula(vf11, vf10);
                vf15 = {vuMadd(acc.x, vf10.x, vf11.w), vuMadd(acc.y, vf10.y, vf11.w), vuMadd(acc.z, vf10.z, vf11.w),
                        vf15.w};
                vf16 = {vuMsub(acc.x, vf10.x, vf11.w), vuMsub(acc.y, vf10.y, vf11.w), vuMsub(acc.z, vf10.z, vf11.w),
                        vf16.w};
                acc = vopmula(vf13, vf12);
                vec4f vf17 = {vuMadd(acc.x, vf13.x, vf12.x), vuMadd(acc.y, vf13.y, vf12.y),
                              vuMadd(acc.z, vf13.z, vf12.z), 0.0f};
                acc = vopmula(vf15, vf12);
                vf15 = {vuMadd(acc.x, VF00.x, VF00.x), vuMadd(acc.y, VF00.y, VF00.y), vuMadd(acc.z, VF00.z, VF00.z),
                        vf15.w};
                vf14 = {vuSub(vf12.x, vf17.x), vuSub(vf12.y, vf17.y), vuSub(vf12.z, vf17.z), vf14.w};
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);
                const vec4f m[4] = {vf14, vf15, vf16, vf18};
                store(nearVert, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(m[0], v), m[1], v), m[2], v), m[3], v));
            }
            {
                const vec4f v = load(farRel);
                vec4f vf18 = load(center);
                vf18.w = VF00.w;
                const vec4f vf12 = {vuAdd(VF00.x, VF00.w), vuAdd(VF00.y, VF00.w), vuAdd(VF00.z, VF00.w), 0.0f};
                vec4f vf11 = load(sweepQuat);
                vec4f vf14 = {0, 0, 0, VF00.x}, vf15 = {0, 0, 0, VF00.x}, vf16 = {0, 0, 0, VF00.x};
                vec4f acc = vopmula(vf11, vf12);
                vf11 = {vuMadd(acc.x, VF00.x, VF00.x), vuMadd(acc.y, VF00.y, VF00.y), vuMadd(acc.z, VF00.z, VF00.z),
                        vf11.w};
                const vec4f vf10 = {vuMadd(acc.x, vf11.x, vf12.x), vuMadd(acc.y, vf11.y, vf12.y),
                                    vuMadd(acc.z, vf11.z, vf12.z), 0.0f};
                const vec4f vf13 = {vuMul(vf11.x, vf10.x), vuMul(vf11.y, vf10.y), vuMul(vf11.z, vf10.z), 0.0f};
                acc = vopmula(vf11, vf10);
                vf15 = {vuMadd(acc.x, vf10.x, vf11.w), vuMadd(acc.y, vf10.y, vf11.w), vuMadd(acc.z, vf10.z, vf11.w),
                        vf15.w};
                vf16 = {vuMsub(acc.x, vf10.x, vf11.w), vuMsub(acc.y, vf10.y, vf11.w), vuMsub(acc.z, vf10.z, vf11.w),
                        vf16.w};
                acc = vopmula(vf13, vf12);
                vec4f vf17 = {vuMadd(acc.x, vf13.x, vf12.x), vuMadd(acc.y, vf13.y, vf12.y),
                              vuMadd(acc.z, vf13.z, vf12.z), 0.0f};
                acc = vopmula(vf15, vf12);
                vf15 = {vuMadd(acc.x, VF00.x, VF00.x), vuMadd(acc.y, VF00.y, VF00.y), vuMadd(acc.z, VF00.z, VF00.z),
                        vf15.w};
                vf14 = {vuSub(vf12.x, vf17.x), vuSub(vf12.y, vf17.y), vuSub(vf12.z, vf17.z), vf14.w};
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);
                const vec4f m[4] = {vf14, vf15, vf16, vf18};
                store(farVert, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(m[0], v), m[1], v), m[2], v), m[3], v));
            }
            {  // sweepQuat = sweepQuat (q) times axisRotQuat (step)
                const vec4f s = load(axisRotQuat), q = load(sweepQuat);
                vec4f vf13 = vmul(s, q);
                vf13.x = vuAdd(vf13.x, vf13.y);
                vf13.x = vuAdd(vf13.x, vf13.z);
                vf13.w = vuSub(vf13.w, vf13.x);
                const vec4f vf14 = vmulbc_xyz_w(q, s), vf15 = vmulbc_xyz_w(s, q);
                const vec4f vf16 = vopmsub(vopmula(q, s), s, q);
                vf13 = {vuAdd(vuAdd(vf14.x, vf15.x), vf16.x), vuAdd(vuAdd(vf14.y, vf15.y), vf16.y),
                        vuAdd(vuAdd(vf14.z, vf15.z), vf16.z), vf13.w};
                store(sweepQuat, vf13);
            }
            if (i > 0) {
                float fadeCur = ps2_fmul(ps2_fmul(static_cast<float>(9 - i), 0x1.999998p-4f), 0x1.999998p+0f);
                float fadePrev = ps2_fmul(ps2_fmul(static_cast<float>(10 - i), 0x1.999998p-4f), 0x1.999998p+0f);
                if (!(fadeCur <= 1.0f))
                    fadeCur = 1.0f;
                if (!(fadePrev <= 1.0f))
                    fadePrev = 1.0f;
                const float alphaCur = ps2_fmul(fadeCur, 0x1.999998p-1f);  // 0x3F4CCCCC
                const float alphaPrev = ps2_fmul(fadePrev, 0x1.999998p-1f);
                const float* const uv1 = nearUV;
                const float* const uv2 = farUV;
                ::manager::glBegin(5);
                ::glColor4f(0.5f, 0.5f, 0.5f, ps2_fmul(alphaCur, 0x1.333332p-2f));  // 0x3E999999
                ::manager::glTexCoord2f(uv2[0], uv2[1]);
                ::glVertex3fv(farVert);
                ::glColor4f(0.5f, 0.5f, 0.5f, alphaCur);
                ::manager::glTexCoord2f(uv1[0], uv1[1]);
                ::glVertex3fv(nearVert);
                ::glColor4f(0.5f, 0.5f, 0.5f, ps2_fmul(alphaPrev, 0x1.333332p-2f));
                ::manager::glTexCoord2f(uv2[0], uv2[1]);
                ::glVertex3fv(prevFarVert);
                ::glColor4f(0.5f, 0.5f, 0.5f, alphaPrev);
                ::manager::glTexCoord2f(uv1[0], uv1[1]);
                ::glVertex3fv(prevNearVert);
                ::glEnd();
            }
            std::memcpy(prevNearVert, nearVert, 16);
            std::memcpy(prevFarVert, farVert, 16);
        }
    }
    ::glZOffset(1.0f);
    ::glDisable(kGlCapTexture);
    ::glDisable(kGlCapFixedTexCoord);
    ::glEnable(kGlCapDepthWrite);
    ::glEnable(kGlCapBlend);
    ::glDisable(kGlCapPolygonSmooth);
    ::kernel::iosDlPopLayer();
}
