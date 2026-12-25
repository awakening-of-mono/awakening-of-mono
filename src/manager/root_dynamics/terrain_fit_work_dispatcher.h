#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "build_node_local_matrix.h"  // buildNodeLocalMatrix + shared callee decls
#include "../character/character_class_struct.h"
#include "root_fit_node_param_struct.h"

extern "C" void rootFitSiblingEdgeHandler(std::uint8_t* pointBuf, std::int32_t srcObj, const std::uint8_t* fitFrame,
                                          std::int32_t optionNode, float deltaTime, float invDeltaTime);
extern "C" void aomcc_rootfit_execHandler(std::uint32_t ps2CodeWord, std::int32_t obj);  // link_bridges.h
extern "C" void rootFitSiblingFinalStep(std::uint8_t* outBuf, std::uint8_t* a1, std::int32_t nodeList,
                                        std::int32_t nodeCount, const std::uint8_t* fitMatrix);

namespace manager {

void regularizeMatAry(float* vecArray, std::int32_t count);
inline void CompletePlaneD(float* plane, const float* point);

// Exact port of terrainFitWorkDispatcher (RETAIL MANAGER 0x40266CE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402617A0 -- slots seeded with VF00, handler at node+0x24, blend weight 1.0 while cc+0x528 is set
// UPGRADED: mods -- terrainFitWorkDispatcher is hookable
inline void terrainFitWorkDispatcher(std::int32_t srcObj, std::int32_t container, float deltaTime, float invDeltaTime) {
    AOM_MOD_HOOK(terrainFitWorkDispatcher, srcObj, container, deltaTime, invDeltaTime);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const std::int32_t SENT = DldSysUndefSymbol;

    const float f20 = deltaTime;
    const float f21 = invDeltaTime;

    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4][4];
    alignas(16) float sp80[4][4];
    alignas(16) float spC0[4];
    alignas(16) float spD0[4][4];

