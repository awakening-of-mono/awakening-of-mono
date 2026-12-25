#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../player/player_start.h"            // importedRecordField
#include "../../kernel/math/vu0_intrinsics.h"  // was "src/kernel/..." -- a repo-root path,
#include "../../manager/character/character_class_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_mode_status_struct.h"
// which resolves from nowhere. Every sibling in this directory spells it relatively, and this
// was the file's ONLY diagnostic: C1083, i.e. it could never have been compiled by anything.

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* result);  // MANAGER 0x402A0860
}

namespace manager {
int32_t DEBUG_is_locking_debug_camera();  // MANAGER 0x40201468
}

// Canonical spellings of the MANAGER/GAMECORE leaves chkEstimatCollisionCore calls, copied
// verbatim from their defining headers so this file binds the same entities whatever its
// position in the include order.  Each is `inline` at its definition.
namespace manager {
inline int CheckCollisionInsideOfObjectBoundary(float margin, const std::uint8_t* obj, const float* position);
inline std::int64_t ClipCollisionDirectCallBackObjAry(std::int32_t* out, float* pos, float* ray, std::int32_t* objAry,
                                                      std::int32_t objCount, std::int32_t (*filterCb)(void*, void*),
                                                      std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                                      std::int32_t (*sweepCb)(void*, void*, void*),
                                                      std::int32_t (*recCb)(void*, void*), void* userArg);
inline std::int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                                std::int32_t (*filterCb)(void*, void*),
                                                std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                                std::int32_t (*sweepCb)(void*, void*, void*),
                                                std::int32_t (*recCb)(void*, void*), void* userArg);
//   0x402AC758
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline float GetPlaneSlopeDegree(const float* plane);
}  // namespace manager

