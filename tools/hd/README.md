# Fitting an HD pack

These tools match an HD pack a player already has to the game's original assets, and write a **map**: a text file
saying which pack file replaces which original. The pack's art and the game's art are never copied into the map,
and neither belongs in this repository.

You need Python 3.9 or newer with Pillow, and the game imported in Parasite Eve (F1 > Import).

## Steps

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
5. `python3 tools/hd/hd.py map <project>` writes `<project>/map`.

`python3 tools/hd/hd.py check <map> <pack>` says whether another copy or version of the pack fits a map.

## What a match can be

| | |
|---|---|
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
