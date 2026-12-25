#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"

namespace manager {

// Forward declarations of callees
uint32_t charrootdyn_edgepointstab(uint8_t* out, uint8_t* plane, uint8_t* hitRecords, uint8_t* hitResults,
                                   uint8_t* charClass, int32_t noUpFlip, int32_t otherSide, int32_t useEdgeDir,
                                   int32_t halfTurn, int32_t rawEdgeQuat, float radiusX, float radiusY, float radiusZ);
void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass,
                                ::manager::GeometryPointer* planeOut);  // 0x4025c150
int32_t charrootdyn_detectCharClimbableWall(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint8_t* p5,
                                            const void* p6, int p7, const void* p8, const void* p9,
                                            int32_t* p10);  // 0x4025c218
uint8_t* GetCollisionDBPlane(uint8_t* collResult);          // 0x402a04d0
void GetPlaneTopDir(float* outVec, const float* inputVec);  // 0x402ae440
int32_t charrootdyn_detectCharClimbableWallContinue(int32_t wallWork, int32_t edgeRecord, int32_t a2, int32_t posStart,
                                                    int32_t posEnd, int32_t collFinder, float f12,
                                                    float f13);                       // 0x4025c300
int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);  // 0x4026f5f0
void charrootdyn_getUpperEdgeEffectiveHeight(uint8_t* edgeResult);                    // 0x4025c210
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);           // 0x4026f968
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);         // 0x402abc88 (geometry_pointer.h)

inline void charrootdyn_updateParentPointGPInfo(::manager::CharacterClass* charClass);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);

