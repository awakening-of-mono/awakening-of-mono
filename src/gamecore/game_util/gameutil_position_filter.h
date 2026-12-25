#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/math/ios_math_constants.h"  // ZeroPoint (0,0,0,1) — reloc-named KERNEL const
#include "../boss/boss_status_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../camera/camera_slope_cntrl_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "position_filter_struct.h"

inline void GAMEUTIL_reset_position_filter(uint8_t* dst, const uint8_t* src);
// Exact port of GAMEUTIL_set_parameter_position_filter (PREVIEW GAMECORE 0x401098B8):
// `swc1` from the FP pool and a0 from the GPR pool.  UNRECOVERABLE: the two pools are
// independent on PS2, so (float, char*) and (char*, float) compile to identical code here.
// UPGRADED: mods -- GAMEUTIL_set_parameter_position_filter is hookable
// CHOICE: float first, as written.  Tie-breaker: every declaration and call site in the tree
// already spells it that way -- the call below -- and this file's own comment reads the tail call
// at 0x4010988C as `(a0 = work, f12 = 0.0f)`, i.e. the same assignment.
inline void GAMEUTIL_set_parameter_position_filter(float coeff, char* work) {
    AOM_MOD_HOOK(GAMEUTIL_set_parameter_position_filter, coeff, work);
    reinterpret_cast<::gamecore::PositionFilter*>(work)->threshold = coeff;
}

// Exact port of GAMEUTIL_constructor_position_filter (PREVIEW GAMECORE 0x40109860)
// UPGRADED: mods -- GAMEUTIL_constructor_position_filter is hookable
// UNRECOVERABLE: the argument ORDER of GAMEUTIL_set_parameter_position_filter is not decided by
// the binary -- `work` arrives in a0 and the 0.0f in f12, and PS2 EABI draws those from
// INDEPENDENT pools, so (float, char*) and (char*, float) compile to identical PS2 code.  The
// choice is (float coeff, char* work), spelled that way in the DEFINITION above at :230;
// tie-breaker is that it is what that definition and this call site already agree on.
// extern "C" so the single caller (CAM_constructor_target_visibility, which lives inside
// `namespace gamecore` in ../camera/camera.h) binds to this definition by C linkage rather than
// to a namespace-mangled phantom.
extern "C" inline void GAMEUTIL_constructor_position_filter(uint8_t* work) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_position_filter, work);
    GAMEUTIL_reset_position_filter(work, reinterpret_cast<const uint8_t*>(ZeroPoint));

    GAMEUTIL_set_parameter_position_filter(0.0f, reinterpret_cast<char*>(work));
}

// Exact port of GAMEUTIL_reset_position_filter (PREVIEW GAMECORE 0x40109898):
// UPGRADED: mods -- GAMEUTIL_reset_position_filter is hookable
inline void GAMEUTIL_reset_position_filter(uint8_t* dst, const uint8_t* src) {
    AOM_MOD_HOOK(GAMEUTIL_reset_position_filter, dst, src);
    ::gamecore::PositionFilter* const f = reinterpret_cast<::gamecore::PositionFilter*>(dst);
    memcpy(f->current, src, 16);
    memcpy(f->previous, src, 16);
    f->moved = 1;
}

float GAMEUTIL_doit_look_at_vs_offset_vec(float unusedF12, float threshold, uint8_t* obj, uint8_t* unusedA1,
                                          uint8_t* vecSrcA, uint8_t* dataPtr, uint8_t* vecSrcB, uint8_t* axisVec);

