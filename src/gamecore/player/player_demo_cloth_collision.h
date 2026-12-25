#pragma once
#include "player_demo_cloth_collision_struct.h"
#include "../demo/demo_common_decls.h"
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::ps2lowp -- sub-64KB scratch at 0x7c20
#include "../../kernel/math/ios_math_constants.h"  // ::UnitMatrix
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                       std::int32_t flags);
}

namespace gamecore {

// Exact port of demoClothFloorTable1Collision (RETAIL GAMECORE 0x4017F1F0), unnamed FUN_4017f1f0
// Name invented: not in the binary
// UPGRADED: mods -- demoClothFloorTable1Collision is hookable
// The demo-addition cloth collision nico_setPlayerDemoAdditionClothCollisionFloorTable1 installs:
// a cylinder about the local z axis (radius 0.3), frame at (-300, 11.3, -277.25) turned 0x4000 about y.
inline int32_t demoClothFloorTable1Collision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothFloorTable1Collision, pos);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40),
                              *reinterpret_cast<const ::kernel::Mat4*>(&::UnitMatrix[0]), -300.0f,
                              __builtin_bit_cast(float, 0x4134ccccu), __builtin_bit_cast(float, 0xc38aa000u));
    ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40),
                                    16384);
    const vec4f t = load(sp40[3]);
    const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
    const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
    row3.w = 1.0f;
    store(sp0[0], c0);
    store(sp0[1], c1);
    store(sp0[2], c2);
    store(sp0[3], row3);
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    const float radSq = ps2_fadd(ps2_fmul(local.x, local.x), ps2_fmul(local.y, local.y));
    if (!(radSq < __builtin_bit_cast(float, 0x3db851eau)))
        return 0;
    const float s = ps2_div(__builtin_bit_cast(float, 0x3e999999u), ps2_sqrt(radSq));
    local.x = ps2_fmul(local.x, s);
    local.y = ps2_fmul(local.y, s);
    store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
    return 1;
}

// Exact port of demoClothFloorTableCollision (RETAIL GAMECORE 0x4017F940), unnamed FUN_4017f940
// Name invented: not in the binary
// UPGRADED: mods -- demoClothFloorTableCollision is hookable
// nico_setPlayerDemoAdditionClothCollisionFloorTable's cylinder: radius 0.2, frame at (-300, 11.2, -277.37).
inline int32_t demoClothFloorTableCollision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothFloorTableCollision, pos);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40),
                              *reinterpret_cast<const ::kernel::Mat4*>(&::UnitMatrix[0]), -300.0f,
                              __builtin_bit_cast(float, 0x41333333u), __builtin_bit_cast(float, 0xc38aaf5cu));
    ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40),
                                    16384);
    const vec4f t = load(sp40[3]);
    const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
    const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
    row3.w = 1.0f;
    store(sp0[0], c0);
    store(sp0[1], c1);
    store(sp0[2], c2);
    store(sp0[3], row3);
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    const float radSq = ps2_fadd(ps2_fmul(local.x, local.x), ps2_fmul(local.y, local.y));
    if (!(radSq < __builtin_bit_cast(float, 0x3d23d708u)))
        return 0;
    const float s = ps2_div(__builtin_bit_cast(float, 0x3e4cccccu), ps2_sqrt(radSq));
    local.x = ps2_fmul(local.x, s);
    local.y = ps2_fmul(local.y, s);
    store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
    return 1;
}

// Exact port of demoClothHomeBaseFloorCollision (RETAIL GAMECORE 0x4017FAE0), unnamed FUN_4017fae0
// Name invented: not in the binary
// UPGRADED: mods -- demoClothHomeBaseFloorCollision is hookable
// The compare runs in double (fptodp / dpcmp) against the .rodata double 9.01 at 0x402308E0.
inline int32_t demoClothHomeBaseFloorCollision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothHomeBaseFloorCollision, pos);
    float& y = *reinterpret_cast<float*>(pos + 4);
    if (static_cast<double>(y) < 9.01) {
        y = __builtin_bit_cast(float, 0x411028f5u);
        return 1;
    }
    return 0;
}

