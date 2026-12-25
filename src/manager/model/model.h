#pragma once
#include "../manager_cells_scalar.h"
#include "../camera/camera_context_struct.h"
#include "disp_model_class_struct.h"
#include "nmo_model_header_struct.h"
#include "../tex/nto_header_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdio>   // AOM_DIAG_FRINGE probe
#include <cstdlib>  // std::getenv (AOM_DIAG_FRINGE)
#include "../lighting/lighting.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

#ifndef CAMERA_CONTEXT_DEFINED
#define CAMERA_CONTEXT_DEFINED
#endif
// iosgluGetCameraContext (0x40213570) — forward-declared here for modelClipSolid.
// Full inline definition is in render/gl_state.h.
namespace manager {
CameraContext* iosgluGetCameraContext();
}

#include "model_clip_skin_retail.h"
#include "scenery_lod_backend.h"

namespace manager {

// Model system constants
constexpr int MODEL_SURFACE_STRIDE = 0x120;              // 288 bytes per surface
constexpr int MODEL_VERTEX_STRIDE = 0x40;                // 64 bytes per vertex in work
constexpr int MODEL_SUBGEO_STRIDE = 0x30;                // 48 bytes per sub-geometry in work
constexpr int MODEL_BASE_WORK_SIZE = 0xa1;               // 161 bytes base work
constexpr uint32_t MODEL_TRANSPARENCY_FLAG = 0x1020000;  // transparency check

// Model header offsets (verified from decompilation)
namespace ModelHeader {
constexpr int FLAGS = 0x18;          // packed flags (link count in bits 8-22)
constexpr int DATA_PTR = 0x20;       // pointer to model data
constexpr int SUBGEO_BASE = 0x40;    // sub-geometry base pointer
constexpr int SUBGEO_COUNT = 0x44;   // sub-geometry count
constexpr int SURFACE_BASE = 0x50;   // surface data base
constexpr int MATRIX_COUNT = 0x54;   // matrix/bone count
constexpr int SUBGEO_COUNT2 = 0x64;  // sub-geometry count (work size calc)
constexpr int NAME = 0x70;           // model name string/hash
}

#ifdef OPAQUE
#undef OPAQUE
#endif
#ifdef TRANSPARENT
#undef TRANSPARENT
#endif
namespace DisplayLayer {
constexpr int OPAQUE = 8;
constexpr int SEMI_TRANSPARENT = 9;
}

inline int32_t& g_modelMaxCount =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::modelMaxCount));
// The PS2 address of the per-layer word array; modelSetEnviroment clears it through the same cell.
inline uint32_t& g_modelArray =
    *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::manager::modelArray));
inline void* g_modelArray2 = nullptr;  // retail second model array; stays nullptr in preview

// Exact port of modelGetName (PREVIEW MANAGER 0x4021D178)
// UPGRADED: mods -- modelGetName is hookable
inline int32_t modelGetName(const uint8_t* model) {
    AOM_MOD_HOOK(modelGetName, model);
    return reinterpret_cast<const ::manager::NmoModelHeader*>(model)->name;  // 4006D17C lw v0,112(a0)
}

// Exact port of GetCharacterClassCurAnimationCurFrame (PREVIEW MANAGER 0x40242AA0)
//   return *(float*)(charClass + 0x1c8) * *(float*)(charClass + 0x1ec);
inline float getCharacterClassCurAnimationCurFrame(const float* cc) {
    return cc[0x1c8 / 4] * cc[0x1ec / 4];
}

