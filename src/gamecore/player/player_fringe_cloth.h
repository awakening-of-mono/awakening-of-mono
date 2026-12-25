#pragma once
#include "../nico/nico_common_decls.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"

namespace gamecore {

// Exact port of clothFringeConstraint (PREVIEW GAMECORE 0x40175118), unnamed FUN_40175118
// Name invented: not in the binary
// UPGRADED: mods -- clothFringeConstraint is hookable
inline void clothFringeConstraint(uint8_t* obj, uint8_t* ctx, uint64_t unused) {
    AOM_MOD_HOOK(clothFringeConstraint, obj, ctx, unused);
    using namespace vu0;

    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(obj);
    const ::manager::LayoutClass* const lc = reinterpret_cast<const ::manager::LayoutClass*>(ctx);
    const auto* nodeContainer =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(static_cast<uint32_t>(chain->strands));
    const auto* paramsHolder =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(chain->clothDef));
    uint8_t* nodeAnchor = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeContainer->curPositions));
    const auto* params = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(
        static_cast<uint32_t>(paramsHolder->strandAnchorTable));
    uint8_t* curposPtr = nodeAnchor + 16;

    float invLenThreshold = params->invSegmentLength;
    float springConstant = params->segmentLength;

    // === Stage 1: world-space length constraint ===
    const vec4f diff = vsub(load(curposPtr), load(nodeAnchor));  // vsub.xyzw vf8
    // vmul.xyz + vaddbc.x.y + vaddbc.x.z; 0x40175150 vrsqrt Q,vf0w,vf7x: FLT_MAX at 0, so no pull
    const float invLenA = vrsqrt(VF00.w, dot3(diff, diff));
    if (invLenA < invLenThreshold) {
        const float scale = ps2_fmul(springConstant, invLenA);  // mul.s
        // 0x40175188 vadd.xyz vf7,vf7,vf5: vf7 is the anchor reloaded, so w is the anchor's.
        store(curposPtr, vadd_xyz(load(nodeAnchor), vmulbc_xyz_x(diff, qmtc2(scale))));
    }

    // Stage 2. *(ctx+0x164) is loaded with no null test (0x40175194); the host returns when it
    // is a low-RAM word (measured non-null for the player fringe in OP1, OP2 and gameplay).
    vec4f mFwd[4];
    uint8_t* fwdMatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->nodeMatrices10.addr);
    if (reinterpret_cast<uintptr_t>(fwdMatPtr) < 0x10000)
        return;
    load_matrix4x4(mFwd, fwdMatPtr);

    vec4f v8 = load(curposPtr);
    vec4f projected = mat4_mul_vec4(mFwd[0], mFwd[1], mFwd[2], mFwd[3], v8);

    const vec4f sq = vmul(projected, projected);  // vmul.xy, vaddbc.x.y
    const float radSq = vaddbc_y(sq, sq).x;

    constexpr float MIN_RAD_SQ = 0x1.70a3d4p-6f;  // 0x3CB851EA
    if (radSq < MIN_RAD_SQ) {
        // Push out to radius 0.15 (COP1 sqrt.s / div.s)
        float rad = ::vu0::ps2_sqrt(radSq);
        float scale = ::vu0::ps2_div(0x1.333332p-3f, rad);  // 0x3E199999

        projected.x = ps2_fmul(projected.x, scale);  // vmulbc.xy.x
        projected.y = ps2_fmul(projected.y, scale);

        // Reproject through inverse matrix at ctx+0x158
        vec4f mInv[4];
        uint8_t* invMatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->nodeMatrices2.addr);
        load_matrix4x4(mInv, invMatPtr);
        vec4f worldPos = mat4_mul_vec4(mInv[0], mInv[1], mInv[2], mInv[3], projected);
        store(curposPtr, worldPos);

        // === Stage 3: re-apply length constraint ===
        const vec4f diff2 = vsub(load(curposPtr), load(nodeAnchor));
        const float invLenB = vrsqrt(VF00.w, dot3(diff2, diff2));  // 0x40175264
        if (invLenB < invLenThreshold) {
            const float scale2 = ps2_fmul(springConstant, invLenB);
            store(curposPtr, vadd_xyz(load(nodeAnchor), vmulbc_xyz_x(diff2, qmtc2(scale2))));  // w: anchor's
        }
    }
}

extern "C" int aomcc_cloth_demoCollision(uint32_t fnAddr, uint8_t* pos, uint32_t arg,
                                         uint8_t* anchor);  // link_bridges.h

