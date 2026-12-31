#pragma once
// Split-screen co-op (PC upgrade, setting coop): a player mounts only their own horse. The game's mount rows accept any
// horse surface, as one player only ever has one horse.
#include <cstdint>
#include "../../manager/character/control_def_rec_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "coop_colossus_backend.h"

namespace manager {
inline std::int32_t GetGeometryPointerObject(GeometryPointer* geoPointer);
}

namespace kernel {
namespace platform {
namespace coop {

// Is `horse` the horse of a player other than `player`? A horse no player owns (a mod's) is nobody's.
// Name invented: not in the binary
inline bool isOthersHorse(std::uint32_t player, std::uint32_t horse) {
    if (horse == 0)
        return false;
    const State& s = state();
    int rider = player == groupFirst(kPlayerGroup) ? 0 : -1;
    int owner = horse == groupFirst(kHorseGroup) ? 0 : -1;
    for (int p = 1; p < kMaxPlayers; ++p) {
        if (s.playerObj[p] == player)
            rider = p;
        if (s.horseObj[p] == horse)
            owner = p;
    }
    return rider >= 0 && owner >= 0 && rider != owner;
}

// The control condition `row` tests for a horse surface, found at `hit`: true when it belongs to a mount (its list goes
// on to ask for the jump or grab button; petting asks for neither) and the horse is another player's.
// Name invented: not in the binary
inline bool mountRefused(std::uint32_t obj, std::uint32_t row, ::manager::GeometryPointer* hit) {
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::ControlDef* def = ps2ptr<const ::manager::ControlDef>(row);
    if (static_cast<std::uint64_t>(def->mask) != ::manager::kCollisionAttrActionMask ||
        (static_cast<std::uint64_t>(def->compareValue) != ::manager::kCollisionActHorseR &&
         static_cast<std::uint64_t>(def->compareValue) != ::manager::kCollisionActHorseL) ||
        !colossusRulesOn())
        return false;
    bool mounts = false;
    for (++def; !mounts && def->conditionKind != ::manager::kCtrlCondEnd; ++def)
        mounts = def->conditionKind == ::manager::kCtrlCondJumpPressed ||
                 def->conditionKind == ::manager::kCtrlCondGrabHeldTime;
    return mounts && isOthersHorse(obj, static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(hit)));
}

}  // namespace coop
}  // namespace platform
}  // namespace kernel