inline uint32_t getBlendLastMotion(const uint32_t*);
// Exact port of GetMotionOptionNodePhysicalId (PREVIEW MANAGER 0x40234BF0)
// The two class tests compare against the relocated imports _AnimObjDef / _BlendMotionDef, not
// the 0 the static image shows.
inline int GetMotionOptionNodePhysicalId(uint32_t* motionRef, uint64_t nodeId) {
    extern int32_t DldSysUndefSymbol;

    const int32_t animObjDef = static_cast<int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"));
    const int32_t blendMotionDef = static_cast<int32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef"));

    while (true) {
        const uint32_t refA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(motionRef));
        const uint32_t packed = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(refA));
        const uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t containerWord = (offset != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(refA - offset) : 0;
        const int32_t container = (containerWord == 0 || containerWord == DldSysUndefSymbol) ? 0 : containerWord;

        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(container));
        const int32_t kind = static_cast<int32_t>(sheet->type.addr);
        if (kind == animObjDef) {
            int32_t objDefAddr = 0;
            const int32_t o = container;
            if (o != 0) {
                const uint32_t index =
                    (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                objDefAddr = static_cast<int32_t>(sheet->dataAdrs) +
                             static_cast<int32_t>(index) * static_cast<int32_t>(sheet->type->recordSize);
            }
            AnimObjDef* const objDef = ::kernel::ps2mem::ps2ptr<AnimObjDef>(static_cast<uint32_t>(objDefAddr));
            if (objDef->moduleObj == 0) {
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
            }
            const int32_t info =
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource);
            const AnimObjResource* const res = ::kernel::ps2mem::ps2ptr<AnimObjResource>(static_cast<uint32_t>(info));
            const int32_t count = res->optionNodeCount;
            const uint32_t table = res->optionNodeIds;
            // 0x40234CF0 `beq v0,s1`: the byte is compared against the whole a1 register.
            for (int32_t i = 0; i < count; i++) {
                if (static_cast<uint64_t>(*::kernel::ps2mem::ps2ptr<uint8_t>(table + i)) == nodeId) {
                    return i;
                }
            }
            return -1;
        }

        const int32_t kind2 = static_cast<int32_t>(sheet->type.addr);
        if (kind2 != blendMotionDef)
            return -1;
        motionRef =
            reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(getBlendLastMotion(motionRef))));
    }
}

// Forward declarations for functions that Ghidra cannot decompile (jump tables)

// Forward declarations for animation helper functions
extern void interpAnimKeyframe(float, uint32_t*, uint32_t*, uint32_t*, int, short);

}  // namespace manager

namespace manager {
uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner, const float* clipMatrix);
}

