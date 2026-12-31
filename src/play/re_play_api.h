#ifndef RE_PLAY_API_H
#define RE_PLAY_API_H
/* The "re_play" service v1 and its events: what the RE play mod (pe_re_play) tells other mods
 * about an imported game being played. Game-neutral, so an encounter mod for any host game
 * includes this header and nothing of the RE play mod's or the host game's. (Moved out of
 * pe_services.h; same names, layout and version.)
 *
 * The runtime only reports where the room's scripts put enemies; an encounter policy (another mod)
 * decides what happens: placement battles, random encounters, nothing. Events (pe_event_id):
 *   "re_play.room"     (const PeReRoomEvent *) the player came into a room (a door, a jump, a
 *                      loaded save), with the enemies its scripts placed. Door arrivals are
 *                      published after the transition completes.
 *   "re_play.enemies"  (const PeReRoomEvent *) the current placement list after an addition,
 *                      removal or replacement. An empty list clears the previous placements.
 * Positions are the source game's room units (x, z on the floor, y down, 1,800 a floor). A placed
 * enemy's killed flag is the game's own: report a defeat with defeated() and the room's scripts stop
 * placing it, as after a kill in the source game (RE2: Enemy_flg, Enemy_flg2 from stage 4). */
#include <stddef.h>
#include <stdint.h>

struct PeReDieWorld;
struct PeReDieStep;

#define RE_PLAY_SERVICE "re_play"
#define RE_PLAY_SERVICE_VERSION 1
#define RE_PLAY_EVENT_ROOM "re_play.room"
#define RE_PLAY_EVENT_ENEMIES "re_play.enemies"

#define PE_RE_BATTLE_MAX_FOES 7 /* Current shared roster limit. A game may choose fewer. */

typedef struct PeReEnemyPlacement {
    uint8_t slot;                  /* the game's enemy slot (Em_no) */
    uint8_t kind;                  /* the game's id (RE2: 0x10-0x3F creatures; 0x40 and up are people) */
    uint16_t behaviour;            /* its Type word: pose and AI variant */
    uint8_t floor, sound, model;
    uint8_t killed_flag;           /* 0xFF: none (always placed) */
    int16_t x, y, z, dir;          /* dir 0..4095 */
    int16_t motion, ctr;
} PeReEnemyPlacement;

typedef struct PeReRoomEvent {
    uint32_t struct_size;
    const char *game;              /* "re2" */
    uint32_t stage, room;          /* stage 0 = stage 1 */
    int fresh;                     /* 1: came in; 0: the placement list changed */
    int count;
    const PeReEnemyPlacement *enemies;
} PeReRoomEvent;

enum { PE_RE_BOSS_WAIT = -1, PE_RE_BOSS_STANDARD, PE_RE_BOSS_CANISTER, PE_RE_BOSS_LAUNCHER,
       PE_RE_BOSS_WEARS_DOWN };      /* it isn't beaten by this fight: worn down, its room goes on with it */
enum { PE_RE_WEAPON_DEFAULT, PE_RE_WEAPON_CLOSE_SHOTGUN, PE_RE_WEAPON_GRENADE_SPLASH, PE_RE_WEAPON_SPARK_BEAM,
       PE_RE_WEAPON_PIERCING, PE_RE_WEAPON_ROCKET, PE_RE_WEAPON_FLAMES };

/* Native combat reports source-room slots, independent of the host's actor IDs.
 * A loss with no defeated slots needs only resume_after_battle(). */
/* An enemy's blow that landed in the room: the game's number for the move, what it takes of her life and the least it
 * leaves her (its own scale), how the enemy moved as it landed (up from her floor, ahead and up a frame), and whether
 * it poisons her */
typedef struct PeReFieldBlow { int move, damage, floor, up, ahead, rising, poison; } PeReFieldBlow;

/* A foe in a fight, as the player's partner sees it: its place in room units (the runtime's own), dead, down, one that
 * lives on the floor and is there, not to be hurt just now, the player's own target; the way it faces (the game's turn), and its body's half width */
typedef struct PeRePartnerFoe { double x, y, z, width; int dir, dead, lies, floored, safe, players; } PeRePartnerFoe;
/* And the partner as that foe has her: where she is in the fight, the way she faces (the game's turn: 0 +x, 4096), her
 * life of 200, whether a blow would land on her now, and whether it goes for her rather than the player. `hit`: what a
 * shot of hers has just taken of its life in the game's own scale (0 none), `column` how far off she was (0 near, 2 far). */
