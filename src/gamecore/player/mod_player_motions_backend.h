#pragma once
// Mods: player motions, transitions and control rows from a mod's asset group, played through the player's own tables,
// the game side of player.motions. Included by mod_player_backend.h. No ported body changes. The group's defs are ordinary sheets the game loads and resolves
// (their references to the game's own sheets go by name hash); what joins them to the player is:
//  - the mod's motions get their transition run (MotionKind +0xD4/+0xD8), as OptimizeMotionOrient gives the game's
//    motions theirs when the player is made: their hit, miss and return rows are found by the game's own search;
//  - a host hook on setupCrossfadeAnimSlot: for the player's character, when the mod's ph_motion_orient has a row from
//    the current motion on the requested key, the game's search runs over the mod's list, else over its own;
//  - a host hook on collisionSubtaskDispatch: while the player is in a control mode the mod replaces, the walk reads
//    the mod's control-mode row in its place (a copy of the game's row on a list with the mod's rows added) and the
//    game's row is put back after it. A mod's own control-mode row (a mode the game has no row for) needs nothing.
#include <cstdint>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "../../kernel/platform/mod_player_lua_backend.h"

namespace manager {
void ccp_collisionSubtaskDispatch(int32_t ownerObj, uint8_t* charClass, int32_t collData, void* data,
                                  uint8_t flag);  // link/bridges/charactrl_wire_bridge.cpp
}
namespace gamecore {
namespace mod_player_rest {
inline bool walkHook(bool motionsOn);  // mod_player_rest_backend.h
}
}  // namespace gamecore

namespace gamecore {
namespace mod_player_motions {

using ::kernel::platform::PlayerCall;
using ::kernel::platform::modhook::Frame;
using ::kernel::ps2mem::ps2ptr;
namespace mc = ::gamecore::mod_colossus;

constexpr std::uint32_t kOrientBytes = sizeof(::manager::MotionOrient);

struct Graft {
    enum class St : std::uint8_t { Off, Loading, Ready, Failed };
    St st = St::Off;
    std::string owner, mod, group, orient, motions, modes, reason;
    std::vector<std::pair<std::string, int>> replace;  // the game's control-mode cell, the mod's control-mode row
    int stage = -1;
    bool held = false;
    std::uint32_t orientSheet = 0, motionSheet = 0, modeSheet = 0;
    std::uint32_t refBlock = 0;  // +0 the mod orient sheet's header (an A-row word), +4 a reference to its row 0
    std::int32_t gameXfade = 0;  // the player's crossfadeMotionListRef when the graft came up
    std::vector<std::pair<std::uint32_t, std::uint32_t>> swaps;  // the game's control-mode row -> the mod's
    struct Run {
        std::uint32_t rec, list, count;  // a mod motion and the +0xD4/+0xD8 it had
    };
    std::vector<Run> runs;
    std::uint32_t lastMotion = 0;
    int entered = 0, searches = 0, walks = 0, ticks = 0, traced = 0, tracing = 0, ridingLogs = 0;
    std::uint32_t lastRequest = 0;
    // A group taken off while the player still played one of its rows: its stage, held until he has left them.
    int lingerStage = -1;
    std::uint32_t lingerMotionSheet = 0, lingerModeSheet = 0;
};
inline Graft& graft() {
    static Graft g;
    return g;
}

inline std::uint32_t sheetOf(const std::string& sym) {
    std::int32_t v = 0;
    if (::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(sym.c_str())) != 1 || v == 0)
        return 0;
    const std::uint32_t sh = static_cast<std::uint32_t>(v);
    return ::kernel::ps2mem::isMapped(sh, 0x14) ? sh : 0u;
}
inline std::uint32_t rowOf(std::uint32_t sheet, std::uint32_t i) {
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sheet);
    return i < h->count ? h->dataAdrs + i * h->type->recordSize : 0u;
}
inline std::uint32_t playerCc() {
    const std::uint32_t p = mc::playerObj();
    return p != 0 ? static_cast<std::uint32_t>(
                        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<std::uint8_t>(p))))
                  : 0u;
}
// The row of a sheet a record is, or -1.
inline int rowIndex(std::uint32_t sheet, std::uint32_t rec) {
    if (sheet == 0 || rec == 0)
        return -1;
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(sheet);
    const std::uint32_t stride = h->type->recordSize;
    if (rec < h->dataAdrs || rec >= h->dataAdrs + h->count * stride || (rec - h->dataAdrs) % stride != 0)
        return -1;
    return static_cast<int>((rec - h->dataAdrs) / stride);
}
// The row of the mod's motion def a record is, or -1.
inline int modMotionIndex(std::uint32_t rec) {
    return rowIndex(graft().motionSheet, rec);
}
inline int modModeIndex(std::uint32_t rec) {
    return rowIndex(graft().modeSheet, rec);
}