// === Model load-time init chain (LEG 11c) — exact ports, namespace manager ===
namespace manager {

// per-surface GIF-tag word (NLOOP|flags byte) used
inline uint32_t modelSurfaceGifNloop(const ::manager::NmoModelHeader* nmo, const ::manager::NmoSurface* surf) {
    const int64_t q = static_cast<int64_t>(surf->flags);
    const bool skinned = (nmo->flagsLo & 1) != 0;
    if (((q >> ::manager::kNmoSurfaceUnlitShift) & 1) != 0) {  // surf flag bit 12
        // @: addiu 0x14 path
        const int32_t t = surf->layerMode;
        if (t == 1)
            return 0x14;
        if (t == 2)
            return 0x16;
        return 0x10;
    }
    if (((q >> ::manager::kNmoSurfaceLayerTableShift) & 1) != 0) {                    // surf flag bit 5
        static const uint32_t kSkinnedTbl[6] = {0x28, 0x20, 0x22, 0x20, 0x26, 0x28};  // binary's read-only table
        static const uint32_t kSolidTbl[6] = {0x2a, 0x20, 0x22, 0x20, 0x26, 0x28};    // likewise
        const uint32_t idx = static_cast<uint32_t>(surf->layerTableIndex);
        return (skinned ? kSkinnedTbl : kSolidTbl)[idx < 6 ? idx : 0];
    }
    const uint32_t t = static_cast<uint32_t>(surf->layerMode);
    if (t == 0) {
        if (!skinned) {
            if (((q >> ::manager::kNmoSurfaceLightCalcShift) & 1) == 0)
                return 0x18;  // bit 4 clear
            return 0x1a;
        }
        if (((q >> ::manager::kNmoSurfaceLightCalcShift) & 1) != 0)
            return 0x18;
        // skinned, bit4 clear -> fall through to 0x10
    } else if (t < 2) {  // t == 1
        int64_t qq = q;
        if (!skinned) {
            if (((qq >> ::manager::kNmoSurfaceLightCalcShift) & 1) != 0)
                return 0x14;
            qq = qq << 0xf;
        } else {
            if (((qq >> ::manager::kNmoSurfaceLightCalcShift) & 1) == 0)
                return 0x10;
            if (((qq << 0x0f) >> 0x20 & 1) != 0)
                return 0x1a;
            if (((qq << 0x0c) >> 0x20 & 7) != 0)
                return 0x14;
            qq = qq << 5;
        }
        if ((qq >> 0x20 & 1) != 0)
            return 0x1c;
        return 0x10;
    } else if (t != 2) {
        return 0x10;
    } else {  // t == 2
        if (!skinned) {
            if (((q >> ::manager::kNmoSurfaceLightCalcShift) & 1) == 0)
                return 0x12;
            return 0x16;
        }
        if (((q >> ::manager::kNmoSurfaceLightCalcShift) & 1) != 0) {
            if (((q << 0x0c) >> 0x20 & 7) != 0)
                return 0x16;
            return 0x12;
        }
        // skinned, bit4 clear -> fall through to 0x10
    }
    return 0x10;
}

// Exact port of modelCreatePacketTransPacket (RETAIL MANAGER 0x4021B6B8): builds the model's GS upload packet set at load
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021A7F8 -- each surface's word +0x10C is rescaled by 255/128
// UPGRADED: mods -- modelCreatePacketTransPacket is hookable
inline void modelCreatePacketTransPacket(uint32_t partition, ::manager::NmoModelHeader* nmo) {
    AOM_MOD_HOOK(modelCreatePacketTransPacket, partition, nmo);
    uint32_t* head =
        reinterpret_cast<uint32_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 8, 0x10));
    nmo->packetInfo = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(head));
    const uint32_t surfCnt = nmo->surfaceCount;
    const uint32_t geoCnt = nmo->subGeometryCount;
    head[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), surfCnt << 6, 0x10)));
    if (surfCnt != 0) {
        uint32_t surf = nmo->surfaces;
        for (uint32_t i = 0; i < surfCnt; i++, surf += 0x120) {
            uint8_t* pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(head[1] + i * 0x40);
            *reinterpret_cast<uint32_t*>(pkt + 0x08) = 0;
            *reinterpret_cast<uint32_t*>(pkt + 0x0c) = 0;
            *reinterpret_cast<uint64_t*>(pkt + 0x00) =
                (static_cast<uint64_t>(surf + 0x60) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
            *reinterpret_cast<uint64_t*>(pkt + 0x10) = ::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT;
            *reinterpret_cast<uint32_t*>(pkt + 0x18) = 0;
            *reinterpret_cast<uint32_t*>(pkt + 0x1c) = 0;
            const uint64_t sf = ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(surf)->flags;
            if (((static_cast<int64_t>(sf << 7) >> 0x20) & 1) != 0 || (sf & 0x2200) == 0x2200) {
                *reinterpret_cast<uint64_t*>(pkt + 0x20) =
                    (static_cast<uint64_t>(surf + 0xc0) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                    (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
                *reinterpret_cast<uint32_t*>(pkt + 0x3c) = 0;
                *reinterpret_cast<uint32_t*>(pkt + 0x28) = 0;
                *reinterpret_cast<uint32_t*>(pkt + 0x2c) = 0;
                *reinterpret_cast<uint64_t*>(pkt + 0x30) = ::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT;
                *reinterpret_cast<uint32_t*>(pkt + 0x38) = 0;
            }
            // Retail rescales the surface word +0x10C from 0..128 to 0..255: (v << 8) - v, then >> 7.
            uint32_t& alpha = ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(surf)->alpha;
            alpha = ((alpha << 8) - alpha) >> 7;
        }
    }
    head[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), geoCnt * 0x30, 0x10)));
    if (geoCnt != 0) {
        ::manager::NmoSubGeometry* sg = ::kernel::ps2mem::ps2ptr<::manager::NmoSubGeometry>(nmo->subGeometries);
        const uint32_t surfBase = nmo->surfaces;
        for (uint32_t i = 0; i < geoCnt; i++, ++sg) {
            uint8_t* pkt = ::kernel::ps2mem::ps2ptr<uint8_t>(head[0] + i * 0x30);
            const uint32_t surf = surfBase + sg->surfaceIndex * 0x120;  // surface index
            *reinterpret_cast<uint32_t*>(pkt + 0x08) = 0;
            *reinterpret_cast<uint32_t*>(pkt + 0x0c) = 0;
            *reinterpret_cast<uint64_t*>(pkt + 0x00) =
                (static_cast<uint64_t>(surf + 0x60) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
            *reinterpret_cast<uint64_t*>(pkt + 0x10) =  // qwc | ref | strip addr
                static_cast<uint64_t>(sg->byteSize >> 4) |
                (::kernel::gsp1::DMA_REF << ::kernel::gsp1::DMATAG_ID_SHIFT) |
                (static_cast<uint64_t>(sg->stripData) << ::kernel::gsp1::DMATAG_ADDR_SHIFT);  // strip ptr (linked)
            const uint32_t nloop = modelSurfaceGifNloop(nmo, ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(surf));
            *reinterpret_cast<uint32_t*>(pkt + 0x1c) = 0;
            *reinterpret_cast<uint64_t*>(pkt + 0x20) = ::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT;
            *reinterpret_cast<uint32_t*>(pkt + 0x18) =
                nloop | (::kernel::gsp1::VIF_MSCAL << ::kernel::gsp1::VIFCODE_CMD_SHIFT);
            *reinterpret_cast<uint32_t*>(pkt + 0x28) = 0;
            *reinterpret_cast<uint32_t*>(pkt + 0x2c) = 0;
            sg->dmaChain = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pkt));  // its DMA chain
        }
    }
}

