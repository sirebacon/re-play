/* EM22.C Em22_mv03, Em22_mv05, Em22_mv06, Em22_mv0e, Em22_mv11, Em22_mv12, Em22_mv13, Em22_mv16, Em22_Atd_set_1;
 * EM24.C Em24_mv00, Em24_mv03, Em24_mv05, Em24_mv06, Em24_mv0b, Em24_mv0e, Em24_mv13, Em24_mv17, Em24_Atd_set_1, Em24_search_lv0. */
#include "pe_enemy_climb_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_room.h"

/* ---- a body on a surface ---- */

static double turns(int angle) { return angle * (acos(-1.0) / 2048); }
/* EM_SUB.C Direction_ck: the facing that goes along (u, v) */
static int facing_of(double u, double v) {
    if (u == 0) return v > 0 ? 0xC00 : 0x400;
    return (int)lround(atan2(-v, u) * 2048 / acos(-1.0)) & 0xFFF;
}

void pe_on_surface_floor(PeOnSurface *b) {
    memset(b->up, 0, sizeof b->up);
    for (int i = 0; i < 3; i++) b->up[i][i] = 1;
}

int pe_on_surface_which(const PeOnSurface *b) {
    if (b->up[2][1]) return b->up[2][1] > 0 ? PE_RE_ON_WALL_Z_MINUS : PE_RE_ON_WALL_Z_PLUS;
    if (b->up[0][1]) return b->up[0][1] > 0 ? PE_RE_ON_WALL_X_MINUS : PE_RE_ON_WALL_X_PLUS;
    return b->up[1][1] < 0 ? PE_RE_ON_CEILING : PE_RE_ON_FLOOR;
}

void pe_on_surface_way(const PeOnSurface *b, int turn, const double of[3], double out[3]) {
    const double a = turns(b->facing + turn), s = sin(a), c = cos(a);
    const double flat[3] = {c * of[0] + s * of[2], of[1], c * of[2] - s * of[0]};
    for (int i = 0; i < 3; i++) out[i] = b->up[i][0] * flat[0] + b->up[i][1] * flat[1] + b->up[i][2] * flat[2];
}

/* whole units, as the game's own places are */
static void ahead(const PeOnSurface *b, int turn, double x, double y, double z, int out[3]) {
    double way[3];
    pe_on_surface_way(b, turn, (double[3]){x, y, z}, way);
    for (int i = 0; i < 3; i++) out[i] = (int)lround(way[i]);
}

void pe_on_surface_goes(PeOnSurface *b, int turn, const int16_t spd[3]) {
    int by[3];
    ahead(b, turn, spd[0], spd[1], spd[2], by);
    for (int i = 0; i < 3; i++) b->pos[i] += by[i];
}

void pe_on_surface_matrix(const PeOnSurface *b, double m[3][3]) {
    static const double k_axis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int j = 0; j < 3; j++) {
        double way[3];
        pe_on_surface_way(b, 0, k_axis[j], way);
        for (int i = 0; i < 3; i++) m[i][j] = way[i];
    }
}

/* the two axes a surface's facings are reckoned in, and whether they go the other way round there (Goto00_super) */
static const uint8_t k_plane[3][2] = {{0, 2}, {2, 1}, {1, 0}};
static int signed_turn(int by) { return ((by + 0x800) & 0xFFF) - 0x800; }

int pe_on_surface_bearing_way(const PeOnSurface *b, int way) {
    const int on = pe_on_surface_which(b), u = k_plane[on >> 1][0], v = k_plane[on >> 1][1];
    int front[3];
    ahead(b, 0, 4096, 0, 0, front);
    const int off = way - facing_of(front[u], front[v]);
    return signed_turn(on & 1 ? -off : off);
}

int pe_on_surface_bearing(const PeOnSurface *b, const int to[3]) {
    const int on = pe_on_surface_which(b), u = k_plane[on >> 1][0], v = k_plane[on >> 1][1];
    return pe_on_surface_bearing_way(b, facing_of(to[u] - b->pos[u], to[v] - b->pos[v]));
}

void pe_on_surface_face_by(PeOnSurface *b, int bearing, int step) {
    const int off = (bearing + step) & 0xFFF;
    if (off < step * 2) return;
    b->facing = (b->facing + (off <= 0x800 ? step : -step)) & 0xFFF;
}

void pe_on_surface_tips(PeOnSurface *b, int axis, int quarters) {
    const int u = (axis + 1) % 3, v = (axis + 2) % 3;
    for (int n = quarters & 3; n > 0; n--)
        for (int j = 0; j < 3; j++) {
            const int8_t was = b->up[u][j];
            b->up[u][j] = (int8_t)-b->up[v][j], b->up[v][j] = was;
        }
}