// Exact port of clothFringeDemoConstraint (RETAIL GAMECORE 0x4017E728), unnamed FUN_4017e728
// Name invented: not in the binary
// UPGRADED: mods -- clothFringeDemoConstraint is hookable
// clothFringeConstraint plus the demo-addition collision (*0x4022D8A0)(curpos, *0x4022D8A4, anchor);
// the length pull is re-applied when either the push-out or that collision moved the node.
inline void clothFringeDemoConstraint(uint8_t* obj, uint8_t* ctx, uint64_t unused) {
    AOM_MOD_HOOK(clothFringeDemoConstraint, obj, ctx, unused);
    using namespace vu0;
    const ::manager::ClothChain* const chain = reinterpret_cast<const ::manager::ClothChain*>(obj);
    const ::manager::LayoutClass* const lc = reinterpret_cast<const ::manager::LayoutClass*>(ctx);
    const auto* nodeContainer =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(static_cast<uint32_t>(chain->strands));
    const auto* paramsHolder =
        ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(static_cast<uint32_t>(chain->clothDef));
    uint8_t* nodeAnchor = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeContainer->curPositions));
    const auto* params = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(
        static_cast<uint32_t>(paramsHolder->strandAnchorTable));
    uint8_t* curposPtr = nodeAnchor + 16;
    const float invLenThreshold = params->invSegmentLength;
    const float springConstant = params->segmentLength;

    auto lengthPull = [&]() {
        const vec4f diff = vsub(load(curposPtr), load(nodeAnchor));
        const float invLen = vrsqrt(VF00.w, dot3(diff, diff));
        if (invLen < invLenThreshold)
            store(curposPtr, vadd_xyz(load(nodeAnchor), vmulbc_xyz_x(diff, qmtc2(ps2_fmul(springConstant, invLen)))));
    };
    lengthPull();

    // *(ctx+0x164) has no null test in the binary; the host returns on a low-RAM word, as in
    // clothFringeConstraint.
    uint8_t* fwdMatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(lc->nodeMatrices10.addr);
    if (reinterpret_cast<uintptr_t>(fwdMatPtr) < 0x10000)
        return;
    vec4f mFwd[4];
    load_matrix4x4(mFwd, fwdMatPtr);
    vec4f projected = mat4_mul_vec4(mFwd[0], mFwd[1], mFwd[2], mFwd[3], load(curposPtr));
    const vec4f sq = vmul(projected, projected);
    const float radSq = vaddbc_y(sq, sq).x;
    int32_t moved = 0;
    if (radSq < 0x1.70a3d4p-6f) {                                                    // 0x3CB851EA
        const float scale = ::vu0::ps2_div(0x1.333332p-3f, ::vu0::ps2_sqrt(radSq));  // 0x3E199999
        projected.x = ps2_fmul(projected.x, scale);
        projected.y = ps2_fmul(projected.y, scale);
        vec4f mInv[4];
        load_matrix4x4(mInv, ::kernel::ps2mem::ps2ptr<uint8_t>(lc->nodeMatrices2.addr));
        store(curposPtr, mat4_mul_vec4(mInv[0], mInv[1], mInv[2], mInv[3], projected));
        moved = 1;
    }
    // RETAIL GAMECORE .bss 0x4022D8A0 / 0x4022D8A4: the installed collision and its argument.
    moved |= aomcc_cloth_demoCollision(fringeDemoCollision(), curposPtr, fringeDemoCollisionArg(), nodeAnchor);
    if (moved != 0)
        lengthPull();
}

// Exact port of nico_execPlayerFringe (RETAIL GAMECORE 0x4017EB18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40175068 -- clears the demo-addition collision cells unless the character is in state 1 (+0xFA0), and picks the demo-addition constraint clothFringeDemoConstraint while 0x4022D8A0 is set
// UPGRADED: mods -- nico_execPlayerFringe is hookable
inline void nico_execPlayerFringe(int32_t objHandle, float dt, float param2, int32_t targetParam, int32_t unusedFlag) {
    AOM_MOD_HOOK(nico_execPlayerFringe, objHandle, dt, param2, targetParam, unusedFlag);
    namespace fn = ::kernel::name_registry::fn;
    auto* const demoCollision = &fringeDemoCollision();
    auto* const demoCollisionArg = &fringeDemoCollisionArg();

    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
    const ::manager::ClothWork* const work = lcObj->clothWork.get();
    const int32_t count = work->chainCount;
    int32_t chain = static_cast<int32_t>(work->chains.addr);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));
    if (cc != nullptr && cc->demoMotionMode != 1) {
        *demoCollisionArg = 0;
        *demoCollision = 0;
    }

    if (*demoCollision != 0) {
        for (int32_t i = 0; i < count; ++i) {
            manager::getClothDynamics(
                dt, param2, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chain)), lc, targetParam,
                ::kernel::name_registry::handleOf(fn::gamecore::clothFringeDemoConstraint), nullptr);
            chain += 0x90;
        }
    } else {
        for (int32_t i = count; i > 0; --i) {
            manager::getClothDynamics(dt, param2, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(chain)), lc,
                                      targetParam,
                                      ::kernel::name_registry::handleOf(fn::gamecore::clothFringeConstraint), nullptr);
            chain += 0x90;
        }
    }
}
}  // namespace gamecore
