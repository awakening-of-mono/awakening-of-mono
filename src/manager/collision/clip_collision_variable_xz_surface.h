#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"

// The collision-DB list iterators live in the GLOBAL ::kernel namespace and are
// fully ported in src/kernel/. Forward-declare them at global scope by
// their EXACT in-TU signatures (int32_t arena handles, trailing int flags).
namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);    // 0x40019690 KERNEL
int32_t isysGroupForNext(int32_t prevObjPtr);  // 0x40019C50 KERNEL
void isysGroupForExit(int32_t objPtr);         // 0x40019D38 KERNEL
}  // namespace kernel

namespace manager {

int32_t testTriangleCollisionWithBottom(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);  // 0x40292DC0

// Exact port of ClipCollisionVariableXZSurface (RETAIL MANAGER 0x402AE220)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1A68 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- ClipCollisionVariableXZSurface is hookable
inline int32_t ClipCollisionVariableXZSurface(int32_t outBuf, int32_t startPosPtr, int32_t endPosPtr,
                                              int32_t collParams) {
    AOM_MOD_HOOK(ClipCollisionVariableXZSurface, outBuf, startPosPtr, endPosPtr, collParams);
    using namespace vu0;

    // 160-byte frame in the low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 160, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    std::memset(stack, 0, 160);

    uint8_t* sp = stack;
    uint8_t* out = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(outBuf));

    int32_t foundCollHandle = 0;  // s8

    int32_t s0_iter;
    uint8_t* s3_matBase;
    uint8_t* s7_vecBase;
    uint8_t* s5_outPos;
    int32_t s1_collObj = 0;

    s0_iter = ::kernel::isysGroupForFirst(collParams);
    if (s0_iter != 0) {
        s3_matBase = sp + 16;
        s7_vecBase = sp;
        s5_outPos =
            reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::CollisionPoint*>(out)->geometryPointer00.position);

        for (; s0_iter != 0; s0_iter = ::kernel::isysGroupForNext(s0_iter)) {
            int32_t v1_struct, v1_sub, v0_val, v0_field38, collResult;
            bool v1_hitFlag;
            const ::kernel::Mat4* v1_matPtr;
            vec4f row0_orig, row1_orig, row2_orig, row3_translation, vf28_neg_trans;
            vec4f vf24_col0, vf25_col1, vf26_col2;

            s1_collObj = s0_iter;

            ::manager::LayoutClass* v0_layoutClass =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_collObj)));
            int8_t v1_flag = v0_layoutClass->collisionEnable;
            if (v1_flag == 0) {
                continue;
            }

            v0_layoutClass =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_collObj)));
            v1_struct = static_cast<int32_t>(v0_layoutClass->collisionData.addr);
            v1_sub = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(v1_struct))
                    ->header20.addr);
            v0_val = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<uint32_t>(v1_sub))->version;
            if (v0_val < 2) {
                continue;
            }

            v0_field38 = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<uint32_t>(v1_sub))->polygonCount);
            if (v0_field38 != 0) {
                // 0x400F1B18: a0..a3 only (sp, start, end, obj); the callee's last two slots are unused.
                collResult = testTriangleCollisionWithBottom(static_cast<int32_t>(reinterpret_cast<uintptr_t>(sp)),
                                                             startPosPtr, endPosPtr, s1_collObj, 0, 0);
                v1_hitFlag = collResult != 0;
            } else {
                v1_hitFlag = false;
            }
            if (!v1_hitFlag) {
                continue;
            }

            if (outBuf == 0) {
                foundCollHandle = s1_collObj;
                break;
            }

            {
                vec4f v0_collPos = load(sp);
                store(reinterpret_cast<::manager::CollisionPoint*>(out)->hitPoint, v0_collPos);
            }
            reinterpret_cast<::manager::CollisionPoint*>(out)->geometryPointer00.object = s1_collObj;

            v0_layoutClass =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s1_collObj)));
            v1_matPtr = v0_layoutClass->nodeMatrices2.get();

            // Inverse of the rigid transform at *(lc+0x158): the 3x3 transposed by
            // pextlw/pextuw/pcpyld/pcpyud against vf0, translation -R^T * t.
            row0_orig = load(v1_matPtr->m[0]);
            row1_orig = load(v1_matPtr->m[1]);
            row2_orig = load(v1_matPtr->m[2]);
            row3_translation = load(v1_matPtr->m[3]);

            // vsubbc.x.w vf25,vf0,vf0 (x = -1); vmulbc.xyz.x vf28,vf24,vf25; vsub.w vf28.
            vf28_neg_trans = {-row3_translation.x, -row3_translation.y, -row3_translation.z, 0.0f};

            vf24_col0 = {row0_orig.x, row1_orig.x, row2_orig.x, 0.0f};
            vf25_col1 = {row0_orig.y, row1_orig.y, row2_orig.y, 0.0f};
            vf26_col2 = {row0_orig.z, row1_orig.z, row2_orig.z, 0.0f};

            vec4f vf29;
            vf29.x = vf24_col0.x * vf28_neg_trans.x + vf25_col1.x * vf28_neg_trans.y + vf26_col2.x * vf28_neg_trans.z +
                     VF00.x * vf28_neg_trans.w;
            vf29.y = vf24_col0.y * vf28_neg_trans.x + vf25_col1.y * vf28_neg_trans.y + vf26_col2.y * vf28_neg_trans.z +
                     VF00.y * vf28_neg_trans.w;
            vf29.z = vf24_col0.z * vf28_neg_trans.x + vf25_col1.z * vf28_neg_trans.y + vf26_col2.z * vf28_neg_trans.z +
                     VF00.z * vf28_neg_trans.w;
            vf29.w = 1.0f;

            store(s3_matBase + 0, vf24_col0);
            store(s3_matBase + 16, vf25_col1);
            store(s3_matBase + 32, vf26_col2);
            store(s3_matBase + 48, vf29);

            {
                vec4f vf8_collPos = load(s7_vecBase);
                vec4f vf14 = vf24_col0;
                vec4f vf15 = vf25_col1;
                vec4f vf16 = vf26_col2;
                vec4f vf17 = vf29;

                vec4f vf10;
                vf10.x =
                    vf14.x * vf8_collPos.x + vf15.x * vf8_collPos.y + vf16.x * vf8_collPos.z + vf17.x * vf8_collPos.w;
                vf10.y =
                    vf14.y * vf8_collPos.x + vf15.y * vf8_collPos.y + vf16.y * vf8_collPos.z + vf17.y * vf8_collPos.w;
                vf10.z =
                    vf14.z * vf8_collPos.x + vf15.z * vf8_collPos.y + vf16.z * vf8_collPos.z + vf17.z * vf8_collPos.w;
                vf10.w =
                    vf14.w * vf8_collPos.x + vf15.w * vf8_collPos.y + vf16.w * vf8_collPos.z + vf17.w * vf8_collPos.w;
                store(s5_outPos, vf10);
            }

            reinterpret_cast<::manager::CollisionPoint*>(out)->geometryPointer00.state =
                ::manager::kGeoPtrVariableXzSurf;

            foundCollHandle = s1_collObj;
            break;
        }
    }
    if (s1_collObj != 0) {
        ::kernel::isysGroupForExit(s1_collObj);
    }
    return foundCollHandle;
}

}  // namespace manager
