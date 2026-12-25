#pragma once

#include <cstdint>

#include "../../kernel/isys/isys_backend.h"  // kernel::isysInitGroup (lineObjectInit's tail call)
#include "disp_model_class_struct.h"
#include "nmo_model_header_struct.h"
#include "../sprite/tex_list_def_struct.h"
#include "../tex/nto_header_struct.h"

namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeNewModel(std::uint32_t modelClass);
}

namespace manager {

inline void setLight(uint8_t* colorMatrixOut, uint8_t* normalMatrixOut);      // MANAGER 0x40215C90
inline int32_t* getSpecularity();                                             // MANAGER 0x40216458
inline int modelGetDlLayer(int modelPtr, int surfacePtr, int isTransparent);  // MANAGER 0x4021AA20

// Exact port of modelInitDispModelClass (RETAIL MANAGER 0x4021BA10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021AB28 -- no state bit-0 mirror, layer bits 0x4000/0x8200, +0x248 and more flag clears
// UPGRADED: lod_crossfade -- a solid model is marked new, so its first clip does not cross-fade from tier 2
// UPGRADED: mods -- modelInitDispModelClass is hookable
inline void modelInitDispModelClass(int32_t unusedPartition, int32_t dispClass, int32_t slot0Value, int32_t modelData,
                                    int32_t initByte) {
    AOM_MOD_HOOK(modelInitDispModelClass, unusedPartition, dispClass, slot0Value, modelData, initByte);
    ::manager::DispModelClass* const cls =
        ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<std::uint32_t>(dispClass));
    ::manager::NmoModelHeader* const model =
        ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<std::uint32_t>(modelData));

    const uint32_t packetInfoAddr = model->packetInfo;
    cls->model.addr = static_cast<uint32_t>(slot0Value);

    // Bits [23:9] of the 64-bit word at modelData+0x18 are a 15-bit counter, incremented in place;
    // `lui a0,0xff00` sign-extends, so [63:24] and [8:0] are preserved.
    {
        const uint64_t hdr = model->flags;
        const uint64_t ctr = ((hdr >> ::manager::kNmoModelLinkCountShift) + 1u) & ::manager::kNmoModelLinkCountMask;
        model->flags =
            (hdr & ~(static_cast<uint64_t>(::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift)) |
            (ctr << ::manager::kNmoModelLinkCountShift);
    }

    if (packetInfoAddr != 0) {
        const int32_t* packetInfo = ::kernel::ps2mem::ps2ptr<int32_t>(packetInfoAddr);
        cls->unused_meshPacket = static_cast<uint32_t>(packetInfo[0]);
        cls->unused_nodePackets = static_cast<uint32_t>(packetInfo[1]);
    } else {
        cls->unused_meshPacket = 0;
        cls->unused_nodePackets = 0;
    }

    const uint64_t tag0 = (static_cast<uint64_t>(cls->packet10[0].matrixPacket) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                          (::kernel::gsp1::DMA_NEXT << ::kernel::gsp1::DMATAG_ID_SHIFT) | 0xFull;
    cls->currentPacket.addr = static_cast<uint32_t>(dispClass + 0x10);
    cls->packet10[0].dmaTag = tag0;
    cls->packet10[0].vifStcycl = 0x01000101u;
    cls->packet10[0].vifUnpack = 0x6C0E03D8u;
    setLight(reinterpret_cast<uint8_t*>(cls->packet10[0].lightColor),
             reinterpret_cast<uint8_t*>(cls->packet10[0].lightVector));
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(cls->packet10[0].unused_unitMatrix));
    ::vu0::store(cls->packet10[0].shadingParams, ::vu0::VF00);
    ::vu0::store(cls->packet10[0].unused_vu1Vec997, ::vu0::VF00);
    {
        const float spec = *reinterpret_cast<float*>(getSpecularity());
        cls->packet10[0].shadingParams[1] = spec;
        cls->packet10[0].shadingParams[2] = spec;
        cls->packet10[0].vifNop2 = 0;
        cls->packet10[0].shadingParams[3] = 1.0f;
        cls->packet10[0].vifMscal = 0x14000008u;
        cls->packet10[0].vifNop0 = 0;
        cls->packet10[0].vifNop1 = 0;
    }

    const uint64_t tag1 = (static_cast<uint64_t>(cls->packet10[1].matrixPacket) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                          (::kernel::gsp1::DMA_NEXT << ::kernel::gsp1::DMATAG_ID_SHIFT) | 0xFull;
    cls->packet10[1].vifStcycl = 0x01000101u;
    cls->packet10[1].vifUnpack = 0x6C0E03D8u;
    cls->packet10[1].dmaTag = tag1;
    setLight(reinterpret_cast<uint8_t*>(cls->packet10[1].lightColor),
             reinterpret_cast<uint8_t*>(cls->packet10[1].lightVector));
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(cls->packet10[1].unused_unitMatrix));
    ::vu0::store(cls->packet10[1].shadingParams, ::vu0::VF00);
    ::vu0::store(cls->packet10[1].unused_vu1Vec997, ::vu0::VF00);
    {
        const float spec = *reinterpret_cast<float*>(getSpecularity());
        cls->packet10[1].shadingParams[3] = 1.0f;
        cls->packet10[1].shadingParams[1] = spec;
        cls->packet10[1].vifMscal = 0x14000008u;
        cls->packet10[1].vifNop2 = 0;
        cls->packet10[1].shadingParams[2] = spec;
        cls->packet10[1].vifNop0 = 0;
        cls->packet10[1].vifNop1 = 0;
    }

    cls->dispFlags &=
        ~(::manager::kDispModelLightCalc | ::manager::kDispModelUnlit | ::manager::kDispModelSinglePointLight);

    // Per sub-mesh (stride 0x120), fold two flag bits into the state word. The `andi 0xff` before
    // each `andi 1`, and `and v0,t0` with t0 == 1, cannot change the result.
    if (model->surfaceCount != 0) {
        uint32_t i = 0;
        int32_t off = 0;
        do {
            const ::manager::NmoSurface* const surf =
                ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(model->surfaces + static_cast<uint32_t>(off));
            uint64_t state = cls->dispFlags;
            const uint64_t lightCalcFlags = surf->flags;
            state = (state & ~::manager::kDispModelLightCalc) |
                    ((((state >> 1) | (lightCalcFlags >> ::manager::kNmoSurfaceLightCalcShift)) & 1ull) << 1);
            cls->dispFlags = state;
            const uint64_t unlitFlags = surf->flags;
            state = (state & ~::manager::kDispModelUnlit) |
                    ((((state >> 2) | (unlitFlags >> ::manager::kNmoSurfaceUnlitShift)) & 1ull) << 2);
            cls->dispFlags = state;
            ++i;
            off += 0x120;
        } while (i < model->surfaceCount);
    }

    cls->dlLayerMask = 0;
    if (model->surfaceCount != 0) {
        uint32_t j = 0;
        int32_t off = 0;
        do {
            const int32_t sub = static_cast<int32_t>(model->surfaces) + off;
            const ::manager::NmoSurface* const surf =
                ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(static_cast<uint32_t>(sub));
            int32_t layers = 0;
            for (int k = 0; k < 2; ++k) {
                const int layer = modelGetDlLayer(modelData, sub, k);
                layers = static_cast<int32_t>(cls->dlLayerMask) | (1 << (layer & 31));
                cls->dlLayerMask = static_cast<uint32_t>(layers);
            }
            const uint64_t f = surf->flags;
            if (((f >> 25) & 1ull) != 0) {
                cls->dlLayerMask = static_cast<uint32_t>(layers | 0x4000);
            } else if ((f & 0x2200ull) == 0x2200ull) {
                cls->dlLayerMask = static_cast<uint32_t>(layers | 0x8200);
            }
            ++j;
            off += 0x120;
        } while (j < model->surfaceCount);
    }

    // In the retail flag sense bits 4..7 of +0x260 are HIDDEN bits, so clearing them shows the model.
    reinterpret_cast<int8_t&>(cls->clipFlags) = static_cast<int8_t>(initByte);
    {
        uint64_t state = cls->dispFlags;
        state &= ~0x7F0ull;
        uint32_t word254 = cls->clipFlags;
        word254 = (word254 & ~(::manager::kDispModelClipLevelMask << ::manager::kDispModelClipLevelShift)) |
                  (2u << ::manager::kDispModelClipLevelShift);
        cls->clipFlags = word254;
        cls->scale = 1.0f;
        cls->clipFlags &= ~0x800u;
        reinterpret_cast<int32_t&>(cls->transparency) = 0;
        reinterpret_cast<int32_t&>(cls->fadeTransparency) = 0;
        reinterpret_cast<int32_t&>(cls->morphWeight) = 0;
        cls->dispFlags = state;
    }
    if (::kernel::platform::lodCrossfadeOn() && (model->flagsLo & 1) == 0)
        ::kernel::platform::lodXfadeNewModel(static_cast<std::uint32_t>(dispClass));
    for (int32_t i = 2; i >= 0; --i) {
        reinterpret_cast<int32_t&>(cls->lodDistances[i]) = 0;
    }

    // `lq`/`sq`: 16 bytes from modelData+0x20 to dispClass+0x270.
    {
        const int32_t* srcQ = reinterpret_cast<const int32_t*>(model->boundSphere);
        int32_t* dstQ = reinterpret_cast<int32_t*>(cls->unused_boundSphere);
        dstQ[0] = srcQ[0];
        dstQ[1] = srcQ[1];
        dstQ[2] = srcQ[2];
        dstQ[3] = srcQ[3];
    }
}

