# What's left to build

RE-Play's plan, started fresh on 2026-12-24 from what this repository has and what its readme says is missing. It
replaces the roadmap and the T0 to T2 task lists on RE-Play's old branch of the game (sirebacon/parasite-eve-pc,
`feat/re-play`), which are kept there as history: almost all of their tasks were built, and what's left of them is
here or in [DISC_CHECKS.md](DISC_CHECKS.md).

**What it's like now:** the plugin runs in the game on Linux with both discs: every room of Leon's scenario, the
street battle, a Game Over, music, every enemy's blows and every special gun ([plugin/README.md](../README.md)). What
hasn't been seen in the game is in [DISC_CHECKS.md](DISC_CHECKS.md).

## How the work is done

- **Gameplay first, story later.** Fights, enemies, weapons and the inventory come before story changes.
- **RE2's behaviour comes from RE2.** Numbers and rules follow RE2's own code (bio2-ds). Where something can't be
  matched yet, the code and [plugin/README.md](../README.md) say so ([CONTRIBUTING.md](../../CONTRIBUTING.md)).
- **Modular, scalable and extendable.** Shared code names no game; what is RE2's lives in RE2's game pack and its
  `*_re2.c` files, so another game can be added later without editing shared code.
- **Each fix comes with its check**, for the whole kind of fault, not one room.
- **A check that needs the disc or the game** goes in [DISC_CHECKS.md](DISC_CHECKS.md), in the same commit.

## To build, in order

Each says whether it can be finished without a disc. "Disc to confirm" means the code and its tests can be done
here, and a row goes in [DISC_CHECKS.md](DISC_CHECKS.md) for the look in the game.

