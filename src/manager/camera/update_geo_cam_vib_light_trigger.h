#pragma once
#include "../manager_cells_scalar.h"
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "../lighting/light_col_man_struct.h"
#include "../animation/object_animation_frame_struct.h"

namespace manager {
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548
}  // namespace manager
//
// SetGeometryPointerNodePosState / kickLWS are not declared earlier in the
// include chain, so they are forward-declared here.
#ifndef SETGEOMETRYPOINTERNODE_DECL
#define SETGEOMETRYPOINTERNODE_DECL
namespace manager {
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* addr1,
                                    void* addr2);  // 0x402ACB68
}  // namespace manager
#endif
#ifndef KICKLWS_DECL
#define KICKLWS_DECL
int32_t kickLWS(uint8_t* layoutClass, int32_t a1, int32_t gp, int32_t targetObj, int32_t a4, int32_t triggerObj);
#endif
#ifndef SEQUENCEKICKCAMERAVIBRATION_DECL
#define SEQUENCEKICKCAMERAVIBRATION_DECL
// SequenceKickCameraVibration: PREVIEW MANAGER 0x402E1C50 (image 0x40131C50).
namespace manager {
inline int32_t SequenceKickCameraVibration(int32_t vibObj, int32_t geoPtr);
}  // namespace manager
#endif

namespace manager {

// Exact port of updateCamVibGeo (RETAIL MANAGER 0x40290408)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40288140 -- the same body at the retail address
// UPGRADED: mods -- updateCamVibGeo is hookable
inline void updateCamVibGeo(uint8_t* destPtr, uint8_t* srcPtr1, int32_t index, uint8_t* quatPtr1, uint8_t* quatPtr2,
                            int32_t flag) {
    AOM_MOD_HOOK(updateCamVibGeo, destPtr, srcPtr1, index, quatPtr1, quatPtr2, flag);
    using namespace vu0;

    ::manager::LayoutClass* const dest = GetLayoutClass(destPtr);  // s2
    uint8_t* const destPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dest->posPtr.addr));
    ::manager::LayoutClass* const src = GetLayoutClass(srcPtr1);

    alignas(16) uint8_t matrixBuf[64];  // sp+0
    alignas(16) float nodePos[4];       // sp+64
    alignas(16) float nodeQuat[4];      // sp+80
    const uint8_t* matrixPtr;
    if (index > 0 && (index & static_cast<int32_t>(::manager::kMotionOptionNode)) == 0) {
        matrixPtr = reinterpret_cast<const uint8_t*>(src->nodeMatrices4.get()) + (index << 6);  // 0x4029048c
    } else {
        GetMotionNodeQuaternionPosToolCoord(nodeQuat, nodePos, static_cast<int>(reinterpret_cast<uintptr_t>(srcPtr1)),
                                            index, 1);
        vec4f r0, r1, r2;
        quat_matrix_rows(load(nodeQuat), r0, r1, r2);
        r0.w = r1.w = r2.w = 0.0f;  // vmr32.w vf14..16,vf0
        store(matrixBuf + 0x00, r0);
        store(matrixBuf + 0x10, r1);
        store(matrixBuf + 0x20, r2);
        store(matrixBuf + 0x30, vmove_w(load(nodePos), VF00));
        matrixPtr = matrixBuf;
    }

    const vec4f v = load(quatPtr1);
    vec4f acc = vmulabc_x(load(matrixPtr + 0x00), v);
    acc = vmaddabc_y(acc, load(matrixPtr + 0x10), v);
    acc = vmaddabc_z(acc, load(matrixPtr + 0x20), v);
    store(destPos, vmaddbc_w(acc, load(matrixPtr + 0x30), v));  // 0x40290548 sqc2 vf10,0(s4)

    // 0x4029054c..0x402905cc: the destination's world matrix from its own quaternion and position.
    ::kernel::Mat4* const destMatrix = dest->nodeMatrices2.get();
    vec4f q0, q1, q2;
    quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dest->quatPtr.addr))), q0, q1,
                     q2);
    q0.w = q1.w = q2.w = 0.0f;
    store(destMatrix->m[0], q0);
    store(destMatrix->m[1], q1);
    store(destMatrix->m[2], q2);
    store(destMatrix->m[3],
          vmove_w(load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dest->posPtr.addr))), VF00));

    if (flag == 0 && reinterpret_cast<const ::manager::ObjectAnimationFrame*>(
                         quatPtr1 - offsetof(::manager::ObjectAnimationFrame, translate))
                             ->trigger.kick != 0) {
        // Low-4GB arena: the geometry pointer at sp+96 goes out as a 4-byte word.
        static thread_local const std::uintptr_t s_stackBuf =
            ::kernel::ps2mem::createPartition(sizeof(float) * 16, 0x10);
        float* const stackBuf = reinterpret_cast<float*>(s_stackBuf);
        // a3/t0 are the LO16 pairs at 0x402905F4/0x402905FC, whose relocs name IdentityQuaternion and ZeroPoint.
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(stackBuf),
                                       static_cast<int32_t>(reinterpret_cast<uintptr_t>(destPtr)), 0,
                                       static_cast<void*>(const_cast<float*>(::IdentityQuaternion)),
                                       static_cast<void*>(const_cast<float*>(::ZeroPoint)));
        SequenceKickCameraVibration(static_cast<int32_t>(reinterpret_cast<uintptr_t>(quatPtr2)),
                                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(stackBuf)));
    }
}

