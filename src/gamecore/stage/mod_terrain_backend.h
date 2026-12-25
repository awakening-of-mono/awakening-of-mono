#pragma once
// Mods: the world's streamed ground, the game side of the Lua `terrain`
// table; in main.cpp's unity build, after mod_arena_backend.h (whose helpers it uses).
// No ported body changes.
//
// The visible ground is a 60 x 60 grid of chips in two layers (0 near, 1 the middle ring), each chip one static NMO
// that sheetFileMapLoadCallback hands loadCdSeamlessStageFile as a run of bytes in the map stream. A replaced chip is
// served inside that call: its size is the mod model's, and the one sheetFileRead it makes copies the mod model in
// place of the disc's bytes (the callback then drains the record's own bytes, as it drains any it was not asked for).
// The game streams, draws and unloads it as its own. The ground's collision is not in the chips: it is each area's 16
// col_div16 pieces, their own stages. A replaced chip's collision is the mod group's layout object, placed while the
// chip's layer 0 is resident (its model hidden, transparency 1.0: the chip draws), and while it stands the game's own
// surfaces whose centre lies in the chip's square are out of the pieces' BSP leaves; they are put back before it goes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../manager/asset/nmo_loader.h"
#include "stage_layout_struct.h"

namespace manager {
extern int32_t objectManagerResourceInfo;  // link/link_globals.cpp
}

