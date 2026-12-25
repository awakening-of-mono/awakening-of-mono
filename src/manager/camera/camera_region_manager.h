#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstring>                           // std::memset -- the reloc-NAMED `memset` import
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosMallocAlign (0x40003848)
#include "camera_region.h"                   // create_and_init_camera_region (0x402DBFB8)
#include "../geometry/layout_class_struct.h"
#include "camera_region_struct.h"

namespace manager {

void doit_camera_region(int32_t camObj, int32_t other,
                        float unusedByBinary);  // MANAGER 0x402DC080

constexpr uint32_t kCameraRegionTable = cell::manager::cameraRegionTable;

inline int32_t initLayoutObjVU0Secure(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef);

// Exact port of init_col_attr_table_segment (RETAIL MANAGER 0x402EA878)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC3A0 -- a 0x3C-byte setup through initLayoutObjVU0Secure
// UPGRADED: mods -- init_col_attr_table_segment is hookable
inline void init_col_attr_table_segment(int32_t seg) {
    AOM_MOD_HOOK(init_col_attr_table_segment, seg);
    int32_t* const regionCount = &colAttrCamRegionCount();
    int32_t* const regionTable = reinterpret_cast<int32_t*>(&colAttrCamRegionTable());

    if (*regionTable != 0)
        return;  // 402dc3d0 lw / 402dc3dc break

    const uint8_t* const sg = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(seg));
    *regionCount =
        static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(sg)->count);  // 402dc3e8 / 402dc3fc
    int32_t dp = static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(sg)->dataAdrs);  // 402dc3f4

    // 402dc40c jal iosMallocAlign; a0 is the reloc-NAMED KERNEL DATA import `rootPtn` (HI16
    // 0x402DC3F8 / LO16 0x402DC404).  The decoded 0x40032D48 is the +0x10-stale view; the true
    // cell is 0x40032D38, spelled as the cell like the neighbouring MANAGER ports.
    *regionTable = static_cast<int32_t>(static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, *regionCount << 2, 0x10))));

    for (int32_t i = 0; i < *regionCount; ++i) {
        extern int DldSysUndefSymbol;

        uint32_t setupBuf[16];  // sp+0..0x3b
        std::memset(setupBuf, 0, 0x3c);

        // a0 is the section-10 string at 0x4032A400 ("col_attr_camera_region"), a1 rootPtn.
        const int32_t layoutObj =
            initLayoutObjVU0Secure(static_cast<int32_t>(cell::manager::layoutNameColAttrCameraRegion),
                                   static_cast<int32_t>(::kernel::rootPtn), 0, setupBuf);

        // 402dc464-402dc4b0: the standard packed-ref decode off def+8.
        const SColAttrTableParam* const rec =
            ::kernel::ps2mem::ps2ptr<const SColAttrTableParam>(static_cast<uint32_t>(dp));
        const uint32_t* const rp = &rec->cameraRegionResource;
        const uint32_t packed = *rp;
        const uint32_t backRef = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t container =
            backRef ? *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(rp) - backRef) : 0;
        int32_t row = 0;                                         // 402dc478 t0 = 0
        if (container != 0 && container != DldSysUndefSymbol) {  // 402dc48c / 402dc494
            ::kernel::SheetHeader* const c =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container));
            const int32_t stride = static_cast<int32_t>(c->type->recordSize);
            row = static_cast<int32_t>(c->dataAdrs) +
                  static_cast<int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                       ::kernel::ps2mem::kBackRefIndexMask) *
                      stride;
        }

        const int64_t defWord = rec->regionParam;  // 402dc4b4 ld a2,-8(s0)

        const int32_t region =
            create_and_init_camera_region(1, 0, defWord, layoutObj, row, static_cast<int32_t>(::kernel::rootPtn));
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(*regionTable + i * 4)) = region;

        dp += 0x10;  // 402dc4bc (delay slot)
    }
}

