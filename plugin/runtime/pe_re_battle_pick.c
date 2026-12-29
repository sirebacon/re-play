/* The picker of the player's own fights (pe_re_battle_pick.h). */
#include <stdio.h>
#include <string.h>

#include "pe_re_battle_pick.h"

static int chosen(const PeRePick *p) { return __builtin_popcount(p->on); }

static uint32_t nearest(const PeRePick *p) {
    const int n = p->count < p->most ? p->count : p->most;
    return n >= 32 ? 0xFFFFFFFFu : (1u << n) - 1;
}

void pe_re_pick_open(PeRePick *p, const uint8_t *slots, const double *across, int count, int most, unsigned held) {
    if (count > PE_RE_ENEMIES_MAX) count = PE_RE_ENEMIES_MAX;
    *p = (PeRePick){.count = count > 0 ? count : 0, .most = most, .held = held, .open = count > 0 && most > 0};
    for (int i = 0; i < p->count; i++) {
        int at = i;
        p->slot[i] = slots[i];
        while (at && across[p->row[at - 1]] > across[i]) p->row[at] = p->row[at - 1], at--;
        p->row[at] = (uint8_t)i;
    }
    while (p->at < p->count && p->row[p->at]) p->at++;
    p->on = nearest(p);
}

PeRePickStep pe_re_pick_step(PeRePick *p, unsigned held) {
    const unsigned pressed = held & ~p->held;
    p->held = held, p->did = 0;
    if (!p->open) return PE_RE_PICK_CANCEL;
    if (pressed & PE_RE_PICK_BACK) {
        p->open = 0;
        return PE_RE_PICK_CANCEL;
    }
    if (!(held & PE_RE_PICK_READY)) {
        p->open = 0;
        return p->on ? PE_RE_PICK_FIGHT : PE_RE_PICK_CANCEL;
    }
    const int way = !!(pressed & PE_RE_PICK_RIGHT) - !!(pressed & PE_RE_PICK_LEFT);
    if (way && p->count > 1) p->at = (p->at + way + p->count) % p->count, p->did = PE_RE_PICK_MOVED;
    if (pressed & PE_RE_PICK_SWITCH) {
        const uint32_t bit = 1u << p->row[p->at];
        if (!(p->on & bit) && chosen(p) >= p->most) p->did = PE_RE_PICK_REFUSED;
        else p->on ^= bit, p->did = PE_RE_PICK_SWITCHED;
    }
    if (pressed & PE_RE_PICK_EVERY) {                      /* all off once a fight could take no more */
        const int most = p->count < p->most ? p->count : p->most;
        p->on = chosen(p) >= most ? 0 : nearest(p);
        p->did = PE_RE_PICK_SWITCHED;
    }
    if (p->did) p->full = p->did == PE_RE_PICK_REFUSED;
    return PE_RE_PICK_ON;
}

int pe_re_pick_chosen(const PeRePick *p, uint8_t *slots, int max) {
    int n = 0;
    for (int i = 0; i < p->count && n < max; i++)
        if (p->on & (1u << i)) slots[n++] = p->slot[i];
    return n;
}

int pe_re_pick_marks(const PeRePick *p, uint32_t *on, uint32_t *off) {
    *on = *off = 0;
    if (!p->open) return -1;
    for (int i = 0; i < p->count; i++) *(p->on & (1u << i) ? on : off) |= 1u << p->slot[i];
    return p->slot[p->row[p->at]];
}

int pe_re_pick_view(const PeRePick *p, const char *(*name)(uint8_t slot), PeRePickView *v) {
    memset(v, 0, sizeof *v);
    if (!p->open) return 0;
    v->count = p->count, v->at = p->at, v->chosen = chosen(p), v->most = p->most, v->full = p->full;
    for (int i = 0; i < p->count; i++) {
        const char *is = name ? name(p->slot[p->row[i]]) : NULL;
        snprintf(v->card[i].name, sizeof v->card[i].name, "%s", is && *is ? is : "Enemy");
        v->card[i].on = p->on >> p->row[i] & 1;
        v->card[i].nearest = p->row[i] == 0;
    }
    return 1;
}

double pe_re_pick_across(const double eye[3], const double target[3], double x, double z) {
    const double ax = target[0] - eye[0], az = target[2] - eye[2], dx = x - eye[0], dz = z - eye[2];
    const double ahead = ax * dx + az * dz, right = az * dx - ax * dz;
    return right / (ahead > 1 ? ahead : 1);
}
