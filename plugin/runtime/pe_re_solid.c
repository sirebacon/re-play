/* A room's solid things (pe_re_solid.h). The source game's own order in a frame (RE2: PLAYER.C pl_mv0a, then
 * OM.C Om_move with OMA.C's tests) is kept: she moves, the things are looked at one by one, the one she
 * pushes goes, and then all of them put her outside themselves. */
#include "pe_re_solid.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_session.h"
#include "pe_re_tank.h"

#define THINGS 32
#define THING_WORK 18
/* the object work's Be_flg bits */
#define ON 0x0001u
#define PASSABLE 0x0002u             /* nothing touches it */
#define NO_WALLS 0x0008u             /* walls don't stop it */
#define NO_THINGS 0x0040u            /* other things don't stop it */
#define PUSHABLE 0x0080u
#define CLIMBABLE 0x0100u
#define SHOVED 0x0200u               /* moves aside for her */
#define CRATE 2                      /* its Id: it can fall */
#define CRATE_HALF 900
#define WALL_THINGS 0x4000u          /* the wall classes that stop a thing, and a person */
#define WALL_PEOPLE 0x8000u
#define WALL_NOT_CRATES 0x0100u      /* a drop crates don't fall down */
#define SHAPE_DROP 10
#define FLOOR 1800
/* how long she has walked against a thing before it goes: at COUNT_START it is found free, and moves from
 * the frame after */
#define COUNT_WALK 5
#define COUNT_START 6
#define COUNT_GOING 7
#define NARROW 0x80                  /* a thing is this much narrower when it is looked for in front of her */
#define TOP_GAP 200                  /* two tops this close are one to walk on */

enum { PUSH_NONE, PUSH_TURN, PUSH_LEAN, PUSH_GO, PUSH_LET_GO, PUSH_DONE };

typedef struct { int32_t x, y, z, hw, hh, hd; } Box;

static int outside(int32_t ofs, int32_t half) { return (uint32_t)(ofs + half) > (uint32_t)(half * 2); }

static Box box_of(const int16_t *w) {
    const int turned = ((uint16_t)w[PE_RE_MEMBER_CDIR_Y] & 0x400u) != 0;      /* a quarter turn: width is depth */
    const int32_t aw = (uint16_t)w[PE_RE2_MEMBER_AT_W], ad = (uint16_t)w[PE_RE2_MEMBER_AT_D];
    return (Box){
        .x = w[PE_RE_MEMBER_POS_X] + (turned ? w[PE_RE2_MEMBER_OFS_Z] : w[PE_RE2_MEMBER_OFS_X]),
        .y = w[PE_RE_MEMBER_POS_Y] + w[PE_RE2_MEMBER_OFS_Y],
        .z = w[PE_RE_MEMBER_POS_Z] + (turned ? w[PE_RE2_MEMBER_OFS_X] : w[PE_RE2_MEMBER_OFS_Z]),
        .hw = turned ? ad : aw, .hh = (uint16_t)w[PE_RE2_MEMBER_AT_H], .hd = turned ? aw : ad,
    };
}
static int32_t top_of(const Box *b) { return b->y - b->hh; }

static unsigned flags_of(const int16_t *w) { return (uint16_t)w[0]; }
/* A body's flags as the others go by them. One beaten in a fight has left the room (pe_re_session_enemies
 * leaves it out, so nothing shows it): nothing touches it, as RE2's dead go untouched once their death sets
 * Be_flg 2 (EM10_S0.C Em10_Dead, OBA.C Oba_ck_hit), and it stops no thing pushed, as a body that isn't there
 * can't (RE2's lies there, and OMA.C Oma_ck_oba lets it stop a crate). One the room keeps lying there
 * (em_prone: Mr. X down) goes by its own flags. */
static unsigned body_flags(const PeReScdRun *run, int e) {
    const int slot = e - 2;
    const int gone = slot >= 0 && slot < 16 && run->em_dead[slot] && !(run->em_prone >> slot & 1);
    return flags_of(run->works[e]) | (gone ? PASSABLE | NO_THINGS : 0u);
}
static int climbable(const int16_t *w) { return (flags_of(w) & (ON | CLIMBABLE | PASSABLE)) == (ON | CLIMBABLE); }

static int16_t *thing(PeReScdRun *run, int n) { return run->works[THING_WORK + n]; }
static const int16_t *thing_c(const PeReScdRun *run, int n) { return run->works[THING_WORK + n]; }

