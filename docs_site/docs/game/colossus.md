# A colossus

A colossus is a script character object: a body built from its object definition, plus a "brain" that runs on the
object's own thread every tick. The Knight is the example below; the others follow the same
pattern with their own work structs and loops.

## Building the body

```mermaid
flowchart TD
    L["loadObj_linkimpl<br/>a GameObject definition"] --> I[initScriptCharObj]
    I --> C[CreateScriptCharObj]
    C --> CH[InitCharacterObj]
    CH --> SK["skeleton record:<br/>node and IK counts"]
    CH --> CO["InitCollisionFinder<br/>InitCollisionEdgeLinkDB"]
    CH --> DM[InitDamageClass]
    CH --> AN["InitAnimationClassWithFrame<br/>the start motion"]
    CH --> LY["InitLayoutObj<br/>InitJudgeVolumeClass"]
    C --> SO[initScriptObj]
```

`InitCharacterObj` <a class="aom-src" href="aom-src:src/manager/character/character_obj/init_character_obj.h#InitCharacterObj" title="The source on GitHub" aria-label="Source"></a>
reads everything from the definition: the skeleton record (its nodes and IK chains), the collision, the damage
class, the start motion, and the layout. Motions are
`.anb` files; see [Game data](data.md).

A colossus is one skeleton with several models on it. The one you see is the finest. Nobody climbs or hits that one: the
hands, the feet and the arrows meet a coarser body, whose triangles say what can be held. A second, tiny file holds the
weak points. A third holds walls that only a falling player meets: they stand off his waist and lead a fall back onto
the body (see [Push and fly walls](climbing.md#push-and-fly-walls)). The last is a closed hull that is never drawn; the
game stretches it through whatever lies below to find [the shadow](rendering.md#shadows-layer-7).

<figure id="valus-parts" class="aom-panels" data-button="bottom right" markdown style="--ratio: 800 / 520; --columns: 3">

- **Skeleton**

    ![The skeleton inside a pale body: bones from the pelvis up to the head, out along both arms to many small finger joints, and down both legs.](../assets/media/docs/learn/valus-skeleton.webp)

    58 nodes. Motions turn these.

- **Visible model**

    ![Valus from behind, arms straight out: white fur on his back and one calf, stone skin, and mossy stone bands on arms, hips and knees.](../assets/media/docs/learn/valus-model.webp)

    13,781 triangles.

- **Collision**

    ![A coarser body of triangles. Back, buttocks, one calf and patches on both arms are green, the rest grey; small red marks lie on the head, the right arm and the calf.](../assets/media/docs/learn/valus-collision.webp)

    1,766 triangles; green can be held. Red are the weak points, from their own file.

- **Walls for a fall**

    ![Blue panels stand out like an open bowl round the waist of the pale body, wider at the top.](../assets/media/docs/learn/valus-walls.webp)

    25 triangles in blue. Only a falling player hits them.

- **Shadow hull**

    ![A simple grey body of large triangles in the same pose.](../assets/media/docs/learn/valus-hull.webp)

    429 triangles. It is never seen, only its shadow.

<figcaption markdown>

Valus from behind, taken apart: the skeleton and four models it carries, all in the rest pose.

</figcaption>
</figure>

## The brain

The definition names a start function. For the Knight it is `nico_KnightBossStart`
<a class="aom-src" href="aom-src:src/gamecore/boss/knight.h#nico_KnightBossStart" title="The source on GitHub" aria-label="Source"></a>,
which runs once:

1. `SCRGetSizeOfBossWork` sizes the boss's memory from the definition's damage and weak-point tables.
2. `SCRCharaInitBossWork` <a class="aom-src" href="aom-src:src/gamecore/boss/boss_work.h#SCRCharaInitBossWork" title="The source on GitHub" aria-label="Source"></a>
   builds the boss work: the damage table, the weak-point table (a harder one on Hard), maximum life, and current
   life less any damage saved from an earlier try. It sets up the blood and weak-point effects and fills the life
   bar (`bosslifebar_resethp`).
3. `initScriptDataSystem` sets up the colossus's script data: its AI, which `updateScriptDataSystem` runs each tick.
4. The thread jumps to the colossus's loop, for the Knight `taskKnightBossScriptLoop`.

Each tick the loop does the same things, then yields to the next object:

```mermaid
flowchart LR
    A["SCRExecBossPreProcess<br/>hits, damage, life bar"] --> B[CharaCtrlResetAllScriptCtrlStatus]
    B --> C["updateScriptDataSystem<br/>the AI"]
    C --> D[SCRExecBossPostProcess]
    D --> E["scrRunM(1)<br/>yield"]
    E --> A
```

The AI switches behaviour by setting control states (`CharaCtrlSetScriptCtrlStatus`) and through the colossus's own
script functions, such as `SCRFuncKnightSetStand` and `SCRFuncKnightSetWalk`.

## How it notices you

A colossus notices you in one of three ways, tested every tick by `perceptionExec`
<a class="aom-src" href="aom-src:src/gamecore/ai/ai_util/perception.h#perceptionExec" title="The source on GitHub" aria-label="Source"></a> and `updatePerceptionWork`
<a class="aom-src" href="aom-src:src/gamecore/locomotion/slow_leg_ctrl_work.h#updatePerceptionWork" title="The source on GitHub" aria-label="Source"></a>:

- **It sees you.** You are within its range and inside the angle its head faces, and nothing solid stands between its
  head and you. Sight goes where the head turns, not the body.
- **You are near it.** Within a much shorter distance it notices you on every side, even behind its back and behind a
  rock.
- **It hears a whistling arrow.** While one is in flight and the colossus neither sees you nor has you near, it takes
  the arrow's place for yours.

Neither of the first two is instant. Valus needs you in sight for half a second, or near for 2 seconds. Once he has
noticed you he keeps you for 1.5 seconds after you are gone, then goes to his "lost" behaviour.

<figure id="valus-notices" class="aom-shot aom-diagram" markdown style="--ratio: 1288 / 772; --phone: 1288 / 652; --pin1: 91% 74.8% auto 2.4%; --key1: #3e8ec7; --pin2: 91% 50.7% auto 26.5%; --key2: #c9772b; --pin3: 91% 26.5% auto 50.7%; --key3: #9a72c9; --pin4: 91% 2.4% auto 74.8%; --key4: #d9534f">

<svg viewBox="0 0 1288 772" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Valus from above, facing up. A fan spreads from his head, 80 units long and 160 degrees wide. A rock in it leaves a hatched strip behind it, out of his sight. A small circle around him, 10 units, is all he has behind his back; a dashed circle of 40 units takes its place while the player climbs on him.">
<path d="M671 432L669 424L662 416L662 414L658 413L654 402L650 398L634 409L622 408L615 413L614 412L610 424L611 434L616 434L621 430L627 426L631 432L627 437L629 444L632 443L631 445L635 447L638 444L641 446L642 444L644 449L646 447L646 449L647 447L648 449L649 447L650 449L650 447L651 448L654 442L659 444L665 441L670 436L671 432Z" style="fill: rgba(var(--aom-ink), 0.35); stroke: none"/><path d="M769 228L765 249L775 264L791 266L810 258L816 238L798 219L779 217Z" style="fill: rgba(var(--aom-ink), 0.55); stroke: none"/><text x="1048" y="281">80</text><text x="644" y="169">160°</text><text x="719" y="458">10</text><text x="776" y="628">40</text><path d="M422 371A225 225 0 0 1 866 371" style="stroke-width: 3px"/>
<g><path d="M644 410L258 342A392 392 0 0 1 874 93L776 227L806 253L926 137A392 392 0 0 1 1030 342Z" style="fill: var(--key); fill-opacity: 0.2"/></g>
<g><path d="M595 424a49.0 49.0 0 1 0 98.0 0a49.0 49.0 0 1 0 -98.0 0Z" style="fill: none; stroke-width: 6px"/></g>
<g><path d="M448 424a196.0 196.0 0 1 0 392.0 0a196.0 196.0 0 1 0 -392.0 0Z" style="fill: none; stroke-dasharray: 16 10"/></g>
<g><path d="M776 227L874 93A392 392 0 0 1 926 137L806 253" style="stroke-dasharray: 10 8"/><path d="M801 194L824 236M815 174L841 219M830 154L859 202M844 134L877 185M859 114L894 168M873 95L912 151" style="stroke-width: 3px"/></g>
</svg>
<svg viewBox="0 0 1288 772" aria-hidden="true">
<g><path d="M178 703L378 323"/><circle cx="378" cy="323"/></g>
<g><path d="M488 703L609 459"/><circle cx="609" cy="459"/></g>
<g><path d="M800 703L685 616"/><circle cx="685" cy="616"/></g>
<g><path d="M1110 703L870 192"/><circle cx="870" cy="192"/></g>
</svg>

- He sees you
- Near him
- While you climb
- Behind a rock

<figcaption markdown>

What Valus notices on his patrol, from above and to scale, in the game's units. Half a second in his sight is enough, or 2 seconds within 10 units on any side. While you climb him, the dashed circle counts instead. The rock is an example.

</figcaption>
</figure>

The numbers belong to what the colossus is doing. Each of its behaviours, which the game's data calls modes, names one
record of them (`SCRPerceptionParam`). Valus has a record of zeros while he wakes up: he is blind then, whatever you
do. On patrol he uses the ones in the picture. While you climb him he uses another, which covers 40 units on every side
and keeps you for 15 seconds, so he does not lose you on his own back.

The cloak that makes Wander invisible ends both sight and nearness (`equipmentInvisibilityCloak`).

The other colossi follow the same rules with their own numbers. Kuromori sees only 40 units and feels nothing nearby;
Hydrus and Phalanx see 200 and feel you within 130 on every side. Dirge's record is all zeros: only the whistling arrow
is left. Celosia looks all round on patrol, but only 60 degrees to each side in an attack.

<figure id="senses" class="aom-shot aom-diagram" markdown style="--room: 0.6rem; --ratio: 1288 / 684; --phone: 1288 / 684; --pin1: 51.5% 66% auto 4%; --key1: #3e8ec7; --pin2: 51.5% 6% auto 58%; --key2: #c9772b">

<svg viewBox="0 0 1288 684" preserveAspectRatio="xMidYMin slice" role="img" aria-label="The senses of fifteen colossi as fans seen from above, all at one scale and facing up, each with its colossus&#x27;s number. 16 sees farthest, 300 units over half a circle. 3, 5, 7 and 13 see 200 units; 7 and 13 also feel 130 units all round. 8 sees only 40 units, 11 and 14 see 60, and 11 sees in a full circle.">
<path d="M40 650h68.0M40 660v-20M108.0 660v-20" style="stroke-width: 3px; stroke: var(--ink)"/><text x="234" y="289">16</text><text x="600" y="364">7, 13</text><text x="879" y="282">3</text><text x="1140" y="276">5</text><text x="102" y="598">4</text><text x="298" y="598">2</text><text x="489" y="598">12</text><text x="671" y="598">9</text><text x="840" y="598">1, 6, 15</text><text x="990" y="598">11</text><text x="1123" y="598">14</text><text x="1236" y="598">8</text><text x="160" y="662">100</text>
<g><path d="M234.0 232.0L30.0 232.0A204.0 204.0 0 0 1 438.0 232.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M599.6 232.0L463.6 232.0A136.0 136.0 0 0 1 735.6 232.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M879.0 232.0L761.3 164.0A136.0 136.0 0 0 1 996.8 164.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M1140.2 232.0L1022.4 164.0A136.0 136.0 0 0 1 1258.0 164.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M102.1 508.0L30.0 435.9A102.0 102.0 0 0 1 174.2 435.9Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M298.3 508.0L230.3 508.0A68.0 68.0 0 0 1 366.3 508.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M489.4 508.0L422.4 496.2A68.0 68.0 0 0 1 556.4 496.2Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M671.3 508.0L612.5 474.0A68.0 68.0 0 0 1 730.2 474.0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M839.9 508.0L786.3 498.6A54.4 54.4 0 0 1 893.5 498.6Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M949.6 508.0a40.8 40.8 0 1 0 81.6 0a40.8 40.8 0 1 0 -81.6 0Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M1122.6 508.0L1087.2 487.6A40.8 40.8 0 0 1 1157.9 487.6Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/><path d="M1236.0 508.0L1216.8 488.8A27.2 27.2 0 0 1 1255.2 488.8Z" style="fill: var(--key); fill-opacity: 0.22; stroke-width: 3px"/></g>
<g><path d="M220.4 232.0a13.6 13.6 0 1 0 27.2 0a13.6 13.6 0 1 0 -27.2 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M511.2 232.0a88.4 88.4 0 1 0 176.8 0a88.4 88.4 0 1 0 -176.8 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M872.2 232.0a6.8 6.8 0 1 0 13.6 0a6.8 6.8 0 1 0 -13.6 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M88.5 508.0a13.6 13.6 0 1 0 27.2 0a13.6 13.6 0 1 0 -27.2 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M482.6 508.0a6.8 6.8 0 1 0 13.6 0a6.8 6.8 0 1 0 -13.6 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M664.5 508.0a6.8 6.8 0 1 0 13.6 0a6.8 6.8 0 1 0 -13.6 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M833.1 508.0a6.8 6.8 0 1 0 13.6 0a6.8 6.8 0 1 0 -13.6 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M987.0 508.0a3.4 3.4 0 1 0 6.8 0a3.4 3.4 0 1 0 -6.8 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/><path d="M1121.2 508.0a1.4 1.4 0 1 0 2.7 0a1.4 1.4 0 1 0 -2.7 0Z" style="fill: var(--key); fill-opacity: 0.35; stroke-width: 2px"/></g>
</svg>
<svg viewBox="0 0 1288 684" aria-hidden="true">
<g><path d="M245 352L144 172"/><circle cx="144" cy="172"/></g>
<g><path d="M979 352L661 268"/><circle cx="661" cy="268"/></g>
</svg>

- Seen in front
- Near, on every side

<figcaption markdown>

How far the colossi notice you on patrol, all at one scale: the bar is 100 of the game's units. The numbers are the order you fight them in. Malus, 16, never patrols: his is the one for his attacks. Dirge, 10, is missing: its sight and nearness are both 0.

</figcaption>
</figure>

On patrol, in the game's units, with the degrees it sees to each side:

| Colossus | Near | Sight | Seen after | Near after | Kept |
|---|---|---|---|---|---|
| 1&nbsp;Valus | 10 | 80, 80° | 0.5 s | 2 s | 1.5 s |
| 2&nbsp;Quadratus | 0 | 100, 90° | 0.5 s | – | 90 s |
| 3&nbsp;Gaius | 10 | 200, 60° | 0.5 s | 2 s | 5 s |
| 4&nbsp;Phaedra | 20 | 150, 45° | 0.5 s | 10 s | 2 s |
| 5&nbsp;Avion | 0 | 200, 60° | 0 s | – | 20 s |
| 6&nbsp;Barba | 10 | 80, 80° | 0.5 s | 2 s | 1.5 s |
| 7&nbsp;Hydrus | 130 | 200, 90° | 0 s | 0 s | 1 s |
| 8&nbsp;Kuromori | 0 | 40, 45° | 0.3 s | – | 5 s |
| 9&nbsp;Basaran | 10 | 100, 60° | 1 s | 10 s | 16 s |
| 10&nbsp;Dirge | 0 | 0 | – | – | – |
| 11&nbsp;Celosia | 5 | 60, 180° | 0.2 s | 1 s | 1 s |
| 12&nbsp;Pelagia | 10 | 100, 80° | 0.5 s | 2 s | 9 s |
| 13&nbsp;Phalanx | 130 | 200, 90° | 0 s | 0 s | 1 s |
| 14&nbsp;Cenobia | 2 | 60, 60° | 0.2 s | 5 s | 30 s |
| 15&nbsp;Argus | 10 | 80, 80° | 0.5 s | 2 s | 1.5 s |
| 16&nbsp;Malus | 20 | 300, 90° | 0 s | 0 s | 1 s |

*Seen after* and *near after* are how long you have to stay in view or near before it counts; *kept* is how long you
stay noticed after that ends.

## Weak points and damage

A weak point is not an object of its own: it is a mark in the **collision attribute** of the triangles that make it
up. The attribute says the surface is a weak point, which of the boss's weak-point records it belongs to, and whether
it exists only on Hard.

```mermaid
flowchart TD
    S["Sword light<br/>bossWeakPointHitDetection, checkBossWeakPointHit"] --> G["weak-point glow<br/>boot_weakpoint_effect"]
    H["A sword hit on a triangle"] --> P[SCRExecBossPreProcess]
    P --> AP["updateAttackPowerDecay<br/>add the hit to the part's damage"]
    AP --> LB["bosslifebar_sethp<br/>life / max life"]
    AP -- "life reaches 0" --> DEAD["SCRCharaDead<br/>DEAD_BOSS interrupt"]
```

- **Glow.** The sword's light tests the weak-point triangles with `bossWeakPointHitDetection` (a cone and a ray) or
  `checkBossWeakPointHit` (distance). This only drives the glow and its effects; it deals no damage.
- **Damage.** `SCRExecBossPreProcess` <a class="aom-src" href="aom-src:src/gamecore/boss/boss_pre_process.h#SCRExecBossPreProcess" title="The source on GitHub" aria-label="Source"></a>
  looks at the boss's damage class each tick. On a hit to a damage surface it finds the part the attribute names
  and calls `updateAttackPowerDecay` <a class="aom-src" href="aom-src:src/gamecore/player/attack_power_decay.h#updateAttackPowerDecay" title="The source on GitHub" aria-label="Source"></a>.
- **Life.** The hit's size comes from the damage class (`calcDamageClassWeightOutput`), capped by the part's own life. It is added to
  that part's damage in the boss's save area, and life is the maximum less the sum of every part's damage. The life
  bar is set from life over maximum life.
- **Death.** At life 0 the boss signals the `DEAD_BOSS` script interrupt, which `st_boss_status` (started by the
  game flow) catches to run `st_boss_dead`.

<figure id="weak-point-light" class="aom-panels" data-button="top left" markdown style="--ratio: 960 / 611">

-   **Before the light**

    ![Valus seen from above his head. The brow is plain fur.](../assets/media/docs/learn/weak-point-dark.webp)

-   **In the sword's light**

    ![The same view. A thin beam of pale green light from the sword reaches his head, and a white sigil glows on his brow.](../assets/media/docs/learn/weak-point-lit.webp)

<figcaption markdown>

The weak point on Valus's head, before and while the sword's light is on it. Valus is held still for the picture.

</figcaption>
</figure>

Because damage is kept per part in a save area, a colossus fought again after a continue starts with the damage it
had taken.

## For mods

The colossus API (`colossus.spawn`, see [A colossus fight](../tutorials/colossus-fight.md)) builds on these same
pieces: it loads a definition through `loadObj_linkimpl`, replaces the start function with a brain of its own, and
still runs the game's `SCRExecBossPreProcess` each tick. Its weak points are made by rewriting the collision
attributes of chosen triangles.

What the developers said about the colossi, set against this code: [The interviews](interviews.md#the-colossi).