// Exact port of updateLightGeo (PREVIEW MANAGER 0x40288650)
// UPGRADED: mods -- updateLightGeo is hookable
inline void updateLightGeo(uint8_t* classPtr1, uint8_t* classPtr2, int32_t index, uint8_t* quatBase) {
    AOM_MOD_HOOK(updateLightGeo, classPtr1, classPtr2, index, quatBase);
    using namespace vu0;

    // Stack frame: 160 bytes
    alignas(16) uint8_t matrixBuf[64];   // sp+0..sp+63 (matrix rows 0-3)
    alignas(16) uint8_t stackBuf64[16];  // sp+64 (filled by GetMotionNodeQuaternionPosToolCoord)
    alignas(16) uint8_t stackBuf80[16];  // sp+80

    // jal 0x4026f1a0 (ghidra) = 0x400BF1A0 (reloc2) = GetLayoutClass(classPtr1)
    // a0 is forwarded unchanged (not saved to a register in the prologue)
    int32_t class1Handle = static_cast<int32_t>(reinterpret_cast<uintptr_t>(classPtr1));
    ::manager::LayoutClass* result1 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(class1Handle)));
    ::manager::LayoutClass* layoutClass1 = result1;

    uint8_t* resultPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClass1->posPtr.addr));

    // jal 0x4026f1a0 again, with a0 = classPtr2 (set at 0x400d868c from s0, which is a1)
    // 0x400d8698 delay slot: lw s3,316(v0) — s3 = *(result1 + 0x13c), quat output destination
    uint8_t* quatOutputPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClass1->quatPtr.addr));

    int32_t class2Handle = static_cast<int32_t>(reinterpret_cast<uintptr_t>(classPtr2));
    ::manager::LayoutClass* result2 =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(class2Handle)));
    ::manager::LayoutClass* layoutClass2 = result2;

    uint8_t* quatBase16 = quatBase + 16;
    uint8_t* quatBase32 = quatBase + 32;

    uint8_t* matrixPtr;
    uint8_t* quatInputPtr;

    if (index < 0 || (index & ::manager::kMotionOptionNode) != 0) {
        GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(stackBuf64), reinterpret_cast<float*>(stackBuf80),
                                            static_cast<int>(reinterpret_cast<uintptr_t>(classPtr2)), index, 1);

        // Quat-to-matrix conversion from sp+64 (0x400d870c: lqc2 vf11,0(s0), where s0 = sp+64)
        vec4f vf11 = load(stackBuf64);
        const vec4f vf0 = VF00;
        vec4f vf12 = vf0;
        vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};  // 0x400d8708: vaddbc.xyz.w vf12,vf0,vf0

        // Quat-to-matrix (0x400d8710..0x400d8764)
        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0;
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};

        vec4f ACC = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(ACC, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }
        vec4f vf10;
        {
            vec4f t = vmadd(ACC, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }
        ACC = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(ACC, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vmsubbc_w(ACC, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }
        ACC = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(ACC, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }
        ACC = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(ACC, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }

        // Transpose permute (0x400d874c..0x400d8764)
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        // Store matrix rows (0x400d8768..0x400d8770)
        store(matrixBuf + 0x00, vf14);
        store(matrixBuf + 0x10, vf15);
        store(matrixBuf + 0x20, vf16);

        // Fourth row from sp+80 (0x400d8704: addiu v0,sp,80; 0x400d8774: lqc2 vf4,0(v0))
        vec4f vf4 = load(stackBuf80);
        vf4 = vmove_w(vf4, vf0);
        store(matrixBuf + 0x30, vf4);  // 0x400d877c: sqc2 vf4,48(v1), v1=sp

        matrixPtr = matrixBuf;
        quatInputPtr = stackBuf64;  // s0 = sp+64 at quat multiply (0x400d8780)
    } else {
        uint32_t matrixOffset = static_cast<uint32_t>(index) << 6;
        uint32_t quatInputOffset = static_cast<uint32_t>(index) << 4;
        uint8_t* matrixArrayBase =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClass2->nodeMatrices4.addr));
        uint8_t* quatInputArrayBase =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClass2->nodeQuats.addr));
        matrixPtr = matrixArrayBase + matrixOffset;           // s4
        quatInputPtr = quatInputArrayBase + quatInputOffset;  // s0
    }

    vec4f vf11 = load(quatInputPtr);
    vec4f vf12 = load(quatBase32);

    // Standard quaternion multiply (0x400d8788..0x400d87ac)
    const vec4f vf13 = quat_mul(vf12, vf11);

    store(quatOutputPtr, vf13);  // 0x400d87b0: sqc2 vf13,0(s3)

    {  // 0x400d87b4..0x400d87d4
        const vec4f q = load(quatOutputPtr);
        store(quatOutputPtr, vmulq(q, vrsqrt(1.0f, dot4(q, q))));
    }

    vec4f vf8 = load(quatBase16);
    const vec4f vf14 = load(matrixPtr + 0x00);  // 0x400d87dc: lqc2 vf14,0(s4)
    const vec4f vf15 = load(matrixPtr + 0x10);
    const vec4f vf16 = load(matrixPtr + 0x20);
    vec4f vf17 = load(matrixPtr + 0x30);

    // Standard mat4*vec4 (0x400d87ec..0x400d87f8)
    vec4f vf10 = vmulabc_x(vf14, vf8);
    vf10 = vmaddabc_y(vf10, vf15, vf8);
    vf10 = vmaddabc_z(vf10, vf16, vf8);
    vf10 = vmaddbc_w(vf10, vf17, vf8);

    store(resultPtr, vf10);  // 0x400d87fc: sqc2 vf10,0(s6)
    // 0x400d8800..0x400d8824: epilogue (restore s0-s6, ra, sp+=160, jr ra)
}