// Exact port of GAMEUTIL_doit_look_at_vs_offset (PREVIEW GAMECORE 0x40109640)
// UPGRADED: mods -- GAMEUTIL_doit_look_at_vs_offset is hookable
// UNRECOVERABLE: the ORDER of the 2 FP arguments relative to the 7 GPR arguments. PS2 EABI
// draws GPR and FP argument registers from INDEPENDENT pools, so every interleaving compiles
// to byte-identical MIPS. CHOICE: both floats first, then a0..t2 in register order. This is a
// CHOICE, not a derivation; the tie-breaker is that the tree's only call site
// (camera/camera_angles_from_offset.h) already spells it that way, and the callee
// GAMEUTIL_doit_look_at_vs_offset_vec is spelled the same way for the same reason.
inline float GAMEUTIL_doit_look_at_vs_offset(float unusedF12, float threshold,  // pass straight through to the callee
                                             uint8_t* obj,  // a0 -- never written, forwarded as the callee's a0
                                             const uint8_t* origin,  // a1 -- the subtrahend of BOTH vsub.xyz
                                             uint8_t* a2Fwd,         // a2 -- becomes the callee's a1
                                             const uint8_t* pointA,  // a3 -- lqc2 vf5,0(a3)
                                             uint8_t* t0Fwd,         // t0 -- saved in v0, becomes the callee's a3
                                             const uint8_t* pointB,  // t1 -- lqc2 vf5,0(t1)
                                             uint8_t* t2Fwd)         // t2 -- becomes the callee's t1
{
    AOM_MOD_HOOK(GAMEUTIL_doit_look_at_vs_offset, unusedF12, threshold, obj, origin, a2Fwd, pointA, t0Fwd, pointB,
                 t2Fwd);
    alignas(16) float diffA[4];  // sp+0x00
    alignas(16) float diffB[4];  // sp+0x10

    const float* const o = reinterpret_cast<const float*>(origin);
    const float* const pA = reinterpret_cast<const float*>(pointA);
    const float* const pB = reinterpret_cast<const float*>(pointB);

    diffA[0] = pA[0] - o[0];  // 4010964c/50/54 vsub.xyz
    diffA[1] = pA[1] - o[1];
    diffA[2] = pA[2] - o[2];
    diffA[3] = pA[3];  // xyz mask: w survives from the vf5 load, i.e. a3's w

    diffB[0] = pB[0] - o[0];  // 40109660/64/68
    diffB[1] = pB[1] - o[1];
    diffB[2] = pB[2] - o[2];
    diffB[3] = pB[3];  // w survives from t1's quad

    return GAMEUTIL_doit_look_at_vs_offset_vec(  // 4010967c jal
        unusedF12, threshold,
        obj,                                // a0
        a2Fwd,                              // a1  40109670
        reinterpret_cast<uint8_t*>(diffA),  // a2  40109674
        t0Fwd,                              // a3  40109678
        reinterpret_cast<uint8_t*>(diffB),  // t0  4010965c
        t2Fwd);                             // t1  40109680
}

// Exact port of GAMEUTIL_constructor_col_plane_info (PREVIEW GAMECORE 0x40109690).
// UPGRADED: mods -- GAMEUTIL_constructor_col_plane_info is hookable
inline void GAMEUTIL_constructor_col_plane_info(void* self) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_col_plane_info, self);
    ::gamecore::ColPlaneInfoFilter* const info = static_cast<::gamecore::ColPlaneInfoFilter*>(self);
    info->unused_00 = 0;
    info->unused_04 = 0;
    info->exist = 0;
    info->colAttr = 0;  // sd zero,16(a0)

    // 401096b0/b4: lq YUnitVector {0,1,0,0} -> sq 32(a0)   (offsets 32-47)
    memcpy(info->plane, YUnitVector, 16);

    // 401096b8/bc: lq ZeroPoint   {0,0,0,1} -> sq 48(a0)   (offsets 48-63)
    memcpy(info->position, ZeroPoint, 16);

    info->geometryP = 0;

    // 401096c0/cc: lq ZeroPoint {0,0,0,1} -> sq 64(a0) (offsets 64-79), in the jr ra delay slot
    memcpy(info->objPos, ZeroPoint, 16);
}

