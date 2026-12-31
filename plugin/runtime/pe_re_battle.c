#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_enemy.h"
#include "pe_re_mount.h"
#include "pe_re_battle.h"
#include "pe_re_finesse.h"
#include "pe_re_tuning.h"
#include "pe_re_game_pack.h"

const PeReBattleRules *pe_re_battle_lookup(const PeReBattleRules *const *providers, size_t count, const char *game) {
    const PeReBattleRules *found = NULL;
    if (!game || !providers) return NULL;
    for (size_t i = 0; i < count; ++i) {
        const PeReBattleRules *p = providers[i];
        if (!p || !p->game || strcmp(game, p->game)) continue;
        if (found || !p->combatant || !p->encounter_radius || p->max_foes < 1 ||
            p->max_foes > PE_RE_ENEMIES_MAX || !isfinite(p->alert_radius) || p->alert_radius < 0 ||
            !isfinite(p->hearing_radius) || p->hearing_radius < 0 ||
            !isfinite(p->pursuit_radius) || p->pursuit_radius < 0) return NULL;
        found = p;
    }
    return found;
}

/* A foe the source keeps on the lead's body (its mount hints name the lead's kind, as RE2's G arms
 * on G's last form) fights with the lead wherever its own placement stands: the battle seats it. */
static int rides_on_lead(const PeReBattleRules *rules, const PeReBossFight *fight, const PeReEnemyPlacement *foe) {
    return pe_re_mount_seat(rules->game, foe->kind, foe->behaviour, foe->slot, fight->lead.kind,
                                   fight->lead.slot) >= 0;
}

static int joins_boss(const PeReBattleRules *rules, const PeReSession *s, const PeReBossFight *fight,
                      const PeReEnemyPlacement *foe) {
    return rides_on_lead(rules, fight, foe) || (rules->joins_boss && rules->joins_boss(s, fight, foe));
}

const PeReBattleRules *pe_re_battle_rules(const char *game) {
    const PeReGamePack *pack = pe_re_game_pack(game);
    const PeReBattleRules *const providers[] = {pack ? pack->battle : NULL};
    return pe_re_battle_lookup(providers, 1, game);   /* still checks the pack's table is usable */
}

unsigned pe_re_battle_boss_rules(const char *game) {
    const PeReBattleRules *rules = game ? pe_re_battle_rules(game) : NULL;
    return rules ? rules->boss_rules : 0;
}

static double distance_squared(double x, double z, double tx, double tz) {
    const double dx = x - tx, dz = z - tz;
    return dx * dx + dz * dz;
}

static int same_room(const PeReBattle *battle, const PeReSession *s) {
    return s->game && battle->rules && !strcmp(s->game->game, battle->rules->game) &&
           battle->stage == s->stage && battle->room == s->room;
}

static int16_t room_coord(double value) {
    return (int16_t)lround(fmin(INT16_MAX, fmax(INT16_MIN, value)));
}

static void join(PeReBattle *battle, const PeReEnemyPlacement *enemy, int visible) {
    battle->foe[enemy->slot] = (PeReBattleFoe){
        .slot = enemy->slot, .state = PE_RE_BATTLE_FOE_JOINED,
        .x = enemy->x, .z = enemy->z, .visible = visible,
    };
    ++battle->joined;
}

static void join_initial(PeReBattle *battle, const PeReEnemyPlacement *enemy, int visible) {
    join(battle, enemy, visible);
    battle->initial_slots[battle->initial_count++] = enemy->slot;
}

void pe_re_battle_init(PeReBattle *battle) {
    *battle = (PeReBattle){.settings = {3.0, 4000.0, 1}};
}

void pe_re_battle_reset(PeReBattle *battle) {
    const PeReBattleSettings settings = battle->settings;
    *battle = (PeReBattle){.settings = settings};
}

static int approach(PeReBattle *b, const PeReEnemyPlacement *e, double distance2, double contact, int advance, int field) {
    const PeReFinesseRule *quiet = field ? b->quiet : NULL;
    const double radius = fmax(contact, pe_re_finesse_notice_reach(quiet, b->rules->alert_radius));
    unsigned *ticks = &b->alert[e->slot];
    if (distance2 > radius * radius || (b->reachable && !(b->rules->flies_over && b->rules->flies_over(e)) && !b->reachable(b->aya_x, b->aya_z, e->x, e->z))) {
        *ticks = 0;
        return 0;
    }
    unsigned delay = b->rules->alert_ticks;
    double hearing = b->rules->hearing_radius;
    if (b->rules->awareness) b->rules->awareness(e, &delay, &hearing);
    delay = pe_re_finesse_notice_ticks(quiet, delay);
    if (advance && *ticks < delay) ++*ticks;
    return distance2 <= contact * contact || *ticks >= delay;
}

