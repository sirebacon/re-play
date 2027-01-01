/* RE2's G in its second form (pe_enemy_g2_re2.h: EM31.C Em31_Move, Em31_mv00, Em31_mv0c, Em31_Tume_color). Each rule's routine in EM31.C is named beside it. */
#include "pe_enemy_g2_re2.h"

#include <stddef.h>
#include <string.h>

/* (Goto00_ck: within `turn` of its facing) */
static int faces(const PeG2Sees *s, int turn) { return s->bearing >= -turn && s->bearing < turn; }

void pe_g2_begin(PeG2 *g) {
    memset(g, 0, sizeof *g);
    g->time_left = 2000, g->mend = 5;
}

/* EM_MAIN */
int pe_g2_mends(PeG2 *g, int life, int easy) {
    if (life <= 500 && g->time_left) g->time_left--;
    if (easy || g->mend-- > 0 || !g->time_left) return 0;
    g->mend = 7;
    return g->stage == PE_G2_FIRST && life > 0 && life < 500;
}

int pe_g2_roars(const PeG2 *g, int life) { return g->stage == PE_G2_FIRST && (!g->time_left || life < 100); }

/* Em31_mv07 */
int pe_g2_roared(PeG2 *g, int life) {
    g->stage = PE_G2_LAST, g->pause = 10;
    return life > 100 ? 100 : life;
}

/* Em31_die00: a kill before EM31_ETC_CORE_EXPOSED puts its life back to 10 and it goes on */
int pe_g2_keeps(const PeG2 *g) { return g->stage == PE_G2_LAST ? 0 : PE_G2_KEEPS; }

/* Em31_die00 steps 1 and 2 */
unsigned pe_g2_death_frame(int frame) {
    unsigned news = frame < 15 ? PE_G2_DEATH_CORE_BLEEDS : 0;
    if (frame == 81) news |= PE_G2_DEATH_CRIES;
    if (frame >= 81 && frame < 109) news |= PE_G2_DEATH_GUSHES;
    return news;
}

/* Em31_mv01_br, and Em31_mv01_br1 after the roar */
int pe_g2_choose(PeG2 *g, const PeG2Sees *s, int may, double (*rnd)(void)) {
    int move = PE_G2_WALKS;
    if (may && g->pause) g->pause--;
    if (g->stage == PE_G2_LAST) {
        if (may && !g->pause && !s->reeling && faces(s, 0x270) && s->dist < 3000)
            return rnd() < 0.5 ? PE_G2_CLAWS : PE_G2_CLAWS_ALT;
        return faces(s, 0x400) && s->dist < 1500 ? PE_G2_BACKS : PE_G2_WALKS;
    }
    if (faces(s, 0x400) && s->dist < 1500) return PE_G2_BACKS;
    if (!may || s->reeling) return PE_G2_WALKS;
    if (!g->pause && faces(s, 0x400) && s->dist > 2500 && s->dist < 3400) move = PE_G2_SWING;
    if (g->pause < 10 && faces(s, 0x4C8) && s->dist < 2500) move = PE_G2_GRAB;
    if (g->pause && faces(s, 0x270) && s->dist < 3400 && s->runs && rnd() < 0.25) move = PE_G2_REARS;
    if (move != PE_G2_WALKS && s->life > 0 && s->life < 60) {
        if (++g->threats < 3) return PE_G2_THREAT;
        g->threats = 0;
    }
    return move;
}

/* Em31_mv05, with Em31_mv05_br before the roar and Em31_mv05_br1 after */
int pe_g2_backing(const PeG2 *g, const PeG2Sees *s, int left, double (*rnd)(void)) {
    const int last = g->stage == PE_G2_LAST;
    if (faces(s, 0x400) && s->dist > 2500) return PE_G2_WALKS;
    if (!last && !s->reeling && left < 10 && faces(s, 0x400) && s->dist < 2500 && s->runs) return PE_G2_GRAB;
    if (left >= 0) return PE_G2_BACKS;
    if (!faces(s, 0x400) || s->dist >= 3000) return PE_G2_WALKS;
    if (last) return rnd() < 0.5 ? PE_G2_CLAWS : PE_G2_CLAWS_ALT;
    return rnd() < 0.5 ? PE_G2_GRAB : PE_G2_SWING;
}

/* Em31_mv03_br, Em31_mv03 */
int pe_g2_threat(PeG2 *g, const PeG2Sees *s, int count, int done, int nearing, int *feint, double (*rnd)(void)) {
    *feint = 0;
    if (!s->reeling && count >= 11 && faces(s, 0x400) && s->dist < 1500 && nearing) {
        g->threats = 0;
        return PE_G2_GRAB;
    }
    if (count >= 26 && (!faces(s, 0x400) || s->dist > 5000)) {
        g->pause = 10;
        return PE_G2_WALKS;
    }
    if (!done) return PE_G2_THREAT;
    if (s->dist < 3400) {
        *feint = rnd() < 0.25;
        return PE_G2_SWING;
    }
    g->pause = 15;
    return PE_G2_WALKS;
}

/* Em31_mv02, Em31_mv0b, Em31_mv06, Em31_mv09 (lab elevator ceiling claw); the frames are each clip's
 * marks on the disc (both the same) */
const PeG2Claw *pe_g2_claw(int move) {
    static const PeG2Claw k[] = {
        {PE_G2_SWING, 27, 34, 1200, -300, 400, 20, 0x20, 0},
        {PE_G2_SWING_AGAIN, 11, 21, 1200, -300, 400, 20, 0x20, 0},
        {PE_G2_REARS, 0, -1, 800, 0, 500, 30, 0, 0x20},          /* the lunge's wind-up: no hit yet */
        {PE_G2_LUNGE, 0, 13, 800, 0, 500, 30, 0x20, 0},
        {PE_G2_CLAWS, 27, 34, 800, 0, 500, 5 + 5, 0x10, 8},      /* 5, twice in the frame it lands */
        {PE_G2_CLAWS_ALT, 26, 43, 800, 0, 500, 5 + 5, 0x10, 8},
        {PE_G2_CEIL_STAB, 8, 20, 800, 0, 0, 5 + 5, 0x80, 0},     /* Em31_mv09 case 1: 5 + 5 through lift ceiling */
        {PE_G2_CEIL_SWEEP, 21, 33, 800, 0, 0, 5 + 2, 8, 0},      /* Em31_mv09 case 3: 5 + 2 follow-up sweep */
    };
    for (size_t i = 0; i < sizeof k / sizeof *k; i++)
        if (k[i].move == move) return &k[i];
    return NULL;
}
int pe_g2_claw_open(const PeG2Claw *c, int count) { return count >= c->from && count <= c->to; }

void pe_g2_attacked(PeG2 *g, int move, int cut) {
    switch (move) {
    case PE_G2_SWING: case PE_G2_SWING_AGAIN: g->pause = cut ? 10 : 20; break;
    case PE_G2_CLAWS: case PE_G2_CLAWS_ALT: g->pause = 20; break;
    case PE_G2_REARS: case PE_G2_LUNGE: g->pause = 10; break;
    default: break;
    }
}

/* Em31_mv01 */
int pe_g2_turn(const PeG2 *g, int off) {
    const int wide = off < -0x338 || off >= 0x338;
    return g->stage == PE_G2_LAST ? (wide ? 0x18 : 8) : wide ? 0x50 : 0x20;
}
