#ifndef PE_RE_SESSION_H
#define PE_RE_SESSION_H
/* A play session in an imported game: which room, which camera, where the player stands, and what
 * the room's zones say about that. Game-neutral and PE-free: it reads only the import store's
 * RoomLogic records (import/core/pe_imp_logic.h), so it runs in tests without the game.
 *
 * Coordinates are the source game's floor coordinates (x, z; y down), facing 0..4095 a turn. */
#include "pe_re_strikes.h"
#include "pe_re_question.h"
#include "pe_re_reaction.h"
#include <stddef.h>
#include <stdint.h>

#include "pe_imp_logic.h"
#include "pe_imp_room.h"
#include "pe_re_rules.h"
#include "pe_re_fixture.h"
#include "pe_re_player_move.h"
#include "pe_re_zone.h"
#include "re_play_api.h"

#define PE_RE_GAMES 3
#define PE_RE_STAGE_HERE 0xFFu        /* a door's stage: stay on this stage */

typedef enum {
    PE_RE_ENEMY_UNCHECKED, PE_RE_ENEMY_SCRIPTED, PE_RE_ENEMY_FAMILY, PE_RE_ENEMY_DORMANT,
    PE_RE_ENEMY_FLOOR, PE_RE_ENEMY_RANGE, PE_RE_ENEMY_CLOSE, PE_RE_ENEMY_BLOCKED, PE_RE_ENEMY_MOVING,
    PE_RE_ENEMY_VARIANT, PE_RE_ENEMY_PRONE, PE_RE_ENEMY_CORPSE, PE_RE_ENEMY_FEEDING
} PeReEnemyState;

/* How one of the game's enemies walks to the player in the field (the pack's pursuer, filled for a kind
 * that does). Distances are the game's units, turns 4096 to the circle. */
typedef struct PeRePursuer {
    int mobile;                       /* this placement walks at all (else it stays dormant) */
    unsigned held;                    /* behaviour bits that keep it where it stands */
    int zombie_mode;                  /* PeReZombieMode, for the pack's walk_speed */
    /* noticing: either one that stands until it sees her (idle_notice: ahead within notice_ahead, or after
     * idle_ticks with her within notice_idle; only while `idle`), or one that notices her within awareness
     * (more once it has), only ahead beyond arc_only (0: anywhere) */
    int idle_notice, idle;
    double notice_ahead, notice_idle;
    unsigned idle_ticks;
    double awareness, arc_only;
    double radius;                    /* its body */
    double stop_distance;             /* it stops this near her, on a straight way */
    int gradual;                      /* it turns a step a tick toward its way (else at once) */
    int turn_near, turn_far;          /* its step within 3000 of her, and beyond */
    int reaches;                      /* walking into a wall it may reach through it (pe_re_reach.h) */
    int unstick;                      /* it may stand up inside a wall: freed to the nearest open spot */
} PeRePursuer;

/* The way round the furniture a pursuing enemy is walking (pe_re_session_chase). Room units. */
#define PE_RE_ROUTE_MAX 6
typedef struct {
    int16_t x[PE_RE_ROUTE_MAX], z[PE_RE_ROUTE_MAX];
    uint8_t count, at;                /* its corners, and the one it walks to */
    uint8_t partial;                  /* more corners than it holds: ends short of the target */
    uint8_t retry;                    /* ticks before a search that found nothing runs again */
    uint8_t stage, room, floor;       /* whose it is, with the placement's generation */
    uint32_t generation;
} PeReRoute;

typedef struct {
    const char *game;                 /* "re1", "re2", "re3" */
    const char *title;                /* "Resident Evil 2" */
    uint32_t stage, room;             /* the first room (stage 0 = stage 1) */
    int playable;                     /* the runtime can walk its rooms yet (cameras, collision) */
    uint32_t b_stage, b_room;         /* the second scenario's first room (RE2's B), b_room 0: none */
    int16_t b_x, b_z, b_dir;          /* where it puts the player, and her facing (the game's direction) */
    int players;                      /* the room logic is kept per player (RE1, RE2: 2); 0: one for all (RE3) */
    int imp_game;                     /* the importer's number for it (PE_IMP_RE2) */
} PeReGame;

const PeReGame *pe_re_game(int i);    /* 0 .. PE_RE_GAMES - 1 */
const PeReGame *pe_re_game_named(const char *game);
const PeReGame *pe_re_game_imported_as(int imp_game);   /* by the importer's number, or NULL */

/* The store's RoomLogic ID for a room: "re2:logic/100-0" (RE1/RE2 carry the player), "re3:logic/100". */
void pe_re_logic_id(const char *game, uint32_t stage, uint32_t room, uint32_t player, char *out, size_t n);
/* The kinds of every enemy or person the room's scripts can place, whatever the flags: each once, in the
 * scripts' order, up to `max`; how many. */
int pe_re_room_kinds(const PeImpRoomLogic *l, uint8_t *out, int max);
/* Its background views: "re2:room/100". */
void pe_re_room_id(const char *game, uint32_t stage, uint32_t room, char *out, size_t n);

/* Is the game imported? Its first room's RoomLogic and pictures are in the store. */
int pe_re_imported(const char *store, const PeReGame *g);

/* ---- zones ---- */
int pe_re_in_quad(const int16_t x[4], const int16_t z[4], double px, double pz);
/* Is (x, z) in the area `camera` covers, its group's own zone (RE2 G.Cccut, the first switch zone of the
 * camera's group)? RE2 draws a character only there (JOINT.C Joint_trans2), so one behind a wall, in
 * another camera's area, isn't seen. 1 for other games, or a camera with no zone; run may be NULL. */
