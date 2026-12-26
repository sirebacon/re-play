/* RE2's enemies striking in the room (pe_enemy_room_re2.h). RE-Play's own code, written to the behaviour of the EM
 * files named beside each. */
#include "pe_enemy_room_re2.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_jump_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_re_walls.h"
#include "pe_enemy_larva_re2.h"   /* pe_re2_goto */

enum { LICKER = 0x22, LICKER2 = 0x24, SPIDER = 0x25, ADULT_G = 0x28, MR_X = 0x2A, IVY = 0x2E, POISON_IVY = 0x39 };
enum { BY_BODY, BY_TONGUE, BY_PART, BY_ARC };            /* how a strike is tested */
enum { PLAYER_WIDTH = PE_RE_PLAYER_WIDTH };

typedef struct {
    int kind, move, damage;
    int lead;                        /* the move before it, played backwards; 0 none */
    int from, to;                    /* the frames that hit (Move_cnt); from -1: those its clip marks */
    int test, near, cone;            /* within `near`, and within `cone` of its facing (BY_BODY, BY_TONGUE) */
    int turn;                        /* toward her, a frame */
    struct { int part, near; } part[PE_RE2_ROOM_PARTS];
} Strike;

static const Strike k_strikes[] = {
    /* a licker's claw (Em22_mv09, Em24_mv09), and its tongue (mv08) that reaches further the further out it is */
    {LICKER, 21, 15, 0, 2, 6, BY_BODY, 2800, 0x154, 8},
    {LICKER2, 15, 15, 0, 2, 6, BY_BODY, 2800, 0x154, 8},
    {LICKER, 7, 25, 6, 17, 24, BY_TONGUE, 0, 0x100, 8},
    {LICKER2, 7, 25, 6, 17, 24, BY_TONGUE, 0, 0x100, 8},
    /* Em28_mv03: its forearm or its hand */
    {ADULT_G, 4, 30, 0, 54, 75, BY_PART, .part = {{12, 800}, {10, 1000}}},
    /* Em2a_att2_r and _l, att_w, att_cf, and the grab */
    {MR_X, 6, 20, 0, 5, 14, BY_ARC, .turn = 8, .part = {{12, 0x258}}},
    {MR_X, 7, 20, 0, 5, 14, BY_ARC, .turn = 8, .part = {{15, 0x258}}},
    {MR_X, 12, 40, 0, 0x2F, 0x32, BY_PART, .turn = 8, .part = {{12, 0x226}}},
    {MR_X, 3, 30, 0, 0x15, 0x19, BY_PART, .turn = 0x18, .part = {{12, 0x2EE}}},
    {MR_X, 2, 50, 0, 0x38, 0x3B, BY_PART, .turn = 4, .part = {{12, 0x352}}},
    /* Em2e_Mv_struck with Arm_hit_size: the four ends of its arms, on the frames its clip marks */
    {IVY, 2, 15, 0, -1, 0, BY_PART, .part = {{0x15, 1000}, {0x17, 800}, {0xF, 1000}, {0x11, 800}}},
    {POISON_IVY, 2, 15, 0, -1, 0, BY_PART, .part = {{0x15, 1000}, {0x17, 800}, {0xF, 1000}, {0x11, 800}}},
};
enum { STRIKES = sizeof k_strikes / sizeof *k_strikes };

static int faces(int bearing, int step) { return !pe_re2_goto(bearing, step); }   /* Goto00_ck: nothing left to turn */
static int is_licker(int kind) { return kind == LICKER || kind == LICKER2; }
static int is_ivy(int kind) { return kind == IVY || kind == POISON_IVY; }

int pe_re2_room_kind(int kind) {
    if (kind == SPIDER) return 1;
    for (int i = 0; i < STRIKES; i++) if (k_strikes[i].kind == kind) return 1;
    return 0;
}

int pe_re2_room_tongue(const PeRe2Room *r) {
    return is_licker(r->kind) && r->does == PE_RE2_ROOM_STRIKES && k_strikes[r->strike].test == BY_TONGUE;
}