// The A-row word a reference field reads its sheet through, or 0.
inline std::uint32_t aSlot(std::uint32_t ref) {
    if (!::kernel::ps2mem::isMapped(ref, 4))
        return 0;
    const std::uint32_t back = mc::rd(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
    return back != 0 && ::kernel::ps2mem::isMapped(ref - back, 4) ? ref - back : 0u;
}
inline bool liveSheet(std::uint32_t sh) {
    return sh != 0 && sh != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol) &&
           ::kernel::ps2mem::isMapped(sh, 0x14);
}
inline bool sameSheetName(std::uint32_t a, std::uint32_t b) {
    const ::kernel::SheetHeader* const x = ps2ptr<::kernel::SheetHeader>(a);
    const ::kernel::SheetHeader* const y = ps2ptr<::kernel::SheetHeader>(b);
    if (x->type.addr != y->type.addr || !::kernel::ps2mem::isMapped(x->name, 1) ||
        !::kernel::ps2mem::isMapped(y->name, 1))
        return false;
    return std::strcmp(ps2ptr<const char>(x->name), ps2ptr<const char>(y->name)) == 0;
}
// The sheets the player's own tables read: the player set is in many groups, and a name resolves to one loaded copy,
// not necessarily the one the player was made from. Collected from the A rows of the player's transition list and of
// its current control-mode row's list.
inline void addSheetsOf(std::uint32_t row, std::uint32_t words, std::vector<std::uint32_t>& out) {
    for (std::uint32_t w = 0; w < words; ++w) {
        const std::uint32_t slot = aSlot(row + 4u * w);
        const std::uint32_t sh = slot != 0 ? mc::rd(slot) : 0u;
        if (liveSheet(sh) && std::find(out.begin(), out.end(), sh) == out.end())
            out.push_back(sh);
    }
}
inline std::vector<std::uint32_t> playerSheets(const ::manager::CharacterClass* cc) {
    std::vector<std::uint32_t> out;
    const std::uint32_t oslot = aSlot(static_cast<std::uint32_t>(cc->crossfadeMotionListRef));
    const std::uint32_t orient = oslot != 0 ? mc::rd(oslot) : 0u;
    if (liveSheet(orient)) {
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(orient);
        for (std::uint32_t i = 0; i < h->count && i < 8192; ++i)
            addSheetsOf(h->dataAdrs + i * kOrientBytes, 3, out);
    }
    const std::uint32_t lslot = aSlot(cc->controlMode);
    const std::uint32_t list = lslot != 0 ? mc::rd(lslot) : 0u;
    if (liveSheet(list)) {
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(list);
        for (std::uint32_t i = 0; i < h->count && i < 1024; ++i)
            addSheetsOf(h->dataAdrs + i * 16u, 4, out);
    }
    return out;
}
// Each A-row word of the group's rows that reads a copy of a sheet the player reads another copy of is pointed at the
// player's copy. -> words changed.
inline int bindToPlayer(std::uint32_t row, std::uint32_t words, const std::vector<std::uint32_t>& mine) {
    int n = 0;
    for (std::uint32_t w = 0; w < words; ++w) {
        const std::uint32_t slot = aSlot(row + 4u * w);
        const std::uint32_t sh = slot != 0 ? mc::rd(slot) : 0u;
        if (!liveSheet(sh) || std::find(mine.begin(), mine.end(), sh) != mine.end())
            continue;
        for (std::uint32_t p : mine)
            if (sameSheetName(sh, p)) {
                mc::wr(slot, p);
                ++n;
                break;
            }
    }
    return n;
}

