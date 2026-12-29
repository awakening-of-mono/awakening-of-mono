#pragma once
// Online co-op (setting online; no PS2 equivalent): fruit and lizard tails count for everyone. Each machine keeps its
// own world and its own eaten flags, as its save holds them. Who eats something tells the others; each machine where
// that fruit or tail is not eaten yet marks it eaten, takes it out of its world and gives its player the same max HP
// and grip. One already eaten there was counted there, so nobody gains twice, and nobody falls behind.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>

#include "coop_pickups.h"
#include "net_puppet.h"

namespace gamecore {

inline void aom_netForbiddenFruit(int slot);             // net_garden.h
inline void aom_netGardenNews(const net::PickupMsg& m);  // same
inline void aom_netPickupGain(float maxHp, float maxGrip);
inline void aom_netPickupEaten(bool tail, std::int32_t group, std::int32_t index);

namespace net_pickups {

namespace P = coop_pickups;
namespace net = ::kernel::net;
using ::kernel::ps2mem::ps2ptr;

inline constexpr std::uint8_t kFruit = net::kPickupFruit, kTail = net::kPickupTail;
// A tail's index from here on is an extra lizard of coop_pickups_data.h, whose flag id a machine knows only once that
// area was near.
inline constexpr int kExtraTail = 64;
// HOST CHOICE: how long what another player ate waits for this machine's player to finish eating the same thing.
inline constexpr std::uint32_t kHeldWaitMs = 10000;

struct State {
    float maxHp = 0.0f, maxGrip = 0.0f;  // what the food this machine's player is eating gives
    bool taking = false;                 // the flags are being set for what another player ate
    std::deque<net::PickupMsg> waiting;
    std::uint32_t heldSince = 0;
};
inline State& state() {
    static State s;
    return s;
}

inline PlayerWork* localWork() {
    const std::uint32_t player = ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kPlayerGroup);
    return player != 0 ? static_cast<PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(player))) : nullptr;
}

// Calls fn(object, tree, fruit) for every fruit in the world.
template <class Fn> inline void eachFruit(Fn fn) {
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->fruitObjGroup)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        if (const ::manager::ScriptLwsOriClass* const lws =
                ::manager::GetScrLwsOriClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
            lws != nullptr)
            fn(static_cast<std::uint32_t>(o), static_cast<std::uint32_t>(lws->treeId),
               static_cast<std::uint32_t>(lws->fruitId));
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}

// Calls fn(node) for every lizard that came into the world with its tail.
template <class Fn> inline void eachTail(Fn fn) {
    for (const std::uint32_t pool : {cell::gamecore::smallObjPoolA, cell::gamecore::smallObjPoolB}) {
        const SmallManager* const m = ps2ptr<const SmallManager>(pool);
        for (std::int32_t i = 0; i < m->nodeCount && i < 20; ++i)
            if (const SmallManagerNode& n = m->nodes250[i];
                n.obj != 0 && n.secondPartObj != 0 && n.tailsFlagSet == 0 && n.flagId >= 0)
                fn(n);
    }
}

inline int extraOf(std::int32_t area, std::int32_t id) {
    for (int i = 0; i < P::kLizardCount; ++i)
        if (P::kLizards[i].area == area && P::lizardIds()[i] >= 0 && P::lizardIds()[i] == id)
            return i;
    return -1;
}

inline bool eaten(const net::PickupMsg& m) {
    if (m.kind == kFruit)
        return fruitsFlagChk(m.group, m.index) != 0;
    if (m.index >= kExtraTail)
        return (P::bits().tail[m.index - kExtraTail] & 1) != 0;
    return tailsFlagChk(m.group, m.index) != 0;
}

inline bool same(const net::PickupMsg& m, const SmallManagerNode& n) {
    const int extra = extraOf(n.area, n.flagId);
    return m.kind == kTail && m.group == n.area && m.index == (extra >= 0 ? kExtraTail + extra : n.flagId);
}

