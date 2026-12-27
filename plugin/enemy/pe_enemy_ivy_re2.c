/* See pe_enemy_ivy_re2.h. */
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_ivy_re2.h"

enum { IDLE, WALK, STRIKE, HURT, HURT_BACK, STANDS_REVERSED, STRIKES_ON, WALKS_THROUGH, CATCH, HOLD, BITES, LETS_GO };   /* its moves */
enum { TURN = 6, STILL_TOO_LONG = 120, CLOSE = 1500, CLOSE_FOR = 90, EASES = 0x3F, NECK_SPEED = 12, NECK_MOST = 0x200 };

static int off(int turn) { return ((turn + 0x800) & 0xFFF) - 0x800; }
/* Goto00_ck: 0 within `step` of ahead, else a step that way */
static int toward(int bearing, int step) {
    const int by = off(bearing);
    return ((by + step) & 0xFFF) < step * 2 ? 0 : by < 0 ? -step : step;
}
static const uint8_t k_no_strike[8] = {15, 30, 60, 45, 15, 30, 60, 45};     /* no_atck_rnd */
static const uint8_t k_no_spit[8] = {30, 15, 0, 15, 15, 0, 15, 30};         /* poison_time_tbl */

void pe_re2_ivy_begin(PeRe2Ivy *p) {
    memset(p, 0, sizeof *p);
    p->does = PE_RE2_IVY_WALKS, p->close = CLOSE_FOR;
}

static void turns_to(PeRe2Ivy *p, int does) { p->does = does, p->step = p->begun = 0; }
static void moves(PeRe2Ivy *p, int move, int eased, int kept) { p->move = move, p->frame = 0, p->eased = eased, p->eases = kept; }
static int own(const PeRe2Ivy *p, int move) { return move + (p->back ? PE_RE2_IVY_MOVES : 0); }
static int length(const PeRe2IvyView *v, int move) {
    const int n = v->frames(move, v->ctx);
    return n > 0 ? n : 1;
}
/* Spd_get, then Joint_move: 1 as the move ends. Its reversed moves go the other way about, its front with them */
static int plays(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, int goes) {
    const int move = own(p, p->move);
    const int16_t *speed = v->speed(move, v->ctx);
    s->move = move, s->frame = p->frame;
    if (!p->frame) p->base[0] = 0;
    const int now = speed ? speed[3 * p->frame] : 0;
    if (goes) s->go += p->back ? p->base[0] - now : now - p->base[0];
    p->base[0] = now;
    if (++p->frame < length(v, move)) return 0;
    p->frame = 0;
    return 1;
}

/* Rot_neck_em */
static void neck(PeRe2Ivy *p, int to) {
    to = to > NECK_MOST ? NECK_MOST : to < -NECK_MOST ? -NECK_MOST : to;
    const int by = to - p->neck;
    p->neck += by > NECK_SPEED ? NECK_SPEED : by < -NECK_SPEED ? -NECK_SPEED : by;
}

/* Em2e_atck_ck */
static void chooses(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (!v->alive || v->others || !v->may) return;
    const int sway = v->sway ? off(v->sway(s->move, s->frame, v->ctx) & 0xFFF) : 0;
    if (!p->no_catch && v->open && v->flower_dist <= 1500) {
        const int by = v->flower_bearing - p->neck;
        const int side = toward(by, 1);
        if (!toward(by, 0x200) && (sway < 0 ? side <= 0 : side >= 0)) {     /* on the side its neck is over */
            turns_to(p, PE_RE2_IVY_HOLDS);
            s->catches = 1;
            return;
        }
    }
    if (toward(v->bearing - sway, 0x100)) return;
    if (v->dist <= 4000 && !p->no_strike && v->open) turns_to(p, PE_RE2_IVY_STRIKES);
    else if (v->dist >= 4000 && v->dist <= 9000 && !p->no_spit) turns_to(p, PE_RE2_IVY_SPITS);
}
/* Mv_walk00 */
static void looks_about(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (v->dist < 3000 && !p->no_reverse && !toward(v->bearing + 0x800, 0x200)) turns_to(p, PE_RE2_IVY_REVERSES);
    if (!v->alive) turns_to(p, PE_RE2_IVY_WAITS);
    chooses(p, v, s);
}

