// Co-op pickups (PC upgrade, setting coop; no PS2 equivalent): the extra white-tail lizard spots of
// gamecore/player/coop_pickups_data.h, one more point each in its area's point table, their flags host bits;
// and fruit that grows back on the trees coop_fruit_regrow_minutes of play after it was eaten, so both
// players can eat from a tree.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>
#include <SDL.h>
#include "../../gamecore/player/coop_pickups_data.h"
#include "../../gamecore/player/coop_player_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "../../gamecore/script/character_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../gamecore/ai/small_manager_work_struct.h"

namespace gamecore {

namespace coop_pickups {

using ::kernel::ps2mem::ps2ptr;

struct Bits {
    std::uint8_t tail[kLizardCount] = {};  // bit 0: the extra lizard's tail cut (tailsFlagSet)
    std::uint8_t gex[kLizardCount] = {};   // bit 0: the extra lizard gone (gexsFlagSet)
};
inline Bits& bits() {
    static Bits b;
    return b;
}

// A tree whose fruit grows back: the fruit numbers eaten in co-op (fruitsFlagSet's bits) and the play time
// left, in VBlanks of play (vschedGameTime), until their eaten flags are cleared.
inline constexpr int kTrees = 100;  // fruitsFlagSet's tree ids
struct Regrow {
    std::uint32_t mask = 0;
    std::int32_t left = 0;
};
inline Regrow (&regrow()) [kTrees] {
    static Regrow s[kTrees];
    return s;
}

// An area layout object whose point table carries the extra lizard points.
struct AreaTable {
    std::uint32_t obj = 0;
    std::int32_t area = -1;
    std::uint32_t orig = 0;  // the object's own table (obj +0x58)
    std::uint32_t mine = 0;  // orig's points followed by the extras
    std::uint32_t cap = 0;   // bytes allocated at `mine`
};
inline std::vector<AreaTable>& areaTables() {
    static std::vector<AreaTable> s;
    return s;
}
// The flag id of each extra lizard, chosen when its area's table is extended (-1 before).
inline std::int32_t (&lizardIds()) [kLizardCount] {
    static std::int32_t s[kLizardCount];
    static bool init = false;
    if (!init) {
        init = true;
        for (std::int32_t& v : s)
            v = -1;
    }
    return s;
}

inline std::uint32_t rd(std::uint32_t a) {
    return *ps2ptr<std::uint32_t>(a);
}
inline std::uint32_t refBase(std::uint32_t ref) {
    const std::uint32_t tag = rd(ref);
    const std::uint32_t base =
        (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0 ? rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask)) : 0u;
    return base == static_cast<std::uint32_t>(DldSysUndefSymbol) ? 0u : base;
}
// The element a packed reference names: base +0x10 plus index * the class's element size.
inline std::uint32_t refEntry(std::uint32_t ref) {
    const std::uint32_t base = refBase(ref);
    return base != 0 ? rd(base + 16u) +
                           ((rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                               rd(rd(base + 8u) + 12u)
                     : 0u;
}

// Max HP and grip of both players for the log.
inline void growthLine(char* out, std::size_t n) {
    float hp[2] = {0, 0}, grip[2] = {0, 0};
    const int active = ::kernel::platform::coop::activePlayer();
    const float* fw = coopFWork();
    if (active == 0 && fw != nullptr) {
        hp[0] = fw[0x0B];
        grip[0] = fw[0x0C];
    } else {
        hp[0] = coopRecords()[0].maxHp;
        grip[0] = coopRecords()[0].maxGrip;
    }
    coopMaxHpGrip(1, hp[1], grip[1]);
    std::snprintf(out, n, "P1 max HP %.2f grip %.2f | P2 max HP %.2f grip %.2f", hp[0], grip[0], hp[1], grip[1]);
}

inline void reset(const char* why) {
    bits() = Bits{};
    for (Regrow& r : regrow())
        r = Regrow{};
    SDL_Log("[coop-pickup] eaten state cleared (%s)", why);
}

// The block in coop.dat, one per save slot after the slots' 32-byte records: magic "AOMP", version, the image
// hash the slot's record carries, the extra lizards' tail and gone bytes, then the trees still growing fruit
// back: a count and up to kRegrowEntries {tree id, fruit mask, VBlanks of play left}.
inline constexpr std::uint32_t kBlockMagic = 0x504D4F41u;  // "AOMP"
inline constexpr std::uint32_t kBlockVersion = 2;
inline constexpr std::size_t kBlockSize = 512;
inline constexpr int kRegrowEntries = 40;
static_assert(kLizardCount <= 8, "the coop.dat pickup block holds 8 lizards");
static_assert(32 + kRegrowEntries * 12 <= kBlockSize, "the coop.dat pickup block overflows");

inline void writeBlock(std::uint8_t* out, std::uint32_t imageHash) {
    std::memset(out, 0, kBlockSize);
    const std::uint32_t head[3] = {kBlockMagic, kBlockVersion, imageHash};
    std::memcpy(out, head, sizeof head);
    std::memcpy(out + 0x0C, bits().tail, sizeof bits().tail);
    std::memcpy(out + 0x14, bits().gex, sizeof bits().gex);
    std::uint32_t n = 0;
    for (int t = 0; t < kTrees && n < kRegrowEntries; ++t)
        if (regrow()[t].mask != 0) {
            const std::uint32_t e[3] = {static_cast<std::uint32_t>(t), regrow()[t].mask,
                                        static_cast<std::uint32_t>(regrow()[t].left)};
            std::memcpy(out + 0x20 + 12 * n, e, sizeof e);
            ++n;
        }
    std::memcpy(out + 0x1C, &n, 4);
}

// False (and the state cleared) when the block is absent or was written for another image.
inline bool readBlock(const std::uint8_t* in, std::uint32_t imageHash) {
    std::uint32_t head[3] = {};
    std::memcpy(head, in, sizeof head);
    reset("load");
    if (head[0] != kBlockMagic || head[1] != kBlockVersion || head[2] != imageHash)
        return false;
    std::memcpy(bits().tail, in + 0x0C, sizeof bits().tail);
    std::memcpy(bits().gex, in + 0x14, sizeof bits().gex);
    std::uint32_t n = 0;
    std::memcpy(&n, in + 0x1C, 4);
    for (std::uint32_t k = 0; k < n && k < kRegrowEntries; ++k) {
        std::uint32_t e[3] = {};
        std::memcpy(e, in + 0x20 + 12 * k, sizeof e);
        if (e[0] < kTrees)
            regrow()[e[0]] = {e[1], static_cast<std::int32_t>(e[2])};
    }
    return true;
}

// coop_fruit_regrow_minutes: minutes of play after the last fruit of a tree was eaten until it grows back; 0 never.
inline float regrowMinutes() {
    const char* v = ::kernel::platform::setting("AOM_COOP_FRUIT_REGROW_MINUTES");
    if (v == nullptr || *v == 0)
        return 10.0f;
    const float m = static_cast<float>(std::atof(v));
    return m > 0.0f ? m : 0.0f;
}

// VBlanks per second of the play-time clock (vschedGameTime counts one per VBlank while play runs).
inline std::int32_t vblanksPerSecond() {
    return ::kernel::platform::displaymode() == 1 ? 50 : 60;
}

}  // namespace coop_pickups

// tailsFlag* (table 1: area, id), gexsFlag* (2: area, id); op 0 check, 1 set, 2 clear. The host byte holding the
// flag of an extra lizard while co-op is on, its bit in `bit`; null for every other flag, which stays the image's.
inline std::uint8_t* aom_coopPickupFlag(int table, int op, std::int32_t a, std::int32_t b, int& bit) {
    namespace P = coop_pickups;
    if (table == 1 && op == 1 && ::kernel::platform::coop::activePlayer() == 0)  // a tail eaten (handleFruitTailReward)
        stats::count(&stats::Store::tails);
    if (!::kernel::platform::coopOn())
        return nullptr;
    std::uint8_t* at = nullptr;
    int k = -1;
    for (int i = 0; i < P::kLizardCount; ++i)
        if (P::kLizards[i].area == a && P::lizardIds()[i] >= 0 && P::lizardIds()[i] == b) {
            k = i;
            at = table == 1 ? &P::bits().tail[i] : &P::bits().gex[i];
            bit = 0;
        }
    if (table == 1 && op == 1) {  // a tail eaten (handleFruitTailReward): who ate it, and both players' growth
        char line[160];
        P::growthLine(line, sizeof line);
        SDL_Log("[coop-pickup] tail %d/%d eaten by P%d%s: %s", a, b, ::kernel::platform::coop::activePlayer() + 1,
                at != nullptr ? " (extra lizard)" : "", line);
    }
    // searchObjectsInRangeVU0 checks the tail flag when it gives a lizard point a node.
    if (table == 1 && op == 0 && at != nullptr)
        SDL_Log("[coop-pickup] area %d: lizard %d (flag id %d) spawns, tail %s", a, k, b, (*at & 1) ? "cut" : "on");
    return at;
}

// nico_setFruitsFlag, after the eaten flag of fruit `fruit` of tree `tree` was set (run as the eater): in co-op the
// tree grows it back after coop_fruit_regrow_minutes of play, counted from the last fruit eaten on that tree.
inline void aom_coopFruitEaten(std::uint32_t tree, std::uint32_t fruit) {
    namespace P = coop_pickups;
    if (::kernel::platform::coop::activePlayer() == 0)
        stats::count(&stats::Store::fruit);
    if (!::kernel::platform::coopOn() || tree >= static_cast<std::uint32_t>(P::kTrees) || fruit >= 32)
        return;
    char line[160];
    P::growthLine(line, sizeof line);
    const float minutes = P::regrowMinutes();
    if (minutes > 0.0f) {
        P::Regrow& r = P::regrow()[tree];
        r.mask |= 1u << fruit;
        r.left = static_cast<std::int32_t>(minutes * 60.0f * static_cast<float>(P::vblanksPerSecond()));
    }
    SDL_Log("[coop-pickup] fruit %u/%u eaten by P%d, regrows in %.2f min: %s", tree, fruit,
            ::kernel::platform::coop::activePlayer() + 1, minutes, line);
}

// The small manager, each game frame in co-op: the regrow timers run with play time; when one runs out the tree's
// eaten flags of those fruit are cleared, so the tree's next create (its area streaming in again, a reload)
// makes them again. A tree already standing keeps its picked branches until then: the game makes fruit only at
// the create (setScriptAnimationObjChildStatus).
inline void aom_coopFruitRegrowTick() {
    namespace P = coop_pickups;
    static std::int32_t s_last = 0;
    const std::int32_t now = vschedGameTime();
    const std::int32_t delta = (now >= s_last && now - s_last < 600) ? now - s_last : 0;
    s_last = now;
    if (!::kernel::platform::coopOn() || delta == 0)
        return;
    std::uint8_t* const table = ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::fruitsFlags);
    for (int t = 0; t < P::kTrees; ++t) {
        P::Regrow& r = P::regrow()[t];
        if (r.mask == 0)
            continue;
        r.left -= delta;
        if (r.left > 0)
            continue;
        for (int f = 0; f < 32; ++f)
            if ((r.mask >> f) & 1u) {
                const int bit = (t << 5) + f;  // fruitsFlagSet's layout
                table[bit >> 3] = static_cast<std::uint8_t>(table[bit >> 3] & ~(1u << (bit & 7)));
            }
        SDL_Log("[coop-pickup] tree %d: fruit 0x%08x grows back", t, r.mask);
        r = P::Regrow{};
    }
}

// tailsFlagsAllClr: the extra lizards' tails grow back with the others.
inline void aom_coopPickupTailsAllClr() {
    if (::kernel::platform::coopOn())
        std::memset(coop_pickups::bits().tail, 0, sizeof coop_pickups::bits().tail);
}

#if AOM_DEBUG_TOOLS
// The host frame runtime::frameEnd last passed to aom_coopPickupSessionTest.
inline unsigned& pickupHostFrame() {
    static unsigned s = 0;
    return s;
}

// runtime::frameEnd, AOM_COOP_SESSION_AT=<frame> (a test tool): the co-op session cell on from that host frame,
// as the title's Co-op list sets it, so a scripted run saves to and loads from the co-op card with its record.
inline void aom_coopPickupSessionTest(unsigned frame) {
    static std::int32_t s_at = -2;
    if (s_at == -2) {
        const char* e = std::getenv("AOM_COOP_SESSION_AT");
        s_at = e != nullptr ? std::atol(e) : -1;
    }
    pickupHostFrame() = frame;
    if (s_at < 0 || static_cast<std::int32_t>(frame) < s_at)
        return;
    s_at = -1;
    ::kernel::platform::coopSession() = true;
    SDL_Log("[coop-pickup] session test: co-op session on at frame %u, card %s", frame,
            ::kernel::platform::dataPathToUtf8(::kernel::mcHostRoot()).c_str());
}

// AOM_COOP_PICKUP_EAT=<frame>,<tree> (a test tool): from that host frame, the first small-manager tick that finds
// a fruit of tree <tree> in the fruit group (gcGlobalVar+0x2A0) has P2 eat it through the eat motion's own end
// word run as P2 (handleFruitTailReward with P2's item cell pointing at it), the arrow and animation skipped.
inline void aom_coopPickupEatTest() {
    using ::kernel::ps2mem::ps2ptr;
    namespace C = ::kernel::platform::coop;
    static std::int32_t s_at = -2, s_tree = -1, s_n = 0;
    if (s_at == -2) {
        const char* e = std::getenv("AOM_COOP_PICKUP_EAT");
        if (e == nullptr || std::sscanf(e, "%d,%d", &s_at, &s_tree) != 2)
            s_at = -1;
    }
    const std::uint32_t p2 = C::playerObject(1);
    if (s_at < 0 || p2 == 0 || static_cast<std::int32_t>(pickupHostFrame()) < s_at)
        return;
    ++s_n;
    std::uint32_t fruit = 0;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->fruitObjGroup)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        const ::manager::ScriptLwsOriClass* const lws =
            ::manager::GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        const std::uint32_t tree = lws != nullptr ? static_cast<const std::uint32_t>(lws->treeId) : 0u;
        if (fruit == 0 && static_cast<std::int32_t>(tree) == s_tree)
            fruit = static_cast<std::uint32_t>(o);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    if (fruit == 0) {
        if (s_n % 300 == 0)
            SDL_Log("[coop-pickup] eat test: no fruit of tree %d in the fruit group", s_tree);
        return;
    }
    s_at = -1;
    char line[160];
    coop_pickups::growthLine(line, sizeof line);
    SDL_Log("[coop-pickup] eat test: P2 0x%08x eats fruit 0x%08x; before: %s", p2, fruit, line);
    const C::Scope scope(1);
    ::gamecore::PlayerWork* const work = reinterpret_cast<::gamecore::PlayerWork*>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(ps2ptr<std::uint8_t>(p2))));
    work->itemPrevious = fruit;
    handleFruitTailReward(ps2ptr<std::uint8_t>(p2));
    coop_pickups::growthLine(line, sizeof line);
    SDL_Log("[coop-pickup] eat test: after: %s", line);
}
#endif

