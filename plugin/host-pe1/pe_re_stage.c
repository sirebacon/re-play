/* An imported room on the field screen. See pe_re_stage.h. Grown from the pe_rooms prototype:
 * PE's own background tiles are skipped (PE_HOOK_FIELD_BACKGROUND stage 0) and the room's picture
 * is drawn behind everything (stage 1), uploaded as a 15-bit image where PE keeps its background
 * pages (320,256)-(639,495), as two textured quads at the far end of the ordering table. The RE2
 * camera (RID) drives the native actor renderer (PE_HOOK_FIELD_CAMERA) and the foreground cutouts
 * are linked at their PRI depths. Movement (PE_HOOK_FIELD_MOVE) walks a separate position in the
 * room's coordinates against its collision (SCA). Desktop only for now. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psyz/video.h>
#include <psyz/audio.h>
#include <SDL3/SDL.h>

#include "pe_re_tex_slots.h"
#include "pe_re_ahead.h"
#include "pe_re_aya_hand.h"
#include "pe_re_clips.h"
#include "pe_re_sound_tables.h"
#include "pe_re_stage.h"
#include "pe_re_walls.h"
#include "re_host.h"
#include "pe_re_stage_internal.h"
#include "pe_re_stage_touch.h"
#include "pe_re_card_saves.h"
#include "pe_re_session.h"
#include "pe_re_story.h"
#include "pe_re_story_files.h"
#include "pe_re_game_pack.h"
#include "pe_re_battle.h"
#include "pe_re_card.h"
#include "pe_re_scene_object.h"
#include "pe_re_walk_axes.h"
#include "pe_re_tank.h"
#include "pe_re_quick_turn.h"
#include "pe_re_steer.h"
#include "pe_re_box.h"
#include "pe_re_depth_pe1.h"
#include "pe_re_gesture.h"
#include "pe_re_host_sprites.h"
#include "pe_re_hd.h"
#include "pe_re_shapes.h"
#include "pe_re_mount.h"
#include "pe_re_spare.h"
#include "pe_re_player_move.h"
#include "pe_re_mirror.h"
#include "pe_re_mirror_pe1.h"

#include "pe_imp.h"
#include "pe_imp_mdec.h"
#include "pe_imp_pictures.h"
#include "pe_imp_pe.h"
#include "pe_actor_texture_pages.h"
#include "pe1/entity_frame_update.h"
#include "pe1/battle_runtime.h"
#include "pe1/battle_start.h"
#include "pe_imp_rdt.h"
#include "pe_imp_room.h"
#include "re_encounter_rooms.h"
#include "re_play_api.h"
#include "pe_mod_host.h"
#include "pe_game.h"
#include "pe1/boot_display.h"
#include "pe1/field_movement.h"
#include "pe1/battle_ailment.h"
#include "pe1/aya.h"
#include "pe1/game_state.h"
#include "pe1/memcard.h"
#include "pe1/geom_state.h"
#include "pe1/pad_state.h"
#include "pe1/player_entity.h"
#include "pe1/psyq_gpu.h"
#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_hooks.h"
#include "pe_model.h"
#include "pe_model_view.h"
#include "pe_model_hd.h"
#include "pe_tex_api.h"
#include "pe_vram_api.h"

/* Every image put into texture memory and every wait for the drawing counts toward the frame's cost
 * (pe_frame_cost.h). A macro naming itself isn't expanded again, so these call the real ones. */
#include "pe_frame_cost.h"
#define SDL_OpenAudioDeviceStream(device, spec, callback, user) \
    (pe_cost_note(PE_COST_AUDIO_OPEN, 1), SDL_OpenAudioDeviceStream(device, spec, callback, user))

/* libetc's callback declarations conflict with the native PE callbacks. */
enum { PE_RE_PAL = 1 };

#define VRAM_X 320
#define VRAM_Y 256
#define PIC_W 320
#define PIC_H 240
#define FIELD_H 224
#define PIC_TOP ((PIC_H - FIELD_H) / 2)
#define PIC_SPLIT (PIC_W / 2)
#define ROOM_BACKGROUND_OT PE_RE_PE1_BACKDROP
#define FIELD_UI_OT_LAST PE_RE_PE1_UI_LAST
#define RE_PERSON_HEIGHT 3037.0  /* an RE2 person, standing, in room units (Leon's mesh, the model audit) */
#define PE_AYA_BANK 10           /* her day-1 bundle: the model measured for her height */
#define AYA_ROOM_RADIUS PE_RE_PLAYER_WIDTH
#define FIELD_MESH_TRIANGLES PE_RE_STAGE_BODY_TRIANGLES
/* One 128-pixel column of an RE2 atlas (one native texture page): 64 words of 8-bit texels. */
#define FIELD_TEX_COLUMNS 4
#define FIELD_TEX_COLUMN_WORDS 64
#define FIELD_TEX_WORDS (FIELD_TEX_COLUMNS * FIELD_TEX_COLUMN_WORDS)
#define FIELD_TEX_HEIGHT 256
#define FIELD_CLUT_ROWS 16
#define FIELD_TEXTURE_SLOTS 11
#define BACKDROP_SETTLE 10       /* frames Aya stands still before the battle's camera is fixed */
#define FIELD_TURN_RADIANS (6.283185307179586 / 4096.0)

typedef struct RoomMaskPacket {
    RenderTexturedQuad quad[2];
    uint16_t depth;
    int16_t shift[2][2];                 /* per draw slot: how far it is moved now (shake, line moves) */
    int16_t scrolled[2];                 /* per draw slot: the background scroll its texture rows follow */
    uint8_t off[2];                      /* per draw slot: scrolled below the screen */
} RoomMaskPacket;

static const char *s_store;
static int s_show, s_foreground = 1, s_view, s_size = 100, s_host_blackout;
/* RE room units per PE unit: Aya is drawn at her own size, the room divided by this, so it sets her
 * size in the room. Measured from her model so she stands as tall as an RE person (pe_re_scale). */
static double s_scale, s_aya_height;
#define RE_UNITS_PER_PE_UNIT s_scale
static RenderTexturedQuad s_quads[2][2];               /* per draw slot: left and right halves */
static RenderTexturedQuad s_curtain_quads[2][2];       /* black, in front of everything */
/* The scripts' screen fades (re_host screen_fade): a blended full-screen tile each, as RE2's
 * System_trans draws them: 0 to 2 over everything but the text, 3 over the picture and under the actors. */
static struct { int on, blend; u8 r, g, b; } s_fade[4];
static RenderModeTilePacket s_fade_tiles[2][4];
/* The scripts' screen shake (re_host screen_shake): the room picture and its foreground masks move by it
 * for the frame. PE's own Aya and text stay put, and so do the meshes and effects drawn into the room
 * (their projection also decides what's in view). */
static int s_shake[2];
/* The scripts' line moves (re_host screen_lines): RE2 screen line n shows picture row n + dy, moved dx
 * pixels (dx <= 0). The picture is drawn in strips of lines that move alike; each mask moves as its
 * middle line does. */
#define RE_LINES 240
static int s_lines_on;
static int16_t s_line_dx[RE_LINES], s_line_dy[RE_LINES];
static RenderTexturedQuad s_line_quads[2][2 * FIELD_H];
/* The scripts' background scroll (re_host screen_scroll, RE2 Sce_scr_move as Swap_Cbuff loads it): the
 * picture in texture memory is the room's picture moved down s_scroll_rows lines, with the bottom of
 * the room's scroll picture above it. Forgotten (0) whenever the plain picture goes back up, so the
 * next call puts the scroll back. */
static int s_scroll_rows;
static const uint8_t *s_scroll_above;
static uint16_t *s_scroll_pixels;
static void forget_scroll(void) { s_scroll_rows = 0, s_scroll_above = NULL; }
/* Actor floor shadows (re_host set_shadows, RE2 Kage_set): feathered 8-triangle subtractive ovals. */
#define SHADOW_SEGMENTS 8
typedef struct {
    RenderNativeTag tag;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u8 r1, g1, b1, pad1;
    s16 x1, y1;
    u8 r2, g2, b2, pad2;
    s16 x2, y2;
} ShadowGouraudTri;
typedef struct {
    RenderDrawModePacket mode;
    ShadowGouraudTri tri;
} ShadowTriPacket;
static PeReActorShadow s_shadows[PE_RE_LOOK_ACTORS];
static int s_shadow_count;
static ShadowTriPacket s_shadow_tris[2][PE_RE_LOOK_ACTORS * SHADOW_SEGMENTS];
/* Per-camera room lighting (re_host set_room_light, RDT LIT + Light_*_set(*2)). */
static PeReRoomLight s_room_light;
static RenderLightColor s_saved_room_light;
static u8 s_saved_aya_shade, s_saved_aya_light_up, s_saved_aya_light_down;
static int s_room_light_saved;
/* The light the people, the enemies and Aya are drawn with: the cut's, with a shot's flash in it while one is on
 * (pe_re_gun_light.h). Doors and the room's objects keep the cut's own. */
static const PeReRoomLight *bodies_light(void) {
    static PeReRoomLight scratch;
    return pe_re_light_bodies(&s_room_light, &scratch);
}

static void restore_room_light(void) {
    if (s_room_light_saved) {
        g_GeomScroll.state.position.lightTint = s_saved_room_light;
        if (g_PlayerEntity) {
            g_PlayerEntity->render_object.shade = s_saved_aya_shade;
            g_PlayerEntity->render_object.lightPositiveY = s_saved_aya_light_up;
            g_PlayerEntity->render_object.lightNegativeY = s_saved_aya_light_down;
        }
        s_room_light_saved = 0;
    }
}
/* RE2 lays the player's own shadow on the room's floor (set_shadows, work 0), so PE's own under Aya (an actor's
 * flag 0x400 turns it off) is off while the room has hers: one shadow, not two. Back when it has none, or on Stop. */
static FieldActor *s_aya_shadow_off;
static void aya_pe_shadow(int off) {
    if (s_aya_shadow_off && s_aya_shadow_off != g_PlayerEntity) s_aya_shadow_off = NULL;   /* another scene's */
    if (off && g_PlayerEntity && !s_aya_shadow_off && !(g_PlayerEntity->flags & 0x400)) {
        g_PlayerEntity->flags |= 0x400;
        s_aya_shadow_off = g_PlayerEntity;
    } else if (!off && s_aya_shadow_off) {
        s_aya_shadow_off->flags &= ~0x400u;
        s_aya_shadow_off = NULL;
    }
}
typedef StageFlatTile BlackoutTile;
static BlackoutTile s_blackout_tile[2];

void pe_re_stage_set_blackout(int on) { s_host_blackout = on != 0; }
static int s_shade = 128, s_curtain, s_hold;           /* a door's fade: picture brightness, black, no walking */
static uint16_t *s_original_picture;
/* T0-12: RE-Play's pictures (rooms, movies, the save card, scroll, battles) write over PE's own room
 * picture in the game's texture memory. Each upload of RE-Play's pixels holds that part first, so the
 * log says when the game or another mod writes there too; the hold ends where PE's own pixels go back
 * (pe_vram_api.h). */
static PeVramHold s_picture_hold;
static void picture_upload(RECT *r, void *pixels) {
    pe_vram_hold(&s_picture_hold, "re_play", "room picture", r->x, r->y, r->w, r->h, PE_TEX_SCOPE_SESSION,
                 PE_VRAM_HOLD);
    LoadImage(r, pixels);
}
static void picture_give_back(RECT *r, void *pixels) {
    LoadImage(r, pixels);   /* vram: give back. PE's own pixels, then the hold ends */
    pe_vram_unhold(&s_picture_hold);
}
static uint16_t *s_picture;                            /* the room's picture as uploaded, kept for battles */
/* The room behind a battle: the trip's fight takes place in a PE room, but its picture is
 * swapped for the imported room's and PE's own view matrix for the room's camera, anchored so
 * Aya's place when the battle begins is where she stood in the room. Every native renderer
 * (actors, effects, cursors) reads that matrix, so they agree with the picture. PE's pages
 * and matrix come back when the battle ends. */
static struct {
    int armed, on, still;                              /* still: frames she hasn't moved */
    double room[3];                                    /* where she stood, room units */
    double anchor[3];                                  /* her PE position when the battle began */
    GteMatrix saved_view;
    s32 saved_distance;
    uint16_t *saved_pages;
    RenderLightColor light, saved_light;               /* the room's light (from the shell room), the PE room's */
    s8 tint_level, saved_tint_level;
    u8 shade, light_up, light_down;                    /* Aya's lighting in the room, given to every actor */
    s16 saved_sound_near, saved_sound_far;             /* G4: Akao_Calc3DPan depth bounds during off-map battle */
} s_backdrop;
static RoomMaskPacket *s_masks;
static size_t s_mask_count;
static uint8_t s_mask_groups[16];
static int s_placement_markers;
static int s_placement_meshes;
static int s_placement_idle;
static PeReEnemyPlacement s_placements[PE_RE_BODIES_MAX];
static uint32_t s_last_motion[PE_RE_BODIES_MAX];
static PeReSceneActor s_scene_actors[PE_RE_BODIES_MAX + 1];    /* the enemies', the partner's and a swarm's */
static uint32_t s_bystanders, s_investigating, s_onlookers;
static struct { uint32_t on, off; int at; } s_picks = {.at = -1};       /* the player choosing whom to fight */
void pe_re_stage_pick_marks(uint32_t on, uint32_t off, int at) { s_picks.on = on, s_picks.off = off, s_picks.at = at; }
static uint32_t s_death_hidden;
void pe_re_stage_death_hide(uint32_t slots) { s_death_hidden = slots; }
/* Keep the last walk/idle sample through the victory pose and command menus. */
static struct { uint64_t clock; int moving, valid; } s_field_sample[PE_RE_BODIES_MAX];
void pe_re_stage_battle_bystanders(uint32_t slots, uint32_t alerts) {
    s_bystanders = slots;
    s_investigating = alerts;
    s_onlookers = 0;
}
void pe_re_stage_battle_onlookers(uint32_t slots) { s_onlookers = slots; }
static uint32_t slot_bit(unsigned slot) { return slot == 0xFF ? RE_HOST_PARTNER : slot < 31 ? 1u << slot : 0; }
static uint32_t s_hidden_actors;               /* placements out of the shown camera's area, by slot */
static int s_scene_count;
static int s_placement_count;
static RenderColorTrianglePacket s_marker_packets[2][PE_RE_BODIES_MAX][2];
static RenderColorTrianglePacket s_placeholder_packets[2][PE_RE_BODIES_MAX][2];
#define STAND_IN_ROW PE_RE_BODIES_MAX         /* after the placements: who is played in Aya's place */
static RenderColorTrianglePacket s_mesh_packets[2][PE_RE_BODIES_MAX + 1][FIELD_MESH_TRIANGLES];
/* The PS1's POLY_GT3, as RE2 draws its models: a colour at each corner */
typedef struct FieldTexturedTriangle {
    RenderNativeTag tag;
    RenderPacketColor color;
    uint16_t x0, y0;
    uint8_t u0, v0;
    uint16_t clut;
    RenderPacketColor color1;
    uint16_t x1, y1;
    uint8_t u1, v1;
    uint16_t page;
    RenderPacketColor color2;
    uint16_t x2, y2;
    uint8_t u2, v2;
    uint16_t pad;
} FieldTexturedTriangle;
PE1_STATIC_ASSERT(PE1_OFFSETOF(FieldTexturedTriangle, pad) == sizeof(RenderNativeTag) + 34,
                  field_textured_triangle_layout);
static FieldTexturedTriangle s_tex_packets[2][PE_RE_BODIES_MAX + 1][FIELD_MESH_TRIANGLES];
/* Door_model_set's doors: each the room's object model, drawn rigid at its door's place. */
#define DOOR_TRIANGLES 256
/* A catalog model the stage draws rigid (a door, a scene object): read once per asset, its texture
 * uploaded on first draw. */
typedef struct FieldModelSlot {
    char asset[PE_IMP_ID_MAX];
    int loaded, squeezed;                   /* squeezed: attr2 0x2000 has moved its vertices */
    PeImpModel model;
    PeReTexRef texture;
    uint32_t texture_failed;                /* pe_re_tex_failed */
    unsigned first_page, first_palette;
    /* A scene object whose colours swap: its texture held with extra palette rows after its own, row
     * swap_from's 256 colours with the first 16 taken from block k (swap_rows of them); swap_model is
     * `model` with those rows (it shares the rest) */
    uint16_t (*swap_pal)[256];
    PeImpModel swap_model;
    int swap_from, swap_rows;
} FieldModelSlot;
static FieldModelSlot s_door_mesh[PE_RE_DOOR_MODELS];
/* The room's scene objects (ReHost.set_scene_objects): each drawn from its catalog model, kept per key */
#define OBJECT_TRIANGLES 6144
#define THING_TRIANGLES 128                     /* and after them, those of what is in somebody's hand (drawn before the room's) */
static FieldModelSlot s_object_mesh[PE_RE_SCENE_OBJECTS_MAX];
static PeReSceneObject s_objects[PE_RE_SCENE_OBJECTS_MAX];
static int s_object_count;
static PeReSurfacePiece s_object_pieces[PE_RE_SURFACE_PIECES_MAX];
static int s_object_piece_count;
static PeReDoorModelDraw s_doors[PE_RE_DOOR_MODELS];
static int s_door_count;
static FieldTexturedTriangle s_door_tex_packets[2][PE_RE_DOOR_MODELS][DOOR_TRIANGLES];
/* attr2 0x20 (DOOR.C Door_init's Divp.ndiv 3): each textured triangle drawn as an 8 x 8 grid of smaller
 * ones, each corner placed in the scene and projected, so the texture follows the depth */
#define DOOR_DIV 8
#define DOOR_DIV_PIECES 4096
static FieldTexturedTriangle s_door_div_packets[2][DOOR_DIV_PIECES];
static RenderColorTrianglePacket s_door_packets[2][PE_RE_DOOR_MODELS][DOOR_TRIANGLES];
static FieldTexturedTriangle s_object_tex_packets[2][OBJECT_TRIANGLES + THING_TRIANGLES];
static RenderColorTrianglePacket s_object_packets[2][OBJECT_TRIANGLES + THING_TRIANGLES];
enum { PART_FX_TRIANGLES = PE_RE_STAGE_PART_TRIANGLES, PART_BURST_SHARDS = 12, PART_BURST_TICKS = 24 };
typedef struct {
    uint32_t seq;
    uint8_t spawned, settled;
    uint8_t slot, kind, part, action;
    uint8_t rgb[3];
    double x, y, z, vx, vy, vz, gravity, drag, floor_y;
    double rot[3], spin[3];
    double push;                               /* SCATTERED: how far its faces are along their normals */
    double age;
    uint32_t last_vblank;
} StagePartFx;
static StagePartFx s_part_fx[PE_RE_PART_FX_MAX];
static int s_part_fx_count;
static FieldTexturedTriangle s_part_tex_packets[2][PE_RE_PART_FX_MAX][PART_FX_TRIANGLES];
static RenderColorTrianglePacket s_part_color_packets[2][PE_RE_PART_FX_MAX][PART_FX_TRIANGLES];
static PeReMirror s_mirror;
/* A body's image in the room's mirror (pe_re_mirror.h): drawn as the body is, at its image, into packets of its own */
typedef struct { const PeReMirror *glass; uint32_t tint; } FieldImage;
static RenderColorTrianglePacket s_image_mesh_packets[2][PE_RE_BODIES_MAX + 1][FIELD_MESH_TRIANGLES];
static FieldTexturedTriangle s_image_tex_packets[2][PE_RE_BODIES_MAX + 1][FIELD_MESH_TRIANGLES];
enum { FIELD_MESH_KINDS = 256 };
static int s_trace_scene;                      /* PE_TEST_RE_SCENE: log effect starts and scripted clip frames */
/* A model's atlas in the host's texture memory (the "texture_memory" service, pe_tex_api.h), in its
 * extra texture pages, so the game's own VRAM and the room's picture are left alone. Its
 * 128-pixel columns lie side by side, a texture page (64 words) each, with their HD pictures when a pack
 * has them (pe_model_hd.h). Held for PE's room: when it ends the host takes it back, and it is held again when next
 * drawn (field_texture_ready). */
typedef struct FieldTexture {
    PeTexHold hold;
    const PeImpModel *model;                   /* NULL: the slot is free */
    unsigned columns;
    char label[24];
    char asset[PE_IMP_ID_MAX];                 /* the model's catalog ID, which HD pictures go by */
    PeModelHd hd;
} FieldTexture;

static FieldTexture s_field_textures[FIELD_TEXTURE_SLOTS];
/* Who holds them. Keep a PeReTexRef and ask field_texture_of or field_texture_ready each time: never
 * keep a FieldTexture pointer from one frame to the next, the table is cleared between rooms and fights. */
static PeReTexSlots s_texture_slots;
PE1_STATIC_ASSERT(FIELD_TEXTURE_SLOTS <= PE_RE_TEX_SLOTS_MAX, field_texture_slots_fit);
static uint16_t s_field_words[FIELD_TEX_WORDS * FIELD_TEX_HEIGHT];
/* Room effects are 4-bit pictures in texture memory too, small ones sharing a page. */
static PeReTexRef s_texture_by_kind[FIELD_MESH_KINDS];
static uint8_t s_texture_failed[FIELD_MESH_KINDS];

static struct {
    PeImpModel model;
    char asset[PE_IMP_ID_MAX];                 /* its catalog ID: the kind's own, or its look's */
    int tried;
    int64_t foot_y;
    unsigned first_page, first_palette;
    int32_t legs, own_legs;                    /* looks like another person (a story pack): their legs and its own; else 0 */
    PeImpAnimation moves;
    int16_t ground_y[64];
    uint8_t ground_valid[64];
    PeReShaped *shaped;                        /* the model in another shape (pe_re_shapes.h), once it takes one */
    const PeReSpares *spares;                  /* its meshes past its skeleton's parts, or NULL */
    PeReBent *bent;                            /* which parts each point of a skin that bends hangs on */
} s_field_mesh[FIELD_MESH_KINDS];
static const PeReShape *s_shapes;              /* the enemies' bodies, by placement slot (ReHost.set_actor_shapes) */
static int s_shape_count;
static struct {
    char asset[PE_IMP_ID_MAX];
    PeImpAnimation moves;                      /* only for a body with other legs than theirs, fitted to it */
    unsigned kind;                             /* whose body they were loaded for */
} s_actor_bank[PE_RE_BODIES_MAX + 1];         /* the enemies' slots, then the partner's */

static struct {
    GteMatrix view;
    double eye[3], target[3];
    double right_x, right_z;
    int distance;
} s_camera;

static struct {
    PeRe2RoomCollision collision;
    double x, z, y;         /* y: the floor's height (floor n at -1800 n) */
    int yaw;
    int active;
    int ghost;              /* landed where the collision has no free floor: walk freely until clear */
    int floor;              /* the floor whose walls she meets; ramps change it */
    char room_id[PE_IMP_ID_MAX];
} s_walk;
static struct {
    PeImpBuf row;
    PeImpBuf fall_row;
    PeImpBuf land_row;
    unsigned frame, frames, land_frame;     /* one a call: the game's own frames (30 a second) */
    unsigned fall_start, fall_frames, land_start;
    int reverse, down;
    double x, z;
    double fall_y0;                  /* the height she steps off from */
    const PeRePlayerMoveRule *rule;
    int floor;
} s_climb;
static struct {
    char asset[PE_IMP_ID_MAX];
    unsigned move, player, frames, frame;
    int active, loop, reverse, failed, close_up;
    PeImpBuf row;
    int16_t (*look)[6];              /* the source's root and head angles, each frame; NULL: not known */
} s_player_clip;
static int s_player_neck[2];         /* ReHost.set_player_neck */

static int s_scene_locked, s_scene_pose, s_scene_reverse;
static unsigned s_scene_frame;

static PeReWalkAxes s_walk_input;   /* which camera's axes the stick walks by (pe_re_walk_axes.h) */

static void free_masks(void) {
    free(s_masks);
    s_masks = NULL;
    s_mask_count = 0;
}

/* RE2 RID stores distance in the upper half of the projection word, in Q7 pixels.
 * Build a right/down/forward basis in the games' shared Y-down convention. */
static void aim_camera(const int32_t eye[3], const int32_t target[3], int distance) {
    s_camera.distance = 0;
    double x = (double)target[0] - eye[0];
    double y = (double)target[1] - eye[1];
    double z = (double)target[2] - eye[2];
    double level = hypot(x, z), length = hypot(level, y);
    if (!distance || !length) return;
    double rx = level ? z / level : 1.0, rz = level ? -x / level : 0.0;
    s_camera.right_x = rx;
    s_camera.right_z = rz;
    for (int i = 0; i < 3; i++) s_camera.eye[i] = eye[i], s_camera.target[i] = target[i];
    double basis[3][3] = {
        {rx, 0, rz},
        {y * rz / length, level / length, -y * rx / length},
        {x / length, y / length, z / length}
    };
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            s_camera.view.m[row][col] = (s16)lround(4096 * basis[row][col]);
    s_camera.distance = distance;
}
static void prepare_camera(const PeImpRoomView *view) {
    s_camera.distance = 0;
    if (view->game == PE_IMP_RE2) aim_camera(view->eye, view->target, view->projection >> 23);
}
void pe_re_stage_look(const int32_t eye[3], const int32_t look[3], int distance) {
    static __typeof__(s_camera) rooms;
    static int away;
    if (eye && !away) rooms = s_camera, away = 1;
    else if (!eye && away) s_camera = rooms, away = 0;
    if (!eye) return;
    aim_camera(eye, look, distance);
    if (!s_camera.distance) s_camera = rooms;          /* it looks at where it stands */
}

int pe_re_stage_camera_view(double eye[3], double target[3]) {
    if (!s_camera.distance) return 0;
    for (int i = 0; i < 3; i++) eye[i] = s_camera.eye[i], target[i] = s_camera.target[i];
    return 1;
}

static int blocked_here(double x, double z) {
    return pe_imp_re2_blocked_on(&s_walk.collision, (unsigned)s_walk.floor, x, z, AYA_ROOM_RADIUS);
}

/* Prefer the ground under the middle of the view. Try nearby points on
 * the floor to avoid spawning inside a desk, staircase, or railing. */
static int spawn_on_floor(void) {
    static const int offsets_y[] = {56, 72, 88, 40, 24, 4};
    static const int offsets_x[] = {0, -24, 24, -48, 48, -80, 80};
    const GteMatrix *m = &s_camera.view;
    int fallback = 0;
    double fx = 0, fz = 0;
    for (unsigned i = 0; i < sizeof offsets_y / sizeof *offsets_y; i++) {
        double sy = (double)offsets_y[i] / s_camera.distance;
        double ray_y = (m->m[2][1] + sy * m->m[1][1]) / 4096.0;
        if (fabs(ray_y) < 0.0001) continue;
        double depth = (s_walk.y - s_camera.eye[1]) / ray_y;      /* where the ray meets this floor */
        if (depth < 2200 || depth > 12000 * RE_UNITS_PER_PE_UNIT) continue;
        for (unsigned j = 0; j < sizeof offsets_x / sizeof *offsets_x; j++) {
            double sx = (double)offsets_x[j] / s_camera.distance;
            double x = s_camera.eye[0] + depth * (m->m[2][0] + sy * m->m[1][0] + sx * m->m[0][0]) / 4096.0;
            double z = s_camera.eye[2] + depth * (m->m[2][2] + sy * m->m[1][2] + sx * m->m[0][2]) / 4096.0;
            if (!fallback) fallback = 1, fx = x, fz = z;
            if (blocked_here(x, z)) continue;
            s_walk.x = x;
            s_walk.z = z;
            s_walk.ghost = 0;
            s_walk.yaw = (int)lround(atan2(-s_camera.right_z, s_camera.right_x) * (2048.0 / acos(-1.0)));
            return 1;
        }
    }
    if (!fallback) return 0;
    /* No free floor in view (the collision knows the ground floor only): stand on the first floor
     * point in view and walk without collision until clear, as after a door. */
    s_walk.x = fx, s_walk.z = fz, s_walk.ghost = 1;
    s_walk.yaw = (int)lround(atan2(-s_camera.right_z, s_camera.right_x) * (2048.0 / acos(-1.0)));
    return 1;
}

static PeReQuickTurn s_quick_turn;
/* the next walk takes the camera on screen, and a quick turn needs a fresh press */
static void walk_forget(void) { pe_re_walk_axes_reset(&s_walk_input), pe_re_quick_turn_reset(&s_quick_turn); }

/* The stick on screen (a pad's buttons as a stick) and the camera on screen: a held stick keeps the
 * axes it walked by through a cut, the new camera's once it is let go or steered well away (the shared
 * rule in pe_re_walk_axes.c). */
static void walk_input(unsigned buttons, int analog_x, int analog_y) {
    double sx = analog_x, sy = analog_y;
    if (!analog_x && !analog_y) {
        sx = (buttons & FIELD_PAD_RIGHT ? 1 : 0) - (buttons & FIELD_PAD_LEFT ? 1 : 0);
        sy = (buttons & FIELD_PAD_DOWN ? 1 : 0) - (buttons & FIELD_PAD_UP ? 1 : 0);
    }
    pe_re_walk_axes_step(&s_walk_input, pe_re_walk_axes_rule(), sx, sy, s_camera.right_x, s_camera.right_z);
}

/* RE2 G.Player.Water, from the session each frame (a water zone sets it, 0 for none). */
static int s_player_water;
void pe_re_stage_set_player_water(int water) { s_player_water = water; }

/* PE walks 4 units a frame and runs 18 (field_movement.h), and the Movement page's fastest walk is three
 * times that, 12. By the step and not the button, since Always run swaps what the button means. */
#define RUN_STEP_MIN 15.0
static int s_player_running;
int pe_re_stage_player_running(void) { return s_player_running; }

/* One step of Aya in the room, dx dz in room units (the water's third already off). */
static void walk_step(double dx, double dz) {
    if (!dx && !dz) return;
    if (s_walk.ghost) {
        s_walk.x += dx, s_walk.z += dz;
        s_walk.ghost = blocked_here(s_walk.x, s_walk.z);
        if (!pe_imp_re2_ground(&s_walk.collision, s_walk.x, s_walk.z, &s_walk.y))
            s_walk.y = -(double)s_walk.floor * PE_RE2_FLOOR_HEIGHT;
    } else {
        pe_imp_re2_walk(&s_walk.collision, &s_walk.floor, &s_walk.x, &s_walk.y,
                        &s_walk.z, dx, dz, AYA_ROOM_RADIUS);
    }
}

/* How the pad walks her, for the game's own rules (ReHost.walk_asked), and whether the game moves her now */
static struct { int move, heading, last_move, last_heading, hold; } s_asked;
/* The run button, before Always run (a later handler) puts the directions in its place for this poll */
static int s_run_button;
static int on_pad_map(void *ctx, void *user) {
    const PeHookPadMap *pad = ctx;
    (void)user;
    s_run_button = (pad->buttons & (unsigned)*pad->run_mask) != 0;
    return 0;
}
/* A run for these rules is one asked for with the run button: with Always run on, plain directions are what a
 * walk is in the source game, and go by its rules. */
static void ask_walk(int move, int heading) {
    if (move == PE_RE_TANK_RUN && !s_run_button) move = PE_RE_TANK_WALK;
    s_asked.move = s_asked.last_move = move, s_asked.heading = s_asked.last_heading = heading & 4095;
}
int pe_re_stage_walk_asked(int *heading) {
    const int move = s_asked.move;
    if (heading) *heading = s_asked.heading;
    s_asked.move = PE_RE_TANK_STAND;
    return move;
}
void pe_re_stage_hold_walk(int hold) { s_asked.hold = hold != 0; }
void pe_re_stage_walk_by(double dx, double dz) {
    if (s_show && s_walk.active) walk_step(dx, dz);
}

/* The menu's tank controls: the playing game's numbers (pe_re_tank.h), NULL walks by the screen. */
static const PeReTankRule *s_tank_rule;
void pe_re_stage_set_tank_walk(const PeReTankRule *rule) {
    if (rule != s_tank_rule) walk_forget();
    s_tank_rule = rule;
}

/* The menu's quick turn (pe_re_quick_turn.h), with tank controls: NULL for none. */
static const PeReQuickTurnRule *s_quick_rule;
void pe_re_stage_set_quick_turn(const PeReQuickTurnRule *rule) {
    if (rule != s_quick_rule) pe_re_quick_turn_reset(&s_quick_turn);
    s_quick_rule = rule;
}

/* The menu's steering, walking by the screen (pe_re_steer.h): round edges and turning, NULL for neither. */
static const PeReSteerRule *s_steer_rule;
void pe_re_stage_set_steer(const PeReSteerRule *rule) { s_steer_rule = rule; }

/* Her walk tried from where she is, kept nowhere (pe_re_steer.h's try). */
static void try_walk(void *ctx, double dx, double dz, double *moved_x, double *moved_z) {
    (void)ctx;
    int floor = s_walk.floor;
    double x = s_walk.x, y = s_walk.y, z = s_walk.z;
    pe_imp_re2_walk(&s_walk.collision, &floor, &x, &y, &z, dx, dz, AYA_ROOM_RADIUS);
    *moved_x = x - s_walk.x, *moved_z = z - s_walk.z;
}

/* PE's walk step (field_movement.h), the length a step back is a share of. */
#define WALK_STEP 4.0

/* Tank controls: the pad turns her and walks her the way she faces. PE's own step this frame gives the
 * length (walk or run, so Always run still counts); its way, by the screen, is ignored. */
static void tank_move(const FieldActor *aya, unsigned buttons, int analog_x, int analog_y) {
    const double nx = ((double)aya->pos_x - aya->base_x) * RE_UNITS_PER_PE_UNIT / 65536.0;
    const double nz = ((double)aya->pos_z - aya->base_z) * RE_UNITS_PER_PE_UNIT / 65536.0;
    const double native = hypot(nx, nz);
    const Combatant *core = pe_aya_core();
    PeReTankInput in = {
        /* named by PE's map: "south", +z, is the pad's Up (Boot_StoreTableEntry(8, 0x10)) */
        .up = (buttons & FIELD_PAD_DOWN) != 0, .down = (buttons & FIELD_PAD_UP) != 0,
        .left = (buttons & FIELD_PAD_LEFT) != 0, .right = (buttons & FIELD_PAD_RIGHT) != 0,
        .stick_x = analog_x, .stick_y = analog_y,
        .running = native > RUN_STEP_MIN * RE_UNITS_PER_PE_UNIT,
        .life = core ? core->curHP : g_AyaSaveState.current_hp,
        .life_max = core ? core->maxHP : g_AyaSaveState.max_hp,
        .poisoned = core && (core->stateFlags & AYA_POISON_MASK) == AYA_POISON,
    };
    int quick = 0;
    if (pe_re_quick_turn_step(&s_quick_turn, s_quick_rule, in.down || in.stick_y > s_tank_rule->walk_dead, s_run_button,
                              &quick)) {
        /* turning round on the spot: no walk while it lasts, as a stand for the game's rules */
        ask_walk(PE_RE_TANK_STAND, s_walk.yaw + quick);
        if (!s_asked.hold) s_walk.yaw = (s_walk.yaw + quick) & 4095, s_player_running = 0;
        return;
    }
    const PeReTankStep step = pe_re_tank_step(s_tank_rule, &in);
    ask_walk(step.move, s_walk.yaw + step.turn);
    if (s_asked.hold) return;
    s_walk.yaw = (s_walk.yaw + step.turn) & 4095;
    double length = 0;
    if (step.move == PE_RE_TANK_WALK || step.move == PE_RE_TANK_RUN) length = native;
    else if (step.move == PE_RE_TANK_BACK) length = -WALK_STEP * RE_UNITS_PER_PE_UNIT * s_tank_rule->back_share;
    if (step.move != PE_RE_TANK_STAND) s_player_running = step.move == PE_RE_TANK_RUN;
    if (!length) return;
    /* Facing 0 is -z, 1024 -x (as s_walk.yaw is read everywhere): forward is (-sin, -cos). */
    const double a = s_walk.yaw * FIELD_TURN_RADIANS;
    double dx = -sin(a) * length, dz = -cos(a) * length;
    if (s_player_water < (int)lround(s_walk.y) - 500) dx -= dx / 3, dz -= dz / 3;
    walk_step(dx, dz);
}

static int on_move(void *ctx, void *user) {
    (void)user;
    const FieldActor *aya = ctx;
    if (aya != g_PlayerEntity) return 0;
    if (pe_re_stage_movie_active() && !s_show) return 1;
    if (!s_show || !s_walk.active) return 0;
    const int free_field = pe_free_field();
    if (!free_field || s_backdrop.armed || pe_re_box_busy() || s_hold || s_scene_locked || s_climb.row.b) {
        walk_forget();
        return free_field;
    }
    int analog_x = g_PadPackets[0].leftX - 128, analog_y = g_PadPackets[0].leftY - 128;
    if ((g_PadPackets[0].header & 0xF000) != 0x7000 || (abs(analog_x) <= 16 && abs(analog_y) <= 16))
        analog_x = analog_y = 0;
    if (!s_walk.ghost) pe_imp_re2_slip(&s_walk.collision, s_walk.x, &s_walk.y, &s_walk.z);
    const unsigned buttons = g_FieldPadBits & (FIELD_PAD_UP | FIELD_PAD_DOWN | FIELD_PAD_LEFT | FIELD_PAD_RIGHT);
    if (s_tank_rule) {
        /* a quick turn under way runs to its end with the pad let go */
        if (analog_x || analog_y || buttons || s_quick_turn.left) tank_move(aya, buttons, analog_x, analog_y);
        else pe_re_quick_turn_step(&s_quick_turn, s_quick_rule, 0, 0, NULL);   /* let go: arms the next */
        return 1;
    }
    walk_input(analog_x || analog_y ? 0 : buttons, analog_x, analog_y);
    if (analog_x || analog_y || buttons) {
        /* Recover the native walk/run step in screen axes. The native pad
         * mapping gives physical Up a positive local Z step. */
        double x = ((double)aya->pos_x - aya->base_x) * RE_UNITS_PER_PE_UNIT / 65536.0;
        double z = ((double)aya->pos_z - aya->base_z) * RE_UNITS_PER_PE_UNIT / 65536.0;
        if (x || z) s_player_running = hypot(x, z) > RUN_STEP_MIN * RE_UNITS_PER_PE_UNIT;
        const GteMatrix *basis = &g_GeomScroll.state.position.cameraBasis;
        double right = (basis->m[0][0] * x + basis->m[2][0] * z) / 4096.0;
        double forward = (basis->m[0][2] * x + basis->m[2][2] * z) / 4096.0;
        double dx = right * s_walk_input.right_x - forward * s_walk_input.right_z;
        double dz = right * s_walk_input.right_z + forward * s_walk_input.right_x;
        /* PLAYER.C pl_mv01-03 (walk, run, back): Spd_x - Spd_x / 3 while Water < Ground - 500, Y down.
         * PE's own step stands in for Spd_x, so the third comes off the step. */
        if (s_player_water < (int)lround(s_walk.y) - 500) dx -= dx / 3, dz -= dz / 3;
        if (dx || dz) {
            const int yaw = (int)lround(atan2(-dx, -dz) * (2048.0 / acos(-1.0)));
            ask_walk(s_player_running ? PE_RE_TANK_RUN : PE_RE_TANK_WALK, yaw);
            if (s_asked.hold) return 1;
            s_walk.yaw = pe_re_steer_face(s_steer_rule, s_walk.yaw, yaw);   /* NULL: at once */
            if (s_steer_rule && !s_walk.ghost) pe_re_steer_step(s_steer_rule, dx, dz, try_walk, NULL, &dx, &dz);
            walk_step(dx, dz);
        } else if (s_asked.hold && s_asked.last_move != PE_RE_TANK_STAND) {
            s_asked.move = s_asked.last_move;              /* the pad is held, PE took no step this frame */
        }
    }
    return 1;
}