typedef struct PeRePartner { double x, z; int facing, life, open, wanted, hit, column; } PeRePartner;
enum { PE_RE_PARTNER_PUSHED = 1, PE_RE_PARTNER_SPARED = 2 };

typedef struct PeReBattleResult {
    const char *game;
    uint32_t stage, room;
    uint16_t defeated_slots;
    uint16_t canister_slots;  /* subset of defeated_slots with an authored canister finish */
} PeReBattleResult;

/* How the player stands in a battle (battle_player_state): free, held by an enemy, just let go, killed
 * while held, killed any other way, or struck by a blow she lives through (knocked about, knocked down,
 * thrown: the game's rules say which). */
enum { PE_RE_PLAYER_FREE, PE_RE_PLAYER_HELD, PE_RE_PLAYER_LET_GO, PE_RE_PLAYER_DIED_HELD, PE_RE_PLAYER_DIED,
       PE_RE_PLAYER_STRUCK };

/* Blows that aren't a move of the enemy's (PeRePlayerState.blow): thrown the length of the room, and struck
 * again while she reels, both by G's arm */
enum { PE_RE_BLOW_THROWN = 0x47, PE_RE_BLOW_AGAIN = 0x57 };
/* A damage zone's hit in the field, not a battle's (no foe): PE_RE_BLOW_ZONE + the zone's own kind of hit (RE2:
 * Sce_Damage's Routine_1, 0 to 5) */
enum { PE_RE_BLOW_ZONE = 0x200 };

typedef struct PeRePlayerState {
    uint32_t struct_size;
    int state;                     /* PE_RE_PLAYER_* */
    int foe_slot;                  /* the room slot of the enemy holding (or killing) the player, -1: none */
    int behind;                    /* 1: held from behind */
    unsigned frames;               /* the battle's frames since this state began (the game's own frames) */
    /* Later fields; a reader checks struct_size before reading them. */
    int blow;                      /* the enemy's own move for the blow that struck or killed her, -1: not known */
    unsigned hits;                 /* blows landed on her in this battle so far (bites in a hold too) */
    int life;                      /* her life now, in thousandths of her most */
    unsigned presses;              /* frames since this state began on which she pressed a struggle key */
    int wall;                      /* 1: a wall stopped her short on her last slide (battle_player_slide) */
} PeRePlayerState;

