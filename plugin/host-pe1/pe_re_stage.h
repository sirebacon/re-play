#ifndef PE_RE_STAGE_H
#define PE_RE_STAGE_H
/* An imported room on the field screen (grown from the pe_rooms prototype): its picture for one
 * camera behind everything, its foreground masks at depth, the game's own camera for drawing Aya,
 * and her position walked in the room's coordinates against its collision. Aya's native position
 * stays where the PE room put her; only her drawing moves. RE2 cameras and collision so far. */
#include <stdint.h>

#include "pe_imp_logic.h"
#include "pe_imp_room.h"
#include "pe_services.h"
#include "re_play_api.h"

void pe_re_stage_init(const char *mod_id, const char *store);
/* Show room `room_id` ("re2:room/100") from `camera`, collision of `floor` from `logic`. `place`:
 * put the player at (x, z) facing `facing`; else find a free spot on the floor in view. 0, or -1
 * with why. */
int pe_re_stage_show(const char *room_id, const PeImpRoomLogic *logic, int camera, int floor, int place, double x,
                     double z, int facing, char *why, size_t n);
struct PeReTankRule;
struct PeReQuickTurnRule;
struct PeReSteerRule;
const char *pe_re_stage_store(void);         /* the import folder */
void pe_re_stage_set_height(double y);   /* her height until she walks or is placed again */
void pe_re_stage_set_tank_walk(const struct PeReTankRule *rule);   /* tank controls by the rule's numbers, NULL off */
void pe_re_stage_set_quick_turn(const struct PeReQuickTurnRule *rule);   /* with tank walk: back and run turn her round, NULL off */
void pe_re_stage_set_steer(const struct PeReSteerRule *rule);   /* walking by the screen: round edges and turning, NULL off */
void pe_re_stage_set_player_water(int water);     /* RE2 G.Player.Water: wading slows her a third */
int pe_re_stage_player_running(void);               /* her last step was a run, by the length PE gave it */
const char *pe_re_stage_game(void);                /* the game of the last room shown, "" before any */
void pe_re_stage_hide(void);                       /* the PE room's own picture and camera back */
int pe_re_stage_active(void);                      /* shown, with the player walking */
void pe_re_stage_player(double *x, double *z, int *facing);
int pe_re_stage_floor(void);                       /* the floor she's on now (ramps change it) */
int pe_re_stage_to_ramp(void);                     /* testing: the foot of the next slope or stairs; 0 if none */
void pe_re_stage_place(double x, double z);        /* move the player (testing) */
void pe_re_stage_face(int facing);                 /* turn her (testing; 0 faces -z) */
int pe_re_stage_blocked(double x, double z);       /* a wall at (x, z) on her floor (testing) */
const PeRe2RoomCollision *pe_re_stage_collision(void);
void pe_re_stage_set_masks(int on);
void pe_re_stage_set_mask_groups(const uint8_t groups[16]);
void pe_re_stage_set_placement_markers(int on);
void pe_re_stage_set_placement_meshes(int on);
void pe_re_stage_set_placement_idle(int on);
void pe_re_stage_set_placements(const PeReEnemyPlacement *placements, int count);
struct PeReSceneActor;
/* Read the next room's people in the background (pe_re_ahead.h). */
void pe_re_stage_room_ahead(const char *game, const PeReEnemyPlacement *placements, int count,
                            const struct PeReSceneActor *actors, int scenes, const uint8_t *kinds, int others);
struct PeReEffect;
struct PeReActorShadow;
struct PeReDoorModelDraw;
struct PeReRoomLight;
void pe_re_stage_set_effects(const PeImpRoomLogic *logic, const struct PeReEffect *effects, int count);
void pe_re_stage_set_shadows(const struct PeReActorShadow *shadows, int count);
void pe_re_stage_set_door_models(const struct PeReDoorModelDraw *doors, int count);
struct PeReSceneObject;
struct PeReSurfacePiece;
void pe_re_stage_set_scene_objects(const struct PeReSceneObject *objects, int count,
                                   const struct PeReSurfacePiece *pieces, int npieces);
