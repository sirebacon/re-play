/* RE2's G, last form: its mouth, eyes and scenes. See pe_enemy_face_re2.h. RE-Play's own code, written
 * to the behaviour of EM36.C (a reference only). */
#include "pe_enemy_face_re2.h"

#include <string.h>

#define W_OPEN (g->w[PE_G5_OPEN])
#define W_REACH (g->w[PE_G5_REACH])

/* its idle swing (Em37_K_mv00) and the entrance's (mv03: opens further, closes past shut) */
static const PeSwing k_idle = {{6, 162, 8000}, {8, 192, -548}};
static const PeSwing k_enter = {{6, 162, 8500}, {8, 192, -1048}};
/* the eyes: each axis up to 15 texels off, a push that turns keeps two thirds of its speed, settles
 * on its place below 3 */
static const PeWander k_eye = {-15, 15, 3, 2, 3};

/* the entrance mouth's slow chew once it has closed (Em37_K_mv03_tbl): open = 8000 - v * 24 */
static const short k_enter_chew[] = {
    -15, -30, -50, -70, -60, -30, 0,   31,  64,  99,  136, 175, 215, 257, 301, 341, 384, 414, 440, 460, 467, 473,
    478, 482, 478, 490, 483, 497, 488, 503, 492, 506, 493, 508, 493, 509, 494, 511, 496, 512, 497, 511, 497, 511,
    496, 510, 495, 510, 495, 509, 494, 508, 493, 507, 492, 506, 491, 505, 490, 504, 489, 503, 488, 502, 487, 500,
    485, 473, 461, 449, 437, 425, 410, 400, 390, 380, 370, 358, 344, 330, 315, 300, 285, 270, 256, 240, 222, 202,
    183, 168, 150, 135, 110, 95,  80,  65,  50,  38,  20,  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0};
_Static_assert(sizeof k_enter_chew / sizeof *k_enter_chew == 110, "the entrance chew is 110 frames");

static int draw(const PeG5FaceIn *in) { return in->rnd ? in->rnd(in->user) & 0xFF : 0; }

void pe_g5_face_begin(PeG5Face *g) {
    memset(g, 0, sizeof *g);
    g->reach = PE_G5_REACH_MIN;
    pe_g5_mouth_set(g, PE_G5_MOUTH_IDLE);
}

void pe_g5_mouth_set(PeG5Face *g, int mode) {
    g->mode = mode, g->step = 0;
}

static void halve_reach(PeG5Face *g) {
    if (W_REACH) W_REACH >>= 1;
}

/* idle (mv00) and the entrance (mv03): the swing */
static void swing(PeG5Face *g, const PeSwing *s, const PeG5FaceIn *in) {
    if (g->step == 0) {
        g->step = 1, g->t0 = (draw(in) & 0x1F) + (s == &k_idle ? 180 : 30);
        pe_swing_begin(s, &g->swing);
    }
    if (!g->swing.down) halve_reach(g);   /* (on its way up only, as RE2) */
    W_OPEN = pe_swing_step(s, &g->swing, W_OPEN);
}

static void idle(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out) {
    swing(g, &k_idle, in);
    if (in->may_bite && !g->rest) pe_g5_mouth_set(g, PE_G5_MOUTH_BITE), out->bit = 1;
}

static void enter(PeG5Face *g, const PeG5FaceIn *in) {
    if (g->step == 7) {   /* the slow chew, over and over */
        W_OPEN = 8000 - k_enter_chew[g->t3] * 24;
        if (++g->t3 == 110) g->t3 = 0;
        return;
    }
    swing(g, &k_enter, in);
    if (g->swing.down && W_OPEN > 0 && W_OPEN < 2048) g->step = 7, g->t3 = 0;
    if (g->t0) g->t0--;
}