static void waits(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (!p->begun) p->begun = 1, moves(p, IDLE, EASES, 0x40), p->timer = 0, s->arms = PE_RE2_ARMS_LIE, s->side = PE_RE2_ARMS_BOTH;
    if (!p->timer) {
        if (v->dist < 10000 && v->alive) p->timer = 30, s->arms = PE_RE2_ARMS_IDLE, s->side = PE_RE2_ARMS_BOTH;
    } else if (!--p->timer) turns_to(p, PE_RE2_IVY_WALKS), p->stood = 0;
    plays(p, v, s, 0);
}

static void walks(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (!p->begun) {
        p->begun = 1, p->step = 0, p->stood = 0, moves(p, WALK, EASES, 0x40);
        s->arms = PE_RE2_ARMS_IDLE, s->side = PE_RE2_ARMS_BOTH;
    }
    s->turn = toward(v->way, TURN);
    plays(p, v, s, 1);
    if (!p->step) {
        if (!p->close) p->step = 1, p->timer = 90;
        if (p->stood > STILL_TOO_LONG) turns_to(p, PE_RE2_IVY_TURNS);
    } else {                                               /* she has stood close: its arms are ready at once */
        p->no_strike = 0;
        if (!--p->timer) p->step = 0, p->stood = 0;
    }
    looks_about(p, v, s);
}

/* Mv_rev00_0: it has gone through itself */
static void reversed(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, PeRe2IvyRnd rnd, void *ctx) {
    p->back ^= 1, s->turn = 0x800, p->neck = 0;
    p->no_reverse = 60;
    p->no_spit = p->no_strike = p->no_catch = 0;
    turns_to(p, PE_RE2_IVY_WALKS);
    if (v->down && v->alive && v->may && 0xBD0 >> (rnd(ctx) & 0xF) & 1) turns_to(p, PE_RE2_IVY_SPITS), s->spit_again = 1;
    s->move = own(p, s->spit_again ? IDLE : WALK), s->frame = 0;   /* (its front is the other way already) */
}

static void turns(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, PeRe2IvyRnd rnd, void *ctx) {
    if (!p->begun) {
        p->begun = 1, p->timer = 0x400, p->way = -toward(v->bearing, 1);
        if (!p->way) p->way = rnd(ctx) & 1 ? 1 : -1;
    }
    s->turn = p->way * TURN, p->timer -= TURN;
    plays(p, v, s, 0);                                     /* (Spd_get, but no Add_speedXZ) */
    if (p->timer < 0) turns_to(p, PE_RE2_IVY_WALKS);
    looks_about(p, v, s);
}

static void struck(PeRe2Ivy *p, PeRe2IvyRnd rnd, void *ctx) {   /* Mv_struck001_0 */
    p->no_strike = k_no_strike[rnd(ctx) & 7];
    p->no_spit = k_no_strike[rnd(ctx) & 7] + 30;
    p->no_catch = p->hit ? 15 : 0;
    turns_to(p, PE_RE2_IVY_WALKS);
}
static void strikes(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, PeRe2IvyRnd rnd, void *ctx) {
    enum { FROM = 55, TO = 62, ON_TO = 3 };                /* its arms are out (its sequence's 0x10000), and going back (0x20000) */
    if (!p->begun) p->begun = 1, p->hit = 0, p->close = CLOSE_FOR, moves(p, STRIKE, EASES, 0x40);
    const int at = p->frame, on = p->move == STRIKES_ON;
    const int ends = plays(p, v, s, 1);
    s->hits = !p->hit && (on ? at <= ON_TO : at >= FROM && at <= TO);
    if (!on && at >= FROM) {
        p->no_lash[0]++, p->no_lash[1]++;
        if (v->walled) { moves(p, STRIKES_ON, EASES, 0x40); return; }
    }
    if (ends) struck(p, rnd, ctx);
}

static void lets_go(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (!p->begun) p->begun = 1, moves(p, LETS_GO, EASES, 0x40);
    if (!plays(p, v, s, 0)) return;
    turns_to(p, PE_RE2_IVY_WALKS);
    p->no_strike = p->no_spit = 30, p->no_catch = 45;
}