// setupCrossfadeAnimSlot(buf, cc, snap, anim, matchKey)
inline bool hookCrossfade(Frame& f) {
    using ::kernel::platform::modhook::load;
    Graft& g = graft();
    auto* const cc = load<::manager::CharacterClass*>(f.args[1]);
    if (g.st != Graft::St::Ready || cc == nullptr || cc->crossfadeMotionListRef != g.gameXfade)
        return false;
    const std::uint32_t anim = static_cast<std::uint32_t>(f.args[3].i);
    const std::uint32_t key = static_cast<std::uint32_t>(f.args[4].i);
    const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(g.orientSheet);
    bool mine = false, fromHere = false, onKey = false;
    for (std::uint32_t i = 0; i < h->count && !mine; ++i) {
        const std::uint32_t e = h->dataAdrs + i * kOrientBytes;
        const bool fr = mc::refEntry(e + offsetof(::manager::MotionOrient, fromMotion)) == anim;
        const bool ky = mc::refEntry(e + offsetof(::manager::MotionOrient, oriKind)) == key;
        fromHere = fromHere || fr;
        onKey = onKey || ky;
        mine = fr && ky;
    }
    if (g.traced < 80 && (fromHere || onKey || g.tracing > 0)) {
        ++g.traced;
        std::fprintf(stderr, "[player-motions] search: motion 0x%08x key 0x%08x: the mod's list %s\n", anim, key,
                     mine       ? "turns it"
                     : fromHere ? "has the motion, not the key"
                     : onKey    ? "has the key, not the motion"
                                : "has neither");
    }
    if (!mine)
        return false;
    if (g.searches++ == 0)
        std::fprintf(stderr, "[player-motions] first transition search on the mod's list (motion 0x%08x, key 0x%08x)\n",
                     anim, key);
    cc->crossfadeMotionListRef = static_cast<std::int32_t>(g.refBlock + 4u);
    ::kernel::platform::modhook::g_consume[::aom_mod_id::setupCrossfadeAnimSlot] = 1;
    f.ret.i = ::manager::setupCrossfadeAnimSlot(load<::manager::MotionChangeState*>(f.args[0]), cc,
                                                load<const ::manager::AnimationClass*>(f.args[2]),
                                                static_cast<std::int32_t>(anim), key);
    cc->crossfadeMotionListRef = g.gameXfade;
    return true;
}

// collisionSubtaskDispatch(obj, cc, input, data, flag)
inline bool hookControlWalk(Frame& f) {
    using ::kernel::platform::modhook::load;
    Graft& g = graft();
    auto* const cc = load<::manager::CharacterClass*>(f.args[1]);
    if (g.st != Graft::St::Ready || cc == nullptr)
        return false;
    std::uint32_t mine = 0;
    for (const auto& s : g.swaps)
        if (s.first == cc->controlMode)
            mine = s.second;
    if (mine == 0)
        return false;
    const std::uint32_t game = cc->controlMode;
    if (g.walks++ == 0)
        std::fprintf(stderr, "[player-motions] first control walk on the mod's row 0x%08x (the game's 0x%08x)\n", mine,
                     game);
    cc->controlMode = mine;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::collisionSubtaskDispatch] = 1;
    // The body is in the control-walk TU; its exported entry (link/bridges/charactrl_wire_bridge.cpp) runs it.
    ::manager::ccp_collisionSubtaskDispatch(static_cast<std::int32_t>(f.args[0].i), load<std::uint8_t*>(f.args[1]),
                                            static_cast<std::int32_t>(f.args[2].i), load<void*>(f.args[3]),
                                            static_cast<std::uint8_t>(f.args[4].i));
    if (cc->controlMode == mine)
        cc->controlMode = game;
    if (g.tracing > 0)
        --g.tracing;
    const std::uint32_t req = static_cast<std::uint32_t>(cc->requestedMotion);
    if (cc->motionChangeRequest != 0 && req != g.lastRequest && g.traced < 80) {
        ++g.traced;
        g.lastRequest = req;
        std::fprintf(stderr, "[player-motions] walk: request key 0x%08x mode 0x%08x, motion 0x%08x\n", req,
                     static_cast<std::uint32_t>(cc->requestedMotionParam), cc->animation.curAnimation.addr);
    }
    return true;
}