/* What of the room's walls a thing's footprint touches on its floor: 1 a wall, 4 a drop */
#define HIT_WALL 1u
#define HIT_DROP 4u
static unsigned walls_hit(const PeRe2RoomCollision *walls, const int16_t *w, unsigned skip) {
    if (!walls || (flags_of(w) & NO_WALLS)) return 0;
    const Box b = box_of(w);
    if (b.hw <= 0 && b.hd <= 0) return 0;
    const int floor = w[PE_RE_MEMBER_NFLOOR];
    const uint32_t bit = floor >= 0 && floor < 32 ? 1u << (unsigned)floor : 0u;
    unsigned hit = 0;
    for (unsigned i = 0; i < walls->count; i++) {
        const PeRe2Collider *c = &walls->entries[i];
        if (!(c->id & WALL_THINGS) || (c->id & skip) || !(c->floors & bit)) continue;
        if (b.x + b.hw <= c->x0 || b.x - b.hw >= c->x1 || b.z + b.hd <= c->z0 || b.z - b.hd >= c->z1) continue;
        hit |= c->shape == SHAPE_DROP ? HIT_DROP : HIT_WALL;
    }
    return hit;
}

static int things_touch(const int16_t *a, const int16_t *b) {
    if (((flags_of(a) | flags_of(b)) & (NO_THINGS | PASSABLE)) != 0) return 0;
    if ((flags_of(a) & flags_of(b) & 0x200000u) != 0) return 0;
    const Box p = box_of(a), q = box_of(b);
    if ((p.hw <= 0 && p.hd <= 0) || (q.hw <= 0 && q.hd <= 0)) return 0;
    return !outside(q.x - p.x, p.hw + q.hw) && !outside(q.z - p.z, p.hd + q.hd) && !outside(q.y - p.y, p.hh + q.hh);
}

/* A person's box: her feet's middle, now and a frame ago */
typedef struct { double *x, *z; double old_x, old_z; int32_t y; int32_t half, high; } Body;

static int body_touches(const Body *b, const int16_t *w) {
    if (flags_of(w) & PASSABLE) return 0;
    const Box o = box_of(w);
    if (o.hw <= 0 && o.hd <= 0) return 0;
    if (outside(o.x - (int32_t)lround(*b->x), b->half + o.hw) || outside(o.z - (int32_t)lround(*b->z), b->half + o.hd)) return 0;
    const int32_t wy = b->high + o.hh;
    return (uint32_t)(o.y - (b->y - b->high) + wy) < (uint32_t)(wy * 2);
}

/* They touch: apart again, she out of the thing, or (`thing_goes`) the thing out of her. Along the way she
 * came in when she came in this frame, else along the shorter way out. */
static int part(const Body *b, int16_t *w, int thing_goes) {
    if (!body_touches(b, w)) return 0;
    const Box o = box_of(w);
    const int32_t ex = (int32_t)lround(*b->x), ez = (int32_t)lround(*b->z);
    const int32_t was_x = (int32_t)lround(b->old_x), was_z = (int32_t)lround(b->old_z);
    const int32_t wx = b->half + o.hw, wz = b->half + o.hd, dx = o.x - ex, dz = o.z - ez;
    int along_x, before;                                  /* before: the thing lies the smaller way */
    if (outside(o.x - was_x, wx)) along_x = 1, before = ex - was_x < 0;
    else if (outside(o.z - was_z, wz)) along_x = 0, before = ez - was_z < 0;
    else if (llabs((int64_t)dx * wz) > llabs((int64_t)dz * wx)) along_x = 1, before = dx < 0;
    else along_x = 0, before = dz < 0;
    const int32_t apart = (along_x ? wx : wz) + 1;
    if (thing_goes) {
        const int32_t to = (along_x ? ex : ez) + (before ? -apart : apart) - (along_x ? o.x : o.z);
        int16_t *at = &w[along_x ? PE_RE_MEMBER_POS_X : PE_RE_MEMBER_POS_Z];
        *at = (int16_t)(*at + to);
    } else if (along_x) {
        *b->x += o.x + (before ? apart : -apart) - ex;
    } else {
        *b->z += o.z + (before ? apart : -apart) - ez;
    }
    return 1;
}

/* A point `ahead` of (x, z) the way `dir` faces (the game's angle: 0 +x, 1024 -z) */
static void ahead_of(double x, double z, int dir, double ahead, double *ox, double *oz) {
    const double a = dir * (3.14159265358979323846 / 2048.0);
    *ox = x + cos(a) * ahead, *oz = z - sin(a) * ahead;
}
static int dir_of(int facing) { return (facing + 1024) & 4095; }

/* Is the thing in front of her (OMA.C Oma_front_ck / Oma_ck_front / Oma_ck_oba): she faces its middle's
 * band, and a point `share` hundredths of her width and 128 ahead is in it (`side`: widened to her sides) */
