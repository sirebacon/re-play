/* See pe_enemy_flinch_re2.h */
#include "pe_enemy_flinch_re2.h"

/* ---- its nerve ---- */

enum { KNIFE = 1, MAGNUM = 5, CUSTOM_MAGNUM = 6, SHOTGUN = 7, CUSTOM_SHOTGUN = 8, GRENADE = 9, ACID = 11, BOWGUN = 12,
       SMG = 15, GATLING = 18 };

void pe_re2_nerve_begin(PeRe2Nerve *n, int tough, PeRe2Rnd rnd, void *ctx) {
    *n = (PeRe2Nerve){.nerve = (rnd(ctx) & 15) + 16, .tough = tough};
}

/* Em10_dm's rows: what each weapon does to one on its feet */
static int takes(int weapon, int column) {
    switch (weapon) {
    case SHOTGUN: return column < 2 ? PE_RE2_REELS : PE_RE2_SWAYS;
    case CUSTOM_SHOTGUN: return PE_RE2_REELS;
    case GRENADE: case GRENADE + 1: case ACID: return column ? PE_RE2_SWAYS : PE_RE2_REELS;
    case BOWGUN: return PE_RE2_PUSHED;
    case SMG: case GATLING: return PE_RE2_JERKS;
    case MAGNUM: case CUSTOM_MAGNUM: return PE_RE2_OTHERS;
    default: return PE_RE2_SWAYS;
    }
}

int pe_re2_nerve_hit(PeRe2Nerve *n, int weapon, int column, int life, PeRe2Rnd rnd, void *ctx) {
    static const unsigned char k_wears[14] = {0, 9, 15, 15, 35, 0, 0, 0, 0, 0, 0, 0, 0, 20};   /* Em10_dm00_usonum */
    if (n->nerve <= (n->tough && weapon != KNIFE ? 0x17 : 0)) {
        if (n->gone || weapon == KNIFE) {                  /* (mv06 begins it whole again) */
            n->nerve = (rnd(ctx) & 15) + 16, n->gone = 0;
            return PE_RE2_DROPS;
        }
        n->gone = 1;
    }
    const int how = takes(weapon, column);
    if (how != PE_RE2_SWAYS) return how;
    if (n->gone) return PE_RE2_REELS;
    n->nerve -= weapon >= 0 && weapon < 14 ? k_wears[weapon] : 0;
    if (!n->tough && n->nerve <= 0 && life > 80) n->nerve = (rnd(ctx) & 15) + 16;
    return PE_RE2_SWAYS;
}

void pe_re2_nerve_reeled(PeRe2Nerve *n, PeRe2Rnd rnd, void *ctx) {
    if (n->nerve <= 0) n->nerve = (rnd(ctx) & 16) + 15, n->gone = 0;
}

void pe_re2_nerve_missed(PeRe2Nerve *n, PeRe2Rnd rnd, void *ctx) { n->nerve = (rnd(ctx) & 15) + 16, n->gone = 0; }

void pe_re2_sway_begin(PeRe2Sway *s, int front, int flames) {
    *s = (PeRe2Sway){.on = 1, .way = front ? -1 : 1, .by = flames ? 2 : 24};
}
int pe_re2_sway_step(PeRe2Sway *s) {
    enum { BACK_UP = 16 };                                 /* it comes back up from here, a frame at a time */
    if (!s->on) return 0;
    const int at = s->at++, left = BACK_UP - (at - PE_RE2_SWAY_HELD);
    if (at < PE_RE2_SWAY_HELD) return -at * s->by * 8 * s->way;
    if (left <= 0) s->on = 0;
    return -left * s->by * s->way;
}

/* ---- driven back, and shaken ---- */

void pe_re2_reel_begin(PeRe2Reel *r, int front) { *r = (PeRe2Reel){.on = 1, .move = front ? PE_RE2_REEL_FRONT : PE_RE2_REEL_BACK}; }
int pe_re2_reel_step(PeRe2Reel *r, int *push, int (*frames)(int move, void *ctx), void *ctx) {
    const int at = r->frame++;
    *push = !at && r->move == PE_RE2_REEL_BACK ? -450 : 0;
    if (r->frame >= frames(r->move, ctx)) r->on = 0;
    return at;
}

