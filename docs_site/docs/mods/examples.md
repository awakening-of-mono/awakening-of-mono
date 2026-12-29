# Example mods

The repository's `mods_examples` folder holds working mods to read, run and copy from. Each is a mod folder, with its
`mod.json` and, where it has a script, its Lua. Copy one into the game's `mods` folder and turn it on (see
[Installing a mod](../getting-started/installing.md)).

An example marked **build first** has files made from your own copy of the game, which the repository does not hold.
Unless its line names another tool, run its `make_mod.py` once, with `--nico` naming your `NICO.DAT` (with the
disc's `XAB` to `XAE` beside it), before you copy it. An unbuilt one can't be turned on: the Mods page says it
[has to be built first](../getting-started/installing.md#build-first).

## Buttons, the screen and pictures

<div class="aom-gallery" markdown>

- `hud_demo`: a panel in a corner of the screen with a counter: a button press adds to it, with a sound. It has
  settings of its own, and changes the wording of a hint. See
  [Buttons, the screen, sounds and text](../tutorials/input-screen-sound-text.md).

    ![A see-through panel at the top right of the screen reads HUD demo, Pings: 3, over hazy cliffs.](../assets/media/docs/learn/example-hud-demo.webp){ data-zoom="944" }

- `photo_looks`: adds a filter and a preset to photo mode. See [Photo mode calls](../reference/api/photo.md).

    ![Photo mode: Wander in warm brown tones above a black bar, and the panel's Preset set to Forbidden Land.](../assets/media/docs/learn/example-photo-looks.webp){ data-zoom="1443" }

- `mantle_tint`: Wander's cloak in red and his tunic in blue, with no script. **Build first**. See
  [Replacing the game's files](../tutorials/replacing-assets.md).

    ![Wander from behind in a bright red cloak and a blue tunic.](../assets/media/docs/learn/example-mantle-tint.webp){ data-zoom="800" }

</div>

## Colossus fights

<div class="aom-gallery" markdown>

- `dormin_fight`: Dormin's giant form on the open field east of the shrine, with six weak points in three stages. See
  [A colossus fight](../tutorials/colossus-fight.md).

    ![Dormin's giant dark form crouches on a grassy field, Wander tiny in front of it.](../assets/media/docs/learn/example-dormin-fight.webp){ data-zoom="820" }

- `dormin_table_brain`: the same fight, with Dormin's behaviour written as a table that the game's own script system
  runs. See [A brain written as data](../tutorials/table-brain.md).
- `twin_colossi`: two Dormins at once, each with its own brain, weak points and life. See
  [Several colossi at once](../tutorials/several-colossi.md).

    ![Two giant dark Dormins side by side against a bright sky.](../assets/media/docs/learn/example-twin-colossi.webp){ data-zoom="1276" }

- `arena_ruins`: Dormin inside a new arena, built from the game's own stage pieces. See
  [An arena](../tutorials/arena.md).

    ![Wander on a wide stone floor with iron posts, Dormin's dark form at its far edge.](../assets/media/docs/learn/example-arena-ruins.webp){ data-zoom="1912" }

- `arena_steps`: an arena with a piece made outside the game: a stepped stone platform with a wall to climb. **Build
  first**, with the two commands in its README. See [An arena](../tutorials/arena.md#a-piece-of-your-own).

    ![A square stone arena from outside and above, with a pale stepped platform and a small wall on it, and Dormin beside it.](../assets/media/docs/learn/example-arena-steps.webp){ data-zoom="990" }

- `dip_fox`: a prototype colossus of an original design, on stilt legs. It smashes its head into the ground; climb its
  tail while the head is stuck. **Build first**. See [Authoring a colossus in Blender](../authoring-blender.md).

    ![A long colossus with red fur on dark stone stilt legs, stone towers on its back, holds its wedge-shaped head down to the sand. A horse below it looks tiny.](../assets/media/docs/learn/example-dip-fox.webp){ data-zoom="1182" }

- `leg_ik`: an imported fox walks on a slope, its feet placed in several ways in turn. **Build first**. See [Feet on the ground](../tutorials/leg-ik.md).

    ![A large orange fox with a white-tipped tail and dark legs walks over sand dunes, each foot set at its own height.](../assets/media/docs/learn/example-leg-ik.webp){ data-button="bottom right" data-zoom="1580" }

</div>

## The world

<div class="aom-gallery" markdown>

- `beach_episode`: a swimming pond north of the shrine, with a rope to swing from, a beach ball, and a lounger under
  an umbrella. **Build first**. See [A rope to swing on](../tutorials/rope.md),
  [A pool in the map](../tutorials/pool.md), [A beach ball](../tutorials/ball.md),
  [A place to lie down](../tutorials/lounger.md).

    ![A blue lounger under a red and white umbrella on pale ground, beside a dark pond with a beach ball in it.](../assets/media/docs/learn/example-beach-episode.webp){ data-zoom="1081" }

- `shrine_rope`: a rope hanging from the tree on the cliff at the east edge of the shrine's plateau. **Build first**.
  See [A rope to swing on](../tutorials/rope.md).

    ![A thick brown rope hangs beside a small tree, the plain bright behind it.](../assets/media/docs/learn/example-shrine-rope.webp){ data-zoom="1912" }

- `beach_ball`: a ball that rolls, bounces and floats, beside a small pool. **Build first**. See
  [A beach ball](../tutorials/ball.md).

    ![A large red, green and white beach ball on dark grass, and Wander standing near it.](../assets/media/docs/learn/example-beach-ball.webp){ data-button="bottom right" data-zoom="976" }

- `terrain_pit`: one piece of the open world's ground replaced by a stone floor with a pit. **Build first**, with the two
  commands in its README. See
  [A piece of the world's ground](../tutorials/terrain-chip.md).

    ![A wide paved floor with a square pit in its middle.](../assets/media/docs/learn/example-terrain-pit.webp){ data-zoom="1276" }

</div>

## Riding and moving

<div class="aom-gallery" markdown>

- `cenobia_mount`: Cenobia, the fourteenth colossus, in Agro's place: whistle for her, ride her and charge. She is
  smaller than in her fight. See [Another mount](../tutorials/another-mount.md).

    ![Wander rides Cenobia, a dark colossus on four legs in stone armour, with a face plate, tusks and two shining eyes.](../assets/media/docs/learn/example-cenobia-mount.webp){ data-zoom="1160" }

- `box_mount`: a mount with a model of its own, a placeholder to replace with yours. **Build first**. See
  [Another mount](../tutorials/another-mount.md#a-mount-of-your-own-model).

    ![Wander sits on a mount made of plain orange-brown boxes, with a dark block for a head, on bright sand.](../assets/media/docs/learn/example-box-mount.webp){ data-zoom="1134" }

- `grip_move`: a new move while holding on, on the action button. **Build first**, with
  `tools/make_grip_move_mod.py --retail NICO.DAT`.
  See [Player abilities and items](../tutorials/player-abilities.md#new-moves).

    ![Wander clings to a dark colossus with both hands, one leg slipped off and hanging down.](../assets/media/docs/learn/example-grip-move.webp){ data-zoom="1560" }

</div>