// This machine's player has the same thing in its hand: its own bite counts.
inline bool held(const net::PickupMsg& m) {
    const PlayerWork* const work = localWork();
    const std::uint32_t item = work != nullptr ? static_cast<std::uint32_t>(work->itemPrevious) : 0u;
    bool is = false;
    if (item != 0 && m.kind == kFruit)
        eachFruit([&](std::uint32_t obj, std::uint32_t tree, std::uint32_t fruit) {
            is = is || (obj == item && tree == m.group && fruit == m.index);
        });
    else if (item != 0)
        eachTail([&](const SmallManagerNode& n) {
            is = is || (static_cast<std::uint32_t>(n.secondPartObj) == item && same(m, n));
        });
    return is;
}

// As handleFruitTailReward gives it, less what it refills: that is the eater's.
inline void gain(const net::PickupMsg& m) {
    if (m.maxHp != 0.0f)
        ::manager::sePlaySystemSound(static_cast<std::int32_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_hp_max"))));
    if (m.maxGrip != 0.0f)
        ::manager::sePlaySystemSound(static_cast<std::int32_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SeList_grip_max"))));
    addPlayerMaxHp(m.maxHp);
    if (const float shortOf100 = 100.0f - getPlayerMaxHp(); shortOf100 > 0.0f)
        addPlayerMaxHp(shortOf100);
    addPlayerMaxGrip(m.maxGrip);
}

inline void take(const net::PickupMsg& m) {
    State& s = state();
    if (m.kind == kFruit)
        // This machine's clock of play can be behind the eater's: a tree that bears fruit again there does so here.
        if (const P::Regrow& r = P::regrow()[m.group];
            ((r.mask >> m.index) & 1u) != 0 &&
            static_cast<float>(r.left) * 2.0f <
                P::regrowMinutes() * 60.0f * static_cast<float>(P::vblanksPerSecond())) {
            std::uint8_t* const table = ps2ptr<std::uint8_t>(cell::gamecore::fruitsFlags);
            const int bit = (m.group << 5) + m.index;
            table[bit >> 3] = static_cast<std::uint8_t>(table[bit >> 3] & ~(1u << (bit & 7)));
        }
    if (eaten(m)) {
        SDL_Log("[net-item] player %d ate %s %d/%d: eaten here already", m.slot + 1,
                m.kind == kFruit ? "fruit" : "tail", m.group, m.index);
        return;
    }
    s.taking = true;
    if (m.kind == kFruit) {
        fruitsFlagSet(m.group, m.index);
        aom_coopFruitEaten(m.group, m.index);
    } else if (m.index >= kExtraTail) {
        P::bits().tail[m.index - kExtraTail] |= 1;
        setTailCutTime();
    } else {
        tailsFlagSet(m.group, m.index);
        setTailCutTime();
    }
    s.taking = false;
    gain(m);
    SDL_Log("[net-item] player %d ate %s %d/%d: gone here too, max HP %.2f grip %.2f", m.slot + 1,
            m.kind == kFruit ? "fruit" : "tail", m.group, m.index, _gameFWorkChk(0x0b), _gameFWorkChk(0x0c));
}

// What is eaten but still stands here, as another player ate it, is switched off as the game switches off an eaten
// tail: not drawn, and the player's reach skips it. It is not deleted, as the player's work can still name it.
inline void hideEaten() {
    const PlayerWork* const work = localWork();
    const std::uint32_t item = work != nullptr ? static_cast<std::uint32_t>(work->itemPrevious) : 0u;
    const auto hide = [item](std::uint32_t obj) {
        const ::manager::LayoutClass* const l = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj));
        if (obj == item || l == nullptr || l->collisionEnable == 0)
            return;
        ::manager::SetLayoutObjAccessSwitch(static_cast<int>(obj), 0);
        SDL_Log("[net-item] 0x%08x switched off", obj);
    };
    eachFruit([&](std::uint32_t obj, std::uint32_t tree, std::uint32_t fruit) {
        if (tree < static_cast<std::uint32_t>(P::kTrees) && fruit < 32 &&
            fruitsFlagChk(static_cast<int>(tree), static_cast<int>(fruit)) != 0)
            hide(obj);
    });
    eachTail([&](const SmallManagerNode& n) {
        if (tailsFlagChk(n.area, n.flagId) != 0)
            hide(static_cast<std::uint32_t>(n.secondPartObj));
    });
}

