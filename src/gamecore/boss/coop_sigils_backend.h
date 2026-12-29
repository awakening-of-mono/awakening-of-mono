#pragma once
#include "../gamecore_cells_scalar.h"
// Split-screen co-op content (PC upgrade, setting coop): extra colossus weak points (sigils), from the data in
// coop_sigil_table.h. A sigil is the game's own two pieces, so after the set-up the game's code does the rest: a
// weak-point record appended to the boss work's part table (SCRCharaInitBossWork), and the colossus's own collision
// triangles under it retagged to an attribute naming that record (its first posed frame).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "coop_sigil_table.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/kernel_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/collision/collision_db_header_struct.h"
#include "weak_point_hit_record_struct.h"
#include "boss_chara_work_struct.h"

namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
inline void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult);
inline void GetGeometryPointerWithCollisionDBDataGlobalPoint(::manager::GeometryPointer* out, const int32_t* collResult,
                                                             const float* targetPoint);
inline void ConvertGeometryPointerZNormalMode(::manager::GeometryPointer* dst, const ::manager::GeometryPointer* src);
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);
}  // namespace manager

namespace gamecore {

int bossStatGetActiveBoss();
extern std::int32_t _gameWorkChk(int index);
inline void boot_weakpoint_effect(float strength, float lightRangeScale, float lightIntensityScale,
                                  uint32_t* weakPointRec);

namespace coop_sigils {

inline constexpr std::uint64_t kPartIdMask = 0x3F0ULL;
inline constexpr std::uint64_t kDamageBit = 0x8ULL;
inline constexpr std::uint64_t kWeakMask = 0xC000ULL << 40;
inline constexpr std::uint64_t kHardBit = 0x8000ULL << 41;
inline constexpr std::uint64_t kTrigMask = 0xF800ULL << 20;
inline constexpr int kPartSize = 0x58;
// The save-area rows (BossSaveArea::parts, +0x24 + 8n) that fit below the next cell.
inline constexpr int kSaveRows =
    static_cast<int>((cell::gamecore::activeBossStatusRow - cell::gamecore::backStageBossSaveArea - 0x28u) / 8u);
// The group the sword's light and proximity glow search (GetCollisionDBGroupCallBack in computeCollisionLerp).
inline constexpr std::uint32_t kWeakSearchGroup =
    cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, weakPointColiGroup);
inline constexpr int kMaxSigils = 4;
// The packed links of a part record: +0x20 blood LWS, +0x44..+0x50 the CLUTs, +0x54 the trigger condition.
inline constexpr int kLinkFields = 6;
inline constexpr std::uint32_t kLinkOffsets[kLinkFields] = {0x20u, 0x44u, 0x48u, 0x4Cu, 0x50u, 0x54u};
inline constexpr int kMaxSurfaces = 256;
// One WeakPointEffectParams per glowing sigil, 0x80 apart: the effect keeps the address of its hitGeom.
inline constexpr std::uint32_t kGlowRecordStride = 0x80;
static_assert(sizeof(::gamecore::WeakPointEffectParams) <= kGlowRecordStride);

inline std::uint32_t rd32(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}
inline float rdf(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<float>(a);
}
inline std::uint64_t rd64(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint64_t>(a);
}

// A low-4GB arena block, never freed; buffers are reused per key.
inline std::uint32_t arenaAlloc(std::uint32_t size) {
    static std::uint32_t base = 0, cursor = 0, end = 0;
    if (base == 0) {
        base = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x40000, 0x40));
        cursor = base;
        end = base + 0x40000u;
    }
    size = (size + 0x3Fu) & ~0x3Fu;
    if (base == 0 || cursor + size > end)
        return 0;
    const std::uint32_t p = cursor;
    cursor += size;
    return p;
}

inline std::uint32_t layoutOf(std::uint32_t obj) {
    return static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj))));
}
inline std::uint32_t collInfoOf(std::uint32_t obj) {
    const std::uint32_t lc = obj != 0 ? layoutOf(obj) : 0u;
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    const std::uint32_t res = lc != 0 ? lcObj->collisionData.addr : 0u;
    return res != 0 ? rd32(res + 0x20u) : 0u;
}
inline std::uint32_t attrCount(std::uint32_t collInfoRaw) {
    ::manager::CollisionDbHeader* const collInfo = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(collInfoRaw);
    return static_cast<std::uint32_t>(collInfo->attributeCount);
}

// One collision triangle of an object: compact ones (packed bit 31) are stored per group, full ones name a
// {group, vertex} pair per corner (group -1: a weighted vertex) in the collision data's +0x18 records.
struct Tri {
    int gi = 0, s = 0;
    bool full = false, wide = true;  // wide: the attribute index is a u32 (else u16)
    std::uint32_t cell = 0;          // the attribute index's address
    std::uint32_t packed() const {
        return (full ? 0u : ::manager::kCollisionSurfInGroup) |
               (static_cast<std::uint32_t>(gi) << ::manager::kCollisionSurfGroupShift) | static_cast<std::uint32_t>(s);
    }
    std::uint32_t attrIndex() const { return wide ? rd32(cell) : *::kernel::ps2mem::ps2ptr<std::uint16_t>(cell); }
    void setAttrIndex(std::uint32_t idx) const {
        if (wide)
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell) = idx;
        else
            *::kernel::ps2mem::ps2ptr<std::uint16_t>(cell) = static_cast<std::uint16_t>(idx);
    }
};

template <class F> inline void forEachTri(std::uint32_t collInfoRaw, F&& fn) {
    ::manager::CollisionDbHeader* const collInfo = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(collInfoRaw);
    const int groups = static_cast<int>(static_cast<std::uint32_t>(collInfo->groupCount));
    const std::uint32_t groupBase = collInfo->groups.addr;
    for (int gi = 0; gi < groups; ++gi) {
        const std::uint32_t g = groupBase + static_cast<std::uint32_t>(gi) * 0x90u;
        if (rd32(g + 4u) == 0)
            continue;
        const bool u16Index = ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbGroup>(g)->compact != 0;
        const std::uint32_t surfData = rd32(g + 0x14u);
        const int compact = static_cast<int>(rd32(g + 0x10u));
        for (int s = 0; s < compact; ++s) {
            Tri t;
            t.gi = gi;
            t.s = s;
            t.wide = !u16Index;
            t.cell = u16Index ? surfData + static_cast<std::uint32_t>(s) * 0x14u
                              : surfData + static_cast<std::uint32_t>(s) * 0x34u + 0x30u;
            fn(t);
        }
        const int full = static_cast<int>(rd32(g + 0x50u));
        const std::uint32_t table = rd32(g + 0x54u);
        for (int s = 0; s < full; ++s) {
            Tri t;
            t.gi = gi;
            t.s = s;
            t.full = true;
            t.cell = collInfo->cornerSurfaces.addr + rd32(table + 4u * static_cast<std::uint32_t>(s)) * 0x40u + 0x3Cu;
            fn(t);
        }
    }
}

