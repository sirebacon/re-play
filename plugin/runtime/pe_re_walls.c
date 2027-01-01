/* An imported room's walls between two points or around one. See pe_re_walls.h. The tests follow
 * bio2-ds's SCA.C in what they do (read for behaviour, written here independently). */
#include <math.h>
#include <stdint.h>

#include "pe_re_walls.h"

#define FLOOR_STEP 1800 /* one floor level, y down */
#define STEP 100        /* one of Type's steps */

/* A wall's top and bottom, y down: its bottom the lowest of its floors, its top that many levels and
 * steps up from floor 0 (Type's bits 6-10 and 11-15). */
static void wall_heights(const PeRe2Collider *c, int64_t *low, int64_t *high) {
    *low = 0;
    if (c->floors)
        for (uint32_t f = c->floors; !(f & 1); f >>= 1) *low -= FLOOR_STEP;
    *high = -(int64_t)((c->type >> 6) & 0x1F) * FLOOR_STEP - (int64_t)(c->type >> 11) * STEP;
}

void pe_re_walls_heights(const PeRe2Collider *c, int *low, int *high) {
    int64_t l, h;
    wall_heights(c, &l, &h);
    *low = (int)l, *high = (int)h;
}

/* The two sign tests SCA.C Sca_ck_line makes in one plane: the segment (a, b) crosses the box
 * (u0, v0) to (u0 + w, v0 + h) when it straddles a diagonal and the diagonal straddles it. 1 the
 * first diagonal crosses, 0 neither does (as its Ck_work < 0, then >= 0). */
static int straddles(int64_t au, int64_t av, int64_t bu, int64_t bv, int64_t u0, int64_t v0, int64_t w, int64_t h) {
    const int64_t lu = au - bu, lv = av - bv;
    int64_t c = (w * (av - v0) - h * (au - u0)) ^ (w * (bv - v0) - h * (bu - u0));
    c &= (lu * (v0 - av) - lv * (u0 - au)) ^ (lu * (v0 + h - av) - lv * (u0 + w - au));
    if (c < 0) return 1;
    c = (w * (v0 + h - av) - h * (au - u0)) ^ (w * (v0 + h - bv) - h * (bu - u0));
    c &= (lu * (v0 + h - av) - lv * (u0 - au)) ^ (lu * (v0 - av) - lv * (u0 + w - au));
    return c < 0;
}

/* SCA.C Sca_ck_line: an end inside a wall's box, or the line across one of its diagonals, in the
 * ground plan; with `heights`, the same in z-y and then x-y against its box from the lowest of its
 * floors up by Type's levels (1800 each) and steps (100 each). The shapes it passes over are
 * Sca_no_ck_tbl's. */
int pe_re_walls_between(const PeRe2RoomCollision *room, const int a[3], const int b[3], unsigned att, int heights) {
    static const uint8_t no_ck[16] = { 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0 };
    if (!room) return 0;
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (!(c->id & att) || no_ck[c->id & 15]) continue;
        const int64_t x0 = c->x0, z0 = c->z0, w = c->x1 - c->x0, d = c->z1 - c->z0;
        const int in1 = (uint64_t)(a[0] - x0) < (uint64_t)w && (uint64_t)(a[2] - z0) < (uint64_t)d;
        const int in2 = (uint64_t)(b[0] - x0) < (uint64_t)w && (uint64_t)(b[2] - z0) < (uint64_t)d;
        int in_flg = in1 ? 2 : in2 ? 2 : 3;
        if (!in1 && !in2 && !straddles(a[0], a[2], b[0], b[2], x0, z0, w, d)) continue;
        if (!heights) return 1;
        if (!c->floors) continue;
        int64_t low, high;
        wall_heights(c, &low, &high);
        const int64_t h = low - high;
        if (((uint64_t)(a[1] - high) < (uint64_t)h && (uint64_t)(a[2] - z0) < (uint64_t)d) ||
            ((uint64_t)(b[1] - high) < (uint64_t)h && (uint64_t)(b[2] - z0) < (uint64_t)d))
            in_flg ^= 2;
        else if (!straddles(a[2], a[1], b[2], b[1], z0, high, d, h))
            continue;
        if (((uint64_t)(a[1] - high) < (uint64_t)h && (uint64_t)(a[0] - x0) < (uint64_t)w) ||
            ((uint64_t)(b[1] - high) < (uint64_t)h && (uint64_t)(b[0] - x0) < (uint64_t)w)) {
            if (in_flg) return 1;
            continue;
        }
        if (straddles(a[0], a[1], b[0], b[1], x0, high, w, h)) return 1;
    }
    return 0;
}

