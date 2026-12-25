#pragma once
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::UnitMatrix, ::XUnitVector, ::YUnitVector
#include "../../kernel/math/quaternion.h"          // ::kernel::SetQuaternionByAxisRotateVWithNoRegularize
#include "../../kernel/memory/ps2_memory.h"
#include <cstdint>
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"

namespace kernel {
inline int32_t isysGetThisSubThread();
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
inline void iosDlPushLayer(int32_t layer);
inline int32_t iosDlPopLayer();
}  // namespace kernel

namespace manager {
inline int32_t UpdateLayoutClassParentSimpleGeometry(::manager::LayoutClass* obj);
inline uint32_t InitCollisionFinder(uint32_t* finder, uint32_t partition, int32_t capacity);
inline void GetCollisionDB(int32_t* finder, uint32_t groupHandle, uint32_t unusedA2, float radius1, uint32_t vec1,
                           uint32_t vec2);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);  // 0x402AC758
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);
inline int32_t SlideCollisionFinder4D(uint8_t* workCtx, const float* startPosPtr, const float* endPosPtr,
                                      uint8_t* params, uint8_t* collObjList, float radius, float slideThreshold);
inline float GetPointDistanceFromPlane(const float* plane, const float* point);
inline int32_t glBegin(int32_t primType);
inline void glBlendFunc(int32_t srcFactor, int64_t dstFactor);
}  // namespace manager

inline void glLoadMatrixf(const float* matrix);
inline void glVertex3fv(const float* v);
inline void glColor4f(float r, float g, float b, float a);
inline void glEnable(int cap);
inline void glEnd();