// The triangle's centre in world space (the cached bound GetCollisionDBSurfBoundary keeps per frame).
inline void worldCentre(std::uint32_t obj, const Tri& t, float* out) {
    const std::int32_t entry[2] = {static_cast<std::int32_t>(obj), static_cast<std::int32_t>(t.packed())};
    alignas(16) float b[4];
    ::manager::GetCollisionDBSurfBoundary(b, entry);
    out[0] = b[0];
    out[1] = b[1];
    out[2] = b[2];
}

// A world point in node `node`'s frame: the node matrix (layout class +0x15C, the matrix the collision vertices of
// that node are moved by) inverted.
inline bool toNode(std::uint32_t lcRaw, int node, const float* w, float* out) {
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lcRaw);
    const float* m = &lc->nodeMatrices4.get()[node].m[0][0];
    const float d[3] = {w[0] - m[12], w[1] - m[13], w[2] - m[14]};
    const float* a = m;      // column x
    const float* b = m + 4;  // column y
    const float* c = m + 8;  // column z
    const float det =
        a[0] * (b[1] * c[2] - b[2] * c[1]) - b[0] * (a[1] * c[2] - a[2] * c[1]) + c[0] * (a[1] * b[2] - a[2] * b[1]);
    if (!(std::fabs(det) > 1e-8f))
        return false;
    out[0] =
        (d[0] * (b[1] * c[2] - b[2] * c[1]) - b[0] * (d[1] * c[2] - d[2] * c[1]) + c[0] * (d[1] * b[2] - d[2] * b[1])) /
        det;
    out[1] =
        (a[0] * (d[1] * c[2] - d[2] * c[1]) - d[0] * (a[1] * c[2] - a[2] * c[1]) + c[0] * (a[1] * d[2] - a[2] * d[1])) /
        det;
    out[2] =
        (a[0] * (b[1] * d[2] - b[2] * d[1]) - b[0] * (a[1] * d[2] - a[2] * d[1]) + d[0] * (a[1] * b[2] - a[2] * b[1])) /
        det;
    return true;
}

struct Sigil {
    int def = -1;  // kCoopSigils row
    int weakIdx = 0;
    std::uint32_t partId = 0;
    std::uint32_t repPacked = 0;  // the triangle nearest the centre: the glow's geometry pointer
    int surfaces = 0;
    std::vector<std::uint32_t> tris;  // what it was put on (Tri::packed), the nearest first
    bool refused = false;             // the colossus has no room for it
};

// The live colossus with extra sigils: its records (from SCRCharaInitBossWork) and the collision resource its
// triangles were retagged in (from its first posed frame).
struct Live {
    std::uint32_t obj = 0, work = 0, record = 0;
    const char* code = nullptr;
    bool hard = false;
    int firstPart = 0, count = 0;
    Sigil s[kMaxSigils];
    float taken[kMaxSigils] = {};
    bool lit[kMaxSigils] = {};
    std::uint32_t glowOn[kMaxSigils] = {};  // the triangle each glow was last put on
    int frames = 0;                         // of the colossus since its fight began
};
// The first frames of a colossus have it as its model was built, not as it stands: a sigil's point is then nowhere near
// the skin it belongs to. After these it is looked for until the pose has fur there, and at last put on the nearest.
// One of fewer triangles than this also takes the nearest of the same fur around it, up to kWiden of its radius.
inline constexpr int kFewTriangles = 5;
inline constexpr float kWiden = 1.8f;
inline constexpr int kPosedFrame = 6, kSearchEvery = 15, kSearchEnd = 600;

inline Live& live() {
    static Live l;
    return l;
}

// Online: the triangles the machine that controls the colossus put the sigils on, for the colossus numbered `boss` in the
// story, used here in place of this machine's own choice.
struct Given {
    int boss = -1;
    std::vector<std::vector<std::uint32_t>> tris;
};
inline Given& given() {
    static Given g;
    return g;
}
// The attribute the sigils' triangles had, by sigil: a later patch of the same collision data cannot see it any more.
inline std::uint32_t (&plainAttr()) [kMaxSigils] {
    static std::uint32_t a[kMaxSigils] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
    return a;
}

inline const char* activeBossCode() {
    static const char* const kCodes[] = {"MINOTOUR", "MAMMOTH",  "KNIGHT",     "KIRIN", "BIRD", "MINOTOUR_B",
                                         "EEL",      "YAMORI_B", "TORTOISE",   "NARGA", "LEO",  "POSEIDON",
                                         "SNAKE_C",  "CERBERUS", "MINOTOUR_C", "EVIS"};
    const std::uint32_t active = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());
    if (active == 0)
        return nullptr;
    for (const char* c : kCodes) {
        char nm[48];
        std::snprintf(nm, sizeof nm, "BossStatus_%s", c);
        const std::uint32_t imp = ::kernel::xff_import::resolveImport(nm);
        if (imp != 0 && ::kernel::xff_import::rd32(imp) == active)
            return c;
    }
    return nullptr;
}