/* Could it take her from where it stands? (its attack's own reach and turn; nobody reaches through a wall) */
static int catches(const PeReBattle *b, const PeReEnemyPlacement *e, double distance2, double contact) {
    int cone = 0;
    if (b->rules->aloft && b->rules->aloft(e)) return 0;
    const int reach = b->settings.caught_reach(e->kind, e->behaviour, &cone);
    const double near = reach > 0 ? reach : contact;
    if (distance2 > near * near ||
        (b->reachable && !(b->rules->flies_over && b->rules->flies_over(e)) && !b->reachable(b->aya_x, b->aya_z, e->x, e->z))) return 0;
    if (reach <= 0 || distance2 < 1) return 1;
    const int to_her = (int)lround(atan2(e->z - b->aya_z, b->aya_x - e->x) * (2048.0 / acos(-1.0))) & 4095;
    return abs(((to_her - e->dir + 2048) & 4095) - 2048) <= cone;
}

/* The crowd's turns to join (PeReCombatTuning.join_gap_ticks): is this one still to wait? */
static unsigned join_gap(const PeReBattle *b) { return pe_re_tuning_active(b->rules->game)->join_gap_ticks; }
static int waits_turn(const PeReBattle *b, const PeReEnemyPlacement *e) {
    return b->join_wait && b->joined && !b->boss_fight && b->rules->takes_turns && b->rules->takes_turns(e);
}

enum { WAITS_IN = 200 };           /* how far inside the alert radius one waiting its turn stops: near enough to be next */
enum { CALL_STANDS = 30 };                                  /* field ticks for the host to begin the fight */

void pe_re_battle_call(PeReBattle *b, const uint8_t *slots, int count) {
    if (!pe_re_battle_encounter_allowed(b)) return;
    b->called_count = 0;
    for (int i = 0; i < count && b->called_count < PE_RE_ENEMIES_MAX; ++i) {
        if (slots[i] >= PE_RE_ENEMIES_MAX) continue;
        b->called[b->called_count++] = slots[i];
        b->grace[slots[i]].frames = 0;                     /* its next escape still counts as a further one */
    }
    b->called_left = b->called_count ? CALL_STANDS : 0;
}

int pe_re_battle_called(const PeReBattle *b) { return b->called_left > 0 ? b->called_count : 0; }

uint32_t pe_re_battle_field(PeReBattle *b, const PeReSession *s, const PeReBattleRules *rules,
                            const PeReEnemyPlacement *enemies, int count, double x, double z, int floor) {
    b->may_strike = 0;
    if (!rules || !pe_re_battle_encounter_allowed(b)) return 0;
    if (!same_room(b, s) || b->floor != floor) {
        memset(b->alert, 0, sizeof b->alert);
        memset(b->investigating, 0, sizeof b->investigating);
        b->called_left = b->called_count = 0;
        if (!same_room(b, s)) {
            b->victory_left = 0;
            memset(b->grace, 0, sizeof b->grace);
            b->phase = PE_RE_BATTLE_IDLE;
            b->grace_frames = 0;
        }
    }
    b->rules = rules;
    b->stage = s->stage;
    b->room = s->room;
    b->floor = floor;
    b->aya_x = x;
    b->aya_z = z;
    b->field_ready = 0;
    const double contact = rules->encounter_radius(s);
    uint32_t present = 0, marks = 0;
    for (int i = 0; i < count; ++i) {
        const PeReEnemyPlacement *e = &enemies[i];
        const unsigned k = e->slot;
        if (k >= PE_RE_ENEMIES_MAX || e->floor != floor || !rules->combatant(s, e) ||
            (present & (1u << k))) continue;
        present |= 1u << k;
        if (b->field_generation[k] != s->run.em_generation[k] ||
            b->field_kind[k] != e->kind || b->field_flag[k] != e->killed_flag) {
            b->field_generation[k] = s->run.em_generation[k];
            b->grace[k] = (PeReBattleGrace){0};
            b->field_kind[k] = e->kind;
            b->field_flag[k] = e->killed_flag;
            b->alert[k] = b->investigating[k] = 0;
        }
        if (b->grace[k].frames) { b->alert[k] = 0; continue; }
        const double away2 = distance_squared(x, z, e->x, e->z);
        const int near = approach(b, e, away2, contact, 1, 1);
        if (b->victory_left <= 1) b->may_strike |= 1u << k;
        /* one that strikes in the room has to land its blow; one that never comes to her starts by nearness in every style */
        const int caught = !b->settings.caught_reach || b->waits >> k & 1 ? near : b->struck >> k & 1 || (!(b->strikers >> k & 1) && catches(b, e, away2, contact));
        if (caught) b->field_ready |= 1u << k;
        if (b->alert[k] || b->investigating[k]) marks |= 1u << k;
    }
    for (unsigned k = 0; k < PE_RE_ENEMIES_MAX; ++k)
        if (!(present & (1u << k))) b->alert[k] = b->investigating[k] = 0;
    /* Count only controllable field ticks. A scripted fight uses its own
     * trigger. Keep the warning visible while giving the player time to move. */
    if (b->victory_left) {
        --b->victory_left;
        b->field_ready = 0;
    }
    if (b->called_left) {                                  /* the player's own call waits for neither */
        --b->called_left;
        uint32_t called = 0;
        for (int i = 0; i < b->called_count; ++i) called |= 1u << b->called[i];
        if (called & present) b->field_ready = called & present;
    }
    return marks;
}