inline void setHooks(bool on) {
    using ::kernel::platform::modHooksSetHost;
    bool ok = modHooksSetHost("setupCrossfadeAnimSlot", on ? &hookCrossfade : nullptr);
    // the control walk's host hook is shared with the rest spots, which run hookControlWalk from theirs
    ok = ::gamecore::mod_player_rest::walkHook(on) && ok;
    if (!ok)
        std::fprintf(stderr, "[player-motions] the transition search or the control walk is not hookable here\n");
}

inline void fail(const std::string& why) {
    Graft& g = graft();
    g.st = Graft::St::Failed;
    g.reason = why;
    std::fprintf(stderr, "[player-motions] %s: failed: %s\n", g.owner.c_str(), why.c_str());
}

// The group's stage let go on the colossus service fiber: the unload waits for the sheet manager, as the mount's does.
inline void releaseStage(int stage) {
    mc::host().jobs.push_back([stage]() { ::gamecore::mod_stage::release(stage); });
    mc::startService();
}

inline void undo() {
    Graft& g = graft();
    setHooks(false);
    for (const Graft::Run& r : g.runs) {
        ps2ptr<::manager::MotionKind>(r.rec)->shiftList = r.list;
        ps2ptr<::manager::MotionKind>(r.rec)->shiftCount = r.count;
    }
    g.runs.clear();
    const std::uint32_t ccw = playerCc();
    if (g.held && ccw != 0 &&
        (modMotionIndex(ps2ptr<::manager::CharacterClass>(ccw)->animation.curAnimation.addr) >= 0 ||
         modModeIndex(ps2ptr<::manager::CharacterClass>(ccw)->controlMode) >= 0)) {
        // The player still plays a row of the group: its sheets stay loaded until he has left its rows (lingerTick).
        if (g.lingerStage >= 0)
            releaseStage(g.lingerStage);
        g.lingerStage = g.stage;
        g.lingerMotionSheet = g.motionSheet;
        g.lingerModeSheet = g.modeSheet;
        std::fprintf(stderr,
                     "[player-motions] the player is in a mod motion: stage %d stays loaded until he leaves it\n",
                     g.stage);
        g.held = false;
    }
    if (g.held) {
        releaseStage(g.stage);
        g.held = false;
    }
    g.swaps.clear();
    g.orientSheet = g.motionSheet = g.modeSheet = 0;
}
// A group's stage kept while the player played its rows: let go once neither his motion nor his control mode is one
// of them (or he is not in the world).
inline void lingerTick() {
    Graft& g = graft();
    if (g.lingerStage < 0)
        return;
    const std::uint32_t ccw = playerCc();
    if (ccw != 0) {
        const ::manager::CharacterClass* const cc = ps2ptr<::manager::CharacterClass>(ccw);
        if (rowIndex(g.lingerMotionSheet, cc->animation.curAnimation.addr) >= 0 ||
            rowIndex(g.lingerModeSheet, cc->controlMode) >= 0)
            return;
    }
    std::fprintf(stderr, "[player-motions] the player has left the group's motions: stage %d let go\n", g.lingerStage);
    releaseStage(g.lingerStage);
    g.lingerStage = -1;
    g.lingerMotionSheet = g.lingerModeSheet = 0;
}