namespace gamecore {
namespace mod_terrain {

using ::kernel::platform::modhook::Frame;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;
namespace ma = ::gamecore::mod_arena;

constexpr int kMaxChips = 64;

struct Chip {
    std::string owner, mod, group, model, object;
    int x = 0, z = 0;
    unsigned layers = 3;  // bit 0 layer 0, bit 1 layer 1
    std::vector<std::uint8_t> nmo;
    int segment = -1;
    bool ready = false;   // its group's sheets are loaded: the chip is served from then on
    bool gone = false;    // restored: served no more; it stands until the game has streamed its model out
    bool kept = false;    // gone while its model was in, said in the log
    bool carves = false;  // its piece is solid and the game's ground under it is out
    bool stageRef = false;
    std::string failed;
    bool resident[2] = {false, false};
    int loads[2] = {0, 0}, unloads[2] = {0, 0};
    // the collision piece
    std::uint32_t def = 0, mem = 0, obj = 0;
    bool emptyCell = false;  // the cell has no record of the game's: the chip is added, not replaced
    int part = 0, placed = 0, removedSurfaces = 0;
    // the collision lists (bit i: list i) of the game's ground pieces carved under it; those its piece was filed in
    std::uint32_t groundLists = 0, joinedLists = 0;
};

constexpr int kMaxSets = 16;
// Past the grid a set has no cell to stream with: it stands while the stream's centre (the camera) is this near its
// square. HOST CHOICE: about the distance at which a chip's middle layer still streams.
constexpr float kPastGridReach = 400.0f;

// A whole arena set in the world: one layout object (model and collision) at a world place, standing while any cell
// it covers has either layer in the stream's ring; with `replace`, the game's chips there load as empty cells and their
// ground is carved. In the ring is read from the cell's state, not from the unload calls: an empty cell (path A) is
// unloaded by its own load task at once (removeGridTileObject, state 5) and stays in the ring.
struct Set {
    std::string owner, name, mod, group, model, object;
    float pos[3] = {0, 0, 0};
    float yaw = 0;
    bool replace = true;
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // its model's world bounds
    int x0 = 0, z0 = 0, x1 = -1, z1 = -1;        // the cells it covers inside the grid, inclusive (none: x1 < x0)
    int cx0 = 0, cz0 = 0, cx1 = 0, cz1 = 0;      // the cells it covers, the grid or not
    // per covered cell inside the grid: bits 0-1 layers 0-1 in the ring, bits 2-3 a load of the layer seen under the set
    std::vector<std::uint8_t> resident;
    int segment = -1;
    bool ready = false, gone = false, stageRef = false;
    bool carves = false;  // as a Chip's
    std::string failed;
    std::uint32_t def = 0, mem = 0, obj = 0;
    int part = 0, placed = 0, removed = 0, loads = 0, unloads = 0, hidden = 0, removedSurfaces = 0;
    std::uint32_t groundLists = 0, joinedLists = 0;  // as a Chip's
    bool inGrid() const { return x1 >= x0 && z1 >= z0; }
    bool covers(int x, int z) const { return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
    std::uint8_t& cell(int x, int z) { return resident[static_cast<std::size_t>((z - z0) * (x1 - x0 + 1) + (x - x0))]; }
    bool anyResident() const {
        for (std::uint8_t r : resident)
            if ((r & 3u) != 0)
                return true;
        return false;
    }
};

// A col_div16 piece's carved leaves, as they were: what puts its ground back.
struct Carved {
    std::int32_t obj = 0;
    std::uint32_t tree = 0;
    std::string path;
    struct Leaf {
        std::uint32_t at, ids, before, after;
        std::vector<std::uint16_t> was;
    };
    std::vector<Leaf> leaves;
};

struct Terrain {
    std::vector<std::string> watchers;  // mods that asked for every chip's load and unload in the log
    // deques: the fiber holds an entry over the frames its group loads in, while a mod adds another
    std::deque<Chip> chips;
    std::deque<Set> sets;
    std::vector<Carved> carved;
    std::vector<std::uint32_t> freeMem;          // the layout blocks of chips and sets that are gone
    std::map<std::string, std::uint32_t> names;  // a model's path in PS2 memory: an empty cell's file name
    Chip* window = nullptr;                      // the replaced chip loadCdSeamlessStageFile is loading
    bool inLoad = false;
    std::uint64_t readBuf = 0;
    std::int32_t readSize = 0;
    bool fiber = false;
    std::int32_t loadsSeen = 0, unloadsSeen = 0;
};
inline Terrain& terrain() {
    static Terrain t;
    return t;
}

inline Chip* chipAt(int x, int z, int layer) {
    for (Chip& c : terrain().chips)
        if (!c.gone && c.x == x && c.z == z && (c.layers & (1u << layer)) != 0)
            return &c;
    return nullptr;
}
inline Set* setAt(int x, int z) {
    for (Set& s : terrain().sets)
        if (!s.gone && s.ready && s.covers(x, z))
            return &s;
    return nullptr;
}
inline int gridWidth() {
    const int w = seamlessStageEnv()->chipGridWidth;
    return w > 0 ? w : 60;
}
inline int gridHeight() {
    const int h = seamlessStageEnv()->chipGridHeight;
    return h > 0 ? h : 60;
}
// The chip under a world point, as the stream's grid takes the camera (mod_arena streamCell).
inline void chipOf(float x, float z, int& cx, int& cz) {
    cx = static_cast<int>(std::floor((-x - ::stageOriginWorldX()) / ::stageChipSizeX()));
    cz = static_cast<int>(std::floor((-z - ::stageOriginWorldZ()) / ::stageChipSizeZ()));
}
// The chip's square: X and Z of every point whose chip it is.
inline void chipSquare(int cx, int cz, float sq[4]) {
    const float w = ::stageChipSizeX(), h = ::stageChipSizeZ();
    sq[0] = -(::stageOriginWorldX() + w * static_cast<float>(cx + 1));
    sq[1] = -(::stageOriginWorldX() + w * static_cast<float>(cx));
    sq[2] = -(::stageOriginWorldZ() + h * static_cast<float>(cz + 1));
    sq[3] = -(::stageOriginWorldZ() + h * static_cast<float>(cz));
}

// ------------------------------------------------ a model's figures, as the host draws it

struct Stats {
    std::size_t tris = 0, verts = 0, textures = 0;
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    bool ok = false;
};
// A relocated (loaded) model whose texture entries all point at mapped memory: a chip loaded before its area's
// texture set can hold a stale texture reference, which the decode would follow.
inline bool texturesMapped(const std::uint8_t* buf) {
    if (!::manager::nmoIsRelocatedXff(buf))
        return true;
    auto rd = [](std::uintptr_t a) {
        std::uint32_t v = 0;
        std::memcpy(&v, reinterpret_cast<const void*>(a), 4);
        return v;
    };
    const std::uint32_t hdr = rd(reinterpret_cast<std::uintptr_t>(buf) + 0x10u);
    if (!::kernel::ps2mem::isMapped(hdr, 0x68))
        return false;
    const std::uint32_t texPtr = rd(hdr + 0x40u), texCnt = rd(hdr + 0x44u);
    if (texCnt > 0x1000 || texPtr < 0x100000u)
        return true;
    if (!::kernel::ps2mem::isMapped(texPtr, 32u * texCnt))
        return false;
    for (std::uint32_t i = 0; i < texCnt; ++i) {
        const std::uint32_t te = texPtr + 32u * i, name = rd(te + 4u), res = rd(te + 0x10u);
        if (name >= 0x100000u && !::kernel::ps2mem::isMapped(name, 1))
            return false;
        if (res < 0x100000u)
            continue;
        if (!::kernel::ps2mem::isMapped(res, 0x24))
            return false;
        for (const std::uint32_t a : {rd(res + 0x20u), rd(res + 0x1cu)})
            if (a >= 0x100000u && !::kernel::ps2mem::isMapped(a, 0x18))
                return false;
    }
    return true;
}
inline Stats statsOf(const std::uint8_t* buf, std::size_t size) {
    Stats s;
    ::manager::NmoModel m;
    if (buf == nullptr || !texturesMapped(buf) || !::manager::loadNmo(buf, size, m))
        return s;
    s.ok = true;
    s.textures = m.textureNames.size();
    bool first = true;
    for (const ::manager::MeshSurface& srf : m.surfaces) {
        s.tris += srf.indices.size() / 3;
        s.verts += srf.vertices.size();
        for (const ::manager::MeshVertex& v : srf.vertices) {
            const float p[3] = {v.px, v.py, v.pz};
            for (int k = 0; k < 3; ++k) {
                s.lo[k] = first ? p[k] : std::min(s.lo[k], p[k]);
                s.hi[k] = first ? p[k] : std::max(s.hi[k], p[k]);
            }
            first = false;
        }
    }
    return s;
}

// ------------------------------------------------ the chip's load and unload

// loadCdSeamlessStageFile: a replaced chip's model in place of the disc's; every chip logged while a mod watches.
inline bool hookLoadChip(Frame& f) {
    using ::kernel::platform::modhook::load;
    Terrain& t = terrain();
    void* name = load<void*>(f.args[1]);
    const int x = static_cast<int>(f.args[4].i), z = static_cast<int>(f.args[5].i);
    const int layer = static_cast<int>(f.args[6].i);
    Chip* const c = (layer == 0 || layer == 1) ? chipAt(x, z, layer) : nullptr;
    const bool served = c != nullptr && c->ready;
    if (layer == 0 || layer == 1)
        for (Chip& o : t.chips)
            if (o.x == x && o.z == z)
                o.resident[layer] = false;  // whatever was in the cell is out of it
    Set* const set = (layer == 0 || layer == 1) ? setAt(x, z) : nullptr;
    if (set != nullptr) {
        set->cell(x, z) |= static_cast<std::uint8_t>(4u << layer);
        ++set->loads;
    }
    if (set != nullptr && set->replace && !served && name != nullptr) {
        // Under a replacing set the game's chip loads as an empty cell does (path A); the callback drains its bytes.
        ::kernel::platform::modhook::g_consume[::aom_mod_id::loadCdSeamlessStageFile] = 1;
        f.ret.i = static_cast<long long>(::gamecore::loadCdSeamlessStageFile(load<std::uint32_t*>(f.args[0]), nullptr,
                                                                             static_cast<std::uint32_t>(f.args[2].i), 0,
                                                                             x, z, static_cast<std::uint32_t>(layer)));
        ++set->hidden;
        ++t.loadsSeen;
        std::fprintf(stderr, "[mod-terrain] chip %d,%d layer %d hidden under set %s (the game's %s, %u bytes)\n", x, z,
                     layer, set->name.c_str(), static_cast<const char*>(name), static_cast<std::uint32_t>(f.args[3].i));
        return true;
    }
    if (set != nullptr && name == nullptr && !served)
        std::fprintf(stderr, "[mod-terrain] chip %d,%d layer %d loaded (an empty cell, under set %s)\n", x, z, layer,
                     set->name.c_str());
    if (name == nullptr) {
        // Path A: an empty cell (record kind 0, no file). A mod chip there is loaded through path B, as a cell with a
        // file is: its name a host copy of the model's path, its bytes the mod's (hookSheetRead).
        if (!served)
            return false;
        std::uint32_t& nameAddr = t.names[c->model];
        if (nameAddr == 0) {
            nameAddr = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(c->model.size() + 1, 0x10));
            std::memcpy(ps2ptr<char>(nameAddr), c->model.c_str(), c->model.size() + 1);
        }
        name = ps2ptr<char>(nameAddr);
        c->emptyCell = true;
    }
    if (!served && t.watchers.empty())
        return false;
    std::uint32_t size = static_cast<std::uint32_t>(f.args[3].i);
    const std::uint32_t discSize = size;
    if (served) {
        t.window = c;
        size = static_cast<std::uint32_t>(c->nmo.size());
    }
    t.inLoad = true;
    t.readBuf = 0;
    t.readSize = 0;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::loadCdSeamlessStageFile] = 1;
    const std::uint64_t r = ::gamecore::loadCdSeamlessStageFile(load<std::uint32_t*>(f.args[0]), name,
                                                                static_cast<std::uint32_t>(f.args[2].i), size, x, z,
                                                                static_cast<std::uint32_t>(layer));
    t.inLoad = false;
    t.window = nullptr;
    f.ret.i = static_cast<long long>(r);
    ++t.loadsSeen;
    if (served) {
        c->resident[layer] = r != 0;
        ++c->loads[layer];
    }
    const Stats s = statsOf(reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(t.readBuf)),
                            static_cast<std::size_t>(t.readSize));
    std::fprintf(stderr,
                 "[mod-terrain] chip %d,%d layer %d loaded%s: %s, %u bytes%s, %zu triangles, %zu vertices, bounds "
                 "(%.2f, %.2f, %.2f)..(%.2f, %.2f, %.2f), %zu textures%s\n",
                 x, z, layer, served ? (c->emptyCell && discSize == 0 ? " (mod, an empty cell)" : " (mod)") : "",
                 served ? (c->mod + "/" + c->group + " " + c->model).c_str() : static_cast<const char*>(name), size,
                 served && discSize != 0 ? (" in place of " + std::to_string(discSize)).c_str() : "", s.tris, s.verts,
                 s.lo[0], s.lo[1], s.lo[2], s.hi[0], s.hi[1], s.hi[2], s.textures, s.ok ? "" : " (not decoded)");
    return true;
}
// sheetFileRead inside a chip's load: the buffer it fills; a replaced chip's model copied in its place.
inline bool hookSheetRead(Frame& f) {
    Terrain& t = terrain();
    if (!t.inLoad)
        return false;
    t.readBuf = static_cast<std::uint64_t>(f.args[1].i);
    t.readSize = static_cast<std::int32_t>(f.args[2].i);
    if (t.window == nullptr)
        return false;
    const std::size_t n = std::min(static_cast<std::size_t>(std::max(t.readSize, 0)), t.window->nmo.size());
    std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(t.readBuf)), t.window->nmo.data(), n);
    return true;
}
// unloadCdSeamlessStageFile(cell, layer).
inline bool hookUnloadChip(Frame& f) {
    Terrain& t = terrain();
    const int cell = static_cast<int>(f.args[0].i), layer = static_cast<int>(f.args[1].i);
    if (cell < 0)
        return false;
    const int x = cell % gridWidth(), z = cell / gridWidth();
    Chip* c = nullptr;  // the one whose model it is, restored or not
    if (layer == 0 || layer == 1)
        for (Chip& o : t.chips)
            if (o.x == x && o.z == z && o.resident[layer])
                c = &o;
    ++t.unloadsSeen;
    if (Set* const s = (layer == 0 || layer == 1) ? setAt(x, z) : nullptr) {
        ++s->unloads;
        std::fprintf(stderr, "[mod-terrain] chip %d,%d layer %d unloaded (under set %s)\n", x, z, layer,
                     s->name.c_str());
    }
    if (c != nullptr) {
        c->resident[layer] = false;
        ++c->unloads[layer];
        std::fprintf(stderr, "[mod-terrain] chip %d,%d layer %d unloaded (mod)\n", x, z, layer);
    } else if (!t.watchers.empty()) {
        std::fprintf(stderr, "[mod-terrain] chip %d,%d layer %d unloaded\n", x, z, layer);
    }
    return false;
}

