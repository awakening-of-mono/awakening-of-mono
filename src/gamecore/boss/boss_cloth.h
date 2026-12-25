#pragma once
#include "../horse/horse_common_decls.h"
#include "../../kernel/kernel.h"  // ::kernel::Mat4, iosTransMatrixF, iosMulRotMatrix{X,Y}Int16
#include <cmath>
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "boss_cloth_struct.h"

namespace gamecore {

// Exact port of minotaurClothConstraint (RETAIL GAMECORE 0x4015D498), unnamed FUN_4015d498
// Name invented: not in the binary
// UPGRADED: mods -- minotaurClothConstraint is hookable
inline void minotaurClothConstraint(uint8_t* node, uint8_t* objData,
                                    void* clothParams) {  // a1 dead: 4015d49c `addiu a1,zero,-1` is its first touch
    AOM_MOD_HOOK(minotaurClothConstraint, node, objData, clothParams);
    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(node);
    const int32_t def = chain->clothDef;  // 4015d498
    int32_t strandRec = chain->strands;   // 4015d4a4  t6
    const ::manager::ClothChainDef* const d =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(def));
    int32_t rows = d->strandCount - 1;         // 4015d4a8/4b0  t3
    const int32_t hdr = d->strandAnchorTable;  // 4015d4ac
    const int32_t cols = d->nodeCount;         // 4015d4b4
    const float restLimit = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(hdr))
                                ->invSegmentLength;  // 4015d4b8  f4
    if (rows == -1)
        return;  // 4015d4bc
    const float restLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(hdr))
                              ->segmentLength;  // 4015d4c0 delay slot

    const int32_t nodeTop = cols - 2;  // 4015d4c4  t8
    const ClothColliderSet* const cp = reinterpret_cast<const ClothColliderSet*>(clothParams);

    // sp+0 and sp+16 are pure store/reload round-trips inside one iteration (stores
    // 4015d530/598/5ec, loads 4015d538/554/588/59c/610), so they carry no state between
    // iterations and are held in registers here.
    for (; rows != -1; rows--, strandRec += 24) {  // 4015d634/638/63c
        int32_t nodesLeft = nodeTop;               // 4015d4d0
        if (nodesLeft == -1)
            continue;  // 4015d4d4
        int32_t base = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(strandRec))
                           ->curPositions;                   // 4015d4d8  a3 = cur buf
        for (; nodesLeft != -1; nodesLeft--) {               // 4015d62c
            const int32_t cur = base + 16;                   // 4015d4ec  v1 = next node
            const ClothCylinderCollider* e = cp->colliders;  // 4015d4f8  a0 = a2
            for (int32_t n = cp->count - 1;                  // 4015d4e8/4f0
                 n != -1; n--, ++e) {                        // 4015d5c8/5cc
                // 4015d508..52c  local = inv * p   (inv = e+64)
                vu0::vec4f local = vu0::mat4_mul_vec4(
                    vu0::load(e->toLocal[0]), vu0::load(e->toLocal[1]), vu0::load(e->toLocal[2]),
                    vu0::load(e->toLocal[3]),
                    vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));  // 4015d50c/530
                // 4015d534/538/53c/540  bc1fl: continue only when zLim < local.z
                if (!(e->zLimit < local.z))
                    continue;
                // 4015d548/54c  and only when local.z < 0
                if (!(local.z < 0.0f))
                    continue;
                const float r2 = local.x * local.x + local.y * local.y;
                const float radius2 = e->radiusSq;  // 4015d568
                if (!(r2 < radius2))
                    continue;  // 4015d56c/570
                const float k = ::vu0::ps2_sqrt(::vu0::ps2_div(radius2, r2));
                local.x *= k;  // 4015d594 vmulx.xy
                local.y *= k;  //   (z and w untouched)
                // 4015d59c..5c0  p = fwd * local   (fwd = e+0), stored back to the node
                vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)),
                           vu0::mat4_mul_vec4(vu0::load(e->toWorld[0]), vu0::load(e->toWorld[1]),
                                              vu0::load(e->toWorld[2]), vu0::load(e->toWorld[3]), local));
            }
            // 4015d5d0..628  rest-length pull toward the previous node.
            {
                const vu0::vec4f diff =
                    vu0::vsub(vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))),
                              vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base))));
                const float lenSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
                const float invLen = vu0::vrsqrt(vu0::VF00.w, lenSq);  // 4015d5e8 vrsqrt Q
                if (invLen < restLimit) {                              // 4015d5fc/600
                    const float s = restLen * invLen;                  // 4015d608
                    vu0::vec4f p =
                        vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base)));  // 4015d60c
                    p.x += diff.x * s;                                                              // 4015d61c/620
                    p.y += diff.y * s;  //   vadd.xyz — .w is
                    p.z += diff.z * s;  //   base's, untouched
                    vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)), p);  // 4015d624
                }
            }
            base = cur;  // 4015d630 delay slot
        }
    }
}