#if AOM_DEBUG_TOOLS
// AOM_NET_EAT=<tick>:f|t|g[,...]: from that pad tick on, this machine's player eats the nearest fruit or lizard tail at
// once, through the eat motion's own end word; a tail is shot off first, as an arrow does it. g: what a fruit of the
// garden sends, without one, once AOM_NET_PLAYERS players are in the game.
inline void debugEat() {
    static const char* const env = std::getenv("AOM_NET_EAT");
    static bool done[8] = {};
    const std::uint32_t player = ::kernel::platform::coop::groupFirst(::kernel::platform::coop::kPlayerGroup);
    float me[3];
    if (env == nullptr || player == 0 || !coopObjPos(player, me))
        return;
    int i = 0;
    for (const char* p = env; *p != '\0' && i < 8; ++i) {
        char* end = nullptr;
        const std::uint32_t tick = std::strtoul(p, &end, 10);
        if (end == p || *end != ':')
            return;
        const bool fruit = end[1] == 'f';
        p = end[1] != '\0' && end[2] == ',' ? end + 3 : "";
        const bool garden = end[1] == 'g';
        if (done[i] || ::aom::dbg::padScriptTick() < tick)
            continue;
        if (garden) {
            const char* const all = std::getenv("AOM_NET_PLAYERS");
            int there = 1;
            for (int slot = 0; slot < net::kMaxPlayers; ++slot)
                if (net::PlayerState st; net::onlineSlotPresent(slot) && net::onlineNewestState(slot, st))
                    ++there;
            if (all != nullptr && there < std::atoi(all))
                return;
            done[i] = true;
            aom_netPickupGain(-10.0f, -10.0f);
            aom_netPickupEaten(false, P::kTrees - 1, i);
            return;
        }
        std::uint32_t best = 0;
        const SmallManagerNode* lizard = nullptr;
        float bestD = 1e30f;
        const auto nearer = [&](std::uint32_t obj) {
            float at[3];
            if (!coopObjPos(obj, at))
                return false;
            const float d = (at[0] - me[0]) * (at[0] - me[0]) + (at[2] - me[2]) * (at[2] - me[2]);
            if (d >= bestD)
                return false;
            bestD = d;
            best = obj;
            return true;
        };
        if (fruit)
            eachFruit([&](std::uint32_t obj, std::uint32_t tree, std::uint32_t number) {
                if (tree < static_cast<std::uint32_t>(P::kTrees) &&
                    fruitsFlagChk(static_cast<int>(tree), static_cast<int>(number)) == 0)
                    nearer(obj);
            });
        else
            eachTail([&](const SmallManagerNode& n) {
                if (tailsFlagChk(n.area, n.flagId) == 0 && nearer(static_cast<std::uint32_t>(n.secondPartObj)))
                    lizard = &n;
            });
        static std::uint32_t lastSay = 0;
        if (best == 0) {
            if (SDL_GetTicks() - lastSay > 2000)
                SDL_Log("[net-item] eat test: no %s near", fruit ? "fruit" : "lizard with its tail");
            lastSay = SDL_GetTicks();
            return;
        }
        if (lizard != nullptr) {
            const std::uint32_t dead =
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_GEX_TAIL_DEATH"));
            if (::manager::GetCharacterClass(ps2ptr<std::uint8_t>(best))->controlMode != dead) {
                const std::uint32_t aw =
                    ::manager::GetScriptCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(lizard->obj)))
                        ->aiWork.addr;
                if (const std::uint32_t gex = aw != 0 ? static_cast<std::uint32_t>(ps2ptr<AnimalWork>(aw)->param) : 0u;
                    gex != 0 && ps2ptr<GexCommonWork>(gex)->tailCut == 0)
                    ps2ptr<GexCommonWork>(gex)->tailShot = 1;
                return;
            }
        }
        done[i] = true;
        SDL_Log("[net-item] eat test: %s 0x%08x, %.1f away", fruit ? "fruit" : "tail", best, std::sqrt(bestD));
        localWork()->itemPrevious = static_cast<std::int32_t>(best);
        handleFruitTailReward(ps2ptr<void>(player));
        SDL_Log("[net-item] eat test: max HP %.2f grip %.2f", _gameFWorkChk(0x0b), _gameFWorkChk(0x0c));
        return;
    }
}
#endif

}  // namespace net_pickups