static int in_front(const PeReSolidPlayer *p, const int16_t *w, int half, int share, int side) {
    const Box o = box_of(w);
    const int32_t px = (int32_t)lround(p->x), pz = (int32_t)lround(p->z);
    double fx, fz;
    ahead_of(px, pz, dir_of(p->facing), half * share / 100 + 0x80, &fx, &fz);
    int32_t hw = o.hw - NARROW, hd = o.hd - NARROW;
    const int32_t dx = w[PE_RE_MEMBER_POS_X] - px, dz = w[PE_RE_MEMBER_POS_Z] - pz;
    if (outside(dx, hw) && outside(dz, hd)) return 0;
    int32_t ox, oz;
    if (abs(dz) < abs(dx)) ox = (int32_t)lround(fx) - o.x, oz = pz - o.z, hd += side;
    else ox = px - o.x, oz = (int32_t)lround(fz) - o.z, hw += side;
    return !outside(ox, hw) && !outside(oz, hd);
}

/* ---- standing on things ---- */

/* the half of a top she can stand on: all but half her own half-width */
static int32_t top_half(int32_t half, const PeRePushRule *r) { return half - (r->half >> 1); }

static int on_top(const Box *b, const PeRePushRule *r, double x, double z) {
    return !outside(b->x - (int32_t)lround(x), top_half(b->hw, r)) && !outside(b->z - (int32_t)lround(z), top_half(b->hd, r));
}
static void onto_top(const Box *b, const PeRePushRule *r, double *x, double *z) {
    const double hw = top_half(b->hw, r), hd = top_half(b->hd, r);
    *x = fmin(fmax(*x, b->x - hw), b->x + hw), *z = fmin(fmax(*z, b->z - hd), b->z + hd);
}

/* Two tops of one height side by side, no more than TOP_GAP apart: the strip between them carries her where
 * both reach across it. */
static int on_bridge(const Box *a, const Box *b, const PeRePushRule *r, double x, double z) {
    const double ax = fabs((double)b->x - a->x), az = fabs((double)b->z - a->z);
    const int near_x = ax <= a->hw + b->hw + TOP_GAP && fabs(x - a->x) <= ax && fabs(x - b->x) <= ax &&
                       fabs(z - a->z) <= top_half(a->hd, r) && fabs(z - b->z) <= top_half(b->hd, r);
    const int near_z = az <= a->hd + b->hd + TOP_GAP && fabs(z - a->z) <= az && fabs(z - b->z) <= az &&
                       fabs(x - a->x) <= top_half(a->hw, r) && fabs(x - b->x) <= top_half(b->hw, r);
    return near_x || near_z;
}

/* She walked on the top of thing `at` (OMA.C Oma_pull / Oma_get_on_om / Oma_on_check / Oma_pull_hosei_x /
 * Oma_pull_hosei_z): on it still, over to the next one, or held at the edge */
static void keep_on_top(PeReScdRun *run, const PeRePushRule *r, PeReSolidPlayer *p, int at) {
    const Box here = box_of(thing_c(run, at));
    if (on_top(&here, r, p->x, p->z)) return;
    for (int n = 0; n < THINGS; n++) {
        const int16_t *w = thing_c(run, n);
        if (n == at || !climbable(w)) continue;
        const Box next = box_of(w);
        if (top_of(&next) != top_of(&here)) continue;
        if (on_top(&next, r, p->x, p->z)) { run->on_thing = (uint8_t)(n + 1); return; }
        if (on_bridge(&here, &next, r, p->x, p->z)) return;
    }
    onto_top(&here, r, &p->x, &p->z);
}

/* ---- pushing: the things' side ---- */

/* Somebody is in the way of the thing pushed (OM.C Om_move: every one from G.pEnemy[1], the partner, on) */
static int person_there(const PeReScdRun *run, const int16_t *w, const PeRePushRule *r) {
    for (int e = 1; e < THING_WORK; e++) {
        const int16_t *em = run->works[e];
        if ((body_flags(run, e) & (ON | NO_THINGS)) != ON) continue;
        double x = em[PE_RE_MEMBER_POS_X], z = em[PE_RE_MEMBER_POS_Z];
        const Body b = {&x, &z, x, z, em[PE_RE_MEMBER_POS_Y], r->half, r->half_high};
        if (body_touches(&b, w)) return 1;
    }
    return 0;
}

static void push_thing(PeReScdRun *run, PeReFlags *flags, const PeRePushRule *r, const PeRe2RoomCollision *walls,
                       const Body *her, int at) {
    int16_t *w = thing(run, at);
    const int16_t was_x = w[PE_RE_MEMBER_POS_X], was_z = w[PE_RE_MEMBER_POS_Z];
    if (++run->om_push_cnt[at] <= COUNT_WALK) return;
    part(her, w, 1);
    int stopped = (walls_hit(walls, w, 0) & HIT_WALL) != 0 || person_there(run, w, r);
    for (int n = 0; n < THINGS && !stopped; n++)
        stopped = n != at && (flags_of(thing_c(run, n)) & ON) && things_touch(thing_c(run, n), w);
    if (!stopped) {
        pe_re_flag_set(flags, PE_RE_FG_STATUS, PE_RE_STAT_OM_MOVE, 1);
        if (run->om_push_cnt[at] != COUNT_START) { run->om_push_cnt[at] = COUNT_GOING; return; }
    } else {
        run->om_push_cnt[at] = 0;
    }
    w[PE_RE_MEMBER_POS_X] = was_x, w[PE_RE_MEMBER_POS_Z] = was_z;
}

