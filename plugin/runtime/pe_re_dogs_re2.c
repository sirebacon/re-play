/* RE2's dogs in the field before they notice the player: wandering about the room, eating a body, and the two in
 * 2-1A's kennels, frame by frame. RE-Play's own code, written to the behaviour of EM20.C (a reference only):
 * Em20_rndwalk, Em20_Move_eat, Em20_Move_house, Em20_Move_rush and Em20_Move_bodyatck. One that has noticed her walks
 * to her as every enemy does here (pe_re2_pursuer); in RE2 a wandering dog comes for her from anywhere once it has
 * been to its first corner of the room, here it wanders on until she is near.
 *
 * Its steps are kept in PeReScdRun.em_routine: base[] and spd[] hold what each state notes beside it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_dog_sleep_re2.h"
#include "pe_enemy_dog_init_re2.h"
#include "pe_imp_enemy.h"
#include "pe_re_clips.h"
#include "pe_re_game_re2.h"
#include "pe_re_zone.h"
#include "re2_events.h"

enum { DOG = 0x20, DOG_BANK = 6, DOG_RADIUS = 0x1C2, DOG_SQUEEZES = 210, ROUTINE_OVER = 0xFF };
/* its Types (em20_routine_tbl), and what the kennel's scripts put in Routine_1 to let the two out */
enum { WANDERS = 0, SLEEPS = 3, WANDERS_ON = 4, EATS = 5, KENNEL = 7, KENNEL_WAITS = 8, FREE = 2, OUT_RUNS = 2, OUT_LEAPS = 14 };

/* its steps */
enum { WALK_ON = 1, WALK_STANDS, WALK_TO, EAT_BEGINS = 1, EATING, EAT_HEARD, EAT_RISES,
       PACE_BEGINS = 1, PACES, SPIN_BEGINS, SPINS, SPINS_ON, CHARGES, GATHERS, RISES, FALLS, LANDS, HITS, HIT_LANDS };

static const uint8_t k_wait[8] = {10, 20, 30, 20, 30, 20, 10, 20}, k_startled[8] = {15, 30, 45, 60, 60, 45, 30, 15};
static const uint8_t k_paces[8] = {11, 26, 11, 26, 26, 26, 11, 26};

typedef struct {
    PeReSession *s;
    const PeRe2RoomCollision *room;
    PeReEnemyPlacement *e;
    int16_t *w;
    PeReEnemyRoutine *r;
    int slot, walled;
} Dog;

static unsigned rnd(const Dog *d) { return pe_re_esp_rnd(&d->s->run.esp) & 0xFF; }

/* `units` along `dir`, along the walls; notes whether one stopped it */
static void go(Dog *d, int dir, double units) {
    const double a = dir * (acos(-1.0) / 2048), dx = cos(a) * units, dz = -sin(a) * units;
    double x = d->w[PE_RE_MEMBER_POS_X], z = d->w[PE_RE_MEMBER_POS_Z];
    const double to_x = x + dx, to_z = z + dz;
    /* (where its own width doesn't fit, as after a chase here, the chase's) */
    const int fits = !pe_imp_re2_blocked_enemy(d->room, (unsigned)d->e->floor, x, z, DOG_RADIUS);
    pe_imp_re2_slide_enemy(d->room, (unsigned)d->e->floor, &x, &z, dx, dz, fits ? DOG_RADIUS : DOG_SQUEEZES);
    d->walled = fabs(x - to_x) > 0.5 || fabs(z - to_z) > 0.5;
    d->w[PE_RE_MEMBER_POS_X] = (int16_t)lround(x), d->w[PE_RE_MEMBER_POS_Z] = (int16_t)lround(z);
}