// ------------------------------------------------ the game's ground under a replaced chip

// The collision lists a collision entry (ColObjDef) files its object in: bit i for list i (ma::coliList).
inline std::uint32_t entryLists(std::uint32_t entry) {
    std::uint32_t m = 0;
    for (int i = 0; i < 16; ++i)
        m |= ps2ptr<const ::manager::ColObjDef>(entry)->groupEnable[i] != 0 ? 1u << i : 0u;
    return m;
}

// A piece's leaves as they were before its carve. A leaf that is not as the carve left it is a fresh load's: left alone.
inline void uncarvePiece(std::int32_t obj, std::uint32_t tree, const char* path) {
    std::vector<Carved>& all = terrain().carved;
    const auto it = std::find_if(all.begin(), all.end(), [&](const Carved& c) { return c.obj == obj; });
    if (it == all.end())
        return;
    if (it->tree == tree && it->path == path)
        for (auto l = it->leaves.rbegin(); l != it->leaves.rend(); ++l)
            if (mc::rd(l->at) == l->after) {
                std::memcpy(ps2ptr<std::uint16_t>(l->ids), l->was.data(), l->was.size() * sizeof(std::uint16_t));
                mc::wr(l->at, l->before);
            }
    all.erase(it);
}

// A col_div16 piece's surfaces whose centre lies in the square of a chip or set that stands, taken out of its BSP
// leaves (the U8U24 form every retail tree file has: leaf = count | first << 8 into u16 surface ids), and those of
// ones that stand no more put back. -> surfaces taken out.
inline int carvePiece(std::int32_t obj) {
    ::manager::LayoutClass* const lc = mc::lcOf(static_cast<std::uint32_t>(obj));
    if (lc == nullptr || lc->collisionData.addr == 0 || lc->posPtr.addr == 0)
        return 0;
    const std::uint32_t entry = lc->collisionEntry.addr;
    if (entry == 0)
        return 0;
    const std::uint32_t path = mc::rd(entry);
    if (path == 0 || !::kernel::ps2mem::isMapped(path, 10) ||
        std::strncmp(ps2ptr<const char>(path), "col_div16/", 10) != 0)
        return 0;
    const std::uint32_t hdrAddr = mc::rd(lc->collisionData.addr + 0x20u);
    const ::manager::CollisionDbHeader* const hdr = ps2ptr<const ::manager::CollisionDbHeader>(hdrAddr);
    const std::uint32_t tree = hdr->tree.addr;
    if (tree == 0 || hdr->groupCount != 1 || hdr->version < 3 || mc::rd(tree + 0x10u) != 0)
        return 0;
    const ::manager::CollisionDbGroup* const g = hdr->groups.get();
    if (g->compact == 0 || g->shortVertices == 0)
        return 0;
    uncarvePiece(obj, tree, ps2ptr<const char>(path));
    const float* const pos = ps2ptr<const float>(lc->posPtr.addr);
    const float* const off = g->compressInfo->vertexOffset;
    const float* const sc = g->compressInfo->vertexScale;
    const std::uint32_t verts = g->vertices.addr, surfs = g->surfaces.addr;
    const int ns = g->surfaceCount;
    // The surfaces to take out: centre in any replaced chip's square (the piece unrotated, at its position).
    std::vector<std::uint8_t> out(static_cast<std::size_t>(std::max(ns, 0)), 0);
    int marked = 0;
    // each square with the ground lists of the chip or set it is
    std::vector<std::pair<std::array<float, 4>, std::uint32_t*>> squares;
    for (Chip& c : terrain().chips)
        if (c.carves) {
            std::array<float, 4> q;
            chipSquare(c.x, c.z, q.data());
            squares.push_back({q, &c.groundLists});
        }
    for (Set& st : terrain().sets)
        if (st.carves) {
            std::array<float, 4> lo, hi;
            chipSquare(st.x1, st.z1, lo.data());
            chipSquare(st.x0, st.z0, hi.data());
            squares.push_back({{lo[0], hi[1], lo[2], hi[3]}, &st.groundLists});
        }
    const std::uint32_t lists = entryLists(entry);
    for (const auto& [sq, ground] : squares) {
        bool any = false;
        for (int s = 0; s < ns; ++s) {
            const std::uint16_t* const rec = ps2ptr<const std::uint16_t>(surfs + 0x14u * static_cast<std::uint32_t>(s));
            float cx = 0, cz = 0;
            for (int k = 0; k < 3; ++k) {
                const std::int16_t* const v = ps2ptr<const std::int16_t>(verts + 6u * rec[1 + k]);
                cx += v[0] / 32768.0f * sc[0] + off[0];
                cz += v[2] / 32768.0f * sc[2] + off[2];
            }
            cx = cx / 3.0f + pos[0];
            cz = cz / 3.0f + pos[2];
            if (cx >= sq[0] && cx < sq[1] && cz >= sq[2] && cz < sq[3]) {
                any = true;
                if (!out[s]) {
                    out[s] = 1;
                    ++marked;
                }
            }
        }
        if (any)
            *ground |= lists;
    }
    if (marked == 0)
        return 0;
    // Walk the tree from its root: every leaf keeps the surfaces not taken out, in order.
    const std::uint32_t leafIds = mc::rd(tree), leaves = mc::rd(tree + 4u), nodes = mc::rd(tree + 8u);
    const std::int32_t root = static_cast<std::int32_t>(mc::rd(tree + 0xCu));
    std::vector<std::uint32_t> stack{static_cast<std::uint32_t>(root)};
    std::vector<std::uint8_t> seenLeaf;
    Carved rec{obj, tree, ps2ptr<const char>(path), {}};
    int taken = 0, guard = 0;
    while (!stack.empty() && guard++ < 1 << 20) {
        const std::uint32_t n = stack.back();
        stack.pop_back();
        const std::uint32_t packed = mc::rd(nodes + 8u * n + 4u);
        const std::uint32_t kids[2] = {
            (packed >> ::manager::kCollisionNodeLoShift) & ::manager::kCollisionNodeChildMask,
            (packed >> ::manager::kCollisionNodeHiShift) & ::manager::kCollisionNodeChildMask};
        const bool leafKid[2] = {((packed >> ::manager::kCollisionNodeLoLeafShift) & 1u) != 0,
                                 ((packed >> 31) & 1u) != 0};
        for (int k = 0; k < 2; ++k) {
            if (!leafKid[k]) {
                stack.push_back(kids[k]);
                continue;
            }
            if (kids[k] >= seenLeaf.size())
                seenLeaf.resize(kids[k] + 1, 0);
            if (seenLeaf[kids[k]])
                continue;
            seenLeaf[kids[k]] = 1;
            const std::uint32_t la = leaves + 4u * kids[k];
            const std::uint32_t w = mc::rd(la);
            const std::uint32_t cnt = w & 0xFFu, first = w >> 8;
            std::uint16_t* const ids = ps2ptr<std::uint16_t>(leafIds + 2u * first);
            const std::vector<std::uint16_t> was(ids, ids + cnt);
            std::uint32_t keep = 0;
            for (std::uint32_t i = 0; i < cnt; ++i)
                if (ids[i] < out.size() && out[ids[i]])
                    ++taken;
                else
                    ids[keep++] = ids[i];
            if (keep != cnt) {
                mc::wr(la, keep | (first << 8));
                rec.leaves.push_back({la, leafIds + 2u * first, w, keep | (first << 8), was});
            }
        }
    }
    terrain().carved.push_back(std::move(rec));
    std::fprintf(stderr,
                 "[mod-terrain] %s at (%.1f, %.1f, %.1f): %d of %d surfaces under replaced chips taken out (%d "
                 "leaf references)\n",
                 ps2ptr<const char>(path), pos[0], pos[1], pos[2], marked, ns, taken);
    for (Chip& c : terrain().chips)
        if (c.carves)
            c.removedSurfaces += marked;
    for (Set& st : terrain().sets)
        if (st.carves)
            st.removedSurfaces += marked;
    return marked;
}
// EntryObjectManagerCollisionGroup: the body, then a ground piece is carved.
inline bool hookCollisionEntry(Frame& f) {
    ::kernel::platform::modhook::g_consume[::aom_mod_id::EntryObjectManagerCollisionGroup] = 1;
    const std::int32_t obj = static_cast<std::int32_t>(f.args[0].i);
    ::manager::EntryObjectManagerCollisionGroup(obj, static_cast<std::int32_t>(f.args[1].i));
    carvePiece(obj);
    return true;
}
// The pieces already registered, in any of the 16 collision lists (EntryObjectManagerCollisionGroup's, after +0x60),
// carved for the chips and sets that stand now.
inline void carveResident() {
    std::vector<std::int32_t> done;
    for (int g = 1; g <= 16; ++g) {
        const std::uint32_t list = static_cast<std::uint32_t>(::manager::objectManagerResourceInfo) + 0x60u + 4u * g;
        std::int32_t buf[512];
        const int n = std::min(512, ::kernel::isysGroupCollect(static_cast<std::int32_t>(list), buf, 512));
        for (int i = 0; i < n; ++i)
            if (std::find(done.begin(), done.end(), buf[i]) == done.end()) {
                done.push_back(buf[i]);
                carvePiece(buf[i]);
            }
    }
    std::vector<Carved>& all = terrain().carved;  // those of pieces that have streamed out
    all.erase(std::remove_if(all.begin(), all.end(),
                             [&](const Carved& c) { return std::find(done.begin(), done.end(), c.obj) == done.end(); }),
              all.end());
}