// Exact port of GAMEUTIL_set_col_plane_info (RETAIL GAMECORE 0x40108668)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107D70 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_set_col_plane_info is hookable
// UNRECOVERABLE: nothing here -- every argument is a GPR, no FP register is touched anywhere in the
// frame, so the EABI argument-pool ambiguity does not arise.
inline void GAMEUTIL_set_col_plane_info(void* info, int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_set_col_plane_info, info, obj);
    ::gamecore::ColPlaneInfoFilter* const self = static_cast<::gamecore::ColPlaneInfoFilter*>(info);

    // 40107d94: `sw s3,0(s0)` is the beq's delay slot, so it ALWAYS executes -- info+0x00 takes
    // `obj` even on the obj == 0 path (where it is simply 0, which the clear below re-writes).
    self->unused_00 = obj;

    if (obj == 0) {                                  // 40107d90 beq s3,zero -> 0x40107e78
        self->unused_00 = 0;                         // 40107e78
        self->unused_04 = 0;                         // 40107e80
        self->exist = 0;                             // 40107e88
        self->colAttr = 0;                           // 40107e90 sd zero,16(s0)
        std::memcpy(self->plane, YUnitVector, 16);   // 40107e98/9c
        std::memcpy(self->position, ZeroPoint, 16);  // 40107ea0/a4
        self->geometryP = 0;                         // 40107eac
        std::memcpy(self->objPos, ZeroPoint, 16);    // 40107ea8/b0
        return;
    }

    int32_t parent = ::manager::GAMEUTIL_get_parent_object(obj);  // 40107d9c
    int32_t target = obj;                                         // 40107da0 s2 = s3

    if (parent != 0) {  // 40107da8 BEQL, delay slot nullified here
        ::manager::CharacterClass* charClass = ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));  // 40107db0, a0 = parent
        int32_t type = -1000000;                                                // 40107dbc/c4 lui 0xfff0 / ori 0xbdc0
        if (charClass != 0) {                                                   // 40107dc0
            type = charClass->characterType;
        }
        target = (type == 3) ? parent : obj;
    }

    uint64_t* attrOut = &self->colAttr;  // 40107dd8 / 40107dac
    int32_t attr = static_cast<int32_t>(::manager::GAMEUTIL_get_parent_collision_attribute(
        attrOut, static_cast<uint64_t>(static_cast<uint32_t>(target))));  // 40107de0
    self->exist = attr;                                                   // 40107df0 (bne delay slot, ALWAYS)

    if (attr == 1) {  // 40107dec bne v0,1
        uint8_t* lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target))));         // 40107df4, a0 = s2
        uint8_t* planeArg = lc + 0xC0;                                                  // 40107dfc addiu v0,v0,192
        self->geometryP = static_cast<int32_t>(reinterpret_cast<uintptr_t>(planeArg));  // 40107e00
        const float* plane = ::manager::GetGeometryPointerSurfacePlane(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(reinterpret_cast<uintptr_t>(planeArg)));  // 40107e04
        std::memcpy(self->plane, plane, 16);
        ::manager::GetGeometryPointerPosition(  // 40107e18
            self->position,
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(self->geometryP)));
        ::manager::LayoutClass* lc2 = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40107e20, a0 = s3 (obj, NOT target)
        int32_t src = static_cast<int32_t>(lc2->posPtr.addr);
        std::memcpy(self->objPos,  // 40107e2c/34 lq v0,0(v1) ; sq v0,64(s0)
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(src)), 16);
    } else {                                         // 0x40107e38
        self->exist = 0;                             // 40107e38
        self->colAttr = 0;                           // 40107e40 sd zero,0(s1), s1 = self+0x10
        std::memcpy(self->plane, YUnitVector, 16);   // 40107e4c/54
        std::memcpy(self->position, ZeroPoint, 16);  // 40107e58/5c
        self->geometryP = 0;                         // 40107e64
        std::memcpy(self->objPos, ZeroPoint, 16);    // 40107e60/68
    }

    self->unused_04 = 1;  // 40107e74 (b delay slot, ALWAYS)
}
// =====================================================================================

// Exact port of GAMEUTIL_is_parent_collision_attribute_boss (PREVIEW GAMECORE 0x40109210), NEW.
// UPGRADED: mods -- GAMEUTIL_is_parent_collision_attribute_boss is hookable
inline int32_t GAMEUTIL_is_parent_collision_attribute_boss(int32_t collisionObj) {
    AOM_MOD_HOOK(GAMEUTIL_is_parent_collision_attribute_boss, collisionObj);
    uint64_t attr;                                                     // the sp+0 slot; a0 at 40109220
    uint32_t ok = ::manager::GAMEUTIL_get_parent_collision_attribute(  // 4010921c
        &attr, static_cast<uint64_t>(static_cast<uint32_t>(collisionObj)));
    if (ok != 1) {
        return 0;  // 40109228 BNEL / 4010922c
    }
    if ((attr & ::manager::kCollisionAttrBoss) == 0) {  // 40109230/34/38
        return 0;                                       // 40109240
    }
    return 1;  // v0 still holds the callee's 1
}
// =====================================================================================

