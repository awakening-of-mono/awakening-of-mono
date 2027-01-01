# Co-op

Two players share the journey on one screen, split down the middle, each with their own camera and horse.

## Starting

**Co-op** is a row of the title screen, under Load Game. It opens its own **New Game** and **Load Game**. Co-op keeps
its own saves, in `saves/coop`, apart from the one-player saves. The game does not need to be cleared first.

**New Game** asks the difficulty first. A loaded game keeps the difficulty it was saved with.

| Difficulty | The colossi |
|---|---|
| Normal | As in one-player Hard Mode |
| Hard | Tougher still, with extra vital points |

Then each player joins with a device of their own: a controller, or the keyboard and mouse. The window has three
columns: Player 1, the devices connected, and Player 2. Left or Right moves a device into a free side. In a side,
choose a **Character** and Agro's coat, then press Start to mark the side **Ready**. Play starts when both sides are
ready; Left or Right on a ready side cancels it.

The two players can play different characters (see [Playing as Mono](mono.md)).

## Playing together

<figure id="split-screen" class="aom-shot" data-zoom="1920" markdown style="--ratio: 1288 / 719; --pin1: 88.0% auto auto 26.0%; --key1: #ff6fa8; --pin2: 88.0% auto auto 76.0%; --key2: #2fd6c4; --pin3: 14.0% auto auto 8.0%; --key3: #ffffff; --pin4: 9.0% 20.0% auto auto; --key4: #ffe14a; --pin5: 68.0% auto auto 2.0%; --key5: #ff9a3d; --pin6: 64.0% auto auto 52.0%; --key6: #9fb4ff">

![A split screen on a green field. In each half a Wander is seen from behind, facing the other player, who stands further off under a small coloured arrow: teal for player 2 in the left half, pink for player 1 in the right half. Two black horses stand between them and show in both halves.](../../assets/media/docs/learn/split-screen.webp)
<svg viewBox="0 0 1288 719" aria-hidden="true">
<g><path d="M335 633L448 446"/><circle cx="448" cy="446"/></g>
<g><path d="M979 633L1092 446"/><circle cx="1092" cy="446"/></g>
<g><path d="M103 101L240 298"/><circle cx="240" cy="298"/></g>
<g><path d="M1030 65L1081 158"/><circle cx="1081" cy="158"/></g>
<g><path d="M26 489L90 316"/><circle cx="90" cy="316"/></g>
<g><path d="M670 460L779 230"/><circle cx="779" cy="230"/></g>
</svg>

- Player 1
- Player 2
- Player 2's arrow
- Player 1's arrow
- Player 1's Agro
- Player 2's Agro

<figcaption markdown>

Two players on one screen. Each half has its own camera, each player their own Agro, and an arrow in the partner's colour
hangs over the partner.

</figcaption>
</figure>

- Either player can pray at a shrine to save; the save menu then follows that player's controller, and a partner who
  prays too gets up when it closes. A player can
  change character there: player 2's change comes in as the menu closes, player 1's through a save that the game
  then loads.
- Both players can ride one horse. The first to mount drives; the second sits behind, and can aim and shoot and point
  the sword's light around. To follow the light they turn up to 45 degrees to either side while sitting, and all the
  way round while standing on the horse. Arrows pass between the two riders without harm. When the driver gets off,
  the other takes the reins. A driver who goes down on a moving horse can bring both of you off it.
- The pause map shows the partner's trail and position, and where a downed player lies.
- An arrow in the partner's colour shows where they are, even through walls, and points from the edge of the screen
  when they are out of view. It blinks while they are down. **Player Markers** on the [Display](../options.md#display)
  tab turns it off.
- While co-op is on, Options has a **Controls P2** tab for player 2's buttons.

## Down and revive

A player whose life runs out is down. The partner revives them by holding the Grab button beside them for two
seconds, as the hint on screen shows; the revived player gets up with 30% of their life. After 30 seconds down, or
with both players down, the game is over.

<figure id="partner-down" class="aom-shot" data-zoom="1920" markdown style="--ratio: 1288 / 719; --pin1: 90.0% auto auto 4.0%; --key1: #2fd6c4; --pin2: 38.9% auto auto 30.0%; --key2: #ff6fa8; --pin3: 9.0% 58.0% auto auto; --key3: #ffe14a; --pin4: 9.0% 10.0% auto auto; --key4: #ff9a3d">

![A split screen. Left half, player 1: they stand beside player 2, who lies face down in the grass, under the words Hold RB to revive. Right half, player 2: the same two seen from above, under the words Down, 25.](../../assets/media/docs/learn/partner-down.webp)
<svg viewBox="0 0 1288 719" aria-hidden="true">
<g><path d="M52 647L238 460"/><circle cx="238" cy="460"/></g>
<g><path d="M386 280L451 417"/><circle cx="451" cy="417"/></g>
<g><path d="M541 65L495 180"/><circle cx="495" cy="180"/></g>
<g><path d="M1159 65L1082 180"/><circle cx="1082" cy="180"/></g>
</svg>

- Player 2 is down
- Player 1
- Hint for the partner
- Seconds left

<figcaption markdown>

Player 2 is down. Player 1's half shows which button to hold, here on an Xbox controller; player 2's half counts the
seconds that are left.

</figcaption>
</figure>

## What changes for two

- Either player can ride any horse. While your partner has yours, your whistle calls the other one.
- The players' swords and arrows hit each other, and can knock each other down.
- A tree's fruit grows back 10 minutes after its last fruit is eaten, so both players can eat from it.
- There are more white-tailed lizards to find.
- On Hard, wearing a weak point down takes 175% of the strikes it takes alone, and the colossi have extra vital
  points.

## Settings

Set only in the settings file (see [Saves and settings](../saves.md)):

| Setting | What it does | Empty means |
|---|---|---|
| `coop_colossus_hp` | On Hard: how tough the colossi are, 100 to 400 percent of a one-player game | `175` |
| `coop_bleedout_seconds` | Seconds a downed player can wait for a revive, 0 to 600; `0`: no limit | `30` |
| `coop_friendly_fire` | `0`: the players' weapons pass through each other | `1` |
| `coop_fruit_regrow_minutes` | Minutes until a tree bears fruit again; `0`: never, as alone | `10` |
| `coop_pillion_turn` | How far the player sitting behind turns to follow the raised sword, 0 to 180 degrees to either side | `45` |
| `coop_split_render` | `alternate`: one half of the screen drawn per frame, lighter on the graphics card | `full` |

## Limits

- [Photo mode](photo-mode.md) does not open in co-op.
- When you whistle from far off while your partner stands by your horse, she can stop on the way, or
  not set out. She usually comes once your partner joins you.
- Co-op is new, and has not yet been played through in full.

[Boss Rush](boss-rush.md) has two co-op modes of its own.