// The game's ground under a chip or set goes out once its piece is solid (its collision work made, which files it in
// the collision lists), and comes back before the piece goes: the player is never without one of the two.
inline bool solid(std::uint32_t obj) {
    const ::manager::LayoutClass* const lc = obj != 0 ? mc::lcOf(obj) : nullptr;
    return lc != nullptr && static_cast<std::int32_t>(lc->collisionWork) > 0;
}
template <class T> inline void carveUnder(T& c) {
    if (c.carves || !solid(c.obj))
        return;
    c.carves = true;
    carveResident();
}
template <class T> inline void groundBack(T& c) {
    if (!c.carves)
        return;
    c.carves = false;
    carveResident();
}

// ------------------------------------------------ the collision piece, while layer 0 is resident

constexpr std::uint32_t kPieceMem = 0x100u + 8u + ma::kElem + 0x40u + 0x40u;
inline std::uint32_t takeMem() {
    std::vector<std::uint32_t>& f = terrain().freeMem;
    if (f.empty())
        return static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(kPieceMem, 0x40));
    const std::uint32_t m = f.back();
    f.pop_back();
    return m;
}
inline void giveMem(std::uint32_t& mem) {
    if (mem != 0)
        terrain().freeMem.push_back(mem);
    mem = 0;
}

// One host StageLayout row over a LayoutObjDef row, laid out at world place w turned by yaw degrees (0 faces +z) ->
// the object made, or 0.
inline std::uint32_t placeLayout(std::uint32_t& mem, std::uint32_t def, int part, const float w[3], float yawDeg) {
    using ma::backRef;
    if (mem == 0)
        mem = takeMem();
    const std::uint32_t b = mem, layoutSlot = b, confWord = b + 0x10u, sheet = b + 0x40u, gslot = b + 0x100u,
                        dslot = gslot + 4u, elem = gslot + 8u, gsh = elem + ma::kElem, grow = gsh + 0x28u;
    const std::uint32_t stageWord = mc::rd(b + 0x30u);  // loadGroupStage's
    std::memset(ps2ptr<std::uint8_t>(b), 0, kPieceMem);
    mc::wr(b + 0x30u, stageWord);
    ::kernel::SheetHeader* const lay = ps2ptr<::kernel::SheetHeader>(sheet);
    lay->type.addr = ma::symbolValue("_StageLayout");
    lay->count = 1;
    lay->dataAdrs = elem;
    mc::wr(layoutSlot, sheet);
    mc::wr(confWord, backRef(confWord, layoutSlot, 0));
    ::kernel::SheetHeader* const go = ps2ptr<::kernel::SheetHeader>(gsh);
    go->type.addr = ma::symbolValue("_GameObject");
    go->count = 1;
    go->dataAdrs = grow;
    mc::wr(gslot, gsh);
    mc::wr(dslot, def);
    mc::wr(grow, backRef(grow, dslot, static_cast<std::uint32_t>(part)));
    ps2ptr<GameObject>(grow)->treeId = -1;
    StageLayout* const el = ps2ptr<StageLayout>(elem);
    el->loadEnable = 1;
    el->gameObjectRef.word = backRef(elem + offsetof(StageLayout, gameObjectRef), gslot, 0);
    // loadStageObjectVisible places at (-X, Y, -Z) and turns by Euler YXZ (X, -Y, Z) degrees.
    el->posX = -w[0];
    el->posY = w[1];
    el->posZ = -w[2];
    el->rotYDeg = -yawDeg;
    el->scaleX = el->scaleY = el->scaleZ = 1.0f;
    el->cameraEyeDistance = 10.0f;
    el->unused_44 = 1;
    initlayout(static_cast<int>(::kernel::rootPtn), static_cast<int>(confWord), -1, ~0ull, 1, 0);
    return mc::rd(grow + 8u);
}
// `joined`: the lists joinGroundLists filed it in, left before it goes.
inline void unplaceLayout(std::uint32_t mem, std::uint32_t& obj, std::uint32_t& joined) {
    if (obj == 0)
        return;
    for (int i = 0; i < 16; ++i)
        if (((joined >> i) & 1u) != 0)
            ::kernel::isysDeleteGroupWithLinkParam(static_cast<std::int32_t>(obj), ma::coliList(i), 0, 0);
    joined = 0;
    if (::manager::LayoutClass* const lc = mc::lcOf(obj))
        lc->saveGeoFunc = 0;
    ::gamecore::unloadObj(static_cast<int>(obj));
    obj = 0;
    mc::wr(mem + 0x100u + 8u + ma::kElem + 0x28u + 8u, 0);
}

// A mod's collision object stands in for the game's ground it carves, but its entry is its donor's and leaves out
// lists the ground pieces are in: the horse's ground (list 2) among them, so Agro fell through the dug ground. It is
// filed in those too, through the game's own EntryObjectManagerCollisionGroup on a copy of its entry with their flags
// (as mod_arena's horseCollision files an arena piece in the horse's list); unloadObj takes it out of all of them.
inline void joinGroundLists(std::uint32_t obj, std::uint32_t ground, std::uint32_t& joined, const std::string& what) {
    ::manager::LayoutClass* const lc = obj != 0 ? mc::lcOf(obj) : nullptr;
    if (lc == nullptr || lc->collisionEntry.addr == 0 || static_cast<std::int32_t>(lc->collisionWork) <= 0)
        return;
    const std::uint32_t own = entryLists(lc->collisionEntry.addr);
    const std::uint32_t missing = ground & ~own & ~joined;
    if (missing == 0)
        return;
    static const std::uintptr_t s_entry = ::kernel::ps2mem::createPartition(0x50, 0x10);
    ::manager::ColObjDef* const e = reinterpret_cast<::manager::ColObjDef*>(s_entry);
    std::memcpy(e, ps2ptr<const ::manager::ColObjDef>(lc->collisionEntry.addr), sizeof(::manager::ColObjDef));
    for (int i = 0; i < 16; ++i)
        e->groupEnable[i] = static_cast<std::int32_t>((missing >> i) & 1u);
    ::manager::EntryObjectManagerCollisionGroup(static_cast<std::int32_t>(obj), static_cast<std::int32_t>(s_entry));
    joined |= missing;
    std::fprintf(stderr,
                 "[mod-terrain] %s collision: its lists 0x%04x, the carved ground's 0x%04x; filed in 0x%04x too\n",
                 what.c_str(), own, ground, missing);
}
inline std::string chipName(const Chip& c) {
    return "chip " + std::to_string(c.x) + "," + std::to_string(c.z);
}

