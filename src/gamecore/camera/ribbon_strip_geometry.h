#pragma once
#include "../../manager/camera/camera_context_struct.h"
#include "path_segments_decls.h"
#include "../effects/death_tentacle_work_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {
inline void* texSearchMopByName(const char* name);
}  // 0x4022CD88

// Exact port of generateRibbonPathOffsets (PREVIEW GAMECORE 0x40142078)
// Name invented: not in the binary
// UPGRADED: mods -- generateRibbonPathOffsets is hookable
inline void generateRibbonPathOffsets(::gamecore::DeathTentacleNodeWork* obj, uint8_t* outBuf) {
    AOM_MOD_HOOK(generateRibbonPathOffsets, obj, outBuf);
    using namespace vu0;
    alignas(16) float mat[16];  // sp+96
    alignas(16) float in[4];    // sp+0
    alignas(16) float prev[4];  // sp+16
    alignas(16) float cur[4];   // sp+48
    alignas(16) float dir[4];   // sp+64
    alignas(16) float off[4];   // sp+80

    const uint8_t* src =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(obj->points.addr));  // 401420a4
    const int32_t count = obj->pointCount;                                                      // 401420ac
    ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<uint8_t*>(mat)),
                            *reinterpret_cast<const ::kernel::Mat4*>(ctx->viewMatrix));  // 401420b8
    const vec4f m0 = load(mat + 0), m1 = load(mat + 4), m2 = load(mat + 8), m3 = load(mat + 12);

    std::memcpy(in, src, 16);  // 401420c0
    in[3] = 1.0f;
    store(prev, mat4_mul_vec4(m0, m1, m2, m3, load(in)));  // 401420ec..fc
    float zPrev = prev[2];                                 // 40142100
    prev[2] = 0.0f;                                        // 4014210c
    if (count <= 0)
        return;

    const vec4f zAxis = load(::ZUnitVector);
    for (int32_t i = 0; i < count; ++i) {       // t6
        const uint8_t* const p = src + i * 16;  // t1
        if (i == count - 1) {                   // 40142158
            const vec4f a = load(p);
            const vec4f b = load(p - 16);
            const vec4f d = {a.x - b.x, a.y - b.y, a.z - b.z, a.w};  // 4014216c -> sp+160
            store(in, {a.x + d.x, a.y + d.y, a.z + d.z, a.w});       // 4014217c
        } else {
            std::memcpy(in, p + 16, 16);  // 4014215c / 40142190
        }
        in[3] = 1.0f;                                         // 40142188 / 94
        store(cur, mat4_mul_vec4(m0, m1, m2, m3, load(in)));  // 401421ac..bc
        const float zCur = cur[2];                            // 401421c0
        cur[2] = 0.0f;                                        // 401421c4

        const vec4f pv = load(prev);
        const vec4f cv = load(cur);
        vec4f d = {pv.x - cv.x, pv.y - cv.y, pv.z - cv.z, pv.w};  // 401421d0
        const float len2 = d.x * d.x + d.y * d.y + d.z * d.z;     // 401421dc..e8
        const float q = vrsqrt(1.0f, len2);                       // 401421ec
        d = {d.x * q, d.y * q, d.z * q, d.w};                     // 401421f4
        store(dir, d);
        vec4f o = cross3(zAxis, d);                                         // 40142204/08
        o.w = 0.0f;                                                         // 4014220c
        const float half = *reinterpret_cast<const float*>(p + 12) * 0.5f;  // 40142214/18
        o = {o.x * half, o.y * half, o.z * half, o.w * half};               // 40142228
        store(off, o);

        uint8_t* const out = outBuf + (3 * i) * 16;                   // 40142230..40
        store(out, {pv.x + o.x, pv.y + o.y, pv.z + o.z, pv.w});       // 40142268
        *reinterpret_cast<float*>(out + 8) = zPrev;                   // 4014228c
        store(out + 16, {pv.x - o.x, pv.y - o.y, pv.z - o.z, pv.w});  // 40142280
        *reinterpret_cast<float*>(out + 24) = zPrev;

        std::memcpy(prev, cur, 16);  // 401422b8
        zPrev = zCur;                // 401422b4
    }
}

