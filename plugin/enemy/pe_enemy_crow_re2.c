#include "pe_enemy_crow_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_walls.h"

enum { STOPS_IT = 0x400, HIDES_HER = 0x8400 };               /* the walls (Sca_ck_em's and Sca_ck_line's classes) */
enum { FASTEST = 300, FAST = 230, SLOW = 100, WIDE = 350, NARROW = 100, FALLS_BY = 20 };
enum { FLAPS = 1, CRIES = 3, STRIKES_HER = 4, LANDS_ON = 5, CAWS = 6 };

static void does(PeRe2CrowFlight *c, int what) { c->does = what, c->at = 0; }
static void clip(PeRe2CrowFlight *c, int move, int from) { c->move = move, c->frame = from; }
static int out_of(uint8_t *count) { return (*count)-- == 0; }

/* A frame of its clip, backwards with `back`; 1 as it ends */
static int plays(PeRe2CrowFlight *c, const PeRe2CrowView *v, int back) {
    const int n = v->frames(v->ctx, c->move);
    c->shows = back ? n - 1 - c->frame : c->frame;
    if (c->shows < 0) c->shows = 0;
    if (++c->frame < n) return 0;
    c->frame = 0;
    return 1;
}

static int off(const PeRe2CrowFlight *c, double x, double z) {
    const int to = (int)lround(atan2(-(z - c->pos[2]), x - c->pos[0]) * 2048 / acos(-1.0));
    return ((to - c->dir + 0x800) & 0xFFF) - 0x800;
}
static void turns(PeRe2CrowFlight *c, double x, double z, int step) {
    const int by = off(c, x, z);
    c->dir = (c->dir + (by > step ? step : by < -step ? -step : by)) & 0xFFF;
}
static int faces(const PeRe2CrowFlight *c, const int at[2], int within) { return abs(off(c, at[0], at[1])) <= within; }
static int faces_her(const PeRe2CrowFlight *c, const PeRe2CrowView *v, int within) {
    return abs(off(c, v->her[0], v->her[2])) <= within;
}

/* `units` along its facing and `way` off it, as far as the walls let it */
static void goes_by(PeRe2CrowFlight *c, const PeRe2CrowView *v, int way, int units) {
    const double a = (c->dir + way) * acos(-1.0) / 2048, dx = cos(a) * units, dz = -sin(a) * units;
    double x = c->pos[0], z = c->pos[2];
    if (v->room) pe_imp_re2_slide_enemy(v->room, v->floor, &x, &z, dx, dz, c->radius);
    else x += dx, z += dz;
    if (fabs(x - c->pos[0] - dx) > 0.5 || fabs(z - c->pos[2] - dz) > 0.5) {
        const PeRe2Collider *met[8];
        const int n = pe_re_walls_at(v->room, (int)lround(c->pos[0] + dx), (int)lround(c->pos[2] + dz), c->radius, STOPS_IT,
                                     1u << (v->floor & 31), met, 8);
        c->walled = 1, c->side = n > 0 ? pe_re_walls_side(met[(n < 8 ? n : 8) - 1], c->pos) : -1;
    }
    c->pos[0] = (int)lround(x), c->pos[2] = (int)lround(z);
}
static void goes(PeRe2CrowFlight *c, const PeRe2CrowView *v) { goes_by(c, v, 0, c->speed), c->pos[1] += c->rise; }

static int ground(const PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    const int at = v->room ? pe_re_walls_ground(v->room, c->pos, PE_RE2_CROW_SITS_UP, STOPS_IT, NULL) : v->her[1];
    return at - PE_RE2_CROW_SITS_UP;
}
static int sees_her(const PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    return !v->room || !pe_re_walls_between(v->room, c->pos, v->her, HIDES_HER, 0);
}

static void wanders(PeRe2CrowFlight *c, int most, int (*rnd)(void)) { c->wanders = (uint8_t)(rnd() & most), c->area = rnd(); }

void pe_re2_crow_begin(PeRe2CrowFlight *c, unsigned type, const int pos[3], int dir, int flying) {
    *c = (PeRe2CrowFlight){.dir = dir & 0xFFF, .radius = WIDE, .glides = !flying && (type & 0x40), .timed = flying != 0,
                           .does = flying ? PE_RE2_CROW_FLIES : PE_RE2_CROW_WAITS, .side = -1};
    memcpy(c->pos, pos, sizeof c->pos);
}