inline bool IsEnvelopeGameLightType(uint32_t flags_2c);
inline void UpdateGameLight(::manager::GameLightClass* gl, const uint8_t* animData);
inline void UpdateClipGameLight(::manager::GameLightClass* gl, const uint8_t* animData);

// Exact port of updateGameLightGeo (PREVIEW MANAGER 0x40288C60)
// UPGRADED: mods -- updateGameLightGeo is hookable
inline void updateGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj) {
    AOM_MOD_HOOK(updateGameLightGeo, charClass, lightGeo, gameObj);
    using namespace vu0;

    if (gameObj == nullptr)
        return;

    const ::manager::GameLightClass* const gameLight = reinterpret_cast<const ::manager::GameLightClass*>(gameObj);
    const bool valid = IsEnvelopeGameLightType(gameLight->flags);

    if (!valid) {  // 400d8c90 bne v0,zero
        // 400d8c98 `lw v0,292(s0)` -- reachable again now that `valid` is computed.
        if (static_cast<uint32_t>(charClass->hasGeometryPointer) == 0) {  // 400d8c9c beq v0,zero
            return;                                                       // 400d8d30..400d8d44
        }
    }

    // VU0 quaternion multiply: charClass+0x13c quat * lightGeo+0x20 quat → lightGeo+0x20
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->quatPtr.addr));
    vec4f vf11 = load(quatPtr);
    vec4f vf12 = load(lightGeo + 0x20);

    // Standard quaternion multiply pattern
    const vec4f vf13 = quat_mul(vf12, vf11);

    store(lightGeo + 0x20, vf13);

    // VU0 mat4*vec4: charClass+0x158 matrix * lightGeo+0x10 vec → lightGeo+0x10
    const ::kernel::Mat4* const matrixPtr = charClass->nodeMatrices2.get();
    vec4f vf8 = load(lightGeo + 0x10);
    const vec4f vf14 = load(matrixPtr->m[0]);
    const vec4f vf15 = load(matrixPtr->m[1]);
    const vec4f vf16 = load(matrixPtr->m[2]);
    vec4f vf17 = load(matrixPtr->m[3]);

    // Standard mat4*vec4 pattern
    vec4f vf10 = vmulabc_x(vf14, vf8);
    vf10 = vmaddabc_y(vf10, vf15, vf8);
    vf10 = vmaddabc_z(vf10, vf16, vf8);
    vf10 = vmaddbc_w(vf10, vf17, vf8);

    store(lightGeo + 0x10, vf10);

    UpdateGameLight(reinterpret_cast<::manager::GameLightClass*>(gameObj), lightGeo);  // 400d8d24
}

