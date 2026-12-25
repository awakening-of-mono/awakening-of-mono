#pragma once

#include <cstdint>

namespace manager {
namespace vu1 {

// VU1 microcode identifiers
enum class Vu1Program : uint32_t {
    kMesh = 0,
    kParticle = 1,
    kSkin = 2,
    kSkinDissolve = 3,
    kSkinShadowVolume = 4,
    kSolid = 5,
    kSolidDissolve = 6,
    kSolidPointlight = 7,
    kSolidWater = 8,
    kSolidWaterRefract = 9,
    kCollision = 10,
    kCount = 11,
};

// Sizes in bytes
constexpr uint32_t kVu1ProgramSizes[] = {
    12224,  // kMesh
    9504,   // kParticle
    15424,  // kSkin
    11168,  // kSkinDissolve
    4800,   // kSkinShadowVolume
    13504,  // kSolid
    9712,   // kSolidDissolve
    11408,  // kSolidPointlight
    5552,   // kSolidWater
    4720,   // kSolidWaterRefract (partial)
    0,      // kCollision (beyond binary)
};

}  // namespace vu1
}  // namespace manager