// On the colossus module's service fiber (mc::host().jobs).
inline void load() {
    Graft& g = graft();
    if (g.st != Graft::St::Loading)
        return;
    const std::uint32_t ccw = playerCc();
    if (ccw == 0)
        return fail("the player is not in the world");
    const int stage = g.stage;
    if (!mc::holdStage(stage))
        return fail("asset group " + g.mod + "/" + g.group + " (stage " + std::to_string(stage) + ") did not load");
    if (g.st != Graft::St::Loading || g.stage != stage) {  // taken off while it loaded
        ::gamecore::mod_stage::release(stage);
        return;
    }
    g.held = true;
    mc::waitFrames(2);
    g.orientSheet = sheetOf("SH_MotionOrient" + g.orient);
    g.motionSheet = sheetOf("SH_PHMotionKind" + g.motions);
    g.modeSheet = g.modes.empty() ? 0u : sheetOf("SH_ControlMode" + g.modes);
    if (g.orientSheet == 0)
        return fail("the group holds no ph_motion_orient " + g.orient);
    if (g.motionSheet == 0)
        return fail("the group holds no ph_motion_def " + g.motions);
    if (!g.modes.empty() && g.modeSheet == 0)
        return fail("the group holds no control-mode " + g.modes);
    // Every reference of the transitions must have found its sheet: a game sheet the group names by hash that is not
    // loaded leaves the row pointing nowhere.
    const ::kernel::SheetHeader* const oh = ps2ptr<::kernel::SheetHeader>(g.orientSheet);
    for (std::uint32_t i = 0; i < oh->count; ++i) {
        const std::uint32_t e = oh->dataAdrs + i * kOrientBytes;
        for (std::uint32_t off : {0u, 4u, 8u})
            if (mc::refEntry(e + off) == 0)
                return fail("transition " + std::to_string(i) + " +" + std::to_string(off) +
                            " names a sheet that is not loaded");
    }
    // Each mod motion's run of transitions (the rows from it, consecutive in the list), as OptimizeMotionOrient
    // gives every motion of the character its run.
    for (std::uint32_t i = 0; i < oh->count;) {
        const std::uint32_t e = oh->dataAdrs + i * kOrientBytes;
        const std::uint32_t from = mc::refEntry(e);
        std::uint32_t n = 1;
        while (i + n < oh->count && mc::refEntry(e + n * kOrientBytes) == from)
            ++n;
        if (modMotionIndex(from) >= 0) {
            ::manager::MotionKind* const mk = ps2ptr<::manager::MotionKind>(from);
            g.runs.push_back({from, mk->shiftList, mk->shiftCount});
            mk->shiftList = e;
            mk->shiftCount = n;
        }
        i += n;
    }
    // The group's references to the game's sheets, onto the copies the player reads.
    const std::vector<std::uint32_t> theirs = playerSheets(ps2ptr<::manager::CharacterClass>(ccw));
    int bound = 0;
    for (std::uint32_t i = 0; i < oh->count; ++i)
        bound += bindToPlayer(oh->dataAdrs + i * kOrientBytes, 3, theirs);
    std::uint32_t playerModes = 0;
    if (g.modeSheet != 0) {
        for (std::uint32_t p : theirs)
            if (ps2ptr<::kernel::SheetHeader>(p)->type.addr == ps2ptr<::kernel::SheetHeader>(g.modeSheet)->type.addr)
                playerModes = p;
        const ::kernel::SheetHeader* const mh = ps2ptr<::kernel::SheetHeader>(g.modeSheet);
        for (std::uint32_t i = 0; i < mh->count; ++i) {
            const std::uint32_t row = mh->dataAdrs + i * mh->type->recordSize;
            bound += bindToPlayer(row, 2, theirs);
            const std::uint32_t lslot = aSlot(row);
            const std::uint32_t list = lslot != 0 ? mc::rd(lslot) : 0u;
            if (!liveSheet(list))
                continue;
            const ::kernel::SheetHeader* const lh = ps2ptr<::kernel::SheetHeader>(list);
            for (std::uint32_t k = 0; k < lh->count; ++k)
                bound += bindToPlayer(lh->dataAdrs + k * 16u, 4, theirs);
        }
    }
    std::fprintf(stderr,
                 "[player-motions] the player reads %zu game sheets; %d of the group's references moved to them\n",
                 theirs.size(), bound);
    // A replaced mode: the player's own row of that cell (its copy of the cell's sheet), found by the row's name
    // string, which the mod's row copies.
    for (const auto& r : g.replace) {
        const std::uint32_t mine = rowOf(g.modeSheet, static_cast<std::uint32_t>(r.second));
        std::uint32_t game = 0;
        if (mine != 0 && playerModes != 0) {
            const ::kernel::SheetHeader* const ph = ps2ptr<::kernel::SheetHeader>(playerModes);
            const std::uint32_t want = mc::rd(mine + 8u);
            for (std::uint32_t k = 0; k < ph->count && game == 0; ++k) {
                const std::uint32_t row = ph->dataAdrs + k * ph->type->recordSize;
                const std::uint32_t name = mc::rd(row + 8u);
                if (::kernel::ps2mem::isMapped(name, 1) && ::kernel::ps2mem::isMapped(want, 1) &&
                    std::strcmp(ps2ptr<const char>(name), ps2ptr<const char>(want)) == 0)
                    game = row;
            }
        }
        const std::uint32_t byCell = mc::recordOf(r.first.c_str());
        std::fprintf(stderr, "[player-motions] %s: the player's row 0x%08x, the cell's 0x%08x\n", r.first.c_str(), game,
                     byCell);
        if (game == 0)
            game = byCell;
        if (game == 0 || mine == 0)
            return fail("control mode " + r.first + " or the mod's row " + std::to_string(r.second) + " is not there");
        g.swaps.emplace_back(game, mine);
    }
    for (const auto& sw : g.swaps) {
        const std::uint32_t lslot = aSlot(sw.second);
        const std::uint32_t list = lslot != 0 ? mc::rd(lslot) : 0u;
        if (!liveSheet(list))
            continue;
        const ::kernel::SheetHeader* const lh = ps2ptr<::kernel::SheetHeader>(list);
        for (std::uint32_t k = 0; k < lh->count && k < 6; ++k) {
            const std::uint32_t row = lh->dataAdrs + k * 16u;
            std::fprintf(stderr, "[player-motions] mod list 0x%08x row %u: condition 0x%08x key 0x%08x mode 0x%08x\n",
                         list, k, mc::refEntry(row), mc::refEntry(row + 8u), mc::refEntry(row + 12u));
        }
    }
    for (std::uint32_t i = 0; i < oh->count; ++i) {
        const std::uint32_t e = oh->dataAdrs + i * kOrientBytes;
        std::fprintf(stderr, "[player-motions] transition %u: from 0x%08x key 0x%08x to 0x%08x\n", i, mc::refEntry(e),
                     mc::refEntry(e + 4u), mc::refEntry(e + 8u));
    }
    g.refBlock = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(0x10, 0x10));
    mc::wr(g.refBlock, g.orientSheet);
    mc::wr(g.refBlock + 4u, 4u);  // row 0, back 4: the word before it
    g.gameXfade = ps2ptr<::manager::CharacterClass>(ccw)->crossfadeMotionListRef;
    g.st = Graft::St::Ready;
    setHooks(true);
    std::fprintf(stderr,
                 "[player-motions] %s: %s/%s ready: %u motions, %u transitions, %u control modes, %zu replaced (stage "
                 "%d)\n",
                 g.owner.c_str(), g.mod.c_str(), g.group.c_str(), ps2ptr<::kernel::SheetHeader>(g.motionSheet)->count,
                 oh->count, g.modeSheet ? ps2ptr<::kernel::SheetHeader>(g.modeSheet)->count : 0u, g.swaps.size(),
                 g.stage);
}

