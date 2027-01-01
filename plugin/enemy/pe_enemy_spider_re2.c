/* EM25.C Em25_Move, Em25_Mv_wall000, Em25_Mv_wall001, Em25_Mv_wall10, Em25_Mv_wall200, Em25_Mv_wall201,
 * Em25_Mv_wall30, Em25_Mv_wall40, Em25_Mv_wall50, Em25_Mv_wall60, Em25_float_move, Em25_mv09,
 * Chg_modelcol, Ck_land, Set_foot_se; EM26.C Em26_Init, Get_sc_hit. */
#include "pe_enemy_spider_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_larva_re2.h"   /* pe_re2_goto */

/* Its routines: on the ceiling (Em25_ceiling_tbl), on a wall (move_wall_tbl), and off either */
enum { WAITS, WALKS, WHEELS, FACES, CHARGES, SPITS, HOPS, TO_WALL, AVOIDS,
       W_BEGINS, W_DOWN, W_WAITS, W_TURNS, W_CLIMBS, W_OVER, W_RUNS, W_SPITS,
       HURT, FALLS };
enum { CLASS_ENEMY = 0x600, CLASS_CLIMBED = 0x200, CLASS_SOLID = 0x400 };
enum { BODY = 800, THIN = 30 };                            /* its Atd on the floor and ceiling, and at a wall */
enum { FLIP = 0x800, CEILING_GAP = 1250 };
enum { DRIPS = 0x1D0A1000, SPIT_CEILING = 0x1D091000, SPIT_FAR = 0x1D081000, SPIT_NEAR = 0x1D091000 };

static double turns(int angle) { return angle * (acos(-1.0) / 2048); }
static int odds(const PeRe2SpiderView *v) { return 0x340 >> (v->rnd() & 0xF) & 1; }    /* 3 in 16 */

static void takes(PeRe2SpiderClimb *c, int does) { c->does = does, c->at = 0; }
static void waits(PeRe2SpiderClimb *c) { takes(c, WAITS); }
static void from(PeRe2SpiderClimb *c, int move) { c->move = move, c->frame = 0; }
/* a frame of its move (Joint_move): 1 as that was the last */
static int plays(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    const int asked = v->frames ? v->frames(v->ctx, c->move) : 0, n = asked > 0 ? asked : 1;
    out->move = c->move, out->frame = c->frame < n ? c->frame : n - 1;
    c->frame = c->frame + 1 < n ? c->frame + 1 : 0;
    return !c->frame;
}

/* ---- how it lies ---- */

static void surface(const PeRe2SpiderClimb *c, PeOnSurface *b) {
    pe_on_surface_floor(b);
    memcpy(b->pos, c->pos, sizeof b->pos);
    if (c->place == PE_RE2_SPIDER_FLOOR) {
        b->facing = c->dir & 0xFFF;
    } else if (c->place == PE_RE2_SPIDER_CEILING) {        /* rolled right over: its facing goes round the other way */
        pe_on_surface_tips(b, 2, 2);
        b->facing = -c->dir & 0xFFF;
    } else if (c->side & 1) {
        pe_on_surface_tips(b, 0, c->side);
        b->facing = ((c->side << 10) + c->round) & 0xFFF;
    } else {
        pe_on_surface_tips(b, 2, 1);
        pe_on_surface_tips(b, 1, c->side);
        b->facing = c->round & 0xFFF;
    }
}

/* the licker's word knows every surface by its code and the facing on it */
static unsigned code_of(const PeRe2SpiderClimb *c, int *facing) {
    PeRe2Climber as = {.does = PE_RE2_ON_FLOOR};
    surface(c, &as.on);
    const unsigned code = pe_re2_climb_word(&as, 0) >> 8 & 0xF;
    *facing = as.on.facing;
    return code;
}

int pe_re2_spider_lies(const PeRe2SpiderClimb *c, int16_t rot[3]) {
    int facing;
    pe_re2_climb_lies(code_of(c, &facing), rot);
    return facing;
}

