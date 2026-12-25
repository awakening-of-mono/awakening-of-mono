# Documentation

## Where each kind lives

| Path | Holds |
|---|---|
| `AGENTS.md` | The rules, and nothing else |
| `docs/` | The online protocol, and in `docs/reference/` the tables the tools read |
| `docs_site/` | This site: pages for players, mod makers and contributors. `docs_site/docs/reference/` is generated |
| `mods_sdk/` | What a mod maker copies: the template mod and the generated Lua annotations |

A finding, a count or a retraction is not a rule: it goes in the commit message, never in
`AGENTS.md`. A one-off output belongs in a scratch location of your own, not in the repository.

## Editing a document

**Correct the text that is wrong; do not append a section with the news.** A document that says something no longer
true gets that sentence edited. An "Update" or "Addendum" block leaves both readings in the file, and the next
reader cannot tell which holds. Replace a number rather than adding a second one beside it, and leave no
correction history in prose: `git log` keeps it.

## This site

MkDocs with Material for MkDocs; `docs_site/README.md` has the layout. Build it as the checks do:

```
pip install -r docs_site/requirements.txt
cd docs_site
mkdocs build --strict -d <a location outside the repository>
mkdocs serve
```

- Code in a tutorial is never pasted: it is included from a real mod with `--8<-- "path:section"`, and a missing
  file or section fails the build.
- A link to source uses `aom-src:<path>#<name>`, which the build turns into a link to that line on GitHub.
- Player pages are written for every system the game targets: no words for one system's files or devices, and
  never a claim that mods are safe.
- The pages under `reference/` are written by `tools/gen_mod_docs.py` (see [Changing the mod API](mod-api.md)).

### Pictures

The pictures live in a repository of their own, [`media`](https://github.com/awakening-of-mono/media), linked here as
the submodule `docs/assets/media`. After cloning, and in each new worktree, fetch them, or the strict build stops at
the first missing one:

```
git submodule update --init docs_site/docs/assets/media
```

A new or changed picture is two commits: push it to `media` first, then commit the submodule here with the page that
uses it. A version of the docs keeps the pictures it was built with.

A picture that teaches something is a real capture of the game in `media`'s `docs/learn/`: WebP, 1288 pixels wide,
which is twice the width it is shown at. **No words, dots or lines are drawn into it**, so every translation uses the
same file. [Climbing](../game/climbing.md#what-can-be-held) has one:

```html
<figure class="aom-shot" markdown style="--ratio: 1288 / 1060; --pin1: 14.2% 76.3% auto auto; --key1: #3cdc5a">

![What the picture shows, for a reader who cannot see it.](../assets/media/docs/learn/climbing.webp)
<svg viewBox="0 0 1288 1060" aria-hidden="true">
<g><path d="M305 151L434 272"/><circle cx="434" cy="272"/></g>
</svg>

- Climbable

<figcaption markdown>

The caption, with links if it needs them.

</figcaption>
</figure>
```

- **A translator edits the words only**: the image description, the list and the caption. The list keeps its order,
  because the first item belongs to `--pin1`, `--key1` and the first `<g>`, and so on, up to eight.
- `--ratio` and `viewBox` are the image's size in pixels. A `<g>` holds a label's line, from the label to the dot, and
  its dot, in the same pixels; a label with two dots has two of each.
- `--pinN` is where the line meets the label, as top, right, bottom and left. Give the top, and the right for a label
  that grows to the left or the left for one that grows to the right: longer words must grow away from the subject.
- `--keyN` is the colour of the dot and of the label's square.
- To outline an area, put a `<rect>` in the label's `<g>`: it takes the label's colour and stays when the lines go.
- A diagram is `class="aom-shot aom-diagram"`, with an `<svg role="img" aria-label="...">` drawing in the image's place
  and the same labels after it. Its Nth `<g>` holds label N's shapes and takes its colour. Numbers may stand in it, words
  may not. GitHub does not show the drawing, so the page's text must carry the same facts. If the labels have a row of their own
  at the bottom, `--phone` is the ratio without it, with `preserveAspectRatio="xMidYMin slice"` on the drawing.
- For many small parts, `class="aom-shot aom-numbered"` puts numbers in the dots: one `<g>` with a `<circle>` and a
  `<text>` for each, and a list that says what each number is. The picture stands beside its list, 60% as wide, so a crop of
  560 pixels is enough; a small capture is never enlarged. Give `viewBox` a width of 1288 all the same. For
  dots close together, `--dot: 24px` in the `style` makes them smaller than the usual 40.
- To compare pictures, or to show steps, use `class="aom-panels"`, as [Fog volumes](../game/fog-and-light.md#fog-pair)
  does: a list in which each item is a title in bold, the picture and, if it needs one, a sentence, with blank lines
  between and four spaces in front. No dots; to outline an area, put an `<svg>` with a `<polygon>` or `<circle>` on the line after
  the picture, its `viewBox` the image's size. A second picture on that line makes the panel take the whole row. A numbered list (`1.`) shows its numbers. Two panels stand in a
  row; for three, add `--columns: 3` to the `style`, and leave a long series with sentences at two. In a narrow column
  they stand under each other. All pictures of a figure have the same `--ratio`; 960 pixels wide is enough. A smaller
  capture stays its own size: `--shown: 520px` in the `style` keeps one of 520 pixels from being enlarged.
- For a small picture beside some items of a list, as in [Example mods](../mods/examples.md), put the list in
  `<div class="aom-gallery" markdown>` and the picture after the item's text, with a blank line between and four spaces
  in front: 16:9, 520 pixels wide. An item without one needs nothing.
- Every picture gets a button that opens it as large as the window and the file's own pixels allow; the pictures of
  one `aom-panels` figure can be paged through there. The button stands in the top right corner. Where it would hide
  something, add `data-button` to the figure, or to one picture as `{ data-button="top" }`: `top left`, `top`, `bottom
  left`, `bottom` or `bottom right`; on a figure also `phone bottom right`, for a phone alone. A diagram with no free
  corner gets empty room at its top: a `viewBox` that starts above 0, and for a phone, where the button is large
  beside the drawing, `--room: 0.8rem` in the `style`. If the capture is larger than the page needs, save it a second
  time in its own size, with the same crop and up to about 500 KB, as `name-large.webp` beside `name.webp`;
  `data-zoom="1920"`, its width, on the figure or on a picture without one then opens that file. A figure's pictures
  all need one, of the same size. If the labels stand on an empty part at the right, `--map` in the `style` is the
  share of the width without it, all that a phone needs to show.
- In a narrow column the labels become a list under the picture and the lines go, so a colour must be enough to tell
  the labels apart.
- Keep labels short, with room for words 40% longer, and look at the page in dark, in light and at phone width.