// rule 4(b) seam, defined in link/link_bridges.h: the model's data is final, so the host mesh
// build can start. Not in the binary.
extern "C" void aomcc_modelInitialized(uint32_t nmoHdr);

// Exact port of modelInitialize (PREVIEW MANAGER 0x4021D0A8)
// UPGRADED: mods -- modelInitialize is hookable
inline int32_t modelInitialize(uint32_t partition, int32_t modelData, int32_t dataAddr) {
    AOM_MOD_HOOK(modelInitialize, partition, modelData, dataAddr);
    ::manager::NmoModelHeader* const hdr =
        ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelData));
    modelCreatePacketTransPacket(partition, hdr);
    hdr->data = static_cast<uint32_t>(dataAddr);
    // Resolve texture refs per group
    uint32_t groupCount = hdr->groupCount;
    if (groupCount != 0) {
        uint32_t groupBase = hdr->groups;
        for (uint32_t i = 0; i < groupCount; i++) {
            ::manager::NmoGroup* const group = ::kernel::ps2mem::ps2ptr<::manager::NmoGroup>(groupBase + i * 0x20);
            int32_t texRef = group->texture;
            group->texture = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(
                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(texRef + 0xc)) + 0x28));
        }
    }
    // Clear rendering flags on sub-meshes
    hdr->flags &= ~static_cast<uint64_t>(0x180);
    uint32_t subCount = hdr->surfaceCount;
    if (subCount != 0) {
        uint32_t subBase = hdr->surfaces;
        for (uint32_t i = 0; i < subCount; i++) {
            ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(subBase + i * 0x120)->flags &=
                ~static_cast<uint64_t>(0xC0000000ULL);
        }
    }
    aomcc_modelInitialized(static_cast<uint32_t>(modelData));
    return 1;
}

}  // namespace manager (model load-time init chain)

using manager::CameraContext;

namespace vu0 {
struct vec4f;
}

namespace manager {

uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner, const float* clipMatrix);

