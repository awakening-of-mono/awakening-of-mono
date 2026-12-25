# Cloth and chains

Wander's mantle, the hair on his head, the fringe on his tunic and Agro's long bridle chains all move through one
simulation of the game's: strands of points, each strand pinned at the top to a bone and pulled toward a second point
on the body, with gravity, wind and damping. The `cloth` table lets a mod read and change the game's own strands, and
put strands of its own on a colossus's bones: a tail, hair, a hanging chain.

!!! note "Early API"
    The `cloth` calls are experimental: they may change in any release, and [API changes](../reference/api_changes.md)
    lists each break. They work only from `on_tick`, an observer or a hook.

## The five values

Every strand runs on five numbers:

| Value | What it does |
|---|---|
| `pull` | How strongly the strand is pulled toward its pull point (on the body for the game's cloth, the motion's tip for a mod chain) |
| `stiffness` | How far down the strand that pull reaches: high holds the line, low lags and swings longer |
| `damping` | 0 to 1: the share of its speed a point loses each step |
| `gravity` | Gravity's share: high makes a chain swing faster and straighter, not less |
| `wind` | The wind's share: the world's wind where the body stands (a colossus's own wind record), or a mod's `air` |

A strand has no rest shape: it lies along the line from its pinned top toward its pull point, bent by gravity, wind and
its own swing.

<figure id="chain-values" class="aom-shot" markdown style="--ratio: 1280 / 718; --pin1: 91% 75% auto 1%; --key1: #ffd040; --pin2: 91% 52% auto 26%; --key2: #4dd0e1; --pin3: 91% 27% auto 51%; --key3: #ff8a65; --pin4: 91% 2% auto 76%; --key4: #aed581">

![Four dark ropes hang side by side from the same height. The first is crumpled near the top and its lower half is thrown out to the left. The second is almost straight, leaning a little left. The third bends left in its upper half and hangs straight below. The fourth is almost straight, with only its lower end swung out to the right.](../assets/media/docs/learn/chain-values.webp)
<svg viewBox="0 0 1280 718" aria-hidden="true">
<g><path d="M147 640L270 310"/><circle cx="270" cy="310"/></g>
<g><path d="M474 620L555 330"/><circle cx="555" cy="330"/></g>
<g><path d="M794 620L726 420"/><circle cx="726" cy="420"/></g>
<g><path d="M1114 620L1085 380"/><circle cx="1085" cy="380"/></g>
</svg>

- Defaults
- `stiffness` 2, not 0.2
- `damping` 0.1, not 0
- `gravity` 10, not 1

<figcaption markdown>

Four copies of one chain, 40 ticks after the same jolt moved their tops to the right. The first has the
[default values](#a-chain-on-a-colossus), the others one value changed each. `wind` is 0 on all four, because the world's gusts would hide the difference.

</figcaption>
</figure>

## The game's own cloth

`cloth.list()` lists every strand set the game is moving right now:

```lua
for _, c in ipairs(cloth.list()) do
    log.info(string.format("0x%08x #%d %s: %d x %d, pull %.2f gravity %.2f damping %.2f stiffness %.2f wind %.2f",
        c.object, c.chain, c.name, c.strands, c.nodes, c.pull, c.gravity, c.damping, c.stiffness, c.wind))
end
```

On the field after a New Game that is 24: Wander's 14 fringe pieces, the 5 hair pieces on his head, the mantle's two
grids (4 strands of 6 points each, `wanda_mantle`), a `hangpoint`, and Agro's two long chains (`horsechainlong`).

<figure id="mantle-points" class="aom-shot" markdown style="--ratio: 1200 / 1074; --pin1: 18.0% auto auto 71.7%; --key1: #ff5252; --pin2: 42.0% auto auto 71.7%; --key2: #ffd040; --pin3: 93.1% auto auto 75.0%; --key3: #f07cff">

![Wander from behind, his mantle hanging down his back. Four lines of six points run down it from the shoulders to the hem: a square at the top of each, then five dots. A ring, the pull point, sits near each lower end.](../assets/media/docs/learn/mantle.webp)
<svg viewBox="0 0 1200 1074" aria-hidden="true">
<polyline points="450,348 450,459 448,566 442,678 425,796 420,926"/>
<polyline points="517,313 520,422 524,526 522,637 515,749 500,874"/>
<polyline points="661,316 682,427 692,535 700,642 702,753 696,879"/>
<polyline points="763,348 782,459 793,565 806,671 814,781 818,902"/>
<g><path d="M860 193L763 348"/><rect x="436" y="334" width="28" height="28" style="fill: var(--key); stroke: #0b0d10; stroke-width: 1px"/><rect x="503" y="299" width="28" height="28" style="fill: var(--key); stroke: #0b0d10; stroke-width: 1px"/><rect x="647" y="302" width="28" height="28" style="fill: var(--key); stroke: #0b0d10; stroke-width: 1px"/><rect x="749" y="334" width="28" height="28" style="fill: var(--key); stroke: #0b0d10; stroke-width: 1px"/></g>
<g><path d="M860 451L793 565"/><circle cx="450" cy="459" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="448" cy="566" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="442" cy="678" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="425" cy="796" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="420" cy="926" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="520" cy="422" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="524" cy="526" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="522" cy="637" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="515" cy="749" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="500" cy="874" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="682" cy="427" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="692" cy="535" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="700" cy="642" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="702" cy="753" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="696" cy="879" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="782" cy="459" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="793" cy="565" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="806" cy="671" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="814" cy="781" style="stroke: #0b0d10; stroke-width: 1px"/><circle cx="818" cy="902" style="stroke: #0b0d10; stroke-width: 1px"/></g>
<g><path d="M900 1000L872 895"/><circle cx="474" cy="918" style="fill: none; stroke: var(--key); opacity: 0.8"/><circle cx="559" cy="912" style="fill: none; stroke: var(--key); opacity: 0.8"/><circle cx="766" cy="903" style="fill: none; stroke: var(--key); opacity: 0.8"/><circle cx="872" cy="895" style="fill: none; stroke: var(--key); opacity: 0.8"/></g>
</svg>

- Pinned to the body
- Free points
- Pull point

<figcaption markdown>

The points the game moves in the back of the mantle. Each of the 4 strands is pinned at its top point, a square. Its
other 5, the dots, move freely, drawn toward a pull point on the body, a ring.

</figcaption>
</figure>

`cloth.nodes(object, chain, strand)` gives a strand's points now, top first. `cloth.tune` changes a set's values; the
ones you leave out stay:

```lua
-- a heavier, slower mantle
for _, c in ipairs(cloth.list()) do
    if c.name:find("wanda_mantle") then
        cloth.tune(c.object, c.chain, { gravity = c.gravity * 2, damping = 0.4 })
    end
end
```

`cloth.reset()` puts back every value your mod changed (or `cloth.reset(object, chain)` one set); they also come back
when the mod unloads. A set belongs to its cloth file, so everything drawing from that file changes with it.

## A chain on a colossus

`cloth.chain` puts a chain on a run of a colossus's bones: the first bone stays where the motion puts it, the ones
below it follow the simulated points.

```lua
local id, why = cloth.chain {
    colossus = h,
    from = 30, to = 33,          -- skeleton node numbers; each one down to `to` is the next one's parent
    stiffness = 0.5, damping = 0.2,
    colliders = { { from = 10, to = 12, radius = 0.8 } },   -- pushed out of a capsule on the body
}
if not id then log.warn(why) end
```

`cloth.skeleton(h)` lists each node's parent, to find a run. A value you leave out is Agro's long chains' (pull 0.1,
gravity 1, damping 0, stiffness 0.2, wind 0.2): a loose, hanging chain. For a tail that keeps its motion's line and
only swings when the body moves, raise `pull` and `stiffness` (pull 0.2, stiffness 2, damping 0.25 held a leg of
Dormin's on its line and settled a sudden move in under 3 seconds; at stiffness 0.5 its first swing halved in about 3
seconds, and then it kept swinging about its place for as long as it was watched, over 20 seconds).

`cloth.chain_state(id)` shows the simulated points (`nodes`), where the motion puts the tip (`target`) and the bones'
joints after they were turned (`joints`). `cloth.chain_set(id, values)` changes the values at any time,
`cloth.remove(id)` takes the chain off and the bones follow the motion again. A chain goes with its colossus.

A chain swings in the wind where its colossus stands, scaled by its `wind`. To blow it yourself, give it an `air` of
your own: `cloth.chain_set(id, { air = { 0.5, 0, 0 } })` (`air = false` gives it the world's wind back). The wind is
added to each point's speed every step, so it is strong: 0.5 at `wind` 1 pushes about as hard as `gravity` 2.

An imported colossus can carry its chains in its own data, so it needs no code: see
[Chains: hair, tails and hanging things](../authoring-blender.md#chains-hair-tails-and-hanging-things).

## Things to know

- Gravity is the game's own, made for Wander's size. On a large colossus a long chain hangs under it only a little;
  raise `gravity` for a heavier look.
- The simulation keeps each point no further than its share of the length from the one above, and pulls the strand
  straight toward its tip: a run the motion keeps bent (a knee) straightens.
- Colliders are cylinders from one joint to another, lengthened by their radius past both ends; nothing else on the
  body pushes a chain away. Each step pushes a point inside one out to its radius, then keeps the point within its
  share of the length from the one above, as the game's robes do: a chain pulled taut across a collider stays a little
  inside it, a loose one goes round it. `cloth.chain_state(id).contacts` shows a point's distance from the axis before
  the step, after the push and after the step.
