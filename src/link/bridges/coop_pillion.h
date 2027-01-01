// Co-op pillion (PC upgrade, setting coop; no PS2 equivalent): two players on one horse. The game keeps one rider
// per horse (character class controlledTarget) while each rider names its horse (controlTarget), and a rider's control
// step also runs its horse's. The rider the horse names is the driver; another one whose controlTarget is that horse is
// the passenger: seated behind, stepped alone, and let go by its own motion, since the horse's rows only
// let go of the driver. When the driver leaves, the passenger becomes the driver.
#pragma once
#include <cmath>
#include <cstdint>
#include <SDL.h>
#include "../../gamecore/player/coop_player_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "coop_down.h"

namespace gamecore {

namespace coop_pillion {

namespace coop = ::kernel::platform::coop;
using ::kernel::ps2mem::ps2ptr;

inline ::manager::CharacterClass* ccOf(std::int32_t obj) {
    return obj != 0 ? ::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj))) : nullptr;
}

// The rider who drives `horse`; 0 when it has none.
inline std::int32_t driverOf(std::int32_t horse) {
    const ::manager::CharacterClass* const hc = ccOf(horse);
    if (hc == nullptr || hc->characterType != ::manager::kCharacterTypeHorse)
        return 0;
    const std::int32_t rider = hc->controlledTarget;
    if (rider == 0 || rider == horse)
        return 0;
    const ::manager::CharacterClass* const rc = ccOf(rider);
    return rc != nullptr && rc->controlTarget == horse ? rider : 0;
}

inline std::int32_t playerObj(int p) {
    return static_cast<std::int32_t>(coop::downPlayerObject(p));
}

// CHOICE: the passenger sits this far behind the driver, in the seat's own frame (the game has one seat).
inline constexpr float kSeatBack = 0.25f;
// CHOICE: the way to and from the place behind the driver, in units a second.
inline constexpr float kSeatSlide = 1.5f;
// CHOICE: how far the raised sword's aim may leave the passenger's facing before the passenger turns on the seat, in
// radians (60 degrees: inside the 85 the pose's own twist allows), and how fast that turn is, in radians a second.
inline constexpr float kTwistReach = 1.0471976f;
inline constexpr float kSeatTurn = 6.0f;

struct Seat {
    std::int32_t horse = 0;  // the horse this player was last seen seated on
    float back = 0.0f;
    float turn = 0.0f;  // the passenger's yaw on the seat, 0 facing ahead
    bool passenger = false;
};
inline Seat& seat(int p) {
    static Seat s[coop::kMaxPlayers];
    return s[p];
}

// The motion that plays keeps its root on the seat: riding, the bow, a weapon change, and the start of a fall.
inline bool seated(const ::manager::CharacterClass* rc) {
    return rc->curMotionRootDyn != 0 && rc->curMotionRootDyn == ::manager::MotRootDyn_CHARNODE_PARENT;
}

// Another player still sits on `horse`, linked to it or not: a driver getting off or falling keeps the seat a while.
inline bool seatTaken(int p, std::int32_t horse) {
    for (int k = 0; k < coop::kMaxPlayers; ++k) {
        ::manager::CharacterClass* const rc = k != p ? ccOf(playerObj(k)) : nullptr;
        if (rc != nullptr && seated(rc) && ::manager::GetGeometryPointerObject(&rc->layout.geometryPointer) == horse)
            return true;
    }
    return false;
}

// Both players ride one horse.
inline bool shareHorse(std::int32_t a, std::int32_t b) {
    const std::int32_t horse = GAMEUTIL_get_riding_horse_object(static_cast<std::uint32_t>(a));
    const ::manager::CharacterClass* const hc = ccOf(horse);
    return hc != nullptr && hc->characterType == ::manager::kCharacterTypeHorse &&
           GAMEUTIL_get_riding_horse_object(static_cast<std::uint32_t>(b)) == horse;
}

// The passenger's yaw on the seat for this frame: it follows the raised sword's aim past kTwistReach, all the way round
// when standing on the horse and up to coop_pillion_turn when sitting, and goes back to 0 when the sword is down. Measured from the turned facing, so an aim that crosses straight behind does not swing the
// passenger round by the front.
inline float seatTurn(std::int32_t rider, std::int32_t horse, float turn, bool passenger, float step) {
    PlayerWork* const work =
        static_cast<PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(rider))));
    float want = -turn;
    if (passenger && work != nullptr && work->sightOn190.doing != 0 && work->sightOn190.turnBodyToAim != 0) {
        const float facing =
            ::manager::GAMEUTIL_increase_yaw(getYawFromVector(static_cast<std::uint32_t>(horse)), turn, nullptr);
        const float aim = get_merge_yaw_nico_yaw_pitch_cntrl(&work->sightOn190.yawPitchCntrl);
        const float off = ::manager::GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(facing, aim);
        want = off > kTwistReach ? off - kTwistReach : off < -kTwistReach ? off + kTwistReach : 0.0f;
        const int limitDeg = ::kernel::platform::coopPillionTurnDegrees();
        if (limitDeg < ::kernel::platform::kCoopPillionTurnMax &&
            ::GAMEUTIL_is_player_obj_standing_on_horse(static_cast<std::uint32_t>(rider)) == 0) {
            const float limit = static_cast<float>(limitDeg) * 0.017453292f;
            want = std::fmax(-limit, std::fmin(limit, turn + want)) - turn;
        }
    }
    return std::remainder(turn + std::fmax(-step, std::fmin(step, want)), 6.2831853f);
}