// Exact port of modelClipSolid (RETAIL MANAGER 0x4021D800)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021C4E8 -- near cull gated on the near-clipping switch, LOD skipped at +0x244 >= 0.99, distance fade, -1 when the tier is negative
// UPGRADED: terrain_far, terrain_detail -- a field model in front of the full haze keeps tier 0 and is not LOD-culled
// UPGRADED: mods -- modelClipSolid is hookable
inline float modelClipSolid(uint8_t* obj, uint8_t* cameraPos) {
    AOM_MOD_HOOK(modelClipSolid, obj, cameraPos);
    using namespace vu0;
    ::manager::DispModelClass* const objCls = reinterpret_cast<::manager::DispModelClass*>(obj);
#if AOM_DEBUG_TOOLS
    ::aom::dbg::ClipSolidTrace& trace = ::aom::dbg::clipSolidTrace();
    trace = ::aom::dbg::ClipSolidTrace{};
#endif
    const ::manager::CameraContext* const ctx = manager::iosgluGetCameraContext();
    const ::manager::NmoModelHeader* const res =
        reinterpret_cast<const ::manager::NmoModelHeader*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(objCls->model.addr))->entry));

    if (((res->flags << 8) >> 32 & 1) != 0) {
#if AOM_DEBUG_TOOLS
        trace.exit = 1;
#endif
        return -2.0f;
    }
    if (modelNearClippingSwitch() != 0) {
        const float nearDist =
            reinterpret_cast<const ::manager::NmoModelData*>(static_cast<uintptr_t>(res->data))->nearClipDistance;
        if (0.0f < nearDist) {
            const vec4f d = vsub(load(cameraPos + 0x30), load(ctx->position));
            const float dist = vsqrt(dot3(d, d));
            if (dist < nearDist) {
#if AOM_DEBUG_TOOLS
                trace.exit = 2;
                trace.dist = dist;
#endif
                return -2.0f;
            }
        }
    }

    alignas(16) float sortPos[4];
    alignas(16) float boundSphere[4];
    alignas(16) float camPosXZ[4];
    store(boundSphere, load(res->boundSphere));
    boundSphere[3] *= objCls->scale;
    float lod = -1.0f;
    const float sortDepth = model_clip_project_and_distance(
        reinterpret_cast<vec4f*>(sortPos), static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
        reinterpret_cast<const vec4f*>(boundSphere), static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraPos)), ctx);
#if AOM_DEBUG_TOOLS
    trace.sortDepth = sortDepth;
    trace.lodCount = res->lodCount;
    trace.exit = 3;
#endif

    if (!(0x1.fae146p-1f <= objCls->transparency)) {  // 0x3F7D70A3
        const ::manager::NmoModelData* lodDef =
            reinterpret_cast<const ::manager::NmoModelData*>(static_cast<uintptr_t>(res->data));
        const uint32_t objType = lodDef->lodDistanceMode;
        float dist;
        switch (objType) {
        case ::manager::kNmoLodDistanceSlot1:
            dist = objCls->lodDistances[1];
            break;
        case ::manager::kNmoLodDistanceSlot2:
            dist = objCls->lodDistances[2];
            break;
        case ::manager::kNmoLodDistanceSlot0:
            dist = objCls->lodDistances[0];
            break;
        case ::manager::kNmoLodDistanceCameraXZ: {
            const ::manager::CameraContext* const c = manager::iosgluGetCameraContext();
            store(camPosXZ, load(reinterpret_cast<const uint8_t*>(c->position)));
            *reinterpret_cast<int32_t*>(&sortPos[1]) = 0;
            *reinterpret_cast<int32_t*>(&camPosXZ[1]) = 0;
            const vec4f d = vsub(load(sortPos), load(camPosXZ));
            dist = vsqrt(dot3(d, d));
            lodDef = reinterpret_cast<const ::manager::NmoModelData*>(static_cast<uintptr_t>(res->data));
            break;
        }
        case ::manager::kNmoLodDistanceCamera: {
            const ::manager::CameraContext* const c = manager::iosgluGetCameraContext();
            const vec4f d = vsub(load(sortPos), load(reinterpret_cast<const uint8_t*>(c->position)));
            dist = vsqrt(dot3(d, d));
            lodDef = reinterpret_cast<const ::manager::NmoModelData*>(static_cast<uintptr_t>(res->data));
            break;
        }
        default:
            dist = 0.0f;
            break;
        }

        const float* const thr = lodDef->lodThresholds;
        const float hyst = lodDef->lodHysteresis;
        float tier;
        if (thr[2] < dist)
            tier = 3.0f;
        else if (thr[1] < dist)
            tier = 2.0f;
        else if (thr[0] < dist)
            tier = 1.0f;
        else
            tier = 0.0f;

        const float prev =
            static_cast<float>(static_cast<int64_t>(reinterpret_cast<uint64_t&>(objCls->scale) << 21) >> 61);
        if (0.0f < hyst && 0.0f <= tier) {
            if (prev < tier) {
                if (thr[2] + hyst < dist)
                    tier = 3.0f;
                else if (thr[1] + hyst < dist)
                    tier = 2.0f;
                else if (thr[0] + hyst < dist)
                    tier = 1.0f;
            } else if (tier < prev) {
                if (dist < thr[0] - hyst)
                    tier = 0.0f;
                else if (dist < thr[1] - hyst)
                    tier = 1.0f;
                else if (dist < thr[2] - hyst)
                    tier = 2.0f;
            }
        }
        if (tier != 0.0f && ::kernel::platform::sceneryLodHold())
            tier = 0.0f;
#if AOM_DEBUG_TOOLS
        trace.objType = static_cast<int>(objType);
        trace.dist = dist;
        trace.tier = tier;
        trace.hyst = hyst;
        trace.thr[0] = thr[0];
        trace.thr[1] = thr[1];
        trace.thr[2] = thr[2];
        trace.prev = prev;
        trace.exit = 4;
#endif

        const uint32_t lodCount = static_cast<uint32_t>(res->lodCount);
        bool haveTier = static_cast<uint32_t>(static_cast<int32_t>(tier)) < lodCount;
        if (!haveTier && lodDef->cullPastLastLod == 0) {
            tier = static_cast<float>(lodCount - 1);
            haveTier = true;
#if AOM_DEBUG_TOOLS
            trace.exit = 6;
#endif
        }
        if (haveTier) {
            if (res->distanceFade != 0)
                tier = modelClipDistanceFade(static_cast<int32_t>(reinterpret_cast<uintptr_t>(res)),
                                             static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                                             static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraPos)), tier);
            lod = tier;
        }