void pe_re2_room_begin(PeRe2Room *r, int kind) {
    memset(r, 0, sizeof *r);
    r->kind = kind, r->plan = -1;
    if (kind == SPIDER) r->does = PE_RE2_ROOM_WAITS;
}

static void does(PeRe2Room *r, int what) { r->does = what, r->at = 0, r->hit = 0, r->parts = 0, r->timer = 0; }

static void over(PeRe2Room *r) {
    does(r, r->kind == SPIDER ? PE_RE2_ROOM_WAITS : PE_RE2_ROOM_WALKS);
    r->plan = -1;
}

static void strikes(PeRe2Room *r, int move) {
    for (int i = 0; i < STRIKES; i++) {
        if (k_strikes[i].kind != r->kind || k_strikes[i].move != move) continue;
        does(r, k_strikes[i].lead ? PE_RE2_ROOM_LEADS : PE_RE2_ROOM_STRIKES);
        r->strike = i;
        return;
    }
}

int pe_re2_mr_x_choose(const int wait[4], int dist, int bearing, int life, int roll) {
    const int b = abs(bearing);
    if (life < 0x33 && !wait[PE_RE2_X_GRAB] && b < 0x2AA && dist < 0x898) return 2;
    if (wait[PE_RE2_X_PUNCH] && !wait[PE_RE2_X_SWING] && b < 0x2AA && dist < 0x898) return 12;
    if (life >= 0x29) {
        if (!wait[PE_RE2_X_PUNCH] && dist < 0x898 && b < 0x320 && (b >= 0x24 || dist < 0x640)) return bearing > 0 ? 6 : 7;
    } else if (!wait[PE_RE2_X_PUNCH] && dist < 0x7D0 && b < 0x1F4) {
        return bearing > 0 ? 6 : 7;
    }
    if (!wait[PE_RE2_X_LONG] && life > 0x50 && roll == 8 && dist > 0xC80 && dist < 0xE74 && b < 0xC8) return 3;
    return -1;
}

static PeRe2RoomStep still(void) { return (PeRe2RoomStep){.clip = -1, .hold = -1, .sound = -1}; }

/* ---- when each strikes ---- */

/* What a licker sets about (its Routine_1): 6, 0x13 and 0x14 are ways to walk to her, 2 a turn to face her, 8 its
 * tongue, 9 its claw, 10 its leap */
enum { TURN = 2, CLOSE = 6, TONGUE = 8, CLAW = 9, LEAP = 10, CREEP = 0x13, RUN = 0x14 };

/* Em22_mv0f and Em24_mv0f, by how far she is and how far off its facing */
static int licker_choice(const PeRe2Room *r, const PeRe2RoomView *v) {
    const int d = v->dist, b = abs(v->bearing), second = r->kind == LICKER2, strong = v->life >= 100;
    const int near = d < 2500 ? 0 : d < 4500 ? 1 : d < 6500 ? 2 : 3, side = b < 0x100 ? 0 : b < 0x200 ? 1 : b < 0x600 ? 2 : 3;
    const int ready = !r->rest;
    switch (near) {
    case 0:
        if (!ready) return CLOSE;
        if (!(v->rnd() & (second && !side ? 1 : 3))) return CLAW;
        return side < 2 ? CLOSE : TURN;
    case 1:
        if (side >= 2) return TURN;
        if (side == 1) return ready ? TONGUE : v->rnd() & 1 ? CLOSE : CREEP;
        if (!ready) return CREEP;
        if (second) return TONGUE;
        if ((v->rnd() & 7) < (strong ? 3 : 2)) return LEAP;
        return strong && v->rnd() & 2 ? CREEP : TONGUE;
    case 2:
        if (second) {
            if (!side) return !(v->rnd() & 2) ? CREEP : (v->rnd() & 7) < 6 ? LEAP : TONGUE;
            if (side >= 2) return CLOSE;
            if (!(v->rnd() & 3)) return TURN;
            return v->rnd() & 1 && v->life <= 100 ? LEAP : CREEP;
        }
        if (!side) return (v->rnd() & 7) < (strong ? 5 : 2) ? LEAP : CREEP;
        if (side == 1) return v->rnd() & 3 ? CREEP : TURN;
        return RUN;
    default:
        if (side == 3 || d >= 10000) return RUN;
        return (v->rnd() & 7) < (second || strong ? 5 : 2) ? LEAP : RUN;
    }
}

