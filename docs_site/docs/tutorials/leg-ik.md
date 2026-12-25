# Feet on the ground

A colossus's motions are made on flat ground. On a slope the feet float above the ground on one side and sink into
it on the other. Leg IK bends each leg so its foot lands on the ground under it, as
[the game does for Wander](../game/animation.md#feet-pair). There are three ways: the game's own
leg IK, switched on by the import ([`ik_legs`](../authoring-blender.md#legs-that-fit-the-ground)); one call that lets
the host do the work; or your own solver in Lua.

The sample is `leg_ik` (`mods_examples/leg_ik` in the repository): an imported model, the Khronos glTF sample Fox, walks
on the spot on a slope, first as its motion places the feet, then with the game's own leg IK, then with
`colossus.foot_ik`, then with the Lua solver in `ik.lua`. Then it walks across the field, at a slow pace and at its
walk's own stride: with the motion's feet, with planted feet that step with the walk, with planted feet that step by
reach alone, and with the game's own leg IK.

Its model and map are in its `import` folder. Build its group from your own copy of the game first, and then copy the
folder into the game's `mods` folder:

```
python mods_examples/leg_ik/make_mod.py --nico NICO.DAT
```

!!! note "Early API"
    The leg and pose calls here are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## Legs are three nodes

A leg is three skeleton nodes from the body down: the hip (or shoulder), the knee (or elbow) and the foot. The Fox's
joints take Dormin's node numbers, so its legs are:

```lua
--8<-- "mods_examples/leg_ik/main.lua:legs"
```

## The game's own: ik_legs

A model imported with `"ik_legs"` in its map file carries the data the game's colossi use: its chosen motions fit the
feet to the ground with no code. The Fox's map names its four legs, each from the hip or shoulder to the foot:

```json
--8<-- "mods_examples/leg_ik/import/fox_map.json:52:57"
```

`colossus.game_ik(h, false)` turns it off for that colossus and
`colossus.game_ik(h, true)` back on. Turn one way off before turning the other on, in either order: they are not meant to
run together. While it is on and the body follows the ground, the body stands at the motion's own height over the
lowest ground under a foot, as `foot_ik` stands it.

## One call: colossus.foot_ik

```lua
colossus.foot_ik(h, { legs = LEGS })
```

From then on, each time the colossus is posed, every foot keeps the height the motion gives it above the pose's
lowest foot (a raised foot stays raised), measured from the ground under that foot instead of under the body. The
body sits on the ground of its lowest foot, and the other legs bend up to theirs. `colossus.foot_ik(h, false)` turns
it off.

| Field | Default | |
|---|---|---|
| `legs` | | Up to 8 legs, each `{upper, lower, foot}` |
| `lift` | the spawn's `clearance` | How high the foot node sits above the ground when the foot is down |
| `smooth` | 0.5 | The share of each change taken per pose: lower is softer |
| `weight` | 1 | 0..1, how far the feet move to the ground |
| `max_up`, `max_down` | 0 (no limit) | The most a foot is moved |
| `solve` | true | false only measures |
| `log` | 0 | Every this many poses, log each leg's foot height above its ground, before and after, its knee and its steps |
| `plant` | false | Feet stay where they stand while the body moves, and step (below) |
| `step` | | With `plant`: `stride`, `band`, `reach`, `time`, `height`, `lead`, `max_swing` (below) |

## Knees that stay the right way round

A leg that straightens has no clear bend left, and a solver can bend it back the wrong way. `foot_ik` remembers the
way each knee bent while the leg was bent and keeps to it. You can also give a leg a `pole`, a direction in the
body's frame (its front is +Z) that the knee turns toward:

```lua
{ 14, 15, 16, pole = { 0, -1.7, -4.4 } }  -- the left fore leg's elbow points back and down
```

## Feet that stay planted

When the body moves, a foot that follows the motion slides over the ground. With `plant = true` each foot stays where
it stands until the walk lifts it. Then it swings with the motion's foot and is planted again where the walk sets it
down. Move the body at the walk's own stride (the stance foot's slide that `colossus.measure_motion` reports, times
the scale and the rate) and a standing foot stays where it is. A foot the motion keeps down, as in a stand or a turn
on the spot, steps once the motion's foot has got `reach` away from it: it lifts, swings along an arc and lands a
little past the motion's foot.

```lua
--8<-- "mods_examples/leg_ik/main.lua:plant"
```

| `step` field | Default | |
|---|---|---|
| `stride` | true | The walk's own lifts and landings step the feet |
| `band` | 0.15 | How near its lowest, as a share of its swing height, the motion's foot counts as down |
| `reach` | 0.4 of the leg | How far the motion's foot gets from the planted one before the foot steps |
| `time` | 0.35 | Seconds a step takes |
| `height` | 0.15 of the leg | How high the arc lifts the foot |
| `lead` | 0.5 | How far past the motion's foot the foot lands, as a share of `reach` |
| `max_swing` | half the legs | How many feet may be off the ground at once |

In the sample the Fox walks 120 units at its walk's stride, 34 a second: with its motion's feet a standing foot slides
12 to 35 a second; planted and stepping with the walk, at most 2, and no knee turns over.

<figure id="planted-feet" class="aom-shot aom-diagram" markdown style="--ratio: 1288 / 596; --phone: 1288 / 524; --pin1: 10.1% 66% auto 2.4%; --key1: #d9534f; --pin2: 52.3% 66% auto 2.4%; --key2: #3a9a50; --pin3: 92.6% 34% auto 40%; --key3: #3e8ec7; --pin4: 92.6% 5% auto 69%; --key4: #c9772b">

<svg viewBox="0 0 1288 596" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Two tracks of the same walk seen from above, one over the other, both going right. In the upper one, with the motion&#x27;s own feet, each standing foot leaves a smear along the ground, up to about 7 units long. In the lower one, with planted feet, each stand is a single dot.">
<path d="M40 186H1246M1228 174l20 12l-20 12" style="vector-effect: none; fill: none; stroke-width: 5px"/><path d="M40 426H1246M1228 414l20 12l-20 12" style="vector-effect: none; fill: none; stroke-width: 5px"/><path d="M1130 306h82" style="vector-effect: none; fill: none; stroke: var(--ink); stroke-width: 6px"/><path d="M1130 297v18M1212 297v18" style="vector-effect: none; fill: none; stroke: var(--ink); stroke-width: 6px"/><text x="1080" y="317">10</text>
<g></g>
<g></g>
<g><path d="M334.8 135.4L333.2 135.6L331.6 135.8L330.0 136.0L327.7 136.2L324.7 136.5L321.7 136.7L318.6 137.0L315.5 137.3L311.7 137.6L308.0 137.9L304.1 138.2L300.3 138.6L296.9 138.9L293.9 139.2L290.8 139.6L287.8 140.0L285.1 140.3M747.6 137.0L744.5 137.3L740.8 137.6L737.0 137.9L733.1 138.2L729.3 138.6L725.9 138.9L722.9 139.2L719.9 139.6L716.8 140.0L714.1 140.3L713.7 140.8L713.3 141.2L712.9 141.7L712.6 142.2L706.5 143.3L707.6 143.8L708.7 144.3L709.8 144.8L711.0 145.3L712.2 145.7M127.4 231.4L126.8 231.1L126.2 230.7L125.5 230.3L124.8 230.0L119.5 229.7L114.2 229.4L108.8 229.1L103.5 228.8L98.1 228.5L92.4 228.2L86.7 227.9L81.2 227.6L76.2 227.3M543.5 236.9L543.7 236.6L543.8 236.2L543.9 235.9L544.5 235.5L545.9 235.0L547.4 234.6L548.8 234.1L550.3 233.6L551.7 233.2L553.2 232.7L554.6 232.3L555.9 231.8L556.4 231.4L555.9 231.1L555.2 230.7L554.5 230.3L553.8 230.0L548.5 229.7L543.2 229.4L537.8 229.1M113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4L113.5 374.4h.01M406.8 376.3L406.8 376.3L406.8 376.3L406.8 376.3h.01M542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4L542.5 374.4h.01M835.8 376.3L835.8 376.3L835.8 376.3L835.8 376.3h.01M157.5 470.5L157.6 470.5L158.0 470.5L158.3 470.5L158.6 470.5L158.9 470.5M290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5L290.6 476.5h.01M586.5 470.5L586.5 470.5L586.5 470.5L586.5 470.5L586.5 470.5L586.5 470.5L586.5 470.5h.01M719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5L719.6 476.5h.01" style="vector-effect: none; fill: none; stroke-linecap: round; stroke-linejoin: round; stroke-width: 18px"/></g>
<g><path d="M358.6 143.6L361.9 143.2L365.2 142.8L367.6 142.3L368.9 142.0L370.2 141.6L371.5 141.3L372.8 140.9L369.7 140.6L366.6 140.4M768.8 148.2L768.8 147.8L768.8 147.4L768.7 146.9L769.6 146.5L772.5 146.0L775.4 145.5L778.2 145.0L781.1 144.5L784.3 144.1L787.6 143.6L790.9 143.2L794.2 142.8L796.6 142.3L797.9 142.0L799.2 141.6L800.5 141.3L801.9 140.9M598.6 224.4L596.8 224.6L594.9 224.8L593.0 225.0L591.1 225.1L588.3 225.4L584.4 225.6L580.4 225.9L576.4 226.2L572.4 226.4L567.3 226.7L562.0 227.1L556.6 227.4L551.2 227.8L546.8 228.1L543.1 228.5M1038.6 236.8L1047.3 237.2L1056.1 237.6L1065.0 238.0L1076.9 238.3L1090.8 238.4M561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5h.01M990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5h.01M770.6 467.5L771.7 467.5L771.9 467.5L771.9 467.5M1199.9 467.5L1200.8 467.5L1200.9 467.5L1200.9 467.5L1200.9 467.5L1200.9 467.5" style="vector-effect: none; fill: none; stroke-linecap: round; stroke-linejoin: round; stroke-width: 18px"/><path d="M358.6 143.6L361.9 143.2L365.2 142.8L367.6 142.3L368.9 142.0L370.2 141.6L371.5 141.3L372.8 140.9L369.7 140.6L366.6 140.4M768.8 148.2L768.8 147.8L768.8 147.4L768.7 146.9L769.6 146.5L772.5 146.0L775.4 145.5L778.2 145.0L781.1 144.5L784.3 144.1L787.6 143.6L790.9 143.2L794.2 142.8L796.6 142.3L797.9 142.0L799.2 141.6L800.5 141.3L801.9 140.9M598.6 224.4L596.8 224.6L594.9 224.8L593.0 225.0L591.1 225.1L588.3 225.4L584.4 225.6L580.4 225.9L576.4 226.2L572.4 226.4L567.3 226.7L562.0 227.1L556.6 227.4L551.2 227.8L546.8 228.1L543.1 228.5M1038.6 236.8L1047.3 237.2L1056.1 237.6L1065.0 238.0L1076.9 238.3L1090.8 238.4M561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5L561.1 383.5h.01M990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5L990.1 383.5h.01M770.6 467.5L771.7 467.5L771.9 467.5L771.9 467.5M1199.9 467.5L1200.8 467.5L1200.9 467.5L1200.9 467.5L1200.9 467.5L1200.9 467.5" style="vector-effect: none; fill: none; stroke-linecap: round; stroke-linejoin: round; stroke-width: 8px; stroke: var(--aom-popup)"/></g>
</svg>
<svg viewBox="0 0 1288 596" aria-hidden="true">
<g><path d="M234 60L256 142"/><circle cx="256" cy="142"/></g>
<g><path d="M234 312L435 376"/><circle cx="435" cy="376"/></g>
<g><path d="M683 552L591 498"/><circle cx="591" cy="498"/></g>
<g><path d="M1056 552L776 496"/><circle cx="776" cy="496"/></g>
</svg>

- The motion's feet drag
- Planted feet stay
- Hind feet
- Fore feet

<figcaption markdown>

The same walk from above, going right: left feet above the line, right feet below it. Filled marks are the hind feet standing, open ones the fore feet. A round mark is a foot that stays on its spot, a long one a foot that slides, drawn to scale; the bar is 10 units.

</figcaption>
</figure>

## Your own solver: colossus.on_pose

`mod.on_tick` runs too early: the game poses the body again after it. `colossus.on_pose(h, fn)` runs `fn` at the
right moment, after the motion has posed the body and before it is drawn. Inside it:

- `colossus.pose_node(h, i)` gives node `i`'s place in the world under the pose being built;
- `colossus.pose_rotate(h, i, ax, ay, az, degrees)` turns node `i` about a direction in the world, through the node
  itself; the nodes below it follow;
- `colossus.terrain(h, x, z)` gives the ground's height.

That is all a two-bone solver needs. First bend the knee until the hip-to-foot distance equals the hip-to-target
distance, then swing the hip so the foot lands on the target:

```lua
--8<-- "mods_examples/leg_ik/ik.lua:two_bone"
```

and call it from the callback:

```lua
local solver = IK.new(h, { legs = LEGS, lift = 0.4 })
colossus.on_pose(h, function() solver:pose() end)
```

`colossus.on_pose(h, nil)` removes the callback. If it raises an error it is turned off and the error shows in the
Mods window.
