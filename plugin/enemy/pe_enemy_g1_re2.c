/* RE2's G in its first form (pe_enemy_g1_re2.h; EM30.C, read for behaviour) */
#include <limits.h>
#include <string.h>
#include "pe_enemy_g1_re2.h"

const unsigned char pe_re2_g1_flinch[18] = {1, 4, 4, 4, 10, 20, 6, 7, 10, 10, 20, 6, 4, 20, 1, 0, 20, 2};
enum { FLINCHES_AT = 12, DECAYS = 15, LOW_COUNTS = 50, GRENADE = 9, ACID = 11 };

/* The frames its claw can land on (each move's own marks); a catch meets the walls on the first only */
typedef struct { int move, from, to; } Marks;
static const Marks k_marks[] = {{PE_G1_SWIPE, 28, 36}, {PE_G1_SWING, 32, 39}, {PE_G1_CATCH, 42, 45},
                                {PE_G1_SWING_BACK, 11, 22}, {PE_G1_SWING_LOW, 23, 26}};
enum { CATCH_MEETS_WALLS = 42 };
static int marked(int move, int frame) {
    for (unsigned i = 0; i < sizeof k_marks / sizeof *k_marks; i++)
        if (k_marks[i].move == move) return frame >= k_marks[i].from && frame <= k_marks[i].to;
    return 0;
}

static int within(int off, int arc) { return off >= -arc && off < arc; }      /* Goto00_ck's 0 */
static int one_in(const PeG1View *v, int n) { return !(v->rnd(v->ctx) & (n - 1)); }

static void plays(PeG1 *g, int move, int frame, int blend, int back) {
    g->move = move, g->frame = frame, g->blend = blend, g->back = back;
}
static void goes_to(PeG1 *g, int does) { g->does = does, g->step = 0; }
static void walks_on(PeG1 *g, int pause) { goes_to(g, PE_G1_WALKS), g->pause = pause; }
/* given up, or missed: back to its walk, or into its rage */
static void gives_up(PeG1 *g, const PeG1View *v, int one_rages_in) {
    walks_on(g, 10);
    if (one_in(v, one_rages_in)) goes_to(g, PE_G1_TURNS);
}
static void cries(PeG1Frame *f, int n) { f->sound[f->sound[0] >= 0] = n; }

void pe_g1_begin(PeG1 *g) {
    memset(g, 0, sizeof *g);
    goes_to(g, PE_G1_WALKS);
    g->move = PE_G1_WALK;
}

/* Em30_Damage, Em30_dm00 */
int pe_g1_hit(PeG1 *g, int weapon, int column, int life, int from_behind) {
    if (g->does == PE_G1_DIES || g->does == PE_G1_FLEES || weapon < 1 || weapon > 18) return 0;
    if (!g->low && life < PE_G1_LOW) g->low = 1, g->count = LOW_COUNTS;
    if (g->does == PE_G1_FLINCHES) return 0;
    if (!g->rage) {
        const int by = pe_re2_g1_flinch[weapon - 1];
        g->count += weapon == GRENADE && column ? by / 2 : by;
        if (!g->decay) g->decay = DECAYS + 1;
    }
    if (g->count < FLINCHES_AT) return 0;
    g->count = g->decay = 0;
    goes_to(g, PE_G1_FLINCHES);
    g->timer0 = weapon == ACID;
    plays(g, from_behind ? PE_G1_HURT_BACK : PE_G1_HURT, 0, 3, 0);
    return 1;
}
void pe_g1_dies(PeG1 *g, int from_behind) {
    goes_to(g, PE_G1_DIES);
    g->rage = 1, g->struck = 0;
    plays(g, from_behind ? PE_G1_HURT_BACK : PE_G1_HURT, 0, 3, 0);
}

/* ---- its flight (Em30_mv08) ---- */

typedef struct { int x, z; } Spot;
typedef struct { int x, z, w, d, heading; } Edge;
static const Spot k_spots_first[] = {{-25000, -25400}, {-12200, -25300}, {-17800, -19700}, {-23600, -14500}, {-12300, -14500}};
static const Spot k_spots[] = {{-8800, -8000}, {-8800, 1200}};
static const Edge k_edges_first[] = {{-25500, -26500, 4100, 2700, 3072}, {-14100, -26600, 3000, 2500, 3072},
                                {-19200, -21400, 2700, 3800, 0}, {-25300, -15600, 3900, 2400, 1024},
                                {-14500, -15600, 3400, 2700, 1024}};