// Exact port of getModelDisplayLayerIndex (RETAIL MANAGER 0x4021B448)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021A5B8 -- flag bit 28: layer 30 (mode 1) / 16 (mode 2), flagged model
// UPGRADED: mods -- getModelDisplayLayerIndex is hookable
inline int32_t getModelDisplayLayerIndex(int32_t modelData, int32_t sub) {
    AOM_MOD_HOOK(getModelDisplayLayerIndex, modelData, sub);
    // The two .rodata tables, indexed by *(sub+0x40); retail 0x403258A0 / 0x403258B8, same values.
    static const int32_t kEntryA[6] = {40, 32, 34, 32, 38, 40};
    static const int32_t kEntryB[6] = {42, 32, 34, 32, 38, 40};

    const ::manager::NmoSurface* const surf =
        ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(static_cast<uint32_t>(sub));
    const uint64_t flags = surf->flags;
    const int32_t modelFlag =
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelData))->flagsLo) &
        1;

    if (((flags >> 12) & 1) != 0) {
        const int32_t mode = surf->layerMode;
        if (mode == 1)
            return 20;
        if (mode != 2)
            return 16;
        return 22;
    }

    if (((flags >> 5) & 1) != 0) {
        const int32_t idx = surf->layerTableIndex;
        return modelFlag != 0 ? kEntryA[idx] : kEntryB[idx];
    }

    // beql's delay slot ran: a1 = *(sub+0x1c).
    const int32_t mode = surf->layerMode;
    if (mode == 0) {
        if (modelFlag == 0)
            return ((flags >> 4) & 1) != 0 ? 26 : 24;
        return ((flags >> 4) & 1) != 0 ? 24 : 16;
    }
    if (mode == 1) {
        if (modelFlag == 0) {
            if (((flags >> 4) & 1) != 0)
                return 20;
            return ((flags >> 17) & 1) == 0 ? 16 : 28;
        }
        if (((flags >> 4) & 1) == 0)
            return 16;
        if (((flags >> 28) & 1) != 0)
            return 30;  // 4021b59c..ac
        if (((flags >> 17) & 1) != 0)
            return 26;
        if (((flags >> 20) & 7) != 0)
            return 20;
        return ((flags >> 27) & 1) == 0 ? 16 : 28;
    }
    if (mode != 2)
        return 16;
    if (modelFlag == 0)
        return ((flags >> 4) & 1) != 0 ? 22 : 18;
    if (((flags >> 4) & 1) == 0)
        return 16;
    if (((flags >> 28) & 1) != 0)
        return 16;                              // 4021b63c..4c bnel
    return ((flags >> 20) & 7) == 0 ? 18 : 22;  // movz
}