/* What its own clip marks on this frame (PE_RE2_EVENT_*): its sounds, and blood where it eats */
static void marks(Dog *d, unsigned move, unsigned frame) {
    char why[120];
    const PeImpAnimation *a = pe_re_clips(d->s->store, "re2:enemy/em20/own", why, sizeof why);
    if (!a || move >= a->moves || !a->move[move].event || frame >= a->move[move].frames) return;
    const unsigned at = a->move[move].event[frame];
    if (at >> PE_RE2_EVENT_SOUND_SHIFT) pe_re_scd_enemy_sound(&d->s->run, DOG_BANK, (at >> PE_RE2_EVENT_SOUND_SHIFT) - 1);
    if (at & PE_RE2_EVENT_BLOOD) pe_re_scd_enemy_blood(&d->s->run, d->slot, 4, 0x11000, d->w[PE_RE_MEMBER_CDIR_Y]);
    if (at & PE_RE2_EVENT_BLOOD_MORE && !(rnd(d) & 3)) {
        const uint32_t bit = rnd(d) & 1 ? 0x9010800 : 0x9000800;
        const int dir = d->w[PE_RE_MEMBER_CDIR_Y] + (int)((rnd(d) << 2 | (rnd(d) & 3)) & 0x3FF) - 0x200;
        pe_re_scd_enemy_blood(&d->s->run, d->slot, 4, bit, dir);
    }
}

/* A frame of its move `move`, going round; 1 as it ends */
static int plays(Dog *d, const PeReScdHost *host, unsigned move) {
    if (d->r->move != move) d->r->move = (uint8_t)move, d->r->move_cnt = 0;
    marks(d, move, d->r->move_cnt);
    if (move == 8) return pe_re_scd_routine_frame(&d->s->run, host, d->slot, move, 30);
    if (move == 26) return pe_re_scd_routine_frame(&d->s->run, host, d->slot, move, 65);
    return pe_re_scd_routine_clip(&d->s->run, host, d->slot, move);
}
static void turn(Dog *d, int by) { d->w[PE_RE_MEMBER_CDIR_Y] = (int16_t)((d->w[PE_RE_MEMBER_CDIR_Y] + by) & 0xFFF); }
static void own_travel(Dog *d, const PeReScdHost *host, unsigned move, int applies) {
    int16_t spd[3];
    if (d->r->move != move) d->r->move = (uint8_t)move, d->r->move_cnt = 0;
    pe_re_scd_routine_travel(&d->s->run, host, d->slot, move, spd);
    if (!applies || (!spd[0] && !spd[2])) return;
    go(d, d->w[PE_RE_MEMBER_CDIR_Y] + (int)lround(atan2(-spd[2], spd[0]) * 2048 / acos(-1.0)), hypot(spd[0], spd[2]));
}

/* Em20_rndwalk: straight on until a wall, then round toward a part of the room picked at random, by its ways, until
 * nothing stops it; one time in 32 it stands a while first. base: the way's point, the part; spd: when to look again,
 * whether the point is known, how long it stands. */
static void wanders(Dog *d, const PeReScdHost *host) {
    PeReEnemyRoutine *r = d->r;
    if (!r->step) r->step = WALK_ON, r->spd[0] = (int16_t)(d->slot & 7), r->spd[1] = 0, r->move = 1, r->move_cnt = rnd(d) & 0x3F;
    switch (r->step) {
    case WALK_ON:
        go(d, d->w[PE_RE_MEMBER_CDIR_Y], 30);
        if (d->walled) r->step = rnd(d) & 0x1F ? WALK_TO : WALK_STANDS, r->base[2] = (int16_t)rnd(d), r->spd[2] = 90, r->timer = 0;
        break;
    case WALK_STANDS:
        if (!--r->spd[2]) r->step = WALK_TO;
        break;
    default: {
        int to[2];
        if (!r->spd[0]) r->spd[0] = 7;
        r->spd[0]--;
        if (pe_re_scd_route(d->s->logic, !r->spd[0], d->w[PE_RE_MEMBER_POS_X], d->w[PE_RE_MEMBER_POS_Z], 0, 0, r->base[2], to) == 1)
            r->base[0] = (int16_t)to[0], r->base[1] = (int16_t)to[1], r->spd[1] = 1;
        const int want = r->spd[1] ? (int)lround(atan2(-(r->base[1] - d->w[PE_RE_MEMBER_POS_Z]), r->base[0] - d->w[PE_RE_MEMBER_POS_X]) *
                                                 2048 / acos(-1.0)) : d->w[PE_RE_MEMBER_CDIR_Y] + 0x800;
        const int off = ((want - d->w[PE_RE_MEMBER_CDIR_Y] + 0x800) & 0xFFF) - 0x800;
        if (abs(off) > 0x10) turn(d, off < 0 ? -0x10 : 0x10);
        const int was_x = d->w[PE_RE_MEMBER_POS_X], was_z = d->w[PE_RE_MEMBER_POS_Z];
        go(d, d->w[PE_RE_MEMBER_CDIR_Y], 30);
        if (!d->walled) r->step = WALK_ON;
        /* RE-Play's own: one wedged in a corner for a second tries another part */
        else if (abs(d->w[PE_RE_MEMBER_POS_X] - was_x) + abs(d->w[PE_RE_MEMBER_POS_Z] - was_z) > 2 || abs(off) > 0x10) r->timer = 0;
        else if (++r->timer == 30) r->timer = 0, r->spd[0] = 0, r->base[2] = (int16_t)rnd(d);
    }
    }
    plays(d, host, r->step == WALK_STANDS ? 0 : 1);
}