int pe_re_in_camera_area(const PeImpRoomLogic *l, const PeReScdRun *run, int camera, double x, double z);
/* The camera to show from `camera` at (x, z): a switch zone's target, else `camera`. */
int pe_re_camera_at(const PeImpRoomLogic *l, int camera, int floor, double x, double z);
/* The same, with the zones the room's scripts switched on or off (cut_be_set); run may be NULL. */
int pe_re_camera_at_run(const PeImpRoomLogic *l, const PeReScdRun *run, int camera, int floor, double x, double z);
/* The door whose zone holds (x, z), or -1. `run` (may be NULL): only doors the room's scripts set
 * up, and not turned into something else by an aot_reset. */
int pe_re_door_at(const PeImpRoomLogic *l, const PeReScdRun *run, double x, double z, PeImpDoor *door);

/* The nearest point to (x, z) where a body of `radius` stands clear of `floor`'s walls (a door's
 * landing point can sit on a wall's edge): rings out to `reach`. 1 and the point, or 0. */
int pe_re_free_spot(const PeRe2RoomCollision *c, int floor, double *x, double *z, int radius, int reach);

/* ---- the session ---- */
/* the most rooms a game's music table has (RE2's: 142): a room's own music, by the pack's music_room */
enum { PE_RE_BGM_ROOMS_MAX = 142 };

/* Move_cnt is a byte: no enemy move is read past its 256th frame. */

/* A voice line's subtitle (pe_re_story.h), "" for none, and the frames it stays up at least; the frames a story
 * pack still holds the scene for the line, whether its voice sounds or not. */
typedef struct {
    char text[200];
    unsigned left, hold;
} PeReCaption;

/* The room's own creatures have hold of the player, outside any fight: what she does meanwhile, by their own code */
typedef struct {
    uint8_t on, room_clip, loop, died;   /* the clip is the room's own for her (else their set for her, enemy `kind`'s);
                                          * it goes round; she is dead of it */
    uint8_t kind, move;
    unsigned frame, loads;               /* loads: of this visit to the room */
} PeReHeldPlayer;