// Exact port of updateClipGameLightGeo (PREVIEW MANAGER 0x40288D48)
// UPGRADED: mods -- updateClipGameLightGeo is hookable
inline void updateClipGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj) {
    AOM_MOD_HOOK(updateClipGameLightGeo, charClass, lightGeo, gameObj);
    using namespace vu0;

    if (gameObj == nullptr)
        return;

    // 400d8d70 `jal 0x40274be0` [R_MIPS_26 name='IsEnvelopeGameLightType'], a0 = gameObj from
    // the delay slot at 400d8d6c.  Host equivalent takes the FIELD, so the callee's own
    // `lw v0,44(a0)` is spelled here -- see the fuller note in updateGameLightGeo above.
    const ::manager::GameLightClass* const gameLight = reinterpret_cast<const ::manager::GameLightClass*>(gameObj);
    const bool valid = IsEnvelopeGameLightType(gameLight->flags);

    if (!valid) {
        // Check charClass+0x124 flag
        if (static_cast<uint32_t>(charClass->hasGeometryPointer) == 0) {
            return;
        }
    }

    // VU0 quaternion multiply: charClass+0x13c quat * lightGeo+0x20 quat → lightGeo+0x20
    uint8_t* quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->quatPtr.addr));
    vec4f vf11 = load(quatPtr);
    vec4f vf12 = load(lightGeo + 0x20);

    // Standard quaternion multiply pattern
    const vec4f vf13 = quat_mul(vf12, vf11);

    store(lightGeo + 0x20, vf13);

    // VU0 mat4*vec4: charClass+0x158 matrix * lightGeo+0x10 vec → lightGeo+0x10
    const ::kernel::Mat4* const matrixPtr = charClass->nodeMatrices2.get();
    vec4f vf8 = load(lightGeo + 0x10);
    const vec4f vf14 = load(matrixPtr->m[0]);
    const vec4f vf15 = load(matrixPtr->m[1]);
    const vec4f vf16 = load(matrixPtr->m[2]);
    vec4f vf17 = load(matrixPtr->m[3]);

    // Standard mat4*vec4 pattern
    vec4f vf10 = vmulabc_x(vf14, vf8);
    vf10 = vmaddabc_y(vf10, vf15, vf8);
    vf10 = vmaddabc_z(vf10, vf16, vf8);
    vf10 = vmaddbc_w(vf10, vf17, vf8);

    store(lightGeo + 0x10, vf10);

    UpdateClipGameLight(reinterpret_cast<::manager::GameLightClass*>(gameObj), lightGeo);  // 400d8e0c
}

int DeleteCollMan(std::int32_t collManPtr);     // 0x4026B290
void DeleteGlobalLight(std::int32_t lightObj);  // 0x402754C8
void DeleteGameLight(std::int32_t lightClass);  // 0x40273ED0
// Exact port of SubCallDeleteFuncNonISysObjTypeRes (PREVIEW MANAGER 0x40288E70) — ghidra 0x40288E70 = relocated2
// UPGRADED: mods -- SubCallDeleteFuncNonISysObjTypeRes is hookable
inline void SubCallDeleteFuncNonISysObjTypeRes(std::int32_t obj, std::int32_t type) {
    AOM_MOD_HOOK(SubCallDeleteFuncNonISysObjTypeRes, obj, type);
    const std::uint32_t idx = static_cast<std::uint32_t>(type - 15);
    if (idx >= 21u) {
        return;  // 400d8ec8 arm
    }
    switch (type) {
    case ::manager::kAnimTrackFogAnim:  // table[2]  -> 0x40288EA0
        DeleteCollMan(obj);             // 400d8ea4 tail j DeleteCollMan
        return;
    case ::manager::kAnimTrackGlobalLightOutRange:  // table[9]  -> 0x40288EB0
        DeleteGlobalLight(obj);                     // 400d8eb4 tail j DeleteGlobalLight
        return;
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1:
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10:  // table[12,13,18,19,20] -> 0x40288EC0
        DeleteGameLight(obj);                       // 400d8ec0 jal, then falls into the epilogue
        return;
    default:
        return;  // every other in-range type -> 0x40288EC8
    }
}