/* Rebuild the small queue by distance to the player. A camera cut cannot
 * recruit a foe, and a stale queue entry cannot bypass grace or a wall. */
static void queue_nearby(PeReBattle *b, const PeReSession *s, const PeReEnemyPlacement *const *by_slot,
                         int advance) {
    const double contact = b->rules->encounter_radius(s);
    double distances[PE_RE_ENEMIES_MAX];
    b->waiting_count = 0;
    for (int slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) {
        PeReBattleFoe *f = &b->foe[slot];
        const PeReEnemyPlacement *e = by_slot[slot];
        if (f->state == PE_RE_BATTLE_FOE_QUEUED) f->state = PE_RE_BATTLE_FOE_NONE;
        if (!e || f->state != PE_RE_BATTLE_FOE_NONE || b->grace[slot].frames) {
            b->alert[slot] = 0;
            continue;
        }
        const double d = distance_squared(e->x, e->z, b->aya_x, b->aya_z);
        if (!b->boss_fight && !approach(b, e, d, contact, advance, 0)) continue;
        *f = (PeReBattleFoe){.slot = (uint8_t)slot, .state = PE_RE_BATTLE_FOE_QUEUED,
                            .x = e->x, .z = e->z, .visible = f->visible};
        int i = b->waiting_count++;
        while (i && distances[i - 1] > d) {
            distances[i] = distances[i - 1];
            b->waiting[i] = b->waiting[i - 1];
            --i;
        }
        distances[i] = d;
        b->waiting[i] = (uint8_t)slot;
    }
}

int pe_re_battle_begin(PeReBattle *battle, PeReSession *s, const PeReBattleRules *rules,
                       const PeReEnemyPlacement *lead, int (*in_view)(const PeReEnemyPlacement *)) {
    if (!rules || !rules->combatant || !rules->encounter_radius || !s->game || strcmp(s->game->game, rules->game) ||
        !lead || lead->slot >= PE_RE_ENEMIES_MAX || lead->floor != s->floor ||
        !pe_re_battle_encounter_allowed_for(battle, s, lead->slot) ||
        rules->max_foes < 1 || rules->max_foes > PE_RE_ENEMIES_MAX)
        return -1;
    PeReBossFight bf = {0};
    const int is_boss = rules->boss && rules->boss(s, &bf) && bf.lead.slot == lead->slot;
    if (!is_boss && !rules->combatant(s, lead)) return -1;

    const int retain_grace = same_room(battle, s);
    if (!retain_grace) {
        memset(battle->grace, 0, sizeof battle->grace);
        battle->grace_frames = 0;
    }
    battle->victory_left = 0;
    battle->pending_actors = 0;                            /* no hand-off of another fight's carries over */
    battle->phase = PE_RE_BATTLE_STARTING;
    battle->rules = rules;
    battle->stage = s->stage, battle->room = s->room, battle->floor = s->floor;
    battle->aya_x = s->x, battle->aya_z = s->z, battle->camera = s->camera;
    battle->joined = battle->initial_count = battle->waiting_count = 0;
    battle->boss_fight = is_boss;
    battle->adding = 0;
    battle->join_wait = join_gap(battle);
    battle->boss = bf;
    battle->sound_pending = 0;
    if (!retain_grace || is_boss) {
        memset(battle->investigating, 0, sizeof battle->investigating);
        memset(battle->alert, 0, sizeof battle->alert);
    }
    battle->field_ready = 0;
    memset(battle->foe, 0, sizeof battle->foe);
    int called = 0;                                        /* this fight is the one the player called for */
    for (int i = 0; i < pe_re_battle_called(battle); ++i) called |= battle->called[i] == lead->slot;
    battle->called_left = 0;
    battle->closed = called && battle->settings.called_only && !is_boss;
    join_initial(battle, lead, in_view && in_view(lead) == 1);
    if (is_boss) {
        PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
        const int count = pe_re_session_enemies(s, enemies, PE_RE_ENEMIES_MAX);
        for (int i = 0; i < count && battle->joined < rules->max_foes; ++i) {
            const PeReEnemyPlacement *enemy = &enemies[i];
            if (enemy->slot >= PE_RE_ENEMIES_MAX || enemy->slot == lead->slot ||
                battle->foe[enemy->slot].state != PE_RE_BATTLE_FOE_NONE ||
                !joins_boss(rules, s, &bf, enemy))
                continue;
            join_initial(battle, enemy, in_view ? in_view(enemy) == 1 : 1);
        }
        return 0;
    }


    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int count = pe_re_session_enemies(s, enemies, PE_RE_ENEMIES_MAX);
    const PeReEnemyPlacement *by_slot[PE_RE_ENEMIES_MAX] = {0};
    for (int i = 0; i < count; ++i) {
        const PeReEnemyPlacement *enemy = &enemies[i];
        if (enemy->slot >= PE_RE_ENEMIES_MAX || enemy->slot == lead->slot || by_slot[enemy->slot] ||
            enemy->floor != battle->floor || !rules->combatant(s, enemy)) continue;
        by_slot[enemy->slot] = enemy;
        battle->foe[enemy->slot].visible = in_view && in_view(enemy) == 1;
    }
    for (int i = 0; called && i < battle->called_count && battle->joined < rules->max_foes; ++i) {
        const uint8_t slot = battle->called[i];
        if (by_slot[slot] && battle->foe[slot].state == PE_RE_BATTLE_FOE_NONE)
            join_initial(battle, by_slot[slot], battle->foe[slot].visible);
    }
    if (battle->closed) return 0;
    queue_nearby(battle, s, by_slot, 0);
    int taken = 0;
    while (taken < battle->waiting_count && battle->joined < rules->max_foes) {
        const uint8_t slot = battle->waiting[taken++];
        join_initial(battle, by_slot[slot], battle->foe[slot].visible);
    }
    battle->waiting_count -= taken;
    memmove(battle->waiting, battle->waiting + taken, (size_t)battle->waiting_count);
    return 0;
}

