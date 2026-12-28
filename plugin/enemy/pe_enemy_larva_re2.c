/* EM3B.C Em3b_Init, Em3b_Move, Em3b_Move_oya2, Em3b_mv_oya10, Ck_total. */
#include "pe_enemy_larva_re2.h"

#include <string.h>

enum { SPEED = 2, TURN = 2, LOOK_EVERY = 4, REACH = 1800, CONE = 0x100, REST = 90, REAR = 30, SETTLE = 63, CIRCLE = 0x1000 };
#define SPIT_ODDS 0x27E4u          /* one bit for each of 16 draws */

int pe_re2_goto(int bearing, int step) {
    const int off = (bearing + step) & 0xFFF;
    return off < step * 2 ? 0 : off > 0x800 ? -step : step;
}

void pe_re2_larva_begin(PeRe2Larva *l, unsigned type) {
    memset(l, 0, sizeof *l);
    l->circles = (type & 0xF) == 8;
}

static PeRe2LarvaStep circle(PeRe2Larva *l, int (*rnd)(void)) {
    if (!l->begun) l->begun = 1, l->side = rnd() & 1 ? TURN : -TURN, l->circle_left = CIRCLE;
    const PeRe2LarvaStep s = {l->side, SPEED, PE_RE2_LARVA_KEEP, 0};
    if ((l->circle_left -= TURN) < 0) l->side = -l->side, l->circle_left = CIRCLE;   /* back the other way */
    return s;
}

PeRe2LarvaStep pe_re2_larva_step(PeRe2Larva *l, const PeRe2LarvaView *v, int (*rnd)(void)) {
    PeRe2LarvaStep s = {0};
    if (l->circles) return circle(l, rnd);
    if (l->rest) l->rest--;
    if (l->rears) {                      /* its last frame reared up; the spit is the frame after */
        if (--l->rears == 0) l->settles = SETTLE + 1;
        return s;
    }
    if (l->settles) {
        if (l->settles-- == SETTLE + 1) s.spits = 1, s.clip = PE_RE2_LARVA_CRAWLS;
        return s;
    }
    if (!l->begun) l->begun = 1, l->turn_in = (rnd() + 1) & 7;
    if (!l->turn_in) {
        s.turn = pe_re2_goto(v->bearing, TURN);
        if (l->rest) s.turn = -s.turn;
        l->turn_in = LOOK_EVERY;
    }
    l->turn_in--;
    s.ahead = SPEED;
    if (!l->rest && v->may && !pe_re2_goto(v->bearing, CONE) && v->dist < REACH && SPIT_ODDS >> (rnd() & 0xF) & 1) {
        l->rest = REST, l->rears = REAR;
        s.clip = PE_RE2_LARVA_REARS;
    }
    return s;
}
