#ifndef PE_RE_GAME_PACK_H
#define PE_RE_GAME_PACK_H
/* One place to add a game (T0-22). A game pack lists everything RE-Play needs to know about one source
 * game: its rule tables (items, battles, cues, computers, scene objects, questions, wall arms and window
 * reaches, the player's reactions, the script forms RE-Play skips, tank controls, combat presets) and what
 * it has that shared code would otherwise ask about by the game's name (walk sounds, field encounters,
 * door scenes, a 4th Survivor run, bosses...). Shared code asks the pack what the game has, never which
 * game it is; a build check (cmake/CheckGameNames.cmake) refuses a game name compared in shared code.
 *
 * Adding a game: write its rule tables in its own files, fill one PeReGamePack (RE2's is in
 * pe_re_game_re2.c), and list it in pe_re_game_pack.c's compiled packs, or register it at run time
 * (pe_re_game_pack_register, as the tests do with a made-up game). Anything a pack leaves 0 or NULL the
 * game doesn't have, and shared code goes without it. */
#include <stddef.h>
#include <stdint.h>

#include "pe_re_repaint.h"
#include "pe_re_session.h"

/* What a field enemy knows of the player: how far she is, on its floor or not, whether she runs, and whether it just
 * heard a shot */
/* ... and of the partner with her: there, and gone for rather than the player */
typedef struct { int here, wanted; double x, z, dist; int same_floor; } PeReHerSight;
typedef struct { double x, z, dist; int same_floor, runs, heard; PeReHerSight her; } PeReFieldSight;

struct PeReItemRules;
struct PeReBattleRules;
struct PeReCueRules;
struct PeReComputerRules;
struct PeReObjectRules;
struct PeReQuestionRules;
struct PeReReachRules;
struct PeReReactRules;
struct PeReSkipRules;
struct PeReTankRule;
struct PeReMapHints;
struct PeReCombatTuning;
struct PeReMusicRules;
struct PeReMovieList;
struct ReTitleGameDesc;
struct PeReSkin;
struct PeReRunScore;
struct PeReResultsRules;
struct PeReDeathRules;
struct PeReGunLightRule;

/* Optional room/event script VM owned by a PeReGamePack. When NULL (or any callback is NULL),
 * pe_re_session falls back to Capcom's built-in SCD VM (pe_re_scd_*). A non-Capcom game (e.g. PE2)
 * supplies its own VM here to enter rooms, tick scripts, dispatch events, and handle messages
 * without modifying shared session code. */
typedef struct PeReScriptVm {
    void (*enter)(const PeImpRoomLogic *logic, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run);
    void (*tick)(const PeImpRoomLogic *logic, PeReFlags *flags, const PeReScdHost *host, PeReScdRun *run);
    void (*exec)(const PeImpRoomLogic *logic, PeReScdRun *run, unsigned level, unsigned proc);
    void (*message_closed)(PeReFlags *flags, PeReScdRun *run);
    void (*message_answer)(PeReFlags *flags, PeReScdRun *run, unsigned answer);
} PeReScriptVm;

enum { PE_RE_OPT_TOGGLE = 0, PE_RE_OPT_CHOICE = 1 };

/* A game-specific menu option owned by a PeReGamePack (e.g. a game's own toggle or choice).
 * Shared menu code enumerates packs and registers each pack's options without naming any game. */
typedef struct PeReGameOption {
    const char *key;                               /* stable setting key within the game */
    const char *label;                             /* menu row label */
    const char *description;                       /* menu row help text */
    int kind;                                      /* PE_RE_OPT_TOGGLE or PE_RE_OPT_CHOICE */
    const char *const *choices;                    /* for PE_RE_OPT_CHOICE (NULL for toggle: Off / On) */
    unsigned choice_count;                         /* number of choices (ignored for toggle) */
    int default_value;
    int *storage;                                  /* optional direct int* backing; NULL if get/set are used */
    int (*get)(void);                              /* optional live getter */
    int (*set)(int value);                         /* optional live setter (0 on ok) */
} PeReGameOption;

