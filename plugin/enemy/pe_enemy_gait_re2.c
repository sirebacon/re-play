/* See pe_enemy_gait_re2.h. */
#include <string.h>
#include "pe_enemy_gait_re2.h"
#include "pe_enemy_rush_re2.h"

static int off(int turn) { return ((turn + 0x800) & 0xFFF) - 0x800; }
/* Goto00_ck: whether that lies within `step` of its facing */
static int before(int bearing, int step) { return ((bearing + step) & 0xFFF) < step * 2; }
/* Goto00: up to `step` nearer to it, a step below 0 further from it. What it turns */
static int toward(int bearing, int step) {
    if (step < 0) step = -step, bearing += 0x800;
    const int by = off(bearing);
    return before(by, step) ? by : by < 0 ? -step : step;
}

void pe_re2_gait_begin(PeRe2Gait *g, PeRe2GaitRnd rnd, void *ctx) {
    static const uint8_t k_walk[8] = {0, 2, 0, 2, 0, 2, 2, 0};   /* Em10_Init */
    const int by = rnd(ctx), down = rnd(ctx) & 3;
    memset(g, 0, sizeof *g);
    g->walk = k_walk[by >> down & 7];
}

static void turns_to(PeRe2Gait *g, int does) { g->does = does, g->begun = 0; }
void pe_re2_gait_again(PeRe2Gait *g) { turns_to(g, PE_RE2_GAIT_NONE); }

void pe_re2_gait_after(PeRe2Gait *g, int after, double dist, int bearing, PeRe2GaitRnd rnd, void *ctx) {
    const int side = after == PE_RE2_RUSH_SWAYED ? !before(bearing, 0x400) :
                     after == PE_RE2_RUSH_REELED && dist < 3000 && !before(bearing, 900);
    if (side && rnd(ctx) & 1) turns_to(g, PE_RE2_GAIT_TURNS);
    else if (rnd(ctx) & 1) turns_to(g, PE_RE2_GAIT_REACHES);
    else if (after != PE_RE2_RUSH_SWAYED || g->does != PE_RE2_GAIT_WALKS) turns_to(g, PE_RE2_GAIT_WALKS);   /* (0x10101: it walks on) */
}

/* Em10_mv01_br and mv02_br: the last that holds is what it does */
static void chooses(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitRnd rnd, void *ctx) {
    const int walks = g->does == PE_RE2_GAIT_WALKS;
    if (!walks && g->does != PE_RE2_GAIT_REACHES) return;
    if (!g->rest && v->partner) { turns_to(g, PE_RE2_GAIT_SICK); return; }
    if (before(v->bearing, 0x400)) return;
    const int loud = v->fires || v->runs, moves = loud || v->walks;
    int turns = 0;
    if (walks) {
        if (v->dist < 3500 && loud && !(rnd(ctx) & 3)) turns = 1;
        if (v->dist < 2500 && moves && !(rnd(ctx) & 1)) turns = 1;
    } else if (v->dist < 3000 && moves && !(rnd(ctx) & 1)) turns = 1;
    if (turns) turns_to(g, PE_RE2_GAIT_TURNS);
}

static int length(const PeRe2GaitView *v, int own, int move) {
    const int n = v->frames(own, move, v->ctx);
    return n > 0 ? n : 1;
}
static void starts_at(PeRe2Gait *g, const PeRe2GaitView *v, int move, int frame) {
    const int16_t *speed = v->speed(1, move, v->ctx);
    if (frame >= length(v, 1, move)) frame = 0;
    g->frame = frame;
    for (int k = 0; k < 2; k++) g->base[k] = speed ? speed[3 * frame + 2 * k] : 0;
}
/* Spd_get, then Joint_move: 1 as the move ends */
static int goes(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s, int own, int move) {
    const int16_t *speed = v->speed(own, move, v->ctx);
    s->own = own, s->move = move, s->frame = g->frame;
    if (!g->frame) g->base[0] = g->base[1] = 0;
    for (int k = 0; k < 2; k++) {
        const int now = speed ? speed[3 * g->frame + 2 * k] : 0;
        s->go[k] = now - g->base[k], g->base[k] = now;
    }
    if (++g->frame < length(v, own, move)) return 0;
    g->frame = 0;
    return 1;
}
/* Joint_move_skip, as the frame to come is the third of three */
static int leaves_out(PeRe2Gait *g, const PeRe2GaitView *v, int move) {
    if (!v->hurries || g->frame % 3 != 2) return 0;
    if (++g->frame >= length(v, 1, move)) g->frame = 0;
    return 1;
}

