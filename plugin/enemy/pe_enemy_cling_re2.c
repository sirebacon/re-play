/* EM3A.C Em3a_Move, Em3a_Move_ikaku, Em3a_Move_newfly, Em3a_Move_taiki, Em3a_Move_turn, Em3a_Move_walk2,
 * Em3a_Mv_fly10, Em3a_Mv_fly20, Em3a_Mv_fly30, Em3a_steer_update, Set_fire, Set_schit, Set_smoke,
 * Set_under_smoke, Touch_ck_main, Wing_fast_main, Wing_set. */
#include "pe_enemy_cling_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_walls.h"

static int signed_turn(int by) { return ((by + 0x800) & 0xFFF) - 0x800; }

/* ---- the moth ---- */

enum { STOPS_IT = 0x400, ITS_RADIUS = 800, ONTO_WALL = 783, QUARTER = 0x400, TURNS_BY = 48, LANDS = 7 };

static void does(PeRe2Moth *m, int what) { m->does = what, m->stage = 0; }
static void clip(PeRe2Moth *m, int move) { m->move = move, m->frame = 0; }
static int plays(PeRe2Moth *m, const PeRe2MothView *v) {
    m->shows = m->frame;
    if (++m->frame < v->frames(v->ctx, m->move)) return 0;
    m->frame = 0;
    return 1;
}
static void goes(PeRe2Moth *m, const PeRe2MothView *v, int way, int units, int through) {
    const double a = (m->dir + way) * acos(-1.0) / 2048, dx = cos(a) * units, dz = -sin(a) * units;
    double x = m->pos[0], z = m->pos[2];
    m->walled = 0;
    if (v->room && !through) {
        pe_imp_re2_slide_enemy(v->room, v->floor, &x, &z, dx, dz, ITS_RADIUS);
        m->walled = fabs(x - m->pos[0] - dx) > 0.5 || fabs(z - m->pos[2] - dz) > 0.5;
    } else x += dx, z += dz;
    m->pos[0] = (int)lround(x), m->pos[2] = (int)lround(z);
}

void pe_re2_moth_hangs(PeRe2Moth *m, const int pos[3], int dir, int there) {
    const PeRe2MothView nowhere = {0};
    *m = (PeRe2Moth){.does = PE_RE2_MOTH_HANGS, .dir = dir & 0xFFF, .tilt = -QUARTER, .move = 8, .waits = 1};
    memcpy(m->pos, pos, sizeof m->pos);
    if (!there) goes(m, &nowhere, 0, ONTO_WALL, 1);                 /* Em3a_Mv_wallset00 */
}

int pe_re2_moth_flees(int life, int most, int *limit) {
    if (*limit <= 0 || life >= *limit * most / 3) return 0;
    --*limit;
    return 1;
}

void pe_re2_moth_goes(PeRe2Moth *m, const int pos[3], int dir, const int her[2]) {
    const int away = (int)lround(atan2(-(double)(her[1] - pos[2]), her[0] - pos[0]) * 2048 / acos(-1.0)) + 0x800;
    *m = (PeRe2Moth){.does = PE_RE2_MOTH_TURNS, .dir = dir & 0xFFF, .move = 3};
    memcpy(m->pos, pos, sizeof m->pos);
    /* Em3a_Move_escturn: about, to the nearest of the room's quarters */
    m->along = ((away & 0xC00) + ((away & 0x200) << 1)) & 0xFFF;
    const int by = signed_turn(m->along - m->dir);
    m->left = abs(by), m->way = by > 0 ? TURNS_BY : -TURNS_BY, m->from[0] = pos[0], m->from[1] = pos[2];
}

