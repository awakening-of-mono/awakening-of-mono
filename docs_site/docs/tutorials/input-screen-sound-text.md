# Buttons, the screen, sounds and text

A mod can give the player buttons of its own, draw text and shapes over the game, play sounds, and change the game's
text in any of its languages. `hud_demo` (`mods_examples/hud_demo` in the repository) does all four: a panel in the
top right corner that counts presses of L3, with a sound on each press.

!!! note "Core API"
    The `input`, `screen`, `sound` and `text` calls are core: they keep their names, arguments and results
    ([API changes](../reference/api_changes.md) says what that means).

## Input actions

An **action** is a name with default buttons: one of player 1's pad buttons, one key, or both.

```lua
--8<-- "mods_examples/hud_demo/main.lua:input"
```

Pad buttons are named as the pad shows them: `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`,
`l3`, `r3`, `start`, `select`, `up`, `down`, `left`, `right`. Keys go by their names, such as `"F"`, `"Space"` or
`"Left Shift"`.

Each tick, `input.pressed(name)` is true on the tick the action went down, `input.held(name)` while it is down, and
`input.released(name)` on the tick it came up. The game reads the same buttons as before: a mod's action does not
take a press away from the game, so pick buttons the game does not need at the moment you read them, or read them
only when it does not matter.

The player can change an action's buttons in the Mods window: the mod's **Input** section lists each action with
its buttons, and **Pad** or **Key** waits for the next press (Escape cancels). **Default** goes back to the mod's.
Their choice is kept for the next start, and `input.binding(name)` tells the mod which buttons are in force.

## Drawing on the screen

`screen.text`, `screen.rect` and `screen.line` draw over the game's picture and its HUD. The screen is 720 units tall
and `screen.size()` wide (wider on a wide display), with (0, 0) at the top left, and everything scales with the
display.

```lua
--8<-- "mods_examples/hud_demo/main.lua:tick"
```

Draw from `on_tick` (or a hook) every tick something should show: what a tick draws stays on the screen until the
next tick, then goes. Text uses the game's own font for the language it is played in, with `size` the line's height.
`x, y` is the top of the line, at its left end, centre or right end as `align` says. Colours are `0xRRGGBB` with an
`alpha` from 0 to 1; a rectangle with `fill = false` draws its outline, `width` units wide.

## Sounds

`sound.play_se` plays one of the game's own sound effects by its name, such as `"SeList_decide"`, `"SeList_cursor"`
or `"SeList_cancel"`. `sound.play` plays a WAV or OGG file from the mod's `sounds/` folder, up to
30 seconds long, and returns a handle for `sound.stop` and `sound.playing`. Both follow the game's volume settings:
a mod's own sound plays at the Master and Effects volume, times its own `volume`.

```text
mods/hud_demo/
  sounds/
    chime.wav
    bell.ogg
```

## Game text

The game's text has ids. A subtitle, a hint or an item's caption is `C:<page>:<row>`, such as `C:02664d2a:0`, the
first climbing hint; menu text has `G:` and `M:` ids. `text.find` looks them up by their words:

```lua
--8<-- "mods_examples/hud_demo/main.lua:text"
```

`text.get(id)` reads a string in the language the game shows (or the one named: `en`, `fr`, `de`, `it`, `es`,
`ja`), and `text.set(id, text, lang)` changes it, in one language or, without `lang`, in all six. The game then shows
the mod's words wherever it shows that string, with button pictures such as `{R1}` drawn as in the game's own. An id
of the mod's own, such as `hud_demo.title`, is a new string for the mod to draw with `screen.text`. When the mod
unloads, the game's own text comes back.

A mod can keep its text in files instead: `text/<lang>.txt`, one string per line, its id, a TAB and the text (`\n`
breaks the line, `#` starts a comment). The game reads them when the mod loads.

```text
--8<-- "mods_examples/hud_demo/text/en.txt"
```

The game always draws its text from a font, never from the original pictures of it, so a changed string shows wherever
the game uses it. The few words that are still pictures, such as the title logo and the LOADING sign, have no id.
