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
| 3 | **Knocked-back slides.** *(Merged 2026-12-25 in pull request 36: a knocked player slides by RE2's speeds and the G1 and Super Tyrant blows stop her at a wall; checks in `re-session`.)* RE2 slides a knocked player (`Spd_x`) and stops her at a wall with a move of its own; RE-Play keeps her where she stood (`runtime/pe_re_reaction_re2.c`) | The last fight reaction not matched to RE2 | Disc to confirm |
| 4 | **The Flamethrower's own shot.** *(Merged 2026-12-25 in pull request 37, with the game change on the fork's `feat/weapon-shot-0.18`: a new `PE_HOOK_WEAPON_SHOT` lets a mod hide the host gun's flash, gunfire and impact; the kit pin points at that branch until the game takes it. Test `re-shot`.)* It sits on a PE machine gun, so PE's shot is seen and heard with its flames. Hide and silence the host gun's shot while an RE2 weapon of RE2's kind fires; if the kit can't, a small game PR that names nothing from RE2 | It's the one special gun that doesn't look or sound like itself | Disc to confirm |
| 5 | **Aya in RE2's light.** She takes the game's two lights and one of RE2's colours, while everyone else takes RE2's per-camera lights | She stands out in every dark room | Disc to confirm |
| 6 | **The sims and audits.** *(Merged 2026-12-25 in pull request 38: the three sims in `tools/sims/`, the sound and enemy animation audits in `tools/audit/`, the trace diff in `tools/trace/`; tests `re-sims*`, `re-audio-audit*`, `re-enemy-audit`, `re-animation-audit`, `re-trace-diff`.)* Bring over the design and balance sims (`re2_design_check.py`, `re2_balance_sim.py`, `re2_preset_check.py`), the animation audit, the audio audit tool and the RE2 trace diff, rewritten for this layout, each with its test. The sims first | The guessed numbers (BP per kill, drop rates, bag caps, the life cut, the custom gun boost) are set by the sims, and the disc rows that will correct them need the sims to rerun | No |
| 7 | **HD models.** *(Enemies, people, doors, objects and weapons merged 2026-12-25 in pull request 26.)* Still to do: items, the pictures drawn over the game, and a room picture while it scrolls | Built and waiting | Disc to confirm |
| 8 | **G's arms as RE2 has them.** RE2 has G pick which arm swings, grows the arms from nothing, has rooted arms (type 1) and a lower seat set later in the fight; RE-Play seats all four from the start and lets each swing by itself | Known differences in the last fight | Disc to confirm |
| 9 | **One import library.** The plugin keeps its own copy of the import library's state and registers RE2's readers and enemy kinds into it itself (`src/pe_src_re2/`), as the add-on does into the game's | Two copies can drift apart; one would need a kit service | No, but may need a game PR |
| 10 | **Bosses that change, as RE2 shows them.** *(Merged 2026-12-25 in pull requests 43, 44 and 45.)* G's first form swells in 3-03 and 3-09, the lift form becomes the beast in 6-17, and the last form's mouth moves and bites, all from the player's own disc with RE2's timing (`runtime/pe_re_shape*`, `host-pe1/pe_re_shapes*`, test `re-shape`). The last form stands in its tunnel, faces up it, lunges and backs off as EM36.C has it. The Super Tyrant burns (EM2B's 14 flames and its light). Packs are drawn at the room's exact scale. The last form's entrance, swallow, dying mouth and sink, and its eyes looking about, merged in pull request 44 ( `enemy/pe_enemy_stage*`, `enemy/pe_enemy_scene_re2*`). The same shape and texture moves for the lickers, adult G, the Super Tyrant and G's other forms merged in pull request 45. Left: the death swells, item 12 | The bosses looked wrong | Disc to confirm |
| 11 | **The Super Tyrant's launcher and end.** *(Merged 2026-12-25 in pull request 43.)* He is fought twice: worn down, or after a minute, the room's own scene throws the launcher down (7-02's procs 11 to 13); its rocket then starts EM2B.C's `Em2b_dead`: her line, the shot in three cuts, his body bursting and its pieces flying in slow motion (`boss_end` in `runtime/pe_re_scd.c`, `runtime/pe_re_blast_re2*`, test `re-blast`). She keeps the launcher with its last round. The weapon model in Aya's hand is asked for by the id the Wardrobe takes (`…/held`); before, none was shown. A room draws bodies of up to 2048 triangles, where 1024 left out the Tyrant's leg and parts of G's forms, and mirrors show whole bodies | Left out the story's last scene with him | Disc to confirm |
| 12 | **Adult G's and G's fourth form's death swells.** As each dies, RE2 swells its body through its death shapes (adult G's `die00`, and G's fourth form's `die00` in `Em34_die00_hen`) before it falls. RE-Play's shape rules (`runtime/pe_re_shape_re2.c`) stop their breath and fix G's fourth form's eyes when the death clip ends, and swell neither. Follow RE2's death swell for both, with a check in `re-shape` and a row in [DISC_CHECKS.md](DISC_CHECKS.md) | Left out of item 10's shape work; the two deaths look flat | Disc to confirm |
| 13 | **Adult G's growing scene.** RE2 swells adult G's body through its shapes as it grows in its scene (`mv08`); RE-Play's shape rules play its breath and eye in fights only | Its scene shows it already grown | Disc to confirm |
| 14 | **G's third form's entrance.** RE2 swells its parts as it comes in (`tojo`); RE-Play's heart waits until the entrance ends and nothing else moves | The entrance looks still | Disc to confirm |
| 15 | **G's first form in its scenes.** Its mouth's picture moves (`Em30_kuchi_mv`) and it changes shape (`mv0a`, `mv0c`) in RE2's scenes; RE-Play carries its eye in fights only | The scenes around it look still | Disc to confirm |
| 16 | **G's last form's death, the rest.** RE2 darkens its colours as it dies, has its arms die one by one, and shakes the pad; RE-Play does none of these (row "G5 dies as RE2's" in [DISC_CHECKS.md](DISC_CHECKS.md)) | The last boss's death is plainer than RE2's | Disc to confirm |
| 17 | **Aya's death in G's last form's mouth.** RE2 plays her own death while it chews; RE-Play leaves it out, and the `JointMove 0x200` in its taking move isn't understood yet (row "G5 swallows Aya") | Her death there shows no move of her own | Disc to confirm |
| 18 | **A Linux arm64 build.** The plugin's CI and the release build Linux for x86-64 only; add an arm64 job and zip | The release notes say it isn't available | No |
| 19 | **G's last form's eye pictures.** RE2 gives its eyes a texture page and palette of their own, which RE-Play doesn't carry ([plugin/README.md](../README.md)) | Its eyes may not look as RE2's | Disc to confirm |
| 20 | **The plugin readme's list of game pull requests.** [plugin/README.md](../README.md) says the plugin needs khasinski/parasite-eve-pc #415 to #425 (K3 to K10) and builds only against a game that has them; check which are in 0.18 and correct the list, and the release notes if they need it | A player on 0.18 should know what works there | No |
| 21 | **Boss fights and wins, at the edges.** *(Built 2026-12-25 on `feat/boss-rules`, no pull request yet.)* A boss fight the story needs starts even with No random battles on or its part of the game's battles off; Run is blocked in a boss fight with PE's own can't-escape message; a won fight is never dropped while the room is slow to come back; Stop right after a win keeps the kills (`runtime/pe_re_owed*`); and a boss fight that can't start says why after five tries (the new `notice` in `re_play_api.h`). Each is a per-game rule, RE2's in its game pack. Left: an Alligator killed by its canister and then Stopped at once counts as a plain kill | With battles off the story stalled at a boss, Run could leave one, and a slow room or a quick Stop could lose a win | Disc to confirm |
| 22 | **Push only when she means to.** Any move into a statue or crate pushes it: running, backing up or brushing past (`pe_re_session.c`, `RE2_OM_PLAYER_PUSH`). In RE2 she pushes only while walking forward and facing it, and stops when Up is let go. Follow RE2's own rule, with its check in `re-session` | Objects move by accident, which can spoil a puzzle | Disc to confirm |
| 23 | **The push itself: move, sound and rumble.** RE2 squares her up to the object, plays its push moves, the room's push sound and a pad rumble, and a sound when she lets go. RE-Play plays none of these, and never tells the game she's pushing. Aya has no push move of her own: use her walk, slowed. After item 22 | Objects slide along without a sign that she's pushing | Disc to confirm |
| 24 | **Climbing onto objects.** RE2 lets her climb onto a crate and stand on it (`PE_RE2_OM_MV`). RE-Play's climb (`pe_re_stage_climb`) knows only the room's own ledges | Places reached from a crate can't be reached as in RE2 | Disc to confirm |
| 25 | **Held buttons let go first.** After the save screen, the ending or PE's own room, the Cross that closed it, still held, counts as a new press and can examine, take or open what's in front of her. Battles, movies and boxes already wait (`s_box_buttons` in `pe_re_play.c`). Make it one shared rule for every screen: buttons still held when the room takes the pad back must be let go before they count | She can take or open something the player didn't choose | Disc to confirm |
| 26 | **Stop in the middle of a puzzle scene.** Continue resumes from where the player stopped. A scene stopped after it takes an item, but before it marks the puzzle solved, could leave the item gone and the puzzle unsolved. No room is known to do this: add a check over every room's scenes first, and fix it only if one does | It could leave a game that can't be finished | Disc to check the rooms |

## Waiting on others

- **The game's mod kit** is in Parasite Eve PC 0.18 (khasinski/parasite-eve-pc #426 and #410). The plugin is
  built against 0.18 and two game changes on sirebacon/parasite-eve-pc `feat/weapon-shot-0.18`
  (`plugin/tools/pe_kit_checkout.sh` pins it): HD pictures for models in texture memory, and `PE_HOOK_WEAPON_SHOT`
  for the Flamethrower. On 0.18 itself the plugin should leave those two out, since an older game answers that it
  has neither; nobody has tried that yet. Neither change is offered to the game yet.
- **The Alligator's canister death** waits on khasinski/parasite-eve-pc #419 (row "The Alligator's canister" in
  [DISC_CHECKS.md](DISC_CHECKS.md)).
- **Releases:** v0.2 to v0.3.2 are out. v0.4, with everything merged up to pull request 45, is pull request 46 and
  its tag.

## Calls for Chris

1. **RE2's knife or Aya's baton.** The "RE2's knife" switch is still there; the inventory gives Aya one baton in its
   own slot.
2. **Frame cost and texture memory logs.** The old branch logged each frame's cost and every write into the
   game's texture memory. The release of the game has neither, so the plugin's notes go nowhere. Offer them to the
   game as small game-neutral PRs, or leave them out.
3. **The three game changes:** model HD pictures and the weapon shot hook (above), and RE2's own gun names in Aya's
   equipment list and compare panel (fork branch `feat/weapon-item-names`; a game without it shows PE's names). Offer
   them to the game, or keep them on the fork.
4. **After you play:** the battle scale, Leon's handgun as a starting gun (it waits in the first box for now), and
   the guessed numbers above.

## Later: the story

Story changes wait until the gameplay above is done. Story packs ([RE_STORY_PACKS.md](RE_STORY_PACKS.md)) already
let people, messages and voices change without touching the game.