static void licker_does(PeRe2Room *r, const PeRe2RoomView *v, int plan) {
    r->plan = plan == TONGUE && v->tongue_out ? -1 : plan, r->planned = 0;   /* one of them at a time (Tongue_flg) */
    if (r->plan < 0) return;
    if (plan == TONGUE) strikes(r, 7);
    else if (plan == CLAW) strikes(r, r->kind == LICKER ? 21 : 15);
    else if (plan == LEAP) does(r, PE_RE2_ROOM_LEAPS);
    else if (plan == TURN) does(r, PE_RE2_ROOM_TURNS);
}

/* Its walks (mv06, mv13, mv14): what ends each, and what it goes on to */
static void licker_walks(PeRe2Room *r, const PeRe2RoomView *v) {
    int next = -1;
    r->planned++;
    if (r->plan == CLOSE) {
        if (!r->rest && v->dist < 2000) next = faces(v->bearing, 0x300) ? CLAW : TURN;
        else if (r->kind == LICKER && v->dist > 4000)
            next = (v->rnd() & 7) < (v->life >= 100 ? 3 : 2) ? LEAP : v->life < 100 || v->rnd() & 2 ? RUN : TONGUE;
        else if (r->planned >= 0x2E) next = licker_choice(r, v);
    } else if (r->plan == CREEP) {
        if (v->dist > 4000) next = RUN;
        else if (!r->rest && v->dist < 2000) next = CLAW;
        else if (r->planned >= (v->walk_frames > 0 ? v->walk_frames : 0x2E)) next = licker_choice(r, v);
    } else if (r->plan == RUN) {
        if (r->planned >= 180 || v->dist < 2200) next = licker_choice(r, v);
    } else {
        next = licker_choice(r, v);
    }
    if (next >= 0) licker_does(r, v, next);
}

/* ---- the giant spider on the floor (EM25.C) ---- */

enum { FACES_HER = 2, WHEELS };                            /* its turns: Em25_mv05 and mv04 */

/* Em25_mv000 with Em25_mv_taiki: it stands between one thing and the next, and this is where it picks the next */
static void spider_waits(PeRe2Room *r, const PeRe2RoomView *v) {
    if (!r->at) r->at = 1, r->timer = (v->rnd() + 10) & 0x1F;
    int next = 0, spits = 0, turns = 0;
    if (!r->timer--) {
        next = PE_RE2_ROOM_WALKS;
        if (v->rnd() & 1) next = PE_RE2_ROOM_TURNS, turns = WHEELS;
    }
    if (!faces(v->bearing, 0x400) && v->dist < 8000) next = PE_RE2_ROOM_TURNS, turns = FACES_HER;
    if (v->may && !r->rest && faces(v->bearing, 0x80)) {
        if (v->dist > 3000 && v->dist < 7500) next = PE_RE2_ROOM_CHARGES;
        if (v->dist > 1000 && v->dist < 6000) next = PE_RE2_ROOM_CHARGES, spits = 0x340 >> (v->rnd() & 0xF) & 1;
    }
    if (!next && !turns && r->timer >= 0) return;
    does(r, spits ? PE_RE2_ROOM_SPITS : next);
    r->plan = -1;
    if (turns == FACES_HER) r->at = turns, r->timer = (v->rnd() & 0x1F) + 0x3C;
    if (turns == WHEELS) {
        r->at = turns, r->timer = (v->rnd() + 10) & 0x3F;
        r->strike = v->rnd() & 1 ? -0x18 : 0x18;
    }
}