// Exact port of demoClothEvisFloorCollision (RETAIL GAMECORE 0x4017FD38), unnamed FUN_4017fd38
// Name invented: not in the binary
// UPGRADED: mods -- demoClothEvisFloorCollision is hookable
inline int32_t demoClothEvisFloorCollision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothEvisFloorCollision, pos);
    const float floorY = __builtin_bit_cast(float, 0xc12d1eb8u);
    float& y = *reinterpret_cast<float*>(pos + 4);
    if (!(y < floorY))
        return 0;
    y = floorY;
    return 1;
}

// Exact port of demoClothLastBattleEvisFloorCollision (RETAIL GAMECORE 0x401806E8), unnamed FUN_401806e8
// Name invented: not in the binary
// UPGRADED: mods -- demoClothLastBattleEvisFloorCollision is hookable
inline int32_t demoClothLastBattleEvisFloorCollision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothLastBattleEvisFloorCollision, pos);
    const float floorY = __builtin_bit_cast(float, 0xc26f3333u);
    float& y = *reinterpret_cast<float*>(pos + 4);
    if (!(y < floorY))
        return 0;
    y = floorY;
    return 1;
}

// Exact port of demoClothLastBattleEvisFloor2Collision (RETAIL GAMECORE 0x40180718), unnamed FUN_40180718
// Name invented: not in the binary
// UPGRADED: mods -- demoClothLastBattleEvisFloor2Collision is hookable
// Below the floor and past the z wall: snap to whichever face is nearer.
inline int32_t demoClothLastBattleEvisFloor2Collision(uint8_t* pos) {
    AOM_MOD_HOOK(demoClothLastBattleEvisFloor2Collision, pos);
    const float floorY = __builtin_bit_cast(float, 0xc26feb85u);
    const float wallZ = __builtin_bit_cast(float, 0x44ff2e66u);
    float& y = *reinterpret_cast<float*>(pos + 4);
    float& z = *reinterpret_cast<float*>(pos + 8);
    if (!(y < floorY))
        return 0;
    if (!(wallZ < z))
        return 0;
    float dy = ::vu0::ps2_fsub(y, floorY);
    if (dy < 0.0f)
        dy = -dy;
    float dz = ::vu0::ps2_fsub(z, wallZ);
    if (dz < 0.0f)
        dz = -dz;
    if (dy < dz)
        y = floorY;
    else
        z = wallZ;
    return 1;
}

// Exact port of demoClothRightArmCollision (RETAIL GAMECORE 0x4017F390), unnamed FUN_4017f390
// Name invented: not in the binary
// UPGRADED: mods -- demoClothRightArmCollision is hookable
// arg: {obj, radius}. A cylinder about the local z axis of bone 23 (rotZ -0x2000, rotX 0xE38, up 0.3),
// radius arg->radius + 0.3, for local z below 0.3.
inline int32_t demoClothRightArmCollision(uint8_t* pos, uint32_t arg) {
    AOM_MOD_HOOK(demoClothRightArmCollision, pos, arg);
    using namespace vu0;
    const float k03 = __builtin_bit_cast(float, 0x3e999999u);
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    const uint8_t* const a = ::kernel::ps2mem::ps2ptr<uint8_t>(arg);
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(a)));
    const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[23];
    ::kernel::iosMulRotMatrixZInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, -8192);
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40),
                                    3640);
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40), 0.0f,
                              k03, 0.0f);
    const vec4f t = load(sp40[3]);
    const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
    const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
    row3.w = 1.0f;
    store(sp0[0], c0);
    store(sp0[1], c1);
    store(sp0[2], c2);
    store(sp0[3], row3);
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    if (!(local.z < k03))
        return 0;
    const vec4f sq = vmul(local, local);
    const float radSq = vaddbc_y(sq, sq).x;
    const float rad = ps2_fadd(reinterpret_cast<const ::gamecore::PlayerDemoClothCollision*>(a)->radius, k03);
    if (!(radSq < ps2_fmul(rad, rad)))
        return 0;
    const float s = ps2_div(rad, ps2_sqrt(radSq));
    local.x = ps2_fmul(local.x, s);
    local.y = ps2_fmul(local.y, s);
    store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
    return 1;
}

