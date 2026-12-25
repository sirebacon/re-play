# Fitting an HD pack

These tools match an HD pack a player already has to the game's original assets, and write a **map**: a text file
saying which pack file replaces which original. The pack's art and the game's art are never copied into the map,
and neither belongs in this repository.

They are for any pack and any game: a game is a folder of its originals, a pack is a folder of files, and neither is
named in `hdlib`. What is particular to a game is only in the small programs that write its originals and, where a
pack's names can be worked out, its exact names. Resident Evil 2 has both, for
backgrounds and for models' textures (`model_texture`: people, enemies, doors, room objects, held weapons).

You need Python 3.9 or newer with Pillow, and the game imported in Parasite Eve (F1 > Import).

## Steps

Step 1 is for the games this repository reads. For another, any program will do that writes the originals as PNG or
PPM files, `<originals>/<kind>/<key>.png`; the keys are then that game's own (lower case letters, digits, `_`, `-`,
`.`, and `/` between parts).

1. **Write the originals** from your disc, into a work folder outside the repository:

   ```
   cmake -S tools/hd/originals -B build/hd-originals -DPE_SOURCE=../pe-kit
   cmake --build build/hd-originals
   build/hd-originals/re-hd-originals "<Parasite Eve data>/import/store" re2 ../hd-work/originals/re2
   ```

2. **Describe the project** in `<work>/<pack>/project.json` (folders are relative to it, or absolute):

   ```json
   {
     "id": "my-pack", "name": "My pack", "version": "1.0", "game": "re2",
     "originals": "../originals/re2",
     "pack": "../../packs/my-pack",
     "kinds": {"background": ["hires/bgd"]}
   }
   ```

3. `python3 tools/hd/hd.py match <project>` finds each original's file.
4. `python3 tools/hd/hd.py review <project>` opens a page, on this computer only, to choose the unsure ones.
   Choices are saved at once in `decisions.json` and survive matching again.
5. `python3 tools/hd/hd.py map <project>` writes `<project>/map`. With `--share` it writes `<project>/share`, the
   same map for other players: it doesn't say where your pack is, and the game looks for theirs
   (`plugin/docs/HD_PACKS.md`).

`python3 tools/hd/hd.py check <map> <pack>` says whether another copy or version of the pack fits a map.

## Exact names

Comparing pictures can't always tell two states of a room apart. Many packs name a file by a sum of the original it
replaces, so if that sum can be worked out, there is nothing to judge. A list of such names, one original a line
(`kind <tab> key <tab> file name without extension`, with its folders under the pack if the name alone isn't enough), goes in `project.json`:

```json
"names": {"background": "../originals/re2/names.tsv"}
```

`match` then takes the named file, keeps the original where the pack has no file of that name, and compares only what
the list leaves out. A list that disagrees with the clear matches is refused.

`names/re2_pc_names.c` writes the list for packs made for the PC version of Resident Evil 2 with Classic REbirth,
from the player's own copy of that game:

```
cmake -S tools/hd/names -B build/hd-names && cmake --build build/hd-names
build/hd-names/re2-pc-names "<RE2 PC>/Common/bin/ROOMCUT.BIN" ../hd-work/originals/re2/names.tsv
```

and for its models' textures, after step 1 (the enemies' files are given by name because a stray copy of one is in the
wrong folder):

```
build/hd-names/re2-pc-texture-names ../hd-work/originals/re2/model_texture \
    ../hd-work/originals/re2/model_texture.pc.names.tsv \
    "<RE2 PC>"/Pl0/emd0/[Ee][Mm]0* "<RE2 PC>"/Pl1/emd1/[Ee][Mm]1* "<RE2 PC>"/Pl0/pld/*.PL[DW] \
    "<RE2 PC>"/Common/Door/* "<RE2 PC>"/Pl[01]/Rdu/*
```

Step 1 already writes `model_texture.names.tsv`, the names of the discs' own textures, so without the PC game many
still match. The PC's differ a little for the rest. Give both, the discs' first: a list can be several files, and
the first whose name the pack has is used.

```json
"names": {"model_texture": ["../originals/re2/model_texture.names.tsv", "../originals/re2/model_texture.pc.names.tsv"]}
```

A texture is matched in strips 128 wide, `enemy/em10/strip-0`, as the game keeps them. An HD strip takes the place of
that strip of the model's texture; a weapon kept without its
player (`weapon/pl00w07/held`, what the game puts in a hand) has only the strip it uses, as `strip-0`. **Make the map from
a current import**: older ones kept the weapon alone under the ID that is now the player holding it.

Only whoever makes a map needs that game. Another pack or game: another small program that writes such a list.

## What a match can be

| | |
|---|---|
| exact | the pack's own name says so: used as it is |
| absent | by its names, the pack has nothing for it: the original is kept |
| sure | used as it is |
| lookalike | two files are nearly the same (a room before and after something changes): a person chooses |
| likely, weak | not near enough to trust: a person chooses |
| none, blank | nothing fits, or the original is empty: the original is kept |

Until someone chooses, the original shows. A wrong picture is worse than an old one.

## Adding a kind of asset

The matcher, page, map and check know nothing about pictures. A kind (textures, models, movies) is:

1. `originals/export_<kind>.c`: writes the originals as `<out>/<kind>/<key>.<ext>`, with a line in `main.c`'s table.
2. `hdlib/kinds/<kind>.py`: how to compare two files and preview one (`Kind` in `kinds/__init__.py`). It is found by
   being there. A kind of still picture only needs its name on `PictureKind`. The page shows pictures, video and
   sound by itself, and links to anything else.
3. The pack's folders for it, in `project.json`.

The game must also be able to draw the kind; a map line does nothing by itself.

Adding a game: its readers in `main.c`'s `k_games` and in `originals/CMakeLists.txt`.

## Tests

`python3 -m unittest discover -s tools/hd/tests`: made-up pictures, no disc or pack.