namespace gamecore {
inline std::uint32_t getColiGroupByUserPathWork(std::uint8_t* obj);
}  // namespace gamecore
inline std::uint32_t getRealColJudgeFunc(std::uint8_t* obj);                              // GAMECORE 0x401F8BE8
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace gamecore {
inline void _resetBaseMoveWork(void*, void*);
}  // 0x401DF408
// Exact port of chkEstimatCollisionCore (RETAIL GAMECORE 0x401FE240)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DEEC8 -- the clips pass the group's real collision judge; angle * 57.29578
// UPGRADED: mods -- chkEstimatCollisionCore is hookable
// UNRECOVERABLE: The int/float argument order is undecidable from the binary —
// PS2 EABI draws int and FP arguments from independent pools, so (a0,a1,a2,f12,f13,f14)
// can be spelled in any interleaving and compiles to identical PS2 code. The order below
// was chosen to keep existing call sites valid.
inline int chkEstimatCollisionCore(std::uint8_t* object, std::uint32_t flag, std::uint8_t* vec4, float estimateRadius,
                                   float estimateAngle, float estimateScale) {
    AOM_MOD_HOOK(chkEstimatCollisionCore, object, flag, vec4, estimateRadius, estimateAngle, estimateScale);
    using namespace vu0;

    // Argument capture (401deed0-401deee4)
    std::uint8_t* s4_obj = object;
    ::gamecore::BaseMoveTmpWork* const tmp = reinterpret_cast<::gamecore::BaseMoveTmpWork*>(s4_obj);
    float f22_scale = estimateScale;
    float f20_angle = estimateAngle;

    // f21 = f12 + obj->owner->centerOffset (401def14-401def20)
    ::manager::CharacterClass* ownerPtr =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(tmp->characterClass.addr));
    ::manager::CharacterClass* owner = ownerPtr;
    float centerOffset = owner->collisionSphereRadius;
    float f21_totalRadius = estimateRadius + centerOffset;

    std::uint32_t workPtr = tmp->layoutClass.addr;  // 401def24/401def70
    std::uint8_t* work = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(workPtr));

    // Early distance check if flag != 0 (401def1c-401def68)
    if (flag != 0) {
        std::uint32_t centerPtr = reinterpret_cast<const ::manager::LayoutClass*>(work)->posPtr.addr;  // 401def28
        std::uint8_t* center = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(centerPtr));

        // VU0 distance: sqrt(dot(vec4 - center, vec4 - center))
        vec4f vf5 = load(vec4);
        vec4f vf6 = load(center);
        vec4f vf7 = vsub(vf5, vf6);
        vf7 = vmul(vf7, vf7);
        vec4f acc = vmulabc_x(VF00, vf7);  // 401def3c vmulabc.w.x ACC,vf0,vf7
        acc = vmaddabc_y(acc, VF00, vf7);  // 401def40 vmaddabc.w.y ACC,vf0,vf7
        vf7 = vmaddbc_z(acc, VF00, vf7);   // 401def44 vmaddbc.w.z vf7,vf0,vf7
        float dist = ::vu0::vsqrt(vf7.w);  // 401def48 vsqrt Q,vf7w + vwaitq

        if (f21_totalRadius <= dist) {  // 401def58 c.ole.s f21,f0
            return 0;                   // 401def5c bc1f->0x401df398
        }
    }

    // Load quat pointer (401def74, either branch)
    std::uint32_t quatPtr = reinterpret_cast<const ::manager::LayoutClass*>(work)->quatPtr.addr;
    std::uint8_t* quat = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatPtr));

    // Quaternion to rotation axis (401def78-401defb4, 12 VU0 ops)
    alignas(16) std::uint8_t axisBuf[16];
    {
        vec4f vf4 = load(quat);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        vec4f vf8 = vmul(vf6, vf4);

        vf6.z = VF00.z - vf5.x;        // 401def94 vsubbc.z.x vf6,vf0,vf5
        vf6.z = vf6.z - vf5.y;         // 401def98 vsubbc.z.y vf6,vf6,vf5
        vf6.y = vf7.y + vf7.w;         // 401def9c vaddbc.y.w vf6,vf7,vf7
        vf6.x = vf8.x - vf8.y;         // 401defa0 vsubbc.x.y vf6,vf8,vf8
        vf6.w = VF00.w - VF00.w;       // 401defa4 vsub.w vf6,vf0,vf0
        vf5.w = VF00.w + VF00.w;       // 401defa8 vadd.w vf5,vf0,vf0
        vf6 = vmulbc_xyz_w(vf6, vf5);  // 401defac vmulbc.xyz.w vf6,vf6,vf5
        vf6.z = vf6.z + VF00.w;        // 401defb0 vaddbc.z.w vf6,vf6,vf0
        store(axisBuf, vf6);           // 401defb4 sqc2 vf6,0(s7)
    }

    // Cross product with YUnitVector and normalize (401defb8-401deffc)
    alignas(16) std::uint8_t crossAxisBuf[16];
    {
        vec4f vf5 = load(axisBuf);           // 401defc4 lqc2 vf5,0(s7)
        vec4f vf6 = load(::YUnitVector);     // 401defc8 lqc2 vf6,0(v0)
        vec4f acc = vopmula(vf5, vf6);       // 401defcc vopmula.xyz ACC,vf5,vf6
        vec4f vf7 = vopmsub(acc, vf6, vf5);  // 401defd0 vopmsub.xyz vf7,vf6,vf5
        vf7.w = vsub(vf7, vf7).w;            // 401defd4 vsub.w vf7,vf7,vf7
        store(crossAxisBuf, vf7);            // 401defd8 sqc2 vf7,0(s0)

        // Normalize crossAxis
        vf5 = load(crossAxisBuf);          // 401defdc lqc2 vf5,0(s0)
        vf7 = vmul(vf5, vf5);              // 401defe0 vmul.xyz vf7,vf5,vf5
        acc = vmulabc_x(VF00, vf7);        // 401defe4 vmulabc.w.x ACC,vf0,vf7
        acc = vmaddabc_y(acc, VF00, vf7);  // 401defe8 vmaddabc.w.y ACC,vf0,vf7
        vf7 = vmaddbc_z(acc, VF00, vf7);   // 401defec vmaddbc.w.z vf7,vf0,vf7
        float invLen = ::vu0::vrsqrt(::vu0::VF00.w, vf7.w);
        vf5 = ::vu0::vmove_xyz(vf5, ::vu0::vmulq(vf5, invLen));
        store(crossAxisBuf, vf5);  // 401deffc sqc2 vf5,0(s0)
    }

    // Scale crossAxis by f22_scale (401df000-401df010)
    {
        vec4f vf5 = load(crossAxisBuf);    // 401df004 lqc2 vf5,0(s0)
        vec4f vf6 = {f22_scale, 0, 0, 0};  // 401df008 qmtc2 v0,vf6 (from mfc1 f22)
        vf5 = vmulbc_xyz_x(vf5, vf6);      // 401df00c vmulbc.xyz.x vf5,vf5,vf6
        store(crossAxisBuf, vf5);          // 401df010 sqc2 vf5,0(s0)
    }

    // Initialize results array (401df014-401df024)
    std::uint32_t results[3];     // sp+0xa0
    std::memset(results, 0, 12);  // 401df020 jal memset

    // Calculate angle threshold (401df028-401df064)
    float f24_cosAngle = ::kernel::iosGetCosf(f20_angle);  // 401df028 jal iosGetCosf

    ownerPtr = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uint32_t>(tmp->characterClass.addr));  // 401df030
    owner = ownerPtr;
    float angleScale = owner->slopeLimitAngle;
    float f23_angleThreshold = angleScale * 57.2957763671875f;  // 0x42652EE0, one mul.s (preview: *180 / pi)

    // Build offset vector (401df064-401df078)
    alignas(16) std::uint8_t offsetVecBuf[16];  // sp+0x90
    {
        vec4f vf5 = load(axisBuf);               // 401df068 lqc2 vf5,0(s7)
        vec4f vf6 = {f21_totalRadius, 0, 0, 0};  // 401df06c qmtc2 v0,vf6
        vf5 = vmulbc_xyz_x(vf5, vf6);            // 401df070 vmulbc.xyz.x vf5,vf5,vf6
        store(offsetVecBuf, vf5);                // 401df074 sqc2 vf5,0(a2)
    }

    // Load center position and build box vectors (401df078-401df104)
    std::uint32_t centerPtr = reinterpret_cast<const ::manager::LayoutClass*>(work)->posPtr.addr;
    std::uint8_t* center = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(centerPtr));

    alignas(16) std::uint8_t boxLo[48];
    alignas(16) std::uint8_t boxHi[48];
    std::uint8_t* const box0 = boxLo;
    std::uint8_t* const box1 = boxLo + 16;
    std::uint8_t* const box2 = boxLo + 32;
    std::uint8_t* const box3 = boxHi;
    std::uint8_t* const box4 = boxHi + 16;
    std::uint8_t* const box5 = boxHi + 32;
    {
        // Copy center to box[0..2]
        std::memcpy(box0, center, 16);  // 401df088
        std::memcpy(box1, center, 16);  // 401df090
        std::memcpy(box2, center, 16);  // 401df09c

        // box0 += crossAxis
        vec4f vf5 = load(box0);
        vec4f vf6 = load(crossAxisBuf);
        vf5 = vadd_xyz(vf5, vf6);  // 401df0ac vadd.xyz
        store(box0, vf5);

        // box2 -= crossAxis
        vf5 = load(box2);
        vf6 = load(crossAxisBuf);
        vf5 = vsub(vf5, vf6);                          // 401df0c0 vsub.xyz
        vf5.w = *reinterpret_cast<float*>(box2 + 12);  // preserve w
        store(box2, vf5);

        // box3 = box0 + offsetVec
        vf5 = load(box0);
        vf6 = load(offsetVecBuf);
        vf5 = vadd_xyz(vf5, vf6);
        store(box3, vf5);

        // box4 = box1 + offsetVec
        vf5 = load(box1);
        vf6 = load(offsetVecBuf);
        vf5 = vadd_xyz(vf5, vf6);
        store(box4, vf5);

        // box5 = box2 + offsetVec
        vf5 = load(box2);
        vf6 = load(offsetVecBuf);
        vf5 = vadd_xyz(vf5, vf6);
        store(box5, vf5);
    }

    // Calculate search radius (401df108-401df120)
    float radiusSq = f22_scale * f22_scale;
    float halfRadius = f21_totalRadius * 0.5f;  // 0x3f00
    radiusSq += halfRadius * halfRadius;
    float f20_searchRadius = ::vu0::ps2_sqrtf(radiusSq);

    // Build centerPlusAxis (401df124-401df150).  The scale is f0 = halfRadius
    // (401df128 `mfc1 v1,f0`), not the sqrt: EE sqrt.s at 401df120 writes f20 from ft.
    alignas(16) std::uint8_t centerPlusAxisBuf[16];  // sp+0x180
    {
        vec4f vf5 = load(axisBuf);
        vec4f vf6 = {halfRadius, 0, 0, 0};
        vf5 = vmulbc_xyz_x(vf5, vf6);
        store(centerPlusAxisBuf, vf5);

        vf5 = load(centerPlusAxisBuf);
        vec4f vf6_ctr = load(center);
        vf5 = vadd_xyz(vf5, vf6_ctr);
        store(centerPlusAxisBuf, vf5);
    }

    // Get collision group (401df154-401df194)
    std::uint32_t groupId = tmp->pathWork.addr;
    std::uint32_t coliGroup = ::gamecore::getColiGroupByUserPathWork(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(groupId)));  // 401df170
    *reinterpret_cast<float*>(centerPlusAxisBuf + 12) = 1.0f;                          // 401df174 swc1 f0,396(sp)
    f20_searchRadius *= 0x1.0cccccp+0f;                                                // 0x3f866666 = 1.05f

    // Prepare iteration (401df168-401df1b0)
    std::uint32_t objArray[32];
    std::memset(objArray, 0, sizeof(objArray));
    int s2_foundCount = 0;
    bool s5_arrayOverflowed = false;
    int s1_currentObj = 0;

    int s0_nodePtr = ::kernel::isysGroupForFirst(coliGroup);  // 401df190

    // Main collision detection loop (401df1b4-401df1e4)
    while (s0_nodePtr != 0) {
        s1_currentObj = s0_nodePtr;  // 401df1bc lw s1,0(s0): folded into the host iterator

        int distCheck = ::manager::CheckCollisionInsideOfObjectBoundary(
            f20_searchRadius,  // f12 = f20 (401df1b8)
            reinterpret_cast<const std::uint8_t*>(static_cast<uintptr_t>(s1_currentObj)),
            reinterpret_cast<const float*>(centerPlusAxisBuf));  // 401df1c4

        // 401df1d4 `beq v0,zero,0x401df1a8` -- a ZERO result skips straight to the
        // isysGroupForNext call, so the object is recorded when the test returns NON-zero.
        if (distCheck != 0) {
            if (s2_foundCount >= 32) {      // 401df1d8 slti + 401df1dc bnel
                s5_arrayOverflowed = true;  // 401df1e4
                break;
            }
            objArray[s2_foundCount] = s1_currentObj;  // 401df1e0
            s2_foundCount++;                          // 401df1a0/401df1a4
        }

        s0_nodePtr = ::kernel::isysGroupForNext(s0_nodePtr);  // 401df1a8
    }

    // Clean up iteration (401df1e8-401df204)
    if (s1_currentObj != 0) {
        ::kernel::isysGroupForExit(s1_currentObj);  // 401df1f0
    }

    int s3_objCount = -1;
    if (!s5_arrayOverflowed) {
        s3_objCount = s2_foundCount;  // 401df204 movz s3,s2,s5
    }

    static thread_local const std::uintptr_t s_clipBuf =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 80, 0x10);
    std::uint8_t* const clipBuf = reinterpret_cast<std::uint8_t*>(s_clipBuf);
    int s5_loopCounter = 2;  // 401df218
    int s1_boxOffset = 0;
    int resultSlot = 0;

    while (s5_loopCounter >= 0) {  // 401df220 blez + 401df338 bgez
        std::int32_t clipResult = 0;

        if (s3_objCount > 0) {
            // 0x401FE590: the record callback (5th stack word) is getRealColJudgeFunc(*(obj+4)).
            const std::uint32_t judge =
                ::getRealColJudgeFunc(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(groupId)));
            clipResult = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBackObjAry(
                reinterpret_cast<std::int32_t*>(clipBuf), reinterpret_cast<float*>(box0 + s1_boxOffset),
                reinterpret_cast<float*>(box3 + s1_boxOffset), reinterpret_cast<std::int32_t*>(objArray), s3_objCount,
                static_cast<std::int32_t (*)(void*, void*)>(nullptr),
                static_cast<std::int32_t (*)(void*, void*, void*, void*, float)>(nullptr),
                static_cast<std::int32_t (*)(void*, void*, void*)>(nullptr), aomcc_clip_ccdRecFn(judge), nullptr));
        } else if (s3_objCount < 0) {
            coliGroup = ::gamecore::getColiGroupByUserPathWork(
                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(groupId)));
            const std::uint32_t judge =
                ::getRealColJudgeFunc(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(groupId)));
            // 0x401FE60C: retail calls ClipCollisionDirectCallBack (preview ClipCollisionDirect).
            clipResult = static_cast<std::int32_t>(::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<std::int32_t*>(clipBuf), reinterpret_cast<float*>(box0 + s1_boxOffset),
                reinterpret_cast<float*>(box3 + s1_boxOffset), static_cast<std::int32_t>(coliGroup), nullptr, nullptr,
                nullptr, aomcc_clip_ccdRecFn(judge), nullptr));
        }

        if (clipResult != 0) {
            // 401df290 `daddu a0,sp+176` -- the argument is the OUT RECORD the clip call just
            // filled, not the clip call's own return value.
            const float* const planeHandle = ::manager::GetGeometryPointerSurfacePlane(
                reinterpret_cast<::manager::GeometryPointer*>(clipBuf));  // 401df28c

            alignas(16) std::uint8_t normalizedPlaneBuf[16];  // sp+0x190
            std::memcpy(normalizedPlaneBuf, planeHandle, 16);
            // 401df2a0 `sw zero,404(sp)` against the sp+400 base at 401df29c: the word cleared
            // is +4, the .y lane -- the normal is flattened to horizontal before normalising.
            *reinterpret_cast<std::uint32_t*>(normalizedPlaneBuf + 4) = 0;

            // Normalize plane normal
            vec4f vf5 = load(normalizedPlaneBuf);
            vec4f vf7 = vmul(vf5, vf5);
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7 = vmaddbc_z(acc, VF00, vf7);
            float invNorm = ::vu0::vrsqrt(::vu0::VF00.w, vf7.w);
            vf5 = ::vu0::vmove_xyz(vf5, ::vu0::vmulq(vf5, invNorm));
            store(normalizedPlaneBuf, vf5);

            // 401df2cc `daddu a0,v0,zero` -- v0 is untouched since 401df28c, so the argument
            // is the SURFACE PLANE, not the normalised copy built just above.
            float slopeDegrees = ::manager::GetPlaneSlopeDegree(planeHandle);  // 401df2c8
            float absSlope = std::fabsf(slopeDegrees);

            // 401df2d4 `c.ole.s f23,f0` + 401df2d8 `bc1fl` -- the block is entered when the
            // threshold is <= |slope|, i.e. the branch skips it when f23 > |slope|.
            if (f23_angleThreshold <= absSlope) {
                float negCosAngle = -f24_cosAngle;

                vf5 = load(normalizedPlaneBuf);
                vec4f vf6 = load(axisBuf);
                vec4f vf7_zero = {1.0f, 0, 0, 0};      // 401def2ec vaddbc.x.w vf7,vf0,vf0
                vf6 = vmul(vf5, vf6);                  // 401df2f0 vmul.xyz vf6,vf5,vf6
                acc = vaddabc_x(VF00, vf6);            // 401df2f4 vaddabc.x.x ACC,vf0,vf6
                acc = vmaddabc_y(acc, vf7_zero, vf6);  // 401df2f8 vmaddabc.x.y ACC,vf7,vf6
                vf6 = vmaddbc_z(acc, vf7_zero, vf6);   // 401df2fc vmaddbc.x.z vf6,vf7,vf6
                float dot = vf6.x;

                if (dot < negCosAngle) {
                    ::glColor4f(0.0f, 0.0f, 1.0f, 1.0f);  // 401df320 (MANAGER 0x40212910)
                    results[resultSlot] = 1;              // 401df32c sw v1,0(s2)
                }
            }
        }

        s5_loopCounter--;    // 401df330 / 401df288
        resultSlot++;        // 401df334 addiu s2,s2,4
        s1_boxOffset += 16;  // 401df33c
    }

    // Analyze results and return (401df340-401df398)
    if (f22_scale == 0.0f) {                  // 401df344 c.eq.s f22,f0
        return static_cast<int>(results[0]);  // 401df354 lw v0,160(sp)
    }

    std::uint32_t r0 = results[0];
    std::uint32_t r1 = results[1];
    std::uint32_t r2 = results[2];

    // 401df358..401df378.  With r0 set, `v0 = 1` at 401df370 only survives when r2 is also
    // non-zero (401df36c `bne v1,zero,exit`); otherwise control falls into 401df374, whose
    // delay slot loads 3 and whose `bne a0,zero` is taken because r0 IS non-zero.
    if (r0 != 0) {
        if (r1 != 0 && r2 != 0) {
            return 1;
        }
        return 3;
    }

    if (r2 != 0) {  // 401df380
        return 2;
    }
    if (r1 != 0) {  // 401df38c
        return 1;
    }

    return 0;  // 401df394
}
// DebugGlobalMoveWith2ndController: real body gamecore/camera/debug_controller.h,
// GAMECORE 0x40106A48, `void(float*, const float*)`.
namespace gamecore {
void DebugGlobalMoveWith2ndController(float* outPos, const float* currentPos);
}