    ::manager::CharacterClass* const chara =
        ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(srcObj)));
    std::uint8_t* const charaBytes = reinterpret_cast<uint8_t*>(chara);
    ::manager::CharacterClass* const charaCls = reinterpret_cast<::manager::CharacterClass*>(charaBytes);
    const std::int32_t pointCount = chara->expressionDataPointCount;
    const std::int32_t lastPoint = pointCount - 1;
    std::uint8_t* const quat = reinterpret_cast<std::uint8_t*>(&chara->layout.rootQuat[0]);

    std::uint8_t* pointBuf = nullptr;
    if (pointCount > 0)
        pointBuf = static_cast<std::uint8_t*>(::operator new(static_cast<std::size_t>(pointCount) * 16));

    {
        const vec4f vf4 = load(quat);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        const vec4f vf7 = vmul(vf6, vf4);
        vf6.z = VF00.z + vf7.y;
        vf6.z = vf6.z - vf7.w;
        vf6.y = VF00.y - vf5.x;
        vf6.y = vf6.y - vf5.z;
        vf6.x = vf7.x + vf7.z;
        vf6.w = VF00.w - VF00.w;
        vf5.w = VF00.w + VF00.w;
        vf6.x = vf6.x * vf5.w;
        vf6.y = vf6.y * vf5.w;
        vf6.z = vf6.z * vf5.w;
        vf6.y = vf6.y + VF00.w;
        store(sp0, vf6);
    }
    {
        const float negRootOfsY = -chara->motionInterpRootOfs[1];
        store(sp30, vmulbc_xyz_x(load(sp0), qmtc2(negRootOfsY)));
        store(sp20, vadd_xyz(load(chara->layout.rootPos), load(sp30)));
    }
    CompletePlaneD(sp0, sp20);

    {
        std::uint8_t* slot = pointBuf;
        for (std::int32_t k = chara->expressionDataPointCount - 1; k != -1; --k) {
            store(slot, VF00);
            slot += 0x10;
        }
    }

    std::int32_t node = 0;  // s2
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(container) + 0x2Cu;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::int32_t base = tag.back() != 0 ? *ps2ptr<std::int32_t>(ref - tag.back()) : 0;
        if (base != 0 && base != SENT) {
            const std::uint32_t b = static_cast<std::uint32_t>(base);
            node = static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(b)->dataAdrs +
                                             tag.index() *
                                                 ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(b)->type->recordSize);
        }
    }
    {
        vec4f r0, r1, r2;
        vu0::quat_rows(load(quat), r0, r1, r2);
        store(sp40[0], r0);
        store(sp40[1], r1);
        store(sp40[2], r2);
        vec4f r3 = load(chara->layout.rootPos);
        r3.w = 1.0f;
        store(sp40[3], r3);
        const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
        const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
        const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
        const float vf25x = -1.0f;
        vec4f vf28 = {r3.x * vf25x, r3.y * vf25x, r3.z * vf25x, 0.0f};
        vec4f vf29 = mat4_mul_vec4(c0, c1, c2, VF00, vf28);
        vf29.w = 0.0f;
        vf29.w = vf29.w + 1.0f;
        store(sp80[0], c0);
        store(sp80[1], c1);
        store(sp80[2], c2);
        store(sp80[3], vf29);
    }

    // 0x40266f64 tests the decoded node (s2), not the container's parent word.
    if (node != 0)
        rootFitSiblingEdgeHandler((pointCount != 0) ? pointBuf : nullptr, srcObj,
                                  reinterpret_cast<const std::uint8_t*>(sp0), node, f20, f21);
    else
        chara->suspensionVelocity = 0.0f;
    {
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(srcObj)));
        regularizeMatAry(ps2ptr<float>(cc->snapNodeQuaternions), cc->layout.nbNodes);
        ::kernel::CopyMultiQuaternion(ps2ptr<float>(static_cast<std::uint32_t>(cc->fkNodeQuaternions)),
                                      ps2ptr<const float>(cc->snapNodeQuaternions), cc->layout.nbNodes);
    }
    if (pointCount != 0) {
        const float weight = (node != 0 && charaCls->forceNoExpressionInterp != 0)
                                 ? 1.0f
                                 : ps2ptr<::manager::CharacterClassDef>(chara->classDef)->expressionInterpWeight;
        const vec4f m4 = load(sp40[0]), m5 = load(sp40[1]), m6 = load(sp40[2]), m7 = load(sp40[3]);
        const vec4f m8 = load(sp80[0]), m9 = load(sp80[1]), mA = load(sp80[2]), mB = load(sp80[3]);
        const std::uint8_t* srcPoint = pointBuf;
        std::uint8_t* dstPoint = ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(chara->expressionDataPoints));
        for (std::int32_t k = lastPoint; k != -1; --k) {
            const vec4f vf1 = mat4_mul_vec4(m8, m9, mA, mB, load(srcPoint));
            vec4f vf2 = mat4_mul_vec4(m8, m9, mA, mB, load(dstPoint));
            const float dy = (vf1.y - vf2.y) * weight;
            vf2.y = vf2.y + dy;
            vf2.x = vf1.x;
            vf2.z = vf1.z;
            vf2.w = vf1.w;
            store(dstPoint, mat4_mul_vec4(m4, m5, m6, m7, vf2));
            srcPoint += 0x10;
            dstPoint += 0x10;
        }
    }
    store(sp10, load(chara->layout.rootPos));

    if (node != 0) {
        charaCls->forceNoExpressionInterp = 0;
        const std::int32_t handler = static_cast<std::int32_t>(
            ps2ptr<::manager::RootFitNodeParam>(static_cast<std::uint32_t>(node))->bodyExpressionFunc);
        if (handler != 0) {
            const std::uint32_t ref = static_cast<std::uint32_t>(node);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            std::uint32_t b = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            const std::int32_t s3cnt = (b != 0 && b != static_cast<std::uint32_t>(SENT))
                                           ? static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(b)->count)
                                           : 0;
            b = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            std::int32_t s0node = 0;
            if (b != 0 && b != static_cast<std::uint32_t>(SENT))
                s0node = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(b)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(b)->type->recordSize);
            std::uint8_t* alloc2 =
                (s3cnt > 0) ? static_cast<std::uint8_t*>(::operator new(static_cast<std::size_t>(s3cnt) * 16))
                            : nullptr;
            buildNodeLocalMatrix(static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(alloc2)),
                                 static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(charaBytes)), s0node,
                                 s3cnt);
            aomcc_rootfit_execHandler(static_cast<std::uint32_t>(handler), srcObj);
            rootFitSiblingFinalStep(alloc2, charaBytes, s0node, s3cnt, reinterpret_cast<const std::uint8_t*>(sp80));
            if (alloc2)
                ::operator delete(alloc2);
        }
        chara->rootFitApplied = 1;
    } else {
        chara->rootFitApplied = 0;
    }

    {
        vec4f r0, r1, r2;
        vu0::quat_rows(load(ps2ptr<std::uint8_t>(chara->layout.quatPtr.addr)), r0, r1, r2);
        store(spD0[0], r0);
        store(spD0[1], r1);
        store(spD0[2], r2);
        store(spD0[3], VF00);
        store(spC0, mat4_mul_vec4(load(spD0[0]), load(spD0[1]), load(spD0[2]), load(spD0[3]),
                                  load(chara->motionInterpRootOfs)));
        const vec4f a = load(sp10), b = load(spC0);
        store(reinterpret_cast<std::uint8_t*>(&chara->suspensionRootPos[0]),
              vec4f{a.x - b.x, a.y - b.y, a.z - b.z, a.w});
    }

    if (pointBuf)
        ::operator delete(pointBuf);
}

}  // namespace manager