void pe_re2_spider_matrix(const PeRe2SpiderClimb *c, double m[3][3]) {
    PeOnSurface b;
    double was[3][3];
    surface(c, &b);
    pe_on_surface_matrix(&b, was);
    /* what is left of its roll is head over tail (Cdir_z) */
    const double co = cos(turns(c->roll)), s = sin(turns(c->roll));
    for (int i = 0; i < 3; i++) m[i][0] = co * was[i][0] - s * was[i][1], m[i][1] = s * was[i][0] + co * was[i][1], m[i][2] = was[i][2];
}

unsigned pe_re2_spider_word(const PeRe2SpiderClimb *c, unsigned was, int *facing) {
    code_of(c, facing);
    if (c->place == PE_RE2_SPIDER_FLOOR) return was & ~0xFu;
    const unsigned first = c->place == PE_RE2_SPIDER_CEILING ? 2u : 4u + (unsigned)c->side * 2u;
    return (was & ~0xFu) | first | (was & 1);
}

int pe_re2_spider_begin(PeRe2SpiderClimb *c, unsigned type, const int pos[3], int facing) {
    const unsigned first = type & 0xF, level = type >> 4 & 0xF;
    *c = (PeRe2SpiderClimb){.dir = facing & 0xFFF, .tough = type & 1, .does = WAITS, .move = -1};
    memcpy(c->pos, pos, sizeof c->pos);
    if (first == 2 || first == 3) {
        c->place = PE_RE2_SPIDER_CEILING, c->down = pos[1] + CEILING_GAP;
    } else if (first >= 4 && first <= 11) {
        c->place = PE_RE2_SPIDER_WALL, c->set = 1, c->side = (int)(first - 4) >> 1, c->does = W_BEGINS;
        c->down = level ? (int)level * -PE_RE2_FLOOR_HEIGHT + CEILING_GAP : -3960;
    }
    return c->place != PE_RE2_SPIDER_FLOOR;
}

static int locks_wall(PeRe2SpiderClimb *c, const PeRe2RoomCollision *room, int facing);
int pe_re2_spider_resume(PeRe2SpiderClimb *c, unsigned type, const int pos[3], int facing, const PeRe2RoomCollision *room) {
    if (!pe_re2_spider_begin(c, type, pos, 0)) { c->dir = facing & 0xFFF; return 0; }
    int zero;
    code_of(c, &zero);
    if (c->place == PE_RE2_SPIDER_CEILING) { c->dir = (zero - facing) & 0xFFF; return 1; }
    c->round = (facing - zero) & 0xFFF;
    c->seen = ((c->round + 0x800) & 0xFFF) - 0x800;
    if (!c->side) c->seen = -c->seen;
    const int side = c->side;
    locks_wall(c, room, side << 10), c->side = side;
    c->does = W_WAITS, c->set = 0, c->left = 1;
    return 1;
}

/* ---- where it can go ---- */

static uint32_t floors_at(const PeRe2SpiderClimb *c) { return 1u << (-c->pos[1] / PE_RE2_FLOOR_HEIGHT & 31); }

/* Sca_ck_em with its class 0x600, against a body this wide: 1 when a wall stopped it */
static int goes(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, double dx, double dz, int width) {
    double x = c->pos[0], z = c->pos[2];
    const double to_x = x + dx, to_z = z + dz;
    if (v->room) pe_imp_re2_slide_class(v->room, (unsigned)(-c->pos[1] / PE_RE2_FLOOR_HEIGHT), CLASS_ENEMY, &x, &z, dx, dz, width);
    else x = to_x, z = to_z;
    c->pos[0] = (int)lround(x), c->pos[2] = (int)lround(z);
    return fabs(x - to_x) > 1 || fabs(z - to_z) > 1;
}
static int goes_ahead(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, int by, int width) {
    const double a = turns(c->dir + (c->place == PE_RE2_SPIDER_CEILING ? FLIP : 0));
    return goes(c, v, by * cos(a), -by * sin(a), width);
}
/* Em25_add_speed: along its wall, the way it faces */
static int goes_on_wall(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, int by) {
    PeOnSurface b;
    double way[3];
    surface(c, &b);
    pe_on_surface_way(&b, 0, (double[3]){by, 0, 0}, way);
    c->pos[1] += (int)lround(way[1]);
    return goes(c, v, way[0], way[2], THIN);
}