/* ---- the lickers ---- */

enum { CLASS_CLIMBED = 0x200, CLASS_SOLID = 0x400 };
enum { MOVE_CREEP = 0, MOVE_WALK = 1, MOVE_STAND = 3, MOVE_READY = 6, MOVE_KILLED = 9, MOVE_DEAD = 0xB, MOVE_DOWN = 0xC, MOVE_LAND = 0xE,
       MOVE_CORNER_OUT = 0x10, MOVE_CORNER_IN = 0x11, MOVE_GETS_UP = 0x16, MOVE_OFF_WALL = 0x17, MOVE_FALLS = 0x19,
       MOVE_DOWN_LEFT = 0x1A, MOVE_DOWN_WALL = 0x1B, MOVE_OFF = 0x22 };
enum { FALLS_OFF_WALL, FALLS_CLIMBING, FALLS_STRAIGHT, FALLS_NONE };   /* EM22.C Em22_dm_fall, _fall_v; EM24.C Em24_dm_up; no fall */
enum { SCENE_DROPS, SCENE_FALLS, SCENE_WALKS, SCENE_LANDS, SCENE_HANGS };   /* EM22.C Em22_mv10, 11, 12, 16; 17 */
enum { SOUND_HURT = 7, SOUND_DIES = 8, SOUND_LANDS = 2 };
enum { AHEAD = 2200, STEP_OFF = 0x64F, WIDTH = 1000 / 2 };

/* its drop: letting go, and falling the right way up */
static int lets_go(const PeRe2Climber *c) { return c->kind == PE_RE2_LICKER2 ? 0xC : 0x12; }
static int lands(const PeRe2Climber *c) { return c->kind == PE_RE2_LICKER2 ? 0xD : 0x13; }

static void takes(PeRe2Climber *c, int does) { c->does = does, c->at = 0; }

static void plays_from(PeRe2Climber *c, int move) { c->move = move, c->frame = 0; }
/* a frame of the move it is in (Joint_move2), and 1 as that was its last */
static int plays(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out, int back) {
    const int asked = v->frames ? v->frames(v->ctx, c->move) : 0, n = asked > 0 ? asked : 30;
    const int at = c->frame < n ? c->frame : n - 1;
    out->move = c->move, out->frame = back ? n - 1 - at : at;
    c->frame = at + 1 < n ? at + 1 : 0;
    return !c->frame;
}
static int plays_move(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out, int move) {
    if (c->move != move) plays_from(c, move);
    return plays(c, v, out, 0);
}
/* the move's own travel this frame (Spd_get) */
static void its_travel(const PeRe2Climber *c, const PeRe2ClimbView *v, int16_t out[3]) {
    int16_t now[3] = {0}, was[3] = {0};
    if (v->travel) v->travel(v->ctx, c->move, c->frame, now);
    if (v->travel && c->frame) v->travel(v->ctx, c->move, c->frame - 1, was);
    for (int i = 0; i < 3; i++) out[i] = (int16_t)(now[i] - was[i]);
}

static const PeRe2Collider *wall_of(const PeRe2RoomCollision *room, int slot) {
    for (unsigned i = 0; slot && room && i < room->count; i++)
        if (room->entries[i].id && room->entries[i].slot == slot) return &room->entries[i];
    return NULL;
}

/* On the floor and the ceiling the room's solid things stop it (Sca_ck_em); on a wall that wall is what it goes by */
static void goes(PeRe2Climber *c, const PeRe2ClimbView *v, int turn, const int16_t spd[3]) {
    const double was_x = c->on.pos[0], was_z = c->on.pos[2];
    pe_on_surface_goes(&c->on, turn, spd);
    if (pe_on_surface_which(&c->on) > PE_RE_ON_CEILING || !v->room) return;
    double x = was_x, z = was_z;
    pe_imp_re2_slide_class(v->room, (unsigned)c->floor, CLASS_SOLID, &x, &z, c->on.pos[0] - was_x, c->on.pos[2] - was_z, WIDTH);
    c->on.pos[0] = (int)lround(x), c->on.pos[2] = (int)lround(z);
}
/* Mot_play2_sp: a frame of a move, carried by its own travel except on its last */
static int walks(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out, int move) {
    int16_t spd[3];
    if (c->move != move) plays_from(c, move);
    its_travel(c, v, spd);
    if (plays(c, v, out, 0)) return 1;
    goes(c, v, 0, spd);
    return 0;
}