// Exact port of edgexz_inner_handler (RETAIL MANAGER 0x40268A98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40263380 -- a2 is the caller's interpolated local offset, copied to
// +0x6D0 before the final placement; a failed wall pair retries against the parent geometry
// UPGRADED: mods -- edgexz_inner_handler is hookable
inline int32_t edgexz_inner_handler(int32_t obj, const uint8_t* localOffset) {
    AOM_MOD_HOOK(edgexz_inner_handler, obj, localOffset);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;

    // The frame lives in the low-4GB arena: detectCharClimbableWallContinue takes its addresses as 4-byte words.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(592, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_stack);
    std::memset(sp, 0, 480);
    std::uint8_t* const basePos = sp + 0x10;
    std::uint8_t* const edgeQuat = sp + 0x20;
    std::uint8_t* const edgeRecA = sp + 0x30;
    std::uint8_t* const edgeRecB = sp + 0x80;
    std::uint8_t* const edgeFlags = sp + 0xd0;
    std::uint8_t* const plane = sp + 0xe0;
    float* const rotatedOfs = reinterpret_cast<float*>(sp + 0xf0);
    std::uint8_t* const wallWork = sp + 0x100;
    float* const topDir = reinterpret_cast<float*>(sp + 0x1a0);
    float* const downAxis = reinterpret_cast<float*>(sp + 0x1b0);
    std::uint8_t* const sp1C0 = sp + 0x1c0;
    float* const geometryPointerPos = reinterpret_cast<float*>(sp + 0x1d0);

    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    ::manager::GeometryPointer* const geo = &ccObj->layout.geometryPointer;
    uint8_t* const rootOfs = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    uint8_t* const collFinder = ccObj->collisionFinder;
    uint8_t* const quat = ps2ptr<uint8_t>(ccObj->layout.quatPtr.addr);
    const int32_t posAddr = static_cast<const int32_t>(ccObj->layout.posPtr.addr);
    uint8_t* const pos = ps2ptr<uint8_t>(static_cast<uint32_t>(posAddr));

    uint32_t rec = 0;
    {
        const uint32_t animRef = ccObj->animation.curAnimation.addr + 12;
        const uint32_t flags = *ps2ptr<uint32_t>(animRef);
        const uint32_t mask = flags & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t res = mask ? *ps2ptr<uint32_t>(animRef - mask) : 0;
        if (res != 0 && res != static_cast<uint32_t>(DldSysUndefSymbol))
            rec = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->dataAdrs +
                  ((flags >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(res)->type->recordSize;
    }

    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(rotatedOfs, mat4_mul_vec4(r0, r1, r2, VF00, load(rootOfs)));
    }
    store(basePos, vmove_xyz(load(pos), vsub(load(pos), load(rotatedOfs))));

    const uint32_t limitCfg = ccObj->classDef;
    const float stabDist = ps2ptr<::manager::CharacterClassDef>(limitCfg)->edgeStabDistance;
    const int32_t noUpFlip = (rec != 0) ? static_cast<int32_t>((*ps2ptr<uint32_t>(rec) >> 1) & 1) : 1;
    const uint32_t f14Bits = 0xBE999999u;
    float f14;
    std::memcpy(&f14, &f14Bits, 4);
    if (charrootdyn_edgepointstab(edgeQuat, plane, edgeRecA, edgeFlags, cc, noUpFlip, 0, 0, 0, 0, stabDist, stabDist,
                                  f14) == 0)
        return 0;

    const float searchDist = ccObj->climbWallSearchDistance;
    {
        // The edge quaternion's Y axis, negated.
        const vec4f q = load(edgeQuat);
        const vec4f sq = vmul(q, q);
        const vec4f p = {q.y * q.x, q.z * q.y, q.w * q.z, q.x * q.w};
        vec4f y;
        y.z = (0.0f + p.y) - p.w;
        y.y = (0.0f - sq.x) - sq.z;
        y.x = p.x + p.z;
        y = {y.x * 2.0f, y.y * 2.0f + 1.0f, y.z * 2.0f, 0.0f};
        store(downAxis, vmulbc_xyz_x(y, qmtc2(-1.0f)));
    }

    const uint32_t scaleBits = 0x3E999999u;
    float scale;
    std::memcpy(&scale, &scaleBits, 4);
    const uint32_t halfBits = 0x3F000000u;
    const uint32_t searchDistBits = __builtin_bit_cast(uint32_t, searchDist);
    uint8_t* const wall = reinterpret_cast<uint8_t*>(&ccObj->parentEdgeSearch);
    const void* const posArg = pos;
    int32_t* const finder = reinterpret_cast<int32_t*>(collFinder);
    int32_t found = 0;

    if (*reinterpret_cast<const uint32_t*>(edgeFlags) != 0) {
        GetPlaneTopDir(topDir, reinterpret_cast<const float*>(GetCollisionDBPlane(edgeRecA)));
        store(topDir, vmulbc_xyz_x(load(topDir), qmtc2(scale)));
        store(sp1C0, vadd_xyz(load(edgeRecA + 0x40), load(topDir)));
        const float negHalfStab =
            ::vu0::ps2_fmul(-ps2ptr<::manager::CharacterClassDef>(limitCfg)->edgeStabDistance, 0.5f);
        ccClass->climbableWallA = static_cast<uint8_t>(charrootdyn_detectCharClimbableWall(
            searchDistBits, searchDistBits, halfBits, __builtin_bit_cast(uint32_t, negHalfStab), wallWork, edgeRecA, 1,
            sp1C0, posArg, finder));
        found = (charrootdyn_detectCharClimbableWall(searchDistBits, searchDistBits, halfBits, 0u, wall, edgeRecA, 1,
                                                     basePos, posArg, finder) != 0)
                    ? 1
                    : 0;
    }
    if (*reinterpret_cast<const uint32_t*>(edgeFlags + 0x4) != 0) {
        GetPlaneTopDir(topDir, reinterpret_cast<const float*>(GetCollisionDBPlane(edgeRecB)));
        store(topDir, vmulbc_xyz_x(load(topDir), qmtc2(scale)));
        store(sp1C0, vadd_xyz(load(edgeRecB + 0x40), load(topDir)));
        const float negHalfStab =
            ::vu0::ps2_fmul(-ps2ptr<::manager::CharacterClassDef>(limitCfg)->edgeStabDistance, 0.5f);
        ccClass->climbableWallB = static_cast<uint8_t>(charrootdyn_detectCharClimbableWall(
            searchDistBits, searchDistBits, halfBits, __builtin_bit_cast(uint32_t, negHalfStab), wallWork, edgeRecB, 1,
            sp1C0, posArg, finder));
        if (found != 0) {
            charrootdyn_detectCharClimbableWallContinue(
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(wall)),
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(edgeRecB)), 1,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(basePos)), posAddr,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(collFinder)), 0.5f, 0.0f);
        } else {
            found = (charrootdyn_detectCharClimbableWall(searchDistBits, searchDistBits, halfBits, 0u, wall, edgeRecB,
                                                         1, basePos, posArg, finder) != 0)
                        ? 1
                        : 0;
        }
    }
    if (found == 0)
        found = charrootdyn_detectCharClimbableWall(searchDistBits, searchDistBits, halfBits, 0u, wall,
                                                    GetGeometryPointerCollisionDB(geo), 1, basePos, posArg, finder);
    if (found != 0) {
        ParentLayoutObj(obj, &ccObj->parentEdgeSearch.geometryPointer);
        charrootdyn_updateParentPointGPInfo(ccObj);
        charrootdyn_getUpperEdgeEffectiveHeight(wall);
    }

    SetLayoutClassRootQuaternion(cc, reinterpret_cast<const float*>(edgeQuat));
    std::memcpy(rootOfs, localOffset, 16);
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        store(sp1C0, mat4_mul_vec4(r0, r1, r2, VF00, load(rootOfs)));
    }
    GetGeometryPointerPosition(geometryPointerPos, geo);
    store(pos, vadd_xyz(load(geometryPointerPos), load(sp1C0)));
    return 1;
}

}  // namespace manager