typedef struct PeReSession {
    const PeReGame *game;
    uint32_t stage, room, player;
    int camera;
    int picture_held;                 /* a Cut_chg with 0x80 moved `camera` on and left the picture of camera
                                       * picture_held - 1 up (0: the picture is `camera`'s) */
    double x, z;
    int facing;
    int floor;                        /* 0 ground; floor n stands at y = -1800 * n */
    PeImpRoomLogic *core_effect_bank, *core_effect_palettes;
    uint8_t core_effect_checked;
    /* the player's sound banks as the game loads them (SND.C Snd_sys_core_set, Snd_sys_arms_set): [0] the
     * core bank COREnn, [1] the weapon bank ARMSnn, each "re2:soundtable/<bank>" read once per number */
    PeImpRoomLogic *sound_table[2];
    uint8_t sound_table_no[2], sound_table_read[2];
    PeReExeTables exe_tables;         /* the player's executable's tables, read once (exe_tables_read) */
    uint8_t exe_tables_read;
    PeImpRoomLogic *logic;            /* the room's record (owned) */
    PeImpRoomLogic *items;            /* the game's ItemTable, for names (owned; may be NULL) */
    PeImpRoomLogic *item_words;       /* what it says of them (PE_IMP_ITEM_WORDS_ID, owned; may be NULL) */
    PeReProgress progress;            /* locks opened, pickups taken, the pocket, the game's flags */
    /* progress as she came into this room, before its scripts ran (they set its visited bit, and
     * first-visit events test it): a checkpoint made on the way in keeps this (pe_re_save_encode_entry) */
    PeReProgress entry;
    uint16_t bgm_override[PE_RE_BGM_ROOMS_MAX];
    uint8_t bgm_overridden[PE_RE_BGM_ROOMS_MAX];
    uint16_t entry_bgm;
    int entry_bgm_overridden;
    unsigned room_loads;
    PeReScdRun run;                   /* what this room's scripts set up when the player came in */
    PeReEnemyState enemy_state[16];   /* last field update, indexed by room enemy slot */
    PeReRoute route[16];              /* the same slots; not saved */
    unsigned route_searches;          /* searches left this update */
    PeReStrikes strikes;              /* the room's enemies striking at her (pe_re_strikes.h); not saved */
    /* The partner among enemies, for the game's own rules (PeReGamePack.partner_frame); not saved. In a fight the foes in
     * it (`in`, by room slot) are as it told, and `hit` is what her shots take of them. */
    struct {
        int fight, fires, player_moves;       /* a fight is on; the player's gun just fired; 0 stands, 1 walks, 2 runs */
        uint32_t in;
        PeRePartnerFoe foe[16];
        struct { int16_t damage; uint8_t column; } hit[16];
    } partner;
    int chase_pace;                   /* percent added to a chasing enemy's step (0: the game's own) */
    char said[200];                   /* the last thing to tell the player ("" if nothing) */
    char told[256];                   /* `said` in the room's own lines and pages (pe_re_session_told) */
    int type_max;                     /* with PE_RE_COMPUTER_TYPE: the longest word the computer takes */
    PeReQuestion question;            /* with PE_RE_SAID: `said` asks this, and the scripts wait for the answer */
    uint8_t confirm_pickups;          /* the player's choice: ask before an examined pickup is taken (PE_RE_OFFER) */
    uint8_t asking;                   /* inside such an examine */
    uint8_t examine_near;             /* the player's choice: an examine finding nothing ahead looks a little to
                                       * each side and turns her to what it finds (pe_re_zone_examine) */
    uint8_t turned;                   /* an examine turned her (s->facing): the host is to face her so, then 0 */
    uint8_t box_open;                 /* the item box's lid is up: its screen can open */
    uint8_t offered;                  /* a pickup (1) or a drawer's lock (2) or a used-up key (3) is waiting for the answer: */
    PeImpPickup offer;                /* this one, */
    unsigned offer_room_loads;        /* of this visit to the room */
    PeImpDoor door;                   /* the last door taken (for its transition) */
    /* A story pack's words for message `index` of this room (pe_re_story.h): 0, or -1 for the game's own.
     * NULL: always the game's own. */
    int (*retell)(const struct PeReSession *s, uint32_t index, char *out, size_t n);
    PeReCaption caption;              /* a voice line's subtitle now up */
    int (*talking)(void);             /* a message is up (scripts' wsleeping waits on it); NULL: never */
    const PeRe2RoomCollision *(*collision)(void);   /* the room's walls now (line-of-sight checks); NULL: none */
    /* Where part `part` of a body is as last drawn (ReHost.part_matrix: work 0 the player, 1 the partner,
     * 2 + n enemy n; rotation r and place t in room units); 1, 2 for the place alone, 0 not known. NULL: none */
    int (*part_matrix)(unsigned work, unsigned part, double r[3][3], double t[3]);
    int (*part_angles)(unsigned work, unsigned part, int16_t out[3]);   /* ReHost.part_angles; NULL: none */
    /* Weapon_chg: the host equips `item` (0: its own weapon) and keeps progress.equipped_weapon. NULL:
     * the session sets progress.equipped_weapon itself, for a carried weapon or 0. */
    void (*equip_weapon)(uint16_t item);
    /* With no equip_weapon: after a Weapon_chg to 0 or to a weapon not carried, the weapon then in hand
     * + 1 (RE2's Equip_item_no with no slot, so Sce_Item_cmp counts 0 until another is picked); 0 else */
    int unheld_over;
    /* Plc_heal / Poison_ck / Poison_clr: the host's player to full life without poison, poisoned now?,
     * the poison gone. NULL: no one's life changes and no one is poisoned. */
    void (*heal)(void);
    int (*poisoned)(void);
    void (*cure_poison)(void);
    /* RE2's poison drain: one point of its 200 life gone, never the last. NULL: nothing drains. */
    void (*lose_life)(void);
    /* A damage zone (RE2 Sce_Damage) hurt the player: `amount` of the game's own life (RE2: of 200),
     * `kind` the game's hit routine for it, `heading` the way she is pushed (away from the zone's
     * middle; 0 faces -z, 1024 -x, of 4096). The host takes the life, which may leave her none; her life
     * left, in thousandths of her most (0: she dies), or -1 if it couldn't. The session plays the hit, by
     * the game's rules (pe_re_reaction.h, blow PE_RE_BLOW_ZONE + kind), and pushes her. NULL, or -1: the
     * session takes the life with lose_life (never the last point). */
    int (*zone_hurt)(int amount, int kind, int heading);
    /* The hit a damage zone plays on her (or her death): the state and blow it plays, its frame, how many it
     * lasts, the clip of this frame. `dead` once her death has played out: the run is lost. */
    struct PeReFieldHit {
        int on, state, blow;
        unsigned frame, frames;
        int dead, shows;
        PeReReactMemo memo;
        PeRePlayerClip clip;
    } hit;
    PeReClipLength hit_length;        /* the moves' lengths for it; NULL: the store's (tests) */
    int hurt_left;                    /* frames she is still hurt (RE2 Damage_cnt 0x80) */
    uint8_t hurt_skip;                /* a hurt just ended: the next damage zone frame passes (Status_flg 2) */
    int zone_hurts, zone_moves;       /* damage zones that hurt her and frames a move zone carried her */
    /* Sce_Item_cmp: rounds loaded in the weapon in hand, 0 with none, and 0 after equip_weapon was asked
     * for 0 or a weapon not carried, until the player picks one (RE2's Equip_item_no with no slot). NULL:
     * the session counts a carried game's weapon's own, and the host's weapon as unknown. */
    int (*held_rounds)(void);
    int (*fire_round)(void);          /* a round of the gun in hand is fired: 1, 0 when it is empty or no gun */
    /* St_map_hint: a room script asked to open the map screen on hint `hint` (the game's St.dm00: the page and the
     * story's room, pe_re_map_hint). NULL: ignored. */
    void (*map_hint)(unsigned hint);
    PeRePickupRoute pickup_ammo;
    PeRePickupRoute pickup_weapon;
    /* Optional transactional guest weapon store/withdraw callbacks (Phase D). */
    int (*weapon_store)(const char *game, uint16_t item, char *say, size_t n);
    int (*weapon_withdraw)(const char *game, uint16_t item, char *say, size_t n);
    /* Optional transactional per-type ammo store/withdraw and native bag space check for Item Box. */
    int (*ammo_store)(const char *game, uint16_t item, unsigned *out_count, char *say, size_t n);
    int (*ammo_withdraw)(const char *game, uint16_t item, unsigned count, char *say, size_t n);
    int (*bag_free_slots)(void);
    /* Optional: a part upgrades a carried weapon in place (ReHost.weapon_upgrade). NULL: parts fit nothing. */
    int (*weapon_upgrade)(const char *game, uint16_t from, uint16_t to, char *say, size_t n);
    /* Optional constrained field/battle recovery callback (Phase E). */
    int (*recover)(int heal_pct, int cure_poison, int in_battle, char *say, size_t n);
    int doors_taken;
    const char *store;                /* the import store (for doors scripts set off) */
    uint32_t key, key_trg;            /* the game's key bits this frame (pe_re_scd_keys), for scripts */
    int pressed;                      /* any button at all went down this frame (Padd1_trg) */
    PeReHeldPlayer held;
    PeReFixture fixture;              /* an item box's lid or a drawer on the move (pe_re_fixture.h) */
    PeReZoneHit fixture_zone;         /* the box or the drawer it is for */
    PeReKneel kneel;                  /* she kneels to a pickup (pe_re_player_move.h) */
    PeImpPickup kneel_for;
    PeReFloorClimb floor_climb;       /* multi-floor climb state (PLAYER.C pl_mv07) */
    PeReStairs stairs;                /* a scripted walk climbing stairs (pe_re_player_move.h) */
    void (*let_go)(void);             /* the host gives back the guns it holds for the player: they are about to change */
    PeReZoneHit zone;                 /* the last zone acted on (PE_RE_ZONE: what the mod handles) */
    int auto_message;                 /* the walk-in message zone she's in (shown once), -1 */
    int events;                       /* events zones started */
    int moved;                        /* a script moved her to (x, z): the mod places her, then clears it */
    int raised, put;                  /* `height` holds; a script moved her last frame */
    int16_t height;                   /* the height a script gave her (a lift on its way), until she walks or changes floor */
    int at_zone;                      /* the zone she set off last frame (her At_sce_no), 255 none */
    int16_t cdir_y;                   /* her facing as the scripts last wrote it (unwrapped: a turn may count past 4095) */
    int16_t player_id;                /* the player's Id as the scripts read it (member 6); set for RE2's HUNK (12) */
    int walk;                         /* how she is walked this frame (PE_RE_TANK_*, pe_re_tank.h): only a walk forward pushes */
    int uses;                         /* items used on the room */
    int first_visit;                  /* 1 while the room's entry scripts run with Map_flg still clear, 0 after */
} PeReSession;