/* ---- sitting ---- */

/* Em21_br_wait_i, Em21_mv_wait_i: it looks about, caws, pecks at the ground, and waits a little between */
enum { W_PAUSES, W_CAWS, W_ONCE, W_BACK, W_LOOKS, W_TURNS, W_PECKS, W_WAITS, W_PLAYS, W_PLAYS_BACK, W_CAWING, W_LOOKING, W_STAYS,
       W_DOWN, W_UP };
static void waits(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (v->dist <= 1800 || (v->runs && v->dist <= 5400) || v->shot || (c->timed && c->timer-- == 0)) {
        does(c, PE_RE2_CROW_WAKES);
        return;
    }
    switch (c->at) {
    case W_PAUSES: c->cnt = (uint8_t)(v->rnd() % 100), c->at = W_WAITS; break;
    case W_CAWS: clip(c, 0, v->rnd() % 5), c->cnt = 5, c->at = W_CAWING; break;
    case W_ONCE: clip(c, 1, 0), c->at = W_PLAYS; break;
    case W_BACK: clip(c, 1, 0), c->at = W_PLAYS_BACK; break;
    case W_LOOKS: clip(c, 1, 0), c->at = W_LOOKING; break;
    case W_TURNS: clip(c, 2, v->rnd() % 7), c->at = W_PLAYS; break;
    case W_PECKS:
        clip(c, 10, 0), c->cnt = (uint8_t)(v->rnd() % 5 + 15);
        c->home[0] = c->pos[0], c->home[1] = c->pos[2], c->at = W_DOWN;
        break;
    case W_WAITS:
        if (!c->cnt) {
            c->tmp = (uint8_t)(v->rnd() % 7);
            c->at = c->tmp < 6 ? c->tmp : v->rnd() & 0xF ? W_PAUSES : W_PECKS;
        }
        c->cnt--;
        break;
    case W_PLAYS_BACK: if (plays(c, v, 1)) c->at = W_PAUSES; break;
    case W_CAWING:
        if (out_of(&c->cnt) && v->rnd() & 1) out->sound = CAWS;
        /* fall through */
    case W_PLAYS: if (plays(c, v, 0)) c->at = W_PAUSES; break;
    case W_LOOKING: if (plays(c, v, 0)) c->at = W_STAYS, c->cnt = (uint8_t)(v->rnd() % 100); break;
    case W_STAYS:
        if (!c->cnt) c->at = W_BACK;
        c->cnt--;
        break;
    case W_DOWN: case W_UP: {                              /* its foot stays where it is */
        const int ended = plays(c, v, c->at == W_DOWN);
        c->pos[0] -= v->stride[0], c->pos[2] -= v->stride[1];
        if (c->at == W_DOWN) {
            if (c->frame == c->cnt) c->frame = v->frames(v->ctx, 10) - 1 - c->frame, c->at = W_UP;
        } else if (ended) c->at = W_PAUSES, c->pos[0] = c->home[0], c->pos[2] = c->home[1];
        break;
    }
    }
}

/* Em21_mv_go_wait_i */
static void wakes(PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    if (!c->at) c->at = 1, c->cnt = v->rnd() & 7;
    if (out_of(&c->cnt)) does(c, c->glides ? PE_RE2_CROW_GLIDES : PE_RE2_CROW_TAKES_OFF);
}

/* ---- up, and down ---- */