// AOM_COOP_SIGIL_DUMP: the colossus's records, attributes and skeleton, the weak-point search group's objects and
// (AOM_COOP_SIGIL_TRIS=1) every triangle in the frame of its nearest node, for authoring coop_sigil_table.h.
inline void dump(std::uint32_t obj, std::uint32_t parts, int count, const char* when) {
    const std::uint32_t lc = layoutOf(obj), collInfo = collInfoOf(obj);
    if (lc == 0 || collInfo == 0)
        return;
    const std::uint32_t attrs =
                            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(collInfo))
                                ->attributes.addr,
                        nAttr = attrCount(collInfo);
    const int groups = static_cast<int>(static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(collInfo))->groupCount));
    std::fprintf(stderr, "[coop-sigil] dump (%s) %s obj 0x%08x collInfo 0x%08x nodes %d attrs 0x%08x x %u\n", when,
                 activeBossCode() ? activeBossCode() : "?", static_cast<unsigned>(obj), static_cast<unsigned>(collInfo),
                 groups, static_cast<unsigned>(attrs), static_cast<unsigned>(nAttr));
    for (std::uint32_t a = 0; a < nAttr && a < 160; ++a)
        std::fprintf(stderr, "[coop-sigil]   attr %u 0x%016llx\n", static_cast<unsigned>(a),
                     static_cast<unsigned long long>(rd64(attrs + a * 16u)));
    for (int i = 0; i < count; ++i) {
        const std::uint32_t p = parts + static_cast<std::uint32_t>(i) * kPartSize;
        std::fprintf(stderr,
                     "[coop-sigil]   part %d id 0x%03x stab %.3f weight %.2f special %.2f life %.2f flags 0x%016llx "
                     "angle %.2f\n",
                     i, static_cast<unsigned>(rd32(p)), rdf(p + 4u), rdf(p + 0x14u), rdf(p + 0x18u), rdf(p + 0x1Cu),
                     static_cast<unsigned long long>(rd64(p + 0x28u)), rdf(p + 0x30u));
    }
    const ::kernel::Mat4* const mats =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc))->nodeMatrices4.get();
    for (int gi = 0; gi < groups; ++gi) {
        const float* m = &mats[gi].m[0][0];
        std::fprintf(stderr, "[coop-sigil]   node %d origin (%.2f %.2f %.2f)\n", gi, m[12], m[13], m[14]);
    }
    std::int32_t objs[64];
    const int nObj = ::kernel::isysGroupCollect(static_cast<std::int32_t>(kWeakSearchGroup), objs, 64);
    for (int k = 0; k < nObj && k < 64; ++k) {
        const std::uint32_t o = static_cast<std::uint32_t>(objs[k]);
        const std::uint32_t ci = collInfoOf(o);
        if (ci == 0)
            continue;
        const std::uint32_t at = rd32(ci + 0x34u);
        forEachTri(ci, [&](const Tri& t) {
            const std::uint64_t v = rd64(at + t.attrIndex() * 16u);
            float w[3];
            worldCentre(o, t, w);
            std::fprintf(stderr,
                         "[coop-sigil]   search-group obj 0x%08x type %u tri %d/%d %s attr 0x%016llx world (%.2f %.2f "
                         "%.2f)\n",
                         static_cast<unsigned>(o),
                         static_cast<unsigned>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type), t.gi, t.s,
                         t.full ? "full" : "compact", static_cast<unsigned long long>(v), w[0], w[1], w[2]);
        });
    }
    const char* tris = std::getenv("AOM_COOP_SIGIL_TRIS");
    if (tris == nullptr || *tris != '1')
        return;
    forEachTri(collInfo, [&](const Tri& t) {
        float w[3];
        worldCentre(obj, t, w);
        int best = -1;
        float bd = 0.0f;
        for (int gi = 0; gi < groups; ++gi) {
            const float* m = &mats[gi].m[0][0];
            const float d =
                (w[0] - m[12]) * (w[0] - m[12]) + (w[1] - m[13]) * (w[1] - m[13]) + (w[2] - m[14]) * (w[2] - m[14]);
            if (best < 0 || d < bd) {
                best = gi;
                bd = d;
            }
        }
        float l[3] = {0, 0, 0};
        toNode(lc, best, w, l);
        std::fprintf(stderr,
                     "[coop-sigil]   tri %d/%d %s attr %u world (%.2f %.2f %.2f) node %d local (%.2f %.2f %.2f)\n",
                     t.gi, t.s, t.full ? "full" : "compact", static_cast<unsigned>(t.attrIndex()), w[0], w[1], w[2],
                     best, l[0], l[1], l[2]);
    });
}

// The colossus's collision data is one relocatable block (the collision header, its attribute table and its
// triangles move together when the heap is compacted, and the header's pointers are rebuilt), so a sigil is written
// inside it: each sigil takes one attribute entry no triangle names (an all-zero one first), set to the sigil's
// fur attribute with its part id, bit 3 and weak index (bit 56 in hard mode), and the sigil's triangles (those near
// its centre that carry that fur attribute) are retagged to it.
inline std::uint64_t sigilAttr(const Live& lv, const Sigil& sg, std::uint64_t base) {
    return (base & ~(kPartIdMask | kWeakMask | kHardBit | kTrigMask)) | sg.partId | kDamageBit |
           (static_cast<std::uint64_t>(sg.weakIdx) << 54) | (lv.hard ? kHardBit : 0ULL);
}
inline bool isSigilAttr(const Sigil& sg, std::uint64_t v) {
    return (v & kPartIdMask) == sg.partId && (v & kWeakMask) == (static_cast<std::uint64_t>(sg.weakIdx) << 54);
}

inline Tri triOf(std::uint32_t collInfo, std::uint32_t packed) {
    Tri r;
    forEachTri(collInfo, [&](const Tri& t) {
        if (t.packed() == packed)
            r = t;
    });
    return r;
}

// The attribute of the live colossus's collision data that carries the sigil; none before it is placed.
inline constexpr std::uint32_t kNoAttr = 0xFFFFFFFFu;
inline std::uint32_t carrier(const Sigil& sg, std::uint32_t collInfo) {
    if (sg.surfaces == 0)
        return kNoAttr;
    const Tri t = triOf(collInfo, sg.repPacked);
    const std::uint32_t attrs = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(collInfo)->attributes.addr;
    return t.cell != 0 && isSigilAttr(sg, rd64(attrs + t.attrIndex() * 16u)) ? t.attrIndex() : kNoAttr;
}
inline bool patched(const Live& lv, std::uint32_t collInfo) {
    for (int i = 0; i < lv.count; ++i)
        if (!lv.s[i].refused && carrier(lv.s[i], collInfo) == kNoAttr)
            return false;
    return true;
}

// A sigil the colossus has no room for: its life, which the colossus's own holds, counts as taken.
inline void refuse(Live& lv, int i) {
    lv.s[i].refused = true;
    const std::uint32_t at = static_cast<std::uint32_t>(lv.firstPart + i);
    const std::uint32_t row = rd32(lv.work + 0xE8u) + 0x24u + 8u * at;
    *::kernel::ps2mem::ps2ptr<float>(row) = rdf(rd32(lv.work + 0x10u) + at * kPartSize + 0x1Cu);
}