static void clear_climb(void) {
    free(s_climb.row.b);
    free(s_climb.fall_row.b);
    free(s_climb.land_row.b);
    memset(&s_climb, 0, sizeof s_climb);
}

static void clear_aya_part(void);
static void clear_player_clip(void) {
    free(s_player_clip.row.b);
    free(s_player_clip.look);
    pe_re_aya_hand_off(g_PlayerEntity ? &g_PlayerEntity->render_object : NULL);
    memset(&s_player_clip, 0, sizeof s_player_clip);
}

/* The game of the room shown: its id is the part of the room's id before ':' ("" before any room). */
static const char *room_game(char *out, size_t size) {
    const char *colon = strchr(s_walk.room_id, ':');
    const size_t n = colon ? (size_t)(colon - s_walk.room_id) : 0;
    snprintf(out, size, "%.*s", (int)(n < size ? n : size - 1), s_walk.room_id);
    return out;
}

const char *pe_re_stage_game(void) {
    static char game[16];
    return room_game(game, sizeof game);
}

static int retarget_re2_row(const char *asset, unsigned move_index, unsigned player,
                            unsigned expected_frames, PeImpBuf *out_row, unsigned *out_frames,
                            int16_t (**out_look)[6]) {
    char game[16];
    return pe_re_stage_retarget_row(s_store, room_game(game, sizeof game), s_scale,
                                    asset, move_index, player, expected_frames, NULL, out_row, out_frames, out_look);
}

static int climb_row(const char *asset, unsigned player, unsigned *out_frames) {
    /* The human one-level climb in pl_mv08 uses room move 6 (typically 50 frames, landing at 29). */
    return retarget_re2_row(asset, 6, player, 0, &s_climb.row, out_frames, NULL);
}

static int climb_surface(const PeRe2Collider *c, int floor) {
    const int top = ((c->type >> 6) & 31) * PE_RE2_FLOOR_HEIGHT + (c->type >> 11) * 100;
    return c->shape == 9 && (c->id & 0x8000) && (c->floors & (1u << floor)) &&
           top == (floor + 1) * PE_RE2_FLOOR_HEIGHT;
}

static int climb_down_zone(const PeRe2Collider *c, int floor) {
    return c->shape == 10 && (c->id & 0x8000) && (c->floors & (1u << floor));
}

/* Check if (x, z) stands in front of box c's near edge when facing cardinal dir (0:+X, 1024:-Z, 2048:-X, 3072:+Z).
 * On match, writes a landing point inside c on `dest_floor` clear of walls. */
static int climb_into_box(const PeRe2Collider *c, double x, double z, int dir, unsigned dest_floor,
                          int allow_deep_offsets, double *land_x, double *land_z) {
    const double reach = AYA_ROOM_RADIUS + 420.0;
    const double perp_pad = 150.0;
    double dist, edge, depth, perp, p0, p1;
    int horiz, sign;
    if (dir == 0) { horiz = 1; sign = 1; edge = c->x0; depth = c->x1 - c->x0; dist = c->x0 - x; perp = z; p0 = c->z0; p1 = c->z1; }
    else if (dir == 2048) { horiz = 1; sign = -1; edge = c->x1; depth = c->x1 - c->x0; dist = x - c->x1; perp = z; p0 = c->z0; p1 = c->z1; }
    else if (dir == 1024) { horiz = 0; sign = -1; edge = c->z1; depth = c->z1 - c->z0; dist = z - c->z1; perp = x; p0 = c->x0; p1 = c->x1; }
    else { horiz = 0; sign = 1; edge = c->z0; depth = c->z1 - c->z0; dist = c->z0 - z; perp = x; p0 = c->x0; p1 = c->x1; }
    if (dist < -120.0 || dist > reach || perp < p0 - perp_pad || perp > p1 + perp_pad) return 0;
    double lp = perp;
    if (p1 - p0 >= 2.0 * AYA_ROOM_RADIUS) lp = fmin(p1 - AYA_ROOM_RADIUS, fmax(p0 + AYA_ROOM_RADIUS, lp));
    else lp = (p0 + p1) * 0.5;
    static const double extra[] = {120.0, 260.0, 420.0};
    const int tries = allow_deep_offsets ? 3 : 2;
    for (int t = 0; t < tries; t++) {
        double inset = AYA_ROOM_RADIUS + extra[t];
        if (depth > 0.0 && inset > depth * 0.5 && !allow_deep_offsets) inset = depth * 0.5;
        const double along = edge + sign * inset;
        const double lx = horiz ? along : lp, lz = horiz ? lp : along;
        if (!pe_imp_re2_blocked_on(&s_walk.collision, dest_floor, lx, lz, AYA_ROOM_RADIUS)) {
            *land_x = lx, *land_z = lz;
            return 1;
        }
    }
    return 0;
}

/* Fallback for elevated shape-9 platforms without an adjacent shape-10 drop-off box:
 * check if (x, z) stands on c facing off its far edge, landing cleanly outside c on floor - 1. */
static int climb_off_box(const PeRe2Collider *c, double x, double z, int dir, unsigned dest_floor,
                         double *land_x, double *land_z) {
    const double pad = AYA_ROOM_RADIUS + 200.0;
    if (x < c->x0 - pad || x > c->x1 + pad || z < c->z0 - pad || z > c->z1 + pad) return 0;
    double dist, edge, perp, p0, p1;
    int horiz, sign;
    if (dir == 0) { horiz = 1; sign = 1; edge = c->x1; dist = c->x1 - x; perp = z; p0 = c->z0; p1 = c->z1; }
    else if (dir == 2048) { horiz = 1; sign = -1; edge = c->x0; dist = x - c->x0; perp = z; p0 = c->z0; p1 = c->z1; }
    else if (dir == 1024) { horiz = 0; sign = -1; edge = c->z0; dist = z - c->z0; perp = x; p0 = c->x0; p1 = c->x1; }
    else { horiz = 0; sign = 1; edge = c->z1; dist = c->z1 - z; perp = x; p0 = c->x0; p1 = c->x1; }
    if (dist < -200.0 || dist > AYA_ROOM_RADIUS + 480.0 || perp < p0 - 150.0 || perp > p1 + 150.0) return 0;
    static const double extra[] = {120.0, 260.0, 420.0};
    for (int t = 0; t < 3; t++) {
        const double along = edge + sign * (AYA_ROOM_RADIUS + extra[t]);
        const double lx = horiz ? along : perp, lz = horiz ? perp : along;
        if (!pe_imp_re2_blocked_on(&s_walk.collision, dest_floor, lx, lz, AYA_ROOM_RADIUS)) {
            *land_x = lx, *land_z = lz;
            return 1;
        }
    }
    return 0;
}

static int can_climb(void) {
    return s_show && s_walk.active && !s_hold && s_walk.floor >= 0 && s_walk.floor < 31;
}

/* She climbs up a floor, to (x, z) */
static int climb_up_to(const char *asset, unsigned player, int dir, double x, double z) {
    unsigned nframes = 0;
    if (!climb_row(asset, player, &nframes) || !nframes) {
        clear_climb();                         /* a row made with no frames would read as climbing */
        pe_mod_log("pe_re_play", "cannot retarget climb %s move 6 for player %u", asset, player);
        return 0;
    }
    s_walk.yaw = pe_re_facing_of(dir);
    s_climb.x = x, s_climb.z = z, s_climb.floor = s_walk.floor + 1;
    s_climb.frames = nframes;
    s_climb.land_frame = nframes == 50u ? 29u : nframes * 29u / 50u;
    s_climb.reverse = 0;
    s_climb.down = 0;
    walk_forget();
    pe_mod_log("pe_re_play", "climb %s move 6 (%u frames): floor %d to %d", asset, nframes, s_walk.floor, s_climb.floor);
    return 1;
}

static const PeRePlayerMoveRule *move_rule(const char *asset) {
    char game[16];
    const size_t n = strcspn(asset, ":");
    if (n >= sizeof game) return NULL;
    memcpy(game, asset, n), game[n] = 0;
    const PeReGamePack *pack = pe_re_game_pack(game);
    return pack ? pack->player_move : NULL;
}

/* She steps off and drops to `floor`, at (x, z): moves 7, 8 as she falls (pe_re_drop_at) and 9 (pl_mv09) */
static int climb_down_to(const char *asset, unsigned player, int dir, double x, double z, int floor) {
    unsigned off = 0, fall = 0, land = 0;
    const PeRePlayerMoveRule *rule = move_rule(asset);
    if (rule && retarget_re2_row(asset, 7, player, 0, &s_climb.row, &off, NULL) && off >= rule->step_off &&
        retarget_re2_row(asset, 8, player, 0, &s_climb.fall_row, &fall, NULL) && fall &&
        retarget_re2_row(asset, 9, player, 0, &s_climb.land_row, &land, NULL) && land > rule->land_from) {
        s_walk.yaw = pe_re_facing_of(dir);
        s_climb.x = x, s_climb.z = z, s_climb.floor = floor;
        s_climb.down = 1;
        s_climb.reverse = 0;
        s_climb.rule = rule;
        s_climb.fall_start = rule->step_off;
        s_climb.fall_frames = (unsigned)pe_re_drop_frames(rule, (int)((s_walk.floor - floor) * PE_RE2_FLOOR_HEIGHT));
        s_climb.land_start = s_climb.fall_start + s_climb.fall_frames;
        s_climb.frames = s_climb.land_start + land - rule->land_from;
        s_climb.fall_y0 = -(double)s_walk.floor * PE_RE2_FLOOR_HEIGHT;
        walk_forget();
        pe_mod_log("pe_re_play", "climb down %s moves 7, 8 and 9: floor %d to %d", asset, s_walk.floor, s_climb.floor);
        return 1;
    }
    clear_climb();                         /* some of them may have been made */
    unsigned nframes = 0;
    if (!climb_row(asset, player, &nframes) || !nframes) {
        clear_climb();
        pe_mod_log("pe_re_play", "cannot retarget climb down %s for player %u", asset, player);
        return 0;
    }
    /* Reversing move 6 steps backwards off the ledge, so face toward the ledge. */
    s_walk.yaw = pe_re_facing_of((dir + 2048) & 4095);
    s_climb.x = x, s_climb.z = z, s_climb.floor = floor;
    s_climb.frames = nframes;
    s_climb.land_frame = nframes == 50u ? 21u : nframes * 21u / 50u;
    s_climb.reverse = 1;
    s_climb.down = 1;
    walk_forget();
    pe_mod_log("pe_re_play", "climb down %s move 6 (rev): floor %d to %d", asset, s_walk.floor, s_climb.floor);
    return 1;
}

int pe_re_stage_climb(int pressed, const char *asset, unsigned player) {
    if (s_climb.row.b) {
        ++s_climb.frame;
        if (s_climb.down && !s_climb.reverse) {
            if (s_climb.frame >= s_climb.fall_start) {
                s_walk.x = s_climb.x, s_walk.z = s_climb.z, s_walk.floor = s_climb.floor;
                s_walk.y = s_climb.frame < s_climb.land_start
                               ? s_climb.fall_y0 + pe_re_drop_at(s_climb.rule, (int)(s_climb.frame - s_climb.fall_start))
                               : -(double)s_climb.floor * PE_RE2_FLOOR_HEIGHT;
            }
        } else if (s_climb.frame == s_climb.land_frame) {
            s_walk.x = s_climb.x, s_walk.z = s_climb.z, s_walk.floor = s_climb.floor;
            s_walk.y = -(double)s_walk.floor * PE_RE2_FLOOR_HEIGHT;
        }
        if (s_climb.frame < s_climb.frames) return 1;
        s_walk.x = s_climb.x, s_walk.z = s_climb.z, s_walk.floor = s_climb.floor;
        s_walk.y = -(double)s_walk.floor * PE_RE2_FLOOR_HEIGHT;
        clear_climb();
        return 2;
    }
    if (!pressed || !*asset || !can_climb()) return 0;
    const int dir = (s_walk.yaw + 1024 + 512) & 0xc00;
    double landing_x = 0.0, landing_z = 0.0;
    /* 1. Climb UP onto an adjacent elevated platform (floor -> floor + 1). */
    for (unsigned i = 0; i < s_walk.collision.count; i++) {
        const PeRe2Collider *c = &s_walk.collision.entries[i];
        if (!climb_surface(c, s_walk.floor)) continue;
        if (!climb_into_box(c, s_walk.x, s_walk.z, dir, (unsigned)s_walk.floor + 1, 0, &landing_x, &landing_z)) continue;
        return climb_up_to(asset, player, dir, landing_x, landing_z);
    }
    /* 2. Climb DOWN off an elevated platform (floor -> floor - 1). */
    if (s_walk.floor > 0) {
        int found = 0;
        for (unsigned i = 0; i < s_walk.collision.count && !found; i++) {
            const PeRe2Collider *c = &s_walk.collision.entries[i];
            if (climb_down_zone(c, s_walk.floor) &&
                climb_into_box(c, s_walk.x, s_walk.z, dir, (unsigned)(s_walk.floor - 1), 1, &landing_x, &landing_z))
                found = 1;
        }
        for (unsigned i = 0; i < s_walk.collision.count && !found; i++) {
            const PeRe2Collider *c = &s_walk.collision.entries[i];
            if (climb_surface(c, s_walk.floor - 1) &&
                climb_off_box(c, s_walk.x, s_walk.z, dir, (unsigned)(s_walk.floor - 1), &landing_x, &landing_z))
                found = 1;
        }
        if (found) return climb_down_to(asset, player, dir, landing_x, landing_z, s_walk.floor - 1);
    }
    return 0;
}

int pe_re_stage_climb_frame(PeReClimbFrame *out) {
    if (!s_climb.row.b) return 0;
    const int f = (int)s_climb.frame, fall = (int)s_climb.fall_start, land = (int)s_climb.land_start;
    if (!s_climb.down) *out = (PeReClimbFrame){PE_RE_CLIMB_UP, f, (int)s_climb.frames - 1 - f};
    else if (s_climb.reverse) return 0;
    else if (f < fall) *out = (PeReClimbFrame){PE_RE_CLIMB_STEPS_OFF, f, fall - 1 - f};
    else if (f < land) *out = (PeReClimbFrame){PE_RE_CLIMB_FALLS, f - fall, land - 1 - f};
    else *out = (PeReClimbFrame){PE_RE_CLIMB_LANDS, f - land + s_climb.rule->land_from, (int)s_climb.frames - 1 - f};
    return 1;
}

int pe_re_stage_climb_to(const char *asset, unsigned player, int facing, double x, double z, int floor) {
    if (s_climb.row.b || !asset || !*asset || !can_climb() || floor < 0 || floor == s_walk.floor || floor > s_walk.floor + 1) return 0;
    const int dir = (facing + 1024 + 512) & 0xc00;
    return floor > s_walk.floor ? climb_up_to(asset, player, dir, x, z) : climb_down_to(asset, player, dir, x, z, floor);
}

/* PE's room scripts draw her at a size of their own (FieldActor.move_speed, 0x1000 whole: the Carnegie
 * Hall lobby's is 0.8), and that would come along into every RE room. Whole here, the room's back after. */
#define WHOLE_SIZE 0x1000
static unsigned short s_host_actor_size;    /* the PE room's, 0 none kept */
static void whole_size(void) {
    FieldActor *aya = g_PlayerEntity;
    if (!aya || !s_show || aya->move_speed == WHOLE_SIZE) return;
    s_host_actor_size = aya->move_speed;
    aya->move_speed = WHOLE_SIZE;
}
static void host_size_back(void) {
    if (s_host_actor_size && g_PlayerEntity) g_PlayerEntity->move_speed = s_host_actor_size;
    s_host_actor_size = 0;
}

static int s_player_hidden;   /* ReHost.hide_player */
void pe_re_stage_hide_player(int hide) { s_player_hidden = hide != 0; }

static unsigned player_clip_frame(void) {
    const unsigned count = ((const RenderAnimationDataHeader *)s_player_clip.row.b)->frame_count;
    const unsigned frame = s_player_clip.loop ? s_player_clip.frame % count :
                           s_player_clip.frame < count ? s_player_clip.frame : count - 1;
    return s_player_clip.reverse ? count - 1 - frame : frame;
}

/* The source's own angles of her root and head in the clip on her now; PE's own poses count as looking straight ahead */
static void player_look(int16_t out[6]) {
    memset(out, 0, 6 * sizeof *out);
    if (s_climb.row.b || !s_player_clip.active || !s_player_clip.row.b || !s_player_clip.look) return;
    memcpy(out, s_player_clip.look[player_clip_frame()], 6 * sizeof *out);
}

static void matrix_of(const RenderMatrix *m, PeM3 out) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) out[r][c] = m->rotation[r][c] / 4096.0;
}

/* Her head turned as a script has it (EM_SUB.C Rot_neck, which PLAYER.C runs for the player in scenes too): the pose is
 * built again with PE's own override of that joint's angles. */
static void player_neck(RenderObjectEntity *object, RenderAnimationDataHeader *row, unsigned frame) {
    const int head = g_pe1_skeleton.bone[PE_JOINT_HEAD];
    if ((!s_player_neck[0] && !s_player_neck[1]) || head <= 0 || head > row->last_bone_index || !object->active_matrix ||
        !object->matrix_commands) return;
    PeM3 at = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, stack[PE_IMP_PARTS_MAX], local, turned;
    int depth = 0, i = 0;
    const int n = object->header->matrix_command_bytes;
    for (; i < n && object->matrix_commands[i] != head; i++) {
        const int c = object->matrix_commands[i];
        if (c == -1) {
            if (depth == PE_IMP_PARTS_MAX) return;
            memcpy(stack[depth++], at, sizeof at);
        } else if (c == -2) {
            if (!depth) return;
            memcpy(at, stack[--depth], sizeof at);
        } else if (c >= 0 && c <= row->last_bone_index) {
            matrix_of(&object->active_matrix[c], local);
            pe_imp_mm(at, local, at);
        }
    }
    if (i == n) return;
    int16_t look[6];
    int angle[3];
    player_look(look);
    matrix_of(&object->active_matrix[head], local);
    pe_re_stage_neck_turned(look, s_player_neck[0], s_player_neck[1], at, local, turned);
    pe_imp_to_yxz(turned, angle);
    const RenderRotationOverride was = object->rotation_overrides[1];
    RenderRotationOverride *o = &object->rotation_overrides[1];
    o->matrix_index = (__typeof__(o->matrix_index))head;
    o->flags = 0x08 | 0x10 | 0x20;                              /* x, y and z in place of the pose's */
    o->x = (int16_t)angle[0], o->y = (int16_t)angle[1], o->z = (int16_t)angle[2];
    Anim_BuildRotationMatrices(object, row, (int)frame);
    object->rotation_overrides[1] = was;
}
void pe_re_stage_set_player_neck(int yaw, int pitch) { s_player_neck[0] = yaw, s_player_neck[1] = pitch; }

static int stand_in_on(void);
static void stand_in_posed(RenderObjectEntity *object, int clip);
static int aya_part_draw(RenderObjectEntity *object, uint32_t *view, FieldActor *aya);
static double stand_in_fade(RenderObjectEntity *object);
static double s_stand_in_shows;      /* how much of her, in a fade */

/* A battle loads the poses that go with the gun in hand once it has begun (Battle_StartEncounter, then
 * Scene_LoadEntityTextures over some frames), in the place of the last gun's. PE's own battles have her take a
 * pose after that; one that starts where she stands leaves her in one that is no longer there. */
static void poses_loaded(FieldActor *aya) {
    static int loading;
    const int now = (g_GameState.story_day_flags & 3) != 0;
    if (loading && !now && s_backdrop.on) {
        BattleEntity *her = (BattleEntity *)aya;
        const unsigned mode = (unsigned short)her->actionMode;
        RenderAnimationDataHeader *row = mode < 48 ? g_GameState.bank_rows[0][mode] : NULL;
        if (row && row != her->actionData) {            /* as Entity_SetActionMode, which add-ons aren't given */
            her->actionData = row;
            her->animFrame = 0, her->animPrev.fixed = 0;
            her->animLastFrame = row->frame_count - 1;
        }
    }
    loading = now;
}

static int on_player_scene_render(void *ctx, void *user) {
    (void)user;
    const PeHookActorDraw *draw = ctx;
    FieldActor *aya = draw->actor;
    if (aya && aya == g_PlayerEntity) whole_size(), poses_loaded(aya);
    const int clip = !s_climb.row.b && s_player_clip.active && s_player_clip.row.b;
    if (aya && aya == g_PlayerEntity && !(clip && s_player_clip.close_up)) pe_re_aya_hand_off(&aya->render_object);
    const int other = aya && aya == g_PlayerEntity && stand_in_on() && !(aya->flags & 0x40);
    if ((!s_climb.row.b && !clip && !s_scene_locked && !other) || !aya || aya != g_PlayerEntity) return 0;
    RenderAnimationDataHeader *row = NULL;
    unsigned frame = 0;
    if (s_climb.row.b) {
        if (s_climb.down && !s_climb.reverse && s_climb.frame >= s_climb.land_start && s_climb.land_row.b) {
            row = (RenderAnimationDataHeader *)s_climb.land_row.b;
            frame = s_climb.frame - s_climb.land_start + s_climb.rule->land_from;
        } else if (s_climb.down && !s_climb.reverse && s_climb.frame >= s_climb.fall_start) {
            if (s_climb.fall_row.b) {
                row = (RenderAnimationDataHeader *)s_climb.fall_row.b;
                frame = (s_climb.frame - s_climb.fall_start) % (row->frame_count ? row->frame_count : 1);
            } else {
                row = (RenderAnimationDataHeader *)s_climb.row.b;
                frame = row->frame_count > 1 ? row->frame_count - 2 : 0;
            }
        } else {
            row = (RenderAnimationDataHeader *)s_climb.row.b;
            frame = s_climb.frame;
            if (s_climb.down && !s_climb.reverse && row->frame_count > 1 && frame >= row->frame_count - 1)
                frame = row->frame_count - 2;
            if (frame >= row->frame_count) frame = row->frame_count - 1;
            if (s_climb.reverse) frame = row->frame_count - 1 - frame;
        }
        if (row && frame >= row->frame_count) frame = row->frame_count - 1;
    } else if (clip) {
        row = (RenderAnimationDataHeader *)s_player_clip.row.b;
        frame = player_clip_frame();
    } else if (!s_scene_locked) {               /* as PE has her move */
        row = aya->action_data, frame = (unsigned)(s16)aya->anim.parts.integer;
    } else {
        row = g_GameState.bank_rows[0][s_scene_pose];
        if (row && row->frame_count) {
            frame = (s_scene_frame / 2) % row->frame_count;
            if (s_scene_reverse) frame = row->frame_count - 1 - frame;
        }
    }
    RenderObjectEntity *object = &aya->render_object;
    if (!row || !row->frame_count || !object->header || row->last_bone_index >= object->header->part_count) return 0;
    uint32_t *view = (uint32_t *)draw->view;
    const int her_part = other && aya_part_draw(object, view, aya);     /* first: what is posed last is the player */
    if (!her_part) Render_InitRoomPrimState(object);
    Anim_BuildRotationMatrices(object, row, frame);
    if (!s_climb.row.b && !s_backdrop.on) player_neck(object, row, frame);
    Render_TransformVertices(object);
    if (other) {
        s_stand_in_shows = stand_in_fade(object);
        if (!s_player_hidden && !(aya->flags & 0x20000000) && (s_backdrop.on || !pe_re_stage_death_shown())) stand_in_posed(object, clip);
        return 1;
    }
    Render_TransformSkinnedVertices(object, view);
    Render_TransformMorphVertices(object, view);
    if (s_player_hidden || (pe_re_stage_death_shown() && !s_backdrop.on)) return 1;   /* posed, for what hangs on her limbs, and not drawn */
    PeModelTextures_Actor(aya);
    if (clip && s_player_clip.close_up) pe_re_aya_hand_on(object, g_pe1_skeleton.bone[PE_JOINT_HAND_L]);
    Render_DrawEntity(object, view);
    return 1;
}

/* Aya's battle moves against the imported room's walls, not the PE room's under it: once she has
 * settled, the PE room's floor checks leave her (flag 0x80, Entity_UpdateList), and each frame her
 * step, taken into the room by the backdrop's mapping, slides along the room's collision as her
 * field walk does. Otherwise the PE room's own floor bounded her battle, a different shape. */
static struct { int on, own_flag, put; double x, z; } s_battle_walk;
static const PeImpRoomLogic *s_logic;   /* the shown room's logic: its camera zones, for a battle's camera */

static void battle_walk_off(void) {
    if (s_battle_walk.on && g_PlayerEntity && !s_battle_walk.own_flag) g_PlayerEntity->flags &= ~0x80u;
    /* she stays where the battle left her in the room (it may have taken her into another camera) */
    if (s_battle_walk.on) s_walk.x = s_battle_walk.x, s_walk.z = s_battle_walk.z;
    s_battle_walk.on = 0;
}

/* The battle's camera follows her across the room's camera zones, as her field walk does
 * (docs/RE_PLAY_BATTLES.md, D6; the director takes this decision over in phase 4's hookup). */
/* A camera that couldn't be drawn isn't read, decoded and logged again every frame while Aya stays in it */
static PeCostGate s_battle_camera_gate;
static void battle_follow(void) {
    if (!s_logic) return;
    const double x = s_battle_walk.on ? s_battle_walk.x : s_walk.x, z = s_battle_walk.on ? s_battle_walk.z : s_walk.z;
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    const int asks = api && api->struct_size >= offsetof(PeRePlayApi, room_camera) + sizeof api->room_camera && api->room_camera;
    /* (the room knows a camera its scripts hold, and the zones they changed) */
    const int camera = asks ? api->room_camera(s_view, x, z) : pe_re_camera_at(s_logic, s_view, s_walk.floor, x, z);
    if (camera == s_view) return;
    const uint64_t key = pe_cost_gate_key(s_walk.room_id, (uint32_t)camera);
    if (!pe_cost_gate_open(&s_battle_camera_gate, key)) return;
    const int from = s_view;
    const int ok = !pe_re_stage_battle_camera(camera);
    pe_cost_gate_result(&s_battle_camera_gate, key, ok);
    if (ok) pe_mod_log(NULL, "re play: battle camera %d -> %d", from, camera);
}

static void battle_walk(FieldActor *aya) {
    const double k = RE_UNITS_PER_PE_UNIT;
    const double x = s_backdrop.room[0] + (aya->pos_x / 65536.0 - s_backdrop.anchor[0]) * k;
    const double z = s_backdrop.room[2] + (aya->pos_z / 65536.0 - s_backdrop.anchor[2]) * k;
    if (!s_battle_walk.on) {
        s_battle_walk.on = 1, s_battle_walk.own_flag = (aya->flags & 0x80) != 0;
        aya->flags |= 0x80;
        s_battle_walk.x = x, s_battle_walk.z = z;
        return;
    }
    const double dx = x - s_battle_walk.x, dz = z - s_battle_walk.z;
    if (s_battle_walk.put) s_battle_walk.x = x, s_battle_walk.z = z;      /* no step: she was put there */
    s_battle_walk.put = 0;
    if ((dx == 0 && dz == 0) || (x == s_battle_walk.x && z == s_battle_walk.z)) return;
    double wx = s_battle_walk.x, wz = s_battle_walk.z;
    pe_imp_re2_slide_on(&s_walk.collision, (unsigned)s_walk.floor, &wx, &wz, dx, dz, AYA_ROOM_RADIUS);
    s_battle_walk.x = wx, s_battle_walk.z = wz;
    if (wx != x || wz != z) {                         /* a wall: where the slide left her */
        aya->pos_x = (int)lround((s_backdrop.anchor[0] + (wx - s_backdrop.room[0]) / k) * 65536.0);
        aya->pos_z = (int)lround((s_backdrop.anchor[2] + (wz - s_backdrop.room[2]) / k) * 65536.0);
    }
}

/* PE's drop shadows (an actor's flag 0x400 turns its shadow off) lie on the host room's floor, not
 * the room in the picture: a dark patch under Aya and the enemies. Off for every actor while the
 * battle is in front of the room; the ones this turned off get theirs back after it. */
#define SHADOWLESS_MAX 32
static const FieldActor *s_shadowless[SHADOWLESS_MAX];
static int s_shadowless_n;

static void shadows_off(void) {
    for (FieldActor *a = g_FieldActorListHead; a; a = a->next) {
        if (a->flags & 0x400) continue;
        if (s_shadowless_n >= SHADOWLESS_MAX) return;
        a->flags |= 0x400;
        s_shadowless[s_shadowless_n++] = a;
    }
}

static void shadows_back(void) {
    for (FieldActor *a = g_FieldActorListHead; a; a = a->next)
        for (int i = 0; i < s_shadowless_n; i++)
            if (s_shadowless[i] == a) { a->flags &= ~0x400u; break; }
    s_shadowless_n = 0;
}

/* PE turns the pad into a direction from its camera's base angles, which the host room's scripts set
 * for the host's cameras. In battle the picture is the room's camera: up is into its picture. Through a
 * camera cut the angles follow the shared rule the field walk uses (pe_re_walk_axes.c): a held stick
 * keeps its heading, the new camera's applies once it is let go or steered well away. The host's angles
 * come back after the battle. */
static struct { int saved, on; u16 digital, analog; PeReWalkAxes axes; } s_battle_angle;

static void battle_angles(void) {
    GeomScrollCoordinates *c = &g_GeomScroll.state.position;
    if (!s_battle_angle.saved) {
        s_battle_angle.digital = c->baseAngleDigital, s_battle_angle.analog = c->baseAngleAnalog;
        s_battle_angle.saved = 1;
        pe_re_walk_axes_reset(&s_battle_angle.axes);
    }
    if (!s_camera.distance) return;
    double sx = 0, sy = 0;
    const int ax = (int)g_PadPackets[0].leftX - 128, ay = (int)g_PadPackets[0].leftY - 128;
    if ((g_PadPackets[0].header & 0xF000) == 0x7000 && (abs(ax) > 48 || abs(ay) > 48)) sx = ax, sy = ay;
    else {
        sx = (g_FieldPadBits & FIELD_PAD_RIGHT ? 1 : 0) - (g_FieldPadBits & FIELD_PAD_LEFT ? 1 : 0);
        sy = (g_FieldPadBits & FIELD_PAD_DOWN ? 1 : 0) - (g_FieldPadBits & FIELD_PAD_UP ? 1 : 0);
    }
    pe_re_walk_axes_step(&s_battle_angle.axes, pe_re_walk_axes_rule(), sx, sy, s_camera.right_x, s_camera.right_z);
    const PeReWalkAxes *a = &s_battle_angle.axes;
    const u16 yaw = (u16)((int)lround(atan2(-a->right_z, a->right_x) * (2048.0 / acos(-1.0))) & 4095);
    c->baseAngleDigital = c->baseAngleAnalog = yaw;
    s_battle_angle.on = 1;
}

static void battle_angles_back(void) {
    if (!s_battle_angle.saved) return;
    g_GeomScroll.state.position.baseAngleDigital = s_battle_angle.digital;
    g_GeomScroll.state.position.baseAngleAnalog = s_battle_angle.analog;
    s_battle_angle.saved = s_battle_angle.on = 0;
}

static void clear_field_texture(void);
static void free_door_meshes(void);

static GteMatrix backdrop_view_matrix(void) {
    GteMatrix v = s_camera.view;
    const double delta[3] = {
        (s_backdrop.room[0] - s_camera.eye[0]) / RE_UNITS_PER_PE_UNIT - s_backdrop.anchor[0],
        (s_backdrop.room[1] - s_camera.eye[1]) / RE_UNITS_PER_PE_UNIT - s_backdrop.anchor[1],
        (s_backdrop.room[2] - s_camera.eye[2]) / RE_UNITS_PER_PE_UNIT - s_backdrop.anchor[2]
    };
    for (int row = 0; row < 3; row++) {
        const s16 *m = v.m[row];
        v.t[row] = (s32)lround((m[0] * delta[0] + m[1] * delta[1] + m[2] * delta[2]) / 4096.0);
    }
    return v;
}

static void pe_re_scale(void);

static uint32_t s_backdrop_claim;   /* the picture's place in the game's texture memory, in battle */

static void backdrop_off(int restore) {
    battle_walk_off();
    battle_angles_back();
    if (!s_backdrop.on) return;
    shadows_back();
    if (restore) {
        GeomScrollCoordinates *c = &g_GeomScroll.state.position;
        if (c->matrixWords) *(GteMatrix *)c->matrixWords = s_backdrop.saved_view;
        if (c->projectionDistance) *c->projectionDistance = s_backdrop.saved_distance;
        c->lightTint = s_backdrop.saved_light, c->meshTintLevel = s_backdrop.saved_tint_level;
        g_GameState.bank_value_f8 = s_backdrop.saved_sound_near;
        g_GameState.bank_value_fa = s_backdrop.saved_sound_far;
        /* the room stays up through a battle: its current camera's picture (the battle may have
         * changed camera); else what the battle covered */
        const uint16_t *pages = s_show && s_picture ? s_picture : s_backdrop.saved_pages;
        if (pages) {
            RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
            DrawSync(0);
            /* PE's own picture goes back only when the field never put one of RE-Play's there */
            if (pages == s_picture || s_original_picture) picture_upload(&r, (void *)pages);
            else picture_give_back(&r, (void *)pages);
            DrawSync(0);
            forget_scroll();
        }
    }
    free(s_backdrop.saved_pages);
    s_backdrop.saved_pages = NULL;
    pe_vram_release(&s_backdrop_claim);   /* the game's own pixels are back */
    s_backdrop.on = 0;
    pe_re_scale();
    s_bystanders = s_investigating = s_onlookers = 0;
    pe_re_stage_pick_marks(0, 0, -1);
    pe_re_stage_overlays_clear_marks();
}

static void backdrop_on(const FieldActor *aya) {
    GeomScrollCoordinates *c = &g_GeomScroll.state.position;
    RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
    if (!c->matrixWords || !c->projectionDistance || !s_picture) return;
    s_backdrop.anchor[0] = aya->pos_x / 65536.0;
    s_backdrop.anchor[1] = aya->pos_y / 65536.0;
    s_backdrop.anchor[2] = aya->pos_z / 65536.0;
    /* An off-map battle started in place (pe_anchor_battle) already placed Aya at her anchor. */
    s_backdrop.still = (aya->flags & 0x80) ? BACKDROP_SETTLE : 0;
    s_backdrop.saved_view = *(GteMatrix *)c->matrixWords;
    s_backdrop.saved_distance = *c->projectionDistance;
    s_backdrop.saved_light = c->lightTint, s_backdrop.saved_tint_level = c->meshTintLevel;
    s_backdrop.saved_sound_near = g_GameState.bank_value_f8;
    s_backdrop.saved_sound_far = g_GameState.bank_value_fa;
    /* G4: immediately publish the anchored RE2 view matrix and PE's standard 3D audio depth range
     * so Akao_Calc3DPan projects positional battle sounds accurately from frame 0 at the anchor. */
    *(GteMatrix *)c->matrixWords = backdrop_view_matrix();
    *c->projectionDistance = s_camera.distance;
    g_GameState.bank_value_f8 = 0x100;
    g_GameState.bank_value_fa = 0x800;
    /* T0-7: the picture writes over the game's own texture memory for the battle; the log says if
     * the battle loaded an image there or loads one there later (pe_vram_api.h) */
    pe_vram_release(&s_backdrop_claim);
    s_backdrop_claim = pe_vram_claim("re_play", "battle room picture", VRAM_X, VRAM_Y, PIC_W, PIC_H, PE_TEX_SCOPE_BATTLE);
    DrawSync(0);
    if ((s_backdrop.saved_pages = malloc(PIC_W * PIC_H * sizeof *s_backdrop.saved_pages)) != NULL) {
        StoreImage(&r, s_backdrop.saved_pages);
        DrawSync(0);
    }
    picture_upload(&r, s_picture);
    DrawSync(0);
    forget_scroll();
    s_backdrop.on = 1;
    pe_re_scale();
}

/* During the battle: the room's camera as PE's own, the screen held where the picture is; the
 * actors drawn through the same view (`out`). */
static void backdrop_camera(PeHookFieldCamera *out) {
    GeomScrollCoordinates *c = &g_GeomScroll.state.position;
    const GteMatrix v = backdrop_view_matrix();
    *(GteMatrix *)c->matrixWords = v;
    *(GteMatrix *)out->matrix = v;
    out->distance = s_camera.distance;
    out->player_only = 0;
    *c->projectionDistance = s_camera.distance;
    c->screenOffsetX = 160, c->screenOffsetY = 112;
    c->lightTint = s_backdrop.light, c->meshTintLevel = s_backdrop.tint_level;   /* lit as she was in the room */
    u8 shade = s_backdrop.shade, light_up = s_backdrop.light_up, light_down = s_backdrop.light_down;
    const PeReRoomLight *scene = pe_re_stage_death_light();
    if (scene || s_room_light.active) {
        uint8_t rgb[3];
        const int there = scene && s_battle_walk.on;
        pe_re_light_actor_vertical(scene ? scene : bodies_light(), there ? s_battle_walk.x : s_walk.x, s_walk.y - 900.0,
                                   there ? s_battle_walk.z : s_walk.z, rgb, &shade, &light_up, &light_down);
        c->lightTint = (RenderLightColor){rgb[0], rgb[1], rgb[2]};
    }
    for (FieldActor *a = g_FieldActorListHead; a; a = a->next) {   /* not by the PE room's light zones */
        a->render_object.shade = shade;
        a->render_object.lightPositiveY = light_up;
        a->render_object.lightNegativeY = light_down;
    }
}

