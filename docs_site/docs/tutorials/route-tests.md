# Route tests

A route test plays your colossus fight with no one at the controls. A scripted player, the **test pilot**, starts the
fight from the title's Custom Colossi list, climbs the body by the way you wrote down, stabs the weak points and
reports each step: reached, or failed and why. It runs in the background with no window and no sound, so you can run
it after every change to the model.

!!! note "Early tools"
    The route file's steps and the report's lines may change between releases.

## Running one

```
python tools/route_test.py path/to/my_colossus
```

The folder is a colossus mod with its asset group built (`make_mod.py`). The route is `tests/route.json` in it, or
`--route FILE`. The tool makes a fresh data folder for the run (your saves and settings are not touched), puts the
mod and the pilot in it, starts the program, and stops it once the pilot is done or `--frames` (default 40000) have
run. A run takes several minutes: the game boots, plays its opening and reaches the title first.

| Option | What it does |
|---|---|
| `--route FILE` | the route file (default `tests/route.json` in the mod) |
| `--exe EXE` | the game's program (default the build's own) |
| `--disc DIR` | the folder holding your copy's `NICO.DAT` (default `AOM_DISC_DIR`) |
| `--frames N` | the most frames the run may take |
| `--work DIR` | where the run's folder and its log go (default a temporary folder, the log kept) |
| `--place` | after the route, let the pilot finish the fight its own way (placements: test aids) |
| `--no-top-up` | no hp and grip top-up, death left on: life and grip as a person has them |
| `--judge LOG` | report on a saved log without running |

## The report

The starter colossus (`frost_wolf`), its own route:

```
step 1  done   ground 2,3,6,7,15,16,32,33
         -1.2 above the start, group 3, mode GRIP2_Y_REVISE
step 2  done   climb 0,9,10
         13.7 above the start, group 0, mode GRIP2
step 3  done   onto the top 1.3 (let go at body-local y 1.55, now (-0.80, 1.65, 1.87))
         21.3 above the start, group 0, mode DEFAULT
step 4  done   onto 1
         21.7 above the start, group 9, mode GRIP1
stab    point 1: 40.00 -> 7.37 (charge 1.00)
stab    point 1: 7.37 -> 7.37 (charge 0.00)
stab    point 1: 7.37 -> 0.00 (charge 1.00)
step 5  done   stab 1 (3 stabs, 40.00 life taken, 0.00 left)
         21.7 above the start, group 9, mode ATTACK_FINISH
route   complete
result  route complete, felled yes, aids: placements 0, drops 0, hp topped up 0.0, grip topped up 425.4,
        largest loss in a tick 0.0 (death off), ground placements 4
story   hash 1c9daa7b at the start of play, 1c9daa7b once the colossus is gone (same)
health  0 CRASH, 0 stopped run, 0 mod error(s)
felled  yes (with test aids: see result)
ROUTE_TEST_VERDICT: PASS
```

The route held all the way up and the colossus fell, but the grip top-up refilled 425 grip on the way: the brain's
shaking drains it. With `--no-top-up` that route failed at step 2: `grip ran out at height 7.1, 8.1 up, on the
way to group 1 (mode FALL, grip 0.0)`; a climb drains about 3.5 grip a second by itself, so a new game's gauge (100)
does not last from the ground to the back. The starter now has rest spots (a collar round each lower leg, a ledge on
the flank over each leg), holds still while stood on, and shakes later and more gently; its route (below) rests on
the collar (32 grip left, refilled to 95 in 316 ticks), grabs the collar underfoot and climbs the leg onto the flank
ledge (26 left), rests, climbs the flank onto the back (21 left), rests, steps onto the sigil and stabs it twice:
with `--no-top-up`, `felled yes (without test aids)`.