// Exact port of updateLWSTriggerGeo (PREVIEW MANAGER 0x40288370)
// UPGRADED: mods -- updateLWSTriggerGeo is hookable
// Prologue (image 0x400D8370..): a0 -> sp+160, a1 -> GetLayoutClass, a2 -> sp+168,
// a3 -> s8 (`daddu s8,a3` @0x400D83B0), t0 -> s0 (`daddu s0,t0` @0x400D8380),
// t1 -> s5 (`daddu s5,t1` @0x400D8398), t2 -> sp+172, t3 -> sp+176.
inline void updateLWSTriggerGeo(uint8_t* kickClass, int32_t obj, int32_t kickObj, uint8_t* targetObj, int32_t nodeIndex,
                                int32_t layoutBase, int32_t triggerActive, int32_t callbackParam) {
    AOM_MOD_HOOK(updateLWSTriggerGeo, kickClass, obj, kickObj, targetObj, nodeIndex, layoutBase, triggerActive,
                 callbackParam);
    using namespace vu0;

    // Low-4GB arena: stackFrame goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackFrame =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 272, 0x10);
    uint8_t* const stackFrame = reinterpret_cast<uint8_t*>(s_stackFrame);
    float* stack64 = reinterpret_cast<float*>(stackFrame + 64);
    float* stack80 = reinterpret_cast<float*>(stackFrame + 80);
    float* stack96 = reinterpret_cast<float*>(stackFrame + 96);
    float* matrixStack = reinterpret_cast<float*>(stackFrame);

    const int32_t s0 = nodeIndex;
    uint8_t* const animFrame = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutBase));
    uint8_t* const frameQuat = animFrame + 0x20;
    uint8_t* const framePos = animFrame + 0x10;
    const int32_t s8 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(targetObj));

    ::manager::LayoutClass* objLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    float* stack180 =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objLayout->posPtr.addr));  // lw v0,308(s2)
    float* objQuat =
        ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objLayout->quatPtr.addr));  // lw s1,316(s2)
    ::manager::LayoutClass* const targetLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s8)));

    const vec4f vf0 = VF00;
    vec4f vf10 = vf0, vf11 = vf0, vf12 = vf0, vf13 = vf0, vf14 = vf0, vf15 = vf0, vf16 = vf0, vf17 = vf0;
    vec4f vf4 = vf0;
    vec4f acc = vf0;

    // bltz s0 @0x400D8400, blezl s0 @0x400D8408 (s0 == 0 -> table, index 0), bne on
    // (s0 & 0x10000) @0x400D8418. The table arm jumps over the quaternion-to-matrix block.
    float* nodeQuat;
    float* nodeMatrix;
    if (s0 < 0 || (s0 & ::manager::kMotionOptionNode) != 0) {
        nodeQuat = stack64;        // addiu s3,sp,64 @0x400D83E4
        nodeMatrix = matrixStack;  // daddu s4,sp @0x400D8404
        GetMotionNodeQuaternionPosToolCoord(stack64, stack80, static_cast<int>(s8), s0, 1);

        vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0
        vf11 = load(nodeQuat);
        vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};  // vmr32.w vf14,vf0
        vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};  // vmr32.w vf15,vf0
        vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};  // vmr32.w vf16,vf0
        acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, vf10.w};
        }
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, vf13.w};
        }
        acc = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }
        acc = vopmula(vf13, vf12);
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, vf17.w};
        }
        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(matrixStack + 0, vf14);
        store(matrixStack + 4, vf15);
        store(matrixStack + 8, vf16);
        vf4 = load(stack80);
        vf4 = vmove_w(vf4, vf0);
        store(matrixStack + 12, vf4);
    } else {
        // lw a1,348(t1) / lw a0,340(t1): the CONTENTS of the target class's +0x15C / +0x154.
        nodeMatrix = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(targetLayout->nodeMatrices4.addr + (static_cast<uint32_t>(s0) << 6)));
        nodeQuat = reinterpret_cast<float*>(
            static_cast<uintptr_t>(targetLayout->nodeQuats.addr + (static_cast<uint32_t>(s0) << 4)));
    }
    vf11 = load(nodeQuat);              // 402884c8 lqc2 vf11,0(s3)
    vec4f vf12_quat = load(frameQuat);  // 402884cc lqc2 vf12,0(s6)
    vf13 = vmul(vf11, vf12_quat);       // 402884d0 4bec5b6a vmul.xyzw vf13,vf11,vf12
    vf13.x = vf13.x + vf13.y;           // 402884d4 4b0d6b41 vaddbc.x.y vf13,vf13,vf13
    vf13.x = vf13.x + vf13.z;           // 402884d8 4b0d6b42 vaddbc.x.z vf13,vf13,vf13
    vf13.w = vf13.w - vf13.x;           // 402884dc 4a2d6b44 vsubbc.w.x vf13,vf13,vf13
    vf14.x = vf12_quat.x * vf11.w;      // 402884e0 4bcb639b vmulbc.xyz.w vf14,vf12,vf11
    vf14.y = vf12_quat.y * vf11.w;
    vf14.z = vf12_quat.z * vf11.w;
    vf15.x = vf11.x * vf12_quat.w;  // 402884e4 4bcc5bdb vmulbc.xyz.w vf15,vf11,vf12
    vf15.y = vf11.y * vf12_quat.w;
    vf15.z = vf11.z * vf12_quat.w;
    acc = vopmula(vf12_quat, vf11);  // 402884e8 4bcb62fe vopmula.xyz ACC,vf12,vf11
    {
        vec4f t = vopmsub(acc, vf11, vf12_quat);  // 402884ec 4bcc5c2e vopmsub.xyz vf16,vf11,vf12
        vf16 = {t.x, t.y, t.z, vf16.w};
    }
    vf13.x = vf14.x + vf15.x;  // 402884f0 4bcf7368 vadd.xyz vf13,vf14,vf15
    vf13.y = vf14.y + vf15.y;
    vf13.z = vf14.z + vf15.z;
    vf13.x = vf13.x + vf16.x;  // 402884f4 4bd06b68 vadd.xyz vf13,vf13,vf16
    vf13.y = vf13.y + vf16.y;
    vf13.z = vf13.z + vf16.z;
    store(objQuat, vf13);  // 402884f8 sqc2 vf13,0(s1)

    // Normalize (402884fc-4028851c): the 4-lane sum of squares accumulates into lane .x.
    vf14 = load(objQuat);             // 402884fc lqc2 vf14,0(s1)
    vf15 = vmul(vf14, vf14);          // 40288500 4bee73ea vmul.xyzw vf15,vf14,vf14
    vf15.x = vf15.x + vf15.y;         // 40288504 4b0f7bc1 vaddbc.x.y vf15,vf15,vf15
    vf15.x = vf15.x + vf15.z;         // 40288508 4b0f7bc2 vaddbc.x.z vf15,vf15,vf15
    vf15.x = vf15.x + vf15.w;         // 4028850c 4b0f7bc3 vaddbc.x.w vf15,vf15,vf15
    float Q = vrsqrt(vf0.w, vf15.x);  // 40288510 vrsqrt Q,vf0w,vf15x
    vf15 = vmulq(vf14, Q);            // 40288518 vmulq.xyzw vf15,vf14,Q
    store(objQuat, vf15);             // 4028851c sqc2 vf15,0(s1)

    // Matrix*vector transform (40288520-40288548)
    vec4f vf8 = load(framePos);
    vec4f row0 = load(nodeMatrix + 0);
    vec4f row1 = load(nodeMatrix + 4);
    vec4f row2 = load(nodeMatrix + 8);
    vec4f row3 = load(nodeMatrix + 12);
    acc = vmulabc_x(row0, vf8);
    acc = vmaddabc_y(acc, row1, vf8);
    acc = vmaddabc_z(acc, row2, vf8);
    vf10 = vmaddbc_w(acc, row3, vf8);
    store(stack180, vf10);

    // SECOND quaternion-to-matrix conversion (40288558-402885cc)
    // Load pointers: a0=s2+0x134, v1=s2+0x158, v0=s2+0x13c
    float* a0_ptr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objLayout->posPtr.addr));
    float* v1_ptr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objLayout->nodeMatrices2.addr));
    float* v0_ptr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objLayout->quatPtr.addr));

    // Load quaternion from v0_ptr (s2+0x13c)
    vf11 = load(v0_ptr);
    vf12 = vf0;
    vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, vf12.w};  // vaddbc.xyz.w vf12,vf0,vf0 -> (1,1,1)

    vf14 = vf0;
    vf15 = vf0;
    vf16 = vf0;
    vf14 = {vf14.x, vf14.y, vf14.z, vmr32(vf0).w};  // vmr32.w vf14,vf0
    vf15 = {vf15.x, vf15.y, vf15.z, vmr32(vf0).w};  // vmr32.w vf15,vf0
    vf16 = {vf16.x, vf16.y, vf16.z, vmr32(vf0).w};  // vmr32.w vf16,vf0

    // Quat-to-matrix (faithful VU0 masks; disasm 0x400d8558..0x400d85b4)
    acc = vopmula(vf11, vf12);
    {
        vec4f t = vmadd(acc, vf0, vf0);
        vf11 = {t.x, t.y, t.z, vf11.w};
    }  // vmadd.xyz vf11,vf0,vf0
    {
        vec4f t = vmadd(acc, vf11, vf12);
        vf10 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf10,vf11,vf12
    {
        vec4f t = vmul(vf11, vf10);
        vf13 = {t.x, t.y, t.z, 0.0f};
    }  // vmul.xyz vf13,vf11,vf10
    acc = vopmula(vf11, vf10);
    {
        vec4f t = vmaddbc_w(acc, vf10, vf11);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmaddbc.xyz.w vf15,vf10,vf11
    {
        vec4f t = vmsubbc_w(acc, vf10, vf11);
        vf16 = {t.x, t.y, t.z, vf16.w};
    }  // vmsubbc.xyz.w vf16,vf10,vf11
    acc = vopmula(vf13, vf12);
    {
        vec4f t = vmadd(acc, vf13, vf12);
        vf17 = {t.x, t.y, t.z, 0.0f};
    }  // vmadd.xyz vf17,vf13,vf12
    acc = vopmula(vf15, vf12);
    {
        vec4f t = vmadd(acc, vf0, vf0);
        vf15 = {t.x, t.y, t.z, vf15.w};
    }  // vmadd.xyz vf15,vf0,vf0
    {
        vec4f t = vsub(vf12, vf17);
        vf14 = {t.x, t.y, t.z, vf14.w};
    }
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store matrix to v1_ptr
    store(v1_ptr + 0, vf14);
    store(v1_ptr + 4, vf15);
    store(v1_ptr + 8, vf16);
    vf4 = load(a0_ptr);
    vf4 = vmove_w(vf4, vf0);  // vmove.w vf4,vf0 (keep xyz, w=1)
    store(v1_ptr + 12, vf4);

    // Conditional LWS kick (402885d0-4028861c)
    // lb v0,48(s5) → check byte at layoutBase+0x30
    uint8_t triggerByte =
        static_cast<uint8_t>(reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animFrame)->trigger.kick);

    if (triggerByte != 0 && triggerActive != 0) {
        void* addr1 = static_cast<void*>(const_cast<float*>(::IdentityQuaternion));
        void* addr2 = static_cast<void*>(const_cast<float*>(::ZeroPoint));

        // jal SetGeometryPointerNodePosState (s0=stack96, a1=obj, a2=0, a3=addr1, t0=addr2)
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(stack96), obj, 0, addr1, addr2);

        // jal kickLWS @0x40288618: a0=sp+172, a1=sp+168, a2=s8, a3=sp+176, t0=sp+160, t1=sp+96.
        kickLWS(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(triggerActive))), kickObj,
                static_cast<int32_t>(s8), callbackParam, static_cast<int32_t>(reinterpret_cast<uintptr_t>(kickClass)),
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stack96))));
    }
}