// Once a tick: the player entering or leaving a mod motion, logged.
inline void tick() {
    lingerTick();
    Graft& g = graft();
    if (g.st != Graft::St::Ready)
        return;
    const std::uint32_t ccw = playerCc();
    if (ccw == 0)
        return;
    const ::manager::CharacterClass* const cc = ps2ptr<::manager::CharacterClass>(ccw);
    const std::uint32_t cur = cc->animation.curAnimation.addr;
    if (g.walks > 0 && g.ticks % 120 == 0 && g.ridingLogs < 20) {
        ++g.ridingLogs;
        std::fprintf(stderr, "[player-motions] riding: motion 0x%08x mode 0x%08x\n", cur, cc->controlMode);
    }
    if (++g.ticks % 600 == 0)
        std::fprintf(stderr,
                     "[player-motions] %d control walks on the mod's rows, %d transition searches, %d mod motions\n",
                     g.walks, g.searches, g.entered);
    if (cur == g.lastMotion)
        return;
    const int was = modMotionIndex(g.lastMotion), now = modMotionIndex(cur);
    g.lastMotion = cur;
    if (now >= 0)
        ++g.entered;
    if (now >= 0 || was >= 0)
        std::fprintf(stderr, "[player-motions] motion %s%d -> %s%d, control mode %s%d\n", was >= 0 ? "mod " : "game ",
                     was >= 0 ? was : -1, now >= 0 ? "mod " : "game 0x", now >= 0 ? now : static_cast<int>(cur),
                     modModeIndex(cc->controlMode) >= 0 ? "mod " : "game 0x",
                     modModeIndex(cc->controlMode) >= 0 ? modModeIndex(cc->controlMode)
                                                        : static_cast<int>(cc->controlMode));
}