/* How her hands differ from the source's person's where they touch someone, in her units: both drawn `back` along
 * themselves, where that person's sink into who they hold; her left one moved by `left`, its fingers along
 * `fingers` and its palm to `palm` (0: turned as that person's), in her model. She leans in by `lean`, her feet where
 * they were, and her left elbow drops towards `elbow` (0: on that person's side). `close_up`: that hand is seen near
 * enough to need its fingers */
typedef struct { int back, left[3], fingers[3], palm[3], lean[3], elbow[3], close_up; } PeReSceneHold;
typedef struct PeReGamePack {
    const char *game;                              /* the store's game id: "re2" */

    /* ---- rule tables (NULL: the game has none) ---- */
    const struct PeReItemRules *items;
    const struct PeReBattleRules *battle;
    const struct PeReCueRules *cues;
    const struct PeReComputerRules *computers;
    const struct PeReObjectRules *objects;
    const struct PeReQuestionRules *questions;
    const struct PeReReachRules *reaches;
    const struct PeReReactRules *reactions;
    const struct PeReSkipRules *skips;
    const struct PeReTankRule *tank;
    const struct PeReCombatTuning *tuning;         /* PE_RE_TUNING_PRESETS of them; NULL: neutral numbers */
    const struct PeReMusicRules *music;            /* RE-Play's music player plays its rooms' music */
    const struct PeReMovieList *movies;            /* the movies its scripts, openings and endings play */
    const struct ReTitleGameDesc *title;           /* its entry on the title screen (pe_re_title.h) */
    const struct PeReSkin *skin;                   /* its menus' look (pe_re_skin.h); NULL: the plain one */

    /* ---- what the game has (0 or NULL: it doesn't) ---- */
    int walk_sounds;                               /* floors sound under the player's steps */
    int field_encounters;                          /* the room's enemies meet the player in the field */
    int field_chase;                               /* field enemies walk to the player on the room's floor */
    int menus_hold_room;                           /* the room stands still under the menus (scripts, enemies,
                                                    * the partner, zones, fades), as RE2's status screen */
    int door_scenes;                               /* a door plays its own scene file */
    unsigned rdt_moves;                            /* the room file's section of scripted moves, 0: none */
    uint16_t drawer_key;                           /* the key a locked drawer takes, 0: drawers don't lock */
    const struct PeReFixtureRule *fixtures;        /* its item box's lid and its drawers (pe_re_fixture.h); NULL: they open at once */
    const struct PeRePlayerMoveRule *player_move;  /* kneeling to a pickup, and the drop off a ledge (pe_re_player_move.h) */
    uint16_t map_key_first;                        /* the keys the map can name beside a locked door */
    uint8_t map_keys;
    /* the pages a room script's map hint opens, by the hint's number (pe_re_map.h); NULL: the player's own page */
    const struct PeReMapHints *hint_maps;
    uint16_t melee_item;                           /* the melee weapon a script can put in the hand, 0: none */
    uint32_t mirror_rgb;                           /* what a room's mirror tints its images by (0xBBGGRR, 0x80 as
                                                    * is; 0: no tint): pe_re_mirror.h */
    /* key items take the inventory's ordinary slots, with no separate place for them: the host sets its own
     * key pocket aside while the game is played (host-pe1/pe_re_key_pocket.h) */
    int keys_in_bag;
    int weapon_names;                              /* its weapons the host carries keep the game's names in the host's menus */
    const char *player_names[2];                   /* the two players' names ("Leon", "Claire") */
    /* the players' model assets, without the game's "<game>:" prefix (and the extra player's) */
    const char *player_assets[2];
    const char *extra_player_asset;
    unsigned extra_player;                         /* the extra scenario's player (RE2's HUNK, 12), 0: none */
    const char *extra_player_name;

    /* ---- what the game does its own way (NULL: nothing) ---- */
    /* the bit a room's visit sets, in the game's own numbering; NULL: RE-Play's (pe_re_map_bit) */
    int (*map_bit)(unsigned stage, unsigned room);
    /* each frame in a room, before its zones: what the room tells the map (RE2's Map_o_flg) */
    void (*room_frame)(PeReSession *s);
    /* each script tick: the partner's own rules */
    void (*partner_tick)(PeReSession *s);
    /* before each frame of the partner's as she follows: what she knows of the enemies (run.partner_mind, the way it
     * reads there), and what she does to them */
    void (*partner_frame)(PeReSession *s, const PeRe2RoomCollision *room);
    /* 1 when the enemy of `kind` in room slot `slot` goes for her, not the player: how far each is from it */
    int (*partner_wanted)(const PeReSession *s, unsigned slot, unsigned kind, double her_dist, double player_dist);
    /* how the partner of model `id` climbs onto a thing and drops off it as she follows (pe_re_partner_climb.h); NULL, or
     * NULL for her: she is there in one frame */
    const struct PeRePartnerClimbRule *(*partner_climb)(unsigned id);
    /* the extra scenario (RE2's 4th Survivor), once the session has started: 0, or -1 with why */
    int (*extra_scenario)(PeReSession *s, const char *store, char *why, size_t n);
    /* the title's Easy and Arrange kits, after the flags are set */
    void (*new_game_kit)(PeReSession *s, unsigned mode);
    /* every weapon the host can use, with the rounds each comes loaded with (the all weapons cheat) */
    const PeReHeld *all_weapons;
    unsigned all_weapon_count;
    /* an enemy's life on Easy, as a percent of Normal's */
    int (*easy_life_percent)(unsigned kind);
    /* how far an enemy walks a tick when it chases on foot (0: it doesn't), by its zombie mode
     * (PeReZombieMode) */
    double (*walk_speed)(const PeReEnemyPlacement *e, int zombie_mode);
    /* a script may let the player open a locked drawer without its key (Claire's lockpick) */
    int (*picks_locks)(const PeReSession *s);
    /* bosses: the slot a room's scripts have released to fight now, or -1 */
    int (*ready_boss)(const PeReSession *s);
    /* a boss fought in more than one fight: the one it is ready for now. 0: `slot` isn't one. NULL: none is */
    int (*boss_part)(const PeReSession *s, unsigned slot, PeReBossPart *out);
    /* it lost a fight and goes on: it changes instead of dying, or the room shows its end (which sets the killed
     * flag): 1 when it does */
    int (*boss_change)(PeReSession *s, unsigned slot);
    int (*alligator)(const PeReSession *s, unsigned slot);
    int (*final_boss)(const PeReSession *s, unsigned slot);
    /* the weapon model the hand shows ("re2:weapon/pl00w02"), 0, or -1: none */
    int (*weapon_look)(unsigned player, uint16_t item, uint16_t ammo_item, char *out, size_t n);
    /* the archive the game's enemies load from, by player; NULL: the host's own */
    const char *(*enemy_archive)(unsigned player);
    int (*boss_kind)(int kind);                    /* a boss: its fight isn't an ordinary encounter */
    int (*decap_kind)(int kind);                   /* a head can be shot off */
    /* how an enemy walks to the player in the field: PE_RE_ENEMY_SCRIPTED and *out when it does, else why
     * it stays (PE_RE_ENEMY_FAMILY: not a kind that does). Needs field_chase. */
    PeReEnemyState (*pursuer)(const PeReSession *s, const PeReEnemyPlacement *e, const int16_t *work, PeRePursuer *out);
    /* what a field enemy does by its own routine before it walks to the player (a dog that wanders or eats), once a
     * frame: 1 when it did and `e` and its work say where it is now, 0 when it is the pursuer's */
    int (*field_enemy)(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                       const PeReFieldSight *sight);
    /* the same from the room's scripts, each of their frames, scenes included: 1 when the one in `slot` did */
    int (*scene_enemy)(PeReScdRun *run, const PeReScdHost *host, int slot);
    /* the parts of the enemy in `slot` its own code turns as it is drawn, or NULL */
    void (*enemy_parts)(const PeReScdRun *run, int slot, PeReSceneActor *actor);
    /* how a body of `kind` with these marks (Type bits) is repainted, or NULL; repaint_waits: 1 while the game holds it back */
    const PeReRepaint *(*repaint)(unsigned kind, unsigned marks);
    int (*repaint_waits)(const PeReFlags *flags, unsigned kind);
    /* 1 when this field enemy strikes at the player by itself while PeReSession.strikes is on (by field_enemy) */
    int (*field_striker)(const PeReSession *s, const PeReEnemyPlacement *e);
    /* what the room shows beside its enemies (a swarm's rest, in slots from PE_RE_ENEMIES_MAX): how many, `max` at most;
     * `like` are its actors now */
    int (*swarm)(const PeReSession *s, const PeReSceneActor *like, int n, PeReEnemyPlacement *placed, PeReSceneActor *out, int max);
    /* a frame of an enemy that changes in front of the player before it fights (em_ready once it does): 1 when the one
     * in `slot` is such an enemy, 0 when it is not */
    int (*enemy_change)(const PeImpRoomLogic *l, const PeReFlags *flags, PeReScdRun *run, const PeReScdHost *host, int slot,
                        const PeReShapeHost *h);
    /* the parts of a person of `kind` that turn into twins, and how (pe_re_twins.h), or NULL */
    const struct PeReTwinRule *(*twins)(unsigned kind);
    /* the floor shadow a body of `kind` and `type` has of its own, before a script sets one (pe_re_shadow.h), or NULL:
     * none. The player's kind is the player's Id (PeReSession.player_id, else .player). */
    const struct PeReShadowRule *(*shadow)(unsigned kind, unsigned type);
    /* how something comes out of a person of `kind` on its game's order to them (pe_re_carrier.h), or NULL */
    const struct PeReCarrierRule *(*carrier)(unsigned kind);
    /* an enemy as the room lists it (work: its script's, or NULL): 0 leaves it out; it may change its
     * behaviour bits */
    int (*list_enemy)(const PeReSession *s, PeReEnemyPlacement *p, const int16_t *work);
    /* the room's place in the game's music table (under PE_RE_BGM_ROOMS_MAX), or -1; NULL: rooms have no
     * music of their own a script can change */
    int (*music_room)(unsigned stage, unsigned room);
    /* a save from before RE-Play kept the game's own map numbering (PE_RE_SAVE_OWN_MAP): renumber it */
    void (*renumber_old_save)(PeReFlags *f);
    /* the player asks to shoot in a room where there is nobody to fight: 1 when there is something of the room's to shoot at */
    int (*room_fire)(PeReSession *s);
    /* the player whose steps are its own (RE2's Tofu) */
    int (*tofu_steps)(unsigned player);
    /* the asset of a player's moves: 0, or -1 when it doesn't fit; NULL: the host's own */
    int (*player_moves)(unsigned player, char *out, size_t size);
    /* the player splashes in water whose surface is at `surface`, at (x, z); NULL: no splash of its own */
    void (*player_splash)(struct PeReSession *s, double x, double z, int surface);
    /* a player's body among the room's solid things, and how she pushes them (pe_re_solid.h); NULL: nothing in
     * a room is solid or moves */
    const struct PeRePushRule *(*push_rule)(unsigned player);
    /* the player's moves with weapon `item` (aim, fire, lower); 0, or -1: none */
    int (*weapon_moves)(unsigned player, unsigned item, char *out, size_t size);
    /* a player's clip set whose moves don't all start from standing (aiming, lying): the set, and as the result its move, whose
     * first frame is that person standing with empty arms; -1: they start from standing. NULL: all do. */
    int (*moves_stand)(const char *asset, char *out, size_t size);
    /* does the player touch someone in move `move` of a room's clip set `asset`? Then her face, hands and feet go where
     * the source's person has theirs, not only their turns, but for what `hold` says. NULL: never */
    int (*scene_touch)(const char *asset, unsigned move, PeReSceneHold *hold);
    /* the BP a kill of this enemy kind pays where the preset has a BP shop (pe_re_shop.h), 0: none; NULL:
     * kills pay no BP */
    int (*kill_points)(int kind);
    /* the rare ammo a kill can drop (pe_re_drops.h); how often is the preset's drop_one_in. NULL: none */
    const struct PeReDropRules *drops;
    /* how a finished run did (pe_re_run.h); NULL: the game ranks none */
    void (*score_run)(const PeReProgress *p, struct PeReRunScore *out);
    const struct PeReResultsRules *results;        /* its results screen (pe_re_results.h); NULL: a text box */
    const struct PeReDeathRules *deaths;           /* its death scene (pe_re_diedemo.h); NULL: the host's own Game Over */
    const struct PeReRewardRules *rewards;         /* what a run wins (pe_re_rewards.h); NULL: nothing */
    /* a saved run of the extra scenario, by its flags: its player is extra_player */
    int (*is_extra_run)(const PeReFlags *f);
    /* those a room's scripts have the player be for a while (pe_re_aside.h), by the number a script variable has as a
     * room starts, and the flag that says one is played */
    const struct PeReSubPlayer *sub_players;
    unsigned sub_player_count;
    unsigned sub_player_var;
    uint8_t sub_player_flag[2];                    /* its group and number */
    /* an enemy kind with the body of the game's own player: `player` in a scene, while somebody else is played */
    int (*player_kind)(unsigned player, unsigned kind);
    /* optional display name and game-specific menu options (toggles/choices) for this game's own F1 subpage */
    const char *menu_title;
    const PeReGameOption *options;
    unsigned option_count;
    /* optional room/event script VM (NULL: Capcom's built-in pe_re_scd_* runner) */
    const PeReScriptVm *script_vm;
    /* a shot's flash of light on the bodies in the room (pe_re_gun_light.h); NULL: a shot lights nothing */
    const struct PeReGunLightRule *gun_light;
} PeReGamePack;