void pe_re2_climb_lies(unsigned code, int16_t rot[3]) {
    static const int16_t k_rot[6][3] = {{0, 0, 0}, {0, 0, 0x400}, {0, 0, -0x400}, {-0x400, 0, 0}, {0x400, 0, 0}, {0x800, 0x800, 0}};
    memcpy(rot, k_rot[code < 6 ? code : 0], sizeof k_rot[0]);
}
static void lies_as(PeOnSurface *b, unsigned code) {
    int16_t rot[3];
    pe_re2_climb_lies(code, rot);
    pe_on_surface_floor(b);
    for (int axis = 2; axis >= 0; axis--) pe_on_surface_tips(b, axis, rot[axis] / 0x400);
}

unsigned pe_re2_climb_word(PeRe2Climber *c, unsigned was) {
    static const uint8_t k_code[6] = {0, 5, 2, 1, 4, 3};   /* by PE_RE_ON_* */
    const unsigned code = k_code[pe_on_surface_which(&c->on)];
    PeOnSurface as = {.facing = 0};
    double way[3];
    pe_on_surface_way(&c->on, 0, (double[3]){1, 0, 0}, way);
    lies_as(&as, code);
    double u = 0, v = 0;
    for (int i = 0; i < 3; i++) u += as.up[i][0] * way[i], v += as.up[i][2] * way[i];
    as.facing = facing_of(fabs(u) < 1e-9 ? 0 : u, v);
    memcpy(as.pos, c->on.pos, sizeof as.pos);
    c->on = as;
    const unsigned first = c->does == PE_RE2_SCENE ? was & 0xF : c->does == PE_RE2_ON_FLOOR ? 0 : code == 5 ? 2 : code ? 1 : was & 0xF;
    return (was & 0xF0F0) | code << 8 | first;
}

int pe_re2_climb_begin(PeRe2Climber *c, int kind, unsigned type, const int pos[3], int facing, int floor) {
    static const uint8_t k_does[4] = {PE_RE2_ON_FLOOR, PE_RE2_PATROLS, PE_RE2_HANGS, PE_RE2_SCENE};
    static const uint8_t k_side[5] = {0, PE_RE_SIDE_X_PLUS, PE_RE_SIDE_X_MINUS, PE_RE_SIDE_Z_PLUS, PE_RE_SIDE_Z_MINUS};
    const unsigned first = type & 0xF, lies = type >> 8 & 0xF;
    *c = (PeRe2Climber){.kind = kind, .move = -1, .floor = floor};
    memcpy(c->on.pos, pos, sizeof c->on.pos);
    c->on.facing = facing & 0xFFF;
    lies_as(&c->on, lies);
    if (lies < 5) c->side = k_side[lies];
    if (first > 3) return 0;
    if (kind == PE_RE2_LICKER2) {                          /* (it has neither scenes nor walls: 1 and 3 hang for the script) */
        c->does = !first ? PE_RE2_ON_FLOOR : first == 2 ? PE_RE2_HANGS : PE_RE2_SCENE, c->scene = SCENE_HANGS;
    } else if (type & 0x4000) {
        c->does = PE_RE2_SCENE, c->scene = (int)first;
    } else {
        c->does = k_does[first], c->scene = SCENE_HANGS;
    }
    return c->does != PE_RE2_ON_FLOOR;
}

int pe_re2_climb_may(int kind, unsigned type, int life, int rnd) {
    return kind == PE_RE2_LICKER && type & 0x10 && life < 50 && !(rnd & 3);
}

void pe_re2_climb_starts(PeRe2Climber *c, int kind, const int pos[3], int facing, int floor) {
    *c = (PeRe2Climber){.kind = kind, .move = -1, .floor = floor, .does = PE_RE2_CLIMBS};
    memcpy(c->on.pos, pos, sizeof c->on.pos);
    c->on.facing = facing & 0xFFF;
    pe_on_surface_floor(&c->on);
}

/* Em22_dm_leap, Em22_die_leap, Em24_dm_up, Em24_die_wall_v */
void pe_re2_climb_leap_hit(PeRe2Climber *c, int kind, const int pos[3], int facing, int floor, int dead) {
    pe_re2_climb_starts(c, kind, pos, facing, floor);
    c->fall = FALLS_STRAIGHT;
    c->dies = dead;
    c->knows = 1;
    takes(c, PE_RE2_FALLS);
}