int pe_re_stage_backdrop_arm(void) {
    if (!s_show || !s_walk.active || !s_picture || !s_camera.distance) return 0;
    backdrop_off(1);
    s_backdrop.room[0] = s_walk.x, s_backdrop.room[1] = s_walk.y, s_backdrop.room[2] = s_walk.z;
    s_backdrop.light = g_GeomScroll.state.position.lightTint;
    s_backdrop.tint_level = g_GeomScroll.state.position.meshTintLevel;
    if (g_PlayerEntity) {
        s_backdrop.shade = g_PlayerEntity->render_object.shade;
        s_backdrop.light_up = g_PlayerEntity->render_object.lightPositiveY;
        s_backdrop.light_down = g_PlayerEntity->render_object.lightNegativeY;
    }
    s_backdrop.armed = 1;
    return 1;
}

void pe_re_stage_backdrop_release(void) {
    backdrop_off(1);
    s_backdrop.armed = 0;
}

int pe_re_stage_backdrop_shown(void) { return s_backdrop.on; }

static int on_camera(void *ctx, void *user) {
    (void)user;
    PeHookFieldCamera *camera = ctx;
    const FieldActor *aya = camera->player;
    if (s_backdrop.armed) {
        const int battle = aya && pe_in_battle();
        if (battle && !s_backdrop.on) backdrop_on(aya);
        else if (!battle && s_backdrop.on) backdrop_off(1);
        if (s_backdrop.on) {
            shadows_off();                             /* joiners too, as they come */
            battle_angles();
            /* PE walks her to her battle place first (in a warped PE fight): follow her until she
             * stands still, but never drag the anchor once the player is moving her with the pad.
             * Her entry run can pause before it starts; until the battle clock runs (it starts when
             * the entry ends) she has not settled, or the room's walls would end the run short and
             * the entry would wait for her forever. */
            if (s_backdrop.still < BACKDROP_SETTLE) {
                const int pad_move = !(g_FieldMoveLock & 1) &&
                    ((g_FieldPadBits & (FIELD_PAD_UP | FIELD_PAD_DOWN | FIELD_PAD_LEFT | FIELD_PAD_RIGHT)) ||
                     ((g_PadPackets[0].header & 0xF000) == 0x7000 &&
                      (abs((int)g_PadPackets[0].leftX - 128) > 16 || abs((int)g_PadPackets[0].leftY - 128) > 16)));
                if (pad_move) {
                    s_backdrop.still = BACKDROP_SETTLE;
                } else {
                    const double x = aya->pos_x / 65536.0, y = aya->pos_y / 65536.0, z = aya->pos_z / 65536.0;
                    const int moved = x != s_backdrop.anchor[0] || y != s_backdrop.anchor[1] || z != s_backdrop.anchor[2];
                    s_backdrop.anchor[0] = x, s_backdrop.anchor[1] = y, s_backdrop.anchor[2] = z;
                    s_backdrop.still = moved || !g_BattleFrameCounter ? 0 : s_backdrop.still + 1;
                }
            }
            if (s_backdrop.still >= BACKDROP_SETTLE && s_walk.collision.count) {
                battle_walk((FieldActor *)aya);
                if (!pe_re_stage_death_shown()) battle_follow();
            }
            backdrop_camera(camera);
            return 1;
        }
    }
    if (!s_show || !s_camera.distance || !aya || !s_walk.active) {
        aya_pe_shadow(0);
        return 0;
    }
    {
        int hers = 0;
        for (int i = 0; i < s_shadow_count; i++) hers |= s_shadows[i].work == 0;
        aya_pe_shadow(hers);
    }
    /* Only the render changes position. The native player stays at the
     * host location for its floor, contact checks, and save data. */
    double delta[3] = {
        (s_walk.x - s_camera.eye[0]) / RE_UNITS_PER_PE_UNIT - aya->pos_x / 65536.0,
        (s_walk.y - s_camera.eye[1]) / RE_UNITS_PER_PE_UNIT - aya->pos_y / 65536.0,
        (s_walk.z - s_camera.eye[2]) / RE_UNITS_PER_PE_UNIT - aya->pos_z / 65536.0
    };
    for (int row = 0; row < 3; row++) {
        const s16 *m = s_camera.view.m[row];
        s_camera.view.t[row] = (s32)lround((m[0] * delta[0] + m[1] * delta[1] + m[2] * delta[2]) / 4096.0);
    }
    camera->player_only = 1;
    camera->player_yaw = s_walk.yaw;
    *(GteMatrix *)camera->matrix = s_camera.view;
    camera->distance = s_camera.distance;
    if (s_room_light.active) {
        uint8_t rgb[3], shade = 128, pos_y = 127, neg_y = 127;
        if (!s_room_light_saved) {
            s_saved_room_light = g_GeomScroll.state.position.lightTint;
            if (g_PlayerEntity) {
                s_saved_aya_shade = g_PlayerEntity->render_object.shade;
                s_saved_aya_light_up = g_PlayerEntity->render_object.lightPositiveY;
                s_saved_aya_light_down = g_PlayerEntity->render_object.lightNegativeY;
            }
            s_room_light_saved = 1;
        }
        pe_re_light_actor_vertical(bodies_light(), s_walk.x, s_walk.y - 900.0, s_walk.z,
                                   rgb, &shade, &pos_y, &neg_y);
        g_GeomScroll.state.position.lightTint = (RenderLightColor){rgb[0], rgb[1], rgb[2]};
        if (g_PlayerEntity) {
            g_PlayerEntity->render_object.shade = shade;
            g_PlayerEntity->render_object.lightPositiveY = pos_y;
            g_PlayerEntity->render_object.lightNegativeY = neg_y;
        }
    } else if (s_room_light_saved) {
        restore_room_light();
    }
    return 1;
}

/* The right half begins at x=480 in VRAM, on the texture page at x=448.
 * Rectangles use the same texels and crop for the backdrop and the masks. */
static void picture_quad(RenderTexturedQuad *q, int x0, int y0, int x1, int y1) {
    memset(q, 0, sizeof *q);
    q->tag.length = 9;
    q->color.bytes.r = q->color.bytes.g = q->color.bytes.b = 128;
    q->color.bytes.code = 0x2C;
    int page_offset = x0 < PIC_SPLIT ? 0 : 128;
    q->tpage = (u16)(((VRAM_X + page_offset) / 64) | (VRAM_Y / 256) << 4 | 2 << 7);
    q->x0 = q->x2 = (u16)x0;
    q->x1 = q->x3 = (u16)x1;
    q->y0 = q->y1 = (u16)(y0 - PIC_TOP);
    q->y2 = q->y3 = (u16)(y1 - PIC_TOP);
    q->u0 = q->u2 = (u8)(x0 - page_offset);
    q->u1 = q->u3 = (u8)(x1 - page_offset);
    q->v0 = q->v1 = (u8)y0;
    q->v2 = q->v3 = (u8)y1;
}

/* A mask pixel's ordering step (pe_re_depth.h); ROOM_BACKGROUND_OT when it is behind the backdrop. */
static int mask_bucket(uint16_t pri_depth) {
    const PeReDepth d = pe_re_depth_pe1(RE_UNITS_PER_PE_UNIT);
    const int step = pe_re_depth_mask_step(&d, pri_depth, PE_RE_MASK_UNIT_RE2);
    return step < 0 ? ROOM_BACKGROUND_OT : step;
}

/* Group adjacent opaque pixels at the same depth into rectangles once per view.
 * Sample the background at the cutout coordinates so the mask is seamless when
 * no actor covers it, and needs no separate VRAM pages. */
static int build_masks(const PeImpImageSet *set, const PeImpRoomView *view, RoomMaskPacket **out, size_t *count) {
    if (!s_camera.distance || !view->mask_count) return 1;
    uint16_t *depths = malloc(PIC_W * PIC_H * sizeof *depths);
    if (!depths) return -1;
    int rc = pe_imp_room_foreground_depth_groups(set, (uint32_t)s_view, view, s_mask_groups, depths);
    size_t capacity = 0;
    if (rc) goto done;
    for (int y = PIC_TOP; y < PIC_TOP + FIELD_H; y++) {
        for (int x = 0; x < PIC_W; x++) {
            uint16_t depth = depths[y * PIC_W + x];
            int bucket = mask_bucket(depth);
            if (bucket >= ROOM_BACKGROUND_OT) continue;
            int edge = x < PIC_SPLIT ? PIC_SPLIT : PIC_W;
            int end_x = x + 1, end_y = y + 1;
            while (end_x < edge && depths[y * PIC_W + end_x] == depth) end_x++;
            size_t width = (size_t)(end_x - x) * sizeof *depths;
            while (end_y < PIC_TOP + FIELD_H && !memcmp(depths + y * PIC_W + x, depths + end_y * PIC_W + x, width))
                end_y++;
            if (*count == capacity) {
                size_t next = capacity ? capacity * 2 : 128;
                RoomMaskPacket *packets = realloc(*out, next * sizeof *packets);
                if (!packets) {
                    free(*out);
                    *out = NULL;
                    *count = 0;
                    rc = -1;
                    goto done;
                }
                *out = packets;
                capacity = next;
            }
            RoomMaskPacket *packet = &(*out)[(*count)++];
            picture_quad(&packet->quad[0], x, y, end_x, end_y);
            packet->quad[1] = packet->quad[0];
            memset(packet->shift, 0, sizeof packet->shift);
            memset(packet->scrolled, 0, sizeof packet->scrolled);
            memset(packet->off, 0, sizeof packet->off);
            packet->depth = (uint16_t)bucket;
            for (int row = y; row < end_y; row++) memset(depths + row * PIC_W + x, 0xff, width);
            x = end_x - 1;
        }
    }
done:
    free(depths);
    return rc;
}

/* Aya's standing height in PE units, from her model's first idle frame (once). */
static double aya_height(void) {
    if (s_aya_height <= 0) {
        PeModelSource src;
        PeViewFit fit;
        memset(&src, 0, sizeof src);
        src.kind = PE_MODEL_SKIN, src.map = PE_AYA_BANK;
        const PeModel *m = pe_model_load(&src);
        s_aya_height = m && pe_model_fit(m, &fit) && fit.y1 - fit.y0 > 50 ? fit.y1 - fit.y0 : 600;
        pe_mod_log(NULL, "re play: Aya stands %.0f PE units tall", s_aya_height);
    }
    return s_aya_height;
}

/* S5/D16: battles use size 100's scale whatever her size (pe_re_battle_room_scale). */
static void pe_re_scale(void) {
    s_scale = pe_re_battle_room_scale(RE_PERSON_HEIGHT, aya_height(), s_size, s_backdrop.on);
}



/* The decoded picture into VRAM, kept for a battle backdrop, with its foreground masks. Takes `pix`. */
static void install_picture(const uint8_t *rgb, uint16_t *pix, const PeImpImageSet *set, const PeImpRoomView *view) {
    for (int i = 0; i < PIC_W * PIC_H; i++) {
        unsigned r = rgb[i * 3] >> 3, g = rgb[i * 3 + 1] >> 3, b = rgb[i * 3 + 2] >> 3;
        uint16_t v = (uint16_t)(r | g << 5 | b << 10);
        pix[i] = v ? v : 0x8000;                    /* 0 would be see-through: keep black opaque */
    }
    RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
    DrawSync(0);
    /* PE's own room picture, put back by pe_re_stage_hide. Kept even while the screen is blacked out:
     * a game started from the title is, and can still be stopped into PE's room. */
    if (!s_show && !s_original_picture && (s_original_picture = malloc(PIC_W * PIC_H * sizeof *s_original_picture))) {
        StoreImage(&r, s_original_picture);
        DrawSync(0);
    }
    picture_upload(&r, pix);
    DrawSync(0);                                     /* retires packets for the previous view */
    forget_scroll();                                 /* Bg_draw puts the whole picture up first */
    free(s_picture);
    s_picture = pix;                                 /* kept for a battle backdrop */
    pe_re_hd_picture(s_walk.room_id, s_view, pix, PIC_W, PIC_H, VRAM_X, VRAM_Y);   /* its HD version, if a pack has it */
    free_masks();
    build_masks(set, view, &s_masks, &s_mask_count);
}

int pe_re_stage_show(const char *room_id, const PeImpRoomLogic *logic, int camera, int floor, int place, double x,
                     double z, int facing, char *why, size_t n) {
    s_logic = logic;
    if (strcmp(room_id, s_walk.room_id)) {
        pe_re_stage_effects_clear();
        clear_field_texture();
        pe_cost_place(room_id);                      /* each room's frame cost reported on its own */
    }
    PeImpImageSet *set = NULL;
    pe_re_scale();
    int rc = -1;
    uint32_t size = 0;
    if (!s_store || pe_imp_catalog_imageset(s_store, room_id, &set, why, n)) {
        if (why && n && !*why) snprintf(why, n, "%s isn't imported", room_id);
        return -1;
    }
    const uint8_t *frame = pe_imp_imageset_frame(set, (uint32_t)camera, &size);
    uint8_t *rgb = malloc(PIC_W * PIC_H * 3);
    uint16_t *pix = malloc(PIC_W * PIC_H * 2);
    PeImpRoomView view;
    if (!frame) snprintf(why, n, "%s has no camera %d (%u views)", room_id, camera, set->count);
    else if (!rgb || !pix) snprintf(why, n, "out of memory");
    else if (set->width != PIC_W || set->height != PIC_H) snprintf(why, n, "not a 320 x 240 room picture");
    else if (pe_imp_room_view(set, (uint32_t)camera, &view) || view.game != PE_IMP_RE2)
        snprintf(why, n, "only RE2 cameras are drawn so far");
    else if (pe_imp_mdec_decode(frame, size, PIC_W, PIC_H, rgb, why, n)) {}
    else {
        const int camera_only = s_walk.active && place && camera != s_view &&
                                !strcmp(room_id, s_walk.room_id) && floor == s_walk.floor &&
                                x == s_walk.x && z == s_walk.z;
        s_view = camera;
        prepare_camera(&view);
        uint32_t coll = 0;
        const uint8_t *data = logic ? pe_imp_logic_section(logic, PE_IMP_LOGIC_COLL, NULL, &coll) : NULL;
        if (!s_camera.distance) snprintf(why, n, "camera %d has no projection", camera);
        else if (!camera_only && (!data || pe_imp_re2_collision_all(data, coll, &s_walk.collision)) &&
                 pe_imp_re2_image_collision(set, &s_walk.collision))
            snprintf(why, n, "%s has no collision", room_id);
        else if (!place && !spawn_on_floor()) snprintf(why, n, "no free floor in camera %d", camera);
        else {
            if (!camera_only) {
                walk_forget();
                s_walk.floor = floor;
                s_walk.y = -(double)floor * PE_RE2_FLOOR_HEIGHT;
                if (place) {                                 /* a door's landing point: clear of walls */
                    s_walk.x = x, s_walk.z = z, s_walk.yaw = facing;
                    s_walk.ghost = !pe_re_free_spot(&s_walk.collision, floor, &s_walk.x, &s_walk.z, AYA_ROOM_RADIUS, 2000);
                } else {
                    s_walk.ghost = 0;
                }
            }
            snprintf(s_walk.room_id, sizeof s_walk.room_id, "%s", room_id);
            install_picture(rgb, pix, set, &view);
            pix = NULL;
            s_walk.active = 1;
            s_show = 1;
            whole_size();
            rc = 0;
        }
    }
    free(rgb);
    free(pix);
    free(set);
    return rc;
}

/* G3: another camera of the shown room in battle: its picture, foreground masks and view. Aya, the
 * collision and the backdrop's saved pages are left as they are. 0, or -1 (logged). */
int pe_re_stage_battle_camera(int camera) {
    char why[160] = "";
    PeImpImageSet *set = NULL;
    PeImpRoomView view;
    uint32_t size = 0;
    int rc = -1;
    if (!s_backdrop.on || !s_show || camera == s_view || pe_re_stage_death_shown()) return -1;
    if (pe_imp_catalog_imageset(s_store, s_walk.room_id, &set, why, sizeof why)) {
        pe_mod_log(NULL, "re play: battle camera %d: %s", camera, why);
        return -1;
    }
    const uint8_t *frame = pe_imp_imageset_frame(set, (uint32_t)camera, &size);
    uint8_t *rgb = malloc(PIC_W * PIC_H * 3);
    uint16_t *pix = malloc(PIC_W * PIC_H * 2);
    if (frame && rgb && pix && set->width == PIC_W && set->height == PIC_H &&
        !pe_imp_room_view(set, (uint32_t)camera, &view) && view.game == PE_IMP_RE2 &&
        !pe_imp_mdec_decode(frame, size, PIC_W, PIC_H, rgb, why, sizeof why)) {
        const int old_view = s_view;
        s_view = camera;
        prepare_camera(&view);
        if (s_camera.distance) {
            install_picture(rgb, pix, set, &view);
            pix = NULL;
            rc = 0;
        } else {
            s_view = old_view;                        /* no projection: keep the one we have */
            snprintf(why, sizeof why, "camera %d has no projection", camera);
        }
    }
    if (rc) pe_mod_log(NULL, "re play: battle camera %d: %s", camera, why[0] ? why : "not drawable");
    free(rgb);
    free(pix);
    free(set);
    return rc;
}

int pe_re_stage_shown_camera(void) { return s_show ? s_view : -1; }

/* The shown camera's area doesn't reach there */
static int outside_view(double x, double z) {
    if (!s_show) return 0;
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    if (api && api->struct_size >= offsetof(PeRePlayApi, in_camera_area) + sizeof api->in_camera_area && api->in_camera_area)
        return !api->in_camera_area(s_view, x, z);   /* (it knows the cameras a script has swapped) */
    return !pe_re_in_camera_area(s_logic, NULL, s_view, x, z);
}

int pe_re_stage_battle_hides(double x, double z) { return s_backdrop.on && outside_view(x, z); }

/* Move a quad's screen corners (the screen shake); its texture stays as it was. */
static void shift_quad(RenderTexturedQuad *q, int dx, int dy) {
    if (!dx && !dy) return;
    q->x0 = (u16)(q->x0 + dx), q->x1 = (u16)(q->x1 + dx), q->x2 = (u16)(q->x2 + dx), q->x3 = (u16)(q->x3 + dx);
    q->y0 = (u16)(q->y0 + dy), q->y1 = (u16)(q->y1 + dy), q->y2 = (u16)(q->y2 + dy), q->y3 = (u16)(q->y3 + dy);
}

/* How RE2 screen line `line` moves on screen this frame (copying from dy lines down moves it up). */
static void line_move(int line, int *dx, int *dy) {
    *dx = *dy = 0;
    if (!s_lines_on || line < 0 || line >= RE_LINES) return;
    *dx = s_line_dx[line], *dy = -s_line_dy[line];
}

/* A slot's foreground masks to (dx, dy) from where they were built, each also by the line move at its
 * middle row when `lines` is set. */
static void shift_masks(int slot, int dx, int dy, int lines, int scroll) {
    for (size_t i = 0; i < s_mask_count; i++) {
        RoomMaskPacket *m = &s_masks[i];
        RenderTexturedQuad *q = &m->quad[slot];
        /* the last picture row it samples, as built (texture rows are 8 bits: they wrap) */
        const int bottom = ((q->v2 > q->v0 ? q->v2 : q->v0) - m->scrolled[slot]) & 0xFF;
        if (scroll != m->scrolled[slot]) {                 /* its picture rows sit `scroll` lower in VRAM now */
            const int by = scroll - m->scrolled[slot];
            q->v0 = (u8)(q->v0 + by), q->v1 = (u8)(q->v1 + by), q->v2 = (u8)(q->v2 + by), q->v3 = (u8)(q->v3 + by);
            m->scrolled[slot] = (int16_t)scroll;
        }
        m->off[slot] = bottom + scroll > 255;              /* past the page: below the screen anyway */
        int tx = dx, ty = dy + scroll;
        if (lines && s_lines_on) {
            int lx, ly;
            const int mid = ((int16_t)m->quad[slot].y0 + (int16_t)m->quad[slot].y2) / 2 - m->shift[slot][1] + PIC_TOP;
            line_move(mid, &lx, &ly);
            tx += lx, ty += ly;
        }
        shift_quad(&m->quad[slot], tx - m->shift[slot][0], ty - m->shift[slot][1]);
        m->shift[slot][0] = (int16_t)tx, m->shift[slot][1] = (int16_t)ty;
    }
}

static void link_quad(RenderNativeTag *entry, RenderTexturedQuad *quad);

/* The picture in strips for the line moves (and the shake on top), into `ordering`'s background. */
static void link_line_strips(RenderNativeTag *ordering, int slot, u8 shade) {
    int n = 0;
    for (int line = PIC_TOP; line < PIC_TOP + FIELD_H;) {
        int dx, dy;
        line_move(line, &dx, &dy);
        const int src = line - dy < 0 ? 0 : line - dy >= PIC_H ? PIC_H - 1 : line - dy;
        int end = line + 1;
        while (end < PIC_TOP + FIELD_H) {                  /* lines moving alike, from rows in a run */
            int ex, ey;
            line_move(end, &ex, &ey);
            if (ex != dx || end - ey != src + (end - line) || end - ey >= PIC_H) break;
            end++;
        }
        for (int half = 0; half < 2; half++) {
            RenderTexturedQuad *q = &s_line_quads[slot][n++];
            picture_quad(q, half ? PIC_SPLIT : 0, line, half ? PIC_W : PIC_SPLIT, end);
            q->v0 = q->v1 = (u8)src;                       /* rows src.. for screen lines line.. */
            q->v2 = q->v3 = (u8)(src + (end - line));
            q->color.bytes.r = q->color.bytes.g = q->color.bytes.b = shade;
            shift_quad(q, dx + s_shake[0], s_shake[1]);
            link_quad(&ordering[ROOM_BACKGROUND_OT], q);
        }
        line = end;
    }
}

static void link_quad(RenderNativeTag *entry, RenderTexturedQuad *quad) {
    quad->tag.address = entry->address;
    entry->address = (uintptr_t)quad;
}

/* Accessors exported to stage submodules (pe_re_stage_internal.h) */
const char *pe_re_stage_store_path(void) { return s_store; }
const char *pe_re_stage_room_id(void) { return s_walk.room_id; }
int pe_re_stage_is_shown(void) { return s_show; }
int pe_re_stage_is_backdrop_on(void) { return s_backdrop.on; }
double pe_re_stage_backdrop_room_y(void) { return s_backdrop.room[1]; }
double pe_re_stage_camera_distance(void) { return s_camera.distance; }
void pe_re_stage_camera_view_point(const double point[3], double view[3]) {
    for (int row = 0; row < 3; row++) {
        view[row] = 0;
        for (int col = 0; col < 3; col++)
            view[row] += s_camera.view.m[row][col] * (point[col] - s_camera.eye[col]) / 4096.0;
    }
}
uint16_t *pe_re_stage_room_picture(void) { return s_picture; }
uint16_t *pe_re_stage_orig_picture(void) { return s_original_picture; }
void pe_re_stage_forget_scroll(void) { forget_scroll(); }
void pe_re_stage_picture_upload(RECT *r, void *pixels) { picture_upload(r, pixels); }
void pe_re_stage_picture_give_back(RECT *r, void *pixels) { picture_give_back(r, pixels); }
void pe_re_stage_picture_quad(RenderTexturedQuad *q, int x0, int y0, int x1, int y1) { picture_quad(q, x0, y0, x1, y1); }
void pe_re_stage_link_quad(RenderNativeTag *entry, RenderTexturedQuad *quad) { link_quad(entry, quad); }
static int project_field_point(double x, double y, double z, double screen[3]);
static void link_field_triangle(RenderNativeTag *entry, RenderColorTrianglePacket *packet);
int pe_re_stage_project_point(double x, double y, double z, double screen[3]) { return project_field_point(x, y, z, screen); }
void pe_re_stage_link_field_tri(RenderNativeTag *entry, RenderColorTrianglePacket *packet) { link_field_triangle(entry, packet); }

/* A script's fade `i` as a blended full-screen tile, put first in `entry`'s list (drawn before what
 * the entry already holds). */
static void link_fade(RenderNativeTag *entry, int slot, int i) {
    if (!s_fade[i].on) return;
    RenderModeTilePacket *p = &s_fade_tiles[slot][i];
    memset(p, 0, sizeof *p);
    SetDrawTPage(&p->mode, 0, 1, GetTPage(0, s_fade[i].blend, 0, 0));
    SetTile(&p->tile);
    MargePrim(&p->mode, &p->tile);
    SetSemiTrans(&p->tile, 1);
    p->tile.r0 = s_fade[i].r, p->tile.g0 = s_fade[i].g, p->tile.b0 = s_fade[i].b;
    p->tile.x0 = 0, p->tile.y0 = 0, p->tile.w = PIC_W, p->tile.h = FIELD_H;
    p->mode.tag.address = entry->address;
    entry->address = (uintptr_t)p;
}

/* All of them. Each goes in ahead of what its entry holds, so it draws after what is linked there later, and the
 * lowest draws last, as RE2's AddPrim stacks them. */
static void link_fades(RenderNativeTag *ordering, int slot) {
    for (int i = 0; i < 4; i++)
        link_fade(&ordering[pe_re_scd_fade_over((unsigned)i) ? FIELD_UI_OT_LAST + 1 : ROOM_BACKGROUND_OT], slot, i);
}

static int project_field_point(double x, double y, double z, double screen[3]) {
    const double relative[] = {x - s_camera.eye[0], y - s_camera.eye[1], z - s_camera.eye[2]};
    double view[3] = {0};
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            view[row] += s_camera.view.m[row][col] * relative[col] / 4096.0;
    const PeReDepth d = pe_re_depth_pe1(RE_UNITS_PER_PE_UNIT);
    const double depth = pe_re_depth_at(&d, view[2]);
    if (depth < 1 || depth >= ROOM_BACKGROUND_OT) return 0;
    screen[0] = PIC_W / 2 + s_camera.distance * view[0] / view[2];
    screen[1] = FIELD_H / 2 + s_camera.distance * view[1] / view[2];
    screen[2] = depth;
    return fabs(screen[0]) < 1024 && fabs(screen[1]) < 1024;
}

/* A person standing at x, z on floor height y is in the picture: their feet or their chest is. */
int pe_re_stage_in_view(double x, double y, double z) {
    if (!s_show || !s_camera.distance) return 0;
    for (int i = 0; i < 2; i++) {
        double screen[3];
        if (project_field_point(x, y - 1500.0 * i, z, screen) && screen[0] >= 0 && screen[0] < PIC_W &&
            screen[1] >= 0 && screen[1] < FIELD_H)
            return 1;
    }
    return 0;
}

/* The texture `ref` holds, NULL once it has been let go */
static FieldTexture *field_texture_of(PeReTexRef ref) {
    const int slot = pe_re_tex_slot(&s_texture_slots, ref);
    return slot < 0 ? NULL : &s_field_textures[slot];
}

static void release_field_texture_ref(PeReTexRef *ref) {
    FieldTexture *texture = field_texture_of(*ref);
    if (texture) {
        pe_tex_drop(&texture->hold);
        memset(texture, 0, sizeof *texture);
        pe_re_tex_drop(&s_texture_slots, *ref);
    }
    *ref = (PeReTexRef){0, 0};
}

static void release_field_texture(unsigned kind) {
    if (kind >= FIELD_MESH_KINDS) return;
    release_field_texture_ref(&s_texture_by_kind[kind]);
    s_texture_failed[kind] = 0;
}

static void free_field_mesh(unsigned kind) {
    release_field_texture(kind);
    pe_re_shaped_free(s_field_mesh[kind].shaped);
    pe_re_bent_free(s_field_mesh[kind].bent);
    pe_imp_model_free(&s_field_mesh[kind].model);
    pe_imp_animation_free(&s_field_mesh[kind].moves);
    memset(&s_field_mesh[kind], 0, sizeof s_field_mesh[kind]);
}

/* Let every texture go. Whoever still has a reference finds it gone and uploads again. */
static void clear_field_texture(void) {
    for (int i = 0; i < FIELD_TEXTURE_SLOTS; i++)
        if (s_field_textures[i].model) pe_tex_drop(&s_field_textures[i].hold);
    memset(s_field_textures, 0, sizeof s_field_textures);
    pe_re_tex_clear(&s_texture_slots);
    memset(s_texture_failed, 0, sizeof s_texture_failed);
}

static int ledge_camera(void) {
    PeImpImageSet *set = NULL;
    char why[160];
    if (pe_imp_catalog_imageset(s_store, s_walk.room_id, &set, why, sizeof why)) return s_view;
    PeImpRoomView current;
    if (pe_imp_room_view(set, (uint32_t)s_view, &current)) {
        free(set);
        return s_view;
    }
    int best = s_view;
    double score = HUGE_VAL;
    const double yaw = s_walk.yaw * FIELD_TURN_RADIANS;
    for (uint32_t i = 0; i < set->count; i++) {
        PeImpRoomView view;
        if (pe_imp_room_view(set, i, &view)) continue;
        prepare_camera(&view);
        double start[3], end[3];
        if (!s_camera.distance ||
            !project_field_point(s_walk.x, s_walk.y - 1000, s_walk.z, start) ||
            !project_field_point(s_walk.x - 1000 * sin(yaw), s_walk.y - 2800,
                                 s_walk.z - 1000 * cos(yaw), end)) continue;
        const double distance = fmax(hypot(start[0] - PIC_W / 2, start[1] - FIELD_H / 2),
                                     hypot(end[0] - PIC_W / 2, end[1] - FIELD_H / 2));
        if (distance < score) best = (int)i, score = distance;
    }
    prepare_camera(&current);
    free(set);
    return best;
}

int pe_re_stage_to_ledge(int *camera) {
    if (!s_walk.active || s_climb.row.b || s_walk.floor < 0 || s_walk.floor >= 31) return 0;
    const double margin = AYA_ROOM_RADIUS + 40;
    for (unsigned i = 0; i < s_walk.collision.count; i++) {
        const PeRe2Collider *c = &s_walk.collision.entries[i];
        if (!climb_surface(c, s_walk.floor)) continue;
        const double mid_x = (c->x0 + c->x1) / 2.0, mid_z = (c->z0 + c->z1) / 2.0;
        const double x[] = {c->x0 - margin, mid_x, c->x1 + margin, mid_x};
        const double z[] = {mid_z, c->z1 + margin, mid_z, c->z0 - margin};
        static const int dx[] = {1, 0, -1, 0}, dz[] = {0, -1, 0, 1};
        for (int dir = 0; dir < 4; dir++) {
            if (blocked_here(x[dir], z[dir]) || pe_imp_re2_blocked_on(&s_walk.collision,
                (unsigned)s_walk.floor + 1, x[dir] + 1000 * dx[dir], z[dir] + 1000 * dz[dir], AYA_ROOM_RADIUS)) continue;
            s_walk.x = x[dir], s_walk.z = z[dir], s_walk.yaw = pe_re_facing_of(dir * 1024);
            s_walk.ghost = 0;
            walk_forget();
            *camera = ledge_camera();
            return 1;
        }
    }
    return 0;
}

static const PeReSceneActor *scene_actor_for(const PeReEnemyPlacement *p) {
    for (int i = 0; i < s_scene_count; i++)
        if (s_scene_actors[i].slot == p->slot && s_scene_actors[i].kind == p->kind) return &s_scene_actors[i];
    return NULL;
}

static int show_placement_mesh(const PeReEnemyPlacement *p) {
    /* Show every live placed actor (enemies, bosses, and NPCs >= 0x40) once placement meshes
     * are enabled; Be_flg and hide_outside_camera handle despawned and off-camera actors. */
    if (scene_actor_for(p)) return 1;
    if (s_placement_meshes == PE_RE_MESH_OFF) return p->kind == PE_RE_KENDO || pe_re_scene_kind(p->kind);
    return 1;
}

/* Hold `texture`'s model atlas in texture memory: 1, or 0 (logged) when there's no room. */
static int field_texture_hold(FieldTexture *texture) {
    const PeImpModel *model = texture->model;
    const int words = (int)texture->columns * FIELD_TEX_COLUMN_WORDS, rows = (int)model->h;
    memset(s_field_words, 0, sizeof s_field_words);
    for (unsigned y = 0; y < model->h; y++)
        for (unsigned x = 0; x < model->w; x++)
            s_field_words[y * (unsigned)words + x / 2] |= (uint16_t)(model->image[y * model->w + x] << (8 * (x & 1)));
    const PeTexRequest request = {
        .struct_size = sizeof request, .owner = "pe_re_play", .tag = texture->label, .scope = PE_TEX_SCOPE_ROOM,
        .bpp = PE_TEX_8BPP, .tex_w = words, .tex_h = rows, .pixels = s_field_words,
        .clut_count = (int)model->pal_rows, .cluts = &model->pal[0][0],
    };
    if (!pe_tex_hold(&texture->hold, &request)) {
        pe_mod_log("pe_re_play", "No texture memory for %s (%ux%u atlas): %s", texture->label, (unsigned)model->w,
                   (unsigned)model->h, pe_tex_why_not());
        return 0;
    }
    pe_mod_log("pe_re_play", "%s texture in texture memory: page word 0x%04x, palette word 0x%04x", texture->label,
               texture->hold.at.tpage, texture->hold.at.clut_base);
    return 1;
}

/* `model`'s atlas in a free slot, held in texture memory. No reference (logged) when it doesn't fit. */
static int field_texture_fits(const PeImpModel *model) {
    return model->w <= FIELD_TEX_WORDS * 2 && model->h <= FIELD_TEX_HEIGHT && model->pal_rows && model->pal_rows <= FIELD_CLUT_ROWS;
}

static void field_texture_hd(FieldTexture *t) {
    pe_model_hd(&t->hd, &t->hold, t->asset, 0, (int)t->columns * 128, (int)t->model->h, NULL, (int)t->model->pal_rows);
}

static PeReTexRef upload_model_texture(const PeImpModel *model, const char *asset, const char *label) {
    const PeReTexRef none = {0, 0};
    if (!field_texture_fits(model)) {
        pe_mod_log("pe_re_play", "%s texture exceeds the field atlas dimensions", label);
        return none;
    }
    PeReTexRef ref = pe_re_tex_take(&s_texture_slots, FIELD_TEXTURE_SLOTS);
    FieldTexture *texture = field_texture_of(ref);
    if (!texture) {
        pe_mod_log("pe_re_play", "No field texture slot for %s", label);
        return none;
    }
    *texture = (FieldTexture){.model = model, .columns = (model->w + 127) / 128};
    snprintf(texture->label, sizeof texture->label, "%s", label);
    snprintf(texture->asset, sizeof texture->asset, "%s", asset);
    if (field_texture_hold(texture)) field_texture_hd(texture);
    else release_field_texture_ref(&ref);
    return ref;
}

/* `ref`'s texture, in texture memory. When the host has taken it back (PE's room ended), it is held
 * again. NULL when it has been let go or is refused; `ref` is then none. */
static FieldTexture *field_texture_ready(PeReTexRef *ref) {
    FieldTexture *texture = field_texture_of(*ref);
    if (texture && (pe_tex_held(&texture->hold) || field_texture_hold(texture))) {
        field_texture_hd(texture);
        return texture;
    }
    release_field_texture_ref(ref);
    return NULL;
}

static void prepare_kind_texture(unsigned kind) {
    const PeImpModel *model = &s_field_mesh[kind].model;
    if (field_texture_of(s_texture_by_kind[kind]) && !field_texture_ready(&s_texture_by_kind[kind]))
        s_texture_failed[kind] = 1;
    if (field_texture_of(s_texture_by_kind[kind]) || s_texture_failed[kind] || !model->parts) return;
    char label[16];
    snprintf(label, sizeof label, "EM%02x", kind);
    s_texture_by_kind[kind] = upload_model_texture(model, s_field_mesh[kind].asset, label);
    s_texture_failed[kind] = !field_texture_of(s_texture_by_kind[kind]);
}
static void prepare_field_texture(void) {
    for (int i = 0; i < s_placement_count; i++)
        if (show_placement_mesh(&s_placements[i])) prepare_kind_texture(s_placements[i].kind);
}

static int field_rig_supported(const PeImpModel *model) {
    for (uint32_t b = 0; b < model->bones; b++)
        if (model->parent[b] >= (int)b || (b && model->parent[b] < 0)) return 0;
    for (uint32_t p = 0; p < model->parts && p < model->bones; p++)
        if (model->part[p].tri_skin || model->part[p].quad_skin) return 0;
    return model->bones != 0;
}

static void load_field_moves(unsigned kind, const PeImpModel *model) {
    if (!field_rig_supported(model)) return;
    char id[PE_IMP_ID_MAX], why[160], game[16];
    PeImpAnimation animation = {0};
    snprintf(id, sizeof id, "%s:enemy/em%02x/moves", room_game(game, sizeof game), kind);
    if (pe_re_ahead_moves(s_store, id, &animation, why, sizeof why)) return;
    if (animation.bones == model->bones) {
        pe_re_story_fit_moves(&animation, s_field_mesh[kind].own_legs, s_field_mesh[kind].legs);
        s_field_mesh[kind].moves = animation;
        return;
    }
    pe_imp_animation_free(&animation);
}

/* A story pack's look for `kind`, in place of `model`: the moves, the number and what the scripts do stay the
 * person's own. One that can't be worn leaves `model` as it is, and says why in the log. */