void pe_re2_shove_begin(PeRe2Shove *s, int back, PeRe2Rnd rnd, void *ctx) {
    static const unsigned char k_move[2][2] = {{3, 3}, {4, 13}};       /* Em10_mv0b_mot */
    const int other = rnd(ctx) & 1, late = rnd(ctx) & 3;
    *s = (PeRe2Shove){.on = 1, .back = back != 0, .move = k_move[back != 0][other], .frame = late, .speed = 400};
    if (back && other) s->frame = (rnd(ctx) & 3) + 0x14;
}
int pe_re2_shove_step(PeRe2Shove *s, int *push, int (*frames)(int move, void *ctx), PeRe2Rnd rnd, void *ctx) {
    *push = s->back ? -s->speed : s->speed;
    s->speed -= 30;
    if (s->speed < 0) {
        s->speed = 0;
        if (!s->stopped) {
            const int r = rnd(ctx);
            s->stopped = 1;
            if (r >> (rnd(ctx) & 3) & 7) { s->on = 0; return PE_RE2_SHOVE_FALLS; }
        }
    }
    const int at = s->frame++, n = frames(s->move, ctx);
    if (s->frame >= n) s->on = 0;
    return at < n ? at : n - 1;
}

int pe_re2_thrown_step(PeRe2Thrown *t, int *slower, int frames, PeRe2Rnd rnd, void *ctx) {
    const int at = t->frame++;
    *slower = at >= PE_RE2_THROWN_FREE ? 30 : 0;
    if (at == 0x16) {                                      /* (on the hardest setting it is 1 in 4) */
        const int r = rnd(ctx);
        if ((r >> (rnd(ctx) & 3) & 15) != 2) { t->on = 0; return PE_RE2_THROWN_FALLS; }
    }
    if (t->frame >= frames) t->on = 0;
    return at;
}

void pe_re2_push_begin(PeRe2Push *p) { *p = (PeRe2Push){.on = 1, .speed = 300}; }
int pe_re2_push_step(PeRe2Push *p) {
    if (!p->on) return 0;
    const int now = p->speed;
    p->speed -= p->slows, p->slows += 50;
    if (p->speed < 0) p->on = 0;
    return now;
}

void pe_re2_jerk_begin(PeRe2Jerk *j, int *back, int *aside, int *turn, PeRe2Rnd rnd, void *ctx) {
    static const unsigned char k_move[8] = {29, 28, 30, 28, 28, 29, 28, 30};       /* Em10_dm08_mot */
    *j = (PeRe2Jerk){.on = 1, .move = k_move[rnd(ctx) & 7]};
    *back = (rnd(ctx) & 0x3F) + 20, *aside = 0x40 - (rnd(ctx) & 0x7F);
    *turn = 0x40 - (rnd(ctx) & 0x7F);
}
int pe_re2_jerk_step(PeRe2Jerk *j, int (*frames)(int move, void *ctx), void *ctx) {
    const int at = j->frame++;
    if (j->frame >= frames(j->move, ctx)) j->on = 0;
    return at;
}

/* ---- on the floor ---- */

static int lies_for(PeRe2Rnd rnd, void *ctx) {
    static const unsigned char k_wait[16] = {90, 30, 170, 160, 10, 40, 100, 50, 110, 20, 35, 70, 30, 180, 30, 60};
    const int r = rnd(ctx);
    return k_wait[(r >> (rnd(ctx) & 3)) & 15] + (rnd(ctx) & 15);
}

void pe_re2_fall_begin(PeRe2Fall *d, PeRe2Rnd rnd, void *ctx) {
    pe_re2_fall_from(d, rnd(ctx) & 1);
}
void pe_re2_fall_from(PeRe2Fall *d, int back) {
    *d = (PeRe2Fall){.stage = PE_RE2_FALL_FALLING, .back = back != 0, .frame = (back != 0) * 5 + 10};
}
void pe_re2_fall_lies(PeRe2Fall *d, int back, PeRe2Rnd rnd, void *ctx) {
    *d = (PeRe2Fall){.stage = PE_RE2_FALL_LYING, .back = back != 0, .wait = lies_for(rnd, ctx), .still = (rnd(ctx) & 3) != 0};
}
void pe_re2_fall_wakes(PeRe2Fall *d, int back, PeRe2Rnd rnd, void *ctx) {
    *d = (PeRe2Fall){.stage = PE_RE2_FALL_RISING, .back = back != 0, .frame = rnd(ctx) & 15};
}