inline void patch(Live& lv) {
    const std::uint32_t lc = layoutOf(lv.obj), collInfo = collInfoOf(lv.obj);
    if (lc == 0 || collInfo == 0 || ++lv.frames < kPosedFrame || lv.frames % kSearchEvery != 0 || patched(lv, collInfo))
        return;
    const std::uint32_t attrs =
                            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(collInfo))
                                ->attributes.addr,
                        nAttr = attrCount(collInfo);
    const int groups = static_cast<int>(static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(collInfo))->groupCount));

    // A part id any attribute of the colossus already carries, or a weak index an attribute carries that the
    // light can see in this mode (hard mode sees only bit-56 attributes, normal mode only the others), would
    // merge the sigil with a point of the game's: that sigil is not placed. The game's own weak points are the
    // separate objects of kWeakSearchGroup, so their attributes count too.
    bool clash[kMaxSigils] = {};
    const auto check = [&](std::uint64_t v, bool body) {
        for (int i = 0; i < lv.count; ++i) {
            if (body && isSigilAttr(lv.s[i], v))
                continue;  // placed by an earlier patch of this resource
            const bool seen = ((v & kHardBit) != 0) == lv.hard;
            clash[i] = clash[i] || (body && (v & kPartIdMask) == lv.s[i].partId) ||
                       (seen && (v & kWeakMask) == (static_cast<std::uint64_t>(lv.s[i].weakIdx) << 54));
        }
    };
    static std::uint16_t refs[4096];
    if (nAttr > 4096)
        return;
    std::memset(refs, 0, sizeof refs);
    forEachTri(collInfo, [&](const Tri& t) {
        if (t.attrIndex() < nAttr)
            ++refs[t.attrIndex()];
    });
    for (std::uint32_t a = 0; a < nAttr; ++a)
        if (refs[a] != 0)
            check(rd64(attrs + a * 16u), true);
    std::int32_t others[64];
    const int nOthers = ::kernel::isysGroupCollect(static_cast<std::int32_t>(kWeakSearchGroup), others, 64);
    for (int k = 0; k < nOthers && k < 64; ++k) {
        const std::uint32_t ci = collInfoOf(static_cast<std::uint32_t>(others[k]));
        if (ci == 0 || ci == collInfo)
            continue;
        for (std::uint32_t a = 0; a < attrCount(ci); ++a)
            check(rd64(rd32(ci + 0x34u) + a * 16u), false);
    }

    std::uint32_t used[kMaxSigils] = {};  // the entry each sigil writes
    for (int i = 0; i < lv.count; ++i) {
        Sigil& sg = lv.s[i];
        const CoopSigilDef& def = kCoopSigils[sg.def];
        if (sg.refused)
            continue;
        if (const std::uint32_t at = carrier(sg, collInfo); at != kNoAttr) {
            used[i] = at;
            continue;
        }
        sg.surfaces = 0;
        sg.repPacked = 0;
        std::vector<std::uint32_t> kept;  // put on in an earlier fight, in collision data that stayed
        forEachTri(collInfo, [&](const Tri& t) {
            if (t.attrIndex() < nAttr && isSigilAttr(sg, rd64(attrs + t.attrIndex() * 16u))) {
                kept.push_back(t.packed());
                used[i] = t.attrIndex();
            }
        });
        if (!kept.empty()) {
            sg.surfaces = static_cast<int>(kept.size());
            sg.repPacked = kept.front();
            sg.tris = std::move(kept);
            continue;
        }
        if (clash[i] || def.group < 0 || def.group >= groups) {
            std::fprintf(stderr, "[coop-sigil] %s sigil %d not placed: %s\n", lv.code, i,
                         clash[i] ? "its part id or weak index is in use" : "no such node");
            refuse(lv, i);
            continue;
        }
        // The triangles near the centre, and their commonest attribute (a fur one first): the sigil's attribute.
        static Tri near[kMaxSurfaces];
        static float dist[kMaxSurfaces];
        int nNear = 0;
        std::uint32_t entry = 0xFFFFFFFFu;  // an entry an earlier patch already wrote
        const std::vector<std::uint32_t>* const told =
            given().boss == _gameWorkChk(8) && i < static_cast<int>(given().tris.size()) && !given().tris[i].empty()
                ? &given().tris[i]
            : !sg.tris.empty() ? &sg.tris
                               : nullptr;
        const auto distance2 = [&](const Tri& t) {
            float w[3], l[3];
            worldCentre(lv.obj, t, w);
            if (!toNode(lc, def.group, w, l))
                return 1e30f;
            const float dx = l[0] - def.offset[0], dy = l[1] - def.offset[1], dz = l[2] - def.offset[2];
            return dx * dx + dy * dy + dz * dz;
        };
        float reach2 = def.radius * def.radius, nearest2 = 1e30f;  // the nearest fur
        if (told == nullptr) {
            forEachTri(collInfo, [&](const Tri& t) {
                const std::uint32_t ai = t.attrIndex();
                const std::uint64_t v = ai < nAttr ? rd64(attrs + ai * 16u) : 0u;
                if ((v & 0x3000ULL) == 0x3000ULL && (v & (kWeakMask | kTrigMask)) == 0)
                    nearest2 = std::min(nearest2, distance2(t));
            });
            if (nearest2 > reach2) {
                if (lv.frames < kSearchEnd)
                    continue;
                const float reach = std::sqrt(nearest2) + 0.6f * def.radius;
                reach2 = reach * reach;
            }
        }
        forEachTri(collInfo, [&](const Tri& t) {
            const std::uint32_t ai = t.attrIndex();
            if (nNear >= kMaxSurfaces || ai >= nAttr)
                return;
            float d2;
            if (told != nullptr) {
                const auto at = std::find(told->begin(), told->end(), t.packed());
                if (at == told->end())
                    return;
                d2 = static_cast<float>(at - told->begin());
            } else {
                d2 = distance2(t);
                if (d2 > reach2 * kWiden * kWiden)
                    return;
            }
            const std::uint64_t v = rd64(attrs + ai * 16u);
            if (isSigilAttr(sg, v))
                entry = ai;
            else if ((v & (kWeakMask | kTrigMask)) != 0)
                return;
            for (int o = 0; o < i; ++o)
                if (used[o] == ai)
                    return;
            near[nNear] = t;
            dist[nNear++] = d2;
        });
        std::uint32_t base = 0xFFFFFFFFu;
        if (entry == 0xFFFFFFFFu) {
            int bestScore = -1;
            for (int a = 0; a < nNear; ++a) {
                if (told == nullptr && dist[a] > reach2)
                    continue;
                const std::uint32_t ai = near[a].attrIndex();
                int n = 0;
                for (int b = 0; b < nNear; ++b)
                    n += near[b].attrIndex() == ai && (told != nullptr || dist[b] <= reach2);
                const int score = n + (((rd64(attrs + ai * 16u) & 0x3000ULL) == 0x3000ULL) ? 10000 : 0);
                if (score > bestScore) {
                    bestScore = score;
                    base = ai;
                }
            }
            for (std::uint32_t a = 0; a < nAttr && entry == 0xFFFFFFFFu; ++a)
                if (refs[a] == 0 && rd64(attrs + a * 16u) == 0 && rd64(attrs + a * 16u + 8u) == 0)
                    entry = a;
            for (std::uint32_t a = 0; a < nAttr && entry == 0xFFFFFFFFu; ++a)
                if (refs[a] == 0 && a != 0)
                    entry = a;
            if (base == 0xFFFFFFFFu || entry == 0xFFFFFFFFu) {
                std::fprintf(stderr, "[coop-sigil] %s sigil %d not placed: %s\n", lv.code, i,
                             base == 0xFFFFFFFFu ? "no triangle near its centre" : "no free attribute entry");
                refuse(lv, i);
                continue;
            }
            const std::uint32_t at = attrs + entry * 16u;
            *::kernel::ps2mem::ps2ptr<std::uint64_t>(at) = sigilAttr(lv, sg, rd64(attrs + base * 16u));
            *::kernel::ps2mem::ps2ptr<std::uint64_t>(at + 8u) = rd64(attrs + base * 16u + 8u);
            refs[entry] = 1;
            plainAttr()[i] = base;
        }
        used[i] = entry;
        std::vector<std::uint32_t> on;
        static int order[kMaxSurfaces];
        for (int a = 0; a < nNear; ++a)
            order[a] = a;
        std::sort(order, order + nNear, [&](int a, int b) { return dist[a] < dist[b]; });
        float best = -1.0f;
        for (int k = 0; k < nNear; ++k) {
            const int a = order[k];
            const std::uint32_t ai = near[a].attrIndex();
            if ((ai != entry && ai != base) || (told == nullptr && dist[a] > reach2 && sg.surfaces >= kFewTriangles))
                continue;
            near[a].setAttrIndex(entry);
            ++sg.surfaces;
            on.push_back(near[a].packed());
            if (best < 0.0f || dist[a] < best) {
                best = dist[a];
                sg.repPacked = near[a].packed();
                std::swap(on.front(), on.back());
            }
        }
        sg.tris = std::move(on);
        std::fprintf(stderr,
                     "[coop-sigil] %s obj 0x%08x: sigil %d on node %d, %d triangle(s), weak index %d, part id 0x%03x, "
                     "attribute %u = 0x%016llx (from %d)\n",
                     lv.code, static_cast<unsigned>(lv.obj), i, def.group, sg.surfaces, sg.weakIdx,
                     static_cast<unsigned>(sg.partId), static_cast<unsigned>(entry),
                     static_cast<unsigned long long>(rd64(attrs + entry * 16u)),
                     base == 0xFFFFFFFFu ? -1 : static_cast<int>(base));
    }

    // The light and the proximity glow search only kWeakSearchGroup (the game's sigils are separate objects in
    // it); the colossus joins it so they find the retagged triangles.
    std::int32_t objs[64];
    const int n = ::kernel::isysGroupCollect(static_cast<std::int32_t>(kWeakSearchGroup), objs, 64);
    bool member = false;
    for (int k = 0; k < n && k < 64; ++k)
        member = member || static_cast<std::uint32_t>(objs[k]) == lv.obj;
    if (!member) {
        ::kernel::isysAddGroupWithLinkParam(static_cast<std::int32_t>(lv.obj),
                                            static_cast<std::int32_t>(kWeakSearchGroup), 0, 0);
        std::fprintf(stderr, "[coop-sigil] %s obj 0x%08x joined the weak-point search group\n", lv.code,
                     static_cast<unsigned>(lv.obj));
    }
}

