/* What a run is ranked by. See pe_re_run.h. */
#include "pe_re_run.h"

#include <string.h>

#include "pe_bytes.h"

void pe_re_run_restart(PeReRunTimer *t) { t->started = 0; }

void pe_re_run_add(PeReProgress *p, unsigned blanks) {
    p->run.time = blanks > UINT32_MAX - p->run.time ? UINT32_MAX : p->run.time + blanks;
}

void pe_re_run_time(PeReRunTimer *t, PeReProgress *p, uint32_t now, int counts) {
    if (t->started && counts) pe_re_run_add(p, now - t->last);
    t->last = now, t->started = 1;
}

void pe_re_run_held(PeReProgress *p, const PeReItemRules *rules) {
    if (!p->equipped_weapon || !rules || !rules->is_unlimited) return;
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) {
        const PeReOwnedWeapon *w = &p->weapons[i];
        if (w->item == p->equipped_weapon && !w->stored && rules->is_unlimited(w->item, w->loaded))
            pe_re_flag_set(&p->flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO, 1);
    }
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

void pe_re_run_encode(const PeReProgress *p, uint8_t out[PE_RE_RUN_SIZE]) {
    memset(out, 0, PE_RE_RUN_SIZE);
    if (!p->run.known) return;
    out[0] = 1;
    put16(out + 2, p->run.recoveries);
    put16(out + 4, p->run.time & 0xFFFF), put16(out + 6, p->run.time >> 16);
    put16(out + 8, p->save_count);
}

void pe_re_run_decode(const uint8_t in[PE_RE_RUN_SIZE], PeReProgress *p) {
    memset(&p->run, 0, sizeof p->run);
    if (in[0] != 1 || pe_le16(in + 8) != p->save_count) return;
    p->run.known = 1;
    p->run.recoveries = (uint16_t)pe_le16(in + 2);
    p->run.time = (uint32_t)pe_le32(in + 4);
}