// Exact port of demoClothRightHandAndSwordCollision (RETAIL GAMECORE 0x4017F560), unnamed FUN_4017f560
// Name invented: not in the binary
// UPGRADED: mods -- demoClothRightHandAndSwordCollision is hookable
// demoClothRightArmCollision's cylinder, then a second one (radius 0.31) about the motion node 0x10000
// frame (rotZ 0x238E, up 0.3) for local z above 0.
inline int32_t demoClothRightHandAndSwordCollision(uint8_t* pos, uint32_t arg) {
    AOM_MOD_HOOK(demoClothRightHandAndSwordCollision, pos, arg);
    using namespace vu0;
    const float k03 = __builtin_bit_cast(float, 0x3e999999u);
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    alignas(16) float sp90[4][4];
    alignas(16) float spD0[4][4];
    alignas(16) float quat[4];     // sp+128
    alignas(16) float nodePos[4];  // sp+272
    bool hit = false;
    const uint8_t* const a = ::kernel::ps2mem::ps2ptr<uint8_t>(arg);
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(a)));
    const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[23];
    ::kernel::iosMulRotMatrixZInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, -8192);
    ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40),
                                    3640);
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), *reinterpret_cast<::kernel::Mat4*>(sp40), 0.0f,
                              k03, 0.0f);
    {
        const vec4f t = load(sp40[3]);
        const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
        row3.w = 1.0f;
        store(sp0[0], c0);
        store(sp0[1], c1);
        store(sp0[2], c2);
        store(sp0[3], row3);
    }
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    if (local.z < k03) {
        const vec4f sq = vmul(local, local);
        const float radSq = vaddbc_y(sq, sq).x;
        const float rad = ps2_fadd(reinterpret_cast<const ::gamecore::PlayerDemoClothCollision*>(a)->radius, k03);
        if (radSq < ps2_fmul(rad, rad)) {
            const float s = ps2_div(rad, ps2_sqrt(radSq));
            local.x = ps2_fmul(local.x, s);
            local.y = ps2_fmul(local.y, s);
            store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
            hit = true;
        }
    }

    ::manager::GetMotionNodeQuaternionPos(
        quat, nodePos, ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<const uint32_t*>(a)), 0x10000, 1);
    {
        vec4f q0, q1, q2;
        quat_matrix_rows(load(reinterpret_cast<const uint8_t*>(quat)), q0, q1, q2);
        store(spD0[0], q0);
        store(spD0[1], q1);
        store(spD0[2], q2);
        const vec4f p = load(reinterpret_cast<const uint8_t*>(nodePos));
        store(spD0[3], {p.x, p.y, p.z, 1.0f});
    }
    ::kernel::iosMulRotMatrixZInt16(*reinterpret_cast<::kernel::Mat4*>(spD0), *reinterpret_cast<::kernel::Mat4*>(spD0),
                                    9102);
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(spD0), *reinterpret_cast<::kernel::Mat4*>(spD0), 0.0f,
                              k03, 0.0f);
    {
        const vec4f t = load(spD0[3]);
        const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f r0 = load(spD0[0]), r1 = load(spD0[1]), r2 = load(spD0[2]);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
        row3.w = 1.0f;
        store(sp90[0], c0);
        store(sp90[1], c1);
        store(sp90[2], c2);
        store(sp90[3], row3);
    }
    vec4f local2 = mat4_mul_vec4(load(sp90[0]), load(sp90[1]), load(sp90[2]), load(sp90[3]), load(pos));
    if (!(0.0f < local2.z))
        return hit;
    const vec4f sq2 = vmul(local2, local2);
    const float radSq2 = vaddbc_y(sq2, sq2).x;
    if (!(radSq2 < __builtin_bit_cast(float, 0x3dc4d011u)))
        return hit;
    const float scale2 = ps2_div(__builtin_bit_cast(float, 0x3e9eb851u), ps2_sqrt(radSq2));
    local2.x = ps2_fmul(local2.x, scale2);
    local2.y = ps2_fmul(local2.y, scale2);
    store(pos, mat4_mul_vec4(load(spD0[0]), load(spD0[1]), load(spD0[2]), load(spD0[3]), local2));
    return hit | 1;
}

