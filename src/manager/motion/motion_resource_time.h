#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {

void GetCharacterClassNodeQuaternionPos(std::int32_t* outQuatPtr, std::int32_t* outPosPtr,
                                        ::manager::CharacterClass* cc, std::int32_t nodeIdx, std::int32_t useCached);

inline void GetMotionMatrix(int32_t qdata, int32_t pdata, int32_t motion, int32_t param, uint8_t* pos, uint8_t* rot);
extern int32_t DldSysUndefSymbol;

extern "C" int GetMotionFrameDirectResource(uint8_t* animData1, uint8_t* animData2, uint8_t* resPtr, float scaledTime,
                                            float speed);

// Forward declaration for normalize helper
extern "C" void GAMEUTIL_convert_from_lw_to_game_coord(float* vec3);

extern "C" void GetMotionFloatFrameNoCaribration(uint8_t* quatBuffer, uint8_t* nodeStruct, int nodeCount, float frame);

// collTestSphereCapsule, PREVIEW MANAGER 0x40291FE8..0x402929A8.
inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj, uint32_t layoutIdx,
                                                         uint32_t surfIdx);
void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass, unsigned int group,
                              unsigned int surf);
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
void EntryCollisionFinder(int32_t* finder, int32_t objHandle, int32_t param3);

// Exact port of GetMotionResourceTime (RETAIL MANAGER 0x40292170)
// UPGRADED: mods -- GetMotionResourceTime is hookable
// UNRECOVERABLE: the ORDER of the two parameters.  The body reads a0 (GPR) and f12 (FP) and
// PS2 EABI draws those from independent pools, so `(int32_t, float)` and `(float, int32_t)`
// compile to byte-identical PS2 code.  No call site exists to break the tie: retail MANAGER has
// zero local `jal` to this address and retail GAMECORE.XFF does not import the name.  CHOSEN
// `(resource, rate)` because the rest of the family spells the resource first --
// GetMotionResourceFrames(int32_t motionPtr), GetMotionResourceOriginalFrames(int32_t).
inline float GetMotionResourceTime(int32_t motionRes, float frameRate) {
    AOM_MOD_HOOK(GetMotionResourceTime, motionRes, frameRate);
    const uint32_t field = static_cast<uint32_t>(motionRes) + 4u;

    const uint32_t packed = *::kernel::ps2mem::ps2ptr<const uint32_t>(field);
    float rateScale = 1.0f;
    const uint32_t rate = packed >> 20;
    if (rate != 0) {
        // 0x40292188-0x402921B0 is the compiler's unsigned-int-to-float sequence.  `srl` leaves
        // bit 31 clear, so the `bltz` arm can never be taken here; it is emitted because the
        // source operand is `unsigned`, and it is kept rather than folded away.
        float rf;
        if (static_cast<int32_t>(rate) < 0) {
            rf = static_cast<float>(static_cast<int32_t>((rate >> 1) | (rate & 1u)));
            rf = rf + rf;
        } else {
            rf = static_cast<float>(static_cast<int32_t>(rate));
        }
        rateScale = rf * 0.000244140625f;  // 0x402921B4 lui at,0x3980 == 2^-12
    }

    const float inv = ::vu0::ps2_div(1.0f, frameRate);
    const int16_t frames = *::kernel::ps2mem::ps2ptr<const int16_t>(field);
    return ::vu0::ps2_div((static_cast<float>(static_cast<int32_t>(frames) - 1) * inv), rateScale);
}

void interpAnimVec3(float t, float* out, int format, void* dataPtr, int frameA, int frameB);