/* OM.C Om_set_fall_dir: pick the cardinal axis away from the player when a crate tips over a drop. */
static void start_fall(PeReScdRun *run, int n, const PeReSolidPlayer *p) {
    int16_t *w = thing(run, n);
    const int dx = w[PE_RE_MEMBER_POS_X] - (int)lround(p->x), dz = w[PE_RE_MEMBER_POS_Z] - (int)lround(p->z);
    PeReThingFall *f = &run->om_fall[n];
    memset(f, 0, sizeof *f);
    if (abs(dx) < CRATE_HALF) f->dz = dz < 0 ? -1 : 1;    /* away from her */
    else f->dx = dx < 0 ? -1 : 1;
    w[PE_RE_MEMBER_ROUTINE0] = 1;
}

void pe_re_solid_step(PeReScdRun *run, PeReFlags *flags, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                      PeReSolidPlayer *p) {
    if (!rule || pe_re_flag(flags, PE_RE_FG_STOP, PE_RE_STOP_OM)) return;
    pe_re_flag_set(flags, PE_RE_FG_STATUS, PE_RE_STAT_OM_MOVE, 0);
    const Body her = {&p->x, &p->z, p->old_x, p->old_z, -FLOOR * p->floor, rule->half, rule->half_high};
    const int keeps = p->walk == PE_RE_TANK_WALK || pe_re_solid_pushing(run);   /* only a walk forward pushes */
    int touched = 0, facing = -1;
    if (run->on_thing) {                                  /* it went, or she is on another floor: not on it now */
        const int16_t *w = thing_c(run, run->on_thing - 1);
        const Box b = box_of(w);
        if (!climbable(w) || top_of(&b) != -FLOOR * p->floor) run->on_thing = 0;
    }
    for (int n = 0; n < THINGS; n++) {
        int16_t *w = thing(run, n);
        if (!(flags_of(w) & ON)) { run->om_push_cnt[n] = 0; continue; }
        w[PE_RE_MEMBER_NFLOOR] = (int16_t)(w[PE_RE_MEMBER_POS_Y] / -FLOOR);
        if (!keeps) run->om_push_cnt[n] = 0;
        if (flags_of(w) & SHOVED) {
            part(&her, w, 1);
        } else if (run->on_thing == n + 1) {
            keep_on_top(run, rule, p, n);
        } else if (body_touches(&her, w)) {
            touched++;
            if (w[PE_RE_MEMBER_NFLOOR] == p->floor && in_front(p, w, rule->half, 120, rule->half)) facing = n;
        }
        if (w[PE_RE_MEMBER_ID] == CRATE && w[PE_RE_MEMBER_ROUTINE0] == 0 && (walls_hit(walls, w, WALL_NOT_CRATES) & HIT_DROP))
            start_fall(run, n, p);
    }
    /* one thing, and it's in front of her: two at once don't move */
    if (touched == 1 && facing >= 0 && keeps && (flags_of(thing_c(run, facing)) & PUSHABLE))
        push_thing(run, flags, rule, walls, &her, facing);
    for (int n = 0; n < THINGS; n++)
        if (flags_of(thing_c(run, n)) & ON) part(&her, thing(run, n), 0);
}

/* ---- pushing: her side ---- */

int pe_re_solid_pushing(const PeReScdRun *run) { return run->push.step != PUSH_NONE; }

int pe_re_solid_push(PeReScdRun *run, const PeReFlags *flags, const PeRePushRule *rule, const PeReSolidPlayer *p,
                     int asked, PeRePushStep *out) {
    PeRePush *s = &run->push;
    memset(out, 0, sizeof *out);
    out->facing = p->facing;
    if (!rule) { s->step = PUSH_NONE; return 0; }
    const int goes = pe_re_flag(flags, PE_RE_FG_STATUS, PE_RE_STAT_OM_MOVE);
    if (s->step == PUSH_NONE) {
        if (!goes || p->walk != PE_RE_TANK_WALK) return 0;
        *s = (PeRePush){.step = PUSH_TURN, .dir = (int16_t)dir_of(p->facing)};
    }
    s->shown = s->step;
    if (s->step == PUSH_GO && s->begun && (!asked || !goes)) {
        s->step = PUSH_LET_GO, s->frame = 0;
        out->sound = rule->let_go_sound, out->rumble_off = 1;
    }
    s->shown = s->step, s->shown_frame = s->frame;
    switch (s->step) {
    case PUSH_TURN: {
        int dir = s->dir;
        dir += dir & 0x200 ? dir >> 2 & 0xFF : -(dir >> 2 & 0xFF);
        if (!(dir & 0x3E0)) dir &= 0xF00, s->step = PUSH_LEAN;
        s->dir = (int16_t)(dir & 0xFFF);
        break;
    }
    case PUSH_LEAN:
        if (++s->frame >= rule->lean_frames) s->step = PUSH_GO, s->frame = 0, s->begun = 0;
        break;
    case PUSH_GO: {
        if (s->frame == 1) out->sound = rule->push_sound, out->rumble = 1;
        if (s->frame < rule->steps) s->speed = rule->step[s->frame];
        double x, z;
        ahead_of(0, 0, s->dir, s->speed, &x, &z);
        out->dx = round(x), out->dz = round(z);
        s->begun = 1, s->frame = (uint8_t)((s->frame + 1) % rule->push_frames);
        break;
    }
    case PUSH_LET_GO:
        if (++s->frame >= rule->lean_frames) s->step = PUSH_DONE;
        break;
    case PUSH_DONE:
        s->step = PUSH_NONE;
        return 0;
    }
    out->facing = pe_re_facing_of(s->dir);
    return 1;
}