// Gives the sigils' triangles their own attribute back.
inline void unpatch(Live& lv) {
    const std::uint32_t collInfo = collInfoOf(lv.obj);
    if (collInfo == 0)
        return;
    const std::uint32_t attrs = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(collInfo)->attributes.addr;
    for (int i = 0; i < lv.count; ++i) {
        Sigil& sg = lv.s[i];
        const std::uint32_t entry = carrier(sg, collInfo);
        if (entry == kNoAttr || plainAttr()[i] >= attrCount(collInfo))
            continue;
        forEachTri(collInfo, [&](const Tri& t) {
            if (t.attrIndex() == entry)
                t.setAttrIndex(plainAttr()[i]);
        });
        std::memset(::kernel::ps2mem::ps2ptr<std::uint8_t>(attrs + entry * 16u), 0, 16);
        sg.surfaces = 0;
    }
}

}  // namespace coop_sigils

// The triangles of each extra sigil of `obj`; none for one not placed yet.
// Name invented: not in the binary
inline std::vector<std::vector<std::uint32_t>> coopSigilsPlaced(std::uint32_t obj) {
    const coop_sigils::Live& lv = coop_sigils::live();
    std::vector<std::vector<std::uint32_t>> out;
    if (obj != 0 && lv.obj == obj)
        for (int i = 0; i < lv.count; ++i)
            out.push_back(lv.s[i].tris);
    return out;
}

// Places the extra sigils of the story's colossus `boss` on these triangles, now or once it is up here; one without
// triangles stays as it is.
// Name invented: not in the binary
inline void coopSigilsTake(int boss, const std::vector<std::vector<std::uint32_t>>& tris) {
    namespace cs = coop_sigils;
    cs::given() = {boss, tris};
    cs::Live& lv = cs::live();
    if (_gameWorkChk(8) != boss || ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kBossGroup) != lv.obj)
        return;
    std::vector<std::vector<std::uint32_t>> here = coopSigilsPlaced(lv.obj), there = tris;
    for (auto* const all : {&here, &there})
        for (std::vector<std::uint32_t>& one : *all)
            std::sort(one.begin(), one.end());
    for (std::size_t i = 0; i < here.size() && i < there.size(); ++i)
        if (!there[i].empty() && here[i] != there[i]) {
            cs::unpatch(lv);
            return;
        }
}

