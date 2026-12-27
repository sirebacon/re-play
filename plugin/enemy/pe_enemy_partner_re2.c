/* RE2's partner among enemies (read for behaviour, no RE2 code copied). */
#include "pe_enemy_partner_re2.h"

#include <math.h>
#include <string.h>

enum { FAR_OFF = 0x7FFFFFFF, SPIDER = 0x25, SMALL_SPIDER = 0x26, LOOKS_EVERY = 16, NEAR_HER = 3000 };
enum { AIMS_DRAWS, AIMS_READY, AIMS_FIRES, AIMS_LOWERS };

static int direction(double x, double z, double tx, double tz) {
    return (int)lround(atan2(-(tz - z), tx - x) * (2048 / acos(-1.0))) & 0xFFF;
}
/* EM_SUB.C Goto00_ck: 0 when it is within twice `step` of the way it faces */
static int off_way(double x, double z, int dir, const PeRe2PartnerFoe *f, int step) {
    return ((step + direction(x, z, f->x, f->z) - dir) & 0xFFF) >= 2 * step;
}

void pe_re2_partner_begin(PeRe2Partner *p) {
    memset(p, 0, sizeof *p);
    p->clock = LOOKS_EVERY - 1;
    for (int i = 0; i < PE_RE2_PARTNER_SEES; i++) p->near[i] = -1, p->dist[i] = FAR_OFF;
    p->target = -1;
}

/* Spl_enemy_ck: those in her sight, the nearest first; a later one as near comes after */
static void nearest(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count) {
    for (int i = 0; i < PE_RE2_PARTNER_SEES; i++) p->near[i] = -1, p->dist[i] = FAR_OFF;
    for (int f = 0; f < count; f++) {
        if (foes[f].out || !foes[f].seen) continue;
        const int dist = (int)hypot(foes[f].x - her->x, foes[f].z - her->z);
        for (int i = 0; i < PE_RE2_PARTNER_SEES; i++) {
            if (dist >= p->dist[i]) continue;
            for (int k = PE_RE2_PARTNER_SEES - 1; k > i; k--) p->near[k] = p->near[k - 1], p->dist[k] = p->dist[k - 1];
            p->near[i] = f, p->dist[i] = dist;
            break;
        }
    }
}

/* Spl_em_pos_ck with 3000: by those near her, ahead of her (1) or behind (2), one of them or more; else by where they
 * are to the player */
static int stands(const PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerPlace *player, const PeRe2PartnerFoe *foes) {
    int by_her = 0, by_player = 0, close = 0, all = 0;
    for (int i = 0; i < PE_RE2_PARTNER_SEES && p->near[i] >= 0; i++, all++) {
        const PeRe2PartnerFoe *f = &foes[p->near[i]];
        if (p->dist[i] < NEAR_HER) by_her |= off_way(her->x, her->z, her->dir, f, 0x400) ? 2 : 1, close++;
        by_player |= off_way(player->x, player->z, player->dir, f, 0x400) ? 2 : 1;
    }
    if (!all) return 0;
    if (close > 1) return 2 * by_her + 3;
    if (close) return 2 * by_her - 1;
    return 2 * by_player + (all > 1 ? 4 : 0);
}

int pe_re2_partner_look(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerPlace *player,
                        const PeRe2PartnerFoe *foes, int count) {
    if (count > PE_RE2_PARTNER_MOST_FOES) count = PE_RE2_PARTNER_MOST_FOES;
    if (p->cool) p->cool--;
    for (int i = 0; i < PE_RE2_PARTNER_MOST_FOES; i++) if (p->safe[i]) p->safe[i]--;
    nearest(p, her, foes, count);
    if (p->clock) { p->clock--; return 0; }
    const int was = p->type;
    p->clock = LOOKS_EVERY - 1;
    p->type = stands(p, her, player, foes);
    return p->type != was;
}