#if AOM_DEBUG_TOOLS
        else {
            trace.exit = 5;
        }
#endif
    }

    if (lod < 0.0f)
        return -1.0f;
    if (!(0.0f <= sortDepth))
        return lod;
    if (static_cast<int32_t>(reinterpret_cast<uintptr_t>(res)) == -0x30)
        return lod;

    const uint8_t* const box =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(res->lodBoxes[static_cast<int32_t>(lod)]));
    const vec4f c0 = load(ctx->matrix5A0), c1 = load(ctx->matrix5A0 + 4), c2 = load(ctx->matrix5A0 + 8),
                c3 = load(ctx->matrix5A0 + 12);
    alignas(16) uint8_t clipMtx[64];
    for (int r = 0; r < 4; ++r)
        store(clipMtx + r * 16, mat4_mul_vec4(c0, c1, c2, c3, load(cameraPos + r * 16)));
    const uint32_t clipRes =
        clipByMinMaxCube(reinterpret_cast<const float*>(box), reinterpret_cast<const float*>(box + 0x10),
                         reinterpret_cast<const float*>(clipMtx));
#if AOM_DEBUG_TOOLS
    trace.clipRes = clipRes;
    for (int k = 0; k < 3; ++k) {
        trace.bmin[k] = reinterpret_cast<const float*>(box)[k];
        trace.bmax[k] = reinterpret_cast<const float*>(box + 0x10)[k];
    }
    trace.exit = clipRes ? 7 : 8;
#endif
    if (clipRes != 0)
        return -2.0f;
    return lod;
}

}  // namespace manager (modelClipSolid + clip helper decls)

// Exact port of modelGetTextureResourceByIndex (PREVIEW MANAGER 0x4021cfa0):
// UPGRADED: mods -- modelGetTextureResourceByIndex is hookable
inline uint32_t modelGetTextureResourceByIndex(int modelPtr, int index) {
    AOM_MOD_HOOK(modelGetTextureResourceByIndex, modelPtr, index);
    int surfTablePtr =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelPtr))->groups);
    int texEntry =
        ::kernel::ps2mem::ps2ptr<::manager::NmoGroup>(static_cast<uint32_t>(index * 0x20 + surfTablePtr))->texture;
    return ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(texEntry))->ntoHeader;
}