/* Ck_lock_wall: the wall in reach that it has its back to, as it goes backwards at it */
static int locks_wall(PeRe2SpiderClimb *c, const PeRe2RoomCollision *room, int facing) {
    const PeRe2Collider *near[32];
    const int n = pe_re_walls_at(room, c->pos[0], c->pos[2], BODY, CLASS_SOLID, floors_at(c), near, 32);
    for (int i = 0; i < n && i < 32; i++) {
        const int side = pe_re_walls_side(near[i], c->pos);
        c->wall = near[i]->slot;
        if (side << 10 == ((facing + 0x200) & 0xC00) && near[i]->floors >= (uint32_t)(-c->pos[1] / PE_RE2_FLOOR_HEIGHT)) {
            c->side = side;
            return 1;
        }
    }
    return 0;
}
static const PeRe2Collider *wall_of(const PeRe2SpiderClimb *c, const PeRe2RoomCollision *room) {
    for (unsigned i = 0; c->wall && room && i < room->count; i++)
        if (room->entries[i].slot == c->wall) return &room->entries[i];
    return NULL;
}
/* Ck_wall_edge: its wall ends within 2500, the way it would go turned `seen` on it */
static int wall_ends(const PeRe2SpiderClimb *c, const PeRe2RoomCollision *room, int seen) {
    enum { SHORT_OF = 2500 };
    const PeRe2Collider *w = wall_of(c, room);
    if (!w) return 1;
    if (c->side & 1) {
        const int16_t to = (int16_t)(seen + (c->side << 10) - 0x400);
        return to == 0x400 ? c->pos[0] < w->x0 + SHORT_OF : w->x1 - SHORT_OF < c->pos[0];
    }
    return (int16_t)seen == 0x400 ? w->z1 - SHORT_OF < c->pos[2] : c->pos[2] < w->z0 + SHORT_OF;
}
/* Ck_near_wall */
static int she_is_near_it(const PeRe2SpiderClimb *c, const PeRe2SpiderView *v) {
    const PeRe2Collider *w = wall_of(c, v->room);
    return w && abs(v->her[c->side & 1 ? 2 : 0] - pe_re_walls_edge(w, c->side)) < 3000;
}

/* Em25_goto00: what is left to turn to have her ahead; on the ceiling, behind it */
static int off_facing(const PeRe2SpiderClimb *c, const int her[3], int facing) {
    const double dx = her[0] - c->pos[0], dz = her[2] - c->pos[2];
    return ((int)lround(atan2(-dz, dx) * 2048 / acos(-1.0)) - facing) & 0xFFF;
}
static int to_her(const PeRe2SpiderClimb *c, const PeRe2SpiderView *v, int step) {
    return pe_re2_goto(off_facing(c, v->her, c->dir + (c->place == PE_RE2_SPIDER_CEILING ? FLIP : 0)), step);
}
/* Ck_wall_to_pl: which side of straight out from its wall she is on */
static int across_wall(const PeRe2SpiderClimb *c, const PeRe2SpiderView *v, int step) {
    return pe_re2_goto(off_facing(c, v->her, c->side << 10), step);
}
/* Em25_wall_rot */
static void rounds(PeRe2SpiderClimb *c, int by) {
    c->round = (c->round + by) & 0xFFF;
    c->seen += c->side ? by : -by;
}
static double other_off(const PeRe2SpiderClimb *c, const PeRe2SpiderView *v) {
    return hypot(c->pos[0] - v->other.x, c->pos[2] - v->other.z);
}

static void spits(const PeRe2SpiderClimb *c, PeRe2SpiderStep *out, unsigned bit) {
    out->spit = bit, out->spit_dir = c->dir & 0xFFF;
    if (c->place == PE_RE2_SPIDER_CEILING && bit != DRIPS) out->spit_dir = (c->dir + FLIP) & 0xFFF;
    if (c->place == PE_RE2_SPIDER_WALL) {                  /* Get_wallshot */
        const int by = (int16_t)(c->side ? c->seen : -c->seen);
        out->spit_dir = ((c->side << 10) + (by - (by >> 2))) & 0xFFF;
    }
}

/* ---- on the ceiling ---- */

