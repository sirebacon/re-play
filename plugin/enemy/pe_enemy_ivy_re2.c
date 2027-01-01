/* See pe_enemy_ivy_re2.h (EM2E.C Em2e_Init, Em2e_Move, Em2e_Move_flower, Em2e_Mv_0b, Em2e_Mv_fall, Em2e_Mv_turn,
 * Em2e_goto00_ck; EM2F.C Em2f_Move, Em2f_move_ivyfall, On_Ivyparts). */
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
    case PE_RE2_IVY_REVERSES:                              /* Em2e_Mv_rev00: moves 7 and 20 (nothing starts Em2e_Mv_rev10) */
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
int pe_re2_ivy_held_at(int held, int from) {
    enum { CATCHES_AT = 1471, KEEPS_AT = 1187, DRAWN = 7, CLOSER = 31 };
    if (held < DRAWN) return CATCHES_AT + (DRAWN - held) * ((from - CATCHES_AT) >> 3);
    const int left = CLOSER - (held - DRAWN);
    return KEEPS_AT + (left > 0 ? left * (CATCHES_AT - KEEPS_AT) / CLOSER : 0);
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

/* EM2E.C Em2e_Mv_neck00, Catch_pos_set: draws Aya in to PE_RE2_IVY_HOLDS_AT and turns her toward the plant. */
int pe_re2_ivy_pulls(int turn_left, int dist, int *turn, int *comes) {
    enum { STEP = 0x100 };
    const int err = (turn_left + STEP) & 0xFFF;            /* Goto00_ck */
    *turn = err < 2 * STEP ? 0 : err > 0x800 ? -STEP : STEP;
    *comes = dist > PE_RE2_IVY_HOLDS_AT ? PE_RE2_IVY_PULLS : 0;
    return !*turn && !*comes;
}

/* EM2E.C Em2e_Mv_neck10, Em2e_Mv_neck20: catch -> hold -> devour bite sequence. */
int pe_re2_ivy_devours(const PeRe2IvyView *v, int held, int age, int *frame) {
    static const uint8_t k_move[] = {CATCH, HOLD, BITES};
    for (unsigned i = held ? 2 : 0; i < sizeof k_move; i++) {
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
    const int n = three ? 3 : 4, active = rnd(ctx) & 3;
    memset(t, 0, sizeof *t * PE_RE2_TENTACLES);
    for (int i = 0; i < n; i++) {
        t[i].part = k_from[set[i]][0], t[i].side = k_from[set[i]][1], t[i].number = i;
        t[i].base = t[i].dir = (rnd(ctx) & 0xFF) << 1;
        t[i].active = i == active, t[i].size = 0x1000, t[i].rgb[0] = t[i].rgb[1] = t[i].rgb[2] = 0x80;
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
    if (what != PE_RE2_ARMS_NOTHING && t->does != what && t->does < PE_RE2_ARMS_DROOP && t->side & side) arm_does(t, what);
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
        if (!arm_plays(t, v)) return;
        t->step = 5, t->frame = v->frames(t->move, v->ctx) - 1;
        if (t->active && !t->dark) arm_does(t, PE_RE2_ARMS_LAST), t->part_way = 0, t->rest = 0, t->keep = 2;
        return;
    default: return;                                       /* it lies still */
    }
}

enum { SWISHES = 2, FROM = 3, TO = 14 };                   /* the lash's sequence: its sound and 0x20000; then 0x10000 to its end */
/* EM2F.C Em2f_move_atck, Atck_hit_ck, Em2f_Pl_to_dmg, Em2f_Pl_to_die: lash swing and hit window. */
static void lash(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx) {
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

/* Em2f_dmg_omake: the plant is dead, and one of its tentacles twitches on. It lashes at who comes close, up and over; twice,
 * or until it hits */
static void lasts(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx) {
    enum { TWITCH_FROM = 0x3C };
    if (!t->step) {
        if (!t->part_way) t->part_way = 1, t->timer = (rnd(ctx) & 0x1F) + 30;
        if (t->part_way == 1) {
            if (!--t->timer) t->part_way = 2, arm_moves(t, v, ARM_TWITCHES, TWITCH_FROM, 7);
        } else if (arm_plays(t, v)) t->part_way = 0, t->frame = v->frames(t->move, v->ctx) - 1;
        if (v->dist < PE_RE2_TENTACLE_LAST_REACH && !t->rest) t->step = 1, t->part_way = 0;
        return;
    }
    if (t->step > 1) return;
    switch (t->part_way) {
    case 0:
        t->part_way = 1, arm_moves(t, v, ARM_LASHES, 0, 7);
        t->was = t->tilt, t->turned = 0, t->tilt &= 0xFFF, t->hit = 0;
        /* fall through */
    case 1: {
        const int by = 0x800 - t->tilt, at = t->frame;
        if (abs(by) > 0x100) t->tilt += by > 0 ? 0x100 : -0x100, t->turned++;
        *sounds = at == SWISHES;
        *lands = !t->hit && at >= FROM && at <= TO;
        if (at > TO) t->part_way = 2, t->timer = 0;
        arm_plays(t, v);
        return;
    }
    case 2:
        if (!t->timer && arm_plays(t, v)) t->timer = 1, t->frame = v->frames(t->move, v->ctx) - 1;
        if (t->turned) { t->tilt += t->was > 0 ? -0x100 : 0x100, t->turned--; return; }
        t->part_way = 3, t->tilt = t->was, arm_moves(t, v, ARM_TWITCHES, TWITCH_FROM, 7);
        return;
    default:
        arm_plays(t, v);
        if (t->eased > 0) return;
        t->keep = t->hit ? 0 : t->keep - 1;
        t->part_way = 0, t->step = t->keep ? 0 : 2;
        if (t->keep) t->rest = 60;
    }
}
int pe_re2_tentacle_threatens(const PeRe2Tentacle *t) {
    return t->active && !t->dark && (t->does == PE_RE2_ARMS_DROOP || (t->does == PE_RE2_ARMS_LAST && t->step < 2));
}

static void coloured(PeRe2Tentacle *t, int r, int g, int b) { t->rgb[0] = (uint8_t)r, t->rgb[1] = (uint8_t)g, t->rgb[2] = (uint8_t)b; }
/* Em2f_dmg_H2SO4: it shrivels, and its parts run and drop off (JOINT.C Parts_ryu) */
static void melts(PeRe2Tentacle *t, const PeRe2TentacleView *v, PeRe2IvyRnd rnd, void *ctx) {
    enum { LEFT = 0xA00, RUNS = 30 };
    if (t->step == 2) {
        if (t->timer && !--t->timer) t->apart = PE_RE2_TENTACLE_DROPS;
        return;
    }
    if (!t->step) t->step = 1, coloured(t, 0x5F, 0x2F, 0x3F), arm_moves(t, v, ARM_WRITHES, rnd(ctx) & 7, 0xF);
    t->size -= 32;
    if (t->size < LEFT) t->size = LEFT, t->step = 2, t->timer = RUNS;
    arm_plays(t, v);
}

void pe_re2_tentacle_step(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx) {
    *lands = *sounds = t->apart = 0;
    if (t->rest) t->rest--;
    for (int i = 0; t->dark && v->fades && i < 3; i++) if (t->rgb[i]) t->rgb[i]--;   /* Pcolor_dec */
    switch (t->does) {
    case PE_RE2_ARMS_LASH: lash(t, v, lands, sounds, rnd, ctx); return;
    case PE_RE2_ARMS_FOLD: folds(t, v, rnd, ctx); return;
    case PE_RE2_ARMS_HURT:                                 /* Em2f_move_dmg */
        if (!t->step) t->step = 1, arm_moves(t, v, ARM_WRITHES, rnd(ctx) & 7, 7), t->dir = t->base, t->tilt = 0;
        if (arm_plays(t, v)) arm_does(t, PE_RE2_ARMS_IDLE);
        return;
    case PE_RE2_ARMS_DARKEN:                               /* Em2f_move_color */
        t->dark = 1, arm_plays(t, v), arm_does(t, PE_RE2_ARMS_IDLE);
        return;
    case PE_RE2_ARMS_DROOP: droops(t, v, rnd, ctx); return;
    case PE_RE2_ARMS_LAST: lasts(t, v, lands, sounds, rnd, ctx); return;
    case PE_RE2_ARMS_MELT: melts(t, v, rnd, ctx); return;
    case PE_RE2_ARMS_CUT:                                  /* Em2f_dmg_cut */
        if (!t->step) t->step = 1, coloured(t, 0x10, 0x40, 0x10), t->apart = PE_RE2_TENTACLE_FLIES;
        return;
    default:                                               /* Em2f_move_taiki */
        if (!t->step) t->step = 1, t->dir = t->base, t->tilt = 0, arm_moves(t, v, t->does, t->number << (t->does + 2), 7);
        arm_plays(t, v);
    }
}
void pe_re2_tentacle_hit(PeRe2Tentacle *t) { t->hit = 1; }

/* ---- a tentacle in its hole ---- */

/* Joint_move: the frame it shows, then on; 1 as the move ends */
static int hole_plays(PeRe2Hole *h, const PeRe2HoleView *v) {
    if (++h->frame < v->frames(h->move, v->ctx)) return 0;
    h->frame = 0;
    return 1;
}
PeRe2HoleStep pe_re2_hole_step(PeRe2Hole *h, const PeRe2HoleView *v, PeRe2IvyRnd rnd, void *ctx) {
    enum { REACHES = 2000, OUT = 0x800, ALONG = 0x400, SHRINKS = 32, SMOKES = 12, HALF = 0x800 };
    PeRe2HoleStep did = {0};
    if (h->burns == 2) return did;
    if (h->rest) h->rest--;
    if (!h->begun)
        *h = (PeRe2Hole){.begun = 1, .move = (rnd(ctx) & 1) + ARM_FALLS, .frame = rnd(ctx) & 0xF, .dir = OUT, .size = 0x1000, .rgb = 0x80};
    if (h->burns) {                                        /* Em2f_Die_fire */
        hole_plays(h, v);
        if (!--h->timer) did.smokes = h->size > HALF ? 1 : 2, h->timer = SMOKES;
        if (h->rgb) h->rgb--;
        h->size -= SHRINKS;
        if (h->size < 0) h->size = 0, h->burns = 2, did.over = 1;
        return did;
    }
    if (h->lashes) {                                       /* Em2f_move_hole10 */
        did.sounds = h->frame == SWISHES;
        did.lands = !h->hit && h->frame >= FROM && h->frame <= TO;
        if (hole_plays(h, v)) h->lashes = 0, h->rest = (rnd(ctx) & 0xF) + 30, h->dir = OUT, h->move = (rnd(ctx) & 1) + ARM_FALLS;
    } else {
        if (hole_plays(h, v)) h->move = (rnd(ctx) & 1) + ARM_FALLS;
        if ((v->type & 0xFF) != PE_RE2_HOLE_HANGS && !h->rest && v->dist < REACHES)
            h->lashes = 1, h->hit = 0, h->move = ARM_LASHES, h->frame = 0, h->dir = ALONG;
    }
    if (v->lit)
        h->burns = 1, h->lashes = 0, h->move = (rnd(ctx) & 1) + ARM_WRITHES, h->frame = rnd(ctx) & 7, h->timer = 1, h->dir = OUT, did.burns = 1;
    return did;
}

/* ---- what a hit draws on it ---- */

enum { BIG_BLOOD, BLOOD, FLAMES, BURNS, ACID, ACID_KILLS, SPARKS, SHOCK };
static void marks(PeRe2IvyMarks *m, int part, int what) {
    static const struct { uint32_t effect; uint8_t follows; } k_mark[] = {      /* EM2E.C blood_id_tbl */
        [BIG_BLOOD] = {PE_RE2_IVY_BLEEDS, 0}, [BLOOD] = {0x111000, 0}, [FLAMES] = {0x5041000, 1}, [BURNS] = {0x5011000, 1},
        [ACID] = {0x40F0C00, 1}, [ACID_KILLS] = {0x40F1400, 1}, [SPARKS] = {0x6001000, 1}, [SHOCK] = {0x40C1800, 1},
    };
    if (m->n >= PE_RE2_IVY_MARKS) return;
    m->mark[m->n].part = (uint8_t)part, m->mark[m->n].follows = k_mark[what].follows;
    m->mark[m->n++].effect = k_mark[what].effect;
}
static const uint8_t k_scorched[16] = {0, 1, 9, 14, 5, 10, 20, 17, 2, 21, 10, 0, 7, 15, 3, 9};       /* fire_rnd_tbl */
static void spreads(PeRe2IvyMarks *m, int what, int parts, PeRe2IvyRnd rnd, void *ctx) {            /* Set_dmg_fire */
    const int from = rnd(ctx) & 7;
    for (int i = 0; i < parts; i++) marks(m, k_scorched[from + i], what);
}
static void anywhere(PeRe2IvyMarks *m, int what, PeRe2IvyRnd rnd, void *ctx) { marks(m, k_scorched[rnd(ctx) & 0xF], what); }

enum { KNIFE = 1, COMBO = 4, HEAVY_FROM, HEAVY_TO = 8, GRENADE, FIRE, ACID_ROUND, SPARKSHOT = 14, SUBMACHINE, FLAMETHROWER, ROCKET, GAS, GATLING };
/* em2e_die_tbl. (She aims level: Damage_no % 3 is 0) */
static void marked_dead(PeRe2IvyMarks *m, PeRe2IvyScorch *k, int weapon, PeRe2IvyRnd rnd, void *ctx) {
    enum { ARM = 5, FLOWER = 10 };
    if (weapon >= HEAVY_FROM && weapon <= HEAVY_TO) marks(m, ARM, BIG_BLOOD);
    else if (weapon == GRENADE || weapon == ROCKET || weapon == GATLING) marks(m, ARM, BIG_BLOOD), marks(m, ARM, BURNS);
    else if (weapon == FIRE || weapon == FLAMETHROWER) spreads(m, BURNS, 6, rnd, ctx), spreads(m, BURNS, 6, rnd, ctx);
    else if (weapon == ACID_ROUND) spreads(m, ACID_KILLS, 4, rnd, ctx);
    else if (weapon == SPARKSHOT) {
        for (int i = 0; i < 3; i++) anywhere(m, SHOCK, rnd, ctx);
        k->crackles = PE_RE2_IVY_CRACKLES_DEAD;
    } else if (weapon != KNIFE) marks(m, FLOWER, BLOOD);
}
PeRe2IvyMarks pe_re2_ivy_marked(PeRe2IvyScorch *k, int weapon, int dies, PeRe2IvyRnd rnd, void *ctx) {
    enum { NO_FIRE = 60, ARM = 5 };
    static const uint8_t k_combo[8] = {11, 10, 14, 20, 0, 1, 5, 21};                                /* combo_mark_rnd */
    PeRe2IvyMarks m = {0};
    if (dies) { marked_dead(&m, k, weapon, rnd, ctx); return m; }
    if (weapon == COMBO || weapon == SUBMACHINE || weapon == GAS) {                                /* Em2e_dmg_combo, Em2e_Mv_gas, Em2f_move_gas */
        marks(&m, k_combo[rnd(ctx) & 7], BIG_BLOOD);
        if (weapon == GAS) marks(&m, k_combo[rnd(ctx) & 7], BLOOD);
        return m;
    }
    if (weapon == GRENADE) marks(&m, ARM, FLAMES);
    if (weapon == FIRE) spreads(&m, FLAMES, 6, rnd, ctx);
    if (weapon == FLAMETHROWER && !k->no_fire) k->no_fire = NO_FIRE, spreads(&m, FLAMES, 6, rnd, ctx);
    if (weapon == SPARKSHOT) {
        anywhere(&m, SHOCK, rnd, ctx), anywhere(&m, SHOCK, rnd, ctx);
        k->crackles = PE_RE2_IVY_CRACKLES_HIT;
    }
    /* Em2e_dmg_nml, and Em2e_dmg_ftl for what makes it reel */
    if (weapon != KNIFE) marks(&m, (rnd(ctx) & 1) << 2 | 3, pe_re2_ivy_heavy(weapon) ? BIG_BLOOD : BLOOD);
    if (weapon == ACID_ROUND) spreads(&m, ACID, 2, rnd, ctx);
    return m;
}
PeRe2IvyMarks pe_re2_ivy_scorches(PeRe2IvyScorch *k, PeRe2IvyRnd rnd, void *ctx) {
    PeRe2IvyMarks m = {0};
    if (k->no_fire) k->no_fire--;
    if (k->crackles) k->crackles--, anywhere(&m, SPARKS, rnd, ctx);
    return m;
}