/* Em20_Init, Em20_Move_sleep: the sleeping pose is held until the wake animation starts. */
static int sleeps(Dog *d, const PeReScdHost *host, const PeReFieldSight *sight) {
    PeReEnemyRoutine *r = d->r;
    const PeReFieldSight target = pe_re2_field_target(sight);
    const int near = target.dist <= (target.runs ? 5000 : 3500);
    uint8_t *first = &d->s->run.dog_alarm;
    const int choosing = r->step == PE_DOG_ASLEEP && !near && sight->heard && *first;
    const int move = pe_re2_dog_sleep_step(&r->step, &r->timer, near, sight->heard, first, 0, choosing ? rnd(d) : 0);
    if (move < 0) return 0;
    if (plays(d, host, move) && move == 8) {
        pe_re2_dog_sleep_step(&r->step, &r->timer, 0, 0, first, 1, rnd(d));
        d->w[PE_RE_MEMBER_TYPE] &= ~0x2000;
        d->e->behaviour = (uint16_t)d->w[PE_RE_MEMBER_TYPE];
    }
    return 1;
}

/* Em20_mv_eat00 and Em20_Mv_sleep30: 0 once it is up and comes for her */
static int eats(Dog *d, const PeReScdHost *host, double dist, int runs, int heard) {
    PeReEnemyRoutine *r = d->r;
    switch (r->step) {
    case 0: r->step = EAT_BEGINS, r->move = 14, r->move_cnt = rnd(d) & 0x3F, own_travel(d, host, 14, 0); /* fall through */
    case EAT_BEGINS: r->step = EATING; break;
    case EATING:
        if (dist <= (runs ? 5000 : 3500)) r->step = EAT_RISES, r->timer = k_wait[rnd(d) & 7];
        else if (heard) {                                  /* the first is up at once, the others a moment later */
            int first = 1;
            for (int n = 0; n < 16; n++) first &= n == d->slot || !d->s->run.em_alerted[n] || d->s->run.works[2 + n][PE_RE_MEMBER_ID] != DOG;
            d->s->run.em_alerted[d->slot] = 1;
            r->step = first ? EAT_RISES : EAT_HEARD, r->timer = first ? k_wait[rnd(d) & 7] : k_startled[rnd(d) & 7];
        }
        break;
    case EAT_HEARD:
        if (!--r->timer) r->step = EAT_RISES, r->timer = k_wait[rnd(d) & 7];
        break;
    }
    if (r->step == EAT_RISES) {
        if (!--r->timer) return 0;
        plays(d, host, 0);
        return 1;
    }
    own_travel(d, host, 14, 1);
    plays(d, host, 14);
    return 1;
}