/* PE_RE_SAID: nothing moved, but `said` has something to show (a locked door, a pickup, a message).
 * PE_RE_ROOM can come with `said` too (the key that opened the door).
 * PE_RE_ZONE: a zone the mod handles (`zone`: a typewriter, an item box). */
typedef enum { PE_RE_STAY, PE_RE_CAMERA, PE_RE_ROOM, PE_RE_SAID, PE_RE_ZONE, PE_RE_OFFER } PeReChange;

/* Start at the game's first room, camera 0, standing at (x, z) chosen by the caller later
 * (pe_re_session_place). 0, or -1 with the reason. */
int pe_re_session_start(PeReSession *s, const char *store, const PeReGame *g, uint32_t player, char *why, size_t n);
/* The second scenario (RE2's B, after the other character's A): the scenario-B status bit set, from its own
 * first room (TITLE.C's new game). What the first run changed for it ("zapping") isn't carried yet. 0, or -1. */
int pe_re_session_start_b(PeReSession *s, const char *store, const PeReGame *g, uint32_t player, char *why, size_t n);
/* RE2's special run ("The 4th Survivor", HUNK): SYS_TIMER and STAT_SPECIAL_RUN set, player Id 12, from 3-04,
 * camera 3, as TITLE.C's new game puts him (Leon's room files). 0, or -1. */
int pe_re_session_start_hunk(PeReSession *s, const char *store, const PeReGame *g, char *why, size_t n);
/* The title's difficulty for a game just started (TITLE.C, STATUS.C Status_init): PE_RE_MODE_EASY sets
 * SYS_EASY_MODE and STAT_EASY_MODE (scripts and enemy life read them; both are in the save), puts 120
 * handgun bullets in the pocket and three first aid sprays in the box. PE_RE_MODE_ARRANGE (with Easy,
 * as the title sets it) sets SYS_ARRANGE and gives the arrange game's kit: the SMG in hand, and in the
 * box the Gatling Gun, the Rocket Launcher, the knife, the player's handgun and 120 bullets. */
/* Mode 0 is a Normal new game: no flags, only what the pack's kit gives every new game. */
#define PE_RE_MODE_EASY 1
#define PE_RE_MODE_ARRANGE 2
/* `said` as the room has it, with its lines, pages and colour (pe_re_told.h), when it is one of the room's messages. */
const char *pe_re_session_told(const PeReSession *s);
/* Put items in the box, as a new game's kit does (nothing when it's full). */
void pe_re_box_add(PeReProgress *p, uint16_t item, uint16_t count);
void pe_re_session_new_game_mode(PeReSession *s, unsigned mode);
/* The all weapons cheat. Every weapon of the game's the player doesn't have yet goes in the item box:
 * how many were added, or -1 when the game's pack lists none. */
int pe_re_session_all_weapons(PeReSession *s);
/* Then what the host can carry comes out of the box, once its inventory is there to take it; the rest
 * waits in the box. How many came out. */