/* Hand_atck_ck: she has stayed close, so the tentacles on her side lash */
static void lashes(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s) {
    if (!v->alive) return;
    if (v->dist > CLOSE) { p->close = CLOSE_FOR; return; }
    if (p->close) { p->close--; return; }
    const int side = toward(v->bearing + (p->back ? 0x800 : 0), 0x100) < 0 ? PE_RE2_ARMS_LEFT : PE_RE2_ARMS_RIGHT;
    if (p->no_lash[side - 1] || p->does == PE_RE2_IVY_HOLDS || v->others) return;
    s->arms = PE_RE2_ARMS_LASH, s->side = side, p->no_lash[side - 1] = 15;
}

void pe_re2_ivy_step(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, PeRe2IvyRnd rnd, void *ctx) {
    *s = (PeRe2IvyStep){.arms = PE_RE2_ARMS_NOTHING};
    int *const rests[] = {&p->no_strike, &p->no_catch, &p->no_spit, &p->no_lash[0], &p->no_lash[1], &p->no_reverse};
    for (unsigned i = 0; i < sizeof rests / sizeof *rests; i++) if (*rests[i] > 0) --*rests[i];
    p->stood = v->moved ? 0 : p->stood + 1;
    int follows = 0;                                       /* its neck isn't locked */
    switch (p->does) {
    case PE_RE2_IVY_WAITS: follows = p->timer > 0, waits(p, v, s); break;
    case PE_RE2_IVY_REVERSES:
        if (!p->begun) p->begun = 1, moves(p, WALKS_THROUGH, EASES, 0x40);
        if (plays(p, v, s, 1)) reversed(p, v, s, rnd, ctx);
        break;
    case PE_RE2_IVY_TURNS: follows = 1, turns(p, v, s, rnd, ctx); break;
    case PE_RE2_IVY_STRIKES: follows = 1, strikes(p, v, s, rnd, ctx); break;
    case PE_RE2_IVY_SPITS:
        if (!p->begun) p->begun = 1, p->close = CLOSE_FOR, moves(p, IDLE, EASES, 0x40);
        follows = 1, s->spits = 1, plays(p, v, s, 0);
        break;
    case PE_RE2_IVY_LETS_GO: lets_go(p, v, s); break;
    case PE_RE2_IVY_REELS:
        if (!p->begun) {                                   /* (from no pace at all: the whole of its first step at once) */
            p->begun = 1, moves(p, p->way, 0, 0);
            plays(p, v, s, 0);
            p->base[0] = 0;
            s->arms = PE_RE2_ARMS_HURT, s->side = PE_RE2_ARMS_BOTH, s->cries = 11;
        } else if (plays(p, v, s, p->frame + 1 < length(v, own(p, p->move)))) turns_to(p, PE_RE2_IVY_WALKS);
        break;
    default: follows = 1, p->does = PE_RE2_IVY_WALKS, walks(p, v, s); break;
    }
    lashes(p, v, s);
    neck(p, follows ? off(v->bearing) : 0);
}

void pe_re2_ivy_spat(PeRe2Ivy *p, PeRe2IvyRnd rnd, void *ctx) {
    p->no_spit = k_no_spit[rnd(ctx) & 7] + 60;
    turns_to(p, PE_RE2_IVY_WALKS);
}

void pe_re2_ivy_holds(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, int held) {
    *s = (PeRe2IvyStep){.arms = PE_RE2_ARMS_NOTHING};
    if (p->does != PE_RE2_IVY_HOLDS) turns_to(p, PE_RE2_IVY_HOLDS);
    if (!p->begun) {
        p->begun = 1, p->step = 0, p->close = CLOSE_FOR, moves(p, CATCH, EASES, 0x40);
        s->arms = PE_RE2_ARMS_FOLD, s->side = PE_RE2_ARMS_BOTH, s->cries = 13;
    }
    if (pe_re2_ivy_puffs(held) && !pe_re2_ivy_puffs(held - 4)) s->cries = 3;
    if (plays(p, v, s, 0)) {
        if (!p->step) s->arms = PE_RE2_ARMS_IDLE, s->side = PE_RE2_ARMS_BOTH;
        p->step = 1, moves(p, HOLD, EASES, 0x40);
    }
    neck(p, 0);
}
void pe_re2_ivy_lets_go(PeRe2Ivy *p) { turns_to(p, PE_RE2_IVY_LETS_GO); }