inline bool placePiece(Chip& c) {
    // At the world's origin, unturned: the mod's piece is authored in world positions, as the chip's model is.
    const float origin[3] = {0, 0, 0};
    c.obj = placeLayout(c.mem, c.def, c.part, origin, 0.0f);
    if (c.obj == 0)
        return false;
    // Its model is the chip's: kept from drawing (ClipLayoutObjModel draws only below transparency 1.0).
    if (::manager::LayoutClass* const lc = mc::lcOf(c.obj))
        if (lc->dispBlock.addr != 0)
            ps2ptr<::manager::DispModelClass>(lc->dispBlock.addr)->transparency = 1.0f;
    ++c.placed;
    float w[3] = {0, 0, 0};
    mc::posOf(c.obj, w);
    std::fprintf(stderr, "[mod-terrain] chip %d,%d collision %s placed: obj 0x%08x at (%.2f, %.2f, %.2f)\n", c.x, c.z,
                 c.object.c_str(), c.obj, w[0], w[1], w[2]);
    c.joinedLists = 0;
    return true;
}
inline void unplacePiece(Chip& c) {
    if (c.obj == 0)
        return;
    groundBack(c);
    unplaceLayout(c.mem, c.obj, c.joinedLists);
    std::fprintf(stderr, "[mod-terrain] chip %d,%d collision %s removed\n", c.x, c.z, c.object.c_str());
}

// A chip's or a set's group's stage: its sheets loaded, or a reference taken on them.
template <class T> inline bool loadGroupStage(T& c) {
    if (gcGetStageData(c.segment) == nullptr)
        return false;
    c.stageRef = true;
    if (::gamecore::mod_stage::refsOf(c.segment) != 0)
        return ::gamecore::mod_stage::take(c.segment, nullptr);  // a reference only: nothing loads
    if (c.mem == 0) {
        c.mem = takeMem();
        std::memset(ps2ptr<std::uint8_t>(c.mem), 0, kPieceMem);
    }
    return ::gamecore::mod_stage::take(c.segment, ps2ptr<int>(c.mem + 0x30u));
}

inline void setHooks();

// The distance from the stream's centre (the camera) to a set's bounds, across the ground.
// The distance from the stream's centre (the camera) or the player, the nearer, to a set's bounds across the ground.
inline float cameraReach(const Set& s) {
    auto reach = [&](const float* p) {
        const float dx = std::max({s.lo[0] - p[0], 0.0f, p[0] - s.hi[0]});
        const float dz = std::max({s.lo[2] - p[2], 0.0f, p[2] - s.hi[2]});
        return std::sqrt(dx * dx + dz * dz);
    };
    float r = reach(&gcGlobal()->cameraPos[0]);
    float pl[3];
    if (ma::playerPos(pl))
        r = std::min(r, reach(pl));
    return r;
}

// Each covered cell in the stream's ring: within the middle ring's outer edge around the camera's chip, the radius test
// of gridCellMatchesTilePattern (|d + 0.5| <= seamlessHighModelDispDist + seamlessMiddleModelDispDist on both axes).
// Not from the cell's state: a cell loaded empty (path A) stays in state 5 when the ring leaves it and is not asked for
// again, so its state says nothing about the ring. A replacing set counts a cell once a load of it was seen under the
// set, so a chip of the game's still in memory from before is not taken for its own.
inline void readRing(Set& s) {
    if (!s.inGrid())
        return;
    const float* const cam = &gcGlobal()->cameraPos[0];
    int cx = 0, cz = 0;
    chipOf(cam[0], cam[2], cx, cz);
    const float reach = static_cast<float>(::seamlessHighModelDispDist() + ::seamlessMiddleModelDispDist());
    for (int z = s.z0; z <= s.z1; ++z)
        for (int x = s.x0; x <= s.x1; ++x) {
            std::uint8_t& r = s.cell(x, z);
            const bool in = std::fabs(static_cast<float>(x - cx) + 0.5f) <= reach &&
                            std::fabs(static_cast<float>(z - cz) + 0.5f) <= reach;
            const bool counted = in && (!s.replace || (r & 0xCu) != 0);
            r = static_cast<std::uint8_t>((r & 0xCu) | (counted ? 1u : 0u));
        }
}

// A removed replacing set's cells loaded empty under it (state 5) are asked for again (state 0), so the game's chips
// come back the next time the stream passes over them.
inline void releaseCells(const Set& s) {
    if (!s.inGrid() || !s.replace)
        return;
    const int w = gridWidth();
    int n = 0;
    for (int z = s.z0; z <= s.z1; ++z)
        for (int x = s.x0; x <= s.x1; ++x)
            for (int layer = 0; layer < 2; ++layer) {
                SeamlessStageChip* const chip = ps2ptr<SeamlessStageChip>(
                    static_cast<std::uint32_t>(::gamecore::stageChipTable + (z * w + x) * 0x18));
                if ((static_cast<std::uint32_t>(chip->objState[layer]) & ::gamecore::kStageChipStatMask) == 5u) {
                    chip->objState[layer] = static_cast<std::int32_t>(
                        static_cast<std::uint32_t>(chip->objState[layer]) & ~::gamecore::kStageChipStatMask);
                    ++n;
                }
            }
    std::fprintf(stderr, "[mod-terrain] set %s: %d empty cell layers asked for again\n", s.name.c_str(), n);
}

// The sets: removed ones taken away, new ones' groups loaded, each standing while a cell it covers is resident (past
// the grid: while the camera is near).
inline void serviceSets() {
    Terrain& t = terrain();
    for (std::size_t i = 0; i < t.sets.size();) {
        Set& s = t.sets[i];
        if (!s.gone) {
            ++i;
            continue;
        }
        if (s.obj != 0) {
            groundBack(s);
            unplaceLayout(s.mem, s.obj, s.joinedLists);
            ++s.removed;
        }
        if (s.stageRef)
            ::gamecore::mod_stage::release(s.segment);
        giveMem(s.mem);
        releaseCells(s);
        std::fprintf(stderr,
                     "[mod-terrain] %s: set %s removed (%d placements, %d removals, %d chip loads hidden); the game's "
                     "chips come back as they next stream in\n",
                     s.owner.c_str(), s.name.c_str(), s.placed, s.removed, s.hidden);
        t.sets.erase(t.sets.begin() + static_cast<std::ptrdiff_t>(i));
        setHooks();
    }
    for (std::size_t i = 0; i < t.sets.size(); ++i) {
        Set& s = t.sets[i];
        if (!s.ready && s.failed.empty()) {
            ma::Piece p;
            p.spec.object = s.object;
            p.spec.index = 0;
            std::string err;
            if (!loadGroupStage(s))
                s.failed = "its group's sheets did not load";
            else if (!ma::resolvePiece(p, err))
                s.failed = err;
            if (!s.failed.empty()) {
                std::fprintf(stderr, "[mod-terrain] %s: set %s not placed: %s\n", s.owner.c_str(), s.name.c_str(),
                             s.failed.c_str());
                continue;
            }
            s.def = p.def;
            s.part = p.part;
            s.ready = true;
            if (s.inGrid())
                std::fprintf(stderr,
                             "[mod-terrain] %s: set %s ready: %s/%s %s at (%.2f, %.2f, %.2f) yaw %.1f, cells %d..%d, "
                             "%d..%d (%s); it stands from the next time one of them streams in\n",
                             s.owner.c_str(), s.name.c_str(), s.mod.c_str(), s.group.c_str(), s.object.c_str(),
                             s.pos[0], s.pos[1], s.pos[2], s.yaw, s.x0, s.x1, s.z0, s.z1,
                             s.replace ? "replacing the game's chips" : "added to the game's chips");
            else
                std::fprintf(stderr,
                             "[mod-terrain] %s: set %s ready: %s/%s %s at (%.2f, %.2f, %.2f) yaw %.1f, past the grid "
                             "(cells %d..%d, %d..%d): it stands while the camera is within %.0f\n",
                             s.owner.c_str(), s.name.c_str(), s.mod.c_str(), s.group.c_str(), s.object.c_str(),
                             s.pos[0], s.pos[1], s.pos[2], s.yaw, s.cx0, s.cx1, s.cz0, s.cz1, kPastGridReach);
        }
        if (!s.ready)
            continue;
        readRing(s);
        const bool want = s.inGrid() ? s.anyResident() : cameraReach(s) < kPastGridReach;
        if (want && s.obj == 0) {
            s.obj = placeLayout(s.mem, s.def, s.part, s.pos, s.yaw);
            if (s.obj == 0) {
                s.failed = "its layout object was not made";
                s.ready = false;
                std::fprintf(stderr, "[mod-terrain] %s: set %s not placed: %s\n", s.owner.c_str(), s.name.c_str(),
                             s.failed.c_str());
                continue;
            }
            ++s.placed;
            float w[3] = {0, 0, 0};
            mc::posOf(s.obj, w);
            std::fprintf(stderr, "[mod-terrain] set %s placed: obj 0x%08x at (%.2f, %.2f, %.2f)\n", s.name.c_str(),
                         s.obj, w[0], w[1], w[2]);
            s.joinedLists = 0;
        }
        if (want && s.obj != 0) {
            if (s.replace && s.inGrid())
                carveUnder(s);
            joinGroundLists(s.obj, s.groundLists, s.joinedLists, "set " + s.name);
        } else if (!want && s.obj != 0) {
            groundBack(s);
            unplaceLayout(s.mem, s.obj, s.joinedLists);
            ++s.removed;
            std::fprintf(stderr, "[mod-terrain] set %s taken away: none of its cells is resident\n", s.name.c_str());
        }
    }
}