// Exact port of GAMEUTIL_is_boss_battle_area (RETAIL GAMECORE 0x40109C90)
// UPGRADED: mods -- GAMEUTIL_is_boss_battle_area is hookable
inline int32_t GAMEUTIL_is_boss_battle_area(const float* position) {
    AOM_MOD_HOOK(GAMEUTIL_is_boss_battle_area, position);
    int32_t judgeResult[24];  // 40109c90 frame, sp+0..sp+95

    // 40109ca0 (delay slot) `daddu s0,a0,zero` saves THIS function's a0 into a callee-saved
    // register before the call clobbers a0 -- the tell that a0 is our own argument.
    const int32_t bossStatus = ::gamecore::bossStatGetActiveBoss();  // 40109c9c/ca4
    ::gamecore::BossStatus* const bossStatusObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(static_cast<std::uint32_t>(bossStatus));
    if (bossStatus == 0) {  // 40109ca8
        return 0;           // 40109d80
    }

    // ---- packed resource handle #1, at bossStatus + 0xE0 ----------------------------------
    const uintptr_t handle1Addr =  // 40109cac
        reinterpret_cast<uintptr_t>(&bossStatusObj->battleAreas[0]);
    const uint32_t handle1 = *reinterpret_cast<const uint32_t*>(handle1Addr);    // 40109cb4
    const uint32_t backRef1 = handle1 & ::kernel::ps2mem::kBackRefOffsetMask;    // 40109cb0/b8/bc
    int32_t container1 = 0;                                                      // 40109cd0
    if (backRef1 != 0) {                                                         // 40109cc0
        container1 = *reinterpret_cast<const int32_t*>(handle1Addr - backRef1);  // 40109cc4/cc
    }
    int32_t table = 0;                                                                // 40109cf0
    if (container1 != 0 &&                                                            // 40109cd4
        container1 != ::manager::DldSysUndefSymbol) {                                 // 40109cdc/ce0 beql
        table = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // 40109cec lw v0,16(a0)
            static_cast<uintptr_t>(static_cast<uint32_t>(container1)) + 0x10u));
    }
    if (table == 0) {  // 40109cf4 beql
        return 0;      // 40109d84
    }
    const int32_t judgeObj =
        *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // 40109cfc lw t0,8(v0)
            static_cast<uintptr_t>(static_cast<uint32_t>(table)) + 8u));
    if (judgeObj == 0) {  // 40109d00
        return 0;         // 40109d80
    }

    // ---- packed resource handle #2, at bossStatus + 0xE4 ----------------------------------
    const uintptr_t handle2Addr =  // 40109d04
        reinterpret_cast<uintptr_t>(&bossStatusObj->battleAreas[1]);
    const uint32_t handle2 = *reinterpret_cast<const uint32_t*>(handle2Addr);    // 40109d0c
    const uint32_t backRef2 = handle2 & ::kernel::ps2mem::kBackRefOffsetMask;    // 40109d08/10/14
    int32_t container2 = 0;                                                      // 40109d28
    if (backRef2 != 0) {                                                         // 40109d18
        container2 = *reinterpret_cast<const int32_t*>(handle2Addr - backRef2);  // 40109d1c/24
    }
    int32_t element = 0;                               // 40109d60
    if (container2 != 0 &&                             // 40109d2c
        container2 != ::manager::DldSysUndefSymbol) {  // 40109d34/38 beq
        const uintptr_t c2 = static_cast<uintptr_t>(static_cast<uint32_t>(container2));
        const int32_t desc = static_cast<int32_t>(
            reinterpret_cast<const ::kernel::SheetHeader*>(c2)->type.addr);  // 40109d40 lw a1,8(a0)
        const int32_t base = static_cast<int32_t>(
            reinterpret_cast<const ::kernel::SheetHeader*>(c2)->dataAdrs);  // 40109d48 lw a0,16(a0)
        const int32_t stride = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(
                                                        static_cast<std::uint32_t>(  // 40109d4c lw v1,12(a1)
                                                            static_cast<uintptr_t>(static_cast<uint32_t>(desc))))
                                                        ->recordSize);
        const uint32_t index =
            (handle2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 40109d3c/44
        element = base + static_cast<int32_t>(index) * stride;                                        // 40109d50/58
    }
    if (element == 0) {  // 40109d64
        return 0;        // 40109d80
    }

    // 40109d68 a1 = t0 ; 40109d6c a3 = s0 ; 40109d74 (delay) a0 = sp ; a2 untouched since
    // 40109d04, i.e. still bossStatus + 0xE4.
    return ::manager::CheckPositionInsideOfJudgeVolumeObject(  // 40109d70
        judgeResult, judgeObj, reinterpret_cast<const uint32_t*>(handle2Addr), position);
}
// =====================================================================================

#include "../boss/boss_common.h"
// === end transitional wrapper ===