/* A door's scene (ReHost.door_scene): black in place of the room, the door file's models in front. */
void pe_re_stage_door_scene(int on, const struct PeReDoorModelDraw *doors, int count);
void pe_re_stage_set_room_light(const struct PeReRoomLight *light);
int pe_re_stage_climb(int pressed, const char *asset, unsigned player);
/* ReHost.climb_to, walk_asked, hold_walk and walk_by */
struct PeReClimbFrame;
int pe_re_stage_climb_frame(struct PeReClimbFrame *out);
int pe_re_stage_climb_to(const char *asset, unsigned player, int facing, double x, double z, int floor);
int pe_re_stage_walk_asked(int *heading);
void pe_re_stage_hold_walk(int hold);
void pe_re_stage_walk_by(double dx, double dz);
int pe_re_stage_to_ledge(int *camera);
void pe_re_stage_set_scene_actors(const struct PeReSceneActor *actors, int count);
void pe_re_stage_set_hidden_actors(uint32_t slots);
/* ReHost.part_matrix: a body part as last drawn (work 0 the player, 1 the partner, 2 + n enemy n) */
/* A room body as last drawn, in the fight too: 0 if it isn't now. Its kind and move, its turn, and its floor's height */
typedef struct { int kind, move, dir, unseen; double floor; } PeReDrawnBody;
int pe_re_stage_drawn_body(unsigned slot, PeReDrawnBody *out);
int pe_re_stage_drawn_part(unsigned slot, unsigned part, double r[3][3], double t[3]);
const PeImpAnimation *pe_re_stage_enemy_moves(int kind);       /* the held room's; NULL without */
int pe_re_stage_part_matrix(unsigned work, unsigned part, double r[3][3], double t[3]);
int pe_re_stage_player_limb(unsigned part, double r[3][3], double t[3]);   /* ReHost.player_limb */
/* ReHost.part_angles: that part's own turn in the clip drawn, without the scripts' turn of a neck (Aya: of the clip laid
 * on her; none in her own poses) */
int pe_re_stage_part_angles(unsigned work, unsigned part, int16_t out[3]);
void pe_re_stage_set_stand_in(unsigned body, unsigned id, unsigned main);   /* ReHost.set_stand_in */
void pe_re_stage_stand_in_wears(int on);     /* what hangs on her shows */
void pe_re_stage_set_player_neck(int yaw, int pitch);   /* ReHost.set_player_neck */
/* ReHost.camera_view: the shown camera's eye and look-at point, 0 with none shown */
int pe_re_stage_camera_view(double eye[3], double target[3]);
/* A door's transition: the picture's brightness (128 full, 0 black), a black curtain in front of
 * everything (Aya too), and no walking while `hold`. */
/* What a room draws at most of a body (RE2's largest, the lift's beast EM34, has 1913 triangles) and of a part
 * come off one (the Super Tyrant's chest has 308): pe_re_shape_test.c checks them against the disc. */
#define PE_RE_STAGE_BODY_TRIANGLES 2048
#define PE_RE_STAGE_PART_TRIANGLES 512
void pe_re_stage_hide_player(int hide);
void pe_re_stage_set_player_clip(const char *asset, unsigned move, unsigned player, unsigned frame, int loop,
                                 int reverse);
struct PeReMirror;
struct PeRePartFx;
void pe_re_stage_set_mirror(const struct PeReMirror *mirror);
void pe_re_stage_set_part_fx(const struct PeRePartFx *fx, int count);
void pe_re_stage_scene_controls(int locked, int move_mode);
void pe_re_stage_screen_shake(int dx, int dy);
void pe_re_stage_rumble(int small, int large);
void pe_re_stage_screen_lines(const int16_t *dx, const int16_t *dy);
void pe_re_stage_screen_scroll(int rows, const uint8_t *above);
void pe_re_stage_screen_fade(unsigned layer, int blend, uint8_t r, uint8_t g, uint8_t b);
void pe_re_stage_fade(int shade, int curtain, int hold);
void pe_re_stage_show_clock(const char *text, int colour);   /* re_host show_clock */
/* Aya's size in the room, percent of an RE person's height (100: as tall as Leon). */
void pe_re_stage_set_size(int percent);
void pe_re_stage_collision_id(unsigned slot, unsigned id);   /* a script's wall switch (Sca_id_set) */
double pe_re_stage_scale(void);
/* In battle (the backdrop on): show another camera of the room. 0, or -1. */
int pe_re_stage_battle_camera(int camera);
/* The camera whose picture is up, -1 when no room is shown. */
int pe_re_stage_shown_camera(void);
void pe_re_stage_pick_marks(uint32_t on, uint32_t off, int at);
/* Aya's neck above her feet as she stands now, in room units; her body's middle (765) while it can't be read */
double pe_re_stage_aya_neck_up(void);
/* 1 when a battle is on in the room and that place in it (room units) is outside the area of the camera shown:
 * RE2 draws no enemy or effect there (JOINT.C Joint_trans2, TRANS.C) */