int pe_re2_climb_hit(PeRe2Climber *c, int dead) {
    if (c->does == PE_RE2_ON_FLOOR) return 0;
    if (c->does == PE_RE2_FALLS) { c->dies |= dead; return 0; }        /* (it falls once: Damage_cnt's 0x80) */
    if (c->unhurt && !dead) return 0;
    c->fall = c->unhurt ? FALLS_NONE : c->kind == PE_RE2_LICKER2 && (dead || !c->wall) ? FALLS_STRAIGHT : c->on_way_up ? FALLS_CLIMBING : FALLS_OFF_WALL;
    c->dies = dead, c->knows = 1;
    takes(c, PE_RE2_FALLS);
    return 1;
}

int pe_re2_licker_hears(const PeRe2ClimbView *v) {
    if (!v->alive) return 0;
    return v->touched || v->loud || (v->dist < 3000 && v->walks);
}

/* Em22_search_lv1: Branch(L_pl, 3000, 5000, 7000). Under 3000 anything but her standing still (Player.Routine_1), to 5000
 * a shot, a step or a run (Room_player_flg 0x17), past it a shot or a run (5). (Her shot comes from her aiming, so it is
 * heard at any range; her turning on the spot isn't seen here.) */
int pe_re2_licker_listens(const PeRe2ClimbView *v) {
    if (!v->alive) return 0;
    return v->touched || v->loud || (v->dist < 5000 && v->walks);
}

int pe_re2_licker_turns_away(const PeRe2RoomCollision *room, int floor, const int pos[3], int facing, int spd, int *state) {
    const PeRe2Collider *wall;
    PeOnSurface b = {.facing = facing};
    int to[3];
    pe_on_surface_floor(&b);
    ahead(&b, 0, 1800, 0, 0, to);
    if (!pe_re_walls_at(room, pos[0] + to[0], pos[2] + to[2], 400, CLASS_SOLID, 1u << (floor & 31), &wall, 1)) return *state = 0;
    if (!*state) {
        const int off = signed_turn(facing - ((pe_re_walls_side(wall, pos) << 10) + 0x800));
        *state = off ? spd : -spd;
    }
    return *state;
}

/* ---- from one surface onto another (EM22_SUB.C) ---- */

/* Wall_turn_ck: whether 2200 ahead is where the surface it is on ends. `wall` the one there, or `at` the height. */
static int surface_ends(const PeRe2Climber *c, const PeRe2ClimbView *v, const PeRe2Collider **wall, int *at) {
    int to[3];
    ahead(&c->on, 0, AHEAD, 0, 0, to);
    for (int i = 0; i < 3; i++) to[i] += c->on.pos[i];
    *wall = NULL;
    if (pe_on_surface_which(&c->on) <= PE_RE_ON_CEILING)
        return pe_re_walls_at(v->room, to[0], to[2], 10, CLASS_CLIMBED, 1u << (c->floor & 31), wall, 1) != 0;
    return pe_re_walls_past(v->room, to, CLASS_CLIMBED | CLASS_SOLID, at);
}

/* Wall_turn_init: where it goes as it turns, and the way it faces */
static void turn_begins(PeRe2Climber *c, const PeRe2Collider *wall, int at) {
    const int on = pe_on_surface_which(&c->on);
    int dir;
    if (wall) {
        c->wall = wall->slot;
        memcpy(c->dest, c->on.pos, sizeof c->dest);
        pe_re_walls_edge_on(wall, c->on.pos, on, c->dest);
        dir = pe_re_walls_side_on(wall, c->on.pos, on, 0);
        const double a = turns(dir << 10);
        c->dest[0] += (int)lround(0x8A2 * cos(a)), c->dest[2] -= (int)lround(0x8A2 * sin(a));
        c->up_down = 0, c->there = 0;
    } else {
        const int down = at > c->on.pos[1];
        dir = on >= PE_RE_ON_WALL_Z_MINUS ? (down ? 2 : 0) : (down ? 1 : 3);
        c->dest[0] = c->on.pos[0], c->dest[2] = c->on.pos[2];
        c->dest[1] = at + (down ? -0x898 : 0x898);
        c->up_down = 1, c->there = 1;
    }
    c->turn_to = dir ^ 2;
}

