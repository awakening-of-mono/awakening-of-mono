#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

inline uint32_t getRealColJudgeFunc(uint8_t* obj);  // game_util/col_judge_func_accessors.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace gamecore {
uint32_t getColiGroupByUserPathWork(uint8_t* obj);
uint32_t getPathColiGroupByType(int pathType);
inline bool moveCtrlWallJudgeFunc(void* collisionRec, const void* wallJudgeCtx);
}

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);
}

// Exact port of chkCurveCollision (RETAIL GAMECORE 0x401FDF80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DEC30 -- each ray goes through ClipCollisionDirectCallBack with the path work's real judge function; character class +0x3E4
// UPGRADED: mods -- chkCurveCollision is hookable
inline int32_t chkCurveCollision(float scale, int32_t tmpWorkAddr) {
    AOM_MOD_HOOK(chkCurveCollision, scale, tmpWorkAddr);
    using namespace vu0;

    ::gamecore::BaseMoveTmpWork* const tmp =
        ::kernel::ps2mem::ps2ptr<::gamecore::BaseMoveTmpWork>(static_cast<std::uint32_t>(tmpWorkAddr));
    alignas(16) float col[4];  // sp+0x00
    alignas(16) float dir[4];  // sp+0x10
    // sp+0x20..0x9F: four ray starts then four ray ends, walked 16 bytes at a time by the loop.
    alignas(16) float rays[8][4];
    int32_t results[4];              // sp+0xA0
    alignas(16) uint8_t hitRec[80];  // sp+0xB0

    uint32_t obj = tmp->layoutClass.addr;
    const float* quat = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(obj)->quatPtr.addr));
    vec4f q = load(quat);
    vec4f c;
    c.x = 2.0f * (q.z * q.x - q.w * q.y);
    c.y = 2.0f * (q.z * q.y + q.x * q.w);
    c.z = (0.0f - q.x * q.x - q.y * q.y) * 2.0f + 1.0f;
    c.w = 0.0f;
    store(col, c);

    vec4f d = cross3(load(col), load(::YUnitVector));
    store(dir, d);
    d = load(dir);
    float invLen = vrsqrt(1.0f, d.x * d.x + d.y * d.y + d.z * d.z);
    d.x = d.x * invLen * scale;
    d.y = d.y * invLen * scale;
    d.z = d.z * invLen * scale;
    store(dir, d);

    float sphereRadius =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(tmp->characterClass.addr))
            ->collisionSphereRadius;
    c = load(col);
    c.x *= sphereRadius;
    c.y *= sphereRadius;
    c.z *= sphereRadius;
    store(col, c);

    std::memset(results, 0, 16);

    const float* base = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(obj)->posPtr.addr));
    store(rays[0], vadd_xyz(load(base), load(col)));
    std::memcpy(rays[1], base, 16);
    store(rays[2], vadd_xyz(load(base), load(col)));
    std::memcpy(rays[3], base, 16);
    vec4f dv = load(dir);
    store(rays[4], vadd_xyz(load(rays[0]), dv));
    store(rays[5], vadd_xyz(load(rays[1]), dv));
    vec4f e = load(rays[2]);
    store(rays[6], vec4f{e.x - dv.x, e.y - dv.y, e.z - dv.z, e.w});
    e = load(rays[3]);
    store(rays[7], vec4f{e.x - dv.x, e.y - dv.y, e.z - dv.z, e.w});

    for (int32_t i = 0; i < 4; i++) {
        rays[i][3] = 1.0f;
        rays[4 + i][3] = 1.0f;
        uint8_t* const pathWork = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->pathWork.addr));
        const uint32_t coliGroup = gamecore::getColiGroupByUserPathWork(pathWork);
        const uint32_t judgeFunc = ::getRealColJudgeFunc(pathWork);
        if (::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(hitRec), rays[i], rays[4 + i],
                                                   static_cast<int32_t>(coliGroup), nullptr, nullptr, nullptr,
                                                   aomcc_clip_ccdRecFn(judgeFunc), nullptr) != 0) {
            results[i] = 1;
        }
    }

    if (results[0] != 0 && results[1] != 0 && results[2] != 0 && results[3] != 0)
        return 1;
    if (results[0] != 0 && results[1] != 0)
        return 3;
    if (results[2] != 0 && results[3] != 0)
        return 2;
    return 0;
}

