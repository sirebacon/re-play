/* RE2's effects of a hit that run over frames (read for behaviour, no RE2 code copied). */
#include "pe_enemy_hits_re2.h"

#include <math.h>
#include <stddef.h>

enum { QUIET, SPARKS, BURSTS };
enum { LICKER = 0x22, ALLIGATOR = 0x23, LICKER2 = 0x24, SPIDER = 0x25, ADULT_G = 0x28, MR_X = 0x2A, TYRANT = 0x2B,
       G1 = 0x30, G2 = 0x31, G3 = 0x33, G4 = 0x34 };

/* Dm_eff_spark's Spark_tbl: the frame a spark comes, its part and where on it. Frames not listed have none. */
typedef struct { uint8_t frame, part; int16_t ofs[3]; } Spark;
typedef struct { uint16_t size; uint8_t frames, count; const Spark *spark; } Sparks;
static const Spark k_licker[] = {{5, 6, {0, 100, 100}}, {7, 15, {-100, 0, -100}}, {9, 1, {-200, 0, 200}},
                                 {12, 2, {-300, -600, -200}}, {16, 20, {0, 0, 0}}};
static const Spark k_alligator[] = {{1, 0, {3100, -800, 0}}, {3, 7, {2500, -100, -200}}, {5, 0, {2000, -100, -1400}},
                                    {10, 5, {900, 600, 800}}, {12, 8, {-300, 600, 200}}, {14, 3, {400, 0, 0}},
                                    {16, 0, {1000, -1000, 1000}}, {21, 0, {1700, -900, 600}}};
static const Spark k_mr_x[] = {{3, 0, {-500, 0, 0}}, {5, 0, {300, 0, 0}}, {7, 5, {-500, 100, 0}}, {9, 7, {-400, -500, 100}},
                               {12, 8, {350, -400, 100}}, {15, 10, {0, 0, -100}}, {21, 3, {300, -200, 0}}, {23, 4, {350, 500, 100}}};
static const Spark k_tyrant[] = {{3, 5, {600, -500, -400}}, {5, 13, {100, -200, 0}}, {7, 2, {100, -300, 0}}, {10, 5, {-400, 0, -200}},
                                 {12, 19, {0, 500, 0}}, {16, 6, {0, 0, 300}}, {18, 14, {-100, -100, -200}}, {21, 4, {300, -300, 200}}};
#define SPARKS_OF(size, frames, table) {size, frames, sizeof table / sizeof *table, table}
static const Sparks *sparks_of(int kind) {
    static const Sparks licker = SPARKS_OF(0x1000, 16, k_licker), alligator = SPARKS_OF(0x1800, 24, k_alligator),
                        mr_x = SPARKS_OF(0x1000, 24, k_mr_x), tyrant = SPARKS_OF(0x1400, 21, k_tyrant);
    return kind == LICKER || kind == LICKER2 ? &licker : kind == ALLIGATOR ? &alligator : kind == MR_X ? &mr_x :
           kind == TYRANT ? &tyrant : NULL;
}

/* EM23.C Blood_tbl: the Alligator bleeds from these, all but a shotgun's from the first eight */
enum { POINTS = 24, NEAR_POINTS = 8, POINT_DIR = -2500 };
static const struct { int16_t ofs[3]; uint8_t part; } k_point[POINTS] = {
    {{2300, -300, 400}, 7}, {{1900, -500, 400}, 7}, {{1200, -600, 800}, 7}, {{500, -200, 1200}, 7},
    {{1600, -600, 100}, 7}, {{1800, -400, -300}, 7}, {{2600, 0, -300}, 7}, {{800, -400, -900}, 7},
    {{1700, 500, -900}, 6}, {{200, 100, 500}, 4}, {{600, 300, 0}, 10}, {{700, 0, 1300}, 6},
    {{1000, 700, 800}, 6}, {{2000, 900, -100}, 6}, {{2000, 200, 0}, 6}, {{3800, 500, 0}, 6},
    {{3200, 300, 500}, 6}, {{3300, 300, 200}, 6}, {{3100, 300, -300}, 6}, {{900, 500, -1000}, 5},
    {{600, 1200, 800}, 3}, {{-400, 800, 200}, 8}, {{700, -400, 1200}, 5}, {{1300, 0, 1300}, 6}};

