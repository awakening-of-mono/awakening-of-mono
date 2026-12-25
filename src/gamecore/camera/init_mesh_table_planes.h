#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ZUnitVector (KERNEL constant)
#include "../../manager/geometry/layout_class_struct.h"
#include "../effects/death_tentacle_work_struct.h"
#include "../../manager/model/mesh_work_struct.h"

// Unknown GAMECORE functions in 0x40143xxx range

// GetMeshClass is a MANAGER import, not a GAMECORE symbol: every R_MIPS_26 at these call
// sites (first 0x40143f44) carries sym.sect=0 (SHN_UNDEF) and that name, and only the
// MANAGER tables hold it -- preview 0x4021E3E8.  Body: manager/effects/wind_emitter_dynamic_cast.h.
namespace manager {
MeshWork* GetMeshClass(int32_t objPtr);
}

extern int32_t interpolatePathKeyframes(::gamecore::DeathTentacleNodeWork* obj, uint8_t* outValue,
                                        int32_t keyframeIndex);  // 0x401438b8, jal at 0x40143b24
namespace gamecore {
inline void aiCameraTargetingTick(uint8_t* objPtr);
}
extern void generateAITrajectoryPath(void* ctx, int32_t count);  // 0x40142e68, jal at 0x40143d18
extern void drawDeathTentacleRibbon(std::uintptr_t nodeWork, std::uintptr_t unreadA1, std::uintptr_t unreadA2,
                                    int32_t pointIdx);  // 0x40142cb8, jal at 0x40143e00

// Exact port of initMeshTablePlanes (PREVIEW GAMECORE 0x40143EE8)
// Name invented: not in the binary
// UPGRADED: mods -- initMeshTablePlanes is hookable
//   Initializes two mesh/table planes from the work returned by
//   GetMeshClass(meshHandle), filling per-cell scalar fields and copying
//   constant vectors into +0xc0 and +0xe0.
inline void initMeshTablePlanes(std::uintptr_t unusedObj, std::uintptr_t meshHandle, std::intptr_t spawnIndex) {
    AOM_MOD_HOOK(initMeshTablePlanes, unusedObj, meshHandle, spawnIndex);

    const ::manager::MeshWork* const work =
        ::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetMeshClass(static_cast<std::int32_t>(static_cast<std::uint32_t>(meshHandle))))));
    int32_t rows = static_cast<int32_t>(work->rows);

    for (int32_t plane = 0; plane < 2; ++plane) {
        for (int32_t row = 0; row < rows; ++row) {
            int32_t cols = static_cast<int32_t>(work->cols);
            int32_t lane_offset = 0;

            for (int32_t col = 0; col < cols; ++col, lane_offset += 0x40) {
                const ::manager::MeshWork* const cur_work = ::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetMeshClass(static_cast<std::int32_t>(static_cast<std::uint32_t>(meshHandle))))));
                std::uintptr_t base = cur_work->buffers[plane];
                int32_t stride_cols = static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<const ::manager::MeshWork>(
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetMeshClass(
                            static_cast<std::int32_t>(static_cast<std::uint32_t>(meshHandle))))))
                        ->cols);
                std::uintptr_t cell = base + row * (stride_cols * 0x40 + 0x10) + lane_offset;

                *reinterpret_cast<float*>(cell + 0xd0) = static_cast<float>(row);
                if (col == 0 && spawnIndex == 0) {
                    *reinterpret_cast<uint32_t*>(cell + 0xd4) = 0;
                } else {
                    *reinterpret_cast<float*>(cell + 0xd4) =
                        0.98999995f - static_cast<float>((col + static_cast<int32_t>(spawnIndex)) % 2) * 0.5f;
                }
                *reinterpret_cast<uint32_t*>(cell + 0xd8) = 0x3f800000;
                *reinterpret_cast<uint32_t*>(cell + 0xdc) = 0;

                const std::uint32_t* const srcQuad = ::kernel::ps2mem::ps2ptr<const std::uint32_t>(
                    static_cast<std::uint32_t>(cell::gamecore::meshPlaneDefaultColor));
                *reinterpret_cast<uint32_t*>(cell + 0xe0) = srcQuad[0];
                *reinterpret_cast<uint32_t*>(cell + 0xe4) = srcQuad[1];
                *reinterpret_cast<uint32_t*>(cell + 0xe8) = srcQuad[2];
                *reinterpret_cast<uint32_t*>(cell + 0xec) = srcQuad[3];

                *reinterpret_cast<uint32_t*>(cell + 0xc0) = reinterpret_cast<const uint32_t*>(ZUnitVector)[0];
                *reinterpret_cast<uint32_t*>(cell + 0xc4) = reinterpret_cast<const uint32_t*>(ZUnitVector)[1];
                *reinterpret_cast<uint32_t*>(cell + 0xc8) = reinterpret_cast<const uint32_t*>(ZUnitVector)[2];
                *reinterpret_cast<uint32_t*>(cell + 0xcc) = reinterpret_cast<const uint32_t*>(ZUnitVector)[3];
            }
        }
    }
}