int pe_re_solid_push_clip(const PeReScdRun *run, const PeRePushRule *rule, unsigned *move, unsigned *frame, int *reverse) {
    const PeRePush *s = &run->push;
    if (!rule || s->step == PUSH_NONE || s->shown < PUSH_LEAN || s->shown > PUSH_LET_GO) return 0;
    *move = s->shown == PUSH_GO ? rule->push_move : rule->lean_move;
    *frame = s->shown_frame, *reverse = s->shown == PUSH_LET_GO;
    return 1;
}

/* ---- a crate that falls ---- */

/* The crate's turn with `add` put on top of it (4096ths about x, y, z, applied z first, then y, then x) */
static void rotation(const double a[3], double m[3][3]) {
    const double k = 3.14159265358979323846 / 2048.0;
    const double sx = sin(a[0] * k), cx = cos(a[0] * k), sy = sin(a[1] * k), cy = cos(a[1] * k), sz = sin(a[2] * k),
                 cz = cos(a[2] * k);
    const double r[3][3] = {{cy * cz, -cy * sz, sy},
                            {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}};
    memcpy(m, r, sizeof r);
}
static void tilt(int16_t *w, int ax, int az) {
    if (!ax && !az) return;
    const double k = 2048.0 / 3.14159265358979323846, add[3] = {ax, 0, az};
    const double was[3] = {w[PE_RE_MEMBER_CDIR_Y - 1], w[PE_RE_MEMBER_CDIR_Y], w[PE_RE_MEMBER_CDIR_Y + 1]};
    double a[3][3], b[3][3], m[3][3];
    rotation(add, a), rotation(was, b);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) m[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    const double y = asin(fmin(fmax(m[0][2], -1.0), 1.0));
    double x, z;
    if (fabs(m[0][2]) < 0.99999) x = atan2(-m[1][2], m[2][2]), z = atan2(-m[0][1], m[0][0]);
    else x = 0, z = atan2(m[1][0], m[1][1]);              /* straight up or down: one turn says both */
    w[PE_RE_MEMBER_CDIR_Y - 1] = (int16_t)lround(x * k);
    w[PE_RE_MEMBER_CDIR_Y] = (int16_t)lround(y * k);
    w[PE_RE_MEMBER_CDIR_Y + 1] = (int16_t)lround(z * k);
}