/* Em21_mv_take_off_i: a slow lift, then by beats of its wings */
static void takes_off(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    static const struct { uint8_t rise, count, then; } k_beat[5] = {{10, 0, 1}, {80, 6, 2}, {60, 4, 3}, {100, 9, 4}, {80, 0xFF, 5}};
    if (c->at < 5) {
        const int beat = c->at;
        if (!beat || beat == 2) if (v->rnd() & 1) out->sound = FLAPS;
        if (!beat || beat == 4) out->feathers = !(v->rnd() & 7);
        c->rise = -k_beat[beat].rise, c->cnt = k_beat[beat].count;
        if (beat < 4) c->tmp = k_beat[beat].then;
        if (!beat) {
            const int from = v->rnd() & 7;
            clip(c, 7, from), c->cnt = (uint8_t)(9 - from);
            c->wall = 0, c->speed = (v->rnd() & 0x1F) + 100, c->timed = 1;
        }
        c->at = 5;
    }
    if (!--c->cnt) c->at = c->tmp;
    /* (one turn in two is for a point of the room that is her place less its own: RE2's own slip) */
    if (v->rnd() & 1) turns(c, v->her[0] - c->pos[0], v->her[2] - c->pos[2], 0x20);
    else turns(c, v->her[0], v->her[2], 0x20);
    goes(c, v);
    if (c->speed < FASTEST) c->speed++;
    if (plays(c, v, 0)) does(c, PE_RE2_CROW_FLIES);
}

/* Em21_mv_glide_i: off a high place, level at first and then down at her */
static void glides(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (c->at == 3) { does(c, PE_RE2_CROW_FLIES); return; }
    if (!c->at) {
        c->glides = 0;
        if (v->rnd() & 1) out->sound = FLAPS;
        clip(c, 6, v->rnd() & 7);
        c->wall = 0, c->speed = (v->rnd() & 7) + 60, c->rise = 0, c->timed = 1;
        c->cnt = 12, c->cnt2 = 0, c->tmp = 1, c->at = 2;
    } else if (c->at == 1) {
        c->speed = (v->rnd() & 7) + 80, c->rise = 80, c->cnt = 0xFF, c->cnt2 = 0x20, c->at = 2;
    }
    out->safe = !c->cnt2;
    turns(c, v->her[0], v->her[2], c->cnt2);
    goes(c, v);
    if (c->speed < FASTEST) c->speed++;
    if (plays(c, v, 0)) c->at = 3;
    if (out_of(&c->cnt)) c->at = c->tmp;
}

/* Em21_mv_landing_i */
static void lands(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    const int down = ground(c, v);
    if (c->at < 2) {
        if (!c->at) clip(c, 3, 0), c->wall = 0, c->cnt = 0, c->speed = 50, c->rise = 120, c->at = 1;
        if (out_of(&c->cnt)) {
            if (v->rnd() & 1) out->sound = FLAPS;
            c->cnt = 15;
        }
        goes(c, v);
        if (c->pos[1] - down > -300) c->at = 2;
        plays(c, v, 0);
        return;
    }
    if (c->at < 6) {
        if (c->at == 2) clip(c, 10, 0), c->speed = 50, c->rise = 15, c->cnt = 15, c->tmp = 3;
        if (c->at == 3) c->cnt = 5, c->tmp = 4;
        if (c->at < 4 && v->rnd() & 1) out->sound = FLAPS;
        if (c->at == 4) c->speed = 10, c->rise = 0, c->pos[1] = down, c->cnt = 0xFF;
        c->at = 5;
        if (!--c->cnt) c->at = c->tmp;
        goes(c, v);
        if (c->pos[1] > down) c->pos[1] = down;
        if (plays(c, v, 0)) c->speed = 10, c->at = 6, clip(c, 8, 0);
        return;
    }
    turns(c, c->dest[0], c->dest[1], 0x60);
    c->rise = 0;
    goes(c, v);
    c->pos[1] = ground(c, v);
    if (!plays(c, v, 0)) return;
    if (v->alive) c->timer = (uint16_t)(v->rnd() << 1);
    does(c, v->alive ? PE_RE2_CROW_TAKES_OFF : PE_RE2_CROW_WAITS);
}

/* Em21_mv_jump_i */
static void hops(PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    if (!c->at) c->at = 1, clip(c, 8, 0);
    turns(c, c->dest[0], c->dest[1], 0x60);
    if (plays(c, v, 0)) c->timer = v->rnd() & 0xF, does(c, PE_RE2_CROW_WAITS);
}

int pe_re2_crow_left_limp(int weapon) { return (weapon >= 5 && weapon <= 11) || weapon == 17; }

/* Em21_dead_normal: dead on its back it lies a while, kicks or beats its wings a little, and lies longer each time until
 * it lies still for good; the last ones at half the pace */