static const Edge k_edges[] = {{-12000, -17000, 6200, 19400, 0}, {-18100, -1400, 5200, 6300, 0}};
enum { BEYOND = -8499 };          /* in the other rooms, past this x only */

void pe_g1_spot(const PeG1 *g, int *x, int *z) {
    const Spot *s = &(g->first ? k_spots_first : k_spots)[g->spot];
    *x = s->x, *z = s->z;
}
void pe_g1_flees_in(PeG1 *g, int first, int x, int z) {
    g->first = first;
    const Spot *s = g->first ? k_spots_first : k_spots;
    long long least = LLONG_MAX;
    for (int i = g->first ? 4 : 1; i >= 0; i--) {
        const long long dx = x - s[i].x, dz = z - s[i].z, far = dx * dx + dz * dz;
        if (far < least) least = far, g->spot = i;
    }
}
static int at_edge(PeG1 *g, int x, int z) {
    const Edge *e = g->first ? k_edges_first : k_edges;
    for (int i = 0; i < (g->first ? 5 : 2); i++)
        if (x >= e[i].x && x <= e[i].x + e[i].w && z >= e[i].z && z <= e[i].z + e[i].d) return g->heading = e[i].heading, 1;
    return 0;
}

/* ---- a frame ---- */

/* As far as the move goes on the frame shown, and on to the next: 1 past its last (Spd_get, Joint_move) */
static int advances(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    const int n = v->frames(v->ctx, g->move);
    f->move = g->move, f->back = g->back;
    f->frame = g->back ? n - 1 - g->frame : g->frame;
    if (f->frame < 0) f->frame = 0;
    if (g->blend > 0) g->blend--;
    if (++g->frame < n) return 0;
    g->frame = 0;
    return 1;
}
static int short_steps(const PeG1 *g, int from) { return g->blend >= from; }

/* Em30_mv01_br */
static void decides(PeG1 *g, const PeG1View *v) {
    const int ahead = within(v->bearing, 0x338), d = v->dist;
    int does = 0;
    if (ahead && d < 1500) {
        does = PE_G1_BACKS;
        if (v->may && g->pause < 10 && !one_in(v, 2)) does = PE_G1_SWIPES;
    }
    if (v->may && !g->pause && !v->reeling) {
        if (ahead && d >= 1801 && d < 3000) {
            does = PE_G1_SWINGS;
            if ((g->rage && !one_in(v, 4)) || g->queued) does = PE_G1_SWINGS_LOW;
        }
        if (within(v->bearing, 0x270) && d >= 1801 && d < 2500 && one_in(v, 4)) does = PE_G1_SWINGS_LOW;
        if (ahead && d < 1800) does = PE_G1_SWIPES;
    }
    if (v->may && v->reeling && d < 3000) does = PE_G1_CATCHES;
    if (does) goes_to(g, does);
}

static int claw_near(const PeG1View *v, int x0, int x1, int near) {
    return v->near_her(v->ctx, x0, near) || v->near_her(v->ctx, x1, near);
}
static int lands(PeG1 *g, const PeG1View *v, PeG1Frame *f, int damage) {
    if (v->reeling || !v->alive || !v->hits(v->ctx, damage)) return 0;
    g->rage = 0;
    cries(f, 6);
    return 1;
}

