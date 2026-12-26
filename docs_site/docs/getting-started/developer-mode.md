# Developer mode

Developer mode turns on the tools for making mods. Set it in `aom_settings.ini`, in the folder that
holds `game_data`, normally the game's own (see [Where it is](../play/saves.md#where-it-is)):

```ini
developer_mode = 1
```

or start the game with the environment variable `AOM_DEVELOPER_MODE=1`. Then:

- <kbd>F12</kbd> opens and closes the Mods window, and <kbd>F1</kbd> the debug menu, which works without developer mode too. The first time you press a debug key, the game shows a one-time warning before the key does anything.
- On a controller, hold L1 and R1 and press L3 and R3 together to open the debug menu, on every platform. The controller then drives the menu: the D-pad or the left stick moves, the bottom face button picks, the right one goes back, and the right stick scrolls. The game gets nothing from the controller until the same press closes the menu. On a touch screen, tap. Opened with <kbd>F1</kbd>, the controller keeps playing the game.
- A mod reloads by itself when its `mod.json` or one of its `.lua` files is saved.
- The [colossus surface overlay](#checking-a-colossuss-surfaces) can be shown.
- The [colossus workbench](../workbench.md) can be opened from the Mods window.

A reload runs the mod's `on_save_config` and `on_unload` callbacks, drops its Lua state, reads `mod.json` again and
loads the mod from the start.

## The Mods window

While it is open the game lets go of the mouse. At the top it says that mods can change, break or stop the game,
and shows the game's version, the mod API version and the mods folder in use, with a **Show colossus surfaces** tick
box (see [Checking a colossus's surfaces](#checking-a-colossuss-surfaces)) and a **Colossus workbench** tick box (see
[the workbench](../workbench.md)). Below are five tabs.

### Mods

Every mod found in the mods folder, each with a tick box to enable or disable it and its state:

| State | Means |
|---|---|
| running | Loaded, its callbacks active |
| disabled | Not enabled |
| refused | Its `mod.json` is wrong, it needs a newer API or game, or a dependency is missing; the reason is shown |
| errored | Its `main.lua` raised an error; the first line is shown |

The selected mod shows its id, version, author, API, dependencies, minimum game version and description, with
**Enable** / **Disable** and **Reload**. Below: its **Errors** (each callback error, with a **Clear** button) and its
**Log**, the last 500 lines of `print`, `log.info`, `log.warn` and `log.error`. Each log line also goes to the
game's standard error as `[mod <id>] <level>: ...`.

### Cells

Every [cell](../reference/data/cells.md) with its live value, filtered by name. An edited value is written when
the edit ends with Enter or the field loses focus; Escape drops it.

### Structs

Opens a [struct view](../reference/data/views.md) at an address. Embedded structs and arrays open as trees, and a
pointer to a struct with a view opens its target.

### Objects

Every group of live game objects, labelled by the cell and field that holds its key, each member with its type and
a button that opens its view.

### Hooks

Every hookable function in the running program, with its kind (hot, may yield), the hooks, rules and observers on
it, and its calls and skips. A **trace** tick box records its calls: below the list, the last 512 traced calls with
their arguments, result and what ran (pre, post, rule, skipped, busy).

## A mod's own window

While the Mods window is open, each running mod with an `on_draw_ui` callback gets a window of its own, titled with
its `name`. That callback is the only place the `imgui` widgets work. See [Callbacks](../tutorials/callbacks.md).

## Checking a colossus's surfaces

The surface overlay draws the collision of every live colossus, a mod's or the game's own, as outlines over the
body, coloured by what each triangle's attribute word makes it. Use it to check that the parts you marked climbable,
weak or slippery in your model came through the import as you meant.

Open it in any of three ways, with developer mode on:

- the **Show colossus surfaces** tick box at the top of the Mods window (<kbd>F12</kbd>);
- <kbd>F1</kbd> (on a controller, L1 + R1 + L3 + R3), then **Inspect** > **Colossus surfaces**;
- from a mod: [`dev.show_surfaces(true)`](../reference/api/core.md#dev-show_surfaces), and `false` to hide it. It
  returns whether the overlay draws, which is `false` without developer mode.

A **Colossus surfaces** window opens with it: the legend, the triangle count of each colour, the weak points and
triggers found, and each collision file drawn. Closing the window hides the overlay.

### What the colours mean

The colours come from the attribute bits the game itself tests, in this order: the first that applies wins.

| Colour | Kind | Attribute |
|---|---|---|
| Red | Weak point | One of the weak bits (54, 55) set, live in this mode |
| Purple | Weak point, idle | A weak point that is not live now: a hard-mode-only point (bit 56) in Normal or the reverse, or a mod point the brain has closed |
| Yellow | Trigger | ETC 27 to 31 (`TRIG_1` to `TRIG_5`): a trigger the sword's light can find |
| Light blue | Push wall | ACTION 25 or 26 (`FALL_WALL`, `FLY_WALL`): walls only for a falling player |
| Green | Climbable | SLIP clear, and GRIP or BOSS set: the hands can hold it |
| Grey blue | Slippery | SLIP set: the hands slide off |
| White | Other | None of the above |

<figure class="aom-shot" data-button="bottom left" markdown style="--ratio: 1288 / 1060; --pin1: 14.2% 76.3% auto auto; --key1: #3cdc5a; --pin2: 93.7% auto auto 74.4%; --key2: #7882a0; --pin3: 8.9% auto auto 77.3%; --key3: #ff3232; --pin4: 95.5% 58.1% auto auto; --key4: #ffe128; --pin5: 40.9% 80.1% auto auto; --key5: #28c8ff">

![Valus seen from behind with his collision triangles outlined by kind. His back and head, fur patches on both arms and his left calf can be climbed; his shoulders, arms, hands, belt and right leg are slippery. The weak points are the top of his head and his right upper arm. A trigger sits on the calf, and push walls ring his chest and hips.](../assets/media/docs/learn/climbing.webp)
<svg viewBox="0 0 1288 1060" aria-hidden="true">
<g><path d="M305 151L434 272"/><circle cx="434" cy="272"/></g>
<g><path d="M958 993L913 889"/><circle cx="913" cy="889"/></g>
<g><path d="M996 94L561 58 M996 94L936 523"/><circle cx="561" cy="58"/><circle cx="936" cy="523"/></g>
<g><path d="M540 1012L576 834"/><circle cx="576" cy="834"/></g>
<g><path d="M256 434L298 434"/><circle cx="298" cy="434"/></g>
</svg>

- Climbable
- Slippery
- Weak point
- Trigger
- Push wall

<figcaption markdown>

Valus from behind on Hard. Purple and white do not appear on him here.

</figcaption>
</figure>

Hover a row of the legend for the same text. **Colour by** switches to **Material** or **Body part**: one colour per
value of the MATERIAL field (bits 10 to 14) or the PARTS field (bits 4 to 9), each listed with the game's own name
for it and its count.

**Labels** writes each weak point's and trigger's number at the middle of its triangles. For the game's colossi, and
for an open point of a mod colossus, that number is the row of the colossus's part table the sword's light looks up
for it. A mod colossus's points are labelled `point i`, the number [`colossus.weak_define`](../reference/api/colossus.md#colossus-weak_define)
gave them, with "(closed)" while the brain has them shut.

### Checking your colossus

1. Spawn it and stand back far enough to see the whole body.
2. Green should cover what Wander may climb, and only that. A body that is green all over climbs everywhere, as
   Dormin's own collision does.
3. Each weak point you defined should show as red (open) or purple (closed) in the right place, with the number
   you gave it. Open and close stages from your brain and watch them change.
4. Switch **Colour by** to **Material** and **Body part** to check the values your model's materials set.

### Limits

- The overlay draws at most 10,000 triangles a frame; the window says how many it left out.
- The outlines lie on the body's own surface, so parts of them flicker where they meet the model.
- It reads the collision only; it changes nothing in the game.