/* Approach and Approach_one: 0x30 toward it, and there once past */
static void turning(PeRe2Climber *c) {
    int *pos = c->on.pos;
    if (!c->there) {
        const int dx = c->dest[0] - pos[0], dz = c->dest[2] - pos[2];
        const double far = hypot(dx, dz);
        if (far <= 0x30) pos[0] = c->dest[0], pos[2] = c->dest[2], c->there = 1;
        else pos[0] += (int)lround(dx * 0x30 / far), pos[2] += (int)lround(dz * 0x30 / far);
    }
    if (c->up_down) {
        const int dy = c->dest[1] - pos[1];
        pos[1] += dy > 0x30 ? 0x30 : dy < -0x30 ? -0x30 : dy;
    }
    pe_on_surface_face_by(&c->on, pe_on_surface_bearing_way(&c->on, c->turn_to << 10), 0x20);
}

/* Wall_turn_end: its new place, and the surface tipped a quarter over the way it was going */
static void turn_ends(PeRe2Climber *c) {
    static const int8_t k_tips[6][4][2] = {
        {{2, -1}, {0, -1}, {2, 1}, {0, 1}}, {{2, 1}, {0, 1}, {2, -1}, {0, -1}},
        {{1, -1}, {2, -1}, {1, 1}, {2, 1}}, {{1, 1}, {2, 1}, {1, -1}, {2, -1}},
        {{0, -1}, {1, -1}, {0, 1}, {1, 1}}, {{0, 1}, {1, 1}, {0, -1}, {1, -1}},
    };
    int by[3];
    ahead(&c->on, 0, 0x898, -0x69D, 0, by);
    c->on.pos[0] = c->dest[0] + by[0], c->on.pos[1] += by[1], c->on.pos[2] = c->dest[2] + by[2];
    const int8_t *tip = k_tips[pe_on_surface_which(&c->on)][c->turn_to & 3];
    pe_on_surface_tips(&c->on, tip[0], tip[1]);
}

/* EM22.C Em22_mv01: to the nearest wall it can climb, up that, and onto the ceiling */
static void climbs(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    const PeRe2Collider *wall;
    int at = 0;
    switch (c->at) {
    case 0:
        if (!plays_move(c, v, out, MOVE_READY)) return;
        c->at = 1;
        return;
    case 1: {
        const PeRe2Collider *walls[32];
        const int n = pe_re_walls_of(v->room, CLASS_CLIMBED, ~0u, walls, 32);
        int near = INT32_MAX;
        for (int i = 0; i < n && i < 32; i++) {
            const int side = pe_re_walls_side(walls[i], c->on.pos);
            const int off = abs(pe_re_walls_edge(walls[i], side) - c->on.pos[side & 1 ? 2 : 0]);
            if (off < near) near = off, c->to_wall = walls[i]->slot;
        }
        c->at = 2;
    } /* fall through */
    case 2:
        if (!(wall = wall_of(v->room, c->to_wall))) { takes(c, PE_RE2_ON_FLOOR); break; }     /* (none here to climb) */
        c->on.facing = c->on.facing & 0xFFF;
        pe_on_surface_face_by(&c->on, pe_on_surface_bearing(&c->on, (int[3]){wall->x0 + (wall->x1 - wall->x0) / 2, c->on.pos[1],
                                                                             wall->z0 + (wall->z1 - wall->z0) / 2}), 0x40);
        if (surface_ends(c, v, &wall, &at)) turn_begins(c, wall, at), c->unhurt = c->on_way_up = 1, c->at = 3;
        walks(c, v, out, MOVE_CREEP);
        return;
    case 4:
        if (surface_ends(c, v, &wall, &at)) turn_begins(c, wall, at), c->at = 5;
        walks(c, v, out, MOVE_CREEP);
        return;
    default:                                               /* 3 onto the wall, 5 onto the ceiling */
        if (!plays_move(c, v, out, MOVE_CORNER_IN)) { turning(c); return; }
        turn_ends(c);
        c->unhurt = 0;
        if (c->at++ == 5) c->on_way_up = 0, c->timer = 0, takes(c, PE_RE2_CREEPS);
        return;
    }
}

/* Em22_mv15: along the ceiling toward her, wherever she is, and down on her */
static void creeps(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    c->timer++;
    pe_on_surface_face_by(&c->on, pe_on_surface_bearing(&c->on, v->her), 0x40);
    walks(c, v, out, MOVE_CREEP);
    if (v->dist < 2500 || c->timer >= 0x100) c->knows = 2, takes(c, PE_RE2_HANGS);
}