// Exact port of computeQuaternionCollisionTransform (RETAIL GAMECORE 0x401FDB98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DE830 -- user path work +0x3E0/+0x3E8/+0x3C50; radians to degrees by one multiply (x * 0x42652EE0)
// UPGRADED: mods -- computeQuaternionCollisionTransform is hookable
inline int32_t computeQuaternionCollisionTransform(float angle, uint8_t* obj, uint8_t* outVec, uint8_t* ctx1,
                                                   uint8_t* ctx2, uint8_t* matSrc, uint8_t* dirSrc, uint8_t* posSrc,
                                                   uint8_t* extraCtx) {
    AOM_MOD_HOOK(computeQuaternionCollisionTransform, angle, obj, outVec, ctx1, ctx2, matSrc, dirSrc, posSrc, extraCtx);
    using namespace vu0;

    // HOST EQUIVALENT (32-bit-handle boundary): sp+176/224/304 reach the MANAGER clip call as
    // 32-bit addresses, so the 464-byte frame is backed by the low-4GB arena, as in
    // updateFastLegCtrlWork.
    static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(464, 0x40);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_frame);
    uint8_t* s0_quat = stack + 48;     // sp+48
    uint8_t* s0_mcol = stack + 16;     // sp+16
    uint8_t* backOffset = stack + 64;  // sp+64
    uint8_t* sideOffset = stack + 80;  // sp+80
    uint8_t* av = stack + 32;          // sp+32
    uint8_t* v1_mat = stack + 240;     // sp+240
    uint8_t* s1_tmat = stack + 304;    // sp+304
    uint8_t* s0_pos = stack + 224;     // sp+224
    uint8_t* s2_buf = stack + 96;      // sp+96
    uint8_t* a0_buf = stack + 176;     // sp+176

    float f20 = angle;
    uint8_t* s1 = matSrc;
    uint8_t* s2 = dirSrc;
    uint8_t* s3 = outVec;
    uint8_t* s4 = ctx1;
    uint8_t* s5 = ctx2;
    uint8_t* s6 = obj;
    ::gamecore::UserPathWork* const s6Obj = reinterpret_cast<::gamecore::UserPathWork*>(s6);
    uint8_t* s7 = extraCtx;

    // 0x401DE894 R_MIPS_26 sect=0 name='GetQuaternionByAxisDirZY' -> KERNEL 0x4000DC80; its
    // a2 is the DATA import 'YUnitVector' (HI16 0x401DE834 / LO16 0x401DE88C, sym.addr
    // 0x00033060) = (0,1,0,0), a Y-up secondary axis rather than the Z axis the old name said.
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(s0_quat), reinterpret_cast<const float*>(s2),
                                       ::YUnitVector);

    // Copy posSrc (t2) to stack
    std::memcpy(av, posSrc, 16);

    // === VU0: Quaternion to rotation matrix column 0 ===
    // Load quaternion {I,J,K,S} from func output
    vec4f vf4 = load(s0_quat);   // {I, J, K, S}
    vec4f vf5 = vmul(vf4, vf4);  // {I^2, J^2, K^2, S^2}
    vec4f vf6 = vmr32(vf4);      // {J, K, S, I}
    vec4f vf7 = vmul(vf6, vf4);  // {J*I, K*J, S*K, I*S}
    vf6 = vmr32(vf6);            // {K, S, I, J}
    vec4f vf8 = vmul(vf6, vf4);  // {K*I, S*J, I*K, J*S}

    // Build column 0
    // vf6.x = vf7.x - vf7.z = IJ - SK
    float m00_y = vf7.x - vf7.z;  // 2*(IJ - SK) after vmulbc
    // vf6.x = -(vf5.y + vf5.z) = -(J^2 + K^2)
    float m00_x = -(vf5.y + vf5.z);  // 1 - 2(J^2+K^2) after +1
    // vf6.z = vf8.z + vf8.w = IK + JS
    float m00_z = vf8.z + vf8.w;  // 2*(IK + JS) after vmulbc

    // Multiply xyz by 2, add 1 to x
    m00_x = 2.0f * m00_x + 1.0f;
    m00_y = 2.0f * m00_y;
    m00_z = 2.0f * m00_z;

    vec4f matCol0 = {m00_x, m00_y, m00_z, 0.0f};
    store(s0_mcol, matCol0);

    // === Scale parameters by object fields ===
    // f0 = -(path work [p_3C8] + f20) → vf6 broadcast → scale s2
    float negScale1 = -(*(&s6Obj->attainRange[2]) + f20);
    vec4f vf5_b = load(s2);
    vf5_b = vmulbc_x(vf5_b, {negScale1, negScale1, negScale1, negScale1});
    store(backOffset, vf5_b);

    // f1 = -(path work [p_3C0]) → vf6 broadcast → scale matCol0
    float negScale2 = -(*(&s6Obj->attainRange[0]));
    vec4f vf5_c = load(s0_mcol);
    vf5_c = vmulbc_x(vf5_c, {negScale2, negScale2, negScale2, negScale2});
    store(sideOffset, vf5_c);

    // === Accumulate position ===
    vec4f vf5_d = load(av);
    vec4f vf6_d = load(backOffset);
    vf5_d = vadd_xyz(vf5_d, vf6_d);  // vadd.xyz
    store(av, vf5_d);

    vf5_d = load(av);
    vf6_d = load(sideOffset);
    vf5_d = vadd_xyz(vf5_d, vf6_d);
    store(av, vf5_d);

    vec4f vf8_m = load(av);
    vec4f matSrcRow0 = load(s1 + 0);
    vec4f matSrcRow1 = load(s1 + 16);
    vec4f matSrcRow2 = load(s1 + 32);
    vec4f matSrcRow3 = load(s1 + 48);
    vec4f result = mat4_mul_vec4(matSrcRow0, matSrcRow1, matSrcRow2, matSrcRow3, vf8_m);
    store(s3, result);

    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(s4), *reinterpret_cast<const ::kernel::Mat4*>(s1),
                                *reinterpret_cast<const ::kernel::Mat4*>(s2));

    uint8_t* v0_obj = reinterpret_cast<uint8_t*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    ::manager::CharacterClass* v0_obj2 = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(v0_obj));

    *reinterpret_cast<float*>(stack + 368) = v0_obj2->slopeLimitAngle * __builtin_bit_cast(float, 0x42652EE0u);

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                             reinterpret_cast<const ::manager::LayoutClass*>(s5)->quatPtr.addr)),  // 0x401DE9B8
                         r0, r1, r2);
        vec4f pos = load(::kernel::ps2mem::ps2ptr<std::uint8_t>(
            reinterpret_cast<const ::manager::LayoutClass*>(s5)->posPtr.addr));  // 0x401DE9BC
        pos.w = 1.0f;                                                            // 0x401DEA40 vmove.w vf4,vf0
        store(v1_mat + 0, r0);
        store(v1_mat + 16, r1);
        store(v1_mat + 32, r2);
        store(v1_mat + 48, pos);
    }
    {
        const vec4f row3 = load(v1_mat + 48);
        const vec4f negPos = {-row3.x, -row3.y, -row3.z, 0.0f};
        const vec4f r0 = load(v1_mat), r1 = load(v1_mat + 16), r2 = load(v1_mat + 32);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};  // 0x401DEA60..A98 MMI transpose
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f t = mat4_mul_vec4(c0, c1, c2, vec4f{0.0f, 0.0f, 0.0f, 1.0f}, negPos);
        t.w = 1.0f;
        store(s1_tmat + 0, c0);
        store(s1_tmat + 16, c1);
        store(s1_tmat + 32, c2);
        store(s1_tmat + 48, t);
    }

    store(av, mat4_mul_vec4(load(s1_tmat), load(s1_tmat + 16), load(s1_tmat + 32), load(s1_tmat + 48), load(s3)));
    std::memcpy(s0_pos, av, 16);
    *reinterpret_cast<float*>(s0_pos + 4) = 0.0f;  // 0x401DEAFC sw zero,228(sp): .y only
    store(s0_pos, mat4_mul_vec4(load(v1_mat), load(v1_mat + 16), load(v1_mat + 32), load(v1_mat + 48), load(s0_pos)));

    // === Collision/path test chain ===
    float f12_sum = (*(&v0_obj2->collisionSphereRadius) + *(&v0_obj2->collisionSphereLocal[2])) + 1.0f;

    int32_t testResult = ::manager::ClipCollisionFinderWithKeepSlopeLimitCB(
        a0_buf, ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(s5)->posPtr.addr),
        s0_pos, &v0_obj2->collisionFinderCount, nullptr,
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::moveCtrlWallJudgeFunc),  // moveCtrlWallJudgeFunc
        0, s1_tmat, f12_sum);
    if (testResult != 0)
        return 0;

    uint32_t coliGroup = gamecore::getColiGroupByUserPathWork(s6);

    const int64_t hitCurve = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(s2_buf),
        reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(reinterpret_cast<const ::manager::LayoutClass*>(s5)->posPtr.addr))),
        reinterpret_cast<float*>(s0_pos), static_cast<int32_t>(coliGroup),
        nullptr,                                                                          // t0 = filterCb
        nullptr,                                                                          // t1 = preCb
        nullptr,                                                                          // t2 = sweepCb
        reinterpret_cast<int32_t (*)(void*, void*)>(&::gamecore::moveCtrlWallJudgeFunc),  // t3 = recCb
        s1_tmat);                                                                         // 0(sp) = userArg
    if (hitCurve != 0)
        return 0;

    uint32_t objId = *(reinterpret_cast<uint32_t*>(&s6Obj->areaIdx));
    uint32_t pathGroup = gamecore::getPathColiGroupByType(static_cast<int>(objId));

    testResult = static_cast<int32_t>(
        ::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(s2_buf),
                                       reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                           reinterpret_cast<const ::manager::LayoutClass*>(s5)->posPtr.addr)),
                                       reinterpret_cast<float*>(s0_pos), static_cast<int32_t>(pathGroup)));
    if (testResult != 0)
        return 0;

    pathGroup = gamecore::getPathColiGroupByType(static_cast<int>(objId));
    testResult = static_cast<int32_t>(
        ::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(s2_buf), reinterpret_cast<float*>(s0_pos),
                                       reinterpret_cast<float*>(s7), static_cast<int32_t>(pathGroup)));
    if (testResult != 0)
        return 0;

    return 1;
}
