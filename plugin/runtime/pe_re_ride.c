/* Effects that ride on a part of the player's body (pe_re_ride.h). RE-Play's own code. */
#include <string.h>

#include "pe_re_ride.h"

void pe_re_riders_clear(PeReRiders *r) {
    if (r) memset(r, 0, sizeof *r);
}

static int runs(const PeReEspPool *pool, const PeReRider *k) {
    const PeReEspWork *w = &pool->slot[k->slot];
    return (w->Be_flg & PE_RE_ESP_RUN) && w->Id == k->id && w->Type == k->type;
}

int pe_re_riders_add(PeReRiders *r, const PeReEspPool *pool, unsigned slot, unsigned part, const int32_t at[3]) {
    if (!r || !pool || !at || slot >= PE_RE_ESP_SLOTS || part > 0xFF || !(pool->slot[slot].Be_flg & PE_RE_ESP_RUN)) return 0;
    int k = 0;
    for (; k < PE_RE_RIDERS_MAX && r->rider[k].on && runs(pool, &r->rider[k]); k++) {}
    if (k == PE_RE_RIDERS_MAX) {            /* all riding: the oldest gives way */
        memmove(&r->rider[0], &r->rider[1], (PE_RE_RIDERS_MAX - 1) * sizeof r->rider[0]);
        k = PE_RE_RIDERS_MAX - 1;
    }
    PeReRider *n = &r->rider[k];
    *n = (PeReRider){1, (uint8_t)slot, pool->slot[slot].Id, pool->slot[slot].Type, (uint8_t)part, {at[0], at[1], at[2]}};
    return 1;
}

int pe_re_riders_step(PeReRiders *r, PeReEspPool *pool, PeReRideAt where, void *ctx) {
    int carried = 0;
    for (int i = 0; r && pool && where && i < PE_RE_RIDERS_MAX; i++) {
        PeReRider *k = &r->rider[i];
        if (!k->on) continue;
        if (!runs(pool, k)) { k->on = 0; continue; }
        int32_t now[3];
        if (!where(ctx, k->part, now)) continue;
        const int32_t d[3] = {now[0] - k->at[0], now[1] - k->at[1], now[2] - k->at[2]};
        memcpy(k->at, now, sizeof now);
        if (!d[0] && !d[1] && !d[2]) continue;
        for (unsigned j = 0; j < PE_RE_ESP_SLOTS; j++) {
            /* the effect and the children it started with itself (one for each of its move groups, ESP.C Esp_call) */
            PeReEspWork *w = &pool->slot[j];
            if (j != k->slot && !(w->Wk_no == k->slot && j < k->slot && (w->Be_flg & PE_RE_ESP_RUN) &&
                                  w->Id == k->id && w->Type == k->type))
                continue;
            /* its place is its matrix's translation, plus Hot through the matrix, plus what it moved itself
             * (Esp_pos_matrix); one that takes its matrix again each frame (Be_flg 0x800) loses a moved
             * translation, so Hot moves instead (it started on no matrix: Hot is its place). Pos too, for a
             * frame drawn before it moves. */
            if (w->Be_flg & 0x800)
                w->Hot_x = (int16_t)(w->Hot_x + d[0]), w->Hot_y = (int16_t)(w->Hot_y + d[1]), w->Hot_z = (int16_t)(w->Hot_z + d[2]);
            else
                for (int c = 0; c < 3; c++) w->t[c] += d[c];
            w->Pos_x = (int16_t)(w->Pos_x + d[0]), w->Pos_y = (int16_t)(w->Pos_y + d[1]), w->Pos_z = (int16_t)(w->Pos_z + d[2]);
        }
        carried++;
    }
    return carried;
}
