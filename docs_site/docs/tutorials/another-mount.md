# Another mount

`agro.mount` puts another character of the game in Agro's place: Cenobia, say. The new mount keeps its own model,
skeleton and motions, and the game still treats it as Agro: the whistle brings it, triangle climbs on, the stick and
the kicks ride it, and a colossus's brain sees the player riding (`PlayerRidingHorse`). The model and the motions are
read from the player's own game when the mount loads; your mod holds only names.

!!! note "Early API"
    `agro.mount` is experimental: it may change in any release, and [API changes](../reference/api_changes.md) lists
    each break. It works only from `on_tick`, an observer or a hook, and only in the open
    world.

## Cenobia in Agro's place

```lua
agro.mount {
    object = "CERBERUS",       -- her GameObject
    stage = 281,               -- the stage that holds her
    motion_stage = 263,        -- the stage that holds her motions
    control = "colossus",      -- she moves as she moves in her own fight, on her own motions
    orient = "CERBERUS,CERBERUS_ALWAYS",   -- her transition tables
    idle = "stand", walk = "walk_1", run = "run", back = "back",
    keys = { go = "#130", faster = "#133", run = "#146", slower = "#145", stop = "#135",
             turn_l = "#151", turn_r = "#150", spot_l = "#438", spot_r = "#437", back = "#426", hit = "#260" },
    speeds = { walk_1 = 1.05, walk_2 = 1.05, run = 1.05, run_start = 0.73 },   -- and the rest of her fight's
    charge = { button = "l3", motion = "run", speed = 1.12, time = 0.6, nodes = { "Bone_HEAD", "Bone_MUNE" },
               radius = 1.6 },
    seat = "Bone_KOSI",        -- the node the rider sits on: the middle of her back
    seat_offset = { 0, 0.44, 0 },
    bridle = true, bridle_fit = { 0.20, -0.56, -0.72 },
}
```

The mount loads over the next frames. `agro.mount_state()` reads `"loading"`, then `"ready"` (or `"failed"` with a
`reason`); once ready, `agro.state()` reports the new mount. `agro.unmount()` puts Agro back, and so does turning the
mod off. One mount at a time, and not while the player rides.

The starter mod `mods_examples/cenobia_mount` does this once play begins; its `cenobia_drive.lua` holds the whole
spec with a note on every key. Her face plate and the rest of her armour are models of their own, which her fight hangs
on her; `armour.lua` does the same for the mount.

## A colossus that moves as itself (`control = "colossus"`)