// Exact port of integratePhysicsKeyframe (PREVIEW GAMECORE 0x40143B10)
// Name invented: not in the binary
// UPGRADED: mods -- integratePhysicsKeyframe is hookable
inline void integratePhysicsKeyframe(uint8_t* objRaw) {
    AOM_MOD_HOOK(integratePhysicsKeyframe, objRaw);
    ::gamecore::DeathTentacleNodeWork* const obj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(objRaw);
    using namespace vu0;
    float weight;  // sp+48
    const int32_t idx = interpolatePathKeyframes(obj, reinterpret_cast<uint8_t*>(&weight),
                                                 obj->endPointIndex);  // 40143b24
    obj->endPointIndex = idx;                                          // 40143b3c
    if (!(idx < obj->pointCount))
        return;  // 40143b38
    if (idx <= 0)
        return;  // 40143b40
    if (obj->emergingFromBase == 0)
        return;                                                                                     // 40143b4c
    uint8_t* kf = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj->points.addr));  // 40143b54
    vec4f d = vsub(load(kf + (idx - 1) * 16), load(kf + idx * 16));                                 // 40143b6c
    const float q = vrsqrt(1.0f, d.x * d.x + d.y * d.y + d.z * d.z);                                // 40143b88
    d = {d.x * q, d.y * q, d.z * q, d.w};                          // 40143b90 vmulq.xyz
    d = {d.x * weight, d.y * weight, d.z * weight, d.w * weight};  // 40143ba8
    const int32_t endIdx = obj->endPointIndex;                     // 40143bb0
    const vec4f target = vadd(load(kf + endIdx * 16), d);          // 40143bc8
    const vec4f adj = vsub(load(obj->basePos), target);            // 40143bdc
    for (float* const v : {obj->motion.curve00.startPos, obj->motion.curve00.position,
                           obj->motion.targetPos}) {  // 40143bf0 / c04 / c18 vadd.xyz
        const vec4f a = load(v);
        store(v, {a.x + adj.x, a.y + adj.y, a.z + adj.z, a.w});
    }
    for (int32_t i = 0; i < obj->pointCount; ++i) {  // 40143c30..50
        store(kf + i * 16, vadd(load(kf + i * 16), adj));
    }
}