/* Em30_mv02, as its first swing (and the one back) or the low one */
static void swings(PeG1 *g, const PeG1View *v, PeG1Frame *f, int low) {
    if (!g->step) {
        plays(g, low ? PE_G1_SWING_LOW : PE_G1_SWING, g->rage ? (low ? 17 : 33) : 0, g->rage ? 3 : 15, 0);
        if (g->rage) cries(f, 3);
        if (low) g->queued = 0;
        g->step = 1, g->struck = 0, g->timer1 = 0;
        f->began = 1;
    }
    const int shown = g->frame, move = g->move;
    f->half = g->blend > 0;
    if (advances(g, v, f)) walks_on(g, g->timer1 + 30);
    if (g->frame >= 6 && g->frame < (low ? 20 : 30) && !g->struck) {
        f->to_her = 0x20;
        if (v->dist > 3800 || !within(v->bearing, 0x52C)) gives_up(g, v, 4);
    }
    if (g->frame == (low ? 30 : 46) && (!g->struck || (!low && one_in(v, 4))))
        plays(g, PE_G1_SWING_BACK, 0, g->rage ? 3 : 15, 0), g->struck = 1;
    if (!marked(move, shown)) return;
    f->to_her += 32;
    if (g->struck && !within(v->bearing, 0x400)) f->spin = 0x80;
    if (claw_near(v, 500, 0x44C, 900) && lands(g, v, f, 30)) g->struck = 1, g->timer1 = 15;
    if (v->in_wall(v->ctx, 800, 150, 400)) goes_to(g, PE_G1_PULLS_OUT), g->pause = 30, f->sparks = PE_G1_SPARKS;
}

/* Em30_mv03 */
static void swipes(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, PE_G1_SWIPE, g->rage ? 10 : 0, 15, 0), g->step = 1, f->began = 1;
    const int hitting = marked(g->move, g->frame);
    f->to_her = hitting ? 8 + 16 : 8;
    if (advances(g, v, f)) walks_on(g, 15);
    if (hitting && claw_near(v, 500, 1000, 800)) lands(g, v, f, 20);
}

/* Em30_mv04, to where it has her */
static void catches(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) {
        plays(g, g->rage ? PE_G1_RAGE_WALK : PE_G1_WALK, 0, 0x1F, 1);
        g->step = 1, g->timer0 = 60, g->timer1 = 90, g->struck = 0;
        f->began = 1;
    }
    if (g->step == 1) {
        const int set = v->dist > 2000 && v->dist < 3300 && within(v->bearing, 0x100);
        f->to_her = 32;
        f->half = short_steps(g, 0x15) + (v->dist > 2400);
        advances(g, v, f);
        if (g->timer0) g->timer0--;
        if (set) g->struck = 1;
        if (set && !g->timer0) g->step = 2;
        if (!g->timer1--) {
            if (g->struck) g->step = 2, g->pause = 10;
            else gives_up(g, v, 2);
        }
        return;
    }
    if (g->step == 2) plays(g, PE_G1_CATCH, g->rage ? 10 : 0, 15, 0), g->step = 3, g->struck = 0, f->began = 1;
    const int shown = g->frame;
    if (advances(g, v, f)) {
        if (!g->struck) gives_up(g, v, 2);
        else walks_on(g, 10);
    }
    if (!marked(PE_G1_CATCH, shown)) return;
    if (shown <= CATCH_MEETS_WALLS && v->in_wall(v->ctx, 0, 0, 200)) {
        goes_to(g, PE_G1_PULLS_OUT), g->pause = 30, f->sparks = PE_G1_SPARKS;
        return;
    }
    if (!g->struck && v->alive && claw_near(v, 300, 0x44C, 600) && v->hits(v->ctx, PE_G1_KILLS)) g->rage = 0, g->struck = 1, cries(f, 1);
}

/* Em30_mv05 */
static void backs_off(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, g->rage ? PE_G1_RAGE_WALK : PE_G1_WALK, 0, 0x1F, 1), g->step = 1, g->timer0 = 60;
    f->to_her = 32;
    f->half = short_steps(g, 0x15);
    advances(g, v, f);
    if (!g->timer0--) goes_to(g, PE_G1_WALKS);
}

/* Em30_mv06: its claw out of what it struck */
static void pulls_out(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, PE_G1_STUCK, 0, 2, 0), g->step = 1, g->queued = 1;
    f->to_her = 16;
    if (!advances(g, v, f)) return;
    walks_on(g, 40);
    if (one_in(v, 2)) goes_to(g, PE_G1_TURNS);
    if (one_in(v, 2) && v->may && !v->reeling && within(v->bearing, 0x100)) goes_to(g, PE_G1_CATCHES), g->step = 2;
}