static void save_foe_position(PeReSession *s, const PeReBattleFoe *foe) {
    int16_t *work = s->run.works[2 + foe->slot];
    if (!work[0] || s->run.em_dead[foe->slot]) return;
    work[PE_RE_MEMBER_POS_X] = room_coord(foe->x);
    work[PE_RE_MEMBER_POS_Z] = room_coord(foe->z);
    if (!foe->stands.known) return;
    work[PE_RE_MEMBER_POS_Y] = foe->stands.y, work[PE_RE_MEMBER_CDIR_Y] = foe->stands.dir;
    work[PE_RE_MEMBER_TYPE] = (int16_t)foe->stands.type;
    if (foe->slot < 16) s->run.em_climbs[foe->slot] = (uint8_t)foe->stands.goes_on;
}

static void update_grace(PeReBattle *battle, const PeReEnemyPlacement *enemies, int count,
                         double x, double z) {
    battle->grace_frames = 0;
    for (unsigned slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) {
        PeReBattleGrace *grace = &battle->grace[slot];
        if (!grace->frames) continue;
        int i = 0;
        while (i < count && enemies[i].slot != slot) ++i;
        if (i == count || distance_squared(x, z, enemies[i].x, enemies[i].z) >= grace->distance * grace->distance)
            grace->frames = 0;
        else
            --grace->frames;
        if (grace->frames > battle->grace_frames) battle->grace_frames = grace->frames;
    }
}

int pe_re_battle_handoff(PeReBattle *b, uint8_t slot, int ready) {
    if (slot >= PE_RE_ENEMIES_MAX || b->foe[slot].state != PE_RE_BATTLE_FOE_JOINED ||
        (b->phase != PE_RE_BATTLE_STARTING && b->phase != PE_RE_BATTLE_RUNNING)) return 0;
    const uint32_t bit = 1u << slot;
    if (ready) {
        if (!(b->pending_actors & bit)) return 0;
        b->pending_actors &= ~bit;
    } else {
        if (b->pending_actors & bit) return 0;
        b->pending_actors |= bit;
    }
    return 1;
}

int pe_re_battle_reject(PeReBattle *b, uint8_t slot) {
    if ((b->phase != PE_RE_BATTLE_STARTING && b->phase != PE_RE_BATTLE_RUNNING) ||
        slot >= PE_RE_ENEMIES_MAX || b->foe[slot].state != PE_RE_BATTLE_FOE_JOINED) return 0;
    b->pending_actors &= ~(1u << slot);
    b->foe[slot].state = PE_RE_BATTLE_FOE_LEFT;
    b->alert[slot] = b->investigating[slot] = 0;
    --b->joined;
    return 1;
}