// Exact port of demoClothRightFootAndHomeBaseFloorCollision (RETAIL GAMECORE 0x4017FB48), unnamed FUN_4017fb48
// Name invented: not in the binary
// UPGRADED: mods -- demoClothRightFootAndHomeBaseFloorCollision is hookable
// arg: the obj. Bone 6 (lc+0x164 inverse, lc+0x158 world): a node at local z < 0 is held at local
// x <= -0.07; bone 5: a 0.07 cylinder for local z < 0; then demoClothHomeBaseFloorCollision's floor.
inline int32_t demoClothRightFootAndHomeBaseFloorCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothRightFootAndHomeBaseFloorCollision, pos, obj);
    using namespace vu0;
    const float kEdge = __builtin_bit_cast(float, 0xbd8f5c28u);
    bool hit = false;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const ::kernel::Mat4* const inv = lc->nodeMatrices10.get();
    const ::kernel::Mat4* const fwd = lc->nodeMatrices2.get();
    vec4f l6 = mat4_mul_vec4(load(inv[6].m[0]), load(inv[6].m[1]), load(inv[6].m[2]), load(inv[6].m[3]), load(pos));
    if (l6.z < 0.0f && kEdge < l6.x) {
        l6.x = kEdge;
        store(pos, mat4_mul_vec4(load(fwd[6].m[0]), load(fwd[6].m[1]), load(fwd[6].m[2]), load(fwd[6].m[3]), l6));
        hit = true;
    }
    vec4f l5 = mat4_mul_vec4(load(inv[5].m[0]), load(inv[5].m[1]), load(inv[5].m[2]), load(inv[5].m[3]), load(pos));
    if (l5.z < 0.0f) {
        const vec4f sq = vmul(l5, l5);
        const float radSq = vaddbc_y(sq, sq).x;
        if (radSq < __builtin_bit_cast(float, 0x3ba0902bu)) {
            const float s = ps2_div(__builtin_bit_cast(float, 0x3d8f5c28u), ps2_sqrt(radSq));
            l5.x = ps2_fmul(l5.x, s);
            l5.y = ps2_fmul(l5.y, s);
            store(pos, mat4_mul_vec4(load(fwd[5].m[0]), load(fwd[5].m[1]), load(fwd[5].m[2]), load(fwd[5].m[3]), l5));
            hit |= true;
        }
    }
    bool floor = false;
    float& y = *reinterpret_cast<float*>(pos + 4);
    if (static_cast<double>(y) < 9.01) {  // .rodata double 0x402308E8
        y = __builtin_bit_cast(float, 0x411028f5u);
        floor = true;
    }
    return hit | floor;
}

// Exact port of demoClothRightHandCollision (RETAIL GAMECORE 0x4017FD68), unnamed FUN_4017fd68
// Name invented: not in the binary
// UPGRADED: mods -- demoClothRightHandCollision is hookable
// arg: the obj. A 0.18 cylinder about the local z axis of bone 24 moved 0.15 along x.
inline int32_t demoClothRightHandCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothRightHandCollision, pos, obj);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[24];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, __builtin_bit_cast(float, 0x3e199999u),
                              0.0f, 0.0f);
    const vec4f t = load(sp40[3]);
    const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
    const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
    row3.w = 1.0f;
    store(sp0[0], c0);
    store(sp0[1], c1);
    store(sp0[2], c2);
    store(sp0[3], row3);
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    const vec4f sq = vmul(local, local);
    const float radSq = vaddbc_y(sq, sq).x;
    if (!(radSq < __builtin_bit_cast(float, 0x3d04b5dau)))
        return 0;
    const float s = ps2_div(__builtin_bit_cast(float, 0x3e3851eau), ps2_sqrt(radSq));
    local.x = ps2_fmul(local.x, s);
    local.y = ps2_fmul(local.y, s);
    store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
    return 1;
}