/* The rest of a drop, from `at` 1: it lets go, turns over in the air, and lands. 1 once it has. */
static int drops(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    enum { FALLS_BY = 0x48 };
    int *y = &c->on.pos[1];
    if (c->at == 1) {
        c->spd[1] += FALLS_BY, *y += c->spd[1];
        if (plays_move(c, v, out, lets_go(c))) {
            c->at = 2, *y += 0xA8C;
            int to[3];
            ahead(&c->on, 0, AHEAD, 0, 0, to);
            c->on.facing = (facing_of(to[0], to[2]) + 0x100) & 0xC00;
            pe_on_surface_floor(&c->on);
        }
        return 0;
    }
    if (c->at == 2) {
        c->spd[1] += FALLS_BY, *y += c->spd[1];
        plays_from(c, lands(c)), plays(c, v, out, 0);
        if (*y + c->spd[1] + FALLS_BY >= 0) c->at = 3, plays_from(c, lands(c));
        if (*y > 0) *y = 0;                                /* (RE2 has it a frame under the floor) */
        return 0;
    }
    *y = 0;
    return plays(c, v, out, 0);
}

/* Em22_mv0b */
static void hangs(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    if (!c->at) {
        c->spd[1] = 0;
        plays_move(c, v, out, MOVE_STAND);
        if (c->knows == 2 || pe_re2_licker_hears(v)) c->at = 1, c->knows |= 1;
    } else if (drops(c, v, out)) {
        out->landed = 1;
    }
}

/* EM22_SUB.C Em22_wall_hosei: what its wall does 2200 on. LEAVES: something solid stands there */
enum { ROUND_NONE = -1, ROUND_OUT = -2, ROUND_LEAVES = -3 };
static int wall_ahead(PeRe2Climber *c, const PeRe2ClimbView *v) {
    const PeRe2Collider *there[32];
    int to[3], solid = 0;
    ahead(&c->on, 0, AHEAD, 0, 0, to);
    c->way = ((facing_of(to[0], to[2]) + 0x100) & 0xC00) >> 10;
    for (int i = 0; i < 3; i += 2) to[i] += c->on.pos[i];
    const uint32_t floors = 1u << (c->on.pos[1] / -1800 & 31);
    if (!pe_re_walls_at(v->room, to[0], to[2], 10, CLASS_CLIMBED, floors, there, 32)) return ROUND_OUT;
    const int n = pe_re_walls_at(v->room, to[0], to[2], 10, CLASS_CLIMBED | CLASS_SOLID, floors, there, 32);
    for (int i = 0; i < n && i < 32; i++) {
        if (!(there[i]->id & CLASS_CLIMBED)) { solid = 1; continue; }
        if (there[i]->slot != c->wall) {
            const int side = pe_re_walls_side(there[i], to);
            c->wall = there[i]->slot;
            if ((side ^ c->side) & 1) return side;
        } else {
            c->on.pos[c->side & 1 ? 2 : 0] = pe_re_walls_edge(there[i], c->side);
        }
    }
    return solid ? ROUND_LEAVES : ROUND_NONE;
}

/* Em22_mv07: round the walls until it hears her, or something stands in its way */
static void patrols(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    if (!c->at) c->at = 1, plays_from(c, MOVE_WALK);
    if (c->at == 1) {
        const int next = wall_ahead(c, v), heard = pe_re2_licker_hears(v);
        if (heard || next == ROUND_LEAVES) {
            c->knows |= heard;
            takes(c, PE_RE2_STEPS_DOWN);
            plays(c, v, out, 0);
            return;
        }
        if (next == ROUND_NONE) {
            int16_t spd[3];
            its_travel(c, v, spd);
            plays(c, v, out, 0);
            goes(c, v, 0, spd);
            return;
        }
        c->at = next == ROUND_OUT ? 3 : 2, c->next_side = next;
        plays_from(c, next == ROUND_OUT ? MOVE_CORNER_OUT : MOVE_CORNER_IN);
    }
    if (!plays(c, v, out, 0)) return;
    const PeRe2Collider *wall = wall_of(v->room, c->wall);
    const int out_side = c->at == 3, tips = c->way - c->side + (out_side ? 0 : c->way - c->next_side);
    const double a = turns((c->way + tips) << 10), step = out_side ? 0x670 : 0x69D;
    c->side = out_side ? (c->side + tips) & 3 : c->next_side;
    if (c->side & 1) c->on.pos[0] += (int)lround(step * cos(a));
    else c->on.pos[2] -= (int)lround(step * sin(a));
    if (wall) c->on.pos[c->side & 1 ? 2 : 0] = pe_re_walls_edge(wall, c->side);
    pe_on_surface_tips(&c->on, 1, tips);
    c->at = 0;
}

