#include "../../manager/geometry/layout_class_struct.h"
namespace gamecore {

// Area-54 cell center (preview YattsukeGetSeamlessAreaCenter 0x401882a0): X=-((4)*600-2700)=300,
// Z=(5)*600-2700=300.  Constants are the layout's grid (findings §3, PINE-verified), not guessed.
static constexpr float kF4AreaCenterX = 300.0f;
static constexpr float kF4AreaCenterZ = 300.0f;

struct TerrainLodEntry {
    uint32_t lc;
    int chipX;
    int chipZ;
};
static std::vector<TerrainLodEntry> g_terrainLod;

static uint32_t g_skyLayoutObj = 0;

static inline int aomChipFromWorld(float w) {
    return static_cast<int>((-w - (-3000.0f)) / 100.0f);
}

// ============================================================================
// updateTerrainLodByPos (host, PHASE D): per-frame visibility cull, called from gameLoopCameraAndFade.
void updateTerrainLodByPos() {
    if (g_terrainLod.empty())
        return;

    // Focus chip = the player's spawn chip when seated, else the F4 shrine-area center.
    extern float g_playerSpawnWorld[3];
    extern int32_t g_playerSpawnSet;
    int focusX, focusZ;
    if (g_playerSpawnSet) {
        focusX = aomChipFromWorld(g_playerSpawnWorld[0]);  // negated-frame world X -> chip
        focusZ = aomChipFromWorld(g_playerSpawnWorld[2]);
    } else {
        focusX = aomChipFromWorld(-kF4AreaCenterX);
        focusZ = aomChipFromWorld(-kF4AreaCenterZ);
    }
    // Radius in chips (Chebyshev); the F4 terrain spans ~2 chips, so nothing is culled yet.
    const int radius = 6;

    int vis = 0, hid = 0;
    auto& gs = ::manager::getGsMeshBackend();
    for (const TerrainLodEntry& e : g_terrainLod) {
        int dx = e.chipX - focusX;
        if (dx < 0)
            dx = -dx;
        int dz = e.chipZ - focusZ;
        if (dz < 0)
            dz = -dz;
        const bool visible = (dx <= radius) && (dz <= radius);
        gs.setLayoutObjVisible(e.lc, visible);
        if (visible)
            ++vis;
        else
            ++hid;
    }
    static const bool s_diag = AOM_DBG_ON(DiagSchar);
    if (s_diag) {
        static int s_n = 0;
        if ((s_n++ % 60) == 0)
            SDL_Log("[terrain-lod] focus chip (%d,%d) radius=%d -> %d visible / %d hidden (of %zu placed)", focusX,
                    focusZ, radius, vis, hid, g_terrainLod.size());
    }
}

void updateSkyboxFollow(float ex, float ey, float ez) {
    if (g_skyLayoutObj == 0)
        return;
    ::manager::LayoutClass* const lcA =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(g_skyLayoutObj));
    const uint32_t marr = lcA->nodeMatrices4.addr;  // lc+0x15c = node WORLD-matrix array
    if (marr == 0)
        return;
    uint32_t nc = static_cast<std::uint16_t>(lcA->nbNodes);  // node count (same field create sized)
    if (nc == 0 || nc > 0x400)
        nc = 1;
    for (uint32_t n = 0; n < nc; ++n) {
        float* wm = reinterpret_cast<float*>(static_cast<uintptr_t>(marr + n * 0x40));
        wm[12] = ex;
        wm[13] = ey;
        wm[14] = ez;
    }
}
}  // namespace gamecore