void pe_re_battle_noise(PeReBattle *b, double x, double z) {
    if ((b->phase != PE_RE_BATTLE_RUNNING && b->phase != PE_RE_BATTLE_STARTING) ||
        b->boss_fight || !b->rules || !b->rules->investigate_ticks || b->rules->hearing_radius <= 0 ||
        !isfinite(x) || !isfinite(z)) return;
    b->sound_x = x;
    b->sound_z = z;
    b->sound_pending = 1;
}

static void chase_unjoined(PeReBattle *battle, PeReSession *s, PeReEnemyPlacement *enemies, int count) {
    /* Two bounded batches. Distant listeners go to the last shot, never to
     * the player's new position. A sound alone cannot grant an attack. */
    PeReEnemyPlacement moving[2][PE_RE_ENEMIES_MAX];
    int index[2][PE_RE_ENEMIES_MAX], n[2] = {0};
    const double alert = battle->rules->alert_radius;
    const double limit = battle->rules->pursuit_radius, pursuit = limit > 0 ? fmax(alert, limit) : 0;
    const int pace = battle->settings.outside_pace;
    if (battle->sound_pending) memset(battle->investigating, 0, sizeof battle->investigating);
    for (int i = 0; i < count; ++i) {
        const PeReEnemyPlacement *e = &enemies[i];
        if (e->slot >= PE_RE_ENEMIES_MAX || e->floor != battle->floor) continue;
        const PeReBattleFoeState state = battle->foe[e->slot].state;
        if ((state != PE_RE_BATTLE_FOE_NONE && state != PE_RE_BATTLE_FOE_QUEUED) ||
            !battle->rules->pursues(s, e) || !battle->rules->combatant(s, e)) continue;
        unsigned *ticks = &battle->investigating[e->slot];
        double hearing = battle->rules->hearing_radius *
            pe_re_tuning_hearing_scale(pe_re_tuning_active(battle->rules->game), battle->stage);
        unsigned delay = battle->rules->alert_ticks;
        if (battle->sound_pending && battle->rules->awareness) battle->rules->awareness(e, &delay, &hearing);
        if (battle->sound_pending && hearing > 0 && distance_squared(e->x, e->z, battle->sound_x, battle->sound_z) <= hearing * hearing) {
            *ticks = battle->rules->investigate_ticks;
            battle->field_generation[e->slot] = s->run.em_generation[e->slot];
            battle->field_kind[e->slot] = e->kind;
            battle->field_flag[e->slot] = e->killed_flag;
            if (battle->rules->heard) battle->rules->heard(s, e);
        }
        const int distant = !battle->boss_fight && alert > 0 &&
            distance_squared(e->x, e->z, battle->aya_x, battle->aya_z) > alert * alert;
        const int heard_only = distant && *ticks;
        if (distant && !heard_only && pursuit > 0 &&
            distance_squared(e->x, e->z, battle->aya_x, battle->aya_z) > pursuit * pursuit) continue;
        if (*ticks) --*ticks;
        if (waits_turn(battle, e) &&
            distance_squared(e->x, e->z, battle->aya_x, battle->aya_z) <= (alert - WAITS_IN) * (alert - WAITS_IN)) continue;
        moving[heard_only][n[heard_only]] = *e;
        index[heard_only][n[heard_only]++] = i;
    }
    battle->sound_pending = 0;
    if (pace <= -100) return;
    s->chase_pace = pace;
    for (int k = 0; k < 2; ++k) {
        if (!n[k]) continue;
        battle->rules->chase_step(s, moving[k], n[k], k ? battle->sound_x : battle->aya_x,
                                  k ? battle->sound_z : battle->aya_z, battle->floor);
        for (int i = 0; i < n[k]; ++i) enemies[index[k][i]] = moving[k][i];
    }
    s->chase_pace = 0;
}

int pe_re_battle_spare(const PeReBattle *b) {
    return b->phase == PE_RE_BATTLE_RUNNING && !b->boss_fight && b->joined < b->rules->max_foes ? b->rules->max_foes - b->joined : 0;
}

int pe_re_battle_outside(const PeReBattle *b, uint8_t slot) {
    return slot < PE_RE_ENEMIES_MAX && (b->foe[slot].state == PE_RE_BATTLE_FOE_NONE || b->foe[slot].state == PE_RE_BATTLE_FOE_QUEUED);
}