/* Em10_mv01 */
static void walks(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s, PeRe2GaitRnd rnd, void *ctx) {
    /* Em10_walk_rnd: how long it keeps to its way, and to the other side of it */
    static const uint8_t k_keeps[32] = {0xBE, 0x32, 0x96, 0x40, 0x6E, 0x40, 0xB4, 0x34, 0x8C, 0x34, 0x78, 0x3A, 0x96, 0x4E, 0x8C, 0x32,
                                        0x96, 0x3E, 0x96, 0x48, 0x6E, 0x46, 0x78, 0x4A, 0xB4, 0x22, 0x6E, 0x34, 0xC8, 0x42, 0xB4, 0x42};
    int *t = g->timer;
    if (!g->begun) {
        g->begun = 1;
        t[3] = (rnd(ctx) & 0xF) << 1;
        t[0] = k_keeps[t[3]] + rnd(ctx);
        t[2] = (rnd(ctx) & 0x1F) + 30;
        starts_at(g, v, g->walk, rnd(ctx) & 0x1F);
        t[1] = (rnd(ctx) >> 3) + 100;
    }
    if (t[0]-- == 0) {
        t[3] = (t[3] + 1) & 31;
        t[0] = k_keeps[t[3]] + (rnd(ctx) & 0x1F);
        s->turn += rnd(ctx) & 1 ? 0x10 : -0x10;
    }
    s->turn += toward(v->way - s->turn, v->dist > 5000 && t[3] & 1 ? -8 : 8);
    if (t[2]-- == 0) {
        t[2] = (rnd(ctx) & 0xF) + 30;
        s->turn += toward(v->way - s->turn, 0x10);
        s->cries = !(rnd(ctx) & 0x1F) ? 10 : !(rnd(ctx) & 0x1F) ? 11 : 0;
    }
    if (v->dist < 3000) s->turn += toward(v->way - s->turn, 0x10);
    goes(g, v, s, 1, g->walk);
    if (leaves_out(g, v, g->walk)) s->turn += toward(v->way - s->turn, 8);
    if (!--t[1]) {
        t[1] = (rnd(ctx) >> 3) + 100;
        if (!(rnd(ctx) & 3) && v->dist < 5000) turns_to(g, PE_RE2_GAIT_REACHES);
    }
    const int bearing = v->bearing - s->turn;
    if ((v->dist < 2000 && before(bearing, 0x200) && !v->held) || (v->runs && v->dist < 2500 && before(bearing, 0x52C)))
        turns_to(g, PE_RE2_GAIT_REACHES);
}

/* Em10_mv02 */
static void reaches(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s, PeRe2GaitRnd rnd, void *ctx) {
    int *t = g->timer;
    if (!g->begun) {
        g->begun = 1;
        t[0] = (rnd(ctx) & 0x3F) + 180;
        s->cries = rnd(ctx) & 1 ? 11 : 10;
        starts_at(g, v, g->walk + 4, rnd(ctx) & 0x1F);
        t[1] = (rnd(ctx) & 0x1F) + 45, t[2] = 0;
    }
    s->turn += toward(v->way, t[2] ? -0x10 : 0x10);
    if (t[2]) t[2]--;
    if (v->walled && t[1]-- == 0) t[1] = (rnd(ctx) & 0x1F) + 45, t[2] = (rnd(ctx) & 7) + 5;
    goes(g, v, s, 1, g->walk + 4);
    leaves_out(g, v, g->walk + 4);
    if (t[0]-- == 0 || v->held) turns_to(g, PE_RE2_GAIT_WALKS);
    if ((v->dist > 5000 || !before(v->bearing - s->turn, 0x400)) && t[0] < 120) turns_to(g, PE_RE2_GAIT_WALKS);
}