static void wear_look(unsigned kind, const char *id, PeImpModel *model) {
    const char *look = pe_re_story_look(id);
    PeImpModel other = {0};
    char why[160] = "";
    if (!look) return;
    if (pe_re_ahead_model(s_store, look, &other, why, sizeof why) || pe_re_story_fits(model, &other, why, sizeof why) ||
        (!field_texture_fits(&other) && snprintf(why, sizeof why, "its picture is too large"))) {
        pe_mod_log("pe_re_play", "story pack: %s can't look like %s: %s", id, look, why);
        pe_imp_model_free(&other);
        return;
    }
    pe_re_story_legs(model, &other, &s_field_mesh[kind].own_legs, &s_field_mesh[kind].legs);
    pe_imp_model_free(model);
    *model = other;
    snprintf(s_field_mesh[kind].asset, sizeof s_field_mesh[kind].asset, "%s", look);
    pe_mod_log("pe_re_play", "story pack: %s looks like %s", id, look);
}

/* Models once read are kept while the game runs, in whatever room they're next: a read takes a store that
 * lives on the disc two frames, and rooms share most of their kinds. Only their textures go with the room. */
static char s_mesh_game[16];                   /* whose they are */
static int field_mesh_kept(const char *game, unsigned kind) {
    return s_field_mesh[kind].tried && s_field_mesh[kind].model.bones && !strcmp(s_mesh_game, game);
}

static unsigned s_story;                       /* the packs everyone was dressed by (pe_re_story_version) */
static unsigned stand_in_body(void);
static void reload_field_meshes(void);
static void load_field_meshes(void) {
    if (s_story != pe_re_story_version()) {        /* they changed: everyone is dressed again */
        s_story = pe_re_story_version();
        reload_field_meshes();
        return;
    }
    int wanted[FIELD_MESH_KINDS] = {0};
    char game[16];
    if ((s_placement_count || stand_in_body()) && strcmp(s_mesh_game, room_game(game, sizeof game))) {
        for (unsigned kind = 0; kind < FIELD_MESH_KINDS; kind++)
            if (s_field_mesh[kind].tried) free_field_mesh(kind);
        snprintf(s_mesh_game, sizeof s_mesh_game, "%s", game);
    }
    for (int i = 0; i < s_placement_count; i++) {
        const unsigned kind = s_placements[i].kind;
        if (show_placement_mesh(&s_placements[i])) wanted[kind] = 1;
    }
    if (stand_in_body()) wanted[stand_in_body()] = 1;
    for (unsigned kind = 0; kind < FIELD_MESH_KINDS; kind++) {
        PeImpModel *model = &s_field_mesh[kind].model;
        if (!wanted[kind]) {
            if (!s_field_mesh[kind].tried) continue;
            if (model->bones) release_field_texture(kind);
            else free_field_mesh(kind);          /* it couldn't be read: asked for again another time */
            continue;
        }
        if (s_field_mesh[kind].tried) continue;
        s_field_mesh[kind].tried = 1;
        char id[PE_IMP_ID_MAX], why[160] = "";
        snprintf(id, sizeof id, "%s:enemy/em%02x", s_mesh_game, kind);
        if (pe_re_ahead_model(s_store, id, model, why, sizeof why)) continue;
        snprintf(s_field_mesh[kind].asset, sizeof s_field_mesh[kind].asset, "%s", id);
        wear_look(kind, id, model);
        int64_t foot = INT64_MIN;
        unsigned first_page = 16, first_palette = 512, triangles = 0;
        for (uint32_t b = 0; b < model->parts && b < model->bones; b++) {
            const PeImpPart *part = &model->part[b];
            triangles += part->tris + 2 * part->quads;
            for (int quad = 0; quad < 2; quad++) {
                const PeImpFace *faces = quad ? part->quad : part->tri;
                const uint32_t count = quad ? part->quads : part->tris;
                const int offset = (quad ? part->quad_skin : part->tri_skin) ? 0 : model->pos[b][1];
                for (uint32_t i = 0; i < count; i++) {
                    const unsigned page = faces[i].page & 15u, palette = faces[i].clut >> 6;
                    if (page < first_page) first_page = page;
                    if (palette < first_palette) first_palette = palette;
                    for (int v = 0; v < 3 + quad; v++) {
                        const int64_t y = (int64_t)faces[i].v[v][1] + offset;
                        if (y > foot) foot = y;
                    }
                }
            }
        }
        if (triangles > FIELD_MESH_TRIANGLES)
            pe_mod_log("pe_re_play", "%s has %u triangles, a room draws %d of a body: its last parts are left out",
                       s_field_mesh[kind].asset, triangles, FIELD_MESH_TRIANGLES);
        s_field_mesh[kind].foot_y = foot == INT64_MIN ? 0 : foot;
        s_field_mesh[kind].first_page = first_page;
        s_field_mesh[kind].first_palette = first_palette;
        load_field_moves(kind, model);
        /* a body that changes shape: its own, not a look's */
        const PeReShapes *shapes = strcmp(id, s_field_mesh[kind].asset) ? NULL : pe_re_shapes_of(s_store, s_mesh_game, kind);
        if (shapes) s_field_mesh[kind].shaped = pe_re_shaped_new(model, shapes);
        const PeReBend *bend = strcmp(id, s_field_mesh[kind].asset) ? NULL : pe_re_bend_of(s_mesh_game, kind);
        s_field_mesh[kind].spares = strcmp(id, s_field_mesh[kind].asset) ? NULL : pe_re_spares_of(s_mesh_game, kind);
        if (bend && bend->points) s_field_mesh[kind].bent = pe_re_bent_new(s_store, s_mesh_game, kind, model, bend);
    }
}

/* The body placement `p` has now, or NULL: its model's */
static const PeReShape *shape_of(const PeReEnemyPlacement *p) {
    return s_shapes && p->slot < s_shape_count && s_shapes[p->slot].on && s_field_mesh[p->kind].shaped ?
           &s_shapes[p->slot] : NULL;
}
void pe_re_stage_set_actor_shapes(const PeReShape *shapes, int count) { s_shapes = shapes, s_shape_count = shapes ? count : 0; }
const PeReShape *pe_re_stage_actor_shape(int slot) { return slot >= 0 && slot < s_shape_count ? &s_shapes[slot] : NULL; }

static void clear_actor_banks(void) {
    for (unsigned i = 0; i < sizeof s_actor_bank / sizeof *s_actor_bank; i++) {
        s_actor_bank[i].asset[0] = 0;
        pe_imp_animation_free(&s_actor_bank[i].moves);
    }
}

/* PE_TEST_RE_SCENE: whoever is drawn outside a scripted clip, once for each move of theirs in a room */
static void trace_drawn(const PeReEnemyPlacement *p, int move, int posed) {
    static uint32_t last[PE_RE_BODIES_MAX + 1];           /* the partner's last */
    static char room[sizeof s_walk.room_id];
    const unsigned who = p->slot == 0xFF ? PE_RE_BODIES_MAX : p->slot;
    const uint32_t key = 1u << 31 | (uint32_t)p->kind << 16 | (uint32_t)(move + 1);
    if (who > PE_RE_BODIES_MAX) return;
    if (strcmp(room, s_walk.room_id)) memset(last, 0, sizeof last), snprintf(room, sizeof room, "%s", s_walk.room_id);
    if (last[who] == key) return;
    last[who] = key;
    if (move >= 0) pe_mod_log("pe_re_play", "draws: EM%02x slot %u move %d", p->kind, p->slot, move);
    else pe_mod_log("pe_re_play", "draws: EM%02x slot %u in no clip%s", p->kind, p->slot, posed ? ", posed by the scripts" : "");
}

static const PeImpAnimation *field_actor_moves(const PeReSceneActor *scene, const PeImpModel *model,
                                               const PeImpAnimation *stock) {
    /* a person's bank clip numbers its moves within that bank (scene->bank holds it); other clips
     * index the actor's whole move list, or the room's past its end */
    const int banked = !scene->room_clip && scene->clip_bank >= PE_RE_CLIP_OWN && scene->clip_bank <= PE_RE_CLIP_SUB1;
    if (!scene->direct || (!scene->room_clip && !banked && scene->move < stock->moves)) return stock;
    const unsigned slot = scene->slot == 0xFF ? PE_RE_BODIES_MAX : scene->slot;
    if (!scene->bank[0] || slot > PE_RE_BODIES_MAX || (slot == PE_RE_BODIES_MAX && scene->slot != 0xFF) ||
        !field_rig_supported(model)) return scene->room_clip ? NULL : stock;
    const int32_t own_legs = s_field_mesh[scene->kind].own_legs, legs = s_field_mesh[scene->kind].legs;
    const int fitted = own_legs && own_legs != legs;      /* another person's body: moves of its own */
    const PeImpAnimation *room = fitted ? &s_actor_bank[slot].moves : NULL;
    const int changed = strcmp(s_actor_bank[slot].asset, scene->bank) || s_actor_bank[slot].kind != scene->kind;
    if (!fitted || changed) {
        char why[160];
        const PeImpAnimation *read = pe_re_clips(s_store, scene->bank, why, sizeof why);
        if (changed) {
            pe_imp_animation_free(&s_actor_bank[slot].moves);
            snprintf(s_actor_bank[slot].asset, sizeof s_actor_bank[slot].asset, "%s", scene->bank);
            s_actor_bank[slot].kind = scene->kind;
            if (!read)
                pe_mod_log("pe_re_play", "Scene actor %u EM%02x could not load %s: %s", slot, scene->kind, scene->bank, why);
        }
        if (!fitted) room = read;
        else if (read && !pe_re_clips_copy(read, &s_actor_bank[slot].moves))
            pe_re_story_fit_moves(&s_actor_bank[slot].moves, own_legs, legs);
    }
    if (room && room->bones == model->bones && scene->move < room->moves) return room;
    return scene->room_clip ? NULL : stock;
}

static void want_kind_ahead(const char *game, unsigned kind) {
    char id[PE_IMP_ID_MAX];
    if (kind >= FIELD_MESH_KINDS) return;
    snprintf(id, sizeof id, "%s:enemy/em%02x", game, kind);
    if (!field_mesh_kept(game, kind)) {
        pe_re_ahead_want_model(s_store, id);
        const char *look = pe_re_story_look(id);
        if (look) pe_re_ahead_want_model(s_store, look);
        snprintf(id, sizeof id, "%s:enemy/em%02x/moves", game, kind);
        pe_re_ahead_want_moves(s_store, id);
    }
    static const char *const k_set[] = {"own", "sub0", "sub1"};      /* what its routine plays from */
    for (int k = 0; k < 3; k++) {
        snprintf(id, sizeof id, "%s:enemy/em%02x/%s", game, kind, k_set[k]);
        if (!pe_re_clips_kept(s_store, id)) pe_re_ahead_want_moves(s_store, id);
    }
}
static void want_sounds_ahead(const char *game, unsigned kind) {
    char id[PE_IMP_ID_MAX];
    uint8_t banks[8];
    const int n = pe_re_enemy_sound_banks(game, kind, banks, 8);
    for (int k = 0; k < n; k++) {
        snprintf(id, sizeof id, "%s:soundtable/enemy%02u", game, banks[k]);
        if (!pe_re_enemy_sound_table_kept(s_store, game, banks[k])) pe_re_ahead_want_table(s_store, id);
    }
}

/* The next room's people, while its door plays: what load_field_meshes and field_actor_moves will ask for.
 * Those there as she comes in first, then what they sound like, then the kinds that may come later. */
void pe_re_stage_room_ahead(const char *game, const PeReEnemyPlacement *placements, int count,
                            const PeReSceneActor *actors, int scenes, const uint8_t *kinds, int others) {
    pe_re_ahead_new_room();
    if (!s_store) return;
    for (int i = 0; i < count; i++) want_kind_ahead(game, placements[i].kind);
    for (int i = 0; i < scenes; i++)
        if (actors[i].bank[0] && !pe_re_clips_kept(s_store, actors[i].bank)) pe_re_ahead_want_moves(s_store, actors[i].bank);
    for (int i = 0; i < count; i++) want_sounds_ahead(game, placements[i].kind);
    for (int i = 0; i < others; i++) want_kind_ahead(game, kinds[i]);
    for (int i = 0; i < others; i++) want_sounds_ahead(game, kinds[i]);
}

/* Placements are independent of imported models: this replaces the renderer's cache only. */
static void reload_field_meshes(void) {
    clear_actor_banks();
    clear_player_clip();
    clear_aya_part();
    free_door_meshes();
    clear_field_texture();
    for (unsigned kind = 0; kind < FIELD_MESH_KINDS; kind++)
        if (s_field_mesh[kind].tried) free_field_mesh(kind);
    load_field_meshes();
}

static int on_import_published(void *ctx, void *user) {
    (void)ctx;
    (void)user;
    pe_re_ahead_new_room();                    /* read from the discs as they were */
    pe_re_clips_clear();
    pe_re_enemy_sound_clear();
    for (unsigned kind = 0; kind < FIELD_MESH_KINDS; kind++)
        pe_re_shaped_free(s_field_mesh[kind].shaped), s_field_mesh[kind].shaped = NULL;
    pe_re_shapes_clear();
    reload_field_meshes();
    return 0;
}

typedef struct FieldBonePose {
    double r[3][3], t[3];
    int16_t angle[3];                      /* its own turn in the clip, before a neck's (part_angles) */
} FieldBonePose;

static struct {
    double x, y, z, cs, sn;
    double rm[3][3];                       /* the body's whole turn as drawn (cs, sn: its yaw alone) */
    uint32_t drawn;                        /* the vblank it was last drawn on */
    unsigned bones;
    PeReDrawnBody body;
    FieldBonePose pose[PE_IMP_MODEL_BONES_MAX];
} s_effect_pose[PE_RE_BODIES_MAX + 1];   /* the enemies' slots, then the partner's (placement slot 0xFF) */
#define PARTNER_POSE PE_RE_BODIES_MAX

/* RE2's human rig (15 bones: players, zombies, the people): bone 8 is the head with the neck. */
#define HUMAN_RIG_BONES 15
#define HUMAN_RIG_HEAD 8

static const PeReActorPartEdit *part_edit(const PeReSceneActor *scene, uint32_t bone) {
    for (int i = 0; scene && i < scene->nedits; i++)
        if (scene->edit[i].part == bone) return &scene->edit[i];
    return NULL;
}

/* Does the scene actor change its bones (Plc_neck, Parts_set)? Then it is posed even standing still. */
static int scene_edits_pose(const PeReSceneActor *scene) {
    return scene && (scene->nedits || scene->neck_yaw || scene->neck_pitch);
}

/* `frame` NULL: the rest pose (no turns). `scene` places the root and EM3F's parts; `edits`' head turn
 * and part edits apply in every pose. */
static void field_pose(const PeImpModel *model, const int16_t *frame, const int16_t *first,
                       const PeReSceneActor *scene, const PeReSceneActor *edits, FieldBonePose *pose) {
    const int human = model->bones == HUMAN_RIG_BONES;
    for (uint32_t b = 0; b < model->bones; b++) {
        int16_t angle[3] = {0, 0, 0};
        if (frame) memcpy(angle, frame + 3 + 3 * b, sizeof angle);
        const PeReActorPartEdit *edit = part_edit(edits, b);
        for (int k = 0; edit && k < 3; k++)
            if (edit->rot_set & (1u << k)) angle[k] = edit->rot[k];
        memcpy(pose[b].angle, angle, sizeof angle);
        if (edits && human && b == HUMAN_RIG_HEAD)    /* Plc_neck: Rot_neck adds its turn to the clip's own angles */
            angle[1] = (int16_t)(angle[1] + edits->neck_yaw), angle[2] = (int16_t)(angle[2] + edits->neck_pitch);
        PeM3 rotation;
        pe_re_stage_source_rotation(angle, rotation);
        for (int r = 0; r < 3; r++) {
            if (b == 0) {
                memcpy(pose[b].r[r], rotation[r], sizeof rotation[r]);
                /* Field simulation supplies horizontal displacement. Use the clip's own root Y
                 * (relative to the floor in RE2 EMR animations) so crouched, crawling, and lying
                 * poses rest on the floor instead of floating at bind-pose standing height. */
                pose[b].t[r] = !frame ? model->pos[0][r] :
                               scene ? frame[r] : (r == 1 ? (double)frame[r] : model->pos[0][r]);
                continue;
            }
            const FieldBonePose *parent = &pose[model->parent[b]];
            pose[b].t[r] = parent->t[r];
            for (int c = 0; c < 3; c++) {
                int offset = edit && (edit->pos_set & (1u << c)) ? edit->pos[c] : model->rel[b][c];
                if (scene && scene->kind == 0x3f && c == 1) {
                    const int part = b == 1 ? 0 : b == 2 ? 1 : b >= 4 && b <= 10 && !(b & 1) ? 2 : -1;
                    if (part >= 0) offset = (scene->absolute_parts ? 0 : offset) + scene->part_y[part];
                }
                pose[b].t[r] += parent->r[r][c] * offset;
                pose[b].r[r][c] = parent->r[r][0] * rotation[0][c] + parent->r[r][1] * rotation[1][c] +
                                  parent->r[r][2] * rotation[2][c];
            }
        }
    }
}

static unsigned face_colour(const PeImpModel *model, const PeImpFace *face, const int corners[3],
                            unsigned first_page, unsigned first_palette) {
    unsigned sum[3] = {0}, pixels = 0;
    const unsigned page = (face->page & 15u) - first_page, palette = (face->clut >> 6) - first_palette;
    if (palette >= model->pal_rows) return 0;
    for (int i = 0; i < 3; i++) {
        const unsigned u = face->uv[corners[i]][0] + 128u * page;
        const unsigned v = face->uv[corners[i]][1];
        if (u >= model->w || v >= model->h) continue;
        const unsigned pixel = model->pal[palette][model->image[v * model->w + u]];
        if (!pixel) continue;
        for (int c = 0; c < 3; c++) sum[c] += (pixel >> (5 * c)) & 31;
        pixels++;
    }
    if (!pixels) return 0;
    return 0x10000u | (sum[0] / pixels) | (sum[1] / pixels) << 5 | (sum[2] / pixels) << 10;
}

/* A body its game repaints (pe_re_repaint.h): `f` as it is painted now, in `as`, or `f` itself. A model worn in its
 * place (own legs) has no such page. Its own repaint, and over it how far something coming out of it has repainted it
 * (pe_re_carrier.h): the moves of both add, as RE2's Texture_Move adds to the face as it stands. */
typedef struct {
    const PeReRepaint *of[2];
} FieldPaints;
static const PeReGamePack *room_pack(void);
static FieldPaints repaint_of(const PeReEnemyPlacement *p, const PeReSceneActor *scene) {
    FieldPaints out = {{NULL, NULL}};
    if (!scene || s_field_mesh[p->kind].legs) return out;
    const PeReGamePack *pack = scene->painted ? room_pack() : NULL;
    out.of[0] = pack && pack->repaint ? pack->repaint(p->kind, scene->painted) : NULL;
    out.of[1] = scene->opening;
    return out;
}
static const PeImpFace *repainted(const FieldPaints *paints, unsigned kind, unsigned part, int quad, unsigned face,
                                  const PeImpFace *f, PeImpFace *as) {
    const PeReRepaint *paint = NULL;
    uint8_t du = 0, dv = 0;
    for (int i = 0; i < 2; i++) {
        uint8_t u, v;
        if (paints->of[i] && pe_re_repaint_face(paints->of[i], part, quad, face, &u, &v))
            paint = paints->of[i], du = (uint8_t)(du + u), dv = (uint8_t)(dv + v);
    }
    if (!paint) return f;
    *as = *f;
    as->page = (uint16_t)((f->page & ~15u) | ((s_field_mesh[kind].first_page + paint->page) & 15u));
    as->clut = (uint16_t)((s_field_mesh[kind].first_palette + paint->palette) << 6);
    for (int k = 0; k < 3 + quad; k++) as->uv[k][0] = (uint8_t)(f->uv[k][0] + du), as->uv[k][1] = (uint8_t)(f->uv[k][1] + dv);
    return as;
}

/* Where a face's texels are: its page word, and what to add to its u and v. */
typedef struct {
    unsigned page, u, v;
} FieldFacePlace;

static int field_face_texture(const PeImpModel *model, const PeImpFace *face, const int corners[3],
                              unsigned first_page, unsigned first_palette, const FieldTexture *texture, unsigned *clut,
                              FieldFacePlace *place, unsigned *u_shift_out) {
    unsigned column = (face->page & 15u) - first_page;
    unsigned palette = (face->clut >> 6) - first_palette;
    /* Support 8-bit 256-pixel pages whose U coordinates spill into the adjacent 128px column (e.g. EM36). */
    unsigned u_shift = 0;
    unsigned max_u = 128;
    if (face->uv[corners[0]][0] >= 128 && face->uv[corners[1]][0] >= 128 && face->uv[corners[2]][0] >= 128) {
        u_shift = 128;
        column += 1;
    } else if (column + 1 < texture->columns) {
        /* The atlas's columns lie side by side, so u = 0..255 reads on into the next one. */
        max_u = 256;
    }
    if (column >= texture->columns || palette >= model->pal_rows) return 0;
    for (int i = 0; i < 3; i++) {
        const unsigned u = face->uv[corners[i]][0] - u_shift, v = face->uv[corners[i]][1];
        if (u >= max_u || column * 128 + u >= model->w || v >= model->h)
            return 0;
    }
    const PeTexPlacement *at = &texture->hold.at;
    place->page = pe_tex_face_page(at, 0x80u, (int)column);     /* 8-bit; u from 128 reads on into the next column */
    place->u = at->u_offset;
    place->v = at->v_offset;
    *clut = pe_tex_face_clut(at, (int)palette, 0);
    if (u_shift_out) *u_shift_out = u_shift;
    return 1;
}

/* The player's own shadow (no script set it) is her game's for the one it has playing: Aya, standing in for him or
 * her, takes the size RE2 gives a woman of her build (PLAYER.C Pl_init: Claire and Ada 0x1A4 by 0x208) rather than
 * Leon's 500 by 600. Someone else played in her place (stand_in_body) keeps the size of the one played. */
enum { AYA_SHADOW_HALF_X = 0x1A4, AYA_SHADOW_HALF_Z = 0x208 };
static PeReActorShadow shadow_for_body(const PeReActorShadow *sh) {
    PeReActorShadow out = *sh;
    if (sh->work == 0 && sh->own && !stand_in_body()) out.half_x = AYA_SHADOW_HALF_X, out.half_z = AYA_SHADOW_HALF_Z;
    return out;
}

static void draw_shadows(RenderNativeTag *ordering, int slot, unsigned shade,
                         const PeReActorShadow *shadows, int count) {
    static const double k_cos[SHADOW_SEGMENTS] = {1.0, 0.70710678, 0.0, -0.70710678, -1.0, -0.70710678, 0.0, 0.70710678};
    static const double k_sin[SHADOW_SEGMENTS] = {0.0, 0.70710678, 1.0, 0.70710678, 0.0, -0.70710678, -1.0, -0.70710678};
    int used = 0;
    const int cap = PE_RE_LOOK_ACTORS * SHADOW_SEGMENTS;
    for (int i = 0; i < count && used < cap; i++) {
        const PeReActorShadow body = shadow_for_body(&shadows[i]);
        const PeReActorShadow *sh = &body;
        const double cx = sh->x;
        const double cy = (sh->work == 0 && s_walk.active && !s_backdrop.on) ? s_walk.y : sh->y;
        const double cz = sh->z;
        double center[3];
        if (!project_field_point(cx, cy, cz, center)) continue;
        const double yaw = sh->dir * FIELD_TURN_RADIANS;
        const double cs = cos(yaw), sn = sin(yaw);
        double rim[SHADOW_SEGMENTS][3];
        int rim_ok[SHADOW_SEGMENTS];
        for (int k = 0; k < SHADOW_SEGMENTS; k++) {
            const double lx = (double)sh->half_x * k_cos[k];
            const double lz = (double)sh->half_z * k_sin[k];
            rim_ok[k] = project_field_point(cx + lx * cs + lz * sn, cy, cz - lx * sn + lz * cs, rim[k]);
        }
        const u8 cr = (u8)((unsigned)sh->r * shade / 128u);
        const u8 cg = (u8)((unsigned)sh->g * shade / 128u);
        const u8 cb = (u8)((unsigned)sh->b * shade / 128u);
        if (!(cr | cg | cb)) continue;
        for (int k = 0; k < SHADOW_SEGMENTS && used < cap; k++) {
            const int next = (k + 1) % SHADOW_SEGMENTS;
            if (!rim_ok[k] || !rim_ok[next]) continue;
            const double *a = center, *b = rim[k], *c = rim[next];
            if ((a[0] < 0 && b[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && b[0] >= PIC_W && c[0] >= PIC_W) ||
                (a[1] < 0 && b[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && b[1] >= FIELD_H && c[1] >= FIELD_H)) continue;
            int bucket = (int)((a[2] + b[2] + c[2]) / 3.0) + 2;
            if (bucket <= FIELD_UI_OT_LAST) bucket = FIELD_UI_OT_LAST + 1;
            if (bucket >= ROOM_BACKGROUND_OT) bucket = ROOM_BACKGROUND_OT - 1;
            ShadowTriPacket *p = &s_shadow_tris[slot][used++];
            memset(p, 0, sizeof *p);
            SetDrawTPage(&p->mode, 0, 1, GetTPage(0, 2, 0, 0)); /* abr = 2: subtractive (B - F) */
            p->tri.tag.length = 6;
            p->tri.code = 0x32;                                /* semi-transparent POLY_G3 */
            p->tri.r0 = cr; p->tri.g0 = cg; p->tri.b0 = cb;
            p->tri.x0 = (s16)lround(a[0]); p->tri.y0 = (s16)lround(a[1]);
            p->tri.x1 = (s16)lround(b[0]); p->tri.y1 = (s16)lround(b[1]);
            p->tri.x2 = (s16)lround(c[0]); p->tri.y2 = (s16)lround(c[1]);
            MargePrim(&p->mode, &p->tri);
            p->mode.tag.address = ordering[bucket].address;
            ordering[bucket].address = (uintptr_t)p;
        }
    }
}

/* PE's native shadow sits on the host map. Project a contact shadow onto
 * the imported floor instead, using the same anchor as backdrop_view_matrix.
 * Its size is the field's: the player's own (Aya's, shadow_for_body) or the one a script set, and
 * Aya's (PLAYER.C Pl_init's for a woman of her build) where the field gave none. */
static void draw_battle_shadow(RenderNativeTag *ordering, int slot) {
    const FieldActor *aya = g_PlayerEntity;
    if (!aya || !s_camera.distance || (aya->flags & 0x20000040) || (g_GameState.flags & 0x40000)) return;
    const double k = RE_UNITS_PER_PE_UNIT;
    PeReActorShadow shadow = {
        .x = s_backdrop.room[0] + (aya->pos_x / 65536.0 - s_backdrop.anchor[0]) * k,
        .y = s_backdrop.room[1],
        .z = s_backdrop.room[2] + (aya->pos_z / 65536.0 - s_backdrop.anchor[2]) * k,
        .dir = (aya->rot_y + 1024) & 4095,                  /* (pe_re_facing_of's other way) */
        .half_x = AYA_SHADOW_HALF_X, .half_z = AYA_SHADOW_HALF_Z,
        .r = 48, .g = 48, .b = 48
    };
    for (int i = 0; i < s_shadow_count; i++)
        if (s_shadows[i].work == 0) {
            const PeReActorShadow body = shadow_for_body(&s_shadows[i]);
            shadow.half_x = body.half_x, shadow.half_z = body.half_z;
        }
    draw_shadows(ordering, slot, 128, &shadow, 1);
    for (int i = 0; i < s_shadow_count; i++)               /* and the partner's, while she's in the picture */
        if (s_shadows[i].work == 1 && (s_onlookers & RE_HOST_PARTNER) && s_placement_meshes &&
            !pe_re_stage_battle_hides(s_shadows[i].x, s_shadows[i].z))
            draw_shadows(ordering, slot, 128, &s_shadows[i], 1);
}

static void free_model_slot(FieldModelSlot *m) {
    release_field_texture_ref(&m->texture);
    free(m->swap_pal);
    pe_imp_model_free(&m->model);
    memset(m, 0, sizeof *m);
}

static void free_door_mesh(int i) { free_model_slot(&s_door_mesh[i]); }

static void free_object_meshes(void);
static void free_door_meshes(void) {
    free_object_meshes();
    s_door_count = 0;
    s_part_fx_count = 0;
    s_mirror = (PeReMirror){0};
    for (int i = 0; i < PE_RE_DOOR_MODELS; i++) free_door_mesh(i);
}

/* Slot `m`'s model, loaded when its asset changes (logged once, as `what` `i`, when it can't be). */
static void load_model_slot(FieldModelSlot *m, const char *asset, const char *what, int i) {
    if (!strcmp(m->asset, asset)) return;
    free_model_slot(m);
    snprintf(m->asset, sizeof m->asset, "%s", asset);
    char why[160] = "";
    PeImpModel *model = &m->model;
    if (pe_imp_catalog_model(s_store, asset, model, why, sizeof why)) {
        pe_mod_log("pe_re_play", "%s %d: no %s (%s)", what, i, asset, why);
        return;
    }
    unsigned first_page = 16, first_palette = 512;
    for (uint32_t b = 0; b < model->parts && b < model->bones; b++)
        for (int quad = 0; quad < 2; quad++) {
            const PeImpFace *faces = quad ? model->part[b].quad : model->part[b].tri;
            const uint32_t count = quad ? model->part[b].quads : model->part[b].tris;
            for (uint32_t f = 0; f < count; f++) {
                if ((faces[f].page & 15u) < first_page) first_page = faces[f].page & 15u;
                if ((unsigned)(faces[f].clut >> 6) < first_palette) first_palette = faces[f].clut >> 6;
            }
        }
    m->first_page = first_page, m->first_palette = first_palette;
    m->loaded = 1;
}

/* Door `i`'s model, loaded when its asset changes. */
static void load_door_mesh(int i, const char *asset) { load_model_slot(&s_door_mesh[i], asset, "Door model", i); }

/* Slot `m`'s texture, uploaded on its first draw (and again if it was let go, or the texture memory took
 * it back). Every catalog model drawn rigid gets its texture here. Good for this frame only. */
static const FieldTexture *model_slot_texture(FieldModelSlot *m, const char *what, int i) {
    if (field_texture_of(m->texture) && !field_texture_ready(&m->texture))
        m->texture_failed = pe_re_tex_failure(&s_texture_slots);
    if (!field_texture_of(m->texture) && !pe_re_tex_failed(&s_texture_slots, m->texture_failed)) {
        char label[32];
        snprintf(label, sizeof label, "%s %d", what, i);
        m->texture = upload_model_texture(m->swap_pal ? &m->swap_model : &m->model, m->asset, label);
        if (!field_texture_of(m->texture)) m->texture_failed = pe_re_tex_failure(&s_texture_slots);
    }
    return field_texture_of(m->texture);
}

/* Get slot `m`'s swapped colours ready for object `o` (pe_re_scene_object.h): its texture held again
 * with a palette row for each block, as many as texture memory's palette rows leave room for. The
 * palette row of block `block` (counted as the texture's rows), or -1 when it isn't ready. */
static int model_slot_swap_row(FieldModelSlot *m, const PeReSceneObject *o, unsigned block) {
    const PeImpModel *model = &m->model;
    const int from = (int)o->swap_row;
    if (!model->pal || from >= (int)model->pal_rows) return -1;
    int want = o->swap_blocks;
    if (want > FIELD_CLUT_ROWS - (int)model->pal_rows) want = FIELD_CLUT_ROWS - (int)model->pal_rows;
    if (want <= 0) return -1;
    if (!m->swap_pal || m->swap_from != from || m->swap_rows != want) {
        uint16_t (*pal)[256] = malloc(sizeof *pal * (model->pal_rows + (uint32_t)want));
        if (!pal) return -1;
        memcpy(pal, model->pal, sizeof *pal * model->pal_rows);
        for (int k = 0; k < want; k++) {
            memcpy(pal[model->pal_rows + k], model->pal[from], sizeof *pal);
            memcpy(pal[model->pal_rows + k], &model->pal[from][16 * k], 16 * sizeof(uint16_t));
        }
        release_field_texture_ref(&m->texture);
        m->texture_failed = 0;
        free(m->swap_pal);
        m->swap_pal = pal, m->swap_from = from, m->swap_rows = want;
        m->swap_model = *model;
        m->swap_model.pal = pal, m->swap_model.pal_rows = model->pal_rows + (uint32_t)want;
    }
    return (int)block < m->swap_rows ? (int)(model->pal_rows + block) : -1;
}

/* Turn a corner's pose for its light: near a limb's joint its normal turns with both halves (pe_re_mount.h) */
enum { JOINT_REACH = 200 };
static void joint_light(const PeReBendJoint *joint, const PeImpModel *model, const FieldBonePose *pose, uint32_t b,
                        const PeImpFace *f, int k, FieldBonePose *turn, PeImpFace *lit) {
    if ((unsigned)joint->upper >= model->bones || (unsigned)joint->lower >= model->bones) return;
    const int lower = b == (uint32_t)joint->lower;
    const FieldBonePose *own = &pose[lower ? joint->lower : joint->upper], *other = &pose[lower ? joint->upper : joint->lower];
    const double n[3] = {f->n[k][0], f->n[k][1], f->n[k][2]};
    double out[3], sum[3], size = 0, was = 0;
    const double share = pe_re_bend_light(lower, f->v[k][1] + model->pos[b][1] - model->pos[joint->lower][1], JOINT_REACH, n, out);
    if (share <= 0) return;
    for (int r = 0; r < 3; r++) {
        sum[r] = 0;
        for (int c = 0; c < 3; c++) sum[r] += ((1 - share) * own->r[r][c] + share * other->r[r][c]) * out[c];
        size += sum[r] * sum[r], was += n[r] * n[r];
    }
    if (size < was / 100) return;                             /* folded flat: no way out between them */
    *turn = (FieldBonePose){.r = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    for (int r = 0; r < 3; r++) lit->n[k][r] = (int16_t)lround(sum[r] * sqrt(was / size));
}

/* A face's corner colours under the room's lights: `rm` turns the model's normals into the room, `pose` its
 * bone first (NULL: none) */
static void light_face(const PeReModelLight *light, const PeImpFace *f, int corners, double rm[3][3],
                       const FieldBonePose *pose, const uint8_t rgb[3], u8 out[4][3]) {
    for (int k = 0; k < corners; k++) {
        double n[3] = {f->n[k][0], f->n[k][1], f->n[k][2]}, world[3];
        if (pose) {
            const double m[3] = {n[0], n[1], n[2]};
            for (int a = 0; a < 3; a++) n[a] = pose->r[a][0] * m[0] + pose->r[a][1] * m[1] + pose->r[a][2] * m[2];
        }
        for (int a = 0; a < 3; a++) world[a] = rm[a][0] * n[0] + rm[a][1] * n[1] + rm[a][2] * n[2];
        pe_re_light_corner(light, world, rgb, out[k]);
    }
}
#define CORNER_COLOURS(lit, v, code) \
    .color.bytes = {(lit)[(v)[0]][0], (lit)[(v)[0]][1], (lit)[(v)[0]][2], (code)}, \
    .color1.bytes = {(lit)[(v)[1]][0], (lit)[(v)[1]][1], (lit)[(v)[1]][2], 0}, \
    .color2.bytes = {(lit)[(v)[2]][0], (lit)[(v)[2]][1], (lit)[(v)[2]][2], 0}

/* A face with no texture is one colour: its corners' mean light */
static void mean_light(const u8 lit[4][3], const int v[3], unsigned out[3]) {
    for (int c = 0; c < 3; c++) out[c] = ((unsigned)lit[v[0]][c] + lit[v[1]][c] + lit[v[2]][c]) / 3u;
}
static u8 colour_lit(unsigned five_bits, unsigned light) {
    const unsigned v = (five_bits & 31) * 8 * light / 128;
    return (u8)(v > 255 ? 255 : v);
}

static void draw_door_models(RenderNativeTag *ordering, int slot, unsigned shade) {
    static const int split[2][3] = {{0, 1, 2}, {1, 3, 2}};
    for (int d = 0; d < s_door_count; d++) {
        const PeReDoorModelDraw *door = &s_doors[d];
        const int i = door->index;
        if (i >= PE_RE_DOOR_MODELS || !s_door_mesh[i].loaded) continue;
        const PeImpModel *model = &s_door_mesh[i].model;
        const FieldTexture *texture = model_slot_texture(&s_door_mesh[i], "door model", i);
        const int16_t angle[3] = {door->dir_x, door->dir_y, door->dir_z};
        PeM3 rm;
        pe_re_stage_source_rotation(angle, rm);
        PeReModelLight light;
        pe_re_light_model(&s_room_light, door->x, door->y - 900.0, door->z, &light);
        const uint8_t own[3] = {(uint8_t)shade, (uint8_t)shade, (uint8_t)shade};
        int emitted = 0;
        for (uint32_t b = 0; b < model->parts && b < model->bones; b++) {
            const PeImpPart *part = &model->part[b];
            static const int32_t zero[3] = {0};
            for (int quad = 0; quad < 2; quad++) {
                const PeImpFace *faces = quad ? part->quad : part->tri;
                const uint32_t count = quad ? part->quads : part->tris;
                const int32_t *offset = (quad ? part->quad_skin : part->tri_skin) ? zero : model->pos[b];
                for (uint32_t j = 0; j < count && emitted < DOOR_TRIANGLES; j++) {
                    const PeImpFace *f = &faces[j];
                    double screen[4][3];
                    int visible = 0;
                    for (int k = 0; k < 3 + quad; k++) {
                        double mesh[3];
                        for (int a = 0; a < 3; a++) mesh[a] = (double)f->v[k][a] + offset[a];
                        const double rx = rm[0][0] * mesh[0] + rm[0][1] * mesh[1] + rm[0][2] * mesh[2];
                        const double ry = rm[1][0] * mesh[0] + rm[1][1] * mesh[1] + rm[1][2] * mesh[2];
                        const double rz = rm[2][0] * mesh[0] + rm[2][1] * mesh[1] + rm[2][2] * mesh[2];
                        if (project_field_point(door->x + rx, door->y + ry, door->z + rz, screen[k])) visible |= 1 << k;
                    }
                    u8 lit[4][3];
                    if (visible) light_face(&light, f, 3 + quad, rm, NULL, own, lit);
                    for (int t = 0; t <= quad && emitted < DOOR_TRIANGLES; t++) {
                        const int *v = split[t];
                        if ((visible & (t ? 14 : 7)) != (t ? 14 : 7)) continue;
                        const double *a = screen[v[0]], *e = screen[v[1]], *c = screen[v[2]];
                        if ((a[0] < 0 && e[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && e[0] >= PIC_W && c[0] >= PIC_W) ||
                            (a[1] < 0 && e[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && e[1] >= FIELD_H && c[1] >= FIELD_H)) continue;
                        const int depth = (int)((a[2] + e[2] + c[2]) / 3);
                        const int bucket = depth <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : depth;
                        unsigned clut, u_shift = 0;
                        FieldFacePlace place;
                        if (texture && field_face_texture(model, f, v, s_door_mesh[i].first_page, s_door_mesh[i].first_palette,
                                                          texture, &clut, &place, &u_shift)) {
                            const unsigned u_offset = place.u, v_offset = place.v;
                            FieldTexturedTriangle *packet = &s_door_tex_packets[slot][i][emitted++];
                            *packet = (FieldTexturedTriangle){
                                CORNER_COLOURS(lit, v, 0x34),
                                .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                                .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
                                .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1]),
                                .u0 = u_offset + f->uv[v[0]][0] - u_shift, .v0 = v_offset + f->uv[v[0]][1], .clut = clut,
                                .u1 = u_offset + f->uv[v[1]][0] - u_shift, .v1 = v_offset + f->uv[v[1]][1],
                                .page = (uint16_t)place.page,
                                .u2 = u_offset + f->uv[v[2]][0] - u_shift, .v2 = v_offset + f->uv[v[2]][1]
                            };
                            packet->tag.length = 9;
                            packet->tag.address = ordering[bucket].address;
                            ordering[bucket].address = (uintptr_t)packet;
                            continue;
                        }
                        const unsigned rgb = face_colour(model, f, v, s_door_mesh[i].first_page, s_door_mesh[i].first_palette);
                        if (!rgb) continue;
                        unsigned mean[3];
                        mean_light(lit, v, mean);
                        RenderColorTrianglePacket *packet = &s_door_packets[slot][i][emitted++];
                        *packet = (RenderColorTrianglePacket){
                            .color.bytes = {colour_lit(rgb, mean[0]), colour_lit(rgb >> 5, mean[1]), colour_lit(rgb >> 10, mean[2]), 0x20},
                            .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                            .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
                            .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1])
                        };
                        packet->tag.length = 4;
                        packet->tag.address = ordering[bucket].address;
                        ordering[bucket].address = (uintptr_t)packet;
                    }
                }
            }
        }
    }
}

/* ---- scene objects (ReHost.set_scene_objects): any game's placed room models ---- */

void pe_re_stage_set_scene_objects(const PeReSceneObject *objects, int count, const PeReSurfacePiece *pieces,
                                   int npieces) {
    if (!objects || count <= 0) count = 0, npieces = 0;
    if (count > PE_RE_SCENE_OBJECTS_MAX) count = PE_RE_SCENE_OBJECTS_MAX;
    if (!pieces || npieces <= 0) npieces = 0;
    if (npieces > PE_RE_SURFACE_PIECES_MAX) npieces = PE_RE_SURFACE_PIECES_MAX;
    if (count) memcpy(s_objects, objects, (size_t)count * sizeof *objects);
    if (npieces) memcpy(s_object_pieces, pieces, (size_t)npieces * sizeof *pieces);
    s_object_count = count, s_object_piece_count = npieces;
}

static void free_object_meshes(void) {
    s_object_count = s_object_piece_count = 0;
    for (int i = 0; i < PE_RE_SCENE_OBJECTS_MAX; i++) free_model_slot(&s_object_mesh[i]);
}

/* The model slot an object is kept in: by its key, so one that comes and goes isn't read again */
static FieldModelSlot *object_slot(const PeReSceneObject *o, int index) {
    FieldModelSlot *m = &s_object_mesh[(o->key < PE_RE_SCENE_OBJECTS_MAX ? o->key : (unsigned)index) % PE_RE_SCENE_OBJECTS_MAX];
    if (o->asset[0]) load_model_slot(m, o->asset, "Scene object", (int)o->key);
    return m;
}

/* Face `n` of a model, counted part by part, triangles then quads (pe_re_scene_object.h), and its part */
static const PeImpFace *model_face(const PeImpModel *model, unsigned n, uint32_t *part, int *quad) {
    for (uint32_t b = 0; b < model->parts; b++) {
        if (n < model->part[b].tris) { *part = b, *quad = 0; return &model->part[b].tri[n]; }
        n -= model->part[b].tris;
        if (n < model->part[b].quads) { *part = b, *quad = 1; return &model->part[b].quad[n]; }
        n -= model->part[b].quads;
    }
    return NULL;
}

/* An object's corner in the room: its rotation (4096 for 1.0) and place */
static void object_point(const PeReSceneObject *o, const double v[3], double out[3]) {
    for (int a = 0; a < 3; a++)
        out[a] = o->pos[a] + (o->rot[a][0] * v[0] + o->rot[a][1] * v[1] + o->rot[a][2] * v[2]) / 4096.0;
}

/* One triangle of an object, its corners already on screen: textured from the model's page, else in
 * the face's colour; half see-through in the face's own page blend with `blend`. 1 when linked. */
static int object_triangle(RenderNativeTag *ordering, int slot, int *used, int most, FieldModelSlot *m, const PeImpFace *f,
                           const int v[3], double screen[][3], const u8 lit[4][3], int blend, int index, int clut_row) {
    const double *a = screen[v[0]], *e = screen[v[1]], *c = screen[v[2]];
    if ((a[0] < 0 && e[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && e[0] >= PIC_W && c[0] >= PIC_W) ||
        (a[1] < 0 && e[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && e[1] >= FIELD_H && c[1] >= FIELD_H)) return 0;
    if (*used >= most) return 0;
    const int depth = (int)((a[2] + e[2] + c[2]) / 3);
    int bucket = depth <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : depth;
    if (bucket >= ROOM_BACKGROUND_OT) bucket = ROOM_BACKGROUND_OT - 1;
    blend = blend || (f->page & PE_IMP_FACE_BLEND);
    unsigned clut, u_shift = 0;
    FieldFacePlace place;
    const FieldTexture *texture = model_slot_texture(m, "Scene object", index);
    if (texture && field_face_texture(&m->model, f, v, m->first_page, m->first_palette, texture, &clut, &place,
                                      &u_shift)) {
        if (clut_row >= 0) clut = pe_tex_face_clut(&texture->hold.at, clut_row, 0);
        FieldTexturedTriangle *packet = &s_object_tex_packets[slot][(*used)++];
        *packet = (FieldTexturedTriangle){
            CORNER_COLOURS(lit, v, (u8)(blend ? 0x36 : 0x34)),
            .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
            .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
            .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1]),
            .u0 = place.u + f->uv[v[0]][0] - u_shift, .v0 = place.v + f->uv[v[0]][1], .clut = clut,
            .u1 = place.u + f->uv[v[1]][0] - u_shift, .v1 = place.v + f->uv[v[1]][1],
            .page = (uint16_t)(place.page | (blend ? (f->page & 0x60u) : 0u)),
            .u2 = place.u + f->uv[v[2]][0] - u_shift, .v2 = place.v + f->uv[v[2]][1]
        };
        packet->tag.length = 9;
        packet->tag.address = ordering[bucket].address;
        ordering[bucket].address = (uintptr_t)packet;
        return 1;
    }
    const unsigned rgb = face_colour(&m->model, f, v, m->first_page, m->first_palette);
    if (!rgb) return 0;
    unsigned mean[3];
    mean_light(lit, v, mean);
    RenderColorTrianglePacket *packet = &s_object_packets[slot][(*used)++];
    *packet = (RenderColorTrianglePacket){
        .color.bytes = {colour_lit(rgb, mean[0]), colour_lit(rgb >> 5, mean[1]), colour_lit(rgb >> 10, mean[2]),
                        (u8)(blend ? 0x22 : 0x20)},
        .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
        .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
        .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1])
    };
    packet->tag.length = 4;
    packet->tag.address = ordering[bucket].address;
    ordering[bucket].address = (uintptr_t)packet;
    return 1;
}

