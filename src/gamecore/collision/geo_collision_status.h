#pragma once
#include <cstring>
#include "../script/walk_table_dispatch_state.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
std::int32_t charrootdyn_detectCharClimbableWall(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
                                                 std::uint8_t*, const void*, int, const void*, const void*,
                                                 std::int32_t*);
}
namespace manager {
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
}
namespace gamecore {
bool IsGeoColStatus(uint64_t geo, uint64_t mask, uint64_t expected);
}

// Exact port of checkGeoCollisionStatus (RETAIL GAMECORE 0x4018EDD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40183878 -- writes two output geometry pointers and returns a bit set (4 climbable wall, 2 grip surface, 1 other)
// UPGRADED: mods -- checkGeoCollisionStatus is hookable
inline uint32_t checkGeoCollisionStatus(::manager::GeometryPointer* outWall, ::manager::GeometryPointer* outGrip,
                                        ::manager::GeometryPointer* geo, uintptr_t ccRaw, int64_t probeWall) {
    AOM_MOD_HOOK(checkGeoCollisionStatus, outWall, outGrip, geo, ccRaw, probeWall);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    uint8_t pos[16];  // sp+0
    static thread_local const std::uintptr_t s_wall = ::kernel::ps2mem::createPartition(160, 0x10);
    uint8_t* const wall = reinterpret_cast<uint8_t*>(s_wall);  // sp+16
    uint32_t bits = 0;                                         // s3

    ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(pos), geo);

    if (probeWall != 0) {
        const std::uint32_t kNear = 0x3f0ccccc;  // f20 = 0.55
        const std::int32_t found = ::manager::charrootdyn_detectCharClimbableWall(
            0x3fa66666u,  // f12 = 1.3
            kNear,        // f13
            0x3f000000u,  // f14 = 0.5
            0,            // f15
            wall, geo, 1, pos, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(cc->layout.posPtr.addr)),
            &cc->collisionFinderCount);
        if (found != 0) {
            float nearF;
            std::memcpy(&nearF, &kNear, sizeof(nearF));
            if (reinterpret_cast<::manager::EdgeSearchResult*>(wall)->edgeHeight < nearF) {
                const uint64_t hit = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(
                    &reinterpret_cast<::manager::EdgeSearchResult*>(wall)->geometryPointer));
                if (!::gamecore::IsGeoColStatus(hit, ::manager::kCollisionAttrActionMask,
                                                ::manager::kCollisionActEdgeNoHang) &&
                    !::gamecore::IsGeoColStatus(hit, 0xFE00ULL << 38, 0x9E00ULL << 38)) {
                    ::manager::CopyGeometryPointer(
                        outWall, &reinterpret_cast<::manager::EdgeSearchResult*>(wall)->geometryPointer);
                    bits = 4;
                }
            }
        }
    }

    const uint64_t g = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(geo));
    const bool hasStatus2 = ::gamecore::IsGeoColStatus(g, 2, 2);
    const bool hasStatus4 = ::gamecore::IsGeoColStatus(g, 4, 4);
    const bool hasStatus1 = ::gamecore::IsGeoColStatus(g, 1, 1);
    if (!hasStatus2 && (hasStatus4 || hasStatus1)) {
        ::manager::CopyGeometryPointer(outGrip, geo);
        bits |= 2;
    } else {
        bits |= 1;
    }
    return bits;
}
