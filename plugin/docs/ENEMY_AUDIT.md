# RE-Play Enemy Audit (RE2)

Status of RE2 enemy behaviors on `main` (as of commit `f1a49c6`, Dec 25, 2026), tracking what is hooked up in code, what small gaps remain, and what still needs in-game disc verification (see [DISC_CHECKS.md](DISC_CHECKS.md)).

---

## Hooked Up in Code

- **Grips & holds** (`enemy/pe_enemy_grip_re2.c`):
  - Zombies (`0x10`–`0x1F`): standing bite, crawling ankle bite + kick/stomp-off, stronger variants (`0x11`, `0x17`).
  - Crow (`0x21`): clinging peck-hold until shaken off (`Em21_mv_peck_i`).
  - G young (`0x27`): cling/bite hold and mouth-kill variant (`Em27_mv04`).
  - Giant moth (`0x3A`): grab and drain-hold until shaken off (`Em3a_Mv_atck10`).
  - Roaches (`0x29`): cling hold (`G.Padd1_trg` break-free).
  - Ivy (`0x2E`) & Poison Ivy (`0x39`): catch/squeeze hold + head-swallow finisher (`Em2e_Mv_neck00`), gas/poison breath.
- **Dogs (`0x20`) & Moth Larvae (`0x3B`)** (`enemy/pe_enemy_dog_re2.c`, `enemy/pe_enemy_larva_re2.c`, `host-pe1/pe_re_enemy_beasts_re2.c`, `runtime/pe_re_dogs_re2.c`, `runtime/pe_re_larvae_re2.c`):
  - Dog prowling, circling, threatening, backing off, leap, and low-HP front throat hold/kill.
  - Moth larvae hatch in groups of 2 or 5 from the nest, crawl/spit, take no life, and start no battle.
- **Bosses — G2 (`0x31`), G3 (`0x33`), Alligator (`0x23`), Mr. X (`0x2A`), Super Tyrant (`0x2B`), G4 (`0x34`)** (`enemy/pe_enemy_g2_re2.c`, `enemy/pe_enemy_g3_re2.c`, `enemy/pe_enemy_alligator_re2.c`, `host-pe1/pe_re_enemy_g23_re2.c`, `host-pe1/pe_re_enemy_habits_re2.c`):
  - G2: faster claw combo phase (`Em31_mv06`), lunge (`Em31_mv0b`), threat/roar, grab.
  - G3: jump out of room & land (`Em33_Mv_jump`), combo hits, finisher.
  - Alligator: weaker 30-damage low-HP bite, body-crush kill, swallow death clips, canister shot.
  - Mr. X: punch/swing/grab choices. (`Em2a_dm_down` is his fall once his life has run out, not a stagger.)
  - Super Tyrant: full attack set, dash, combo, finish.
  - G4: upright mid-swing claw switch, floor leaps, and ledge climbing/leaping/dropping.
- **G's Last Form (`0x36`) & G's Arms (`0x37`)** (`host-pe1/pe_re_enemy_g5_re2.c`, `enemy/pe_enemy_arm_re2.c`):
  - Four mounted arms with sweep, stab, lunge, and wall-throw knockback; arms die with G.
  - G5 tunnel lanes, entrance/swallow/death scenes, mouth and eye morph weights.
- **Elemental reactions & lost limbs** (`enemy/pe_enemy_damage.c`, `enemy/pe_enemy_damage_re2.c`):
  - Fire, acid, and electricity DOT / spark jitter.
  - Severed limbs fold bones on the live pack (`pe_re_shape_pack_fold`), ground winged/spider enemies, and convert legless zombies to crawlers.
- **Walls, ceilings & sound-hunting**, in the room and in a fight, each by its own routines:
  - Lickers (`enemy/pe_enemy_climb_re2.c`), the giant spider (`enemy/pe_enemy_spider_re2.c`), crows on the wing (`enemy/pe_enemy_crow_re2.c`).
  - The moth making for a wall as it is hurt, and G4's jump catching one (`enemy/pe_enemy_cling_re2.c`).
  - Which side of a wall a body is on: `runtime/pe_re_walls.c`.
