#include "pe_re_quick_turn.h"

#include <string.h>

static const PeReQuickTurnRule k_rule = {.frames = 12, .half = 2048};

const PeReQuickTurnRule *pe_re_quick_turn_rule(void) { return &k_rule; }

int pe_re_quick_turn_step(PeReQuickTurn *q, const PeReQuickTurnRule *r, int back, int run, int *turn) {
    int dummy;
    if (!turn) turn = &dummy;
    *turn = 0;
    if (!q) return 0;
    const int both = back && run;
    if (!q->left && r && r->frames > 0 && both && !q->held) q->left = r->frames, q->done = 0;
    q->held = both;
    if (!q->left || !r || r->frames <= 0) return q->left = 0, 0;
    /* even steps that add up to exactly half a turn */
    const int step = (int)((long long)r->half * (r->frames - q->left + 1) / r->frames) - q->done;
    q->done += step, q->left--;
    *turn = step;
    return 1;
}

void pe_re_quick_turn_reset(PeReQuickTurn *q) {
    if (!q) return;
    memset(q, 0, sizeof *q);
    q->held = 1;                /* a pad still held through a door or a scene doesn't turn her: press again */
}