PeRe2MothStep pe_re2_moth_step(PeRe2Moth *m, const PeRe2MothView *v) {
    static const int8_t k_rocks[8] = {0, 12, 24, 12, 0, -12, -24, -12}, k_longer[8] = {0, 15, 0, -15, 0, 15, 0, -15};
    PeRe2MothStep out = {.sound = -1};
    switch (m->does) {
    case PE_RE2_MOTH_TURNS:
        m->dir = (m->dir + m->way) & 0xFFF, m->rock = k_rocks[m->timer++ & 7], m->left -= TURNS_BY;
        if (m->left <= 0) m->dir = m->along, m->rock = 0, does(m, PE_RE2_MOTH_RISES);
        plays(m, v);
        break;
    case PE_RE2_MOTH_RISES:                                 /* Em3a_Mv_fly00 */
        if (!m->stage) m->stage = 1, m->speed = 0, m->rise = -20, clip(m, 1);
        m->rise -= 20, m->pos[1] += (m->rise >> 4) - 54;
        if (m->rise < -340) m->speed = 360, m->add = 30, clip(m, 4), does(m, PE_RE2_MOTH_FLIES);
        plays(m, v);
        break;
    case PE_RE2_MOTH_FLIES: {                               /* Em3a_Mv_newfly10: over the top, down by half, and level off */
        const int walled = m->walled, over = v->ground - m->pos[1];
        m->rise += m->add;
        goes(m, v, 0, m->speed, 0), m->pos[1] += m->rise;
        if (m->pos[1] > v->ground) m->pos[1] = v->ground;
        if (!m->stage && m->rise >= 0) m->stage = 1, m->half = over / 2;
        else if (m->stage == 1 && v->ground - m->pos[1] <= m->half) m->stage = 2, m->add = -m->add;
        else if (m->stage >= 2) {
            if (m->pos[1] + 195 >= v->ground) { does(m, PE_RE2_MOTH_SETTLES); plays(m, v); break; }
            if (m->stage == 2 && m->rise <= m->add) m->stage = 3, m->rise = abs(m->add), m->add = 0;
        }
        if (abs(m->rise) < m->add * 2 && m->stage < 2 && walled) does(m, PE_RE2_MOTH_GETS_ON);
        plays(m, v);
        break;
    }
    case PE_RE2_MOTH_SETTLES:                               /* Em3a_Mv_newfly30 */
        if (!m->stage) m->stage = 1, m->timer = 15, m->pos[1] = v->ground, clip(m, 3);
        if (m->stage == 1) {
            goes(m, v, 0, 75, 0);
            if (!--m->timer || m->walled) m->stage = 2, m->timer = (v->rnd() & 0xF) + 15, clip(m, 0);
        } else if (!--m->timer) {
            const int pos[3] = {m->pos[0], m->pos[1], m->pos[2]};
            const int stuck = abs(pos[0] - m->from[0]) < 800 && abs(pos[2] - m->from[1]) < 800 ? m->stuck + 1 : 0;
            if (stuck >= 3) out.down = 1, does(m, PE_RE2_MOTH_FIGHTS);
            else pe_re2_moth_goes(m, pos, m->dir, v->her), m->stuck = stuck;
        }
        plays(m, v);
        break;
    case PE_RE2_MOTH_GETS_ON:                               /* Em3a_Mv_wall00 */
        if (!m->stage) m->stage = 1, clip(m, 5);
        if (plays(m, v)) goes(m, v, 0, ONTO_WALL, 1), m->tilt -= QUARTER, clip(m, 8), m->shows = 0, does(m, PE_RE2_MOTH_HANGS);
        break;
    case PE_RE2_MOTH_HANGS:                                 /* Em3a_Mv_wall10, Em3a_Mv_wallset10 */
        if (!m->stage) m->stage = 1, m->timer = k_longer[v->rnd() & 7] + 150;
        if (v->hit || (m->waits ? v->freed : !--m->timer)) does(m, PE_RE2_MOTH_LETS_GO);
        plays(m, v);
        break;
    case PE_RE2_MOTH_LETS_GO:                               /* Em3a_Mv_wall20 */
        if (!m->stage) m->stage = 1, m->rise = 0, m->along = m->dir, m->way = v->rnd() & 1 ? 64 : -64, clip(m, 4);
        m->tilt = m->tilt < 0 ? m->tilt + 0x80 : 0;
        m->dir = (m->dir + m->way) & 0xFFF;
        if (m->rise < 500) m->rise += 10;
        goes(m, v, m->along - m->dir, -70, 1), m->pos[1] += m->rise;
        if (m->pos[1] + ONTO_WALL >= v->ground) {
            out.sound = LANDS, m->pos[1] = v->ground - ONTO_WALL;
            if (m->tilt >= 0) m->pos[1] = v->ground, out.down = 1, clip(m, 0), does(m, PE_RE2_MOTH_FIGHTS);
        }
        plays(m, v);
        break;
    default: break;
    }
    out.move = m->move, out.frame = m->shows;
    return out;
}