int pe_re2_ivy_puffs(int held) {
    /* 7 frames of its catch and 45 more, the puffs and the bite with the last, then 25 and the same again; it has let go
     * by the third time */
    const int at = held - 52;
    return at >= 0 && at < 2 * 34 && at % 34 <= 8 && !(at % 34 % 4);
}

int pe_re2_ivy_heavy(int weapon) { return weapon == 17 || weapon == 19; }   /* em2e_dmg_tbl */
void pe_re2_ivy_reels(PeRe2Ivy *p, int bearing) {
    const int front = !(toward(bearing, 0x400));
    turns_to(p, PE_RE2_IVY_REELS);
    p->way = front != !!p->back ? HURT : HURT_BACK;        /* Cdir_ck: by its body, not its front */
}

int pe_re2_ivy_devours(const PeRe2IvyView *v, int age, int *frame) {
    static const uint8_t k_move[] = {CATCH, HOLD, BITES};
    for (unsigned i = 0; i < sizeof k_move; i++) {
        const int n = length(v, k_move[i]);
        *frame = age;
        if (age < n) return k_move[i];
        age -= n;
    }
    *frame = 0;
    return -1;
}

static int eases(int *left, int kept) {
    if (*left <= 0) return 0;
    const int keep = kept * *left;
    --*left;
    return keep > 4096 ? 4096 : keep;
}
int pe_re2_ivy_eases(PeRe2Ivy *p) { return eases(&p->eased, p->eases); }
int pe_re2_tentacle_eases(PeRe2Tentacle *t) { return eases(&t->eased, 0x200); }

/* ---- its tentacles ---- */

enum { ARM_IDLE, ARM_FALLS, ARM_IDLE_2, ARM_TWITCHES, ARM_LASHES, ARM_WRITHES };   /* its moves; 0 to 2 are ways of waving */

int pe_re2_tentacles_grow(PeRe2Tentacle t[PE_RE2_TENTACLES], int three, PeRe2IvyRnd rnd, void *ctx) {
    static const uint8_t k_from[8][2] = {{14, 2}, {15, 2}, {20, 1}, {21, 1}, {1, 2}, {5, 1}, {9, 2}, {10, 1}};   /* Hand_tbl */
    static const uint8_t k_set[4][4] = {{2, 3, 5, 6}, {0, 1, 4, 7}, {0, 3, 6, 7}, {1, 2, 6, 7}};
    const uint8_t *set = k_set[rnd(ctx) & 3];
    const int n = three ? 3 : 4;
    memset(t, 0, sizeof *t * PE_RE2_TENTACLES);
    for (int i = 0; i < n; i++) {
        t[i].part = k_from[set[i]][0], t[i].side = k_from[set[i]][1], t[i].number = i;
        t[i].base = t[i].dir = (rnd(ctx) & 0xFF) << 1;
    }
    return n;
}

static void arm_moves(PeRe2Tentacle *t, const PeRe2TentacleView *v, int move, int from, int eased) {
    const int n = v->frames(move, v->ctx);
    t->move = move, t->frame = n > 0 ? from % n : 0, t->eased = eased;
}
static int arm_plays(PeRe2Tentacle *t, const PeRe2TentacleView *v) {
    if (++t->frame < v->frames(t->move, v->ctx)) return 0;
    t->frame = 0;
    return 1;
}
static void arm_does(PeRe2Tentacle *t, int does) { t->does = does, t->step = 0; }

void pe_re2_tentacle_told(PeRe2Tentacle *t, int what, int side) {   /* Set_req */
    if (what != PE_RE2_ARMS_NOTHING && t->does != what && t->does != PE_RE2_ARMS_DROOP && t->side & side) arm_does(t, what);
}