/* Em22_mv0d: down its wall, and off it at the foot */
static void steps_down(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    int off = c->side - c->way, *y = &c->on.pos[1];
    if (abs(off) > 1) off /= -3;
    if (!c->at) {
        c->unhurt = 0;
        if (*y >= -0x903) {
            c->left = *y > -0x631 || *y < -0x66D ? -(*y + STEP_OFF) : 0;
            c->spd[1] = c->left / 22;
            if (!c->left) *y = -STEP_OFF;
            plays_from(c, off < 0 ? MOVE_DOWN_LEFT : MOVE_DOWN), c->at = 1;
        } else {
            plays_from(c, MOVE_DOWN_WALL), c->left = off < 0, c->at = 3;
        }
    }
    if (c->at == 3) {
        int16_t spd[3];
        const int back = c->left;
        its_travel(c, v, spd);
        if (plays(c, v, out, back)) c->at = 0;
        goes(c, v, back ? 0x800 : 0, spd);
        return;
    }
    if (c->at == 1) {
        if (abs(c->left) > 20) c->left -= c->spd[1], *y += c->spd[1];
        if (!plays(c, v, out, 0)) return;
        const double a = turns(c->side << 10);
        c->on.pos[0] += (int)lround(STEP_OFF * cos(a)), c->on.pos[2] -= (int)lround(STEP_OFF * sin(a)), *y = 0;
        pe_on_surface_floor(&c->on);
        c->on.facing = c->way << 10, c->wall = 0, c->at = 2, c->timer = 0;
        return;
    }
    plays_move(c, v, out, MOVE_STAND);
    if (++c->timer >= 4) out->landed = 1;
}

