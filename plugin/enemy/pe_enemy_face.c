/* Game-neutral face steps: see pe_enemy_face.h */
#include "pe_enemy_face.h"

#include <stdlib.h>
#include <string.h>

void pe_swing_begin(const PeSwing *s, PeSwingState *st) {
    st->down = 0, st->speed = s->up.add, st->capped = 0;
}

int pe_swing_step(const PeSwing *s, PeSwingState *st, int weight) {
    const PeSwingLeg *leg = st->down ? &s->down : &s->up;
    weight += st->down ? -st->speed : st->speed;
    if (st->speed < leg->top && !st->capped) {
        st->speed += leg->add;
        if (st->speed >= leg->top) st->capped = 1, st->speed = leg->top;
    }
    if (st->down ? weight < leg->turn : weight > leg->turn) {
        st->speed -= leg->add;
        if (st->speed < 0) {
            st->down = !st->down, st->capped = 0;
            st->speed = (st->down ? &s->down : &s->up)->add;
        }
    }
    return weight;
}

void pe_wander_target(PeWanderState *s, int a, int b) { s->to[0] = a, s->to[1] = b; }

void pe_wander_step(const PeWander *w, PeWanderState *s) {
    for (int k = 0; k < 2; k++) {
        const int was = s->push[k];
        if (s->at[k] > s->to[k]) s->push[k] = -1;
        if (s->at[k] < s->to[k]) s->push[k] = 1;
        if (was && s->push[k] == -was && w->keep_den) s->speed[k] = s->speed[k] * w->keep_num / w->keep_den;
        if (s->at[k] == s->to[k] && abs(s->speed[k]) < w->stop) s->push[k] = 0, s->speed[k] = 0;
        s->speed[k] += s->push[k];
        s->at[k] += s->speed[k];
        if (s->at[k] > w->hi) s->at[k] = w->hi;
        if (s->at[k] < w->lo) s->at[k] = w->lo;
    }
}

void pe_face_reset(PeFace *f) { memset(f, 0, sizeof *f); }

int pe_face_weight_due(PeFace *f, int t) {
    if (t < 0 || t >= PE_FACE_TARGETS || f->weight[t] == f->sent_weight[t]) return 0;
    f->sent_weight[t] = f->weight[t], f->sends++;
    return 1;
}

int pe_face_shift_due(PeFace *f, int g) {
    if (g < 0 || g >= PE_FACE_GROUPS || (f->shift[g][0] == f->sent_shift[g][0] && f->shift[g][1] == f->sent_shift[g][1]))
        return 0;
    f->sent_shift[g][0] = f->shift[g][0], f->sent_shift[g][1] = f->shift[g][1], f->sends++;
    return 1;
}

void pe_face_resend(PeFace *f) {
    for (int t = 0; t < PE_FACE_TARGETS; t++) f->sent_weight[t] = f->weight[t] + 1;
    for (int g = 0; g < PE_FACE_GROUPS; g++) f->sent_shift[g][0] = f->shift[g][0] + 1;
}
