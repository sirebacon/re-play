/* Internal shared constants and helpers for RE-Play's PE1 stage renderer (host-pe1).
 * Submodules (pe_re_stage_movie.c, pe_re_stage_card_re2.c) link into pe_re_stage.c through here. */
#pragma once

#include <stdint.h>
#include "pe1/psyq_gpu.h"
#include "pe1/render_packets.h"
#include "pe_hooks.h"
#include "pe_imp.h"
#include "pe_imp_pe.h"

#define PE_STAGE_VRAM_X 320
#define PE_STAGE_VRAM_Y 256
#define PE_STAGE_PIC_W 320
#define PE_STAGE_PIC_H 240
#define PE_STAGE_FIELD_H 224
#define PE_STAGE_PIC_TOP ((PE_STAGE_PIC_H - PE_STAGE_FIELD_H) / 2)
#define PE_STAGE_PIC_SPLIT (PE_STAGE_PIC_W / 2)

typedef struct {
    RenderNativeTag tag;
    u8 r, g, b, code;
    s16 x0, y0;
    s16 w, h;
} StageFlatTile;

/* Stage state accessors provided by pe_re_stage.c */
const char *pe_re_stage_store_path(void);
const char *pe_re_stage_room_id(void);
int pe_re_stage_is_shown(void);
int pe_re_stage_is_backdrop_on(void);
double pe_re_stage_backdrop_room_y(void);
double pe_re_stage_camera_distance(void);
void pe_re_stage_camera_view_point(const double point[3], double view[3]);
uint16_t *pe_re_stage_room_picture(void);
uint16_t *pe_re_stage_orig_picture(void);
void pe_re_stage_forget_scroll(void);
void pe_re_stage_picture_upload(RECT *r, void *pixels);
void pe_re_stage_picture_give_back(RECT *r, void *pixels);
void pe_re_stage_picture_quad(RenderTexturedQuad *q, int x0, int y0, int x1, int y1);
void pe_re_stage_link_quad(RenderNativeTag *entry, RenderTexturedQuad *quad);
int pe_re_stage_project_point(double x, double y, double z, double screen[3]);
void pe_re_stage_link_field_tri(RenderNativeTag *entry, RenderColorTrianglePacket *packet);
double pe_re_stage_units_scale(void);
int pe_re_stage_trace_scene(void);
int pe_re_stage_aya_joint_room(int joint, double out[3]);
int pe_re_stage_pose_transform(unsigned actor, int is_partner, unsigned part,
                               double *x, double *y, double *z, double axis[2][3]);

/* Death scene submodule (pe_re_stage_death.c): 1 while its camera is on (the room's picture is gone); its lights then,
 * else NULL; its fades, words and black ground into the drawing lists */
int pe_re_stage_death_shown(void);
const struct PeReRoomLight *pe_re_stage_death_light(void);
void pe_re_stage_death_draw(RenderNativeTag *ordering, int slot, int background);
/* A camera in place of the room's (room units); NULL: the room's again */
void pe_re_stage_look(const int32_t eye[3], const int32_t look[3], int distance);

/* Room effects submodule (pe_re_stage_effects.c) */
void pe_re_stage_effects_clear(void);
void pe_re_stage_effects_draw(RenderNativeTag *ordering, int slot, unsigned shade);

/* Overlays submodule (pe_re_stage_overlays.c) */
void pe_re_stage_overlays_clear_marks(void);
void pe_re_stage_overlays_shutdown(void);
void pe_re_stage_overlays_draw_marks(RenderNativeTag *ordering, int slot);
void pe_re_stage_overlays_draw_bolts(RenderNativeTag *ordering, int slot);
void pe_re_stage_overlays_draw_clock(RenderNativeTag *ordering, int slot);
int pe_re_stage_overlays_on_menu_bar(void *ctx, void *user);

/* Animation retargeting submodule (pe_re_stage_retarget.c) */
#include "pe_re_neck_turn.h"
int pe_re_stage_retarget_row(const char *store, const char *game, double scale,
                             const char *asset, unsigned move_index, unsigned player,
                             unsigned expected_frames,
                             const char *stands_as,      /* whose standing pose is matched to hers; NULL: the asset's own */
                             PeImpBuf *out_row, unsigned *out_frames,
                             int16_t (**out_look)[6]);   /* or NULL: each frame's own turn of root and head; free it */
/* The other way about: how the body of `player`, one of the source's people, follows her as she is posed. She stands as
 * frame 0 of `stands` does. */
typedef struct PeReStandIn {
    int bones, root;                          /* the source's bones; her part that bears the root's height */
    int part[PE_IMP_MODEL_BONES_MAX];         /* her part for each bone, -1: it goes with its parent */
    double back[PE_IMP_MODEL_BONES_MAX][3][3];   /* from that part's turn to the bone's */
    double up, idle_up;                       /* the root's height as each of them stands, in their own units */
} PeReStandIn;
struct RenderAnimationDataHeader;
int pe_re_stage_stand_in(const char *store, const char *game, double scale, unsigned player,
                         struct RenderAnimationDataHeader *stands, PeReStandIn *out);

/* Movie submodule (pe_re_stage_movie.c) */
int pe_re_stage_movie_active(void);
void pe_re_stage_movie_clear(void);
void pe_re_stage_upload_picture(uint16_t *pixels);

/* Save card screen submodule (pe_re_stage_card_re2.c) */
int pe_re_stage_card_active(void);
int pe_re_stage_card_is_field(void);
int pe_re_stage_card_frame(PeHookFieldBackground *b);
void pe_re_stage_card_close(void);
int pe_re_stage_card_font(int col, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h);
