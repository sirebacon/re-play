#ifndef RE_HOST_H
#define RE_HOST_H

#include <stddef.h>
#include <stdint.h>

#include "pe_imp_logic.h"
#include "pe_imp_room.h"

struct PeReEnemyPlacement;
struct PeReSceneActor;
struct PeReActorShadow;
struct PeReShape;
struct PeReDoorModelDraw;
struct PeReMirror;
struct PeRePartFx;
struct PeReRoomLight;
struct PeReSceneObject;
struct PeReSurfacePiece;
struct PeReUiFrame;
struct PeReTankRule;
struct PeReQuickTurnRule;
struct PeReSteerRule;
struct PeReFieldPrompt;
typedef int (*ReHostCallback)(void *event, void *user);

/* Held buttons, active high in RE's byte order. */
enum { RE_HOST_L2 = 0x0001, RE_HOST_R2 = 0x0002, RE_HOST_L1 = 0x0004, RE_HOST_R1 = 0x0008,
       RE_HOST_CIRCLE = 0x0020, RE_HOST_CROSS = 0x0040, RE_HOST_SQUARE = 0x0080, RE_HOST_START = 0x0800, RE_HOST_SELECT = 0x0100,
       RE_HOST_RIGHT = 0x2000, RE_HOST_LEFT = 0x8000,
       RE_HOST_STEER = 0xF000 /* up, right, down, left */ };
#define RE_HOST_DIALOGUE_CHOICES 80

/* Title screen buttons (active high, host-neutral bitmask). */
enum {
    RE_TITLE_UP       = 1u << 0,
    RE_TITLE_DOWN     = 1u << 1,
    RE_TITLE_LEFT     = 1u << 2,
    RE_TITLE_RIGHT    = 1u << 3,
    RE_TITLE_CROSS    = 1u << 4,
    RE_TITLE_CIRCLE   = 1u << 5,
    RE_TITLE_START    = 1u << 6,
    RE_TITLE_TRIANGLE = 1u << 7,
    RE_TITLE_SELECT   = 1u << 8
};

/* Of somebody else who is played (set_stand_in): she has none of the player's own powers; and she gets away easily, from a
 * fight as soon as she tries, and out of a hold for one press; and she has only what is hers, none of the player's own weapons and things; and she is quicker
 * to act than the player; and what hangs on her shows (pe_re_spare.h) */
enum { RE_STAND_IN_NO_POWERS = 1, RE_STAND_IN_SLIPS_AWAY = 2, RE_STAND_IN_OWN_THINGS = 4, RE_STAND_IN_QUICK = 8, RE_STAND_IN_WEARS = 16 };
enum { RE_TITLE_SFX_MOVE = 0, RE_TITLE_SFX_CONFIRM = 1, RE_TITLE_SFX_CANCEL = 2 };

struct PeReGesture;
typedef struct ReHostTitleEvent {
    int stage;            /* 0 = pre-intro, 1 = input/tick, 2 = RGB24 render */
    int menu_ready;       /* 1 when native title menu rows are interactive */
    unsigned buttons;     /* RE_TITLE_* bitmask */
    unsigned dt_ms;       /* wall-clock delta ms (clamped <= 100) */
    int suppress_native;  /* out (stage 1): skip native menu input */
    int reset_timer;      /* out (stage 1): hold native idle timer at 0 */
    int skip_intro_video; /* out (stage 0): skip native opening FMV */
    int skip_redraw;      /* out (stage 1): skip native dirty-rect redraw */
} ReHostTitleEvent;

typedef void (*ReHostTitleCallback)(ReHostTitleEvent *event, void *user);

/* Room IDs refer to the shared catalog. Positions are in RE room units.
 * A full turn is 4096 facing units, with 0 facing -z.
 * The adapter may resolve pictures, cameras and masks directly from that catalog.
 * Required callbacks are unmarked. Optional features may leave a callback NULL.
 * Append callbacks and check struct_size before accessing optional tail fields. */
struct PeReEffect;
struct PeReDieStep;
struct PeReClimbFrame;                /* pe_re_player_move.h */
struct PeReProgress;
struct PeRePickView;
typedef struct ReHostProgress {
    const char *key;
    uint16_t version, min_reader, size;
    void *bytes;
    int (*upgrade)(void *candidate, const void *old, unsigned size, unsigned version);
    const struct ReHostProgress *also;         /* one more kept beside it, or NULL; saves go on without it */
} ReHostProgress;

#define RE_HOST_HAS(host, member) \
    ((host)->struct_size >= offsetof(ReHost, member) + sizeof (host)->member && (host)->member)

