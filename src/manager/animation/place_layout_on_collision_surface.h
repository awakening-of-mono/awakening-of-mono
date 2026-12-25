#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"

namespace manager {

// Forward declarations (canonical signatures from their home files)
// returns int32_t, NOT uint8_t*.

extern "C" int32_t (*aomcc_clip_ccdRecFn(uint32_t ps2CodeWord))(void*, void*);  // link/bridges/aomcc_dispatch.h

inline int32_t ClipCollisionVariableXZSurface(int32_t outBuf, int32_t startPosPtr, int32_t endPosPtr,
                                              int32_t collParams);  // 0x402A1A68

const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);

void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);

void GetPlaneFittingVector(float* out, const float* a, const float* b);

void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat,
                                    void* vec);

void ForceDeleteLayoutObjChildLink(char* obj);

int32_t ExecEff(uint64_t animeNode, int64_t obj, uint32_t parentObj, uint32_t linkGroup, uint64_t geoPtr);

void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
int32_t DeleteTwoWayLink(int32_t nodeAddr);
int32_t AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);

// Exact port of ForceParentLayoutObj (PREVIEW MANAGER 0x4026F7D0)
// UPGRADED: mods -- ForceParentLayoutObj is hookable
void ForceParentLayoutObj(int32_t obj, void* geoPtr) {
    AOM_MOD_HOOK(ForceParentLayoutObj, obj, geoPtr);
    ::manager::LayoutClass* lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    int32_t s3geo = GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(geoPtr));
    int32_t s4geo = GetGeometryPointerObject(&lc->geometryPointer);
    CopyGeometryPointer(&lc->geometryPointer, reinterpret_cast<::manager::GeometryPointer*>(geoPtr));
    if (lc->hasGeometryPointer == 0) {
        lc->hasGeometryPointer = 1;
    } else {
        if (s4geo == s3geo)
            return;
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc->parentLink)));
    }
    if (s3geo == 0)
        return;
    uint8_t* lc2 =
        reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s3geo))));
    AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc2 + offsetof(::manager::LayoutClass, childLinks))),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc->parentLink)));
}

}  // namespace manager

