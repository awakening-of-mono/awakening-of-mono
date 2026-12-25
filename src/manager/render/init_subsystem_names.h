#pragma once
// Exact port of initSubsystemNames (PREVIEW MANAGER 0x40215988)
// Name invented: not in the binary

#include <cstdint>
#include <cstring>

namespace manager {

void rotLightVector(int32_t lightIndex, const float* anglesHPB);

void InitStageLightColMan(uint8_t* anglesHPB, const float* colourQuad, int32_t index);

constexpr uintptr_t kLightCol0 = cell::manager::lightCol0;    // light 0 colour quad
constexpr uintptr_t kLightCol1 = cell::manager::lightCol1;    // light 1 colour quad
constexpr uintptr_t kLightCol2 = cell::manager::lightCol2;    // light 2 colour quad
constexpr uintptr_t kLightAmb = cell::manager::lightAmb;     // ambient default quad
constexpr uintptr_t kLightEnable = cell::manager::lightEnable;  // four enable words

constexpr uintptr_t kSrcHpb0 = cell::manager::lightSrcHpb0;    // light 0 HPB angles
constexpr uintptr_t kSrcHpb1 = cell::manager::lightSrcHpb1;    // light 1 HPB angles
constexpr uintptr_t kSrcHpb2 = cell::manager::lightSrcHpb2;    // light 2 HPB angles
constexpr uintptr_t kSrcCol0 = cell::manager::lightSrcCol0;    // light 0 colour quad
constexpr uintptr_t kSrcCol1 = cell::manager::lightSrcCol1;    // light 1 colour quad
constexpr uintptr_t kSrcCol2 = cell::manager::lightSrcCol2;    // light 2 colour quad
constexpr uintptr_t kSrcAmbW = cell::manager::lightSrcAmbW;    // ambient quad, w lane only
constexpr uintptr_t kSrcEnable = cell::manager::lightSrcEnable;  // four enable INT words

extern float& ambientColorR;  // 0x4030F6C0
extern float& ambientColorG;  // 0x4030F6C4
extern float& ambientColorB;  // 0x4030F6C8

inline void initSubsystemNames() {
    rotLightVector(0, reinterpret_cast<const float*>(kSrcHpb0));
    rotLightVector(1, reinterpret_cast<const float*>(kSrcHpb1));
    rotLightVector(2, reinterpret_cast<const float*>(kSrcHpb2));

    std::memcpy(reinterpret_cast<void*>(kLightCol0), reinterpret_cast<const void*>(kSrcCol0), 16);
    std::memcpy(reinterpret_cast<void*>(kLightCol1), reinterpret_cast<const void*>(kSrcCol1), 16);
    std::memcpy(reinterpret_cast<void*>(kLightCol2), reinterpret_cast<const void*>(kSrcCol2), 16);

    // Gather ambient quad: RGB from named globals, w lane from window.
    {
        std::uint32_t amb[4];
        std::memcpy(&amb[0], &ambientColorR, 4);
        std::memcpy(&amb[1], &ambientColorG, 4);
        std::memcpy(&amb[2], &ambientColorB, 4);
        std::memcpy(&amb[3], reinterpret_cast<const void*>(kSrcAmbW), 4);
        std::memcpy(reinterpret_cast<void*>(kLightAmb), amb, 16);
    }

    // Copy enable flags for each light.
    {
        int32_t* const dst = reinterpret_cast<int32_t*>(kLightEnable);
        const int32_t* const src = reinterpret_cast<const int32_t*>(kSrcEnable);
        for (int32_t i = 0; i < 4; i++) {
            dst[i] = src[i];
        }
    }

    InitStageLightColMan(reinterpret_cast<uint8_t*>(kSrcHpb0), reinterpret_cast<const float*>(kLightAmb), 3);

    for (int32_t i = 0; i < 3; i++) {
        if (i == 1) {
            InitStageLightColMan(reinterpret_cast<uint8_t*>(kSrcHpb1), reinterpret_cast<const float*>(kLightCol1), 1);
        } else if (i < 2) {
            if (i == 0) {
                InitStageLightColMan(reinterpret_cast<uint8_t*>(kSrcHpb0), reinterpret_cast<const float*>(kLightCol0),
                                     0);
            }
        } else if (i == 2) {
            InitStageLightColMan(reinterpret_cast<uint8_t*>(kSrcHpb2), reinterpret_cast<const float*>(kLightCol2), 2);
        }
    }
}

}  // namespace manager
