# A rope to swing on

A rope hanging from a branch, which the player jumps to, grabs and hangs from. It swings from the jump and the player's
weight, and settles by itself when they let go; the player only holds on where they caught it and lets go: they do
not climb it, slide along it or steer it. The example mod `shrine_rope` hangs one
from the tree on the cliff at the east edge of the shrine's plateau; `beach_episode` hangs a longer one from the big
tree on the low mound north of the shrine, over the pond it digs ([A pool in the map](pool.md#finished-pond)), and while it runs
`shrine_rope` leaves its own out. This page builds it from three pieces you have
seen already: a small model imported over a colossus's files, the game's cloth simulation on its bones, and its fur,
which the player grips as they grip a colossus's.

!!! note "Core and experimental calls"
    The `cloth` calls are experimental and may change in any release; `colossus.spawn` and `colossus.fight_begin` are
    core and stay as they are. [API changes](../reference/api_changes.md) lists each break. These calls work only
    from `on_tick`, an observer or a hook.

## The rope as a model

`tools/make_rope_gltf.py` writes a rope as a glTF model and its import map:

```
python tools/make_rope_gltf.py import/my_rope.glb --name my_rope --length 6.5 --bones 9 --radius 0.22
```

The rope hangs straight down from its root joint, `anchor`: the point it is tied to. Below it are nine bones of equal
length and a tip, and round them a tube of fur, a ring at each joint shared by the two bones it joins so the rope bends
smoothly. For a thin rope, draw it thin and give it a fatter tube to catch: `--grip-radius` makes the collision a
tube of its own on the same bones (the example `beach_episode`'s rope is drawn at `--radius 0.045`, about a hand
across, on a `--grip-radius 0.12` tube), so a running jump still finds it.

<figure id="rope-tube" class="aom-panels" markdown style="--ratio: 640 / 745; --columns: 2">

-   **What you see**

    ![A thin dark rope hanging straight down in front of a pale rock and grass.](../assets/media/docs/learn/rope-drawn.webp)

-   **What the hands catch**

    ![The same rope and place. A tube of green lines, more than twice as wide as the rope, runs down around it.](../assets/media/docs/learn/rope-tube.webp)

<figcaption markdown>

`beach_episode`'s rope, and the tube around it that the hands catch. The tube is always there and is never drawn in
play; here the [surface overlay](../getting-started/developer-mode.md#checking-a-colossuss-surfaces) shows it.

</figcaption>
</figure>

The rope's one motion holds it still. The map imports it over Dormin's files (as a starter colossus is) and declares a
cloth chain on the rope's bones, from the first to the last:

```json
"chains": [{"from": "rope_01", "to": "rope_09", "nodes": 10,
            "pull": 0, "gravity": 1, "damping": 0.005, "stiffness": 0, "wind": 0}]
```

Gravity alone hangs it: with no pull, stiffness or wind, nothing else moves it, so it is still until something
pushes it, and the little damping lets a swing die away. Raise `wind` for a rope that sways in the breeze. Build the
asset group with the example's `make_mod.py`, as for any imported colossus
([Building a colossus from a model](colossus-from-a-model.md)).

## Hanging it

Spawn it as a colossus with no fight: give its root's height, and keep it there.

```lua
local h = colossus.spawn { group = "my_rope", object = "MYROPE_P", x = -76.45, z = -247.0, y = 8.0,
    follow = false, scale = 1, points = 1, feet = { 10 } }
```

`y` is the branch's height: the rope's root is where it is tied. `follow = false` keeps it there instead of standing
it on the ground. With no `colossus.fight_begin` there is no life bar, no boss camera and no music; with no brain it
does nothing but hang. The chain from its import is on it once it is ready (`cloth.chains(h)`).

Trees are part of the map's ground model, not objects `placed.near` lists, so take the branch's place from the map
chip's model (`tools/read_game_assets.py read --kind terrain`, or the Blender add-on's Import from game) or put the
rope where you like.

## Carrying the player

The rope's fur is climbable, so the player grips it with the grab button as they grip a colossus: a run at it, a
jump, and the grab button held in the air. Hang the rope so its lower part is where the jumping player's hands pass;
the hands catch the tube, not the cone at its tip. By a cliff, hang it over the cliff's top, not out past the edge:
the game stops a runner short of an edge (here 0.9 short of the lip) and a running jump lands short of it, so a rope
out past the edge is caught only now and then. Their hold is on
the rope's collision, which follows the bones as the cloth lays them, so they move with the rope. To make the rope
move with them, give its chain the player's weight:

```lua
local id = cloth.chains(h)[1]
cloth.chain_set(id, { weight = 40 })
```

`weight` is in the chain's nodes (0, the default, leaves the chain alone). While the player holds one of its bones:

- they hang free from it, as the game hangs the player under an overhang: one hand up and the body swinging below it,
  not braced as against a wall; only a wall within reach of their body (the ground on a swing back) takes their feet;
- the grab gives the node at their hands their speed at the catch, shared as (its own + weight x theirs) /
  (1 + weight), and once the hold has lasted 0.15 s the rest of their run (the fastest of their steps over the second
  before the catch, so a jump the game slowed at an edge still brings its run) over the next 0.3 s: a running jump at
  the rope swings it out, and a late catch is not torn from the hands still closing on it;
- that node stays the one they hold, and the stick is still for them while they catch or hold the rope: they cannot
  climb it, slide along it or swing their body on it, only hold on and let go;
- while they hang, the rope from its tied end down to that node cannot stretch, so the node swings on it as a weight
  on a rope does, the rope above their hands drawn taut and the rope below hanging from them;
- when they let go, the rope swings back by itself and settles.

The player cannot push or steer the swing: the rope moves them, not the other way round. Letting go of the grab
button lets go.

<figure id="rope-swing" class="aom-panels" data-button="top left" data-zoom="1450" markdown style="--ratio: 960 / 463; --columns: 1">

1.  **The catch**

    ![Wander, ringed, holds the lower end of a long dark rope with one hand, just off the edge of a grassy ledge. The rope hangs almost straight.](../assets/media/docs/learn/rope-catch.webp)
    <svg viewBox="0 0 960 463" aria-hidden="true"><circle cx="407" cy="378" r="80"/></svg>

2.  **The far end**

    ![The same view. The rope now slants far out to the right and Wander hangs from its end over the low ground, well away from the ledge.](../assets/media/docs/learn/rope-far-end.webp)
    <svg viewBox="0 0 960 463" aria-hidden="true"><circle cx="873" cy="312" r="80"/></svg>

3.  **The way back**

    ![The same view. The rope slants to the left and Wander hangs from its end in front of the ledge, his body trailing behind him.](../assets/media/docs/learn/rope-back.webp)
    <svg viewBox="0 0 960 463" aria-hidden="true"><circle cx="86" cy="304" r="80"/></svg>

<figcaption markdown>

One swing from a running jump, 15, 105 and 240 ticks after the catch. The grab button is held and nothing else is
pressed. The rope's tied end is above the picture.

</figcaption>
</figure>

`cloth.chain_state(id)` shows the hold: `held`, `held_node`, the player's `grip` point, the speed the last grab gave
(`push`, once the whole push was given) and the player's run it took (`push_from`), and `grabs`.

## Things to know

- Spawn the rope only while the player is near it: it is one of the four colossi that can be up at once.
- A long fall waits below a cliff. A rope over one is a jump the player can miss.
- The swing is the game's cloth simulation, a step at a time: a heavier `weight` makes the grab's push closer to the
  player's own speed; `damping` sets how fast the swing dies away.
