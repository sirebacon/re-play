#ifndef PE_RE_SHAPE_RE2_H
#define PE_RE_SHAPE_RE2_H
/* RE2's bodies that change shape: how G's forms move theirs (EM30.C, EM34.C, EM36.C), a frame at a time, and
 * how the shapes lie in an enemy's file (SABUN.C). Numbers are the game's; the code is RE-Play's. */
#include "pe_re_shape.h"

/* What a motion asks of its caller: the game's random byte, and a blood burst at `ofs` from the middle of a
 * part (Esp_call's bits and direction). Either may be NULL: no chance, no blood. */
typedef struct {
    void *ctx;
    unsigned (*rnd)(void *ctx);
    void (*burst)(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]);
    void (*cry)(void *ctx, int sound);             /* its own sound n (Snd_se_enem); NULL: none */
} PeReShapeHost;

typedef struct {
    uint8_t iki;                                   /* the breath: a place in a 64-frame wave */
    uint8_t mouth;                                 /* the jaws move by themselves (mode, step and what follows) */
    uint8_t mode, step, lead, other;
    int8_t sign, turned;
    int16_t t0, t1, t3;
    int16_t m0, m1;
    int16_t t2;
    int16_t facing;                                /* which way it faces (Cdir_y), for its blood; the caller keeps it */
    int16_t neck;                                  /* how far its neck has turned from its clip (its part's Free[0]) */
    struct { uint8_t timer, seq, place; } talk;    /* Birkin's mouth (K_timer, K_seq, K_zan) */
    uint8_t looks_still;                           /* its eyes go to the places they were given and stay */
    PeReDrift look[PE_RE_SHAPE_SLIDES][2];         /* its eyes, down (v) and across (u) */
    PeReRamp ramp;                                 /* a part it grows and draws back (a licker's tongue) */
    struct {                                       /* a body going down as it dies */
        int16_t frame;                             /* frames of it so far */
        uint8_t wait;                              /* frames before its next heave */
        int8_t at;                                 /* the heave's step, -1 none */
        uint8_t over;
    } swell;
} PeReShapeMotion;

/* Whether an enemy's body changes shape in RE-Play: its shapes are worth reading. */
int pe_re2_shape_kind(unsigned kind);

/* G's first form (EM30.C). Before it changes (Em30_init, Type 0): still a man, and a little smaller. */
void pe_re2_shape_g1_before(PeReShape *s, PeReShapeMotion *m);
/* A frame of its change (Em30_mv09): the step (Routine_2) and move frame the frame began with, the move frame
 * it ended with, the step's countdown after it, and where it faces. */
void pe_re2_shape_g1_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int frame,
                            int frame_after, int left, int dir);

/* G's first form in a fight (Type changed): its eye (part 4) slides within -17..20 texels; a hit opens its lid
 * (block 1) wide and shuts it, dying it flutters on (Em30_core_mv01, mv02), with pe_re2_shape_g2_hurt and
 * pe_re2_shape_g2_dies, which work the same for it. */
void pe_re2_shape_g1(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g1_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);

/* G's fourth form (EM34.C): upright, and on all fours (Em34_Init, Types 0 and 3), where its old head is the
 * neck its new one is on: the skin of that bends only then (Em34_after). */
void pe_re2_shape_g4_upright(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g4_beast(PeReShape *s, PeReShapeMotion *m);
/* A frame of its change (Em34_mv00), from the step it began with: `left` the countdown before the frame,
 * `frame_after` the move's frame after it. Then its jaws (Em34_kuchi_move), as after every frame of its. */
void pe_re2_shape_g4_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int left, int frame_after);
void pe_re2_shape_g4_mouth(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);
/* Its neck (part 26) each frame after its jaws (Em34_kubi): it turns after her 16 a frame, no further than 0xE4 from
 * its body, and on all fours it drops as its jaws part. `clip` is the clip's own yaw of that part, `her` which way she
 * is from it less its body's. In its change and its death it only looks ahead (NECK_FLG_LOCK_BODY_YAW); while it has
 * her it doesn't turn (NECK_FLG_DISABLE: RE2 then uses a turn it never set, so here it stays as it was). */
enum { PE_RE2_NECK_FOLLOWS, PE_RE2_NECK_AHEAD, PE_RE2_NECK_STAYS };
enum { PE_RE2_G4_NECK = 26 };
void pe_re2_shape_g4_neck(PeReShape *s, PeReShapeMotion *m, int how, int her, int clip);
/* The same in a room's scene (its part: nod.part): locked `ahead`, or after her where she is known (`her`, NULL: it stays) */
void pe_re2_shape_g4_looks(PeReShape *s, PeReShapeMotion *m, int ahead, const int *her, int clip);
/* Its fight takes the turn the room last drew it with (`room`, NULL or another body's: none) */
void pe_re2_shape_g4_neck_from(PeReShape *s, PeReShapeMotion *m, const PeReShape *room);
void pe_re2_shape_g4_rest(PeReShapeMotion *m);     /* the change is over: the jaws close and then breathe */
/* Its three eyes, on parts 16, 5 and 10, each frame: `frame` its move's frame (Move_cnt), `dead` once its death
 * has played (they go to set places and stay). */
