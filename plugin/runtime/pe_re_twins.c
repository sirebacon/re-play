#include "pe_re_twins.h"

#include <stddef.h>
#include <string.h>

void pe_re_twins_reset(PeReTwins *t, const PeReTwinRule *rule) {
    *t = (PeReTwins){.rule = rule && rule->pairs && rule->pairs <= PE_RE_TWINS_MAX ? rule : NULL};
}

int pe_re_twins_step(PeReTwins *t, uint16_t *type) {
    const PeReTwinRule *r = t->rule;
    if (!r) return 0;
    if (!t->placed) {
        t->placed = 1;
        if (*type & r->placed_turned) {               /* placed after it turned: the twins in place from the start */
            *type = (uint16_t)(*type & ~r->placed_turned);
            t->phase = PE_RE_TWIN_TURNED, t->level = 0;
            return 0;
        }
    }
    if (t->phase == PE_RE_TWIN_TURNED || !(*type & r->turns)) return 0;
    const unsigned step = r->step ? r->step : 1;
    if (t->phase == PE_RE_TWIN_OWN) {
        t->level = (uint8_t)(t->level + step >= r->half ? r->half : t->level + step);
        if (t->level == r->half) t->phase = PE_RE_TWIN_GOING;      /* they meet, and change places this frame */
    }
    if (t->phase == PE_RE_TWIN_GOING) {
        t->level = (uint8_t)(t->level <= step ? 0 : t->level - step);
        if (!t->level) {
            t->phase = PE_RE_TWIN_TURNED;
            *type = (uint16_t)(*type & ~r->turns);
        }
    }
    return 1;
}

void pe_re_twins_look(const PeReTwins *t, PeReTwinLook *out) {
    memset(out, 0, sizeof *out);
    const PeReTwinRule *r = t->rule;
    if (!r) return;
    out->n = r->pairs, out->blend = r->blend;
    for (unsigned i = 0; i < r->pairs; i++) {
        PeReTwinPart *p = &out->at[i];
        const uint8_t own = r->part[i], twin = r->twin[i];
        if (twin < 32) out->twins |= 1u << twin;
        p->part = own;
        switch (t->phase) {
        case PE_RE_TWIN_OWN:
            p->solid = own, p->solid_level = (uint8_t)(r->full - t->level);
            p->ghost = t->level ? (uint8_t)(twin + 1) : 0, p->ghost_level = t->level;
            break;
        case PE_RE_TWIN_GOING:
            p->solid = twin, p->solid_level = (uint8_t)(r->full - t->level);
            p->ghost = t->level ? (uint8_t)(own + 1) : 0, p->ghost_level = t->level;
            break;
        default:
            p->solid = twin, p->solid_level = r->full;
            break;
        }
    }
}

const PeReTwinPart *pe_re_twin_at(const PeReTwinLook *look, unsigned part) {
    for (unsigned i = 0; look && i < look->n; i++)
        if (look->at[i].part == part) return &look->at[i];
    return NULL;
}
