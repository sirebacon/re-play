/* RE2's zombies that stand about in a room and haven't noticed the player: now and then one goes for a walk toward a part
 * of the room picked at random. RE-Play's own code, written to the behaviour of EM10.C's Em10_mv00 (a reference only);
 * the rule is enemy/pe_enemy_gait_re2.c's. That one standing notices her is the pursuer's (pe_re_enemies_re2.c). */
#include <math.h>
#include <string.h>

#include "pe_enemy_gait_re2.h"
#include "pe_re_game_re2.h"

enum { ITS_RADIUS = 240, TURNS = 0x10, LOOKS = 7, SCRIPT = 8, HELD = 0xC000 };

typedef struct {
    const PeReSession *of;
    unsigned loads;
    uint32_t generation;
    PeRe2Gait gait;                  /* for its walk: 0 or 2 */
    PeRe2Idle idle;
    int area, to[2], look, shows;
} Idler;
static Idler s_at[16];               /* by room slot; not saved, and begun again in each room */

static int rnd(void *ctx) { return (int)(pe_re_esp_rnd(&((PeReSession *)ctx)->run.esp) & 0xFF); }

/* Nothing of the room's between them */
static int sees(const PeRe2RoomCollision *room, const PeReEnemyPlacement *e, const PeReFieldSight *sight) {
    enum { APART = 100 };
    if (!sight->same_floor) return 0;
    const int n = (int)(sight->dist / APART);
    for (int i = 1; i < n; i++)
        if (pe_imp_re2_blocked_enemy(room, e->floor, e->x + (sight->x - e->x) * i / n, e->z + (sight->z - e->z) * i / n, 1)) return 0;
    return 1;
}

static void moans(PeReSession *s, const PeReEnemyPlacement *e, int n) {
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules(s->game->game);
    const int bank = n && rules && rules->battle_sounds ? rules->battle_sounds(e->kind, &first) : -1;
    if (bank >= 0) pe_re_scd_enemy_sound(&s->run, bank, first + (unsigned)n);
}

static void stops(PeReSession *s, Idler *k, int slot) {
    if (k->shows && s->run.scene[slot].routine) pe_re_scd_routine_end(&s->run, slot);
    k->shows = 0;
}

static void walks(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, Idler *k) {
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[2 + e->slot];
    const unsigned move = (unsigned)k->gait.walk;
    if (!k->shows) run->em_routine[e->slot].move = (uint8_t)move, run->em_routine[e->slot].move_cnt = 0;
    k->shows = 1;
    pe_re_scd_route(s->logic, !k->look, e->x, e->z, e->x, e->z, k->area, k->to);
    k->look = (k->look + 1) % LOOKS;
    pe_re_scd_routine_turns(run, e->slot, k->to[0], k->to[1], TURNS);
    e->dir = w[PE_RE_MEMBER_CDIR_Y];
    int16_t spd[3];
    pe_re_scd_routine_travel(run, host, e->slot, move, spd);
    const double a = e->dir * (acos(-1.0) / 2048);
    double x = e->x, z = e->z, ground = e->y;
    pe_imp_re2_slide_enemy(room, e->floor, &x, &z, cos(a) * spd[0] + sin(a) * spd[2], cos(a) * spd[2] - sin(a) * spd[0], ITS_RADIUS);
    if (!pe_imp_re2_ground(room, x, z, &ground) || pe_re_floor_of((int)lround(ground)) == e->floor) {
        w[PE_RE_MEMBER_POS_X] = e->x = (int16_t)lround(x), w[PE_RE_MEMBER_POS_Z] = e->z = (int16_t)lround(z);
        w[PE_RE_MEMBER_POS_Y] = e->y = (int16_t)lround(ground);
    }
    pe_re_scd_routine_frame(run, host, e->slot, move, 60);
}

int pe_re2_field_idler(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                       const PeReFieldSight *sight) {
    if (e->slot >= 16 || e->kind < 0x10 || e->kind >= 0x20 || !s->logic) return 0;
    PeReScdRun *run = &s->run;
    const int16_t *w = run->works[2 + e->slot];
    Idler *k = &s_at[e->slot];
    if (k->of != s || k->loads != s->room_loads || k->generation != run->em_generation[e->slot]) {
        *k = (Idler){.of = s, .loads = s->room_loads, .generation = run->em_generation[e->slot]};
        pe_re2_gait_begin(&k->gait, rnd, s);
    }
    int scripted = w[PE_RE_MEMBER_ROUTINE0] == SCRIPT || run->em_reach[e->slot];
    for (int i = 0; i < PE_RE_TASKS; i++) scripted |= run->task[i].status && run->task[i].work == 2 + e->slot;
    if (scripted || run->em_alerted[e->slot] || (e->behaviour & HELD) ||
        pe_re_zombie_mode(e->behaviour & 0x3f, w[PE_RE_MEMBER_ROUTINE0]) != PE_RE_ZOMBIE_IDLE) {
        stops(s, k, e->slot);
        k->idle = (PeRe2Idle){0};
        return 0;
    }
    int cry = 0;
    const int near = k->idle.does == PE_RE2_IDLE_WALKS && sight->dist < 7500;
    const int does = pe_re2_idle_step(&k->idle, sight->same_floor ? sight->dist : 1e9, near && sees(room, e, sight), &cry, rnd, s);
    moans(s, e, cry);
    if (does == PE_RE2_IDLE_NOTICES) run->em_alerted[e->slot] = 1;
    if (does == PE_RE2_IDLE_SETS_OUT) {
        int areas = 0;
        pe_re_scd_area(s->logic, e->x, e->z, &areas);
        k->area = areas ? rnd(s) % areas : 0, k->look = 0;
        if (pe_re_scd_walk_area(s->logic, (unsigned)k->area, k->to) < 0) k->to[0] = e->x, k->to[1] = e->z, k->idle = (PeRe2Idle){0};
        return 0;
    }
    if (does != PE_RE2_IDLE_WALKS) {
        stops(s, k, e->slot);
        return 0;
    }
    walks(s, host, room, e, k);
    return 1;
}
