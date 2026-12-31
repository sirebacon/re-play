# Audits

Read-only checks over a player's imported store. None of them installs anything or changes the store.

| Tool | What it checks | Test |
| --- | --- | --- |
| `pe-re-audio-audit <store root> [game]` (re_play_audio_audit.c) | Every clip, effect table, door and room bank, by `pe_re_audio.h`. Exit 0 clean, 1 with findings, 2 if it can't read the store | `re-audio-audit` |
| `pe-re-enemy-audit --audit-catalog <store> <game>` or `--audit-pack <folder>` (pe_re_enemy_audit.c) | Every enemy attack and named clip, posed with the game's own pack builder, against the standing player's contact band | `re-enemy-audit` (made-up packs) |
| `re_play_animation_audit.py` | Runs pe-re-enemy-audit and sorts its rows into high, review and ok, written to a CSV | `re-animation-audit` |
| `re_play_bio2_audit.py --bio2 <Bio2/prog>` | Scans all `EM10.C`–`EM3F.C` enemies + every other RE2 source file, in 15 subsystems, against RE-Play, tracks triage in `re2_audit_status.tsv`, and generates compact AI task packets (`--brief <target>`, `--next N`, `--json`) to minimize AI token/exploration cost | manual (local Bio2 source) |
| `refresh.sh compare <group:routine>` (re_play_compare.py) | One RE2 routine with its tables and calls, beside every piece of ours that names it and the rules those use, then the numbers in one and not the other | `re-audit-tools` |
| `refresh.sh suspects [file]` (re_play_suspects.py) | Chances, shares and distances in our enemy code with no RE2 routine named beside them. A list to check, not a test; `suspects_known.txt` holds the ones that aren't RE2's to give | `re-audit-tools` |
| `refresh.sh unread` (re_play_unread.py) | Room data we read and never use: fields nobody looks at, and bytes of a script command its handler steps over. `unread_known.txt` says why for each one that's meant | `re-unread` |
| `refresh.sh rooms [1-01]` (re_play_rooms.py over `pe-re-room-audit`) | Every room in a new game and from every save given, against its own data: who is placed, the clip they start in, that each clip and model exists, doors, pickups, skipped commands, the room's own sounds; and each door into it: inside the walls, and in the camera's view. `--log` adds what a game drew (its log with `PE_TEST_RE_SCENE=1`). It doesn't look at the picture. The report goes to `build/` | `re-room-audit`, `re-audit-tools` |
| `refresh.sh reach [EM10] [--all]` (re_play_reach.py) | Whether RE2 can ever do the behaviours whose moves ours never plays: follows the enemy's own code from where the rooms place it, the hits it takes and the scripts, and says `play`, `script`, `unplaced`, `unsure` or `never`, with the way there and the rooms. Reads the rooms off your discs. It counts every distance, chance and flag as going either way, so `play` can still be rare | `re-audit-tools` |
| `refresh.sh outside` (re_play_bio2_audit.py `--outside`) | Everything that isn't an enemy's own file: what is known and not built (`todo`), what nobody has looked at, and what was ticked off by a note four or more routines share (`vague_known.txt`, which only gets shorter). `check` fails on a new one of those, and on a source file nothing scans | `re-audit-tools` |
| `refresh.sh proof` (re_play_proof.py) | Ledger rows marked `done` or `covered` that no test and no "seen:" note stands behind. `triage` and `check` refuse new ones; `proof_known.txt` has the old ones. A test that names a routine counts, so it's a floor, not a guarantee | `re-proof` |

The programs are built with the plugin's tests (`cmake --build <plugin build>`), into `<plugin build>/tests/`.
The games they read are a table at the top of each (RE2 today). The RE2 trace diff is in `../trace/`.