| Line | Says |
|---|---|
| `step N` | each route step, done or FAILED, where the player ended up (height above where the route began, the collision group held, the player's mode) and, for a failure, why |
| `stab` | each stab on a weak point: the point's life before and after, and the charge |
| `GRIP step N` (in the log) | the grip gained or lost in each player mode the step held 10 ticks or more, and per second: the game drains and refills the gauge by the motion played (holding on, hanging, standing) |
| `GROUND`, `TABLE` (in the log) | during a step, at each mode change and every 30 ticks on the body: the slope of the surface underfoot (the game's ParentPlaneSlope), its plane and attribute, and how the ground under the player moved; each player mode's control rows once (the conditions that change the mode) |
| `top:`, `WALK` (in the log) | during a `top` step, the hold's body-local place, group, mode and grip every 120 ticks; during a walk, the player's mode and body-local place at each mode change and every 60 ticks |
| `result` | whether the route got through, whether the colossus fell, and every test aid that ran |
| `story` | the save-backed story at the start of play and once the colossus is gone: a fight must leave it as it was |
| `health` | `CRASH` lines, a run the game stopped (a memory error, for one), errors from any mod |
| `ROUTE_TEST_VERDICT` | PASS when the route got through (a step marked `"optional"` may fail), the colossus fell, the story is the same and nothing crashed |

Exit codes: 0 PASS, 1 FAIL, 2 a bad argument, 3 not measured (no program, no game files, or the run never reached
play).

### Why a step fails

| Reason | Meaning |
|---|---|
| `grip lost` | the hold ended while climbing, in a mode that is neither a fall nor a slip |
| `slipped` | the hold ended in a slip or slide: the surface does not hold (a slippery top past 22.5 degrees) |
| `fell off` | the hold ended in a fall or a jump: a shake, or the body moved out from under the player |
| `grip ran out` | the grip gauge emptied (only without the grip top-up) |
| `out of reach` | nothing in reach to grab: no body surface at hand height from the ground, a plate's edge the hands never found, or a hold that is not the weak point's own surface |
| `no grip` | jumps with grab held at a surface in reach caught nothing: the surface is not climbable |
| `stuck window ended` | the climb gained no height for 900 ticks (15 seconds) both ways round |
| `out of time` | the step's `budget` ran out while still holding on |

## The route file

```json
--8<-- "tools/new_colossus_files/route.json"
```

This is the starter's (`tools/new_colossus.py`):

<figure id="wolf-route" class="aom-shot aom-numbered" markdown style="--ratio: 1288 / 860; --key1: #ffd040">

![The starter wolf from behind and to the left: a brown body of boxes on four legs, each leg with a shelf at its middle and a smaller one at its top, a grey stone head and a glowing sigil on the back. Five numbers climb the left hind leg to the sigil.](../assets/media/docs/learn/wolf-route.webp)
<svg viewBox="0 0 1288 860" aria-hidden="true">
<g>
<circle cx="716" cy="744"/><text x="716" y="744">1</text>
<circle cx="814" cy="646"/><text x="814" y="646">2</text>
<circle cx="707" cy="642"/><text x="707" y="642">3</text>
<circle cx="708" cy="451"/><text x="708" y="451">4</text>
<circle cx="653" cy="204"/><text x="653" y="204">5</text>
</g>
</svg>

- **1** `ground`: jumps at the leg and holds on
- **2** `top`, `rest`: up to the lower shelf, gets the grip back
- **3** `walk`, `rest`: over to the leg, takes hold of it
- **4** `top`, `rest`, `walk`, `rest`: the same on the upper shelf
- **5** `top`, `rest`, `onto`, `stab`: up the side to the back, onto the sigil, and the stabs

<figcaption markdown>

The starter's route on its placeholder wolf, five stops for the thirteen steps of the file.

</figcaption>
</figure>

The keys around the route:

| Key | What it is |
|---|---|
| `fights` | `["win"]`: one fight, played to win |
| `trigger` | `[x, z, r]`: the mod's trigger zone (its `data/placement.json` `trigger`). After the spawn the pilot walks into it with the stick and waits out the intro the mod plays; leave it out for a fight that starts on arrival |
| `scale` | the spawn's scale; every body-local place (`at`, `walk`) is in model units and multiplied by it |
| `points` | the weak points' collision groups, by point (here point 1 is on node 9's group) |
| `idle` | ticks at the title after the fight before the pilot stops |
| `route_only` | `true` (the tool's default): the route is the whole fight; if the colossus still stands after it, the player gives up so the mod's own ending runs |
| `charge` | the most ticks a stab is charged (default 150) |

`route` is a list of steps, run in order. A failed step stops the route unless it has `"optional": true`. Places
are body-local: x across, y up from the root (the hips), z forward, in model units.

| Step | What the pilot does |
|---|---|
| `{"ground": [groups]}` | from the ground, a grab at the body near those collision groups: stands beside a body surface at hand height and jumps with grab held |
| `{"climb": [groups], "budget": ticks}` | holding on, climbs with the stick toward the first group's node until it holds one of the groups |
| `{"top": y, "at": [x, y, z], "side": d}` | holding on, climbs toward `at` until the hold is `y` above the root and within `d` (default 0.8) of the middle, then lets go to stand there. A hold on a top reads about 0.13 over it; a climb up a rest spot's underside reaches its rim at nearly the top's height, so give `d` inside the rim, or the let-go falls |
| `{"walk": [[x, y, z], ...], "near": d}` | standing on the body, walks through those places in turn, each to within `d`. The player ends facing the way the last place lay: end facing the wall a `rest` with `grab` climbs next. `"grab": true` walks with grab held, which on a slope takes hold of it instead |
| `{"board": [nodes], "ticks": n}` | walks at the node's place on the ground until it stands on the body, jumping when a low edge stops it: onto a tail lying on the ground. No grab |
| `{"rest": g, "ticks": n, "grab": true}` | standing on a rest spot, hands off until the grip gauge is back to `g` (at most `n` ticks, default 1800); with `grab`, takes hold of the surface underfoot after it, to climb on |
| `{"ledge": [groups], "at": [x, y, z]}` | from a hold below a plate, onto it by its edge: climbs until the hands hang from the edge, then pulls up (Triangle); about level with it, walks at the rim and jumps. `"point": i` aims at weak point `i` instead of `at` |
| `{"reach": [groups], "at": [...]}` | as `ledge`, done when standing there without hanging from an edge |
| `{"onto": i, "at": [x, y, z]}` | onto weak point `i`'s own triangles: climbs toward it holding on, or walks to it and grabs. `"level": d` crawls across a top toward it while it is within `d` of the hold's height |
| `{"stab": i, "tries": n, "at": [...]}` | charged stabs at point `i` until it is spent, only while the grip is on the point's own triangles; with `at`, a lost hold goes back onto it first |
| `{"grab_walk": [nodes], "ticks": n}` | walks at the node's place on the ground until the body stops the player, then jumps and grabs |
| `{"wait_motion": name, "budget": ticks}` | waits on the ground until the colossus plays a motion whose name holds `name` |
| `{"dodge": distance, "ticks": n}` | runs straight away from the colossus |
| `{"touch": [nodes], "ticks": n, "grab": true, "near": d}` | a probe, not a way up: walks at the node on the ground for `ticks` (grab held with `grab`), a `TOUCH` line at every mode change and every 30 ticks (body-local place, height, distance, life): what a wall does on contact. Done once within `d` (default 6) of the node |
| `{"fall": [x, y, z], "toward": [x, y, z], "ticks": n}` | a probe and a test aid: places the player in the air at the body-local place (model units) and holds the stick toward the other, a `FALL` line every 5 ticks (mode, body-local place, height above the ground) until standing |
| `{"drop": [groups], "at": [...]}` | **test aid**: the player is set 3 above that place and dropped with grab held |
| `"drop_aid": true` on `onto` | **test aid**: when the climb does not get onto the point, drops onto it from above |

## Test aids

The `result` line lists every aid that ran. "Felled without test aids" means all of these were 0.

- **Placements and drops** (`drop`, `drop_aid`, and with `--place` the pilot's own placements beside a point): the
  player is put in the air beside or above the body. A person cannot do that.
- **The hp and grip top-up**: during the fight the pilot refills life and grip every tick and turns death off, so a
  shake or a fall does not end the test. The line gives how much it refilled and the largest loss in one tick; 0
  means the route never needed it. A long climb that a person could not hold shows as grip topped up; run
  `--no-top-up` to play it with the gauge as it is.
- **Ground placements** are listed but are not aids: before a grab from the ground the pilot stands the player
  beside the body, where a person would walk.

## What the pilot cannot do, and what it can

The pilot is a test aid, not a player. A route that passes says the way exists and the game lets a player take it;
a route that fails says the pilot did not get through, which is not proof a person cannot.

A person can, and the pilot cannot:

- **look**: the pilot steers by the numbers the game gives it (the held group, the node's place), not by seeing the
  body. It climbs straight toward a node and around by one rule; a person picks a way round an overhang;
- **time things**: wait out a shake, jump at the right moment of a step, let go and catch a lower hold on purpose;
- **use the camera** and its boss view, and **roll, run and jump** across the body; the pilot only walks, climbs and
  jumps (with grab held, or onto a low edge it walks into).

The pilot can, and a person cannot:

- **be placed and dropped** (the aids above), and **never die** while the top-up runs;
- **hold on longer** than a person would bother: a climb gives up only after 15 seconds with no height gained,
  each way round;
- **press exactly**: the same pad input on the same tick every run, so two runs of one build and one route play
  the same.

The climb check (`tools/check_climb.py`, run by `make_mod.py`) is the other half: it reads the collision for a path
in every pose, without playing. A path it finds is not a route the pilot takes, and a route the pilot takes proves
the path.