int pe_re_session_carry_weapons(PeReSession *s);
/* RE2's enemy life on Easy against Normal, in percent, by placement kind (the EMxx Init code's US
 * life tables); 100 for a kind whose life doesn't change, or with Easy off. */
int pe_re_session_life_percent(const PeReSession *s, unsigned kind);
/* Load another room (a door's target): the new record replaces the old. 0 or -1. The floor is
 * left as it is: set s->floor (pe_re_floor_of) for a landing on another. */
/* The camera whose picture and view are up: `camera`, or the one a Cut_chg with 0x80 left shown. */
int pe_re_session_picture_camera(const PeReSession *s);
/* The camera to show with the player at (x, z) while `shown`'s picture is up, by the room's rules now: none
 * while its scripts hold the camera, and the switch zones as they left them. The room's walk and a battle in
 * it both ask here. */
int pe_re_session_camera_for(const PeReSession *s, int shown, double x, double z);
/* The picture up is `camera`'s now, moved there by something else than the room's walk (a battle in the room):
 * the room goes on from it, or it would look for switch zones out of a camera she has left. 1 when it changed. */
int pe_re_session_take_camera(PeReSession *s, int camera);
/* The number tables read from the player's own executable (pe_re_scd.h PeReExeTables), read once a
 * session; NULL when none were found. */
const PeReExeTables *pe_re_session_exe_tables(PeReSession *s);

int pe_re_session_enter(PeReSession *s, const char *store, uint32_t stage, uint32_t room, int camera, double x,
                        double z, int facing, char *why, size_t n);
/* A door elsewhere in the game that leads into this room, one landing in camera 0 when there is one: where,
 * on which floor and in which camera a player comes in. 0, or -1 (no door leads there). For test jumps. */
int pe_re_session_entrance(const PeReSession *s, const char *store, uint32_t stage, uint32_t room, PeImpDoor *out);
/* The room's place in its game's music table (the pack's music_room), or -1: it has none. */
int pe_re_session_music_room(const PeReSession *s, unsigned stage, unsigned room);
/* 1 if (stage, room) is marked visited in Map_flg (PE_RE_FG_MAP), 0 otherwise. */
int pe_re_session_room_visited(const PeReSession *s, uint32_t stage, uint32_t room);
/* Count of visited rooms in `stage` (0..31). */
int pe_re_session_stage_visited_count(const PeReSession *s, uint32_t stage);
/* Writes sorted visited room numbers (0..31) for `stage` into `rooms` (up to `max`). Returns count. */
int pe_re_session_stage_rooms(const PeReSession *s, uint32_t stage, uint8_t *rooms, int max);
/* Format a concise map summary for `stage` (visited rooms, current room, and live exits). */
int pe_re_session_format_map(const PeReSession *s, uint32_t stage, char *out, size_t size);
/* A door's sound in the store: its door file is DOOR<texture, 2 hex digits>.DO2 (the game picks it by
 * the door's Dtex_type: bio2-ds DOOR.C Dtex_file, read for behaviour; 55 and up reuse DOOR00), whose
 * sound bank the importer files as sound/door<nn>; `wave` from 1 ("re2:sound/door0a/wave01"). */
void pe_re_door_sound_id(const char *game, const PeImpDoor *d, unsigned wave, char *out, size_t n);
/* The floor a height stands on (y down, 1,800 units a floor, as the game rounds it: SCA.C). */
int pe_re_floor_of(int y);
/* Her height (y down): what a script last gave her on this floor, or the floor's own. */
int pe_re_session_height(const PeReSession *s);
int pe_re_session_controls_locked(const PeReSession *s);
/* A scene that never lets go (a soft-lock, for testers): what each running event task waits at, written to
 * `report` (room, task, procedure, offset, opcode), then those tasks end and the player is released (pad lock,
 * letterbox, held camera, a scripted walk or clip, plc_stop). The room's own loops start again on its next
 * visit. How many tasks ended. */
int pe_re_session_unstick(PeReSession *s, char *report, size_t n);
/* Where things stand, for crash notes and bug reports (nothing changes): the room and camera, then each
 * running event task's procedure, offset, opcode and actor. How many tasks run. */
int pe_re_session_describe_scene(const PeReSession *s, char *out, size_t n);
/* A signature of where the scene's event tasks stand, for a caller that watches for one that never moves. */
uint32_t pe_re_session_scene_mark(const PeReSession *s);
void pe_re_session_place(PeReSession *s, double x, double z, int facing);
/* The session's facing (the stage's yaw: 0 faces -z, 1024 -x) for an angle in the game's own terms
 * (a door's landing direction: RE2's Rot_vector turns 0 to +x). */
int pe_re_facing_of(int game_dir);
/* Pushing (pe_re_solid.h), a frame, before she is moved and pe_re_session_step: 1 while she is at it, turned as
 * s->facing says and to be moved by (dx, dz); 0: she walks as ever. `asked`: the pad still sends her the way
 * she pushes. */
int pe_re_session_push(PeReSession *s, int asked, double *dx, double *dz);
int pe_re_session_pushing(const PeReSession *s);
/* Sound `se` of her own voice, at `pos`: for one of the game's people played as herself. The host's own heroine has no such
 * bank, and the game's player's isn't hers. */