// Exact port of modelNameByObj (PREVIEW MANAGER 0x4021CE48):
// UPGRADED: mods -- modelNameByObj is hookable
inline int32_t modelNameByObj(uint8_t* obj) {
    AOM_MOD_HOOK(modelNameByObj, obj);
    const ::manager::NmoModelHeader* inner =
        ::kernel::ps2mem::ps2ptr<const ::manager::NmoModelHeader>(static_cast<std::uint32_t>(  // 4006ce48 lw v1,32(a0)
            reinterpret_cast<::kernel::IsysModuleObj*>(obj)->entry));
    return inner->name;
}

constexpr int SUBGEO_TEX_OBJ_OFFSET = 0x10;
constexpr int SUBGEO_ENTRY_SIZE = 0x20;  // 32 bytes per sub-geometry entry

// Exact port of modelGetTextureObjByIndex (PREVIEW MANAGER 0x4021CF88):
// UPGRADED: mods -- modelGetTextureObjByIndex is hookable
inline int32_t modelGetTextureObjByIndex(uint8_t* model, int index) {
    AOM_MOD_HOOK(modelGetTextureObjByIndex, model, index);
    const ::manager::NmoGroup* const subgeoArray = ::kernel::ps2mem::ps2ptr<const ::manager::NmoGroup>(
        reinterpret_cast<const ::manager::NmoModelHeader*>(model)->groups);

    int32_t texObj = subgeoArray[index].texture;

    return texObj;
}

// Exact port of modelGetLinkCount (PREVIEW MANAGER 0x4021CFF8):
// UPGRADED: mods -- modelGetLinkCount is hookable
inline int modelGetLinkCount(uint64_t flags) {
    AOM_MOD_HOOK(modelGetLinkCount, flags);
    return static_cast<int>(static_cast<int>((flags << 0x17) >> 0x20) & ::manager::kNmoModelLinkCountMask);
}

// Exact port of modelIncLinkCount (PREVIEW MANAGER 0x4021D010)
// UPGRADED: mods -- modelIncLinkCount is hookable
inline void modelIncLinkCount(uint64_t& flags) {
    AOM_MOD_HOOK(modelIncLinkCount, flags);
    int count = static_cast<int>(static_cast<int>((flags << 0x17) >> 0x20) & ::manager::kNmoModelLinkCountMask);
    count++;
    flags =
        (flags & ~(static_cast<uint64_t>(::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift)) |
        (static_cast<uint64_t>(count & ::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift);
}

// Exact port of modelDecLinkCount (PREVIEW MANAGER 0x4021D048)
// UPGRADED: mods -- modelDecLinkCount is hookable
inline void modelDecLinkCount(uint64_t& flags) {
    AOM_MOD_HOOK(modelDecLinkCount, flags);
    int count = static_cast<int>(static_cast<int>((flags << 0x17) >> 0x20) & ::manager::kNmoModelLinkCountMask);
    count--;
    flags =
        (flags & ~(static_cast<uint64_t>(::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift)) |
        (static_cast<uint64_t>(count & ::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift);
}

// Exact port of modelGetWorkSize (PREVIEW MANAGER 0x4021D080)
// UPGRADED: mods -- modelGetWorkSize is hookable
inline int modelGetWorkSize(int subGeoCount, int matrixCount) {
    AOM_MOD_HOOK(modelGetWorkSize, subGeoCount, matrixCount);
    return subGeoCount * manager::MODEL_SUBGEO_STRIDE + matrixCount * manager::MODEL_VERTEX_STRIDE +
           manager::MODEL_BASE_WORK_SIZE;
}

#include <cstdint>
#include "../animation/animation.h"
#include "../animation/pqs_anim_frame.h"
#include "../animation/get_size_gaze_ik_work.h"
#include "mesh_includes.h"
#include "model_displaylist_init.h"
#include "model_init_dispatch.h"

#include "../animation/animation.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