/* Em30_mv07: it turns on her, enraged */
static void rages(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, PE_G1_RAGES, 0, 7, 0), g->step = 1, f->to_her = 64;
    g->rage = 1;
    if (advances(g, v, f)) walks_on(g, 10);
}

static void walks(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, g->rage ? PE_G1_RAGE_WALK : PE_G1_WALK, 0, 0x1F, 0), g->step = 1;
    f->to_way = within(v->way, 0x338 + 16) ? 16 : 16 + 32;
    f->half = short_steps(g, 0x10);
    f->more = v->unseen ? 40 : 0;
    if (advances(g, v, f) && one_in(v, 4)) cries(f, 7);
}

static void flees(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step) plays(g, PE_G1_RUN, 0, 0x1F, 0), g->step = 1;
    if (g->step == 1) {
        if (at_edge(g, v->x, v->z)) g->step = 2;
        f->to_way = 16;
        advances(g, v, f);
        return;
    }
    if (g->step == 2) {
        const int off = ((g->heading - v->facing + 0x800) & 0xFFF) - 0x800;
        const int left = off > 32 ? off - 32 : off < -32 ? off + 32 : 0;
        f->to_heading = 32;
        if (within(left, 16) && v->walled && (g->first || v->x >= BEYOND)) g->step = 3;
        advances(g, v, f);
        return;
    }
    f->through = 1;
    if (g->step == 3) plays(g, PE_G1_JUMP, 0, 0x1F, 0), g->step = 4;
    if (advances(g, v, f)) g->over = 1, g->frame = v->frames(v->ctx, PE_G1_JUMP) - 1;
}

/* Em30_dm00 */
static void flinches(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    if (!g->step && g->timer0) cries(f, 0);
    g->step = 1;
    if (advances(g, v, f)) goes_to(g, PE_G1_TURNS), cries(f, 7);
}

/* Em30_die00 */
static void dies(PeG1 *g, const PeG1View *v, PeG1Frame *f) {
    const int shown = g->frame, move = g->move;
    f->to_her = move == PE_G1_RAGES || marked(move, shown) ? 16 : 0;
    const int over = advances(g, v, f);
    if (over && g->step == 0) plays(g, PE_G1_RAGES, 0, 7, 0), g->step = 1;
    else if (over && g->step == 1) plays(g, PE_G1_SWING, 33, 3, 0), g->step = 2, cries(f, 3);
    else if (over) goes_to(g, PE_G1_FLEES);
    if (g->step != 2) return;
    if (g->move == PE_G1_SWING && g->frame == 46) plays(g, PE_G1_SWING_BACK, 0, 3, 0), g->struck = 1;
    if (!marked(move, shown)) return;
    if (g->struck && !within(v->bearing, 0x400)) f->spin = 0x80;
    if (claw_near(v, 500, 0x44C, 900)) lands(g, v, f, 30);
}

PeG1Frame pe_g1_step(PeG1 *g, const PeG1View *v) {
    PeG1Frame f = {.sound = {-1, -1}};
    if (g->decay && !--g->decay && g->count) g->decay = --g->count ? DECAYS + 1 : 0;
    if (g->low) g->rage = 1;
    if (g->pause) g->pause--;
    if (g->does == PE_G1_WALKS) decides(g, v);
    if (g->does == PE_G1_BACKS && within(v->bearing, 0x400) && v->dist > 2500) goes_to(g, PE_G1_WALKS);    /* Em30_mv05_br */
    switch (g->does) {
    case PE_G1_SWINGS: case PE_G1_SWINGS_LOW: swings(g, v, &f, g->does == PE_G1_SWINGS_LOW); break;
    case PE_G1_SWIPES: swipes(g, v, &f); break;
    case PE_G1_CATCHES: catches(g, v, &f); break;
    case PE_G1_BACKS: backs_off(g, v, &f); break;
    case PE_G1_PULLS_OUT: pulls_out(g, v, &f); break;
    case PE_G1_TURNS: rages(g, v, &f); break;
    case PE_G1_FLEES: flees(g, v, &f); break;
    case PE_G1_FLINCHES: flinches(g, v, &f); break;
    case PE_G1_DIES: dies(g, v, &f); break;
    default: walks(g, v, &f); break;
    }
    return f;
}