void pe_re_session_cry(PeReSession *s, unsigned se, const int32_t pos[3]);
/* The room's creatures hold her (PeReHeldPlayer), and the clip she plays for it: 1, or 0 with none */
int pe_re_session_held(const PeReSession *s);
int pe_re_session_held_clip(const PeReSession *s, char *asset, size_t size, unsigned *move, unsigned *frame, int *loop);
/* The clip she plays for a damage zone's hit on her (PeReSession.hit): 1, or 0 with none. While the hit plays she
 * can't be moved by the pad. pe_re_session_dying: 1 from the hit that kills her; pe_re_session_dead: once her
 * death has played out. */
int pe_re_session_hit_clip(const PeReSession *s, char *asset, size_t size, unsigned *move, unsigned *frame, int *loop);
int pe_re_session_dying(const PeReSession *s);
int pe_re_session_dead(const PeReSession *s);
/* The clip that shows it, 1, or 0: none now (she squares up as she walks) */
int pe_re_session_push_clip(const PeReSession *s, char *asset, size_t size, unsigned *move, unsigned *frame, int *reverse);
/* A thing to climb onto in front of her, or (`down`) the edge of the one she stands on: 1 with where it takes
 * her. The room's own ledges are the host's. Then, once she is there, by either: pe_re_session_climbed. */
int pe_re_session_climb(const PeReSession *s, int down, double *x, double *z, int *floor, int *facing);
void pe_re_session_climbed(PeReSession *s, double x, double z, int floor);
/* A frame of the climb the host shows, she at (x, z): her steps, the thud and the splashes. */
void pe_re_session_climb_frame(PeReSession *s, const struct PeReClimbFrame *at, double x, double z);
/* Whoever the game's scripts have the player be in the room about to start (pe_re_aside.h): 1 when somebody else is
 * played from here, 2 when the player is back, 0 for no change. */
int pe_re_session_sub_player(PeReSession *s);
/* Kneeling to a pickup: the clip that shows it (1, or 0 when she stands); and she is up at once, the pickup left
 * where it is (a fight starts). */
int pe_re_session_kneel_clip(const PeReSession *s, char *asset, size_t size, unsigned *move, unsigned *frame, int *reverse);
/* The room move that shows her climbing stairs a scripted walk met (Spl_sce0e, Aida_mv07): 1, or 0 when she
 * isn't (or only turns to them, in her walk) */
int pe_re_session_stairs_clip(const PeReSession *s, char *asset, size_t size, unsigned *move, unsigned *frame);
void pe_re_session_stand(PeReSession *s);
/* An effect of the game's (Esp_call) in the room, free of any body */
void pe_re_session_effect(PeReSession *s, uint32_t bit, uint32_t dir, const int16_t pos[3]);
/* After the player moved to (x, z) (facing s->facing, on s->floor): switch camera if a zone says
 * so. Pressing `action` examines (pe_re_zone.h): the first zone hit acts by its kind: a door
 * (locked: says why; else loads the next room and places the player as the door says), a pickup
 * (into the pocket), a message (its text), an event (starts its script task), a flag change, or
 * a typewriter or item box (PE_RE_ZONE). With no hit, a door, pickup or message zone she stands in
 * still answers. Every frame, zones that don't need an examine act too (events, flags, doors; a
 * message once each time she walks in). What changed; a door whose room fails to load leaves the
 * session where it was (`why` says). */
PeReChange pe_re_session_step(PeReSession *s, const char *store, double x, double z, int action, char *why, size_t n);
/* With confirm_pickups an examined pickup isn't taken: the step returns PE_RE_OFFER and `said` asks. This is the yes:
 * takes it if it's still there to take (PE_RE_SAID says so, or that there's no room), else PE_RE_STAY and
 * nothing changes. An item a script or a zone without a button hands over is never asked about. */
PeReChange pe_re_session_take_offered(PeReSession *s);
/* The item box just examined (PE_RE_ZONE) opens its lid first: 1, and the tick returns PE_RE_ZONE for the box again
 * once it is open (`box_open`); 0 when it has no lid to move, and it can open at once. */
int pe_re_session_box_lid(PeReSession *s);
/* The item of the room's pickup zone `zone` given to her without walking over it, `count` of it whatever the zone
 * holds: 0, or -1 when there is none left there or it doesn't fit (it then stays). */
int pe_re_session_hand_over(PeReSession *s, uint8_t zone, uint16_t count);
void pe_re_session_end(PeReSession *s);
/* The enemies the room's scripts have placed, in the order they ran, skipping any whose killed
 * flag is set (Sce_em_set: Enemy_flg, or Enemy_flg2 from stage 4 or on the special run). How many
 * (up to `max`). */
/* 1: what hangs on a person of this kind (pe_re_spare.h) shows now */
int pe_re_session_wears(const PeReSession *s, unsigned kind, int slot);   /* slot: the enemy's, -1 none */
int pe_re_session_enemies(const PeReSession *s, PeReEnemyPlacement *out, int max);
/* The slots of those that strike at her by themselves, while strikes are on */
uint32_t pe_re_session_strikers(const PeReSession *s, const PeReEnemyPlacement *enemies, int count);
/* The slots of those the last field tick had no way to move to her (what flies or waits for its fight). */
uint32_t pe_re_session_waiters(const PeReSession *s, const PeReEnemyPlacement *enemies, int count);
/* Advance mobile placements on the player's floor and write new coordinates to their script slots. */
int pe_re_session_chase_field(PeReSession *s, const PeRe2RoomCollision *collision,
                              PeReEnemyPlacement *enemies, int count, double x, double z, int floor,
                              unsigned *investigating, double sound_x, double sound_z, double alert_radius);