/* Em25_mv001 with Em25_mv_taiki */
static void ceiling_waits(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) from(c, 0), c->at = 1, c->left = (v->rnd() + 10) & 0x1F;
    plays(c, v, out);
    if (!c->left--) takes(c, v->rnd() & 1 ? WHEELS : WALKS);
    const int ahead = !to_her(c, v, 0x80);
    if (v->shot) takes(c, v->rnd() & 1 ? FACES : HOPS);
    if (c->rest) return;
    if (v->dist > 3000 && v->dist < 7500) takes(c, ahead && odds(v) ? CHARGES : WALKS);
    if (v->dist < 3000 && ahead) takes(c, odds(v) ? SPITS : CHARGES);
}

/* Em25_mv011: after her, and onto a wall she is near */
static void ceiling_walks(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    enum { TURN = 0x30, FASTER = 0x64, APART = 2500 };
    const PeRe2Collider *near[1];
    if (!c->at) from(c, 2), c->at = 1, c->left = v->rnd() & 0x2E;
    c->dir += to_her(c, v, TURN);
    plays(c, v, out);
    const int over = !c->left--;
    goes_ahead(c, v, v->stride + FASTER, BODY);
    if (over) waits(c);
    if (pe_re_walls_at(v->room, c->pos[0], c->pos[2], BODY, CLASS_CLIMBED, floors_at(c), near, 1) ||
        !pe_re_walls_at(v->room, c->pos[0], c->pos[2], BODY, CLASS_SOLID, floors_at(c), near, 1)) return;
    if (v->other.is && v->other.place == PE_RE2_SPIDER_WALL && other_off(c, v) < APART) {
        takes(c, AVOIDS);
    } else if (c->no_wall || v->other.crosses) {
        takes(c, WHEELS);
    } else if (locks_wall(c, v->room, c->dir) && !wall_ends(c, v->room, 0x400) && !wall_ends(c, v->room, -0x400) &&
               she_is_near_it(c, v)) {
        takes(c, TO_WALL);
        c->crosses = c->turns_over = 1;
    }
}

/* Em25_mv04 and mv05 */
static void ceiling_turns(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (c->does == WHEELS) {
        if (!c->at) from(c, 3), c->at = 1, c->left = (v->rnd() + 10) & 0x3F, c->turn = v->rnd() & 1 ? 0x18 : -0x18;
        c->dir += c->turn;
        plays(c, v, out);
        if (!c->left--) waits(c);
        return;
    }
    if (c->at == 2) { plays(c, v, out); waits(c); return; }
    if (!c->at) from(c, 2), c->at = 1, c->left = (v->rnd() & 0x1F) + 0x3C;
    const int by = to_her(c, v, 0x80);
    c->dir += by;
    if (!c->left-- || !by) c->at = 2;
    plays(c, v, out);
}

/* Em25_mv071: it rears, faces her, charges with poison dripping, and pulls up */
static void ceiling_charges(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    enum { DRIPS_EVERY = 12, RESTS = 60 };
    switch (c->at) {
    case 0: from(c, 4), c->at = 1; /* fall through */
    case 1:
        c->at += plays(c, v, out);
        goes_ahead(c, v, 100, BODY);
        return;
    case 2: from(c, 5), c->at = 3, c->left = (v->rnd() & 0x1F) + 0x2D; /* fall through */
    case 3: {
        const int by = to_her(c, v, 0x40);
        c->dir += by;
        plays(c, v, out);
        if (!by) c->at = 4;
        if (!c->left--) c->at = 6;
        return;
    }
    case 4: from(c, 5), c->at = 5, c->left = (v->rnd() & 0x1F) + 10, c->wait = 1; /* fall through */
    case 5: {
        c->dir += to_her(c, v, 0x10);
        const int walled = goes_ahead(c, v, 300, BODY);
        plays(c, v, out);
        if (!--c->wait) c->wait = DRIPS_EVERY, out->sound = 3, spits(c, out, DRIPS);
        if (!c->left-- || to_her(c, v, 0x200) || walled || v->stopped) c->at = 6;
        return;
    }
    case 6: from(c, 7), c->at = 7; /* fall through */
    case 7:
        goes_ahead(c, v, 100, BODY);
        c->at += plays(c, v, out);
        return;
    default:
        plays(c, v, out);
        waits(c), c->rest = RESTS;
    }
}