int pe_re_stage_battle_hides(double x, double z);
/* In battle: host <-> room positions by the backdrop's mapping. 0, or -1 with no backdrop. */
const PeImpModel *pe_re_stage_enemy_model(int kind);   /* the held room's, every part of it; NULL without one */
int pe_re_stage_battle_point(int to_room, double x, double z, double *out_x, double *out_z);
/* The room a battle is fought in, for its walking areas (pe_re_scd_area, pe_re_scd_way); NULL without one */
const PeImpRoomLogic *pe_re_stage_battle_room(void);
/* In battle: mark id (0 .. PE_RE_STAGE_MARKS - 1) of kind PE_RE_MARK_* at a host position; 0 clears it. */
void pe_re_stage_battle_bystanders(uint32_t slots, uint32_t alerts);
void pe_re_stage_battle_onlookers(uint32_t slots);
int pe_re_stage_battle_facing(void);
struct PeReGesture;
int pe_re_stage_stand_in_gesture(const struct PeReGesture *gesture);      /* ReHost.stand_in_gesture */
/* What she throws in it goes for this place in the battle (the host's), as long as it is in her hand */
void pe_re_stage_gesture_to(double x, double z);
int pe_re_stage_gesture_state(void);            /* PE_RE_GESTURE_*, MEETS and BROKEN told once */
#define PE_RE_STAGE_MARKS 8
#ifndef PE_RE_MARK_TARGET
#define PE_RE_MARK_TARGET 1   /* the chosen target: an edge arrow while it is off the picture (D10) */
#define PE_RE_MARK_WINDUP 3
#define PE_RE_MARK_CUE 2      /* active enemy triangle */
#endif
void pe_re_stage_battle_mark(int id, int kind, double x, double z);
/* In battle, the parts of room enemy `slot`'s body an effect is on now (bit n: part n), and where such a part
 * is: its joint and its three axes' ends (`arm` host units out), at host positions. Off: no effect shows on it. */
uint32_t pe_re_stage_battle_parts(unsigned slot);
void pe_re_stage_battle_part(unsigned slot, unsigned part, const double joint[3], double axis[3][3], double arm);
void pe_re_stage_battle_parts_off(unsigned slot);
/* What grows on an enemy's body, a model of its own standing at one of its parts: where in the room, turned how, and the
 * angles of its parts. `list` is asked for them each time the room is drawn, once the enemies in it are */
enum { PE_RE_GROWN_PARTS = 4, PE_RE_GROWN_MAX = 64 };
typedef struct {
    uint8_t kind, plain;                                /* plain: at its own colours, as the fight draws its foes */
    double at[3], m[3][3];
    int16_t angle[PE_RE_GROWN_PARTS][3];
    double size;                                        /* of the model's own, 0: that */
    uint8_t tinted, rgb[3];                             /* drawn in that colour, 128: as its picture is */
    uint8_t loose, gone;                                /* parts (bits) off it, where `off` has them; parts no longer drawn */
    struct { double at[3], m[3][3]; } off[PE_RE_GROWN_PARTS];
} PeReGrown;
void pe_re_stage_grows(int (*list)(PeReGrown *out, int most));
int pe_re_stage_grown_pose(const PeReGrown *g, double at[PE_RE_GROWN_PARTS][3], double m[PE_RE_GROWN_PARTS][3][3]);
int pe_re_stage_grown_joints(const PeReGrown *g, double at[PE_RE_GROWN_PARTS][3]);   /* where its parts are; how many */
/* A part of an enemy's model coming apart into its faces: each face of model `kind`'s part `part` out along its first
 * corner's normal by `push` on each axis (the normal's >> 10 times it, in the model's own units), all of it the one
 * colour `rgb` (128: as its picture is) and unlit. `at`: its joint in the room; `m` turns the model's own units into the
 * room's. `list` is asked for them each time the room is drawn, once the enemies in it are; up to 4 lists. */
enum { PE_RE_SCATTERS_MAX = 32 };
typedef struct {
    uint8_t kind, part, rgb[3];
    double at[3], m[3][3], push;
} PeReScatter;
void pe_re_stage_scatters(int (*list)(PeReScatter *out, int most));
/* An electric bolt over the battle between two host-unit floor points, for `frames` frames. */
void pe_re_stage_battle_bolt(double x0, double z0, double x1, double z1, int frames);
int pe_re_stage_in_view(double x, double y, double z);                    /* room units per PE unit, for the status line */
void pe_re_stage_shutdown(void);
int pe_re_stage_movie_start(const char *asset, unsigned start_sector, unsigned last_frame, int silent);
int pe_re_stage_movie_tick(void);
void pe_re_stage_movie_stop(void);
/* A 320 x 240 RGB24 picture over the whole field, NULL to take it off: 0, or -1 when it can't show. */
int pe_re_stage_show_picture(const uint8_t *rgb24);
/* ReHost.death_scene: a frame of the game's death scene (pe_re_diedemo.h), NULL to end it; end(0) when the room isn't
 * shown after it. hide: the room enemies it leaves out, by slot. */
