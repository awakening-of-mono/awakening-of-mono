---
hide:
  - navigation
  - toc
---

<h1 class="aom-hero"><span class="aom-hidden">Awakening of Mono</span><img class="aom-hero__logo aom-hero__logo--on-dark" src="assets/images/v5_stacked_on-dark.svg" alt="" width="664" height="300"><img class="aom-hero__logo aom-hero__logo--on-light" src="assets/images/v5_stacked_on-light.svg" alt="" width="664" height="300"></h1>

Awakening of Mono is **Shadow of the Colossus** rebuilt from the original game's own code, function by function, so it
plays as the original does, with modern options on top. It plays with the data from your own copy of the game.

These pages explain how to play it, how the game works inside, how to change it with mods (a mod can read and
change the game's memory, hook and call almost any of its functions, and set up a colossus fight of its own), and
how to work on the port itself.

<div class="aom-home-cards" markdown>
<div class="grid cards" markdown>

-   :material-gamepad-variant-outline:{ .lg } **[Play](play/index.md)**

    ---

    Your copy of the game, the options, the extras, mods, and where saves are kept.

-   :material-cogs:{ .lg } **[How the game works](game/index.md)**

    ---

    One frame, stages, how a colossus is built, climbing, and the game's data files.

-   :material-cog-play-outline:{ .lg } **[Mods](mods/index.md)**

    ---

    What mods can do, and where to start.

-   :material-rocket-launch-outline:{ .lg } **[Getting started](getting-started/what-is-a-mod.md)**

    ---

    What a mod is, installing one, `mod.json`, the folder layout, developer mode and VS Code.

-   :material-school-outline:{ .lg } **[Tutorials](tutorials/first-mod.md)**

    ---

    A first mod, callbacks, hooks, game data, and a whole colossus fight.

-   :material-book-open-page-variant-outline:{ .lg } **[API reference](reference/api/core.md)**

    ---

    Every name the game gives a mod.

-   :material-hook:{ .lg } **[Hookable functions](reference/functions/index.md)**

    ---

    Every function a mod can hook or call, with its source.

-   :material-database-outline:{ .lg } **[Game data](reference/data/cells.md)**

    ---

    The game's named globals and struct views.

-   :material-file-cog-outline:{ .lg } **[Formats](formats.md)**

    ---

    Model, skeleton, motion, texture and collision files. In progress.

-   :material-source-branch:{ .lg } **[Contributing](contributing/index.md)**

    ---

    Building from source, the project's rules, checking a change, and changing the mod API.

-   :material-magnify-scan:{ .lg } **[The port](port/index.md)**

    ---

    How the game was rebuilt from its own code, and the rework timelapse.

</div>
</div>

!!! note "What stays and what may change"
    The API reference marks each call **Core**, **Experimental** or **Deprecated**. A core call keeps its name,
    arguments and results; an experimental one may change in any release. Names that come from the game's code, such
    as the hookable functions, may change in any release too. Breaks in the mod API are listed in
    [API changes](reference/api_changes.md).
