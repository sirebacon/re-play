/* A person something comes out of (pe_re_carrier.h). RE-Play's own code. */
#include <string.h>
#include "pe_re_carrier.h"

enum { FULL = 4096 };

void pe_re_carrier_reset(PeReCarrier *c, const PeReCarrierRule *rule) {
    memset(c, 0, sizeof *c);
    c->rule = rule;
}

/* both parts take their weights: the first places what hangs on it */
static void blend(const PeReCarrierRule *r, PeReShape *s) {
    pe_re_shape_move(s, r->part[0]), pe_re_shape_place(s, r->part[0]);
    pe_re_shape_move(s, r->part[1]);
}
static void weigh(const PeReCarrierRule *r, PeReShape *s, int16_t weight) {
    for (int i = 0; i < 2; i++)
        if (r->part[i] < PE_RE_SHAPE_PARTS && r->block < PE_RE_SHAPE_BLOCKS) s->weight[r->part[i]][r->block] = weight;
    blend(r, s);
}

int pe_re_carrier_place(PeReCarrier *c, PeReShape *s, uint16_t *type) {
    const PeReCarrierRule *r = c->rule;
    if (!r || c->placed) return 0;
    c->placed = 1;
    if (!(r->opened && (*type & r->opened))) return 0;
    if (!s->on) pe_re_shape_begin(s);
    weigh(r, s, FULL);
    c->phase = PE_RE_CARRIER_OVER, c->stage = 0, c->full = c->out = 1;   /* its own repaint is the body's now (Spl_in40, Spl_in44) */
    *type = (uint16_t)(*type | r->opened_adds);
    return 1;
}

void pe_re_carrier_begin(PeReCarrier *c, PeReShape *s) {
    const PeReCarrierRule *r = c->rule;
    if (!r) return;
    c->placed = 1;
    c->phase = PE_RE_CARRIER_CLIP, c->stage = 0, c->full = 0, c->out = 1, c->count = 0;
    memset(c->beaten, 0, sizeof c->beaten);
    if (!s->on) pe_re_shape_begin(s);
    weigh(r, s, r->first_weight);
}

static int on_beat(const PeReCarrierBeat *b, unsigned at) {
    if (at < b->from || at > b->to) return 0;
    return !b->every || (at - b->from) % b->every < (unsigned)(b->lasting ? b->lasting : 1);
}

static void beat(PeReCarrier *c, PeReShape *s, unsigned i, const PeReCarrierHost *h) {
    const PeReCarrierRule *r = c->rule;
    const PeReCarrierBeat *b = &r->beat[i];
    switch (b->what) {
    case PE_RE_CARRIER_WEIGHT:
        for (int k = 0; k < 2; k++) {
            int16_t *w = &s->weight[r->part[k]][r->block];
            *w = (int16_t)(*w + b->by);
        }
        blend(r, s);
        break;
    case PE_RE_CARRIER_FILL:
        if (c->full) break;
        for (int k = 0; k < 2; k++) {
            int16_t *w = &s->weight[r->part[k]][r->block];
            *w = (int16_t)(*w + b->by);
            if (*w > FULL) {
                *w = FULL;
                if (!k) c->full = 1;
            }
        }
        blend(r, s);
        break;
    case PE_RE_CARRIER_BLOOD: {
        const unsigned n = i < sizeof c->beaten / sizeof *c->beaten ? c->beaten[i]++ : 0;
        const int ofs[3] = {b->at[0] + b->per[0] * (int)n, b->at[1] + b->per[1] * (int)n, b->at[2] + b->per[2] * (int)n};
        if (h && h->blood) h->blood(h->ctx, r->part[0], ofs, b->bit, b->turn);
        break;
    }
    case PE_RE_CARRIER_PAINT:
        if (b->by >= 0 && b->by <= PE_RE_CARRIER_STAGES) c->stage = (uint8_t)b->by;
        break;
    case PE_RE_CARRIER_SIGNAL:
    case PE_RE_CARRIER_NUDGE:
        if (h && h->inside_step) h->inside_step(h->ctx, r->inside, b->what == PE_RE_CARRIER_SIGNAL ? b->by : -1, b->by);
        break;
    }
}

int pe_re_carrier_step(PeReCarrier *c, PeReShape *s, unsigned frame, int ended, const PeReCarrierHost *h) {
    const PeReCarrierRule *r = c->rule;
    if (!r) return 0;
    if (c->phase == PE_RE_CARRIER_CLIP) {
        for (unsigned i = 0; i < r->beats; i++) if (on_beat(&r->beat[i], frame)) beat(c, s, i, h);
        if (ended) {
            c->phase = r->countdown ? PE_RE_CARRIER_COUNTING : PE_RE_CARRIER_OVER;
            c->count = r->countdown;
        }
        return 1;
    }
    if (c->phase == PE_RE_CARRIER_COUNTING) {
        for (unsigned i = r->beats; i < (unsigned)r->beats + r->after; i++) if (on_beat(&r->beat[i], c->count)) beat(c, s, i, h);
        if (!c->count) c->phase = PE_RE_CARRIER_OVER;
        else c->count--;
        return 1;
    }
    return 0;
}

const PeReRepaint *pe_re_carrier_paint(const PeReCarrier *c) {
    return c->rule && c->stage ? c->rule->paint[c->stage - 1] : NULL;
}

int pe_re_carrier_shown(const PeReCarrier *c) { return c->rule && c->out; }
