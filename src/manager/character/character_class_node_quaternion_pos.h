#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"
#include "../util/srand.h"
#include "character_class_struct.h"

namespace manager {

std::int32_t ClipCollisionDB(std::uint8_t* outResult, const float* pointA, const float* pointB,
                             std::int32_t* surfaceRef);
std::int32_t transformCollisionPoint(float* outPoint, const std::int32_t* entry, const float* refParam,
                                     std::int32_t useCurrent);
std::int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                           ::manager::GeometryPointer* geoPtr);
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
std::int32_t CheckClothChainDetect(float radius, std::int32_t outGeo, std::int32_t clothObj, std::int32_t testPos);
void GetCollisionDBAttribute(std::int32_t* outAttr, const std::int32_t* collResult);
void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
void GetMatrixFromQuatPos(float* outMatrix, const float* quatPos);
inline void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param,
                            std::uint8_t* pos, std::uint8_t* rot);

void GetCharacterClassOptionNodeGeo(float* outQuat, float* outPos, float* outOptional, std::uint8_t* cc,
                                    std::int32_t nodeIdx, std::int32_t flag);

}  // namespace manager

// kernel emitted body (main.obj SECT1B80): KERNEL 0x4000F9D8.
namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* outQuat, short angle, const float* axis);
}  // namespace kernel

namespace manager {

// UNRECOVERABLE: a0/a1 are raw GPR pointers, so their C++ element types are not decidable from
//   the disasm; CHOICE (uint64_t* out, const uint8_t* geo), the spelling most callers used.  geo
//   stays a pointer because callers hand it host-stack geometry-pointer blocks as well as arena cells.
void GetGeometryPointerSurfaceAttribute(std::uint64_t* out, const ::manager::GeometryPointer* geo) {
    const std::uint32_t type = static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::GeometryPointer>(reinterpret_cast<std::uintptr_t>(geo))
            ->state);                                                  // lw v1,48(a1)
    if (type - 2u <= 3u) {                                             // table: cases 2..5
        GetCollisionDBAttribute(reinterpret_cast<std::int32_t*>(out),  // j 0x2a0738
                                reinterpret_cast<const std::int32_t*>(geo));
        return;
    }
    std::memset(out, 0, 16);  // por/sq zero quad
}

void SetGeometryPointerGlobalState(::manager::GeometryPointer* geo, const uint32_t* src1, const uint32_t* src2);

// Exact port of rand (RETAIL MANAGER 0x402F3668)
// UPGRADED: mods -- rand is hookable
unsigned int rand(void) {
    AOM_MOD_HOOK(rand);
    impureRandNext = impureRandNext * 0x5851F42D4C957F2DULL + 1u;
    return static_cast<unsigned int>((impureRandNext >> 32) & 0x7fffffffu);
}

// Exact port of GetCharacterClassNodeQuaternionPos (RETAIL MANAGER 0x40246998)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402424E8 -- character class offsets
// UPGRADED: mods -- GetCharacterClassNodeQuaternionPos is hookable
void GetCharacterClassNodeQuaternionPos(std::int32_t* outQuatPtr, std::int32_t* outPosPtr,
                                        ::manager::CharacterClass* cc, std::int32_t nodeIdx, std::int32_t useCached) {
    AOM_MOD_HOOK(GetCharacterClassNodeQuaternionPos, outQuatPtr, outPosPtr, cc, nodeIdx, useCached);
    const std::int32_t q16 = nodeIdx << 4;                                                   // sll v1,s1,4
    const std::int32_t q64 = nodeIdx << 6;                                                   // sll a2,s1,6
    if (useCached != 0) {                                                                    // bne t0,zero path
        *outQuatPtr = static_cast<std::int32_t>(cc->layout.nodeQuats.addr) + q16;            // *(cc+0x154)+idx*16
        *outPosPtr = static_cast<std::int32_t>(cc->layout.nodeMatrices2.addr) + q64 + 0x30;  // *(cc+0x158)+idx*64+48
        return;
    }
    if (cc->motionMatrixValid == 0) {
        GetMotionMatrix(cc->motionNodeMatrices, cc->motionNodeQuaternions, cc->skeleton, cc->curNodeQuaternions,
                        reinterpret_cast<std::uint8_t*>(&cc->layout.rootPos[0]),
                        reinterpret_cast<std::uint8_t*>(&cc->layout.scale[0]));  // jal 0x2333e8
        cc->motionMatrixValid = 1;
    }
    *outQuatPtr = cc->motionNodeQuaternions + q16;
    *outPosPtr = cc->motionNodeMatrices + q64 + 0x30;
}

}  // namespace manager