void pe_re_battle_add(PeReBattle *b, const uint8_t *slots, int count) {
    int spare = pe_re_battle_spare(b) - __builtin_popcount(b->adding);
    for (int i = 0; i < count && spare > 0; ++i) {
        if (!pe_re_battle_outside(b, slots[i]) || b->adding & 1u << slots[i]) continue;
        b->adding |= 1u << slots[i];
        --spare;
    }
}

/* Those she brings in herself, ahead of the ones that come by themselves */
static int join_added(PeReBattle *b, const PeReEnemyPlacement *const *by_slot, PeReBattleEvent *ev, int max) {
    int emitted = 0;
    for (uint8_t slot = 0; b->adding && slot < PE_RE_ENEMIES_MAX; ++slot) {
        if (!(b->adding & 1u << slot) || emitted >= max) continue;
        b->adding &= ~(1u << slot);
        if (!by_slot[slot] || !pe_re_battle_outside(b, slot) || !pe_re_battle_spare(b)) continue;   /* gone since */
        int left = 0;
        for (int i = 0; i < b->waiting_count; ++i)
            if (b->waiting[i] != slot) b->waiting[left++] = b->waiting[i];
        b->waiting_count = left;
        b->grace[slot].frames = 0;
        join(b, by_slot[slot], b->foe[slot].visible);
        if (b->rules->takes_turns && b->rules->takes_turns(by_slot[slot])) b->join_wait = join_gap(b);
        ev[emitted++] = (PeReBattleEvent){.kind = PE_RE_BATTLE_EV_JOIN, .slot = slot};
    }
    return emitted;
}

int pe_re_battle_step(PeReBattle *battle, PeReSession *s, double x, double z, int time_runs,
                      int (*in_view)(const PeReEnemyPlacement *), PeReBattleEvent *ev, int max) {
    if (!same_room(battle, s)) {
        if (battle->phase == PE_RE_BATTLE_IDLE || battle->phase == PE_RE_BATTLE_GRACE) {
            memset(battle->grace, 0, sizeof battle->grace);
            battle->grace_frames = 0;
            battle->phase = PE_RE_BATTLE_IDLE;
        }
        return 0;
    }
    if (battle->phase == PE_RE_BATTLE_IDLE || battle->phase == PE_RE_BATTLE_ENDING) return 0;

    battle->aya_x = x, battle->aya_z = z;
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int count = pe_re_session_enemies(s, enemies, PE_RE_ENEMIES_MAX);
    if (time_runs || battle->phase == PE_RE_BATTLE_GRACE) update_grace(battle, enemies, count, x, z);
    if (battle->phase == PE_RE_BATTLE_GRACE) {
        if (!battle->grace_frames) battle->phase = PE_RE_BATTLE_IDLE;
        return 0;
    }
    battle->phase = PE_RE_BATTLE_RUNNING;
    if (!ev) max = 0;
    if (battle->closed) battle->sound_pending = 0;
    else if (time_runs && battle->rules->pursues && battle->rules->chase_step)
        chase_unjoined(battle, s, enemies, count);

    const PeReEnemyPlacement *by_slot[PE_RE_ENEMIES_MAX] = {0};
    for (int slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) battle->foe[slot].visible = 0;
    for (int i = 0; i < count; ++i) {
        PeReEnemyPlacement *enemy = &enemies[i];
        if (enemy->slot >= PE_RE_ENEMIES_MAX || enemy->floor != battle->floor || by_slot[enemy->slot]) continue;
        PeReBattleFoe *foe = &battle->foe[enemy->slot];
        if (foe->state == PE_RE_BATTLE_FOE_DEAD) continue;
        if (foe->state == PE_RE_BATTLE_FOE_JOINED) {
            enemy->x = room_coord(foe->x);
            enemy->z = room_coord(foe->z);
        } else if (battle->boss_fight) {
            if (!joins_boss(battle->rules, s, &battle->boss, enemy)) continue;
        } else if (!battle->rules->combatant(s, enemy)) {
            continue;
        }
        foe->visible = battle->boss_fight ? 1 : (in_view && in_view(enemy) == 1);
        by_slot[enemy->slot] = enemy;
    }
    if (!time_runs) return 0;
    int emitted = join_added(battle, by_slot, ev, max);
    if (!battle->closed) queue_nearby(battle, s, by_slot, 1);
    if (battle->join_wait) --battle->join_wait;
    int left = 0;
    for (int i = 0; i < battle->waiting_count; ++i) {
        const uint8_t slot = battle->waiting[i];
        if (emitted >= max || battle->joined >= battle->rules->max_foes || waits_turn(battle, by_slot[slot])) {
            battle->waiting[left++] = slot;
            continue;
        }
        join(battle, by_slot[slot], battle->foe[slot].visible);
        if (battle->rules->takes_turns && battle->rules->takes_turns(by_slot[slot])) battle->join_wait = join_gap(battle);
        ev[emitted++] = (PeReBattleEvent){.kind = PE_RE_BATTLE_EV_JOIN, .slot = slot};
    }
    battle->waiting_count = left;
    if (!battle->joined && emitted < max) {
        battle->phase = PE_RE_BATTLE_ENDING;
        ev[emitted++] = (PeReBattleEvent){.kind = PE_RE_BATTLE_EV_END};
    }
    return emitted;
}