namespace manager {

// Exact port of placeLayoutOnCollisionSurface (RETAIL MANAGER 0x4028A478)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402821B8 -- character class offsets
// pos/end must be PS2-addressable: they reach ClipCollisionVariableXZSurface as words. `end` is the
// binary's stack argument 288(sp); f12 is placed last on the host.
// UPGRADED: mods -- placeLayoutOnCollisionSurface is hookable
inline int32_t placeLayoutOnCollisionSurface(int32_t workSlot, int32_t effectDef, int32_t collObj, int32_t child,
                                             int32_t owner, int32_t noDirectRay, float* pos, const float* quat,
                                             float* end, float rayLenSq) {
    AOM_MOD_HOOK(placeLayoutOnCollisionSurface, workSlot, effectDef, collObj, child, owner, noDirectRay, pos, quat, end,
                 rayLenSq);
    using namespace vu0;
    static thread_local const std::uintptr_t s_hit = ::kernel::ps2mem::createPartition(0x60, 0x10);
    uint8_t* const hitBuf = reinterpret_cast<uint8_t*>(s_hit);  // sp+16
    alignas(16) float dir[4];                                   // sp+96
    static thread_local const std::uintptr_t s_geo = ::kernel::ps2mem::createPartition(0x40, 0x10);
    float* const geo = reinterpret_cast<float*>(s_geo);  // sp+112

    const int32_t cc = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collObj)))));
    ::manager::CharacterClass* const ccObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(cc));
    if (cc == 0)
        return 0;
    ::manager::LayoutClass* const lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)));  // s2
    float* const latch = &lc->scale[0];                                                   // s4
    bool placed = false;                                                                  // s5
    uint32_t threshBits = 0x38D1B716u;
    float thresh;
    std::memcpy(&thresh, &threshBits, 4);
    if (thresh < rayLenSq) {
        const int32_t params = ccObj->characterTypeGroups + static_cast<int32_t>(ccObj->placeCharacterType) * 4;
        if (ClipCollisionVariableXZSurface(static_cast<int32_t>(s_hit),
                                           static_cast<int32_t>(reinterpret_cast<uintptr_t>(pos)),
                                           static_cast<int32_t>(reinterpret_cast<uintptr_t>(end)), params) != 0) {
            std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr), hitBuf + 0x40, 16);
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(dir, static_cast<int16_t>(0x4000), ::XUnitVector);
            const vec4f vf11 = load(::IdentityQuaternion);
            const vec4f vf12 = load(dir);
            vec4f vf13 = vmul(vf11, vf12);
            vf13.x = vf13.x + vf13.y;
            vf13.x = vf13.x + vf13.z;
            vf13.w = vf13.w - vf13.x;
            const vec4f vf14 = vmulbc_w(vf12, vf11);
            const vec4f vf15 = vmulbc_w(vf11, vf12);
            const vec4f vf16 = vopmsub(vopmula(vf12, vf11), vf11, vf12);
            vf13.x = vf14.x + vf15.x;
            vf13.y = vf14.y + vf15.y;
            vf13.z = vf14.z + vf15.z;
            vf13.x += vf16.x;
            vf13.y += vf16.y;
            vf13.z += vf16.z;
            store(::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr), vf13);
            placed = true;
        } else if (noDirectRay == 0 &&
                   ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(hitBuf), pos, end, params, nullptr, nullptr,
                                               nullptr,
                                               aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                                                   ::kernel::name_registry::fn::manager::isCollisionAttrTypeNot16)),
                                               nullptr) != 0) {
            const float* const plane =
                GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(s_hit));
            const vec4f vf4 = load(quat);  // 0x400d2328..2364: the quat's x axis
            const vec4f vf5 = vmul(vf4, vf4);
            dir[0] = 2.0f * (-vf5.y - vf5.z) + 1.0f;
            dir[1] = 2.0f * (vf4.y * vf4.x - vf4.w * vf4.z);
            dir[2] = 2.0f * (vf4.x * vf4.z + vf4.y * vf4.w);
            dir[3] = 0.0f;
            placed = true;
            GetPlaneFittingVector(dir, plane, dir);
            ::kernel::GetQuaternionByAxisDirZY(
                reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr)), plane, dir);
            GetGeometryPointerPosition(reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr)),
                                       reinterpret_cast<::manager::GeometryPointer*>(hitBuf));
        }
    }
    if (!placed) {
        if (*latch == 1.0f) {
            ForceDeleteLayoutObjChildLink(
                reinterpret_cast<char*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child))));
            *reinterpret_cast<uint32_t*>(latch) = 0;
        }
        return 0;
    }
    {  // 0x400d23a4..2424: *(lc+0x158) = rotation of *(lc+0x13C), row 3 = (*(lc+0x134)).xyz, 1
        float* const m = reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(lc->nodeMatrices2.addr));
        const vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
        vec4f vf11 = load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr));
        vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
        vec4f vf15 = vf14;
        vec4f vf16 = vf14;
        vec4f acc = vopmula(vf11, vf12);
        vf11 = {acc.x, acc.y, acc.z, vf11.w};
        const vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
        const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
        acc = vopmula(vf11, vf10);
        vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
        vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
        acc = vopmula(vf13, vf12);
        vec4f vf17 = vmadd_xyz(acc, vf13, vf12);
        acc = vopmula(vf15, vf12);
        vf15 = {acc.x, acc.y, acc.z, vf15.w};
        vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(m + 0, vf14);
        store(m + 4, vf15);
        store(m + 8, vf16);
        store(m + 12, vmove_w(load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr)), VF00));
    }
    if (*latch == 1.0f)
        return 0;
    SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(geo), child, 0,
                                   const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    ForceParentLayoutObj(child, hitBuf);
    ExecEff(static_cast<uint64_t>(static_cast<uint32_t>(effectDef)), static_cast<int64_t>(child),
            static_cast<uint32_t>(owner), static_cast<uint32_t>(workSlot), static_cast<uint64_t>(s_geo));
    *latch = 1.0f;
    return 0;
}

}  // namespace manager