static int roll(const PeRe2HitHost *h) { return h->rnd(h->ctx) & 0xFF; }
static int either(const PeRe2HitHost *h) { return (int8_t)roll(h); }          /* (SCHAR)Rnd(): -128 to 127 */

/* Dm_eff_blood */
static void points(const PeRe2HitHost *h, int count, int of, uint32_t size) {
    while (count-- > 0) {
        const int n = roll(h) % of, dir = POINT_DIR + either(h) * 16;
        h->on(h->ctx, 6u << 16 | size, dir, k_point[n].part, k_point[n].ofs);
    }
}
/* Dm_eff_3handgun: a burst's rounds bleed at one point, about it */
static void burst_round(PeRe2Hits *s, const PeRe2HitHost *h) {
    int16_t ofs[3];
    if (!s->again) s->point = roll(h) % NEAR_POINTS;
    s->again = 4;
    for (int k = 0; k < 3; k++) ofs[k] = (int16_t)(k_point[s->point].ofs[k] + roll(h) * 2 - 0x7F);
    h->on(h->ctx, 0x62800, POINT_DIR, k_point[s->point].part, ofs);
}
/* Dm_eff_Frame: four about its head */
static void flames(const PeRe2HitHost *h, uint32_t what) {
    static const struct { int16_t ofs[3]; uint16_t size; } k_at[4] = {
        {{0, -0x190, 0}, 0x2000}, {{0x12C, -0x12C, 0x384}, 0x2000}, {{-0x258, -0xC8, -0x3E8}, 0x2000}, {{-0x190, -0x190, 0xC8}, 0x2800}};
    for (int i = 0; i < 4; i++) {
        const int16_t ofs[3] = {(int16_t)(k_at[i].ofs[0] + either(h) * 2), k_at[i].ofs[1], k_at[i].ofs[2]};
        h->on(h->ctx, what | k_at[i].size, either(h) * 16, 7, ofs);
    }
}

static unsigned alligator_hit(PeRe2Hits *s, int weapon, const PeRe2HitHost *h) {
    switch (weapon) {
    case 2: case 3: case 5: case 6: case 13: case 15: points(h, 1, NEAR_POINTS, 0x2800); break;
    case 4: burst_round(s, h); break;
    case 7: case 8: s->runs = BURSTS, s->last = weapon == 7 ? 4 : 6; break;
    case 11: s->grey = 0x60, flames(h, 0x4090000); break;
    case 14: s->grey = 0x60, s->runs = SPARKS; break;
    case 18: points(h, 4, NEAR_POINTS, 0x2800); break;
    case 9: case 10: case 16: case 17: case 19: s->grey = 0x60, flames(h, 0x5040000); break;
    default: break;
    }
    return PE_RE2_HIT_BLOOD | PE_RE2_HIT_ELEMENT;
}

/* EM33.C Em33_dmg_nml00 with Set_blood_ofs: two sprays at a part the blow's height picks, a level one's the second */
static unsigned g3_hit(int weapon, int to_her, const PeRe2HitHost *h) {
    enum { LEVEL_PART = 1 };
    static const uint8_t k_type[19] = {0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 1, 0, 0};
    for (int i = 0; weapon > 1 && weapon < 20 && i < 2; i++) {
        const int ofs[3] = {i ? -100 : 300, 0, 0};
        const int16_t own[3] = {(int16_t)ofs[0], 0, 0};
        const int type = k_type[weapon - 1];
        if (type == 2) h->on(h->ctx, 0x5041800, to_her, LEVEL_PART, own);
        else h->by(h->ctx, type ? 0x12000 : 0x11800, to_her, LEVEL_PART, PE_RE2_BY_PART, ofs);
    }
    return PE_RE2_HIT_BLOOD;
}

static int has_line(int kind) { return kind == ADULT_G || kind == G1 || kind == G2 || kind == G3 || kind == G4; }