int pe_re2_partner_hangs_back(int type, int sherry) {
    static const unsigned char k_back[2][11] = {{0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 1}, {0, 1, 1, 0, 0, 1, 1, 0, 1, 1}};
    return type >= 0 && type < 11 && k_back[sherry != 0][type];
}

int pe_re2_partner_mark(const PeRe2Partner *p, int foe) {
    for (int i = 0; i < PE_RE2_PARTNER_SEES; i++) if (foe >= 0 && p->near[i] == foe) return i + 1;
    return 0;
}

/* ---- when she shoots ---- */

static int draws(PeRe2Partner *p, int foe, int aim) {
    p->stage = AIMS_DRAWS, p->at = 0, p->blend = 0, p->hit = 1;
    p->target = foe, p->aim = aim;
    return 1;
}

/* The spider's height over her picks the aim (Aida_em25_*): none when it is out of her reach. The tests wrap as RE2's
 * 16-bit ones do. */
static int spider_aim(const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *f) {
    const int up = (int)(f->y - her->y);
    if (((unsigned)(up + 4999) & 0xFFFF) >= 6999) return PE_RE2_AIM_NONE;
    if (((unsigned)(up + 499) & 0xFFFF) < 0x9C3) return PE_RE2_AIM_LOW;
    return ((unsigned)(up + 4999) & 0xFFFF) < 2999 ? PE_RE2_AIM_UP : PE_RE2_AIM_STRAIGHT;
}

/* Spl_em_cdir_ck: among those she sees the last one ahead of her, or else the last behind */
static int ahead_first(const PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes) {
    int ahead = -1, behind = -1;
    for (int i = 0; i < PE_RE2_PARTNER_SEES && p->near[i] >= 0; i++)
        *(off_way(her->x, her->z, her->dir, &foes[p->near[i]], 0x400) ? &behind : &ahead) = p->near[i];
    return ahead >= 0 ? ahead : behind;
}
/* Spl_pllock_get: another than that one and the player's, or else the player's */
static int another(const PeRe2Partner *p, const PeRe2PartnerFoe *foes, int than) {
    int other = -1, players = -1;
    for (int i = 0; i < PE_RE2_PARTNER_SEES; i++) {
        if (p->near[i] < 0) continue;
        if (foes[p->near[i]].players) players = p->near[i];
        else if (p->near[i] != than) other = p->near[i];
    }
    return other >= 0 ? other : players;
}

int pe_re2_partner_aims(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count, int walks, int worn,
                        int fires, int to_player) {
    const int first = p->near[0], second = p->near[1];
    if (first < 0 || first >= count || foes[first].kind == SMALL_SPIDER) return 0;
    const PeRe2PartnerFoe *f = &foes[first];
    const int spider = f->kind == SPIDER, by_herself = p->type & 1;
    if (!spider && p->cool) return 0;
    if (walks) {                                           /* Aida_mv01_br, *_at01 */
        if (!p->type || !(worn || (p->dist[0] < 2000 && p->dist[0] < to_player))) return 0;
        if (!f->lies && p->dist[0] < 2500) {
            const int aim = spider ? spider_aim(her, f) : PE_RE2_AIM_STRAIGHT;
            return aim != PE_RE2_AIM_NONE && draws(p, first, aim);
        }
        return !spider && f->floored && draws(p, first, PE_RE2_AIM_LOW);
    }
    if (by_herself) {                                      /* Aida_mv00_br_1, *_at00_spl */
        if (!f->lies) {
            const int aim = spider ? spider_aim(her, f) : PE_RE2_AIM_STRAIGHT;
            if (aim != PE_RE2_AIM_NONE) return draws(p, first, aim);
        }
        /* a second one near enough is shot rather than the one on the floor */
        if (second >= 0 && !foes[second].lies && p->dist[1] <= (spider ? 1999 : 2999)) {
            const int aim = spider ? spider_aim(her, &foes[second]) : PE_RE2_AIM_STRAIGHT;
            if (aim != PE_RE2_AIM_NONE) return draws(p, second, aim);
        }
        return !spider && f->lies && f->floored && draws(p, first, PE_RE2_AIM_LOW);
    }
    if (!fires) return 0;                                  /* Aida_mv00_br, *_at00_pl: with the player's gun */
    int target = first;
    if (p->type == 10) {
        target = ahead_first(p, her, foes);
        if (!spider && target >= 0 && foes[target].lies) target = another(p, foes, target);
        if (target < 0) return 0;
    }
    f = &foes[target];
    if (spider) {
        const int aim = p->dist[0] < 1500 ? spider_aim(her, f) : PE_RE2_AIM_NONE;
        return aim != PE_RE2_AIM_NONE && draws(p, target, aim);
    }
    if (!f->lies) return draws(p, target, PE_RE2_AIM_STRAIGHT);
    return f->floored && draws(p, target, PE_RE2_AIM_LOW);
}