static void twitches(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    enum { WEAK = 90, LAST = 150, KICKS_FROM = 11 };
    const int weak = c->timer > WEAK;
    if (c->at == 6) {
        if (!out_of(&c->cnt)) return;
        const int kicks = weak || !(v->rnd() & 1);
        c->frame = kicks ? KICKS_FROM : 0, c->cnt = weak ? 6 : kicks ? 7 : 12, c->at = 7;
        return;
    }
    if (!weak || !(++c->cnt2 & 1)) {
        if (!c->frame && v->rnd() & 1 && c->timer < WEAK) out->sound = CRIES;
        plays(c, v, 0), c->cnt--;
    }
    if (c->cnt) return;
    c->timer = (uint16_t)(c->timer + (v->rnd() & 0xF) + 10);
    if (c->timer > LAST || v->hurry) out->over = 1;
    else c->cnt = (uint8_t)c->timer, c->at = 6;
}

/* Em21_mv_fall_i (it flew into a wall), Em21_mv_crash_i (into her) and Em21_dm00 (it was shot): down it comes, faster by
 * 20 a frame, lies a moment and gets up */
static void falls(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!c->at) {
        out->sound = c->does == PE_RE2_CROW_HITS ? STRIKES_HER : CRIES;
        out->hits = c->does == PE_RE2_CROW_HITS;
        clip(c, 9, 0), c->rise = c->speed = 0, c->fall = 0, c->at = 1;
        if (out->hits) c->met = 0;
        else c->wall = 0;
        if (c->does == PE_RE2_CROW_IS_SHOT) {
            c->speed = 100, c->cnt = c->cnt2 = 3;
            c->tmp = v->rnd() & 1, out->feathers = (v->rnd() & 1) | 2;
        }
    }
    if (c->at == 1 && plays(c, v, 0)) c->at = 2;
    if (c->at < 3) {
        if (c->does == PE_RE2_CROW_IS_SHOT) {
            out->feathers += out_of(&c->cnt), out->feathers += out_of(&c->cnt2);
            goes_by(c, v, c->along, c->speed);
            if (abs(c->roll) < 0x800) c->roll += c->tmp ? 200 : -200;
        }
        c->fall += FALLS_BY, c->pos[1] += c->fall;
        const int down = ground(c, v);
        if (c->pos[1] <= down) return;
        out->sound = LANDS_ON;
        c->pos[1] = down, c->roll = 0;
        clip(c, 11, 0), c->cnt = v->rnd() & 0xF, c->at = 3;
        if (c->last) c->cnt = 11, c->at = 5;
        return;
    }
    if (c->last) {                                          /* it kicks, and is dead */
        if (c->at < 5) c->cnt = 11, c->at = 5;
        if (c->at > 5) { twitches(c, v, out); return; }
        if (!out_of(&c->cnt)) plays(c, v, 0);
        else if (c->limp) out->over = 1;
        else c->timer = c->cnt = (uint8_t)((v->rnd() & 0x1F) + 25), c->cnt2 = 0, c->at = 6;
        return;
    }
    if (c->at == 3) {
        if (out_of(&c->cnt)) c->at = 4;
        plays(c, v, 0), c->frame = c->shows;
        return;
    }
    if (!plays(c, v, 0)) return;
    /* (one that fell off a wall always hops; one shot hops when what it is after is behind it) */
    const int ahead = faces(c, c->dest, 0x400);
    if (c->does == PE_RE2_CROW_DROPS || (c->does == PE_RE2_CROW_HITS ? ahead : !ahead)) does(c, PE_RE2_CROW_HOPS);
    else c->timer = v->rnd() & 0xF, does(c, PE_RE2_CROW_WAITS);
}

/* ---- in the air ---- */

/* Em21_sca_avoid_ck: straight into a wall at speed it drops; after ten frames along one it turns about, or once in a while
 * lands; and it slows down */