namespace gamecore {
extern std::uint8_t* const gcGlobalVar;
inline void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
inline void scrRun();

// Exact port of nico_pendulumtest (RETAIL GAMECORE 0x4014B370)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40145858 -- 496-byte frame; the 0x78-byte slide record at sp+0x80
inline void nico_pendulumtest() {
    using namespace vu0;

    // The frame lives in the low-4GB arena: its addresses go out as 4-byte words. The body never
    // returns (0x4014BA80 jumps back to 0x4014B4B8), so the block is never freed.
    uint8_t* const sp = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(0, 496, 16));
    const uint32_t spA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp));
    uint8_t* const pos = sp + 0x20;  // s1 / s3
    uint8_t* const vel = sp + 0x30;  // s4 / s6
    uint8_t* const s8 = sp + 0x120;
    uint8_t* const quat = sp + 0x130;  // s0
    uint8_t* const dir = sp + 0x140;   // s5
    uint32_t& geomWord = *reinterpret_cast<uint32_t*>(sp + 0x170);

    // The three sect-5 cells getPendulumGravityRatio / AirResistRatio / SideFriction hand out.
    const float& gravityRatio =
        *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pendulumGravityRatio));
    const float& airResistRatio =
        *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pendulumAirResistRatio));
    const float& sideFriction =
        *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::pendulumSideFriction));
    const uint32_t gcA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::gcGlobalVar));

    bool inContact = false;
    const int32_t self = ::kernel::isysGetThisSubThread();
    const int32_t selfLayoutAddr = ::manager::GetLayoutClass(self);
    ::manager::LayoutClass* const s2Obj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(selfLayoutAddr));
    ::manager::LayoutClass* const lc = s2Obj;
    ::manager::UpdateLayoutClassParentSimpleGeometry(lc);
    const uint32_t& anchorWord = lc->posPtr.addr;

    geomWord = static_cast<uint32_t>(selfLayoutAddr) + 0xC0u;
    ::manager::InitCollisionFinder(reinterpret_cast<uint32_t*>(sp),
                                   *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(self)), 128);
    ::manager::GetCollisionDB(reinterpret_cast<int32_t*>(sp), gcA + 0x230u, static_cast<uint32_t>(self), 0x1.a66664p+0f,
                              anchorWord, anchorWord);
    std::memset(vel, 0, 16);
    const float* const surface =
        ::manager::GetGeometryPointerSurfacePlane(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geomWord));
    std::memset(sp + 0x50, 0, 16);

    const float armLen = 0x1.199998p+0f;
    store(sp + 0x40, vmulbc_xyz_x(load(surface), qmtc2(armLen)));
    store(pos, vadd_xyz(load(::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord)), load(sp + 0x40)));
    const float gravity = -0x1.d66664p+3f;
    const float f21 = 1.0f;
    const float f23 = armLen;

    for (;;) {
        const float dt = gcGlobal()->gameDelta;
        std::memcpy(sp + 0x60, pos, 16);
        ::manager::UpdateLayoutClassPastSimpleGeometry(s2Obj);
        ::manager::UpdateLayoutClassParentSimpleGeometry(lc);
        ::manager::UpdateLayoutClassSimpleGeometry(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfLayoutAddr)), gcGlobal()->gameDeltaInv);

        float& velY = *reinterpret_cast<float*>(sp + 0x34);
        velY = ps2_fadd(velY, ps2_fmul(ps2_fmul(gravityRatio, gravity), dt));
        store(sp + 0x70, vmulbc_xyz_x(load(vel), qmtc2(dt)));
        store(pos, vadd_xyz(load(pos), load(sp + 0x70)));

        float& posY = *reinterpret_cast<float*>(sp + 0x24);
        posY = ps2_fadd(posY, ps2_fmul(ps2_fmul(ps2_fmul(ps2_fmul(gravityRatio, gravity), 0.5f), dt), dt));
        if (::manager::SlideCollisionFinder4D(sp + 0x80, reinterpret_cast<const float*>(sp + 0x60),
                                              reinterpret_cast<const float*>(sp + 0x20), sp, nullptr, 0x1.999998p-3f,
                                              0x1.0624dcp-10f) == 0) {
            inContact = false;
        } else {
            if (inContact) {
                const float dist = ::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(sp + 0x90),
                                                                        reinterpret_cast<const float*>(pos));
                vec4f vf7 = load(sp + 0x90);
                vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
                vf7.x = detail_vu0::vuAdd(vf7.x, vf7.y);
                vf7.x = detail_vu0::vuAdd(vf7.x, vf7.z);
                const float ratio = ps2_div(-dist, vf7.x);
                const float push = ps2_fmul(ps2_fmul(sideFriction, 10.0f), ratio);
                const float keepRatio = ps2_fsub(f21, push);
                const float t = (keepRatio < 0.0f) ? 0.0f : keepRatio;

                const uint8_t* const anchor = ::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord);
                vec4f vf5 = load(sp + 0x80);
                store(sp + 0x100, vmove_xyz(vf5, vsub(vf5, load(anchor))));
                vf5 = load(sp + 0x100);
                const vec4f vf6 = load(sp + 0x50);
                const vec4f vt = qmtc2(t);
                const float oneMinusT = detail_vu0::vuSub(VF00.w, vt.x);
                const vec4f acc = vmulabc_x(vf5, vt);
                vf5 = vmove_xyz(vf5, vmaddbc_w(acc, vf6, vec4f{0.0f, 0.0f, 0.0f, oneMinusT}));
                store(sp + 0x110, vf5);
                const vec4f a = load(::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord));
                store(pos, vadd_xyz(a, load(sp + 0x110)));
            }
            const bool hit = ::manager::SlideCollisionFinder4D(sp + 0x80, reinterpret_cast<const float*>(sp + 0x60),
                                                               reinterpret_cast<const float*>(sp + 0x20), sp, nullptr,
                                                               0x1.999998p-3f, 0x1.0624dcp-10f) != 0;
            if (hit) {
                std::memcpy(pos, sp + 0x80, 16);
            }
            inContact = true;
        }

        const uint8_t* anchor = ::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord);
        const vec4f vf18 = vsub(load(pos), load(anchor));
        vec4f vf17 = vmul(vf18, vf18);
        vf17.x = detail_vu0::vuAdd(vf17.x, vf17.y);
        vf17.x = detail_vu0::vuAdd(vf17.x, vf17.z);
        const float q = vrsqrt(VF00.w, vf17.x);
        store(s8, vf18);
        const float scale = ps2_fmul(q, f23);
        if (1.0f < scale) {
            const vec4f a = load(anchor);
            const vec4f d = vmulbc_xyz_x(load(s8), qmtc2(scale));
            store(pos, vadd_xyz(a, d));
        }
        store(sp + 0x50, vmove_xyz(load(pos), vsub(load(pos), load(anchor))));
        store(vel, vmove_xyz(load(pos), vsub(load(pos), load(sp + 0x60))));
        store(vel, vmulbc_xyz_x(load(vel), qmtc2(gcGlobal()->gameDeltaInv)));

        if (!inContact) {
            vec4f v = load(vel);
            v = vmove_xyz(v, vmul(v, v));
            vec4f acc = vmulabc_x(VF00, v);
            acc = vmaddabc_y(acc, VF00, v);
            v.w = vmaddbc_z(acc, VF00, v).w;
            const float len = ps2_fmul(vsqrt(v.w), airResistRatio);
            const float k = (1.0f < len) ? 1.0f : len;
            store(s8, vmulbc_xyz_x(load(vel), qmtc2(k)));
            store(vel, vmove_xyz(load(vel), vsub(load(vel), load(s8))));
            ::glColor4f(0x1.333332p-2f, 0x1.333332p-1f, 0x1.999998p-2f, 0x1.999998p-4f);
        } else {
            ::glColor4f(0x1.333332p-2f, 0x1.999998p-2f, 0x1.333332p-1f, 0x1.999998p-4f);
        }

        ::kernel::iosDlPushLayer(23);
        ::glLoadMatrixf(::UnitMatrix);
        ::glEnable(3);
        ::manager::glBegin(8);
        ::manager::glBlendFunc(5, 1);
        ::glEnd();
        ::manager::glBegin(1);
        ::glVertex3fv(reinterpret_cast<const float*>(pos));
        ::glVertex3fv(::kernel::ps2mem::ps2ptr<float>(anchorWord));
        ::glEnd();
        ::kernel::iosDlPopLayer();
        ::manager::glBegin(8);
        ::manager::glBlendFunc(5, 1);
        ::glEnd();
        ::glEnable(3);
        // UNRECOVERABLE: a1=0 and the absent debug module's arity, as at debug_mesh.h's dispgpinfo.
        ::gamecore::DebugDispRadiusIndicator(pos, 0x1.999998p-3f, 0.0f, 0.0f, 0.0f);

        std::memset(quat, 0, 16);
        *reinterpret_cast<float*>(sp + 0x13C) = f21;
        anchor = ::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord);
        store(dir, vmove_xyz(load(pos), vsub(load(pos), load(anchor))));
        {
            vec4f v = load(dir);
            vec4f sq = vmove_xyz(v, vmul(v, v));
            vec4f acc = vmulabc_x(VF00, sq);
            acc = vmaddabc_y(acc, VF00, sq);
            sq.w = vmaddbc_z(acc, VF00, sq).w;
            const float inv = vrsqrt(VF00.w, sq.w);
            store(dir, vmove_xyz(v, vmulq(v, inv)));
        }
        const float* const plane =
            ::manager::GetGeometryPointerSurfacePlane(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geomWord));
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(quat), reinterpret_cast<const float*>(dir), plane);

        for (int pass = 0; pass < 2; ++pass) {
            uint8_t* const rot = sp + (pass == 0 ? 0x150 : 0x160);
            if (pass == 0) {
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(rot), 0x4000,
                                                                     ::XUnitVector);
            } else {
                ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(rot),
                                                                     static_cast<int16_t>(-32768), ::YUnitVector);
            }
            const vec4f vf11 = load(quat);
            const vec4f vf12 = load(rot);
            vec4f vf13 = vmul(vf11, vf12);
            vf13.x = detail_vu0::vuAdd(vf13.x, vf13.y);
            vf13.x = detail_vu0::vuAdd(vf13.x, vf13.z);
            vf13.w = detail_vu0::vuSub(vf13.w, vf13.x);
            const vec4f vf14 = vmulbc_xyz_w(vf12, vf11);
            const vec4f vf15 = vmulbc_xyz_w(vf11, vf12);
            const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
            vf13 = vmove_xyz(vf13, vadd(vf14, vf15));
            vf13 = vmove_xyz(vf13, vadd(vf13, vf16));
            store(quat, vf13);
        }

        {
            ::kernel::Mat4* const mtx = lc->nodeMatrices2.get();
            anchor = ::kernel::ps2mem::ps2ptr<uint8_t>(anchorWord);
            const vec4f one = vaddbc_w(VF00, VF00);
            vec4f vf11 = load(quat);
            vec4f vf14{}, vf15{}, vf16{};
            vec4f acc = vopmula(vf11, one);
            vf11 = vmove_xyz(vf11, vmadd(acc, VF00, VF00));
            const vec4f vf10 = vmadd(acc, vf11, one);
            const vec4f vf13 = vmul(vf11, vf10);
            acc = vopmula(vf11, vf10);
            vf15 = vmove_xyz(vf15, vmaddbc_w(acc, vf10, vf11));
            vf16 = vmove_xyz(vf16, vmsubbc_w(acc, vf10, vf11));
            acc = vopmula(vf13, one);
            vec4f vf17 = vmadd(acc, vf13, one);
            acc = vopmula(vf15, one);
            vf15 = vmove_xyz(vf15, vmadd(acc, VF00, VF00));
            vf14 = vmove_xyz(vf14, vsub(one, vf17));
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            vf15 = vmove_z(vf15, vf16);
            vf16 = vmove_z(vf16, vf17);
            store(mtx->m[0], vf14);
            store(mtx->m[1], vf15);
            store(mtx->m[2], vf16);
            store(mtx->m[3], vmove_w(load(anchor), VF00));
        }

        ::manager::UpdateLayoutClassGeometry(s2Obj);
        ::gamecore::scrRun();
    }
}
}  // namespace gamecore