// Exact port of update_camera_region_geometry (PREVIEW MANAGER 0x402888B8)
// UPGRADED: mods -- update_camera_region_geometry is hookable
inline void update_camera_region_geometry(void* layoutObj, void* paramObj, int32_t flags, void* regionObj,
                                          int32_t regionType) {
    AOM_MOD_HOOK(update_camera_region_geometry, layoutObj, paramObj, flags, regionObj, regionType);
    using namespace vu0;

    alignas(16) float nodeLocalPos[4];
    alignas(16) float nodeScale[4];
    alignas(16) float baseScale[4];
    alignas(16) float nodeMatrix[16];
    alignas(16) float nodeQuat[4];
    alignas(16) float nodePos[4];
    uint8_t* const kf = reinterpret_cast<uint8_t*>(regionObj);

    // 0x400D88BC/C4 sect-10 0x40318D10 = (1,1,1,1), copied to sp+0x20 by two ld/sd pairs.
    std::memcpy(baseScale,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::volumeShapeUnitScale)),
                16);
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(layoutObj));  // 400d8904
    if (paramObj != nullptr) {                                                                           // 400d890c
        ::manager::LayoutClass* const parentLayout =
            ::manager::GetLayoutClass(static_cast<uint8_t*>(paramObj));  // 400d8914
        if (parentLayout != nullptr)                                     // 400d891c beql
            std::memcpy(baseScale, parentLayout->scale, 16);             // 400d8924/28
    }
    if (regionType >= 43 || regionType < 39)
        return;  // 400d892c..893c

    std::memcpy(nodeLocalPos, kf + 0x10, 16);  // 400d8944/54
    {
        const vec4f v5 = load(kf + 0x30);                            // 400d8958
        store(nodeScale, vmove_xyz(v5, vmul(v5, load(baseScale))));  // 400d8960 vmul.xyz
    }
    uint8_t* const posOut = ::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr);    // 400d8974 s4
    uint8_t* const quatOut = ::kernel::ps2mem::ps2ptr<uint8_t>(layout->quatPtr.addr);  // 400d897c s1
    ::manager::LayoutClass* const parentLayout =
        ::manager::GetLayoutClass(static_cast<uint8_t*>(paramObj));  // 400d8978

    const uint8_t* quatSrc;                                                      // s0
    const uint8_t* matrix;                                                       // a1
    bool toolCoord = (flags < 0);                                                // 400d8984 bltz
    if (!toolCoord && flags > 0 && (flags & ::manager::kMotionOptionNode) != 0)  // 400d898c / 400d899c
        toolCoord = true;
    if (!toolCoord) {
        matrix = ::kernel::ps2mem::ps2ptr<uint8_t>(parentLayout->nodeMatrices4.addr) +
                 (flags << 6);  // 400d8990/a4, 400d89b4
        quatSrc = ::kernel::ps2mem::ps2ptr<uint8_t>(parentLayout->nodeQuats.addr) + (flags << 4);  // 400d89ac, 400d89bc
    } else {
        GetMotionNodeQuaternionPosToolCoord(  // 400d89d4
            nodeQuat, nodePos, static_cast<int>(reinterpret_cast<uintptr_t>(paramObj)), flags, 1);
        quatSrc = reinterpret_cast<const uint8_t*>(nodeQuat);

        // 400d89e8..400d8a5c: the quaternion's rotation matrix into sp+0x30..0x5F, row 3 =
        // (sp+0x80).xyz with w = 1.
        const vec4f vf0 = VF00;
        vec4f vf11 = load(quatSrc);
        vec4f vf12 = {vf0.x + vf0.w, vf0.y + vf0.w, vf0.z + vf0.w, 0.0f};  // vaddbc.xyz.w
        vec4f vf14 = vmove_w(vf0, vmr32(vf0));
        vec4f vf15 = vmove_w(vf0, vmr32(vf0));
        vec4f vf16 = vmove_w(vf0, vmr32(vf0));
        vec4f acc = vopmula(vf11, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11 = {t.x, t.y, t.z, vf11.w};
        }
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = {t.x, t.y, t.z, 0.0f};
        }
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = {t.x, t.y, t.z, 0.0f};
        }
        acc = vopmula(vf11, vf10);
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16 = {t.x, t.y, t.z, vf16.w};
        }
        acc = vopmula(vf13, vf12);
        vec4f vf17;
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17 = {t.x, t.y, t.z, 0.0f};
        }
        acc = vopmula(vf15, vf12);
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15 = {t.x, t.y, t.z, vf15.w};
        }
        {
            vec4f t = vsub(vf12, vf17);
            vf14 = {t.x, t.y, t.z, vf14.w};
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(nodeMatrix, vf14);
        store(&nodeMatrix[4], vf15);
        store(&nodeMatrix[8], vf16);
        store(&nodeMatrix[12], vmove_w(load(nodePos), vf0));
        matrix = reinterpret_cast<const uint8_t*>(nodeMatrix);  // 400d89dc a1 = sp+48
    }

    // 400d8a60..400d8ab4: quatOut = normalize(kf+0x20 * quatSrc); vf12 = kf+0x20 leads the vopmula.
    store(quatOut, quat_mul(load(kf + 0x20), load(quatSrc)));  // 400d8a90
    {
        const vec4f q = load(quatOut);
        store(quatOut, vmulq(q, vrsqrt(VF00.w, dot4(q, q))));  // 400d8aa8..ab4
    }

    // 400d8ab8..400d8adc: posOut = matrix * (kf+0x10).
    {
        const vec4f v = load(nodeLocalPos);
        vec4f acc = vmulabc_x(load(matrix + 0x00), v);
        acc = vmaddabc_y(acc, load(matrix + 0x10), v);
        acc = vmaddabc_z(acc, load(matrix + 0x20), v);
        store(posOut, vmaddbc_w(acc, load(matrix + 0x30), v));
    }
    std::memcpy(layout->scale, nodeScale, 16);  // 400d8ae0/e4
}