- **Births at death, vine, wall-hits & battle cries**:
  - Giant spider (`0x25`) → small spiders (`0x26`), from a magnum, shotgun or rocket only: 6 to 9 as it dies, 1 or 2
    shaken off a wall or the ceiling (`Em25_Set_child`, `pe_re2_spider_young`), as many as the fight has places for.
    Adult G (`0x28`) → G young (`0x27`). What a kind gives birth to has its pack made with the room's
    (`PeReBattleRules.gives_birth_to`).
  - A dead crow twitches where it lies (`Em21_dead_normal`), and the last one only once, so that the fight can end.
  - A crow is blown apart, thrown by a shotgun or pinned to a wall by a bolt (`Em21_dm01`, `Em21_dm03`, `Em21_dm02`, `Em21_dead_bow`).
  - A bolt drives a zombie back (`Em10_dm04`), and a machine gun makes it jerk (`Em10_dm08`).
  - Small spider stomp-crush when Aya walks over it.
  - Vine (`0x2F`) strike, gas, and mid-HP cut.
  - Wall-hit tracking (`s_re.wall`) + throw thud & pad shake.
  - Rate-limited warning, pain, and walk battle cries.

---

## Remaining Code Gaps (Not Yet Hooked Up)

| Status | Enemy / System | What's Still Missing or Partial | RE2 Reference |
|---|---|---|---|
| [ ] | **Zombies (`0x10`–`0x1F`)** | An arm shot off flies away and one torn off in a grab hangs from Aya, then drops (`pe_enemy_limbs_re2.c`), on that zombie alone. A close shotgun shot cuts it in two: the top crawls on, the legs walk off and topple (`Em10_dm02`, `pe_enemy_halves_re2.c`). It dies by what killed it (`Em10_die00`, `02` to `04`, `pe_enemy_death_re2.c`): a magnum bursts its head, a near rocket, grenade or custom shotgun shot can take head and arms, others throw it or drop it, headless ones may walk on, and one in four that only dropped crawls on. Torn bodies and arms wear the model's own torn parts, 16 and 15 (`pe_enemy_stump_re2.c`). Its legs come off only to low shots in RE2 (`Em10_dm05`), which Aya hasn't. Fire and acid go by RE2's rules (`pe_enemy_burn_re2.c`), but its burnt colours and the flames on it aren't drawn. | `EM10.C` |
| [x] | **Small spider (`0x26`)** | Sewer water swimming (`step_swim`, at the water's top plus 10), wall/ceiling climbing & dropping, floor leap, stomp-crush on the ground, and sinking when killed in water (`Em26_Die10`, `pe_re2_sink_step`). Still open: its own swimming (straight on and turning about until it meets a wall, drowning after 450 frames) | `EM26.C` |
| [x] | **Ivy (`0x2E` / `0x39`)** | Walking backwards after losing both arms (`pe_enemy_damage.c`) | `EM2E.C` |
| [x] | **Vine (`0x2F`)** | Strike, gas, and mid-HP cut | `EM2F.C` |
| [x] | **Adult G (`0x28`)** | Two-sided swipe, back-off, eye/breath morphs, and young at death are in. It grows on screen (`pe_re_entrances_re2.c`, `pe_re2_shape_adult_g_grows`), coughs (`Em28_mv06`), and walks up to her until its fight (`Em28_mv01`). Still open: the young it coughs up isn't seen until the fight | `EM28.C` (`Em28_mv08`) |
| [x] | **G, first form (`0x30`)** | Catch lunge `2000..3300` band (`Em30_mv04`, `pe_re2_g1_blows`), dying swipe (`Em30_die00`), 600 reach, and battle eye morph | `EM30.C` |
| [x] | **G, third form (`0x33`)** | Jump, combo, and finisher are in. Its death runs to a wall, climbs, jumps and leaves above the screen (Em33_Die). It unfolds and swells as it comes in at 5-09 (`pe_re_entrances_re2.c`, `pe_re2_shape_g3_unfolds`); the frames its move marks for that are written there, as the disc reader does not keep them | `EM33.C` (`Em33_Mv_tojo`) |
| [x] | **G, last form (`0x36`)** | Dedicated eye texture page (`k_slide_sets` `page = 3` in `pe_re_shape_re2.c`) and eye morph weights (`pe_re2_shape_g5_eyes`) | `EM36.C` |
| [x] | **Enemy sounds (all)** | Full per-enemy `ENEMSE` sound bank mapping across all 25 RE2 combat enemy kinds (`pe_re_battle_re2.c` `battle_sounds` + `pe_re_sound_tables.c`) | `SND.C` / `EMxx.C` |

---

## In-Game Verification Remaining

All unticked enemy/combat checks are tracked in [DISC_CHECKS.md](DISC_CHECKS.md), including:
- Dogs in rooms & battles, larvae nest under the moth, and G's arm throws (`feat/dog-larvae`)
- Boss knockdowns, kills, and player clips on both Leon and Claire (`fix/player-clips`)
- Battle sounds, blood, and pad rumble across zombies, lickers, crows, Mr. X, and Super Tyrant
- Late-looking hits (spider, G young, roaches, Mr. X), moth touch passes, crowds/furniture, full waves/floors, running away, and off-screen target arrow placement