// Exact port of init_base_move_work (PREVIEW GAMECORE 0x401E89C0)
// Name invented: not in the binary
// UPGRADED: mods -- init_base_move_work is hookable
inline void init_base_move_work(std::uintptr_t charaObj, std::uint8_t* fastLegWorkBytes) {
    AOM_MOD_HOOK(init_base_move_work, charaObj, fastLegWorkBytes);
    ::gamecore::FastLegCtrlWork* const work = reinterpret_cast<::gamecore::FastLegCtrlWork*>(fastLegWorkBytes);
    ::gamecore::_resetBaseMoveWork(reinterpret_cast<void*>(charaObj),
                                   fastLegWorkBytes);  // jal 0x401df408, a0/a1 forwarded

    reinterpret_cast<std::uint32_t&>(work->allowMaxSpeed) = 0x7fffffff;
    work->curveCollision = 1;
    reinterpret_cast<std::uint32_t&>(work->runStopTurnAngle) = 0x40490fda;
    reinterpret_cast<std::uint32_t&>(work->rootTurnScaleRatio) = 0x3f800000;
    reinterpret_cast<std::uint32_t&>(work->interpSpeed) = 0;
    work->dash = 0;
    work->finalAttainWalk = 1;
    work->back = 0;
    work->notFastTurn = 0;
    work->runStopTurn = 0;
    work->walkStopTurn = 1;
    work->stopMotion = 0;

    // sqc2 vf0,0(fastLegWorkBytes+0x120): VU0 vf0 is the architectural constant (0,0,0,1).
    reinterpret_cast<std::uint32_t&>(work->latchedWallNormal[0]) = 0;           //   x = 0.0f
    reinterpret_cast<std::uint32_t&>(work->latchedWallNormal[1]) = 0;           //   y = 0.0f
    reinterpret_cast<std::uint32_t&>(work->latchedWallNormal[2]) = 0;           //   z = 0.0f
    reinterpret_cast<std::uint32_t&>(work->latchedWallNormal[3]) = 0x3f800000;  //   w = 1.0f

    // --- continuation at 0x401e8a40 (reached via `j 0x401e8a40`; a0 = fastLegWorkBytes) ---
    std::memcpy(work->lastPassagePos, work->base.passagePos, 16);
    reinterpret_cast<std::uint32_t&>(work->peakInterpSpeed) = 0xffffffff;
    reinterpret_cast<std::uint32_t&>(work->timeSincePeak) = 0x7fffffff;
    reinterpret_cast<std::uint32_t&>(work->prevSteerAngle) = 0x7fffffff;
    reinterpret_cast<std::uint32_t&>(work->peakMotionSpeed) = 0;
    work->approachLocked = 0;

    // lq v0,0(0x4020f630) / sq v0,0x100(a0): abs-mask + 1.0 quadword sentinel
    reinterpret_cast<std::uint32_t&>(work->steerTargetPos[0]) = 0x7fffffff;
    reinterpret_cast<std::uint32_t&>(work->steerTargetPos[1]) = 0x7fffffff;
    reinterpret_cast<std::uint32_t&>(work->steerTargetPos[2]) = 0x7fffffff;
    reinterpret_cast<std::uint32_t&>(work->steerTargetPos[3]) = 0x3f800000;
}