/* Inside a circle of diameter `d` whose box starts at (x0, z0), widened by r. */
static int in_circle(double x, double z, double x0, double z0, double d, double r) {
    const double half = floor(d / 2);
    return half + r - hypot(x - (x0 + half), z - (z0 + half)) > 0;
}

/* Within the shape in the ground plan, the point already within its box widened by r. */
static int in_shape(const PeRe2Collider *c, double x, double z, double r) {
    const double w = c->x1 - c->x0, d = c->z1 - c->z0;
    /* the point's place across the widened box, 0 to 1 each way */
    const double u = (x - (c->x0 - r)) / (w + 2 * r), v = (z - (c->z0 - r)) / (d + 2 * r);
    switch (c->shape) {
    case 1: return u + v > 1; /* a diagonal, solid toward the +x +z corner */
    case 2: return v > u;     /* toward -x +z */
    case 3: return v < u;     /* toward +x -z */
    case 4: return u + v < 1; /* toward -x -z */
    case 5: {                 /* a diamond touching the box's sides at their middles */
        const double hw = floor(w / 2) + r, hd = floor(d / 2) + r;
        const double cx = c->x0 + floor(w / 2), cz = c->z0 + floor(d / 2);
        return hw > 0 && hd > 0 && fabs(x - cx) / hw + fabs(z - cz) / hd < 1;
    }
    case 6: return in_circle(x, z, c->x0, c->z0, w, r);
    case 7: /* along x: round ends of diameter d, straight between */
        if (x < c->x0 + floor(d / 2)) return in_circle(x, z, c->x0, c->z0, d, r);
        if (x >= c->x1 - floor(d / 2)) return in_circle(x, z, c->x1 - d, c->z0, d, r);
        return 1;
    case 8: /* along z */
        if (z < c->z0 + floor(w / 2)) return in_circle(x, z, c->x0, c->z0, w, r);
        if (z >= c->z1 - floor(w / 2)) return in_circle(x, z, c->x0, c->z1 - w, w, r);
        return 1;
    default: return 1; /* boxes and climbable boxes */
    }
}

int pe_re_walls_inside(const PeRe2RoomCollision *room, const int pos[3], int r, unsigned att) {
    if (!room) return 0;
    if (r < 0) r = 0;
    for (unsigned i = 0; i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        /* drops are never ground; slopes, stairs and troughs are walked, not walls */
        if (!(c->id & att) || c->shape == 10 || c->shape >= 11) continue;
        if (pos[0] < c->x0 - r || pos[0] >= c->x1 + r || pos[2] < c->z0 - r || pos[2] >= c->z1 + r) continue;
        if (!in_shape(c, pos[0], pos[2], r)) continue;
        int64_t low, high;
        wall_heights(c, &low, &high);
        if (low >= pos[1] && high < pos[1]) return 1;
    }
    return 0;
}

/* SCA.C Sca_get_stairs_high: stairs in steps, 450 up for every 540 along, from the top end down to their low floor */
static int64_t stairs_high(const PeRe2Collider *c, const int pos[3], int64_t low, int64_t high) {
    const int dir = (c->type >> 4) & 3;
    const int64_t along = dir == 0 ? c->x1 - pos[0] : dir == 1 ? pos[0] - c->x0 : dir == 2 ? c->z1 - pos[2] : pos[2] - c->z0;
    int64_t down = along / 540 * 450;
    if (down > low - high) down = low - high;
    return high + (down < 0 ? 0 : down);
}

int pe_re_walls_ground(const PeRe2RoomCollision *room, const int pos[3], int r, unsigned att, int *inside) {
    int64_t ground = 0;
    if (inside) *inside = pe_re_walls_inside(room, pos, r, att);
    if (r < 0) r = 0;
    for (unsigned i = 0; room && i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (!(c->id & att) || c->shape == 10) continue;
        if (pos[0] < c->x0 - r || pos[0] >= c->x1 + r || pos[2] < c->z0 - r || pos[2] >= c->z1 + r) continue;
        int64_t low, high;
        wall_heights(c, &low, &high);
        if (c->shape == 12) {
            high = stairs_high(c, pos, low, -(int64_t)((c->type >> 6) & 0x1F) * FLOOR_STEP);
        } else if (c->shape >= 11) {                       /* walked on: its surface there */
            double y;
            if (!pe_imp_re2_ground(room, pos[0], pos[2], &y)) continue;
            high = (int64_t)y;
        } else if (!in_shape(c, pos[0], pos[2], r)) {
            continue;
        }
        if (low >= pos[1] && high >= pos[1] && high < ground) ground = high;
    }
    return (int)ground;
}