/* The one of them with this number, or NULL. */
const struct PeReSubPlayer *pe_re_sub_player(const PeReGamePack *pack, unsigned id);
/* A player's name in what RE-Play says: the pack's, or "Player 1" and "Player 2". */
const char *pe_re_player_name(const PeReGamePack *pack, unsigned player);
/* The pack of a game, by its id, or NULL: no pack (RE-Play knows nothing of its own about it). */
const PeReGamePack *pe_re_game_pack(const char *game);
/* Enumerate every registered game pack (compiled + runtime-added). */
int pe_re_game_pack_count(void);
const PeReGamePack *pe_re_game_pack_at(int index);
/* The pack of the session's game, or NULL. */
const PeReGamePack *pe_re_session_pack(const PeReSession *s);
/* The game the title opens: the first compiled pack. */
const PeReGamePack *pe_re_game_pack_first(void);
/* The clip set a script means by the player's sub set 0: the moves in the file of weapon `item` in her hand, and with none
 * (or one there is no such file of) the empty hand's. 0, or -1: neither. */
int pe_re_game_pack_hand_moves(const PeReGamePack *pack, unsigned player, unsigned item, char *out, size_t size);
/* Add a pack at run time (a game outside this tree, or a test's made-up game): 0, or -1 for no id, an id
 * already known, or no room. */
int pe_re_game_pack_register(const PeReGamePack *pack);
void pe_re_game_pack_unregister(const char *game);


#endif