/* The room's scene objects as the shared code sent them: each model rigid at its place, lit by the room
 * (or not, when unlit) times its colour, leaving out the faces it names; then the pieces drawn in place
 * of faces, each sorted on its own. Every triangle goes in at its own depth among the actors. */
/* Face `f` of object `o` with its swapped texture block (PE_RE_SOBJ_SWAP_TEXELS) into `out`: 1 when it
 * is on the model's first page, wholly inside the block, and the block it reads is in the picture */
static int object_swap_texels(const FieldModelSlot *m, const PeReSceneObject *o, const PeImpFace *f, int corners,
                              PeImpFace *out) {
    if ((f->page & 15u) != m->first_page || !(o->tex_du | o->tex_dv)) return 0;
    for (int k = 0; k < corners; k++) {
        const unsigned u = f->uv[k][0], v = f->uv[k][1];
        if (u >= o->tex_w || v >= o->tex_h || u + o->tex_du > 255u || v + o->tex_dv > 255u ||
            v + o->tex_dv >= m->model.h) return 0;
    }
    *out = *f;
    for (int k = 0; k < corners; k++)
        out->uv[k][0] = (uint8_t)(f->uv[k][0] + o->tex_du), out->uv[k][1] = (uint8_t)(f->uv[k][1] + o->tex_dv);
    return 1;
}

/* `o`, into s_object_packets from `*used` on, below `most` */
static void draw_object(RenderNativeTag *ordering, int slot, unsigned shade, const PeReSceneObject *o, FieldModelSlot *m,
                        int *used, int most) {
    static const int split[2][3] = {{0, 1, 2}, {1, 3, 2}};
    if (!m->loaded) return;
    PeReModelLight light = {0};
    if (!(o->flags & PE_RE_SOBJ_UNLIT))
        pe_re_light_model(&s_room_light, o->light_at[0], o->light_at[1], o->light_at[2], &light);
    double turn[3][3];
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) turn[r][c] = o->rot[r][c] / 4096.0;
    uint8_t own[3];
    const int burst = (o->flags & PE_RE_SOBJ_BURST) != 0;   /* breaking apart: at its burst colour */
    for (int k = 0; k < 3; k++) {
        const unsigned t = shade * (burst ? o->burst_rgb[k] : o->rgb[k]) / 128u;
        own[k] = (uint8_t)(t > 255 ? 255 : t);
    }
    const int blend = (o->flags & PE_RE_SOBJ_BLEND) != 0;
    const int clut_row = (o->flags & PE_RE_SOBJ_SWAP_COLOURS) ? model_slot_swap_row(m, o, o->swap_block) : -1;
    const PeImpModel *model = &m->model;
    uint32_t face = 0;
    for (uint32_t b = 0; b < model->parts; b++) {
        const PeImpPart *part = &model->part[b];
        static const int32_t zero[3] = {0};
        for (int quad = 0; quad < 2; quad++) {
            const PeImpFace *faces = quad ? part->quad : part->tri;
            const uint32_t count = quad ? part->quads : part->tris;
            const int32_t *offset = (quad ? part->quad_skin : part->tri_skin) || b >= model->bones ? zero : model->pos[b];
            for (uint32_t j = 0; j < count; j++, face++) {
                if (pe_re_scene_face_hidden(o, face)) continue;
                const PeImpFace *f = &faces[j];
                PeImpFace swapped;
                if ((o->flags & PE_RE_SOBJ_SWAP_TEXELS) && object_swap_texels(m, o, f, 3 + quad, &swapped)) f = &swapped;
                double screen[4][3];
                int visible = 0;
                double off[3] = {offset[0], offset[1], offset[2]};
                if (burst)                             /* the face flies off along its own normal */
                    for (int a = 0; a < 3; a++) off[a] += (double)(f->n[0][a] >> 10) * o->burst_push;
                for (int k = 0; k < 3 + quad; k++) {
                    const double local[3] = {(double)f->v[k][0] + off[0], (double)f->v[k][1] + off[1],
                                             (double)f->v[k][2] + off[2]};
                    double world[3];
                    object_point(o, local, world);
                    if (project_field_point(world[0], world[1], world[2], screen[k])) visible |= 1 << k;
                }
                u8 lit[4][3];
                if (visible) light_face(&light, f, 3 + quad, turn, NULL, own, lit);
                for (int t = 0; t <= quad; t++)
                    if ((visible & (t ? 14 : 7)) == (t ? 14 : 7))
                        object_triangle(ordering, slot, used, most, m, f, split[t], screen, lit, blend, (int)o->key, clut_row);
            }
        }
    }
}
static void draw_scene_objects(RenderNativeTag *ordering, int slot, unsigned shade) {
    static const int split[2][3] = {{0, 1, 2}, {1, 3, 2}};
    int used = 0;
    for (int i = 0; i < s_object_count; i++) draw_object(ordering, slot, shade, &s_objects[i], object_slot(&s_objects[i], i),
                                                           &used, OBJECT_TRIANGLES);
    for (int i = 0; i < s_object_piece_count; i++) {
        const PeReSurfacePiece *p = &s_object_pieces[i];
        if (p->object >= s_object_count) continue;
        const PeReSceneObject *o = &s_objects[p->object];
        FieldModelSlot *m = object_slot(o, p->object);
        uint32_t part;
        int quad;
        const PeImpFace *at = m->loaded ? model_face(&m->model, p->face, &part, &quad) : NULL;
        if (!at) continue;
        PeImpFace f = *at;                                 /* the face's page and colours, the piece's texels */
        memcpy(f.uv, p->uv, sizeof f.uv);
        double screen[4][3];
        int visible = 0;
        for (int k = 0; k < 4; k++) {
            const double local[3] = {p->v[k][0], p->v[k][1], p->v[k][2]};
            double world[3];
            object_point(o, local, world);
            if (project_field_point(world[0], world[1], world[2], screen[k])) visible |= 1 << k;
        }
        u8 lit[4][3];
        for (int k = 0; k < 4; k++) for (int c = 0; c < 3; c++) lit[k][c] = (u8)((unsigned)shade * p->rgb[c] / 128u);
        for (int t = 0; t < 2; t++)
            if ((visible & (t ? 14 : 7)) == (t ? 14 : 7))
                object_triangle(ordering, slot, &used, OBJECT_TRIANGLES, m, &f, split[t], screen, lit, p->blend, (int)o->key, -1);
    }
}

/* A door's scene (pe_re_door; RE2 DOOR.C): black in place of the room, and the door file's own models
 * seen from the door's fixed camera. */
#define DOOR_EYE_X 10000.0               /* DOOR.C Door_camera: the eye at x 10000 looking at the origin */
#define DOOR_SCREEN 290.0                /* Door_init: SetGeomScreen(0x122) */
static int s_door_scene;
static PeReDoorModelDraw s_scene_doors[PE_RE_DOOR_MODELS];
static int s_scene_door_count;
static BlackoutTile s_door_black[2];
typedef struct { uintptr_t packet; uint32_t key; } DoorSceneTri;
static DoorSceneTri s_door_tris[PE_RE_DOOR_MODELS * DOOR_TRIANGLES + DOOR_DIV_PIECES];

/* The room camera's basis (prepare_camera) for that eye: right +z, down +y, forward -x. */
static int project_door_point(const double p[3], double screen[3]) {
    const double forward = DOOR_EYE_X - p[0];
    if (forward < 1) return 0;
    screen[0] = PIC_W / 2 + DOOR_SCREEN * p[2] / forward;
    screen[1] = FIELD_H / 2 + DOOR_SCREEN * p[1] / forward;
    screen[2] = forward;
    return fabs(screen[0]) < 1024 && fabs(screen[1]) < 1024;
}

void pe_re_stage_door_scene(int on, const PeReDoorModelDraw *doors, int count) {
    s_door_scene = on != 0;
    if (!on)                                     /* the next door loads its file again, unsqueezed */
        for (int i = 0; i < PE_RE_DOOR_MODELS; i++) if (s_door_mesh[i].squeezed) free_door_mesh(i);
    if (!on || !doors || count <= 0) {
        s_scene_door_count = 0;
        return;
    }
    if (count > PE_RE_DOOR_MODELS) count = PE_RE_DOOR_MODELS;
    memcpy(s_scene_doors, doors, (size_t)count * sizeof *doors);
    s_scene_door_count = count;
    for (int d = 0; d < count; d++) {
        const int i = doors[d].index;
        if (i >= PE_RE_DOOR_MODELS || !doors[d].asset[0]) continue;
        load_door_mesh(i, doors[d].asset);
        if (!(doors[d].attr2 & 0x2000) || !s_door_mesh[i].loaded || doors[d].model >= s_door_mesh[i].model.parts) continue;
        pe_re_door_squeeze(&s_door_mesh[i].model.part[doors[d].model], doors[d].z_scale);   /* DoorSort, this frame */
        s_door_mesh[i].squeezed = 1;
    }
}

static int door_tri_order(const void *a, const void *b) {
    const uint32_t ka = ((const DoorSceneTri *)a)->key, kb = ((const DoorSceneTri *)b)->key;
    return ka < kb ? -1 : ka > kb;
}

/* Door_Trans and DoorSort: each door's model `model` (its triangle object; DoorSort draws no quads),
 * rotated by its angles at its place, front faces only, lit by the door's three lights over an ambient
 * of 0x44 (0x88 with attr2 0x1000), times its colour (0x80 as made). Drawn after the black, far to near,
 * attr2's layer first: 0x40 (G.pOt2, drawn before G.pOt1), then 0x80 (G.pOt1's far band), then the rest. */
static void draw_door_scene(RenderNativeTag *ordering, int slot) {
    static const double light[3][3] = {{400, 800, -500}, {-1800, -1000, -2700}, {3500, 6700, 1200}};
    static const int corner[3] = {0, 1, 2};
    int used = 0, pieces = 0;
    for (int d = 0; d < s_scene_door_count; d++) {
        const PeReDoorModelDraw *door = &s_scene_doors[d];
        const int i = door->index;
        if (i >= PE_RE_DOOR_MODELS || !s_door_mesh[i].loaded) continue;
        const PeImpModel *model = &s_door_mesh[i].model;
        if (door->model >= model->parts) continue;
        const FieldTexture *texture = model_slot_texture(&s_door_mesh[i], "door model", i);
        const int16_t angle[3] = {door->dir_x, door->dir_y, door->dir_z};
        PeM3 rm;
        pe_re_stage_source_rotation(angle, rm);
        const double ambient = (door->attr2 & 0x1000 ? 0x88 : 0x44) * 16.0;
        const unsigned layer = door->attr2 & 0xC0;
        const uint32_t rank = layer == 0x40 ? 0 : layer == 0x80 ? 1 : 2;
        const PeImpPart *part = &model->part[door->model];
        int emitted = 0;
        for (uint32_t j = 0; j < part->tris && emitted < DOOR_TRIANGLES; j++) {
            const PeImpFace *f = &part->tri[j];
            double screen[3][3], corners[3][3], lit = 0;
            int visible = 1;
            for (int k = 0; k < 3 && visible; k++) {
                double *world = corners[k], normal[3] = {0}, length = 0;
                for (int a = 0; a < 3; a++) {
                    world[a] = rm[a][0] * f->v[k][0] + rm[a][1] * f->v[k][1] + rm[a][2] * f->v[k][2];
                    normal[a] = rm[a][0] * f->n[k][0] + rm[a][1] * f->n[k][1] + rm[a][2] * f->n[k][2];
                    length += normal[a] * normal[a];
                }
                world[0] += door->x, world[1] += door->y, world[2] += door->z;
                visible = project_door_point(world, screen[k]);
                length = sqrt(length);
                double sum = ambient;                     /* gte_ncct: BK + LCM (all 1600) x the lights */
                for (int l = 0; length > 0 && l < 3; l++) {
                    const double dot = (light[l][0] * normal[0] + light[l][1] * normal[1] + light[l][2] * normal[2]) / length;
                    if (dot > 0) sum += 1600.0 * dot / 4096.0;
                }
                lit += sum / 3.0;
            }
            if (!visible) continue;
            const double *a = screen[0], *e = screen[1], *c = screen[2];
            if ((e[0] - a[0]) * (c[1] - a[1]) - (e[1] - a[1]) * (c[0] - a[0]) < 0) continue;   /* gte_nclip: a back face */
            if ((a[0] < 0 && e[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && e[0] >= PIC_W && c[0] >= PIC_W) ||
                (a[1] < 0 && e[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && e[1] >= FIELD_H && c[1] >= FIELD_H)) continue;
            const double depth = (a[2] + e[2] + c[2]) / 3;
            if (depth < 256) continue;                    /* DoorSort links none with its OTZ under 64 */
            const double tint = door->rgb * lit / 4096.0;
            const u8 tone = (u8)(tint > 255 ? 255 : tint < 0 ? 0 : tint);
            const uint32_t far = depth >= 65535 ? 0 : 65535u - (uint32_t)depth;
            const uint32_t key = rank << 16 | far;        /* the order they're drawn in */
            unsigned clut, u_shift = 0;
            FieldFacePlace place;
            if (texture && field_face_texture(model, f, corner, s_door_mesh[i].first_page, s_door_mesh[i].first_palette,
                                              texture, &clut, &place, &u_shift)) {
                const unsigned u_offset = place.u, v_offset = place.v;
                if (door->attr2 & 0x20) {                 /* DivideGT3: the grid, each piece at the face's depth */
                    double grid[DOOR_DIV + 1][DOOR_DIV + 1][3], uv[DOOR_DIV + 1][DOOR_DIV + 1][2];
                    int shown[DOOR_DIV + 1][DOOR_DIV + 1];
                    for (int r = 0; r <= DOOR_DIV; r++)
                        for (int q = 0; q + r <= DOOR_DIV; q++) {
                            const double wb = (double)q / DOOR_DIV, wc = (double)r / DOOR_DIV, wa = 1 - wb - wc;
                            double at[3];
                            for (int a = 0; a < 3; a++) at[a] = wa * corners[0][a] + wb * corners[1][a] + wc * corners[2][a];
                            for (int a = 0; a < 2; a++) uv[r][q][a] = wa * f->uv[0][a] + wb * f->uv[1][a] + wc * f->uv[2][a];
                            shown[r][q] = project_door_point(at, grid[r][q]);
                        }
                    for (int r = 0; r < DOOR_DIV; r++)
                        for (int q = 0; q + r < DOOR_DIV; q++)
                            for (int half = 0; half < 2 && (!half || q + r + 1 < DOOR_DIV); half++) {
                                /* (q, r), (q + 1, r), (q, r + 1); the second half (q + 1, r), (q + 1, r + 1),
                                 * (q, r + 1) fills the square's other side, turning the same way */
                                const int pq[3] = {half ? q + 1 : q, q + 1, q};
                                const int pr[3] = {r, half ? r + 1 : r, r + 1};
                                if (pieces >= DOOR_DIV_PIECES) break;
                                if (!shown[pr[0]][pq[0]] || !shown[pr[1]][pq[1]] || !shown[pr[2]][pq[2]]) continue;
                                const double *g0 = grid[pr[0]][pq[0]], *g1 = grid[pr[1]][pq[1]], *g2 = grid[pr[2]][pq[2]];
                                if ((g0[0] < 0 && g1[0] < 0 && g2[0] < 0) || (g0[0] >= PIC_W && g1[0] >= PIC_W && g2[0] >= PIC_W) ||
                                    (g0[1] < 0 && g1[1] < 0 && g2[1] < 0) || (g0[1] >= FIELD_H && g1[1] >= FIELD_H && g2[1] >= FIELD_H)) continue;
                                const double *t0 = uv[pr[0]][pq[0]], *t1 = uv[pr[1]][pq[1]], *t2 = uv[pr[2]][pq[2]];
                                FieldTexturedTriangle *packet = &s_door_div_packets[slot][pieces++];
                                *packet = (FieldTexturedTriangle){
                                    .color.bytes = {tone, tone, tone, 0x34}, .color1.bytes = {tone, tone, tone, 0}, .color2.bytes = {tone, tone, tone, 0},
                                    .x0 = (uint16_t)(int)lround(g0[0]), .y0 = (uint16_t)(int)lround(g0[1]),
                                    .x1 = (uint16_t)(int)lround(g1[0]), .y1 = (uint16_t)(int)lround(g1[1]),
                                    .x2 = (uint16_t)(int)lround(g2[0]), .y2 = (uint16_t)(int)lround(g2[1]),
                                    .u0 = u_offset + (unsigned)lround(t0[0] - u_shift), .v0 = v_offset + (unsigned)lround(t0[1]),
                                    .clut = clut,
                                    .u1 = u_offset + (unsigned)lround(t1[0] - u_shift), .v1 = v_offset + (unsigned)lround(t1[1]),
                                    .page = (uint16_t)place.page,
                                    .u2 = u_offset + (unsigned)lround(t2[0] - u_shift), .v2 = v_offset + (unsigned)lround(t2[1])
                                };
                                packet->tag.length = 9;
                                s_door_tris[used].packet = (uintptr_t)packet, s_door_tris[used++].key = key;
                            }
                    emitted++;
                    continue;
                }
                FieldTexturedTriangle *packet = &s_door_tex_packets[slot][i][emitted++];
                *packet = (FieldTexturedTriangle){
                    .color.bytes = {tone, tone, tone, 0x34}, .color1.bytes = {tone, tone, tone, 0}, .color2.bytes = {tone, tone, tone, 0},
                    .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                    .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
                    .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1]),
                    .u0 = u_offset + f->uv[0][0] - u_shift, .v0 = v_offset + f->uv[0][1], .clut = clut,
                    .u1 = u_offset + f->uv[1][0] - u_shift, .v1 = v_offset + f->uv[1][1],
                    .page = (uint16_t)place.page,
                    .u2 = u_offset + f->uv[2][0] - u_shift, .v2 = v_offset + f->uv[2][1]
                };
                packet->tag.length = 9;
                s_door_tris[used].packet = (uintptr_t)packet, s_door_tris[used++].key = key;
                continue;
            }
            const unsigned rgb = face_colour(model, f, corner, s_door_mesh[i].first_page, s_door_mesh[i].first_palette);
            if (!rgb) continue;
            RenderColorTrianglePacket *packet = &s_door_packets[slot][i][emitted++];
            *packet = (RenderColorTrianglePacket){
                .color.bytes = {(u8)((rgb & 31) * 8 * tone / 128 > 255 ? 255 : (rgb & 31) * 8 * tone / 128),
                                (u8)(((rgb >> 5) & 31) * 8 * tone / 128 > 255 ? 255 : ((rgb >> 5) & 31) * 8 * tone / 128),
                                (u8)(((rgb >> 10) & 31) * 8 * tone / 128 > 255 ? 255 : ((rgb >> 10) & 31) * 8 * tone / 128), 0x20},
                .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                .x1 = (uint16_t)(int)lround(e[0]), .y1 = (uint16_t)(int)lround(e[1]),
                .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1])
            };
            packet->tag.length = 4;
            s_door_tris[used].packet = (uintptr_t)packet, s_door_tris[used++].key = key;
        }
    }
    /* one bucket in front of the room and Aya; a bucket draws its last-linked first, so the black goes in
     * last and the triangles nearest-drawn first */
    RenderNativeTag *bucket = &ordering[FIELD_UI_OT_LAST + 1];
    qsort(s_door_tris, (size_t)used, sizeof *s_door_tris, door_tri_order);
    for (int k = used - 1; k >= 0; k--) {
        RenderNativeTag *tag = (RenderNativeTag *)s_door_tris[k].packet;
        tag->address = bucket->address;
        bucket->address = s_door_tris[k].packet;
    }
    BlackoutTile *t = &s_door_black[slot];
    t->tag.length = 3;
    t->r = t->g = t->b = 0;
    t->code = 0x60;                                    /* opaque solid black TILE */
    t->x0 = 0, t->y0 = 0, t->w = PIC_W, t->h = FIELD_H;
    t->tag.address = bucket->address;
    bucket->address = (uintptr_t)t;
}

/* Small high-contrast shapes at the actor's depth. Foreground masks
 * still cover them, and a field enemy never gets a target arrow. */
/* What stands over an enemy's head */
enum { AWARE_RING, AWARE_ALERT, AWARE_OFF, AWARE_AT = 4 /* and an arrow over it: the choice is here */ };
static int awareness_of(const PeReEnemyPlacement *p) {
    if (p->slot >= 32) return AWARE_RING;
    const uint32_t bit = 1u << p->slot;
    if ((s_picks.on | s_picks.off) & bit)
        return (s_picks.on & bit ? AWARE_ALERT : AWARE_OFF) | (s_picks.at == (int)p->slot ? AWARE_AT : 0);
    return s_investigating & bit ? AWARE_ALERT : AWARE_RING;
}
static void draw_awareness(RenderNativeTag *ordering, int slot, int index, int alert,
                           double x, double y, double z) {
    static const int8_t brackets[][4] = {
        {-6,-4,2,9}, {5,-4,2,9}, {-4,-4,2,2}, {-4,3,2,2}, {3,-4,2,2}, {3,3,2,2}
    };
    static const int8_t ring[][4] = {
        {-1,-4,3,1}, {-1,4,3,1}, {-4,-1,1,3}, {4,-1,1,3},
        {-3,-3,2,2}, {2,-3,2,2}, {-3,2,2,2}, {2,2,2,2}
    };
    static const int8_t arrow[][4] = {{-1,-10,3,3}, {-4,-13,9,2}, {-3,-11,7,1}, {-2,-10,5,1}, {0,-7,1,1}};
    static const uint8_t colours[][3] = {{215,230,245}, {255,145,25}, {120,125,135}};
    enum { ARROW = sizeof arrow / sizeof *arrow };
    static BlackoutTile tiles[2][PE_RE_BODIES_MAX][2][8 + ARROW];
    const uint8_t *const rgb = colours[alert & 3];
    const int own = alert ? 6 : 8, count = own + (alert & AWARE_AT ? ARROW : 0);
    if (!alert && (!g_BattleModeState || g_BattleTargetCount <= 0)) return;
    double screen[3];
    /* a warning is drawn in front of the enemy's own body, but not of what hides the enemy */
    enum { WARNING = 2150, BODY = 700 };
    if (!project_field_point(x, y - (alert ? WARNING : 1800), z, screen) || screen[0] < 8 || screen[0] >= PIC_W - 8 ||
        screen[1] < 7 || screen[1] >= FIELD_H - 42) return;
    if (alert) {
        const double ex = s_camera.eye[0] - x, ez = s_camera.eye[2] - z, away = hypot(ex, ez);
        double front[3];
        if (away > 2 * BODY && project_field_point(x + ex / away * BODY, y - WARNING, z + ez / away * BODY, front))
            screen[2] = front[2];
    }
    const int8_t (*shape)[4] = alert ? brackets : ring;
    RenderNativeTag *bucket = &ordering[(int)fmax(FIELD_UI_OT_LAST + 1, screen[2])];
    for (int outline = 0; outline < 2; ++outline) {
        for (int i = 0; i < count; ++i) {
            BlackoutTile *t = &tiles[slot][index][outline][i];
            const int8_t *box = i < own ? shape[i] : arrow[i - own];
            const int lit = i >= own;
            t->tag.length = 3;
            t->code = 0x60;
            t->r = outline ? 0 : lit ? 255 : rgb[0];
            t->g = outline ? 0 : lit ? 255 : rgb[1];
            t->b = outline ? 0 : lit ? 255 : rgb[2];
            t->x0 = (s16)lround(screen[0]) + box[0] - outline;
            t->y0 = (s16)lround(screen[1]) + box[1] - outline;
            t->w = box[2] + 2 * outline;
            t->h = box[3] + 2 * outline;
            t->tag.address = bucket->address;
            bucket->address = (uintptr_t)t;
        }
    }
}

/* Ground-standing field poses: compute once per (kind, move_index) how far frame 0's lowest vertex
 * sits from y = 0, so shared-animation models (e.g. EM13 female zombies, EM4A Marvin, crawling/feeding
 * zombies) rest cleanly on the floor while preserving each clip's vertical walk/crawl bounce. */
static double field_ground_offset(unsigned kind, unsigned index, const PeImpModel *model, const PeImpMove *move) {
    if (kind >= FIELD_MESH_KINDS || index >= 64 || kind == 0x21 || kind == 0x2d || kind == 0x2f ||
        kind == 0x4b || pe_re_scene_kind(kind) || !model || model->bones <= 1 || !move || !move->frames) return 0.0;
    if (!s_field_mesh[kind].ground_valid[index]) {
        FieldBonePose p0[PE_IMP_MODEL_BONES_MAX];
        field_pose(model, move->data, move->data, NULL, NULL, p0);
        double bot = -1e9;
        for (uint32_t b = 0; b < model->parts && b < model->bones; b++) {
            const PeImpPart *part = &model->part[b];
            for (int quad = 0; quad < 2; quad++) {
                const PeImpFace *faces = quad ? part->quad : part->tri;
                const uint32_t count = quad ? part->quads : part->tris;
                for (uint32_t j = 0; j < count; j++)
                    for (int k = 0; k < 3 + quad; k++) {
                        const double my = p0[b].t[1] + p0[b].r[1][0] * faces[j].v[k][0] +
                                          p0[b].r[1][1] * faces[j].v[k][1] + p0[b].r[1][2] * faces[j].v[k][2];
                        if (my > bot) bot = my;
                    }
            }
        }
        s_field_mesh[kind].ground_y[index] = bot > -1e8 ? (int16_t)lround(bot) : 0;
        s_field_mesh[kind].ground_valid[index] = 1;
    }
    return (double)s_field_mesh[kind].ground_y[index];
}

/* A scene's pose as it eases out of the one drawn before (JOINT.C J_seq's Hokan_flg): the root's place and every
 * angle, the short way round, mixed once for each of the script's frames. The frame itself when it doesn't. */
static const int16_t *eased_frame(const PeReSceneActor *scene, const int16_t *frame, unsigned bones) {
    static struct { int16_t at[3 + 3 * PE_IMP_MODEL_BONES_MAX]; uint32_t eased; unsigned bones; uint8_t kind, on; } s_eased[PE_RE_BODIES_MAX];
    if (scene->slot >= PE_RE_BODIES_MAX || bones > PE_IMP_MODEL_BONES_MAX) return frame;
    int16_t *at = s_eased[scene->slot].at;
    const int same = s_eased[scene->slot].on && s_eased[scene->slot].kind == scene->kind && s_eased[scene->slot].bones == bones;
    const int keep = scene->ease > 4096 ? 4096 : scene->ease, news = s_eased[scene->slot].eased != scene->eased;
    s_eased[scene->slot].on = 1, s_eased[scene->slot].kind = scene->kind, s_eased[scene->slot].bones = bones;
    s_eased[scene->slot].eased = scene->eased;
    if (!same || !keep) memcpy(at, frame, (3 + 3 * bones) * sizeof *at);
    else if (news)
        for (unsigned k = 0; k < 3 + 3 * bones; k++) {
            int off = frame[k] - at[k];
            if (k >= 3) off = ((off + 2048) & 4095) - 2048;
            at[k] = (int16_t)(at[k] + (off * (4096 - keep) >> 12));
        }
    return at;
}

/* JOINT.C Joint_move: the root's height in a move is scaled by the body's (Parts0_pos_y); Joint_pos_trans: the whole
 * body by its size (Size), about where it stands */
static void shape_root(const PeReShape *shape, const PeImpModel *model, int root_y, FieldBonePose *pose) {
    const double by = (root_y * shape->root_y >> 12) - root_y;
    for (uint32_t b = 0; b < model->bones; b++) pose[b].t[1] += by;
    for (uint32_t b = 0; shape->whole && b < model->bones; b++)
        for (int r = 0; r < 3; r++) {
            pose[b].t[r] *= shape->whole / 4096.0;
            for (int c = 0; c < 3; c++) pose[b].r[r][c] *= shape->whole / 4096.0;
        }
}

/* Part `b`'s pose for a corner of it that hangs on two parts: theirs mixed (the first's share given), each moved
 * on to part b's own corner */
static void hang_pose(const PeImpModel *model, const FieldBonePose *pose, uint32_t b, const uint32_t part[2],
                      double first, FieldBonePose *out) {
    const double share[2] = {first, 1 - first};
    if (part[0] >= model->bones || part[1] >= model->bones) { *out = pose[b]; return; }
    memset(out, 0, sizeof *out);
    for (int i = 0; i < 2; i++) {
        const FieldBonePose *q = &pose[part[i]];
        for (int r = 0; r < 3; r++) {
            out->t[r] += share[i] * q->t[r];
            for (int c = 0; c < 3; c++) {
                out->r[r][c] += share[i] * q->r[r][c];
                out->t[r] += share[i] * q->r[r][c] * (model->pos[b][c] - model->pos[part[i]][c]);
            }
        }
    }
}
/* ... of a skin that bends (pe_re_mount.h), for the corner at x or the one of `row`; a corner with neither is stiff */
static void bend_pose(const PeReBend *bend, const PeReBendPoint *row, const PeImpModel *model, const FieldBonePose *pose,
                      uint32_t b, double x, FieldBonePose *out) {
    if (bend->points) {
        if (row) hang_pose(model, pose, b, (const uint32_t[2]){(uint32_t)row->part, (uint32_t)row->other}, row->share / 4096.0, out);
        else *out = pose[b];
        return;
    }
    const PeReBendRing *ring = pe_re_bend_at(bend, x + model->pos[b][0]);
    hang_pose(model, pose, b, (const uint32_t[2]){(uint32_t)ring->part, (uint32_t)ring->part + 1}, ring->share / 4096.0, out);
}

