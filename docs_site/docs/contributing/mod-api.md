# Changing the mod API

Nothing a mod maker reads about the API is typed twice. The C++ bindings name what exists; one hand-written file
describes it; generators write the rest, and the commit hooks refuse a commit that leaves any of it stale.

```mermaid
flowchart LR
    B["Bindings<br/>src/kernel/platform/mod_*lua_backend.cpp"] --> A
    T["tools/mod_lua_api.txt<br/>descriptions, @param, @return"] --> A
    H["The maintainers' hook tool<br/>hook lines, mod_bindings_backend.h"] --> A
    D["tools/gen_mod_data_tables.py<br/>mod_data_tables_backend.h"] --> A
    A["tools/gen_mod_lua_annotations.py<br/>parse()"] --> L["mods_sdk/annotations/<br/>LuaLS definitions"]
    A --> G["tools/gen_mod_docs.py"] --> R["docs_site/docs/reference/"]
```

## A Lua function or field

1. Bind it in the C++ setup function of its `src/kernel/platform/mod_*lua_backend.cpp`.
2. Describe it in <a href="aom-src:tools/mod_lua_api.txt#format">`tools/mod_lua_api.txt`</a>: a
   `== function <path>` or `== field <path>` block under the `== file` of its page, its stability tag (`@core` or
   `@experimental`; a new call starts experimental), a plain description, then its `---@param` / `---@return` (or
   `---@type`) lines. The file's header lists every block kind and tag.
3. Regenerate both outputs:

    ```
    python tools/gen_mod_lua_annotations.py
    python tools/gen_mod_docs.py
    ```

The generator refuses a bound name with no block, a block that names nothing bound, a block of the wrong kind
(a function described as a value, or the reverse), and a `@param` list that disagrees with the arguments the C
function actually reads. "Only from on_tick, an observer or a hook." and "Only inside on_draw_ui." are added from the
C function's own checks, never typed. It also refuses a block without its stability tag.

## Breaking a call, deprecating one

A break is a call removed or renamed, or an argument, field or result removed, retyped, made required, or given
another meaning or default. Every break, of a core or an experimental call, comes with:

1. `kModApiVersion` in `src/kernel/platform/mod_lua_backend.h` one higher, and every `mod.json` under
   `mods_examples/`, `tests/mods/`, `tools/new_colossus_files/` and `tools/new_mount_files/` moved to it once they
   use the new form.
2. A line under `## API <n>` in `docs_site/docs/reference/api_changes.md` (the one hand-written page under
   `reference/`): the call, what changed, what a mod made for the API before must change. `gen_mod_docs.py` fails
   while the current number has no section.

A core call is deprecated for a release before it changes or goes. Give its block
`@deprecated: <use instead>, removed in API <n>` under its stability tag, and make its C function call
`modDeprecated(L, "<name>", "<use instead>", <n>)` (`src/kernel/platform/mod_deprecated_backend.h`) first: a mod's
first call of it then writes one line to that mod's log. The generator refuses a deprecation the C function does not
log the same way, and one still present once the API has reached `<n>`.

## Hookable functions

Which functions a mod can hook or call is decided by a maintainers' tool, from their list of ported functions and
`tools/mod_hook_list.txt`. The tool is not in the public repository. It owns every `AOM_MOD_HOOK...;` line, every
`// UPGRADED: mods -- <name> is hookable` line, and the generated `mod_hook_ids_backend.h` and
`mod_bindings_backend.h`. If you add a ported function, or rename one or its
parameters, say so in the pull request: a maintainer runs the tool. Never edit those lines by hand.

## Game data

Cells and struct views come from `tools/gen_mod_data_tables.py`, which writes `mod_data_tables_backend.h` from
`docs/reference/data_cell_names.tsv`, its scalar types, and `tools/mod_struct_views.txt`. A struct field rename
that does not regenerate it breaks the build. A new cell also needs the maintainers' tools: ask for it in the pull
request.

## Checks

- `python tools/gen_mod_docs.py --check` and `python tools/gen_mod_lua_annotations.py --check` write nothing and exit
  1 when an output is stale, a block has no stability tag, or a deprecation is out of step.
- `gen_mod_docs.py --check` also runs `tools/check_mod_lua_names.py`, which fails when a Lua mod under `tests/mods/`,
  `mods_examples/` or `mods_sdk/template/` uses a struct view, field or cell name the views do not have, and names
  the rename when the restruct records one (`word08 -> typeAndState`).
- The pre-commit hook (`tools/hooks/check_staged.py`) runs the same checks on what the commit holds.
- `python tools/run_mod_probes.py --quick` (every mod loads; a few probes) while you work and `--full` (every
  probe with checks, about 40 headless launches) before a change to the API or a mods merge runs the test mods and
  the examples, one PASS, FAIL, CRASH, TIMEOUT or SKIP line each, and exits non-zero on any failure.
  A new probe under `tests/mods/` comes with a `probe.json` saying what its run needs; the start of
  `tools/run_mod_probes.py` lists its fields.
- The site's workflow checks the generated pages and builds the site with `--strict` on each push to `main` that
  touches them.
