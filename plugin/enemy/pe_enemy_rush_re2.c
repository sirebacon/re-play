/* See pe_enemy_rush_re2.h. */
#include "pe_enemy_rush_re2.h"

/* Goto00_ck: 0 when she is within `step` of its facing */
static int before(int bearing, int step) { return bearing >= -step && bearing < step; }

int pe_re2_rush_starts(int after, double dist, int bearing, int (*rnd)(void *ctx), void *ctx) {
    static const struct { int within, one_in; } k_after[] = {{4000, 16}, {4000, 4}, {5000, 8}};
    return before(bearing, 0x200) && dist < k_after[after].within && !(rnd(ctx) & (k_after[after].one_in - 1));
}
int pe_re2_rush_takes(double dist, int bearing) { return before(bearing, 0x100) && dist < 1800; }

void pe_re2_rush_begin(PeRe2Rush *r) { *r = (PeRe2Rush){.on = 1}; }

int pe_re2_rush_step(PeRe2Rush *r, int frames, const int16_t *speed, int go[2], int *turn, int *takes) {
    enum { REACHES = 18 };
    const int at = r->frame++, over = r->frame >= frames;
    if (at & 1) r->spd[0] >>= 2;                           /* every other frame it only slides on */
    else for (int k = 0; k < 2; k++) {
        const int now = speed ? speed[3 * at + 2 * k] : 0;
        r->spd[k] = now - r->base[k], r->base[k] = now;
    }
    go[0] = r->spd[0], go[1] = r->spd[1];
    *takes = !over && r->frame >= REACHES;
    *turn = *takes ? 0 : at ? 0x10 : 0x80 + 0x10;
    if (over) r->on = 0;
    return at;
}