// Exact port of check_estimated_collision (RETAIL GAMECORE 0x40208010)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E8D60 -- character class offsets
// UPGRADED: mods -- check_estimated_collision is hookable
inline std::uint64_t check_estimated_collision(std::uint8_t* object, std::uint32_t flag, float estimateRadius,
                                               float estimateAngle) {
    AOM_MOD_HOOK(check_estimated_collision, object, flag, estimateRadius, estimateAngle);
    ::gamecore::FastLegTmpWork* const tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(object);
    ::manager::CharacterClass* owner =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(tmp->base.characterClass.addr));
    std::uint8_t* class_work = ::kernel::ps2mem::ps2ptr<std::uint8_t>(  // lw a3,0xcc(v0)
        static_cast<std::uint32_t>(tmp->fastLegCtrlWork.addr));
    ::gamecore::FastLegCtrlWork* const fast = reinterpret_cast<::gamecore::FastLegCtrlWork*>(class_work);
    std::uint32_t current_id = owner->controlMode;

    // beq t0,*(a3+0x8c) -> match ; else bne t0,*(a3+0x90) -> return 0
    if ((current_id != fast->estimateMode0) && (current_id != fast->estimateMode1)) {
        return 0;  // daddu v0,zero,zero
    }

    float estimateScale = fast->estimateScale;  // lwc1 f14,0xcc(a3)
    return chkEstimatCollisionCore(object, flag,
                                   reinterpret_cast<std::uint8_t*>(tmp->attainPos),  // a0,a1,a2=obj+0x120
                                   estimateRadius, estimateAngle, estimateScale);    // f12, f13, f14
}