// Exact port of doit_camera_region_manager (PREVIEW MANAGER 0x402DC538):
// UPGRADED: mods -- doit_camera_region_manager is hookable
// UNRECOVERABLE: the ORDER of the two parameters.  PS2 EABI draws GPR and FP argument
// registers from independent pools, so `(float, int32_t)` and `(int32_t, float)` compile to
// byte-identical PS2 code here -- the binary only shows a0 = object and f12 = scalar.  The
// order below is A CHOICE, tie-broken by the two recorded call sites, which both spell
// `doit_camera_region_manager(dt, boss)`: link/link_bridges.h and
// gamecore/camera/cameraman_doit.h:657.
inline void doit_camera_region_manager(float dt, int32_t boss) {
    AOM_MOD_HOOK(doit_camera_region_manager, dt, boss);
    const int32_t* const regionTable = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(kCameraRegionTable));
    for (int32_t i = 0; i < 0x32; i++) {        // 4012c548 s0=49 .. 4012c584 bgezl
        const int32_t region = regionTable[i];  // 4012c564 / 4012c588
        if (region != 0) {
            doit_camera_region(region, boss, dt);  // 4012c578, a0=region a1=boss f12=dt
        }
    }
}

// Exact port of add_object_animation_camera_region (PREVIEW MANAGER 0x402DC6D0).
// UPGRADED: mods -- add_object_animation_camera_region is hookable
inline int32_t add_object_animation_camera_region(int32_t param1, int32_t param2, int32_t param3) {
    AOM_MOD_HOOK(add_object_animation_camera_region, param1, param2, param3);
    if (param1 == 0 || param2 == 0)
        return 0;                                                                   // 4012c6e0 / 4012c6e8
    int32_t* const regionTable = reinterpret_cast<int32_t*>(&cameraRegionTable());  // sect13 0x4031B200 + 0x16E80
    for (int32_t i = 0; i < 0x32; i++) {                                            // 4012c730 slti 50
        if (regionTable[i] == 0) {
            regionTable[i] = create_and_init_camera_region(  // 4012c718
                0, param3, 0, param1, param2, static_cast<int32_t>(::kernel::rootPtn));
            return 1;
        }
    }
    return 0;  // 4012c73c
}

// Exact port of delete_object_animation_camera_region (PREVIEW MANAGER 0x402DC750).
// UPGRADED: mods -- delete_object_animation_camera_region is hookable
inline int32_t delete_object_animation_camera_region(int32_t targetObj) {
    AOM_MOD_HOOK(delete_object_animation_camera_region, targetObj);
    if (targetObj == 0)
        return 0;                                                                   // 4012c758
    int32_t* const regionTable = reinterpret_cast<int32_t*>(&cameraRegionTable());  // sect13 0x4031B200 + 0x16E80
    for (int32_t i = 0; i < 0x32; i++) {                                            // 4012c798 slti 50
        if (regionTable[i] != 0 &&
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(regionTable[i]))->layoutObj ==
                targetObj) {
            check_free_camera_region(&regionTable[i]);  // 4012c788, a0 = &table[i]
            return 1;
        }
    }
    return 0;  // 4012c7a4
}

int32_t is_have_region_camera_region(int32_t region);  // MANAGER 0x402DC338

inline int32_t get_manage_object_id_camera_region(int32_t regionPtr);