/* Em25_mv08, and mv09's jump aside, which on a ceiling is a scuttle */
static void ceiling_spits(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) from(c, 0xB), c->at = 1, spits(c, out, SPIT_CEILING);
    if (plays(c, v, out)) waits(c), c->rest = 15;
}
static void hops(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) {
        from(c, 8), c->at = 1;
        c->turn = off_facing(c, v->her, 0) + v->rnd() + 0x380 + (v->rnd() & 1) * 0x800;
        c->left = (v->rnd() & 0x3F) + 400;
    }
    c->dir += to_her(c, v, 0x60);
    /* (its speed is turned by the way it hops, and then by its facing with it) */
    const double a = turns(c->turn + c->dir + FLIP + c->turn);
    goes(c, v, c->left * cos(a), -c->left * sin(a), BODY);
    if (plays(c, v, out)) waits(c);
}

static void on_wall_begins(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out);

/* Em25_mv0a: its back to the wall, and backwards onto it */
static void to_wall(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    enum { TURN = 0x18, BACKS = 25, REACH = 450 };
    const int want = c->side << 10;
    if (!c->at) {
        from(c, 3), c->at = 1, c->dir &= 0xFFF;
        c->left = (want - c->dir) & 0xFFF, c->turn = TURN;
        if (c->left & 0x800) c->left = (c->dir - want) & 0xFFF, c->turn = -TURN;
    }
    if (c->at == 1) {
        if (c->left > 0) c->dir += c->turn, c->left -= TURN;
        else c->at = 2, c->dir = want;
        plays(c, v, out);
        return;
    }
    if (c->at == 2) from(c, 0xE), c->at = 3;
    goes_ahead(c, v, BACKS, THIN);
    if (!plays(c, v, out)) return;
    goes_ahead(c, v, REACH, THIN);
    c->place = PE_RE2_SPIDER_WALL, c->set = 0;
    c->pos[1] += CEILING_GAP, c->down = c->pos[1];
    c->crosses = c->turns_over = 0;
    on_wall_begins(c, v, out);
}

/* Em25_mv0b */
static void avoids(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) {
        from(c, 2), c->at = 1, c->left = 60;
        c->turn = pe_re2_goto(off_facing(c, (int[3]){v->other.x, 0, v->other.z}, c->dir), 0x40);
    }
    c->dir += c->turn;
    plays(c, v, out);
    if (!--c->left) waits(c);
    goes_ahead(c, v, v->stride + 0x64, BODY);
}

/* ---- on a wall ---- */

/* Em25_wall_init with Mv_wall000: down until it is 3500 over her, or 2200 over the water; one its room put there
 * (Mv_wall001) waits for her where it is */
static void on_wall_begins(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    c->round = c->seen = 0;
    from(c, 0), plays(c, v, out);
    if (c->set) { takes(c, W_WAITS); return; }
    const int over = v->her[1] - c->pos[1];
    if (over > 3500) {
        c->left = v->water ? (v->water - (c->pos[1] + 2200)) / 100 : (over - 3500) / 100;
        if (c->left > 0) { c->left += v->rnd() & 3, c->next = W_WAITS, takes(c, W_DOWN); return; }
    }
    takes(c, W_WAITS), c->at = 1, c->left = (v->rnd() & 0xF) + 0x1E;
}

static void wall_down(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) from(c, 2), c->at = 1;
    if (c->left) goes_on_wall(c, v, 100), c->left--;
    plays(c, v, out);
    if (!c->left) takes(c, W_WAITS), c->next = 0, c->left = (v->rnd() & 0xF) + 0xF;
}

/* Mv_wall200 and wall201 */
static void wall_waits(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) from(c, 0), c->at = 1;
    plays(c, v, out);
    if (c->set) {
        if (!c->wall) { const int side = c->side; locks_wall(c, v->room, side << 10), c->side = side; }
        if (v->dist >= 7200 && !she_is_near_it(c, v)) return;
        c->set = 0;
        takes(c, v->dist < 3000 ? W_SPITS : W_TURNS);
    } else if (--c->left <= 0) {
        takes(c, v->dist < 3000 && odds(v) ? W_SPITS : W_TURNS);
    }
}

