# Contributing to RE-Play

Thank you for helping. A few things keep RE-Play in good shape.

## What goes where

- **RE-Play plays Resident Evil 2 only.** Keep the shared code (the runtime, `enemy/`, the import code) free of
  RE2's names where it can be, so other games stay possible later, but don't add RE1 or RE3 play.
- **No game data, ever.** No disc files, no extracted models, sounds, pictures or text, no saves. RE-Play reads the
  player's own disc. Tests use made-up files.
- **The game stays game-neutral.** If the plugin needs something the game's kit doesn't offer, it's a small pull
  request to Parasite Eve PC that names nothing from Resident Evil, not a copy of the game's code here.
- **RE2's behaviour comes from RE2.** Numbers, tables and rules follow RE2's own code (bio2-ds), not guesses. If
  something can't be matched yet, say so in the code and in `plugin/README.md` rather than approximating it.
- **A check that needs a disc or the game goes in the list.** If a change can't be checked without a Resident Evil 2
  disc or the running game, add its row to [`plugin/docs/DISC_CHECKS.md`](plugin/docs/DISC_CHECKS.md) in the same
  commit. What is to be built next is in [`plugin/docs/PLAN.md`](plugin/docs/PLAN.md).
- **Use the Bio2-DS audit tool.** For RE2 parity work (or AI-assisted sessions), see [`AGENTS.md`](AGENTS.md) and
  [`plugin/tools/audit/re_play_bio2_audit.py`](plugin/tools/audit/re_play_bio2_audit.py) (`--next`, `--brief`,
  `re2_audit_status.tsv`) before diving into raw decompilation files.

## Building and testing

See the readme's [Build](README.md#build) section. Before you open a pull request:

- the add-on builds (`./build.sh`) and its tests pass;
- the plugin builds against `plugin/tools/pe_kit_checkout.sh`'s checkout, with no warnings you added, and
  `ctest --test-dir build/plugin` passes;
- on Linux the plugin links with `--no-undefined`: anything it takes from the game goes through the plugin table
  or the kit.

## Credit

Add yourself to the credits in `README.md`, and to `NOTICES.md` for anything adapted from someone else's work,
with its license. Code you contribute is under the MIT License, like the rest of RE-Play's own code.
