/* RE2's moth larvae in the field: the nest over 6-14 that drops them on the player, those it drops, and those that lie
 * about. RE-Play's own code, written to the behaviour of EM3B.C (a reference only): Em3b_Move_oya, Em3b_Move_fall,
 * Em3b_Move_move and Em3b_Move_loop. Neither the drop nor the spit takes life or shakes the pad there, and here too the
 * dropped ones start no fight. RE2 has up to 24 of them at once; a room here has 16 enemies, the nest one of them. */
#include <math.h>
#include <string.h>

#include "pe_enemy_larva_re2.h"
#include "pe_re_game_re2.h"

enum { ROOM_FLAGS = 5, LARVA = 0x3B, LARVA_BANK = 27, LARVA_RADIUS = 100, NEST = 2, DROPPED = 1, CIRCLES = 8 };
enum { NEST_WAITS = 1, NEST_DROPS, NEST_GAP };                    /* the nest's steps */
enum { FALLS_FROM = 0, FALLS, CRAWLS };                           /* a dropped one's */
static const uint8_t k_gap[8] = {0, 2, 0, 0, 0, 1, 2, 0}, k_most[4] = {24, 20, 13, 0};

static int rnd_of(PeReSession *s) { return (int)(pe_re_esp_rnd(&s->run.esp) & 0xFF); }

static PeReSession *s_rnd;                     /* whose numbers the rules draw */
static int rnd(void) { return rnd_of(s_rnd); }

static int living(const PeReSession *s, int kind) {
    int n = 0;
    for (int k = 0; k < 16; k++) n += s->run.works[2 + k][0] && s->run.works[2 + k][PE_RE_MEMBER_ID] == kind && !s->run.em_dead[k];
    return n;
}

/* Sce_free0 (the room sets it while its camera shows the nest) has the time run, faster as she walks and faster yet as
 * she runs; then it drops two or five where she stood. base: the time, and where; spd: how many are left, the gap to the
 * next, larvae counted; timer: when to count again; spd_base: where she was a frame ago. */
static void nest(PeReSession *s, PeReEnemyPlacement *e, const PeReFieldSight *sight) {
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    const int16_t *w = s->run.works[2 + e->slot];
    const int x = (int)lround(sight->x), z = (int)lround(sight->z);
    if (!r->step) {
        r->step = NEST_WAITS, r->base[0] = (int16_t)(300 - (rnd_of(s) & 0x1F)), r->timer = 15;
        r->spd_base[0] = (int16_t)x, r->spd_base[2] = (int16_t)z;
    }
    const int goes = x != r->spd_base[0] || z != r->spd_base[2];
    r->spd_base[0] = (int16_t)x, r->spd_base[2] = (int16_t)z;
    if (r->step == NEST_WAITS && w[PE_RE_MEMBER_SCE_FREE0]) {
        r->base[0] = (int16_t)(r->base[0] - (goes ? sight->runs ? 16 : 11 : 1));
        if (r->base[0] <= 0) {
            r->base[0] = 0;
            if (0x5335 >> (rnd_of(s) & 0xF) & 1) {
                r->spd[0] = 0x990 >> (rnd_of(s) & 0xF) & 1 ? 5 : 2;
                r->base[1] = (int16_t)x, r->base[2] = (int16_t)z;
                r->step = NEST_DROPS;
            }
        }
    } else if (r->step == NEST_GAP) {
        if (--r->spd[1] <= 0) r->step = NEST_DROPS;
    } else if (r->step == NEST_DROPS) {
        const int moths = living(s, 0x3A), most = k_most[moths < 3 ? moths : 3];
        while (r->step == NEST_DROPS && r->spd[0] > 0) {
            r->spd[0]--;
            const int at_x = r->base[1] + ((rnd_of(s) & 0xF) - 7) * 16, at_z = r->base[2] + ((rnd_of(s) & 0xF) - 7) * 16;
            const int child = r->spd[2] < most ? pe_re_scd_enemy_child(&s->run, s->logic, e->slot, 0x6000 | DROPPED, at_x, e->y, at_z, rnd_of(s) << 4) : -1;
            if (child < 0) { r->spd[0] = 0; break; }
            s->run.works[2 + child][PE_RE_MEMBER_NFLOOR] = 0;
            r->spd[2]++;
            r->spd[1] = k_gap[rnd_of(s) & 7];
            if (r->spd[1]) r->step = NEST_GAP;
        }
        if (r->step == NEST_DROPS) r->step = NEST_WAITS, r->base[0] = (int16_t)(300 - (rnd_of(s) & 0x1F));
    }
    if (r->timer) r->timer--;
    else r->spd[2] = (int16_t)living(s, LARVA), r->timer = 15;
}