// Exact port of nico_execMinotaurC_Cloth (RETAIL GAMECORE 0x4015D648)  [..0x4015D90C, 178 insns]
// UPGRADED: mods -- nico_execMinotaurC_Cloth is hookable
inline void nico_execMinotaurC_Cloth(uint8_t* obj, int32_t targetParam, float dt, float coef) {
    AOM_MOD_HOOK(nico_execMinotaurC_Cloth, obj, targetParam, dt, coef);
    ::manager::LayoutClass* const lcIntObj = ::manager::GetLayoutClass(obj);  // 4015d684
    uint8_t* const lcInt = reinterpret_cast<uint8_t*>(lcIntObj);
    ::manager::LayoutClass* const lc = lcIntObj;

    alignas(16) ClothColliderSet block = {};

    block.count = 2;  // 4015d694/6a4

    const float negZero = -0.0f;

    // --- entry 0 -----------------------------------------------------------------
    {
        const float scale = lc->scale[0];                                      // 4015d6b8
        const int32_t palette = static_cast<int32_t>(lc->nodeMatrices2.addr);  // 4015d6c0
        ::kernel::iosTransMatrixF(                                             // 4015d6cc
            *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
            *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
            scale * negZero,          // 4015d6d0
            scale * -0x1.199998p+0f,  // 4015d6c4  0xBF8CCCCC
            scale * 0x1.8p+1f);       // 4015d6c8  0x40400000
        ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        0);  // 4015d6dc  a2 = 0
        ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        0);  // 4015d6ec  a2 = 0, a0==a1

        // 4015d6f8..768 — the inverse block described at the top of this file.
        const vu0::vec4f t = vu0::load(block.colliders[0].toWorld[3]);  // lqc2 vf24,48(s0)
        const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};                 // vf28
        const vu0::vec4f r0 = vu0::load(block.colliders[0].toWorld[0]);
        const vu0::vec4f r1 = vu0::load(block.colliders[0].toWorld[1]);
        const vu0::vec4f r2 = vu0::load(block.colliders[0].toWorld[2]);
        const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};  // vf0.x lane == 0.0f
        const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
        row3.w = 1.0f;  // vsubw.w then vaddw.w
        vu0::store(block.colliders[0].toLocal[0], c0);
        vu0::store(block.colliders[0].toLocal[1], c1);
        vu0::store(block.colliders[0].toLocal[2], c2);
        vu0::store(block.colliders[0].toLocal[3], row3);

        block.colliders[0].zLimit = scale * -0x1.4p+2f;                           // 4015d790/7a4  -5.0f
        block.colliders[0].radiusSq = ((scale * 0x1.2p+5f) * scale) * 0x1.0p-2f;  // 4015d784/7a0/7a8
    }  //   36.0f, 0.25f

    // --- entry 1 -----------------------------------------------------------------
    {
        const float scale = lc->scale[0];                                            // 4015d7b0
        const int32_t palette = static_cast<int32_t>(lc->nodeMatrices2.addr) + 640;  // 4015d7b4/7c0
        ::kernel::iosTransMatrixF(                                                   // 4015d7c4
            *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
            *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
            scale * negZero,          // 4015d7b8
            scale * -0x1.ab851ep+0f,  // 4015d7bc  0xBFD5C28F
            scale + scale);           // 4015d7c8  add.s
        ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        0);  // 4015d7d4  a2 = 0
        ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        3640);  // 4015d7e4  a2 = 3640

        const vu0::vec4f t = vu0::load(block.colliders[1].toWorld[3]);  // 4015d7f0
        const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vu0::vec4f r0 = vu0::load(block.colliders[1].toWorld[0]);
        const vu0::vec4f r1 = vu0::load(block.colliders[1].toWorld[1]);
        const vu0::vec4f r2 = vu0::load(block.colliders[1].toWorld[2]);
        const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
        row3.w = 1.0f;
        vu0::store(block.colliders[1].toLocal[0], c0);
        vu0::store(block.colliders[1].toLocal[1], c1);
        vu0::store(block.colliders[1].toLocal[2], c2);
        vu0::store(block.colliders[1].toLocal[3], row3);

        block.colliders[1].zLimit = scale * -0x1.4p+2f;                            // 4015d86c/874  f21 = -5.0f
        block.colliders[1].radiusSq = ((scale * 0x1.88p+5f) * scale) * 0x1.0p-2f;  // 4015d870/878/87c
    }  //   49.0f, 0.25f

    // --- cloth chain list (0x4015D884..0x4015D8D4) --------------------------------
    ::manager::ClothWork* const list = lc->clothWork.get();  // 4015d884
    const int16_t count = list->chainCount;                  // 4015d888
    if (count <= 0)
        return;                                               // 4015d88c
    int32_t chain = static_cast<int32_t>(list->chains.addr);  // 4015d890 delay slot

    for (int32_t i = count; i != 0; i--, chain += 144) {              // 4015d8b0/8a8/8d0
        const int32_t chainDef = *::kernel::ps2mem::ps2ptr<int32_t>(  // 4015d89c / 8d4
            static_cast<uint32_t>(chain));
        const int16_t gate = *::kernel::ps2mem::ps2ptr<int16_t>(  // 4015d8ac
            static_cast<uint32_t>(chainDef));
        const uint32_t cb =
            (gate != 0) ? 0u
                        : ::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::gamecore::minotaurClothConstraint);  // 4015d8a0/8c0 movn
        ::manager::getClothDynamics(dt, coef, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chain)),
                                    lcInt,  // 4015d8c8
                                    targetParam, cb,
                                    &block);  // 4015d8cc t0 = sp
    }
}

