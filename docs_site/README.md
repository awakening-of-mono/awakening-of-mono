# The mod documentation site

The public documentation site: playing the game, how it works, making mods (getting started, tutorials, the API
reference, the hookable functions, the game data), and contributing. MkDocs with Material for MkDocs, styled after
the game's own menus. The internal write-ups stay in `docs/`; this folder holds only pages for players, mod makers
and contributors.

| Path | Holds |
|---|---|
| `mkdocs.yml` | The site's settings and its navigation |
| `docs/` | The pages. Everything under `docs/reference/` is generated |
| `docs/assets/` | The stylesheet, the table filter, the pictures (`media/`, a submodule: `git submodule update --init` fetches it), and the menu font (Libertinus Sans, SIL OFL 1.1, `fonts/OFL.txt`) |
| `overrides/` | One template change: the footer's key legend and the font's licence |
| `requirements.txt` | Every build tool, pinned |

## Generated pages

`python tools/gen_mod_docs.py` writes `docs/reference/` from the same parsed data as `mods_sdk/annotations/`
(`tools/gen_mod_lua_annotations.py`): the bindings, `tools/mod_lua_api.txt`, `mod_bindings_backend.h` and
`mod_data_tables_backend.h`. A commit that changes those inputs without regenerating is refused by
`tools/hooks/check_mod_docs_staged.py`, run through `tools/hooks/check_staged.py`.

Code in the tutorials is never pasted: it is included from the real mods with `--8<-- "path:section"`, where the
section is marked in the Lua file by `-- --8<-- [start:section]` and `-- --8<-- [end:section]`. Paths are from the
repository root. A missing file or section fails the build.

The Progress page's data, `docs/assets/data/function_history.json`, is refreshed by the maintainers, whose repository has the history it is read from.

## Build and preview

```
python -m venv .venv
.venv/Scripts/pip install -r docs_site/requirements.txt      (bin/pip on Linux)
cd docs_site
mkdocs build --strict -d <folder outside the repo>
mkdocs serve                                                  (http://127.0.0.1:8000, rebuilds on save)
```

The site uses no CDN or web font service, and `use_directory_urls` is off, so the built folder also opens from disk.

## Publishing

The repository is private, so nothing is published yet. `.github/workflows/mod-docs.yml` runs on each push to
`main` that touches the site's inputs, and on each `v*` tag: it checks the generated pages and builds the site.

It publishes to GitHub Pages only when the repository variable `AOM_DOCS_DEPLOY` is `true` (Settings, Secrets and
variables, Actions, Variables). Then it uses `mike` on the `gh-pages` branch:

- a push to `main` updates the version `dev`;
- a tag `v1.2.3` adds the frozen version `1.2.3`, moves the alias `latest` to it, and makes `latest` the default.

To turn it on: set Pages to deploy from the `gh-pages` branch, set `AOM_DOCS_DEPLOY` to `true`, and push a tag so a
default version exists. `site_url` in `mkdocs.yml` is the Pages address; the 404 page's links and instant page changes
(`navigation.instant`, `hooks/instant.py`) need it.

Material for MkDocs announces its end of life for May 2027; its makers name Zensical as the successor that reads an
existing `mkdocs.yml`.