static void leaps(Dog *d, int up) {
    d->r->step = GATHERS, d->r->timer = 8, d->r->spd[0] = 0x41, d->r->spd[1] = (int16_t)up, d->r->move = 20, d->r->move_cnt = 0;
}
/* A frame in the air: 1 as it meets the floor */
static int flies(Dog *d, int dir) {
    const int ground = -1800 * d->e->floor;
    go(d, dir, d->r->spd[0]);
    const int y = d->w[PE_RE_MEMBER_POS_Y] + d->r->spd[1];
    d->r->spd[1] = (int16_t)(d->r->spd[1] + 40);
    d->w[PE_RE_MEMBER_POS_Y] = (int16_t)(y > ground ? ground : y);
    return y >= ground;
}

/* The kennel's dogs. Shut in, one goes round in its cage: it plays moves 11 and 26 a few times, then runs in circles
 * and at the wire, and on some turns leaps against it, which has the room shake the cage (Sce_free0 1, while it stands
 * in the cage's zone). The other only waits. Let out, one leaps out and the other runs. 0 once out. base[0]: it leaps
 * out; base[1]: its turn. */
static int kennel(Dog *d, const PeReScdHost *host) {
    PeReEnemyRoutine *r = d->r;
    int16_t *w = d->w;
    const unsigned type = d->e->behaviour & 0x7F;
    if (w[PE_RE_MEMBER_ROUTINE1] == OUT_RUNS) return 0;
    if (w[PE_RE_MEMBER_ROUTINE1] == OUT_LEAPS && !r->base[0]) {
        r->base[0] = 1;
        leaps(d, -0x140);
    } else if (type == KENNEL_WAITS && !r->base[0]) {
        plays(d, host, 0);
        return 1;
    }
    switch (r->step) {
    case 0: {
        const unsigned frame = rnd(d), count = rnd(d);
        r->step = PACES;
        /* Em20_Init falls through to the waiting pose for the initial Joint_move. */
        pe_re_scd_routine_frame(&d->s->run, host, d->slot, 0, 60);
        pe_re2_dog_init_kennel(type, frame, count, &r->move, &r->move_cnt, &r->timer);
        break;
    }
    case PACE_BEGINS:
        r->step = PACES, r->move = k_paces[rnd(d) & 7], r->move_cnt = 0, r->timer = (uint8_t)((rnd(d) & 3) + 1);
        /* fall through */
    case PACES: {
        const unsigned move = r->move;
        own_travel(d, host, move, move == 11);
        if (!plays(d, host, move)) break;
        if (!--r->timer) r->step = SPIN_BEGINS;
        else r->move = k_paces[rnd(d) & 7], r->move_cnt = 0;
        break;
    }
    case SPIN_BEGINS:
        r->step = SPINS, r->timer = k_wait[rnd(d) & 7], r->base[1] = rnd(d) & 1 ? 0x7F : -0x7F;
        if (rnd(d) & 1) r->base[1] = -r->base[1];
        /* fall through */
    case SPINS: case SPINS_ON: case CHARGES:
        turn(d, r->base[1]);
        if (r->step == SPINS) {
            if (!--r->timer) r->step = SPINS_ON;
        } else if (r->step == SPINS_ON && w[PE_RE_MEMBER_CDIR_Y] >= 0x780 && w[PE_RE_MEMBER_CDIR_Y] <= 0x880) {
            if (0x1B68 >> (rnd(d) & 0xF) & 1) {
                leaps(d, -0x140);
                return 1;
            }
            r->step = CHARGES, r->base[1] = 0;
        }
        go(d, w[PE_RE_MEMBER_CDIR_Y], 240);
        if (r->step == CHARGES && d->walled) r->step = PACE_BEGINS;
        plays(d, host, r->base[1] > 0 ? 12 : r->base[1] < 0 ? 13 : 2);
        break;
    case GATHERS:
        go(d, w[PE_RE_MEMBER_CDIR_Y], r->spd[0]);
        plays(d, host, 20);
        if (!--r->timer) r->step = RISES, r->spd[0] = 0x118, pe_re_scd_enemy_sound(&d->s->run, DOG_BANK, 3);
        break;
    case RISES:
        flies(d, w[PE_RE_MEMBER_CDIR_Y]);
        if (r->spd[1] >= 0) r->step = FALLS, r->move = 21, r->move_cnt = 0;
        plays(d, host, r->step == FALLS ? 21 : 20);
        if (d->walled && !r->base[0]) {
            r->step = HITS, r->move = 22, r->move_cnt = 0, r->spd[0] = (int16_t)-(r->spd[0] >> 1), r->spd[2] = 0;
            plays(d, host, 22);
            w[PE_RE_MEMBER_SCE_FREE0] = 1;
        }
        break;
    case FALLS:
        if (flies(d, w[PE_RE_MEMBER_CDIR_Y])) r->step = LANDS, pe_re_scd_enemy_sound(&d->s->run, DOG_BANK, 10);
        if (r->move_cnt != 8) plays(d, host, 21);
        break;
    case LANDS:
        go(d, w[PE_RE_MEMBER_CDIR_Y], r->spd[0]);
        r->spd[0] = (int16_t)(r->spd[0] - 0x40 > 240 ? r->spd[0] - 0x40 : 240);
        if (!plays(d, host, 21)) break;
        if (r->base[0]) return 0;
        r->step = SPIN_BEGINS;
        break;
    case HITS:
        if (flies(d, w[PE_RE_MEMBER_CDIR_Y])) r->step = HIT_LANDS, pe_re_scd_enemy_sound(&d->s->run, DOG_BANK, 10);
        if (r->move_cnt <= 16) plays(d, host, 22);
        else r->spd[0] = 0;
        break;
    default:
        if (plays(d, host, 22)) r->step = SPIN_BEGINS;
    }
    if ((r->step == HITS || r->step == HIT_LANDS) && r->spd[2] < 0x400) turn(d, 0x100), r->spd[2] = (int16_t)(r->spd[2] + 0x100);
    return 1;
}

