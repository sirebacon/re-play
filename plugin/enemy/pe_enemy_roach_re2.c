/* See pe_enemy_roach_re2.h. EM29.C: Em29_Init, Em29_taiki, Em29_run, Em29_fly, Em29_hold, Em29_fall, Em29_die1,
 * Em29_Dir_set, Em29_sel_hold and what EM_MAIN does round them. */
#include "pe_enemy_roach_re2.h"

#include <math.h>
#include <stdlib.h>

enum { FLAT = 0xC00, ENOUGH = 226, REACHES = 200, FLIGHT = 90, UNDERFOOT = 550, WEST = -27000, EAST = -7300 };

/* Hold_tbl */
const PeRe2RoachGrip pe_re2_roach_grip[PE_RE2_ROACH_GRIPS] = {
    {8, {245, -306, 10}, {0, 2048, -1024}},       {8, {97, -316, -106}, {9017, -546, -4165}},
    {8, {-43, -253, 50}, {7998, -41, -4835}},     {1, {150, -569, -102}, {460, 2000, 3426}},
    {1, {207, -169, 90}, {3906, 2160, 2976}},     {1, {134, -168, -194}, {3546, 2160, 2846}},
    {1, {182, 0, -40}, {284, 2286, 3036}},        {2, {125, 353, 90}, {143, 1460, 3046}},
    {3, {60, 279, -30}, {29, 2100, 3044}},        {5, {120, 256, 80}, {269, 1580, 2882}},
    {6, {47, 136, -100}, {69, 2522, 3052}},       {9, {-23, 230, -116}, {3515, 3416, 2876}},
    {10, {80, -30, -50}, {285, 3356, 3486}},      {11, {-30, -30, -50}, {133, 3576, 3197}},
    {12, {-14, -20, -70}, {0, 2866, 190}},        {13, {19, -4, 40}, {1280, 1126, 1876}},
    {13, {82, 206, 37}, {1849, 36, 960}},         {0, {-208, -674, 65}, {2319, 1842, 1139}},
    {0, {-202, -314, -74}, {1769, 1842, 999}},    {1, {-177, -14, 162}, {2689, 1842, 959}},
    {2, {163, -14, -58}, {3992, 3468, 3095}},     {3, {-180, -194, -8}, {4, 162, 2945}},
    {4, {-1, -354, -23}, {64, 3678, 3088}},       {6, {-213, -354, 47}, {3851, 4058, 3049}},
    {7, {-23, -354, 47}, {226, 4058, 3039}},      {10, {33, -354, 47}, {4031, 4058, 3379}},
    {13, {-34, -214, 35}, {55, 4058, 3119}},      {1, {-153, -214, -237}, {405, 3378, 3409}},
    {1, {8, -214, 226}, {545, 798, 2529}},        {8, {245, -306, 10}, {0, 2048, -1024}},
    {8, {97, -316, -106}, {9017, -546, -4165}},   {8, {-43, -253, 50}, {7998, -41, -4835}},
};

static double turn(int a) { return a * acos(-1.0) / 2048; }
static int cosine(int a) { return (int)lround(cos(turn(a)) * 4096); }
static int sine(int a) { return (int)lround(sin(turn(a)) * 4096); }
/* The way from one point to another in a plane (Direction_ck) */
static int way(int du, int dv) { return du || dv ? (int)lround(atan2(-dv, du) * 2048 / acos(-1.0)) & 0xFFF : 0x400; }

/* On the pipe's wall, `round` of the way about it */
static void on_the_wall(PeRe2Roach *r) {
    r->pos[2] = cosine(r->round) * PE_RE2_PIPE_R / 4096 + PE_RE2_PIPE_Z;
    r->pos[1] = -(sine(r->round) * PE_RE2_PIPE_R) / 4096 + PE_RE2_PIPE_Y;
    r->lies[1] = FLAT, r->lies[2] = FLAT - r->round;
}
static void to_the_wall(PeRe2Roach *r) {
    r->round = way(r->pos[2] - PE_RE2_PIPE_Z, r->pos[1] - PE_RE2_PIPE_Y);
    on_the_wall(r);
}

/* A frame of clip `move`: 1 as it ends (Mot_play) */
static int plays(PeRe2Roach *r, const PeRe2RoachView *v, int move) {
    if (r->move != move) r->move = move, r->next = 0;
    r->frame = r->next;
    const int ends = ++r->next >= v->frames(v->ctx, move);
    if (ends) r->next = 0;
    return ends;
}
static void turns(PeRe2Roach *r, int to, int most) {
    const int off = ((to - r->dir + 0x800) & 0xFFF) - 0x800;
    r->dir += off > most ? most : off < -most ? -most : off;
}
static void begins(PeRe2Roach *r, int does) { r->does = does, r->at = 0; }

