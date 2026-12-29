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

- Either player can pray at a shrine to save; the save menu then follows that player's controller. A player can
  change character there: player 2's change comes in as the menu closes, player 1's through a save that the game
  then loads.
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

- A colossus goes after one player at a time: first whoever is on its body, then for a few seconds whoever hit it, else
  the nearest. Being shot from the ground does not make it forget a rider.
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
| `coop_split_render` | `alternate`: one half of the screen drawn per frame, lighter on the graphics card | `full` |

## Online, in development

Two to four players, each on a device of their own, can meet in the world and fight a colossus together. Each sees the
others walk, run, jump, ride and climb. The colossus is the same for all: it moves alike, goes after any player, and
every stab counts for everyone, with the strength its player gave it. On Hard, some colossi have extra sigils, in
the same places for all: a glow on the skin shows them. The players hear each other call, shout and gasp, and see what each holds; a torch in any hand works. When it falls, all get the reward, also a player who is away from the fight.

Everyone plays in the host's game, at the same point of the story. The host chooses New Game or Load Game; the others
wait at the title, where a scene or a menu closes by itself when it is time to go. The window says what a player still
waits for, the host's too. Once the host is playing, each guest first comes to a hub: the shrine, alone and facing the
camera, to choose Wander or Mono, a mask, a cloak and a colour for their horse, in the window or in the pause menu under
**Items** and **Skins**. The camera stays where the player turns it. **Enter the host's
game**, in the window or under **Skins**, takes them to where the host is. In the middle of a fight they start it too,
against the colossus as it is by then. Someone who joins while playing a game of their own leaves it, so save it first.

Only the host saves. The others can keep a copy of each save the host makes: tick **Keep a copy of the host's saves on
this device** in the window. A copy is a normal save: load it later to go on alone, or to host.

Each player is Wander or [Mono](mono.md), and all see each other as chosen. The choice is in the window, under **Your
look**, and in the pause menu under **Skins**. In play it can change at any time outside a fight: once the player stands
still, the game loads for a moment and goes on in the same place. A game the host starts anew begins as the character
chosen at the title; a save the host loads begins as its own. On Mono a cloak is a colour of her dress.

Every mask and cloak is there to wear from the start, under **Items** in the pause menu, and you see each player in
their own. They only change how a player looks. The host can let them have their powers, for everyone, with a box in the
window. They do not count as found: in a one-player game they still have to be earned. The Mask of the Titans needs
[restored items](restored-items.md) on, as it is by default. A player in the Cloak of Deception is invisible to the
others too, but the arrow over them stays.

Each player's horse can have one of 13 colours besides its own, under **Skins** in the pause menu or in the window. All
see it, mane and tail included.

Fruit and lizard tails count for everyone: when one player eats one, all gain the same life or grip, wherever they are,
and it is gone for all. One that a player had eaten before does not count again for that player.

The fruit of the hidden garden is the exception: it makes a player weaker, so each eats their own. After the tenth
colossus it has a reward. When every player in the game, two or more, has eaten one, all get the Cloth of Desperation,
which opens in mid-air as a glider. The host saves it with the game.

Scenes play for everyone. When one player starts a fight, the others are brought to it and see the colossus appear, if
their story is at the same colossus. When it falls, all return to the shrine together. The scene there starts once
the host has answered whether to save, or after 30 seconds. **Start** skips a scene for all.

The pause is for everyone: when one player opens the pause menu, the game stops for all and their menus open too. Whoever
closes it, no matter who opened it, lets the game go on for all. The screen says who did. A player in the hub pauses only
their own game.

You can climb on another player's horse as a passenger, but only its owner can steer it.

[Reviving](#down-and-revive) works as in split screen: any standing player holds the Grab button beside the one who is
down. When the time runs out, the game is over for that player alone, and Retry brings them back to the same colossus,
with the damage it has taken. The last player to fall can retry at once, and come back to revive the others while their
time lasts.

The host can also start a [Boss Rush](boss-rush.md#online) at the title: the others join it by themselves.

All players need the same version of the game. Difficulty and progress are the host's: Normal is the
one-player Normal, and Hard adds what [Co-op Hard](#what-changes-for-two) adds in split screen.

1. All set `online = 1` in the settings file (see [Saves and settings](../saves.md)) and start the game. A window named
   **Online co-op** opens. **Ctrl+O** opens and closes it.
2. One player chooses **Host a game**. The invite, a code that starts with `AOM2`, is copied by itself: the host pastes
   it in a chat to the other player.
3. The other copies the invite and chooses **Join with the invite you copied**. The reply, a new code, is copied by
   itself: they paste it in the chat.
4. The host copies the reply, and the game takes it by itself (if not: **Paste the reply**). Within a few seconds both
   windows say **Connected**.
5. For each further player, the host presses **Invite another player** and repeats steps 2 to 4 with that player. This
   works at any time, also while you play.

When the host leaves, the connection ends for everyone: the others can go on alone from there, but not save. When another
player leaves, the rest play on. A player who quits to the title can go back with **Enter the host's game**.

If your system's firewall asks, allow the game on this network. A code holds your network addresses: send it only to the
person you play with. An invite is for one player and works once: a player who left needs a new one to come back.

Some networks, such as many mobile ones, allow no direct connection. Let the other player host, or name a TURN relay in
`online_server`.

| Setting | What it does | Empty means |
|---|---|---|
| `online` | `1`: online co-op in every game | `0` |
| `online_nickname` | The name the other players see | `Host` or `Guest` |
| `online_item_powers` | The host's: `1`: masks and cloaks have their powers | `0`: they only change the look |
| `online_look` | Your last mask, cloak, horse colour and character; the game sets it | `0,0,0` |
| `online_keep_save` | `1`: keep a copy of each save the host makes | `0` |
| `online_server` | The STUN or TURN servers, with commas between them; `none` for one network only | `stun:stun.cloudflare.com:3478` |
| `online_test` | Which copy of the game this is, and of how many, to try online co-op alone: `1/4` to `4/4` | Off |

### Trying it alone

Several copies of the game on one PC can be the players. Give each copy its own `online_test`, from `1/4` to `4/4`, a
data folder of its own (`AOM_DATA_ROOT`), and one folder they share for the codes: `AOM_NET_HOST` names it for the first
copy, `AOM_NET_JOIN` for the others. Set `AOM_NET_PLAYERS` to the number of copies.

The copies share the screen and connect by themselves. Play in the window you like: the copy in front answers to you, and
only it is heard. The others follow the host, on foot and on horseback, and enter the host's game by themselves. They do
not fight. When the host closes, they close too.

## Limits

- [Photo mode](photo-mode.md) does not open in co-op.
- When you whistle from far off while your partner stands by your horse, she can stop on the way, or
  not set out. She usually comes once your partner joins you.
- Co-op is new, and has not yet been played through in full.

[Boss Rush](boss-rush.md) has two co-op modes of its own, and can be played online.
