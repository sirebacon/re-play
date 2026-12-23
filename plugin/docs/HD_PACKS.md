# HD packs

An HD pack replaces an imported game's pictures with larger ones. The game, its import and the discs stay as they
are: a pack is looked for when something is shown, so it can be added, changed or taken away at any time, before or
after importing.

**So far RE-Play finds packs and reads them. Parasite Eve has no way yet for a mod to draw their pictures, so the
game's own show.**

No pack, and no picture from one, is in this repository.

## For players

Put these in the `hd-packs` folder, beside the mods' settings:

1. the HD mod, unpacked, in a folder of any name, and
2. if it was made for another program, a **map** for it: a small folder saying which of its files replaces what.

F1 > Mods > Play imported games > HD pictures shows what was found. Two versions of an HD mod can be there: the one
the map was made for is used. A file that is missing or damaged shows the original.

`PE_HD_PACKS` names more folders to look in, separated by `;` (also `:` outside Windows).

## A pack

A folder with `hd-pack.json`:

```json
{"format": 1, "id": "my-pack", "name": "My pack", "version": "1.0", "games": ["re2"], "priority": 0, "layout": "folders"}
```

| | |
|---|---|
| `games` | the imported games it is for |
| `priority` | when two packs have the same picture, the higher wins, then the first found |
| `layout` | `folders`: files are `<kind>/<key>.webp`, `.png` or `.bmp`. `map`: `map.tsv` says where they are |
| `base` | for a map: the HD mod's folder. Left out, or not there any more: looked for under the packs folders, two folders deep |

Kinds: `background`, `texture`, `model_texture`, `picture`, `icon`, `font`, `movie`. A key is the game's own name
for a thing: `room/100/camera-00`, `enemy/em10/strip-0`.

A line of `map.tsv` is `kind <tab> key <tab> path under base <tab> size`. The size is optional, and only chooses
between two folders that have the same files. Paths can't leave the base. `tools/hd` makes maps.

## Code

| | |
|---|---|
| `runtime/pe_hd_pack.*` | packs, layouts, lookup; no game's name, no SDL, no drawing |
| `host-pe1/pe_hd_host.*` | the folders, reading pictures, the switch: `pe_hd_host_picture(game, kind, key, &image)` |
| `host-pe1/pe_re_hd_menu.*` | the page in the menu |
| `host-pe1/pe_re_hd_off.c` | what drawing is now: none |

WebP needs the game's reader (`pe_hd_host_set_webp`); SDL reads PNG and BMP.

Tests: `hd-pack` and `hd-host`. With `PE_TEST_HD_PACKS=<folder>` the second also checks that every file a real map
names is there.