// Exact port of computeSteeringBlendWeights (PREVIEW GAMECORE 0x40143C68)
// Name invented: not in the binary
// UPGRADED: mods -- computeSteeringBlendWeights is hookable
inline int computeSteeringBlendWeights(uint8_t* obj) {
    AOM_MOD_HOOK(computeSteeringBlendWeights, obj);
    ::gamecore::DeathTentacleNodeWork* const objObj = reinterpret_cast<::gamecore::DeathTentacleNodeWork*>(obj);
    using namespace vu0;

    int keyframeCount;
    uint8_t* keyframeArray;
    int scriptParam;

    if (gcGlobal()->animeDelta == 0.0f) {
        scriptParam = objObj->motion.curPointIndex;
        keyframeArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objObj->points.addr));
        keyframeCount = objObj->pointCount;
    } else {
        ::manager::LayoutClass* parent = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(static_cast<const std::uint32_t>(objObj->playerObj))));
        float timeDelta = gcGlobal()->animeDelta * objObj->stateTimeScale;

        vec4f parentPos = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(parent->posPtr.addr)));
        vec4f savedPos = load(objObj->prevPlayerPos);
        vec4f delta = vsub(parentPos, savedPos);
        store(objObj->playerVelocity, delta);

        // VU0: scale delta by 1/timeDelta if positive
        //   qmtc2 v0,vf6 / vmulbc.xyzw.x vf5,vf5,vf6
        //   else: sqc2 vf0,0(a0) → zero it
        if (timeDelta > 0.0f) {
            vec4f d = load(objObj->playerVelocity);
            float invTime = ::vu0::ps2_div(1.0f, timeDelta);
            d = vmulbc_x(d, {invTime, invTime, invTime, invTime});
            store(objObj->playerVelocity, d);
        } else {
            store(objObj->playerVelocity, VF00);
        }

        // Dispatch calls (resolved via raw-jal targets; the "jump table at 0x40100000" read was
        // the same unresolved-jal artifact described above)
        ::gamecore::aiCameraTargetingTick(obj);
        generateAITrajectoryPath(obj, objObj->motion.curPointIndex);
        integratePhysicsKeyframe(obj);  // 0x40143b10 -- the jal targets this very function

        keyframeArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objObj->points.addr));
        keyframeCount = objObj->pointCount;
        int peakIndex = objObj->endPointIndex;
        scriptParam = objObj->motion.curPointIndex;

        float blendStart = objObj->startPointPos;
        float blendEnd = objObj->endPointPos;
        int threshold = static_cast<int>(blendStart) + 1;
        if (keyframeCount <= threshold) {
            threshold = static_cast<int>(blendStart);
        }

        if (keyframeCount > 0) {
            float* weightPtr = reinterpret_cast<float*>(keyframeArray + 0x0c);
            for (int i = 0; i < keyframeCount; ++i) {
                if (i < threshold) {
                    *weightPtr = 0.099999994f;  // 0x3dcccccc
                } else if (i < peakIndex) {
                    float t = ::vu0::ps2_div((static_cast<float>(i) - blendStart), (blendEnd - blendStart));
                    *weightPtr = t * 0.5f + (1.0f - t) * 0.099999994f;
                } else {
                    *weightPtr = 0.5f;  // 0x3f000000
                }
                keyframeCount = objObj->pointCount;
                weightPtr += 4;  // 16 bytes per entry, 4 floats per entry
            }
        }
        scriptParam = objObj->motion.curPointIndex;
        keyframeArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objObj->points.addr));
        keyframeCount = objObj->pointCount;
    }

    // Tail: dispatch call with loaded params
    drawDeathTentacleRibbon(reinterpret_cast<std::uintptr_t>(obj), reinterpret_cast<std::uintptr_t>(keyframeArray),
                            static_cast<std::uintptr_t>(keyframeCount), scriptParam);

    bool valid = false;
    if (gcGlobal()->animeDelta != 0.0f) {
        std::memcpy(::kernel::ps2mem::ps2ptr<void>(
                        static_cast<std::uint32_t>(objObj->prevPoints.addr)),  // 40143e28 boot-ELF memcpy
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(objObj->points.addr)),
                    static_cast<std::size_t>(objObj->pointCount) << 4);

        float timeD = objObj->stateTimeScale;
        objObj->prevState = objObj->state;
        objObj->prevTimeScale = timeD;
        objObj->stateTime += gcGlobal()->animeDelta * timeD;
        objObj->unused_totalTime += gcGlobal()->animeDelta * timeD;

        ::manager::LayoutClass* parent = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(static_cast<const std::uint32_t>(objObj->playerObj))));
        uint64_t* playerPosCell = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(parent->posPtr.addr));
        uint64_t posXY = *playerPosCell;
        int posZ = *reinterpret_cast<int*>(playerPosCell + 1);
        int posW = *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(playerPosCell) + 0xc);

        reinterpret_cast<int&>(objObj->prevPlayerPos[0]) = static_cast<int>(posXY);
        reinterpret_cast<int&>(objObj->prevPlayerPos[1]) = static_cast<int>(posXY >> 32);
        reinterpret_cast<int&>(objObj->prevPlayerPos[2]) = posZ;
        reinterpret_cast<int&>(objObj->prevPlayerPos[3]) = posW;

        reinterpret_cast<int&>(objObj->motion.originPos[0]) = reinterpret_cast<int&>(objObj->motion.targetPos[0]);
        reinterpret_cast<int&>(objObj->motion.originPos[1]) = reinterpret_cast<int&>(objObj->motion.targetPos[1]);
        reinterpret_cast<int&>(objObj->motion.originPos[2]) = reinterpret_cast<int&>(objObj->motion.targetPos[2]);
        reinterpret_cast<int&>(objObj->motion.originPos[3]) = reinterpret_cast<int&>(objObj->motion.targetPos[3]);

        const float step = gcGlobal()->animeDelta * timeD;  // 40143e90
        objObj->motion.curve160.elapsedTime += step;
        objObj->motion.curve00.elapsedTime += step;
        objObj->motion.curveB0.elapsedTime += step;

        valid = true;
        if (objObj->state != ::gamecore::kDeathTentacleToEnd) {
            valid = false;
        }
    }
    return valid;
}