void pe_re2_shape_g4_eyes(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame, int dead);

/* Its death on all fours (Em34_die00): a frame of the fall (move 0x11, on its frame `frame`), blood from its head
 * and its old head, its head starting to swell and its body to drop (root_y); then a frame of its body shrinking as its head swells in heaves, 1 once it has swollen whole.
 * Its eyes then go to where they stay: pe_re2_shape_g4_still, 1 once they are there. */
void pe_re2_shape_g4_falls(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame);
int pe_re2_shape_g4_swells(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);
int pe_re2_shape_g4_still(const PeReShapeMotion *m);

/* Both lickers (EM22.C, EM24.C): the tongue (part 22) isn't drawn until it lashes out. It starts as the tongue
 * attack (move 7) does; a frame of it after each of the licker's own, 1 while it is out (Em2x_tongue_move). */
enum { PE_RE2_LICKER_TONGUE = 22 };
void pe_re2_shape_licker(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_licker_tongue(PeReShapeMotion *m);
int pe_re2_shape_licker_step(PeReShape *s, PeReShapeMotion *m);

/* Adult G (EM28.C): its body breathes (part 1's first shape, by a 64-frame breath) and its eye looks about,
 * somewhere new each time its move makes a sound (`sounded`), within 3 texels down and 15 across. `data` gives
 * the first shape's weight as the file has it, which the breath takes from. A frame of each. */
void pe_re2_shape_adult_g(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_adult_g_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, const PeReShapes *data,
                               int sounded);

/* Its growth as the player watches (Em28_mv08): _before is Em28_Init's body, curled into its back with next to no
 * limbs. A frame of _grows, once its step has moved t0 on; _grown as it is over; and _grew after every frame. It
 * looks somewhere new with _glances. */
void pe_re2_shape_adult_g_before(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_adult_g_grows(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);
void pe_re2_shape_adult_g_grown(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_adult_g_grew(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);
void pe_re2_shape_adult_g_glances(PeReShapeMotion *m, const PeReShapeHost *h);
void pe_re2_shape_adult_g_looks_ahead(PeReShapeMotion *m);

/* Its death (Em28_die00): it looks about anew every 16 frames of its fall (`frame`, move 7). Then a frame of its
 * body sinking into itself while its back swells in heaves and darkens, bleeding (`frame`, its move's): 1 once
 * only its back is left. That goes on heaving (500 frames in RE2): _wobbles, 1 once its eye has come to rest. */
void pe_re2_shape_adult_g_falls(PeReShapeMotion *m, const PeReShapeHost *h, int frame);
int pe_re2_shape_adult_g_swells(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int frame);
int pe_re2_shape_adult_g_wobbles(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);

/* G's second form (EM31.C). It breathes only once its roar (move 7) has filled its body out: each frame of the
 * roar, by the move's frame. Then its arm trembles and its eye looks about. A hit makes its eye open wide and
 * shut (Em31_core_mv01); dying, it flutters (mv02), and once its death has played it is still (dead). Its eye
 * slides within -17..20 texels. */
void pe_re2_shape_g2(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g2_roar(PeReShape *s, PeReShapeMotion *m, const PeReShapes *data, int frame);
void pe_re2_shape_g2_hurt(PeReShapeMotion *m);
void pe_re2_shape_g2_dies(PeReShapeMotion *m);
void pe_re2_shape_g2_dead(PeReShapeMotion *m);
void pe_re2_shape_g2_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);

/* G's third form (EM33.C). Its heart (part 2) beats while `beats` (not in its entrance), twenty frames
 * filling and six emptying. Its eye (part 11) looks up and down and across toward Aya (`aya_side`, which
 * side of its facing she is); a hit makes it blink (Em33_Mv_core20); twitch on, while it kills her, makes it
 * jump about (core10). Its eye slides within -17..20 texels. */
void pe_re2_shape_g3(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g3_hurt(PeReShapeMotion *m);
void pe_re2_shape_g3_twitch(PeReShapeMotion *m, int on);
void pe_re2_shape_g3_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int beats, int aya_side);

/* Its entrance (Em33_Mv_tojo20): curled up small it strains at its folded arm and claw, which then open, its eye next,
 * then the rest while it swells past its size and settles, and last the tips of its claws grow. A frame of a step: 1
 * when the body has the step over; the move ends the others. */
enum { PE_RE2_G3_STRAINS = 1, PE_RE2_G3_CLAW_OPENS, PE_RE2_G3_ARM_OPENS, PE_RE2_G3_EYE_OPENS, PE_RE2_G3_OPENS,
       PE_RE2_G3_ARMS_OPEN, PE_RE2_G3_SWELLS, PE_RE2_G3_SETTLES, PE_RE2_G3_TIPS_GROW };
void pe_re2_shape_g3_curled(PeReShape *s, PeReShapeMotion *m);
int pe_re2_shape_g3_unfolds(PeReShape *s, PeReShapeMotion *m, int step);
void pe_re2_shape_g3_unfolded(PeReShape *s, PeReShapeMotion *m);

/* The Super Tyrant (EM2B.C): its heart beats in its chest (part 5) while it lives, a frame at a time. */
void pe_re2_shape_tyrant(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_tyrant_step(PeReShape *s, PeReShapeMotion *m);

/* G's last form (EM36.C): its mouth, which sways (Em37_K_mv00) until it bites (Em37_K_mv01). */
void pe_re2_shape_g5(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g5_bite(PeReShapeMotion *m);
enum { PE_RE2_G5_SWAYS, PE_RE2_G5_REARS, PE_RE2_G5_REACHES, PE_RE2_G5_SHAKES, PE_RE2_G5_DRAWS_BACK, PE_RE2_G5_IN_SCENE };
/* Its mouth as its scenes have it (Kuchi_r0): coming in (Em37_K_mv03: a wider sway, then a slow chew, over and
 * over), chewing what it took (mv04), dying (mv05: it shuts hard, gasps for 300 frames, gapes and falls shut).
 * PE_RE2_G5_MOUTH_SWAYS puts it back to its sway. */
enum { PE_RE2_G5_MOUTH_SWAYS, PE_RE2_G5_MOUTH_ENTERS = 3, PE_RE2_G5_MOUTH_CHEWS, PE_RE2_G5_MOUTH_DIES };
void pe_re2_shape_g5_mouth(PeReShapeMotion *m, int mode);
/* A frame of it; `near`: the player is within 3000 of the mouth, which then draws back faster. What it does
 * after the frame (PE_RE2_G5_*; PE_RE2_G5_IN_SCENE while a scene's mouth has it). It can hurt while it reaches.
 * `h` gives its chances, its cries and its blood. */
int pe_re2_shape_g5_step(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int near);
/* Its two eyes (Em36_core_me_mv): each looks somewhere new every 16 frames (eye 1 eight frames after eye 0),
 * unless they are held, and slides its picture up to 15 texels each way; `frame` is its Move_cnt. Holding them
 * sends them back to where they were drawn. */
void pe_re2_shape_g5_eyes(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, unsigned frame);
void pe_re2_shape_g5_hold_eyes(PeReShapeMotion *m);
/* How far its mouth lifts with its body as it comes in (mv02): from how far its root has gone down (+) or up (-)
 * since its first frame, in its own units */
int16_t pe_re2_shape_g5_rise(int root_dy);
/* The blood of its death (Em36_die00): a burst from each part as it starts, then one running along its body for
 * 48 frames of its first throes (`frame`, move 6), and again from the 60th. And, going still and sinking, a frame
 * of its body and mouth darkening, every other one. */
void pe_re2_shape_g5_bleeds(PeReShapeMotion *m, const PeReShapeHost *h, int frame);
void pe_re2_shape_g5_darkens(PeReShape *s, PeReShapeMotion *m);
/* A frame of its mouth sinking as it dies (die00); 1 once it has sunk all the way. Its mouth keeps its place
 * while its body goes down by pe_re2_shape_g5_sunk, in its own units, which the caller does. */
int pe_re2_shape_g5_sink(PeReShape *s);
int pe_re2_shape_g5_sunk(const PeReShape *s);

/* The points of one part of the model whose mesh starts at `mesh`, as its file numbers them: how many, or -1.
 * The caller frees them. */
int pe_re2_mesh_points(const uint8_t *b, uint32_t size, uint32_t mesh, unsigned part, int16_t (**out)[3]);
/* The key shapes in an enemy's file: section 0 at `at` (SABUN.C), `len` bytes, beside its mesh (MD1) at `mesh`,
 * both in `b`. 0, or -1 when there are none or they don't read; `out` is then empty. */
int pe_re2_shapes_parse(const uint8_t *b, uint32_t size, uint32_t at, uint32_t len, uint32_t mesh, uint32_t bones,
                        PeReShapes *out);
/* The faces whose picture slides on a kind's body (its eyes), from its mesh (MD1) at `mesh` in `b`, into `out`:
 * how many (0: none, or they don't read; then there are none). */
/* Every eye in the table fits its lists (a list longer than its array is cut short by the compiler). */
int pe_re2_shape_slide_sets_ok(void);
unsigned pe_re2_shape_slides(unsigned kind, const uint8_t *b, uint32_t size, uint32_t mesh, PeReShapes *out);
#endif