// Exact port of modelReInitialize (PREVIEW MANAGER 0x4021AF08)
// UPGRADED: mods -- modelReInitialize is hookable
inline int32_t modelReInitialize(int32_t unusedPartition, int32_t modelData) {
    AOM_MOD_HOOK(modelReInitialize, unusedPartition, modelData);
    ::manager::NmoModelHeader* const model =
        ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelData));
    int32_t* packetInfo = ::kernel::ps2mem::ps2ptr<int32_t>(model->packetInfo);  // 4021af34 lw t0,20(s1)
    // Update sub-mesh DMA packet pointers
    uint32_t subCount = model->surfaceCount;
    if (subCount != 0) {
        int32_t subBase = static_cast<int32_t>(model->surfaces);
        for (uint32_t i = 0; i < subCount; i++) {
            int32_t sub = subBase + i * 0x120;
            int64_t* pkt = ::kernel::ps2mem::ps2ptr<int64_t>(static_cast<uint32_t>(packetInfo[1]) + i * 0x40u);
            *pkt = (static_cast<int64_t>(sub + 0x60) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                   (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
            const ::manager::NmoSurface* const surf =
                ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(static_cast<uint32_t>(sub));
            if (((surf->flags << 7) >> 32 & 1) != 0 || (surf->flags & 0x2200) == 0x2200) {
                *(pkt + 4) = (static_cast<int64_t>(sub + 0xc0) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                             (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
            }
        }
    }
    // Update mesh packet pointers
    uint32_t meshCount = model->subGeometryCount;
    ::manager::NmoSubGeometry* meshArray =
        ::kernel::ps2mem::ps2ptr<::manager::NmoSubGeometry>(model->subGeometries);  // 4021afcc lw s0,96(s1)
    int64_t* meshPkt = ::kernel::ps2mem::ps2ptr<int64_t>(static_cast<uint32_t>(*packetInfo));
    for (uint32_t i = 0; i < meshCount; i++) {
        int32_t sub = static_cast<int32_t>(model->surfaces) + meshArray[i].surfaceIndex * 0x120;
        *meshPkt = (static_cast<int64_t>(sub + 0x60) << ::kernel::gsp1::DMATAG_ADDR_SHIFT) |
                   (::kernel::gsp1::DMA_CALL << ::kernel::gsp1::DMATAG_ID_SHIFT);
        meshPkt[2] = static_cast<int64_t>(meshArray[i].byteSize >> 4) |
                     (::kernel::gsp1::DMA_REF << ::kernel::gsp1::DMATAG_ID_SHIFT) |
                     (static_cast<int64_t>(meshArray[i].stripData) << ::kernel::gsp1::DMATAG_ADDR_SHIFT);
        int32_t vifTag = getModelDisplayLayerIndex(modelData, sub);  // 4006b030 (a0=modelData, a1=sub)
        *reinterpret_cast<int32_t*>(meshPkt + 3) =
            vifTag | (::kernel::gsp1::VIF_MSCAL << ::kernel::gsp1::VIFCODE_CMD_SHIFT);
        meshArray[i].dmaChain = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(meshPkt));
        meshPkt += 6;
    }
    // Re-resolve texture refs
    uint32_t groupCount = model->groupCount;
    if (groupCount != 0) {
        int32_t groupBase = static_cast<int32_t>(model->groups);
        for (uint32_t i = 0; i < groupCount; i++) {
            ::manager::NmoGroup* const group = ::kernel::ps2mem::ps2ptr<::manager::NmoGroup>(
                static_cast<uint32_t>(groupBase + static_cast<int32_t>(i * 0x20)));
            int32_t texRef = group->texture;
            group->texture = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::TexObject>(
                    ::kernel::ps2mem::ps2ptr<::manager::TexListDef>(static_cast<std::uint32_t>(texRef))->texture)
                    ->word28);
        }
    }
    return 1;
}

}  // namespace manager
extern "C" std::uint32_t aomcc_lineObject_execCreate(std::uint32_t ps2CodeWord,
                                                     std::int32_t typeIndex);  // link/link_bridges.h
