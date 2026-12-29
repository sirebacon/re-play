/* The fight the player calls for herself (pe_re_battle_call.h). */
#include <math.h>

#include "pe_re_battle_call.h"
#include "pe_re_walls.h"

PeReCallWish pe_re_call_step(PeReCall *c, int down, int free, int blanks) {
    if (!free) {                                           /* a press that began elsewhere isn't for this */
        c->held = 0, c->spent = down != 0;
        return PE_RE_CALL_NONE;
    }
    if (!down) {
        const int tapped = c->held > 0 && !c->spent;
        *c = (PeReCall){0};
        return tapped ? PE_RE_CALL_NEAREST : PE_RE_CALL_NONE;
    }
    if (c->spent) return PE_RE_CALL_NONE;
    c->held += blanks > 0 ? blanks : 1;
    if (c->held < PE_RE_CALL_HOLD) return PE_RE_CALL_NONE;
    c->held = 0, c->spent = 1;
    return PE_RE_CALL_ALL;
}

int pe_re_call_shows(const PeReCall *c) { return !c->spent && c->held >= PE_RE_CALL_SHOW; }

int pe_re_call_picks(PeReCall *c) {
    if (c->spent || c->held < PE_RE_CALL_PICK) return 0;
    c->held = 0, c->spent = 1;
    return 1;
}

int pe_re_call_shot_clear(const PeRe2RoomCollision *room, unsigned att, double x, int y, double z, const PeReEnemyPlacement *e) {
    enum { CHEST = 1000 };
    const int from[3] = {(int)lround(x), y - CHEST, (int)lround(z)}, to[3] = {e->x, y - CHEST, e->z};
    return !room || !att || !pe_re_walls_between(room, from, to, att, 1);
}

/* `fight`: the one that is on, whose foes don't count; NULL when none is */
static int sighted(const PeReBattle *fight, const PeReSession *s, const PeReBattleRules *rules,
                   const PeReEnemyPlacement *enemies, int count, double x, double z, int floor,
                   const PeReCallSight *sight, uint8_t *slots, int max) {
    double distance[PE_RE_ENEMIES_MAX];
    uint32_t taken = 0;
    int n = 0;
    if (!rules || !rules->combatant || !sight || !sight->seen) return 0;
    if (max > PE_RE_ENEMIES_MAX) max = PE_RE_ENEMIES_MAX;
    for (int i = 0; i < count; i++) {
        const PeReEnemyPlacement *e = &enemies[i];
        if (e->slot >= PE_RE_ENEMIES_MAX || (taken & (1u << e->slot)) || e->floor != floor || !rules->combatant(s, e) ||
            (fight && !pe_re_battle_outside(fight, e->slot)) ||
            sight->seen(e) != 1 || (sight->shot_clear && !sight->shot_clear(x, z, e))) continue;
        taken |= 1u << e->slot;
        const double dx = e->x - x, dz = e->z - z, d = dx * dx + dz * dz;
        int at = n < max ? n++ : max;                      /* full: the farthest makes way */
        if (at == max && (!max || distance[max - 1] <= d)) continue;
        if (at == max) at--;
        while (at && distance[at - 1] > d) distance[at] = distance[at - 1], slots[at] = slots[at - 1], at--;
        distance[at] = d, slots[at] = e->slot;
    }
    return n;
}

int pe_re_battle_in_sight(const PeReBattle *b, const PeReSession *s, const PeReBattleRules *rules,
                          const PeReEnemyPlacement *enemies, int count, double x, double z, int floor,
                          const PeReCallSight *sight, uint8_t *slots, int max) {
    return pe_re_battle_encounter_allowed(b) ? sighted(NULL, s, rules, enemies, count, x, z, floor, sight, slots, max) : 0;
}

int pe_re_battle_addable(const PeReBattle *b, const PeReSession *s, const PeReEnemyPlacement *enemies, int count, double x, double z,
                         const PeReCallSight *sight, uint8_t *slots, int max) {
    if (b->phase != PE_RE_BATTLE_RUNNING || b->boss_fight) return 0;
    return sighted(b, s, b->rules, enemies, count, x, z, b->floor, sight, slots, max);
}

int pe_re_battle_callable(const PeReBattle *b, const PeReSession *s, const PeReBattleRules *rules,
                          const PeReEnemyPlacement *enemies, int count, double x, double z, int floor,
                          const PeReCallSight *sight, uint8_t *slots, int max) {
    if (rules && max > rules->max_foes) max = rules->max_foes;
    return pe_re_battle_in_sight(b, s, rules, enemies, count, x, z, floor, sight, slots, max);
}