int pe_re2_field_dog(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                     const PeReFieldSight *sight) {
    if (e->kind != DOG || e->slot >= 16 || e->behaviour & 0xC000) return 0;
    if ((e->behaviour & 0x2000) && (e->behaviour & 0x7F) != SLEEPS) return 0;
    Dog d = {s, room, e, s->run.works[2 + e->slot], &s->run.em_routine[e->slot], e->slot, 0};
    const unsigned type = e->behaviour & 0x7F;
    const int noticed = s->run.em_alerted[e->slot];
    int stays;
    if (type == SLEEPS) stays = sleeps(&d, host, sight);
    else if (type == EATS) stays = eats(&d, host, sight->dist, sight->runs, sight->heard);
    else if (type == KENNEL || type == KENNEL_WAITS) {
        stays = kennel(&d, host);
        d.w[PE_RE_MEMBER_AT_SCE_NO] = (int16_t)pe_re_zone_actor_id(s->logic, &s->run, &s->progress, d.w[PE_RE_MEMBER_POS_X],
            d.w[PE_RE_MEMBER_POS_Z], pe_re_facing_of(d.w[PE_RE_MEMBER_CDIR_Y]), e->floor, PE_RE_SAT_ENEMY);
    } else if (type == WANDERS || type == WANDERS_ON) {
        if (noticed) return 0;
        if (d.r->routine == ROUTINE_OVER) *d.r = (PeReEnemyRoutine){0};   /* it lost her: it wanders again */
        stays = !sight->heard && !(sight->same_floor && sight->dist < 4000);
        if (stays) wanders(&d, host);
    } else return 0;
    if (!stays) {
        if (type != WANDERS && type != WANDERS_ON) d.w[PE_RE_MEMBER_TYPE] = (int16_t)((d.w[PE_RE_MEMBER_TYPE] & ~0x7F) | (type == EATS || type == SLEEPS ? 1 : FREE));
        d.w[PE_RE_MEMBER_POS_Y] = (int16_t)(-1800 * e->floor);
        s->run.em_alerted[e->slot] = 1;
        pe_re_scd_routine_end(&s->run, e->slot);
        e->behaviour = (uint16_t)d.w[PE_RE_MEMBER_TYPE];
    }
    e->x = d.w[PE_RE_MEMBER_POS_X], e->y = d.w[PE_RE_MEMBER_POS_Y], e->z = d.w[PE_RE_MEMBER_POS_Z], e->dir = d.w[PE_RE_MEMBER_CDIR_Y];
    return 1;
}