// Exact port of debugDrawPathLines (PREVIEW GAMECORE 0x40142300)
// Name invented: not in the binary
// UPGRADED: mods -- debugDrawPathLines is hookable
inline void debugDrawPathLines(void* obj, void* vertexData) {
    AOM_MOD_HOOK(debugDrawPathLines, obj, vertexData);
    using namespace vu0;
    ::gamecore::DeathTentacleNodeWork* const o = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(obj);
    const uint8_t* const verts = static_cast<const uint8_t*>(vertexData);
    const int32_t n340 = o->motion.curPointIndex;   // 40142334
    const int32_t first = n340 > 0 ? n340 - 1 : 0;  // 40142340..4c
    if (!(n340 < o->endPointIndex))
        return;                                            // 40142344 / 50
    const float* const alpha = o->owner->pointFade.get();  // 40142354

    // 40142360..401423d4: the camera matrix's rigid inverse, rows [R^T | 0], R^T * -t
    const uint8_t* const m = reinterpret_cast<const uint8_t*>(::manager::iosgluGetCameraContext()->viewMatrix);
    const vec4f r0 = load(m + 0), r1 = load(m + 16), r2 = load(m + 32), t = load(m + 48);
    alignas(16) float inv[16] = {r0.x, r1.x, r2.x, 0.0f, r0.y, r1.y, r2.y, 0.0f,
                                 r0.z, r1.z, r2.z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    const float nx = -t.x, ny = -t.y, nz = -t.z;        // 4014236c vf28
    inv[12] = inv[0] * nx + inv[4] * ny + inv[8] * nz;  // 401423b0..bc vf29
    inv[13] = inv[1] * nx + inv[5] * ny + inv[9] * nz;
    inv[14] = inv[2] * nx + inv[6] * ny + inv[10] * nz;

    ::kernel::iosDlPushLayer(23);  // 401423e0
    const int32_t mop = static_cast<int32_t>(static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::manager::texSearchMopByName(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::gamecore::strBossWorm))))));  // 401423f0 (sect-8 .data)
    ::manager::texTransRequest(mop, 0, 0);                                 // 40142400
    ::glEnable(3);
    ::manager::glBegin(8);
    int64_t dc = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosGetCurrentDC())) + 0x164));  // 40142420
    ::manager::glSetReg(::kernel::gsp1::R_ZBUF_1,
                        static_cast<uint64_t>(dc | (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT) |
                                              (1LL << ::kernel::gsp1::ZBUF_ZMSK_SHIFT)));  // 40142424..38
    ::manager::glBlendFunc(5, 6);
    ::glDisable(4);
    ::glEnd();
    ::glZOffset(1.0f);  // 4014245c
    ::glDisable(8);
    ::glEnable(7);
    ::glEnable(0);
    ::glLoadMatrixf(inv);  // 4014247c
    ::manager::glBegin(5);
    ::glNormal3f(0.0f, 0.0f, 1.0f);  // 40142494

    for (int32_t i = first; !(o->endPointIndex < i); ++i) {        // 4014249c / 40142504
        ::glColor4f(1.0f, 1.0f, 1.0f, alpha[i]);                   // 401424bc
        const uint8_t* v = verts + i * 48;                         // s1
        const float* uv = reinterpret_cast<const float*>(v + 32);  // s0 - 4
        for (int k = 0; k < 2; ++k) {                              // s2 = 1..0
            ::manager::glTexCoord2f(uv[0], uv[1]);                 // 401424e8
            ::glVertex4fv(reinterpret_cast<const float*>(v));      // 401424f4
            uv += 2;
            v += 16;
        }
    }
    ::glEnd();  // 40142518
    ::glDisable(0);
    ::manager::glBegin(8);
    dc = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosGetCurrentDC())) + 0x164));  // 40142538
    ::manager::glSetReg(
        ::kernel::gsp1::R_ZBUF_1,
        static_cast<uint64_t>(dc | (::kernel::gslm::PSMZ24 << ::kernel::gsp1::ZBUF_PSM_SHIFT)));  // 40142544
    ::manager::glBlendFunc(5, 6);
    ::glEnd();
    ::kernel::iosDlPopLayer();  // 40142560
}