// Exact port of debug_move_if_enabled (PREVIEW GAMECORE 0x401E94F0)
// Name invented: not in the binary
// UPGRADED: mods -- debug_move_if_enabled is hookable
inline void debug_move_if_enabled() {
    AOM_MOD_HOOK(debug_move_if_enabled);
    if (::manager::DEBUG_is_locking_debug_camera() != 0) {
        float* const work = ::gazeToolPos();
        ::gamecore::DebugGlobalMoveWith2ndController(work, work);
    }
}

// Exact port of CharaCtrlDispatchMovementScript (RETAIL GAMECORE 0x402077C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E84F8 -- character class offsets
// UPGRADED: mods -- CharaCtrlDispatchMovementScript is hookable
inline void CharaCtrlDispatchMovementScript(std::uint8_t* tmpWorkBytes, std::uint32_t finalAttain) {
    AOM_MOD_HOOK(CharaCtrlDispatchMovementScript, tmpWorkBytes, finalAttain);
    ::gamecore::FastLegTmpWork* const tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(tmpWorkBytes);
    using namespace ::gamecore::player_start_re;

    std::uint32_t backFlag = tmp->wantBack;
    std::uint32_t ctrl = tmp->fastLegCtrlWork.addr;
    ::gamecore::FastLegCtrlWork* const fast =
        ::kernel::ps2mem::ps2ptr<::gamecore::FastLegCtrlWork>(static_cast<std::uint32_t>(ctrl));

    if (backFlag != 0) {
        // 401e8668-401e868c: tail call CharaCtrlSetScriptCtrlStatus with SCRBack
        std::uint32_t obj = tmp->base.object.addr;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(obj),
            importedRecordField("ScriptCtrlDef_SCRBack", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    // 401e8520-401e8530: call CharaCtrlSetScriptCtrlStatus with SCRAccel
    std::uint32_t obj = tmp->base.object.addr;
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(obj),
        importedRecordField("ScriptCtrlDef_SCRAccel", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    // 401e8534-401e853c: check ctrl[0x34]
    std::uint32_t ctrl34 = fast->dash;

    // 401e8540: daddu a0,zero,zero -- false unless the tests below pass.
    const bool shouldDash = ctrl34 != 0 && [&]() {
        std::uint32_t flagC4 = tmp->base.movePathWork.passage0HasRadius;

        if (flagC4 != 0) {
            // 401e8550-401e856c: threshold check on obj[0x130]
            float threshold = fast->fastTurnRate;
            threshold *= 0.5f;  // 0x3f00 = 0.5f
            float val130 = tmp->targetDirAngle;
            if (threshold < std::fabsf(val130)) {
                return false;
            }
        }

        // 401e8574-401e8578: check obj[0xC8]
        // (beql delay slot loads this if flagC4 == 0, or we load here if flagC4 != 0)
        std::uint32_t flagC8 = tmp->base.movePathWork.passage1HasRadius;

        if (flagC8 != 0) {
            // 401e8580-401e85a0: ratio check
            float val13C = tmp->attainDist;
            float ctrlC4 = fast->runMotionSpeed;
            float ratio = ::vu0::ps2_div(val13C, ctrlC4);

            // 401e859c-401e85a0: bc1f 0x401e85cc -- if ratio >= 1.0, skip to check_flag
            if (ratio < 1.0f) {
                // 401e85a8-401e85c4: second threshold check on obj[0x134]
                float threshold2 = fast->fastTurnRate;
                threshold2 *= 0.5f;
                float val134 = tmp->pathDirAngle;
                if (threshold2 < std::fabsf(val134)) {
                    return false;
                }
            }
        }
        // flagC8 == 0 or ratio >= 1.0 or threshold2 >= abs(val134): fall through to check_flag

        // check_flag: 401e85cc-401e8614
        if (finalAttain == 0) {
            return true;  // 401e85d0 delay slot
        }
        // 401e85d4-401e8614: check ctrl[0x30] and compare ratios
        std::uint32_t ctrl30 = fast->finalAttainWalk;

        if (ctrl30 != 0) {
            float val130 = tmp->targetDirAngle;
            float ctrl78 = fast->fastTurnRate;
            float turnTime = ::vu0::ps2_div(std::fabsf(val130), ctrl78);

            float val13C = tmp->attainDist;
            float ctrlC4 = fast->runMotionSpeed;
            float runTime = ::vu0::ps2_div(val13C, ctrlC4);

            // 401e860c-401e8614: bc1fl - if NOT (f2 < f0), clear shouldDash
            return turnTime < runTime;
        }
        return true;
    }();
    if (shouldDash) {
        // 401e8620-401e8640: tail call with SCRDash
        obj = tmp->base.object.addr;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)),
            importedRecordField("ScriptCtrlDef_SCRDash", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    float ctrlVal = fast->allowMaxSpeed;
    float objAC = tmp->base.motionSpeed;
    if (ctrlVal < objAC) {
        ::manager::CharacterClass* owner = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(tmp->base.characterClass.addr));
        reinterpret_cast<std::uint32_t&>(owner->variablePlaybackRate) = 0;
    }
}

// Exact port of dispatchScriptCtrlStatus (RETAIL GAMECORE 0x402076A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401E83E0 -- the same body at the retail address
// UPGRADED: mods -- dispatchScriptCtrlStatus is hookable
inline void dispatchScriptCtrlStatus(std::uint8_t* tmpWorkBytes, std::uint32_t moveMode, float turnAngle) {
    AOM_MOD_HOOK(dispatchScriptCtrlStatus, tmpWorkBytes, moveMode, turnAngle);
    ::gamecore::FastLegTmpWork* const tmp = reinterpret_cast<::gamecore::FastLegTmpWork*>(tmpWorkBytes);
    using namespace ::gamecore::player_start_re;

    // Jump table .rodata 0x40233C70 (read from the image): { 0x402076F0, 0x402077B0, 0x40207760,
    // 0x402076D0, 0x402077B0, 0x40207770 }; the case bodies are not in index order.
    switch (moveMode) {
    case ::gamecore::kAttainExecOutside: {
        if (!(0x1.921fb2p+0f < std::fabsf(turnAngle))) {  // 0x3FC90FD9
            CharaCtrlDispatchMovementScript(tmpWorkBytes, 1);
            return;
        }
        std::uint32_t obj = tmp->base.object.addr;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(obj),
            importedRecordField((0.0f <= turnAngle) ? "ScriptCtrlDef_SCRGoR" : "ScriptCtrlDef_SCRGoL",
                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }
    case ::gamecore::kAttainExecTooFar:
        CharaCtrlDispatchMovementScript(tmpWorkBytes, 1);
        return;
    case ::gamecore::kAttainExecTooNear: {
        std::uint32_t obj = tmp->base.object.addr;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(obj),
            importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }
    case ::gamecore::kAttainExecFacingAway: {
        std::uint32_t obj = tmp->base.object.addr;
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(obj),
            importedRecordField((0.0f <= turnAngle) ? "ScriptCtrlDef_SCRGoR" : "ScriptCtrlDef_SCRGoL",
                                offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }
    default:  // kAttainExecInside, kAttainExecLevel and anything >= 6
        return;
    }
}

namespace gamecore {
inline float adjustAnglePI(float angle);
}

// Exact port of setMoveModeScriptCtrlStatusSlowLeg (RETAIL GAMECORE 0x40210280)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F0BC8 -- character class offsets
// UPGRADED: mods -- setMoveModeScriptCtrlStatusSlowLeg is hookable
inline void setMoveModeScriptCtrlStatusSlowLeg(std::uint8_t* tmpWorkBytes, std::uint32_t moveMode) {
    AOM_MOD_HOOK(setMoveModeScriptCtrlStatusSlowLeg, tmpWorkBytes, moveMode);
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(tmpWorkBytes);
    using namespace ::gamecore::player_start_re;

    // 0x401f0bcc `sltiu v0,a1,7` + 0x401f0be8 `beq v0,zero,0x401f0e78`.
    if (moveMode >= 7u) {
        return;
    }

    // 0x401f0bec `lw s1,204(s0)` -- the branch's delay slot, so it ALWAYS runs even on the
    // out-of-range path; only cases 0 and 2 read it.
    const std::uint32_t ctrl = tmp->slowLegCtrlWork.addr;
    ::gamecore::SlowLegCtrlWork* const slow =
        ::kernel::ps2mem::ps2ptr<::gamecore::SlowLegCtrlWork>(static_cast<std::uint32_t>(ctrl));

    switch (moveMode) {
    case ::gamecore::kSlowLegMoveGo: {  // 0x401f0c08
        ::manager::CharacterClass* const owner = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(tmp->base.characterClass.addr));
        if (owner->controlMode != slow->base.stopCtrlMode) {
            return;
        }

        // 0x401f0c20/0c24/0c28/0c2c
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            importedRecordField("ScriptCtrlDef_SCRAccel", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

        if (slow->dash == 0) {
            return;
        }

        // 0x401f0c3c/0c40/0c48/0c5c -- tail call.
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            importedRecordField("ScriptCtrlDef_SCRDash", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;
    }

    case ::gamecore::kSlowLegMoveFastTurn: {  // 0x401f0d30
        const std::uint32_t obj = tmp->base.object.addr;
        if (0.0f <= tmp->goalAngle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 0x401f0d70..0d90
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRFastR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        } else {
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 0x401f0d44..0d68
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRFastL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
        return;
    }

    case ::gamecore::kSlowLegMoveStopTurn: {  // 0x401f0c68
        float aimAngle = tmp->goalAngle;
        const float negGoalAngle = -aimAngle;

        const float adjusted = ::gamecore::adjustAnglePI(tmp->layoutAngle - aimAngle);

        if (reinterpret_cast<std::uint32_t&>(slow->guardMode) != 0) {
            // 0x401f0c88..0ca0: |*(float*)(s0+0x158)| tested against 0x3FC90FDA.
            if (0x1.921fb4p+0f < std::fabsf(tmp->goalAngle)) {
                // 0x401f0ca8..0cc0: |adjusted - f21| tested against 0x40490FDA; `bc1tl` runs its
                // delay slot only when the compare is TRUE, and its target is the next
                // instruction, so this is a plain conditional assignment.
                if (0x1.921fb4p+1f <= std::fabsf(adjusted - negGoalAngle)) {
                    aimAngle = tmp->layoutAngle;  // 0x401f0cc4
                }
            }
        }

        const std::uint32_t obj = tmp->base.object.addr;
        if (0.0f <= aimAngle) {
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 0x401f0d08..0d28
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRStopR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        } else {
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 0x401f0cd8..0cfc
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRStopL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
        return;
    }

    case ::gamecore::kSlowLegMoveStop:  // 0x401f0d98
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;

    case ::gamecore::kSlowLegMoveBack:  // 0x401f0dc8
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            importedRecordField("ScriptCtrlDef_SCRBack", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;

    case ::gamecore::kSlowLegMoveBackStop:  // 0x401f0df8
        // The SAME symbol as case 3 (sym 151), not a copy-paste slip: 0x401f0df8/0e00 carry
        // their own HI16/LO16 relocation pair naming ScriptCtrlDef_SCRStop.
        ::manager::CharaCtrlSetScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
            importedRecordField("ScriptCtrlDef_SCRStop", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        return;

    case ::gamecore::kSlowLegMoveTrans: {  // 0x401f0e28
        const std::uint32_t obj = tmp->base.object.addr;
        if (0.0f <= tmp->localGoalOffset[0]) {
            ::manager::CharaCtrlSetScriptCtrlStatus(  // 0x401f0e3c..0e60 (tail j)
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRTransR", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        } else {
            // 0x401f0e68..0e70 is a `jal`, not a `j`: this arm falls through to the epilogue.
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ::kernel::ps2mem::ps2ptr<void>(obj),
                importedRecordField("ScriptCtrlDef_SCRTransL", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
        return;
    }

    default:
        return;
    }
}

namespace manager {
struct CameraContext;
}
namespace manager {
CameraContext* iosgluGetCameraContext();
}
