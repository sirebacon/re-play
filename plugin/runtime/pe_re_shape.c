/* See pe_re_shape.h. */
#include "pe_re_shape.h"

#include <stdlib.h>
#include <string.h>

void pe_re_shape_begin(PeReShape *s) {
    *s = (PeReShape){.on = 1, .root_y = 0x1000};
}

void pe_re_shape_move(PeReShape *s, unsigned part) {
    if (part < PE_RE_SHAPE_PARTS) s->moved |= 1u << part, s->shown |= 1u << part;
}

void pe_re_shape_place(PeReShape *s, unsigned part) {
    if (part < PE_RE_SHAPE_PARTS) s->placed_by = (uint8_t)(part + 1), s->moved = 0;
}

void pe_re_shape_darken(PeReShape *s, unsigned part, const uint8_t least[3]) {
    if (part >= PE_RE_SHAPE_PARTS) return;
    if (!(s->tinted >> part & 1)) s->tinted |= 1u << part, memset(s->rgb[part], 128, sizeof s->rgb[part]);
    for (int c = 0; c < 3; c++) if (s->rgb[part][c] > least[c]) s->rgb[part][c]--;
}

/* One coordinate with a shape blended in, as the PS1's GTE does it (GPF, then GPL, 12 bits): the weights are
 * signed 16-bit and may go past either end, each product is cut and the result held to 16 bits. */
static int16_t blend(int16_t was, int16_t shape, int16_t weight) {
    const int16_t rest = (int16_t)(0xFFF - weight);
    const int32_t v = ((rest * was) >> 12) + ((weight * shape) >> 12);
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

unsigned pe_re_shape_verts(const PeReShapes *data, const PeReShape *s, unsigned part, int16_t (*out)[3]) {
    if (part >= PE_RE_SHAPE_PARTS || !data->part[part].blocks) return 0;
    const PeReShapePart *p = &data->part[part];
    const int blended = s && s->on && (s->shown >> part & 1);
    memcpy(out, blended ? p->frame : p->base, p->verts * sizeof *out);
    for (unsigned b = 0; blended && b < p->blocks; b++) {
        const int16_t w = s->weight[part][b], (*f)[3] = p->frame + (size_t)(b + 1) * p->verts;
        if (!w) continue;
        for (unsigned i = 0; i < p->verts; i++)
            for (int c = 0; c < 3; c++) out[i][c] = blend(out[i][c], f[i][c], w);
    }
    return p->verts;
}

/* Part `bone`'s place blended by `by`'s weights; `all`: a weight of 0 is blended too, as the game does when it
 * places every part. */
static void place_by(const PeReShapes *data, const PeReShape *s, unsigned by, unsigned bone, int all, int32_t rel[3]) {
    const PeReShapePart *p = &data->part[by];
    for (int c = 0; c < 3; c++) rel[c] = data->place[bone][c];
    for (unsigned b = 0; b < p->blocks; b++) {
        const int16_t w = s->weight[by][b];
        if ((!w && !all) || p->place[b] >= data->places) continue;
        const int16_t *to = data->place[p->place[b] * data->bones + bone];
        for (int c = 0; c < 3; c++) rel[c] = blend((int16_t)rel[c], to[c], w);
    }
}

void pe_re_shape_places(const PeReShapes *data, const PeReShape *s, const int16_t *parent, unsigned bones,
                        int32_t (*rel)[3]) {
    if (!s || !s->on || !data->place) return;
    if (bones > data->bones) bones = data->bones;
    for (unsigned b = 1; b < bones; b++) {
        const int up = parent[b];
        if (up >= 0 && up < PE_RE_SHAPE_PARTS && (s->moved >> up & 1) && data->part[up].blocks)
            place_by(data, s, (unsigned)up, b, 0, rel[b]);
        else if (s->placed_by) place_by(data, s, s->placed_by - 1u, b, 1, rel[b]);
        if (b < PE_RE_SHAPE_PARTS && up >= 0 && up < PE_RE_SHAPE_PARTS && (s->follows >> b & 1))
            for (int c = 0; c < 3; c++) rel[b][c] = rel[b][c] * s->size[up][c] >> 12;
        if (b < PE_RE_SHAPE_PARTS) rel[b][1] += s->lift[b];
    }
}

void pe_re_ramp_start(PeReRamp *r) { *r = (PeReRamp){.on = 1}; }

int pe_re_ramp_step(PeReShape *s, unsigned part, const PeReShapeRamp *steps, unsigned n, PeReRamp *r) {
    if (!r->on || part >= PE_RE_SHAPE_PARTS) return 0;
    if (r->step >= n) { r->on = 0; return 0; }
    const PeReShapeRamp *st = &steps[r->step];
    if (r->waited < st->wait) { r->waited++; return 1; }
    if (r->block < st->first) r->block = st->first;
    if (st->then & PE_RE_RAMP_SHOWS) s->hidden &= ~(1u << part);
    int16_t *w = &s->weight[part][r->block < PE_RE_SHAPE_BLOCKS ? r->block : PE_RE_SHAPE_BLOCKS - 1];
    const int now = *w + st->by;
    *w = (int16_t)(now > 32767 ? 32767 : now < -32768 ? -32768 : now);
    pe_re_shape_move(s, part);
    if (st->by >= 0 ? *w < 0x1000 : *w > 0) return 1;
    if (r->block < st->last) { r->block++; return 1; }
    if (st->then & PE_RE_RAMP_CLEARS)
        for (unsigned b = 0; b < st->last && b < PE_RE_SHAPE_BLOCKS; b++) s->weight[part][b] = 0;
    if (st->then & PE_RE_RAMP_HIDES) s->hidden |= 1u << part;
    r->step++, r->block = 0, r->waited = 0;
    if (r->step >= n) r->on = 0;
    return 1;
}

void pe_re_drift_step(const PeReDriftRule *r, PeReDrift *d) {
    const int was = d->push;
    if (d->at > d->to) d->push = -1;
    if (d->at < d->to) d->push = 1;
    if (was && d->push == -was && r->keep_den) d->pace = (int16_t)(d->pace * r->keep_num / r->keep_den);
    if (d->at == d->to && abs(d->pace) < r->settle) d->push = 0, d->pace = 0;
    d->pace = (int16_t)(d->pace + d->push);
    const int at = d->at + d->pace;
    d->at = (int8_t)(at > r->hi ? r->hi : at < r->lo ? r->lo : at);
}

void pe_re_shapes_free(PeReShapes *data) {
    for (unsigned p = 0; p < PE_RE_SHAPE_PARTS; p++)
        free(data->part[p].base), free(data->part[p].frame), free(data->part[p].order);
    free(data->place);
    memset(data, 0, sizeof *data);
}

const int16_t *pe_re_shape_nodded(const PeReShape *s, const int16_t *frame, unsigned parts, int16_t *out) {
    if (!s || !s->nod.part || s->nod.part >= parts || (!s->nod.yaw && !s->nod.pitch)) return frame;
    memcpy(out, frame, (3 + 3 * (size_t)parts) * sizeof *out);
    int16_t *turn = out + 3 + 3 * s->nod.part;
    turn[1] = (int16_t)(turn[1] + s->nod.yaw), turn[2] = (int16_t)(turn[2] + s->nod.pitch);
    return out;
}