/* OM.C Om_move_box: tip a pushed crate over a drop, fall to the ground below, and bounce once. */
void pe_re_solid_fall(PeReScdRun *run, const PeReFlags *flags, const PeRe2RoomCollision *walls) {
    if (pe_re_flag(flags, PE_RE_FG_STOP, PE_RE_STOP_OM)) return;
    for (int n = 0; n < THINGS; n++) {
        int16_t *w = thing(run, n);
        PeReThingFall *f = &run->om_fall[n];
        if (!(flags_of(w) & ON) || w[PE_RE_MEMBER_ID] != CRATE) continue;
        switch (w[PE_RE_MEMBER_ROUTINE0]) {
        case 1:                                           /* it tips over the edge, faster and faster */
            f->along = 13, f->turn = 0, f->turned = 0, f->down = 0, f->frame = 0;
            w[PE_RE_MEMBER_ROUTINE0] = 2;
            /* fall through */
        case 2: {
            int turn = 0;
            w[PE_RE_MEMBER_POS_X] = (int16_t)(w[PE_RE_MEMBER_POS_X] + f->along * f->dx);
            w[PE_RE_MEMBER_POS_Z] = (int16_t)(w[PE_RE_MEMBER_POS_Z] + f->along * f->dz);
            if (f->turned < 0x400) {                      /* a quarter turn in all */
                f->turned = (int16_t)(f->turned + f->turn);
                if (f->turned > 0x400) f->turn = (int16_t)(f->turn + 0x400 - f->turned);
                turn = f->turn;
            }
            f->turn = (int16_t)(f->turn + 8);
            if (++f->frame < 13) {
                f->along = (int16_t)(f->along + 13);
                w[PE_RE_MEMBER_POS_Y] = (int16_t)(w[PE_RE_MEMBER_POS_Y] + f->along / 3);
            } else {                                      /* and drops */
                if (f->frame == 13) {
                    f->along = (int16_t)(f->along + 13);
                    const Box b = box_of(w);              /* the ground under where it was a frame ago */
                    const int at[3] = {b.x - 13 * 13 * f->dx, b.y, b.z - 13 * 13 * f->dz};
                    f->ground = (int16_t)pe_re_walls_ground(walls, at, 450, WALL_THINGS, NULL);
                }
                w[PE_RE_MEMBER_POS_Y] = (int16_t)(w[PE_RE_MEMBER_POS_Y] + f->down);
                f->down = (int16_t)(f->down + 160);
                if (f->frame == 13) w[PE_RE_MEMBER_NFLOOR] = (int16_t)(f->ground / -FLOOR);
                if (f->ground < w[PE_RE_MEMBER_POS_Y]) w[PE_RE_MEMBER_POS_Y] = f->ground, w[PE_RE_MEMBER_ROUTINE0] = 3;
            }
            tilt(w, turn * -f->dz, turn * f->dx);
            break;
        }
        case 3:                                           /* one bounce */
        case 4: {
            const int up = w[PE_RE_MEMBER_ROUTINE0] == 3;
            w[PE_RE_MEMBER_POS_Y] = (int16_t)(w[PE_RE_MEMBER_POS_Y] + (up ? -30 : 30));
            w[PE_RE_MEMBER_POS_X] = (int16_t)(w[PE_RE_MEMBER_POS_X] + 20 * f->dx);
            w[PE_RE_MEMBER_POS_Z] = (int16_t)(w[PE_RE_MEMBER_POS_Z] + 20 * f->dz);
            tilt(w, (up ? -30 : 30) * f->dz, (up ? 30 : -30) * f->dx);
            w[PE_RE_MEMBER_ROUTINE0] = up ? 4 : 0;
            break;
        }
        default: break;
        }
    }
}

/* ---- climbing (OMA.C Oma_pl_updown_ck) ---- */

static int over(const Box *b, double x, double z, int32_t r) {
    return !outside((int32_t)lround(x) - b->x, b->hw + r) && !outside((int32_t)lround(z) - b->z, b->hd + r);
}
/* `y` is in it, its very top and bottom left out */
static int within_height(const Box *b, int32_t y) {
    const int32_t c = b->hh - 1;
    return c >= 0 && (uint32_t)(y - b->y + c) <= (uint32_t)(c * 2 + 1);
}
int pe_re_solid_actor_at(const PeReScdRun *run, const PeRePushRule *rule, const PeReSolidPlayer *p,
                         double x, int32_t y, double z, int32_t radius, int32_t half_h) {
    if (!run || !rule) return 0;
    if (p) {
        const int32_t r = radius + rule->half, h = half_h + rule->half_high;
        if (hypot(p->x - x, p->z - z) < r && abs(-FLOOR * p->floor - y) < h) return 2;
    }
    for (int e = 1; e < THING_WORK; e++) {
        const int16_t *em = run->works[e];
        if ((body_flags(run, e) & (ON | PASSABLE)) != ON) continue;
        const int32_t r = radius + rule->half, h = half_h + rule->half_high;
        if (hypot(em[PE_RE_MEMBER_POS_X] - x, em[PE_RE_MEMBER_POS_Z] - z) < r &&
            abs(em[PE_RE_MEMBER_POS_Y] - y) < h) return 1;
    }
    return 0;
}

/* Somebody stands where she would come to (OMA.C Oma_obj_ck_all, OBA.C Oba_ck_only, Oba_ck_em_at): round
 * bodies, the partner too, and none that nothing touches (a body on the floor) */
static int person_at(const PeReScdRun *run, const PeRePushRule *r, double x, double z, int32_t y) {
    return pe_re_solid_actor_at(run, r, NULL, x, y, z, r->half, r->half_high) != 0;
}