void pe_re_battle_foe_moved(PeReBattle *battle, uint8_t slot, double x, double z) {
    if (slot >= PE_RE_ENEMIES_MAX || battle->foe[slot].state != PE_RE_BATTLE_FOE_JOINED) return;
    if (isfinite(x) && isfinite(z)) battle->foe[slot].x = x, battle->foe[slot].z = z;
}

void pe_re_battle_foe_stands(PeReBattle *battle, uint8_t slot, int y, int dir, unsigned type, int goes_on) {
    if (slot >= PE_RE_ENEMIES_MAX || battle->foe[slot].state != PE_RE_BATTLE_FOE_JOINED) return;
    PeReBattleFoe *foe = &battle->foe[slot];
    foe->stands.known = 1, foe->stands.goes_on = goes_on != 0;
    foe->stands.y = room_coord(y), foe->stands.dir = (int16_t)(dir & 4095), foe->stands.type = (uint16_t)type;
}

int pe_re_battle_foe_died(PeReBattle *battle, uint8_t slot) {
    if (slot >= PE_RE_ENEMIES_MAX || battle->foe[slot].state != PE_RE_BATTLE_FOE_JOINED) return 0;
    if (battle->pending_actors & (1u << slot)) return 0;
    battle->foe[slot].state = PE_RE_BATTLE_FOE_DEAD;
    battle->grace[slot] = (PeReBattleGrace){0};
    --battle->joined;
    return 1;
}

int pe_re_battle_leaves_body(const PeReBattle *battle, PeReSession *s, uint8_t slot) {
    if (slot >= PE_RE_ENEMIES_MAX || battle->foe[slot].state != PE_RE_BATTLE_FOE_DEAD || !same_room(battle, s) ||
        !battle->rules->body_stays || !battle->rules->body_stays(s, slot)) return 0;
    save_foe_position(s, &battle->foe[slot]);
    return 1;
}

void pe_re_battle_end(PeReBattle *battle, PeReSession *s, int escaped) {
    if (pe_re_battle_encounter_allowed(battle)) return;
    if (escaped && same_room(battle, s)) {
        for (unsigned slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) {
            const PeReBattleFoe *foe = &battle->foe[slot];
            /* One that only waited its turn to join is of this fight too: she got away from it as well. */
            const int waited = foe->state == PE_RE_BATTLE_FOE_QUEUED && battle->join_wait;
            if ((foe->state != PE_RE_BATTLE_FOE_JOINED && !waited) || (battle->pending_actors & (1u << slot))) continue;
            if (!waited) save_foe_position(s, foe);
            battle->field_generation[slot] = s->run.em_generation[slot];
            PeReBattleGrace *grace = &battle->grace[slot];
            const double seconds = battle->settings.seconds, distance = battle->settings.distance;
            const int shifts = battle->settings.halve_on_repeat ? (int)grace->escapes : 0;
            if (grace->escapes < 1024) ++grace->escapes;
            const double frames = ldexp(seconds, -shifts) * 60.0;
            grace->distance = isfinite(distance) && distance > 0 ? ldexp(distance, -shifts) : 0;
            grace->frames = isfinite(seconds) && seconds > 0 && grace->distance > 0 ?
                            (int)fmin(INT_MAX, ceil(frames)) : 0;
        }
        s->x = battle->aya_x, s->z = battle->aya_z;
    }
    battle->grace_frames = 0;
    for (int i = 0; i < PE_RE_ENEMIES_MAX; ++i)
        if (battle->grace[i].frames > battle->grace_frames) battle->grace_frames = battle->grace[i].frames;
    battle->pending_actors = 0;
    battle->phase = battle->grace_frames ? PE_RE_BATTLE_GRACE : PE_RE_BATTLE_IDLE;
    battle->joined = battle->initial_count = battle->waiting_count = 0;
    battle->sound_pending = 0;
    memset(battle->alert, 0, sizeof battle->alert);
    if (!escaped && same_room(battle, s) && !battle->joined) {
        for (int k = 0; k < PE_RE_ENEMIES_MAX; ++k)
            if (battle->foe[k].state == PE_RE_BATTLE_FOE_DEAD)
                battle->victory_left = battle->rules->victory_ticks;
    }
    /* A living listener can finish investigating after victory. */
    for (int k = 0; k < PE_RE_ENEMIES_MAX; ++k)
        if (escaped || battle->boss_fight || battle->foe[k].state == PE_RE_BATTLE_FOE_DEAD ||
            battle->foe[k].state == PE_RE_BATTLE_FOE_JOINED) battle->investigating[k] = 0;
    memset(battle->foe, 0, sizeof battle->foe);
}