int pe_re_session_chase(PeReSession *s, const PeRe2RoomCollision *collision,
                       PeReEnemyPlacement *enemies, int count, double x, double z, int floor);
/* How far a room enemy walks in a frame while it pursues (room units), by its kind and how it moves
 * now (a crawling zombie is slower); 0 for a kind that doesn't walk after the player. The field chase
 * and battles both use it, so an enemy keeps its pace in and out of a fight. */
double pe_re_session_walk_speed(const PeReSession *s, const PeReEnemyPlacement *e);
/* Scripted boss slot ready to fight, or -1 while the entrance is running. */
int pe_re_session_ready_boss(const PeReSession *s);
/* One fight of a boss fought in more than one (PeReGamePack.boss_part): its life in this one at this
 * difficulty, the life the importer lists for the whole boss, the life of all its fights, and whether this is
 * the last. 0 when `slot` isn't such a boss. */
typedef struct { int life, listed, all, last; } PeReBossPart;
int pe_re_session_boss_part(const PeReSession *s, unsigned slot, PeReBossPart *out);
int pe_re_session_alligator(const PeReSession *s, unsigned slot);
int pe_re_session_final_tyrant(const PeReSession *s, unsigned slot);
int pe_re_session_canister_ready(const PeReSession *s);
void pe_re_session_release_canister(PeReSession *s);
int pe_re_session_canister_win(PeReSession *s, unsigned slot, uint8_t killed_flag);
int pe_re_session_enemy_room_move(const PeReSession *s, unsigned slot, char *asset, size_t size);
int pe_re_session_player_room_move(const PeReSession *s, char *asset, size_t size);
/* A move's length in frames in a catalog asset (0: not imported), each asset's lengths read once while
 * it is among the last few asked for. */
int pe_re_session_asset_frames(PeReSession *s, const char *asset, unsigned move);
/* Compare the observable fields of two placement lists of the same length. */
int pe_re_enemy_lists_equal(const PeReEnemyPlacement *a, const PeReEnemyPlacement *b, int count);
/* A placed enemy beaten: its killed flag set. 0, or -1 (no game, flag 0xFF). */
int pe_re_session_defeated(PeReSession *s, uint8_t killed_flag);
/* A placed enemy beaten (a battle won): its killed flag set if it has one (not 0xFF), and the
 * scripts see it die (enemy stand-ins: a boss whose death moves the story on). 0, or -1. */
/* Something of the room struck her that no fight comes of: `life` of the game's own, away from (from_x, from_z), unless
 * she is being hurt already. Never her last point. */
void pe_re_session_struck(PeReSession *s, int life, double from_x, double from_z);
int pe_re_session_beaten(PeReSession *s, uint8_t slot, uint8_t killed_flag);
/* The catalog ID of the source game's own model of weapon `item` in the hand of player `player` (RE2
 * PL_WEP.C Pl_weapon_ch: the file Plw_no[Id] + the weapon number, Id even Leon's, odd Claire's, 11 to 15
 * their own): "re2:weapon/pl00w07". The launcher's model follows the rounds loaded (`ammo_item`), as
 * RE2's item number does. 0, or -1 for no weapon (item 0) or another game. */
int pe_re_weapon_look_id(const char *game, unsigned player, uint16_t item, uint16_t ammo_item, char *out, size_t n);
/* 1 when `item` is the source game's melee weapon (RE2's knife, 0x01), else 0. */
int pe_re_weapon_melee(const char *game, uint16_t item);
/* Use `item` from the pocket here, as choosing it on RE2's status screen does: when the room's
 * scripts allow it here (flag group 10, Use_flg, its bit set) it becomes Use_id (work 2) for them
 * to act on (open the way, take the item); else PE_RE_SAID: "You can't use the Red Jewel here." */
PeReChange pe_re_session_use(PeReSession *s, uint16_t item);
/* Combine two pocket items, as RE2's status screen does (Mix): a pair that makes another item (Jaguar
 * Stone L + R, C4 + Detonator) leaves one slot holding the result. The result, or 0 (no such pair,
 * either not held). pe_re_combined only says what the pair makes. */
uint16_t pe_re_combined(const PeReSession *s, uint16_t a, uint16_t b);
uint16_t pe_re_session_combine(PeReSession *s, uint16_t a, uint16_t b);
/* A computer zone (kind 14, handed over as PE_RE_ZONE), run by the game's computer rules
 * (pe_re_computer.h) for the computer its zone data names: what it says (`said`), that it asks to use
 * an item (PE_RE_COMPUTER_ASK; call again with `use` 1 on yes), or that it asks for a typed word
 * (PE_RE_COMPUTER_TYPE: `said` asks, up to `type_max` letters; answer with
 * pe_re_session_computer_typed, which can ask again). A game with no rules: it doesn't respond. */
typedef enum { PE_RE_COMPUTER_SAID, PE_RE_COMPUTER_ASK, PE_RE_COMPUTER_DONE, PE_RE_COMPUTER_TYPE } PeReComputer;
PeReComputer pe_re_session_computer(PeReSession *s, int use);
PeReComputer pe_re_session_computer_typed(PeReSession *s, const char *typed);
/* A frame of the room's scripts. PE_RE_SAID when one put up a message (`said`), PE_RE_ZONE when one
 * set off a zone the mod handles (aot_on), PE_RE_CAMERA when one cut to another camera (camera
 * zones stay out until it lets go), PE_RE_ROOM when one opened a door (`door`: the next room is loaded,
 * to be shown as after pe_re_session_step's); else PE_RE_STAY. */