// The terrain's service fiber: a new chip's group is loaded, then it is served; a chip's collision follows its layer 0.
inline void fiberEntry(void*) {
    Terrain& t = terrain();
    for (;;) {
        for (std::size_t i = 0; i < t.chips.size();) {
            Chip& c = t.chips[i];
            const bool in = c.resident[0] || c.resident[1];
            if (c.gone && in && !c.kept)
                std::fprintf(stderr,
                             "[mod-terrain] %s: chip %d,%d let go of; it stands until the game streams it out\n",
                             c.owner.c_str(), c.x, c.z);
            c.kept = c.gone && in;
            if (!c.gone || in) {
                ++i;
                continue;
            }
            unplacePiece(c);
            if (c.stageRef)
                ::gamecore::mod_stage::release(c.segment);
            giveMem(c.mem);
            std::fprintf(stderr,
                         "[mod-terrain] %s: chip %d,%d restored; the game's model comes back when it next "
                         "streams in\n",
                         c.owner.c_str(), c.x, c.z);
            t.chips.erase(t.chips.begin() + static_cast<std::ptrdiff_t>(i));
            setHooks();
        }
        for (std::size_t i = 0; i < t.chips.size(); ++i) {
            Chip& c = t.chips[i];
            if (!c.ready && !c.gone && c.failed.empty()) {
                if (!loadGroupStage(c)) {
                    c.failed = "its group's sheets did not load";
                } else if (!c.object.empty()) {
                    ma::Piece p;
                    p.spec.object = c.object;
                    p.spec.index = 0;
                    std::string err;
                    if (!ma::resolvePiece(p, err))
                        c.failed = err;
                    c.def = p.def;
                    c.part = p.part;
                }
                if (!c.failed.empty()) {
                    std::fprintf(stderr, "[mod-terrain] %s: chip %d,%d not replaced: %s\n", c.owner.c_str(), c.x, c.z,
                                 c.failed.c_str());
                    continue;
                }
                c.ready = true;
                std::fprintf(stderr,
                             "[mod-terrain] %s: chip %d,%d layers %s served from %s/%s %s (%zu bytes)%s%s; the game "
                             "loads it when the chip next streams in\n",
                             c.owner.c_str(), c.x, c.z, c.layers == 3 ? "0 and 1" : (c.layers == 1 ? "0" : "1"),
                             c.mod.c_str(), c.group.c_str(), c.model.c_str(), c.nmo.size(),
                             c.object.empty() ? "" : ", collision ", c.object.c_str());
            }
            if (!c.ready || c.object.empty())
                continue;
            if (c.resident[0] && c.obj == 0)
                placePiece(c);
            else if (!c.resident[0] && c.obj != 0)
                unplacePiece(c);
            if (c.obj != 0) {  // its collision work made late, or a ground piece carved since
                carveUnder(c);
                joinGroundLists(c.obj, c.groundLists, c.joinedLists, chipName(c));
            }
        }
        serviceSets();
        ::gamecore::scrRun();
    }
}

inline void startFiber() {
    Terrain& t = terrain();
    if (t.fiber)
        return;
    t.fiber = true;
    ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&fiberEntry), nullptr, static_cast<int>(::kernel::rootPtn),
                                  0x10000, 0, 8, nullptr);
}

inline void setHooks() {
    using ::kernel::platform::modHooksSetHost;
    Terrain& t = terrain();
    const bool on = !t.watchers.empty() || !t.chips.empty() || !t.sets.empty();
    bool carve = false;
    for (const Chip& c : t.chips)
        carve = carve || !c.object.empty();
    for (const Set& s : t.sets)
        carve = carve || (s.replace && s.inGrid());
    modHooksSetHost("loadCdSeamlessStageFile", on ? &hookLoadChip : nullptr);
    modHooksSetHost("sheetFileRead", on ? &hookSheetRead : nullptr);
    modHooksSetHost("unloadCdSeamlessStageFile", on ? &hookUnloadChip : nullptr);
    modHooksSetHost("EntryObjectManagerCollisionGroup", carve ? &hookCollisionEntry : nullptr);
}

// A file of a packed group blob (u32 n; n x {type, hash, entry size, payload size}; the entries; then the payloads,
// each {u32 subs, u32 name length, name, subs x {elem, field, path length, data length, pad length, path, pad,
// data}}): the first whose path is `path`, or the first `.nmo` when path is empty.
inline bool groupFile(const std::vector<std::uint8_t>& b, std::string& path, std::vector<std::uint8_t>& out) {
    auto u32 = [&](std::size_t at) {
        std::uint32_t v = 0;
        if (at + 4 <= b.size())
            std::memcpy(&v, b.data() + at, 4);
        return v;
    };
    const std::uint32_t n = u32(0);
    if (n == 0 || n > 0x10000 || 4 + 16ull * n > b.size())
        return false;
    std::size_t at = 4 + 16ull * n;
    for (std::uint32_t i = 0; i < n; ++i)
        at += u32(4 + 16 * i + 8);
    for (std::uint32_t i = 0; i < n && at <= b.size(); ++i) {
        const std::uint32_t psize = u32(4 + 16 * i + 12);
        const std::size_t end = at + psize;
        if (psize != 0 && end <= b.size()) {
            const std::uint32_t subs = u32(at), nl = u32(at + 4);
            std::size_t o = at + 8 + nl;
            for (std::uint32_t s = 0; s < subs && o + 20 <= end; ++s) {
                const std::uint32_t pl = u32(o + 8), dl = u32(o + 12), padl = u32(o + 16);
                o += 20;
                if (o + pl + padl + dl > end)
                    break;
                std::string p(reinterpret_cast<const char*>(b.data() + o), pl);
                p = p.c_str();
                const std::size_t data = o + pl + padl;
                const bool hit = path.empty() ? (p.size() > 4 && p.compare(p.size() - 4, 4, ".nmo") == 0) : p == path;
                if (hit) {
                    path = p;
                    out.assign(b.begin() + static_cast<std::ptrdiff_t>(data),
                               b.begin() + static_cast<std::ptrdiff_t>(data + dl));
                    return true;
                }
                o = data + dl;
            }
        }
        at = end;
    }
    return false;
}

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t bar = s.find('\x1f', at);
        parts.push_back(s.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (bar == std::string::npos)
            return parts;
        at = bar + 1;
    }
}

}  // namespace mod_terrain

