#pragma once
// The Lua `ball` table: round props a mod adds, each with a small simulation of its
// own (gravity, rolling, bounces, floating) stepped every game tick against the game's own collision and water
// queries. The Lua side lives in mod_ball_lua_backend.cpp (built with /EHs); the game side is
// gamecore/stage/mod_ball_backend.h, reached through the colossus dispatch (ops bl_*). Without it (test_kernel) every call raises.

struct lua_State;

namespace kernel {
namespace platform {

// The numbers of a bl_add / bl_set call, in this order; NaN is "not given" (bl_set keeps the ball's own).
enum BallField : int {
    kBallX,
    kBallY,
    kBallZ,
    kBallVX,
    kBallVY,
    kBallVZ,
    kBallRadius,
    kBallMass,
    kBallBounce,
    kBallFriction,
    kBallDrag,
    kBallWaterDrag,
    kBallBuoyancy,
    kBallPush,
    kBallKnock,
    kBallWaterFx,  // its rings, wake and splash on water: their size over the ball's own (1), 0 none
    kBallIndex,    // the drawn object's part number from 0
    kBallStage,    // the game stage holding the drawn object, -1 none
    kBallFieldCount
};

// What bl_state answers, in this order.
enum BallStateField : int {
    kBsX,
    kBsY,
    kBsZ,
    kBsVX,
    kBsVY,
    kBsVZ,
    kBsSpin,      // radians a second
    kBsOnGround,  // 0 / 1
    kBsGroundY,   // NaN with no ground under it
    kBsSlope,     // degrees
    kBsInWater,   // 0 / 1
    kBsSurfaceY,  // NaN out of the water
    kBsDepth,     // how far its lowest point is under the surface
    kBsAsleep,    // 0 / 1
    kBsDrawn,     // 0 / 1: its object is made
    kBsBounces,
    kBsWalls,
    kBsPushes,
    kBsKnocks,
    kBsEntries,  // times it fell into water
    kBsRadius,
    kBsMass,
    kBsHeld,   // 0 / 1: no ground is streamed in under it, so it is held still
    kBsMeets,  // times it met another ball
    kBsTurnX,  // the drawn object's turn, read back from the game (NaN while not drawn)
    kBsTurnY,
    kBsTurnZ,
    kBsTurnW,
    kBsRipples,  // the water effects kicked so far: rings, wake cards, splashes
    kBsWakes,
    kBsSplashes,
    kBsWaterFx,
    kBsFxLive,     // the cards of its water effects alive now
    kBsFxStep,     // the step that kicked the effects listed after kBsCount
    kBsFxSkipped,  // effects left out: its cards alive would have passed the swimmer's own fall-in
    kBsFxCount,    // how many: each kBsFxFields numbers after kBsCount
    kBsCount
};
// One water effect of a ball's last step, after kBsCount: its kind (1 ring, 2 wake card, 3 splash), the place the game
// reads back from its geometry pointer, the surface its emitter found (NaN: none) and its emitter's size scale.
enum BallFxField : int { kBfKind, kBfX, kBfY, kBfZ, kBfSurface, kBfScale, kBsFxFields };

// Adds `ball` to a new mod state.
void modBallOpen(lua_State* L);
// Before a state closes: its balls go, with their drawn objects.
void modBallForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