/* ---- her shot ---- */

/* The enemy damage tables' third row (PL_WEP.C, Weapon_at_ck's W_no 2), a table for each run of kinds: what it takes in
 * the near, middle and far box, the frames it is safe for after it, and the heights each aim reaches (feet to feet): up,
 * straight and low */
typedef struct { unsigned char takes[3], safe; short up[2], straight[2], low[2]; } Row;
static const Row k_row[] = {
    {{16, 15, 14}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},    /* 0: zombies, 0x30 0x32 0x35 */
    {{11, 10, 9}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},     /* 1: 0x15 0x16 0x17 */
    {{18, 16, 15}, 15, {-4000, -2000}, {-3000, 2000}, {-500, 3000}},   /* 2: 0x20 */
    {{15, 15, 15}, 15, {-6000, -3000}, {-4000, -500}, {-500, 3000}},   /* 3: 0x21 */
    {{14, 13, 12}, 15, {-5000, -2000}, {-3500, 500}, {-500, 2000}},    /* 4: 0x22 */
    {{17, 16, 15}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},    /* 5: 0x23 0x36 */
    {{10, 9, 8}, 15, {-5000, -2000}, {-3500, 500}, {-500, 2000}},      /* 6: 0x24 */
    {{17, 16, 15}, 15, {-7000, -2000}, {-4200, 500}, {-500, 2000}},    /* 7: 0x25 0x26 */
    {{20, 19, 18}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},    /* 8: 0x27 0x28 */
    {{16, 15, 14}, 15, {-4000, -2800}, {-3100, -1200}, {-1200, 100}},  /* 9: 0x29 */
    {{16, 16, 16}, 15, {-4000, 100}, {-3000, 2400}, {-1000, 2600}},    /* 10: 0x2A 0x2B */
    {{16, 15, 14}, 5, {-5000, -3000}, {-3000, 2000}, {-500, 3000}},    /* 11: 0x2D */
    {{5, 5, 5}, 5, {-4000, -2000}, {-3000, 2000}, {-500, 3000}},       /* 12: 0x2E 0x2F 0x39 */
    {{21, 20, 19}, 5, {-5000, -2000}, {-6000, 2000}, {-500, 3000}},    /* 13: 0x31 */
    {{27, 26, 25}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},    /* 14: 0x33 */
    {{29, 28, 27}, 5, {-5000, -2000}, {-3000, 2000}, {-500, 3000}},    /* 15: 0x34 */
    {{11, 10, 9}, 15, {-5000, -2000}, {-4000, 500}, {-500, 2000}},     /* 16: 0x3A */
    {{15, 15, 15}, 15, {-5000, -2000}, {-3500, 500}, {-1300, 2000}},   /* 17: 0x3B */
};
static const Row *row_of(int kind) {
    static const unsigned char k_of[48] = {
        0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
        2, 3, 4, 5, 6, 7, 7, 8, 8, 9, 10, 10, 0, 11, 12, 12,
        0, 13, 0, 14, 15, 0, 5, 0, 0, 12, 16, 17, 0, 0, 0, 0,
    };
    return &k_row[kind >= 0x10 && kind < 0x40 ? k_of[kind - 0x10] : 0];
}
int pe_re2_partner_damage(int kind, int column) { return column < 0 || column > 2 ? 0 : row_of(kind)->takes[column]; }
int pe_re2_partner_safe(int kind) { return row_of(kind)->safe; }