With `control = "colossus"` only the character's own motions play, and they follow one another as they do in its
fight. Every colossus has a transition table (its motion orient sheets): from each motion, for each key its AI can
ask for, the next motion, the pose it is taken at (at once, from a pose on, or at the motion's end) and how many poses
it blends over. The mount plays that table and the pad asks for the keys:

- **The stick forward** sets her walking from a stand; **the kick** (cross) steps her up one speed (stand, walk, run);
  **pulling back** steps her down one, and held at a stand backs her up. Let go, she keeps her speed (until Agro's own
  slow-down time).
- **Left and right** turn her on the spot from a stand, and turn her while she moves: her stepping turns at a walk,
  her quick turns at a run, and her motion's own turn rate on top, as her fight steers her.
- **L3** (a click of the stick that steers her) is her charge: her run at her charge's speed, then her own stop.
  Nothing of the rider's or Agro's answers L3 while riding, so the press is her charge and nothing else; `charge.button`
  names another button. What her head and chest meet breaks as her ruins break in her fight (`placed.add`'s ruins, her
  poles and tower); held back by a wall or a cliff, she plays her own crash into it.

Since each change waits for the point her table names (a walk turns into a run at the end of a step), her feet stay
in step and nothing jumps: no motion is restarted, every change is a blend. She travels by her motions' own root
travel and turns by their own root turn, so her feet do not slide. The rider plays his stand, walk, run and back
poses in step with her stride, and rests after she has stood still for ten seconds, as on Agro; he sits up as she
moves off. Agro carries the mount underneath and stands still under her: the kicks are hers alone.

- **`orient`**: the character's motion orient sheets (`SH_MotionOrient<name>`), comma between.
- **`idle`, `walk`, `run`, `back`**: the motions that stand for its stand and its speeds.
- **`keys`**: the keys of its table the pad asks for, by what they do: `go`, `faster` (from the walk into the run at
  the step's end), `run` (into the run at once), `slower`, `stop`, `turn_l`, `turn_r` (while moving), `spot_l`,
  `spot_r` (on the spot), `back`, `hit` (meeting a wall). `"#130"` is row 130 of the game's orient keys; read the rows
  a colossus's table uses in the log (`[mod-mount] ... orient key #130 in 29 rows`) and the table itself. `go` and `stop` are needed.
- **`speeds`**: each motion's play speed as its fight plays it (left out: 1).
- **`charge`**: its button (default `"l3"`), its charge motion, play speed, length in seconds, the nodes its blow goes
  out from and their reach. A button the game reads while riding (Circle raises the sword, Up and Down change the
  rider) would do both.

## A mount of your own model

A mount can be a model your mod brings: a glTF with a skeleton and motions, imported into an asset group with
`tools/import_gltf.py` (over Dormin's form, as a colossus is). `python tools/new_mount.py my_mount` makes a starter
mod folder with a placeholder box horse; `mods_examples/box_mount` is its output. Its `make_mod.py` builds the group
from your own game files.

```lua
agro.mount {
    group = "my_mount",          -- this mod's asset group (mod.json "groups")
    object = "MYMOUNT_P",        -- its game object (the import renames Dormin's)
    gaits = {                    -- the gait each horse motion plays, by the import's motion names
        idle = "idle", walk = "walk", canter = "canter", gallop = "gallop", stop = "stop",
        turn_l = "turn_l", turn_r = "turn_r",
    },
    seat = "Bone_OP_g",          -- the node the model's seat joint was mapped to
    speed = 1,
}
```

- **Gaits.** `gaits` names one motion per gait and fills every horse motion of that gait: `idle` (the stands, the
  moods), `walk`, `canter`, `gallop` (its start, the dashes), `stop` (every stop; left out, idle's), `turn_l`,
  `turn_r`, `back` (left out, walk's), `jump`, `fall`. `map` still names single horse motions and wins over `gaits`.
- **Travel.** The game moves its horse by the root travel of the motion she plays, so your motions must carry it:
  animate the model's root joint forward over each cycle (a loop's last pose is its first plus the travel) and set
  `"root_motion": true` in the import map. Without it the mount plays its gaits on the spot. Turns work the same
  way: turn the root joint itself over `turn_l` and `turn_r` (the starter turns it 90 degrees a cycle); the import
  writes that turn as the motion's root direction, and the mount's heading follows it when the next motion begins.
- **Seat.** The import maps your joints onto Dormin's node names, so give the model a `seat` joint on the middle of
  its back and map it to a node the body does not use (the starter uses `Bone_OP_g`); name that node in `seat`.
- **Agro's layout.** The game's horse code finds her parts by number: her nodes (collision, feet) and her ten
  option nodes (the rider's point, the hooves, the look point and more). Build the rig in her node order and give the
  map her option nodes (`"option_nodes"`); the starter's map and `tools/new_mount.py` show both. The mount gets the
  model's own collision, marked as the horse's body so the player can climb on.
- **A solid body.** Keep the map's `"clear_flags": {"2": "0x01000000"}`: without it the mount is drawn as the shadow
  creatures are, see-through and glowing in the sun ([Surface kinds](../authoring-blender.md#surface-kinds)).
- **Shadow.** An imported model has no shadow model; the mount is made without one.

## The motion map (`control = "motions"`)

Left out, `control` is `"motions"`: the riding controller runs on the mount's own motions, one for each of Agro's.
This is what an imported model uses (its motions carry their root travel, see above). The controller picks Agro's
motions: stand, walk, canter, gallop, the turns, the jump, the rear. From a walk, one kick (cross) plays the canter
start (`uma_run_n_start`), then the gallop start (`uma_run_start`) and the gallop (`uma_run`, `uma_run2`); more kicks
make the gallop faster. `map` tells the mount which of its own motions to play for each. Map the starts too: a start
that begins from standing still makes the mount slow down between the walk and the gallop. Since the controller then
runs on the mount's motions, their lengths and travel set its timing: it does not answer quite as Agro does, and a
game colossus's motions changed at Agro's points do not join up (use `control = "colossus"` for one).

```lua
return {
    uma_walk = "walk",          -- horse_A_uma_walk plays the mount's walk
    uma_run_n_start = "canter",
    uma_run_n = "canter",
    uma_run = "gallop",
    uma_turn_l = "turn_l",
    -- ...
}
```

Keys are Agro's motion names without `horse_A_`; values are the mount's without its own `<model>_A_`. A horse
motion the map leaves out plays `hold` (default `"stand"`); the horse's additive layers (`add_...`, `adds_...`) play
`hold_additive` (default `"add_insight_dummy"`), since a whole pose played as an additive would twist the body.
`agro.mount_state()` counts how many were `mapped` and how many `held`.

## Size and seat

- **`scale`.** Left out, the mount is sized so its root sits at Agro's root height (Cenobia and Celosia: about 0.72).
  Agro's ground and mounting reach are made for that height; at her own size Cenobia cannot be climbed: the player's
  reach finds no saddle from any side.
- **`seat`, `seat_offset`.** The rider sits on that node of the mount's skeleton (default `Bone_KOSI`, the root of
  the body), moved by the offset: x to the side, y up, z forward in the mount's own frame, in the character's model
  units, so it grows and shrinks with `scale`. Put the node on top of the mount's back: Agro's rider point is the top
  of his back above his body root, so for Cenobia `{ 0, 0.44, 0 }`, the top of hers. The rider keeps his own small
  seat adjustment from his riding motions, as on Agro, and the seat follows the mount's pose of the same frame, so he
  bobs with her back.
- **`speed`.** The mount's travel is its own motions': Cenobia's run at 0.72 covers about half of Agro's gallop.
  `speed` scales it: with `control = "colossus"` her motions' play speed (the feet stay planted); with `"motions"`
  the travel only, where the game moves the horse by it.
- **`bridle`, `bridle_fit`.** `bridle = true` puts Agro's reins on the mount: on another skeleton they are anchored
  to its nodes of the same names (Agro's head), and `bridle_fit = { x, y, z }` says where they meet its head (its head
  node's frame and model units, the right rein; the left mirrors x). As on Agro, riding puts their other ends in the
  rider's hand; on another body each rein lies on the mount's own model from there to his hand, over its head and
  neck as a horse's reins lie over its neck, as long as that path, each piece stretched to its span so the pieces
  meet. The model is the one drawn that frame, so the reins follow every motion; its fur (the layered sheets drawn
  over the skin) is left out, so they lie in the fur. Put `bridle_fit` on the outside of the mouth: a point inside
  the head starts the strap inside it. Agro's bit is drawn by node number, so it is left out on another body. Agro
  gets hers back with `agro.unmount()`.

## What it does not do yet

- The rider has no stirrups and no saddle on the new mount; his legs hang from his own motions.
- With `control = "colossus"` her jump and her attacks are in her table but no button asks for them.
- The mount does not appear in Agro's cutscenes. Not inside a mod arena.

## Testing it

`tests/mods/mount_drive_probe` in the repository runs it headless from a New Game at the shrine: Agro and then
Cenobia ridden from the pad with the same inputs (walk, kicks, run, turns, the stick back, spot turns, a long stand,
the charge button), her charge at a wall of her ruins, the whistle and Agro back. With `AOM_MOUNT_SEAT_TRACE=1` the
log has a `[mod-mount] drive` line per tick (her motion, its frame, the key asked and the row taken, her ground and
turn), `feet`, `rider-pose` and `rider-state` lines, and a `rein` line per rein per tick with each rein measured
against her skin (`body in`: its points in her, their depth, how far they float). `tests/mods/mount_probe` runs a `"motions"` mount: the whistle, climbing on, a ride, a
colossus that sees the rider, climbing off. `tests/mods/mount_mod_probe` rides the box mount at speed 1 and 2; build
its `groups/` first with `python mods_examples/box_mount/make_mod.py tests/mods/mount_mod_probe`.