/* Mv_wall30: side on, the way she is, with rests */
static void wall_turns(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) {
        c->turn = across_wall(c, v, 0x20);
        if (!c->turn) { takes(c, W_SPITS), from(c, 1), plays(c, v, out); return; }
        c->at = 1;
    }
    if (c->at == 1) from(c, 2), c->at = 2, c->wait = (v->rnd() & 0xF) + 0xF;
    if (c->at == 2) {
        rounds(c, c->turn);
        if (c->round == (c->turn > 0 ? 0x400 : 0xC00)) { takes(c, W_RUNS), plays(c, v, out); return; }
        if (!--c->wait) c->at = 3, c->wait = (v->rnd() & 0xF) + 1, from(c, 0);
    } else if (!--c->wait) {
        c->at = 1;
    }
    plays(c, v, out);
}

/* Mv_wall40: head up, and up to where it came onto the wall; faster when it was hit */
static void wall_climbs(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    static const int k_turn[8] = {64, -64, 64, -64, 32, -64, 64, -32};
    if (!c->at) c->at = 1, c->turn = c->next ? 0x40 : k_turn[v->rnd() & 7], c->turns_over = 1;
    if (c->at == 1) c->at = 2, c->wait = c->next ? 0xFF : (v->rnd() & 0xF) + 0xF, from(c, abs(c->turn) == 0x20 ? 2 : 1);
    switch (c->at) {
    case 2: {
        rounds(c, c->turn);
        const int step = abs(c->turn);
        if (((c->round - 0x800 + step) & 0xFFF) <= step * 2) {
            if (v->other.crosses) c->at = 4, from(c, 0);
            else c->at = 5;
        }
        if (!--c->wait) c->at = 3, c->wait = (v->rnd() & 0xF) + 0xF, from(c, 0);
        break;
    }
    case 3:
        if (!--c->wait) c->at = 1;
        break;
    case 4:
        if (v->other.crosses) break; /* fall through */
    case 5:
        c->at = 6, c->round = c->seen = 0x800, c->crosses = c->turns_over = 1;
        from(c, 2);
        break;
    default:
        goes_on_wall(c, v, 100);
        if (c->pos[1] <= c->down) c->pos[1] = c->down, takes(c, W_OVER);
    }
    plays(c, v, out);
}

/* Mv_wall50: onto the ceiling, once the other one there has made room */
static void wall_over(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) from(c, 0), c->at = 1;
    if (c->at == 1) {
        if (!v->other.is || v->other.place != PE_RE2_SPIDER_CEILING || other_off(c, v) > 2500) c->at = 2, from(c, 0xE);
        plays(c, v, out);
        return;
    }
    c->pos[1] -= 25;
    if (!plays(c, v, out)) return;
    c->place = PE_RE2_SPIDER_CEILING, c->dir = ((c->side << 10) + 0x800) & 0xFFF;
    c->pos[1] -= 475, c->no_wall = 150;
    goes_ahead(c, v, 1225, THIN);
    c->crosses = c->turns_over = 0, c->round = c->seen = c->wall = 0;
    waits(c);
}

/* Mv_wall60: at her along the wall */
static void wall_runs(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    enum { HER_WIDTH = 2000, HER_HEIGHT = 4300, TAKES = 20 };
    if (!c->at) from(c, 4), c->at = 1;
    if (c->at == 1) {
        if (plays(c, v, out)) c->at = 2, from(c, 5);
    } else if (c->at == 2) {
        const int walled = goes_on_wall(c, v, 300);
        plays(c, v, out);
        if (wall_ends(c, v->room, c->seen) || v->stopped || walled) c->at = 3, from(c, 7);
        const int hers = v->may && v->dist < HER_WIDTH && abs(c->pos[1] - v->her[1]) < HER_HEIGHT;
        out->hits_other = v->also.may && v->also.dist < HER_WIDTH && abs(c->pos[1] - v->also.y) < HER_HEIGHT && (v->also.first || !hers);
        if (hers || out->hits_other) out->hits = TAKES, c->at = 3, from(c, 7);
    } else if (plays(c, v, out)) {
        takes(c, W_CLIMBS), c->next = 0;
    }
}

/* Mv_wall70 */
static void wall_spits(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    if (!c->at) c->at = 1, c->left = 0x10, from(c, 1);
    if (c->at == 1) {
        const int by = across_wall(c, v, 0x40);
        rounds(c, by);
        if (!by || !--c->left) c->at = 2, from(c, 0xB), spits(c, out, v->dist < 3000 ? SPIT_NEAR : SPIT_FAR);
        plays(c, v, out);
    } else if (plays(c, v, out)) {
        takes(c, W_CLIMBS), c->next = 0;
    }
}