// Exact port of generateRibbonStripMesh (PREVIEW GAMECORE 0x40142598)
// Name invented: not in the binary
// UPGRADED: mods -- generateRibbonStripMesh is hookable
// a0 obj, a1 this segment's mesh, a2 the previous segment's mesh (0 for the first), a3 the next
// segment's mesh (0 for the last), t0 the first control point of this segment.
inline void generateRibbonStripMesh(::gamecore::DeathTentacleNodeWork* obj, uintptr_t mesh, uintptr_t prevMesh,
                                    int32_t nextMesh, int32_t first) {
    AOM_MOD_HOOK(generateRibbonStripMesh, obj, mesh, prevMesh, nextMesh, first);
    using namespace vu0;
    const int32_t meshA = static_cast<int32_t>(static_cast<uint32_t>(mesh));
    const int32_t meshB = static_cast<int32_t>(static_cast<uint32_t>(prevMesh));
    const auto meshClass = [](int32_t m) {
        return ::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetMeshClass(m))));
    };
    const uint32_t countA = meshClass(meshA)->cols;  // 4014261c
    uint32_t classB = 0;                             // sp+208
    const uint8_t* ctrl = reinterpret_cast<const uint8_t*>(
        static_cast<uintptr_t>(obj->points.addr + static_cast<uint32_t>(first) * 16u));  // s0
    const float* param = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(obj->owner->pointFade.addr + static_cast<uint32_t>(first) * 4u));  // s1
    alignas(16) float mat[16];                                                                        // sp+96
    alignas(16) float in[4];                                                                          // sp+0
    alignas(16) float prev[4];                                                                        // sp+16
    alignas(16) float cur[4];                                                                         // sp+32
    alignas(16) float off[4];                                                                         // sp+80
    ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<uint8_t*>(mat)),
                            *reinterpret_cast<const ::kernel::Mat4*>(ctx->viewMatrix));  // 40142634
    if (meshB != 0)
        classB = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::manager::GetMeshClass(meshB)));  // 40142644
    if (nextMesh != 0)
        static_cast<void>(::manager::GetMeshClass(nextMesh));  // 4014265c
    const vec4f m0 = load(mat + 0), m1 = load(mat + 4), m2 = load(mat + 8), m3 = load(mat + 12);

    std::memcpy(in, ctrl, 16);  // 40142664
    in[3] = 1.0f;
    store(prev, mat4_mul_vec4(m0, m1, m2, m3, load(in)));  // 40142694..a4
    float zPrev = prev[2];                                 // 401426ac
    prev[2] = 0.0f;                                        // 401426b8
    const int32_t count = static_cast<int32_t>(countA);    // 401426b4 blez

    const vec4f zAxis = load(::ZUnitVector);
    for (int32_t i = 0; i < count; ++i) {       // sp+204
        if (i == count - 1 && nextMesh == 0) {  // 401426d8 / e4
            const vec4f a = load(ctrl);
            const vec4f b = load(ctrl - 16);
            const vec4f d = {a.x - b.x, a.y - b.y, a.z - b.z, a.w};  // 401426fc -> sp+160
            store(in, {a.x + d.x, a.y + d.y, a.z + d.z, a.w});       // 40142710
        } else {
            std::memcpy(in, ctrl + 16, 16);  // 401426dc / 40142720
        }
        in[3] = 1.0f;                                         // 40142734
        store(cur, mat4_mul_vec4(m0, m1, m2, m3, load(in)));  // 4014274c..5c
        const float zCur = cur[2];                            // 40142760
        cur[2] = 0.0f;                                        // 40142768

        const vec4f pv = load(prev);
        const vec4f cv = load(cur);
        vec4f d = {pv.x - cv.x, pv.y - cv.y, pv.z - cv.z, pv.w};  // 4014277c
        const float len2 = d.x * d.x + d.y * d.y + d.z * d.z;
        const float q = vrsqrt(1.0f, len2);  // 4014279c
        d = {d.x * q, d.y * q, d.z * q, d.w};
        vec4f o = cross3(zAxis, d);                                            // 401427c4/c8
        o.w = 0.0f;                                                            // 401427cc
        const float half = *reinterpret_cast<const float*>(ctrl + 12) * 0.5f;  // 401427dc..e4
        o = {o.x * half, o.y * half, o.z * half, o.w * half};                  // 401427f4
        store(off, o);

        if (i == 0 && meshB != 0) {  // 40142800 / 08
            // The seam: the first row copies the previous mesh's last row.
            for (uint32_t r = 0; r < 2; ++r) {                                                    // s6
                if (!(first < obj->motion.curPointIndex - 2) && !(obj->endPointIndex < first)) {  // 4014282c / 40
                    const uint32_t dst = meshClass(meshA)->buffers[meshClass(meshA)->bufferIndex] +
                                         r * ((meshClass(meshA)->cols << 6) + 16u);
                    const uint32_t src = meshClass(meshB)->buffers[meshClass(meshB)->bufferIndex] +
                                         (::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(classB)->cols << 6) +
                                         r * ((meshClass(meshB)->cols << 6) + 16u);
                    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dst + 0xEC)) =
                        *::kernel::ps2mem::ps2ptr<const float>(
                            static_cast<std::uint32_t>(src + 0xAC));  // 401428e0 / ec
                } else {
                    *reinterpret_cast<float*>(
                        static_cast<uintptr_t>(meshClass(meshA)->buffers[meshClass(meshA)->bufferIndex] +
                                               r * ((meshClass(meshA)->cols << 6) + 16u) + 0xEC)) = 0.0f;  // 40142934
                }
                const uint32_t dst = meshClass(meshA)->buffers[meshClass(meshA)->bufferIndex] +
                                     r * ((meshClass(meshA)->cols << 6) + 16u);
                const uint32_t src = meshClass(meshB)->buffers[meshClass(meshB)->bufferIndex] +
                                     (::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(classB)->cols << 6) +
                                     r * ((meshClass(meshB)->cols << 6) + 16u);
                std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dst + 0xB0)),
                            ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(src + 0x70)),
                            16);  // 401429d4 / e4
            }
        } else {
            const int32_t pointIdx = first + i;  // s3
            for (uint32_t r = 0; r < 2; ++r) {   // s6
                const uint32_t row = meshClass(meshA)->buffers[meshClass(meshA)->bufferIndex] +
                                     static_cast<uint32_t>(i) * 64u + r * ((meshClass(meshA)->cols << 6) + 16u);
                if (!(pointIdx < obj->motion.curPointIndex - 2) && !(obj->endPointIndex < pointIdx)) {  // 40142a18 / 28
                    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(row + 0xEC)) =
                        *param * 128.0f;  // 40142a74 / 84
                } else {
                    *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(row + 0xEC)) = 0.0f;  // 40142ad0
                }
                if (r == 0) {
                    store(reinterpret_cast<void*>(static_cast<uintptr_t>(row + 0xB0)),
                          {pv.x + o.x, pv.y + o.y, pv.z + o.z, pv.w});  // 40142b24
                } else {
                    store(reinterpret_cast<void*>(static_cast<uintptr_t>(row + 0xB0)),
                          {pv.x - o.x, pv.y - o.y, pv.z - o.z, pv.w});  // 40142b94
                }
                *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(row + 0xB8)) = zPrev;  // 40142bf0
            }
        }

        zPrev = zCur;                // 40142c00
        ctrl += 16;                  // 40142c08
        std::memcpy(prev, cur, 16);  // 40142c30
        prev[2] = 0.0f;              // 40142c3c
        ++param;                     // 40142c2c
    }
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(reinterpret_cast<uint8_t*>(
                                static_cast<uintptr_t>(meshClass(meshA)->buffers[meshClass(meshA)->bufferIndex] + 64))),
                            *reinterpret_cast<const ::kernel::Mat4*>(
                                const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(::UnitMatrix))));  // 40142c6c
}