/* Em10_mv0e, as it turns to her: case 0 and 1 */
static void turns(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s) {
    if (!g->begun) {
        g->begun = 1, g->frame = 0;
        s->turn += toward(v->bearing, 0x20);
        const int left = off(v->bearing - s->turn);
        g->spin = before(left, 0xBE) ? 0 : left < 0 ? -0xBE : 0xBE;
        s->cries = 10;
    }
    if (before(v->bearing - s->turn, 0x140)) g->spin = 0, turns_to(g, PE_RE2_GAIT_LUNGES);
    s->turn += g->spin;
    if (goes(g, v, s, 0, PE_RE2_GAIT_TURN_MOVE)) turns_to(g, PE_RE2_GAIT_LUNGES);
    s->go[0] = s->go[1] = 0;                                /* (it only turns) */
}
/* ... and at her: case 2 and 3 */
static void lunges(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s) {
    enum { TAKES_UNTIL = 11, ENDS = 0x19 };
    if (!g->begun) g->begun = 1, g->frame = 0;
    s->takes = g->frame > 0 && g->frame < TAKES_UNTIL;
    s->turn += toward(v->bearing, 0x20);
    if (goes(g, v, s, 0, PE_RE2_GAIT_LUNGE_MOVE) || g->frame == ENDS) turns_to(g, PE_RE2_GAIT_WALKS);
}
/* Em10_mv10 */
static void is_sick(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s) {
    enum { LETS_GO = 10, RESTS = 60 };
    if (!g->begun) g->begun = 1, g->frame = 0;
    s->sick = g->frame == LETS_GO;
    if (goes(g, v, s, 0, PE_RE2_GAIT_SICK_MOVE)) turns_to(g, PE_RE2_GAIT_WALKS), g->rest = RESTS;
    s->go[0] = s->go[1] = 0;
}

void pe_re2_gait_step(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s, PeRe2GaitRnd rnd, void *ctx) {
    memset(s, 0, sizeof *s);
    if (g->rest) g->rest--;
    if (g->does == PE_RE2_GAIT_NONE) turns_to(g, PE_RE2_GAIT_WALKS);
    chooses(g, v, rnd, ctx);
    switch (g->does) {
    case PE_RE2_GAIT_REACHES: reaches(g, v, s, rnd, ctx); break;
    case PE_RE2_GAIT_TURNS: turns(g, v, s); break;
    case PE_RE2_GAIT_LUNGES: lunges(g, v, s); break;
    case PE_RE2_GAIT_SICK: is_sick(g, v, s); break;
    default: walks(g, v, s, rnd, ctx);
    }
}

int pe_re2_gait_sways(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s) {
    memset(s, 0, sizeof *s);
    if (!g->begun || (g->does != PE_RE2_GAIT_WALKS && g->does != PE_RE2_GAIT_REACHES)) return 0;
    goes(g, v, s, 1, g->walk + (g->does == PE_RE2_GAIT_REACHES ? 4 : 0));
    s->go[0] /= 2, s->go[1] /= 2;
    return 1;
}

int pe_re2_idle_step(PeRe2Idle *g, double dist, int sees, int *moans, PeRe2GaitRnd rnd, void *ctx) {
    enum { STANDS = 300, WALKS = 150, QUIET = 150, MOAN = 11, IS_ON_IT = 3000, SEES_IT = 7500 };
    *moans = 0;
    if (g->quiet) g->quiet--;
    if (g->does == PE_RE2_IDLE_WALKS) {
        if (dist < IS_ON_IT || (dist < SEES_IT && sees)) {
            g->does = PE_RE2_IDLE_STANDS, g->begun = 0;
            return PE_RE2_IDLE_NOTICES;
        }
        if (--g->walks > 0) return PE_RE2_IDLE_WALKS;
        g->does = PE_RE2_IDLE_STANDS, g->begun = 0;
        return PE_RE2_IDLE_WALKS;                             /* its last step */
    }
    if (!g->begun) g->begun = 1, g->stands = rnd(ctx) + STANDS;
    if (!g->stands) {
        if (!g->quiet && (rnd(ctx) & 1)) *moans = MOAN, g->quiet = QUIET;
        g->stands = rnd(ctx) + STANDS;
    } else if (!--g->stands && !(rnd(ctx) & 1)) {
        g->does = PE_RE2_IDLE_WALKS, g->walks = rnd(ctx) + WALKS;
        return PE_RE2_IDLE_SETS_OUT;
    }
    return PE_RE2_IDLE_STANDS;
}