void pe_re2_moth_matrix(const PeRe2Moth *m, double out[3][3]) {
    const double k = acos(-1.0) / 2048, cx = cos(m->rock * k), sx = sin(m->rock * k), cy = cos(m->dir * k), sy = sin(m->dir * k),
                 cz = cos(m->tilt * k), sz = sin(m->tilt * k);
    const double to[3][3] = {{cy * cz, -cy * sz, sy},
                             {cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy},
                             {sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy}};
    memcpy(out, to, sizeof to);
}

void pe_re2_moth_lies(const PeRe2Moth *m, int16_t rot[3]) {
    const int quarter = ((m->dir + 0x200) & 0xFFF) >> 10, up = quarter & 2 ? -m->tilt : m->tilt;
    rot[0] = (int16_t)(quarter & 1 ? up : 0), rot[1] = 0, rot[2] = (int16_t)(quarter & 1 ? 0 : up);
}

/* ---- G's fourth form ---- */

enum { CATCHES = 0x1100, REACHES = 1700, HIGH = 3200, STRAIGHT = 0x40 };

int pe_re2_g4_meets(const PeRe2RoomCollision *room, unsigned floor, const int pos[3], const int next[2], int off) {
    const PeRe2Collider *wall;
    if (!room || pos[1] >= -HIGH || abs(signed_turn(off)) <= STRAIGHT) return -1;
    if (!pe_re_walls_at(room, next[0], next[1], REACHES, CATCHES, 1u << (floor & 31), &wall, 1)) return -1;
    return pe_re_walls_side(wall, pos);
}

void pe_re2_g4_clings(PeRe2G4Cling *c, int side, int dir, int rise) {
    static const int16_t k_mirrored[4] = {0xC00, 0, 0x400, 0x800};         /* the way it goes along each side with move 16 */
    int along = side & 1 ? 0 : 0x400;
    if (((along - dir + 0x400) & 0xFFF) >= 0x800) along += 0x800;          /* Em34_kabe_dir: the nearer way along it */
    *c = (PeRe2G4Cling){.dir = dir & 0xFFF, .along = along, .speed = 400, .rise = rise, .move = along == k_mirrored[side & 3] ? 16 : 7};
}

int pe_re2_g4_cling_step(PeRe2G4Cling *c, int off, int frames, int rnd, int *go) {
    *go = 0;
    c->shows = c->frame;
    if (c->frame < 15) {
        const int by = signed_turn(c->along - c->dir);
        c->dir = (c->dir + (by > 0x80 ? 0x80 : by < -0x80 ? -0x80 : by)) & 0xFFF;
        *go = c->speed;
        c->speed = c->speed > 40 ? c->speed - 40 : 0;
    }
    if (c->frame >= 14 && c->frame < 22) c->rise -= 20 + (rnd & 0x7F);
    if (c->frame >= 22) {
        /* round to her, but only away from its wall */
        const int by = off > 0x80 ? 0x80 : off < -0x80 ? -0x80 : 0;
        if (c->move == 16 ? by > 0 : by < 0) c->dir = (c->dir + by) & 0xFFF;
        c->speed += 100;
    }
    if (c->rise < 0) c->rise = 0;
    return ++c->frame >= frames;
}