int pe_re_battle_encounter_allowed(const PeReBattle *battle) {
    return battle->phase == PE_RE_BATTLE_IDLE || battle->phase == PE_RE_BATTLE_GRACE;
}

int pe_re_battle_encounter_allowed_for(const PeReBattle *battle, const PeReSession *s, uint8_t slot) {
    return slot < PE_RE_ENEMIES_MAX && pe_re_battle_encounter_allowed(battle) &&
           (!same_room(battle, s) || !battle->grace[slot].frames);
}

int pe_re_battle_target_order(const PeReBattle *battle, uint8_t *slots, int max) {
    if (!slots) return 0;
    int count = 0;
    unsigned selected = 0;
    while (count < max) {
        const PeReBattleFoe *best = NULL;
        double nearest = 0;
        for (unsigned slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) {
            const PeReBattleFoe *foe = &battle->foe[slot];
            if (((selected | battle->pending_actors) & (1u << slot)) || foe->state != PE_RE_BATTLE_FOE_JOINED) continue;
            const double distance = distance_squared(foe->x, foe->z, battle->aya_x, battle->aya_z);
            if (!best || foe->visible > best->visible || (foe->visible == best->visible && distance < nearest))
                best = foe, nearest = distance;
        }
        if (!best) break;
        slots[count++] = best->slot;
        selected |= 1u << best->slot;
    }
    return count;
}

static int valid_bounds(PeReBattleBounds bounds) {
    return isfinite(bounds.min.x) && isfinite(bounds.min.z) &&
           isfinite(bounds.max.x) && isfinite(bounds.max.z) &&
           bounds.min.x <= bounds.max.x && bounds.min.z <= bounds.max.z;
}

double pe_re_battle_room_scale(double person_height, double player_height, int size_percent, int in_battle) {
    if (!isfinite(person_height) || !isfinite(player_height) || person_height <= 0 || player_height <= 0) return 0;
    const int size = in_battle || size_percent <= 0 ? 100 : size_percent;
    const double k = person_height / player_height * 100.0 / size;
    return k < 1 ? 1 : k > 40 ? 40 : k;
}

int pe_re_battle_anchor(PeReBattleBounds room, PeReBattleBounds host, PeReBattleBounds zones,
                        double scale, double clearance, PeReBattlePoint *out) {
    if (!valid_bounds(room) || !valid_bounds(host) || !valid_bounds(zones) ||
        !isfinite(scale) || scale <= 0 || !isfinite(clearance) || clearance < 0 || !out)
        return 0;

    const PeReBattleBounds available = {
        {host.min.x - room.min.x / scale, host.min.z - room.min.z / scale},
        {host.max.x - room.max.x / scale, host.max.z - room.max.z / scale},
    };
    const double left = zones.min.x - clearance - room.max.x / scale;
    const double right = zones.max.x + clearance - room.min.x / scale;
    const double above = zones.min.z - clearance - room.max.z / scale;
    const double below = zones.max.z + clearance - room.min.z / scale;
    const PeReBattleBounds sides[] = {
        {available.min, {fmin(available.max.x, left), available.max.z}},
        {{fmax(available.min.x, right), available.min.z}, available.max},
        {available.min, {available.max.x, fmin(available.max.z, above)}},
        {{available.min.x, fmax(available.min.z, below)}, available.max},
    };
    for (unsigned i = 0; i < sizeof sides / sizeof *sides; ++i) {
        if (!valid_bounds(sides[i])) continue;
        out->x = fmax(sides[i].min.x, fmin(0, sides[i].max.x));
        out->z = fmax(sides[i].min.z, fmin(0, sides[i].max.z));
        return 1;
    }
    return 0;
}

PeReBattlePoint pe_re_battle_to_host(PeReBattlePoint room, PeReBattlePoint origin,
                                    PeReBattlePoint anchor, double scale) {
    return (PeReBattlePoint){anchor.x + (room.x - origin.x) / scale, anchor.z + (room.z - origin.z) / scale};
}

PeReBattlePoint pe_re_battle_to_room(PeReBattlePoint host, PeReBattlePoint origin,
                                    PeReBattlePoint anchor, double scale) {
    return (PeReBattlePoint){origin.x + (host.x - anchor.x) * scale, origin.z + (host.z - anchor.z) * scale};
}