inline bool coopSigilCentre(int i, float* out);

// SCRCharaInitBossWork, once the part table (+0x10, +0x54 records) and the base life are read: in Co-op Hard, the
// colossus's coop_sigil_table.h rows become weak-point records appended to a copy of the part table (a free weak
// index and part id each). Returns the base life, raised by each vital sigil's life.
// Name invented: not in the binary
inline float coopSigilsExtend(int* work, void* obj, float baseLife, bool hard) {
    namespace cs = coop_sigils;
    cs::Live& lv = cs::live();
    if (!::kernel::platform::coopHardOn() || obj == nullptr)
        return baseLife;
    const char* const code = cs::activeBossCode();
    if (code == nullptr)
        return baseLife;
    const std::uint32_t o = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj));
    std::uint32_t* const words = reinterpret_cast<std::uint32_t*>(work);
    const std::uint32_t parts = words[4];
    const int count = static_cast<int>(words[0x15]);
    if (parts == 0 || count <= 0)
        return baseLife;
    if (const char* e = std::getenv("AOM_COOP_SIGIL_DUMP"); e != nullptr && std::atoi(e) == 1)
        cs::dump(o, parts, count, "init");

    int tmpl = -1;
    bool idUsed[64] = {}, weakUsed[4] = {true, false, false, false};
    for (int i = 0; i < count; ++i) {
        const std::uint32_t p = parts + static_cast<std::uint32_t>(i) * cs::kPartSize;
        idUsed[(cs::rd32(p) & cs::kPartIdMask) >> 4] = true;
        weakUsed[(cs::rd64(p + 0x28u) & cs::kWeakMask) >> 54] = true;
        if (tmpl < 0 && (cs::rd64(p + 0x28u) & cs::kWeakMask) != 0)
            tmpl = i;
    }
    idUsed[0] = true;
    if (tmpl < 0)
        return baseLife;
    // Part ids and weak indices the collision attributes carry with no record (the colossus's own and its sigil
    // objects'): patch() would refuse a sigil that took one.
    const auto markAttrs = [&](std::uint32_t ci) {
        for (std::uint32_t a = 0; ci != 0 && a < cs::attrCount(ci); ++a) {
            const std::uint64_t v = cs::rd64(cs::rd32(ci + 0x34u) + a * 16u);
            bool ours = false;  // written by an earlier fight's patch of this colossus
            for (int i = 0; i < lv.count && lv.obj == o; ++i)
                ours = ours || cs::isSigilAttr(lv.s[i], v);
            if (v == 0 || ours)
                continue;
            idUsed[(v & cs::kPartIdMask) >> 4] = true;
            if (((v & cs::kHardBit) != 0) == hard)
                weakUsed[(v & cs::kWeakMask) >> 54] = true;
        }
    };
    markAttrs(cs::collInfoOf(o));
    std::int32_t group[64];
    const int nGroup = ::kernel::isysGroupCollect(static_cast<std::int32_t>(cs::kWeakSearchGroup), group, 64);
    for (int k = 0; k < nGroup && k < 64; ++k)
        if (static_cast<std::uint32_t>(group[k]) != o)
            markAttrs(cs::collInfoOf(static_cast<std::uint32_t>(group[k])));

    cs::Live next;
    next.obj = o;
    next.work = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    next.code = code;
    next.hard = hard;
    next.firstPart = count;
    for (int d = 0; d < static_cast<int>(sizeof kCoopSigils / sizeof kCoopSigils[0]) && next.count < cs::kMaxSigils;
         ++d) {
        if (std::strcmp(kCoopSigils[d].boss, code) != 0 || kCoopSigils[d].group < 0)
            continue;
        int weak = 0;
        for (int k = 3; k >= 1 && weak == 0; --k)
            if (!weakUsed[k])
                weak = k;
        std::uint32_t id = 0;
        for (std::uint32_t k = 1; k < 64 && id == 0; ++k)
            if (!idUsed[k])
                id = k << 4;
        if (weak == 0 || id == 0) {
            std::fprintf(stderr, "[coop-sigil] %s row %d skipped: no free %s\n", code, d,
                         weak == 0 ? "weak index (the game's limit is three)" : "part id");
            continue;
        }
        weakUsed[weak] = true;
        idUsed[id >> 4] = true;
        cs::Sigil& sg = next.s[next.count++];
        sg.def = d;
        sg.weakIdx = weak;
        sg.partId = id;
    }
    if (next.count == 0)
        return baseLife;
    if (count + next.count > cs::kSaveRows) {
        std::fprintf(stderr, "[coop-sigil] %s: %d parts leave no save-area rows\n", code, count);
        return baseLife;
    }

    // The copy is keyed by the definition's table: the same colossus reuses it at every restart. The block holds the
    // link cells of the copied records first (see below), then the records.
    static std::uint32_t keyOf[4] = {}, bufOf[4] = {}, sizeOf[4] = {};
    const std::uint32_t linkBytes = (static_cast<std::uint32_t>(count) * cs::kLinkFields * 4u + 0xFu) & ~0xFu;
    const std::uint32_t bytes = linkBytes + static_cast<std::uint32_t>(count + next.count) * cs::kPartSize;
    std::uint32_t buf = 0;
    for (int i = 0; i < 4 && buf == 0; ++i)
        if (keyOf[i] == parts && sizeOf[i] >= bytes)
            buf = bufOf[i];
    if (buf == 0) {
        buf = cs::arenaAlloc(bytes);
        for (int i = 0; i < 4 && buf != 0; ++i)
            if (keyOf[i] == 0 || keyOf[i] == parts) {
                keyOf[i] = parts;
                bufOf[i] = buf;
                sizeOf[i] = bytes;
                break;
            }
    }
    if (buf == 0)
        return baseLife;
    const std::uint32_t links = buf;
    buf += linkBytes;
    std::memcpy(::kernel::ps2mem::ps2ptr<std::uint8_t>(buf), ::kernel::ps2mem::ps2ptr<std::uint8_t>(parts),
                static_cast<std::size_t>(count) * cs::kPartSize);
    // A link (blood LWS, the CLUTs, the trigger condition) names its owner through a cell (word & 0x3FFFF) bytes
    // below itself, so a copied record's links would read whatever lies below the copy: each gets its own cell in
    // the block, holding the owner the original's cell holds.
    for (int i = 0; i < count; ++i)
        for (int k = 0; k < cs::kLinkFields; ++k) {
            const std::uint32_t src = parts + static_cast<std::uint32_t>(i) * cs::kPartSize + cs::kLinkOffsets[k];
            const std::uint32_t dst = buf + static_cast<std::uint32_t>(i) * cs::kPartSize + cs::kLinkOffsets[k];
            const std::uint32_t word = cs::rd32(src), back = word & ::kernel::ps2mem::kBackRefOffsetMask;
            if (back == 0)
                continue;
            const std::uint32_t cell = links + static_cast<std::uint32_t>(i * cs::kLinkFields + k) * 4u;
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(cell) = cs::rd32(src - back);
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(dst) =
                (word & ~::kernel::ps2mem::kBackRefOffsetMask) | (dst - cell);
        }

    const std::uint32_t t = parts + static_cast<std::uint32_t>(tmpl) * cs::kPartSize;
    float* const fw = reinterpret_cast<float*>(work);
    float added = 0.0f;
    for (int i = 0; i < next.count; ++i) {
        const cs::Sigil& sg = next.s[i];
        const CoopSigilDef& def = kCoopSigils[sg.def];
        const std::uint32_t p = buf + static_cast<std::uint32_t>(count + i) * cs::kPartSize;
        std::memcpy(::kernel::ps2mem::ps2ptr<std::uint8_t>(p), ::kernel::ps2mem::ps2ptr<std::uint8_t>(t),
                    cs::kPartSize);
        const float life = cs::rdf(t + 0x18u) * def.life;
        *::kernel::ps2mem::ps2ptr<std::uint32_t>(p) = sg.partId;
        ::gamecore::BossPartsDamage* const part = ::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(p);
        part->vitalLife = life;
        part->maxLife = life;
        // calcDamageClassWeightOutput's strike weights (+4 sword, +8 / +0xC / +0x10 the other damage kinds): a
        // strike takes that share of the point's life, so they set the stabs the sigil costs.
        if (def.stabs > 0.0f)
            for (std::uint32_t k = 4u; k <= 0x10u; k += 4u)
                *::kernel::ps2mem::ps2ptr<float>(p + k) = cs::rdf(t + k) / def.stabs;
        // The template's blood LWS link is relative to its own cell.
        part->bloodLwsRef.word = 0;
        part->weakAttr = (cs::rd64(t + 0x28u) & ~cs::kWeakMask) | (static_cast<std::uint64_t>(sg.weakIdx) << 54);
        part->glowAlpha = 0.0f;
        part->glowHoldTime = -1.0f;                        // the hold timer: "used up" plays the SE once
        for (std::uint32_t k = 0x44u; k < 0x58u; k += 4u)  // the four CLUT links and the trigger condition
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(p + k) = 0;
        if (def.vital)
            added += life;
        fw[0x19] = fw[0x19] < life ? life : fw[0x19];
        fw[0x1A] += life;
        std::fprintf(stderr,
                     "[coop-sigil] %s: part %d (sigil %d) id 0x%03x weak index %d life %.2f (%.2f x part %d's %.2f), "
                     "stabs x%.2f, %s, glow %.2f\n",
                     code, count + i, i, static_cast<unsigned>(sg.partId), sg.weakIdx, life, def.life, tmpl,
                     cs::rdf(t + 0x18u), def.stabs, def.vital ? "vital" : "optional", def.glow);
    }
    words[4] = buf;
    words[0x15] = static_cast<std::uint32_t>(count + next.count);

    next.record = lv.record != 0 ? lv.record : cs::arenaAlloc(cs::kGlowRecordStride * cs::kMaxSigils);
    for (int i = 0; i < next.count; ++i)
        next.taken[i] = cs::rdf(cs::rd32(next.work + 0xE8u) + 0x24u + 8u * static_cast<std::uint32_t>(count + i));
    lv = next;
    std::fprintf(stderr, "[coop-sigil] %s: parts %d -> %d, base life %.2f -> %.2f\n", code, count, count + next.count,
                 baseLife, baseLife + added);
    return baseLife + added;
}

