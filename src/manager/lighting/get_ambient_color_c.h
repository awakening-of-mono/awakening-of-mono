#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../../kernel/math/libm.h"             // kernel::floorf (KERNEL 0x40032420)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"
#include "../tex/nto_header_struct.h"

// Canonical isysGroup* tree iterators; their bodies are in main.cpp's unit (isys_backend.h).
namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);    // 0x40019690
int32_t isysGroupForNext(int32_t prevObjPtr);  // 0x40019C50
void isysGroupForExit(int32_t objPtr);         // 0x40019D38
}

namespace gamecore {
void getStageIDWithOffset(float* pos, int* outBlockX, int* outBlockZ, float* outFracX, float* outFracZ);
}

namespace manager {

int* GetAmbientLightObjGroup();
int GetAmbientLightClass(int objPtr);

// Global data: default RGBA value when tile not found
extern float& ambientColorR;  // Default R
extern float& ambientColorG;  // Default G
extern float& ambientColorB;  // Default B

// Global data: bilinear filter offsets (4 sample points in a 2x2 grid)
extern float ambientSampleOffsets[8];  // Sample offset table (8 floats: 4 pairs of (u,v) offsets)

// Exact port of getAmbientColorC (PREVIEW MANAGER 0x40215e18):
// UPGRADED: mods -- getAmbientColorC is hookable
int getAmbientColorC(uint8_t* outColor, float* pos) {
    AOM_MOD_HOOK(getAmbientColorC, outColor, pos);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;
    float* const out = reinterpret_cast<float*>(outColor);
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 0.0f;

    int tileX, tileY;
    float fracU, fracV;
    int tileDataPtr = 0;
    int sampledTile = 0;

    // Get texture tile tree root (int* handle -> PS2 tree handle in the 1:1 model)
    uint32_t tileTree = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetAmbientLightObjGroup()));

    ::gamecore::getStageIDWithOffset(pos, &tileX, &tileY, &fracU, &fracV);

    // Search for tile (tileX, tileY) in the spatial tree
    for (std::int32_t node = ::kernel::isysGroupForFirst(tileTree); node != 0;
         node = ::kernel::isysGroupForNext(node)) {
        int nodeData = static_cast<int>(node);  // 40065ed4 lw s1,0(s0): folded into the host iterator
        sampledTile = nodeData;                 // s1: 40065f14 exits the last object walked, match or not
        // GetAmbientLightClass's class address reinterpreted as int* (1:1 model).
        int* tileDesc = ::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(GetAmbientLightClass(nodeData)));

        // Check if this node matches our tile coordinates
        if (tileDesc[1] == tileX && tileDesc[2] == tileY) {
            tileDataPtr = static_cast<int>(ps2ptr<TexObject>(static_cast<uint32_t>(*tileDesc))->ntoHeader);
            break;
        }
    }

    // Release tree node if we found one
    if (sampledTile != 0) {
        ::kernel::isysGroupForExit(sampledTile);
    }

    // If tile not found, use default color
    if (tileDataPtr == 0) {
        out[0] = ambientColorR * 128.0f;
        out[1] = ambientColorG * 128.0f;
        out[2] = ambientColorB * 128.0f;
        out[3] = 128.0f;
        return 0;
    }

    // Extract tile properties from tile header
    const NtoHeader* const tile = ps2ptr<NtoHeader>(static_cast<uint32_t>(tileDataPtr));
    uint32_t tileFormat = tile->format;
    float texWidth = static_cast<float>(1 << ((tileFormat >> ::manager::kNtoFormatLog2WidthShift) &
                                              ::manager::kNtoFormatLog2SizeMask));  // Width = 2^width_exp
    float texHeight = static_cast<float>(1 << ((tileFormat >> ::manager::kNtoFormatLog2HeightShift) &
                                               ::manager::kNtoFormatLog2SizeMask));  // Height = 2^height_exp

    // Convert fractional UV to texel coordinates
    int32_t texelU = static_cast<int32_t>(texWidth * fracU);
    int32_t texelV = static_cast<int32_t>(texHeight * fracV);

    // Get base texel color at (texelU, texelV)
    uint16_t tileFlags = tile->log2WidthBits;
    int clutWidthShift = (tileFlags & ::manager::kNtoFormatLog2SizeMask) - 1;
    uint8_t* baseTexelAddr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
        tileDataPtr + (texelU >> 1) + (texelV << clutWidthShift) + static_cast<int>(tile->pixelOffset)));

    // Read 4-bit indexed texel (2 texels per byte)
    uint32_t clutIndex;
    if ((texelU & 1) == 0) {
        clutIndex = *baseTexelAddr & 0xf;
    } else {
        clutIndex = static_cast<uint32_t>(*baseTexelAddr >> 4);
    }

    // The palette is one more indirection: *(*(tile+0xc)+0xc) (0x40065FE8 / 0x40065FFC).
    uint8_t* clutEntry =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ps2ptr<TexClutRecord>(tile->clutRecord)->clutPixels));
    uint8_t* colorData = clutEntry + (clutIndex * 4);
    uint8_t baseR = colorData[0];
    uint8_t baseG = colorData[1];
    uint8_t baseB = colorData[2];
    uint8_t baseA = colorData[3];

    // Bilinear filtering: sample 4 texels and blend
    float* sampleOffsets = ambientSampleOffsets;  // array of 8 floats (4 UV offset pairs)
    vec4f accumColor = load(outColor);            // Start with zero (already initialized)
    bool sampled = false;                         // sp+0x40

    for (int sample = 0; sample < 4; sample++) {
        // Get sample offset
        float offsetU = sampleOffsets[sample * 2 + 0];
        float offsetV = sampleOffsets[sample * 2 + 1];

        // Compute sample position
        float sampleU = texWidth * fracU + offsetU;
        float sampleV = texHeight * fracV + offsetV;
        int32_t sampleTexelU = static_cast<int32_t>(::kernel::floorf(sampleU));
        int32_t sampleTexelV = static_cast<int32_t>(::kernel::floorf(sampleV));

        // Compute bilinear weights
        float fracSampleU = static_cast<float>(sampleTexelU) + 0.5f - texWidth * fracU;
        float weightU = (fracSampleU < 0.0f) ? (fracSampleU + 1.0f) : (1.0f - fracSampleU);

        float fracSampleV = static_cast<float>(sampleTexelV) + 0.5f - texHeight * fracV;
        float weightV = (fracSampleV < 0.0f) ? (fracSampleV + 1.0f) : (1.0f - fracSampleV);

        // Check if this sample is the base texel
        uint8_t sampleR, sampleG, sampleB, sampleA;
        if (sampleTexelU == texelU && sampleTexelV == texelV) {
            // Use base color
            sampleR = baseR;
            sampleG = baseG;
            sampleB = baseB;
            sampleA = baseA;
        } else {
            // Handle tile boundary wrapping
            int lookupTileX = tileX;
            int lookupTileY = tileY;
            int neighborTileData = tileDataPtr;

            // Check if U coordinate wraps
            if (sampleTexelU < 0) {
                // Wrap to left neighbor tile
                sampleTexelU += (1 << (tileFlags & ::manager::kNtoFormatLog2SizeMask));
                lookupTileX = tileX - 1;
            } else if (texWidth <= static_cast<float>(sampleTexelU)) {
                // Wrap to right neighbor tile
                sampleTexelU -= (1 << (tileFlags & ::manager::kNtoFormatLog2SizeMask));
                lookupTileX = tileX + 1;
            }

            // Check if V coordinate wraps.  The upper bound is the WIDTH: 0x400661A0
            // `c.ole.s f22,f3` (f22 = width, f23 = height).
            if (sampleTexelV < 0) {
                // Wrap to top neighbor tile
                sampleTexelV +=
                    (1 << ((tileFormat >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask));
                lookupTileY = tileY - 1;
            } else if (texWidth <= static_cast<float>(sampleTexelV)) {
                // Wrap to bottom neighbor tile
                sampleTexelV -=
                    (1 << ((tileFormat >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask));
                lookupTileY = tileY + 1;
            }

            // Look up neighbor tile if we crossed a boundary
            if (lookupTileX != tileX || lookupTileY != tileY) {
                int neighborNode = 0;
                neighborTileData = 0;

                for (std::int32_t node = ::kernel::isysGroupForFirst(tileTree); node != 0;
                     node = ::kernel::isysGroupForNext(node)) {
                    neighborNode = static_cast<int>(node);  // 400661fc lw s2,0(s0): folded into the host iterator
                    int* tileDesc =
                        ::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(GetAmbientLightClass(neighborNode)));

                    if (tileDesc[1] == lookupTileX && tileDesc[2] == lookupTileY) {
                        neighborTileData =
                            static_cast<int>(ps2ptr<TexObject>(static_cast<uint32_t>(*tileDesc))->ntoHeader);
                        break;
                    }
                }

                if (neighborNode != 0) {
                    ::kernel::isysGroupForExit(neighborNode);
                }

                // If neighbor tile not found, skip this sample
                if (neighborTileData == 0) {
                    continue;
                }
            }

            // Sample texel from (possibly neighbor) tile
            const NtoHeader* const neighborTile = ps2ptr<NtoHeader>(static_cast<uint32_t>(neighborTileData));
            uint8_t* sampleTexelAddr = ps2ptr<uint8_t>(static_cast<uint32_t>(
                neighborTileData + (sampleTexelU >> 1) +
                (sampleTexelV << ((neighborTile->log2WidthBits & ::manager::kNtoFormatLog2SizeMask) - 1)) +
                static_cast<int>(neighborTile->pixelOffset)));

            // Read 4-bit indexed texel
            uint32_t sampleClutIndex;
            if ((sampleTexelU & 1) == 0) {
                sampleClutIndex = *sampleTexelAddr & 0xf;
            } else {
                sampleClutIndex = static_cast<uint32_t>(*sampleTexelAddr >> 4);
            }

            // Palette through the same double indirection (0x40066288 / 0x400662E8).
            uint8_t* sampleClutEntry = reinterpret_cast<uint8_t*>(
                static_cast<uintptr_t>(ps2ptr<TexClutRecord>(neighborTile->clutRecord)->clutPixels));
            uint8_t* sampleColorData = sampleClutEntry + (sampleClutIndex * 4);
            sampleR = sampleColorData[0];
            sampleG = sampleColorData[1];
            sampleB = sampleColorData[2];
            sampleA = sampleColorData[3];
        }

        // Accumulate weighted sample
        float weight = weightU * weightV;
        vec4f sampleColor = {static_cast<float>(sampleR), static_cast<float>(sampleG), static_cast<float>(sampleB),
                             static_cast<float>(sampleA)};
        sampleColor = vmul(sampleColor, qmtc2(weight));  // broadcast scalar weight to all lanes
        accumColor = vadd(accumColor, sampleColor);
        sampled = true;
    }

    // No sample landed (0x400663B8): the base texel colour, and the return is 0.
    if (!sampled) {
        const float base[4] = {static_cast<float>(baseR), static_cast<float>(baseG), static_cast<float>(baseB),
                               static_cast<float>(baseA)};
        std::memcpy(outColor, base, sizeof(base));
        return 0;
    }

    // Store final color
    store(outColor, accumColor);
    return 1;
}

}  // namespace manager