/* Em25_mv01: how long it walks, and no nearer than 1500 */
static void spider_walks(PeRe2Room *r, const PeRe2RoomView *v) {
    if (r->plan < 0) r->plan = 0, r->planned = v->rnd() & 0x2E;
    if (!r->planned-- || v->dist < 1500) over(r);
}

static PeRe2RoomStep spider_turns(PeRe2Room *r, const PeRe2RoomView *v) {
    PeRe2RoomStep s = still();
    s.clip = r->at == WHEELS ? 3 : 2, s.turn = r->at == WHEELS ? r->strike : pe_re2_goto(v->bearing, 0x80);
    if (!r->timer-- || (r->at == FACES_HER && !s.turn)) over(r);
    return s;
}

static void sets_about(PeRe2Room *r, const PeRe2RoomView *v) {
    if (is_licker(r->kind)) {
        licker_walks(r, v);
    } else if (r->kind == ADULT_G) {
        if (abs(v->bearing) >= 0x338) return;                                          /* Em28_mv00's end */
        if (v->dist < 2000) does(r, PE_RE2_ROOM_BACKS), r->timer = 130 + (v->rnd() & 31);
        else if (!r->rest && v->dist < 3500) strikes(r, 4);
    } else if (r->kind == MR_X) {
        const int move = pe_re2_mr_x_choose(r->wait, v->dist, v->bearing, v->life, v->rnd() & 31);
        if (move < 0) return;
        if (move == 3) r->wait[PE_RE2_X_LONG] = 200;
        strikes(r, move);
    } else if (is_ivy(r->kind)) {
        if (!faces(v->bearing, 0x100)) return;             /* Em2e_atck_ck */
        if (v->dist <= 4000 && !r->rest) strikes(r, 2);
        else if (v->dist >= 4000 && v->dist <= 9000 && !r->wait[0]) does(r, PE_RE2_ROOM_SPITS);
    }
}

/* ---- what it does ---- */

static int leap_clip(const PeRe2Room *r, int phase) {     /* mv0a's three moves */
    const int first = r->kind == LICKER ? 0x1F : 0x17;
    return first + (phase == PE_JUMP_WINDUP ? 0 : phase == PE_JUMP_LAND ? 2 : 1);
}

static PeRe2RoomStep leaps(PeRe2Room *r, const PeRe2RoomView *v) {
    PeRe2RoomStep s = still();
    const PeJump *j = &pe_re2_licker_jump;
    if (!r->at) {                                          /* off its walk it gathers itself first (move 6) */
        s.clip = 6;
        return s;
    }
    s.clip = leap_clip(r, r->jump.phase);
    s.turn = pe_re2_goto(v->bearing, r->jump.phase == PE_JUMP_WINDUP ? j->windup_turn : j->air_turn);
    if (r->jump.phase == PE_JUMP_LAND) s.turn = 0;
    if (r->jump.phase == PE_JUMP_FALL) s.hold = j->hold_frame;
    s.ahead = r->jump.spd, s.rise = r->jump.rise;
    if (r->at == 1) s.sound = 8, r->at = 2;
    return s;
}

/* Em25_mv07: it rears, faces her, charges, and pulls up */
enum { REARS, FACES, RUSHES, PULLS_UP };
static PeRe2RoomStep charges(PeRe2Room *r, const PeRe2RoomView *v) {
    PeRe2RoomStep s = still();
    if (r->at == REARS) {
        s.clip = 4, s.ahead = 100;
    } else if (r->at == FACES) {
        if (!r->timer) r->timer = (v->rnd() & 0x1F) + 0x14 + 1;
        s.clip = 5, s.turn = pe_re2_goto(v->bearing, 0x40);
        if (!s.turn) r->at = RUSHES, r->timer = 0;
        else if (!--r->timer) r->at = PULLS_UP;
    } else if (r->at == RUSHES) {
        if (!r->timer) r->timer = (v->rnd() & 0x1F) + 10 + 1;
        s.clip = 5, s.turn = pe_re2_goto(v->bearing, 0x10), s.ahead = 300;
        if (!--r->timer || v->stopped || !faces(v->bearing - s.turn, 0x200)) r->at = PULLS_UP;
    } else {
        s.clip = 7, s.ahead = 100;
    }
    return s;
}

