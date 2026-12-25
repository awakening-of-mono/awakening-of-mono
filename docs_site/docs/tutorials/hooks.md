# Hooks

A hook runs Lua when one of the game's functions is called: before it, after it, or instead of it. `game.call` calls
a game function from Lua. Both use the function's name in the game's code; the
[hookable functions](../reference/functions/index.md) list every one with its arguments.

The examples come from `hook_sample` (`tests/mods/hook_sample` in the repository), which uses each kind without
changing what the game does, and from the colossus sample.

## Four kinds

| | Runs | Costs | On a hot function |
|---|---|---|---|
| [`hook.add`](../reference/api/hook.md#hook-add) | Lua before and after each call; can change arguments and the result, or skip the body | A Lua call per call | Refused |
| [`hook.rule`](../reference/api/hook.md#hook-rule) | A fixed change to one argument or the result, made in the game's own code | No Lua per call | Works |
| [`hook.observe`](../reference/api/hook.md#hook-observe) | Lua once a tick with that tick's calls | One Lua call a tick | Works |
| [`game.call`](../reference/api/hook.md#game-call) | Calls the function from Lua | | Works |

Each returns a handle; `hook.remove(handle)` takes the hook, rule or observer away again.

## hook.add: before and after

`pre(args)` runs before the body and `post(args, result)` after it. `args` holds the call's arguments by their
names in the game's code:

```lua
--8<-- "tests/mods/hook_sample/main.lua:prepost"
```

- A pre hook that changes a field of `args` changes what the body receives.
- A post hook that returns a value other than `nil` replaces the result.
- Either may be `nil`.

A function that never returns, such as the game's main flow, never runs its post hook:

```lua
--8<-- "tests/mods/hook_sample/main.lua:noreturn"
```

## hook.skip: instead of the body

A pre hook that returns `hook.skip` leaves the body out. `return hook.skip, value` also sets the result (0 when no
value is given). Here the hook makes the call itself with `game.call`, then skips the original:

```lua
--8<-- "tests/mods/hook_sample/main.lua:skip"
```

A hook does not fire for calls made from inside itself, so its own `game.call` of the same function runs the body
(and any other mod's hooks) without looping back into it.

## hook.rule: a change with no Lua

A rule names one argument (by name, or by 1-based index) or the result, and one change: `scale`, `set`, `add`, `min`
or `max`. It runs in the game's own code on every call, so it works on hot functions. Numbers and booleans only; a
boolean takes `set`.

```lua
--8<-- "tests/mods/hook_sample/main.lua:rule"
```

These scale by 1, so nothing changes. `{ arg = "bits", scale = 1 }` is the shape of every rule.

## hook.observe: a tick's calls at once

An observer gets every call of a tick in one list, once a tick, before `on_tick`. Each entry is that call's
arguments by name plus `ret`, its result. `max` caps the list (default 256, up to 4096); `calls.dropped` counts the
calls past it.

```lua
--8<-- "tests/mods/hook_sample/main.lua:observe"
```

The colossus sample totals the damage the player takes in a fight with an observer and a hook:

```lua
--8<-- "mods_examples/dormin_fight/main.lua:fight"
```

## game.call

`game.call.<name>(...)` calls a game function and returns its result. It works only from `on_tick`, an observer or a
hook; anywhere else (the main chunk, `on_draw_ui`) it raises:

```lua
--8<-- "tests/mods/hook_sample/main.lua:call"
```

`game.call` checks the arguments against the function's signature: their count, integer ranges and mapped
addresses.

## Hot and may-yield functions

Two flags on a function limit what works on it. Both are in the [hookable function pages](../reference/functions/index.md),
in `hook.list()`, and in the editor's completion.

**Hot** functions are called more than about ten times a frame on average. A Lua hook costs one to two
microseconds a call, which is nothing for most functions but whole milliseconds a frame for the busiest, so
`hook.add` refuses a hot function and says to use `hook.rule` or `hook.observe`.

**May yield** functions can pause their game thread and let another run. `on_tick` runs on the main thread, where
a pause is not allowed, so `game.call` refuses them before the call. Hooks on them work, and a hooked body that
yields resumes correctly.

`game.call` also refuses a function that takes a function pointer, since Lua cannot make one. A hook sees such an
argument as an address and cannot change it.

## Arguments and results

| Game type | In Lua |
|---|---|
| `bool` | boolean |
| `float`, `double` | number |
| Other numbers, enums | integer |
| A pointer | Its PS2 address, or a [struct view](../reference/data/views.md) when the game has one for what it points to. Pass back either, or `nil` for 0 |
| A reference | Its address, read-only |
| A function pointer | Its host address, read-only |

A pointer equal to the one the call had passes unchecked; any other must be 0 or lie in the game's mapped memory.

## The order on each call

1. Rules on arguments.
2. Lua pre hooks, in the order they were added.
3. The body, unless a pre hook skipped it.
4. Rules on the result.
5. Lua post hooks.
6. Observers record the final arguments and result.

## Things to know

- An error in a hook turns that hook off and is reported like a callback error; the game function carries on.
- Functions that start before mods load, such as the game's main flow and its boot scripts, cannot be hooked for
  that first call.
- Some hookable functions are inline code nothing in the game calls; the compiler leaves them out, so they are
  missing from `hook.list()` in the running game. `hook.list()` is the list that holds.
- A hook arriving on one game thread while the same mod is running Lua on another is skipped, and counted as
  `busy` in the Mods window's Hooks tab.

Next: [Game data](game-data.md).