static int climb_up(const PeReScdRun *run, const PeRePushRule *r, const PeRe2RoomCollision *walls, const PeReSolidPlayer *p,
                    int dir, PeReSolidClimb *out) {
    const int32_t y = -FLOOR * (p->floor + 1);
    int onto = -1;
    for (int n = 0; n < THINGS && onto < 0; n++) {
        const int16_t *w = thing_c(run, n);
        if (climbable(w) && w[PE_RE_MEMBER_NFLOOR] == p->floor && run->on_thing != n + 1 && in_front(p, w, r->half, 135, 0)) onto = n;
    }
    if (onto < 0) return 0;
    double x, z;
    ahead_of(lround(p->x), lround(p->z), dir, r->climb_reach, &x, &z);
    const Box b = box_of(thing_c(run, onto));
    if (top_of(&b) != y || !over(&b, x, z, r->half)) return 0;
    const int at[3] = {(int)lround(x), y, (int)lround(z)};
    if (pe_re_walls_inside(walls, at, r->half, WALL_PEOPLE)) return 0;       /* a wall over it */
    for (int n = 0; n < THINGS; n++) {                                       /* another thing on it */
        const int16_t *w = thing_c(run, n);
        if (!(flags_of(w) & ON) || (flags_of(w) & PASSABLE)) continue;
        const Box o = box_of(w);
        if (over(&o, x, z, r->half) && top_of(&o) < y && o.y + o.hh >= y) return 0;
    }
    if (person_at(run, r, x, z, y)) return 0;
    ahead_of(p->x, p->z, dir, r->climb_step, &out->x, &out->z);
    onto_top(&b, r, &out->x, &out->z);
    out->floor = p->floor + 1;
    return 1;
}

static int climb_down(const PeReScdRun *run, const PeRePushRule *r, const PeRe2RoomCollision *walls, const PeReSolidPlayer *p,
                      int dir, PeReSolidClimb *out) {
    if (!run->on_thing) return 0;                         /* the room's own ledges are the stage's */
    const int32_t y = -FLOOR * p->floor;
    double x, z;
    ahead_of(lround(p->x), lround(p->z), dir, r->down_reach, &x, &z);
    const int at[3] = {(int)lround(x), y, (int)lround(z)};
    int inside = 0;
    int32_t ground = pe_re_walls_ground(walls, at, r->half, WALL_PEOPLE, &inside);
    if (inside) return 0;
    for (int n = 0; n < THINGS; n++) {
        const int16_t *w = thing_c(run, n);
        if (!(flags_of(w) & ON) || (flags_of(w) & PASSABLE)) continue;
        const Box o = box_of(w);
        if (over(&o, x, z, r->half) && top_of(&o) >= y && top_of(&o) < ground) ground = top_of(&o);
    }
    if (ground <= y) return 0;                            /* no lower: she isn't at an edge */
    for (int n = 0; n < THINGS; n++) {
        const int16_t *w = thing_c(run, n);
        if (run->on_thing == n + 1 || !(flags_of(w) & ON) || (flags_of(w) & PASSABLE)) continue;
        const Box o = box_of(w);
        if (over(&o, x, z, r->half) && (within_height(&o, ground) || within_height(&o, y))) return 0;
    }
    if (person_at(run, r, x, z, ground)) return 0;
    ahead_of(p->x, p->z, dir, r->down_step, &out->x, &out->z);
    out->floor = ground / -FLOOR;
    return 1;
}

int pe_re_solid_climb(const PeReScdRun *run, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                      const PeReSolidPlayer *p, int down, PeReSolidClimb *out) {
    if (!rule || p->floor < 0 || p->floor >= 31 || pe_re_solid_pushing(run)) return 0;
    const int dir = (dir_of(p->facing) + 0x200) & 0xC00;
    out->facing = pe_re_facing_of(dir);
    return down ? climb_down(run, rule, walls, p, dir, out) : climb_up(run, rule, walls, p, dir, out);
}

void pe_re_solid_landed(PeReScdRun *run, const PeRePushRule *rule, PeReSolidPlayer *p) {
    run->on_thing = 0;
    for (int n = 0; rule && n < THINGS; n++) {
        const int16_t *w = thing_c(run, n);
        if (!climbable(w)) continue;
        const Box b = box_of(w);
        if (top_of(&b) != -FLOOR * p->floor || !over(&b, p->x, p->z, rule->half)) continue;
        run->on_thing = (uint8_t)(n + 1);
        onto_top(&b, rule, &p->x, &p->z);
        return;
    }
}

/* half a body's width: the rule's, but for an enemy that has made itself smaller (PeReScdRun.em_half) */
static double half_of(const PeReScdRun *run, const PeRePushRule *rule, int work) {
    return work >= 2 && work < 2 + 16 && run->em_half[work - 2] ? run->em_half[work - 2] : rule->half;
}

/* OBA.C Oba_ck_em / Oba_ck_em2: push overlapping field actors (works[1..17]) apart from each other and
 * from the player using cylinder penetration (r - hypot(dx, dz)). */