/* RE2's Eff_at_r: how much further than its middle a body is met by the near box */
static double deep(int kind) {
    static const struct { unsigned char kind; short deep; } k_deep[] = {
        {0x20, 600}, {0x21, 300}, {0x22, 700}, {0x23, 1100}, {0x24, 700}, {0x25, 800}, {0x26, 20}, {0x27, 300}, {0x28, 800},
        {0x29, 800}, {0x2A, 800}, {0x2B, 800}, {0x2D, 800}, {0x2E, 800}, {0x2F, 1200}, {0x30, 500}, {0x31, 800}, {0x33, 900},
        {0x34, 800}, {0x36, 5700}, {0x37, 800}, {0x3A, 900}, {0x3B, 200},
    };
    for (unsigned i = 0; i < sizeof k_deep / sizeof *k_deep; i++) if (k_deep[i].kind == kind) return k_deep[i].deep;
    return 500;
}

/* PLW02_W, the pistols' three boxes for each aim (low, straight, up): from and to ahead, and to either side. The low and
 * high ones reach a third of their band further down or up with each box (Set_MinMax). */
typedef struct { int from, to, side; } Box;
static const Box k_box[3][3] = {
    {{100, 4100, 1500}, {4100, 8100, 2000}, {8100, 18100, 2500}},
    {{200, 4200, 1500}, {4200, 8200, 2000}, {8200, 38200, 2500}},
    {{100, 4100, 1500}, {4100, 8100, 2000}, {8200, 18200, 2500}},
};
static int in_band(const Row *r, int aim, int column, double up) {
    const short *b = aim == PE_RE2_AIM_UP ? r->up : aim == PE_RE2_AIM_LOW ? r->low : r->straight;
    const int third = (b[0] - b[1]) / 3;                   /* (the upper end less the lower: negative) */
    const int by = aim == PE_RE2_AIM_LOW ? -third * column : aim == PE_RE2_AIM_UP ? third * column : 0;
    return up >= b[0] + by && up <= b[1] + by;
}
/* A level shot goes over one on the floor, unless it is down in the lowest third of the band (W_at_ck) */
static int lower(const Row *r, double up) { return up > r->straight[1] - (r->straight[1] - r->straight[0]) / 3; }
/* Which box it is in, the furthest that has it winning, or -1 */
static int column_of(const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *f, int aim) {
    const double a = her->dir * (acos(-1.0) / 2048), dx = f->x - her->x, dz = f->z - her->z;
    const double ahead = dx * cos(a) - dz * sin(a), side = dx * sin(a) + dz * cos(a);
    for (int c = 2; c >= 0; c--) {
        const Box *b = &k_box[aim - 1][c];
        if (ahead >= b->from && ahead <= b->to + (c ? 0 : deep(f->kind)) && fabs(side) <= b->side + f->width &&
            in_band(row_of(f->kind), aim, c, f->y - her->y) && (aim != PE_RE2_AIM_STRAIGHT || !f->floored || lower(row_of(f->kind), f->y - her->y)))
            return c;
    }
    return -1;
}
/* Weapon_at_ck: the nearest in the way that can be hit */
static void fires(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count, PeRe2PartnerShot *s) {
    double best = 0;
    s->fires = 1;
    for (int i = 0; i < count && i < PE_RE2_PARTNER_MOST_FOES; i++) {
        if (foes[i].out || p->safe[i] || !foes[i].open) continue;
        const int column = column_of(her, &foes[i], p->aim);
        const double dist = hypot(foes[i].x - her->x, foes[i].z - her->z);
        if (column < 0 || (s->foe >= 0 && dist >= best)) continue;
        s->foe = i, s->column = column, best = dist;
    }
    p->hit = s->foe >= 0;
    if (s->foe < 0) return;
    s->damage = pe_re2_partner_damage(foes[s->foe].kind, s->column);
    p->safe[s->foe] = pe_re2_partner_safe(foes[s->foe].kind);
}