// Exact port of demoClothRightHandYCollision (RETAIL GAMECORE 0x4017FEF8), unnamed FUN_4017fef8
// Name invented: not in the binary
// UPGRADED: mods -- demoClothRightHandYCollision is hookable
// arg: the obj. demoClothRightHandCollision's cylinder moved 0.15 along y instead of x, then the
// whole of demoClothRightFootAndHomeBaseFloorCollision inlined (.rodata double 0x402308F0).
inline int32_t demoClothRightHandYCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothRightHandYCollision, pos, obj);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    int32_t hand = 0;
    {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[24];
        ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, 0.0f,
                                  __builtin_bit_cast(float, 0x3e199999u), 0.0f);
        const vec4f t = load(sp40[3]);
        const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
        row3.w = 1.0f;
        store(sp0[0], c0);
        store(sp0[1], c1);
        store(sp0[2], c2);
        store(sp0[3], row3);
        vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
        const vec4f sq = vmul(local, local);
        const float radSq = vaddbc_y(sq, sq).x;
        if (radSq < __builtin_bit_cast(float, 0x3d04b5dau)) {
            const float s = ps2_div(__builtin_bit_cast(float, 0x3e3851eau), ps2_sqrt(radSq));
            local.x = ps2_fmul(local.x, s);
            local.y = ps2_fmul(local.y, s);
            store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
            hand = 1;
        }
    }
    const float kEdge = __builtin_bit_cast(float, 0xbd8f5c28u);
    int32_t hit = 0;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const ::kernel::Mat4* const inv6 = lc->nodeMatrices10.get();
    const ::kernel::Mat4* const fwd = lc->nodeMatrices2.get();
    vec4f l6 = mat4_mul_vec4(load(inv6[6].m[0]), load(inv6[6].m[1]), load(inv6[6].m[2]), load(inv6[6].m[3]), load(pos));
    if (l6.z < 0.0f && kEdge < l6.x) {
        l6.x = kEdge;
        store(pos, mat4_mul_vec4(load(fwd[6].m[0]), load(fwd[6].m[1]), load(fwd[6].m[2]), load(fwd[6].m[3]), l6));
        hit = 1;
    }
    vec4f l5 = mat4_mul_vec4(load(inv6[5].m[0]), load(inv6[5].m[1]), load(inv6[5].m[2]), load(inv6[5].m[3]), load(pos));
    if (l5.z < 0.0f) {
        const vec4f sq = vmul(l5, l5);
        const float radSq = vaddbc_y(sq, sq).x;
        if (radSq < __builtin_bit_cast(float, 0x3ba0902bu)) {
            const float s = ps2_div(__builtin_bit_cast(float, 0x3d8f5c28u), ps2_sqrt(radSq));
            l5.x = ps2_fmul(l5.x, s);
            l5.y = ps2_fmul(l5.y, s);
            store(pos, mat4_mul_vec4(load(fwd[5].m[0]), load(fwd[5].m[1]), load(fwd[5].m[2]), load(fwd[5].m[3]), l5));
            hit |= 1;
        }
    }
    int32_t floor = 0;
    float& y = *reinterpret_cast<float*>(pos + 4);
    if (static_cast<double>(y) < 9.01) {
        y = __builtin_bit_cast(float, 0x411028f5u);
        floor = 1;
    }
    return hand | hit | floor;
}

// Exact port of demoClothHandCollision (RETAIL GAMECORE 0x40180260), unnamed FUN_40180260
// Name invented: not in the binary
// UPGRADED: mods -- demoClothHandCollision is hookable
// arg: the obj. Two 0.18 cylinders: bone 24 moved +0.15 along x, then bone 16 moved -0.15.
inline int32_t demoClothHandCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothHandCollision, pos, obj);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    bool hit = false;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const int32_t bones[2] = {24, 16};
    const float offsets[2] = {__builtin_bit_cast(float, 0x3e199999u), __builtin_bit_cast(float, 0xbe199999u)};
    for (int i = 0; i < 2; ++i) {
        const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[bones[i]];
        ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, offsets[i], 0.0f, 0.0f);
        const vec4f t = load(sp40[3]);
        const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
        row3.w = 1.0f;
        store(sp0[0], c0);
        store(sp0[1], c1);
        store(sp0[2], c2);
        store(sp0[3], row3);
        vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
        const vec4f sq = vmul(local, local);
        const float radSq = vaddbc_y(sq, sq).x;
        if (radSq < __builtin_bit_cast(float, 0x3d04b5dau)) {
            const float s = ps2_div(__builtin_bit_cast(float, 0x3e3851eau), ps2_sqrt(radSq));
            local.x = ps2_fmul(local.x, s);
            local.y = ps2_fmul(local.y, s);
            store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
            hit |= true;
        }
    }
    return hit;
}