const PeImpModel *pe_re_stage_enemy_model(int kind) {
    return kind >= 0 && kind < FIELD_MESH_KINDS && s_field_mesh[kind].model.parts ? &s_field_mesh[kind].model : NULL;
}
const PeImpAnimation *pe_re_stage_enemy_moves(int kind) {
    return pe_re_stage_enemy_model(kind) && s_field_mesh[kind].moves.moves ? &s_field_mesh[kind].moves : NULL;
}
/* What hangs on a body: how each part of it has swung, a game's tick at a time, while it is drawn */
static int s_stand_in_wears;                  /* on who is played in Aya's place */
static struct { unsigned kind; uint32_t tick, seen; PeReSwung part[PE_RE_SPARE_PARTS]; } s_swung[PE_RE_BODIES_MAX + 1];
/* Those parts posed as the body's own are, for the body in `row`; how many */
static unsigned hang_spares(const PeReSpares *spares, const PeReEnemyPlacement *p, int row, const PeReSceneActor *scene,
                            const PeImpModel *model, const double at_room[3], double rm[3][3], const FieldBonePose *pose,
                            FieldBonePose *hung) {
    if (!spares || !(scene ? scene->wears : row == STAND_IN_ROW && s_stand_in_wears) || row < 0 || row > PE_RE_BODIES_MAX) return 0;
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    if (s_swung[row].kind != p->kind || now - s_swung[row].seen > 30) {
        memset(&s_swung[row], 0, sizeof s_swung[row]);
        s_swung[row].kind = p->kind, s_swung[row].tick = now;
    }
    s_swung[row].seen = now;
    unsigned ticks = (now - s_swung[row].tick) / 2;                /* 30 a second */
    s_swung[row].tick += 2 * ticks;
    double back[3][3];
    pe_imp_transpose(rm, back);
    unsigned n = 0;
    for (; n < spares->parts; n++) {
        const PeReSparePart *part = &spares->part[n];
        const FieldBonePose *on = part->on < model->bones ? &pose[part->on] : NULL;
        for (unsigned k = 0; !on && k < n; k++) if (spares->part[k].mesh == part->on) on = &hung[k];
        if (!on || part->mesh >= model->parts) break;
        FieldBonePose *to = &hung[n];
        *to = *on;
        if (part->beside) {                                        /* where its root is, turned as the body is */
            to->angle[0] = to->angle[1] = to->angle[2] = 0;
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 3; c++) to->r[r][c] = r == c;
                to->t[r] += part->at[r];
            }
        } else
            for (int r = 0; r < 3; r++)
                for (int c = 0; c < 3; c++) to->t[r] += on->r[r][c] * part->at[c];
        if (!part->swing) continue;
        double turn[3][3], root[3];
        pe_imp_mm(rm, on->r, turn);
        for (int r = 0; r < 3; r++) root[r] = at_room[r] + rm[r][0] * on->t[0] + rm[r][1] * on->t[1] + rm[r][2] * on->t[2];
        const unsigned from = spares->part[0].on;                  /* the way its owner faces, and what they hang from */
        int yaw;
        if (scene) {
            yaw = scene->dir + pose[0].angle[1];
            if (from && from < model->bones) yaw += pose[from].angle[1] + scene->neck_yaw;
        } else {                                                   /* who is played is posed as Aya is: by where she looks */
            double faces[3][3];
            pe_imp_mm(rm, pose[from < model->bones ? from : 0].r, faces);
            yaw = (int)lround(atan2(-faces[2][0], faces[0][0]) / FIELD_TURN_RADIANS);
        }
        PeReSwung *swung = &s_swung[row].part[n];
        for (unsigned t = swung->on ? ticks : 1; t > 0; t--) pe_re_swing_step(part, swung, turn, root, yaw, scene ? 0 : spares->runs);
        pe_re_swing_turn(swung, turn);
        pe_imp_mm(back, turn, to->r);
    }
    return n;
}

/* Whether a part of a body stands out of the shown camera's area */
typedef struct { const FieldBonePose *pose; const double *at; double (*rm)[3]; } PartsAt;
static int part_outside(void *ctx, unsigned part) {
    const PartsAt *b = ctx;
    const double *t = b->pose[part].t;
    return outside_view(b->at[0] + b->rm[0][0] * t[0] + b->rm[0][1] * t[1] + b->rm[0][2] * t[2],
                        b->at[2] + b->rm[2][0] * t[0] + b->rm[2][1] * t[1] + b->rm[2][2] * t[2]);
}

/* The body of placement `p`, but for its parts in `unseen`, posed (`animated`) or as it was made, at `at_room` turned by `rm`, into the packets of `row` */
static void draw_posed_body(RenderNativeTag *ordering, int slot, int row, unsigned shade, const PeReEnemyPlacement *p,
                            const PeReSceneActor *scene, const PeReShape *shape, const PeImpModel *model,
                            const double at_room[3], double rm[3][3], const FieldBonePose *pose, int animated,
                            uint32_t unseen, const FieldImage *image) {
    static const int split[2][3] = {{0, 1, 2}, {1, 3, 2}};
    /* JOINT.C: lit where the root part is */
    double root[3];
    for (int a = 0; a < 3; a++) root[a] = animated ? pose[0].t[a] : model->bones ? model->pos[0][a] : 0;
    PeReModelLight light;
    pe_re_light_model(bodies_light(), at_room[0] + rm[0][0] * root[0] + rm[0][1] * root[1] + rm[0][2] * root[2],
                      at_room[1] + rm[1][0] * root[0] + rm[1][1] * root[1] + rm[1][2] * root[2],
                      at_room[2] + rm[2][0] * root[0] + rm[2][1] * root[1] + rm[2][2] * root[2], &light);
    const FieldPaints paint = repaint_of(p, scene);
    const PeReBent *bent_mesh = s_field_mesh[p->kind].bent;
    const PeReBend *skin = animated && !(shape && shape->stiff) ? pe_re_bend_of(s_mesh_game, p->kind) : NULL;
    int emitted = 0;
    const PeReTwinLook *twins = scene && scene->twins.n ? &scene->twins : NULL;
    const PeReSpares *spares = s_field_mesh[p->kind].spares;
    const uint32_t bones = model->parts < model->bones ? model->parts : model->bones;
    FieldBonePose hung[PE_RE_SPARE_PARTS];
    const unsigned hanging = animated ? hang_spares(spares, p, row, scene, model, at_room, rm, pose, hung) : 0;
    for (uint32_t n = 0; n < bones + hanging; n++) {
        const uint32_t b = n < bones ? n : spares->part[n - bones].mesh;
        const FieldBonePose *posed = n < bones ? &pose[n] : &hung[n - bones];
        if (b < 32 && (unseen >> b & 1)) continue;
        if (scene && b < 32 && (scene->part_hidden >> b & 1)) continue;   /* Parts_set: Be_flg off */
        if (twins && b < 32 && (twins->twins >> b & 1)) continue;          /* a twin: drawn only in its part's place */
        const PeReTwinPart *twin = pe_re_twin_at(twins, b);
        for (int layer = 0; layer < (twin ? 2 : 1); layer++) {
            /* the part's mesh, or with a twin the one drawn whole there, then the one laid over it see-through */
            uint32_t mesh = pe_re_spare_mesh(spares, p->behaviour, b);
            unsigned level = 128;
            const int ghost = layer == 1;
            if (twin && !ghost && twin->solid < model->parts) mesh = pe_re_spare_mesh(spares, p->behaviour, twin->solid), level = twin->solid_level;
            if (ghost) {
                if (!twin->ghost || twin->ghost - 1u >= model->parts || !twin->ghost_level) break;
                mesh = pe_re_spare_mesh(spares, p->behaviour, twin->ghost - 1u), level = twin->ghost_level;
            }
            if (mesh >= model->parts) mesh = b;
            uint8_t own[3] = {(uint8_t)shade, (uint8_t)shade, (uint8_t)shade};
            if (shape && b < PE_RE_SHAPE_PARTS && (shape->tinted >> b & 1))      /* the part's own colour (Poly_rgb) */
                for (int c = 0; c < 3; c++) own[c] = (uint8_t)(own[c] * shape->rgb[b][c] / 128);
            if (level != 128) for (int c = 0; c < 3; c++) own[c] = (uint8_t)(own[c] * level / 128);   /* its light */
            const PeImpPart *part = &model->part[mesh];
            const PeReBend *bend = mesh != b ? NULL : !skin || !skin->points || (bent_mesh && b == skin->mesh) ? skin : NULL;
            static const int32_t zero[3] = {0};
            for (int quad = 0; quad < 2; quad++) {
                const PeImpFace *faces = quad ? part->quad : part->tri;
                const uint32_t count = quad ? part->quads : part->tris;
                const int32_t *offset = (quad ? part->quad_skin : part->tri_skin) || b >= model->bones ? zero : model->pos[b];
                for (uint32_t j = 0; j < count && emitted < FIELD_MESH_TRIANGLES; j++) {
                    PeImpFace as;
                    const PeImpFace *f = repainted(&paint, p->kind, mesh, quad, j, &faces[j], &as);
                    double screen[4][3];
                    int visible = 0;
                    FieldBonePose bent[4];
                    for (int k = 0; k < 3 + quad; k++) {
                        const FieldBonePose *at = posed;
                        if (bend) {
                            bend_pose(bend, bend->points ? pe_re_bent_point(bent_mesh, quad, j, k) : NULL, model, pose, b,
                                      f->v[k][0], &bent[k]);
                            at = &bent[k];
                        }
                        double mesh[3];
                        for (int a = 0; a < 3; a++)
                            mesh[a] = animated ? at->t[a] + at->r[a][0] * f->v[k][0] +
                                      at->r[a][1] * f->v[k][1] + at->r[a][2] * f->v[k][2] :
                                      (double)f->v[k][a] + offset[a];
                        const double rx = rm[0][0] * mesh[0] + rm[0][1] * mesh[1] + rm[0][2] * mesh[2];
                        const double ry = rm[1][0] * mesh[0] + rm[1][1] * mesh[1] + rm[1][2] * mesh[2];
                        const double rz = rm[2][0] * mesh[0] + rm[2][1] * mesh[1] + rm[2][2] * mesh[2];
                        double w[3] = {at_room[0] + rx, at_room[1] + ry, at_room[2] + rz};
                        if (image) pe_re_mirror_point(image->glass, w);         /* Mirror_view: the camera across the glass */
                        if (project_field_point(w[0], w[1], w[2], screen[k])) visible |= 1 << k;
                    }
                    u8 lit[4][3];
                    const PeReBend *meets = bent_mesh && !bend && skin && pe_re_bend_joint(skin, b, NULL) ? skin : NULL;
                    for (int k = 0; visible && (bend || meets) && k < 3 + quad; k++) {   /* a bent corner's normal bends with it */
                        u8 one[4][3];
                        FieldBonePose turn = bend ? bent[k] : *posed;
                        PeImpFace face = *f;
                        const PeReBendJoint *joint = !bent_mesh ? NULL :
                            pe_re_bend_joint(skin, b, bend ? pe_re_bent_point(bent_mesh, quad, j, k) : NULL);
                        if (joint) joint_light(joint, model, pose, b, f, k, &turn, &face);
                        light_face(&light, &face, 3 + quad, rm, &turn, own, one);
                        memcpy(lit[k], one[k], sizeof one[k]);
                    }
                    if (visible && !bend && !meets) light_face(&light, f, 3 + quad, rm, animated ? posed : NULL, own, lit);
                    for (int k = 0; visible && image && k < 3 + quad; k++) pe_re_mirror_tint(image->tint, lit[k]);   /* Poly_rgb */
                    for (int t = 0; t <= quad && emitted < FIELD_MESH_TRIANGLES; t++) {
                        const int *v = split[t];
                        if ((visible & (t ? 14 : 7)) != (t ? 14 : 7)) continue;
                        const double *a = screen[v[0]], *d = screen[v[1]], *c = screen[v[2]];
                        if ((a[0] < 0 && d[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && d[0] >= PIC_W && c[0] >= PIC_W) ||
                            (a[1] < 0 && d[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && d[1] >= FIELD_H && c[1] >= FIELD_H)) continue;
                        const int depth = (int)((a[2] + d[2] + c[2]) / 3);
                        /* the see-through layer goes over what is whole at its depth */
                    const int bucket = depth - ghost <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : depth - ghost;
                        unsigned clut;
                        FieldFacePlace place;
                        const unsigned first_page = s_field_mesh[p->kind].first_page;
                        const unsigned first_palette = s_field_mesh[p->kind].first_palette;
                        const FieldTexture *texture = field_texture_of(s_texture_by_kind[p->kind]);
                        unsigned u_shift = 0;
                        if (texture && field_face_texture(model, f, v, first_page, first_palette, texture, &clut, &place,
                                                          &u_shift)) {
                            const unsigned u_offset = place.u, v_offset = place.v;
                            FieldTexturedTriangle *packet = image ? &s_image_tex_packets[slot][row][emitted++] :
                                                                    &s_tex_packets[slot][row][emitted++];
                            *packet = (FieldTexturedTriangle){
                                CORNER_COLOURS(lit, v, (u8)(ghost ? 0x36 : 0x34)),
                                .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                                .x1 = (uint16_t)(int)lround(d[0]), .y1 = (uint16_t)(int)lround(d[1]),
                                .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1]),
                                .u0 = u_offset + f->uv[v[0]][0] - u_shift, .v0 = v_offset + f->uv[v[0]][1], .clut = clut,
                                .u1 = u_offset + f->uv[v[1]][0] - u_shift, .v1 = v_offset + f->uv[v[1]][1],
                                .page = (uint16_t)(place.page | (ghost ? twins->blend & 0x60u : 0u)),
                                .u2 = u_offset + f->uv[v[2]][0] - u_shift, .v2 = v_offset + f->uv[v[2]][1]
                            };
                            packet->tag.length = 9;
                            packet->tag.address = ordering[bucket].address;
                            ordering[bucket].address = (uintptr_t)packet;
                            continue;
                        }
                        if (texture) {
                            static uint8_t warned_untex[FIELD_MESH_KINDS];
                            if (!warned_untex[p->kind]) {
                                warned_untex[p->kind] = 1;
                                pe_mod_log("pe_re_play", "EM%02x part %u face fell back to untextured (page %u clut %u)",
                                           p->kind, b, f->page & 15u, f->clut >> 6);
                            }
                        }
                        const unsigned rgb = face_colour(model, f, v, first_page, first_palette);
                        if (!rgb) continue;
                        unsigned mean[3];
                        mean_light(lit, v, mean);
                        RenderColorTrianglePacket *packet = image ? &s_image_mesh_packets[slot][row][emitted++] :
                                                                    &s_mesh_packets[slot][row][emitted++];
                        *packet = (RenderColorTrianglePacket){
                            .color.bytes = {colour_lit(rgb, mean[0]), colour_lit(rgb >> 5, mean[1]), colour_lit(rgb >> 10, mean[2]), (u8)(ghost ? 0x22 : 0x20)},
                            .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                            .x1 = (uint16_t)(int)lround(d[0]), .y1 = (uint16_t)(int)lround(d[1]),
                            .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1])
                        };
                        packet->tag.length = 4;
                        packet->tag.address = ordering[bucket].address;
                        ordering[bucket].address = (uintptr_t)packet;
                    }
                }
            }
        }
    }
}
/* A movement made by hand laid over her pose (pe_re_gesture.h), and what flies from her hand in it */
static struct {
    const PeReGesture *is;
    unsigned frame;                            /* of it; past its end what she let go of may still fly */
    int thrown;
    PeReTurn faces;
    double from[3];
    int aimed, met, broken;                    /* it is thrown at `to`; it got there, or she was stopped, and nobody was told yet */
    double to[3];
    unsigned seen;                             /* the bones she was last seen with as it began, and how (in the room): takes_over */
    PeReTurn was[PE_RE_GESTURE_PARTS];
    double was_at[3];
} s_gesture;
static FieldModelSlot s_thing_mesh;

/* Somebody else is played (ReHost.set_stand_in): her own body goes where Aya is and moves as Aya is posed, in the room, in a
 * scene and in a fight alike. Aya herself takes the part of the game's own player, wherever a scene has that person. */
static struct {
    unsigned body, id, main;
    PeReStandIn rig;
    int ready;                                 /* 1: rig is hers; -1: it can't be had */
    int posed;                                 /* drawn at the end of this frame */
    double at[3], rm[3][3];
    FieldBonePose pose[PE_IMP_MODEL_BONES_MAX];
} s_stand_in;
/* The part a scene has Aya play now, and the clips fitted to her for it */
static struct {
    int on;
    unsigned row, frame;
    double at[3], rm[3][3];
} s_aya_part;
#define AYA_PART_ROWS 6
static struct { char asset[PE_IMP_ID_MAX]; unsigned move; PeImpBuf row; double from[2]; } s_aya_rows[AYA_PART_ROWS];
static unsigned s_aya_rows_next;

static void clear_aya_part(void) {
    s_aya_part.on = 0;
    for (int i = 0; i < AYA_PART_ROWS; i++) free(s_aya_rows[i].row.b);
    memset(s_aya_rows, 0, sizeof s_aya_rows);
}
void pe_re_stage_set_stand_in(unsigned body, unsigned id, unsigned main) {
    if (body >= FIELD_MESH_KINDS) body = 0;
    if (s_stand_in.body == body && s_stand_in.id == id && s_stand_in.main == main) return;
    memset(&s_stand_in, 0, sizeof s_stand_in);
    s_gesture.is = NULL;
    s_stand_in.body = body, s_stand_in.id = id, s_stand_in.main = main;
    clear_aya_part();
    if (s_show) load_field_meshes();
}
void pe_re_stage_stand_in_wears(int on) { s_stand_in_wears = on != 0; }
static unsigned stand_in_body(void) { return s_stand_in.body; }
static int stand_in_on(void) { return s_stand_in.body && (s_show || s_backdrop.on) && s_field_mesh[s_stand_in.body].model.bones; }
static const PeReGamePack *room_pack(void) {
    char game[16];
    return pe_re_game_pack(room_game(game, sizeof game));
}
/* What the room's game tints its mirror's images by (MD_SUB.C Mirror_model_cp's Poly_rgb for RE2), 0: none */
static uint32_t mirror_tint(void) {
    const PeReGamePack *pack = room_pack();
    return pack ? pack->mirror_rgb : 0;
}
static int plays_aya(unsigned kind) {
    const PeReGamePack *pack = s_stand_in.body ? room_pack() : NULL;
    return pack && pack->player_kind && pack->player_kind(s_stand_in.main, kind);
}