PeReChange pe_re_session_tick(PeReSession *s);
/* The player's answer (from 0) to the question a tick put up (question.asks): it goes where the game's
 * scripts read it and the message closes. 0, or -1 if nothing was asked or `answer` isn't one. */
int pe_re_session_answer(PeReSession *s, int answer);
/* The player puts a foot down at room point (x, z): the step's sound is queued with the scripts' (pe_re_scd.h
 * pe_re_scd_walk_sound). 1 when one was, 0 when this floor has none. */
int pe_re_session_walk_sound(PeReSession *s, double x, double z, int running);
/* The room's own sound `code` (Snd_se_stad's) at a room point. 0, or -1: no room is played */
int pe_re_session_room_sound(PeReSession *s, uint32_t code, const int16_t pos[3]);
/* The room's effect pool while a battle holds the room (pe_re_scd_effect_start, pe_re_scd_effects_step);
 * the start gives 0, or -1 */
int pe_re_session_effect_start(PeReSession *s, uint32_t bit, uint32_t dir, const int16_t pos[3]);
/* The same, and the pool slot it started in (pe_re_ride.h carries it with a part of her), or -1. */
int pe_re_session_effect_slot(PeReSession *s, uint32_t bit, uint32_t dir, const int16_t pos[3]);
int pe_re_session_flame_burst(PeReSession *s, const int16_t pos[3], int dir);
int pe_re_session_flamethrower(PeReSession *s, int frame, const int16_t pos[3], int dir, int rise);
int pe_re_session_gun_effect(PeReSession *s, const PeReGunEffect *e, const PeReEspMatrix *hand);
/* The player's own move `move` with a gun: NULL when it isn't imported */
const PeImpMove *pe_re_session_weapon_move(PeReSession *s, unsigned item, unsigned move);
void pe_re_session_effects_step(PeReSession *s);
int pe_re_session_spit_start(PeReSession *s, unsigned slot, uint32_t bit, uint32_t dir, const int16_t pos[3]);   /* one enemy's spit */
/* The asset that holds a scene actor's direct clip. A person's routine and bank clips (SPL_SCE.C) come
 * from one move set of its model, numbered as the game numbers it ("<enemy>/own", "/sub0", "/sub1",
 * pe_src_re2_emd.c), or for a Model_type 0x40 person's own bank the player's moves (EM_SET.C shares
 * the player's pKan_t_ptr). A sub bank may be another model's (clip_kind: Model_type 0x80, or a grab's
 * hand-over). Every other clip reads the room's moves (Rbj_set), as before. */
void pe_re_session_actor_clip(const PeReSession *s, PeReSceneActor *a);
/* A frame of the partner while a battle holds the room's own frame (pe_re_session_tick): she follows the player,
 * who is at (x, z) facing `dir` (the game's Cdir_y) in it, among the foes of `partner`. 1 while she follows, 0 when there is none or a scene has her (she stays as she is). */
int pe_re_session_partner_step(PeReSession *s, double x, double z, int dir);
/* An enemy's blow lands on her: `from` its room slot, `damage` of her 200, and how (PE_RE_PARTNER_*). 1 when it did.
 * `open`: whether one could, she follows and isn't being hurt already. */
int pe_re_session_partner_struck(PeReSession *s, unsigned from, int damage, int how);
int pe_re_session_partner_open(const PeReSession *s);
/* Sound effect `se` of enemy bank `bank` (the game's own number): its waves' sound ids, up to 8 into
 * out (and optionally their VAB tones into `tones`), the count; 0 when the bank or its table isn't imported */
unsigned pe_re_session_enemy_sound(PeReSession *s, unsigned bank, unsigned se, char out[8][48],
                                   PeReSeTone tones[8]);

/* Side-effect-free field interaction prompt query (Phase C). Mirrors pe_re_session_step's examine
 * check without mutating session, script, or inventory state. */
typedef enum {
    PE_RE_PROMPT_NONE = 0,
    PE_RE_PROMPT_PICKUP,
    PE_RE_PROMPT_DOOR,
    PE_RE_PROMPT_ITEM_BOX,
    PE_RE_PROMPT_SAVE,
    PE_RE_PROMPT_USE_ITEM,
    PE_RE_PROMPT_EXAMINE,
    PE_RE_PROMPT_ITEMS_LEFT  /* nothing to press: the room still has items (hint empty) */
} PeRePromptKind;

typedef struct PeReFieldPrompt {
    uint8_t active;
    uint8_t kind;            /* PeRePromptKind */
    uint16_t item;           /* pickup item id when kind == PE_RE_PROMPT_PICKUP */
    uint32_t zone_id;        /* zone/pickup identifier for staleness checks */
    char label[64];          /* e.g. "Take Green Herb", "Item Box", "Typewriter", "Door" */
    char hint[32];           /* e.g. "[X] Interact" */
} PeReFieldPrompt;

/* 1 when a press at (x, z), as she faces, would take her through a door */
int pe_re_session_door_opens(const PeReSession *s, double x, double z);
int pe_re_session_peek_prompt(const PeReSession *s, double x, double z, PeReFieldPrompt *out);
/* "2 items still here", for when there's nothing else to say. 0: none left. */
int pe_re_session_items_prompt(const PeReSession *s, PeReFieldPrompt *out);

#endif
