# AGENTS.md — AI Assistant Guide for RE-Play

Read this before exploring the codebase. Using the Bio2-DS audit tool first avoids reading 3,000-line decomp files and grepping 54,000 lines of plugin code.

## 1. Start Here: Bio2-DS Systemic Audit & Task Packets

Before working on any RE2 enemy or gameplay subsystem, run **`plugin/tools/audit/re_play_bio2_audit.py`** against the local RE2 DualShock decompilation (`Bio2/prog`, typically `../../resident-evil-2-pc/Bio2/prog` or the path provided by the user):

```bash
# Quick wrapper (uses BIO2_PROG env var or default local Bio2/prog path):
plugin/tools/audit/refresh.sh                     # Refresh BIO2_SYSTEMIC_AUDIT.md + top 10 next tasks
plugin/tools/audit/refresh.sh next 15             # Top 15 open gameplay gaps + parity table (skips PSX boilerplate)
plugin/tools/audit/refresh.sh list weapons        # List every open gameplay routine in a subsystem/enemy
plugin/tools/audit/refresh.sh brief weapons       # Compact AI task packet (RE-Play header signatures + Bio2 C bodies + fast verify cmd)
plugin/tools/audit/refresh.sh compare EM10:Em10_Damage   # One RE2 routine, its tables and calls, beside our code, and the numbers that differ
plugin/tools/audit/refresh.sh audit-numbers EM10         # Batch-scan all cited routines in a group for constants not in RE2
plugin/tools/audit/refresh.sh check                      # Verify ledger integrity, 0 open combat-critical, and 0 invented rows
plugin/tools/audit/refresh.sh suspects           # Our enemy numbers with no RE2 routine named beside them
plugin/tools/audit/refresh.sh unread             # Room data we read and never use
plugin/tools/audit/refresh.sh rooms 1-01         # Rooms against their own data (all without a room; RE_STORE, RE_SAVES) -> build/room-report.md
plugin/tools/audit/refresh.sh outside            # Outside the fights: not built, not looked at, ticked off by a note many share;
                                                 # everywhere: called from ours with no row, named only in a comment, todo with no plan
plugin/tools/audit/refresh.sh settings           # Settings a player chooses that nothing reads
plugin/tools/audit/refresh.sh proof              # Rows marked as built that no test or "seen:" note stands behind
plugin/tools/audit/refresh.sh sort EM10          # The enemy routines nothing names, one job per behaviour (all enemies without one)
plugin/tools/audit/refresh.sh moves EM10         # Animations RE2 plays on it that ours never does, and ours its code never does
plugin/tools/audit/refresh.sh reach EM10         # Whether RE2 can ever do those: play, script, unplaced, unsure or never, and the way there
plugin/tools/audit/refresh.sh hook EM10:Em10_mv0d              # A page: what sets it off, its steps with numbers, where it goes, the edits
plugin/tools/audit/refresh.sh hook EM10:Em10_mv0d --start rush # Also makes its rule, test, clips and ledger row; then fill in and call it
plugin/tools/audit/refresh.sh triage objects:Oba_ck_only covered "pe_re_solid.c body_touches"
plugin/tools/audit/refresh.sh triage "weapons:pl_w*_t2_move" psx-only "Aya uses PE1 combat"   # Glob/batch triage
```

- **Balance**: before and after a change to damage, life, levels or gauges, run [`plugin/tools/balance/balance.py`](plugin/tools/balance/README.md) `play`: a bot plays six fights in the real game, and the report sets them beside RE2's numbers and says which got harder or easier.
- **Triage ledger**: [`plugin/tools/audit/re2_audit_status.tsv`](plugin/tools/audit/re2_audit_status.tsv) tracks open/triaged routines (`todo` | `invented` | `done` | `covered` | `na` | `psx-only` | `bonus-mode`). Use `refresh.sh triage <group>:<routine> <status> [note]` so future sessions skip verified/PSX-only routines automatically. `done` and `covered` need proof: a test, or `seen: <room, what>` in the note. A `todo` names its plan item (`PLAN 37`). An `na` for a routine that a built routine calls names that caller ("called from Em22_Die: ..."), since a reason that holds for one caller may not for another. Give each routine its own note: a note shared by two rows fails `check`.
- **Made-up numbers**: code that works but not on RE2's numbers is `invented`, not `done`: it stays open whatever comments name the routine. Run `compare` before changing or closing a routine, and `suspects` after adding numbers.
- **Full audit snapshot**: [`plugin/docs/BIO2_SYSTEMIC_AUDIT.md`](plugin/docs/BIO2_SYSTEMIC_AUDIT.md)
- **Roadmap & disc checks**: [`plugin/docs/PLAN.md`](plugin/docs/PLAN.md) and [`plugin/docs/DISC_CHECKS.md`](plugin/docs/DISC_CHECKS.md)

## 2. Architecture & Guardrails

See [`CONTRIBUTING.md`](CONTRIBUTING.md) for full rules. Key invariants enforced by CTest:

- **Game-neutral shared code**: Files in `plugin/runtime/`, `plugin/host-pe1/`, and `plugin/enemy/` must **not** reference `pe_re2_*`, `PE_RE2_*`, `k_re2_*`, or `"re2:"` unless the file is named `*_re2.{c,h}` (checked by `re-game-names`).
- **Modular seams**: Put new cross-cutting enemy systems (fire/burn, limb loss, wall/ceiling) in dedicated `plugin/enemy/` modules + `*_re2.c` adapters rather than growing `pe_re_enemy_rules.c` or `pe_re_scd.c`.
- **Cite RE2 routines in comments**: Mention the exact `Bio2/prog` routine name (e.g. `EM24.C Em24_mv0a`) in comments when implementing it — the audit tool uses these citations to track 100% coverage automatically.
- **No copyrighted game data**: Never commit disc files, extracted assets, or saves; unit tests use synthetic data.

## 3. Build & Verify

```bash
# Fast targeted build + CTest + re-game-names (~1s while iterating)
plugin/tools/audit/verify.sh weapons
plugin/tools/audit/verify.sh EM24

# Full build + all CTests + refresh BIO2_SYSTEMIC_AUDIT.md before committing
plugin/tools/audit/verify.sh --full

# Cached disc test run (imports the ISO once into build/plugin/.disc-cache/ and reuses PE_TEST_RE_STORE)
plugin/tools/audit/test-disc.sh /path/to/RE2.bin
plugin/tools/audit/test-disc.sh --list-presets
plugin/tools/audit/test-disc.sh --preset alligator /path/to/RE2.bin
plugin/tools/audit/test-disc.sh --warp 4-05 --give "0C:18" --moves 20 /path/to/RE2.bin
```