namespace manager {

// Exact port of lineObjectInit (PREVIEW MANAGER 0x4021A528)
// UPGRADED: mods -- lineObjectInit is hookable
//   Table 0x4030FB40 = sect6 + 0x60C0 (26 static .text words); results 0x4031BFF0 = sect13 + 0xDF0.
//   Tail call isysInitGroup (R_MIPS_26 name) with a0 = sect13 + 0xE58 = 0x4031C058.
void lineObjectInit() {
    AOM_MOD_HOOK(lineObjectInit);
    for (int32_t i = 0; i < 26; i++) {
        const std::uint32_t word = lineObjectCreateTable()[i];
        if (word != 0) {
            lineObjectTypeTable()[static_cast<std::uint32_t>(i)] = aomcc_lineObject_execCreate(word, i & 1);
        }
    }

    ::kernel::isysInitGroup(static_cast<std::int32_t>(cell::manager::lineObjectGroup));
}

// Exact port of modelGetDlLayer (RETAIL MANAGER 0x4021B8F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021AA20 -- class flag at +0x38, layers 10/12/13/16/17/18, bit 6 -> 22
// UPGRADED: mods -- modelGetDlLayer is hookable
inline int modelGetDlLayer(int modelPtr, int surfacePtr, int isTransparent) {
    AOM_MOD_HOOK(modelGetDlLayer, modelPtr, surfacePtr, isTransparent);
    uint32_t dlFlag = 0;
    const uint32_t meshClass =
        ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelPtr))->data;
    if (meshClass != 0) {
        dlFlag = ::kernel::ps2mem::ps2ptr<::manager::NmoModelData>(meshClass)->dlClassFlag;
    }
    uint64_t flags = ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(static_cast<uint32_t>(surfacePtr))->flags;
    if ((flags & 0x1020000) != 0)
        return 8;
    if ((flags >> 23) & 1)
        return 10;
    if ((flags >> 25) & 1)
        return 16;
    if ((flags >> 9) & 1)
        return 17;
    if ((flags >> 10) & 1) {
        if ((flags >> 8) & 1 || isTransparent)
            return 13;
        return 12;
    }
    if ((flags >> 14) & 1)
        return 1;
    if ((flags >> 6) & 1)
        return 22;
    if ((flags >> 15) & 1)
        return 18;
    if ((flags >> 8) & 1 || isTransparent) {
        return (dlFlag ^ 1) != 0 ? 3 : 6;
    }
    return (dlFlag ^ 1) != 0 ? 2 : 5;
}

}  // namespace manager