// Exact port of nico_execMinotaurA_Cloth (RETAIL GAMECORE 0x4015D910)  [..0x4015DBD4, 178 insns]
// UPGRADED: mods -- nico_execMinotaurA_Cloth is hookable
inline void nico_execMinotaurA_Cloth(uint8_t* obj, int32_t targetParam, float dt, float coef) {
    AOM_MOD_HOOK(nico_execMinotaurA_Cloth, obj, targetParam, dt, coef);
    ::manager::LayoutClass* const lcIntObj = ::manager::GetLayoutClass(obj);  // 4015d94c
    uint8_t* const lcInt = reinterpret_cast<uint8_t*>(lcIntObj);
    ::manager::LayoutClass* const lc = lcIntObj;

    alignas(16) ClothColliderSet block = {};

    block.count = 2;  // 4015d95c/964

    const float posZero = 0.0f;
    const float negZero = -0.0f;

    // --- entry 0 -----------------------------------------------------------------
    {
        const float scale = lc->scale[0];                                            // 4015d970
        const int32_t palette = static_cast<int32_t>(lc->nodeMatrices2.addr) + 576;  // 4015d974/980
        ::kernel::iosTransMatrixF(                                                   // 4015d984
            *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
            *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
            scale * negZero,  // 4015d97c
            scale * posZero,  // 4015d978
            scale + scale);   // 4015d988  add.s
        ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        0);  // 4015d994  a2 = 0
        ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                        0);  // 4015d9a4  a2 = 0, a0==a1

        // 4015d9b0..da20 — the inverse block described at the top of this file.
        const vu0::vec4f t = vu0::load(block.colliders[0].toWorld[3]);
        const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vu0::vec4f r0 = vu0::load(block.colliders[0].toWorld[0]);
        const vu0::vec4f r1 = vu0::load(block.colliders[0].toWorld[1]);
        const vu0::vec4f r2 = vu0::load(block.colliders[0].toWorld[2]);
        const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
        row3.w = 1.0f;
        vu0::store(block.colliders[0].toLocal[0], c0);
        vu0::store(block.colliders[0].toLocal[1], c1);
        vu0::store(block.colliders[0].toLocal[2], c2);
        vu0::store(block.colliders[0].toLocal[3], row3);

        block.colliders[0].zLimit = scale * -0x1.8p+2f;                            // 4015da48/68  -6.0f
        block.colliders[0].radiusSq = ((scale * 0x1.44p+4f) * scale) * 0x1.0p-2f;  // 4015da3c/64/6c
    }  //   20.25f, 0.25f

    // --- entry 1 -----------------------------------------------------------------
    {
        const float scale = lc->scale[0];                                            // 4015da74
        const int32_t palette = static_cast<int32_t>(lc->nodeMatrices2.addr) + 640;  // 4015da78/84
        ::kernel::iosTransMatrixF(                                                   // 4015da88
            *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
            *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
            scale * negZero,          // 4015da7c
            scale * -0x1.333332p-1f,  // 4015da80  0xBF199999
            scale * 0x1.ccccccp+0f);  // 4015da8c  0x3FE66666
        ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        0);  // 4015da98  a2 = 0
        ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                        3640);  // 4015daa8  a2 = 3640

        const vu0::vec4f t = vu0::load(block.colliders[1].toWorld[3]);  // 4015dab4
        const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
        const vu0::vec4f r0 = vu0::load(block.colliders[1].toWorld[0]);
        const vu0::vec4f r1 = vu0::load(block.colliders[1].toWorld[1]);
        const vu0::vec4f r2 = vu0::load(block.colliders[1].toWorld[2]);
        const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
        row3.w = 1.0f;
        vu0::store(block.colliders[1].toLocal[0], c0);
        vu0::store(block.colliders[1].toLocal[1], c1);
        vu0::store(block.colliders[1].toLocal[2], c2);
        vu0::store(block.colliders[1].toLocal[3], row3);

        block.colliders[1].zLimit = scale * -0x1.8p+2f;                                // 4015db34/3c  f21 = -6.0f
        block.colliders[1].radiusSq = ((scale * 0x1.f5c28ep+4f) * scale) * 0x1.0p-2f;  // 4015db38/40/44
    }  //   31.36f, 0.25f

    // --- cloth chain list (0x4015DB4C..0x4015DB9C) --------------------------------
    ::manager::ClothWork* const list = lc->clothWork.get();  // 4015db4c
    const int16_t count = list->chainCount;                  // 4015db50
    if (count <= 0)
        return;                                               // 4015db54
    int32_t chain = static_cast<int32_t>(list->chains.addr);  // 4015db58 delay slot

    for (int32_t i = count; i != 0; i--, chain += 144) {              // 4015db78/70/98
        const int32_t chainDef = *::kernel::ps2mem::ps2ptr<int32_t>(  // 4015db64 / b9c
            static_cast<uint32_t>(chain));
        const int16_t gate = *::kernel::ps2mem::ps2ptr<int16_t>(  // 4015db74
            static_cast<uint32_t>(chainDef));
        const uint32_t cb =
            (gate != 0) ? 0u
                        : ::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::gamecore::minotaurClothConstraint);  // 4015db68/88 movn
        ::manager::getClothDynamics(dt, coef, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chain)),
                                    lcInt,  // 4015db90
                                    targetParam, cb,
                                    &block);  // 4015db94 t0 = sp
    }
}

