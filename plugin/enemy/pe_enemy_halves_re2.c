/* RE2's zombie in two halves (pe_enemy_halves_re2.h) */
#include "pe_enemy_halves_re2.h"
#include <string.h>

void pe_re2_cut_begin(PeRe2Cut *c) { memset(c, 0, sizeof *c); }

/* EM10.C Em10_dm02 */
int pe_re2_cut_step(PeRe2Cut *c, int frames, int chest_y) {
    int news = 0;
    if (++c->count >= frames) return PE_RE2_CUT_OVER;
    const int at = c->count;
    if (!(at & 3)) news |= PE_RE2_CUT_BLEEDS;
    if (at < 10) {
        c->tilt[0] -= c->swing * 16, c->tilt[1] = 0, c->tilt[2] += c->swing * 24;
        c->swing++;
    }
    if (at >= 11 && at < 30) {
        c->tilt[0] += c->swing * 8, c->tilt[1] -= c->back * 2, c->tilt[2] -= c->swing * 2;
        c->swing--, c->back++;
    }
    if (at >= 31 && at < 50) {
        c->tilt[0] -= c->swing * 4, c->tilt[1] += c->back * 2, c->tilt[2] -= c->swing * 2;
        c->swing++, c->back--;
    }
    if (at == 20) c->split = 1, c->fall = 10, c->landings = 2, news |= PE_RE2_CUT_SPLITS;
    if (at < 20 || !c->landings) return news;
    c->drop += c->fall;
    c->fall += at >= 35 ? 55 : 5;
    if (c->drop > -(200 + chest_y)) {
        c->drop = -(300 + chest_y);
        c->fall = -(c->fall >> 3);
        c->landings--, news |= PE_RE2_CUT_LANDS;
    }
    return news;
}

enum { WALKS = 1, TOPPLES = 2, TOPPLING = 3, DOWN = 4, TWITCHES = 5, RESTS = 6, RESTING = 7, STILL = 8 };

/* EM10.C Em10_Init: Em10_walk_no, by two draws */
void pe_re2_legs_begin(PeRe2Legs *l, int (*rnd)(void *ctx), void *ctx) {
    static const unsigned char k_walk[8] = {0, 2, 0, 2, 0, 2, 2, 0};
    const int v = rnd(ctx);
    memset(l, 0, sizeof *l);
    l->walk = k_walk[v >> (rnd(ctx) & 3) & 7];
}

/* EM10_S0.C Em10_Kahannsin_walk; Joint_move_p keeps blend * 0x200 of the pose before */
void pe_re2_legs_step(PeRe2Legs *l, int walk_frames, int topple_frames, int twitch_frames, PeRe2LegsPose *out,
                      int (*rnd)(void *ctx), void *ctx) {
    memset(out, 0, sizeof *out);
    out->move = -1;
    if (!l->state) l->state = WALKS, l->move = l->walk, l->count = 0, l->blend = 7, l->left = (rnd(ctx) & 0x1F) + 10;
    else if (l->state == TOPPLES) l->state = TOPPLING, l->move = PE_RE2_LEGS_TOPPLE, l->count = 0, l->blend = 7;
    else if (l->state == DOWN) {
        l->state = TWITCHES, l->move = PE_RE2_LEGS_TWITCH, l->count = 0, l->blend = 7;
        l->left = (rnd(ctx) & 0x1F) + 10;
        if (rnd(ctx) & 1) { l->state = STILL; return; }
    } else if (l->state == RESTS) {
        l->left = (rnd(ctx) & 0x1F) + 60, l->state = RESTING;
        if (!(rnd(ctx) & 0xF)) { l->state = STILL; return; }
    }
    out->move = l->move;
    if (l->state >= RESTING) {   /* its first frame, unblended */
        if (l->state == RESTING && l->left-- == 0) l->state = TWITCHES;
        return;
    }
    const int walks = l->state == WALKS, frames = walks ? walk_frames : l->state == TOPPLING ? topple_frames : twitch_frames;
    out->own = walks, out->frame = l->count, out->blend = l->blend * 0x200;
    if (l->blend) l->blend--;
    const int over = ++l->count >= frames;
    if (over) l->count = 0;
    if (walks) {
        out->step = (rnd(ctx) & 7) + 10;
        if (l->left-- == 0) l->state = TOPPLES;
    } else {
        if (l->state == TOPPLING) out->step = 30;
        l->state += over;
    }
    out->stands = l->state < DOWN;
}