struct PeReDieStep;
struct PeReRoomLight;
void pe_re_stage_death_scene(const struct PeReDieStep *step, const char *picture);
void pe_re_stage_death_end(int restore);
void pe_re_stage_death_hide(uint32_t slots);
struct RenderNativeTag;
void pe_re_stage_death_bodies(const struct RenderNativeTag *ordering, int slot);   /* as each body is drawn */
/* The lights of the room's camera */
void pe_re_stage_room_light(struct PeReRoomLight *out);
/* In battle: a host position in the room, 0, or -1 with no battle; where Aya's joint for part `part` of the game's
 * person is in the room, 1, or 0 when it has none */
int pe_re_stage_battle_place(const double host[3], double room[3]);
/* An enemy's step in a battle, from `x`, `z`: what the room's walls leave of it (`radius` in the room's units). 1 when
 * they took some */
int pe_re_stage_battle_slide(double x, double z, double radius, double step[2]);
/* A battle puts Aya somewhere else this frame: no wall between stops her */
void pe_re_stage_battle_put(void);
int pe_re_stage_battle_aya_part(unsigned part, double room[3]);
int pe_re_stage_battle_player_part(unsigned part, double *x, double *z, double *up);   /* ReHost.battle_player_part */
struct PeReShape;
void pe_re_stage_set_actor_shapes(const struct PeReShape *shapes, int count);   /* ReHost.set_actor_shapes */
const struct PeReShape *pe_re_stage_actor_shape(int slot);                      /* the one the room has for that placement, NULL: none */
/* Title screen RGB24 (320x240) movie keyframe and attract playback. */
int pe_re_stage_title_movie_frame(const char *asset, unsigned frame_index, uint8_t *rgb24_320x240);
int pe_re_stage_title_movie_start(const char *asset);
int pe_re_stage_title_movie_tick(uint8_t *rgb24_320x240, unsigned dt_ms);
void pe_re_stage_title_movie_stop(void);
/* RE2's save screen (pe_re_card.h) over PE's card dialog, just opened with Menu_OpenRe2CardSave: 1,
 * or 0 (PE's own screen) without the imported background and font or outside RE2's rooms. It closes
 * itself with the dialog. `arrange`: the game is RE2's Arrange (the screen's "Arrange" mark). */
int pe_re_stage_card_open(int arrange);
/* Each title frame while RE-Play's load screen was asked for: 1 RE2's load screen is shown, 0 the
 * card dialog isn't open (or has closed), -1 RE2's pictures weren't imported (PE's dialog shows). */
int pe_re_stage_title_card(void);
int pe_re_stage_title_picture(const char *asset, unsigned palette_row, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h);
/* Skip host PE room background tiles and cover the field with black between RE loads/movies. */
void pe_re_stage_set_blackout(int on);

/* A battle trip: the room shown now (its picture, camera, Aya's place) is armed as the backdrop
 * for the battle that follows in a PE room; during that battle it replaces the PE room's picture
 * and camera. 1 when armed (the room must be shown). Release it when the trip ends. */
int pe_re_stage_backdrop_arm(void);
void pe_re_stage_backdrop_release(void);
int pe_re_stage_backdrop_shown(void);
/* RE2's ammo types (pe_re_ammo.c), registered with "ammo_types" once it is up. */
void pe_re_ammo_register(void);
struct ItemDataRecord;
const char *pe_re_weapon_ammo_type(const struct ItemDataRecord *weapon);
int pe_re_ammo_pickup(const char *game, uint16_t item, unsigned count);
/* A rare drop's rounds (already the preset's), under the carry cap: as pe_re_ammo_pickup */
int pe_re_ammo_drop(const char *game, uint16_t item, unsigned count);
int pe_re_ammo_carried(const char *game, uint16_t item);
const char *pe_re_ammo_label(const char *game, uint16_t item);   /* its type's name, or NULL */
#include "re_host.h"
int pe_re_ammo_entries(const char *game, ReRoundEntry *out, int max);
int pe_re_ammo_store(const char *game, uint16_t item, unsigned *out_count, char *say, size_t n);
int pe_re_ammo_withdraw(const char *game, uint16_t item, unsigned count, char *say, size_t n);
/* RE-Play's battle rewards on PE1 (pe_re_rewards_pe1.c): the reward_rules service and the reward filter */
void pe_re_rewards_hooks(const char *mod_id);
int pe_re_rewards_give_drop(uint16_t item, unsigned rounds);
int pe_re_rewards_ammo_carried(uint16_t item);

#endif