unsigned pe_re2_hit(PeRe2Hits *s, int kind, int weapon, int dead, int to_her, const PeRe2HitHost *h) {
    static const int16_t middle[3] = {0, -100, 0};
    s->at = 0;                                              /* (Dm_eff_rtn: what still goes on starts over) */
    if (has_line(kind) && (weapon == 5 || weapon == 6) && !(kind == ADULT_G && s->line))
        s->line = 1, s->along = 0, s->to_her = to_her;
    switch (kind) {
    case LICKER: case LICKER2:
        if (weapon == 14) s->runs = SPARKS;
        if (weapon == 11 && s->grey != 0x48) s->grey = 0x58;
        if (weapon == 10 || weapon == 14 || weapon == 16 || weapon == 17 || weapon == 19) s->grey = 0x48;
        return PE_RE2_HIT_ELEMENT;
    case ALLIGATOR: return alligator_hit(s, weapon, h);
    case MR_X: case TYRANT:
        if (weapon != 14) return 0;
        s->runs = SPARKS;
        return PE_RE2_HIT_BLOOD | PE_RE2_HIT_ELEMENT;
    case SPIDER:                                            /* Em25_dm_spark, Em25_Die_spark */
        if (weapon != 14) return 0;
        s->sparks = dead ? 30 : 20;
        if (!dead) h->on(h->ctx, 0x40C1000, 0, 0, middle);
        return PE_RE2_HIT_ELEMENT;
    case G3: return dead ? 0 : g3_hit(weapon, to_her, h);
    default: return 0;
    }
}

void pe_re2_hits_bite(PeRe2Hits *s, int to_it) { s->bite = 1, s->to_it = to_it; }

static void goes_on(PeRe2Hits *s, int kind, const PeRe2HitHost *h) {
    const Sparks *k = sparks_of(kind);
    s->at++;
    if (s->runs == BURSTS) {
        points(h, 1, POINTS, 0x3000), points(h, 1, POINTS, 0x3000);
        if (s->at >= s->last) s->runs = QUIET;
        return;
    }
    for (int i = 0; k && i < k->count; i++)
        if (k->spark[i].frame == s->at) h->on(h->ctx, 0x6000000u | (uint32_t)(k->size + roll(h) * 2), 0, k->spark[i].part, k->spark[i].ofs);
    if (!k || s->at >= k->frames) s->runs = QUIET;
}

/* EM25_S0.C Em25_spark_move: every other frame, at three of eight places */
static void spider_sparks(PeRe2Hits *s, const PeRe2HitHost *h) {
    static const uint8_t k_part[8] = {0, 3, 6, 9, 11, 0, 16, 19};
    static const int16_t over[3] = {0, -100, 0};
    if (!(--s->sparks & 1)) return;
    for (int i = 0; i < 3; i++) {
        const unsigned part = k_part[roll(h) & 7];
        if (h->has(h->ctx, part)) h->on(h->ctx, 0x6001000, 0, part, over);
    }
}

/* Em28_mgdm, and Em30_mgdm with Em31_mgdm, Em33_magdmg and Em34_mgdm: spots along the line from her through it, farther
 * and smaller, every other one strewn about its place */
static void magnum_line(PeRe2Hits *s, int kind, const PeRe2HitHost *h) {
    const int adult = kind == ADULT_G, step = adult ? 200 : 100, spots = adult ? 4 : 8;
    const unsigned part = adult ? 0 : kind == G1 || kind == G2 ? 2 : 9;
    const double a = s->to_her * 3.14159265358979323846 / 2048;
    const int from = s->along * step + (adult ? 200 : 0);
    for (int i = 0; i < spots; i++, s->along++) {
        const int out = from + i * step, less = adult ? 160 : i == 7 ? 30 : 36;
        int ofs[3] = {(int)lround(-out * cos(a)), adult ? 0 : 200, (int)lround(out * sin(a))};
        uint32_t what = adult ? 9 : 1;
        if (i & 1) {
            ofs[0] += 0x80 - roll(h), ofs[2] += 0x80 - roll(h);
            what -= (uint32_t)(roll(h) & 1);
        }
        h->by(h->ctx, what << 16 | (uint32_t)((adult ? 0x1080 : 0x65C) - s->along * less - roll(h)), s->to_her, part, PE_RE2_BY_BODY, ofs);
        if (s->along != 1) continue;
        if (adult) h->by(h->ctx, 0xA1000, s->to_her + 0x800, part, PE_RE2_BY_BODY, ofs);
        else h->by(h->ctx, 0x217D0, s->to_her + 0x800, part, PE_RE2_BY_BODY, ofs), h->by(h->ctx, 0x20C18, s->to_her + 0x800, part, PE_RE2_BY_BODY, ofs);
    }
    if (s->along > (adult ? 13 : 17)) s->line = 0;
}