| # | What | Why now | Disc? |
| --- | --- | --- | --- |
| 1 | **Checks that keep the code honest.** *(Merged 2026-12-25 in pull request 32: `re-game-names`, `re-portability`, `re-raw-reads`, `re-host-tail`, `re-vram-writes`, `re-hazards` and `re-host-stub`, each with a self-test, all in ctest.)* Bring over the old branch's guards, rewritten for this layout: the check that shared code names no game (`mod-re-game-names`), the portability and hazard guards, and the stub host test that answers every member of the adapter's table (`mod-re-host-stub`). Add them to CI | [CONTRIBUTING.md](../../CONTRIBUTING.md) asks for game-neutral shared code, and nothing here checks it yet. Everything after this leans on them | No |
| 2 | **RE2's gun reach.** *(Built 2026-12-25, in pull request 34: the guns' extra hits pass over foes behind walls or outside RE2's middle height band, rounds burst at walls, every round and burst checks heights; shared wall module `runtime/pe_re_walls`, tests `re-walls` and `re-area`.)* The guns that hit by RE2's boxes (`host-pe1/pe_re_area_re2.c`) don't look at walls in the way, nor at foes' heights but for the Flamethrower's. Follow RE2's own checks for both | A shotgun or grenade hits through a wall today, which RE2's don't | Disc to confirm |
| 3 | **Knocked-back slides.** *(Built 2026-12-25 on `feat/knock-slides`: a knocked player slides by RE2's speeds and the G1 and Super Tyrant blows stop her at a wall; checks in `re-session`.)* RE2 slides a knocked player (`Spd_x`) and stops her at a wall with a move of its own; RE-Play keeps her where she stood (`runtime/pe_re_reaction_re2.c`) | The last fight reaction not matched to RE2 | Disc to confirm |
| 4 | **The Flamethrower's own shot.** *(Built 2026-12-25 on `feat/flame-shot`, with the game change on the fork's `feat/weapon-shot-0.18`: a new `PE_HOOK_WEAPON_SHOT` lets a mod hide the host gun's flash, gunfire and impact; the kit pin points at that branch until the game takes it. Test `re-shot`.)* It sits on a PE machine gun, so PE's shot is seen and heard with its flames. Hide and silence the host gun's shot while an RE2 weapon of RE2's kind fires; if the kit can't, a small game PR that names nothing from RE2 | It's the one special gun that doesn't look or sound like itself | Disc to confirm |
| 5 | **Aya in RE2's light.** *(Built 2026-12-25: `pe_re_light_actor_vertical` in `pe_re_scd.c` maps RE2's per-camera 3-light model — ambient, point & directional lights, top/bottom vertical contrast, and hue — onto Aya's `lightTint`, `shade`, `lightPositiveY`, and `lightNegativeY` in both field walking and live battles in `pe_re_stage.c`; test in `re-session-scripts`.)* She takes the game's two lights and one of RE2's colours, while everyone else takes RE2's per-camera lights | She stands out in every dark room | Disc to confirm |
| 6 | **The sims and audits.** *(Built 2026-12-25 on `feat/sims`: the three sims in `tools/sims/`, the sound and enemy animation audits in `tools/audit/`, the trace diff in `tools/trace/`; tests `re-sims*`, `re-audio-audit*`, `re-enemy-audit`, `re-animation-audit`, `re-trace-diff`.)* Bring over the design and balance sims (`re2_design_check.py`, `re2_balance_sim.py`, `re2_preset_check.py`), the animation audit, the audio audit tool and the RE2 trace diff, rewritten for this layout, each with its test. The sims first | The guessed numbers (BP per kill, drop rates, bag caps, the life cut, the custom gun boost) are set by the sims, and the disc rows that will correct them need the sims to rerun | No |
| 7 | **HD models.** *(Enemies, people, doors, objects and weapons merged 2026-12-25 in pull request 26; items/icons, overlay pictures, and scrolling room pictures built on `feat/hd-items-overlays-scroll`.)* | Built and waiting | Disc to confirm |
| 8 | **G's arms as RE2 has them.** RE2 has G pick which arm swings, grows the arms from nothing, has rooted arms (type 1) and a lower seat set later in the fight; RE-Play seats all four from the start and lets each swing by itself | Known differences in the last fight | Disc to confirm |
| 9 | **One import library.** *(Plugin side built on `feat/one-import-library`: game-neutral `PE_IMPORT_KIT` (`"pe.import"`) service dispatch in `runtime/pe_re_import.{h,c}` with automatic fallback on older hosts; test `re-import-kit`.)* The plugin binds the game's single import registry/store via `pe.import` when published, skipping duplicate reader registration | Two copies can drift apart; game PR publishes `pe.import` | No |
| 10 | **Bosses that change, as RE2 shows them.** *(Built 2026-12-24 on `feat/boss-shapes`, no pull request yet.)* G's first form swells in 3-03 and 3-09, the lift form becomes the beast in 6-17, and the last form's mouth moves and bites, all from the player's own disc with RE2's timing (`runtime/pe_re_shape*`, `host-pe1/pe_re_shapes*`, test `re-shape`). The last form stands in its tunnel, faces up it, lunges and backs off as EM36.C has it. The Super Tyrant burns (EM2B's 14 flames and its light). Packs are drawn at the room's exact scale. The last form's entrance, swallow, dying mouth and sink, and its eyes looking about, on `feat/g5-last-form` (pull request 44; `enemy/pe_enemy_stage*`, `enemy/pe_enemy_scene_re2*`). Left: the same shape and texture moves for the lickers, adult G, the Super Tyrant and G's other forms *(claimed 2026-12-25, `feat/shapes-rest`)* | The bosses looked wrong | Disc to confirm |
| 11 | **The Super Tyrant's launcher and end.** *(Built 2026-12-24 on `feat/boss-shapes`, no pull request yet.)* He is fought twice: worn down, or after a minute, the room's own scene throws the launcher down (7-02's procs 11 to 13); its rocket then starts EM2B.C's `Em2b_dead`: her line, the shot in three cuts, his body bursting and its pieces flying in slow motion (`boss_end` in `runtime/pe_re_scd.c`, `runtime/pe_re_blast_re2*`, test `re-blast`). She keeps the launcher with its last round. The weapon model in Aya's hand is asked for by the id the Wardrobe takes (`…/held`); before, none was shown. A room draws bodies of up to 2048 triangles, where 1024 left out the Tyrant's leg and parts of G's forms, and mirrors show whole bodies | Left out the story's last scene with him | Disc to confirm |
| 12 | **Calling more in mid-fight.** *(Built 2026-12-29 on `feat/r1-adds-in-fight`.)* R1 does nothing in a battle of the host's, so it is hers there too: a tap brings in the nearest enemy she can see that isn't fighting yet (it has the arrow over it), a hold stops the fight and shows the picker for those outside it (`pe_re_battle_add`, `api_battle_adds`). It passes over "Only who I pick" and the crowd's wait, never over a boss's fight or the most a fight takes. | Nothing | No |
| 13 | **A part that bursts off flies whole.** RE2 scatters the faces of a burst part (a crow's, a zombie's head, a giant spider's leg) along their normals and tints them (`JOINT.C` `Bomb_Parts_SortGT3`, `MD_SUB.C` `Bomb_tbl`); ours fly off in one piece. The scan file does not keep the models' normals, so this needs a rescan | Found 2026-12-27 while building the crow's deaths (`Em21_dm01`, `Em21_dm02`, `Em21_dm03`, all built) | Disc to confirm |
| 14 | **Work through the enemy behaviours nothing of ours names.** `refresh.sh sort` puts the audit's unmatched routines into jobs, `refresh.sh moves` lists the animations RE2 plays that ours never does, `refresh.sh reach` says which of those RE2 can ever do and in how many rooms (start with its `play` rows, leave its `never` ones), and `refresh.sh hook <group:routine>` gives all it takes to build one (`--start` makes its files). The clips of ours that looked wrong are done: a standing zombie's grab, reel, stagger and getting up play RE2's own moves (`Em10_mv03`, `Em10_dm01`, `Em10_mv0b`, `Em10_mv07`, `Em10_mv0a`), and Mr. X's knee drop, which RE2 doesn't have, is gone. `k_zombie_starts` (`pe_src_re2_enemies.c`) still numbers its moves by `sub0` where the pack counts from `own`: no fight uses it now, so take it out with the next change that needs a rescan | A move never played is a place to look, not proof: some are scenes or entrances our rooms play their own way | Disc to confirm |
| 15 | **Boss fights and wins, at the edges.** *(Built 2026-12-29 on `feat/boss-rules-2`.)* A boss fight the story needs starts even with No random battles on or its part of the game's battles off; Run is blocked in a boss fight with PE's own can't-escape message; a won fight is never dropped while the room is slow to come back; Stop right after a win keeps the kills (`runtime/pe_re_owed*`); and a boss fight that can't start says why after five tries (the new `notice` in `re_play_api.h`). Each is a per-game rule, RE2's in its game pack (`boss_rules`). Left: an Alligator killed by its canister and then stopped at once counts as a plain kill | With battles off the story stalled at a boss, Run could leave one, and a slow room or a quick Stop could lose a win | Disc to confirm |
| 16 | **A foe she runs from keeps its wounds.** *(Built 2026-12-29 on `feat/fled-wounds`.)* RE2 keeps an enemy's work while she stays in its room, so one she runs from is as hurt in the next fight as she left it: its share of life, the arm she shot off (with the arm's own life, `D_life_c`), the torn parts it wears, a zombie shot down to the floor or cut in half still crawling, a crow or moth still grounded. Leaving the room, a new session or its death forgets it. RE-Play keeps the host's marks per room slot (`runtime/pe_re_wounds*`, the new `battle_foe_wounded` and `battle_foe_wounds` in `re_play_api.h`); RE2's host reads and sets them (`pe_re_enemy_rules_fled`). Not carried: a cut zombie's legs lying where they fell | Before, a foe she ran from came back whole, and a zombie she had put on the floor stood up again | Disc to confirm |
| 17 | **Controls that suit fixed cameras.** *(Built 2026-12-29 on `feat/fixed-camera-controls`: `pe_re_quick_turn` and `pe_re_zone_examine`, new optional `ReHost.set_quick_turn`; checks in `re-session-actors`, `re-session-synth` and `re-host-stub`.)* What later fixed-camera games added on top of RE2's pad. **Quick turn:** with tank controls, back and the run button together turn her half round on the spot in 12 frames (RE-Play's own number), once a press, as in RE3 and the remasters. **Examine nearby:** when Cross finds nothing straight ahead, the front point is tried again turned 22.5 and then 45 degrees to each side, and she turns to the first thing it finds; the button prompt goes by the same search, so it shows only what Cross would do. Off, both are RE2's own. Each is a switch on the Controls page, on at first. Not done: an analog stick's tilt choosing walk or run (the host's own walk decides that). | Fixed cameras make it hard to tell where she faces and how far away a thing is | Disc to confirm |

## Waiting on others

- **The game's mod kit:** khasinski/parasite-eve-pc pull requests #413 to #423 (K1 to K9) and #425 (K10). The plugin
  builds only against them, and a release says which build of the game it is for. Until they're merged, the
  integration branch `re-play/kit-integration` on sirebacon/parasite-eve-pc is used.
- **The first release:** the `release` workflow has never run (no tag yet; `VERSION` is 0.2). It needs no disc,
  only a tag, once the kit question below is settled.

## Calls for Chris

1. **RE2's knife or Aya's baton.** The "RE2's knife" switch is still there; the inventory gives Aya one baton in its
   own slot.
2. **The all-weapons cheat** (`feat/all-weapons`): merge it as a testing switch, off by default, or keep it as a
   branch.
3. **A release before the kit is merged**, built against the integration branch, or wait for the merge.
4. **Frame cost and texture memory logs.** The old branch logged each frame's cost and every write into the
   game's texture memory. The release of the game has neither, so the plugin's notes go nowhere. Offer them to the
   game as small game-neutral PRs, or leave them out.
5. **After you play:** the battle scale, Leon's handgun as a starting gun (it waits in the first box for now), and
   the guessed numbers above.

## Later: the story

Story changes wait until the gameplay above is done. Story packs ([RE_STORY_PACKS.md](RE_STORY_PACKS.md)) already
let people, messages and voices change without touching the game.