static int picks(PeRe2Roaches *all, int (*rnd)(void)) {
    for (int i = 0; i < PE_RE2_ROACH_GRIPS; i++) {
        const int g = (rnd() & 0xFF) >> 3;
        if (!(all->taken >> g & 1)) { all->taken |= 1u << g; return g; }
    }
    for (int g = 0; g < PE_RE2_ROACH_GRIPS; g++)
        if (!(all->taken >> g & 1)) { all->taken |= 1u << g; return g; }
    return 0;
}
static void gives_up(PeRe2Roach *r, PeRe2Roaches *all) {
    if (r->grip >= 0) all->taken &= ~(1u << r->grip);
    r->grip = -1, r->wings = 0;
    to_the_wall(r);
    begins(r, PE_RE2_ROACH_WAITS);
}

void pe_re2_roach_begin(PeRe2Roach *r, const int pos[3], int (*rnd)(void)) {
    *r = (PeRe2Roach){.pos = {pos[0], pos[1], pos[2]}, .move = 1, .grip = -1, .free = 1};
    r->dir = (rnd() & 0xFF) << 4;
    to_the_wall(r);
}

static void waits(PeRe2Roach *r, const PeRe2RoachView *v) {
    r->free = 1;
    if (!r->at) {
        if (!plays(r, v, 1)) return;
        if (v->rnd() & 2) r->at = 1;
        else begins(r, PE_RE2_ROACH_RUNS);
    } else if (!plays(r, v, 0)) {
        if (v->rnd() & 2) r->at = 0;
        else begins(r, PE_RE2_ROACH_RUNS);
    } else {
        r->at = 0;
    }
}

static void runs(PeRe2Roach *r, const PeRe2RoachView *v, PeRe2RoachStep *out) {
    r->free = 1;
    if (!r->at) r->round = way(r->pos[2] - PE_RE2_PIPE_Z, r->pos[1] - PE_RE2_PIPE_Y), r->speed = 0, r->at = 1;
    if (r->at == 1) {
        if (!(v->rnd() & 3)) {
            begins(r, r->pos[1] < PE_RE2_PIPE_Y && !(v->rnd() & 3) ? PE_RE2_ROACH_FLIES : PE_RE2_ROACH_WAITS);   /* only from the upper half */
            return;
        }
        if ((v->rnd() & 3) == 2) out->sound = 0;
        r->to = r->dir - 0x400 + ((v->rnd() & 0xFF) << 3);
        r->at = 2;
    }
    if (r->speed < 140) r->speed += 20;
    const int off = ((r->to - r->dir + 0x800) & 0xFFF) - 0x800;
    if (off >= -32 && off < 32) r->at = 1;
    else r->dir += off > 0 ? 32 : -32;
    r->pos[0] += sine(r->dir) * r->speed / 4096;
    r->round = (r->round + cosine(r->dir) * r->speed / 4096 * 409600 / 1130400) & 0xFFF;
    on_the_wall(r);
}