// Puts the rider `back` behind the seat, turned by `turn`. The game turns parentLocalPos by the rider's own facing, so
// the way back is given in that facing.
inline void place(::manager::CharacterClass* rc, float back, float turn) {
    alignas(16) const float ahead[4] = {std::sin(turn), 0.0f, std::cos(turn), 0.0f};
    ::kernel::GetYRotQuaternionFromDir(rc->layout.parentLocalQuat, ahead);
    rc->layout.parentLocalPos[0] = back * ahead[0];
    rc->layout.parentLocalPos[1] = 0.0f;
    rc->layout.parentLocalPos[2] = -back * ahead[2];
}

// What nico_ResetPlayerHorseRidingControl does to a rider, without the horse's half, which is the driver's.
inline void letGo(std::int32_t rider) {
    ::manager::CharacterClass* const rc = ccOf(rider);
    ::manager::ChangeCharacterObjControlTarget(rider, rider);
    ::manager::ResetCharacterClassSyncMode(reinterpret_cast<std::uint8_t*>(rc));
    if (PlayerWork* const work =
            static_cast<PlayerWork*>(GetSCRCharaAIWorkPtr(ps2ptr<void>(static_cast<std::uint32_t>(rider)))))
        work->ridingFlag = 0;
}

// The horse's half of a mount (nico_ChangePlayerHorseRidingControlWithParentObj), for a passenger already seated.
inline void takeReins(std::int32_t rider, std::int32_t horse) {
    ::manager::CharacterClass* const rc = ccOf(rider);
    ::manager::ChangeCharacterObjControlledTarget(
        horse, rider, reinterpret_cast<std::uint8_t*>(&rc->layout.geometryPointer), rc->prevControlMode);
    nico_setPlayerHorseBridle(rider);
}

}  // namespace coop_pillion

// gameMainLoop, before the scripts run: who drives and who sits behind, for each player on a horse.
inline void aom_coopPillionFrame() {
    namespace D = coop_pillion;
    if (!::kernel::platform::coopOn())
        return;
    const float dt = gcGlobal()->animeDelta;
    for (int p = 0; p < D::coop::kMaxPlayers; ++p) {
        D::Seat& s = D::seat(p);
        const std::int32_t rider = D::playerObj(p);
        ::manager::CharacterClass* const rc = D::ccOf(rider);
        const std::int32_t horse = rc != nullptr && rc->controlTarget != rider ? rc->controlTarget : 0;
        const ::manager::CharacterClass* const hc = D::ccOf(horse);
        if (hc == nullptr || hc->characterType != ::manager::kCharacterTypeHorse || !D::coop::isLocal(p)) {
            if (rc != nullptr && s.turn != 0.0f)
                D::place(rc, 0.0f, 0.0f);
            s = {};
            continue;
        }
        if (s.horse != horse) {
            if (s.turn != 0.0f)
                D::place(rc, 0.0f, 0.0f);
            s = {};
        }
        const bool rides = D::seated(rc);
        const std::int32_t driver = D::driverOf(horse);
        const bool behind = driver != 0 && driver != rider;
        if (s.horse == 0 && rides)
            s.horse = horse;
        // The horse's rows let go of the driver alone, so a passenger who has left the seat goes here.
        if (s.horse != 0 && !rides && (behind || s.passenger)) {
            SDL_Log("[coop-pillion] player %d leaves the seat behind the driver", p + 1);
            D::letGo(rider);
            D::place(rc, 0.0f, 0.0f);
            s = {};
            continue;
        }
        if (behind != s.passenger && rides) {
            if (behind)
                SDL_Log("[coop-pillion] player %d sits behind the driver", p + 1);
            s.passenger = behind;
        }
        if (driver == 0 && rides && !D::coop::isDown(p) && hc->controlledTarget == horse) {
            D::takeReins(rider, horse);
            s.passenger = false;
            SDL_Log("[coop-pillion] player %d takes the reins", p + 1);
        }
        const float goal = s.passenger || behind ? D::kSeatBack : D::seatTaken(p, horse) ? s.back : 0.0f;
        const float step = D::kSeatSlide * dt;
        const float turn = rides ? D::seatTurn(rider, horse, s.turn, s.passenger, D::kSeatTurn * dt) : s.turn;
        const bool moved = s.back != 0.0f || goal != 0.0f || s.turn != 0.0f || turn != 0.0f;
        s.turn = turn;
        s.back = s.back < goal ? std::fmin(goal, s.back + step) : std::fmax(goal, s.back - step);
        if (moved && rides)
            D::place(rc, s.back, s.turn);
    }
}

}  // namespace gamecore

// `rider` sits, or is about to sit, on a horse that another rider drives. Not inline: charactrl_wire_bridge.cpp calls it too.
bool aom_coopPillion(std::int32_t rider, std::int32_t horse) {
    if (!::kernel::platform::coopOn() || rider == 0 || horse == 0 || rider == horse)
        return false;
    const std::int32_t driver = ::gamecore::coop_pillion::driverOf(horse);
    return driver != 0 && driver != rider;
}