typedef struct PeRePlayApi {
    uint32_t struct_size;
    /* The reported room and its placements (valid until the next frame); 0, or -1 if unavailable. */
    int (*room)(PeReRoomEvent *out);
    /* Set a currently placed enemy's killed flag. The next room update reflects the defeat.
     * 0 on success, or -1 if the room or flag is unavailable or the flag is 0xFF. */
    int (*defeated)(uint8_t killed_flag);
    /* Optional in v1. Pause the imported room for a native battle trip. Returns 1 when
     * paused, 0 with no running imported room, or -1 if the room is busy. */
    int (*pause_for_battle)(void);
    /* Release the pause. The imported room returns on the next free field frame. */
    void (*resume_after_battle)(void);
    /* Optional in v1 (check struct_size). A currently placed enemy beaten, by its slot: its killed
     * flag is set if it has one, and the room's scripts see it die (a boss with no killed flag whose
     * death moves the story on). 0, or -1 if no placed enemy has that slot. */
    int (*defeated_slot)(uint8_t slot);
    /* Optional in v1. Preferred archive suffix for the current room's enemy assets.
     * NULL keeps the catalogue's default. The returned string is static. */
    const char *(*enemy_archive)(void);
    /* Optional: animation assigned to this enemy slot by the current room. */
    int (*enemy_room_move)(unsigned slot, char *asset, size_t size);
    /* Optional: current player position when the imported room can start a fight. */
    int (*encounter_position)(double *x, double *z, int *floor);
    /* Optional: check whether a straight approach crosses room collision. */
    int (*encounter_reachable)(double x, double z, double target_x, double target_z);
    /* Optional: the slot released by a story scene, or -1 when none is ready. */
    int (*encounter_boss)(void);
    /* Optional: prepare the authored setup after encounter_boss identifies a ready slot. */
    int (*prepare_boss)(uint8_t slot);
    int (*defeated_by_canister)(uint8_t slot);
    /* Optional: advance field enemies once before checking for an automatic encounter.
     * Updates the current room snapshot in place. */
    void (*advance_enemies)(double x, double z, int floor);
    /* Optional. Apply to a reported room after resuming. Returns the number applied,
     * 0 while the room is unavailable, or -1 for a mismatch or empty result. */
    int (*apply_battle_result)(const PeReBattleResult *result);
    /* Optional. The imported room's units per PE field unit, as the host draws it (a battle in
     * front of the room places its enemies where they stood: PE offset = room offset / this);
     * 0 while no room is up. */
    double (*units_per_pe_unit)(void);
    /* Optional. Whether a placed enemy is in the current camera's picture (an encounter takes in
     * every enemy the player can see); -1 when the host can't tell. */
    int (*in_view)(const PeReEnemyPlacement *enemy);
    /* Optional. The room's bounds in room units, from its colliders (a battle fought off the host
     * room's map has to fit them: docs/RE_PLAY_BATTLES.md, D14). 0, or -1 while no room is up. */
    int (*room_extent)(double *x0, double *z0, double *x1, double *z1);
    /* Retired: always 0. The room's textures and a battle's enemy packs are both in texture memory now
     * (pe_tex_api.h), so neither can overwrite the other (G2). Kept for the layout. */
    int (*vram_reserved)(int *out, int max);
    /* Optional: the battle director (docs/RE_PLAY_BATTLES.md, layer 2), owned by RE play. The
     * adapter drives it; RE play steps its grace in the field. Slots are the room's enemy slots. */
    int (*battle_begin)(uint8_t lead_slot, uint8_t *slots, int max);         /* first roster; count, or -1 */
    int (*battle_step)(double aya_x, double aya_z, int time_runs, PeReEnemyPlacement *joins, int max);  /* new joiners */
    void (*battle_foe_moved)(uint8_t slot, double x, double z);              /* room units */
    void (*battle_foe_died)(uint8_t slot);
    void (*battle_end)(int escaped);
    int (*battle_target_order)(uint8_t *slots, int max);                    /* on screen first, nearest first */
    int (*battle_encounter_allowed_for)(uint8_t slot);                      /* 0 while its grace runs (D18) */
    void (*battle_settings)(double grace_seconds, double grace_distance, int halve_on_repeat);
    /* host <-> room positions through the battle backdrop's own mapping (0, or -1 with no battle) */
    int (*battle_point)(int to_room, double x, double z, double *out_x, double *out_z);
    /* a mark in the battle at a host position (D10's off-screen target, D19's joining cue); kind 0 clears */
    void (*battle_mark)(int id, int kind, double x, double z);
    /* how far room enemy `slot` walks in a frame while it pursues, in room units (0: it doesn't): a
     * battle moves it at the same pace as the field does */
    double (*enemy_walk_speed)(uint8_t slot);
    /* Optional. How many imported games have started (New Game in RE play, not Continue) since the
     * game launched: other mods can set Aya up for a new one. */
    unsigned (*games_started)(void);
    /* Optional. The id of the imported game being played ("re2"), battles and scenes included, or
     * NULL when none is. */
    const char *(*playing_game)(void);
    /* Host equipment record; the return value is the imported weapon's built-in behavior. */
    int (*weapon_role)(const void *weapon);
    /* Placement kind while the field is paused for battle, or -1 if absent. */
    int (*battle_foe_kind)(uint8_t slot);
    /* Optional. An electric bolt drawn over the battle from one host-unit floor point to another, for
     * `frames` frames (the Sparkshot). */
    void (*battle_bolt)(double x0, double z0, double x1, double z1, int frames);
    /* Optional. The share of its imported life, in percent, that the foe from room slot `slot` starts
     * a battle with: RE2's Easy lowers most enemies' life (100 otherwise). */
    int (*battle_foe_life_percent)(uint8_t slot);
    /* Optional. One of the imported game's own effects started in the room's effect pool during a
     * battle, as its enemies start them (RE2's Esp_call: `bit` its id, type and zoom, `dir` its turn,
     * 0 facing +x): at host position x, z and `up` room units above the player's floor. The pool runs
     * and is drawn over the battle while the battle runs. 0, or -1 (no battle, or no free slot). */
    int (*battle_effect)(double x, double z, double up, uint32_t bit, int dir);
    /* Optional. The imported game's own item number for an equipment record that stands for one of its
     * weapons (RE2's weapon numbers: 2 the handgun, 7 the shotgun, 9 the launcher), 0 for any other. */
    int (*weapon_item)(const void *weapon);
    /* Optional. The battle tells how the player stands each frame (PeRePlayerState), so the imported game
     * can show her in its own clips for it (RE2: a zombie's hold, the struggle, the death while held, and
     * Leon's or Claire's own death). 1 while the game shows one: the battle then leaves her pose to it
     * and faces her as the hold has her; 0 when it has none for this state (the host's own pose stays).
     * A battle sends PE_RE_PLAYER_FREE once she is free again, and at its end. While it shows her struck
     * (knocked about or down) the battle keeps her where she is and sends PE_RE_PLAYER_FREE once it
     * answers 0. The game also starts its own sounds, blood and pad shakes for what happens to her
     * (a hold taking her, each bite, a blow striking her), with or without a clip. */
    int (*battle_player_state)(const PeRePlayerState *state);
    /* Optional. Notify the director of a failed actor handoff or a loud shot in room units. */
    void (*battle_reject)(uint8_t slot);
    void (*battle_noise)(double x, double z);
    /* Optional. Qualified nearby placements on the last running field tick. */
    uint32_t (*field_ready)(void);
    unsigned (*battle_attack_gap)(void);
    /* Optional synchronous actor transfer. Reserve immediately after allocation,
     * confirm only after spawn, or call battle_reject on failure. */
    void (*battle_handoff)(uint8_t slot, int ready);
    /* Optional. Scale an imported enemy's HP and EXP for the active combat tuning preset
     * (per-game, per-stage, boss vs regular). Output pointers may be NULL. */
    void (*battle_foe_tuning)(uint8_t slot, int base_hp, int base_exp, int *out_hp, int *out_exp);
    /* Optional. Evaluate auto-aim headshot % and zombie decapitation for a weapon hit.
     * Returns adjusted damage (unchanged if no headshot). */
    int (*battle_headshot)(uint8_t slot, int weapon_class, int cur_hp, int max_hp,
                           int base_damage, int *out_headshot, int *out_decap);
    /* Optional. The session being played, 0 when none: a new number each time one starts (a new game,
     * Continue, the last room). A battle belongs to the session it began in; once this changes, the
     * battle's calls are ignored and its result (pe_trip_report) isn't applied to the new session. */
    unsigned (*session_id)(void);
    /* Optional. A flame round's burst in the battle, as battle_effect starts one: its flames fly out along
     * `dir`, burn on the floor and are drawn there. `burns` is asked each frame of each flame hot enough:
     * whether it burns a foe within `reach` room units of it (ahead, behind and to each side of `dir`, the
     * foe's own width more), at that host place `up` room units above the player's floor; it hurts that foe
     * itself. 0, or -1. */
    int (*battle_fire)(double x, double z, double up, int dir,
                       int (*burns)(double x, double z, double up, int dir, int reach));
    /* Optional. One frame of the Flamethrower's burst in the battle, `frame` from 1: its flames start at
     * that nozzle, fly out along `dir` climbing by `rise` (its sine, in 4096ths), and are drawn there, with
     * its sounds. `burns` is asked each frame of each flame in flight whether it burns a foe there, as
     * battle_fire's is; that flame then ends. 0, or -1. */
    int (*battle_flames)(int frame, double x, double z, double up, int dir, int rise,
                         int (*burns)(double x, double z, double up, int dir));
    /* Optional. One frame of a battle for the game's escape clock (RE2's), which it takes `half_frames` of:
     * 2 a whole frame, 1 half of one, 0 none (it is still shown). It never runs out in a battle. */
    void (*battle_clock)(int half_frames);
    /* How fast the room's enemies outside the fight walk while its clock runs, in percent of their field
     * pace: 100 as before the fight (the default), 0 they stand still. */
    void (*battle_outside_pace)(int percent);
    /* Optional. Whether the held room's walls stop a shot from one host place to another, each `up` room
     * units above the player's floor, by the game's own line test with heights (a wall in the plan that the
     * line passes over or under lets it by). 1 stopped, 0 clear, -1 unknown (no battle or no walls). */
    int (*battle_shot_blocked)(double x0, double z0, double up0, double x1, double z1, double up1);
    /* Optional. Whether a round in flight at that host place is inside a wall it bursts in, by the game's
     * own test (widened by `radius` room units). 1 inside, 0 not, -1 unknown. */
    int (*battle_round_inside)(double x, double z, double up, int radius);
    /* Optional. After battle_player_state answered 1: how far the clip it shows moves her this frame, in
     * field units, ahead along her own facing (minus: back), or along the facing of the foe in the state
     * when *by_foe comes back 1 (the game's knocked-back slides), 2 toward that foe's body, 3 the way its blow throws
     * her. The battle moves her by it, keeps her out
     * of the walls as it keeps her steps, and says in the next state's `wall` whether one stopped her
     * short. 0 when she stays where she is. */
    double (*battle_player_slide)(int *by_foe);
    /* Optional. What a loss of `loss` life takes from Aya in the battle, with the player's Assist: the same or less,
     * at least 1 of any loss. */
    int (*battle_player_loss)(int loss);
    /* Optional. The pad shakes in the battle: its small motor (0) or its large one (1) for `frames` frames after
     * `delay` more, from strength `from` to `to` (0 to 255; the small one is on or off). */
    void (*battle_shake)(int large, int frames, int from, int to, int delay);
    /* Optional. Plays an enemy of `kind`'s own sound `n`, as its game numbers them, in the battle. 0 when it has
     * that sound, -1 when it hasn't. */
    int (*battle_sound)(unsigned kind, unsigned n);
    /* Optional. The middle of one of the room's walking areas, by a number picked at random (any will do), as a
     * place in the battle (an enemy that runs off). 0, or -1: the room has none. */
    int (*battle_walk_area)(unsigned pick, double *x, double *z);
    /* Optional. 1 when a place in the room (room units) is in the area of its camera `camera`, else 0: the game draws
     * no enemy or effect outside the area of the camera in use. */
    int (*in_camera_area)(int camera, double x, double z);
    /* Optional. The game's own number for the player it is played with (RE2: 0 Leon, 1 Claire). */
    int (*player)(void);
    /* Optional. The way through the room's walking areas from (x, z) to (gx, gz), or to the area
     * `battle_walk_area(area)` names when `area` isn't -1, places in the battle: 1 with the point to head for now;
     * 0 to keep the last one (looked up again only with `look`, or when both are in one area); -1: no areas. */
    int (*battle_route)(int look, double x, double z, double gx, double gz, int area, double *ox, double *oz);
    /* Optional. How high the room's water stands over the floor the fight is on at a place in the battle, in the
     * game's own units; 0: no water there. */
    int (*battle_water)(double x, double z);
    /* Optional. She is dead: begin the game's own death scene (pe_re_diedemo.h), from `state`, as battle_player_state
     * is told it. *of_foe and *part: the body part the scene looks at, hers
     * (0) or the killer's (1); `picture`: the words' picture. 0, or -1: the game has none (or it isn't scanned), and
     * the host's own defeat goes on. */
    int (*battle_death)(const PeRePlayerState *state, int *of_foe, int *part, char *picture, size_t size);
    /* Optional. The scene's next frame. 0 while it goes on, 1 once it is over, -1: none is on. */
    int (*battle_death_step)(const struct PeReDieWorld *world, struct PeReDieStep *out);
    /* Optional. 1 when the scene leaves out a room enemy `dist` room units from her. */
    int (*battle_death_hides)(uint8_t slot, double dist);
    /* Optional. The camera to show with the player at (x, z) in the room (room units) while `shown`'s picture is up:
     * its scripts may hold it, or have changed where it switches. `shown` itself when it stays. */
    int (*room_camera)(int shown, double x, double z);
    /* Optional. Whether the player may start a fight with a button (`on`), told each field frame; how many enemies
     * the player has called for one just now, all of them in `field_ready`. */
    int (*battle_called)(int on);
    /* The player's own fights: `choose`, holding the ready button lets her choose whom; `only`, nobody else joins one. */
    void (*battle_call_rules)(int choose, int only);
    /* When a field fight starts: `caught_reach` how near an enemy of a kind, placed with `behaviour`, takes the player
     * (room units, 0: not known) and the turn either side of its facing (of 4096), and it starts once one could. NULL:
     * as soon as she comes near. */
    void (*battle_starts)(int (*caught_reach)(unsigned kind, int behaviour, int *cone));
    /* The room's enemies strike at her where they stand (`on`, told each field frame with her life and the most she can
     * have, in the host's own scale): one that does so by itself starts its fight with a blow that landed. */
    void (*field_strikes)(int on, int life, int most);
    /* The blow a fight led by the enemy of room slot `slot` began with: 1, 0 when it began with none. */
    int (*field_blow)(uint8_t slot, PeReFieldBlow *out);
    /* The foe of room slot `slot` doesn't stand as its placement says any more: its height and facing in room units and
     * its Type word, the room's from the end of the fight if it lives. `goes_on`: as one in the middle of it. */
    void (*battle_foe_stands)(uint8_t slot, int y, int dir, unsigned type, int goes_on);
    /* That foe spits: the game's effect from (x, z) `up` room units over the floor, facing `dir` (4096 a turn).
     * 0 started, -1 not. */
    int (*battle_spit)(uint8_t slot, double x, double z, double up, uint32_t effect, int dir);
    /* Told each frame of that foe whether its spit may hit her now. 1 once it has: `life`, what it takes in the game's
     * own scale (0 none), and whether it poisons. */
    int (*battle_spat)(uint8_t slot, int may, int *life, int *poison);
    /* The partner who follows the player into the fight, for the foe of room slot `slot`, told how that one is (its x and
     * z are not read) and how far the player is from it (room units): 1 with `out`, 0 when nobody follows her. */
    int (*battle_partner)(uint8_t slot, const PeRePartnerFoe *me, double player_dist, PeRePartner *out);
    /* That foe's blow lands on her: `damage` of her 200, and `how` it does (PE_RE_PARTNER_PUSHED, _SPARED). 1 when it did. */
    int (*battle_partner_hurt)(uint8_t slot, int damage, int how);
    /* 1 once she has died in the fight, and lies there: it is lost. */
    int (*battle_partner_lost)(void);
    /* A gun shot's damage at a foe in the fight as the preset has it: the source game's own, or `damage` as it is.
     * `weapon`: the source's number; `column`: 0 near, 1 middle, 2 far. */
    int (*battle_shot)(uint8_t slot, int weapon, int column, int damage);
    /* As battle_effect, on part `part` of the foe of room slot `slot`, which carries it along. */
    int (*battle_effect_on)(uint8_t slot, unsigned part, uint32_t bit, int dir);
    /* Told each frame of a fight, before battle_step: whether the player may bring more of the room's enemies into it with
     * the ready button (`on`), and whether she could now (`free`: the fight runs, and she aims at nobody). 1 while she
     * chooses whom: the host holds the fight still, and it goes on from the frame this is 0 again. */
    int (*battle_adds)(int on, int free);
    /* Optional. A line for the player, shown once by the game's own message: why something the story waits
     * on (a boss fight) hasn't happened. */
    void (*notice)(const char *text);
    /* Optional. The player ran from the foe of room slot `slot`, and it lives: its wounds stay until she leaves the room,
     * as RE2 keeps an enemy's life and lost limbs for the visit. `life` of `most` (the host's own scale); `limbs`, `parts`
     * and `ways` are the host's own marks, kept as they are. Nothing hurt forgets it. */
    void (*battle_foe_wounded)(uint8_t slot, int life, int most, uint32_t limbs, uint32_t parts, uint32_t ways);
    /* Optional. 1 with the wounds kept for that foe in this visit to the room (as battle_foe_wounded gave them), 0 with
     * none: its next fight starts with them. */
    int (*battle_foe_wounds)(uint8_t slot, int *life, int *most, uint32_t *limbs, uint32_t *parts, uint32_t *ways);
    /* Optional. Each frame of a fight whoever is played may leave by a door of the room: 1 as the player presses the action
     * button at one that opens, with her at that host place, turned `yaw`, and `can`: nothing keeps her. The host then ends the fight as run from, and she
     * goes through the door once the room is back. */
    int (*battle_door)(int can, double x, double z, int yaw);
} PeRePlayApi;

#define PE_RE_MARK_TARGET 1
#define PE_RE_MARK_CUE 2
#define PE_RE_MARK_WINDUP 3

#endif