// The small manager, before its range searches: while co-op is on, the point table of each resident area
// layout (group gcGlobalVar+0x2F4) that has extra lizards is replaced by a copy with those points appended;
// with co-op off every table is put back.
inline void aom_coopPickupsPoints() {
    using ::kernel::ps2mem::ps2ptr;
    namespace P = coop_pickups;
    namespace xi = ::kernel::xff_import;
#if AOM_DEBUG_TOOLS
    aom_coopPickupEatTest();
#endif
    aom_coopFruitRegrowTick();
    std::vector<P::AreaTable>& tabs = P::areaTables();
    if (tabs.empty() && !::kernel::platform::coopOn())
        return;
    static std::uint8_t tmpl[P::kLizardCount][0x30];
    static bool haveTmpl[P::kLizardCount] = {};
    const std::uint32_t typeTable = xi::rd32(xi::resolveImport("SH_SmallAnimalTypeDEFAULT") + 0x10u);
    std::vector<std::uint32_t> present;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup2)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        present.push_back(static_cast<std::uint32_t>(o));
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);

    for (auto it = tabs.begin(); it != tabs.end();) {
        bool here = false;
        for (const std::uint32_t o : present)
            here = here || o == it->obj;
        if (here && P::rd(it->obj + 0x58u) == it->mine && !::kernel::platform::coopOn()) {
            ps2ptr<::gamecore::SmallManagerObj>(it->obj)->layoutPointData.addr = it->orig;
            SDL_Log("[coop-pickup] area %d: point table put back", it->area);
            here = false;
        }
        if (!here || P::rd(it->obj + 0x58u) != it->mine) {
            it->obj = 0;  // the object went (or rewrote its table): the buffer is kept for reuse
            ++it;
            continue;
        }
        ++it;
    }
    if (!::kernel::platform::coopOn())
        return;

    for (const std::uint32_t obj : present) {
        const std::uint32_t pts = P::rd(obj + 0x58u);
        const std::uint32_t desc = P::rd(obj + 0x38u);
        if (pts == 0 || desc == 0)
            continue;
        const std::int32_t area = static_cast<std::int32_t>(P::rd(desc + 0x1Cu));
        bool done = false;
        for (const P::AreaTable& t : tabs)
            done = done || (t.obj == obj && t.mine == pts);
        if (done)
            continue;
        const std::uint32_t count = P::rd(pts);
        for (int i = 0; i < P::kLizardCount; ++i)
            if (P::kLizards[i].templateArea == area && !haveTmpl[i] && P::kLizards[i].templatePoint >= 0 &&
                static_cast<std::uint32_t>(P::kLizards[i].templatePoint) < count) {
                std::memcpy(tmpl[i], ps2ptr<std::uint8_t>(pts + 0x10u + 0x30u * P::kLizards[i].templatePoint), 0x30);
                haveTmpl[i] = true;
            }
        int extras = 0;
        for (int i = 0; i < P::kLizardCount; ++i)
            extras += (P::kLizards[i].area == area && haveTmpl[i]) ? 1 : 0;
        if (extras == 0)
            continue;
        // Flag ids the area's own tracked points use; each extra takes the highest free one.
        std::uint64_t used = 0;
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t p = pts + 0x10u + 0x30u * i;
            const ::gamecore::LayoutPoint* const point = ps2ptr<const ::gamecore::LayoutPoint>(p);
            const std::int16_t type = point->animalType;
            if (ps2ptr<const ::gamecore::SmallAnimalType>(typeTable + static_cast<std::uint32_t>(type) * 0x34u)
                    ->spawnById == 0)
                continue;
            const std::int16_t n = point->idCount, first = point->firstId;
            for (int s = 0; s < n; ++s)
                if (first + s >= 0 && first + s < 64)
                    used |= 1ull << (first + s);
        }
        const std::uint32_t bytes = 0x10u + 0x30u * (count + static_cast<std::uint32_t>(extras));
        P::AreaTable* slot = nullptr;
        for (P::AreaTable& t : tabs)
            if (t.obj == 0 && t.area == area && t.cap >= bytes)
                slot = &t;
        if (slot == nullptr) {
            tabs.push_back(P::AreaTable{});
            slot = &tabs.back();
            slot->area = area;
            slot->cap = bytes;
            slot->mine = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(bytes, 0x10));
        }
        slot->obj = obj;
        slot->orig = pts;
        std::memcpy(ps2ptr<std::uint8_t>(slot->mine), ps2ptr<std::uint8_t>(pts), 0x10u + 0x30u * count);
        std::uint32_t n = count;
        for (int i = 0; i < P::kLizardCount; ++i) {
            if (P::kLizards[i].area != area || !haveTmpl[i])
                continue;
            int id = 63;
            while (id >= 0 && (used & (1ull << id)) != 0)
                --id;
            if (id < 0)
                break;
            used |= 1ull << id;
            P::lizardIds()[i] = id;
            const std::uint32_t p = slot->mine + 0x10u + 0x30u * n;
            std::memcpy(ps2ptr<std::uint8_t>(p), tmpl[i], 0x30);
            std::memcpy(ps2ptr<float>(p), P::kLizards[i].pos, sizeof P::kLizards[i].pos);
            ::gamecore::LayoutPoint* const point = ps2ptr<::gamecore::LayoutPoint>(p);
            point->maxCount = 1;
            point->idCount = 1;
            point->firstId = static_cast<std::int16_t>(id);
            SDL_Log("[coop-pickup] area %d: lizard %d at %.1f %.1f %.1f, point %u, flag id %d, tail %d gone %d", area,
                    i, P::kLizards[i].pos[0], P::kLizards[i].pos[1], P::kLizards[i].pos[2], n, id,
                    P::bits().tail[i] & 1, P::bits().gex[i] & 1);
            ++n;
        }
        *ps2ptr<std::uint32_t>(slot->mine) = n;
        ps2ptr<::gamecore::SmallManagerObj>(obj)->layoutPointData.addr = slot->mine;
    }
}

}  // namespace gamecore