// op "motions": name = group, orient, motions, modes, then CELL=row per replaced mode, '\x1f' apart.
inline bool start(PlayerCall& c) {
    Graft& g = graft();
    if (g.st == Graft::St::Loading || g.st == Graft::St::Ready) {
        c.err = g.owner == c.owner ? "already on (player.motions(nil) takes it off)"
                                   : "mod " + g.owner + " has player motions on";
        return false;
    }
    std::vector<std::string> parts;
    for (std::size_t at = 0;;) {
        const std::size_t sep = c.name.find('\x1f', at);
        parts.push_back(c.name.substr(at, sep == std::string::npos ? std::string::npos : sep - at));
        if (sep == std::string::npos)
            break;
        at = sep + 1;
    }
    if (parts.size() < 4) {
        c.err = "bad request";
        return false;
    }
    Graft fresh;
    fresh.owner = c.owner;
    fresh.mod = c.owner;
    fresh.group = parts[0];
    if (const std::size_t slash = fresh.group.find('/'); slash != std::string::npos) {
        fresh.mod = fresh.group.substr(0, slash);
        fresh.group = fresh.group.substr(slash + 1);
    }
    fresh.orient = parts[1];
    fresh.motions = parts[2];
    fresh.modes = parts[3];
    for (std::size_t i = 4; i < parts.size(); ++i) {
        const std::size_t eq = parts[i].find('=');
        if (eq == std::string::npos) {
            c.err = "bad replace entry " + parts[i];
            return false;
        }
        fresh.replace.emplace_back(parts[i].substr(0, eq), std::atoi(parts[i].c_str() + eq + 1));
    }
    if (!fresh.replace.empty() && fresh.modes.empty()) {
        c.err = "'replace' needs 'modes', the group's control-mode def";
        return false;
    }
    fresh.stage = ::kernel::nicoOverlay().modGroupSegment(fresh.mod, fresh.group);
    if (fresh.stage < 0) {
        c.err = "no asset group '" + fresh.mod + "/" + fresh.group +
                "' is loaded (mod.json \"groups\" lists them; they load when the game starts)";
        return false;
    }
    if (playerCc() == 0) {
        c.err = "the player is not in the world";
        return false;
    }
    fresh.st = Graft::St::Loading;
    g = std::move(fresh);
    std::fprintf(stderr, "[player-motions] %s: loading %s/%s (stage %d)\n", g.owner.c_str(), g.mod.c_str(),
                 g.group.c_str(), g.stage);
    mc::host().jobs.push_back([]() { load(); });
    return true;
}

inline bool stop(const std::string& owner) {
    Graft& g = graft();
    if (g.st == Graft::St::Off || g.owner != owner)
        return false;
    undo();
    std::fprintf(stderr, "[player-motions] %s: off (%d mod motions entered, %d searches, %d walks)\n", owner.c_str(),
                 g.entered, g.searches, g.walks);
    g = Graft();
    return true;
}

// op "motion_state": out = state index, mod motion row (-1), frame, mod mode row (-1), entered; outStr = reason
inline void state(PlayerCall& c) {
    const Graft& g = graft();
    const std::uint32_t ccw = playerCc();
    const ::manager::CharacterClass* const cc = ccw != 0 ? ps2ptr<::manager::CharacterClass>(ccw) : nullptr;
    c.out.push_back(static_cast<double>(static_cast<int>(g.st)));
    c.out.push_back(cc ? modMotionIndex(cc->animation.curAnimation.addr) : -1);
    c.out.push_back(cc ? cc->animation.animationFrame : 0.0);
    c.out.push_back(cc ? modModeIndex(cc->controlMode) : -1);
    c.out.push_back(g.entered);
    c.outStr = g.reason;
}

}  // namespace mod_player_motions
}  // namespace gamecore