/* The quarter of a box (u0, v0), w by d, that (u, v) is in, its diagonals taken in whole units as the game divides */
static int quarter(int64_t u, int64_t v, int64_t u0, int64_t v0, int64_t w, int64_t d) {
    const int64_t rise = w ? d * (u - u0) / w : 0;
    if (rise < v - v0) return -rise < v - v0 - d ? PE_RE_SIDE_Z_PLUS : PE_RE_SIDE_X_MINUS;
    return -rise > v - v0 - d ? PE_RE_SIDE_Z_MINUS : PE_RE_SIDE_X_PLUS;
}

int pe_re_walls_side(const PeRe2Collider *c, const int pos[3]) { return pe_re_walls_side_on(c, pos, PE_RE_ON_FLOOR, 0); }

int pe_re_walls_edge(const PeRe2Collider *c, int side) {
    switch (side & 3) {
    case PE_RE_SIDE_X_PLUS: return c->x1;
    case PE_RE_SIDE_Z_MINUS: return c->z0;
    case PE_RE_SIDE_X_MINUS: return c->x0;
    default: return c->z1;
    }
}

int pe_re_walls_side_on(const PeRe2Collider *c, const int pos[3], int surface, int turned) {
    int64_t low, high;
    int side;
    wall_heights(c, &low, &high);
    if (surface <= PE_RE_ON_CEILING) side = quarter(pos[0], pos[2], c->x0, c->z0, c->x1 - c->x0, c->z1 - c->z0);
    else if (surface <= PE_RE_ON_WALL_X_PLUS) side = quarter(pos[2], pos[1], c->z0, high, c->z1 - c->z0, low - high);
    else side = quarter(pos[1], pos[0], high, c->x0, low - high, c->x1 - c->x0);
    return turned && surface & 1 ? -side & 3 : side;
}

void pe_re_walls_edge_on(const PeRe2Collider *c, const int pos[3], int surface, int out[3]) {
    /* (across x the game takes y before z here, the other way about from Sca_get_dir_super) */
    static const uint8_t plane[3][2] = {{0, 2}, {1, 2}, {0, 1}};
    int64_t low, high;
    int from[3], to[3], ax[2];
    wall_heights(c, &low, &high);
    from[0] = c->x0, from[1] = (int)high, from[2] = c->z0, to[0] = c->x1, to[1] = (int)low, to[2] = c->z1;
    for (int k = 0; k < 2; k++) ax[k] = plane[surface >> 1][k];
    const int side = quarter(pos[ax[0]], pos[ax[1]], from[ax[0]], from[ax[1]], to[ax[0]] - from[ax[0]], to[ax[1]] - from[ax[1]]);
    const int which = ax[side & 1];
    out[which] = side == PE_RE_SIDE_X_PLUS || side == PE_RE_SIDE_Z_PLUS ? to[which] : from[which];
}

int pe_re_walls_of(const PeRe2RoomCollision *room, unsigned att, uint32_t floors, const PeRe2Collider **out, int max) {
    int n = 0;
    for (unsigned i = 0; room && i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (!(c->id & att) || !(c->floors & floors)) continue;
        if (n < max) out[n] = c;
        n++;
    }
    return n;
}

int pe_re_walls_at(const PeRe2RoomCollision *room, int x, int z, int r, unsigned att, uint32_t floors,
                   const PeRe2Collider **out, int max) {
    int n = 0;
    for (unsigned i = 0; room && i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        if (x + r < c->x0 || x - r >= c->x1 || z + r < c->z0 || z - r >= c->z1 || !(c->id & att) || !(c->floors & floors)) continue;
        if (n < max) out[n] = c;
        n++;
    }
    return n;
}

int pe_re_walls_past(const PeRe2RoomCollision *room, const int pos[3], unsigned att, int *at) {
    int64_t ceiling = room ? room->ceiling : INT32_MIN, top = 0;
    int in = pos[1] > 0;
    for (unsigned i = 0; room && i < room->count; i++) {
        const PeRe2Collider *c = &room->entries[i];
        int64_t low, high;
        if (!(c->id & att) || c->shape == 10) continue;
        if (pos[0] < c->x0 || pos[0] >= c->x1 || pos[2] < c->z0 || pos[2] >= c->z1) continue;
        if (c->shape < 11 && !in_shape(c, pos[0], pos[2], 0)) continue;
        wall_heights(c, &low, &high);
        if (high > pos[1]) continue;                       /* all of it is below */
        if (low >= pos[1] && high < pos[1]) in = 1, top = high < top ? high : top;
        if (low > ceiling) ceiling = low;
    }
    if (in && top < pos[1]) { *at = (int)top; return 1; }
    if (pos[1] < ceiling) { *at = (int)ceiling; return 1; }
    return 0;
}