static void minds_walls(PeRe2CrowFlight *c, int walled, const PeRe2CrowView *v) {
    if (!walled) { c->wall = 0; return; }
    if (!c->wall && c->speed > FAST && c->side >= 0) {
        const int in = ((c->side << 10) + 0x800 - c->dir + 0x800) & 0xFFF;
        if (abs(in - 0x800) < 0x80) does(c, PE_RE2_CROW_DROPS);
    }
    if (c->wall > 10) does(c, v->rnd() & 0x7F ? PE_RE2_CROW_TURNS : PE_RE2_CROW_LANDS);
    if (c->speed > SLOW) c->speed -= 4;
    c->wall++;
}

/* Em21_attack_ck */
static void minds_her(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!v->alive) return;
    const int sees = sees_her(c, v);
    if (c->joins && sees) {
        does(c, PE_RE2_CROW_GOES_FOR_HER);
        c->joins = c->hangs_back = c->rests = 0;
        return;
    }
    if (c->rests) { c->rests--; return; }
    if (v->may && v->dist > 900 && v->dist < 7200 && !v->taken && sees && faces_her(c, v, 0x100)) {
        c->has_her = 1;
        if (!(v->rnd() & 0xF)) does(c, PE_RE2_CROW_DIVES);
        else does(c, PE_RE2_CROW_GOES_FOR_HER), out->takes = 1;
        return;
    }
    if (!v->touches) { c->met = 0; return; }
    if (!c->met && c->speed > FAST && v->may && !v->taken && faces_her(c, v, 0x100)) does(c, PE_RE2_CROW_HITS);
    if (c->met > 10) does(c, PE_RE2_CROW_TURNS), wanders(c, 0x7F, v->rnd);
    if (c->speed > SLOW) c->speed -= 4;
    c->met++;
}

/* Em21_run_away_ck */
static void flees(PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    if (!c->flees) return;
    c->radius = WIDE, c->rests = 30;
    wanders(c, 0x9D, v->rnd);
    does(c, PE_RE2_CROW_FLIES);
    c->flees = c->hangs_back = c->joins = 0;
}

static void decides(PeRe2CrowFlight *c, int walled, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    switch (c->does) {
    case PE_RE2_CROW_FLIES:
        if (v->dist > 7200) does(c, v->rnd() & 1 ? PE_RE2_CROW_LANDS : PE_RE2_CROW_TURNS);
        if (!(v->rnd() & 0xF)) {
            c->timer = v->rnd() & 0x3F;
            does(c, c->pos[1] > v->her[1] - 3600 ? PE_RE2_CROW_RISES : PE_RE2_CROW_SINKS);
        }
        break;
    case PE_RE2_CROW_RISES:
        if (c->pos[1] < v->her[1] - 4800) does(c, PE_RE2_CROW_FLIES);
        if (c->timer-- == 0) does(c, PE_RE2_CROW_FLIES);
        break;
    case PE_RE2_CROW_SINKS:
        if (c->pos[1] > v->her[1] - 1800) does(c, PE_RE2_CROW_FLIES);
        if (c->timer-- == 0) does(c, PE_RE2_CROW_FLIES);
        break;
    case PE_RE2_CROW_DIVES:
        if (!faces_her(c, v, 0x60) || !sees_her(c, v)) does(c, PE_RE2_CROW_FLIES);
        /* fall through */
    case PE_RE2_CROW_TURNS: case PE_RE2_CROW_HITS: flees(c, v); return;
    case PE_RE2_CROW_GOES_FOR_HER:
        if (!faces_her(c, v, 0xC0) || !sees_her(c, v)) c->radius = WIDE, does(c, PE_RE2_CROW_FLIES);
        flees(c, v);
        return;
    default: return;
    }
    minds_walls(c, walled, v);
    minds_her(c, v, out);
    flees(c, v);
}

/* Em21_mv_flight_i, Em21_mv_up_i, Em21_mv_down_i */
static void flies(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!c->at) {
        c->at = 1;
        if (c->does == PE_RE2_CROW_FLIES) {
            const int beats = !(v->rnd() & 1);
            clip(c, beats ? 4 : 3, 0), c->tmp = beats ? 3 : 2;
            if (beats) out->feathers = !(v->rnd() & 7);
            c->cnt = v->rnd() & 0x1F, c->rise = 0;
        } else clip(c, c->does == PE_RE2_CROW_RISES ? 4 : 3, 0), c->rise = c->does == PE_RE2_CROW_RISES ? -40 : 40;
    }
    turns(c, c->dest[0], c->dest[1], 0x20);
    goes(c, v);
    if (c->speed < FASTEST) c->speed += c->does == PE_RE2_CROW_FLIES ? c->tmp : c->does == PE_RE2_CROW_RISES ? 2 : 1;
    plays(c, v, 0);
    if (c->does == PE_RE2_CROW_FLIES && out_of(&c->cnt)) c->at = 0;
}