/* ---- off it ---- */

/* The first 0x40000 and 0x80000 marks in move 12 are on frames 12 and 180.
 * The dead routine finishes that clip, waits 30..61 frames and twitches in move 13, and so on while it lies.
 * PE ends the encounter after one twitch, rather than keeping a corpse in the fight; one that lies weak stays in it,
 * twitching, until it dies again, and that encounter ends after the twitch that follows. */
enum { TWITCH = 68 };
static int wait_of(const PeRe2SpiderDeath *d) { return 30 + (d->rnd ? d->rnd() & 31 : 0); }
void pe_re2_spider_death_begin(PeRe2SpiderDeath *d, int heavy, int landed, int (*rnd)(void)) {
    *d = (PeRe2SpiderDeath){.move = 12, .frame = landed ? 180 : 0, .rnd = rnd};
    d->delay = wait_of(d);
    d->dead_at = heavy && !landed ? 12 : 180;
}

int pe_re2_spider_death_step(PeRe2SpiderDeath *d) {
    if (d->move == 13) {
        if (d->frame < TWITCH) {
            if (++d->frame < TWITCH) return 0;
            if (!d->weak || d->again) return 1;
            d->delay = wait_of(d);
            return 0;
        }
        if (d->weak && !d->again && !--d->delay) d->frame = 0;
        return 0;
    }
    if (d->frame < 205) ++d->frame;
    else if (!--d->delay) {
        d->move = 13;
        d->frame = 0;
    }
    return 0;
}

int pe_re2_spider_redies(int weapon, int landed) {
    return weapon != 11 && (landed || !(pe_re2_spider_heavy(weapon) || weapon == 9));
}
int pe_re2_spider_body(const PeRe2SpiderDeath *d) { return d->weak && !d->again; }
int pe_re2_spider_death_again(PeRe2SpiderDeath *d, int weapon) {
    if (!pe_re2_spider_body(d)) return 0;
    d->again = 1, d->move = 13, d->frame = 0;
    if (weapon == 14) return 0;
    const int r = d->rnd ? d->rnd() & 3 : 0;
    return pe_re2_spider_heavy(weapon) || weapon == 9 ? r + 6 : r + 1;
}

int pe_re2_spider_heavy(int weapon) { return (weapon >= 5 && weapon <= 8) || weapon == 17; }
int pe_re2_spider_young(int weapon, int aloft, int dead, int (*rnd)(void)) {
    if (!pe_re2_spider_heavy(weapon)) return 0;
    return dead ? (rnd() & 3) + 6 : aloft ? (rnd() & 1) + 1 : 0;
}
int pe_re2_young_falls(PeRe2YoungFall *f, int floor) {
    enum { FASTER = 40, FASTEST = 800 };
    if (!f->spd) f->spd = FASTER;
    f->up -= f->spd;
    if (f->spd < FASTEST) f->spd += FASTER;
    if (f->up > floor) return 0;
    f->up = floor;
    return 1;
}

int pe_re2_spider_hit(PeRe2SpiderClimb *c, int heavy, int near, int dead) {
    if (c->does == FALLS) { c->dies |= dead; return PE_RE2_SPIDER_GOES_ON; }
    if (c->place == PE_RE2_SPIDER_FLOOR) return PE_RE2_SPIDER_GOES_ON;
    if (!dead) {
        if (c->turns_over) return PE_RE2_SPIDER_GOES_ON;
        if (!heavy || c->tough) {
            if (c->place == PE_RE2_SPIDER_CEILING) { takes(c, HURT), c->next = near; return PE_RE2_SPIDER_FLINCHES; }
            c->set = 0, c->next = 1, takes(c, W_CLIMBS);
            return PE_RE2_SPIDER_TURNS_UP;
        }
    }
    takes(c, FALLS);
    c->dies = dead, c->crosses = c->turns_over = 0;
    return PE_RE2_SPIDER_FALLS;
}

/* Em25_dm_ftl11 and ftl21, Em25_Die_nml10 and nml20: straight down, 40 a frame faster each; from the ceiling it rolls
 * the right way up, dead it is that at once; from a wall it lands facing as it turned */