/* Em25_mv08 with Set_poison: the spit goes as it starts, 1000 ahead of its root and 100 to the side. Em2e_Mv_poison00
 * and poison20: the plant's flower opens over 8 frames, spits, and closes over 8. It goes the way the plant
 * faces: Rot_neck takes its look at her back off the neck's own yaw. */
enum { OPENS = 0x100 / 0x20 };
int pe_re2_room_spit_move(int kind) { return kind == SPIDER ? 11 : 0; }
static PeRe2RoomStep spits(PeRe2Room *r, const PeRe2RoomView *v) {
    PeRe2RoomStep s = still();
    const int spider = r->kind == SPIDER;
    s.clip = spider ? 11 : 0;
    if (!r->hit && r->at++ == (spider ? 0 : OPENS)) {
        r->hit = 1;
        s.spit = spider ? 0x1D081000u : r->kind == POISON_IVY ? 0x1D080C00u : 0x1D000C00u;
        if (spider) s.spit_ofs[0] = 1000, s.spit_ofs[2] = -100;
        else s.spit_part = 11, s.sound = 3;
    }
    if (!spider) s.flower = PE_RE2_FLOWER_SPITS * (!r->hit ? r->at : r->timer < OPENS ? OPENS - 1 - r->timer : 0);   /* (the timer counts it closing) */
    return s;
}

PeRe2RoomStep pe_re2_room_step(PeRe2Room *r, const PeRe2RoomView *v) {
    PeRe2RoomStep s = still();
    if (r->rest > 0) r->rest--;
    for (int i = 0; i < 4; i++) if (r->wait[i] > 0) r->wait[i]--;
    if (r->kind == SPIDER) {
        if (r->does == PE_RE2_ROOM_WALKS) spider_walks(r, v);
        else if (r->does == PE_RE2_ROOM_WAITS) spider_waits(r, v);
    } else if (r->does == PE_RE2_ROOM_WALKS && v->may) {
        sets_about(r, v);
    }
    const Strike *k = &k_strikes[r->strike];
    switch (r->does) {
    case PE_RE2_ROOM_LEADS:                                /* a licker's, coming to a stop: move 6 backwards */
        s.clip = k->lead, s.back = 1, s.turn = pe_re2_goto(v->bearing, 0x10);
        break;
    case PE_RE2_ROOM_STRIKES:
        s.clip = k->move, s.travels = 1;
        if (k->turn) s.turn = pe_re2_goto(v->bearing, k->turn);
        if (r->kind == ADULT_G) {                          /* it turns side on, and round as it swings */
            s.turn = r->timer > 5 && r->timer < 30 ? pe_re2_goto(v->bearing, 8) : 0;
            const int side = v->bearing - s.turn - 0x200;
            s.turn += pe_re2_goto(side, 4) + (r->timer >= 54 && r->timer < 76 ? pe_re2_goto(side, 32) : 0);
        }
        s.tongue = k->test == BY_TONGUE && !r->timer;
        if (k->test == BY_TONGUE && r->timer == 0x10) s.sound = 5;
        break;
    case PE_RE2_ROOM_LEAPS: return leaps(r, v);
    case PE_RE2_ROOM_SPITS: return spits(r, v);
    case PE_RE2_ROOM_WAITS: s.clip = 0; break;
    case PE_RE2_ROOM_TURNS:                                /* Em22_mv02 */
        if (r->kind == SPIDER) return spider_turns(r, v);
        s.clip = r->at ? 4 : 2, s.turn = r->at ? 0 : pe_re2_goto(v->bearing, 0x60);
        break;
    case PE_RE2_ROOM_CHARGES: return charges(r, v);
    case PE_RE2_ROOM_BACKS:
        if (v->dist > 3500 || --r->timer <= 0) { over(r); break; }
        if (v->may && r->timer < 30 && !r->rest && abs(v->bearing) < 0x338) { strikes(r, 4); return pe_re2_room_step(r, v); }
        s.clip = 1, s.back = 1, s.ahead = -10;
        break;
    }
    return s;
}

