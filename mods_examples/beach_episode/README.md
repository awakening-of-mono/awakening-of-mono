# beach_episode

Beach Episode: a swimming pond by the big tree on the low mound north of the shrine. A rope hangs from the tree's east
limb over the mound's east bank, and below it a pond is dug into the map's own ground. Run along the mound top toward
the rope, jump and hold the grab button in the air: you catch the rope and it swings from your jump and your weight.
You only hold on where you caught it and let go: you do not climb it, slide along it or steer it. Let go at the far
end of the swing and you drop into the water. Swim, push the beach ball floating there, walk out up the shore to the
east, and lie down on the beach lounger there with the action button, beside its umbrella; any push of the stick or
any button gets you up. An orchestral piece (below) fades in as you come near the
pond and fades out as you leave, over the area's own wind.

The walk-throughs are the docs site's tutorials *A rope to swing on*, *A pool in the map*, *A beach ball* and *A place
to lie down* (`rope.md`, `pool.md`, `ball.md` and `lounger.md` in `docs_site/docs/tutorials/`).

## Getting there

With the debug tools on, open the Warp window (F9). Under *Other warps*, type the coordinates

    -332.0  -0.5  33.3

and press the teleport button. You land on the mound top west of the rope, which hangs 5 to the east over the bank;
the pond lies beyond it. The tree's trunk stands about 2.5 to the south-west.

## What is in it

| Path | What |
|---|---|
| `mod.json` | `"groups": ["rope", "pond", "water", "ball", "lounger", "umbrella"]`, no dependencies |
| `main.lua` | the rope while the player is near, the dug map piece (`terrain.replace`), the pond's water and the ball once the dug ground stands, the lounger, its rest spot and the umbrella, and the music by the pond when `music/` holds it |
| `import/beach_rope.glb`, `import/beach_rope_map.json` | the rope: a thin furred tube (radius 0.045) 11 long on 14 bones, with a collision tube of its own (radius 0.12) the jump catches, made by `tools/make_rope_gltf.py --name beach_rope --length 11 --bones 14 --radius 0.045 --grip-radius 0.12`, and its import map (the cloth chain on its bones) |
| `data/pond.json` | the pond's recipe for `tools/dig_chip_pond.py`: its outline, water surface, depths, beaches, steep side and the mud on its bed; `main.lua` reads the water's outline from it too |
| `import/beach_ball.glb` | the ball, made by `tools/make_ball_gltf.py --gloss` (shiny plastic) |
| `import/lounger.glb` | the lounger, made by `tools/make_lounger_gltf.py --yaw 270` (its foot end to the west) |
| `import/umbrella.glb` | the beach umbrella, made by `tools/make_umbrella_gltf.py --toward 0` (its canopy leaning north; placed as made, north of the lounger, so it leans away from it) |
| `data/plants.json` | the plants' recipe for `tools/chip_plants.py`: which of the game's own seaweed, lake leaves and ferns to use, and where each stands |
| `make_mod.py` | builds the six groups from your own game files; the water's surface is made by `tools/make_arena_gltf.py --water outline --outline data/pond.json --repeats 1.4 --style avion` |

**The pond is the map's own ground, dug.** `make_mod.py` runs `tools/dig_chip_pond.py` on map piece 33,29 of your own
copy of the game: its two detail models and its collision, reshaped around the pond with the piece's own textures and
surface kinds, its bed darkened to brown mud that is darkest at the bottom and gone at the top of the bank (`mud` in
the recipe); everything outside the pond's outline stays the game's. Nothing of the game's is in this folder: the mod
carries only the recipe, and the dug ground lands in `groups/`, built on each player's machine.

**The plants are the game's own.** `tools/chip_plants.py` takes seaweed, lake leaves and ferns from map pieces of your
own copy and sets them, smaller, into the dug piece's detail models: they are drawn as ground is, and nothing collides
with them.

**Its shape.** The west side is a wall against the foot of the mound's step, from the lip under the rope round into an
arm that runs north-west along the mound; the rope drops you in the deep part. There are two ways to walk out, both
gentle: by the lounger on the east and at the north-east end; the rest of the bank on the plain is steeper, but can
be walked too.

**The water** is a surface in the shape of the pond's outline, which its water body lays over it, drawn with the game's own lake
material, Avion's set of layers: the water colour, its scrolling ripples and the fourth, finer ripple layer, at the
scale the game draws them at its lakes, and the reflection. Only the names of the game's textures are in it; the
body keeps them loaded while you are near.

**The rope** hangs from the limb's tip just inside the pond's lip, its lower end at about the height a running jump
down the bank takes off from. Jump about two lengths of your body before the lip: the jump carries your run onto the
rope and it swings out over the water. Your hands stay where they caught it until you let go.

**Shadows and shine.** The ball, the lounger, the umbrella and the rope cast the game's own shadows, as its fruit
and its colossi do: `make_mod.py` imports each with `--shadow`, which gives it a shadow shape made from its own model
(the rope's follows its bones). They fall away from the sun onto the ground, the bank and each other, move with the
ball as it floats, and go with the game's shadow switch. The ball is shiny plastic: the game's own shine, the one on
the sword's blade, slides over its panels as the camera moves. All four are lit by the game's light.

**With the other examples.** `shrine_rope` and `beach_ball` are the small single-piece examples the rope and ball
tutorials build; each leaves its own rope or ball out while this mod runs, so there is one rope and one ball.

To build: `python make_mod.py` (needs your own NICO.DAT; `--nico` names it). `groups/` is built from your game files
and never shared.

## The music

The mod is made for "Orchestral Beach" by velariomusic, free on Pixabay:
https://pixabay.com/music/orchestral-beach-587540/ . The mod's public
download includes it, in `music/`. The repository does not: there, download it yourself, then build with it:

    python make_mod.py --music <the downloaded .mp3>

`make_mod.py` copies it into `music/orchestral_beach.mp3` (only read, never moved or changed; an `.ogg` or `.wav`
keeps its own extension) and builds the groups as usual. `music/` is never committed. The game
converts the file into one of its own streams the first time the mod loads it (a few seconds) and keeps the converted
stream in its own cache (`cache/mod_music` in the game's data folder), so later starts read it back at once.

In the game the music fades in over 3 seconds once you are within about 20 of the pond's middle, a circle that holds
the rope's tree, the pond, the lounger and the umbrella, and fades out over 4 seconds once you are past about 24. It
plays on while you ride in on Agro, swing on the rope, swim and rest on the lounger, and loops while you stay.
The area's own ambience, the wind, plays on under it at 0.6 of its usual level (about -4 dB), dipping over the
music's fade in and coming back over its fade out; its sounds stay the game's own. `MUSIC` at the top of `main.lua`
holds the circle, the fades and the volume (0.7), `AMBIENT_UNDER_MUSIC` the wind's share. Without the file the mod
runs as before, with one line in the log.

## Credits

By cylfox. The rope, the ball, the lounger and the umbrella are generated by the tools named above; the pond's ground and the
water's textures are your own copy's. The music, "Orchestral Beach", is by velariomusic (Pixabay).