// Exact port of demoClothLeftHandYCollision (RETAIL GAMECORE 0x40180558), unnamed FUN_40180558
// Name invented: not in the binary
// UPGRADED: mods -- demoClothLeftHandYCollision is hookable
// arg: the obj. A 0.18 cylinder (test radius 0.2) on bone 16 moved -0.15 along x.
inline int32_t demoClothLeftHandYCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothLeftHandYCollision, pos, obj);
    using namespace vu0;
    alignas(16) float sp0[4][4];
    alignas(16) float sp40[4][4];
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const ::kernel::Mat4& bone = lc->nodeMatrices2.get()[16];
    ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(sp40), bone, __builtin_bit_cast(float, 0xbe199999u),
                              0.0f, 0.0f);
    const vec4f t = load(sp40[3]);
    const vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
    const vec4f r0 = load(sp40[0]), r1 = load(sp40[1]), r2 = load(sp40[2]);
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f row3 = mat4_mul_vec4(c0, c1, c2, VF00, nt);
    row3.w = 1.0f;
    store(sp0[0], c0);
    store(sp0[1], c1);
    store(sp0[2], c2);
    store(sp0[3], row3);
    vec4f local = mat4_mul_vec4(load(sp0[0]), load(sp0[1]), load(sp0[2]), load(sp0[3]), load(pos));
    const vec4f sq = vmul(local, local);
    const float radSq = vaddbc_y(sq, sq).x;
    if (!(radSq < __builtin_bit_cast(float, 0x3d23d708u)))
        return 0;
    const float s = ps2_div(__builtin_bit_cast(float, 0x3e3851eau), ps2_sqrt(radSq));
    local.x = ps2_fmul(local.x, s);
    local.y = ps2_fmul(local.y, s);
    store(pos, mat4_mul_vec4(load(sp40[0]), load(sp40[1]), load(sp40[2]), load(sp40[3]), local));
    return 1;
}