namespace mod_colossus {

// tr_* operations. str holds the owner (the mod's id), then fields after \x1f.
inline bool terrainOp(ColossusCall& c) {
    namespace mt = ::gamecore::mod_terrain;
    mt::Terrain& t = mt::terrain();
    const std::vector<std::string> parts = mt::split(c.str);
    const std::string& owner = parts[0];
    if (c.op == "tr_watch") {
        auto it = std::find(t.watchers.begin(), t.watchers.end(), owner);
        if (num(c, 0) != 0.0f && it == t.watchers.end())
            t.watchers.push_back(owner);
        else if (num(c, 0) == 0.0f && it != t.watchers.end())
            t.watchers.erase(it);
        mt::setHooks();
        return true;
    }
    if (c.op == "tr_replace") {
        // owner, mod, group, model path ("" the group's first model), collision object ("" none); x, z, layer mask
        if (parts.size() < 5) {
            c.err = "bad replace";
            return false;
        }
        const int x = static_cast<int>(num(c, 0)), z = static_cast<int>(num(c, 1));
        const unsigned layers = static_cast<unsigned>(num(c, 2, 3.0f)) & 3u;
        if (x < 0 || z < 0 || x >= mt::gridWidth() || z >= seamlessStageEnv()->chipGridHeight || layers == 0) {
            c.err = "no chip " + std::to_string(x) + "," + std::to_string(z) + " (0..59 each)";
            return false;
        }
        for (const mt::Chip& o : t.chips)
            if (!o.gone && o.x == x && o.z == z && (o.layers & layers) != 0 && o.owner != owner) {
                c.err = "chip " + std::to_string(x) + "," + std::to_string(z) + " is replaced by " + o.owner;
                return false;
            }
        ::kernel::NicoOverlay::ModGroup mg;
        const int segment = ::kernel::nicoOverlay().modGroupSegment(parts[1], parts[2], &mg);
        if (segment < 0 || !mg.blob) {
            c.err = "no asset group '" + parts[1] + "/" + parts[2] +
                    "' is loaded (mod.json \"groups\" lists them; they load when the game starts)";
            return false;
        }
        std::string path = parts[3];
        std::vector<std::uint8_t> nmo;
        if (!mt::groupFile(*mg.blob, path, nmo) || nmo.size() < 0x40 || std::memcmp(nmo.data(), "xff", 3) != 0) {
            c.err = "asset group '" + parts[1] + "/" + parts[2] + "' holds no model " +
                    (parts[3].empty() ? std::string("(.nmo)") : parts[3]);
            return false;
        }
        // The same one again (its mod reloaded, or turned off and on where it stands) is taken back as it is.
        for (mt::Chip& o : t.chips)
            if (o.owner == owner && o.x == x && o.z == z && o.layers == layers && o.segment == segment &&
                o.mod == parts[1] && o.group == parts[2] && o.model == path && o.object == parts[4] && o.nmo == nmo &&
                o.failed.empty()) {
                if (o.gone)
                    std::fprintf(stderr, "[mod-terrain] %s: chip %d,%d taken back as it stands (%s)\n", owner.c_str(),
                                 x, z, path.c_str());
                o.gone = false;
                mt::setHooks();
                return true;
            }
        for (mt::Chip& o : t.chips)
            if (o.owner == owner && o.x == x && o.z == z && (o.layers & layers) != 0)
                o.gone = true;
        if (static_cast<int>(t.chips.size()) >= mt::kMaxChips) {
            c.err = std::to_string(mt::kMaxChips) + " chips are replaced already";
            return false;
        }
        mt::Chip ch;
        ch.owner = owner;
        ch.mod = parts[1];
        ch.group = parts[2];
        ch.model = path;
        ch.object = parts[4];
        ch.x = x;
        ch.z = z;
        ch.layers = layers;
        ch.nmo = std::move(nmo);
        ch.segment = segment;
        t.chips.push_back(std::move(ch));
        std::fprintf(stderr, "[mod-terrain] %s: chip %d,%d to be replaced by %s/%s %s (stage segment %d)\n",
                     owner.c_str(), x, z, parts[1].c_str(), parts[2].c_str(), path.c_str(), segment);
        mt::setHooks();
        mt::startFiber();
        return true;
    }
    if (c.op == "tr_restore" || c.op == "tr_forget") {
        // nums: x, z (none: every chip of the owner)
        const bool all = c.num.size() < 2;
        int n = 0;
        for (mt::Chip& ch : t.chips)
            if (!ch.gone && ch.owner == owner &&
                (all || (ch.x == static_cast<int>(num(c, 0)) && ch.z == static_cast<int>(num(c, 1))))) {
                ch.gone = true;  // the fiber takes its piece away once the mod's model has streamed out
                ++n;
            }
        if (c.op == "tr_forget") {
            for (mt::Set& st : t.sets)
                if (st.owner == owner)
                    st.gone = true;
            auto it = std::find(t.watchers.begin(), t.watchers.end(), owner);
            if (it != t.watchers.end())
                t.watchers.erase(it);
        }
        mt::setHooks();
        c.out.push_back(static_cast<double>(n));
        return true;
    }
    if (c.op == "tr_chips") {
        // per chip of this owner: x, z, layers, ready, loads0, loads1, unloads0, unloads1, resident0, resident1,
        // collision standing in for the game's (carves), surfaces taken out
        for (const mt::Chip& ch : t.chips)
            if (ch.owner == owner && !ch.gone)
                for (double v :
                     {static_cast<double>(ch.x), static_cast<double>(ch.z), static_cast<double>(ch.layers),
                      ch.ready ? 1.0 : (ch.failed.empty() ? 0.0 : -1.0), static_cast<double>(ch.loads[0]),
                      static_cast<double>(ch.loads[1]), static_cast<double>(ch.unloads[0]),
                      static_cast<double>(ch.unloads[1]), ch.resident[0] ? 1.0 : 0.0, ch.resident[1] ? 1.0 : 0.0,
                      ch.carves ? 1.0 : 0.0, static_cast<double>(ch.removedSurfaces)})
                    c.out.push_back(v);
        return true;
    }
    if (c.op == "tr_place") {
        // owner, name, mod, group, model path ("" the group's first model), layout object; x, y, z, yaw, replace,
        // then optionally the cells x0, z0, x1, z1
        if (parts.size() < 6 || c.num.size() < 5 || parts[1].empty() || parts[5].empty()) {
            c.err = "bad place";
            return false;
        }
        ::kernel::NicoOverlay::ModGroup mg;
        const int segment = ::kernel::nicoOverlay().modGroupSegment(parts[2], parts[3], &mg);
        if (segment < 0 || !mg.blob) {
            c.err = "no asset group '" + parts[2] + "/" + parts[3] +
                    "' is loaded (mod.json \"groups\" lists them; they load when the game starts)";
            return false;
        }
        mt::Set s;
        s.owner = owner;
        s.name = parts[1];
        s.mod = parts[2];
        s.group = parts[3];
        s.model = parts[4];
        s.object = parts[5];
        s.segment = segment;
        for (int k = 0; k < 3; ++k)
            s.pos[k] = num(c, static_cast<std::size_t>(k));
        s.yaw = num(c, 3);
        s.replace = num(c, 4) != 0.0f;
        std::vector<std::uint8_t> nmo;
        const mt::Stats st = mt::groupFile(*mg.blob, s.model, nmo) ? mt::statsOf(nmo.data(), nmo.size()) : mt::Stats{};
        if (!st.ok) {
            c.err = "asset group '" + parts[2] + "/" + parts[3] + "' holds no model " +
                    (parts[4].empty() ? std::string("(.nmo)") : parts[4]);
            return false;
        }
        // The model's bounds turned by yaw (0 faces +z) and moved to the place.
        const float a = deg2rad(s.yaw), ca = std::cos(a), sa = std::sin(a);
        for (int k = 0; k < 4; ++k) {
            const float lx = (k & 1) ? st.hi[0] : st.lo[0], lz = (k & 2) ? st.hi[2] : st.lo[2];
            const float wx = s.pos[0] + lx * ca + lz * sa, wz = s.pos[2] - lx * sa + lz * ca;
            s.lo[0] = k == 0 ? wx : std::min(s.lo[0], wx);
            s.hi[0] = k == 0 ? wx : std::max(s.hi[0], wx);
            s.lo[2] = k == 0 ? wz : std::min(s.lo[2], wz);
            s.hi[2] = k == 0 ? wz : std::max(s.hi[2], wz);
        }
        s.lo[1] = s.pos[1] + st.lo[1];
        s.hi[1] = s.pos[1] + st.hi[1];
        if (c.num.size() >= 9) {
            s.cx0 = static_cast<int>(num(c, 5));
            s.cz0 = static_cast<int>(num(c, 6));
            s.cx1 = static_cast<int>(num(c, 7));
            s.cz1 = static_cast<int>(num(c, 8));
            if (s.cx1 < s.cx0)
                std::swap(s.cx0, s.cx1);
            if (s.cz1 < s.cz0)
                std::swap(s.cz0, s.cz1);
        } else {
            // HOST CHOICE: the cells under its bounds less one unit on each side, so a model that ends on a chip's
            // edge (or overhangs it by less than a unit) does not take the next chip.
            int ax = 0, az = 0, bx = 0, bz = 0;
            mt::chipOf(s.hi[0] - 1.0f, s.hi[2] - 1.0f, ax, az);
            mt::chipOf(s.lo[0] + 1.0f, s.lo[2] + 1.0f, bx, bz);
            s.cx0 = std::min(ax, bx);
            s.cx1 = std::max(ax, bx);
            s.cz0 = std::min(az, bz);
            s.cz1 = std::max(az, bz);
        }
        if ((s.cx1 - s.cx0 + 1) * (s.cz1 - s.cz0 + 1) > 400) {
            c.err = "a set covers at most 400 chips (20 x 20)";
            return false;
        }
        s.x0 = std::max(s.cx0, 0);
        s.z0 = std::max(s.cz0, 0);
        s.x1 = std::min(s.cx1, mt::gridWidth() - 1);
        s.z1 = std::min(s.cz1, mt::gridHeight() - 1);
        if (!s.inGrid()) {
            s.x0 = s.z0 = 0;
            s.x1 = s.z1 = -1;
        }
        for (mt::Set& o : t.sets)
            if (!o.gone && o.owner == owner && o.name == s.name)
                o.gone = true;
        for (const mt::Set& o : t.sets)
            if (!o.gone && s.inGrid() && o.inGrid() && o.x0 <= s.x1 && s.x0 <= o.x1 && o.z0 <= s.z1 && s.z0 <= o.z1) {
                c.err = "set " + o.name + " of " + o.owner + " already covers chips " + std::to_string(o.x0) + ".." +
                        std::to_string(o.x1) + ", " + std::to_string(o.z0) + ".." + std::to_string(o.z1);
                return false;
            }
        int live = 0;
        for (const mt::Set& o : t.sets)
            live += o.gone ? 0 : 1;
        if (live >= mt::kMaxSets) {
            c.err = std::to_string(mt::kMaxSets) + " sets are placed already";
            return false;
        }
        if (s.inGrid())
            s.resident.assign(static_cast<std::size_t>((s.x1 - s.x0 + 1) * (s.z1 - s.z0 + 1)), 0);
        for (double v : {static_cast<double>(s.cx0), static_cast<double>(s.cz0), static_cast<double>(s.cx1),
                         static_cast<double>(s.cz1), s.inGrid() ? 1.0 : 0.0})
            c.out.push_back(v);
        std::fprintf(stderr,
                     "[mod-terrain] %s: set %s to be placed: %s/%s %s, model %s bounds (%.2f, %.2f, %.2f)..(%.2f, "
                     "%.2f, %.2f), cells %d..%d, %d..%d%s, %s\n",
                     owner.c_str(), s.name.c_str(), s.mod.c_str(), s.group.c_str(), s.object.c_str(), s.model.c_str(),
                     s.lo[0], s.lo[1], s.lo[2], s.hi[0], s.hi[1], s.hi[2], s.cx0, s.cx1, s.cz0, s.cz1,
                     s.inGrid() ? "" : " (past the grid)", s.replace ? "replacing" : "adding");
        t.sets.push_back(std::move(s));
        mt::setHooks();
        mt::startFiber();
        return true;
    }
    if (c.op == "tr_remove") {
        // str: owner [, name]
        int n = 0;
        for (mt::Set& s : t.sets)
            if (!s.gone && s.owner == owner && (parts.size() < 2 || parts[1].empty() || s.name == parts[1])) {
                s.gone = true;
                ++n;
            }
        c.out.push_back(static_cast<double>(n));
        return true;
    }
    if (c.op == "tr_sets") {
        // per set of this owner: outStr name \x1f state \x1e; nums x0, z0, x1, z1 (the cells, the grid or not),
        // standing, placements, removals, loads, unloads, hidden chip loads, surfaces carved, resident cells, replace
        for (const mt::Set& s : t.sets) {
            if (s.owner != owner || s.gone)
                continue;
            int res = 0;
            for (std::uint8_t r : s.resident)
                res += (r & 3u) != 0 ? 1 : 0;
            c.outStr += s.name + '\x1f' + (s.ready ? "ready" : (s.failed.empty() ? "loading" : "failed")) + '\x1f' +
                        s.failed + '\x1e';
            for (double v :
                 {static_cast<double>(s.cx0), static_cast<double>(s.cz0), static_cast<double>(s.cx1),
                  static_cast<double>(s.cz1), s.obj != 0 ? 1.0 : 0.0, static_cast<double>(s.placed),
                  static_cast<double>(s.removed), static_cast<double>(s.loads), static_cast<double>(s.unloads),
                  static_cast<double>(s.hidden), static_cast<double>(s.removedSurfaces), static_cast<double>(res),
                  s.replace ? 1.0 : 0.0, static_cast<double>(mt::cameraReach(s))})
                c.out.push_back(v);
        }
        return true;
    }
    if (c.op == "tr_ground") {
        // nums: x, z, top. The height of the first of the world's collision below top (colossi left out) and what it
        // is: outStr "set <name>", "chip <x>,<z>" or "game".
        alignas(16) float from[4] = {num(c, 0), num(c, 2, 4000.0f), num(c, 1), 1.0f};
        alignas(16) float to[4] = {num(c, 0), -4000.0f, num(c, 1), 1.0f};
        auto cast = [&](::manager::ccd_FilterFn filter, float& y) {
            alignas(16) float a[4] = {from[0], from[1], from[2], 1.0f}, b[4] = {to[0], to[1], to[2], 1.0f};
            std::int32_t* const clip = ps2ptr<std::int32_t>(block().clip);
            std::memset(clip, 0, 0x60);
            if (::manager::ClipCollisionDirectCallBack(clip, a, b,
                                                       static_cast<std::int32_t>(addrOf(&gcGlobal()->worldColiGroup)),
                                                       filter, nullptr, nullptr, nullptr, nullptr) == 0)
                return false;
            y = reinterpret_cast<const float*>(clip + 0x40 / 4)[1];
            return y > kFloorPlaneReject;
        };
        float y = 0;
        if (!cast(&notColossus, y))
            return true;
        c.out.push_back(y);
        float ym = 0;
        ::manager::ccd_FilterFn onlyMod = [](void* obj, void*) -> std::int32_t {
            const std::uint32_t o = addrOf(obj);
            for (const mt::Set& s : mt::terrain().sets)
                if (s.obj != 0 && s.obj == o)
                    return 1;
            for (const mt::Chip& ch : mt::terrain().chips)
                if (ch.obj != 0 && ch.obj == o)
                    return 1;
            return 0;
        };
        c.outStr = "game";
        if (cast(onlyMod, ym) && std::fabs(ym - y) < 1e-3f) {
            // the nearest mod piece under the point at that height
            for (const mt::Set& s : t.sets)
                if (s.obj != 0 && c.outStr == "game" && num(c, 0) >= s.lo[0] - 1 && num(c, 0) <= s.hi[0] + 1 &&
                    num(c, 1) >= s.lo[2] - 1 && num(c, 1) <= s.hi[2] + 1)
                    c.outStr = "set " + s.name;
            if (c.outStr == "game") {
                int cx = 0, cz = 0;
                mt::chipOf(num(c, 0), num(c, 1), cx, cz);
                c.outStr = "chip " + std::to_string(cx) + "," + std::to_string(cz);
            }
        }
        return true;
    }
    if (c.op == "tr_chip_at") {
        int cx = 0, cz = 0;
        mt::chipOf(num(c, 0), num(c, 1), cx, cz);
        float sq[4];
        mt::chipSquare(cx, cz, sq);
        for (double v : {static_cast<double>(cx), static_cast<double>(cz), static_cast<double>(sq[0]),
                         static_cast<double>(sq[1]), static_cast<double>(sq[2]), static_cast<double>(sq[3])})
            c.out.push_back(v);
        return true;
    }
    c.err = "no operation named " + c.op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
