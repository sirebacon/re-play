# AGENTS.md — AI Assistant Guide for RE-Play

Read this before exploring the codebase. Using the Bio2-DS audit tool first avoids reading 3,000-line decomp files and grepping 54,000 lines of plugin code.

## 1. Start Here: Bio2-DS Systemic Audit & Task Packets

Before working on any RE2 enemy or gameplay subsystem, run **`plugin/tools/audit/re_play_bio2_audit.py`** against the local RE2 DualShock decompilation (`Bio2/prog`, typically `../../resident-evil-2-pc/Bio2/prog` or the path provided by the user):

```bash
BIO2="/path/to/Bio2/prog"

# 1) See the top open gaps and subsystem coverage
python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "$BIO2" --next 5

# 2) Generate a compact, self-contained AI task packet (~1-2 KB)
#    Includes extracted Bio2 C bodies, exact RE-Play files to edit, and CTest commands.
python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "$BIO2" --brief EM24:Em24_mv0a
python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "$BIO2" --brief objects

# 3) Refresh the full Markdown report after changes
python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "$BIO2" --md plugin/docs/BIO2_SYSTEMIC_AUDIT.md
```

- **Triage ledger**: [`plugin/tools/audit/re2_audit_status.tsv`](plugin/tools/audit/re2_audit_status.tsv) tracks open/triaged combat-critical routines (`todo` | `done` | `covered` | `na`). Update a routine's status when you implement or verify it so future sessions skip it automatically.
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
# Build plugin and tests
cmake --build build/plugin -j$(nproc)

# Fast targeted verification (use the command printed by --brief)
ctest --test-dir build/plugin -R "^(re-esp|re-game-names)$" --output-on-failure

# Full test suite before committing
ctest --test-dir build/plugin --output-on-failure -j$(nproc)
```