static void flies(PeRe2Roach *r, PeRe2Roaches *all, const PeRe2RoachView *v, PeRe2RoachStep *out) {
    r->free = 1;
    if (!r->at) {
        out->sound = 3;
        r->wings = 1, r->had = 0, r->timer = r->gains = r->hums = r->speed = r->rise = 0;
        r->grip = picks(all, v->rnd);
        r->at = 1;
    }
    if (r->at == 1) {
        if (!plays(r, v, 2)) return;
        r->lies[0] = r->lies[1] = r->lies[2] = 0;
        r->dir = way(v->her[0] - r->pos[0], v->her[2] - r->pos[2]);
        r->timer = 0, r->at = 2;
        return;
    }
    plays(r, v, 3);
    const int dz = PE_RE2_PIPE_Z - r->pos[2], dy = PE_RE2_PIPE_Y - r->pos[1], off = (int)hypot(dz, dy);
    if (++r->hums == 16) r->hums = 0, out->sound = 3;
    if (off > PE_RE2_PIPE_R) {
        if (r->had || r->timer >= FLIGHT) { gives_up(r, all); return; }
        r->pos[2] = PE_RE2_PIPE_Z - dz * PE_RE2_PIPE_R / off, r->pos[1] = PE_RE2_PIPE_Y - dy * PE_RE2_PIPE_R / off;
        r->rise = 0;
    }
    if (r->timer < FLIGHT) r->timer++;
    int spot[3];
    const int known = v->alive && v->spot(v->ctx, r->grip, spot);
    if (known && hypot(r->pos[0] - spot[0], r->pos[2] - spot[2]) < REACHES && abs(r->pos[1] - spot[1]) < REACHES) {
        r->had = 1, r->free = 0;
        all->on_her++, out->took = 1;
        if (all->time >= ENOUGH) all->fatal = 1;
        begins(r, PE_RE2_ROACH_CLINGS);
        return;
    }
    if (known && r->timer < FLIGHT) {
        turns(r, way(spot[0] - r->pos[0], spot[2] - r->pos[2]), 64);
        const int rise = spot[1] - (r->pos[1] + r->rise);
        r->rise = rise > 100 ? 100 : rise < -100 ? -100 : rise;
    } else {
        r->rise++;
    }
    r->pos[1] += r->rise;
    if (r->speed < 200) r->speed += r->gains, r->gains = r->gains + 1;
    r->pos[0] += cosine(r->dir) * r->speed / 4096, r->pos[2] -= sine(r->dir) * r->speed / 4096;
}

static void clings(PeRe2Roach *r, PeRe2Roaches *all, const PeRe2RoachView *v, PeRe2RoachStep *out) {
    if (!r->at) out->sound = 3, r->timer = (v->rnd() & 0xFF) / 16 + 90, r->at = 1;
    plays(r, v, 2);
    v->spot(v->ctx, r->grip, r->pos);
    r->timer -= v->press ? 8 : 1;
    if (r->timer < 0 && !all->fatal) {
        begins(r, PE_RE2_ROACH_FALLS);
        all->on_her--, out->left = 1;
    }
    if (all->on_her >= 3) all->time++;                     /* each of them */
}

static void falls(PeRe2Roach *r, PeRe2Roaches *all, const PeRe2RoachView *v, PeRe2RoachStep *out) {
    if (!r->at) {
        v->spot(v->ctx, r->grip, r->pos);
        const int from = way(r->pos[0] - v->her[0], r->pos[2] - v->her[2]);
        r->away[0] = cosine(from) * 50 / 4096, r->away[1] = -sine(from) * 50 / 4096;
        r->dir = r->lies[0] = r->lies[1] = r->lies[2] = 0;
        r->timer = 0, r->rise = 20, r->at = 1;
    }
    r->pos[0] += r->away[0], r->pos[2] += r->away[1];
    r->rise += r->timer += 2, r->pos[1] += r->rise;
    if (abs(r->lies[2] - FLAT) > 16) r->lies[2] += r->lies[2] < FLAT ? -16 : 16;   /* (away from it, as RE2 has it) */
    const int ground = v->ground(v->ctx, r->pos);
    if (r->pos[1] < ground) return;
    out->sound = 1;
    r->pos[1] = ground;
    gives_up(r, all);
}

PeRe2RoachStep pe_re2_roach_step(PeRe2Roach *r, PeRe2Roaches *all, const PeRe2RoachView *v) {
    PeRe2RoachStep out = {.sound = -1};
    switch (r->does) {
    case PE_RE2_ROACH_WAITS: waits(r, v); break;
    case PE_RE2_ROACH_RUNS: runs(r, v, &out); break;
    case PE_RE2_ROACH_FLIES: flies(r, all, v, &out); break;
    case PE_RE2_ROACH_CLINGS: clings(r, all, v, &out); break;
    case PE_RE2_ROACH_FALLS: falls(r, all, v, &out); break;
    default: r->move = 4, r->frame = 0; return out;             /* it lies where she trod on it */
    }
    if (r->free) {
        r->pos[0] = r->pos[0] > EAST ? EAST : r->pos[0] < WEST ? WEST : r->pos[0];
        if (v->dist < UNDERFOOT && v->her[1] - 32 < r->pos[1] && v->walks) {
            if (r->grip >= 0) all->taken &= ~(1u << r->grip), r->grip = -1;
            r->wings = 1, out.crushed = 1, out.sound = 2;
            begins(r, PE_RE2_ROACH_CRUSHED);
            return out;
        }
    }
    if (all->on_her < 3) all->time = 0;
    if (all->fatal && r->grip < 0) begins(r, PE_RE2_ROACH_FLIES);
    return out;
}