// SCRExecBossPreProcess, every frame of the colossus: the first posed frame retags the sigils' triangles (and again
// whenever the collision data no longer carries them: a reload). An extra sigil has no painted skin to light, so while it has
// life left it holds its weak-point glow slot at its row's strength; a stronger glow in the slot (the sword's light
// or proximity glow on it) is left to run.
// Name invented: not in the binary
inline void coopSigilsGlow(std::uint32_t obj, std::uint32_t work) {
    namespace cs = coop_sigils;
    cs::Live& lv = cs::live();
    static const int dumpAt = [] {
        const char* e = std::getenv("AOM_COOP_SIGIL_DUMP");
        return e != nullptr ? std::atoi(e) : 0;
    }();
    static int calls = 0;
    if (dumpAt > 1 && ++calls % dumpAt == 0 && calls <= 2 * dumpAt)
        cs::dump(obj, cs::rd32(work + 0x10u), static_cast<int>(cs::rd32(work + 0x54u)), "posed");
    if (!::kernel::platform::coopHardOn() || lv.count == 0 || lv.obj != obj || lv.work != work || lv.record == 0)
        return;
    if (!(cs::rdf(work + 0x44u) > 0.0f))
        return;
    cs::patch(lv);
    if (weakpointEffectEnable() == 0)
        return;
    const std::uint32_t parts = cs::rd32(work + 0x10u), save = cs::rd32(work + 0xE8u);
    for (int i = 0; i < lv.count; ++i) {
        const cs::Sigil& sg = lv.s[i];
        const float glow = kCoopSigils[sg.def].glow;
        const int part = lv.firstPart + i;
        const std::uint32_t p = parts + static_cast<std::uint32_t>(part) * cs::kPartSize;
        const float taken = cs::rdf(save + 0x24u + 8u * static_cast<std::uint32_t>(part));
        if (taken != lv.taken[i]) {
            std::fprintf(
                stderr,
                "[coop-sigil] sigil %d (part %d) hit: taken %.3f -> %.3f of %.2f, colossus life %.2f / %.2f%s\n", i,
                part, lv.taken[i], taken, cs::rdf(p + 0x1Cu), cs::rdf(work + 0x44u), cs::rdf(work + 0x40u),
                taken >= cs::rdf(p + 0x1Cu) ? " -- used up" : "");
            lv.taken[i] = taken;
        }
        if (!(glow > 0.0f) || sg.surfaces == 0 || !(cs::rdf(p + 0x1Cu) - taken > 0.0f))
            continue;
        const ::gamecore::GlowSlot* const slot = glowSlots() + static_cast<std::uint32_t>(sg.weakIdx - 1);
        const float held = slot->strength;
        if (slot->active != 0 && held > glow) {
            if (!lv.lit[i]) {
                // The nearest player (the player group and P2's object): beyond the proximity glow's reach, only the
                // light lit it.
                float c[3] = {0, 0, 0}, nearest = -1.0f;
                std::int32_t pl[9];
                int np =
                    coopSigilCentre(i, c)
                        ? ::kernel::isysGroupCollect(
                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), pl,
                              8)
                        : 0;
                np = np > 8 ? 8 : np;
                if (np > 0 || coopSigilCentre(i, c))
                    pl[np++] = static_cast<std::int32_t>(::kernel::platform::coop::playerObject(1));
                for (int k = 0; k < np; ++k) {
                    if (pl[k] == 0)
                        continue;
                    const std::uint32_t plc = cs::layoutOf(static_cast<std::uint32_t>(pl[k]));
                    ::manager::LayoutClass* const plcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(plc);
                    if (plc == 0)
                        continue;
                    const float dx = plcObj->pos[0] - c[0], dy = plcObj->pos[1] - c[1], dz = plcObj->pos[2] - c[2];
                    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                    nearest = nearest < 0.0f || d < nearest ? d : nearest;
                }
                std::fprintf(stderr,
                             "[coop-sigil] sigil %d lit by a sword (glow slot %d strength %.2f; nearest player %.1f, "
                             "proximity glow reach %.1f)\n",
                             i, sg.weakIdx - 1, held, nearest, cs::rdf(cell::gamecore::swordGlowDistMax));
            }
            lv.lit[i] = true;
            continue;
        }
        lv.lit[i] = false;
        // One record per sigil: the effect keeps the address of the geometry pointer inside it.
        ::gamecore::WeakPointEffectParams* const rec = ::kernel::ps2mem::ps2ptr<::gamecore::WeakPointEffectParams>(
            lv.record + static_cast<std::uint32_t>(i) * cs::kGlowRecordStride);
        alignas(16) float centre[4] = {0, 0, 0, 1.0f};
        if (slot->active == 0 || lv.glowOn[i] != sg.repPacked) {
            std::memset(rec, 0, cs::kGlowRecordStride);
            rec->kind = sg.weakIdx - 1;
            std::memcpy(&rec->lightRangeScale, ::kernel::ps2mem::ps2ptr<const std::uint8_t>(p + 0x34u), 4);
            std::memcpy(&rec->lightIntensityScale, ::kernel::ps2mem::ps2ptr<const std::uint8_t>(p + 0x38u), 4);
            // On the skin, as the game puts its own: the skin moves away from the node, and a glow that rides the node
            // ends up inside the body.
            coopSigilCentre(i, centre);
            const std::int32_t entry[2] = {static_cast<std::int32_t>(obj), static_cast<std::int32_t>(sg.repPacked)};
            ::manager::GetGeometryPointerWithCollisionDBDataGlobalPoint(&rec->hitGeom, entry, centre);
            lv.glowOn[i] = sg.repPacked;
        }
        const float f2 = rec->lightRangeScale, f3 = rec->lightIntensityScale;
        const bool was = slot->active != 0;
        boot_weakpoint_effect(glow, f2, f3, reinterpret_cast<std::uint32_t*>(rec));
        if (!was && slot->active != 0)
            std::fprintf(stderr, "[coop-sigil] sigil %d glow booted in slot %d at (%.2f %.2f %.2f) strength %.2f\n", i,
                         sg.weakIdx - 1, centre[0], centre[1], centre[2], glow);
    }
}

