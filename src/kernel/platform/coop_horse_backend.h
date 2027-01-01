#pragma once
// Split-screen co-op (PC upgrade, setting coop): any player mounts any horse, and a horse carries a driver and one
// passenger (link/bridges/coop_pillion.h). The game's mount rows never ask for a rider, and its horse funnels answer a
// player's own horse whichever one is ridden.
#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/character/control_def_rec_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "coop_colossus_backend.h"

namespace manager {
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
inline std::int32_t GetGeometryPointerObject(GeometryPointer* geoPointer);
}  // namespace manager

namespace kernel {
namespace platform {
namespace coop {

// A player's place on a horse, from the mount row that passes until the player has left the horse's back: the control
// mail that names the horse arrives frames after the first and is undone long before the second.
struct Seat {
    std::uint32_t player = 0, horse = 0;
    int grace = 0;  // frames left for the mount to start
};

inline constexpr int kMountFrames = 10;

inline Seat* seats() {
    static Seat s[kMaxPlayers];
    return s;
}

// The slot's player object (player 1: the faithful group's).
// Name invented: not in the binary
inline std::uint32_t slotPlayer(int slot) {
    return slot == 0 ? groupFirst(kPlayerGroup) : playerObject(slot);
}

inline ::manager::CharacterClass* riderClass(std::uint32_t player) {
    return player != 0 ? ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player)) : nullptr;
}

// A horse no player owns (a mod's) is left out.
// Name invented: not in the binary
inline bool isPlayersHorse(std::uint32_t obj) {
    if (obj == 0)
        return false;
    bool owned = obj == groupFirst(kHorseGroup);
    for (int p = 1; p < kMaxPlayers; ++p)
        owned |= state().horseObj[p] == obj;
    return owned;
}

// The players' horse `player` controls; 0 on foot.
// Name invented: not in the binary
inline std::uint32_t horseUnder(std::uint32_t player) {
    const ::manager::CharacterClass* const cc = riderClass(player);
    const std::uint32_t target = cc != nullptr ? static_cast<std::uint32_t>(cc->controlTarget) : 0u;
    return target != player && isPlayersHorse(target) ? target : 0u;
}

// The slot riding `horse`, the driver's when two do; -1 for none.
// Name invented: not in the binary
inline int riderSlot(std::uint32_t horse) {
    if (horse != 0 && colossusRulesOn())
        for (int p = 0; p < kMaxPlayers; ++p)
            if (const std::uint32_t player = slotPlayer(p);
                horseUnder(player) == horse &&
                !::aom_coopPillion(static_cast<std::int32_t>(player), static_cast<std::int32_t>(horse)))
                return p;
    return -1;
}

// The horse the active player rides, else `own`.
// Name invented: not in the binary
inline std::uint32_t riddenHorse(std::uint32_t own) {
    if (!colossusRulesOn())
        return own;
    const std::uint32_t horse = horseUnder(slotPlayer(activePlayer()));
    return horse != 0 ? horse : own;
}

// Is a player other than `player` on `horse`, getting on it or getting off it?
// Name invented: not in the binary
inline bool othersSeat(std::uint32_t player, std::uint32_t horse) {
    for (int p = 0; horse != 0 && p < kMaxPlayers; ++p) {
        const std::uint32_t other = slotPlayer(p);
        if (other == 0 || other == player)
            continue;
        if ((seats()[p].player == other && seats()[p].horse == horse) || horseUnder(other) == horse)
            return true;
    }
    return false;
}

// May `player` get on behind the driver? Only once the driver is mounted, and with no third player on the horse.
// Name invented: not in the binary
inline bool pillionFree(std::uint32_t player, std::uint32_t horse) {
    if (!::aom_coopPillion(static_cast<std::int32_t>(player), static_cast<std::int32_t>(horse)))
        return false;
    int others = 0;
    for (int p = 0; p < kMaxPlayers; ++p) {
        const std::uint32_t other = slotPlayer(p);
        if (other != 0 && other != player &&
            ((seats()[p].player == other && seats()[p].horse == horse) || horseUnder(other) == horse))
            ++others;
    }
    return others == 1;
}

// Once a frame: a seat is given up when its player neither controls the horse nor is parented to it.
// Name invented: not in the binary
inline void seatTick() {
    for (int p = 0; p < kMaxPlayers; ++p) {
        Seat& s = seats()[p];
        const std::uint32_t player = colossusRulesOn() ? slotPlayer(p) : 0u;
        if (player == 0 || player != s.player)
            s = Seat{};
        if (player == 0)
            continue;
        if (const std::uint32_t horse = horseUnder(player); horse != 0) {
            s = Seat{player, horse, 0};
            continue;
        }
        if (s.horse == 0 || s.grace-- > 0)
            continue;
        ::manager::CharacterClass* const cc = riderClass(player);
        if (cc->layout.hasGeometryPointer == 0 ||
            static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&cc->layout.geometryPointer)) != s.horse)
            s = Seat{};
    }
}

// The control condition `row` tests for a horse surface, found at `hit`: true when it belongs to a mount (its list goes
// on to ask for the jump or grab button; petting asks for neither) and the horse has no place for `obj`. When the rest of
// the list passes too (`eval` tests one condition), `obj` has the horse from now on, so of two players on one frame the
// second is refused.
// Name invented: not in the binary
inline bool mountRefused(std::int32_t obj, ::manager::CharacterClass* cObj, std::int32_t def, std::uint32_t row,
                         ::manager::GeometryPointer* hit,
                         bool (*eval)(std::int32_t, ::manager::CharacterClass*, std::int32_t, std::uint32_t)) {
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::ControlDef* rec = ps2ptr<const ::manager::ControlDef>(row);
    if (static_cast<std::uint64_t>(rec->mask) != ::manager::kCollisionAttrActionMask ||
        (static_cast<std::uint64_t>(rec->compareValue) != ::manager::kCollisionActHorseR &&
         static_cast<std::uint64_t>(rec->compareValue) != ::manager::kCollisionActHorseL) ||
        !colossusRulesOn())
        return false;
    bool mounts = false;
    for (const ::manager::ControlDef* r = rec + 1; !mounts && r->conditionKind != ::manager::kCtrlCondEnd; ++r)
        mounts =
            r->conditionKind == ::manager::kCtrlCondJumpPressed || r->conditionKind == ::manager::kCtrlCondGrabHeldTime;
    if (!mounts)
        return false;
    const std::uint32_t player = static_cast<std::uint32_t>(obj);
    const std::uint32_t horse = static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(hit));
    if (!isPlayersHorse(horse))
        return false;
    if (othersSeat(player, horse) && !pillionFree(player, horse))
        return true;
    std::uint32_t next = row;
    do {
        next += static_cast<std::uint32_t>(sizeof(::manager::ControlDef));
        if (ps2ptr<const ::manager::ControlDef>(next)->conditionKind == ::manager::kCtrlCondEnd) {
            for (int p = 0; p < kMaxPlayers; ++p)
                if (slotPlayer(p) == player && horseUnder(player) == 0)
                    seats()[p] = Seat{player, horse, kMountFrames};
            break;
        }
    } while (eval(obj, cObj, def, next));
    return false;
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