/* Em21_mv_quick_turn_i */
static void turns_about(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!c->at) {
        out->feathers = !(v->rnd() & 7);
        clip(c, 4, 0), c->cnt = v->rnd() & 0x3F, c->wall = 0, c->rise = 0, c->at = 1;
    }
    turns(c, c->dest[0], c->dest[1], 0x60);
    c->dir = (c->dir + (int8_t)c->tmp) & 0xFFF;
    goes(c, v);
    plays(c, v, 0);
    if (faces(c, c->dest, 0x60) || out_of(&c->cnt)) does(c, PE_RE2_CROW_FLIES);
}

static int head(const PeRe2CrowView *v) { return v->her[1] - (v->player & 1 ? 2700 : 2880); }

/* Em21_mv_crash_f_i: flat out into her */
static void dives(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    const int high = v->her[1] - 2700;
    if (!c->at) clip(c, 4, 0), c->tmp = high >= c->pos[1], c->rise = 0, c->cnt = 0, c->at = 1;
    if (out_of(&c->cnt)) out->sound = FLAPS;
    turns(c, v->her[0], v->her[2], 0x60);
    if (c->speed < FASTEST) c->speed += 5;
    plays(c, v, 0);
    if (!c->tmp && high < c->pos[1]) c->pos[1] -= 40;
    else if (c->tmp && c->pos[1] < high) c->pos[1] += 40;
    if (!v->touches) goes(c, v);
    else if (abs(high - c->pos[1]) < 360) {
        if (c->speed > FAST) does(c, PE_RE2_CROW_HITS);
        else wanders(c, 0x7F, v->rnd), does(c, PE_RE2_CROW_TURNS);
    }
}

/* Em21_mv_peck_f_i as one that comes to help does it: another has her, and it flutters about her head */
static void joins(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!c->at) clip(c, 4, 0), c->speed = c->rise = 0, c->cnt = 0, c->at = 1;
    if (out_of(&c->cnt)) out->sound = FLAPS;
    turns(c, v->her[0], v->her[2], 0x180);
    if (c->speed < FASTEST) c->speed += 12;
    plays(c, v, 0);
    const int up = head(v) - c->pos[1];
    if (abs(up) > 60) c->pos[1] += up < 0 ? -60 : 60;
    if (v->dist < 900) c->radius = NARROW;
    if (v->dist >= 650) goes(c, v);
    else if (abs(head(v) - c->pos[1]) < 100) does(c, PE_RE2_CROW_PECKS);
}
/* Em21_mv_peck_i, the same */
static void flutters(PeRe2CrowFlight *c, const PeRe2CrowView *v, PeRe2CrowStep *out) {
    if (!v->alive) goto end;
    if (!c->at) {
        c->speed = FASTEST, c->rise = 0, c->pos[1] = head(v), c->cnt = 100, c->at = 1;
        turns(c, v->her[0], v->her[2], 0x800);
        clip(c, 5, 0);
    }
    if (c->at == 1) out->feathers = !(v->rnd() & 7), c->cnt3 = 4, c->at = 2;
    plays(c, v, 0);
    c->cnt = (uint8_t)(c->cnt - (v->press * 3 + 1));
    if (c->cnt & 0x80) goto end;
    if (c->at == 2) {
        if (out_of(&c->cnt3)) c->fall = 150, c->cnt3 = c->cnt2 = (uint8_t)((v->rnd() & 7) + 2), c->at = 3;
    } else if (c->at == 3) {
        c->pos[1] -= c->fall, c->fall -= 15;
        if (out_of(&c->cnt2)) c->at = 4;
    } else {
        c->fall += 15, c->pos[1] += c->fall;
        if (out_of(&c->cnt3)) clip(c, 5, 0), c->at = 1;
    }
    return;
end:
    wanders(c, 0x7F, v->rnd), does(c, PE_RE2_CROW_FLIES);
}

