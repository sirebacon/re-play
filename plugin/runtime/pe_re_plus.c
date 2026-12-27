/* The points bought for each owned weapon. See pe_re_plus.h. */
#include "pe_re_plus.h"

#include <string.h>

#include "pe_bytes.h"

static int16_t within(int v) { return (int16_t)(v < 0 ? 0 : v > PE_RE_PLUS_MAX ? PE_RE_PLUS_MAX : v); }

void pe_re_plus_take(int16_t plus[3], const int16_t now[3], const int16_t base[3]) {
    for (int k = 0; k < 3; k++) plus[k] = within(now[k] - base[k]);
}

void pe_re_plus_put(const int16_t plus[3], int16_t stats[3]) {
    for (int k = 0; k < 3; k++) if (plus[k]) stats[k] = within(stats[k] + plus[k]);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static int16_t stat_of(const uint8_t *r, int k) { return within((int16_t)pe_le16(r + 2 + 2 * k)); }

static void put_record(uint8_t *r, unsigned item, const int16_t plus[3]) {
    if (!item || (!plus[0] && !plus[1] && !plus[2])) return;
    put16(r, item);
    for (int k = 0; k < 3; k++) put16(r + 2 + 2 * k, (uint16_t)plus[k]);
}

void pe_re_plus_encode(const PeReProgress *p, uint8_t out[PE_RE_PLUS_SIZE]) {
    memset(out, 0, PE_RE_PLUS_SIZE);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) put_record(out + 8 * i, p->weapons[i].item, p->weapons[i].plus);
    put_record(out + 8 * PE_RE_OWNED_WEAPONS, PE_RE_PLUS_MELEE, p->melee_plus);
}

void pe_re_plus_decode(const uint8_t in[PE_RE_PLUS_SIZE], PeReProgress *p) {
    memset(p->melee_plus, 0, sizeof p->melee_plus);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) memset(p->weapons[i].plus, 0, sizeof p->weapons[i].plus);
    for (const uint8_t *r = in; r < in + PE_RE_PLUS_SIZE; r += 8) {
        const unsigned item = pe_le16(r);
        int16_t *to = item == PE_RE_PLUS_MELEE ? p->melee_plus : NULL;
        for (int i = 0; item && !to && i < PE_RE_OWNED_WEAPONS; i++)
            if (p->weapons[i].item == item) to = p->weapons[i].plus;
        for (int k = 0; to && k < 3; k++) to[k] = stat_of(r, k);
    }
}

void pe_re_plus_merge(uint8_t into[PE_RE_PLUS_SIZE], const uint8_t from[PE_RE_PLUS_SIZE]) {
    for (const uint8_t *r = from; r < from + PE_RE_PLUS_SIZE; r += 8) {
        const unsigned item = pe_le16(r);
        uint8_t *same = NULL, *empty = NULL;
        for (uint8_t *q = into; item && q < into + PE_RE_PLUS_SIZE; q += 8) {
            if (!same && pe_le16(q) == item) same = q;
            if (!empty && !pe_le16(q)) empty = q;
        }
        uint8_t *to = same ? same : empty;
        if (!to) continue;
        int16_t most[3];
        for (int k = 0; k < 3; k++) {
            const int16_t a = stat_of(r, k), b = same ? stat_of(same, k) : 0;
            most[k] = a > b ? a : b;
        }
        put_record(to, item, most);
    }
}