/* ---- what hits ---- */

/* Att_ck2: she is in the arc the part swung through since the last frame, no further than it reaches */
static int swept(PeRe2Room *r, const PeRe2RoomView *v, const double now[2], int near) {
    const double tau = 2048 / acos(-1.0), ox = r->parts ? r->was[0] : now[0], oz = r->parts ? r->was[1] : now[1];
    const double reach = hypot(now[0] - v->x, now[1] - v->z) + hypot(ox - v->x, oz - v->z) + 500 + 2 * PLAYER_WIDTH;
    if (v->dist >= reach / 2) return 0;
    int d0 = (int)lround(atan2(-(oz - v->z), ox - v->x) * tau) & 4095;
    int d1 = (int)lround(atan2(-(now[1] - v->z), now[0] - v->x) * tau) & 4095;
    if (d1 < d0) { const int t = d0; d0 = d1; d1 = t; }
    d1 -= d0;
    if (d1 >= 0x800) d0 += d1 - 0x1000, d1 = 0x1000 - d1;
    d0 -= near, d1 += near * 2;
    const int d2 = ((int)lround(atan2(-(v->her_z - v->z), v->her_x - v->x) * tau) - d0) & 4095;
    return d2 > 0 && d2 < d1;
}

static int strike_hits(PeRe2Room *r, const PeRe2RoomView *v, const Strike *k, int count, int marked) {
    static const int k_tongue[9] = {2500, 3500, 4600, 4500, 4200, 3500, 3000, 2500, 2000};   /* Tongue_hit_l */
    const int open = k->from < 0 ? marked : count >= k->from && count <= k->to;
    if (k->test == BY_BODY) return open && v->dist < k->near && faces(v->bearing, k->cone);
    if (k->test == BY_TONGUE) return open && v->dist < k_tongue[count + 1 - k->from] && faces(v->bearing, k->cone);
    for (int i = 0; i < PE_RE2_ROOM_PARTS && k->part[i].part; i++) {
        double at[2];
        if (!v->part || !v->part(v->ctx, k->part[i].part, at)) continue;
        int hit = 0;
        if (k->test == BY_ARC) {
            hit = open && swept(r, v, at, k->part[i].near);
            r->was[0] = at[0], r->was[1] = at[1], r->parts++;
        } else {
            hit = open && hypot(at[0] - v->her_x, at[1] - v->her_z) <= k->part[i].near;
        }
        if (hit) return 1;
    }
    return 0;
}

/* She is within 1500 of its flower (part 11), and within 0x200 of ahead of that (Parts_to_pl) */
static int ivy_catches(const PeRe2RoomView *v) {
    const double tau = 2048 / acos(-1.0);
    double at[2];
    if (!v->part || !v->part(v->ctx, 11, at) || hypot(v->her_x - at[0], v->her_z - at[1]) > 1500) return 0;
    const int facing = (int)lround(atan2(-(v->her_z - v->z), v->her_x - v->x) * tau) - v->bearing;
    const int off = (int)lround(atan2(-(v->her_z - at[1]), v->her_x - at[0]) * tau) - facing;
    return faces(((off + 0x800) & 0xFFF) - 0x800, 0x200);
}