void pe_re2_hits_step(PeRe2Hits *s, int kind, const PeRe2HitHost *h) {
    if (s->again) s->again--;
    if (s->runs) goes_on(s, kind, h);
    if (s->sparks) spider_sparks(s, h);
    if (s->line) magnum_line(s, kind, h);
    if (s->bite) {
        const int dir = s->to_it + either(h) * 16;
        const int ofs[3] = {either(h), -0x320 + either(h), either(h)};
        h->her(h->ctx, 0x12000, dir, ofs);
        if (++s->bite > 3) s->bite = 0;
    }
}

void pe_re2_hold_splashes(int frame, int to_surface, int facing, const PeRe2HitHost *h) {
    if (to_surface <= 0 || (frame & 0xF) != 1) return;
    const double a = facing * 3.14159265358979323846 / 2048;
    for (int i = 0; i < 4; i++) {                           /* two 300 ahead of it, two where it is */
        const int ofs[3] = {i < 2 ? (int)lround(300 * cos(a)) : 0, -to_surface, i < 2 ? (int)lround(-300 * sin(a)) : 0};
        const uint32_t what = 0x1A000000u | (uint32_t)(roll(h) * 4 + 0xC00);
        h->by(h->ctx, what, facing + i * 0x400 - roll(h) * 4, 0, PE_RE2_BY_FEET, ofs);
    }
}

/* ---- the moth's wings ---- */

static void flap(PeRe2Wings *w, int frames) { w->flaps = frames, w->stroke = 0; }

/* Em3a_dmg_ftl00, which the heavier weapons come to */
int pe_re2_wings_hit(PeRe2Wings *w, int weapon) {
    const int heavy = (weapon >= 5 && weapon <= 9) || weapon == 11 || weapon == 12 || weapon == 14 || weapon == 17 || weapon == 19;
    if (heavy && !w->burns) flap(w, 12);
    return heavy;
}
void pe_re2_wings_burn(PeRe2Wings *w, int gone) {
    if (w->shrinks) return;
    w->burns = 1, w->shrinks = gone, w->size = gone ? 0xFFF : 0;
    w->fire = gone ? 32 : 0;
    flap(w, PE_RE2_WINGS_BURN + 1);
}

/* Set_fire on a wing, by fire_ofs_tbl's first eight */
static void fire(int facing, const PeRe2HitHost *h) {
    static const struct { uint8_t part; int16_t ofs[3]; } k_fire[8] = {
        {3, {0, 0, 0}}, {3, {-200, 0, -1400}}, {3, {400, 0, -800}}, {4, {0, 0, -500}},
        {5, {0, 0, 0}}, {5, {200, 0, 1300}}, {5, {-300, 0, 900}}, {6, {0, 0, 400}}};
    const int n = roll(h) & 7;
    h->on(h->ctx, 0x5041000, facing, k_fire[n].part, k_fire[n].ofs);
}
void pe_re2_wings_falling(int facing, const PeRe2HitHost *h) { fire(facing, h); }          /* Em3a_dmg_fire10 */
void pe_re2_wings_touched(PeRe2Wings *w, int facing, const PeRe2HitHost *h) {               /* Em3a_dmg_fire200 */
    if (!w->rest) fire(facing, h), w->rest = 15;
}

int pe_re2_wings_step(PeRe2Wings *w, int facing, const PeRe2HitHost *h) {
    static const int16_t k_beat[4] = {0x100, 0x300, 0x100, -0x100};
    if (w->rest) w->rest--;
    if (w->fire && --w->fire & 1) fire(facing, h);
    w->angle = w->flaps ? k_beat[w->stroke++ & 3] : 0;
    if (w->flaps) w->flaps--;
    if (!w->burns) return 0;
    if (w->burns++ <= PE_RE2_WINGS_BURN) {
        if (w->shrinks) w->size -= 0x80;
        return 0;
    }
    const int gone = w->shrinks;
    *w = (PeRe2Wings){.fire = gone ? 0 : 16};
    return gone;
}