int pe_re2_fall_step(PeRe2Fall *d, int hit, int *frame, int (*frames)(int move, void *ctx), PeRe2Rnd rnd, void *ctx) {
    static const unsigned char k_move[4][2] = {{0, 0}, {1, 2}, {23, 22}, {8, 9}};      /* Em10_mv06_mot */
    if (d->stage == PE_RE2_FALL_OVER) return -1;
    if (d->stage == PE_RE2_FALL_DIES) {                    /* down again on its face, or as it lies */
        const int drops = d->still, move = drops ? 1 : k_move[PE_RE2_FALL_LYING][d->back], n = frames(move, ctx);
        *frame = drops ? d->frame : 0;
        if (*frame >= n) *frame = n - 1;
        if (!drops || ++d->frame >= n) d->stage = PE_RE2_FALL_OVER;
        return move;
    }
    if (hit && d->stage == PE_RE2_FALL_LYING) d->stage = PE_RE2_FALL_RISING, d->frame = 0;
    const int move = k_move[d->stage][d->back], n = frames(move, ctx);
    *frame = d->frame < n ? d->frame : n - 1;
    if (d->stage == PE_RE2_FALL_LYING) {                   /* it twitches, rests a little and twitches again, or lies still */
        if (d->pause) {
            d->pause--;
        } else if (!d->still && ++d->frame >= n) {
            d->frame = 0, d->pause = (rnd(ctx) & 15) + 4;
        }
        if (d->wait-- <= 0) d->stage = PE_RE2_FALL_RISING, d->frame = 0;
    } else if (++d->frame >= n) {
        d->frame = 0;
        if (d->stage == PE_RE2_FALL_RISING) d->stage = PE_RE2_FALL_OVER;
        else d->stage = PE_RE2_FALL_LYING, d->wait = lies_for(rnd, ctx), d->still = (rnd(ctx) & 3) != 0;
    }
    return move;
}

void pe_re2_fall_dies(PeRe2Fall *d) {
    d->still = d->stage == PE_RE2_FALL_RISING && d->frame >= (d->back ? 55 : 40);
    d->stage = PE_RE2_FALL_DIES, d->frame = 30;
}

/* ---- the plant's flower ---- */

int pe_re2_flower_step(PeRe2Flower *f) {
    if (!f->by) return 1;
    f->shown = 1, f->rate += f->by;
    if (f->by > 0 ? f->rate < PE_RE2_FLOWER_FULL : f->rate > 0) return 0;
    f->rate = f->by > 0 ? PE_RE2_FLOWER_FULL : 0, f->shown = f->by > 0, f->by = 0;
    return 1;
}
int pe_re2_flower_hurt(const PeRe2Flower *f, int life, int most) { return life >= 0 && life <= most / 2 && !f->shown; }
unsigned pe_re2_flower_petal(int rate, int k, int angle[3]) {
    angle[0] = 0, angle[1] = k == 1 ? rate : -rate, angle[2] = k ? 2 * rate : -rate;
    return k ? 6 : 4;                                      /* the first turns about its z alone */
}

/* ---- bosses that flinch at some hits only ---- */

/* by RE2 weapon (W_no) 0-19 */
static const unsigned char k_super_tyrant_odds[PE_FLINCH_WEAPONS] = {0, 4, 0, 0, 0, 4, 4, 3, 3, 3, 0, 3, 0, 4, 3, 0, 4, 4, 4, 4};
static const unsigned char k_alligator_odds[PE_FLINCH_WEAPONS] = {0, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};
const PeFlinchOddsRule pe_re2_super_tyrant_flinch = {.odds = k_super_tyrant_odds, .bag = 1};
const PeFlinchOddsRule pe_re2_alligator_flinch = {.odds = k_alligator_odds, .rest = 0x78, .rest_more = 0x3F};