// handleFruitTailReward: what the food gives, for the message its eaten flag sends.
// Name invented: not in the binary
inline void aom_netPickupGain(float maxHp, float maxGrip) {
    net_pickups::state().maxHp = maxHp;
    net_pickups::state().maxGrip = maxGrip;
}

// A fruit's or tail's eaten flag was set: when this machine's player ate it, the others hear of it.
// Name invented: not in the binary
inline void aom_netPickupEaten(bool tail, std::int32_t group, std::int32_t index) {
    namespace np = net_pickups;
    np::State& s = np::state();
    if (!net_puppet::on() || s.taking || ::kernel::platform::coop::activePlayer() != 0 || group < 0 ||
        group >= np::P::kTrees || index < 0)
        return;
    net::PickupMsg m;
    m.slot = net::onlineLocalSlot();
    m.kind = tail ? np::kTail : np::kFruit;
    m.group = static_cast<std::uint16_t>(group);
    const int extra = tail ? np::extraOf(group, index) : -1;
    m.index = static_cast<std::uint8_t>(extra >= 0 ? np::kExtraTail + extra : index);
    m.maxHp = s.maxHp;
    m.maxGrip = s.maxGrip;
    s.maxHp = s.maxGrip = 0.0f;
    net::onlineSendPickup(m);
    if (!tail && m.maxHp < 0.0f)
        aom_netForbiddenFruit(m.slot);
}

// aom_netFrame, once a tick: what the others ate, once this machine's player is in play.
// Name invented: not in the binary
inline void aom_netPickupFrame() {
    namespace np = net_pickups;
    np::State& s = np::state();
    for (net::PickupMsg m; net::onlineNextPickup(m);)
        if (m.kind == net::kPickupGarden || m.kind == net::kPickupGlider)
            aom_netGardenNews(m);
        else if (m.kind == np::kFruit && m.maxHp < 0.0f)  // the garden's is each player's own
            aom_netForbiddenFruit(m.slot);
        else if (m.group < np::P::kTrees && std::isfinite(m.maxHp) && std::isfinite(m.maxGrip) && m.maxHp >= 0.0f &&
                 m.maxGrip >= 0.0f &&
                 (m.kind == np::kFruit ? m.index < 32
                                       : m.kind == np::kTail && m.index < np::kExtraTail + np::P::kLizardCount))
            s.waiting.push_back(m);
    if (np::localWork() == nullptr || ::gameflowState() != 0 || !coopDown::played())
        return;
    if (!s.waiting.empty()) {
        const std::uint32_t now = SDL_GetTicks();
        if (np::held(s.waiting.front()) &&
            (s.heldSince == 0 || net_puppet::elapsed(now, s.heldSince) < np::kHeldWaitMs)) {
            if (s.heldSince == 0)
                s.heldSince = now | 1u;
        } else {
            np::take(s.waiting.front());
            s.waiting.pop_front();
            s.heldSince = 0;
        }
    }
    np::hideEaten();
#if AOM_DEBUG_TOOLS
    np::debugEat();
#endif
}

}  // namespace gamecore