// Exact port of demoClothLastBattleEvisFloor2FootCollision (RETAIL GAMECORE 0x40180790), unnamed FUN_40180790
// Name invented: not in the binary
// UPGRADED: mods -- demoClothLastBattleEvisFloor2FootCollision is hookable
// arg: the obj. demoClothLastBattleEvisFloor2Collision's floor/wall snap, then the bone-6 clamp and
// bone-5 cylinder of demoClothRightFootAndHomeBaseFloorCollision, both inlined.
inline int32_t demoClothLastBattleEvisFloor2FootCollision(uint8_t* pos, uint32_t obj) {
    AOM_MOD_HOOK(demoClothLastBattleEvisFloor2FootCollision, pos, obj);
    using namespace vu0;
    bool snap = false;
    {
        const float floorY = __builtin_bit_cast(float, 0xc26feb85u);
        const float wallZ = __builtin_bit_cast(float, 0x44ff2e66u);
        float& y = *reinterpret_cast<float*>(pos + 4);
        float& z = *reinterpret_cast<float*>(pos + 8);
        if (y < floorY && wallZ < z) {
            float dy = ps2_fsub(y, floorY);
            if (dy < 0.0f)
                dy = -dy;
            float dz = ps2_fsub(z, wallZ);
            if (dz < 0.0f)
                dz = -dz;
            if (dy < dz)
                y = floorY;
            else
                z = wallZ;
            snap = true;
        }
    }
    const float kEdge = __builtin_bit_cast(float, 0xbd8f5c28u);
    bool hit = false;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    const ::kernel::Mat4* const inv = lc->nodeMatrices10.get();
    const ::kernel::Mat4* const fwd = lc->nodeMatrices2.get();
    vec4f l6 = mat4_mul_vec4(load(inv[6].m[0]), load(inv[6].m[1]), load(inv[6].m[2]), load(inv[6].m[3]), load(pos));
    if (l6.z < 0.0f && kEdge < l6.x) {
        l6.x = kEdge;
        store(pos, mat4_mul_vec4(load(fwd[6].m[0]), load(fwd[6].m[1]), load(fwd[6].m[2]), load(fwd[6].m[3]), l6));
        hit = true;
    }
    vec4f l5 = mat4_mul_vec4(load(inv[5].m[0]), load(inv[5].m[1]), load(inv[5].m[2]), load(inv[5].m[3]), load(pos));
    if (l5.z < 0.0f) {
        const vec4f sq = vmul(l5, l5);
        const float radSq = vaddbc_y(sq, sq).x;
        if (radSq < __builtin_bit_cast(float, 0x3ba0902bu)) {
            const float s = ps2_div(__builtin_bit_cast(float, 0x3d8f5c28u), ps2_sqrt(radSq));
            l5.x = ps2_fmul(l5.x, s);
            l5.y = ps2_fmul(l5.y, s);
            store(pos, mat4_mul_vec4(load(fwd[5].m[0]), load(fwd[5].m[1]), load(fwd[5].m[2]), load(fwd[5].m[3]), l5));
            hit |= true;
        }
    }
    return snap | hit;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionFloorTable1 (RETAIL GAMECORE 0x4017EC58)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionFloorTable1 is hookable
inline void nico_setPlayerDemoAdditionClothCollisionFloorTable1() {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionFloorTable1);
    uint32_t collisionData =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothFloorTable1Collision);

    fringeDemoCollision() = collisionData;
    mantleDemoCollisionPos() = collisionData;
    mantleDemoCollisionPosArg() = 0;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionFloorTable (RETAIL GAMECORE 0x4017EDA0)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionFloorTable is hookable
//   Sets up cloth collision floor table pointer during demos.
//   RETAIL: simplified from preview's complex multi-stage setup.
inline void nico_setPlayerDemoAdditionClothCollisionFloorTable() {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionFloorTable);
    uint32_t floorTableData =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothFloorTableCollision);

    fringeDemoCollision() = floorTableData;
    mantleDemoCollisionPos() = floorTableData;
    mantleDemoCollisionPosArg() = 0;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightArm (RETAIL GAMECORE 0x4017EC98)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightArm is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightArm(int collisionObj) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightArm, collisionObj);
    uint32_t funcPtr =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothRightArmCollision);
    // RETAIL GAMECORE .bss: `lui v0,0` + LO16 sect=11 addend 0x7c20 in each of the three
    // functions (@0x4017ecac / 0x4017ed04 / 0x4017ed5c), base 0x40233f80.
    uint32_t collisionStruct = cell::gamecore::playerDemoClothCollision;

    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->obj = collisionObj;
    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->radius =
        0x1.999998p-4f;  // 0x3dcccccc

    mantleDemoCollisionPos() = funcPtr;
    mantleDemoCollisionPosArg() = collisionStruct;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep (RETAIL GAMECORE 0x4017ECF0)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep(int collisionObj) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightHandAndSwordDeep, collisionObj);
    uint32_t funcPtr =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothRightHandAndSwordCollision);
    uint32_t collisionStruct = cell::gamecore::playerDemoClothCollision;

    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->obj = collisionObj;
    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->radius =
        0x1.1eb85p-4f;  // 0x3d8f5c28

    mantleDemoCollisionPos() = funcPtr;
    mantleDemoCollisionPosArg() = collisionStruct;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightHandAndSword (RETAIL GAMECORE 0x4017ED48)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightHandAndSword is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightHandAndSword(int collisionObj) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightHandAndSword, collisionObj);
    uint32_t funcPtr = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::demoClothRightHandAndSwordCollision);  // Collision handler
    uint32_t collisionStruct = cell::gamecore::playerDemoClothCollision;

    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->obj = collisionObj;
    ::kernel::ps2mem::ps2ptr<::gamecore::PlayerDemoClothCollision>(collisionStruct)->radius = 0.03f;  // 0x3cf5c28f

    mantleDemoCollisionPos() = funcPtr;
    mantleDemoCollisionPosArg() = collisionStruct;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor (RETAIL GAMECORE 0x4017EDE0)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor is hookable