uint16_t pe_re_solid_actors_apart(PeReScdRun *run, const PeRePushRule *rule, PeReSolidPlayer *p) {
    if (!run || !rule) return 0;
    const int32_t h = 2 * rule->half_high;
    uint16_t hit_mask = 0;
    for (int i = 1; i < THING_WORK; i++) {
        int16_t *a = run->works[i];
        if ((body_flags(run, i) & (ON | PASSABLE | NO_THINGS)) != ON) continue;
        if (p && abs(a[PE_RE_MEMBER_POS_Y] - (-FLOOR * p->floor)) < h) {
            const double dx = p->x - a[PE_RE_MEMBER_POS_X], dz = p->z - a[PE_RE_MEMBER_POS_Z];
            const double d = hypot(dx, dz), r = rule->half + half_of(run, rule, i);
            if (d < r) {
                const double pen = r - d;
                const double nx = d > 1e-3 ? dx / d : 1.0, nz = d > 1e-3 ? dz / d : 0.0;
                p->x += nx * pen, p->z += nz * pen;
                if (i < 16) hit_mask |= (uint16_t)(0x8000u >> i);
            }
        }
        for (int j = i + 1; j < THING_WORK; j++) {
            int16_t *b = run->works[j];
            if ((body_flags(run, j) & (ON | PASSABLE | NO_THINGS)) != ON) continue;
            if (abs(a[PE_RE_MEMBER_POS_Y] - b[PE_RE_MEMBER_POS_Y]) >= h) continue;
            const double dx = (double)b[PE_RE_MEMBER_POS_X] - a[PE_RE_MEMBER_POS_X];
            const double dz = (double)b[PE_RE_MEMBER_POS_Z] - a[PE_RE_MEMBER_POS_Z];
            const double d = hypot(dx, dz), r = half_of(run, rule, i) + half_of(run, rule, j);
            if (d >= r) continue;
            const double half_pen = (r - d) * 0.5;
            const double nx = d > 1e-3 ? dx / d : 1.0, nz = d > 1e-3 ? dz / d : 0.0;
            a[PE_RE_MEMBER_POS_X] = (int16_t)lround(a[PE_RE_MEMBER_POS_X] - nx * half_pen);
            a[PE_RE_MEMBER_POS_Z] = (int16_t)lround(a[PE_RE_MEMBER_POS_Z] - nz * half_pen);
            b[PE_RE_MEMBER_POS_X] = (int16_t)lround(b[PE_RE_MEMBER_POS_X] + nx * half_pen);
            b[PE_RE_MEMBER_POS_Z] = (int16_t)lround(b[PE_RE_MEMBER_POS_Z] + nz * half_pen);
        }
    }
    return hit_mask;
}

/* OMA.C Oma_Spl_updown_ck: let a following partner climb up or down a climbable object toward target_floor. */
int pe_re_solid_partner_climb_check(const PeReScdRun *run, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                                    const int16_t *partner, int target_floor, PeReSolidClimb *to) {
    if (!run || !rule || !partner || !(flags_of(partner) & ON)) return 0;
    const int pfloor = partner[PE_RE_MEMBER_NFLOOR];
    if (pfloor == target_floor || pfloor < 0 || pfloor >= 31) return 0;
    const PeReSolidPlayer sp = {
        .x = partner[PE_RE_MEMBER_POS_X], .z = partner[PE_RE_MEMBER_POS_Z],
        .old_x = partner[PE_RE_MEMBER_POS_X], .old_z = partner[PE_RE_MEMBER_POS_Z],
        .floor = pfloor, .facing = pe_re_facing_of(partner[PE_RE_MEMBER_CDIR_Y]),
    };
    const int dir = (dir_of(sp.facing) + 0x200) & 0xC00;
    PeReSolidClimb out = {0};
    PeReScdRun tmp = *run;
    tmp.works[1][0] = 0;                                  /* partner must not block its own climb destination */
    if (target_floor > pfloor) {
        if (!climb_up(&tmp, rule, walls, &sp, dir, &out)) return 0;
    } else {
        /* Partner can climb down if currently standing on a climbable object's top */
        tmp.on_thing = 0;
        for (int n = 0; n < THINGS; n++) {
            const int16_t *w = thing_c(run, n);
            if (!climbable(w)) continue;
            const Box b = box_of(w);
            if (top_of(&b) == -FLOOR * pfloor && over(&b, sp.x, sp.z, rule->half)) {
                tmp.on_thing = (uint8_t)(n + 1);
                break;
            }
        }
        if (!tmp.on_thing || !climb_down(&tmp, rule, walls, &sp, dir, &out)) return 0;
    }
    *to = out;
    return target_floor > pfloor ? 1 : 2;
}

int pe_re_solid_partner_climb(const PeReScdRun *run, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                              int16_t *partner, int target_floor) {
    PeReSolidClimb out;
    if (!pe_re_solid_partner_climb_check(run, rule, walls, partner, target_floor, &out)) return 0;
    partner[PE_RE_MEMBER_POS_X] = (int16_t)lround(out.x);
    partner[PE_RE_MEMBER_POS_Y] = (int16_t)(-FLOOR * out.floor);
    partner[PE_RE_MEMBER_POS_Z] = (int16_t)lround(out.z);
    partner[PE_RE_MEMBER_NFLOOR] = (int16_t)out.floor;
    return 1;
}
