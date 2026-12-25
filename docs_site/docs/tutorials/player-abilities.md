# Player abilities and items

The game keeps the player's abilities as a handful of numbers: how big the grip gauge is, how fast holding on drains
it, how much a fall hurts, how fast the bow is drawn, how fast an arrow flies. The `player` table reads those numbers
and sets them. It also gives, takes and equips the game's own items: the masks, cloaks, weapons and other Time Attack
rewards.

!!! note "Early API"
    The `player` calls are experimental: they may change in any release, and
    [API changes](../reference/api_changes.md) lists each break.

## Reading the numbers

```lua
local v = player.get()
log.info(string.format("grip %.1f of %.1f, life %.1f of %.1f, mode %s", v.grip, v.grip_max, v.hp, v.hp_max, v.mode))
```

`player.get()` gives every number as the game holds it right now. The values at the start of a New Game:

| name | game value | what it is |
|---|---|---|
| `grip_max` | 100 | the grip gauge's size; a lizard tail raises it |
| `hp_max` | 100 | the life's size; a fruit raises it |
| `grip_drain` | 1 | a factor on every grip loss |
| `grip_recover` | 1 | a factor on the grip coming back |
| `grip_empty_wait` | 3 | seconds the gauge stays empty once it runs out |
| `breathless_hp` | 50 | at or below this life the player gasps |
| `sword_charge_time` | 1.83 | seconds the sword's charge takes (the stab while gripping) |
| `bow_charge_time` | 0.73 | seconds the bow's full draw takes |
| `jump_charge_time` | 1 | seconds the jump-up charge takes (triangle held while gripping) |
| `fall_damage_min`, `fall_damage_max` | 5, 50 | a fall up to the first does no harm; one of the second or more kills |
| `hp_regen`, `hp_regen_delay` | 0.125, 2 | life back each second, once this many seconds have passed since a hit |
| `bow_speed`, `bow_range` | 200, 50 | an arrow's speed (km/h) and how far it flies straight at full draw |
| `harpoon_speed`, `harpoon_range` | 100, 30 | the same for the harpoon |
| `explosive_speed`, `explosive_range` | 100, 50 | the same for the explosive arrow |
| `arrow_gravity` | 14.7 | how fast a falling arrow drops |
| `jump_height`, `motion_speed`, `run_speed`, `climb_speed` | 1 | factors (see below) |
| `sword_damage`, `bow_damage`, `harpoon_damage`, `explosive_damage` | 1 | factors on the damage a hit does to a colossus |

## Setting them

```lua
player.set("grip_drain", 0.5)                       -- holding on costs half as much
player.set({ grip_max = 200, bow_speed = 400 })    -- several at once
player.reset("grip_drain")                          -- the game's value back
player.reset()                                      -- everything this mod set, gave or took
```

A value you set holds until you reset it or the mod is turned off, then the game's comes back. If the game changes
the value itself while yours holds (a lizard tail raises `grip_max`), that becomes the game's value that comes back.

Some things to know:

- **Grip.** The game takes grip off by the second while the player holds on, and more while a colossus shakes them.
  `grip_drain` scales all of it, `grip_recover` scales the gauge filling again. A bigger `grip_max` with the same
  drain lasts longer.
- **Falls.** Between the two heights the life lost grows from nothing to 100. A fall is measured from where it
  began. With the emergency cloth open the game sends no fall damage at all.
- **Jumps.** `jump_height` multiplies how high the jump rises when the button is held through the rise. Letting go
  early cuts the jump short, as in the game.
- **Speeds.** `motion_speed` speeds up or slows down every motion of the player. `run_speed` applies only while the
  player runs, `climb_speed` only while they grip or hang. Grip is used up per second, so a faster climb costs less
  grip per metre climbed.
- **Arrows.** An arrow flies straight for its range, scaled by how far the bow was drawn, then falls. A faster arrow
  with the same range starts falling sooner. The range also sets how far the bow's sight reaches.
- **Damage.** The damage factors scale what a hit takes off a colossus's weak point. A bow arrow still cannot take
  a colossus below 80 % of its life, and the harpoon and explosive arrow still cannot finish one: only the sword can.

## Items

```lua
player.give("sun_sword")            -- owned, as a Time Attack reward makes it
player.equip("sun_sword")           -- ticked in the item menu: in the weapon cycle
player.give("strength_mask")
player.equip("strength_mask")       -- worn at once
player.take("sword")                -- gone from the item menu and the weapon cycle
for _, it in ipairs(player.items()) do
    log.info(string.format("%s owned %s equipped %s", it.name, tostring(it.owned), tostring(it.equipped)))
end
```

The items: `shaman_mask`, `strength_mask`, `power_mask`, `titans_mask` (masks, one worn at a time),
`shaman_cloak`, `strength_cloak`, `deception_cloak` (cloaks, one at a time), `bow`, `sword`, `explosive_arrow`,
`whistling_arrow`, `harpoon`, `sun_sword`, `queens_sword` (weapons) and `cloth`, `colossus_eye`, `fruit_map`,
`lizard_stone`. What each does is the game's own: a mask changes the damage taken or done, the deception cloak hides
the player from colossi, the cloth opens in mid-air. The weapon in the player's hand cannot be taken or unequipped.

## Saved games

A save never holds what a mod set or gave. When the game saves, it saves the items and gauge sizes the story earned,
and the mod's values stay in play. A New Game or a loaded save drops every item mods gave or took. The numbers you
set stay.

To keep a reward across saves, keep it in your mod's own saved state and give it again when a save is loaded:

```lua
local function apply(state)
    if state and state.has_sun_sword then
        player.give("sun_sword")
    end
end

mod.on_state_loaded(apply)

local function reward()
    player.give("sun_sword")
    mod.save_state({ has_sun_sword = true })
end
```

`mod.save_state` is written next to the game's save the next time the game saves. See
[The sword's light, the map and saved progress](world-map-progress.md).

## New moves

The player's moves are the game's control tables: each mode (standing, running, gripping, hanging, the cloth) lists
the conditions that lead to the next motion. `player.motions` adds a mod's own motions and rows to them: the mod's
asset group holds the motions, their transitions and a copy of a game mode's row on a list with the mod's rows added,
and the game reads that list in place of its own while the mod is on. The example `mods_examples/grip_move` is a
grip move: holding on with the feet on the surface, the action button plays the mod's motion and the hold goes on.
Its group is written once by `tools/make_grip_move_mod.py --retail NICO.DAT` from your own copy of the
game.

A mod can also change how fast the existing moves play (`motion_speed`, `run_speed`, `climb_speed`), how high the jump
goes, and how long the grip lasts. In co-op every value but the factors is the same for both players: they read one
record. `jump_height` and the speed factors follow player 1 only.
