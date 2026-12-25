# Audits

Read-only checks over a player's imported store. None of them installs anything or changes the store.

| Tool | What it checks | Test |
| --- | --- | --- |
| `pe-re-audio-audit <store root> [game]` (re_play_audio_audit.c) | Every clip, effect table, door and room bank, by `pe_re_audio.h`. Exit 0 clean, 1 with findings, 2 if it can't read the store | `re-audio-audit` |
| `pe-re-enemy-audit --audit-catalog <store> <game>` or `--audit-pack <folder>` (pe_re_enemy_audit.c) | Every enemy attack and named clip, posed with the game's own pack builder, against the standing player's contact band | `re-enemy-audit` (made-up packs) |
| `re_play_animation_audit.py` | Runs pe-re-enemy-audit and sorts its rows into high, review and ok, written to a CSV | `re-animation-audit` |
| `re_play_bio2_audit.py --bio2 <Bio2/prog>` | Scans all `EM10.C`–`EM3F.C` enemies (damage, holds, poison, limbs, fire/burn, weapon reactions, spawns, wall/ceiling, pad vibration, sounds, ESP) plus 7 core subsystems (`STAGE*`, `OBA/OMA/OM/SCE_AT`, `DIEDEMO`, `PL_WEP`, `DOOR`, `ESP`, `PLAYER/STATUS/MIZU`) against RE-Play's production sources | manual (local Bio2 source) |

Both programs are built with the plugin's tests (`cmake --build <plugin build>`), into `<plugin build>/tests/`.
The games they read are a table at the top of each (RE2 today). The RE2 trace diff is in `../trace/`.