static void droops(PeRe2Tentacle *t, const PeRe2TentacleView *v, PeRe2IvyRnd rnd, void *ctx) {   /* Em2f_dmg_down */
    switch (t->step) {
    case 0:
        t->step = 1, t->timer = rnd(ctx) & 1 ? 24 : -24, t->dir = t->base;
        arm_moves(t, v, ARM_FALLS, t->number << 3, 0xF);
        /* fall through */
    case 1:
        t->dir += 24, t->tilt += t->timer;
        if (abs(t->tilt) >= 0x400) t->step = 2, t->timer = t->timer > 0 ? 8 : -8;
        arm_plays(t, v);
        return;
    case 2:
        t->dir -= 8, t->tilt -= t->timer;
        if (v->below) t->step = 3;
        arm_plays(t, v);
        return;
    case 3:
        if (arm_plays(t, v)) t->step = 4, arm_moves(t, v, ARM_TWITCHES, t->number, 0xF);
        return;
    case 4:
        if (arm_plays(t, v)) t->step = 5, t->frame = v->frames(t->move, v->ctx) - 1;
        return;
    default: return;                                       /* it lies still */
    }
}

static void lash(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx) {   /* Em2f_move_atck */
    enum { SWISHES = 2, FROM = 3, TO = 14 };               /* its sequence's sound and 0x20000; then 0x10000 to its end */
    if (!t->step) {
        t->step = 1, t->timer = t->number * 2 + (rnd(ctx) & 3) + 1;
        arm_plays(t, v);
        return;
    }
    if (t->step == 1) {
        if (!--t->timer) {
            t->step = 2, t->hit = 0;
            arm_moves(t, v, ARM_LASHES, 0, 7);
            t->aim = (t->side & 2 ? 0x400 : -0x400) + toward(v->own_bearing, 0x100);
            t->aim += v->body;                             /* it keeps to that as the plant turns */
        } else arm_plays(t, v);
        return;
    }
    t->dir = t->aim - v->body;
    const int at = t->frame, back = at > TO, out = t->side & 1 ? -20 : 20;
    *sounds = at == SWISHES;
    *lands = !t->hit && at >= FROM && at <= TO;
    t->tilt += back ? -out : out;
    if (arm_plays(t, v)) arm_does(t, PE_RE2_ARMS_IDLE);
}

static void folds(PeRe2Tentacle *t, const PeRe2TentacleView *v, PeRe2IvyRnd rnd, void *ctx) {   /* Em2f_move_neck */
    if (!t->step) {
        t->step = 1;
        const int from = rnd(ctx) & 7;
        arm_moves(t, v, (rnd(ctx) & 1) + ARM_WRITHES, from, 7);
        t->aim = v->body + t->dir + off(v->own_bearing);
    }
    if (t->step == 1) {
        t->dir = t->aim - v->body, t->tilt -= (rnd(ctx) & 0x1F) | 0x100;
        if (t->tilt < -0x3FF) t->step = 2;
    }
    arm_plays(t, v);
}

void pe_re2_tentacle_step(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx) {
    *lands = *sounds = 0;
    switch (t->does) {
    case PE_RE2_ARMS_LASH: lash(t, v, lands, sounds, rnd, ctx); return;
    case PE_RE2_ARMS_FOLD: folds(t, v, rnd, ctx); return;
    case PE_RE2_ARMS_HURT:                                 /* Em2f_move_dmg */
        if (!t->step) t->step = 1, arm_moves(t, v, ARM_WRITHES, rnd(ctx) & 7, 7), t->dir = t->base, t->tilt = 0;
        if (arm_plays(t, v)) arm_does(t, PE_RE2_ARMS_IDLE);
        return;
    case PE_RE2_ARMS_DROOP: droops(t, v, rnd, ctx); return;
    default:                                               /* Em2f_move_taiki */
        if (!t->step) t->step = 1, t->dir = t->base, t->tilt = 0, arm_moves(t, v, t->does, t->number << (t->does + 2), 7);
        arm_plays(t, v);
    }
}
void pe_re2_tentacle_hit(PeRe2Tentacle *t) { t->hit = 1; }