/* She lies, sits or walks at `at` as `kind` does in frame `frame` of `move`, from `bank` or of its own (NULL). 0: not fitted */
static int aya_plays(unsigned kind, const char *bank, unsigned move, unsigned frame, const double at[3], double rm[3][3]) {
    char asset[PE_IMP_ID_MAX], stands[PE_IMP_ID_MAX], why[160];
    if (bank) snprintf(asset, sizeof asset, "%s", bank);
    else snprintf(asset, sizeof asset, "%s:enemy/em%02x/moves", s_mesh_game, kind);
    unsigned i = 0;
    while (i < AYA_PART_ROWS && (s_aya_rows[i].move != move || strcmp(s_aya_rows[i].asset, asset))) i++;
    if (i == AYA_PART_ROWS) {
        i = s_aya_rows_next++ % AYA_PART_ROWS;
        free(s_aya_rows[i].row.b);
        memset(&s_aya_rows[i], 0, sizeof s_aya_rows[i]);
        snprintf(s_aya_rows[i].asset, sizeof s_aya_rows[i].asset, "%s", asset);
        s_aya_rows[i].move = move;
        const PeReGamePack *pack = room_pack();
        const PeImpAnimation *clips = pe_re_clips(s_store, asset, why, sizeof why);
        if (!clips || move >= clips->moves || !pack->player_moves || pack->player_moves(s_stand_in.main, stands, sizeof stands) ||
            !pe_re_stage_retarget_row(s_store, s_mesh_game, s_scale, asset, move, s_stand_in.main, 0, stands,
                                      &s_aya_rows[i].row, NULL, NULL))
            pe_mod_log("pe_re_play", "Aya can't play EM%02x's move %u of %s", kind, move, asset);
        else s_aya_rows[i].from[0] = clips->move[move].data[0], s_aya_rows[i].from[1] = clips->move[move].data[2];
    }
    if (!s_aya_rows[i].row.b) return 0;
    s_aya_part.on = 1, s_aya_part.row = i, s_aya_part.frame = frame;
    memcpy(s_aya_part.at, at, sizeof s_aya_part.at);
    memcpy(s_aya_part.rm, rm, sizeof s_aya_part.rm);
    return 1;
}
/* A place in the room, in PE's world as the room is laid on it now */
static void room_to_host(const FieldActor *aya, const double room[3], double host[3]) {
    const double walk[3] = {s_walk.x, s_walk.y, s_walk.z}, feet[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    for (int k = 0; k < 3; k++)
        host[k] = s_backdrop.on ? s_backdrop.anchor[k] + (room[k] - s_backdrop.room[k]) / RE_UNITS_PER_PE_UNIT :
                                  feet[k] + (room[k] - walk[k]) / RE_UNITS_PER_PE_UNIT;
}
/* Aya's own model in that part. 1 when it was drawn: only one of her fits a frame, so the player's is posed alone after it */
static int aya_part_draw(RenderObjectEntity *object, uint32_t *view, FieldActor *aya) {
    if (!s_aya_part.on) return 0;
    s_aya_part.on = 0;
    RenderAnimationDataHeader *row = (RenderAnimationDataHeader *)s_aya_rows[s_aya_part.row].row.b;
    if (!row || !row->frame_count || row->last_bone_index >= object->header->part_count) return 0;
    const RenderMatrix was = object->model_matrix;
    double size = 0, host[3];
    for (int r = 0; r < 3; r++) size += was.rotation[r][0] * (double)was.rotation[r][0];
    size = sqrt(size);                                 /* (her model's scale is in the matrix) */
    const double (*rm)[3] = (const double (*)[3])s_aya_part.rm;
    room_to_host(aya, s_aya_part.at, host);
    const double *from = s_aya_rows[s_aya_part.row].from;     /* the row starts its walk at 0, 0: the clip's own start */
    for (int r = 0; r < 3; r++) {
        /* the source's +X is her -Z */
        const double turn[3] = {rm[r][2], rm[r][1], -rm[r][0]};
        for (int c = 0; c < 3; c++) object->model_matrix.rotation[r][c] = (s16)lround(turn[c] * size);
        object->model_matrix.translation[r] =
            (s32)lround(host[r] + (rm[r][0] * from[0] + rm[r][2] * from[1]) / RE_UNITS_PER_PE_UNIT);
    }
    const unsigned frame = s_aya_part.frame < row->frame_count ? s_aya_part.frame : row->frame_count - 1u;
    Render_InitRoomPrimState(object);
    Anim_BuildRotationMatrices(object, row, (int)frame);
    Render_TransformVertices(object);
    Render_TransformSkinnedVertices(object, view);
    Render_TransformMorphVertices(object, view);
    PeModelTextures_Actor(aya);
    Render_DrawEntity(object, view);
    object->model_matrix = was;
    return 1;
}

int pe_re_stage_stand_in_gesture(const PeReGesture *gesture) {
    s_gesture.is = NULL;
    if (!gesture || s_stand_in.ready <= 0 || !stand_in_on() || s_player_clip.active) return 0;
    if (gesture->thing) {
        char game[16], asset[PE_IMP_ID_MAX];
        snprintf(asset, sizeof asset, "%s:%s", room_game(game, sizeof game), gesture->thing);
        load_model_slot(&s_thing_mesh, asset, "Thing in her hand", 0);
    }
    s_gesture.is = gesture, s_gesture.frame = 0, s_gesture.thrown = 0, s_gesture.aimed = s_gesture.met = s_gesture.broken = 0;
    s_gesture.seen = 0;
    if (gesture->takes_over && s_stand_in.rig.bones > 0 && s_stand_in.rig.bones <= PE_RE_GESTURE_PARTS) {
        s_gesture.seen = (unsigned)s_stand_in.rig.bones;
        for (unsigned b = 0; b < s_gesture.seen; b++) pe_imp_mm(s_stand_in.rm, s_stand_in.pose[b].r, s_gesture.was[b]);
        for (int r = 0; r < 3; r++) {
            s_gesture.was_at[r] = s_stand_in.at[r];
            for (int c = 0; c < 3; c++) s_gesture.was_at[r] += s_stand_in.rm[r][c] * s_stand_in.pose[0].t[c];
        }
    }
    return 1;
}
void pe_re_stage_gesture_to(double x, double z) {
    enum { STRIKES_AT = 700 };                 /* over the floor: a standing one's middle, a low one's back */
    if (!s_gesture.is || s_gesture.thrown || pe_re_stage_battle_point(1, x, z, &s_gesture.to[0], &s_gesture.to[2])) return;
    s_gesture.to[1] = s_stand_in.at[1] - STRIKES_AT, s_gesture.aimed = 1;
}
int pe_re_stage_gesture_state(void) {
    if (s_gesture.met) return s_gesture.met = 0, PE_RE_GESTURE_MEETS;
    if (s_gesture.broken) return s_gesture.broken = 0, PE_RE_GESTURE_BROKEN;
    return !s_gesture.is ? PE_RE_GESTURE_NONE : s_gesture.thrown ? PE_RE_GESTURE_FLIES : PE_RE_GESTURE_HELD;
}
static void gesture_posed(const PeImpModel *model, FieldBonePose *pose) {
    const PeReGesture *g = s_gesture.is;
    if (!g || model->bones > PE_RE_GESTURE_PARTS) return;
    if (!s_gesture.thrown) {                       /* she may turn till it is out of her hand */
        const int battle = pe_re_stage_battle_facing();
        const double angle = ((battle < 0 ? s_walk.yaw : battle) + 1024) * FIELD_TURN_RADIANS;
        const PeReTurn faces = {{cos(angle), 0, sin(angle)}, {0, 1, 0}, {-sin(angle), 0, cos(angle)}};
        memcpy(s_gesture.faces, faces, sizeof faces);
    }
    PeReTurn turn[PE_RE_GESTURE_PARTS];
    double at[PE_RE_GESTURE_PARTS][3];
    for (uint32_t b = 0; b < model->bones; b++) memcpy(turn[b], pose[b].r, sizeof turn[b]), memcpy(at[b], pose[b].t, sizeof at[b]);
    pe_re_gesture_pose(g, s_gesture.frame, s_gesture.faces, model->bones, model->parent, model->rel, turn, at);
    if (s_gesture.seen == model->bones && s_gesture.frame < g->takes_over) {
        const double k = (double)s_gesture.frame / g->takes_over;
        double from[3];
        for (int c = 0; c < 3; c++) from[c] = s_gesture.was_at[c] - s_stand_in.at[c];
        pe_re_gesture_out_of(k * k * (3 - 2 * k), s_gesture.was, from, model->bones, model->parent, model->rel, turn, at);
    }
    for (uint32_t b = 0; b < model->bones; b++) memcpy(pose[b].r, turn[b], sizeof turn[b]), memcpy(pose[b].t, at[b], sizeof at[b]);
}
/* What she throws, in her hand or on its way, and the movement a frame on */
static void gesture_drawn(RenderNativeTag *ordering, int slot, unsigned shade) {
    const PeReGesture *g = s_gesture.is;
    if (!g) return;
    int flying = 0;
    if (g->thing && s_thing_mesh.loaded && g->hand < s_field_mesh[s_stand_in.body].model.bones) {
        const FieldBonePose *hand = &s_stand_in.pose[g->hand];
        PeReSceneObject o = {.rgb = {128, 128, 128}};
        double at[3];
        if (s_gesture.frame < g->leaves) {
            for (int r = 0; r < 3; r++) {
                at[r] = s_stand_in.at[r] + hand->t[r];
                for (int c = 0; c < 3; c++) at[r] += hand->r[r][c] * g->grip[c];
                for (int c = 0; c < 3; c++) o.rot[r][c] = (__typeof__(o.rot[0][0]))lround(hand->r[r][c] * 4096);
            }
            memcpy(s_gesture.from, at, sizeof at);
            flying = 1;
        } else {
            s_gesture.thrown = 1;
            const double since = s_gesture.frame - g->leaves + 1, over = since * 0.5;      /* it turns end over end */
            const PeReTurn tumble = {{cos(over), -sin(over), 0}, {sin(over), cos(over), 0}, {0, 0, 1}};
            if (s_gesture.aimed) {
                flying = pe_re_gesture_flies_to(g, s_gesture.frame - g->leaves + 1, s_gesture.from, s_gesture.to, s_stand_in.at[1], at);
                if (flying == PE_RE_GESTURE_MEETS) s_gesture.met = 1;
            } else flying = pe_re_gesture_flies(g, since, s_gesture.from, s_gesture.faces, s_stand_in.at[1], at);
            for (int r = 0; r < 3; r++)
                for (int c = 0; c < 3; c++) {
                    double v = 0;
                    for (int k = 0; k < 3; k++) v += s_gesture.faces[r][k] * tumble[k][c];
                    o.rot[r][c] = (__typeof__(o.rot[0][0]))lround(v * 4096);
                }
        }
        for (int c = 0; c < 3; c++) o.pos[c] = (__typeof__(o.pos[0]))lround(at[c]), o.light_at[c] = (__typeof__(o.light_at[0]))lround(at[c]);
        int used = OBJECT_TRIANGLES;
        if (flying) draw_object(ordering, slot, shade, &o, &s_thing_mesh, &used, OBJECT_TRIANGLES + THING_TRIANGLES);
    }
    if (++s_gesture.frame >= g->frames && !flying) s_gesture.is = NULL;
}

/* Aya has been posed as the player: the body that stands in for her takes the pose. In a clip of the game's own it plays
 * that clip as it is; what hangs on Aya's joints then finds them where the body's are. */
static void stand_in_posed(RenderObjectEntity *object, int clip) {
    const PeImpModel *model = &s_field_mesh[s_stand_in.body].model;
    const FieldActor *aya = g_PlayerEntity;
    if (!s_stand_in.ready) {
        char game[16];
        RenderAnimationDataHeader *stands = pe_re_her_standing(g_GameState.bank_rows[0], aya->action_data);
        s_stand_in.ready = pe_re_stage_stand_in(s_store, room_game(game, sizeof game), s_scale, s_stand_in.id, stands,
                                                &s_stand_in.rig) && s_stand_in.rig.bones == (int)model->bones ? 1 : -1;
        pe_mod_log("pe_re_play", "EM%02x stands in for Aya%s", s_stand_in.body, s_stand_in.ready < 0 ? ": it can't follow her" : "");
    }
    if (s_stand_in.ready < 0) return;
    if (clip && s_gesture.is && !s_gesture.thrown) s_gesture.is = NULL, s_gesture.broken = 1;      /* a scene, or a blow, has her */
    const PeReStandIn *rig = &s_stand_in.rig;
    const double k = RE_UNITS_PER_PE_UNIT, feet[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    FieldBonePose *pose = s_stand_in.pose;
    double (*rm)[3] = s_stand_in.rm;
    memset(s_stand_in.rm, 0, sizeof s_stand_in.rm);
    rm[0][0] = rm[1][1] = rm[2][2] = 1;
    if (pe_re_stage_battle_place(feet, s_stand_in.at)) s_stand_in.at[0] = s_walk.x, s_stand_in.at[1] = s_walk.y, s_stand_in.at[2] = s_walk.z;
    const int32_t own_legs = s_field_mesh[s_stand_in.body].own_legs, legs = s_field_mesh[s_stand_in.body].legs;
    const double taller = own_legs && legs ? (double)legs / own_legs : 1;      /* a look with other legs (pe_re_story_fit_moves) */
    char why[160];
    const PeImpAnimation *moves = clip && !s_backdrop.on ? pe_re_clips(s_store, s_player_clip.asset, why, sizeof why) : NULL;
    if (moves && moves->bones == model->bones && s_player_clip.move < moves->moves &&
        player_clip_frame() < moves->move[s_player_clip.move].frames) {
        const PeReSceneActor scene = {.kind = (uint8_t)s_stand_in.body,
                                      .neck_yaw = (int16_t)s_player_neck[0], .neck_pitch = (int16_t)s_player_neck[1]};
        const int16_t *data = moves->move[s_player_clip.move].data;
        const double angle = (s_walk.yaw + 1024) * FIELD_TURN_RADIANS;       /* (pe_re_facing_of's quarter back) */
        rm[0][0] = rm[2][2] = cos(angle), rm[0][2] = sin(angle), rm[2][0] = -rm[0][2];
        field_pose(model, data + player_clip_frame() * (3u + 3u * model->bones), data, &scene, &scene, pose);
        const double up = pose[0].t[1] * (taller - 1);
        for (uint32_t b = 0; b < model->bones; b++) pose[b].t[1] += up;
    } else {
        double size = 0;
        for (int r = 0; r < 3; r++) size += object->model_matrix.rotation[r][0] * (double)object->model_matrix.rotation[r][0];
        size = sqrt(size) / 4096;
        for (uint32_t b = 0; b < model->bones; b++) {
            const int part = rig->part[b], parent = model->parent[b];
            memset(&pose[b], 0, sizeof pose[b]);
            if (part >= 0) {
                PeM3 hers;
                matrix_of(&object->matrices[part], hers);
                for (int c = 0; c < 3; c++) {
                    const double long_ = sqrt(hers[0][c] * hers[0][c] + hers[1][c] * hers[1][c] + hers[2][c] * hers[2][c]);
                    for (int r = 0; long_ > 0 && r < 3; r++) hers[r][c] /= long_;
                }
                pe_imp_mm(hers, rig->back[b], pose[b].r);
            } else if (parent >= 0) memcpy(pose[b].r, pose[parent].r, sizeof pose[b].r);
            if (parent < 0) {
                const s32 *root = object->matrices[rig->root].translation;
                pose[b].t[0] = k * (root[0] - feet[0]), pose[b].t[2] = k * (root[2] - feet[2]);
                pose[b].t[1] = taller * rig->up * ((root[1] - feet[1]) / (size > 0 ? size : 1)) / rig->idle_up;
            } else
                for (int r = 0; r < 3; r++) {
                    pose[b].t[r] = pose[parent].t[r];
                    for (int c = 0; c < 3; c++) pose[b].t[r] += pose[parent].r[r][c] * model->rel[b][c];
                }
        }
        if (!clip) gesture_posed(model, pose);
    }
    for (int b = 0; b < rig->bones; b++) {
        if (rig->part[b] < 0) continue;
        s32 *t = object->matrices[rig->part[b]].translation;
        for (int r = 0; r < 3; r++)
            t[r] = (s32)lround(feet[r] + (rm[r][0] * pose[b].t[0] + rm[r][1] * pose[b].t[1] + rm[r][2] * pose[b].t[2]) / k);
    }
    s_stand_in.posed = 1;
}
/* PE counts its player's fades as it draws her (Render_DrawEntity: Render_ColorEntity out, Render_TickObject in), and a
 * fight's end waits for them; hers are counted here while somebody else is drawn. How much of her shows, 0 to 1. */
static double stand_in_fade(RenderObjectEntity *object) {
    enum { OUT = 2, IN = 4, GONE = 0x200 };
    const int frames = object->fade_duration > 0 ? object->fade_duration : 1;
    if (!(object->flags_9C & (OUT | IN))) return object->variant_visible ? 1 : 0;
    const int out = (object->flags_9C & OUT) != 0;
    if (object->fade_remaining < 0) object->fade_remaining = frames, object->flags_9C &= ~(out ? 0 : GONE), object->variant_visible = 1;
    const double left = (double)object->fade_remaining / frames;
    if (object->fade_remaining > 0) {
        object->fade_remaining--;
    } else {
        object->fade_remaining = -1;
        object->flags_9C &= ~(out ? OUT : IN);
        if (out) object->flags_9C |= GONE, object->variant_visible = 0;
    }
    return out ? left : 1 - left;
}
/* The room point of a point in PE's world (room_to_host, the other way) */
static void host_to_room(const FieldActor *aya, const double host[3], double room[3]) {
    const double walk[3] = {s_walk.x, s_walk.y, s_walk.z}, feet[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    for (int k = 0; k < 3; k++)
        room[k] = s_backdrop.on ? s_backdrop.room[k] + (host[k] - s_backdrop.anchor[k]) * RE_UNITS_PER_PE_UNIT :
                                  walk[k] + (host[k] - feet[k]) * RE_UNITS_PER_PE_UNIT;
}
static void image_to_room(const double host[3], double room[3], void *user) { host_to_room(user, host, room); }
static int image_project(const double room[3], double screen[3], void *user) {
    (void)user;
    return project_field_point(room[0], room[1], room[2], screen);
}

/* The player in the room's mirror, with what is in her hand (RE2 Sce_mirror_init's Mirror_model_cp and
 * Mirror_weapon_cp: the player's model and her weapon's are drawn again by Mirror_trans, as everyone's are). Her
 * own PE model, as PE posed and lit it this frame; a body that stands in for her is mirrored in on_foreground. */
static PeReMirrorPe1Image s_aya_image, s_weapon_image;
static void draw_player_image(const PeHookFieldForeground *f) {
    FieldActor *aya = g_PlayerEntity;
    if (!s_mirror.on || !aya || s_player_hidden || (pe_re_stage_death_shown() && !s_backdrop.on)) return;
    if (stand_in_on() && !(aya->flags & 0x40)) return;                  /* somebody else is drawn for her */
    const RenderObjectEntity *her = &aya->render_object;
    if (!her->header || !her->draw_count || her->variant_visible != 1 || (aya->flags & 0x20000000)) return;
    const double host[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    double feet[3];
    host_to_room(aya, host, feet);
    if (!pe_re_mirror_sees(&s_mirror, s_camera.eye, feet)) return;      /* Mirror_in_view at her Pos */
    const PeReMirrorPe1View view = {&s_mirror, mirror_tint(), image_to_room, image_project, aya,
                                    FIELD_UI_OT_LAST + 1, ROOM_BACKGROUND_OT - 1};
    pe_re_mirror_pe1_draw(&s_aya_image, her, f->ordering, f->slot, &view);
    /* What is in her hand: drawn this frame when PE's own prop draw ran (Scene_UpdateBgDraw), which puts her grip's
     * matrix in the prop's first (Render_CopyFrameDataDouble). A weapon another mod draws its own way isn't shown. */
    const RenderObjectEntity *held = &g_GameState.scene_object;
    const int battle = (g_GameStateFlags & 2) != 0;
    if ((g_GameState.flags & 0xC0000) || (aya->flags & 0x20000040) || (!battle && (g_FieldMoveLock & 2))) return;
    if (!held->header || !held->matrices || held->variant_visible != 1 || held->animation_source != her ||
        held->animation_state != 3 || (held->flags_9C & 0x400) || held->animation_id < 0 ||
        held->animation_id >= her->header->part_count || !her->matrices)
        return;
    const RenderMatrix *grip = &her->matrices[held->animation_id];
    if (memcmp(grip->rotation, held->matrices[0].rotation, sizeof grip->rotation) ||
        memcmp(grip->translation, held->matrices[0].translation, sizeof grip->translation))
        return;
    pe_re_mirror_pe1_draw(&s_weapon_image, held, f->ordering, f->slot, &view);
}

/* After every actor is posed, before the frame's lists are drawn */
static int on_foreground(void *ctx, void *user) {
    (void)user;
    const PeHookFieldForeground *f = ctx;
    const int posed = s_stand_in.posed;
    const double shows = s_stand_in_shows;
    s_stand_in.posed = 0;
    if (f->ordering && f->slot >= 0 && f->slot <= 1) draw_player_image(f);
    if (!posed || shows <= 0 || !stand_in_on() || !f->ordering || f->slot < 0 || f->slot > 1) return 0;
    const unsigned kind = s_stand_in.body;
    prepare_kind_texture(kind);
    const PeReEnemyPlacement as = {.kind = (__typeof__(as.kind))kind, .slot = 0xFF};
    const unsigned shade = s_backdrop.on ? 128 : (unsigned)(s_shade < 0 ? 0 : s_shade > 128 ? 128 : s_shade);
    draw_posed_body(f->ordering, f->slot, STAND_IN_ROW, (unsigned)(shade * shows), &as, NULL, NULL, &s_field_mesh[kind].model, s_stand_in.at,
                    s_stand_in.rm, s_stand_in.pose, 1, 0, NULL);
    const double feet[3] = {s_stand_in.at[0], s_stand_in.at[1], s_stand_in.at[2]};
    const FieldImage image = {&s_mirror, mirror_tint()};
    if (s_mirror.on && pe_re_mirror_sees(&s_mirror, s_camera.eye, feet))                /* the player in the mirror */
        draw_posed_body(f->ordering, f->slot, STAND_IN_ROW, (unsigned)(shade * shows), &as, NULL, NULL, &s_field_mesh[kind].model,
                        s_stand_in.at, s_stand_in.rm, s_stand_in.pose, 1, 0, &image);
    gesture_drawn(f->ordering, f->slot, shade);
    return 0;
}

/* The turn a placement is drawn at: its facing, and a scene actor's lean when it has one (world = at + rm * model). */
static void placement_turn(const PeReEnemyPlacement *p, const PeReSceneActor *scene, double rm[3][3]) {
    const double angle = (scene ? scene->dir : p->dir) * FIELD_TURN_RADIANS;
    const double cs = cos(angle), sn = sin(angle);
    const double flat[3][3] = {{cs, 0.0, sn}, {0.0, 1.0, 0.0}, {-sn, 0.0, cs}};
    memcpy(rm, flat, sizeof flat);
    if (!scene || (!scene->dir_x && !scene->dir_z)) return;
    const double rx = scene->dir_x * FIELD_TURN_RADIANS;
    const double rz = scene->dir_z * FIELD_TURN_RADIANS;
    const double sx = sin(rx), cx = cos(rx), sz = sin(rz), cz = cos(rz);
    rm[0][0] = cz * cs;
    rm[0][1] = -sz * cs;
    rm[0][2] = sn;
    rm[1][0] = sz * cx + cz * sn * sx;
    rm[1][1] = cz * cx - sz * sn * sx;
    rm[1][2] = -cs * sx;
    rm[2][0] = sz * sx - cz * sn * cx;
    rm[2][1] = cz * sx + sz * sn * cx;
    rm[2][2] = cs * cx;
}

static void draw_placement_meshes(RenderNativeTag *ordering, int slot, unsigned shade) {
    const uint64_t vblanks = (uint32_t)Psyz_VideoVSync(-1);
    s_effect_pose[PARTNER_POSE].bones = 0;               /* posed again below while the partner is drawn */
    for (int i = 0; i < s_placement_count; i++) {
        const PeReEnemyPlacement *p = &s_placements[i];
        if (!show_placement_mesh(p)) continue;
        int unseen = 0;                                  /* posed all the same: it can still reach her (part_matrix) */
        if (s_backdrop.on) {
            if (!((s_bystanders | s_onlookers) & slot_bit(p->slot))) continue;
            unseen = pe_re_stage_death_shown() ? (s_death_hidden & slot_bit(p->slot)) != 0 : pe_re_stage_battle_hides(p->x, p->z);
        } else unseen = (s_hidden_actors & slot_bit(p->slot)) != 0;
        const PeReSceneActor *scene = scene_actor_for(p);
        if (!scene && pe_re_scene_kind(p->kind)) continue;
        const PeReShape *shape = shape_of(p);
        const PeImpModel *as_read = &s_field_mesh[p->kind].model;
        const PeImpModel *model = shape ? pe_re_shaped_model(s_field_mesh[p->kind].shaped, shape) : as_read;
        const double world_x = scene ? scene->x : p->x;
        double world_y = scene && !scene->field_pose ? scene->y : p->y - (double)s_field_mesh[p->kind].foot_y;
        const double world_z = scene ? scene->z : p->z;
        const int alerted = awareness_of(p);
        const int marked = !(s_backdrop.on && (s_onlookers & slot_bit(p->slot)));
        if (!unseen && marked && (s_backdrop.on || alerted) && model->parts)
            draw_awareness(ordering, slot, i, alerted, world_x, p->y, world_z);
        /* Imported meshes and Cdir_y already share RE2's +X forward axis.
         * Only Aya's native PE model needs pe_re_facing_of's quarter-turn. */
        double rm[3][3];
        placement_turn(p, scene, rm);
        const double cs = cos((scene ? scene->dir : p->dir) * FIELD_TURN_RADIANS);
        const double sn = sin((scene ? scene->dir : p->dir) * FIELD_TURN_RADIANS);
        FieldBonePose pose[PE_IMP_MODEL_BONES_MAX];
        const PeImpAnimation *moves = &s_field_mesh[p->kind].moves;
        if (scene) moves = field_actor_moves(scene, model, moves);
        unsigned at_frame = 0;
        int animated = 0, played = -1;                     /* the move drawn, -1: none */
        if (scene && !scene->destination_pose) {
            if (moves && scene->move < moves->moves) {
                const PeImpMove *move = &moves->move[scene->move];
                if (move->frames) {
                    /* the scripts tick at 30 Hz, one sequence frame a tick at normal speed (two when doubled) */
                    const unsigned step = scene->direct ? scene->start_frame + scene->frame : scene->frame;
                    /* a direct clip holds its last frame unless the script asked it to loop (Sce_flg 0x04) */
                    unsigned frame = (scene->field_pose && !scene->direct) || (scene->direct && scene->loop) ?
                        step % move->frames : step < move->frames ? step : move->frames - 1;
                    if (scene->reverse) frame = move->frames - 1 - frame;
                    static uint16_t traced[PE_RE_BODIES_MAX + 1];    /* the partner's last */
                    const unsigned who = p->slot == 0xFF ? PE_RE_BODIES_MAX : p->slot;
                    const uint16_t key = (uint16_t)(scene->move << 8 | (frame & 0xff));
                    if (s_trace_scene && scene->direct && slot == 0 && who <= PE_RE_BODIES_MAX && traced[who] != key) {
                        traced[who] = key;
                        pe_mod_log("pe_re_play", "clip: EM%02x slot %u move %u frame %u of %u%s%s in %s%s", p->kind, p->slot,
                                   scene->move, frame, (unsigned)move->frames, scene->loop ? ", loops" : "",
                                   scene->reverse ? ", reversed" : "", scene->bank[0] ? scene->bank : "its own list",
                                   scene->bank[0] && moves == &s_field_mesh[p->kind].moves ? ", NOT FOUND: from the model's list" : "");
                    }
                    world_y = scene->y;
                    int16_t nodded[3 + 3 * PE_IMP_MODEL_BONES_MAX];
                    const int16_t *now = pe_re_shape_nodded(shape, eased_frame(scene, move->data + frame * (3u + 3u * model->bones), model->bones),
                                                            model->bones, nodded);
                    field_pose(model, now, move->data, scene->field_pose && !scene->room_clip ? NULL : scene, scene, pose);
                    if (shape) shape_root(shape, model, now[1], pose);
                    animated = 1, played = scene->move, at_frame = frame;
                }
            }
        } else if ((s_placement_idle || scene) && moves && moves->moves) {
            const unsigned type = p->behaviour & 0x3f;
            const int zombie = p->kind >= 0x10 && p->kind < 0x20;
            const PeReZombieMode mode = zombie ? pe_re_zombie_mode(type, 0) : PE_RE_ZOMBIE_UNSUPPORTED;
            if (!s_backdrop.on || !g_BattleModeState || !s_field_sample[i].valid) {
                s_field_sample[i].clock = vblanks;
                s_field_sample[i].moving = s_last_motion[i] && (uint32_t)vblanks - s_last_motion[i] <= 3;
                s_field_sample[i].valid = 1;
            }
            const int moving = s_field_sample[i].moving;
            /* EM10.C uses move 0 as one of the zombie walk cycles. EM20.C uses move 2 for the dog's run. */
            unsigned index = 0;
            if (p->kind == 0x20) index = moving ? 2 : 0;
            else if (p->kind == 0x24 || pe_re2_ivy(p->kind)) index = moving ? 1 : 0;
            else if (p->kind == 0x25 && !(type & 0xf)) index = moving ? 2 : 0;
            else if (zombie) {
                if (mode == PE_RE_ZOMBIE_CRAWL) index = moving ? 13 : 14;
                else if (type == 2 || type == 5) index = 0x1f;
                else if (type == 4 || type == 7) index = 0x1e;
                else if (type == 8) index = 0x1a;
            }
            if (index < moves->moves && moves->move[index].frames) {
                const PeImpMove *move = &moves->move[index];
                const int animate = moving || (zombie &&
                                               (mode == PE_RE_ZOMBIE_IDLE || mode == PE_RE_ZOMBIE_PURSUIT));
                const unsigned frame = animate ? (s_field_sample[i].clock * moves->fps / 60 + 7u * p->slot) % move->frames : 0;
                world_y = p->y - field_ground_offset(p->kind, index, as_read, move);
                field_pose(model, move->data + frame * (3u + 3u * model->bones), move->data, NULL, scene, pose);
                if (shape) shape_root(shape, model, move->data[frame * (3u + 3u * model->bones) + 1], pose);
                animated = 1, played = (int)index, at_frame = frame;
            }
        }
        if (s_trace_scene && slot == 0 && !unseen && !(scene && scene->direct && animated))
            trace_drawn(p, played, scene_edits_pose(scene));
        if (!animated && scene_edits_pose(scene)) {
            field_pose(model, NULL, NULL, scene, scene, pose);
            animated = 1;
        }
        if (p->slot < PE_RE_BODIES_MAX || p->slot == 0xFF) {
            if (!animated) {
                for (unsigned bone = 0; bone < model->bones; bone++) {
                    pose[bone] = (FieldBonePose){.r = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
                    for (int axis = 0; axis < 3; axis++) pose[bone].t[axis] = model->pos[bone][axis];
                }
            }
            const unsigned actor = p->slot == 0xFF ? PARTNER_POSE : p->slot;
            s_effect_pose[actor].x = world_x;
            s_effect_pose[actor].y = world_y;
            s_effect_pose[actor].z = world_z;
            s_effect_pose[actor].cs = cs;
            s_effect_pose[actor].sn = sn;
            memcpy(s_effect_pose[actor].rm, rm, sizeof rm);
            s_effect_pose[actor].drawn = (uint32_t)vblanks;
            s_effect_pose[actor].bones = model->bones;
            s_effect_pose[actor].body = (PeReDrawnBody){p->kind, played, scene ? scene->dir : p->dir, unseen, scene ? scene->y : p->y};
            memcpy(s_effect_pose[actor].pose, pose, model->bones * sizeof pose[0]);
        }
        const double at_room[3] = {world_x, world_y, world_z};
        const uint32_t lone = s_backdrop.on && pe_re_stage_death_shown() ? 0 : pe_re_lone_parts(s_mesh_game, p->kind, PE_RE_LONE_ALIVE);
        uint32_t parts_out = 0;
        if (lone && (!unseen || outside_view(world_x, world_z))) {   /* (hidden where it can be seen: not by the camera) */
            PartsAt parts = {pose, at_room, rm};
            const uint32_t all = model->bones < 32 ? (1u << model->bones) - 1 : ~0u;
            parts_out = pe_re_lone_unseen(lone, model->bones, unseen, part_outside, &parts);
            unseen = (parts_out & all) == all;
        }
        if (unseen) continue;
        if (animated && played >= 0 && plays_aya(p->kind)) {      /* Aya herself is there */
            const char *bank = scene && moves != &s_field_mesh[p->kind].moves ? scene->bank : NULL;
            if (aya_plays(p->kind, bank, (unsigned)played, at_frame, at_room, rm)) continue;
        }
        draw_posed_body(ordering, slot, i, shade, p, scene, shape, model, at_room, rm, pose, animated, parts_out, NULL);
        const double feet[3] = {world_x, p->y, world_z};
        const FieldImage image = {&s_mirror, mirror_tint()};
        if (s_mirror.on && pe_re_mirror_sees(&s_mirror, s_camera.eye, feet))          /* Mirror_trans, at its Pos */
            draw_posed_body(ordering, slot, i, shade, p, scene, shape, model, at_room, rm, pose, animated, parts_out, &image);
    }
}

/* Project a placement with the same fixed camera and ordering depth as the field actors. */
static void link_field_triangle(RenderNativeTag *entry, RenderColorTrianglePacket *packet) {
    packet->tag.length = 4;
    packet->tag.address = entry->address;
    entry->address = (uintptr_t)packet;
}

/* Part `n` of `kind`'s model at `at` in the room, turned by `rm`, each face `push` out along its normal. How many of its
 * triangles went in, `most` at most */
static int draw_loose_part(RenderNativeTag *ordering, unsigned kind, unsigned n, const double at[3], double rm[3][3], double push,
                           const PeReModelLight *light, const uint8_t own[3], FieldTexturedTriangle *textured,
                           RenderColorTrianglePacket *coloured, int most) {
    static const int split[2][3] = {{0, 1, 2}, {1, 3, 2}};
    const PeImpModel *model = &s_field_mesh[kind].model;
    const PeImpPart *part = &model->part[n];
    const unsigned first_page = s_field_mesh[kind].first_page;
    const unsigned first_palette = s_field_mesh[kind].first_palette;
    if (field_texture_of(s_texture_by_kind[kind]) && !field_texture_ready(&s_texture_by_kind[kind]))
        s_texture_failed[kind] = 1;
    const FieldTexture *texture = field_texture_of(s_texture_by_kind[kind]);
    int emitted = 0;
    for (int quad = 0; quad < 2; quad++) {
        const PeImpFace *faces = quad ? part->quad : part->tri;
        const uint32_t count = quad ? part->quads : part->tris;
        for (uint32_t j = 0; j < count && emitted < most; j++) {
            const PeImpFace *f = &faces[j];
            double screen[4][3];
            int visible = 0;
            for (int k = 0; k < 3 + quad; k++) {
                const double mx = f->v[k][0] + (f->n[0][0] >> 10) * push, my = f->v[k][1] + (f->n[0][1] >> 10) * push,
                             mz = f->v[k][2] + (f->n[0][2] >> 10) * push;
                const double wx = at[0] + rm[0][0] * mx + rm[0][1] * my + rm[0][2] * mz;
                const double wy = at[1] + rm[1][0] * mx + rm[1][1] * my + rm[1][2] * mz;
                const double wz = at[2] + rm[2][0] * mx + rm[2][1] * my + rm[2][2] * mz;
                if (project_field_point(wx, wy, wz, screen[k])) visible |= 1 << k;
            }
            u8 lit[4][3];
            if (visible) light_face(light, f, 3 + quad, rm, NULL, own, lit);
            for (int t = 0; t <= quad && emitted < most; t++) {
                const int *v = split[t];
                if ((visible & (t ? 14 : 7)) != (t ? 14 : 7)) continue;
                const double *a = screen[v[0]], *d = screen[v[1]], *c = screen[v[2]];
                if ((a[0] < 0 && d[0] < 0 && c[0] < 0) || (a[0] >= PIC_W && d[0] >= PIC_W && c[0] >= PIC_W) ||
                    (a[1] < 0 && d[1] < 0 && c[1] < 0) || (a[1] >= FIELD_H && d[1] >= FIELD_H && c[1] >= FIELD_H)) continue;
                const int depth = (int)((a[2] + d[2] + c[2]) / 3.0);
                const int bucket = depth <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : depth;
                unsigned clut, u_shift = 0;
                FieldFacePlace place;
                if (texture && field_face_texture(model, f, v, first_page, first_palette, texture, &clut, &place, &u_shift)) {
                    const unsigned u_offset = place.u, v_offset = place.v;
                    FieldTexturedTriangle *pkt = &textured[emitted++];
                    *pkt = (FieldTexturedTriangle){
                        CORNER_COLOURS(lit, v, 0x34),
                        .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                        .x1 = (uint16_t)(int)lround(d[0]), .y1 = (uint16_t)(int)lround(d[1]),
                        .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1]),
                        .u0 = u_offset + f->uv[v[0]][0] - u_shift, .v0 = v_offset + f->uv[v[0]][1], .clut = clut,
                        .u1 = u_offset + f->uv[v[1]][0] - u_shift, .v1 = v_offset + f->uv[v[1]][1],
                        .page = (uint16_t)place.page,
                        .u2 = u_offset + f->uv[v[2]][0] - u_shift, .v2 = v_offset + f->uv[v[2]][1]
                    };
                    pkt->tag.length = 9;
                    pkt->tag.address = ordering[bucket].address;
                    ordering[bucket].address = (uintptr_t)pkt;
                    continue;
                }
                const unsigned rgb = face_colour(model, f, v, first_page, first_palette);
                if (!rgb) continue;
                    unsigned mean[3];
                    mean_light(lit, v, mean);
                RenderColorTrianglePacket *pkt = &coloured[emitted++];
                *pkt = (RenderColorTrianglePacket){
                    .color.bytes = {colour_lit(rgb, mean[0]), colour_lit(rgb >> 5, mean[1]), colour_lit(rgb >> 10, mean[2]), 0x20},
                    .x0 = (uint16_t)(int)lround(a[0]), .y0 = (uint16_t)(int)lround(a[1]),
                    .x1 = (uint16_t)(int)lround(d[0]), .y1 = (uint16_t)(int)lround(d[1]),
                    .x2 = (uint16_t)(int)lround(c[0]), .y2 = (uint16_t)(int)lround(c[1])
                };
                link_field_triangle(&ordering[bucket], pkt);
            }
        }
    }
    return emitted;
}

static void draw_part_fx(RenderNativeTag *ordering, int slot, unsigned shade) {
    const uint32_t vblanks = (uint32_t)Psyz_VideoVSync(-1);
    for (int i = 0; i < s_part_fx_count; i++) {
        StagePartFx *pf = &s_part_fx[i];
        const int placed = pf->action == PE_RE_PART_PLACED || pf->action == PE_RE_PART_SCATTERED;   /* the game moves it */
        if (!pf->spawned && !placed) {
            if (pf->slot < PE_RE_BODIES_MAX && pf->part < s_effect_pose[pf->slot].bones) {
                const FieldBonePose *bp = &s_effect_pose[pf->slot].pose[pf->part];
                const double cs = s_effect_pose[pf->slot].cs, sn = s_effect_pose[pf->slot].sn;
                pf->x = s_effect_pose[pf->slot].x + cs * bp->t[0] + sn * bp->t[2];
                pf->y = s_effect_pose[pf->slot].y + bp->t[1];
                pf->z = s_effect_pose[pf->slot].z - sn * bp->t[0] + cs * bp->t[2];
                pf->floor_y = s_effect_pose[pf->slot].y;
            }
            pf->spawned = 1;
            pf->last_vblank = vblanks;
            if (s_trace_scene)
                pe_mod_log("pe_re_play", "part_fx: EM%02x slot %u part %u action %u at (%.0f,%.0f,%.0f)",
                           pf->kind, pf->slot, pf->part, pf->action, pf->x, pf->y, pf->z);
        }
        double dt = (double)(vblanks - pf->last_vblank) * 0.5;
        if (dt < 0.0) dt = 0.0;
        if (dt > 2.0) dt = 2.0;
        pf->last_vblank = vblanks;

        if (pf->action == PE_RE_PART_BURST) {
            pf->age += dt;
            if (pf->age >= PART_BURST_TICKS) continue;
            const double fade = 1.0 - pf->age / PART_BURST_TICKS;
            const double size = 55.0 * (0.4 + 0.6 * fade);
            const u8 cr = (u8)((unsigned)(pf->rgb[0] < 128 ? pf->rgb[0] * 2 : 255) * shade / 255u * fade);
            const u8 cg = (u8)((unsigned)(pf->rgb[1] < 128 ? pf->rgb[1] * 2 : 255) * shade / 255u * fade);
            const u8 cb = (u8)((unsigned)(pf->rgb[2] < 128 ? pf->rgb[2] * 2 : 255) * shade / 255u * fade);
            const double t = pf->age;
            const double damp = pf->drag > 0 ? 1.0 / (1.0 + 0.015 * pf->drag * t) : 1.0;
            int emitted = 0;
            for (int k = 0; k < PART_BURST_SHARDS && emitted < PART_FX_TRIANGLES; k++) {
                const double fan = ((k - PART_BURST_SHARDS / 2) * 0.28);
                const double dir = atan2(-pf->vz, pf->vx) + fan;
                const double spd = hypot(pf->vx, pf->vz) * (0.55 + 0.12 * (k % 5)) * damp;
                const double lift = pf->vy - 35.0 * (1 + (k % 4));
                double sx = pf->x + cos(dir) * spd * t;
                double sz = pf->z - sin(dir) * spd * t;
                double sy = pf->y + lift * t + 0.5 * pf->gravity * t * t;
                if (sy > pf->floor_y) sy = pf->floor_y;
                double p0[3], p1[3], p2[3];
                const double a0 = dir + t * 0.35 + k * 0.9;
                if (!project_field_point(sx + cos(a0) * size, sy - size * 0.7, sz - sin(a0) * size, p0)) continue;
                if (!project_field_point(sx - cos(a0) * size, sy + size * 0.5, sz + sin(a0) * size, p1)) continue;
                if (!project_field_point(sx - sin(a0) * size * 0.8, sy + size * 0.2, sz - cos(a0) * size * 0.8, p2)) continue;
                const int depth = (int)((p0[2] + p1[2] + p2[2]) / 3.0);
                const int bucket = depth <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : depth;
                RenderColorTrianglePacket *pkt = &s_part_color_packets[slot][i][emitted++];
                *pkt = (RenderColorTrianglePacket){
                    .color.bytes = {cr, cg, cb, 0x20},
                    .x0 = (uint16_t)(int)lround(p0[0]), .y0 = (uint16_t)(int)lround(p0[1]),
                    .x1 = (uint16_t)(int)lround(p1[0]), .y1 = (uint16_t)(int)lround(p1[1]),
                    .x2 = (uint16_t)(int)lround(p2[0]), .y2 = (uint16_t)(int)lround(p2[1])
                };
                link_field_triangle(&ordering[bucket], pkt);
            }
            continue;
        }

        if (!placed && !pf->settled && dt > 0.0) {
            pf->x += pf->vx * dt;
            pf->z += pf->vz * dt;
            pf->y += pf->vy * dt;
            pf->vy += pf->gravity * dt;
            for (int a = 0; a < 3; a++) pf->rot[a] += pf->spin[a] * dt;
            if (pf->y >= pf->floor_y) {
                pf->y = pf->floor_y;
                pf->vx *= 0.35;
                pf->vz *= 0.35;
                pf->vy = 0.0;
                for (int a = 0; a < 3; a++) pf->spin[a] *= 0.2;
                if (fabs(pf->vx) + fabs(pf->vz) < 4.0) pf->settled = 1;
            }
        }
        const PeImpModel *model = &s_field_mesh[pf->kind].model;
        if (!model->parts || pf->part >= model->parts) continue;
        const double rx = pf->rot[0] * FIELD_TURN_RADIANS;
        const double ry = pf->rot[1] * FIELD_TURN_RADIANS;
        const double rz = pf->rot[2] * FIELD_TURN_RADIANS;
        const double sx = sin(rx), cx = cos(rx), sy = sin(ry), cy = cos(ry), sz = sin(rz), cz = cos(rz);
        double rm[3][3] = {
            {cz * cy, -sz * cy, sy},
            {sz * cx + cz * sy * sx, cz * cx - sz * sy * sx, -cy * sx},
            {sz * sx - cz * sy * cx, cz * sx + sz * sy * cx, cy * cx}
        };
        PeReModelLight light;
        pe_re_light_model(bodies_light(), pf->x, pf->y, pf->z, &light);
        uint8_t own[3] = {(uint8_t)shade, (uint8_t)shade, (uint8_t)shade};
        if (placed)
            for (int k = 0; k < 3; k++) own[k] = (uint8_t)(shade * pf->rgb[k] / 128u > 255 ? 255 : shade * pf->rgb[k] / 128u);
        if (pf->action == PE_RE_PART_SCATTERED) light = (PeReModelLight){0};   /* at its own colour */
        const double at[3] = {pf->x, pf->y, pf->z};
        draw_loose_part(ordering, pf->kind, pf->part, at, rm, pf->push, &light, own, s_part_tex_packets[slot][i],
                        s_part_color_packets[slot][i], PART_FX_TRIANGLES);
    }
}

/* What grows on a body (PeReGrown): each a model of its own, posed about its first part */
enum { GROWN_TRIANGLES = 6144 };
static FieldTexturedTriangle s_grown_tex_packets[2][GROWN_TRIANGLES];
static RenderColorTrianglePacket s_grown_color_packets[2][GROWN_TRIANGLES];
static int (*s_grows)(PeReGrown *out, int most);
void pe_re_stage_grows(int (*list)(PeReGrown *out, int most)) { s_grows = list; }

int pe_re_stage_grown_pose(const PeReGrown *g, double at[PE_RE_GROWN_PARTS][3], double m[PE_RE_GROWN_PARTS][3][3]) {
    const PeImpModel *model = pe_re_stage_enemy_model(g->kind);
    const uint32_t n = !model ? 0 : model->parts < PE_RE_GROWN_PARTS ? model->parts : PE_RE_GROWN_PARTS;
    const double size = g->size > 0 ? g->size : 1;
    for (uint32_t b = 0; b < n; b++) {
        const int up = b ? (int)model->parent[b] : -1;
        if (up >= (int)b) return 0;
        const double (*on)[3] = up < 0 ? g->m : (const double (*)[3])m[up], *from = up < 0 ? g->at : at[up];
        PeM3 own;
        pe_re_stage_source_rotation(g->angle[b], own);
        for (int r = 0; r < 3; r++) {
            at[b][r] = from[r];
            for (int c = 0; c < 3; c++) {
                at[b][r] += on[r][c] * (up < 0 ? 0 : model->rel[b][c]);
                m[b][r][c] = (on[r][0] * own[0][c] + on[r][1] * own[1][c] + on[r][2] * own[2][c]) * (up < 0 ? size : 1);
            }
        }
    }
    for (uint32_t b = 0; b < n; b++)
        if (g->loose >> b & 1) memcpy(at[b], g->off[b].at, sizeof at[b]), memcpy(m[b], g->off[b].m, sizeof m[b]);
    return (int)n;
}
int pe_re_stage_grown_joints(const PeReGrown *g, double at[PE_RE_GROWN_PARTS][3]) {
    double m[PE_RE_GROWN_PARTS][3][3];
    return pe_re_stage_grown_pose(g, at, m);
}
/* The parts coming apart into their faces (PeReScatter), at their own colours */
enum { SCATTER_TRIANGLES = 4096, SCATTER_LISTS = 4 };
static FieldTexturedTriangle s_scatter_tex_packets[2][SCATTER_TRIANGLES];
static RenderColorTrianglePacket s_scatter_color_packets[2][SCATTER_TRIANGLES];
static int (*s_scatters[SCATTER_LISTS])(PeReScatter *out, int most);
void pe_re_stage_scatters(int (*list)(PeReScatter *out, int most)) {
    for (int i = 0; list && i < SCATTER_LISTS; i++)
        if (s_scatters[i] == list || !s_scatters[i]) { s_scatters[i] = list; return; }
}
static void draw_scatters(RenderNativeTag *ordering, int slot, unsigned shade) {
    static PeReScatter list[PE_RE_SCATTERS_MAX];
    static const PeReModelLight unlit;
    int count = 0, used = 0;
    for (int i = 0; i < SCATTER_LISTS && s_scatters[i] && count < PE_RE_SCATTERS_MAX; i++)
        count += s_scatters[i](list + count, PE_RE_SCATTERS_MAX - count);
    for (int i = 0; i < count && used < SCATTER_TRIANGLES; i++) {   /* pictures: as the room last loaded them */
        const PeReScatter *sc = &list[i];
        const PeImpModel *model = pe_re_stage_enemy_model(sc->kind);
        if (!model || sc->part >= model->parts) continue;
        uint8_t own[3];
        for (int k = 0; k < 3; k++) own[k] = (uint8_t)(shade * sc->rgb[k] / 128u > 255 ? 255 : shade * sc->rgb[k] / 128u);
        double m[3][3];
        memcpy(m, sc->m, sizeof m);
        used += draw_loose_part(ordering, sc->kind, sc->part, sc->at, m, sc->push, &unlit, own, &s_scatter_tex_packets[slot][used],
                                &s_scatter_color_packets[slot][used], SCATTER_TRIANGLES - used);
    }
}

static void draw_grown(RenderNativeTag *ordering, int slot, unsigned shade) {
    static PeReGrown list[PE_RE_GROWN_MAX];
    memset(list, 0, sizeof list);
    const int count = s_grows ? s_grows(list, PE_RE_GROWN_MAX) : 0;
    if (count && s_backdrop.on) prepare_field_texture();
    int used = 0;
    for (int i = 0; i < count; i++) {
        double at[PE_RE_GROWN_PARTS][3], m[PE_RE_GROWN_PARTS][3][3];
        const int n = pe_re_stage_grown_pose(&list[i], at, m);
        uint8_t own[3] = {(uint8_t)shade, (uint8_t)shade, (uint8_t)shade};
        for (int k = 0; list[i].tinted && k < 3; k++) own[k] = (uint8_t)(shade * list[i].rgb[k] / 128u);
        PeReModelLight light;
        pe_re_light_model(bodies_light(), list[i].at[0], list[i].at[1], list[i].at[2], &light);
        if (list[i].plain) light = (PeReModelLight){0};
        for (int b = 0; b < n; b++)
            if (!(list[i].gone >> b & 1))
                used += draw_loose_part(ordering, list[i].kind, (unsigned)b, at[b], m[b], 0, &light, own, &s_grown_tex_packets[slot][used],
                                    &s_grown_color_packets[slot][used], GROWN_TRIANGLES - used);
    }
    draw_scatters(ordering, slot, shade);   /* and what comes off them */
}

static void draw_placement_markers(RenderNativeTag *ordering, int slot, unsigned shade) {
    for (int i = 0; i < s_placement_count; i++) {
        const PeReEnemyPlacement *p = &s_placements[i];
        if (p->kind >= 0x40) continue;     /* people are outside encounter placement testing */
        double screen[3];
        if (!project_field_point(p->x, p->y, p->z, screen)) continue;
        const double x = screen[0], y = screen[1], depth = screen[2];
        if (x < 5 || x >= PIC_W - 5 || y < 5 || y >= FIELD_H - 5) continue;
        const int sx = (int)lround(x), sy = (int)lround(y);
        const int bucket = depth <= FIELD_UI_OT_LAST ? FIELD_UI_OT_LAST + 1 : (int)depth;
        const int placeholder_ok = s_placement_meshes == PE_RE_MESH_ALL ||
                                   (s_placement_meshes == PE_RE_MESH_ENCOUNTERS &&
                                    ((p->kind >= 0x10 && p->kind < 0x20) || pe_re2_proximity_enemy(p, 0)));
        if (placeholder_ok && show_placement_mesh(p) && !s_field_mesh[p->kind].model.parts &&
            !(s_hidden_actors & slot_bit(p->slot))) {
            double head[3];
            if (project_field_point(p->x, p->y - 2000, p->z, head)) {
                const int height = (int)lround(y - head[1]);
                if (height > 4) {
                    const int width = height < 64 ? 3 + height / 5 : 15;
                    RenderColorTrianglePacket *body = s_placeholder_packets[slot][i];
                    body[0] = (RenderColorTrianglePacket){
                        .color.bytes = {240 * shade / 128, 160 * shade / 128, 48 * shade / 128, 0x20},
                        .x0 = sx, .y0 = sy - height, .x1 = sx - width, .y1 = sy - height / 2,
                        .x2 = sx + width, .y2 = sy - height / 2
                    };
                    body[1] = body[0];
                    body[1].color.bytes.r /= 2;
                    body[1].color.bytes.g /= 2;
                    body[1].y0 = sy;
                    link_field_triangle(&ordering[bucket], &body[0]);
                    link_field_triangle(&ordering[bucket], &body[1]);
                }
            }
        }
        if (!s_placement_markers) continue;
        RenderColorTrianglePacket *top = &s_marker_packets[slot][i][0];
        RenderColorTrianglePacket *bottom = &s_marker_packets[slot][i][1];
        *top = (RenderColorTrianglePacket){
            .color.bytes = {255 * shade / 128, 40 * shade / 128, 195 * shade / 128, 0x20},
            .x0 = sx - 5, .y0 = sy, .x1 = sx, .y1 = sy - 4, .x2 = sx + 5, .y2 = sy
        };
        *bottom = *top;
        bottom->y1 = sy + 4;
        link_field_triangle(&ordering[bucket], bottom);
        link_field_triangle(&ordering[bucket], top);
    }
}


/* Where Aya's bone for `joint` (PE_JOINT_*, her part by g_pe1_skeleton) is in the RE room, from her
 * last drawn pose: her part matrices are in PE's world, and the room is drawn as if her origin stood
 * at the walker's place (on_camera), so a part keeps its offset from her origin, scaled. */
static int aya_joint_room(int joint, double out[3]) {
    const FieldActor *aya = g_PlayerEntity;
    if (!s_show || !s_walk.active || !aya || joint < 0 || joint >= PE_JOINTS) return 0;
    const RenderObjectEntity *object = &aya->render_object;
    const int bone = g_pe1_skeleton.bone[joint];
    if (!object->header || !object->matrices || bone < 0 || bone >= object->header->part_count) return 0;
    const RenderMatrix *m = &object->matrices[bone];
    const double k = RE_UNITS_PER_PE_UNIT;
    out[0] = s_walk.x + k * (m->translation[0] - aya->pos_x / 65536.0);
    out[1] = s_walk.y + k * (m->translation[1] - aya->pos_y / 65536.0);
    out[2] = s_walk.z + k * (m->translation[2] - aya->pos_z / 65536.0);
    return 1;
}

static int drawn_part(unsigned actor, unsigned part, double r[3][3], double t[3]) {
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    if (part >= s_effect_pose[actor].bones || now - s_effect_pose[actor].drawn > 8) return 0;
    const FieldBonePose *joint = &s_effect_pose[actor].pose[part];
    const double (*rm)[3] = s_effect_pose[actor].rm;
    const double origin[3] = {s_effect_pose[actor].x, s_effect_pose[actor].y, s_effect_pose[actor].z};
    for (int i = 0; i < 3; i++) {
        t[i] = origin[i];
        for (int k = 0; k < 3; k++) t[i] += rm[i][k] * joint->t[k];
        for (int j = 0; j < 3; j++)
            r[i][j] = rm[i][0] * joint->r[0][j] + rm[i][1] * joint->r[1][j] + rm[i][2] * joint->r[2][j];
    }
    return 1;
}
int pe_re_stage_drawn_part(unsigned slot, unsigned part, double r[3][3], double t[3]) {
    return slot < PE_RE_BODIES_MAX ? drawn_part(slot, part, r, t) : 0;
}
int pe_re_stage_drawn_body(unsigned slot, PeReDrawnBody *out) {
    if (slot >= PE_RE_BODIES_MAX || !s_effect_pose[slot].bones || (uint32_t)Psyz_VideoVSync(-1) - s_effect_pose[slot].drawn > 8) return 0;
    *out = s_effect_pose[slot].body;
    return 1;
}

/* ReHost.part_matrix: part `part` of a work's body as last drawn. The partner and the enemies are RE2's
 * own meshes, posed part by part (s_effect_pose), so the part's whole matrix is known; the player is Aya,
 * whose bones lie on other axes, so only the place of her joint for that RE2 part is (2). */
int pe_re_stage_part_matrix(unsigned work, unsigned part, double r[3][3], double t[3]) {
    if (work == 0) {
        const int joint = pe_re_scd_human_joint(part);
        return joint >= 0 && aya_joint_room(joint, t) ? 2 : 0;
    }
    const unsigned actor = work == 1 ? PARTNER_POSE : work - 2;
    if (actor > PARTNER_POSE || (work >= 2 && actor >= PE_RE_ENEMIES_MAX)) return 0;
    return s_show ? drawn_part(actor, part, r, t) : 0;
}

/* ReHost.player_limb: who stands in for Aya has the source's own bones; Aya's are turned to them as a stand-in's would be. */
int pe_re_stage_player_limb(unsigned part, double r[3][3], double t[3]) {
    if (stand_in_on() && s_stand_in.ready > 0 && part < (unsigned)s_stand_in.rig.bones) {
        const FieldBonePose *bone = &s_stand_in.pose[part];
        pe_imp_mm(s_stand_in.rm, bone->r, r);
        for (int i = 0; i < 3; i++) {
            t[i] = s_stand_in.at[i];
            for (int k = 0; k < 3; k++) t[i] += s_stand_in.rm[i][k] * bone->t[k];
        }
        return 1;
    }
    static PeReStandIn rig;
    static struct { unsigned main; double scale; int ready; } of;
    const FieldActor *aya = g_PlayerEntity;
    const int joint = pe_re_scd_human_joint(part);
    if (joint < 0 || part >= PE_IMP_MODEL_BONES_MAX || !aya_joint_room(joint, t)) return 0;
    if (!of.ready || of.main != s_stand_in.main || of.scale != s_scale) {
        char game[16];
        of.main = s_stand_in.main, of.scale = s_scale;
        of.ready = pe_re_stage_stand_in(s_store, room_game(game, sizeof game), s_scale, of.main,
                                        pe_re_her_standing(g_GameState.bank_rows[0], aya->action_data), &rig) ? 1 : -1;
    }
    const RenderObjectEntity *object = &aya->render_object;
    if (of.ready < 0 || (int)part >= rig.bones || rig.part[part] < 0 || rig.part[part] >= object->header->part_count) return 0;
    PeM3 hers;
    matrix_of(&object->matrices[rig.part[part]], hers);
    for (int c = 0; c < 3; c++) {
        const double size = sqrt(hers[0][c] * hers[0][c] + hers[1][c] * hers[1][c] + hers[2][c] * hers[2][c]);
        for (int i = 0; size > 0 && i < 3; i++) hers[i][c] /= size;
    }
    pe_imp_mm(hers, rig.back[part], r);
    return 1;
}

int pe_re_stage_part_angles(unsigned work, unsigned part, int16_t out[3]) {
    const unsigned actor = work == 1 ? PARTNER_POSE : work - 2;
    if (s_show && !work) {
        int16_t look[6];
        if (part && part != HUMAN_RIG_HEAD) return 0;
        player_look(look);
        memcpy(out, look + (part ? 3 : 0), 3 * sizeof *out);
        return 1;
    }
    if (!s_show || !work || (work >= 2 && actor >= PE_RE_ENEMIES_MAX) || part >= s_effect_pose[actor].bones ||
        (uint32_t)Psyz_VideoVSync(-1) - s_effect_pose[actor].drawn > 8) return 0;
    memcpy(out, s_effect_pose[actor].pose[part].angle, sizeof s_effect_pose[actor].pose[part].angle);
    return 1;
}

/* `v`, in the space of a posed part, turned into the room by the part and its body's turn */
static void turn_by_part(double v[3], const FieldBonePose *joint, double cs, double sn) {
    double local[3];
    for (int row = 0; row < 3; row++)
        local[row] = joint->r[row][0] * v[0] + joint->r[row][1] * v[1] + joint->r[row][2] * v[2];
    v[0] = cs * local[0] + sn * local[2], v[1] = local[1], v[2] = -sn * local[0] + cs * local[2];
}

void pe_re_stage_room_light(PeReRoomLight *out) { *out = s_room_light; }
int pe_re_stage_battle_place(const double host[3], double room[3]) {
    if (!s_backdrop.on) return -1;
    for (int i = 0; i < 3; i++) room[i] = s_backdrop.room[i] + (host[i] - s_backdrop.anchor[i]) * RE_UNITS_PER_PE_UNIT;
    return 0;
}
int pe_re_stage_battle_slide(double x, double z, double radius, double step[2]) {
    const double k = RE_UNITS_PER_PE_UNIT, host[3] = {x, 0, z}, dx = step[0] * k, dz = step[1] * k;
    double at[3];
    if ((!dx && !dz) || !s_battle_walk.on || pe_re_stage_battle_place(host, at)) return 0;
    double to[2] = {at[0], at[2]};
    pe_imp_re2_slide_enemy(&s_walk.collision, (unsigned)s_walk.floor, &to[0], &to[1], dx, dz, radius);
    const double left[2] = {to[0] - at[0], to[1] - at[2]};
    if (fabs(left[0] - dx) < 0.5 && fabs(left[1] - dz) < 0.5) return 0;
    step[0] = left[0] / k, step[1] = left[1] / k;
    return 1;
}
void pe_re_stage_battle_put(void) { s_battle_walk.put = 1; }
int pe_re_stage_battle_aya_part(unsigned part, double room[3]) {
    const FieldActor *aya = g_PlayerEntity;
    const int joint = pe_re_scd_human_joint(part);
    double at[3];
    if (!aya || joint < 0 || !aya_joint_room(joint, at)) return 0;
    const double feet[3] = {aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0};
    if (pe_re_stage_battle_place(feet, room)) return 0;
    room[0] += at[0] - s_walk.x, room[1] += at[1] - s_walk.y, room[2] += at[2] - s_walk.z;
    return 1;
}
/* Her part in the room, `up` over her feet as the battle's effects count it (pe_re_play_battle.c effect_place) */
int pe_re_stage_battle_player_part(unsigned part, double *x, double *z, double *up) {
    const FieldActor *aya = g_PlayerEntity;
    double at[3], feet[3];
    if (!aya || !x || !z || !up || !pe_re_stage_battle_aya_part(part, at) ||
        pe_re_stage_battle_place((const double[3]){aya->pos_x / 65536.0, aya->pos_y / 65536.0, aya->pos_z / 65536.0}, feet))
        return 0;
    *x = at[0], *z = at[2], *up = feet[1] - at[1];
    return 1;
}
double pe_re_stage_units_scale(void) { return s_scale; }
int pe_re_stage_trace_scene(void) { return s_trace_scene; }
int pe_re_stage_aya_joint_room(int joint, double out[3]) { return aya_joint_room(joint, out); }
double pe_re_stage_aya_neck_up(void) {
    double at[3];
    return aya_joint_room(pe_re_scd_human_joint(8), at) ? s_walk.y - at[1] : 765;   /* PLAYER.C: Neck_no 8 */
}
int pe_re_stage_pose_transform(unsigned actor, int is_partner, unsigned part,
                               double *x, double *y, double *z, double axis[2][3]) {
    const unsigned idx = is_partner ? PARTNER_POSE : actor;
    if ((!is_partner && actor >= PE_RE_ENEMIES_MAX) || part >= s_effect_pose[idx].bones) return 0;
    const FieldBonePose *joint = &s_effect_pose[idx].pose[part];
    double local[3];
    for (int row = 0; row < 3; row++)
        local[row] = joint->t[row] + joint->r[row][0] * *x + joint->r[row][1] * *y + joint->r[row][2] * *z;
    const double cs = s_effect_pose[idx].cs, sn = s_effect_pose[idx].sn;
    *x = s_effect_pose[idx].x + cs * local[0] + sn * local[2];
    *y = s_effect_pose[idx].y + local[1];
    *z = s_effect_pose[idx].z - sn * local[0] + cs * local[2];
    for (int k = 0; k < 2; k++) turn_by_part(axis[k], joint, cs, sn);
    return 1;
}

void pe_re_stage_battle_parts_off(unsigned slot) {
    if (slot < PE_RE_BODIES_MAX) s_effect_pose[slot].bones = 0;
}
void pe_re_stage_battle_part(unsigned slot, unsigned part, const double joint[3], double axis[3][3], double arm) {
    if (slot >= PE_RE_BODIES_MAX || part >= PE_IMP_MODEL_BONES_MAX || !s_backdrop.on || arm <= 0) return;
    const double k = RE_UNITS_PER_PE_UNIT;
    static const double as_is[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    s_effect_pose[slot].x = s_effect_pose[slot].y = s_effect_pose[slot].z = s_effect_pose[slot].sn = 0;
    s_effect_pose[slot].cs = 1;
    memcpy(s_effect_pose[slot].rm, as_is, sizeof as_is);
    s_effect_pose[slot].drawn = (uint32_t)Psyz_VideoVSync(-1);
    s_effect_pose[slot].bones = PE_IMP_MODEL_BONES_MAX;
    FieldBonePose *to = &s_effect_pose[slot].pose[part];
    for (int r = 0; r < 3; r++) {
        to->t[r] = s_backdrop.room[r] + (joint[r] - s_backdrop.anchor[r]) * k;
        for (int c = 0; c < 3; c++) to->r[r][c] = (axis[c][r] - joint[r]) / arm;
    }
}

/* Battle marks (docs/RE_PLAY_BATTLES.md): the chosen target, drawn only while it is off the picture, as
 * an arrow at the picture's edge toward it (D10); and a joining enemy's cue, over it, or at the edge
 * while it is out of the picture (D19). Positions are PE's (host units), taken into the room. */


/* A picture over the whole field (ReHost show_picture), in the room picture's place in texture memory. */
static struct {
    uint16_t pixels[PIC_W * PIC_H], saved[PIC_W * PIC_H];
    RenderTexturedQuad quads[2][2];
} *s_full;

int pe_re_stage_show_picture(const uint8_t *rgb24) {
    RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
    if (!rgb24) {
        if (!s_full) return 0;
        pe_re_hd_overlay_clear();
        DrawSync(0);
        if (s_original_picture || s_backdrop.on) picture_upload(&r, s_full->saved);
        else picture_give_back(&r, s_full->saved);
        DrawSync(0);
        free(s_full);
        s_full = NULL;
        return 0;
    }
    if (pe_re_stage_movie_active() || s_backdrop.on || pe_re_stage_card_active() || !s_show) return -1;
    if (!s_full) {
        if (!(s_full = calloc(1, sizeof *s_full))) return -1;
        DrawSync(0);
        StoreImage(&r, s_full->saved);
    }
    uint64_t h = 14695981039346656037u;
    for (int i = 0; i < PIC_W * PIC_H; i++, rgb24 += 3) {     /* bit 15 keeps black from being see-through */
        const uint16_t px = (uint16_t)(0x8000 | rgb24[0] >> 3 | (rgb24[1] >> 3) << 5 | (rgb24[2] >> 3) << 10);
        s_full->pixels[i] = px;
        h = (h ^ (px & 0xFFu)) * 1099511628211u;
        h = (h ^ (px >> 8)) * 1099511628211u;
    }
    pe_re_stage_upload_picture(s_full->pixels);
    char key[40];
    snprintf(key, sizeof key, "picture/%016llx", (unsigned long long)h);
    pe_re_hd_overlay(pe_re_stage_game(), key, s_full->pixels, PIC_W, PIC_H, VRAM_X, VRAM_Y);
    return 0;
}

static int on_background(void *ctx, void *user) {
    (void)user;
    PeHookFieldBackground *b = ctx;
    /* whatever is shown in the host room's place, a battle's picture too: none of the room's own lights over it. One off
     * the picture's side is no better: past 1023 its corners wrap, and it is a line right across */
    if ((s_full || s_door_scene || s_backdrop.on || s_show || pe_re_stage_movie_active()) && b->stage && b->ordering && b->slot >= 0 && b->slot <= 1)
        pe_re_host_sprites_drop(b->ordering, ROOM_BACKGROUND_OT + 1);
    if (s_full) {
        if (b->stage == 0 || b->slot < 0 || b->slot > 1 || !b->ordering) return 1;
        RenderTexturedQuad *q = s_full->quads[b->slot];
        picture_quad(&q[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
        picture_quad(&q[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
        pe_re_hd_begin(b->slot, 1);
        pe_re_hd_link(&((RenderNativeTag *)b->ordering)[0], b->slot, &q[0]);      /* in front of the whole field */
        pe_re_hd_link(&((RenderNativeTag *)b->ordering)[0], b->slot, &q[1]);
        return 1;
    }
    if (pe_re_stage_card_is_field() && pe_re_stage_card_frame(b)) return 1;            /* RE2's save screen in place of PE's */
    if (s_door_scene) {                                /* a door's scene in place of the room */
        if (b->stage == 0) return 1;
        if (b->slot < 0 || b->slot > 1 || !b->ordering) return 1;
        RenderNativeTag *ordering = b->ordering;
        link_fades(ordering, b->slot);                 /* the door script's */
        draw_door_scene(ordering, b->slot);
        return 1;
    }
    if (pe_re_stage_death_shown() && (s_backdrop.on || s_show)) {   /* the body, its killer and the words in the dark */
        if (b->stage == 0) return 1;
        if (b->slot < 0 || b->slot > 1 || !b->ordering) return 1;
        if (s_backdrop.on && (s_bystanders | s_onlookers) && s_placement_meshes) {
            prepare_field_texture();
            draw_placement_meshes((RenderNativeTag *)b->ordering, b->slot, 128);
        }
        if (s_backdrop.on) draw_grown((RenderNativeTag *)b->ordering, b->slot, 128);
        pe_re_stage_death_draw((RenderNativeTag *)b->ordering, b->slot, ROOM_BACKGROUND_OT);
        return 1;
    }
    if (s_backdrop.on) {                               /* a battle in front of the room's picture */
        if (b->stage == 0) return 1;
        if (b->slot < 0 || b->slot > 1 || !b->ordering) return 0;
        pe_re_stage_death_draw((RenderNativeTag *)b->ordering, b->slot, ROOM_BACKGROUND_OT);
        RenderTexturedQuad *quads = s_quads[b->slot];
        picture_quad(&quads[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
        picture_quad(&quads[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
        for (int k = 0; k < 2; k++) quads[k].color.bytes.r = quads[k].color.bytes.g = quads[k].color.bytes.b = 128;
        pe_re_hd_begin(b->slot, 1);                    /* the room picture's HD version, when a pack has it */
        pe_re_hd_link(&((RenderNativeTag *)b->ordering)[ROOM_BACKGROUND_OT], b->slot, &quads[0]);
        pe_re_hd_link(&((RenderNativeTag *)b->ordering)[ROOM_BACKGROUND_OT], b->slot, &quads[1]);
        draw_battle_shadow((RenderNativeTag *)b->ordering, b->slot);
        if (s_object_count > 0) draw_scene_objects((RenderNativeTag *)b->ordering, b->slot, 128);
        if ((s_bystanders | s_onlookers) && s_placement_meshes) {
            prepare_field_texture();
            draw_placement_meshes((RenderNativeTag *)b->ordering, b->slot, 128);
        }
        draw_grown((RenderNativeTag *)b->ordering, b->slot, 128);
        /* D8: the room's effects and its foreground in front of the battle, as in the field (the
         * effects and the enemy packs are both in texture memory, so neither overwrites the other) */
        pe_re_stage_effects_draw((RenderNativeTag *)b->ordering, b->slot, 128);
        if (s_foreground) shift_masks(b->slot, 0, 0, 0, 0);   /* a battle's picture doesn't shake or scroll */
        if (s_foreground)
            for (size_t i = 0; i < s_mask_count; i++) {
                if (s_masks[i].off[b->slot]) continue;
                RenderTexturedQuad *m = &s_masks[i].quad[b->slot];
                m->color.bytes.r = m->color.bytes.g = m->color.bytes.b = 128;
                pe_re_hd_link(&((RenderNativeTag *)b->ordering)[s_masks[i].depth], b->slot, m);
            }
        pe_re_stage_overlays_draw_clock((RenderNativeTag *)b->ordering, b->slot);
        pe_re_stage_overlays_draw_marks((RenderNativeTag *)b->ordering, b->slot);
        pe_re_stage_overlays_draw_bolts((RenderNativeTag *)b->ordering, b->slot);
        return 1;
    }
    if (!s_show && !pe_re_stage_movie_active()) {
        if (!s_host_blackout) return 0;
        if (b->stage == 0) return 1;                   /* skip host room tiles (e.g. Central Park) */
        if (b->slot < 0 || b->slot > 1 || !b->ordering) return 1;
        RenderNativeTag *ordering = b->ordering;
        BlackoutTile *t = &s_blackout_tile[b->slot];
        t->tag.length = 3;
        t->r = t->g = t->b = 0;
        t->code = 0x60;                                /* opaque solid black TILE */
        t->x0 = 0;
        t->y0 = 0;
        t->w = PIC_W;
        t->h = FIELD_H;
        t->tag.address = ordering[FIELD_UI_OT_LAST + 1].address;
        ordering[FIELD_UI_OT_LAST + 1].address = (uintptr_t)t;
        return 1;
    }
    if (b->stage == 0) return 1;                       /* skip the PE room's own tiles */
    if (b->slot < 0 || b->slot > 1 || !b->ordering) return 0;
    RenderNativeTag *ordering = b->ordering;
    RenderTexturedQuad *quads = s_quads[b->slot];
    if (pe_re_stage_movie_active()) {
        picture_quad(&quads[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
        picture_quad(&quads[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
        link_quad(&ordering[0], &quads[0]);
        link_quad(&ordering[0], &quads[1]);
        return 1;
    }
    const u8 shade = (u8)(s_shade < 0 ? 0 : s_shade > 128 ? 128 : s_shade);   /* the texture times shade / 128 */
    picture_quad(&quads[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
    picture_quad(&quads[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
    for (int k = 0; k < 2; k++) quads[k].color.bytes.r = quads[k].color.bytes.g = quads[k].color.bytes.b = shade;
    for (int k = 0; k < 2; k++) shift_quad(&quads[k], s_shake[0], s_shake[1]);
    pe_re_stage_overlays_draw_clock(ordering, b->slot);                      /* linked first: drawn last */
    link_fades(ordering, b->slot);
    /* HD pieces for the picture (including while scrolling; line moves still draw native) */
    pe_re_hd_set_scroll(s_scroll_rows);
    pe_re_hd_begin(b->slot, !s_lines_on);
    if (s_lines_on) {
        link_line_strips(ordering, b->slot, shade);
    } else {
        pe_re_hd_link(&ordering[ROOM_BACKGROUND_OT], b->slot, &quads[0]);
        pe_re_hd_link(&ordering[ROOM_BACKGROUND_OT], b->slot, &quads[1]);
    }
    memset(s_effect_pose, 0, sizeof s_effect_pose);
    if (s_shadow_count > 0 && !s_hold) draw_shadows(ordering, b->slot, shade, s_shadows, s_shadow_count);
    if (s_door_count > 0 && !s_hold) draw_door_models(ordering, b->slot, shade);
    if (s_object_count > 0 && !s_hold) draw_scene_objects(ordering, b->slot, shade);
    if ((s_placement_meshes || s_scene_count) && !s_hold) {
        prepare_field_texture();
        draw_placement_meshes(ordering, b->slot, shade);
    }
    if (s_part_fx_count > 0 && !s_hold) draw_part_fx(ordering, b->slot, shade);
    if (!s_hold) draw_grown(ordering, b->slot, shade);
    if (!s_hold) pe_re_stage_effects_draw(ordering, b->slot, shade);
    if ((s_placement_markers || s_placement_meshes) && !s_hold) draw_placement_markers(ordering, b->slot, shade);
    if (s_foreground) {
        shift_masks(b->slot, s_shake[0], s_shake[1], 1, s_scroll_rows);
        for (size_t i = 0; i < s_mask_count; i++) {
            if (s_masks[i].off[b->slot]) continue;
            RenderTexturedQuad *m = &s_masks[i].quad[b->slot];
            m->color.bytes.r = m->color.bytes.g = m->color.bytes.b = shade;
            pe_re_hd_link(&ordering[s_masks[i].depth], b->slot, m);
        }
    }
    pe_re_stage_death_draw(ordering, b->slot, ROOM_BACKGROUND_OT);
    if (s_curtain) {                                   /* the picture's texels at colour 0: black, Aya too */
        RenderTexturedQuad *c = s_curtain_quads[b->slot];
        picture_quad(&c[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
        picture_quad(&c[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
        for (int k = 0; k < 2; k++) {
            c[k].color.bytes.r = c[k].color.bytes.g = c[k].color.bytes.b = 0;
            link_quad(&ordering[FIELD_UI_OT_LAST + 1], &c[k]);
        }
    }
    return 1;
}

/* PE loaded another room of its own: its pages are already in VRAM, so just stop. */
static int on_scene(void *ctx, void *user) {
    (void)ctx, (void)user;
    pe_re_stage_card_close();
    s_door_scene = 0, s_scene_door_count = 0;
    pe_re_stage_movie_clear();
    backdrop_off(0);                                   /* a new room's pages and camera are coming */
    s_room_light.active = 0;
    s_room_light_saved = 0;                            /* PE's new room sets its own lightTint */
    clear_climb();
    s_shadow_count = 0;
    free_door_meshes();
    clear_player_clip();
    clear_aya_part();
    pe_re_stage_effects_clear();
    clear_field_texture();
    if (s_masks) DrawSync(0);
    free_masks();
    free(s_original_picture);
    s_original_picture = NULL;
    s_host_actor_size = 0;                             /* PE's new room sets hers */
    s_show = s_walk.active = 0;
    return 0;
}

void pe_re_stage_hide(void) {
    pe_re_stage_death_end(0);
    pe_re_stage_show_picture(NULL);
    s_door_scene = 0, s_scene_door_count = 0;
    pe_re_stage_movie_stop();
    clear_actor_banks();
    pe_re_stage_scene_controls(0, 0);
    s_shade = 128, s_curtain = s_hold = 0;
    memset(s_fade, 0, sizeof s_fade);
    s_shake[0] = s_shake[1] = 0;
    s_lines_on = 0;
    forget_scroll();
    free(s_scroll_pixels);
    s_scroll_pixels = NULL;
    s_shadow_count = 0;
    free_door_meshes();
    s_room_light.active = 0;
    restore_room_light();
    aya_pe_shadow(0);
    clear_climb();
    clear_player_clip();
    pe_re_stage_effects_clear();
    clear_field_texture();
    if (s_original_picture) {
        RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
        DrawSync(0);
        picture_give_back(&r, s_original_picture);
        DrawSync(0);
        free(s_original_picture);
        s_original_picture = NULL;
    }
    free_masks();
    pe_re_hd_clear();
    host_size_back();
    s_show = s_walk.active = 0;
}

int pe_re_stage_active(void) { return s_show && s_walk.active; }
void pe_re_stage_set_placement_markers(int on) { s_placement_markers = on; }
void pe_re_stage_set_placement_idle(int on) { s_placement_idle = on; }
void pe_re_stage_set_placement_meshes(int on) {
    if (s_placement_meshes == on) return;
    s_placement_meshes = on;
    clear_field_texture();
    load_field_meshes();
}
void pe_re_stage_set_room_light(const PeReRoomLight *light) {
    if (!light || !light->active) {
        s_room_light.active = 0;
        restore_room_light();
        return;
    }
    s_room_light = *light;
}

void pe_re_stage_set_door_models(const PeReDoorModelDraw *doors, int count) {
    if (!doors || count <= 0) {
        s_door_count = 0;
        return;
    }
    if (count > PE_RE_DOOR_MODELS) count = PE_RE_DOOR_MODELS;
    memcpy(s_doors, doors, (size_t)count * sizeof *doors);
    s_door_count = count;
    for (int d = 0; d < count; d++)
        if (doors[d].index < PE_RE_DOOR_MODELS && doors[d].asset[0]) load_door_mesh(doors[d].index, doors[d].asset);
}

void pe_re_stage_set_mirror(const PeReMirror *mirror) {
    s_mirror = mirror ? *mirror : (PeReMirror){0};
}

void pe_re_stage_set_part_fx(const PeRePartFx *fx, int count) {
    if (!fx || count <= 0) {
        s_part_fx_count = 0;
        return;
    }
    if (count > PE_RE_PART_FX_MAX) count = PE_RE_PART_FX_MAX;
    StagePartFx next[PE_RE_PART_FX_MAX];
    int next_count = 0;
    for (int i = 0; i < count; i++) {
        int found = -1;
        for (int j = 0; j < s_part_fx_count; j++)
            if (s_part_fx[j].seq == fx[i].seq) { found = j; break; }
        if (found >= 0 && fx[i].action != PE_RE_PART_PLACED && fx[i].action != PE_RE_PART_SCATTERED) {
            next[next_count++] = s_part_fx[found];
            continue;
        }
        const double yaw = fx[i].heading * FIELD_TURN_RADIANS;
        next[next_count++] = (StagePartFx){
            .seq = fx[i].seq, .slot = fx[i].slot, .kind = fx[i].kind,
            .part = fx[i].part, .action = fx[i].action,
            .rgb = {fx[i].rgb[0], fx[i].rgb[1], fx[i].rgb[2]},
            .x = fx[i].actor_x, .y = fx[i].actor_y - 900.0, .z = fx[i].actor_z,
            .vx = cos(yaw) * fx[i].speed, .vy = fx[i].vertical_speed, .vz = -sin(yaw) * fx[i].speed,
            .gravity = fx[i].gravity ? (double)fx[i].gravity : 18.0, .drag = fx[i].drag,
            .floor_y = fx[i].actor_y,
            .rot = {0.0, fx[i].actor_dir, 0.0},
            .spin = {fx[i].spin[0], fx[i].spin[1], fx[i].spin[2]}
        };
        if (fx[i].action == PE_RE_PART_PLACED || fx[i].action == PE_RE_PART_SCATTERED) {
            StagePartFx *p = &next[next_count - 1];
            p->x = fx[i].at[0], p->y = fx[i].at[1], p->z = fx[i].at[2], p->push = fx[i].push;
            for (int k = 0; k < 3; k++) p->rot[k] = fx[i].turn[k], p->spin[k] = 0;
        }
    }
    memcpy(s_part_fx, next, (size_t)next_count * sizeof *next);
    s_part_fx_count = next_count;
}

void pe_re_stage_set_shadows(const PeReActorShadow *shadows, int count) {
    if (!shadows || count <= 0) {
        s_shadow_count = 0;
        return;
    }
    if (count > PE_RE_LOOK_ACTORS) count = PE_RE_LOOK_ACTORS;
    memcpy(s_shadows, shadows, (size_t)count * sizeof *shadows);
    s_shadow_count = count;
}

void pe_re_stage_set_placements(const PeReEnemyPlacement *placements, int count) {
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    int changed = count != s_placement_count;
    for (int i = 0; i < count; i++) {
        const PeReEnemyPlacement *old = &s_placements[i], *next = &placements[i];
        if (i >= s_placement_count || old->slot != next->slot || old->kind != next->kind ||
            old->killed_flag != next->killed_flag) {
            changed = 1;
            s_field_sample[i].valid = 0;
            s_last_motion[i] = 0;
            continue;
        }
        if (show_placement_mesh(old) != show_placement_mesh(next)) changed = 1;
        if (old->x != next->x || old->z != next->z) s_last_motion[i] = now;
    }
    if (changed) memset(s_texture_failed, 0, sizeof s_texture_failed);
    s_placement_count = count;
    if (count) memcpy(s_placements, placements, (size_t)count * sizeof *placements);
    if (!count) s_scene_count = 0;
    if (changed || s_story != pe_re_story_version()) load_field_meshes();
}
void pe_re_stage_set_hidden_actors(uint32_t slots) { s_hidden_actors = slots; }
void pe_re_stage_set_scene_actors(const PeReSceneActor *actors, int count) {
    const int most = (int)(sizeof s_scene_actors / sizeof *s_scene_actors);
    if (count > most) count = most;
    int changed = count != s_scene_count;
    for (int i = 0; i < count && !changed; i++)
        changed = s_scene_actors[i].slot != actors[i].slot || s_scene_actors[i].kind != actors[i].kind;
    if (count) memcpy(s_scene_actors, actors, (size_t)count * sizeof *actors);
    s_scene_count = count;
    if (changed || s_story != pe_re_story_version()) {     /* or the packs did, with everybody standing still */
        memset(s_texture_failed, 0, sizeof s_texture_failed);
        load_field_meshes();
    }
}
void pe_re_stage_player(double *x, double *z, int *facing) { *x = s_walk.x, *z = s_walk.z, *facing = s_walk.yaw; }
int pe_re_stage_battle_facing(void) { return s_backdrop.on && g_PlayerEntity ? g_PlayerEntity->rot_y & 4095 : -1; }
int pe_re_stage_floor(void) { return s_walk.floor; }

/* Testing: stand at the foot of the room's next slope or stairs, just outside it. */
int pe_re_stage_to_ramp(void) {
    static unsigned s_next;
    for (unsigned k = 0; k < s_walk.collision.count; k++) {
        const unsigned i = (s_next + k) % s_walk.collision.count;
        const PeRe2Collider *c = &s_walk.collision.entries[i];
        if (c->shape != 11 && c->shape != 12) continue;
        double x = (c->x0 + c->x1) / 2.0, z = (c->z0 + c->z1) / 2.0;
        switch ((c->type >> 4) & 3) {                   /* the bottom end, a body's width outside */
        case 0: x = c->x0 - AYA_ROOM_RADIUS; break;
        case 1: x = c->x1 + AYA_ROOM_RADIUS; break;
        case 2: z = c->z0 - AYA_ROOM_RADIUS; break;
        default: z = c->z1 + AYA_ROOM_RADIUS; break;
        }
        uint32_t f = c->floors;
        int low = 0;
        if (c->shape == 12) for (; f && !(f & 1) && low < 31; low++, f >>= 1) {}
        else low = ((c->type >> 6) & 0x1F) - 1;
        s_walk.floor = low < 0 ? 0 : low;
        s_walk.y = -(double)s_walk.floor * PE_RE2_FLOOR_HEIGHT;
        pe_re_stage_place(x, z);
        s_next = i + 1;
        return 1;
    }
    return 0;
}
void pe_re_stage_face(int facing) { s_walk.yaw = facing & 4095; }
int pe_re_stage_blocked(double x, double z) { return blocked_here(x, z); }
const PeRe2RoomCollision *pe_re_stage_collision(void) { return &s_walk.collision; }
void pe_re_stage_collision_id(unsigned slot, unsigned id) {
    pe_imp_re2_collision_set_id(&s_walk.collision, slot, id);
    /* A scene can enable a collider around Aya after placing her. Let her walk out. */
    if (s_walk.active && (id & 0x8000) && blocked_here(s_walk.x, s_walk.z))
        s_walk.ghost = 1;
}
void pe_re_stage_place(double x, double z) {
    s_walk.x = x, s_walk.z = z;
    s_walk.ghost = blocked_here(x, z);
}
const char *pe_re_stage_store(void) { return s_store; }
void pe_re_stage_set_height(double y) { s_walk.y = y; }
void pe_re_stage_set_masks(int on) { s_foreground = on; }

void pe_re_stage_set_mask_groups(const uint8_t groups[16]) {
    if (!s_show || !memcmp(groups, s_mask_groups, sizeof s_mask_groups)) return;
    PeImpImageSet *set = NULL;
    char why[160];
    if (pe_imp_catalog_imageset(s_store, s_walk.room_id, &set, why, sizeof why)) return;
    PeImpRoomView view;
    if (!pe_imp_room_view(set, (uint32_t)s_view, &view)) {
        memcpy(s_mask_groups, groups, sizeof s_mask_groups);
        DrawSync(0);
        free_masks();
        build_masks(set, &view, &s_masks, &s_mask_count);
    }
    free(set);
}
void pe_re_stage_set_player_clip(const char *asset, unsigned move, unsigned player, unsigned frame, int loop,
                                 int reverse) {
    if (!asset || !*asset || !s_show || !s_walk.active) {
        s_player_clip.active = 0;
        return;
    }
    if (strcmp(s_player_clip.asset, asset) || s_player_clip.move != move || s_player_clip.player != player) {
        clear_player_clip();
        snprintf(s_player_clip.asset, sizeof s_player_clip.asset, "%s", asset);
        s_player_clip.move = move;
        s_player_clip.player = player;
        if (!retarget_re2_row(asset, move, player, 0, &s_player_clip.row, &s_player_clip.frames,
                               &s_player_clip.look)) {
            s_player_clip.failed = 1;
            return;
        }
        char game[16];
        const PeReGamePack *pack = pe_re_game_pack(room_game(game, sizeof game));
        PeReSceneHold hold = {0};
        s_player_clip.close_up = pack && pack->scene_touch && pack->scene_touch(asset, move, &hold) && hold.close_up;
    }
    if (s_player_clip.failed || !s_player_clip.row.b) {
        s_player_clip.active = 0;
        return;
    }
    s_player_clip.frame = frame;
    s_player_clip.loop = loop;
    s_player_clip.reverse = reverse;
    s_player_clip.active = 1;
}

void pe_re_stage_scene_controls(int locked, int move_mode) {
    /* The PE field banks already have Aya's standing, walking and running poses. */
    const int pose = !move_mode ? 21 : move_mode == 5 ? 23 : 22;
    const int reverse = move_mode == 7 || move_mode == 8;   /* Plc_dest's back steps (SPL_SCE.C Spl_sce07/08) */
    s_scene_frame = locked && s_scene_locked && pose == s_scene_pose && reverse == s_scene_reverse ? s_scene_frame + 1 : 0;
    s_scene_locked = locked;
    s_scene_pose = pose;
    s_scene_reverse = reverse;
    if (locked && (s_full || (pe_re_stage_movie_active() && !s_show))) g_FieldPadPressed = 0;   /* START would pause the field */
    else if (locked) g_FieldPadPressed &= ~0x80u;  /* the native Aya inventory shortcut */
}
void pe_re_stage_fade(int shade, int curtain, int hold) { s_shade = shade, s_curtain = curtain, s_hold = hold; }

void pe_re_stage_screen_shake(int dx, int dy) { s_shake[0] = dx, s_shake[1] = dy; }

/* Swap_Cbuff's two loads: screen lines 0 .. rows-1 from the scroll picture's last `rows` lines, the rest
 * from the picture's first 240 - rows. A colour of 0 is kept black and opaque, as in install_picture. */
void pe_re_stage_screen_scroll(int rows, const uint8_t *above) {
    rows = rows < 0 ? 0 : rows > PIC_H ? PIC_H : rows;
    if (!rows) above = NULL;
    if (!s_show || !s_picture || s_backdrop.on || pe_re_stage_movie_active()) return;
    if (rows == s_scroll_rows && above == s_scroll_above) return;
    RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
    if (rows && !s_scroll_pixels && !(s_scroll_pixels = malloc(PIC_W * PIC_H * sizeof *s_scroll_pixels))) return;
    if (rows) {
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < PIC_W; x++) {
                const uint8_t *p = above ? above + 2 * ((size_t)(PIC_H - rows + y) * PIC_W + x) : NULL;
                const uint16_t v = p ? (uint16_t)(p[0] | p[1] << 8) : 0;
                s_scroll_pixels[y * PIC_W + x] = v ? v : 0x8000;
            }
        memcpy(s_scroll_pixels + rows * PIC_W, s_picture, (size_t)(PIC_H - rows) * PIC_W * sizeof *s_scroll_pixels);
    }
    DrawSync(0);
    picture_upload(&r, rows ? s_scroll_pixels : s_picture);
    DrawSync(0);
    s_scroll_rows = rows, s_scroll_above = above;
}

void pe_re_stage_screen_lines(const int16_t *dx, const int16_t *dy) {
    s_lines_on = dx && dy;
    if (!s_lines_on) return;
    memcpy(s_line_dx, dx, sizeof s_line_dx);
    memcpy(s_line_dy, dy, sizeof s_line_dy);
}

/* The scripts' pad vibration on every open gamepad: the DualShock's small motor (on or off) as SDL's
 * high-frequency one, the large (0-255) as its low-frequency one. Each frame renews a short rumble, so
 * it stops by itself if frames stop coming; one 0, 0 call ends it at once. */
void pe_re_stage_rumble(int small, int large) {
    static int s_running;
    if (!small && !large && !s_running) return;
    s_running = small || large;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
        if (pad) SDL_RumbleGamepad(pad, (Uint16)(large * 257), small ? 0xC000 : 0, s_running ? 100 : 0);
    }
    SDL_free(ids);
}

void pe_re_stage_screen_fade(unsigned layer, int blend, uint8_t r, uint8_t g, uint8_t b) {
    if (layer >= 4) return;
    s_fade[layer].on = blend >= 0 && blend <= 3;
    s_fade[layer].blend = blend, s_fade[layer].r = r, s_fade[layer].g = g, s_fade[layer].b = b;
}
void pe_re_stage_set_size(int percent) { if (percent != s_size) s_size = percent, pe_re_scale(); }
/* The battle roster asks for its conversion before the backdrop is up. */
double pe_re_stage_scale(void) { return pe_re_battle_room_scale(RE_PERSON_HEIGHT, aya_height(), s_size, 1); }

void pe_re_stage_init(const char *mod_id, const char *store) {
    s_trace_scene = SDL_getenv("PE_TEST_RE_SCENE") != NULL;
    pe_re_ammo_register();                     /* RE2's ammo types, when "ammo_types" is up */
    s_store = store, s_scale = 3;
    pe_re_clips_reader(pe_re_ahead_moves);
    pe_re_enemy_sound_reader(pe_re_ahead_table);
    pe_re_story_files_check_with(field_texture_fits);
    memset(s_mask_groups, 0xff, sizeof s_mask_groups);
    pe_imp_mdec_set_table(MdecDiag_ExpandDecoderTable);
    pe_hook_add(PE_HOOK_HELP_TEXT, pe_re_stage_overlays_on_menu_bar, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_FIELD_BACKGROUND, on_background, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_FIELD_FOREGROUND, on_foreground, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_FIELD_CAMERA, on_camera, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_PAD_MAP, on_pad_map, NULL, PE_PRIORITY_EARLY, mod_id);
    pe_hook_add(PE_HOOK_FIELD_MOVE, on_move, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_ACTOR_RENDER, on_player_scene_render, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_SCENE_START, on_scene, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(pe_event_id(PE_EVENT_IMPORT_PUBLISHED), on_import_published, NULL, PE_PRIORITY_NORMAL, mod_id);
}

void pe_re_stage_shutdown(void) {
    pe_re_stage_death_end(0);
    pe_re_ahead_shutdown();
    pe_re_stage_show_picture(NULL);
    pe_re_stage_movie_stop();
    pe_re_stage_title_movie_stop();
    clear_actor_banks();
    s_show = s_walk.active = 0;
    s_gesture.is = NULL;
    free_model_slot(&s_thing_mesh);
    clear_climb();
    s_shadow_count = 0;
    free_door_meshes();
    pe_re_mirror_pe1_free(&s_aya_image);                 /* the mirror's images of her and what she holds */
    pe_re_mirror_pe1_free(&s_weapon_image);
    clear_player_clip();
    pe_re_stage_effects_clear();
    clear_field_texture();
    for (unsigned kind = 0; kind < FIELD_MESH_KINDS; kind++)
        if (s_field_mesh[kind].tried) free_field_mesh(kind);
    s_shapes = NULL, s_shape_count = 0;
    pe_re_shapes_clear();
    free_masks();
    free(s_original_picture);
    s_original_picture = NULL;
    backdrop_off(0);
    s_backdrop.armed = 0;
    pe_re_hd_clear();
    free(s_picture);
    s_picture = NULL;
    pe_re_stage_overlays_shutdown();
}

/* The backdrop's mapping: room = room_at_start + (host - anchor) * k, with the anchor where Aya
 * settled for the battle (backdrop_camera uses the same). */

const PeImpRoomLogic *pe_re_stage_battle_room(void) { return s_backdrop.on ? s_logic : NULL; }
int pe_re_stage_battle_point(int to_room, double x, double z, double *out_x, double *out_z) {
    const double k = RE_UNITS_PER_PE_UNIT;
    if (!s_backdrop.on || !(k > 0)) return -1;
    if (to_room) {
        *out_x = s_backdrop.room[0] + (x - s_backdrop.anchor[0]) * k;
        *out_z = s_backdrop.room[2] + (z - s_backdrop.anchor[2]) * k;
    } else {
        *out_x = s_backdrop.anchor[0] + (x - s_backdrop.room[0]) / k;
        *out_z = s_backdrop.anchor[2] + (z - s_backdrop.room[2]) / k;
    }
    return 0;
}