// Exact port of normalizeAndAxisAlignVector (PREVIEW MANAGER 0x402479C0)
// Name invented: not in the binary
// UPGRADED: mods -- normalizeAndAxisAlignVector is hookable
inline void normalizeAndAxisAlignVector(uint8_t* vec) {
    AOM_MOD_HOOK(normalizeAndAxisAlignVector, vec);
    using namespace vu0;

    // Load input vector
    vec4f v = load(vec);

    // Compute dot product: mag² = x² + y² + z² (0x400979c4 `vmul.xyz` leaves .w untouched,
    // and only the .x/.y/.z broadcasts below are accumulated, so w never enters the sum)
    // VU0 pattern: v_sq = v * v, then horizontal add via vmulabc+vmaddabc+vmaddbc
    vec4f v_sq = vmul(v, v);  // {x², y², z², -}

    // Accumulate dot product in .w via broadcast pattern:
    // vmulabc.x ACC, vf0, v_sq: ACC.w = VF00.w * v_sq.x = 1.0 * x²
    vec4f acc = vmulabc_x(VF00, v_sq);
    // vmaddabc.y: ACC.w += VF00.w * v_sq.y = y²
    acc = vmaddabc_y(acc, VF00, v_sq);
    // vmaddbc.z: result.w = ACC.w + VF00.w * v_sq.z = x²+y²+z²
    vec4f mag_sq = vmaddbc_z(acc, VF00, v_sq);

    // vsqrt: Q = sqrt(mag_sq.w)
    // vwaitq: wait for sqrt to complete
    // cfc2: copy Q register to GPR
    float magnitude = vsqrt(mag_sq.w);

    float x = *(float*)(vec + 0);
    float y = *(float*)(vec + 4);
    float z = *(float*)(vec + 8);

    // Find dominant axis (largest absolute value)
    float abs_x = (x < 0.0f) ? -x : x;
    float abs_y = (y < 0.0f) ? -y : y;
    float abs_z = (z < 0.0f) ? -z : z;

    // Three-way dominant-axis dispatch.  All four compares in the binary are `c.olt.s`
    // (STRICT less-than), so any exact tie falls through toward Z; see the CFG trace above.
    if (abs_y < abs_x && abs_z < abs_x) {
        // X-store 0x40097a7c-0x40097a9c.  Sign from x (0x40097a80 `c.olt.s f2,f1`, f1 = 0).
        if (x < 0.0f) {
            magnitude = -magnitude;
        }
        *(float*)(vec + 4) = 0.0f;       // 0x40097a90 swc1 f1,4(a0)
        *(float*)(vec + 0) = magnitude;  // 0x40097a94 swc1 f0,0(a0)
        *(float*)(vec + 8) = 0.0f;       // 0x40097a9c swc1 f1,8(a0)  (jr ra delay slot)
    } else if (abs_x < abs_y && abs_z < abs_y) {
        // Y-store 0x40097b2c-0x40097b4c.  Sign from y (0x40097b30 `c.olt.s f4,f1`, f1 = 0).
        if (y < 0.0f) {
            magnitude = -magnitude;
        }
        *(float*)(vec + 0) = 0.0f;       // 0x40097b40 swc1 f1,0(a0)
        *(float*)(vec + 4) = magnitude;  // 0x40097b44 swc1 f0,4(a0)
        *(float*)(vec + 8) = 0.0f;       // 0x40097b4c swc1 f1,8(a0)  (jr ra delay slot)
    } else {
        // Z-store 0x40097b50-0x40097b70.  Sign from z (0x40097b54 `c.olt.s f3,f1`, f1 = 0).
        if (z < 0.0f) {
            magnitude = -magnitude;
        }
        *(float*)(vec + 0) = 0.0f;       // 0x40097b64 swc1 f1,0(a0)
        *(float*)(vec + 8) = magnitude;  // 0x40097b68 swc1 f0,8(a0)
        *(float*)(vec + 4) = 0.0f;       // 0x40097b70 swc1 f1,4(a0)  (jr ra delay slot)
    }
}

void GetCharacterClassOptionNodeGeo(float* outQuat, float* outPos, float* outOptional, uint8_t* cc, int32_t nodeIdx,
                                    int32_t flag);