// Exact port of is_this_camera_region_alive (RETAIL MANAGER 0x402EA9E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC960 -- returns the live region, else finds one by manage object id
// UPGRADED: mods -- is_this_camera_region_alive is hookable
inline int32_t is_this_camera_region_alive(int32_t target, int32_t manageId) {
    AOM_MOD_HOOK(is_this_camera_region_alive, target, manageId);
    if (target == 0)
        return 0;
    const int32_t* regionTable = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(kCameraRegionTable));
    const int32_t* const pendingCount = &colAttrCamRegionCount();
    const int32_t* const pendingListCell = reinterpret_cast<const int32_t*>(&colAttrCamRegionTable());

    for (int32_t i = 0; i < 0x32; i++) {
        if (regionTable[i] == target) {
            if (::manager::is_have_region_camera_region(target) != 1)
                return 0;
            return regionTable[i];
        }
    }
    for (int32_t i = 0; i < *pendingCount; i++) {
        const int32_t* pendingList = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(*pendingListCell));
        if (pendingList[i] == target)
            return target;
    }
    if (manageId == -1)
        return 0;
    for (int32_t i = 0; i < 0x32; i++) {
        if (::manager::get_manage_object_id_camera_region(regionTable[i]) == manageId) {
            if (::manager::is_have_region_camera_region(regionTable[i]) != 1)
                return 0;
            return regionTable[i];
        }
    }
    for (int32_t i = 0; i < *pendingCount; i++) {
        const int32_t* pendingList = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(*pendingListCell));
        if (::manager::get_manage_object_id_camera_region(pendingList[i]) == manageId)
            return pendingList[i];
    }
    return 0;
}

// Exact port of disp_object_animation_camera_region_group (PREVIEW MANAGER 0x402DCA28)
// UPGRADED: mods -- disp_object_animation_camera_region_group is hookable
inline void disp_object_animation_camera_region_group(int32_t mode, int32_t param2) {
    AOM_MOD_HOOK(disp_object_animation_camera_region_group, mode, param2);
    const int32_t* regionTable = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(kCameraRegionTable));
    for (int32_t pass = 0; pass < 2; pass++) {
        if (pass != 0 && mode != 1)
            continue;
        float opacity = 1.0f;
        int32_t drawMode = 1;
        if (pass == drawMode) {
            // 0x3E4CCCCC is one ULP BELOW 0.2f (0x3E4CCCCD), so the bit pattern is the
            // constant, not the decimal.
            opacity = 0x1.999998p-3f;
            drawMode = 0;
        }
        for (int32_t i = 0; i < 50; i++) {
            const int32_t entry = regionTable[i];
            if (entry != 0)
                disp_camera_region(entry, drawMode, param2, opacity);
        }
    }
}

// Exact port of get_col_attr_cam_region_select_index (PREVIEW MANAGER 0x402DCB60):
// UPGRADED: mods -- get_col_attr_cam_region_select_index is hookable
inline int* get_col_attr_cam_region_select_index() {
    AOM_MOD_HOOK(get_col_attr_cam_region_select_index);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::colAttrCamRegionSelectIndex));
}

inline uint64_t searchCameraContextByID(int planeExists, uint64_t packedID);
inline int is_clear_camera_region_condition(float* testPos, int region, int currentRegion, uint64_t cameraObj,
                                            uint64_t bossBooting);