inline int32_t GetJudgeVolumeClass(int32_t obj);
inline int32_t GetJudgeVolumeClassObjectGroup(int32_t vol, const uint32_t* packed);
inline int32_t ScriptAnimationObjOfJudgeVolumeObject(int32_t* volumeOut, int32_t obj);
inline void DebugDispVolumeShapeColor(uint8_t* obj, float* colorQuad);

// Exact port of DebugDispVolumeAllColor (RETAIL MANAGER 0x40291528)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289268 -- no GetGlDebugSw gate: every member volume of the group is drawn
// UPGRADED: mods -- DebugDispVolumeAllColor is hookable
inline void DebugDispVolumeAllColor(uint64_t obj, uint64_t groupRef, const float* colorQuad) {
    AOM_MOD_HOOK(DebugDispVolumeAllColor, obj, groupRef, colorQuad);
    alignas(16) uint8_t volume[0x60];
    const int32_t vol = GetJudgeVolumeClass(static_cast<int32_t>(obj));
    const int32_t group =
        GetJudgeVolumeClassObjectGroup(vol, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(groupRef)));
    int32_t member = 0;
    for (int32_t it = ::kernel::isysGroupForFirst(group); it != 0; it = ::kernel::isysGroupForNext(it)) {
        member = it;  // the host walk yields the object the binary loads from the node
        if (ScriptAnimationObjOfJudgeVolumeObject(reinterpret_cast<int32_t*>(volume), member) != 0) {
            DebugDispVolumeShapeColor(volume, const_cast<float*>(colorQuad));
        }
    }
    if (member != 0)
        ::kernel::isysGroupForExit(member);
}