static void falls(PeRe2SpiderClimb *c, const PeRe2SpiderView *v, PeRe2SpiderStep *out) {
    enum { FASTER = 40, OFF_WALL = 480, SHORT_OF = 400, ROLLS = 0x200, DEAD_FROM = 9, SOUND_LANDS = 5, SOUND_SPLASH = 6 };
    const int wall = c->place == PE_RE2_SPIDER_WALL;
    if (!c->at) {
        c->at = 1, c->spd = wall ? OFF_WALL : FASTER;
        from(c, c->dies && !wall ? 0xC : 1);
        if (c->dies) c->frame = DEAD_FROM;
        if (!wall) {
            c->place = PE_RE2_SPIDER_FLOOR, c->roll = c->dies ? 0 : 0x800;
            if (c->dies) c->pos[1] += 800;
        }
        plays(c, v, out);
        return;
    }
    if (c->at == 1) {
        const int on = v->water && c->dies ? v->water : v->ground;
        c->pos[1] += c->spd, c->spd += FASTER;
        if (c->roll) c->roll -= ROLLS;
        if (plays(c, v, out) && c->dies) c->frame = v->frames(v->ctx, c->move) - 1;
        if (c->pos[1] + (wall ? SHORT_OF : 0) < on) return;
        c->pos[1] = on;
        if (wall) {
            const int seen = c->seen;
            c->place = PE_RE2_SPIDER_FLOOR, c->round = c->seen = 0;
            c->dir = -(seen + (c->side << 10) * (c->side & 1)) & 0xFFF;
        }
        out->sound = v->water ? SOUND_SPLASH : SOUND_LANDS, out->swims = c->dies && v->water;
        if (c->roll) return;                               /* (it lands as its roll ends) */
        c->at = 2;
        if (!c->dies) from(c, 9);
        else if (wall) from(c, 0xC), c->frame = DEAD_FROM;
        return;
    }
    out->swims = c->dies && v->water;
    /* Em25_Die_nml102 enters the dead routine at the first 0x80000 mark. */
    if (c->dies && c->move == 12 && c->frame == 180) {
        out->move = 12;
        out->frame = c->frame;
        out->over = 1;
        return;
    }
    if (!plays(c, v, out)) return;
    if (!c->dies) out->landed = 1;
    else out->over = 1, c->frame = v->frames(v->ctx, c->move) - 1;
}

PeRe2SpiderStep pe_re2_spider_step(PeRe2SpiderClimb *c, const PeRe2SpiderView *v) {
    PeRe2SpiderStep out = {.move = c->move < 0 ? 0 : c->move, .sound = -1};
    if (c->rest) c->rest--;
    if (c->no_wall) c->no_wall--;
    switch (c->does) {
    case WAITS: ceiling_waits(c, v, &out); break;
    case WALKS: ceiling_walks(c, v, &out); break;
    case WHEELS: case FACES: ceiling_turns(c, v, &out); break;
    case CHARGES: ceiling_charges(c, v, &out); break;
    case SPITS: ceiling_spits(c, v, &out); break;
    case HOPS: hops(c, v, &out); break;
    case TO_WALL: to_wall(c, v, &out); break;
    case AVOIDS: avoids(c, v, &out); break;
    case W_BEGINS: on_wall_begins(c, v, &out); break;
    case W_DOWN: wall_down(c, v, &out); break;
    case W_WAITS: wall_waits(c, v, &out); break;
    case W_TURNS: wall_turns(c, v, &out); break;
    case W_CLIMBS: wall_climbs(c, v, &out); break;
    case W_OVER: wall_over(c, v, &out); break;
    case W_RUNS: wall_runs(c, v, &out); break;
    case W_SPITS: wall_spits(c, v, &out); break;
    case HURT:                                             /* Em25_dm_nml00 */
        if (!c->at) c->at = 1, from(c, 1);
        if (plays(c, v, &out)) {
            static const uint8_t k_next[8] = {WAITS, HOPS, WAITS, HOPS, WAITS, FACES, WAITS, FACES};
            takes(c, c->next ? HOPS : k_next[v->rnd() & 7]);
        }
        break;
    case FALLS: falls(c, v, &out); break;
    }
    c->dir &= 0xFFF;
    return out;
}