int pe_re2_room_hits(PeRe2Room *r, const PeRe2RoomView *v, int count, int ended, int marked, PeRe2RoomHit *out) {
    const Strike *k = &k_strikes[r->strike];
    int hit = 0;
    *out = (PeRe2RoomHit){0};
    switch (r->does) {
    case PE_RE2_ROOM_WALKS:                                /* Em2e_atck_ck, before its arms: it has her at once */
        if (is_ivy(r->kind) && v->may && ivy_catches(v)) {
            hit = 1;
            *out = (PeRe2RoomHit){9, 0, 0, 0};
        }
        break;
    case PE_RE2_ROOM_LEADS:
        if (ended) r->does = PE_RE2_ROOM_STRIKES, r->timer = 0;
        break;
    case PE_RE2_ROOM_STRIKES:
        r->timer = count;
        if (!r->hit && v->may && strike_hits(r, v, k, count, marked)) {
            hit = r->hit = 1;
            *out = (PeRe2RoomHit){k->move, k->damage, 0, out->turn};
            if (is_licker(r->kind)) r->rest = 40;
        }
        if (r->kind == MR_X && k->move == 2 && count && count < 0x34 && (abs(v->bearing) >= 0x353 || v->dist >= 0x1069))
            r->wait[PE_RE2_X_GRAB] = 30, ended = 1;        /* she is out of its way */
        if (r->kind == ADULT_G && count > 5 && count < 30 && (v->dist > 4500 || !faces(v->bearing, 0x4C8))) ended = 1;
        if (!ended) break;
        if (r->kind == MR_X && (k->move == 6 || k->move == 7)) r->wait[PE_RE2_X_PUNCH] = 0x23;
        if (r->kind == MR_X && k->move == 12) r->wait[PE_RE2_X_SWING] = 50;
        if (r->kind == ADULT_G) r->rest = 15, out->turn = count ? 0 : 0x400;   /* its clip leaves it side on */
        if (is_ivy(r->kind)) {
            static const unsigned char k_rest[8] = {15, 30, 60, 45, 15, 30, 60, 45};
            r->rest = k_rest[v->rnd() & 7];
        }
        over(r);
        break;
    case PE_RE2_ROOM_LEAPS: {
        const PeJump *j = &pe_re2_licker_jump;
        if (!r->at) {
            if (ended) r->at = 1, pe_jump_start(j, &r->jump, 1, v->dist, 0);
            break;
        }
        const int play = pe_jump_step(j, &r->jump, count, ended, v->dist, 0);
        const int bite = play == PE_JUMP_KEEP ? pe_jump_bite_open(j, &r->jump, count) : -1;
        if (bite >= 0 && v->may) {
            const PeJumpBite *b = &j->bite[bite];
            if (v->bearing >= b->cone_lo && v->bearing < b->cone_hi && v->dist < b->near) {
                pe_jump_bit(&r->jump, bite);
                hit = 1;
                *out = (PeRe2RoomHit){b->move, pe_jump_bite_damage(b, v->life), b->floor, 0};
            }
        }
        if (play == PE_JUMP_PLAY_IDLE) over(r);
        break;
    }
    case PE_RE2_ROOM_SPITS:
        if (r->kind == SPIDER ? !ended : !r->hit || ++r->timer <= OPENS) break;
        if (r->kind == SPIDER) {
            r->rest = 15;
        } else {
            static const unsigned char k_rest[8] = {30, 15, 0, 15, 15, 0, 15, 30};   /* poison_time_tbl */
            r->wait[0] = k_rest[v->rnd() & 7] + 60;
        }
        over(r);
        break;
    case PE_RE2_ROOM_TURNS:
        if (r->kind == SPIDER) break;
        if (!r->at) { if (ended) r->at = 1, r->timer = 0; }
        else if (++r->timer >= 5) over(r);
        break;
    case PE_RE2_ROOM_CHARGES:
        if (r->at == REARS) { if (ended) r->at = FACES; }
        else if ((r->at == RUSHES || (r->at == PULLS_UP && !r->parts)) && !r->hit && v->may && v->dist < 1500) {   /* Em25_atck_ck(1500) */
            hit = r->hit = 1, r->at = PULLS_UP;
            *out = (PeRe2RoomHit){7, 20, 0, 0};
        } else if (r->at == PULLS_UP && r->parts++ && ended) r->rest = 15, over(r);
        break;
    }
    return hit;
}
