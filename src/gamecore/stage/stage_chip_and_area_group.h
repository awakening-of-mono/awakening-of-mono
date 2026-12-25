#pragma once

#include <cstdint>
#include "stage.h"
#include "../../kernel/kernel.h"

namespace gamecore {

extern std::int32_t& stageChipCountX;
extern std::int32_t& stageChipCountZ;

// Exact port of getChipNo (PREVIEW GAMECORE 0x40121408):
// UPGRADED: mods -- getChipNo is hookable
inline int getChipNo(int x, int y) {
    AOM_MOD_HOOK(getChipNo, x, y);
    if (x < 0)
        return -1;
    int width = stageChipCountX;
    if (x >= width)
        return -1;
    if (y < 0)
        return -1;
    int height = stageChipCountZ;
    int chipIndex = y * width + x;
    if (y >= height)
        return -1;
    return chipIndex;
}

// Exact port of getCameraPosOnMap (PREVIEW GAMECORE 0x40120F50)
// UPGRADED: mods -- getCameraPosOnMap is hookable
inline void getCameraPosOnMap(float* outX, float* outY) {
    AOM_MOD_HOOK(getCameraPosOnMap, outX, outY);
    const float camX = gcGlobal()->cameraPos[0];  // 40120f60
    const int32_t mi0 = ::stageOriginCellX();  // 40120f64
    const float mf0 = ::stageOriginWorldX();  // 40120f6c
    *outX = ::vu0::ps2_div((-camX * static_cast<float>(mi0)), mf0);

    const float camZ = gcGlobal()->cameraPos[2];  // 40120f88
    const int32_t mi1 = ::stageOriginCellZ();  // 40120f8c
    const float mf1 = ::stageOriginWorldZ();  // 40120f94
    *outY = ::vu0::ps2_div((-camZ * static_cast<float>(mi1)), mf1);
}

// Exact port of getAreaSize (PREVIEW GAMECORE 0x40120AB0), all seven words:
// UPGRADED: mods -- getAreaSize is hookable
inline float getAreaSize() {
    AOM_MOD_HOOK(getAreaSize);
    return ::stageChipSizeX() * static_cast<float>(::stageAreaCellsX());
}

// Exact port of GetLoadAreaGroupData (PREVIEW GAMECORE 0x401211C0).
// UPGRADED: mods -- GetLoadAreaGroupData is hookable

inline std::uint32_t GetLoadAreaGroupData() {
    AOM_MOD_HOOK(GetLoadAreaGroupData);
    return g_loadAreaGroupDataHead;  // the cell 0x402097B8 (link_globals.cpp)
}

// Exact port of CreateLoadAreaGroupData (PREVIEW GAMECORE 0x401211D0)
// UPGRADED: mods -- CreateLoadAreaGroupData is hookable
inline void CreateLoadAreaGroupData() {
    AOM_MOD_HOOK(CreateLoadAreaGroupData);
    auto* node = reinterpret_cast<LoadAreaGroupData*>(::kernel::iosMallocAlign(::kernel::rootPtn, 0x24, 0x10));
    const std::uint32_t nodeAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node));

    node->cellZ = -1;
    node->rectElem = 0;
    node->cellX = -1;
    node->highModelDispDist = 0;
    node->middleModelDispDist = 0;
    node->next = g_loadAreaGroupDataHead;
    g_loadAreaGroupDataHead = nodeAddr;  // 0x4012121C sw v1,0(a1)
}

}  // namespace gamecore

#include "seamless_stage.h"
// === end transitional wrapper ===