// Exact port of DebugDispVolumeAll (RETAIL MANAGER 0x40291460)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289198 -- no GetGlDebugSw gate; draws in the colour at 0x403289E0
// UPGRADED: mods -- DebugDispVolumeAll is hookable
inline void DebugDispVolumeAll(uint64_t obj, uint64_t groupRef) {
    AOM_MOD_HOOK(DebugDispVolumeAll, obj, groupRef);
    alignas(16) float colour[4];
    std::memcpy(colour, reinterpret_cast<const void*>(&debugVolumeColor()), 16);
    alignas(16) uint8_t volume[0x60];
    const int32_t vol = GetJudgeVolumeClass(static_cast<int32_t>(obj));
    const int32_t group =
        GetJudgeVolumeClassObjectGroup(vol, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(groupRef)));
    int32_t member = 0;
    for (int32_t it = ::kernel::isysGroupForFirst(group); it != 0; it = ::kernel::isysGroupForNext(it)) {
        member = it;
        if (ScriptAnimationObjOfJudgeVolumeObject(reinterpret_cast<int32_t*>(volume), member) != 0) {
            DebugDispVolumeShapeColor(volume, colour);
        }
    }
    if (member != 0)
        ::kernel::isysGroupForExit(member);
}

}  // namespace manager

#include "../geometry/geometry_pointer.h"

#include "../animation/animation.h"
#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