// Debug harness: the world centre of extra sigil `i` of the live colossus.
// Name invented: not in the binary
inline bool coopSigilCentre(int i, float* out) {
    namespace cs = coop_sigils;
    const cs::Live& lv = cs::live();
    if (i < 0 || i >= lv.count || lv.s[i].surfaces == 0)
        return false;
    cs::Tri t;
    t.full = (lv.s[i].repPacked & ::manager::kCollisionSurfInGroup) == 0;
    t.gi = static_cast<int>((lv.s[i].repPacked >> ::manager::kCollisionSurfGroupShift) &
                            ::manager::kCollisionSurfGroupMask);
    t.s = static_cast<int>(lv.s[i].repPacked & ::manager::kCollisionSurfIndexMask);
    cs::worldCentre(lv.obj, t, out);
    return true;
}

// Debug harness: extra sigil `i`'s table centre in world space (placed or not), and a world point in its node's frame.
// Name invented: not in the binary
inline bool coopSigilAnchor(int i, float* out) {
    namespace cs = coop_sigils;
    const cs::Live& lv = cs::live();
    const std::uint32_t lc = i >= 0 && i < lv.count && lv.obj != 0 ? cs::layoutOf(lv.obj) : 0u;
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0)
        return false;
    const CoopSigilDef& def = kCoopSigils[lv.s[i].def];
    const float* m = &lcObj->nodeMatrices4.get()[def.group].m[0][0];
    for (int k = 0; k < 3; ++k)
        out[k] = m[k] * def.offset[0] + m[4 + k] * def.offset[1] + m[8 + k] * def.offset[2] + m[12 + k];
    return true;
}
// Name invented: not in the binary
inline bool coopSigilLocal(int i, const float* w, float* out) {
    namespace cs = coop_sigils;
    const cs::Live& lv = cs::live();
    const std::uint32_t lc = i >= 0 && i < lv.count && lv.obj != 0 ? cs::layoutOf(lv.obj) : 0u;
    return lc != 0 && cs::toNode(lc, kCoopSigils[lv.s[i].def].group, w, out);
}

}  // namespace gamecore