/* Em22_die_wall, Em22_die_wall_v, Em24_die_wall_v and Em22_die_climb */
static void falls(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    enum { TURNS_OVER = 0x4F5, KILLED = 10 };
    int *pos = c->on.pos;
    const int straight = c->fall == FALLS_STRAIGHT;
    switch (c->at) {
    case 0:
        c->spd[0] = c->spd[1] = c->spd[2] = 0;
        out->sound = SOUND_HURT;
        if (c->fall == FALLS_NONE) {
            pe_on_surface_floor(&c->on), c->at = 8, out->sound = SOUND_DIES;
            plays_from(c, MOVE_KILLED), plays(c, v, out, 0);
            return;
        }
        if (straight) {
            pos[1] += 0x546, c->at = 3;
            pe_on_surface_floor(&c->on);
            plays_from(c, c->kind == PE_RE2_LICKER2 ? 19 : 25);
            plays(c, v, out, 0);
            break;
        }
        if (c->fall == FALLS_OFF_WALL) {
            if (c->side & 1) c->spd[2] = c->side == PE_RE_SIDE_Z_MINUS ? -150 : 150;
            else c->spd[0] = c->side == PE_RE_SIDE_X_PLUS ? 150 : -150;
        }
        /* EM24.C Em24_dm_fall: the wall side and direction select 17 or 18. */
        const int off_wall = c->kind == PE_RE2_LICKER2 ? 17 : MOVE_OFF_WALL;
        plays_from(c, c->fall == FALLS_CLIMBING ? MOVE_OFF : off_wall + (c->side >= (c->way ? c->way : 4)));
        c->at = 1 + plays(c, v, out, 0);
        if (c->fall == FALLS_CLIMBING) c->spd[1] = 0;
        break;
    case 1:
        c->at += plays(c, v, out, 0);
        if (c->fall == FALLS_CLIMBING && c->frame < 6 && c->at == 1) c->spd[1] = 0;
        break;
    case 2:
        pos[1] += TURNS_OVER;
        if (c->fall == FALLS_OFF_WALL) {
            c->on.facing = ((c->way << 10) - 0x800) & 0xFFF;
        } else {
            static const int8_t k_off[6][2] = {{0, 0}, {0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            const int8_t *off = k_off[pe_on_surface_which(&c->on)];
            pos[0] += 600 * off[0], pos[2] += 600 * off[1];
        }
        pe_on_surface_floor(&c->on);
        c->at = 3; /* fall through */
    case 3: {                                              /* the one frame of it, all the way down */
        const int falling = c->kind == PE_RE2_LICKER2 ? 19 : MOVE_FALLS;
        plays_from(c, falling), plays(c, v, out, 0);
        c->frame = 0;
        if (pos[1] < 0) break;
        c->wall = 0, c->at = 4 + plays(c, v, out, 0);
        break;
    }
    case 4:
        c->at += plays(c, v, out, 0);
        break;
    case 5:
        if (c->dies) {
            c->at = 9, out->sound = SOUND_DIES;
            plays_from(c, MOVE_DEAD), plays(c, v, out, 0);
            return;
        }
        plays_from(c, c->kind == PE_RE2_LICKER2 ? 0x10 : MOVE_GETS_UP), c->at = 6; /* fall through */
    case 6:
        if (plays(c, v, out, 0)) out->landed = 1;
        break;
    case 8:
        if (plays(c, v, out, 0)) c->at = 9, plays_from(c, MOVE_DEAD);
        return;
    case 9:
        if (plays(c, v, out, 0)) out->over = 1, c->at = KILLED;
        return;
    default:
        out->move = MOVE_DEAD, out->frame = (v->frames ? v->frames(v->ctx, MOVE_DEAD) : 1) - 1, out->over = 1;
        return;
    }
    if (pos[1] + c->spd[1] + 0x48 < 0) {
        if (c->fall != FALLS_CLIMBING) c->spd[1] += 0x30;
        for (int i = 0; i < 3; i++) pos[i] += c->spd[i];
        if (c->fall == FALLS_CLIMBING) c->spd[1] += 0x30;
    } else {
        pos[1] = 0;
    }
}

/* What its script has it do, each beginning at the script's word */
static void scene(PeRe2Climber *c, const PeRe2ClimbView *v, PeRe2ClimbStep *out) {
    int *y = &c->on.pos[1];
    const int told = v->free0 && *v->free0;
    if (!c->at) {
        const int hangs_for_it = c->scene == SCENE_HANGS;
        c->move = -1;
        plays_move(c, v, out, c->scene == SCENE_WALKS ? MOVE_CREEP : c->scene == SCENE_LANDS ? MOVE_LAND : MOVE_STAND);
        c->frame = 0, c->spd[1] = 0;
        if (hangs_for_it && !c->released) {                /* (a word from before it hung is not one) */
            c->released = 1;
            if (v->free0) *v->free0 = 0;
            return;
        }
        if (!told) return;
        c->at = 1, out->freed = c->scene != SCENE_WALKS && c->scene != SCENE_LANDS;
        if (!hangs_for_it && c->scene != SCENE_LANDS) *v->free0 = 0;
        if (c->scene == SCENE_FALLS) c->at = 2, plays_from(c, lands(c));
        return;
    }
    switch (c->scene) {
    case SCENE_WALKS:                                      /* across the window outside 2-01, until its script is done */
        if (c->at == 1) {
            if (!walks(c, v, out, MOVE_CREEP) && !told) return;
            if (told) c->at = 2;
            return;
        }
        out->move = MOVE_CREEP, out->frame = c->frame;
        return;
    case SCENE_LANDS:
        if (c->frame >= 5) *y = *y < -100 ? *y + 100 : *y > 100 ? *y - 100 : 0;
        if (walks(c, v, out, MOVE_LAND)) *y = 0, out->freed = out->landed = 1;
        return;
    default:
        if (c->at < 4) {
            if (c->scene == SCENE_FALLS && c->at == 2 && *y + c->spd[1] + 3 * 0x48 >= 0) out->sound = SOUND_LANDS;
            if (!drops(c, v, out)) return;
            if (c->scene == SCENE_HANGS) out->landed = 1;
            else c->at = 4;
            return;
        }
        walks(c, v, out, MOVE_STAND);                      /* ready, until its script lets it go */
        if (told) out->landed = 1;
    }
}

PeRe2ClimbStep pe_re2_climb_step(PeRe2Climber *c, const PeRe2ClimbView *v) {
    PeRe2ClimbStep out = {.move = c->move < 0 ? 0 : c->move, .sound = -1};
    switch (c->does) {
    case PE_RE2_HANGS: hangs(c, v, &out); break;
    case PE_RE2_PATROLS: patrols(c, v, &out); break;
    case PE_RE2_STEPS_DOWN: steps_down(c, v, &out); break;
    case PE_RE2_CLIMBS: climbs(c, v, &out); break;
    case PE_RE2_CREEPS: creeps(c, v, &out); break;
    case PE_RE2_FALLS: falls(c, v, &out); break;
    case PE_RE2_SCENE: scene(c, v, &out); break;
    default: break;
    }
    if (out.landed || c->does == PE_RE2_ON_FLOOR) {
        out.landed = 1;
        c->does = PE_RE2_ON_FLOOR, c->at = 0, c->on_way_up = c->unhurt = 0, c->wall = 0, c->on.pos[1] = 0;
        pe_on_surface_floor(&c->on);
    }
    return out;
}