// Exact port of get_apply_camera_region (RETAIL MANAGER 0x402EADF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DC7B8 -- the region resource priority is at +0x10
// UPGRADED: mods -- get_apply_camera_region is hookable
inline int32_t get_apply_camera_region(int32_t camObj, int32_t planeExists, uint64_t contextID, int32_t currentRegion,
                                       int32_t cameraObj, int32_t bossBooting) {
    AOM_MOD_HOOK(get_apply_camera_region, camObj, planeExists, contextID, currentRegion, cameraObj, bossBooting);
    using namespace vu0;

    // f21: distance threshold from sect10 0x40314740 + 0x6108 = 0x4031A848
    float fThreshold = cameraRegionMaxDist();

    // Get camera position from camObj via GetLayoutClass (jal at 0x4012c810)
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj)));
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    float* camPosPtr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(layoutClass->posPtr.addr));

    // Copy camera position to stack via lq/sq at 0x4012c824/2c
    vec4f camPos = load(camPosPtr);

    // Look up initial context via searchCameraContextByID (jal at 0x4012c828).
    // 0x4012c830 `daddu s2,v0,zero` then 0x4012c83c `lw v0,20(s2)`: the return is used as a
    // 32-bit PS2 object address, which is why it narrows here.
    int32_t bestRegion = static_cast<int32_t>(searchCameraContextByID(planeExists, contextID));

    int32_t bestDepth = 0;
    if (bestRegion != 0) {
        int32_t descPtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(bestRegion))->resource);
        bestDepth =
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<std::uint32_t>(descPtr))->priority;
    }

    // f23 = 1.0f (mtc1 at 0x4012c84c), f22 = 0.0f (mtc1 at 0x4012c850)
    float fAdjust = 1.0f;
    float fZero = 0.0f;

    // Region table: sect13 base 0x4031B200 + addend 0x16E80 = 0x40332080
    // (lui v0,0x0001 at 0x4012c844, addiu s5,v0,0x6e80 at 0x4012c854)
    int32_t* regionTable = reinterpret_cast<int32_t*>(&cameraRegionTable());

    // s4 = 49 (addiu at 0x4012c858), loop via bgez s4 (0x4012c914)
    // Iterates 50 times: s4 = 49, 48, ..., 0, then -1 exits
    for (int32_t i = 0; i < 50; i++) {
        int32_t region = regionTable[i];

        // beql s0,zero (0x4012c864) - branch likely: skip if null
        if (region == 0) {
            continue;
        }

        // Get region's layout class: jal GetLayoutClass with *(region+0x10)
        ::manager::LayoutClass* regionLayoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(region))->layoutObj)));

        // s1 = *(region+0x14), a0 = *(s1+0x10) = region depth
        int32_t regionDescPtr = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegion>(static_cast<std::uint32_t>(region))->resource);
        int32_t regionDepth =
            ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<std::uint32_t>(regionDescPtr))
                ->priority;

        // bnel a0 < s3 (0x4012c884) - skip if regionDepth < bestDepth
        if (regionDepth < bestDepth) {
            continue;
        }

        // Get region position via layoutClass+0x134 (lw v1,308(v1) at 0x4012c88c)
        float* regionPosPtr =
            ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(regionLayoutClass->posPtr.addr));

        // VU0 distance squared: vsub, vmul, vaddbc.x.y, vaddbc.x.z
        vec4f regionPos = load(regionPosPtr);
        vec4f diff = vsub(camPos, regionPos);
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;

        // v0 = (bestDepth < regionDepth) ? 1 : 0 (slt at 0x4012c8b0)
        bool depthBetter = bestDepth < regionDepth;

        // If region == currentRegion (current region), adjust distance (0x4012c8c4-0x4012c8dc)
        if (region == currentRegion) {
            distSq = distSq - fAdjust;
            if (distSq < fZero) {
                distSq = fZero;
            }
        }

        // Check if this region is better:
        //   - depthBetter != 0 (bne at 0x4012c8e0), OR
        //   - distSq < fThreshold (c.olt.s at 0x4012c8e8, bc1fl at 0x4012c8ec)
        if (!depthBetter) {
            if (!(distSq < fThreshold)) {
                continue;
            }
        }

        // jal is_clear_camera_region_condition (0x4012c8f4)
        if (is_clear_camera_region_condition(reinterpret_cast<float*>(&camPos), region, currentRegion,
                                             static_cast<uint64_t>(cameraObj),
                                             static_cast<uint64_t>(bossBooting)) != 1) {
            continue;
        }

        // Update best: depth from *(regionDescPtr+0x10), region, threshold
        bestDepth = ::kernel::ps2mem::ps2ptr<::manager::CameraRegionResource>(static_cast<std::uint32_t>(regionDescPtr))
                        ->priority;
        bestRegion = region;
        fThreshold = distSq;
    }

    return bestRegion;
}

// Exact port of get_col_attr_cam_region_select_flag (PREVIEW MANAGER 0x402dcb50):
// UPGRADED: mods -- get_col_attr_cam_region_select_flag is hookable
inline int32_t* get_col_attr_cam_region_select_flag() {
    AOM_MOD_HOOK(get_col_attr_cam_region_select_flag);
    return &g_colAttrCamRegionSelectFlag;
}

}  // namespace manager
