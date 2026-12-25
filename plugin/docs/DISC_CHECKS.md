# Tests waiting on a disc

Checks that need a Resident Evil 2 disc, or the running game, and couldn't be done where the change was made.

**The rule:** a change whose check needs a disc or the game adds its row here, in the same commit. Whoever runs a
check ticks it and says in the row what they saw, with the date. A check that finds a fault keeps its row open and
names the fault, or points to an issue.

This list was started fresh on 2026-12-24. It replaces the list on RE-Play's old branch of the game
(sirebacon/parasite-eve-pc, `feat/re-play`, `docs/RE_PLAY_PLAYTEST.md`), which had 97 rows and a page of in-game
checklists. Rows that are still open were rewritten for this repository; the rest are listed under
[Dropped from the old list](#dropped-from-the-old-list) with the reason. [PLAN.md](PLAN.md) has the work that
needs no disc.

## Before a run

- Build the plugin and the add-on from the same commit, install both, and scan the discs again with that add-on
  (F1 > Import): the plugin's readers and the library's have to be the same version.
- The disc tests: `PE_TEST_RE2_DISC=<disc image> ctest --test-dir build/plugin -R "re-session|re-route|re-ui-draw"
  --output-on-failure`. Disc 1 is Leon's, disc 2 Claire's. `PE_TEST_RE_SCENARIO_B=1` plays the B scenario,
  `PE_TEST_RE_HUNK=1` The 4th Survivor.
- In the game, the options are under F1 > Mods > Play imported games, and Testing > Stage / Room / Go to that room jumps to a
  room.
- `pe_mods.log`, beside the settings, is where the log lines named below appear.

## The disc tests in this repository

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | The disc tests pass here | The three disc tests above, on Leon's disc and on Claire's, then `re-route` with `PE_TEST_RE_SCENARIO_B=1` on both and `PE_TEST_RE_HUNK=1` on Leon's | All pass; all five routes reach their endings; `re-route` prints `scripts: 0 room(s)` and `zones: 0 room(s)`; `re-session` finds LRVT, PANVT and Div_prim_coord on both discs. Paste the `skipped (...)` lines | They passed on the old branch on 2026-12-22; nothing in this repository's history records a disc run of them since they came over in `803c29b` |
| [ ] | Memory over a whole run | `re-route` on both discs, all five routes | It reports no room that keeps more memory on each visit and nothing kept after the session ends | old list, "Memory over a whole run" |
| [ ] | Rooms to play first | `PE_TEST_RE_COVERAGE=first-rooms.txt` with `re-route`, on each route | A short list of rooms that between them show every kind of scene object, water, colour change and mirror. Paste it here, so the in-game checks below can name rooms | old list, "Rooms to play first" |

## Fights and enemies

The in-game run on Linux saw the street battle in 1-00, a Game Over in 2-09, and every kind of enemy landing its
blows one at a time ([plugin/README.md](../README.md#seen-in-the-running-game)). These rows are what it didn't look
at: timing on the frame, Aya's own moves, sounds, the pad, and how it feels.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Grabs and holds | God mode off. Let a zombie catch Aya from the front, then from behind, then one lying on the floor; let roaches climb on her and a plant catch her; press buttons during each | Each hold starts on the frame the body reaches her, and her held clip starts with it. Front: she faces the zombie and struggles; behind: she faces away; when it lets go she pushes off. Roaches: she shakes them off until the last drops. The plant pulls her in, squeezes twice and lets go unless she breaks free first. Note how far from the zombie she stands (RE2 puts her against it) | old list, rows "Grabs, leaps and finishers" and "Aya held, struck..."; old page, "Fights" |
| [ ] | Knocked about | Be hit by a dog, a spider and a moth (from the front and from behind), a small spider, a licker's tongue and leap, Mr. X's swing and punches, the Tyrant's swing and dash, and G's first form | The side pushes go to the side away from the blow; the staggers, throws and knockdowns play, and she gets up after; pressing keys gets her up sooner after G1. She slides with each push and knockback, as far as RE2 moves Leon or Claire, and no further than a wall | old page, "Fights"; `feat/knock-slides` |
| [ ] | Knocked into a wall | Stand with a wall a step behind Aya and let G's first form hit her from the front; then stand a step in front of a wall, facing away from the Super Tyrant, and let it dash into her; then the same in the open | Into the wall she falls, lies and gets up (G1), or drops and gets up (Super Tyrant); in the open G1 knocks her back and she stays on her feet, and the Super Tyrant carries her along its dash. At the wall the room's thud sounds, and with G1 the pad shakes; in the open the room's landing sound comes about 5 frames after the blow. Only blows from the front make these, as in RE2. Seen in a test game with her turned to the boss; not heard. Note whether she meets the wall soon enough: RE-Play counts it when she moves under half of a step | `feat/knock-slides`, `feat/dog-larvae` |
| [ ] | The dog's leap | Fight the dogs in 2-11: stand still, then shoot at one as it comes | It prowls, runs in, wheels round her and leaps at her from about 4000; the bite takes 20, pushes her to the side and shakes the pad. Between leaps it snarls and barks or runs off across the room and comes back, and doesn't press against her. Shot, it is thrown back, then runs. Listen for its bark, leap, landing and yelp, which the test game couldn't play | `feat/dog-larvae` |
| [ ] | The dog kills her | God mode off, life at 20 or less, facing the dog | It leaps at her throat, she goes down under it on her back, it stands over her and the pad shakes in bursts. From behind, or with more life, it only bites. Needs `feat/enemy-holds`' reader fix and a new scan for her own fall; without them she just lies dead | `feat/dog-larvae` |
| [ ] | Moth larvae do no harm | 6-13, among the larvae below the moth | They only go round in circles and take no life. No fight starts with them there yet, as they stand inside a console's walls: it was seen in a test build that let one start | `feat/dog-larvae` |
| [ ] | Sounds, blood and the pad in fights | The same fights | A zombie's grab and each bite make their sounds and shake the pad (none with VIBRATION OFF on the option screen); killed while it feeds, blood comes from her neck; a licker's claw draws blood; Mr. X's swing and the Tyrant's dash make their sounds; crow pecks sound | old list, "Aya hit by the Licker, the crows and the adult G" |
| [ ] | Aya's own death | Let a zombie kill her while it holds her, a plant kill her, and something else kill her | Held: the death in its arms; the plant: its own kill clip; otherwise Leon's or Claire's own death, lying still at the end, before Game Over | old page, "Fights" |
| [ ] | Late-looking hits | Fight the giant spider, a G young, roaches and Mr. X | Each hit shows when the claw or body visibly reaches her; the roaches' cling starts cleanly; Mr. X's punches land as his fist arrives | old list, "Late-looking hits and the roaches' cling" |
| [ ] | Moths hit by touch | Let a giant moth fly into Aya, then step aside as it passes | It hurts her (20) only when it flies into her from the front, once a pass; flying past her side does nothing | old list, "Moths hit by touch" |
| [ ] | Crowds and furniture | In 1-00, 2-09 or any room with desks: keep a desk between Aya and a zombie, then a dog or licker; let three or more close in; run and walk off | They come round the desk without swinging back and forth or stopping at a corner; the first hit can be seen coming, hits come one at a time, and running gives time to get clear | old list, "Enemies going round furniture" |
| [ ] | Full waves and floors | Claire B 1-1D (seven zombies) and 1-03 (nine) | Every zombie in view joins over the fight, past seven, by the waiting list; in 1-03 only those on Aya's floor take part | old page, "Fights" |
| [ ] | Running away | Run from a fight, then stay in the room | No fight starts during the grace time (F1 > Mods > Play imported games > Battles); the ones left stand where the fight left them | old page, "Fights" |
| [ ] | Crows a room sends in | The rooms whose script places crows for a scene: walk in and set each off | A perched one sits still until the script lets it go; a rushing one flies to its two spots with its wing sound, then comes for her; one that crashes in is out of sight until then. Ordinary crows wake only within 1800: note if that feels late | old list, "Crows the room sends in" |
| [ ] | Battle camera in a room with an undrawable camera | Fight where the log shows `battle camera N:` and walk Aya across camera zones | That line shows once a camera, not every frame; the picture follows when the camera can be drawn | old list, same row |
| [ ] | Stop then Continue after a battle | (a) In a fight press Select, Stop, then Continue; (b) win, then Stop and Continue in the room; (c) after each, fight again. Three times | No crash; Continue waits until Aya is back; she stands in the room with no battle pose, no shaking pad, music playing; the next fight starts and ends | Passed on the old branch on 2026-12-22. The plugin starts and stops sessions its own way, so it's checked again |
| [ ] | The other target arrow | Fight with an enemy off the screen | Note whether the arrow still sits about 30 pixels low | old page, "Fights" |
| [ ] | How hard RPG Balanced is late on | Preset RPG Balanced, a normal run into the lab: note Aya's level at the end of stages 4, 5 and 6, fight in 6-05; also 1-00 and 1-03 at the start | Level about 23, 28 and 33, Liberate usable before the last bosses; 6-05 is hard but not a wall; the first crowds can be beaten or got away from | old list, same row |
| [ ] | Battle scale | Fight in a small room and a large one with the handgun and the shotgun | The guns reach as far as they look like they should in both. This is the open feel call on the fixed battle scale | old plan, T1-4 |

## Bosses

The in-game run saw Mr. X, the Super Tyrant, the Alligator and the crows finish Aya, and G's last form with its arms
in 7-04. Not seen: the other bosses in their own rooms, the Alligator's canister and the Super Tyrant's launcher.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Each boss in its own room | Play to each boss fight in Leon A and Claire A: the Alligator (sewers), Mr. X, the Super Tyrant, and G's five forms | Each fight starts where the story starts it, the boss comes in on its own move, and the fight ends as won when it dies | plugin/README.md, "Not in this build yet" |
| [ ] | The Alligator's canister | Shoot the canister when the Alligator holds it in its mouth | Its "canister" death plays, and the fight ends as won | `c9bf07e`; needs PE #419 |
| [ ] | The Super Tyrant's launcher and end | In 7-02 use the plug, wear him down, watch the launcher come down, pick it up with Square and fire it with Square at a full time bar. Again without shooting him | The launcher is thrown from the ledge (without shooting, after a minute), the second fight starts, and the rocket starts his end: Aya with the launcher on her shoulder, three cuts, an explosion in slow motion with his parts flying; the pieces lie smoking, the launcher is hers with one round, and the story goes on | `feat/boss-shapes`; seen in test runs of the game, not yet by hand; needs PE #419 |
| [ ] | The Alligator's bites she lives through | God mode off, full life. Be bitten from the front and from behind | From the front she plays the room's own bitten moves (a short one, then one at twice the speed); from behind two room moves, then she gets up on her own | old list, same row |
| [ ] | G's kills on Aya | God mode off, low life. Let G's first form catch her as she reels, the second grab her, the third hit her, the fourth bite and claw her, and the fifth kill her | Each plays G's own kill on her from the right frame, in step with G, with its own pad shakes and not the ordinary death shakes too (G5 has none). G2's grab takes 15, or kills below about a tenth of her life; G4's claws take 15 each, its bite 70 | old list, "Boss kills on Aya" and "G's catch, grab, bite and claws land" |
| [ ] | G's arms can't be hurt | In 7-04, shoot past the arms, then use an area weapon | Aya can't aim at an arm and no triangle hangs over one; nothing takes life from them, a shot stronger than their life included. A test game showed four arms untouched by a rifle to the end; an area weapon and PE powers weren't tried | old list; `c9bf07e`, `1a5a455`; `feat/g-arms` |
| [ ] | G's four arms attack as RE2's | In 7-04, stand still a while, far off and then near | All four fight, the one from the room's scene (Type 1) too. Far off G has them sweep or stab, within 7000 only sweep; a stab turns to her as it comes. They bend smoothly and grow out of G's body. A test game showed the four, both attacks landing. Not checked: how either looks beside RE2, the sounds and the pad (the test game has neither). RE-Play's own gap between attacks is kept, which RE2 hasn't. Not carried: how a stab throws the player (`Routine` 0x305, 0x405) and a sweep from beyond 6000 (0x205); she takes the plain hit, and a stab's hit is silent | `feat/g-arms` |
| [ ] | G's arms bring it in | The start of the same fight | Arms burst out and strike, shake as G pulls itself in and go back; then they reach for the tunnel's floor and walls, grip, bend as G pulls, let go, wave about and go in. Seen in a test game, not beside RE2 | `feat/g-arms` |
| [ ] | The rooted arm in the tunnel | Walk into 7-04 for the last time | An arm hangs from the tunnel's roof ahead of her, swings for 4 seconds and is gone as the picture changes. Seen in a test game with its swing from the start; not beside RE2 | `feat/g-arms` |
| [ ] | G's arms die one by one | Kill G in 7-04 | Every fourth frame another arm bursts out bleeding, thrashes 3 to 4 seconds, drops, bounces, then darkens to blue and shrivels. They go when G's body does. The first two seconds and the darkening were seen in a test game; the thuds and the pad weren't | `feat/g-arms` |
| [ ] | Bosses that change | G's first form in 3-03 or 3-09, the lift in 6-17, the last form in 7-04, the Super Tyrant in 7-02 | The first form swells with blood and its eye opens; the lift form's head comes away before the beast fights; the last form fills the tunnel, lunges, backs off and bites; the Tyrant burns from his entrance to his end | `feat/boss-shapes`; seen in test runs of the game, not yet by hand |
| [ ] | G5 whole | The same fight | All seven of G5's parts show and turn with it; the arms sit on part 2 | old list, "G5 whole" |
| [ ] | G5's eyes are found | Fight G's last form; look in `pe_mods.log` | No line says `re2:enemy/em36: its body won't change shape`. With its mouth and eyes working, the faces RE2's MEDAMA names (eye 0: triangles 3, 4, 122, 123, 133, 150, 194, 201, 205 and quads 218, 219; eye 1: triangles 0, 1, 2, 59, 60, 97, 189, 190 and quads 39, 53, 91, 92, on part 2) are its eyes. If another part of its face slides, the numbers count its faces another way | `feat/g5-last-form` |
| [ ] | G5's eyes look about | The same fight, close to its eyes | Each eye slides about on its own, now and then, the second a little after the first, within 15 texels, and never shows a seam or the wrong picture. If they show the wrong picture, RE2 also draws them from another page and palette (Tpage + 3, Clut + 482), which this build doesn't. Note whether up and down are the right way round (EM36.C gives the first number to Tate, which this build reads as down) | `feat/g5-last-form` |
| [ ] | G5 comes in | Play to the last G fight from its room (and from G4 changing) | It starts up the tunnel out of sight (the room's -9000, -23400), holds while its arms come out (3 seconds, sounds 9 and 10; the arms have their own row), slides in and rises, lashes out, comes on, rises again, settles and flails, about 20 seconds, its mouth chewing, then fights. Note: whether it starts where RE2's does; whether its rise looks right (its lift shape follows how far its root goes up, times 8830/4096); whether RE2 plays this every time or only as the room's script says (it runs only with `Sce_free0` bit 1, which this build doesn't read) | `feat/g5-last-form` |
| [ ] | G5 bites | Stand within about 6 m in front of it, God mode off | Its mouth opens wide and shoots out toward her, it lunges, and it takes 40 of her 200 once a bite when she's at the mouth; it doesn't push into her | `feat/boss-shapes`, `feat/g5-last-form` |
| [ ] | G5 swallows Aya | Let her die in front of it, within about 6 m, with it up the tunnel, God mode off | It plays its taking move with her in its mouth, spits blood, then chews for 5 seconds with its mouth working and its cries, as RE2's; the game's fade comes after, in about 6 seconds in all. Also when an arm kills her. Not carried: the `JointMove 0x200` in RE2's taking move (what it does isn't known), and Aya's own death in its mouth | `feat/g5-last-form` |
| [ ] | G5 dies as RE2's | Kill it | It sprays, writhes for about 8 seconds (one time in four its other writhe), its eyes go still, it goes limp at half pace, then its body sinks over about 18 seconds while its mouth stays where it was, and the fight ends as won. Its mouth spits blood about 150 times as it dies. Note whether its body goes down as far as RE2's (2950 at the end, from its part 2 resting 4500 above) and whether half pace is right. Not carried: its colours darkening, the pad shaking | `feat/g5-last-form` |
| [ ] | G5 costs nothing extra | The same fight, from its entrance to its death; look in `pe_mods.log` at the fight's start | No stutter when it comes in, bites, swallows or dies, and the frame rate is the same as fighting G4. Its scenes add 8 clips from its moves as the fight begins: say how long the fight took to start, against G4's. No import is needed for any of it: its shapes are read from the disc with its model, its clips from its moves | `feat/g5-last-form` |
| [ ] | The lickers' tongues | Re-import RE2, then fight a licker and an evolved licker; stand within about 2 m in front | No tongue shows while it walks or claws. As its tongue attack starts, the tongue stays in for about half a second, then shoots out from its mouth over about half a second and is gone at once; it points out of its mouth, not up or sideways (the joint's quarter turns about x and z, set in the importer). If `pe_mods.log` says its body won't change shape, the tongue stays hidden the whole fight | `feat/shapes-rest` |
| [ ] | Licker tongue is part 22 on its head | The same fight, after the re-import | The tongue moves with the licker's head. If the tongue was already in the lickers' skeleton the importer leaves it, and the tongue may then show all the time: say so | `feat/shapes-rest` |
| [ ] | Adult G breathes and looks about | Fight adult G (G's second form, in the sewers or the lab); stand close in front of it | Its body swells and settles in a slow breath, about once a second, never out of its own shape. Its eye's picture slides a little now and then, as its moves make sounds: up to 3 texels up or down and 15 across, with no seam. If another part of its body slides, the face numbers (part 1: triangles 12, 48, 52 to 60, 63, 146, 147, 154, 158; quads 1, 9, 17 to 26) count its faces another way. Its growing scene (mv08) and its death's swell (die00) aren't carried yet | `feat/shapes-rest` |
| [ ] | The Super Tyrant's heart beats | Fight the Super Tyrant in 7-02; look at its chest | Its chest swells and settles as a heartbeat, about one and a half beats a second, while it lives, and stops when it dies. If its chest never moves, or another part beats, its chest isn't part 5 | `feat/shapes-rest` |
| [ ] | G's second form breathes after its roar | Fight G's second form; let it roar | Before its roar its body is still; through the roar its body fills out and its arm swells, and from then on its body heaves with its breath, its arm trembles and its eye looks about. If its body never moves, the roar isn't move 7 here | `feat/shapes-rest` |
| [ ] | G2's eye blinks when hit, flutters dying | Shoot G's second form, then kill it | Each hit opens its eye wide and shuts it; dying, its eye half opens and flutters while it looks about; once it has fallen, its eye and body stay still. If a part other than its eye opens, its eye isn't part 4 | `feat/shapes-rest` |
| [ ] | G's third form's heart beats | Fight G's third form; look at its chest | Its heart swells and empties about twice a second (a beat every 27 frames) through the fight, not during its entrance. If another part beats, its heart isn't part 2 | `feat/shapes-rest` |
| [ ] | G3's eye follows Aya and blinks when hit | Fight G's third form; walk from one side of it to the other, then shoot it | Its eye drifts up and down and turns toward her side as she crosses; each hit opens and shuts it over about half a second; while it holds her its eye jumps about. If the eye turns away from her, the side is the other way round; if another part opens, its eye isn't part 11 | `feat/shapes-rest` |
| [ ] | G1's eye opens when hit, flutters dying | Fight G's first form (the changed one); shoot it, then kill it | Each hit opens the eye on its arm wide and shuts it again; dying, it half opens and flutters while it looks about. If another part opens, its eye isn't part 4's second shape | `feat/shapes-rest` |
| [ ] | G4's three eyes look about | Fight G's fourth form (upright and on all fours), then kill it | Its three eyes each look somewhere new about once a second, the small one only a little; once it has fallen they settle and stay. If no eye moves or the wrong faces slide, the eye parts (16, 5, 10) or face lists are wrong | `feat/shapes-rest` |
| [ ] | G2 and G3's whole eye slides | Look closely at G's second and third forms' eyes as they look about | The whole eye's picture slides together; no two faces at its edge stay behind (their lists had two faces cut off before this fix) | `feat/shapes-rest` |
| [ ] | G4 jumps | Fight G's fourth form; stay more than about 3 m away in front of it | It crouches, leaps, lands, and rests a few seconds before jumping again; standing at its head as it takes off or falls hurts her (15, then 30), once a jump; its head bite reaches out from the head | old list, "G4 jumps" |
| [ ] | G's embryos join | The G fight that has them | The embryos join the fight | old page, "Fights" |
| [ ] | Adult G backs off | Fight adult G and its young in 3-03 | It walks through its young and strikes, then backs off as RE2's does; the young it gives birth to is as tough as the first one | `1a5a455`; old list, "Aya hit by the Licker, the crows and the adult G" |

## The story and the rooms

The in-game run loaded every room of Leon's scenario with no script instruction skipped. Claire's scenario wasn't
played.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Claire's scenario | Start Claire A from the title and play into the police station, then load a save further on | Her rooms load and play as Leon's did, with her own items and scenes | plugin/README.md, "Not in this build yet" |
| [ ] | Kendo's scene in 1-01 | As Leon, enter 1-01 | The zombies walk in, lunge and grab Kendo; he plays his death held, lined up with the zombie, and ends lying still, with no stretched limbs; the zombies kneel and feed | old list, "Scripted zombies and Kendo's death" |
| [ ] | 1-03 as you come in | Enter 1-03 as Claire | Everything its two 255-step loops set up is there on the first frame | old list, "1-03 plays as in RE2" |
| [ ] | Sherry and the partner follow | As Claire with Sherry, go from 4-10 into 4-0A and walk about; enter 5-01 with either player; watch 2-02, 1-0E and 4-00 | Sherry comes in and follows; the partner isn't at a wrong spot in 5-01; in the scenes nobody waits for good or acts before arriving | old list, same row |
| [ ] | People walking in scenes | Kendo's scene, and any scene where someone backs away | Legs step the way the body moves, and they go to their idle when they stop; backing away is a back step, not a walk played in reverse | old page, "People walking in scenes" |
| [ ] | Heads turn | Scenes where Ada, Ben, Marvin, Annette or a zombie look at someone | The head turns over a few frames, no further than RE2 lets it; parts a scene hides or turns do so | old page, "Head turns and part edits" |
| [ ] | The lift into 6-05 | Ride the lift down into 6-05, walk, fight there, ride it back up | She rides down with the platform and steps off on the walkway, not in the air; the ride up works | old list, same row |
| [ ] | Rooms start with nothing frozen | As Claire, go between 3-09 and 3-0A by the way that asks first, pressing the button again as you answer, then ride 3-0A's lift. Then save while a question is on screen in a room with enemies, and load | Her partner walks onto the lift and it goes to 4-00; after the load the enemies move | old list, same row |
| [ ] | Room questions | Answer No to a "Will you...?" question, then ask again and answer Yes | Its own words with no `@00`, and a list of answers; No leaves things as they were, Yes does it; Back doesn't close it | old list, "Room questions take the answer" |
| [ ] | Computers | Use the door lock computer with and without the Blue Card; in the lab, type a wrong name in the staff registry, then GUEST, and go on to the fingerprint scanner | The registry refuses the wrong name, takes GUEST, then registers the guest and the room goes on | old list, "Computers by their zone" |
| [ ] | Move and damage zones | Walk where RE2 carries or hurts the player, and stay in a hurting spot | A carrying spot moves Aya as RE2 moves Leon; a hurting spot takes life once, shakes the pad, and hurts again only after a short pause. Note the rooms | old list, same row |
| [ ] | Pushing | The ladder in 2-03, the two statues in 1-0C and the crates in 3-06: walk into one, hold on, let go; run into one with the run button (Always run off); walk along its side; push one against a wall. Play Leon and Claire | She squares up, leans in with both hands and pushes in rounds, with a sound and a rumble each round; letting go plays the lean back with its own sound. Running, brushing past or backing into it doesn't move it. The statues' puzzle in 1-0C can be solved | 2026-12-25: the ladder pushed and filmed as Leon, with both kinds of controls and with and without the run button; one of 1-0C's statues moved too. Sound, rumble, the solved puzzle and Claire weren't checked |
| [ ] | Climbing onto a crate or ladder | 2-03 and 3-06: face it and press Cross, walk to its edge, press Cross again there. In 3-06 walk from one crate to the next once the water has lifted them. Stop on top of one, then Continue | She climbs on, stands on its top, can't walk off it, and climbs down on the far side; close tops of one height carry her across; Continue puts her beside it | 2026-12-25: up and down again on the ladder in 2-03, filmed. The water, crossing over and Continue weren't checked |
| [ ] | A crate that falls | Push a crate over the edge in 6-03, and in 3-06 with the water up | It tips over the edge away from her, drops, bounces once and lies square; both puzzles can be solved | 2026-12-25: the fall's look was filmed on the ladder in 2-03, tipped by a test build. Neither room was played |
| [ ] | Stop in the middle of a puzzle scene | In 1-0B use the item its scene takes, and choose Select > Back to Parasite Eve while the scene still holds her; then Continue | She is back before the scene with the item still held, and can do it again | Several scenes take the item first and mark the puzzle solved later (1-0B, 2-1B, 6-15) |
| [ ] | A held Cross after another screen | Hold Cross while leaving the save screen, a menu and a battle, facing something to examine | Nothing happens until Cross is let go and pressed again; walking goes on at once | One rule for every screen (`pe_re_pad.h`) |
| [ ] | Mr. X breaks through the walls | Play a B scenario to where Mr. X comes through the Press Room wall, and to 2-06 | The wall flies apart in its own colours, the pieces are gone about a second later, and the wall stays broken | old list, same row |
| [ ] | Hands through the walls and windows | Walk the 1F police station hallways past the boarded windows; let an arm grab Aya and press buttons | Each arm is out of sight until she comes near, then breaks out with its sound, holds her while the pad shakes, lets go sooner with buttons pressed, then pulls back for good; one at a time | old list, same row |
| [ ] | Zombies climbing in through windows | The 1F hallways and the first street rooms | A climber waits at the window, then climbs in on the room's own move and comes after her; a reacher claws at the window for a few seconds before turning | old list, same row |
| [ ] | Doors a script opens | As Claire, Testing > Stage 5, Room 3, Go to that room; Go to the next event zone and press Cross until she leaves | The door plays, then 5-08 with its zombies; a fight there starts and ends | old list, same row |
| [ ] | Fades, flashes and shakes | Story scenes that fade, flash white or red, or shake the room; leave a room mid-fade | Fades are smooth; flashes clear by themselves; the picture and its foreground shake together and come back; no tint is left on the next room or on PE | old page, "Fades" and "Shake" |
| [ ] | Wavy and sliding lines, and background scrolls | Scenes that ripple or slide the screen, and a lift or long corridor shot that slides the background | The picture and its foreground move together, with no gaps or tears once it ends | old page, "Wavy and sliding lines" and "Not expected to show yet" |
| [ ] | HD items, overlays and scrolling backgrounds | With an HD pack installed: open the status/item box menus, read a file, trigger a full-screen overlay picture, and ride a scrolling lift/corridor | Item icons, file pages/covers, overlay pictures, and the lower room background during a vertical scroll all render in HD, falling back cleanly when a pack lacks a file | `feat/hd-items-overlays-scroll` |
| [ ] | Shadows, effects and the mirror | Rooms with actor shadows, 3D sprite effects (sparks, smoke), effects on the player's hand or head, and a mirror | Shadows follow the actors and clear on leaving; effects show where the scene puts them, at a sensible size, and end; an effect on her hand follows her hand; Aya and those near her show dimmed in the mirror | old page, sections on shadows, 3D sprites, effects on Aya's body and the mirror |
| [ ] | Effects in place | Look at the panel lamps in 4-0A and 6-0A, the window breaking in 1-01, then shoot a licker, a crow and a G young | Lamps sit in their housings; glass falls; blood comes from the body and the aim marker is on it | old list, "Effects in place" |
| [ ] | Scene objects, water and changing props | The sewers, a room with a flashing panel, and the rooms from "Rooms to play first" | Props the scripts place show in place, lit like the room, only from the cameras that should see them; see-through ones are see-through; a prop that changes looks steps through them as in RE2; wading breaks the water around Aya, the partner and enemies | old list, "Scene objects, water and changing props" |
| [ ] | Room lights on everyone but Aya | Walk between camera cuts and through lit and dark parts of a room, with people and enemies about; then Stop | RE2's people, enemies and objects take each camera's light and the scripts' light changes; PE's own lighting is back after Stop. Aya still takes PE's lights ([PLAN.md](PLAN.md)) | `2ba58ea`; old page, "Room lights per camera" |
| [ ] | The pad in scenes | Scenes that rumbled on the PlayStation | Short bumps and longer ramps rumble the pad, and stop when the scene ends, on leaving the room and after Stop | old page, "Controller vibration" |
| [ ] | Healing and poison | A scene that restores the player; poison from a fight | The scene fills Aya's life and clears poison; poison from a fight is gone once it ends | old page, "Healing and poison" |
| [ ] | Aya's size | Start from a new game and stand beside a zombie; then Stop | She is as tall as the zombie in the field and in the fight and walks at her usual pace; after Stop she is her own size in PE's room | old list, same row |

## Walking and controls

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Walking through camera cuts | In the main hall and the 1F hallways, walk and run across each cut with the stick and with the buttons, then steer round corners just after a cut | She keeps going the way she was through every cut; she never turns round on her own; letting go and pressing again walks by the new picture | old list, same row |
| [ ] | Tank controls | Turn on Tank controls; walk, run, step back and turn on the spot with the buttons and with the stick, across cuts; once badly hurt | Up walks the way she faces, left and right turn her, down steps back slower than a walk; a full turn takes a little under 2 seconds, slower when badly hurt; off gives the screen-relative walk back | old list, same row |
| [ ] | Ask before taking, and Button prompts | Turn on Ask before taking; answer No at an item, then Yes; try a locked drawer with a Small Key, and an item a scene gives. Turn off Button prompts. Restart the game | No leaves the item, Yes takes it once; the scene's item comes without a question; no prompt with the option off; both are kept after the restart | old list, same row |

## Sound

The in-game run heard room music change from room to room, only as a recording's levels. Not heard: dialogue and
door sounds.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Dialogue | Play scenes with voices in Leon A and Claire A | Each line is heard once, in step with its subtitle, at a level that matches the room | plugin/README.md, "Not in this build yet"; `fbf6179` |
| [ ] | Doors | Go through each kind of door (wooden, double, metal, shutters, stairs, ladders); then turn on Skip doors | The door scene plays with its opening and closing sounds, fills the screen about as in RE2, is lit, and keeps RE2's timing; Skip doors goes to black and into the next room within half a second, with no door sound; Aya comes in at the right place either way. Note any `door: no scene for` or `Door model N: no` line | `fbf6179`; old page, "Doors" |
| [ ] | No burst at a sound's end | Doors, footsteps and a looping room sound (rain, machinery) | No click or buzz at the end of any sound | `b1443d8` (the decoder now stops at a sound's end marker) |
| [ ] | Footsteps by floor | Walk and run across concrete, puddles, metal grates and stairs | Each floor plays its own step, a different one running | old page, "Footstep sounds by floor" |
| [ ] | Sound turned down in scenes | Scenes that turn the effects down | They dip and come back | old page, "Weapon change and effects volume" |

## Menus, the map and files

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Item icons | Open the status screen, Combine, the item box, a locked door's key picker and the battle recovery list | Each item has its own picture, two-slot guns a wide one | old list, "Item icons in the menus" |
| [ ] | The map | Open the Map tab in several rooms, before and after finding a map; Up and Down on floors, X for the room list; pick up a map; load an older save | RE2's own map: this room red with an arrow where she stands and faces, visited rooms blue, the rest outlined once the map is found; picking up a map opens it; an old save's rooms are still blue | old list, "The map picture"; old page, "Map screen" |
| [ ] | Locked doors and keys on the map | Find the police station's map, try a door that needs a key you don't have, open the Map tab, save and load, then unlock it | A bar on each key-locked door; the key's name beside the door you tried, still there after loading; both gone once unlocked | old list, "Locked doors on the map" and "Keys on the map" |
| [ ] | Items left | Turn on Items left; take some items in a room, leave some, look at the map | "2 items still here" where the prompt goes, gone after the last; rooms with items left are orange on the map. Note any room that counts an item nobody can get | old list, same row |
| [ ] | Reading files | Pick up a file with all eight slots full; read it in the Files tab with Left, Right, X and O; on Easy, read the hint file now and after a few rooms | The file uses no slot; its cover and text as in RE2; only files you have are listed; the hint file grows | old list, "Reading files" |
| [ ] | Saving and loading | Save at a typewriter with an Ink Ribbon, quit to the title, Continue, load | The title reads "LEON A - <room>"; the save takes a ribbon; the load puts Aya in the right room with her items and each gun's own ammo | old list, rows on T0-22 |

## Inventory and the shop

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | The Side Pack | On Leon's disc pick the Side Pack, fill the case, save, load, fill it again | The case takes a 9th and 10th item and still holds 10 after loading; the Machine Gun keeps 8 | old list, same row |
| [ ] | Herbs and spray | Take a few hits, then use a First Aid Spray, a Green Herb and a Green+Red mix; try a Red Herb alone and Handgun Parts | Spray and Green+Red heal fully, Green a quarter of her life; Red alone and the parts can't be used | old list, same row |
| [ ] | Ammo carry cap | Classic RE2: pick up handgun bullets to near 250, then one more; come back with fewer. RPG Balanced: cap 500 | Over the cap the bullets stay on the floor with "Can't carry any more"; with fewer, they are taken | old list, same row |
| [ ] | Assist | F1 > Play imported games > Assist: play a fight, a boss and an ammo pickup on Off, Easier and Very easy, and change it during a game; on Very easy, the escape's countdown | Enemies fall sooner and hurt less at each step, pickups hold more, and nothing else changes; on Very easy the clock runs at half speed and stops in fights | New: one zombie fight checked at each level, 2026-12-24 |
| [ ] | The baton | New game on each preset: open the equip screen and the item menu, fill the bag, try to drop and store the baton, fight a zombie with it, save, load, Stop. Then load a save with a full bag and start | One baton, Attack 22 on Classic and RPG Balanced, 18 on Survival Hard; it doesn't count in the bag; it can't be dropped or stored; it's there after a load; Aya's PE bag has none after Stop; a full bag isn't pushed out | old list, "Baton in its own slot" and "Baton with a full bag" |
| [ ] | The BP screen | Open PE's Bonus Point screen on each preset; buy and take back a point of a gun's Attack, the baton's, a gun's Range or Bullets, and Item Capacity; buy Item Capacity until it stops | RPG Balanced: 100 BP a gun point, 50 a baton point, 100 the rest; Survival Hard 150, 75, 150; a point back returns its cost; Item Capacity stops at a bag of 20 (RPG) or 16 (Hard). Classic: every step refused and kills pay no BP | old list, rows on the BP screen, Classic and Item Capacity |
| [ ] | BP per kill | On RPG Balanced kill a zombie, a dog and a licker, checking BP after each; play the first stage, then the whole of Leon A, noting BP at each stage's end | Each kill pays once, and PE's own reward adds no BP of its own. Note what each kind really pays and the totals: the prices are guesses (zombie 12, dog 15, licker 40; about 4,750 for a full RPG clear) until this row is done | old list, "BP per kill", "How much BP RE2 kills pay" and "Rough BP over a real run" |
| [ ] | Enemy life cut and the level band | RPG Balanced and Survival Hard: a lone zombie in stage 1 and a licker later, with the same gun; then a level-7 Aya in stage 3 and a level-16 one | A few percent fewer shots (life 0.94 in stage 1 down to 0.81 from stage 6); at level 7 the log says `band: ... enemy HP x0.75` (Hard x0.85), at 16 no band line; Classic unchanged and no band line | old list, "Enemy HP cut" and "Level band" |
| [ ] | The rare bullet drop | Carry only the handgun and kill about 60 on RPG Balanced, then on Survival Hard and Classic; then carry only the shotgun; then fill handgun bullets to the cap | About 2 drops on RPG, 1 on Hard, none on Classic, each "Found Handgun Bullets xN" with N 4 to 8; with only the shotgun, no handgun bullets drop; at the cap the log says `refused` | old list, both drop rows |
| [ ] | No PE rewards, no Requisition | 5 fights on RPG Balanced with PE's Rewards and Economy mods on; look under F1 > Economy; then 5 fights in a normal PE game | During RE-Play no Junk, Tool or booster after a win and no Requisition page; in PE both are back. Needs PE #422 | old list, two rows |
| [ ] | Leon's handgun in the first box | New game as Leon on Normal, Easy and Arrange, and as Claire | Leon's handgun is in the box with 18 loaded (Claire's with 13), once, also on Arrange; Aya still holds her own | old list, same row |
| [ ] | Gun parts | Combine each of the three parts with its gun, both ways; as Claire try the Handgun Parts on her handgun; fire 3 from the Custom Handgun, save, quit and load | Each says "Made the Custom ..."; the custom gun is full (18, 8, 7) and takes fewer shots than the plain one; the wrong gun says "Those can't be combined."; the custom handgun comes back with 15 | old list, three rows on parts |
| [ ] | Where Leon's gun parts lie | On Leon's disc, note the room and story point where each part is picked up | The design sim guessed stages 2, 4 and 6. If they differ, note them, so the sim can be put right | old list, same row |

## Weapons

The in-game run fired the grenade launcher with each round, the Sparkshot, both shotguns, the Custom Magnum, the
Rocket Launcher and the Flamethrower into six zombies, and each gun used its own ammo.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | RE2's weapon in Aya's hand | With the RE2 weapon models imported, carry an RE2 gun in the field; load each launcher round (Testing > Load the next rounds); take a scene that hands her a weapon and one that empties her hand; turn RE2's knife on and off; switch to a PE weapon; Stop | The gun is RE2's, in her grip, pointing where she aims, about life size; the launcher's model follows its rounds; the scene's weapon shows until she picks another, and an empty hand shows nothing in the field; the knife shows only with the switch on; a PE weapon or Stop brings her own look back; in a fight she shows the gun she fires. Needs PE #423 | old list, "RE2 knife and weapon models"; old page, "Weapon change" |
| [ ] | Area guns past more than one foe | Fire the close shotgun, a grenade and the Sparkshot into a group | Up to two more foes are hit on the aimed hit; the Super Tyrant isn't, while it waits for the launcher. Needs PE #415 | `c9bf07e`, `e98c5d3` |
| [ ] | Guns and walls | In a room with a low wall or a counter and a wall with a doorway, stand so a second zombie is behind the wall and a third in the open, and fire the shotgun and the Custom Magnum at the first; then fire a grenade past the edge of a wall | The zombie behind the wall isn't hit by the extra hits, the open one is; a grenade pellet that meets the wall bursts there, not past it; the log's `others` names only the open foes | `feat/gun-reach` |
| [ ] | Guns and heights | A foe up on stairs or a raised floor, well above or below Aya (a licker on a ledge, a zombie at the top of the stairs), and one level with her; fire the shotgun and a grenade at the level one | The foe more than 3000 above her feet, or 2000 below, isn't caught by the shotgun's extra hits; a burst on the floor doesn't reach one high above it. RE-Play aims from her body's middle, not her neck as RE2 does: note any wall the line misses or catches wrongly | `feat/gun-reach` |
| [ ] | A flame round's fire | Fire a flame round at the floor near zombies | The fire stays where it lands and hurts what walks in it | `ce900dc` |
| [ ] | The Flamethrower's own shot | With the game built from the kit in `plugin/tools/pe_kit_checkout.sh`, fire the Flamethrower at a zombie, then a few rounds of another gun | Only RE2's flames and their sounds show: no machine gun flash, no gunfire, no bullet sparks on the zombie; the other gun still flashes, sounds and sparks. The log says once "the game's shot is hidden for this gun". Note any sound of the machine gun left (the game may play one from Aya's firing move as well) | `feat/flame-shot` |

## HD packs

The tools are in [tools/hd](../../tools/hd/README.md), the format in [HD_PACKS.md](HD_PACKS.md). Use only a pack you
own; nothing from it goes in the repository.

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | HD room pictures show | Write the originals with `re-hd-originals`, map a pack with `tools/hd/hd.py`, put it in `hd-packs`, run at internal resolution 2x or more | Those rooms are sharp, the rest as before; F1 > Mods > Play imported games > HD pictures names the pack | `be37e31`, `ac10993` |
| [ ] | They line up | In an HD room walk Aya behind the foreground, set off a shake, start a battle | The foreground covers her at the same edges, no seam in the middle, the battle backdrop is HD too; a scrolling picture shows the original | old list, same row |
| [ ] | The originals show where they should | The same pack at 1x; a picture of the wrong size; the pack folder renamed | Originals each time, with the reason on the menu page or in the log, and no errors | old list, same row |
| [ ] | An HD mod made for another program | Map one you own with `tools/hd` | The review page matches most rooms; in the game the matched rooms are HD | old list, "Another program's HD mod mapped" |

## Story packs

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Barry as Kendo | Import RE1 and RE2; copy `plugin/docs/re_story_example/barry_at_kendos` into `re_story`; enter 1-01; then turn Story packs off and Start again | Barry stands where Kendo did; Kendo's lines are silent with a subtitle, Leon's are heard; the scene waits as before; off, it plays as RE2. Subtitles need PE #425 | old list, "Story packs: RE1's Barry as Kendo"; `b83691a` |
| [ ] | A note in new words | With that pack, read the Memo to Leon in Files, then with Story packs off | It is Barry's Memo, two pages; off, the original | old list, same row |
| [ ] | Your own recording | Put a WAV in the pack as `hold_it.wav`, set `play = hold_it.wav` under `[voice both/1/0]`, Read story packs again, enter 1-01; then rename the file and read again | Your recording plays with the subtitle and the scene waits for it; with it gone, Kendo's own voice and one mistake counted | old list, same row |
| [ ] | Switching mid-scene, and the menu page | Turn Story packs off and on in the gun shop scene; on Your story packs, Open the packs folder, Write the lists of names, Check the packs, Use this pack off and on | Kendo and Barry swap at once in the same pose; the folder opens; the lists appear; the check finds no mistakes; rows aren't cut off | old list, two rows |
| [ ] | The guide | Make a pack from [RE_STORY_GUIDE.md](RE_STORY_GUIDE.md), better still have someone new to it do it | It works without help. Note every place where you had to guess | old list, same row |

## Other systems

| Done | Check | Run or do | Looks right when | From |
| --- | --- | --- | --- | --- |
| [ ] | Windows | Build the game with the kit and take `re_play.dll` from CI; install it with the add-on; play a few rooms and a fight | The plugin loads (`pe_mods.log` says so), and rooms, a fight, music and a save work as on Linux | plugin/README.md, "Not in this build yet" |
| [ ] | macOS | The same with `re_play.dylib` | The same | plugin/README.md, "Not in this build yet" |
| [ ] | The audits on your store | After scanning both discs: `<plugin build>/tests/pe-re-audio-audit <import store> re2`, then `python3 plugin/tools/audit/re_play_animation_audit.py --build-dir <plugin build> --catalog <import store>` | The sound audit prints its counts and ends clean as it did on 2026-12-22 (the end bursts were fixed in `b1443d8`); the animation audit's high rows are the ones the old run explained. This layout's import has no rider seats, so G's arms get no seat rows | `feat/sims`: the audits brought over |
| [ ] | The RE2 trace diff | Record Leon A with the route test and compare with the RE2 port, as [RE_PLAY_RE2_TRACE.md](RE_PLAY_RE2_TRACE.md) says | Exit code 0: every difference has a known reason | `feat/sims`: the trace diff brought over |

## Dropped from the old list

The old list's 97 rows and its in-game checklists, by what became of each. "Rewritten" rows are in the tables above,
sometimes several in one.

| Old row or section | What became of it | Why |
| --- | --- | --- |
| Sound audit (T0-4) | Dropped | Done on 2026-12-22. The end bursts it found are fixed here in `b1443d8`, and `re-audio` checks that without a disc. The tool is back as `pe-re-audio-audit` (plugin/tools/audit), with a row under Other systems |
| RE2 tables found in the player's program | In "The disc tests pass here" | Done on 2026-12-22; `re-session` checks it with a disc |
| Every room's scripts run until they yield (T0-6) | Dropped | Done on 2026-12-22, and the in-game run loaded every Leon room with no script instruction skipped |
| Every skipped command named (T0-18); the Scripts line | In "The disc tests pass here" | Done on 2026-12-22, and seen in the game as above |
| Story route and session test go on past messages | In "The disc tests pass here" | Done on 2026-12-22 |
| Attack-clip audits after T0-1, T0-2 and T0-8 | Dropped | Done on 2026-12-22. The audit is back in plugin/tools/audit, with a row under Other systems |
| Battle texture map (T0-7); every mod's texture memory writes; custom font with a glyph cache (T0-12) | Dropped | The release of the game has no `game_vram` service, so the plugin's claims go nowhere and nothing logs a map. Whether to offer the ledger to the game is in [PLAN.md](PLAN.md) |
| Frame cost in heavy rooms; scripted run's frame cost (T0-5) | Dropped | Done on 2026-12-22. The release keeps no frame cost log (`plugin/shim/re_plugin_misc.c`); `re-route` keeps its own meter |
| Aya behind and in front of the foreground (T0-7) | Dropped | Done on 2026-12-22, standing and moving, in battle and in the field |
| G's arms on G in the train fight (T0-8) | Dropped | Seen in the game: G's last form with its arms in 7-04 |
| G's arms not matched yet (T0-8) | Moved to [PLAN.md](PLAN.md) | It was a list of known differences, not a check |
| G's blows on an old pack (T1-2) | Dropped | The plugin needs the add-on of its own version and the discs scanned again with it, so an old pack isn't a case any more |
| Boss kills on Aya: the Alligator, Mr. X and the Tyrant | Dropped | Seen in the game. G's kills are kept |
| Grabs, leaps and finishers: "each lands" | Rewritten | Seen in the game that every kind lands its blows; the timing, Aya's clips and the feel are kept |
| The game still builds on Windows and on a Mac (T0-14) | Rewritten as "Windows" and "macOS" | That was the game's own build. The plugin builds for all three in this repository's CI; what's left is a run in the game |
| One-click RE-Play packages (T2-8) | Moved to [PLAN.md](PLAN.md) | It was the old branch's workflow. This repository has its own `release` workflow, which needs no disc, only a tag |
| RE2 plays as before after the game pack change (T0-22) and its follow-up | Rewritten as "Saving and loading", "Leon's handgun", "Claire's scenario" and "Doors" | Most of it was seen in the game (rooms, music, guns, ammo, fights); what wasn't is in those rows |
| Rooms start with nothing frozen; the lift; Aya's size; Stop then Continue | Rewritten | Not seen in the game. Stop then Continue was done on the old branch, and is kept because the plugin's session handling is new |
| Map screen (the text list) | Rewritten into "The map" | The text list was replaced by RE2's own map picture |
| Room lights per camera | Rewritten as "Room lights on everyone but Aya" | Aya takes PE's lights for now, as plugin/README.md says |
| Every other open row and section | Rewritten | Not seen in the game yet |