// Exact port of GetMotionNodeQuaternionPosWithFlags (RETAIL MANAGER 0x40231770)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022DF78 -- character class offsets
// UPGRADED: mods -- GetMotionNodeQuaternionPosWithFlags is hookable
inline void GetMotionNodeQuaternionPosWithFlags(float* outQuat, float* outPos, float* outOptional, int32_t nameOrId,
                                                int nodeIdx, int flags) {
    AOM_MOD_HOOK(GetMotionNodeQuaternionPosWithFlags, outQuat, outPos, outOptional, nameOrId, nodeIdx, flags);
    using namespace vu0;
    // t2 â€” worker never reads it

    uint8_t* s3 = nullptr;  // daddu s3,zero,zero (prologue)
    ::manager::LayoutClass* s3Layout = reinterpret_cast<::manager::LayoutClass*>(s3);
    ::manager::CharacterClass* s3Obj = reinterpret_cast<::manager::CharacterClass*>(s3);
    uint8_t* cc = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nameOrId))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    if (cc == nullptr) {
        // 0x4007e138 â€” layout-object fallback; s3 = lc -> tail.
        s3 = reinterpret_cast<uint8_t*>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nameOrId))));
        s3Layout = reinterpret_cast<::manager::LayoutClass*>(s3);
        s3Obj = reinterpret_cast<::manager::CharacterClass*>(s3);
        if (s3 != nullptr) {  // (host null-guard; PS2 would read low RAM)
            uint8_t* ptr1 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s3Layout->quatPtr.addr));
            store(outQuat, load(ptr1));
            // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
            // would carry the neighbouring field in its upper word.
            uint8_t* ptr2 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s3Layout->posPtr.addr));
            store(outPos, load(ptr2));
        }
    } else if (nodeIdx > 0 && (nodeIdx & ::manager::kMotionOptionNode) != 0) {
        // 0x4007dfd4 â€” option-node arm; returns with s3 == 0 (skips the tail).
        GetCharacterClassOptionNodeGeo(outQuat, outPos, outOptional, cc, nodeIdx & static_cast<int>(0xfffeffffu),
                                       flags);
        return;
    } else {
        s3 = cc;
        s3Layout = reinterpret_cast<::manager::LayoutClass*>(s3);
        s3Obj = reinterpret_cast<::manager::CharacterClass*>(s3);  // daddu s3,a2 (delay 0x4007e018)
        if (nodeIdx == -2) {
            // 0x4007e050 â€” direct copy from the slot pointers.
            uint8_t* ptr1 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ccObj->layout.posPtr.addr));
            store(outPos, load(ptr1));
            uint8_t* ptr2 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ccObj->layout.quatPtr.addr));
            store(outQuat, load(ptr2));
        } else if (nodeIdx == -1) {
            uint8_t* posSrc =
                (s3 != nullptr)
                    ? (reinterpret_cast<uint8_t*>(&s3Obj->rootBasePos))
                    : ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint));
            store(outPos, load(posSrc));
            uint8_t* quatSrc =
                (cc != nullptr)
                    ? reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ccObj->layout.quatPtr.addr))
                    : ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion));
            store(outQuat, load(quatSrc));
        } else if (nodeIdx == -3) {
            uint8_t* ptr1 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ccObj->layout.posPtr.addr));
            store(outPos, load(ptr1));
            store(outQuat, load(ccObj->rootQuaternion));
            float spQ[4];  // sp+0
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(spQ, -32768, ::YUnitVector);
            // EE quat product 0x4007e0d8..0x4007e100: vf11 = *(s1) = outQuat,
            // vf12 = *(sp) = spQ; outQuat = vf12 (X) vf11 = quat_mul(spQ, outQuat).
            vec4f a = load(reinterpret_cast<uint8_t*>(spQ));
            vec4f b = load(reinterpret_cast<uint8_t*>(outQuat));
            store(outQuat, quat_mul(a, b));
        } else {
            int32_t pQ;
            int32_t pP;
            GetCharacterClassNodeQuaternionPos(&pQ, &pP, ccObj, nodeIdx, flags);
            store(outPos, load(::kernel::ps2mem::ps2ptr<uint8_t>(  // outPos  <- *(matrix row3 ptr)
                              static_cast<uint32_t>(pP))));
            store(outQuat, load(::kernel::ps2mem::ps2ptr<uint8_t>(  // outQuat <- *(quat array ptr)
                               static_cast<uint32_t>(pQ))));
        }
    }

    // tail 0x4007e15c: optional quad from s3+0x90.
    if (outOptional != nullptr && s3 != nullptr) {
        store(outOptional, load(s3Obj->layout.scale));
    }
}

}  // namespace manager

#include "../character/character_obj.h"
#include <cstdint>
#include "../animation/animation.h"
#include "motion_includes.h"
#include "../render/zfog.h"
#include "../animation/pqs_anim_frame.h"
#include <cstdint>
#include "motion_includes.h"
#include <cstdint>
#include "motion_includes.h"
#include "../animation/get_size_gaze_ik_work.h"

#include "../animation/animation.h"
#include "motion_includes.h"
// === end transitional wrapper ===