inline void nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor() {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionHomeBaseFloor);
    uint32_t collisionData =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothHomeBaseFloorCollision);

    fringeDemoCollision() = collisionData;
    mantleDemoCollisionPos() = collisionData;
    mantleDemoCollisionPosArg() = 0;
    // 0x4017ee0c `sw v0,-10104(a2)` -- v0, NOT zero. The three other "floor" setters
    // (EvisFloor / LastBattleEvisFloor / LastBattleEvisFloor2, boss/evis.h) write the handler
    // here too; this one alone had been zeroed.
    mantleDemoCollisionNeg() = collisionData;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor (RETAIL GAMECORE 0x4017EE20):
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor(uint32_t param) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightFootAndHomeBaseFloor, param);
    // 0x4017ee2c LO16 truetarget 0x4017fb48 -> d880 (the right-foot handler) and
    // 0x4017ee28 LO16 truetarget 0x4017fae0 -> d8a0 AND d888 (the home-base-floor handler,
    // the same pointer HomeBaseFloor above installs). Both cells were zero here.
    mantleDemoCollisionPos() = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::demoClothRightFootAndHomeBaseFloorCollision);
    mantleDemoCollisionPosArg() = param;
    fringeDemoCollision() =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothHomeBaseFloorCollision);
    mantleDemoCollisionNeg() =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothHomeBaseFloorCollision);
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightHand (RETAIL GAMECORE 0x4017EEA8)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightHand is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightHand(int posArg) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightHand, posArg);
    uint32_t funcPtr =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothRightHandCollision);

    mantleDemoCollisionPos() = funcPtr;
    mantleDemoCollisionPosArg() = static_cast<uint32_t>(posArg);
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionRightHandY (RETAIL GAMECORE 0x4017EEE8):
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionRightHandY is hookable
inline void nico_setPlayerDemoAdditionClothCollisionRightHandY(uint32_t param) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionRightHandY, param);
    mantleDemoCollisionPos() =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothRightHandYCollision);
    mantleDemoCollisionPosArg() = param;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionHand (RETAIL GAMECORE 0x4017EF28)
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionHand is hookable
inline void nico_setPlayerDemoAdditionClothCollisionHand(int posArg) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionHand, posArg);
    uint32_t funcPtr = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothHandCollision);

    mantleDemoCollisionPos() = funcPtr;
    mantleDemoCollisionPosArg() = static_cast<uint32_t>(posArg);
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_setPlayerDemoAdditionClothCollisionLeftHandY (RETAIL GAMECORE 0x4017EF68):
// UPGRADED: mods -- nico_setPlayerDemoAdditionClothCollisionLeftHandY is hookable
inline void nico_setPlayerDemoAdditionClothCollisionLeftHandY(uint32_t param) {
    AOM_MOD_HOOK(nico_setPlayerDemoAdditionClothCollisionLeftHandY, param);
    // 0x4017ef70 LO16 truetarget 0x40180558 -- NOT 0x4017fef8, which is RightHandY's handler
    // at 0x4017eef0. The two bodies are otherwise identical, which is how the pointer was
    // copied across.
    mantleDemoCollisionPos() =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoClothLeftHandYCollision);
    mantleDemoCollisionPosArg() = param;
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionNegArg() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}

// Exact port of nico_resetPlayerDemoAdditionClothCollision (RETAIL GAMECORE 0x4017F030):
// UPGRADED: mods -- nico_resetPlayerDemoAdditionClothCollision is hookable
inline void nico_resetPlayerDemoAdditionClothCollision() {
    AOM_MOD_HOOK(nico_resetPlayerDemoAdditionClothCollision);
    mantleDemoCollisionNeg() = 0;
    mantleDemoCollisionPos() = 0;
    fringeDemoCollision() = 0;
    fringeDemoCollisionArg() = 0;
}
}  // namespace gamecore