/* the bite (mv01): it opens wide, the mouth shoots out, lands, quivers, draws back */
static void bite(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out) {
    switch (g->step) {
    case 0:
        g->step = 1, g->t0 = g->t1 = g->t2 = 0;
        /* fall through */
    case 1:
        halve_reach(g);
        W_OPEN -= g->t0;
        if (W_OPEN < -4048) g->step = 2;
        W_REACH += g->t0 >> 1;
        g->t0 += 32;
        break;
    case 2:
        W_OPEN += g->t0;
        if (W_OPEN > 0) W_OPEN = 0;
        W_REACH += g->t0;
        if (W_REACH > 5572) g->step = 3, g->t2 = 15, out->sound = 6;
        out->forward = g->t0 >> 3;
        if ((g->t0 >> 3) > 10) out->quake = 1;
        g->reach += 500;
        if (g->reach > PE_G5_REACH_MAX) g->reach = PE_G5_REACH_MAX;
        if (in->aya_at_mouth && !g->hit_frames) {
            out->bite_lands = 1, g->hit_frames = 10;
            if (out->sound < 0) out->sound = 14;
        }
        g->t0 += 256;
        break;
    case 3:
        if (g->t2-- == 0) g->step = 4;
        W_REACH += 64 - ((g->t2 & 1) << 8);
        break;
    case 4:
        W_REACH -= 64;
        if (in->aya_by_mouth) W_REACH -= 32;
        if (W_REACH < 0) {
            W_REACH = 0;
            pe_g5_mouth_set(g, PE_G5_MOUTH_IDLE);
            g->rest = 5;
        }
        g->reach -= 15;
        if (g->reach < PE_G5_REACH_MIN) g->reach = PE_G5_REACH_MIN;
        break;
    }
    if (g->hit_frames) g->hit_frames--, out->bleed = 1;
}

/* chewing what it took (mv04) */
static void chew(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out) {
    switch (g->step) {
    case 0:
        g->step = 1, g->t0 = g->t1 = g->t2 = 0;
        /* fall through */
    case 1:
        if (W_REACH) W_REACH >>= 1, g->t0 = 1024;
        W_OPEN -= g->t0;
        if (W_OPEN < -4048) g->step = 2;
        g->t0 += 32;
        break;
    case 2:
        W_OPEN += g->t0;
        if (W_OPEN > 10000) {
            g->step = 3, g->t1 = (draw(in) & 0x3F) + 64, g->t0 = 0;
            g->t2 = draw(in) + (draw(in) << 1) + (draw(in) << 2) + (draw(in) << 3) + (draw(in) << 4);
            out->sound = (draw(in) & 1) ? 6 : 14, out->bleed = 1;
        }
        break;
    case 3:
        W_OPEN -= g->t0;
        if (W_OPEN < g->t2) g->step = 2, g->t0 = (draw(in) << 2) + 2048;
        g->t0 += g->t1;
        break;
    }
}

/* the dying mouth (mv05): shuts hard, gasps for 300 frames, gapes, falls shut */
static void dying(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out) {
    switch (g->step) {
    case 0:
        g->step = 1, g->t0 = g->t1 = g->t2 = 0;
        /* fall through */
    case 1:
        halve_reach(g);
        W_OPEN -= g->t0;
        if (W_OPEN < -4048) g->step = 2;
        g->t0 += 32;
        break;
    case 2:
        W_OPEN += 32 + (draw(in) << 2) * (1 - ((g->t2 & 1) << 1));
        if (W_OPEN > 8000) W_OPEN = 8000;
        if (W_OPEN < -5000) W_OPEN = -5000;
        if (++g->t2 > 300) g->step = 3;
        if (g->t2 & 1) out->bleed = 1;
        break;
    case 3:
        W_OPEN += 64;
        if (W_OPEN > 12000) g->step = 4;
        break;
    case 4:
        W_OPEN -= 128;
        if (W_OPEN < 0) g->step = 5;
        break;
    }
}

void pe_g5_face_step(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out, PeFace *face) {
    memset(out, 0, sizeof *out);
    out->sound = -1;
    if (g->rest) g->rest--;
    if (!g->eyes_still) {
        if (!(in->frame & 15)) pe_wander_target(&g->eye[0], 15 - draw(in) % 30, 15 - draw(in) % 30);
        if ((in->frame & 15) == 7) pe_wander_target(&g->eye[1], 15 - draw(in) % 30, 15 - draw(in) % 30);
    }
    for (int e = 0; e < PE_G5_EYES; e++) pe_wander_step(&k_eye, &g->eye[e]);
    switch (g->mode) {
    case PE_G5_MOUTH_IDLE: idle(g, in, out); break;
    case PE_G5_MOUTH_BITE: bite(g, in, out); break;
    case PE_G5_MOUTH_ENTER: enter(g, in); break;
    case PE_G5_MOUTH_CHEW: chew(g, in, out); break;
    case PE_G5_MOUTH_DYING: dying(g, in, out); break;
    }
    if (!face) return;
    for (int t = 0; t < 4; t++) face->weight[t] = g->w[t];
    for (int e = 0; e < PE_G5_EYES; e++) face->shift[e][0] = pe_g5_eye_du(g, e), face->shift[e][1] = pe_g5_eye_dv(g, e);
}

