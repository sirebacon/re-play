# RE-Play

RE-Play plays Resident Evil 2 inside [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc): RE2's rooms,
enemies, items, story and save screen, with Aya, in Parasite Eve's engine. It reads everything from your own
Resident Evil 2 disc. This repository contains no game data.

RE-Play is a mod. It isn't part of Parasite Eve PC, and it isn't made or approved by Capcom or Square Enix.

## Install

You need [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc), **0.18 or newer**, and your own
Resident Evil 2 PlayStation disc image (a `.cue` with its `.bin`).

### Install RE-Play inside Parasite Eve PC

These steps require a desktop build with **F1 > Manage mods > Install & update**
([PE pull request #448](https://github.com/khasinski/parasite-eve-pc/pull/448)). If that menu
is missing, use the [one-command installer](#quick-install--update-from-github-1-command) below.

1. Copy this repository URL to your clipboard: `https://github.com/sirebacon/re-play`.
2. In PE, open **F1 > Manage mods > Install & update** and choose **Paste mod URL**.
   PE checks the latest GitHub release and selects the ZIP for your system.
3. Compare **Installed** and **Available**, then choose **Install / Update** and confirm.
   PE verifies the download against `SHA256SUMS`. If prompted, enable **All mods** and
   **Allow native mods** for RE-Play. Only allow native plugins you trust.
4. When PE says the install is staged, restart the game.
5. Open **F1 > Import > Add a folder** and choose the folder containing your Resident Evil 2
   `.cue` and `.bin` files. Wait for the scan to finish.
6. Load a save or start a game, then choose **F1 > Play imported games > Start**.

To update, return to **Install & update** and choose **Check for updates**. If a new version
is available, install it, restart PE and choose **Scan again** under **F1 > Import**.

### Quick install / update from GitHub (1 command)

Close the game, then run:

- **Linux / macOS:**
  ```sh
  curl -fsSL https://raw.githubusercontent.com/sirebacon/re-play/main/installer/install-latest.sh | sh
  ```
- **Windows (PowerShell):**
  ```powershell
  irm https://raw.githubusercontent.com/sirebacon/re-play/main/installer/install-latest.ps1 | iex
  ```

This fetches the latest GitHub Release for your OS and CPU, verifies its `SHA256SUMS` checksum, and launches the RE-Play installer. After it finishes, start the game, open **F1 > Import**, wait for the scan to finish, then **F1 > Play imported games > Start**.

### Manual download from Releases

1. Download the zip for your system from [Releases](https://github.com/sirebacon/re-play/releases) and unpack it. On
   Linux, take the one for the same processor as your game: `linux` for x86-64, `linux-arm64` for arm64.
2. Close the game and run the installer: `Install RE-Play.cmd` on Windows, `Install RE-Play.command` on macOS, or
   `sh install.sh` on Linux. It asks where the game and your disc image are, and puts everything in place.
3. Start the game, open **F1 > Import** and wait for the scan to finish.
4. Load a save or start a game, then **F1 > Play imported games > Start**.

If RE-Play isn't there, see [When it doesn't show up](#when-it-doesnt-show-up).

## Controls

| Action | Button | Notes |
|---|---|---|
| Move / Run | D-pad / Stick | Screen-relative by default, steering round corners she clips and turning her smoothly; switch to **Tank controls** in F1 > Controls & UI |
| Quick turn (tank controls) | Back + Run | Turns Aya round on the spot; *Quick turn* in F1 > Controls & UI |
| Interact / Confirm | `Cross` (`X`) | Open doors, pick up items, examine objects, use keys, save at typewriters |
| Start a fight (tap) | `R1` | Tap `R1` to start a battle with the nearest visible enemy |
| Pick targets (hold) | Hold `R1` | Freezes the room to choose who to fight, with a card for each enemy in the order they stand: `Left`/`Right` move, `Cross` toggle one, `Square` all/none, `Circle` cancel, release `R1` to fight (or fights all visible enemies up to 7 if *Hold R1 to choose* is off) |
| Bring one more in (tap, in a fight) | `R1` | The enemy with the arrow over it, the nearest one you can see that isn't fighting yet, joins the battle |
| Bring several in (hold, in a fight) | Hold `R1` | Freezes the battle and shows the same cards for the enemies outside it; release `R1` to add those picked |
| Items | `Triangle` | Aya's own bag, with RE2's items in it: use, move, discard, combine, and check: RE2's large picture and what it says of the item. Checking a key gives it its full name, as in RE2 |
| Map / Files / System | `Start` | Opens on the room/stage map (with optional orange *Items left* and *Keys on the map* markers) |
| Pause | `Select` | Opens the pause menu |
| Menu page up / down | `L1` / `R1` | Jumps 6 rows at a time in lists |
| Break free from grabs | Mash buttons / D-pad | Rapidly drains zombie/enemy hold timers |
| Rocket Launcher (Super Tyrant) | `Square` | Pick up the dropped launcher and fire at full ATB |

## Options (`F1 > Play imported games`)

### Main Page
- **Game / Scenario:** Choose the imported game and scenario (**Leon A/B**, **Claire A/B**, **4th Survivor (HUNK)**).
- **Title menu / Start / Continue / Stop:** Open RE2's title screen, start fresh, resume your save, or return to Parasite Eve.
- **Status / Discs:** Shows current room/status and whether your scanned discs match this RE-Play version (rescan in **F1 > Import** after updates).

### Gameplay
- **Combat preset:**
  - **Classic RE2:** Vanilla RE2 regular enemy HP, EXP, and ammo with boss HP scaled to match vanilla RE2 fight lengths.
  - **RPG Balanced** (the default)**:** Full Parasite Eve RPG progression (Lv 1–34, unlocks Liberate for late bosses), headshots/decapitations, BP shop, and scaled enemy/boss curves.
  - **Survival Hard:** Tougher enemies and bosses, 0.8× ammo pickups, tighter enemy attack gaps, and reduced melee damage.
- **Assist:** *Off*, *Easier* (weaker enemies, less damage, more ammo), or *Very easy* (story mode) — can be changed mid-run in any preset.
- **Game's melee weapon:** Show RE2's melee weapon in Aya's hand when scripted, or keep Aya's own weapon.

### Battles (`R1` & Encounter Rules)
- **Zone toggles:** Independently toggle battles in *Street battles*, *Police station battles*, and *Other battles*.
- **R1 starts a fight:** Enable or disable the `R1` battle-call button.
- **Fights start:**
  - *When you get close:* Starts as soon as a nearby enemy notices you.
  - *When you're caught:* Only starts when an enemy is close enough to grab or strike you, letting you run past crowds.
  - *When you're hit (RE2):* Enemies attack you directly in the room, and the fight opens with the enemy that lands a hit.
  *(Bosses and `R1` start fights in all three modes.)*
- **R1 fights start ready:** Fights started with `R1` begin with Aya's AT bar full so you get the first shot.
- **Hold R1 to choose:** Holding `R1` pauses the room so you can hand-pick targets; off pulls every visible enemy (up to 7).
- **Who joins a fight you start:** *Anyone close* (nearby enemies join as they reach you) or *Only who I pick* (other enemies stay put until the fight ends; bosses keep their own rules).
- **R1 adds enemies during a fight:** Bring more of the room's enemies into a running battle, also with *Only who I pick*. Your AT bar and target stay as they are. Boss fights and full fights (7 enemies) take nobody else.
- **Ada's time bar is faster:** While you play as Ada her AT bar fills half again as fast as Aya's, as she has no powers.
- **Escape grace:** *Grace after running (s)* (`0–30s`), *Grace distance* (`0–20000`), and *Shorter grace each time* (halves grace on repeated escapes from the same group).
- **Escape clock in battles:** Run RE2's countdown at *Half speed*, *Full speed*, or *Stopped* during combat (always paused until your first full AT bar and in menus).
- **Pace outside a fight (%):** How fast bystander enemies approach while you fight (`0–200%`).
- **Sound when one joins:** Play a chime when another enemy enters the battle.

### Ammo
- **Separate ammo per weapon type:** Tracks RE2's own ammo pools (Handgun, Shotgun, Magnum, SMG, Grenade / Flame / Acid, Bowgun, Sparkshot, Fuel, Rockets) separately instead of sharing Parasite Eve's bullet pool.

### Controls & UI
- **Tank controls:** Switch between RE2 tank movement and screen-relative movement.
- **Steer round corners / Smooth turning:** With screen-relative movement, Aya slides round a corner or door frame she only clips instead of stopping, and turns toward the way you push over a few frames instead of snapping round at a camera cut (both on by default; off walks as the imported game does).
- **Quick turn:** With tank controls, back and the run button together turn Aya round on the spot, as in RE3 and the remasters (on by default).
- **Menu style:** *Game's own* (RE2 art/layout, room messages and pop-ups in its letters) or *Plain* (clean high-readability panels, PE's text box and pop-ups).
- **Catalog and Key Items:** Bring Parasite Eve's Mod Catalog and Key Items icons back into Aya's menu during RE2 (off by default: RE2 uses neither; needs a Parasite Eve build with the `main_menu_rows` service).
- **Skip doors:** Jump straight to the next room without door-opening animations.
- **Button prompts / Ask before taking:** Toggle context prompts for `Cross` and item pickup confirmations.
- **Examine nearby:** When `Cross` finds nothing straight ahead, it looks up to 45 degrees to each side and turns Aya to what it finds; the prompt goes by the same search (on by default; off checks straight ahead, as RE2 does).
- **Items left / Keys on the map:** Highlight rooms with remaining items in orange and label locked doors with their required key once inspected.
- **Foreground / Aya's size:** Toggle room foreground masks and adjust Aya's height (`50–200%`).

### HD Packs & Story Packs
- **HD Packs:** Toggle HD room/model packs per game, manage individual packs, or add external pack folders via **Add HD pack folder** (see [`plugin/docs/HD_PACKS.md`](plugin/docs/HD_PACKS.md)).
- **Story Packs:** Load, reorder, toggle, and validate custom dialogue/character/voice packs from `re_story/` (see [`plugin/docs/RE_STORY_GUIDE.md`](plugin/docs/RE_STORY_GUIDE.md)).

### Extras & Testing
- **Extras > All weapons:** Cheat starting a new game with every RE2 weapon (overflow goes to the item box).
- **Testing:** Bug report generator (screenshot + room/script state), grenade round cycler, room warps (next door / pickup / ramp), and enemy placement markers/meshes.

**State:** RE2's rooms, battles, music, items and saves have been played on Linux (x86-64). The Linux arm64 and
macOS versions are built and tested automatically and the Windows one is only built; none of the three has been
played yet. [`plugin/README.md`](plugin/README.md) lists what has been seen working and what is still to come.

## What is in it

RE-Play comes in two parts:

| Part | File | What it does |
|---|---|---|
| The add-on | `resident-evil.pemod` | Reads RE2's models, animations, sounds, rooms and more from your disc, in the game's sandbox. In `src/`, `guest/` and `sdk/` |
| The plugin | `re_play.so`, `re_play.dll` or `re_play.dylib` | Plays RE2 in the game: its rooms and doors, enemies, items, story and saves. In `plugin/` |

The add-on also has the readers for Resident Evil 1 and 3 and Dino Crisis that it started with. RE-Play itself
plays Resident Evil 2 only.

## Compatibility

The plugin needs the game's mod kit, which Parasite Eve PC has since 0.18 (khasinski/parasite-eve-pc#426).
`plugin/tools/pe_kit_checkout.sh` pins the exact commit it is built against: 0.18 and two later changes that 0.18
players go without ([what works on 0.18](plugin/README.md#what-works-on-parasite-eve-pc-018)). A game without the
kit doesn't load the plugin, and the installer says so.

## Installing by hand

1. Find the game's settings folder, the one with `pe_mods.ini`:
   - a portable game, with a `userdata` folder or `portable.txt` beside its program: that `userdata` folder
   - Windows: `%APPDATA%\Parasite Eve`
   - macOS: `~/Library/Application Support/Parasite Eve`
   - Linux: `~/.config/parasite-eve`
2. Put **both** `resident-evil.pemod` and the plugin (`re_play.dll`, `.so` or `.dylib`) in its `mods` folder. Both
   Linux plugins are called `re_play.so`: use the one for your game's processor.
3. In F1 > Manage mods, turn on **All mods** and **Allow native mods**, and restart the game.
4. In F1 > Import, choose **Add a folder** and pick your disc image's folder.

### When it doesn't show up

Look at `pe_mods.log` in the settings folder.

| What you see | Why |
|---|---|
| Nothing about `re_play` or `resident-evil` | The files are in another settings folder. A game with a `userdata` folder beside it reads only that one |
| "Allow native mods is off" | Turn it on in F1 > Manage mods, and restart |
| No "Play imported games" in F1, though the log says `re_play` loaded | All mods is off in F1 > Manage mods |
| "Resident Evil 2 not found" | The disc hasn't been scanned: F1 > Import |

## Build

The add-on needs [zig](https://ziglang.org). Its tests also need CMake and Python 3.

```sh
./build.sh                       # makes build/resident-evil.pemod
cmake -S . -B build/test && cmake --build build/test && ctest --test-dir build/test --output-on-failure
```

The plugin needs CMake, Python 3, a C compiler and a checkout of the game with the kit:

```sh
plugin/tools/pe_kit_checkout.sh ../pe-kit
cmake -S plugin -B build/plugin -DPE_SOURCE=../pe-kit -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin && ctest --test-dir build/plugin
```

The readers' own tests on made-up files are in `tests/game/`. They are built by the game:

```sh
cmake -S ../parasite-eve-pc -B build-game -DPE_MODS=ON -DBUILD_TESTING=ON -DPE_TEST_ADDON_SOURCE=$PWD
cmake --build build-game && ctest --test-dir build-game -R '^mod-addon-'
```

## What is where

| Folder | What is in it |
|---|---|
| `src/` | the add-on's readers, one folder per game |
| `guest/addon.c` | what the game calls in the add-on, and everything it registers |
| `sdk/` | code shared with the game's importer, copied from it; its sound decoder also stops at a sound's loop end, and the plugin uses that copy |
| `plugin/` | the plugin: RE-Play's runtime, its Parasite Eve adapter, and its tests ([more](plugin/README.md)) |
| `installer/` | what players run to install it, and what makes the zips |
| `tests/` | the add-on's tests, and the installer's |

## Releases

Set `VERSION`, say what's new for players in `installer/release-notes.md`, commit, then push a tag with the same
number (`git tag v0.3 && git push origin v0.3`). The `release`
workflow builds the add-on and the plugin for every system, tests them (the Windows plugin is only built), and
publishes a zip for each with its installer (`installer/package.py`), and their SHA-256 sums.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Bugs go in Issues, with your `pe_mods.log`.

## License and credits

RE-Play's own code is under the [MIT License](LICENSE). Some parts keep their own terms, and
[NOTICES.md](NOTICES.md) lists them:

- **sirebacon**: RE-Play, and most of the readers.
- **Chris Hasinski (khasinski)**: Parasite Eve PC, its mod host and kit, and the add-on template this started from.
- **FeverDreams420**: the imported-enemy engine RE-Play's enemy rules grew from.
- **MeganGrass**: bio2-ds, the Resident Evil 2 decompilation that RE2's data and numbers come from, used with
  permission.
- **Ted John**: biohazard-utils and BioRand (MIT), whose tables and layouts are adapted here.
- **Patrice Mandin**: the reevengi notes, consulted.
