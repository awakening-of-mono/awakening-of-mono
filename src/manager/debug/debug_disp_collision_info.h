#pragma once

#include "../geometry/geometry_pointer_struct.h"

struct KPrintfContext;
inline void iosSetKPrintfLocateContext(float x, float y, KPrintfContext& ctx);
inline void kprintfContext(void* ctx, const char* fmt, ...);

// Exact port of DEBUG_disp_collision_attribute_info (RETAIL MANAGER 0x40200F98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40200F98 -- a PATH line (bit 61); DP moves last and is a name from 0x403195E8
// UPGRADED: mods -- DEBUG_disp_collision_attribute_info is hookable
inline float DEBUG_disp_collision_attribute_info(uint64_t attr, void* ctx, float x, float y, float lineH) {
    AOM_MOD_HOOK(DEBUG_disp_collision_attribute_info, attr, ctx, x, y, lineH);
    KPrintfContext& kc = *static_cast<KPrintfContext*>(ctx);
    auto name = [](uint32_t table, uint32_t idx) {
        return ::kernel::ps2mem::ps2ptr<const char>(*::kernel::ps2mem::ps2ptr<const uint32_t>(table + idx * 4u));
    };

    float cy = ::vu0::ps2_fadd(y, lineH);
    iosSetKPrintfLocateContext(x, y, kc);
    kprintfContext(ctx, "BOSS   : %d  SLIP   : %d", static_cast<int32_t>(attr & 1),
                   static_cast<int32_t>((attr & 2) >> 1));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(ctx, "GRIP   : %d  DAMAGE : %d", static_cast<int32_t>((attr & 4) >> 2),
                   static_cast<int32_t>((attr & 8) >> 3));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(
        ctx, "CAMERA : %d  EVENT  : %d",
        static_cast<int32_t>((attr & ::manager::kCollisionAttrCameraMask) >> ::manager::kCollisionAttrCameraShift),
        static_cast<int32_t>((attr & ::manager::kCollisionAttrEventMask) >> ::manager::kCollisionAttrEventShift));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(ctx, "PATH   : %d", static_cast<int32_t>((attr >> 61) & 1));

    // 0x3E999999, one ulp below 0.3f.
    cy = ::vu0::ps2_fadd(cy, ::vu0::ps2_fmul(lineH, 0x1.333332p-2f));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(
        ctx, "PARTS  : %s",
        name(cell::manager::collisionPartsNames, static_cast<uint32_t>((attr & ::manager::kCollisionAttrPartsMask) >>
                                                                       ::manager::kCollisionAttrPartsShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(ctx, "MATERI : %s",
                   name(cell::manager::collisionMaterialNames,
                        static_cast<uint32_t>((attr & ::manager::kCollisionAttrMaterialMask) >>
                                              ::manager::kCollisionAttrMaterialShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(
        ctx, "ACTION : %s",
        name(cell::manager::collisionActionNames, static_cast<uint32_t>((attr & ::manager::kCollisionAttrActionMask) >>
                                                                        ::manager::kCollisionAttrActionShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(
        ctx, "ETC    : %s",
        name(cell::manager::collisionEtcNames,
             static_cast<uint32_t>((attr & ::manager::kCollisionAttrEtcMask) >> ::manager::kCollisionAttrEtcShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(ctx, "CAM_PLACE : %s",
                   name(cell::manager::collisionCamPlaceNames,
                        static_cast<uint32_t>((attr & ::manager::kCollisionAttrCamPlaceMask) >>
                                              ::manager::kCollisionAttrCamPlaceShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    cy = ::vu0::ps2_fadd(cy, lineH);
    kprintfContext(
        ctx, "CAM_OPT   : %s",
        name(cell::manager::collisionCamOptNames, static_cast<uint32_t>((attr & ::manager::kCollisionAttrCamOptMask) >>
                                                                        ::manager::kCollisionAttrCamOptShift)));
    iosSetKPrintfLocateContext(x, cy, kc);
    kprintfContext(
        ctx, "DP        : %s",
        name(cell::manager::collisionDpNames,
             static_cast<uint32_t>((attr & ::manager::kCollisionAttrDpMask) >> ::manager::kCollisionAttrDpShift)));
    return ::vu0::ps2_fadd(cy, lineH);
}

// DebugDispCollisionDBEdge — canonical in src/manager/collision/clip_finder.h

// Exact port of DebugDispManualEdgeCollisionFinder (RETAIL MANAGER 0x402AB460)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029F150 -- collision finder: entries +0x8 -> +0xC
// UPGRADED: mods -- DebugDispManualEdgeCollisionFinder is hookable
inline void DebugDispManualEdgeCollisionFinder(const int32_t* finder, const float* color, int32_t zTest) {
    AOM_MOD_HOOK(DebugDispManualEdgeCollisionFinder, finder, color, zTest);
    const ::manager::CollisionFinder* const finderObj = reinterpret_cast<const ::manager::CollisionFinder*>(finder);
    int32_t n0 = finderObj->entryCount;
    int32_t n1 = finderObj->capacity;
    for (int32_t i = 0;;) {
        const int32_t count = (n1 < n0) ? n1 : n0;
        if (i >= count)
            break;
        int32_t* const entry = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(finderObj->entryArray.addr) +
                                                                 static_cast<uint32_t>(i) * 8u);
        ++i;
        if (entry[0] == 0)
            continue;
        DebugDispManualEdgeCollisionDB(entry, color, zTest);
        n0 = finderObj->entryCount;
        n1 = finderObj->capacity;
    }
}
