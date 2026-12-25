#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstdio>                // std::printf, vsnprintf
#include <cstdarg>               // va_list, va_start, va_end
#include <cmath>                 // std::sqrt (updateVolumeShapePQSGeo normalization)
#include <cstring>               // std::strcmp (DebugIsPlayer)
#include "debug_draw_backend.h"  // debugColor, debugDraw
#include "debug_line_object.h"
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2lowp -- low-RAM shadow (DebugIsPlayer)
#include "../geometry/layout_class_struct.h"
#include "../animation/object_animation_frame_struct.h"

namespace manager {

inline void ExchangeLWVector(float* out, const float* in);

namespace ObjType {
constexpr int16_t PLAYER = 2;  // GAMEUTIL_is_player_obj: type == 2
}

// Exact port of DebugIsPlayer (PREVIEW GAMECORE 0x40106F20)
// UPGRADED: mods -- DebugIsPlayer is hookable
inline int32_t DebugIsPlayer(int32_t obj) {
    AOM_MOD_HOOK(DebugIsPlayer, obj);
    // 40106f28/2c: a0 is forwarded unchanged into the call, so it is this function's argument.
    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    // 40106f34 -> 40106f58: no layout class -> v0 = 0.
    if (layoutClass == 0)
        return 0;
    // 40106f40 (delay slot of the strcmp call): lw a0,304(v0) -- a 4-byte PS2 pointer slot.
    const uint32_t nameAddr = static_cast<uint32_t>(static_cast<const int32_t>(layoutClass->name.addr));
    // 40106f30/38: a1 = 0x4020AC10.
    static const char kPlayerName[] = "\xa5\xd7\xa5\xec\xa5\xa4\xa5\xe4";
    // 40106f3c: strcmp(a0, a1).  A name slot still holding a sub-64KB value (0 included) is a
    // real read of PS2 low RAM on the hardware, not a fault; route it through the zero-filled
    // low-RAM shadow so the comparison still happens.
    const char* moduleName = ::kernel::ps2mem::ps2ptr<const char>(nameAddr);
    return std::strcmp(moduleName, kPlayerName) == 0 ? 1 : 0;
}

// Exact port of updateVolumeShapePQSGeo (PREVIEW MANAGER 0x40285CA8)
// UPGRADED: mods -- updateVolumeShapePQSGeo is hookable
inline void updateVolumeShapePQSGeo(int32_t obj,                             // a0 → s1
                                    int32_t s7Context,                       // a1 → s7
                                    int32_t nodeIdOrFlag,                    // a2 → s5
                                    uint8_t* baseDataPtr,                    // a3 → s0
                                    int32_t param5,                          // t0 (stack arg)
                                    int32_t condFlag,                        // t1 (stack arg)
                                    void (*callbackFnPtr)(int32_t, int32_t)  // t2 (stack arg, function pointer)
) {
    AOM_MOD_HOOK(updateVolumeShapePQSGeo, obj, s7Context, nodeIdOrFlag, baseDataPtr, param5, condFlag, callbackFnPtr);
    // Stack frame 224 bytes; VU0 temporaries and matrix storage.
    alignas(16) float stackQuat[4];   // sp+0
    alignas(16) float stackVec1[4];   // sp+16
    alignas(16) float stackMat[16];   // sp+32 (4x4 matrix, 64 bytes)
    alignas(16) float stackQuat2[4];  // sp+96
    alignas(16) float stackPos[4];    // sp+112

    const uint8_t* constBase = reinterpret_cast<const uint8_t*>(::All1Vector);

    // 0x400D5CF4-D5D08: If s7Context != 0, get layout class and use +0x90 offset.
    if (s7Context != 0) {
        ::manager::LayoutClass* layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s7Context)));
        if (layoutClass != 0) {
            constBase = reinterpret_cast<const uint8_t*>(&layoutClass->scale[0]);
        }
    }

    // 0x400D5D0C-D5D1C: Get layout class from obj → s3.
    ::manager::LayoutClass* const layoutClassObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(layoutClassObj);

    // 0x40285D20 `addiu a2,v0,0` takes the ADDRESS, and its relocation names YUnitVector --
    // the decoded 0x40033060 is the stale form, so the axis is the Y axis, not the Z axis the
    // old address resolves to.
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(stackQuat),
                                                         static_cast<int16_t>(-32768), ::YUnitVector);

    using namespace ::vu0;
    const ::manager::ObjectAnimationFrame* const frame =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(baseDataPtr);
    store(layoutClassObj->parentLocalQuat, quat_mul(load(stackQuat), load(frame->rotate)));  // 0x40285d38..5d68
    store(stackVec1, vmove_xyz(load(frame->translate), vmul(load(frame->translate), load(constBase))));

    ::manager::ExchangeLWVector(&layoutClassObj->parentLocalPos[0], stackVec1);

    float* s4Ptr = reinterpret_cast<float*>(static_cast<uintptr_t>(layoutClassObj->quatPtr.addr));
    float* s1Ptr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(layoutClassObj->posPtr.addr));

    ::manager::LayoutClass* layoutClass2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s7Context)));

    float* s0Mat = stackMat;     // sp+32
    float* s2Quat = stackQuat2;  // sp+96

    // 400d5da0 bltz s5 / 400d5da8 blezl s5 / 400d5db8 bnel (s5 & 0x10000): the table path is taken for
    // s5 == 0 too, and a flagged positive id joins the negative path's call at 400d5de4.  Only that
    // path builds a matrix; the table path branches straight to 0x40285e80.
    if (nodeIdOrFlag < 0 || (nodeIdOrFlag & ::manager::kMotionOptionNode) != 0) {
        ::manager::GetMotionNodeQuaternionPosToolCoord(stackQuat2,    // a0 = sp+96 (out quat)
                                                       stackPos,      // a1 = sp+112 (out pos)
                                                       s7Context,     // a2 = s7Context
                                                       nodeIdOrFlag,  // a3 = nodeIdOrFlag
                                                       1              // t0 = 1 (flags)
        );
        vec4f r0, r1, r2;
        quat_matrix_rows(load(s2Quat), r0, r1, r2);  // 0x40285e08..5e64
        store(s0Mat + 0, r0);
        store(s0Mat + 4, r1);
        store(s0Mat + 8, r2);
        store(s0Mat + 12, vmove_w(load(stackPos), VF00));
    } else {
        uint8_t* table158 = ::kernel::ps2mem::ps2ptr<uint8_t>(  // 400d5dac lw a1,344(a0)
            layoutClass2->nodeMatrices2.addr);
        uint8_t* table154 = ::kernel::ps2mem::ps2ptr<uint8_t>(  // 400d5dc8 lw a0,340(a0)
            layoutClass2->nodeQuats.addr);
        s0Mat = reinterpret_cast<float*>(table158 + (nodeIdOrFlag << 6));
        s2Quat = reinterpret_cast<float*>(table154 + (nodeIdOrFlag << 4));
    }

    store(s4Ptr, quat_mul(load(layoutClassObj->parentLocalQuat),
                          load(s2Quat)));  // 0x40285e80..5eb4
    {
        const vec4f vf14 = load(s4Ptr);
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(s4Ptr, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));  // 0x40285ecc
    }
    {
        const vec4f vf8 = load(stackVec1);
        vec4f acc = vmulabc_x(load(s0Mat + 0), vf8);
        acc = vmaddabc_y(acc, load(s0Mat + 4), vf8);
        acc = vmaddabc_z(acc, load(s0Mat + 8), vf8);
        store(s1Ptr, vmaddbc_w(acc, load(s0Mat + 12), vf8));  // 0x40285ef4..5f04
    }
    {
        const vec4f vf5 = load(frame->scale);
        store(layoutClassObj->scale, vmove_xyz(vf5, vmul(vf5, load(constBase))));
        store(layoutClassObj->scale, vmulbc_xyz_x(load(layoutClassObj->scale),
                                                  qmtc2(0.5f)));  // 0x40285f34
    }

    // 0x400D5F3C `lq v1,48(s6)` with s6 = a3+0x10: baseDataPtr+0x40 (16 bytes) to layoutClass+0x40.
    {
        const uint64_t* src = reinterpret_cast<const uint64_t*>(frame->volumeShape.rootPos);
        uint64_t* dst = reinterpret_cast<uint64_t*>(&layoutClassObj->rootPos[0]);
        dst[0] = src[0];
        dst[1] = src[1];  // lq + sq (16-byte quad copy)
    }

    // 0x400D5F48 `lw v0,64(s6)`: the baseDataPtr+0x50 word to *(layoutClass+0x138)+0, then param5 to +4.
    {
        ::manager::VolumeShapeDamageRef* const layoutPtr = ::kernel::ps2mem::ps2ptr<::manager::VolumeShapeDamageRef>(
            static_cast<std::uint32_t>(layoutClassObj->prevPosPtr.addr));
        layoutPtr->shapeType = frame->volumeShape.shapeType;
        layoutPtr->damageDef = param5;  // t0 saved at sp+128, loaded at 0x400D5F54
    }

    // 0x400D5F5C-D5F78: Conditional indirect call through callbackFnPtr.
    //   If condFlag (t1) == 0 && callbackFnPtr (t2) != 0, call (*callbackFnPtr)(s7Context, layoutClass).
    if (condFlag == 0 && callbackFnPtr != nullptr) {
        callbackFnPtr(s7Context,
                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass)));  // jalr ra,v0 at 0x400D5F74
    }

    // 0x400D5F7C-D5FA4: Epilogue (restore registers, return).
}

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