// Exact port of guardAClothConstraint (RETAIL GAMECORE 0x4015DBD8), unnamed FUN_4015dbd8
// Name invented: not in the binary
// UPGRADED: mods -- guardAClothConstraint is hookable
inline void guardAClothConstraint(uint8_t* node, uint8_t* objData,
                                  void* clothParams) {  // a1 dead: 4015dbdc `addiu a1,zero,-1` is its first touch
    AOM_MOD_HOOK(guardAClothConstraint, node, objData, clothParams);
    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(node);
    const int32_t def = chain->clothDef;  // 4015dbe4
    int32_t strandRec = chain->strands;   // 4015dbe8  t7
    const ::manager::ClothChainDef* const d =
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(def));
    int32_t rows = d->strandCount - 1;         // 4015dbec/f4  t3
    const int32_t hdr = d->strandAnchorTable;  // 4015dbf0
    const int32_t cols = d->nodeCount;         // 4015dbf8
    const float restLimit = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(hdr))
                                ->invSegmentLength;  // 4015dbfc  f4
    if (rows == -1)
        return;  // 4015dc00
    const float restLen = ::kernel::ps2mem::ps2ptr<::manager::ClothStrandAnchorDef>(static_cast<uint32_t>(hdr))
                              ->segmentLength;  // 4015dc04 delay slot

    const int32_t nodeTop = cols - 2;  // 4015dc08  s0
    const ClothColliderSet* const cp = reinterpret_cast<const ClothColliderSet*>(clothParams);

    for (; rows != -1; rows--, strandRec += 24) {  // 4015ddcc/d0/d4
        int32_t nodesLeft = nodeTop;               // 4015dc10
        if (nodesLeft == -1)
            continue;  // 4015dc14
        int32_t base = ::kernel::ps2mem::ps2ptr<::manager::ClothStrand>(static_cast<uint32_t>(strandRec))
                           ->curPositions;      // 4015dc18  t1
        for (; nodesLeft != -1; nodesLeft--) {  // 4015ddc4
            const int32_t cur = base + 16;      // 4015dc28  a0
            {                                   // 4015dc2c..dc84
                const vu0::vec4f diff =
                    vu0::vsub(vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))),
                              vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base))));
                const float lenSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
                const float invLen = vu0::vrsqrt(vu0::VF00.w, lenSq);  // vrsqrt Q,vf0w,vf7x
                if (invLen < restLimit) {
                    const float s = restLen * invLen;
                    vu0::vec4f p = vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base)));
                    p.x += diff.x * s;
                    p.y += diff.y * s;
                    p.z += diff.z * s;
                    vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)), p);
                }
            }
            const ClothCylinderCollider* e = cp->colliders;  // 4015dc90  a1 = a2
            for (int32_t n = cp->count - 1;                  // 4015dc60/84/88
                 n != -1; n--, ++e) {                        // 4015dd60/64
                // 4015dca0..dcc8  local = inv * p   (inv = e+64)
                vu0::vec4f local = vu0::mat4_mul_vec4(
                    vu0::load(e->toLocal[0]), vu0::load(e->toLocal[1]), vu0::load(e->toLocal[2]),
                    vu0::load(e->toLocal[3]), vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));
                // 4015dccc..dcd8  bc1fl: continue only when zLim < local.z ...
                if (!(e->zLimit < local.z))
                    continue;
                if (!(local.z < 0.0f))
                    continue;  // 4015dce0/e4
                const float r2 = local.x * local.x + local.y * local.y;
                const float radius2 = e->radiusSq;  // 4015dd00
                if (!(r2 < radius2))
                    continue;                                                  // 4015dd04/08
                const float k = ::vu0::ps2_sqrt(::vu0::ps2_div(radius2, r2));  // 4015dd18/1c
                local.x *= k;                                                  // 4015dd2c vmulx.xy
                local.y *= k;                                                  //   (z, w untouched)
                // 4015dd34..dd58  p = fwd * local  (fwd = e+0), back into the node
                vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)),
                           vu0::mat4_mul_vec4(vu0::load(e->toWorld[0]), vu0::load(e->toWorld[1]),
                                              vu0::load(e->toWorld[2]), vu0::load(e->toWorld[3]), local));
            }
            {  // 4015dd68..ddc0
                const vu0::vec4f diff =
                    vu0::vsub(vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))),
                              vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base))));
                const float lenSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
                const float invLen = vu0::vrsqrt(vu0::VF00.w, lenSq);  // vrsqrt Q,vf0w,vf7x
                if (invLen < restLimit) {
                    const float s = restLen * invLen;
                    vu0::vec4f p = vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(base)));
                    p.x += diff.x * s;
                    p.y += diff.y * s;
                    p.z += diff.z * s;
                    vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur)), p);
                }
            }
            base = cur;  // 4015ddc8 delay slot
        }
    }
}