/* ---- */

int pe_re2_crow_at_her(const PeRe2CrowFlight *c) { return c->has_her; }

void pe_re2_crow_let_go(PeRe2CrowFlight *c, int had_her, int (*rnd)(void)) {
    if (had_her) wanders(c, 0x7F, rnd);
    c->radius = WIDE, c->has_her = 0;
    does(c, PE_RE2_CROW_FLIES);
}

void pe_re2_crow_tell(PeRe2CrowFlight *c, int it_is_done) {
    if (c->has_her) return;
    if (it_is_done) c->flees = 1;
    else c->joins = c->hangs_back = 1;
    c->wanders = 0;
}

void pe_re2_crow_matrix(const PeRe2CrowFlight *c, double m[3][3]) {
    const double k = acos(-1.0) / 2048, cn = cos(c->dir * k), sn = sin(c->dir * k), cr = cos(c->roll * k), sr = sin(c->roll * k);
    const double to[3][3] = {{cn * cr, -cn * sr, sn}, {sr, cr, 0}, {-sn * cr, sn * sr, cn}};
    memcpy(m, to, sizeof to);
}

void pe_re2_crow_shot(PeRe2CrowFlight *c, const int her[3], int last) {
    c->last |= last != 0;
    if (c->does == PE_RE2_CROW_IS_SHOT) return;
    const int away = (int)lround(atan2(-(c->pos[2] - her[2]), c->pos[0] - her[0]) * 2048 / acos(-1.0));
    c->along = away - c->dir, c->has_her = 0, c->radius = WIDE;
    does(c, PE_RE2_CROW_IS_SHOT);
}

PeRe2CrowStep pe_re2_crow_step(PeRe2CrowFlight *c, const PeRe2CrowView *v) {
    PeRe2CrowStep out = {.sound = -1};
    const int walled = c->walled;
    if (!c->placed) c->placed = 1, c->dest[0] = v->her[0], c->dest[1] = v->her[2];
    c->walled = 0;
    /* Em21_Move: now and then it is off to another part of the room */
    if (!c->wanders && !(v->rnd() & 0x1F)) wanders(c, 0x7F, v->rnd);
    const int away = c->wanders && v->alive && !c->hangs_back;
    if (!v->route || !v->route(v->ctx, away ? c->area : -1, c->dest)) {
        if (!v->route) c->dest[0] = v->her[0], c->dest[1] = v->her[2];
    }
    if (away) c->wanders--;
    decides(c, walled, v, &out);
    if (!out.takes) switch (c->does) {
    case PE_RE2_CROW_WAITS: waits(c, v, &out); break;
    case PE_RE2_CROW_WAKES: wakes(c, v); break;
    case PE_RE2_CROW_TAKES_OFF: takes_off(c, v, &out); break;
    case PE_RE2_CROW_GLIDES: glides(c, v, &out); break;
    case PE_RE2_CROW_FLIES: case PE_RE2_CROW_RISES: case PE_RE2_CROW_SINKS: flies(c, v, &out); break;
    case PE_RE2_CROW_LANDS: lands(c, v, &out); break;
    case PE_RE2_CROW_TURNS: turns_about(c, v, &out); break;
    case PE_RE2_CROW_HOPS: hops(c, v); break;
    case PE_RE2_CROW_DROPS: case PE_RE2_CROW_HITS: case PE_RE2_CROW_IS_SHOT: falls(c, v, &out); break;
    case PE_RE2_CROW_DIVES: dives(c, v, &out); break;
    case PE_RE2_CROW_GOES_FOR_HER: joins(c, v, &out); break;
    case PE_RE2_CROW_PECKS: flutters(c, v, &out); break;
    }
    /* Em21_lock_off_ck */
    if (c->does < PE_RE2_CROW_DIVES || c->does > PE_RE2_CROW_PECKS) c->has_her = 0;
    out.safe |= c->glides;
    out.move = c->move, out.frame = c->shows;
    return out;
}