/* RE2's Tate is the eye's v and Yoko its u */
int pe_g5_eye_du(const PeG5Face *g, int eye) { return eye >= 0 && eye < PE_G5_EYES ? g->eye[eye].at[1] : 0; }
int pe_g5_eye_dv(const PeG5Face *g, int eye) { return eye >= 0 && eye < PE_G5_EYES ? g->eye[eye].at[0] : 0; }

int pe_g5_rise_weight(int root_up) { return (int)(((long long)root_up * 8830) >> 12); }

int pe_g5_sink_step(int *weight) {
    const int w = *weight;
    *weight += w > 0xC00 ? 4 : w > 0x800 ? 8 : w > 0x400 ? 12 : 16;
    return *weight > 0x1000;
}

/* ---- scenes ---- */
#define ROLE_IDLE PE_STAGE_ROLE(0)
#define ROLE_WALK PE_STAGE_ROLE(1)
#define ROLE_HURT PE_STAGE_ROLE(2)
#define ROLE_DIE PE_STAGE_ROLE(3)
#define SOUND(f, n) {(f), PE_CUE_SOUND, (n)}
#define MOUTH(f, m) {(f), PE_CUE_MOUTH, (m)}

/* mv02: holds its slide's first frame while its tentacles come out (90 frames), slides in, rises (90),
 * lunges (110), advances, settles, looks about (110), flails, then turns to the fight (61) */
const PeStage pe_g5_entrance[] = {
    {.role = ROLE_WALK, .hold = 1, .frames = 90, .mark = PE_G5_MARK_FLAT,
     .cue = {MOUTH(0, PE_G5_MOUTH_ENTER), SOUND(0, 10), SOUND(40, 9)}},
    {.role = ROLE_WALK, .travel = 1, .mark = PE_G5_MARK_RISE, .cue = {SOUND(0, 11), SOUND(0, 10)}},
    {.clip = "enter_rise", .loop = 1, .frames = 90, .cue = {SOUND(0, 9), SOUND(30, 0)}},
    {.frames = 110, .cue = {SOUND(0, 10), SOUND(20, 0), SOUND(40, 0), SOUND(45, 0), SOUND(56, 0)}},
    {.clip = "enter_advance", .travel = 1, .mark = PE_G5_MARK_RISE, .cue = {SOUND(0, 11)}},
    {.clip = "flail", .mark = PE_G5_MARK_FLAT, .cue = {SOUND(0, 10)}},
    {.role = ROLE_IDLE, .loop = 1, .frames = 110, .cue = {SOUND(0, 9), SOUND(20, 0), SOUND(35, 0), SOUND(40, 0), SOUND(50, 0)}},
    {.clip = "flail", .cue = {SOUND(0, 10)}},
    {.role = ROLE_IDLE, .loop = 1, .frames = 61, .cue = {MOUTH(0, PE_G5_MOUTH_IDLE), SOUND(0, 9), SOUND(60, 10), SOUND(60, 9)}},
};
const int pe_g5_entrance_stages = sizeof pe_g5_entrance / sizeof *pe_g5_entrance;

/* die00: it sprays, writhes for 250 frames (now and then the other writhe), goes still and sinks */
const PeStage pe_g5_death[] = {
    {.clip = "dying", .cue = {MOUTH(0, PE_G5_MOUTH_DYING), SOUND(0, 10), SOUND(0, 13)}},
    {.clip = "dying_wait", .frames = 250, .again_clip = "dying", .alt_role = ROLE_HURT, .alt_in = 4},
    {.role = ROLE_DIE, .cue = {{0, PE_CUE_EYES, 0}}},
    {.frames = -1, .mark = PE_G5_MARK_SINK},   /* its last pose holds; the host ends it once sunk */
};
const int pe_g5_death_stages = sizeof pe_g5_death / sizeof *pe_g5_death;

/* mv04: the bite that takes her (sound 7 as it closes), then it chews, flailing */
const PeStage pe_g5_swallow[] = {
    {.clip = "finish", .cue = {MOUTH(0, PE_G5_MOUTH_CHEW), SOUND(0, 6), SOUND(10, 7)}},
    {.clip = "flail", .loop = 1, .frames = PE_G5_CHEW_FRAMES, .cue = {SOUND(0, 10)}},
};
const int pe_g5_swallow_stages = sizeof pe_g5_swallow / sizeof *pe_g5_swallow;