/* Aida_mv05_w1: she draws, turning to it; fires for as long as she hits, it stands and it can be hit; and puts it away */
PeRe2PartnerShot pe_re2_partner_shoots(PeRe2Partner *p, const PeRe2PartnerPlace *her, const PeRe2PartnerFoe *foes, int count,
                                       int (*frames)(int clip, void *ctx), void *ctx) {
    static const unsigned char k_ready[4] = {11, 15, 11, 13}, k_fire[4] = {10, 14, 10, 12};
    enum { DRAWS = 9, TURNS = 0xD8, BLENDS = 7, WAITS = 30, RESTS = 30 };
    PeRe2PartnerShot s = {.clip = DRAWS, .foe = -1};
    const PeRe2PartnerFoe *t = p->target >= 0 && p->target < count ? &foes[p->target] : NULL;
    if (p->stage == AIMS_DRAWS) {
        const int long_is = frames(DRAWS, ctx);
        if (p->at < long_is) {
            if (t) {                                       /* EM_SUB.C Goto00 */
                const int by = (direction(her->x, her->z, t->x, t->z) - her->dir) & 0xFFF, less = by > 0x800 ? by - 0x1000 : by;
                s.turn = less > TURNS ? TURNS : less < -TURNS ? -TURNS : less;
            }
            s.frame = p->at++;
            return s;
        }
        p->stage = AIMS_READY, p->at = 0, p->blend = BLENDS;
        s.frame = long_is - 1;
        return s;
    }
    if (p->stage == AIMS_READY) {                          /* Aida_mv05_w1_t1_br, Aida_em10_at05 */
        if (!p->hit) p->stage = AIMS_LOWERS, p->at = 0;
        else if (p->aim == PE_RE2_AIM_STRAIGHT || !p->blend) {
            const int stands = t && !t->out && !p->safe[p->target] && (!t->lies || (p->type & 1 && p->aim == PE_RE2_AIM_LOW));
            p->stage = stands ? AIMS_FIRES : AIMS_LOWERS, p->at = 0;
        }
    }
    if (p->stage == AIMS_READY) {
        s.clip = k_ready[p->aim];
        if (p->blend) p->blend--;
        if (++p->at >= WAITS) p->stage = AIMS_LOWERS, p->at = 0;
        return s;
    }
    if (p->stage == AIMS_FIRES) {
        s.clip = k_fire[p->aim], s.frame = p->at;
        if (!p->at) fires(p, her, foes, count, &s);
        if (++p->at >= frames(s.clip, ctx)) p->stage = AIMS_READY, p->at = 0, p->blend = 0;
        return s;
    }
    s.back = 1, s.frame = p->at;
    if (++p->at >= frames(DRAWS, ctx)) s.over = 1, p->cool = RESTS, p->target = -1;
    return s;
}

/* ---- whom they go for ---- */

int pe_re2_partner_prey(int kind, const PeRe2PreyView *v) {
    const int nearer = v->her_dist < v->player_dist;
    switch (kind) {
    case 0x20: return v->mark == 1 || (v->mark == 2 && nearer && v->her_life >= 21);   /* EM20.C */
    case SPIDER: return v->mark == 1 && nearer;                                         /* EM25.C */
    case SMALL_SPIDER: return !(v->player_dist < v->her_dist);                          /* EM26.C: whichever is nearer */
    case 0x2E: return (v->her_dist > 6000 || v->player_dist > 6000) && v->mark == 1 && nearer;   /* EM2E.C */
    case 0x3A: return v->mark == 1 && nearer;                                           /* EM3A.C */
    default: return 0;
    }
}