static void crawl(PeReSession *s, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, int units) {
    double x = e->x, z = e->z;
    const double a = e->dir * (acos(-1.0) / 2048);
    /* the step is two units, which whole numbers turn a little: the rest is kept (spd_base) */
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    const double dx = cos(a) * units + r->spd_base[0] / 1024.0, dz = -sin(a) * units + r->spd_base[2] / 1024.0;
    pe_imp_re2_slide_enemy(room, (unsigned)e->floor, &x, &z, dx, dz, LARVA_RADIUS);
    e->x = (int16_t)lround(x), e->z = (int16_t)lround(z);
    r->spd_base[0] = (int16_t)lround((x - e->x) * 1024), r->spd_base[2] = (int16_t)lround((z - e->z) * 1024);
}

static void larva(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                  const PeReFieldSight *sight) {
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    const unsigned type = e->behaviour & 0xF;
    if (pe_re_flag(&s->progress.flags, ROOM_FLAGS, 0x1F)) return;              /* the room's scene has them wait */
    if (type == DROPPED && r->step < CRAWLS) {
        if (r->step == FALLS_FROM) r->step = FALLS, r->spd[1] = 40, e->behaviour &= (uint16_t)~0x4000u, r->move_cnt = (uint8_t)(rnd_of(s) & 0xF);
        if (r->spd[1] < 600) r->spd[1] = (int16_t)(r->spd[1] + 40);
        const int y = e->y + r->spd[1];
        e->y = (int16_t)(y < 0 ? y : 0);
        if (y >= 0) r->step = CRAWLS, r->spd[1] = 0, pe_re_scd_enemy_sound(&s->run, LARVA_BANK, 1);
        pe_re_scd_routine_clip(&s->run, host, e->slot, 0);
        return;
    }
    /* its rules are the battle's (pe_enemy_larva_re2.h); what they keep between frames fits in the routine's */
    PeRe2Larva l = {.begun = r->bank, .circles = type == CIRCLES, .turn_in = r->timer, .rest = r->spd[0], .rears = r->spd[1],
                    .settles = r->spd[2], .side = r->base[0], .circle_left = r->base[1]};
    int may = 1;
    for (int k = 0; k < 16; k++)                                                  /* one of them at a time spits */
        if (k != e->slot && s->run.works[2 + k][0] && s->run.works[2 + k][PE_RE_MEMBER_ID] == LARVA && !s->run.em_dead[k] &&
            (s->run.works[2 + k][PE_RE_MEMBER_TYPE] & 0xF) == DROPPED && s->run.em_routine[k].spd[0] > 0) may = 0;
    const int bearing = (int)lround(atan2(-(sight->z - e->z), sight->x - e->x) * 2048 / acos(-1.0)) - e->dir;
    const PeRe2LarvaView v = {(int)sight->dist, ((bearing + 0x800) & 0xFFF) - 0x800, may};
    s_rnd = s;
    const PeRe2LarvaStep step = pe_re2_larva_step(&l, &v, rnd);
    r->bank = (uint8_t)l.begun, r->timer = (uint8_t)l.turn_in, r->spd[0] = (int16_t)l.rest, r->spd[1] = (int16_t)l.rears;
    r->spd[2] = (int16_t)l.settles, r->base[0] = (int16_t)l.side, r->base[1] = (int16_t)l.circle_left;
    e->dir = (int16_t)((e->dir + step.turn) & 0xFFF);
    if (step.ahead) crawl(s, room, e, step.ahead);
    if (step.spits) {
        pe_re_scd_enemy_sound(&s->run, LARVA_BANK, 0);
        pe_re_scd_enemy_blood(&s->run, e->slot, PE_RE2_LARVA_MOUTH, PE_RE2_LARVA_SPIT, e->dir);
    }
    const unsigned move = l.rears || step.clip == PE_RE2_LARVA_REARS;
    if (r->move != move) r->move = (uint8_t)move, r->move_cnt = 0;
    pe_re_scd_routine_clip(&s->run, host, e->slot, move);
}

int pe_re2_field_larva(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                       const PeReFieldSight *sight) {
    if (e->kind != LARVA) return 0;
    const unsigned type = e->behaviour & 0xF;
    int16_t *w = s->run.works[2 + e->slot];
    if (type == NEST && e->behaviour & 0x4000) {
        nest(s, e, sight);
        return 1;
    }
    if (type != DROPPED && type != CIRCLES) return 0;
    larva(s, host, room, e, sight);
    w[PE_RE_MEMBER_POS_X] = e->x, w[PE_RE_MEMBER_POS_Y] = e->y, w[PE_RE_MEMBER_POS_Z] = e->z;
    w[PE_RE_MEMBER_CDIR_Y] = e->dir, w[PE_RE_MEMBER_TYPE] = (int16_t)e->behaviour;
    return 1;
}

int pe_re2_field_enemy(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                       const PeReFieldSight *sight) {
    pe_re2_field_spits(s, e, sight);
    return pe_re2_field_roach(s, host, room, e, sight) || pe_re2_field_climber(s, host, room, e, sight) || pe_re2_field_crow(s, host, room, e, sight) ||
           pe_re2_field_dog(s, host, room, e, sight) || pe_re2_field_larva(s, host, room, e, sight) ||
           pe_re2_field_idler(s, host, room, e, sight) || pe_re2_field_strikes(s, host, room, e, sight) ||
           pe_re2_field_adult_g(s, host, room, e);
}