typedef struct ReRoundEntry {
    uint16_t item;            /* the source game's ammo item (RE2 0x18 explosive, 0x19 flame, 0x1A acid) */
    uint16_t loaded;          /* nonzero: the kind in the weapon now */
    unsigned count;           /* rounds in reserve */
} ReRoundEntry;

/* The host game, as the shared runtime names it to the player: the title switcher's first channel and
 * the pause menu's way back. Absent: a plain "host game" entry. */
typedef struct ReHostGame {
    const char *id;            /* the switcher's id for it, such as "pe1" */
    const char *label;         /* its channel name, in capitals */
    const char *name;          /* in sentences ("Back to ...") */
    const char *crossover;     /* under a playable imported game's name on the switcher */
    uint8_t accent[3];         /* its channel's RGB accent */
} ReHostGame;

#define RE_HOST_PARTNER (1u << 31)     /* the partner's bit among placement slots (battle_onlookers, set_hidden_actors) */
typedef struct ReHost {
    uint32_t struct_size;
    void (*init)(const char *mod_id, const char *store);
    void (*shutdown)(void);
    /* With place set, use the given pose. Otherwise choose a free spot in view.
     * Return 0 on success or -1 with an explanation in why. */
    int (*show_room)(const char *room_id, const PeImpRoomLogic *logic, int camera, int floor,
                     int place, double x, double z, int facing, char *why, size_t n);
    void (*hide_room)(void);
    int (*room_active)(void);
    /* Brightness is 0 to 128. A curtain covers actors too. Hold stops movement. */
    void (*room_fade)(int shade, int curtain, int hold);
    void (*player_pose)(double *x, double *z, int *facing);
    int (*player_floor)(void);
    void (*place_player)(double x, double z);
    void (*face_player)(int facing);
    int (*position_blocked)(double x, double z);
    void (*set_collision_id)(unsigned slot, unsigned id);  /* optional: a script switched box `slot` (Id top bits) */
    int (*place_at_ramp)(void); /* optional testing helper */
    void (*set_masks)(int on);
    void (*set_player_size)(int percent);
    double (*player_scale)(void);
    void (*set_placement_markers)(int on);
    void (*set_placement_meshes)(int on);
    void (*set_placement_idle)(int on);
    void (*set_placements)(const struct PeReEnemyPlacement *placements, int count);
    /* Return 1 when the dialogue opened, or 0 when it is unavailable. `text` may have lines, pages and a colour
     * (pe_re_told.h); a host that shows none of them says pe_re_told_plain's. */
    int (*say)(const char *text);
    int (*choose)(const char *title, const char *const labels[], int count, int at);
    /* Read the result once. -1 means no result yet and -2 means canceled. */
    int (*dialogue_choice)(void);
    int (*dialogue_busy)(void);
    void (*forget_dialogue)(void);
    int (*field_free)(void);
    uint16_t (*held_buttons)(void);
    void (*consume_native_interact)(void);
    /* Optional, paired with progress registration. `arrange`: SYS_ARRANGE (or SYS_EX_BATTLE) is on,
     * so RE2's save screen marks the files "Arrange" (MEM_CARD.C Cardaccess_init's Ident_sel). */
    void (*open_save_screen)(int arrange);
    int (*native_menu_active)(void);
    int (*arm_backdrop)(void); /* optional, paired with release_backdrop */
    void (*release_backdrop)(void);
    void (*bind_lifecycle)(const char *mod_id, ReHostCallback frame, ReHostCallback save_read,
                           ReHostCallback new_game);
    /* Optional. The snapshot contains the script's current scene poses. */
    void (*set_scene_actors)(const struct PeReSceneActor *actors, int count);
    /* Optional. Current collision, including wall switches from the room scripts. */
    const PeRe2RoomCollision *(*room_collision)(void);
    /* Optional. Queue native New Game if the host is at its title. */
    int (*start_from_title)(void);
    /* Optional. The native field has its player and renderer ready. */
    int (*start_ready)(void);
    /* Optional. World-space effect instances after resolving script attachments. */
    void (*set_effects)(const PeImpRoomLogic *logic, const struct PeReEffect *effects, int count);
    /* 1 while traversal owns the player, 2 on the landing frame. */
    int (*climb)(int pressed, const char *asset, unsigned player);
    int (*place_at_ledge)(int *camera);
    void (*scene_controls)(int locked, int move_mode);
    void (*set_mask_groups)(const uint8_t groups[16]);
    void (*set_native_music_muted)(int muted);
    int (*native_battle_active)(void);
    /* Optional. The adapter persists these bytes and delivers save_read/new_game through
     * bind_lifecycle. Call committed only after a native save succeeds. Return zero on success. */
    int (*register_progress)(const ReHostProgress *progress, ReHostCallback committed);
    int (*enable_progress)(void);
    /* Optional movie renderer. Start returns 1 on success, tick returns 1 while
     * playing, and stop restores the underlying view. The host owns the loaded asset.
     * Zero seek and frame limit request the whole movie. */
    int (*movie_start)(const char *asset, unsigned start_sector, unsigned last_frame, int silent);
    int (*movie_tick)(void);
    void (*movie_stop)(void);
    /* Optional. A tester's bug report: the host writes a new folder holding `text` (report.txt), the progress
     * bytes (progress.bin, which loads like a room checkpoint), a screenshot and the end of its log. Returns 0
     * and the folder in `where`, or -1. */
    int (*write_report)(const char *text, const void *progress, size_t size, char *where, size_t n);
    /* Optional. Whether a room point (x, z, standing on `y`) is in the current camera's picture. */
    int (*in_view)(double x, double y, double z);
    /* Retired, NULL: the room's textures are in texture memory now (pe_tex_api.h), and so are a battle's
     * enemy packs, so they can't overwrite each other (docs/RE_PLAY_BATTLES.md, G2). Kept for the layout. */
    int (*vram_reserved)(int *out, int max);
    /* Optional. In battle: a host position to the room's (to_room) or back, by the backdrop's
     * mapping. 0, or -1 with no battle backdrop. */
    int (*battle_point)(int to_room, double x, double z, double *out_x, double *out_z);
    /* Optional. In battle: mark id at a host position, kind PE_RE_MARK_* (re_play_api.h); 0 clears it. */
    void (*battle_mark)(int id, int kind, double x, double z);
    /* Room pickup: 1 credited, 0 use the room pocket, -1 reserve full, PE_RE_ROUTE_CAPPED (-2) over the
     * preset's carry cap for that ammo (pe_re_ammo_fits). */
    int (*pickup_ammo)(const char *game, uint16_t item, unsigned count);
    /* Optional game-specific weapon grant. Count is the bundled ammunition. */
    int (*pickup_weapon)(const char *game, uint16_t item, unsigned count);
    void (*weapon_loadout)(const char *game, struct PeReProgress *progress);
    void (*weapon_unload)(int inventory_replaced);
    int (*weapon_role)(const void *weapon);
    /* Optional. Rounds a carried weapon of this game can load (RE2's launcher: explosive, flame and
     * acid), for the status screen: the ammo item, the rounds in reserve and whether it is loaded.
     * How many were written (at most max). */
    int (*round_entries)(const char *game, ReRoundEntry *out, int max);
    /* Optional. Load that kind of rounds; 1 loaded, 0 not (say holds why, for the player). */
    int (*load_round)(const char *game, uint16_t item, char *say, size_t n);
    /* Optional. Draw an electric bolt over the battle between two host-unit floor points. */
    void (*battle_bolt)(double x0, double z0, double x1, double z1, int frames);
    /* Optional. Retarget and play an imported player cutscene clip on the host player model (NULL clears). */
    void (*set_player_clip)(const char *asset, unsigned move, unsigned player, unsigned frame, int loop, int reverse);
    /* Optional. Title screen switcher hooks (RGB24 320x240, framerate-independent dt_ms). */
    void (*bind_title)(const char *mod_id, ReHostTitleCallback cb, void *user);
    void (*title_draw_rgb24)(const uint8_t *rgb24, int y_start, int height);
    int (*title_snapshot_native)(uint8_t *rgb24_320x240);
    void (*title_sfx)(int kind);
    int (*title_movie_frame)(const char *asset, unsigned frame_index, uint8_t *rgb24_320x240);
    int (*title_movie_start)(const char *asset);
    int (*title_movie_tick)(uint8_t *rgb24_320x240, unsigned dt_ms);
    void (*title_movie_stop)(void);
    /* Optional. Decode an imported title TIM picture (PE_IMP_PICTURES) into malloc'd RGBA32 using CLUT row `palette_row`:
     * alpha 0 for colour 0 (see-through), 128 for a colour with the STP bit (half see-through when the
     * sprite blends), else 255. */
    int (*title_picture)(const char *asset, unsigned palette_row, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h);
    void (*open_load_screen)(void);
    /* Optional. Skip rendering the host PE room (e.g. Central Park) and draw black while an imported session is loading/transitioning. */
    void (*set_host_blackout)(int on);
    /* Optional. The host game's names (ReHostGame); the table lasts for the process. */
    const ReHostGame *game;
    /* Optional. A script's Weapon_chg: equip the carried weapon `item` of `game`, or 0 for the host's
     * own weapon, and keep progress->equipped_weapon in step. An item not carried changes nothing. */
    void (*equip_weapon)(const char *game, uint16_t item);
    /* Optional. A script's screen fade layer `layer` (0-3) this frame (0 to 2 over everything but the
     * host's text, 0 on top; 3 over the room's picture and under its actors and masks: pe_re_scd_fade_over): a full-screen tile of colour r, g, b in the PS1 GPU's semi-transparency mode `blend` (0 half
     * each, 1 add, 2 subtract, 3 add a quarter), or blend -1 for none. Sent every frame the room runs. */
    void (*screen_fade)(unsigned layer, int blend, uint8_t r, uint8_t g, uint8_t b);
    /* Optional. A script's screen shake this frame: the picture moved dx pixels (negative left) and dy
     * (negative up), as RE2 shifts the drawn lines; 0, 0 for none. Sent every frame the room runs. */
    void (*screen_shake)(int dx, int dy);
    /* Optional. The pad's motors as the scripts drive them (Vib_set0/1, Vib_fade_set): the small one on
     * or off, the large one's power 0-255. Sent every frame the room runs; 0, 0 when they stop. */
    void (*rumble)(int small, int large);
    /* Optional. The scripts' player condition (RE2 Plc_heal, Poison_ck, Poison_clr): the host's player
     * to full life with no poison; is the player poisoned now; the poison gone (an immunity stays). */
    void (*player_heal)(void);
    int (*player_poisoned)(void);
    void (*player_cure_poison)(void);
    /* Optional. A script's line moves this frame (RE2 Sce_line_main): 240 entries each, screen line n
     * drawn from dy[n] lines further down and moved dx[n] pixels (dx <= 0, left); 0, 0 leaves a line as
     * it is. NULL, NULL when there are none. Sent every frame the room runs. */
    void (*screen_lines)(const int16_t *dx, const int16_t *dy);
    /* Optional. Actor floor shadows set by room scripts (RE2 Kage_set). Sent every frame the room runs;
     * NULL, 0 clears them. */
    void (*set_shadows)(const struct PeReActorShadow *shadows, int count);
    /* Optional. Per-camera room lighting (RDT LIT + RE2 Light_*_set / *2 edits) for actors.
     * Sent every frame the room runs; NULL clears it. */
    void (*set_room_light)(const struct PeReRoomLight *light);
    /* Optional. The doors room scripts place as models (RE2 Door_model_set): each the room's object
     * model `asset` at its place and angles. Sent every frame the room runs; NULL, 0 clears them. */
    void (*set_door_models)(const struct PeReDoorModelDraw *doors, int count);
    /* Optional. Detached or bursted actor mesh parts (RE2 0x7A Parts_bomb, 0x7B Parts_down).
     * Sent every frame the room runs; NULL, 0 clears them. */
    void (*set_part_fx)(const struct PeRePartFx *fx, int count);
    /* Optional. Room mirror plane (RE2 Mirror_set). NULL clears it. */
    void (*set_mirror)(const struct PeReMirror *mirror);
    /* Optional. A door transition as RE2 plays it (DOOR.C): with `on`, black in place of the room and its
     * actors, and in front of it the door file's models (each `asset`'s part `model`, at its place and
     * angles, colour `rgb` with 0x80 as made), seen from the door's own fixed camera (eye at x 10000 looking
     * at the origin, 290 pixels from the screen: DOOR.C Door_camera, SetGeomScreen) and lit by its own
     * lights (D_LIGHTMATRIX, D_COLORMATRIX, ambient 0x44 or 0x88 with attr2 0x1000). The scripts' screen
     * fades come through screen_fade as in a room. Sent every frame of the scene; on 0 ends it. */
    void (*door_scene)(int on, const struct PeReDoorModelDraw *doors, int count);
    /* Optional. A script's background scroll (RE2 Sce_scr_move, drawn by MAIN.C Swap_Cbuff): the room's
     * picture moved down `rows` lines (1-240) and the screen's top `rows` lines taken from the bottom rows
     * of `above`, the room's scroll picture (320 x 240 PS1 15-bit pixels, little-endian, row by row), or
     * black when `above` is NULL. The foreground masks move with the picture; the actors don't. 0 for
     * none. Sent every frame the room runs; `above` lasts until the next call. */
    void (*screen_scroll)(int rows, const uint8_t *above);
    /* Optional. Rounds loaded in the weapon in hand, the host's own weapon or a carried game's, 0 with
     * none in hand (RE2 Sce_Item_cmp reads the equipped item's count, 0 with nothing equipped). */
    int (*held_rounds)(void);
    /* Optional. The placements not to draw this frame, by bit (1u << slot, slots 0-31): RE2 draws a
     * character only while it stands in the area the shown camera covers (JOINT.C Joint_trans2 with
     * G.Cccut), so one in another camera's area, behind a wall, isn't seen. They still take part in the
     * room. Sent every frame the room runs; 0 hides none. */
    void (*set_hidden_actors)(uint32_t slots);
    /* Optional. The game's own item number for an equipment record that stands for one of its weapons
     * (RE2's weapon numbers), 0 for any other. */
    int (*weapon_item)(const void *weapon);
    /* Optional. The water surface under the player this frame (RE2 G.Player.Water, set by a water zone,
     * 0 for none). PLAYER.C's walk, run and back steps take a third off while Water < Ground - 500. */
    void (*set_player_water)(int water);
    /* Optional. Where a body part is as last drawn, for a work the scripts put on it (RE2 Super_set and
     * Super_on with Sup_no bit 7, which read pSin_parts_ptr[part].Workm): part `part` in the source game's
     * own numbering (RE2: its EMD's parts, 11 the weapon hand) of work `work` (0 the player, 1 the partner,
     * 2 + n enemy n). r is the part's rotation (column vectors, as libgte's RotMatrix builds one) and t its
     * place, both in room units. 1 when both are known; 2 when only t is (the body's own turn stands in);
     * 0 when the part isn't drawn. */
    int (*part_matrix)(unsigned work, unsigned part, double r[3][3], double t[3]);
    /* Optional. RE2's poison drain (PLAYER.C Player_move), called once every 31 frames while RE2's poison
     * lasts and the host's own has let go: one point of RE2's 200 life, taken as the host's player sees
     * life (a host with another scale takes the same share of its maximum). Never the last point. */
    void (*player_lose_life)(void);
    /* Optional. The shown camera's eye and the point it looks at, in room units (RE2 RCUT View_p and
     * View_r, read for SND.C Snd_se_3D's volumes). 1 when known, 0 when no camera is shown. */
    int (*camera_view)(double eye[3], double target[3]);
    /* Optional. Show the source game's own model of the weapon in the player's hand: `id` an imported
     * weapon's catalog ID ("re2:weapon/pl00w07"), NULL or "" the host's usual look. 0 when shown,
     * -1 when the host can't (the model isn't imported, or nothing draws looks). */
    int (*hold_weapon_look)(const char *id);
    /* Optional. 1 while a script's weapon change to 0 (RE2 Weapon_chg 0: Equip_item_id 0) has emptied the
     * player's hand and the player hasn't picked a weapon since, else 0. */
    int (*hand_empty)(void);
    /* Optional. Draw no weapon in the player's hand outside battles (1), or the usual one again (0).
     * 0 when done, -1 when the host can't. */
    int (*hide_weapon)(int hide);
    /* Optional. The room's scene objects to draw this frame (pe_re_scene_object.h): each a catalog model
     * at its place and turn, with how it is drawn and which of its faces to leave out, and the finer
     * pieces some of those faces are drawn as instead. Whatever the source game, the shared code has
     * already decided what shows; the host only draws it. Sent every frame the room runs; NULL, 0 clears
     * them. Both lists last until the next call. */
    void (*set_scene_objects)(const struct PeReSceneObject *objects, int count,
                              const struct PeReSurfacePiece *pieces, int npieces);
    /* Optional. 1 when the player's last step was a run, 0 a walk: RE2's footsteps differ (Snd_se_walk). */
    int (*player_running)(void);
    /* Optional. Room slots still owned by the field during a directed battle. */
    void (*battle_bystanders)(uint32_t slots, uint32_t alerts);
    /* Optional rich UI overlay (Phase C). When present and ui_present() returns 1, the host
     * renders PeReUiFrame directly and captures modal input; ui_poll() returns a normalized
     * PeReUiInput event once per edge/repeat. Returning 0 falls back to text dialogue. */
    int (*ui_present)(const struct PeReUiFrame *frame);
    int (*ui_poll)(int *out_delta, int *out_pane);
    void (*ui_hide)(void);
    /* Optional non-blocking field context prompt pill (NULL or !active hides). */
    void (*prompt_show)(const struct PeReFieldPrompt *prompt);
    /* Optional transactional guest weapon storage (Phase D). Store syncs exact loaded rounds and
     * ammo_item, unmounts from host equipment, and equips a valid fallback if equipped. Withdraw
     * mounts the stored weapon restoring exact loaded rounds and ammo_item without crediting
     * bonus ammo. Return 1 on commit, 0 on refusal/failure (leaving all state untouched). */
    int (*weapon_store)(const char *game, uint16_t item, char *say, size_t n);
    int (*weapon_withdraw)(const char *game, uint16_t item, char *say, size_t n);
    /* Optional constrained recovery (Phase E). Applies `heal_pct` (% of max HP, 0..100) and/or
     * `cure_poison` in field (`in_battle == 0`) or live battle (`in_battle == 1`).
     * Returns: 1 applied (caller consumes item once), 0 no effect (do NOT consume), -1 failed. */
    int (*player_recover)(int heal_pct, int cure_poison, int in_battle, char *say, size_t n);
    /* Optional native host menu handoff (Phase E): kind 0 = native gear/equip, 1 = abilities. */
    int (*open_native_menu)(int kind);
    /* Optional. A damage zone hurt the player in the field (RE2 Sce_Damage): `amount` of the source
     * game's life (RE2: of 200, a host with another scale takes the same share of its maximum), `kind`
     * the game's hit for it (RE2: the player's damage routine), `heading` the way she is pushed (away
     * from the zone's middle; 0 faces -z, 1024 -x, of 4096). The host takes the life, which may leave her
     * none (RE2: only less than none kills); the session plays her hit or her death and pushes her. Her
     * life left, in thousandths of her most (0: she dies), or -1 when the host can't (the session then
     * takes the life by player_lose_life). */
    int (*player_zone_hurt)(int amount, int kind, int heading);
    /* Optional. Walk the player by the source game's tank controls (pe_re_tank.h: up the way she faces,
     * down back, left and right turn her) with `rule`'s numbers, or by the host's own controls when NULL.
     * Sent every frame the room runs. */
    void (*set_tank_walk)(const struct PeReTankRule *rule);
    /* Optional. Draw the player at height `y` (the source game's, y down) until she next walks or is
     * placed on a floor: a script carries her between floors (a lift). Without it she changes floor at
     * the halfway point. */
    void (*set_player_height)(double y);
    /* Optional. A subtitle over the picture that waits for nothing, up until NULL. Sent every frame the
     * game runs, the same text while the same line is up. */
    void (*caption_show)(const char *text);
    /* Optional. The player earned `points` of the host's own upgrade points (PE1: BP) for a kill
     * (pe_re_shop.h); the host adds them up to its own limit. Without it kills pay none. */
    void (*add_points)(unsigned points);
    /* Optional. The player's level as the host shows it (PE1: Aya's, from 1), or 0 when not known. The
     * level band (pe_re_tuning.h) reads it; without it there is no band. */
    int (*player_level)(void);
    /* Optional. Does the player carry a gun (in hand or in the bag) that fires this ammo item of the
     * game's? The rare drop (pe_re_drops.h) picks only such ammo; without it nothing drops. */
    int (*ammo_carried)(uint16_t item);
    /* Optional. A kill dropped `rounds` of this ammo item: the host gives them through its ammo route and
     * carry cap and tells the player. 1 given; 0 refused (that type is full, or no gun for it). */
    int (*give_drop)(uint16_t item, unsigned rounds);
    /* Optional. A part made the carried weapon `from` into `to` (pe_re_item_rules.h weapon_recipe):
     * the host turns that owned weapon into `to` in place, loaded to its full magazine, still in hand if
     * it was, and keeps the change in the session's progress. 1 done; 0 refused, nothing changed.
     * Without it a part combines with nothing. */
    int (*weapon_upgrade)(const char *game, uint16_t from, uint16_t to, char *say, size_t n);
    /* Optional. A door leads to a room with these people in it, as set_placements and set_scene_actors
     * will give them when the door is through: a chance to read them from the disc meanwhile. An actor's
     * `bank` is the move set it plays, or the one the room keeps for it. `kinds`: every kind the room's
     * scripts can place, now or later on. Also before a new game's first room, and before a loaded save's
     * (then only `kinds`). */
    void (*room_ahead)(const char *game, const struct PeReEnemyPlacement *placements, int count,
                       const struct PeReSceneActor *actors, int scenes, const uint8_t *kinds, int others);
    /* Optional. The game's escape clock over the picture, in a room or a battle: its characters and the
     * message font's colour (pe_re_card.h), where the game prints it. NULL: none. */
    void (*show_clock)(const char *text, int colour);
    /* Optional. The vertical blanks so far, 60 a second (RE2 VSync(-1)); it may wrap. */
    uint32_t (*vblanks)(void);
    /* Optional. A 320 x 240 picture over the whole field, the player and the room not drawn (RE2's results
     * screen); NULL takes it off. 0, or -1 when the host can't show one now. */
    int (*show_picture)(const uint8_t *rgb24);
    /* Optional. A picture file a pack names, as RGBA32 (free *out_rgba): 1, or 0 when it can't be read. */
    int (*picture_file)(const char *path, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h);
    /* Optional, together. The window's size in pixels (0: none), and a picture of that size over all of it, above
     * show_picture's; NULL takes it off. 0, or -1 when the host can't show one now. */
    int (*window_size)(unsigned *out_w, unsigned *out_h);
    int (*show_window)(const uint8_t *rgba, unsigned w, unsigned h);
    /* Optional. The enemies' bodies as they stand now, by placement slot (pe_re_shape.h; `on` 0: as the model
     * is), each frame in a room. The host reads them until the next call; NULL, 0 ends that. Without it a body
     * that changes shape is drawn as its model lies on the disc. */
    void (*set_actor_shapes)(const struct PeReShape *shapes, int count);
    /* Optional. 1: the player isn't drawn in the room, nor what she holds, though her limbs are still placed
     * (part_matrix); 0: drawn again. */
    void (*hide_player)(int hide);
    /* Optional, the four together: pushing the room's things and climbing on them (pe_re_solid.h).
     * walk_asked: how the pad walks her (PE_RE_TANK_*, pe_re_tank.h), and the way that takes her; it counts once,
     * for the frame it was read in. hold_walk: 1, she isn't moved or turned by the pad, which walk_asked still
     * reads, but by walk_by, a step the room's walls can stop. climb_to: the climb `climb` shows and counts out,
     * to a place of the game's own, one floor up or some floors down; 1 when it starts. */
    int (*walk_asked)(int *heading);
    void (*hold_walk)(int hold);
    void (*walk_by)(double dx, double dz);
    int (*climb_to)(const char *asset, unsigned player, int facing, double x, double z, int floor);
    /* Optional. One frame of the game's death scene over the room or a battle in it (pe_re_diedemo.h), with the
     * words' picture `picture` (a Pictures asset); it stays until the next. NULL ends it. */
    void (*death_scene)(const struct PeReDieStep *step, const char *picture);
    /* Optional. The climb being shown (climb, climb_to), as the game counts its frames: 1, or 0 when she isn't at one. */
    int (*climb_frame)(struct PeReClimbFrame *out);
    /* Optional. The camera whose picture is up now, -1 when no room is shown: a battle in the room moves it on. */
    int (*shown_camera)(void);
    /* Optional. While the player chooses whom to fight: marks over the enemies chosen (`on`) and not (`off`), by
     * placement slot, with the one the choice is at (-1: none) set apart. Until the next call; 0, 0, -1 ends it. */
    void (*pick_marks)(uint32_t on, uint32_t off, int at);
    /* Optional. Beside battle_bystanders, whose every call ends it: those of the room who take no part in the
     * battle and never will (a body, somebody hurt), by placement slot, and RE_HOST_PARTNER for the partner
     * (placement slot 0xFF), whose shadow set_shadows keeps. Drawn as they are, with no mark on them. */
    void (*battle_onlookers)(uint32_t slots);
    /* Optional. The way she faces in the battle in the room, as player_pose gives it: -1 when there is none. */
    int (*battle_facing)(void);
    /* Optional. She fires the gun in hand in a room, with no battle on: a round leaves it, 1; 0 when it is empty, or no gun. */
    int (*fire_round)(void);
    /* Optional. All non-empty per-type ammo reserve pools for the Item Box (exact round counts). */
    int (*ammo_entries)(const char *game, ReRoundEntry *out, int max);
    /* Optional. Atomically drain one ammo reserve pool for Item Box storage (sets *out_count). 1 on ok, 0 on fail. */
    int (*ammo_store)(const char *game, uint16_t item, unsigned *out_count, char *say, size_t n);
    /* Optional. Up to `count` rounds from the Item Box into reserve, one for one (no difficulty scaling): how many it took,
     * 0 when none fit. The rest stay in the box. */
    int (*ammo_withdraw)(const char *game, uint16_t item, unsigned count, char *say, size_t n);
    /* Optional. Free slots in the host's native bag (>= 0), or -1 if the host has no separate bag limit. */
    int (*bag_free_slots)(void);
    /* Optional. Beside pick_marks: the choice itself, a card for each enemy (pe_re_battle_pick.h), in the subtitle's
     * place. Sent every frame of it, NULL as it ends. 1 when it is up; 0: the choice is told by caption_show instead. */
    int (*pick_show)(const struct PeRePickView *view);
    /* Optional. 1 while the host's own bag holds everything in the pocket, to use and mix there: the status screen then
     * leaves its Inventory out. 0, or no such bag: it lists them. */
    int (*items_in_bag)(void);
    /* Optional. Beside set_tank_walk: with tank walk on, back and the run button turn her round by `rule`
     * (pe_re_quick_turn.h), NULL for no quick turn. Sent every frame the room runs. */
    void (*set_quick_turn)(const struct PeReQuickTurnRule *rule);
    /* Optional. With the host's own walk by the screen (tank walk off): steer her round edges she only
     * clips and turn her toward the way she walks by `rule` (pe_re_steer.h; a zero part is left off),
     * NULL for neither. Sent every frame the room runs. */
    void (*set_steer)(const struct PeReSteerRule *rule);
    /* Optional. Beside part_matrix: the turn of part `part` on the part it hangs from, as the clip now drawn has it
     * (x, y, z in 4096ths, as the clip stores them), without the turn the scripts give a neck. 1 when known. */
    int (*part_angles)(unsigned work, unsigned part, int16_t out[3]);
    /* Optional. While a scene has the player: how far her head is turned from her pose, as PeReSceneActor.neck_yaw and
     * neck_pitch turn the others' (4096ths; 0, 0 not at all). Sent every frame the room runs. */
    void (*set_player_neck)(int yaw, int pitch);
    /* Optional. The player's life in the host's own points, and that much of it again (never more than the most, nor
     * none), poisoned or not: what she had before somebody else was played, and has again after (pe_re_aside.h). */
    int (*player_life)(void);
    void (*set_player_life)(int life, int poisoned);
    /* Optional. Somebody else is played (PeReGamePack.sub_players): the player's number `id` and her body, an enemy kind,
     * which is drawn in place of the host's player, moving as she moves. The host's player then takes the part of the
     * game's own player `main`, if a scene has that person in it. `body` 0: the player is herself. `traits`: how
     * being that person differs in the host's own fights (RE_STAND_IN_*). */
    void (*set_stand_in)(unsigned body, unsigned id, unsigned main, unsigned traits);
    /* Optional. In a battle: where part `part` of the game's own player (its numbering, as pe_re_scd_human_joint reads
     * it) is on the host's player as she is drawn now: `x` and `z` in the room, `up` over her feet in the room's units.
     * 1, or 0 with no battle or no joint of hers for it. Blood a blow starts on her goes there and moves with it
     * (pe_re_ride.h); without it, at the game's own height over her feet. */
    int (*battle_player_part)(unsigned part, double *x, double *z, double *up);
    /* Optional. How the host's own menus are to show who is played, sent with set_stand_in: her name, and her portrait:
     * the first picture of the imported record `picture`, `at`: which of its palettes, then u, v, w, h. All NULL: the player is herself. */
    void (*stand_in_look)(const char *name, const char *picture, const uint8_t at[5]);
    /* Optional. What somebody else who has only her own things (RE_STAND_IN_OWN_THINGS) wears in the host's fights: as good as
     * the plainest armour the host has, by this name and with this line on it. Both NULL: nothing. Sent with set_stand_in. */
    void (*stand_in_armor)(const char *name, const char *about);
    /* Optional. And what one with no weapon has in its place, where the host has no fight without one: it can't attack, and her
     * hand is empty. Both NULL: she has a weapon. Sent with set_stand_in. */
    void (*stand_in_hands)(const char *name, const char *about);
    /* Optional. Whoever is played does `gesture` now (pe_re_gesture.h), over whatever she is doing. 1, or 0 when she can't. */
    int (*stand_in_gesture)(const struct PeReGesture *gesture);
    /* Optional. In the host's fights whoever is played throws something in place of a shot, with this movement, and an enemy
     * it hits is out of the fight for a while. NULL: she doesn't. Sent with set_stand_in. */
    void (*stand_in_throws)(const struct PeReGesture *gesture);
    /* Optional. In the host's fights whoever is played, free of an enemy that held her, doesn't throw it off: she ducks away behind
     * it with this movement, and it loses her for a while. NULL: she throws it off. Sent with set_stand_in. */
    void (*stand_in_slips)(const struct PeReGesture *gesture);
    /* Optional. Part `part` of whoever is played as last drawn: its place in the room, and its turn as the same part of the
     * game's own player has it (part_matrix knows the place alone, the host's body lying on other axes). 1 when known. */
    int (*player_limb)(unsigned part, double r[3][3], double t[3]);
} ReHost;

/* The host links exactly one implementation. The table lasts for the process. */
const ReHost *re_host(void);

#endif