// Exact port of nico_execGuardACloth (RETAIL GAMECORE 0x4015DDE8)  [..0x4015E0F4, 196 insns]
// UPGRADED: mods -- nico_execGuardACloth is hookable
inline void nico_execGuardACloth(uint8_t* obj, int32_t targetParam, float dt, float coef) {
    AOM_MOD_HOOK(nico_execGuardACloth, obj, targetParam, dt, coef);
    uint8_t* const lcInt = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(obj));  // 4015de20
    ::manager::LayoutClass* const lcIntObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lcInt));
    ::manager::LayoutClass* const lc = lcIntObj;

    alignas(16) ClothColliderSet block = {};

    block.count = -1;  // 4015de2c/30

    if (lc->hasGeometryPointer != 0) {                            // 4015de34/38 beql
        const int32_t geo = ::manager::GetGeometryPointerObject(  // 4015de40
            &lcIntObj->geometryPointer);                          // 4015de44 delay slot
        if (geo != 0) {                                           // 4015de48 beql
            ::manager::LayoutClass* const lc2Int = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geo)));  // 4015de50/54
            ::manager::LayoutClass* const lc2 = lc2Int;                          // 4015de64  s1

            block.count = 2;  // 4015de68/6c

            // --- entry 0 ---------------------------------------------------------
            {
                const float scale = lc2->scale[0];                                            // 4015de84
                const int32_t palette = static_cast<int32_t>(lc2->nodeMatrices2.addr) + 768;  // 4015de98/ea8
                ::kernel::iosTransMatrixF(                                                    // 4015dea4
                    *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                    *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
                    scale * 0x1.333332p-3f,   // 4015de9c 0x3E199999
                    scale * 0x1.6872bp-4f,    // 4015de94 0x3DB43958
                    scale * 0x1.26e978p-5f);  // 4015dea0 0x3D1374BC
                ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                                *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                                16384);  // 4015deb4 a2=16384
                ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                                *reinterpret_cast<::kernel::Mat4*>(block.colliders[0].toWorld),
                                                0);  // 4015dec4 a2=0

                // 4015ded0..df40 — the inverse block described at the top of this file.
                const vu0::vec4f t = vu0::load(block.colliders[0].toWorld[3]);
                const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
                const vu0::vec4f r0 = vu0::load(block.colliders[0].toWorld[0]);
                const vu0::vec4f r1 = vu0::load(block.colliders[0].toWorld[1]);
                const vu0::vec4f r2 = vu0::load(block.colliders[0].toWorld[2]);
                const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
                const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
                const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
                vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
                row3.w = 1.0f;
                vu0::store(block.colliders[0].toLocal[0], c0);
                vu0::store(block.colliders[0].toLocal[1], c1);
                vu0::store(block.colliders[0].toLocal[2], c2);
                vu0::store(block.colliders[0].toLocal[3], row3);

                block.colliders[0].zLimit = scale * -0x1.333332p-2f;                           // 4015df7c/90  -0.3f
                block.colliders[0].radiusSq = ((scale * 0x1.70a3d4p-4f) * scale) * 0x1.0p-2f;  // 4015df60/8c/94
            }  //   0.09f, 0.25f

            // --- entry 1 ---------------------------------------------------------
            {
                const float scale = lc2->scale[0];                                            // 4015df9c
                const int32_t palette = static_cast<int32_t>(lc2->nodeMatrices2.addr) + 640;  // 4015dfa0/ac
                const float x = scale * 0x1.0p-2f;                                            // 4015dfa4  f21
                ::kernel::iosTransMatrixF(                                                    // 4015dfb4
                    *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                    *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(palette)),
                    x,                         // 4015dfb8 mov f12,f21
                    scale * 0x1.eb851ep-4f,    // 4015dfa8 0x3DF5C28F
                    scale * -0x1.70a3d6p-3f);  // 4015dfb0 0xBE3851EB
                ::kernel::iosMulRotMatrixYInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                                *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                                16384);  // 4015dfc4
                ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                                *reinterpret_cast<::kernel::Mat4*>(block.colliders[1].toWorld),
                                                0);  // 4015dfd4

                const vu0::vec4f t = vu0::load(block.colliders[1].toWorld[3]);  // 4015dfe0
                const vu0::vec4f nt = {-t.x, -t.y, -t.z, 0.0f};
                const vu0::vec4f r0 = vu0::load(block.colliders[1].toWorld[0]);
                const vu0::vec4f r1 = vu0::load(block.colliders[1].toWorld[1]);
                const vu0::vec4f r2 = vu0::load(block.colliders[1].toWorld[2]);
                const vu0::vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
                const vu0::vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
                const vu0::vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
                vu0::vec4f row3 = vu0::mat4_mul_vec4(c0, c1, c2, vu0::VF00, nt);
                row3.w = 1.0f;
                vu0::store(block.colliders[1].toLocal[0], c0);
                vu0::store(block.colliders[1].toLocal[1], c1);
                vu0::store(block.colliders[1].toLocal[2], c2);
                vu0::store(block.colliders[1].toLocal[3], row3);

                block.colliders[1].zLimit = scale * -0x1.0p-1f;         // 4015e060/68  -0.5f
                block.colliders[1].radiusSq = (x * scale) * 0x1.0p-2f;  // 4015e054/64/6c
            }  //   f22 = 0.25f
        }
    }

    // 4015e070/74  bltz on the count cell — still -1 when either gate failed.
    if (block.count < 0)
        return;

    // --- cloth chain list (0x4015E07C..0x4015E0C0) --------------------------------
    ::manager::ClothWork* const list = lc->clothWork.get();  // 4015e07c
    const int16_t count = list->chainCount;                  // 4015e080
    if (count <= 0)
        return;                                               // 4015e084
    int32_t chain = static_cast<int32_t>(list->chains.addr);  // 4015e088 delay slot

    for (int32_t i = count; i != 0; i--, chain += 144) {  // 4015e09c/98/bc
        // No `movn` gate here: the token is unconditional (4015e0b0).
        ::manager::getClothDynamics(
            dt, coef, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chain)),
            lcInt,  // 4015e0b4
            targetParam,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::guardAClothConstraint),
            &block);  // 4015e0b8 t0 = sp
    }
}

}  // namespace gamecore
