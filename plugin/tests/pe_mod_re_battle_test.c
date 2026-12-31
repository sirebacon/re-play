#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_battle_tally.h"
#include "pe_re_battle.h"
#include "pe_re_battle_call.h"
#include "pe_re_finesse.h"
#include "pe_re_aside.h"
#include "pe_re_game_pack.h"
#include "pe_re_battle_pick.h"
#include "pe_re_mount.h"
#include "pe_re_tuning.h"
#include "pe_re_assist.h"
#include "pe_re_melee.h"
#include "pe_re_shop.h"
#include "pe_re_level_bag.h"
#include "pe_re_owed.h"
#include "pe_re_wounds.h"
#include "pe_re_drops.h"
#include "pe_imp_enemy.h"
#include "pe_crowd.h"
#include "re_encounter_rooms.h"
#include "re_host.h"

const ReHost *re_host(void) { return NULL; }

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static void test_anchor(void) {
    const PeReBattleBounds host = {{-32768, -32768}, {32767, 32767}};
    const PeReBattleBounds zones = {{-4000, -4000}, {4000, 4000}};
    const PeReBattleBounds room = {{-32000, -8000}, {32000, 8000}};
    PeReBattlePoint anchor;
    CHECK(pe_re_battle_anchor(room, host, zones, 2.865, 8000, &anchor));
    CHECK(anchor.x - 32000 / 2.865 >= host.min.x);
    CHECK(anchor.x + 32000 / 2.865 <= host.max.x);
    CHECK(anchor.z - 8000 / 2.865 >= host.min.z);
    CHECK(anchor.z + 8000 / 2.865 <= zones.min.z - 8000);
    CHECK(!pe_re_battle_anchor(room, host, host, 2.865, 8000, &anchor));
    CHECK(!pe_re_battle_anchor(room, host, zones, 0.5, 8000, &anchor));

    const PeReBattleBounds strip = {{-32768, -4000}, {32767, 4000}};
    CHECK(pe_re_battle_anchor(room, host, strip, 2.865, 8000, &anchor));
    CHECK(anchor.z + 8000 / 2.865 <= strip.min.z - 8000);
}

static void test_round_trip(void) {
    const double scales[] = {2.865, 5.73, 11.46};
    const PeReBattlePoint origin = {-23000, 19000}, anchor = {-18000, 100};
    const PeReBattlePoint room = {31000, -27000};
    for (unsigned i = 0; i < sizeof scales / sizeof *scales; ++i) {
        PeReBattlePoint host = pe_re_battle_to_host(room, origin, anchor, scales[i]);
        host.x = round(host.x * 65536) / 65536;
        host.z = round(host.z * 65536) / 65536;
        const PeReBattlePoint back = pe_re_battle_to_room(host, origin, anchor, scales[i]);
        CHECK(hypot(back.x - room.x, back.z - room.z) < 1);
    }
}

/* T1-4 (S5/D16): battles use size 100's scale, so a foe's distance from Aya in host units, and
 * so every weapon's reach, is the same whatever her size; only the field follows the setting. */
static void test_battle_scale(void) {
    const double person = 3037, aya = 600, k100 = person / aya;
    const int sizes[] = {50, 75, 100, 150, 200};
    const PeReBattlePoint origin = {19959, -370}, anchor = {-18000, 100}, foe = {19959 + 6000, -370 + 4500};
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        const double field = pe_re_battle_room_scale(person, aya, sizes[i], 0);
        const double battle = pe_re_battle_room_scale(person, aya, sizes[i], 1);
        CHECK(fabs(field - k100 * 100 / sizes[i]) < 1e-9);
        CHECK(fabs(battle - k100) < 1e-9);
        const PeReBattlePoint at = pe_re_battle_to_host(foe, origin, anchor, battle);
        CHECK(fabs(hypot(at.x - anchor.x, at.z - anchor.z) - 7500 / k100) < 1e-6);
    }
    CHECK(pe_re_battle_room_scale(person, aya, 0, 0) == pe_re_battle_room_scale(person, aya, 100, 0));
    CHECK(pe_re_battle_room_scale(person, aya, -5, 1) == pe_re_battle_room_scale(person, aya, 100, 1));
    CHECK(pe_re_battle_room_scale(person, 0, 100, 1) == 0 && pe_re_battle_room_scale(0, aya, 100, 0) == 0);
    CHECK(pe_re_battle_room_scale(person, NAN, 100, 1) == 0);
    CHECK(pe_re_battle_room_scale(person, aya, 1, 0) == 40);        /* clamped */
    CHECK(pe_re_battle_room_scale(person, person * 4, 100, 1) == 1);
}

static void test_re2_rules(void) {
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    CHECK(rules && rules->gives_birth_to(0x25) == 0x26 && rules->gives_birth_to(0x28) == 0x27 && !rules->gives_birth_to(0x10));
    CHECK(rules && rules->max_foes == 7 && rules->floor_height == 1800);
    const unsigned kinds[] = {0x10, 0x20, 0x22, 0x24};
    const unsigned delays[] = {36, 24, 30, 30};
    const double ranges[] = {4000, 4600, 5000, 5000};
    for (unsigned i = 0; i < 4; ++i) {
        PeReEnemyPlacement e = {.kind = kinds[i]};
        unsigned delay = rules->alert_ticks;
        double hearing = rules->hearing_radius;
        rules->awareness(&e, &delay, &hearing);
        CHECK(delay == delays[i] && fabs(hearing - ranges[i]) < 0.01);
    }
    CHECK(!pe_re_battle_rules("re1") && !pe_re_battle_rules("re3") && !pe_re_battle_rules(NULL));
    PeReSession s = {0};
    for (unsigned street = 0; street < 2; ++street) {
        s.room = street ? 0 : 4;
        CHECK(rules->encounter_radius(&s) == (street ? 1100 : 1400));
        for (unsigned kind = 0; kind <= UINT8_MAX; ++kind) {
            const uint16_t types[] = {0, 1, 3, 0x4000, 0x8000};
            for (unsigned i = 0; i < sizeof types / sizeof *types; ++i) {
                PeReEnemyPlacement foe = {.kind = (uint8_t)kind, .behaviour = types[i], .killed_flag = 1};
                for (int flagged = 0; flagged < 2; ++flagged) {
                    CHECK(rules->combatant(&s, &foe) == (kind != 0x2F && pe_re2_proximity_enemy(&foe, street)));
                    CHECK(rules->pursues(&s, &foe) ==
                          (pe_re2_ground_pursuit_kind(kind) && !pe_re2_scene_only_enemy(&foe)));
                    foe.killed_flag = 0xff;
                }
            }
        }
    }
}

static int in_view(const PeReEnemyPlacement *enemy) {
    if (enemy->slot == 9) return -1;
    return enemy->slot != 8;
}

static void test_begin(void) {
    enum { count = 14, record_size = 22 };
    const uint8_t slots[count] = {6, 4, 3, 10, 5, 2, 7, 1, 8, 9, 11, 12, 3, 13};
    const uint8_t kinds[count] = {0x10, 0x10, 0x10, 0x47, 0x1f, 0x10, 0x10, 0x10, 0x10, 0x10, 0x2d, 0x10, 0x10, 0x10};
    const uint8_t x[count] = {150, 50, 75, 98, 100, 99, 200, 240, 102, 103, 104, 105, 220, 250};
    uint8_t rdt[1 + count * record_size] = {0};
    PeReSession s = {.game = pe_re_game_named("re2"), .room = 4, .camera = 3, .x = 0};
    s.run.ran = 1;
    s.run.nenemy = count;
    for (int i = 0; i < count; ++i) {
        const unsigned at = 1 + i * record_size;
        s.run.enemy[i] = at;
        rdt[at + 2] = slots[i];
        rdt[at + 3] = kinds[i];
        rdt[at + 6] = slots[i] == 12 ? 1 : 0;
        rdt[at + 9] = slots[i];
        rdt[at + 10] = x[i];
    }
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 1, 0, 4);
    CHECK(builder);
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    s.logic = pe_imp_logic_finish(builder);
    CHECK(s.logic);

    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBattle battle = {0};
    const PeReEnemyPlacement lead = {.slot = 5, .kind = 0x1f, .killed_flag = 5, .x = 100};
    CHECK(pe_re_battle_begin(&battle, &s, NULL, &lead, in_view) == -1);
    CHECK(!pe_re_battle_begin(&battle, &s, rules, &lead, in_view));
    const uint8_t expected[] = {5, 4, 3, 2, 8, 9, 6};
    CHECK(battle.joined == 7 && battle.initial_count == 7 && battle.camera == 3);
    CHECK(!memcmp(battle.initial_slots, expected, sizeof expected));
    CHECK(battle.waiting_count == 3 && battle.waiting[0] == 7 && battle.waiting[2] == 13);
    uint8_t targets[7];
    CHECK(pe_re_battle_target_order(&battle, targets, 7) == 7);
    CHECK(targets[0] == 4 && targets[6] == 9);
    CHECK(!pe_re_battle_encounter_allowed(&battle));
    CHECK(pe_re_battle_begin(&battle, &s, rules, &lead, in_view) == -1);
    CHECK(!pe_re_battle_step(&battle, &s, 300, 400, 0, in_view, NULL, 0));
    CHECK(battle.phase == PE_RE_BATTLE_RUNNING && battle.aya_x == 300 && battle.aya_z == 400);
    pe_re_battle_foe_moved(&battle, 2, 4, 5);
    CHECK(battle.foe[2].x == 4 && battle.foe[2].z == 5);
    CHECK(pe_re_battle_foe_died(&battle, 2) == 1);   /* a kill counts once: it pays its BP once */
    CHECK(pe_re_battle_foe_died(&battle, 2) == 0);
    CHECK(battle.joined == 6 && battle.foe[2].state == PE_RE_BATTLE_FOE_DEAD);
    pe_re_battle_end(&battle, &s, 0);
    CHECK(pe_re_battle_encounter_allowed(&battle));
    CHECK(!pe_re_battle_begin(&battle, &s, rules, &lead, NULL));
    CHECK(battle.joined == 7);
    free(s.logic);
}

static unsigned view_mask;

static int view(const PeReEnemyPlacement *enemy) {
    return (view_mask & (1u << enemy->slot)) != 0;
}

static void battle_room(PeReSession *s) {
    enum { count = 5, record_size = 22 };
    uint8_t rdt[1 + count * record_size] = {0};
    *s = (PeReSession){.game = pe_re_game_named("re2"), .room = 4};
    s->run.ran = 1;
    s->run.nenemy = count;
    for (unsigned slot = 0; slot < count; ++slot) {
        const unsigned at = 1 + slot * record_size;
        s->run.enemy[slot] = at;
        rdt[at + 2] = (uint8_t)slot;
        rdt[at + 3] = 0x10;
        rdt[at + 9] = (uint8_t)slot;
        int16_t *work = s->run.works[2 + slot];
        work[0] = 1;
        work[PE_RE_MEMBER_ID] = 0x10;
        work[PE_RE_MEMBER_POS_X] = (int16_t)(10 + slot * 100);
        work[PE_RE_MEMBER_NFLOOR] = slot == 3 ? 1 : 0;
    }
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 1, 0, 4);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    s->logic = pe_imp_logic_finish(builder);
    CHECK(s->logic);
}

static PeReEnemyPlacement lead_at(uint8_t slot, int16_t x) {
    return (PeReEnemyPlacement){.slot = slot, .kind = 0x10, .killed_flag = slot, .x = x};
}

static double small_radius(const PeReSession *s) { (void)s; return 50; }

static int blocked_desk(double x, double z, double tx, double tz) {
    (void)x; (void)z; (void)tz;
    return tx != 550;
}

static void test_player_distance(void) {
    PeReSession s;
    battle_room(&s);
    s.run.works[2][PE_RE_MEMBER_POS_X] = 0;
    s.run.works[3][PE_RE_MEMBER_POS_X] = 550;
    s.run.works[4][PE_RE_MEMBER_POS_X] = 1100;
    s.run.works[5][PE_RE_MEMBER_NFLOOR] = 0;
    s.run.works[5][PE_RE_MEMBER_POS_X] = 1650;
    s.run.works[6][PE_RE_MEMBER_POS_X] = 2200;
    PeReBattle battle = {0};
    const PeReEnemyPlacement lead = lead_at(0, 0);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    view_mask = 0x1f;
    CHECK(!pe_re_battle_begin(&battle, &s, rules, &lead, view));
    const uint8_t expected[] = {0, 1, 2};
    CHECK(battle.initial_count == 3 && !battle.waiting_count);
    CHECK(!memcmp(battle.initial_slots, expected, sizeof expected));
    PeReBattleEvent ev[2];
    view_mask = 0;
    for (int tick = 0; tick < 35; ++tick)
        CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    CHECK(battle.alert[3] == 35);
    for (int tick = 0; tick < 100; ++tick)
        CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, ev, 2));
    CHECK(battle.alert[3] == 35);
    /* both have noticed her by now; they join in turn, the nearer first, and stopped time brings nobody's turn nearer */
    const int gap = pe_re_tuning_active("re2")->join_gap_ticks;
    for (int tick = 36; tick < gap; ++tick) CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1 && ev[0].slot == 3);
    for (int tick = 1; tick < gap; ++tick) CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1 && ev[0].slot == 4 && !battle.foe[4].visible);

    pe_re_battle_init(&battle);
    battle.reachable = blocked_desk;
    CHECK(!pe_re_battle_begin(&battle, &s, rules, &lead, view));
    CHECK(battle.joined == 2 && battle.foe[1].state == PE_RE_BATTLE_FOE_NONE);
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    CHECK(battle.alert[3] == 1 && !battle.alert[1]);
    CHECK(!pe_re_battle_step(&battle, &s, -2000, 0, 1, view, ev, 2));
    CHECK(!battle.alert[3]);
    {   /* one that flies over what stands in the way needs no path to her (RE2's moth) */
        PeReEnemyPlacement moth = lead, zombie = lead;
        moth.kind = 0x3A;
        CHECK(rules->flies_over && rules->flies_over(&moth) && !rules->flies_over(&zombie));
    }
    battle.reachable = NULL;
    battle.join_wait = 0;                                  /* its turn has come: only the way to her is asked about */
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1 && ev[0].slot == 1);

    PeReBattleRules small = *rules;
    small.game = "fixture";
    small.encounter_radius = small_radius;
    small.alert_radius = 0;
    const PeReBattleRules *providers[] = {rules, &small, &small};
    CHECK(pe_re_battle_lookup(providers, 2, "fixture") == &small);
    CHECK(!pe_re_battle_lookup(providers, 3, "fixture"));
    CHECK(!pe_re_battle_lookup(providers, 2, "unknown"));
    small.game = "re2"; /* exercise contact-only rules against the same room */
    pe_re_battle_init(&battle);
    CHECK(!pe_re_battle_begin(&battle, &s, &small, &lead, view));
    CHECK(battle.initial_count == 1);
    battle.join_wait = 0;
    CHECK(pe_re_battle_step(&battle, &s, 500, 0, 1, view, ev, 2) == 1 && ev[0].slot == 1);
    free(s.logic);
}

static int call_seen(const PeReEnemyPlacement *e) { return e->slot != 2; }
static int call_clear(double x, double z, const PeReEnemyPlacement *e) { (void)x, (void)z; return e->slot != 3; }

static void test_call_button(void) {
    PeReCall c = {0};
    for (int i = 0; i < 3; ++i) CHECK(pe_re_call_step(&c, 1, 1, 2) == PE_RE_CALL_NONE && !pe_re_call_shows(&c));
    CHECK(pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NEAREST);           /* let go early: a tap, once */
    CHECK(pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NONE);
    int at = 0, shown = 0;
    for (int blanks = 2; blanks <= 90; blanks += 2) {
        const PeReCallWish wish = pe_re_call_step(&c, 1, 1, 2);
        if (!at && !shown && pe_re_call_shows(&c)) shown = blanks;
        CHECK(wish == PE_RE_CALL_NONE || (wish == PE_RE_CALL_ALL && !at));   /* held: everyone, once a press */
        if (wish == PE_RE_CALL_ALL) at = blanks;
    }
    CHECK(shown == PE_RE_CALL_SHOW && at == PE_RE_CALL_HOLD && !pe_re_call_shows(&c));
    CHECK(pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NONE);              /* and letting go isn't a tap */
    pe_re_call_step(&c, 1, 0, 2);                                        /* pressed in a scene or a box: not for this */
    CHECK(pe_re_call_step(&c, 1, 1, 90) == PE_RE_CALL_NONE && pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NONE);
    pe_re_call_step(&c, 1, 1, 2);
    CHECK(pe_re_call_step(&c, 0, 0, 2) == PE_RE_CALL_NONE && pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NONE);
}

static const char *view_name(uint8_t slot) {
    return slot == 5 ? "Zombie" : slot == 2 ? "A name far too long for any card there is" : NULL;
}
/* The cards: in the picture's order, each named, and the refusal said until something else is done */
static void test_pick_view(void) {
    enum { R = PE_RE_PICK_READY };
    const uint8_t slots[] = {5, 2, 9};
    const double across[] = {0.5, -0.5, 0.1};
    PeRePick p;
    PeRePickView v, again;
    pe_re_pick_open(&p, slots, across, 3, 2, R);
    CHECK(pe_re_pick_view(&p, view_name, &v) && v.count == 3 && v.at == 2 && v.chosen == 2 && v.most == 2 && !v.full);
    CHECK(!strncmp(v.card[0].name, "A name far", 10) && strlen(v.card[0].name) == sizeof v.card[0].name - 1 && v.card[0].on);
    CHECK(!strcmp(v.card[1].name, "Enemy") && !v.card[1].on && !strcmp(v.card[2].name, "Zombie") && v.card[2].on);
    CHECK(v.card[2].nearest && !v.card[0].nearest && !v.card[1].nearest);
    pe_re_pick_step(&p, R);
    CHECK(pe_re_pick_view(&p, view_name, &again) && !memcmp(&v, &again, sizeof v));
    pe_re_pick_step(&p, R | PE_RE_PICK_LEFT), pe_re_pick_step(&p, R | PE_RE_PICK_SWITCH), pe_re_pick_step(&p, R);
    CHECK(pe_re_pick_view(&p, view_name, &v) && v.full && v.at == 1 && v.chosen == 2);
    pe_re_pick_step(&p, R | PE_RE_PICK_LEFT);
    CHECK(pe_re_pick_view(&p, NULL, &v) && !v.full && v.at == 0 && !strcmp(v.card[0].name, "Enemy"));
    pe_re_pick_step(&p, 0);
    CHECK(!pe_re_pick_view(&p, view_name, &v) && !v.count);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    for (unsigned kind = 0; kind < 256; kind++) {
        const char *is = rules->foe_name(kind);
        CHECK(!is || (*is && strlen(is) < sizeof v.card[0].name));
    }
    CHECK(rules->foe_name(0x10) && rules->foe_name(0x3B) && !rules->foe_name(0x40));
}

static void test_pick(void) {
    enum { R = PE_RE_PICK_READY };
    /* nearest first 5, 2, 9; in the picture 2, 9, 5 */
    const uint8_t slots[] = {5, 2, 9};
    const double across[] = {0.6, -0.5, 0.1};
    uint8_t got[8];
    uint32_t on, off;
    PeRePick p;
    pe_re_pick_open(&p, slots, across, 3, 7, R | PE_RE_PICK_LEFT);       /* she was walking left */
    CHECK(pe_re_pick_marks(&p, &on, &off) == 5 && on == (1u << 5 | 1u << 2 | 1u << 9) && !off);
    CHECK(pe_re_pick_step(&p, R | PE_RE_PICK_LEFT) == PE_RE_PICK_ON && !p.did && pe_re_pick_marks(&p, &on, &off) == 5);
    CHECK(pe_re_pick_step(&p, R) == PE_RE_PICK_ON);
    CHECK(pe_re_pick_step(&p, R | PE_RE_PICK_LEFT) == PE_RE_PICK_ON && pe_re_pick_marks(&p, &on, &off) == 9 && p.did == PE_RE_PICK_MOVED);
    CHECK(pe_re_pick_step(&p, R | PE_RE_PICK_LEFT) == PE_RE_PICK_ON && pe_re_pick_marks(&p, &on, &off) == 9 && !p.did);   /* one press, one step */
    pe_re_pick_step(&p, R | PE_RE_PICK_SWITCH);
    CHECK(pe_re_pick_marks(&p, &on, &off) == 9 && off == 1u << 9 && p.did == PE_RE_PICK_SWITCHED);
    pe_re_pick_step(&p, R), pe_re_pick_step(&p, R | PE_RE_PICK_RIGHT), pe_re_pick_step(&p, R), pe_re_pick_step(&p, R | PE_RE_PICK_RIGHT);
    CHECK(pe_re_pick_marks(&p, &on, &off) == 2);                         /* round past the end */
    CHECK(pe_re_pick_step(&p, 0) == PE_RE_PICK_FIGHT && pe_re_pick_chosen(&p, got, 8) == 2 && got[0] == 5 && got[1] == 2);
    CHECK(!p.open && pe_re_pick_step(&p, 0) == PE_RE_PICK_CANCEL);       /* once */

    /* every: all off, then the nearest as many as a fight takes; one more is refused; none on, letting go backs out */
    pe_re_pick_open(&p, slots, across, 3, 2, R);
    pe_re_pick_marks(&p, &on, &off);
    CHECK(on == (1u << 5 | 1u << 2) && off == 1u << 9);
    pe_re_pick_step(&p, R | PE_RE_PICK_LEFT), pe_re_pick_step(&p, R | PE_RE_PICK_SWITCH);
    CHECK(p.did == PE_RE_PICK_REFUSED && pe_re_pick_chosen(&p, got, 8) == 2);
    pe_re_pick_step(&p, R | PE_RE_PICK_EVERY);
    CHECK(!pe_re_pick_chosen(&p, got, 8));
    pe_re_pick_step(&p, R), pe_re_pick_step(&p, R | PE_RE_PICK_EVERY);
    CHECK(pe_re_pick_chosen(&p, got, 8) == 2);
    pe_re_pick_step(&p, R), pe_re_pick_step(&p, R | PE_RE_PICK_EVERY);
    CHECK(pe_re_pick_step(&p, 0) == PE_RE_PICK_CANCEL);

    test_pick_view();
    pe_re_pick_open(&p, slots, across, 3, 7, R);
    CHECK(pe_re_pick_step(&p, R | PE_RE_PICK_BACK) == PE_RE_PICK_CANCEL && !p.open);
    pe_re_pick_open(&p, slots, across, 0, 7, R);
    CHECK(!p.open && pe_re_pick_marks(&p, &on, &off) == -1);

    /* looking along +z, +x is to the right; looking back along -z, to the left */
    const double eye[3] = {0, 0, 0}, ahead[3] = {0, 0, 100}, back[3] = {0, 0, -100};
    CHECK(pe_re_pick_across(eye, ahead, 50, 100) > 0 && pe_re_pick_across(eye, back, 50, -100) < 0);

    /* the press that began it: neither a tap nor a hold after that */
    PeReCall c = {0};
    int at = 0;
    for (int blanks = 2; blanks <= 40; blanks += 2) {
        CHECK(pe_re_call_step(&c, 1, 1, 2) == PE_RE_CALL_NONE);
        if (pe_re_call_picks(&c)) { CHECK(!at); at = blanks; }
    }
    CHECK(at == PE_RE_CALL_PICK && pe_re_call_step(&c, 0, 1, 2) == PE_RE_CALL_NONE);
}

/* The two choices of who joins a fight she calls: with "only", one next to her stays out, a contact fight is as ever */
static void test_called_only(void) {
    for (int only = 0; only < 2; only++)
        for (int calls = 0; calls < 2; calls++) {
            PeReSession s;
            battle_room(&s);
            const PeReBattleRules *rules = pe_re_battle_rules("re2");
            PeReEnemyPlacement room[PE_RE_ENEMIES_MAX];
            PeReBattleEvent ev[8];
            const int n = pe_re_session_enemies(&s, room, PE_RE_ENEMIES_MAX);
            PeReBattle b = {.settings = {.called_only = only}};
            pe_re_battle_field(&b, &s, rules, room, n, room[0].x, room[0].z, 0);
            s.x = room[0].x, s.z = room[0].z;
            const uint8_t slot = room[0].slot;
            if (calls) pe_re_battle_call(&b, &slot, 1);
            CHECK(!pe_re_battle_begin(&b, &s, rules, &room[0], view));
            const int shut = only && calls;
            CHECK(b.closed == shut && (shut ? b.initial_count == 1 : b.initial_count > 1));
            pe_re_battle_noise(&b, room[1].x, room[1].z);
            for (int i = 0; i < 200 && shut; i++) CHECK(!pe_re_battle_step(&b, &s, s.x, s.z, 1, view, ev, 8));
            if (shut) {
                PeReEnemyPlacement after[PE_RE_ENEMIES_MAX];
                CHECK(pe_re_session_enemies(&s, after, PE_RE_ENEMIES_MAX) == n && b.joined == 1);
                for (int i = 1; i < n; i++) CHECK(after[i].x == room[i].x && after[i].z == room[i].z);
                CHECK(pe_re_battle_foe_died(&b, slot) && pe_re_battle_step(&b, &s, s.x, s.z, 1, view, ev, 8) == 1);
                CHECK(ev[0].kind == PE_RE_BATTLE_EV_END);                /* over with the one she called */
            }
            free(s.logic);
        }
}

static int s_reach;
static int caught_reach(unsigned kind, int behaviour, int *cone) { (void)kind, (void)behaviour; *cone = 0x100; return s_reach; }

/* Quiet steps (pe_re_finesse.h): one played who has them is noticed nearer and more slowly in the field; anyone else as
 * the room's rules say. Ada has them in RE2, Sherry hasn't. */
static unsigned ticks_to_notice(PeReBattle *b, PeReSession *s, const PeReBattleRules *rules, PeReEnemyPlacement *foe) {
    const PeReFinesseRule *quiet = b->quiet;
    pe_re_battle_reset(b);
    b->quiet = quiet;                                                    /* (the field sets it each tick) */
    for (unsigned i = 1; i <= 400; i++) {
        pe_re_battle_field(b, s, rules, foe, 1, 0, 0, 0);
        if (b->field_ready) return i;
    }
    return 0;
}
static void test_quiet_steps(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const PeReGamePack *pack = pe_re_game_pack("re2");
    const PeReSubPlayer *ada = pe_re_sub_player(pack, 0x0E), *sherry = pe_re_sub_player(pack, 0x0F);
    CHECK(ada && ada->finesse && sherry && !sherry->finesse);
    const PeReFinesseRule *q = ada->finesse;
    CHECK(pe_re_finesse_usable(q, NULL, 0) == q);                          /* the pack's numbers can be played */
    CHECK(q->name && !strcmp(q->name, "Finesse"));
    PeReBattle b = {0};
    PeReEnemyPlacement foe = lead_at(0, 1500);
    const unsigned plain = ticks_to_notice(&b, &s, rules, &foe);
    CHECK(plain == 36);                                                  /* a zombie: 0.6 s */
    b.quiet = q;
    const unsigned quiet = ticks_to_notice(&b, &s, rules, &foe);
    CHECK(quiet == pe_re_finesse_notice_ticks(q, 36) && quiet > plain);
    foe.x = (int16_t)((pe_re_finesse_notice_reach(q, rules->alert_radius) + rules->alert_radius) / 2);   /* between the two reaches */
    CHECK(!ticks_to_notice(&b, &s, rules, &foe));                        /* she gets by */
    b.quiet = NULL;
    CHECK(ticks_to_notice(&b, &s, rules, &foe) == plain);                /* anyone else doesn't */
    b.quiet = q;
    foe.x = 300;                                                         /* close enough to touch: at once either way */
    CHECK(ticks_to_notice(&b, &s, rules, &foe) == 1);
}

/* A fight that starts only when she is caught: not at a distance however long, nor behind its back or past a wall */
static int no_way(double x, double z, double tx, double tz) { (void)x, (void)z, (void)tx, (void)tz; return 0; }
static void test_caught(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBattle b = {0};
    PeReEnemyPlacement foe = lead_at(0, 1500);                           /* she stands at 0: that way is 2048 */
    foe.dir = 2048;
    s_reach = 1200;
    for (int near = 0; near < 2; near++) {
        pe_re_battle_reset(&b);
        b.settings.caught_reach = near ? NULL : caught_reach;
        uint32_t marks = 0;
        for (int i = 0; i < 120; i++) marks = pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
        CHECK(marks == 1 && b.field_ready == (uint32_t)near);            /* it has seen her either way */
    }
    b.settings.caught_reach = caught_reach;
    foe.x = 1200;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);                                           /* where a zombie stops walking (1200) */
    for (int turn = -1; turn <= 1; turn += 2) {
        foe.dir = (int16_t)(2048 + turn * 0x100);
        pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
        CHECK(b.field_ready == 1);
        foe.dir = (int16_t)(2048 + turn * 0x101);
        pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
        CHECK(!b.field_ready);
    }
    s_reach = 0;                                                         /* one with no such distance: contact, any side */
    foe.dir = 0;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == (rules->encounter_radius(&s) >= 1200));
    foe.x = 900;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);
    b.reachable = no_way;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(!b.field_ready);
    b.reachable = NULL;                                                  /* and her own call asks for none of it */
    foe.x = 6000;
    const uint8_t slot = 0;
    pe_re_battle_call(&b, &slot, 1);
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);
    free(s.logic);
}

/* One that strikes in the room starts its fight with a blow that landed, however near she is; the rest as before */
static void test_strikers(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBattle b = {0};
    PeReEnemyPlacement foe = lead_at(0, 900);
    foe.dir = 2048;
    s_reach = 1200;
    pe_re_battle_reset(&b);
    b.settings.caught_reach = caught_reach;
    b.strikers = 1;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(!b.field_ready && b.may_strike == 1);
    b.struck = 1, foe.x = 5000;                                          /* a tongue reaches further than any hand */
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);
    b.grace[0].frames = 10;                                              /* run from, it can't start another yet */
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(!b.field_ready && !b.may_strike);
    b.grace[0].frames = 0, b.struck = 0, foe.x = 900, b.settings.caught_reach = NULL;   /* the other ways don't ask it */
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);
    b.settings.caught_reach = caught_reach, b.strikers = 0, foe.x = 1100, foe.dir = 0;   /* one that never comes to her: by nearness */
    b.waits = 0;
    pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(!b.field_ready);
    b.waits = 1;
    for (int i = 0; i < 200 && !b.field_ready; i++) pe_re_battle_field(&b, &s, rules, &foe, 1, 0, 0, 0);
    CHECK(b.field_ready == 1);
    s.enemy_state[0] = PE_RE_ENEMY_FAMILY;
    CHECK(pe_re_session_waiters(&s, &foe, 1) == 1);
    PeReStrikes k = {.on = 1};
    const PeReFieldBlow blow = {.move = 7, .damage = 25};
    pe_re_strikes_land(&k, 3, &blow);
    pe_re_strikes_land(&k, 16, &blow);
    for (int i = 0; i < PE_RE_BLOW_STANDS - 1; i++) { pe_re_strikes_tick(&k); CHECK(k.struck == 8 && k.blow[3].damage == 25); }
    pe_re_strikes_tick(&k);
    CHECK(!k.struck);
    free(s.logic);
}

static void test_tally(void) {
    PeReBattleTally t = {0};
    pe_re_battle_tally(&t, 0, 0);
    CHECK(!t.saw);                                                       /* not up yet: nothing is won */
    pe_re_battle_tally(&t, 3, 0), pe_re_battle_tally(&t, 2, 0);
    pe_re_battle_tally(&t, 0, 1), pe_re_battle_tally(&t, 0, 0);          /* she runs, the host clears them away */
    CHECK(t.fled && t.live == 2);
    t = (PeReBattleTally){0};
    pe_re_battle_tally(&t, 1, 0), pe_re_battle_tally(&t, 0, 0);
    CHECK(!t.fled && t.saw && !t.live);                                  /* the last one fell: won */
    CHECK(pe_re_battle_tally_won(&t));
    t = (PeReBattleTally){0};
    pe_re_battle_tally(&t, 0, 0), pe_re_battle_tally(&t, 0, 0);
    CHECK(!t.live && !pe_re_battle_tally_won(&t));                       /* closed before anyone was up: nobody beaten */
    t = (PeReBattleTally){0};
    pe_re_battle_tally(&t, 2, 0), pe_re_battle_tally(&t, 0, 1);
    CHECK(!pe_re_battle_tally_won(&t));                                  /* she ran from two: not won */
    t = (PeReBattleTally){0};
    pe_re_battle_tally(&t, 0, 1);
    CHECK(!t.live && !pe_re_battle_tally_won(&t));                       /* she ran before they were up: not won */
}

static void test_called_fight(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const PeReCallSight sight = {call_seen, call_clear};
    PeReBattle b = {.settings = {3.0, 4000.0, 1}};
    /* far off, too far to start one: slot 2 isn't in the picture, 3 is behind a wall, 4 on another floor */
    PeReEnemyPlacement foes[] = {lead_at(1, 6000), lead_at(0, 4000), lead_at(2, 3000), lead_at(3, 3500), lead_at(4, 3600)};
    foes[4].floor = 1;
    uint8_t slots[8];
    pe_re_battle_field(&b, &s, rules, foes, 5, 0, 0, 0);
    CHECK(!b.field_ready && !pe_re_battle_called(&b));
    CHECK(pe_re_battle_callable(&b, &s, rules, foes, 5, 0, 0, 0, &sight, slots, 8) == 2 && slots[0] == 0 && slots[1] == 1);
    CHECK(pe_re_battle_callable(&b, &s, rules, foes, 5, 0, 0, 0, &sight, slots, 1) == 1 && slots[0] == 0);
    PeReBattleRules one = *rules;
    one.max_foes = 1;
    CHECK(pe_re_battle_callable(&b, &s, &one, foes, 5, 0, 0, 0, &sight, slots, 8) == 1 && slots[0] == 0);

    /* a call waits for no grace and no victory pause, and is for those called alone */
    b.grace[0] = (PeReBattleGrace){.frames = 100, .escapes = 2, .distance = 9000};
    b.victory_left = 20;
    CHECK(!pe_re_battle_encounter_allowed_for(&b, &s, 0));
    slots[0] = 0;
    pe_re_battle_call(&b, slots, 1);
    CHECK(pe_re_battle_called(&b) == 1 && pe_re_battle_encounter_allowed_for(&b, &s, 0) && b.grace[0].escapes == 2);
    pe_re_battle_field(&b, &s, rules, foes, 5, 0, 0, 0);
    CHECK(b.field_ready == 1);
    for (int i = 0; i < 40; ++i) pe_re_battle_field(&b, &s, rules, foes, 5, 0, 0, 0);
    CHECK(!b.field_ready && !pe_re_battle_called(&b));                   /* nobody began it: it is forgotten */
    pe_re_battle_call(&b, slots, 1);
    ++s.room;
    pe_re_battle_field(&b, &s, rules, foes, 5, 0, 0, 0);
    CHECK(!pe_re_battle_called(&b) && !b.field_ready);                   /* nor does it follow her to another room */
    --s.room;
    free(s.logic);

    /* the room's own four, 0 to 3 at 10, 110, ... apart: a hold brings those called however far they are */
    battle_room(&s);
    s.x = -20000;
    PeReEnemyPlacement room[PE_RE_ENEMIES_MAX];
    const int n = pe_re_session_enemies(&s, room, PE_RE_ENEMIES_MAX);
    CHECK(n >= 3);
    for (int calls = 1; calls <= 3; calls += 2) {
        PeReBattle fight = {0};
        const uint8_t all[3] = {room[0].slot, room[1].slot, room[2].slot};
        pe_re_battle_field(&fight, &s, rules, room, n, s.x, 0, 0);
        pe_re_battle_call(&fight, all, calls);
        CHECK(!pe_re_battle_begin(&fight, &s, rules, &room[0], view));
        CHECK(fight.joined == calls && fight.initial_count == calls && !memcmp(fight.initial_slots, all, (size_t)calls));
        CHECK(!pe_re_battle_called(&fight));
        pe_re_battle_call(&fight, all, 1);
        CHECK(!pe_re_battle_called(&fight));                             /* not in the middle of one */
    }
    free(s.logic);
}

static int in_picture(const PeReEnemyPlacement *e) { (void)e; return 1; }

/* More of the room brought into a fight that is on, whoever it is closed to and wherever they stand */
static void test_adding(void) {
    const PeReCallSight all = {in_picture, NULL}, some = {call_seen, call_clear};
    for (int only = 0; only < 2; ++only) {
        PeReSession s;
        battle_room(&s);
        s.run.works[2 + 3][PE_RE_MEMBER_NFLOOR] = 0;
        s.x = -20000;                                                    /* nobody is near enough to come by themselves */
        PeReBattleRules rules = *pe_re_battle_rules("re2");
        rules.pursues = NULL;
        PeReEnemyPlacement room[PE_RE_ENEMIES_MAX];
        PeReBattleEvent ev[8];
        const int n = pe_re_session_enemies(&s, room, PE_RE_ENEMIES_MAX);
        CHECK(n >= 4);
        PeReBattle b = {.settings = {.called_only = only}};
        uint8_t slots[8];
        pe_re_battle_field(&b, &s, &rules, room, n, s.x, 0, 0);
        const uint8_t first = room[0].slot;
        pe_re_battle_call(&b, &first, 1);
        CHECK(!pe_re_battle_begin(&b, &s, &rules, &room[0], view) && b.joined == 1 && b.closed == only);
        CHECK(!pe_re_battle_spare(&b) && !pe_re_battle_addable(&b, &s, room, n, s.x, 0, &all, slots, 8));   /* not up yet */
        CHECK(!pe_re_battle_step(&b, &s, s.x, 0, 1, view, ev, 8) && pe_re_battle_spare(&b) == rules.max_foes - 1);
        CHECK(!pe_re_battle_in_sight(&b, &s, &rules, room, n, s.x, 0, 0, &all, slots, 8));
        /* those outside it, nearest first; none out of sight or behind a wall */
        CHECK(pe_re_battle_addable(&b, &s, room, n, s.x, 0, &all, slots, 8) == n - 1 && slots[0] == room[1].slot && slots[1] == room[2].slot);
        CHECK(pe_re_battle_addable(&b, &s, room, n, s.x, 0, &some, slots, 8) < n - 1 && slots[0] == 1);

        const uint8_t two[] = {room[2].slot, room[0].slot, room[2].slot, 200};
        b.grace[room[2].slot] = (PeReBattleGrace){.frames = 100, .distance = 90000};
        b.join_wait = 500;
        pe_re_battle_add(&b, two, 4);
        CHECK(b.adding == 1u << room[2].slot);                           /* once, and nobody who is in it */
        CHECK(!pe_re_battle_step(&b, &s, s.x, 0, 0, view, ev, 8) && b.adding);   /* it waits for the fight's clock */
        CHECK(!pe_re_battle_step(&b, &s, s.x, 0, 1, view, NULL, 0) && b.adding);
        CHECK(pe_re_battle_step(&b, &s, s.x, 0, 1, view, ev, 8) == 1 && ev[0].kind == PE_RE_BATTLE_EV_JOIN && ev[0].slot == room[2].slot);
        CHECK(!b.adding && b.joined == 2 && b.foe[room[2].slot].state == PE_RE_BATTLE_FOE_JOINED && b.closed == only);
        CHECK(!pe_re_battle_step(&b, &s, s.x, 0, 1, view, ev, 8));
        CHECK(pe_re_battle_addable(&b, &s, room, n, s.x, 0, &all, slots, 8) == n - 2);

        /* no more than there is room for, and one that was coming by itself comes once */
        rules.max_foes = 3;
        const uint8_t rest[] = {room[1].slot, room[3].slot};
        b.foe[room[1].slot].state = PE_RE_BATTLE_FOE_QUEUED, b.waiting[0] = room[1].slot, b.waiting_count = 1;
        pe_re_battle_add(&b, rest, 2);
        CHECK(pe_re_battle_step(&b, &s, s.x, 0, 1, view, ev, 8) == 1 && ev[0].slot == room[1].slot && !b.waiting_count && b.joined == 3);
        CHECK(!pe_re_battle_spare(&b));
        pe_re_battle_add(&b, rest + 1, 1);
        CHECK(!b.adding);

        /* beaten or turned away: not again. A boss's fight takes nobody */
        pe_re_battle_foe_died(&b, room[1].slot), pe_re_battle_reject(&b, room[2].slot);
        CHECK(!pe_re_battle_outside(&b, room[1].slot) && !pe_re_battle_outside(&b, room[2].slot) && pe_re_battle_spare(&b) == 2);
        b.boss_fight = 1;
        pe_re_battle_add(&b, rest + 1, 1);
        CHECK(!b.adding && !pe_re_battle_spare(&b) && !pe_re_battle_addable(&b, &s, room, n, s.x, 0, &all, slots, 8));
        b.boss_fight = 0;
        pe_re_battle_add(&b, rest + 1, 1);
        pe_re_battle_end(&b, &s, 1);
        CHECK(!pe_re_battle_spare(&b));
        free(s.logic);
    }
}

static int investigation_steps;
static void investigate(PeReSession *s, PeReEnemyPlacement *enemies, int count, double x, double z, int floor) {
    (void)s;
    CHECK(count == 1 && enemies[0].slot == 1 && x == 100 && z == 0 && floor == 0);
    ++investigation_steps;
}

static void test_recovery_and_spacing(void) {
    PeAttackPace pace = {.gap = 24};
    CHECK(pe_attack_ready(&pace, 10));
    pe_attack_started(&pace, 10);
    CHECK(!pe_attack_ready(&pace, 10) && !pe_attack_ready(&pace, 33));
    CHECK(pe_attack_ready(&pace, 34));
    pe_attack_started(&pace, (unsigned)-10);
    CHECK(!pe_attack_ready(&pace, 13) && pe_attack_ready(&pace, 14));
    pace.gap = 0;
    CHECK(pe_attack_ready(&pace, pace.last));
    CHECK(!pe_crowd_clear(0, 0, 10, 0, 5, 0, 2));
    CHECK(pe_crowd_clear(0, 0, 10, 0, 5, 2, 2));
    CHECK(pe_crowd_clear(0, 0, -1, 0, 1, 0, 2));
    CHECK(!pe_crowd_clear(0, 0, 1, 0, 1, 0, 2));
    PeReSession s;
    battle_room(&s);
    PeReBattleRules rules = *pe_re_battle_rules("re2");
    CHECK(rules.victory_ticks == 60);
    rules.max_foes = 1;
    const PeReEnemyPlacement lead = lead_at(0, 10), next = lead_at(1, 110);
    for (unsigned ticks = 0; ticks <= 3; ticks += 3) {
        PeReBattle b = {0};
        rules.victory_ticks = ticks;
        CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view));
        pe_re_battle_foe_died(&b, 0);
        pe_re_battle_end(&b, &s, 0);
        CHECK(b.victory_left == ticks);
        for (unsigned i = 0; i < ticks; ++i) {
            CHECK(pe_re_battle_field(&b, &s, &rules, &next, 1, 0, 0, 0) == 2);
            CHECK(!b.field_ready);
        }
        pe_re_battle_field(&b, &s, &rules, &next, 1, 0, 0, 0);
        CHECK(b.field_ready == 2);
    }
    free(s.logic);
}

static void test_actor_transfer(void) {
    PeReSession s;
    battle_room(&s);
    PeReBattle b = {0};
    PeReBattleRules rules = *pe_re_battle_rules("re2");
    rules.max_foes = 2;
    rules.takes_turns = NULL;
    const PeReEnemyPlacement lead = lead_at(0, 10);
    uint8_t order[2];
    CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view));
    CHECK(pe_re_battle_handoff(&b, 0, 0) && pe_re_battle_handoff(&b, 1, 0));
    CHECK(b.joined == 2 && !pe_re_battle_target_order(&b, order, 2));
    pe_re_battle_foe_died(&b, 0);
    CHECK(b.joined == 2 && pe_re_battle_handoff(&b, 0, 1));
    CHECK(!pe_re_battle_handoff(&b, 0, 1));
    CHECK(pe_re_battle_target_order(&b, order, 2) == 1 && order[0] == 0);
    CHECK(pe_re_battle_reject(&b, 1) && !b.pending_actors);
    CHECK(!pe_re_battle_handoff(&b, 1, 1));
    PeReBattleEvent event;
    CHECK(pe_re_battle_step(&b, &s, 0, 0, 1, view, &event, 1) == 1);
    CHECK(pe_re_battle_handoff(&b, event.slot, 0));
    pe_re_battle_end(&b, &s, 1);
    CHECK(!b.pending_actors && !pe_re_battle_handoff(&b, event.slot, 1));
    /* a fight starts with no hand-off owed: one marked out of turn before it (a state no end cleared) isn't its */
    b.phase = PE_RE_BATTLE_IDLE, b.grace_frames = 0, b.pending_actors = 1u << 0;
    memset(b.grace, 0, sizeof b.grace);
    CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view) && !b.pending_actors);
    CHECK(pe_re_battle_handoff(&b, 0, 0) && pe_re_battle_handoff(&b, 0, 1));
    pe_re_battle_end(&b, &s, 0);
    free(s.logic);
}

static void test_field_awareness(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBattle b = {0};
    PeReEnemyPlacement enemies[] = {lead_at(0, 1700), lead_at(1, 2000), lead_at(2, 550)};
    b.reachable = blocked_desk;
    for (int tick = 0; tick < 35; ++tick) {
        CHECK(pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0) == 3);
        CHECK(!b.field_ready);
    }
    enemies[1].x = 2600;
    CHECK(pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0) == 1);
    CHECK(b.field_ready == 1 && !b.alert[1]);
    enemies[0].killed_flag++;
    CHECK(pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0) == 1);
    CHECK(!b.field_ready && b.alert[0] == 1);
    b.reachable = NULL;
    pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0);
    CHECK(b.field_ready == 4);
    b.grace[2].frames = 3;
    pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0);
    CHECK(!b.field_ready);
    ++s.room;
    pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0);
    CHECK(b.alert[0] == 1 && b.field_ready == 4);
    b.grace[0] = (PeReBattleGrace){.frames = 100, .escapes = 3};
    b.investigating[0] = 50;
    b.alert[0] = 35;
    ++s.run.em_generation[0]; /* same slot, kind and flag, different actor */
    pe_re_battle_field(&b, &s, rules, enemies, 3, 0, 0, 0);
    CHECK(!b.grace[0].frames && !b.grace[0].escapes && !b.investigating[0]);
    CHECK(b.alert[0] == 1 && !(b.field_ready & 1));
    free(s.logic);
}

static void test_noise_and_rejection(void) {
    PeReSession s;
    battle_room(&s);
    PeReBattleRules rules = *pe_re_battle_rules("re2");
    rules.takes_turns = NULL;
    rules.chase_step = investigate;
    rules.pursuit_radius = 4000;   /* a game's own limit: beyond it only a listener walks */
    rules.investigate_ticks = 3;
    s.run.works[3][PE_RE_MEMBER_POS_X] = 4100; /* exactly at the hearing limit */
    s.run.works[4][PE_RE_MEMBER_POS_X] = 4101;
    s.run.works[6][PE_RE_MEMBER_POS_X] = 6000;
    const PeReEnemyPlacement lead = lead_at(0, 10);
    PeReBattle b = {0};
    PeReBattleEvent ev[2];
    CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view));
    CHECK(!pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, 2));
    CHECK(!investigation_steps);
    pe_re_battle_noise(&b, 100, 0);
    CHECK(!pe_re_battle_step(&b, &s, -500, 0, 0, view, ev, 2));
    CHECK(b.sound_pending && !investigation_steps);
    CHECK(!pe_re_battle_step(&b, &s, -500, 0, 1, view, ev, 2));
    CHECK(b.investigating[1] == 2 && s.run.em_alerted[1] && !s.run.em_alerted[2]);
    CHECK(!b.investigating[3] && !b.investigating[4]);
    CHECK(!pe_re_battle_step(&b, &s, -500, 0, 0, view, ev, 2));
    CHECK(b.investigating[1] == 2);
    for (int i = 0; i < 5; ++i) CHECK(!pe_re_battle_step(&b, &s, -500, 0, 1, view, ev, 2));
    CHECK(investigation_steps == 3 && !b.investigating[1] && b.joined == 1);
    rules.chase_step = NULL;
    s.run.works[3][PE_RE_MEMBER_POS_X] = 100;
    CHECK(pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, 2) == 1 && ev[0].slot == 1);
    CHECK(pe_re_battle_reject(&b, 1) && !pe_re_battle_reject(&b, 1));
    CHECK(b.joined == 1 && b.foe[1].state == PE_RE_BATTLE_FOE_LEFT);
    CHECK(!pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, 2));
    pe_re_battle_foe_died(&b, 0);
    CHECK(pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, 2) == 1 && ev[0].kind == PE_RE_BATTLE_EV_END);
    pe_re_battle_end(&b, &s, 0);
    CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view));
    CHECK(b.joined == 2 && pe_re_battle_reject(&b, 1));
    CHECK(!pe_re_battle_reject(&b, 255));
    pe_re_battle_end(&b, &s, 0);
    s.run.works[3][PE_RE_MEMBER_POS_X] = 4100;
    rules.chase_step = investigate;
    CHECK(!pe_re_battle_begin(&b, &s, &rules, &lead, view));
    pe_re_battle_noise(&b, 100, 0);
    CHECK(!pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, 2));
    pe_re_battle_foe_died(&b, 0);
    pe_re_battle_end(&b, &s, 0);
    PeReEnemyPlacement listener = lead_at(1, 4100);
    CHECK(pe_re_battle_field(&b, &s, &rules, &listener, 1, 0, 0, 0) == 2);
    CHECK(b.investigating[1] == 2 && !b.field_ready);
    ++s.room;
    CHECK(!pe_re_battle_field(&b, &s, &rules, &listener, 1, 0, 0, 0));
    CHECK(!b.investigating[1]);
    free(s.logic);
}

static void test_join_and_target(void) {
    PeReSession s;
    battle_room(&s);
    PeReBattleRules rules = *pe_re_battle_rules("re2");
    rules.max_foes = 2;
    rules.takes_turns = NULL;                              /* the places alone (the turns: pe_re_crowd_test) */
    s.x = -1400;
    s.run.works[6][PE_RE_MEMBER_POS_X] = 3000;
    PeReBattle battle = {0};
    const PeReEnemyPlacement lead = lead_at(0, 10);
    PeReBattleEvent ev[2];
    uint8_t slots[2];

    view_mask = 1u << 0 | 1u << 3; /* other floor excluded even if shown */
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, view));
    CHECK(battle.joined == 1);
    view_mask |= 1u << 1 | 1u << 2;
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, NULL, 0));
    CHECK(battle.joined == 1 && battle.waiting_count == 2);
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1);
    CHECK(ev[0].kind == PE_RE_BATTLE_EV_JOIN && ev[0].slot == 1);
    CHECK(battle.joined == 2 && battle.waiting_count == 1 && battle.waiting[0] == 2);
    CHECK(battle.foe[3].state == PE_RE_BATTLE_FOE_NONE);

    s.run.works[6][PE_RE_MEMBER_POS_X] = 410;
    view_mask |= 1u << 4;
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, ev, 2));
    CHECK(battle.waiting_count == 1); /* paused */
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    CHECK(battle.waiting_count == 2 && battle.waiting[1] == 4);
    pe_re_battle_foe_died(&battle, 0);
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1);
    CHECK(ev[0].kind == PE_RE_BATTLE_EV_JOIN && ev[0].slot == 2);

    pe_re_battle_foe_moved(&battle, 2, 10, 0);
    view_mask &= ~(1u << 2);
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, ev, 2));
    CHECK(pe_re_battle_target_order(&battle, slots, 2) == 2 && slots[0] == 1 && slots[1] == 2);
    view_mask |= 1u << 2;
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, ev, 2));
    CHECK(pe_re_battle_target_order(&battle, slots, 1) == 1 && slots[0] == 2);
    view_mask &= ~((1u << 1) | (1u << 2));
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, ev, 2));
    CHECK(pe_re_battle_target_order(&battle, slots, 2) == 2 && slots[0] == 2 && slots[1] == 1);

    pe_re_battle_foe_died(&battle, 1);
    pe_re_battle_foe_died(&battle, 2);
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1);
    CHECK(ev[0].kind == PE_RE_BATTLE_EV_JOIN && ev[0].slot == 4);
    pe_re_battle_foe_died(&battle, 4);
    CHECK(pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2) == 1);
    CHECK(ev[0].kind == PE_RE_BATTLE_EV_END);
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, ev, 2));
    free(s.logic);
}

static const PeRe2RoomCollision *open_room_collision(void) {
    static const PeRe2RoomCollision room = {0};
    return &room;
}

static void test_live_bystander_pursuit(void) {
    PeReSession s;
    battle_room(&s);
    s.collision = open_room_collision;
    s.run.works[3][PE_RE_MEMBER_POS_X] = 3200;
    s.run.works[3][PE_RE_MEMBER_CDIR_Y] = 2048;
    s.run.works[4][PE_RE_MEMBER_POS_X] = 4500;
    s.run.works[6][PE_RE_MEMBER_POS_X] = 6000;
    const PeReEnemyPlacement lead = lead_at(0, 10);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBattle b = {0};
    PeReBattleEvent ev[PE_RE_ENEMIES_MAX];
    CHECK(!pe_re_battle_begin(&b, &s, rules, &lead, view));
    CHECK(b.joined == 1);
    CHECK(!pe_re_battle_step(&b, &s, 0, 0, 0, view, ev, PE_RE_ENEMIES_MAX));
    CHECK(s.run.works[3][PE_RE_MEMBER_POS_X] == 3200);
    CHECK(!pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, PE_RE_ENEMIES_MAX));
    CHECK(s.run.works[3][PE_RE_MEMBER_POS_X] < 3200);
    CHECK(b.foe[1].state == PE_RE_BATTLE_FOE_NONE);
    CHECK(s.run.works[4][PE_RE_MEMBER_POS_X] == 4500);   /* faces away, not noticed her yet: as in the field */
    CHECK(s.run.works[5][PE_RE_MEMBER_POS_X] == 310);
    CHECK(s.run.works[2][PE_RE_MEMBER_POS_X] == 10);
    for (int tick = 0; tick < 300 && b.joined == 1; ++tick)
        pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, PE_RE_ENEMIES_MAX);
    CHECK(b.joined == 2 && b.foe[1].state == PE_RE_BATTLE_FOE_JOINED);
    free(s.logic);
}

/* A fight doesn't freeze the room: one that would walk to her in the field, however far, does it at the same
 * pace during a fight (or at the pace the player set). */
static void test_bystanders_move_as_in_the_field(void) {
    static const struct { int change, step; } k_pace[] = {{0, 22}, {100, 44}, {-50, 11}, {-100, 0}};
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const PeReEnemyPlacement lead = lead_at(0, 10);
    for (size_t i = 0; i < sizeof k_pace / sizeof *k_pace; ++i) {
        PeReSession s;
        battle_room(&s);
        s.collision = open_room_collision;
        int16_t *far = s.run.works[3];
        far[PE_RE_MEMBER_POS_X] = 20000;
        far[PE_RE_MEMBER_CDIR_Y] = 2048;
        s.run.em_alerted[1] = 1;                            /* after her already */
        PeReEnemyPlacement field[PE_RE_ENEMIES_MAX];
        const int n = pe_re_session_enemies(&s, field, PE_RE_ENEMIES_MAX);
        pe_re_session_chase(&s, open_room_collision(), field, n, 0, 0, 0);
        const int in_field = 20000 - far[PE_RE_MEMBER_POS_X];
        CHECK(in_field == 22);
        far[PE_RE_MEMBER_POS_X] = 20000;
        PeReBattle b = {0};
        b.settings.outside_pace = k_pace[i].change;
        PeReBattleEvent ev[PE_RE_ENEMIES_MAX];
        CHECK(!pe_re_battle_begin(&b, &s, rules, &lead, view));
        pe_re_battle_step(&b, &s, 0, 0, 0, view, ev, PE_RE_ENEMIES_MAX);
        CHECK(far[PE_RE_MEMBER_POS_X] == 20000);            /* the fight's clock stands */
        pe_re_battle_step(&b, &s, 0, 0, 1, view, ev, PE_RE_ENEMIES_MAX);
        CHECK(20000 - far[PE_RE_MEMBER_POS_X] == k_pace[i].step && !s.chase_pace);
        free(s.logic);
    }
}

/* Those of the room no fight can take stay in sight during one: people, a scene's zombies and a body nothing
 * touches; not a fighter (a bystander is its own thing), a boss's parts, or one that is dead and gone. */
static void test_onlookers(void) {
    PeReSession s;
    battle_room(&s);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReEnemyPlacement e = lead_at(0, 10);
    CHECK(rules->onlooker && rules->combatant(&s, &e) && !rules->onlooker(&s, &e));
    e.behaviour |= 0x4000;                                  /* the same zombie, held by a scene */
    CHECK(!rules->combatant(&s, &e) && rules->onlooker(&s, &e));
    s.run.em_dead[0] = 1;
    CHECK(!rules->onlooker(&s, &e));
    s.run.em_dead[0] = 0;
    e.kind = 0x48;
    CHECK(rules->onlooker(&s, &e));
    e.kind = 0x37, e.killed_flag = 0xff;
    CHECK(!rules->combatant(&s, &e) && !rules->onlooker(&s, &e));
    s.run.works[2][0] |= 2;
    CHECK(rules->onlooker(&s, &e));
    e.slot = 0xff;
    CHECK(!rules->onlooker(&s, &e));
    free(s.logic);
}

/* EM2A.C Em2a_dm_down: Mr. X lies where he fell, still in the room's list, and is no target; a zombie leaves nothing */
static void test_body_stays(void) {
    PeReSession s;
    battle_room(&s);
    uint32_t size = 0;
    const uint8_t *const_rdt = pe_imp_logic_section(s.logic, PE_IMP_LOGIC_RDT0, NULL, &size);
    uint8_t *rdt = (uint8_t *)(uintptr_t)const_rdt;
    CHECK(rdt && size > 1 + 22);
    rdt[1 + 3] = 0x2A;
    s.run.works[2][PE_RE_MEMBER_ID] = 0x2A;
    PeReBattle b = {0};
    PeReEnemyPlacement lead = lead_at(0, 10), list[PE_RE_ENEMIES_MAX];
    lead.kind = 0x2A;
    CHECK(!pe_re_battle_begin(&b, &s, pe_re_battle_rules("re2"), &lead, view));
    pe_re_battle_foe_moved(&b, 0, 321, -654);
    pe_re_battle_foe_stands(&b, 0, 0, -0x400, 0, 0);
    CHECK(!pe_re_battle_leaves_body(&b, &s, 0));            /* he still stands */
    CHECK(b.joined > 1 && b.foe[1].state == PE_RE_BATTLE_FOE_JOINED);
    CHECK(pe_re_battle_foe_died(&b, 0) && pe_re_battle_leaves_body(&b, &s, 0));
    CHECK(!pe_re_session_beaten(&s, 0, 0) && s.run.em_dead[0]);
    CHECK(pe_re_battle_foe_died(&b, 1) && !pe_re_battle_leaves_body(&b, &s, 1));
    CHECK(!pe_re_session_beaten(&s, 1, 1) && s.run.em_dead[1]);
    const int n = pe_re_session_enemies(&s, list, PE_RE_ENEMIES_MAX);
    CHECK(n == 4 && list[0].slot == 0 && list[0].x == 321 && list[0].z == -654 && list[0].dir == 0xC00);
    CHECK(b.rules->onlooker(&s, &list[0]) && !b.rules->combatant(&s, &list[0]));
    PeReSceneActor actor;
    CHECK(pe_re_scd_scene_actors(&s.run, &actor, 1) == 1 && actor.move == 10 && actor.x == 321 && actor.z == -654);
    free(s.logic);
}

static int chase_calls;

static void test_chase(PeReSession *s, PeReEnemyPlacement *enemies, int count, double x, double z, int floor) {
    CHECK(x == 0 && z == 0 && floor == 0);
    ++chase_calls;
    for (int i = 0; i < count; ++i) {
        CHECK(enemies[i].slot != 0 && enemies[i].slot != 3);
        enemies[i].x -= 20;
        s->run.works[2 + enemies[i].slot][PE_RE_MEMBER_POS_X] = enemies[i].x;
    }
}

static void test_pursuit_and_grace(void) {
    PeReSession s;
    battle_room(&s);
    PeReBattleRules rules = *pe_re_battle_rules("re2");
    rules.chase_step = test_chase;
    rules.takes_turns = NULL;
    rules.encounter_radius = small_radius;
    PeReBattle battle;
    pe_re_battle_init(&battle);
    CHECK(battle.settings.seconds == 3 && battle.settings.distance == 4000 && battle.settings.halve_on_repeat);
    battle.settings = (PeReBattleSettings){.seconds = 0.1, .distance = 1000, .halve_on_repeat = 1};
    PeReEnemyPlacement lead = lead_at(0, 10);
    const PeReEnemyPlacement other = lead_at(1, 110);
    view_mask = 1;
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, view));
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, NULL, 0));
    CHECK(!chase_calls && s.run.works[3][PE_RE_MEMBER_POS_X] == 110);
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, NULL, 0));
    CHECK(chase_calls == 1 && s.run.works[3][PE_RE_MEMBER_POS_X] == 90);
    pe_re_battle_foe_moved(&battle, 0, 55.6, -25);
    pe_re_battle_end(&battle, &s, 1);
    CHECK(s.run.works[2][PE_RE_MEMBER_POS_X] == 56 && s.run.works[2][PE_RE_MEMBER_POS_Z] == -25);
    CHECK(s.run.works[3][PE_RE_MEMBER_POS_X] == 90);
    CHECK(battle.phase == PE_RE_BATTLE_GRACE && battle.grace_frames == 6);
    CHECK(!pe_re_battle_encounter_allowed_for(&battle, &s, 0));
    CHECK(pe_re_battle_encounter_allowed_for(&battle, &s, 1));
    CHECK(pe_re_battle_begin(&battle, &s, &rules, &lead, view) == -1);
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &other, NULL));
    pe_re_battle_foe_died(&battle, 1);
    pe_re_battle_end(&battle, &s, 0);
    CHECK(battle.phase == PE_RE_BATTLE_GRACE);
    for (int frame = 0; frame < 5; ++frame)
        CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, NULL, 0));
    CHECK(!pe_re_battle_encounter_allowed_for(&battle, &s, 0));
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 1, view, NULL, 0));
    CHECK(pe_re_battle_encounter_allowed_for(&battle, &s, 0) && chase_calls == 1);

    lead.x = 56;
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, NULL));
    pe_re_battle_end(&battle, &s, 1);
    CHECK(battle.grace_frames == 3 && battle.grace[0].distance == 500);
    CHECK(!pe_re_battle_step(&battle, &s, 556, 0, 0, view, NULL, 0));
    CHECK(pe_re_battle_encounter_allowed_for(&battle, &s, 0));

    battle.settings.halve_on_repeat = 0;
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, NULL));
    pe_re_battle_end(&battle, &s, 1);
    CHECK(battle.grace_frames == 6 && battle.grace[0].distance == 1000);
    s.room++;
    CHECK(pe_re_battle_encounter_allowed_for(&battle, &s, 0));
    CHECK(!pe_re_battle_step(&battle, &s, 0, 0, 0, view, NULL, 0));
    CHECK(battle.phase == PE_RE_BATTLE_IDLE && !battle.grace[0].escapes);

    /* a new session's director keeps the settings and nothing of the battle before (T0-3) */
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, NULL));
    pe_re_battle_end(&battle, &s, 1);
    CHECK(battle.phase == PE_RE_BATTLE_GRACE && battle.grace_frames > 0 && battle.grace[0].escapes);
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &other, NULL));
    CHECK(battle.phase != PE_RE_BATTLE_IDLE && battle.room == (uint32_t)s.room);
    pe_re_battle_reset(&battle);
    CHECK(battle.phase == PE_RE_BATTLE_IDLE && !battle.grace_frames && !battle.joined);
    CHECK(!battle.room && !battle.stage);
    for (int i = 0; i < PE_RE_ENEMIES_MAX; ++i)
        CHECK(!battle.grace[i].escapes && !battle.grace[i].distance);
    CHECK(battle.settings.seconds == 0.1 && battle.settings.distance == 1000 && !battle.settings.halve_on_repeat);
    CHECK(pe_re_battle_encounter_allowed_for(&battle, &s, 0) && pe_re_battle_encounter_allowed_for(&battle, &s, 1));
    CHECK(!pe_re_battle_begin(&battle, &s, &rules, &lead, NULL));
    pe_re_battle_end(&battle, &s, 1);
    free(s.logic);
}

/* The story's fights keep what the menus can't take away: RE2's always fight and can't be run from */
static void test_boss_keeps(void) {
    const unsigned re2 = pe_re_battle_boss_rules("re2");
    CHECK((re2 & PE_RE_BOSS_RULE_ALWAYS_FIGHTS) && (re2 & PE_RE_BOSS_RULE_NO_RUNNING));
    CHECK(pe_re_battle_rules("re2")->boss_rules == re2);
    CHECK(pe_re_battle_boss_rules("no-such-game") == 0 && pe_re_battle_boss_rules(NULL) == 0);
}

/* A battle's dead are kept until the room takes them, and a Stop before then keeps them beaten */
static void test_owed_defeats(void) {
    PeReOwed o = {0};
    pe_re_owed_add(&o, 3, 1, 0x0A);
    pe_re_owed_add(&o, 5, 1, 0x0A);
    pe_re_owed_add(&o, 40, 1, 0x0A);   /* no such slot: ignored */
    pe_re_owed_paid(&o, 3);            /* the room took this one */
    CHECK(pe_re_owed_take(&o, 1, 0x0A) == (1u << 5));
    CHECK(pe_re_owed_take(&o, 1, 0x0A) == 0);   /* taken once */
    pe_re_owed_add(&o, 2, 1, 0x0A);
    pe_re_owed_add(&o, 7, 2, 0x01);    /* a death in another room starts the list again */
    CHECK(pe_re_owed_take(&o, 1, 0x0A) == 0);   /* the stop is somewhere else: nothing, and forgotten */
    CHECK(pe_re_owed_take(&o, 2, 0x01) == 0);
    pe_re_owed_add(&o, 0, 6, 0x02);
    pe_re_owed_add(&o, 31, 6, 0x02);
    CHECK(pe_re_owed_take(&o, 6, 0x02) == (1u | 1u << 31));
}

/* A foe she runs from keeps its wounds while she stays in the room (RE2 keeps the enemy's work for the visit) */
static void test_fled_wounds(void) {
    PeReWounds list = {0};
    PeReWound got;
    const PeReWound legs = {40, 100, 4, 0x1F00, 0x0C01};    /* crawls now, legs gone */
    pe_re_wounds_keep(&list, 3, 1, 0x0A, &legs);
    CHECK(pe_re_wounds_get(&list, 3, 1, 0x0A, &got) && got.life == 40 && got.most == 100 && got.limbs == 4 &&
          got.parts == 0x1F00 && got.ways == 0x0C01);
    CHECK(!pe_re_wounds_get(&list, 4, 1, 0x0A, &got));        /* nobody else */
    CHECK(!pe_re_wounds_get(&list, 3, 1, 0x0B, &got));        /* nor that slot in another room */
    const PeReWound whole = {100, 100};
    pe_re_wounds_keep(&list, 5, 1, 0x0A, &whole);             /* unhurt: nothing kept */
    CHECK(!pe_re_wounds_hurt(&whole) && !pe_re_wounds_get(&list, 5, 1, 0x0A, NULL));
    const PeReWound arm = {100, 100, 2};
    pe_re_wounds_keep(&list, 5, 1, 0x0A, &arm);               /* full life but an arm gone: kept */
    CHECK(pe_re_wounds_get(&list, 5, 1, 0x0A, NULL) && pe_re_wounds_get(&list, 3, 1, 0x0A, NULL));
    pe_re_wounds_keep(&list, 40, 1, 0x0A, &legs);             /* no such slot */
    pe_re_wounds_drop(&list, 5);                              /* it died later */
    CHECK(!pe_re_wounds_get(&list, 5, 1, 0x0A, NULL) && pe_re_wounds_get(&list, 3, 1, 0x0A, NULL));
    const PeReWound graze = {90, 100};
    pe_re_wounds_keep(&list, 3, 1, 0x0A, &graze);             /* ran again: the newest wounds */
    CHECK(pe_re_wounds_get(&list, 3, 1, 0x0A, &got) && got.life == 90 && !got.limbs);
    pe_re_wounds_keep(&list, 2, 2, 0x01, &graze);             /* another room starts the list again */
    CHECK(!pe_re_wounds_get(&list, 3, 1, 0x0A, NULL) && pe_re_wounds_get(&list, 2, 2, 0x01, NULL));
    pe_re_wounds_forget(&list);                               /* she went through a door */
    CHECK(!pe_re_wounds_get(&list, 2, 2, 0x01, NULL));
    pe_re_wounds_keep(&list, 1, 2, 0x01, &(PeReWound){0, 100}); /* dead is not a wound */
    CHECK(!pe_re_wounds_get(&list, 1, 2, 0x01, NULL));
}

static void test_boss_rules(void) {
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReSession s;
    battle_room(&s);
    PeReBossFight fight;
    CHECK(!rules->boss(&s, &fight));
    s.stage = 6;
    s.room = 2;
    s.run.works[2][PE_RE_MEMBER_ID] = 0x2b;
    s.run.works[2][PE_RE_MEMBER_SCE_FREE0] = 3;
    CHECK(rules->boss(&s, &fight) && fight.lead.slot == 0 &&
          fight.effect == PE_RE_BOSS_WEARS_DOWN && !fight.needs_choice);
    s.run.em_end.worn = 1;                                 /* shown the launcher: not until the room is done with it */
    CHECK(!rules->boss(&s, &fight));
    pe_re_flag_set(&s.progress.flags, 5, 0x0D, 1);
    CHECK(rules->boss(&s, &fight) && fight.effect == PE_RE_BOSS_LAUNCHER);
    {
        PeReBattle b;
        pe_re_battle_init(&b);
        CHECK(!pe_re_battle_begin(&b, &s, rules, &fight.lead, view));
        CHECK(b.boss_fight && b.initial_count == 1 && b.initial_slots[0] == 0);
    }
    s.stage = 3;
    s.room = 0x0a;
    s.run.works[2][PE_RE_MEMBER_ID] = 0x23;
    s.run.works[2][PE_RE_MEMBER_SCE_FREE0] = 1;
    CHECK(!rules->boss(&s, &fight)); /* entrance command latched, clip pending */
    s.run.em_routine[0].routine = 0xFF; /* em_routine_end */
    CHECK(rules->boss(&s, &fight) && fight.needs_choice);
    s.run.alligator_chosen = 1;
    CHECK(rules->boss(&s, &fight) && fight.effect == PE_RE_BOSS_STANDARD && !fight.needs_choice);
    pe_re_flag_set(&s.progress.flags, 5, 0, 1);
    CHECK(rules->boss(&s, &fight) && fight.effect == PE_RE_BOSS_CANISTER && !fight.needs_choice);
    s.stage = 2;
    s.room = 3;
    fight.lead = (PeReEnemyPlacement){.kind = 0x28, .slot = 0};
    PeReEnemyPlacement embryo = {.kind = 0x27, .slot = 1, .killed_flag = 0xff};
    CHECK(rules->joins_boss(&s, &fight, &embryo));
    embryo.floor = 1;
    CHECK(!rules->joins_boss(&s, &fight, &embryo));
    embryo.floor = 0;
    embryo.slot = 2;
    CHECK(!rules->joins_boss(&s, &fight, &embryo));
    free(s.logic);
}

/* T0-8: what rides on the boss (pe_re_mount_seat: RE2's G arms on its last form, by the importer's
 * mount hints) joins its fight wherever the room parks it, the first of them rooted in the room's scene (Type 1) or not; past
 * the seats, or another type, it doesn't. */
static void test_boss_riders(void) {
    enum { count = 7, record_size = 22 };
    const uint8_t kinds[count] = {0x36, 0x37, 0x37, 0x37, 0x37, 0x37, 0x37};
    const uint16_t types[count] = {0, 1, 0, 0, 0, 0, 1};     /* (7-04's own are 1, 0, 0, 0) */
    const uint8_t slots[count] = {0, 1, 2, 3, 4, 5, 6};
    uint8_t rdt[1 + count * record_size] = {0};
    PeReSession s = {.game = pe_re_game_named("re2"), .stage = 6, .room = 4};
    s.run.ran = 1;
    s.run.nenemy = count;
    for (int i = 0; i < count; ++i) {
        const unsigned at = 1 + i * record_size;
        s.run.enemy[i] = at;
        rdt[at + 2] = slots[i];
        rdt[at + 3] = kinds[i];
        rdt[at + 9] = i ? 0xff : 0;
        int16_t *work = s.run.works[2 + slots[i]];
        work[0] = 1;
        work[PE_RE_MEMBER_ID] = kinds[i];
        work[PE_RE_MEMBER_TYPE] = (int16_t)types[i];
        work[PE_RE_MEMBER_POS_X] = (int16_t)(i ? -32000 : 0);   /* 7-04 parks the arms away from G */
        work[PE_RE_MEMBER_NFLOOR] = i ? 3 : 0;
    }
    s.run.works[2][PE_RE_MEMBER_SCE_FREE0] = 1;                /* G's command hands it over */
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 1, 0, 4);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    s.logic = pe_imp_logic_finish(builder);
    CHECK(s.logic);
    CHECK(!pe_imp_add_enemy_kind("re2", 0x36, "enemy/em36") && !pe_imp_add_enemy_kind("re2", 0x37, "enemy/em37"));
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    PeReBossFight fight;
    CHECK(rules->boss(&s, &fight) && fight.lead.kind == 0x36 && fight.lead.slot == 0);
    PeReBattle b;
    CHECK(pe_re_mount_seat("re2", 0x37, 0, 1, 0x36, 0) == 0 && pe_re_mount_seat("re2", 0x37, 0, 4, 0x36, 0) == 3);
    CHECK(pe_re_mount_seat("re2", 0x37, 0, 5, 0x36, 0) < 0 && pe_re_mount_seat("re2", 0x37, 1, 2, 0x36, 0) == 1);
    CHECK(pe_re_mount_seat("re2", 0x37, 8, 2, 0x36, 0) < 0);   /* (Type 8: an arm's own boxes) */
    CHECK(pe_re_mount_seat("re2", 0x37, 0, 1, 0x28, 0) < 0 && pe_re_mount_seat("re2", 0x37, 0, 0, 0x36, 0) < 0);
    pe_re_battle_init(&b);
    CHECK(!pe_re_battle_begin(&b, &s, rules, &fight.lead, view));
    CHECK(b.boss_fight && b.initial_count == 5 && b.initial_slots[0] == 0);
    for (int k = 1; k < 5; ++k) CHECK(b.foe[k].state == PE_RE_BATTLE_FOE_JOINED);
    CHECK(b.foe[5].state == PE_RE_BATTLE_FOE_NONE && b.foe[6].state == PE_RE_BATTLE_FOE_NONE);
    pe_re_battle_end(&b, &s, 0);
    free(s.logic);
}

/* The one melee weapon in a slot of its own (inventory doc 13.3): Attack per preset from the game's pack, an
 * extra bag slot while carried, made when none, the first one kept, and only it locked. */
static void test_melee_slot(void) {
    const int saved = pe_re_tuning_get_preset();
    const int want[PE_RE_TUNING_PRESETS] = {22, 22, 18};   /* the sim's club 22 x baton_scale 1.0, 1.0, 0.8 */
    for (int p = 0; p < PE_RE_TUNING_PRESETS; p++) {
        pe_re_tuning_set_preset(p);
        CHECK(pe_re_melee_attack("re2") == want[p]);
        CHECK(pe_re_tuning_for("re2", p)->melee_attack == want[p]);
        CHECK(pe_re_tuning_for("re2", p)->starter_attack == 11 && pe_re_tuning_for("re9", p)->starter_attack == 0);
    }
    pe_re_tuning_set_preset(PE_RE_TUNING_PE_RPG);
    const uint8_t none[4] = {0, 0, 0, 0}, two[4] = {0, 1, 0, 1};
    PeReMeleePlan plan = pe_re_melee_plan("re2", none, 4);
    CHECK(plan.action == PE_RE_MELEE_MAKE && plan.at == -1 && plan.attack == 22 && plan.extra_slots == 1);
    CHECK(!pe_re_melee_locked(&plan, 0));
    plan = pe_re_melee_plan("re2", NULL, 0);                 /* an empty bag still gets one */
    CHECK(plan.action == PE_RE_MELEE_MAKE && plan.extra_slots == 1);
    plan = pe_re_melee_plan("re2", two, 4);                  /* the first is the slot's; the other is an item */
    CHECK(plan.action == PE_RE_MELEE_KEEP && plan.at == 1 && plan.extra_slots == 1);
    CHECK(pe_re_melee_locked(&plan, 1) && !pe_re_melee_locked(&plan, 3) && !pe_re_melee_locked(&plan, -1));
    plan = pe_re_melee_plan("re3", two, 4);                  /* a game with no melee slot changes nothing */
    CHECK(plan.action == PE_RE_MELEE_OFF && plan.at == -1 && plan.attack == 0 && plan.extra_slots == 0);
    CHECK(!pe_re_melee_locked(&plan, 1) && !pe_re_melee_locked(NULL, 1));
    CHECK(pe_re_melee_attack(NULL) == 0);
    pe_re_tuning_set_preset(saved);
}

/* Inventory build step 4: the HP cut and the level band's lower half (doc 13.4) */
static void test_level_band(void) {
    const PeReCombatTuning *classic = pe_re_tuning_for("re2", PE_RE_TUNING_CLASSIC);
    const PeReCombatTuning *rpg = pe_re_tuning_for("re2", PE_RE_TUNING_PE_RPG);
    const PeReCombatTuning *hard = pe_re_tuning_for("re2", PE_RE_TUNING_SURVIVAL_HARD);
    static const float rpg_cut[PE_RE_TUNING_STAGES] = {0.94f, 0.91f, 0.84f, 0.79f, 0.77f, 0.71f, 0.69f, 0.69f};
    static const float hard_cut[PE_RE_TUNING_STAGES] = {0.94f, 0.89f, 0.84f, 0.79f, 0.78f, 0.74f, 0.74f, 0.74f};
    for (int st = 0; st < PE_RE_TUNING_STAGES; st++) {
        CHECK(rpg->hp_cut[st] == rpg_cut[st] && hard->hp_cut[st] == hard_cut[st] && classic->hp_cut[st] == 0.0f);
        CHECK(classic->expected_level[st] == 0);
    }
    /* the middle of a stage: stage 1 from level 1 to 7, stage 3 from 13 to 18 */
    CHECK(pe_re_tuning_expected_level(rpg, 0) == 4.0f && pe_re_tuning_expected_level(rpg, 2) == 15.5f);
    CHECK(pe_re_tuning_expected_level(rpg, 99) == 33.0f && pe_re_tuning_expected_level(classic, 2) == 0.0f);
    /* RPG: 3 levels either side change nothing, then 5% a level, at most 25%; nothing above the band */
    CHECK(pe_re_tuning_band_scale(rpg, 2, 13) == 1.0f && pe_re_tuning_band_scale(rpg, 2, 30) == 1.0f);
    CHECK(fabsf(pe_re_tuning_band_scale(rpg, 2, 12) - 0.975f) < 1e-5f);
    CHECK(fabsf(pe_re_tuning_band_scale(rpg, 2, 8) - 0.775f) < 1e-5f);
    CHECK(fabsf(pe_re_tuning_band_scale(rpg, 2, 3) - 0.75f) < 1e-5f);
    CHECK(pe_re_tuning_band_scale(rpg, 0, 1) == 1.0f);       /* stage 1's band starts at level 1 */
    CHECK(pe_re_tuning_band_scale(rpg, 2, 0) == 1.0f);       /* level not known: no band */
    /* Hard: narrower (2) and weaker (4% a level, at most 15%); Classic and other games: none */
    CHECK(fabsf(pe_re_tuning_band_scale(hard, 2, 12) - 0.94f) < 1e-5f);
    CHECK(fabsf(pe_re_tuning_band_scale(hard, 2, 3) - 0.85f) < 1e-5f);
    CHECK(pe_re_tuning_band_scale(classic, 2, 3) == 1.0f && pe_re_tuning_band_scale(NULL, 2, 3) == 1.0f);
    CHECK(pe_re_tuning_band_scale(pe_re_tuning_active("re3"), 2, 3) == 1.0f);
    /* together: HP x stage scale x cut x band; EXP never changes with the level (no catch-up) */
    int hp = 0, exp = 0, hp_in = 0, exp_in = 0;
    pe_re_tuning_enemy_stats_at(rpg, 2, 0, 8, 100, 10, &hp, &exp);
    pe_re_tuning_enemy_stats_at(rpg, 2, 0, 16, 100, 10, &hp_in, &exp_in);
    CHECK(hp == 146 && hp_in == 188 && exp == 35 && exp_in == 35);
    pe_re_tuning_enemy_stats_at(rpg, 5, 1, 1, 900, 150, &hp, &exp);  /* bosses too, down to the cap */
    CHECK(hp == 1629 && exp == 43500);
    pe_re_tuning_enemy_stats_at(classic, 5, 1, 1, 900, 150, &hp, &exp);
    CHECK(hp == 2340 && exp == 150);
}

/* Inventory build step 3: the BP shop's prices, bag cap and kill BP per preset (doc 13.3) */
static void test_bp_shop(void) {
    const int saved = pe_re_tuning_get_preset();
    static const int gun[PE_RE_TUNING_PRESETS] = {0, 100, 150}, melee[PE_RE_TUNING_PRESETS] = {0, 50, 75};
    static const int cap[PE_RE_TUNING_PRESETS] = {0, 20, 16};
    for (int p = 0; p < PE_RE_TUNING_PRESETS; p++) {
        pe_re_tuning_set_preset(p);
        CHECK(pe_re_shop_price("re2", PE_RE_BUY_GUN_ATTACK) == gun[p]);
        CHECK(pe_re_shop_price("re2", PE_RE_BUY_MELEE_ATTACK) == melee[p]);
        CHECK(pe_re_shop_price("re2", PE_RE_BUY_CAPACITY) == gun[p]);    /* bag steps cost what gun points do */
        CHECK(pe_re_shop_price("re2", PE_RE_BUY_OTHER) == gun[p]);
        CHECK(pe_re_shop_open("re2") == (p != PE_RE_TUNING_CLASSIC));
        CHECK(pe_re_tuning_for("re2", p)->bag_cap == cap[p]);
        CHECK(pe_re_shop_bag_ok("re2", cap[p]) == (p != PE_RE_TUNING_CLASSIC));
        CHECK(!pe_re_shop_bag_ok("re2", cap[p] + 1));                    /* past the cap, and Classic: never */
        /* kills: the pack's guesses where there's a shop, Hard paying what RPG pays; Classic none */
        CHECK(pe_re_kill_points("re2", 0x10) == (p ? 12 : 0) && pe_re_kill_points("re2", 0x1F) == (p ? 12 : 0));
        CHECK(pe_re_kill_points("re2", 0x22) == (p ? 40 : 0) && pe_re_kill_points("re2", 0x24) == (p ? 60 : 0));
        CHECK(pe_re_kill_points("re2", 0x2A) == (p ? 100 : 0) && pe_re_kill_points("re2", 0x30) == (p ? 400 : 0));
        CHECK(pe_re_kill_points("re2", 0x36) == (p ? 500 : 0));
    }
    pe_re_tuning_set_preset(PE_RE_TUNING_PE_RPG);
    CHECK(pe_re_shop_price("re2", PE_RE_BUY_KINDS) == 0 && pe_re_shop_price("re2", -1) == 0);
    CHECK(pe_re_kill_points("re2", 0x35) == 0 && pe_re_kill_points("re2", -1) == 0);   /* a part: no kill */
    /* a game with no pack has no shop and pays nothing */
    CHECK(!pe_re_shop_open("re3") && pe_re_shop_price("re3", PE_RE_BUY_GUN_ATTACK) == 0);
    CHECK(!pe_re_shop_bag_ok("re3", 10) && pe_re_kill_points("re3", 0x10) == 0);
    CHECK(!pe_re_shop_open(NULL) && pe_re_kill_points(NULL, 0x10) == 0);
    pe_re_tuning_set_preset(saved);
}

/* A level-up leaves the bag alone (pe_re_level_bag.h; Chris 2026-12-31: only BP or the Side Pack grows it):
 * on every RE2 preset and the neutral profile, the bag stat PE's level-up adds to is put back once the new level
 * is written, and only then; nothing is touched while no game is played. */
static void test_level_bag(void) {
    const int saved = pe_re_tuning_get_preset();
    for (int p = 0; p < PE_RE_TUNING_PRESETS; p++) {
        pe_re_tuning_set_preset(p);
        CHECK(!pe_re_tuning_active("re2")->host_level_bag);
        PeReLevelBag w;
        pe_re_level_bag_begin(&w, "re2", 6, 40);
        CHECK(pe_re_level_bag_step(&w, 6, 40, 1) == -1);   /* the EXP panel counts up: nothing written yet */
        CHECK(pe_re_level_bag_step(&w, 6, 40, 1) == -1);
        CHECK(pe_re_level_bag_step(&w, 8, 60, 1) == 40);   /* two levels written with +20: back to 40 */
        CHECK(pe_re_level_bag_step(&w, 8, 60, 1) == -1);   /* once only: a later BP step stays */
        CHECK(pe_re_level_bag_step(&w, 9, 70, 0) == -1);
        /* a fight with no level gained: nothing done, and the watch ends with the fight */
        pe_re_level_bag_begin(&w, "re2", 8, 40);
        CHECK(pe_re_level_bag_step(&w, 8, 40, 1) == -1 && pe_re_level_bag_step(&w, 8, 40, 0) == -1);
        CHECK(pe_re_level_bag_step(&w, 9, 50, 0) == -1);   /* a later change isn't the level-up's */
        /* the new level is written while the field runs: still put back */
        pe_re_level_bag_begin(&w, "re2", 3, 10);
        CHECK(pe_re_level_bag_step(&w, 4, 20, 0) == 10);
        /* a level written with the bag stat not grown (the host's own cap): left as it is */
        pe_re_level_bag_begin(&w, "re2", 3, 90);
        CHECK(pe_re_level_bag_step(&w, 4, 90, 1) == -1);
    }
    /* a game with no pack (the neutral profile) is RE-Play's too: no bag from a level-up */
    PeReLevelBag w;
    pe_re_level_bag_begin(&w, "re3", 2, 30);
    CHECK(pe_re_level_bag_step(&w, 3, 40, 1) == 30);
    /* nothing played: PE's own level-up stands */
    pe_re_level_bag_begin(&w, NULL, 2, 30);
    CHECK(pe_re_level_bag_step(&w, 3, 40, 1) == -1);
    CHECK(pe_re_level_bag_step(NULL, 3, 40, 1) == -1);
    pe_re_level_bag_begin(NULL, "re2", 2, 30);   /* no crash */
    pe_re_tuning_set_preset(saved);
}

/* The rare bullet drop (pe_re_drops.h, inventory design 11.2): per preset how often, only ammo for a gun
 * Aya carries, never anything outside the pack's table; and RE-Play turns the host's extras off. */
static int carried_all(uint16_t item, void *user) { (void)item, (void)user; return 1; }
static int carried_none(uint16_t item, void *user) { (void)item, (void)user; return 0; }
static int carried_one(uint16_t item, void *user) { return item == *(const uint16_t *)user; }
static void test_rare_drop(void) {
    const int saved = pe_re_tuning_get_preset();
    static const unsigned expect_one_in[PE_RE_TUNING_PRESETS] = {0, 30, 60};
    enum { KILLS = 60000 };
    for (int p = 0; p < PE_RE_TUNING_PRESETS; p++) {
        pe_re_tuning_set_preset(p);
        const PeReCombatTuning *t = pe_re_tuning_active("re2");
        CHECK(t->drop_one_in == expect_one_in[p]);
        CHECK(!t->host_rewards && !t->host_shop);        /* no PE extras, no Requisition on any preset */
        uint32_t rng = 1234u + (uint32_t)p;
        unsigned drops = 0, by_item[3] = {0}, rounds = 0;
        for (int k = 0; k < KILLS; k++) {
            PeReDrop d;
            if (!pe_re_drop_roll_game("re2", &rng, carried_all, NULL, &d)) continue;
            drops++, rounds += d.rounds;
            if (d.item == 0x14) { by_item[0]++; CHECK(d.rounds >= 4 && d.rounds <= 8); }
            else if (d.item == 0x15) { by_item[1]++; CHECK(d.rounds >= 2 && d.rounds <= 3); }
            else if (d.item == 0x16) { by_item[2]++; CHECK(d.rounds >= 1 && d.rounds <= 2); }
            else CHECK(!"a drop outside RE2's table");
        }
        if (!expect_one_in[p]) { CHECK(drops == 0); continue; }   /* Classic: RE2 drops nothing */
        const unsigned want = KILLS / expect_one_in[p];
        CHECK(drops > want * 85 / 100 && drops < want * 115 / 100);
        CHECK(by_item[0] > by_item[1] && by_item[1] > by_item[2]);   /* mostly handgun bullets */
        CHECK(by_item[0] * 100 / drops > 55 && by_item[0] * 100 / drops < 78);   /* 6 of 9 */
        /* nothing for a player with no gun; only the carried gun's ammo when she has one gun */
        uint32_t r2 = 99u;
        for (int k = 0; k < 3000; k++) {
            PeReDrop d;
            CHECK(!pe_re_drop_roll_game("re2", &r2, carried_none, NULL, &d));
        }
        const uint16_t magnum = 0x16;
        unsigned only = 0;
        for (int k = 0; k < 6000; k++) {
            PeReDrop d;
            if (pe_re_drop_roll_game("re2", &r2, carried_one, (void *)&magnum, &d)) { only++; CHECK(d.item == magnum); }
        }
        CHECK(only > 0);
    }
    /* a made-up game's table: always, one entry, rounds fixed; a 0 chance or an empty table never */
    static const PeReDropEntry mine[] = {{0x77, 5, 5, 1}};
    const PeReDropRules rules = {mine, 1};
    uint32_t rng = 0;   /* a 0 seed still runs */
    PeReDrop d = {0, 0};
    CHECK(pe_re_drop_roll(&rules, 1, &rng, NULL, NULL, &d) && d.item == 0x77 && d.rounds == 5 && rng != 0);
    CHECK(!pe_re_drop_roll(&rules, 0, &rng, NULL, NULL, &d));
    const PeReDropRules empty = {NULL, 0};
    CHECK(!pe_re_drop_roll(&empty, 1, &rng, NULL, NULL, &d) && !pe_re_drop_roll(NULL, 1, &rng, NULL, NULL, &d));
    /* a game without a pack, or the neutral profile: no drop, no host extras */
    pe_re_tuning_set_preset(PE_RE_TUNING_PE_RPG);
    CHECK(!pe_re_drop_roll_game("re3", &rng, carried_all, NULL, &d) && !pe_re_drop_roll_game(NULL, &rng, carried_all, NULL, &d));
    CHECK(!pe_re_tuning_active("re3")->host_rewards && !pe_re_tuning_active("re3")->host_shop);
    pe_re_tuning_set_preset(saved);
}

/* Assist: shares of what the game and the preset give, never nothing, and Off as before */
static void test_assist(void) {
    const int saved = pe_re_tuning_get_preset();
    int *level = pe_re_assist_level();
    CHECK(*level == PE_RE_ASSIST_OFF && !strcmp(pe_re_assist_name(0), "Off") && !strcmp(pe_re_assist_name(1), "Easier") &&
          !strcmp(pe_re_assist_name(2), "Very easy"));
    pe_re_tuning_set_preset(PE_RE_TUNING_CLASSIC);
    for (int i = 0; i < 300; i++) CHECK(pe_re_assist_hurt(i) == i && pe_re_assist_foe_life(i) == i && pe_re_assist_gap((unsigned)i) == (unsigned)i);
    CHECK(pe_re_assist_clock(2, 0) == 2 && pe_re_assist_clock(1, 1) == 1 && pe_re_ammo_found("re2", 15) == 15);
    int hurt = 100, life = 100, ammo = 100, cap = 250;
    unsigned gap = 100;
    for (*level = 1; *level < PE_RE_ASSIST_LEVELS; ++*level) {      /* each level helps more than the one before */
        CHECK(pe_re_assist_hurt(100) < hurt && pe_re_assist_foe_life(100) < life && pe_re_assist_gap(100) > gap);
        CHECK(pe_re_assist_ammo(100) > ammo && pe_re_ammo_carry_cap("re2", 0x14) > cap);
        hurt = pe_re_assist_hurt(100), life = pe_re_assist_foe_life(100), gap = pe_re_assist_gap(100);
        ammo = pe_re_assist_ammo(100), cap = pe_re_ammo_carry_cap("re2", 0x14);
        CHECK(pe_re_assist_hurt(1) == 1 && !pe_re_assist_hurt(0) && pe_re_assist_hurt(-1) == -1 && pe_re_assist_foe_life(1) == 1);
        CHECK(pe_re_assist_hurt(30000) < 30000 && !pe_re_assist_gap(0) && !pe_re_ammo_found("re2", 0));
        CHECK(!pe_re_assist_clock(1, 1) && !pe_re_assist_clock(0, 0));
        /* a pickup that fit when it held less still fits an empty pocket */
        CHECK(pe_re_ammo_fits("re2", 0x14, 0, pe_re_ammo_found("re2", 250)));
        CHECK(pe_re_ammo_carry_cap("re3", 0x14) == PE_RE_AMMO_CEILING);
    }
    *level = PE_RE_ASSIST_VERY_EASY;
    CHECK(pe_re_assist_clock(2, 0) == 1);
    static const int k_bad[] = {-1, PE_RE_ASSIST_LEVELS, 99};           /* an unknown level helps with nothing */
    for (int i = 0; i < 3; i++) {
        *level = k_bad[i];
        CHECK(pe_re_assist_hurt(50) == 50 && !strcmp(pe_re_assist_name(*level), "Off"));
    }
    *level = PE_RE_ASSIST_OFF;
    pe_re_tuning_set_preset(saved);
}

static void test_combat_tuning(void) {
    const int saved = pe_re_tuning_get_preset();
    CHECK(pe_re_tuning_preset_count() == PE_RE_TUNING_PRESETS);
    CHECK(strcmp(pe_re_tuning_preset_name(PE_RE_TUNING_CLASSIC), "Classic RE2") == 0);
    CHECK(strcmp(pe_re_tuning_preset_name(PE_RE_TUNING_PE_RPG), "RPG Balanced") == 0);
    CHECK(strcmp(pe_re_tuning_preset_name(PE_RE_TUNING_SURVIVAL_HARD), "Survival Hard") == 0);

    /* Unknown games get a neutral 1.0x profile even when RPG preset is selected. */
    pe_re_tuning_set_preset(PE_RE_TUNING_PE_RPG);
    const PeReCombatTuning *other = pe_re_tuning_active("re3");
    int hp = 0, exp = 0;
    pe_re_tuning_enemy_stats(other, 5, 1, 500, 80, &hp, &exp);
    CHECK(hp == 500 && exp == 80 && pe_re_tuning_hearing_scale(other, 0) == 1.0f);

    /* Classic RE2 leaves regular RE2 life, EXP, ammo, and headshots vanilla, while scaling boss HP with Aya's level. */
    const PeReCombatTuning *classic = pe_re_tuning_for("re2", PE_RE_TUNING_CLASSIC);
    pe_re_tuning_enemy_stats(classic, 5, 0, 100, 15, &hp, &exp);
    CHECK(hp == 100 && exp == 15);
    pe_re_tuning_enemy_stats(classic, 5, 1, 900, 150, &hp, &exp);
    CHECK(hp == 2340 && exp == 150 && classic->attack_gap_ticks == 0 && pe_re_tuning_hearing_scale(classic, 0) == 1.0f);
    int hs = 0, decap = 0;
    CHECK(pe_re_tuning_eval_headshot(classic, PE_RE_WCLASS_SHOTGUN, 0, 1, 40, 80, 0, 0, 20, &hs, &decap) == 20);
    CHECK(!hs && !decap);
    /* RE2's own handguns on lickers, near, middle and far, and nobody else's shots or foes */
    CHECK(classic->shot_damage(0x22, 2, 0) == 14 && classic->shot_damage(0x22, 4, 2) == 12 && classic->shot_damage(0x24, 3, 1) == 9);
    CHECK(!classic->shot_damage(0x22, 7, 0) && !classic->shot_damage(0x10, 2, 0) && !classic->shot_damage(0x22, 2, 3));

    /* Parasite Eve RPG: St 1 slows EXP + tighter hearing; St 6 boosts EXP for Liberate + scales boss HP. */
    const PeReCombatTuning *rpg = pe_re_tuning_for("re2", PE_RE_TUNING_PE_RPG);
    /* with the HP cut for PE gun upgrades BP doesn't buy back (inventory doc 13.4): 0.94 at stage 1, 0.71 at 6 */
    pe_re_tuning_enemy_stats(rpg, 0, 0, 80, 13, &hp, &exp);
    CHECK(hp == 113 && exp == 3);
    pe_re_tuning_enemy_stats(rpg, 5, 1, 900, 150, &hp, &exp);
    CHECK(hp == 2173 && exp == 43500);
    CHECK(pe_re_tuning_hearing_scale(rpg, 0) < 0.6f && rpg->attack_gap_ticks == 42);
    CHECK(pe_re_tuning_hearing_scale(rpg, 2) == 0.5f);   /* stage 3: the kennels hear less */
    CHECK(pe_re_tuning_ammo_count(rpg, 15) == 15);

    /* Headshot hit, miss, boss cap, and zombie decapitation. */
    CHECK(pe_re_tuning_eval_headshot(rpg, PE_RE_WCLASS_HANDGUN, 0, 1, 120, 120, 50, 0, 30, &hs, &decap) == 30 && !hs);
    CHECK(pe_re_tuning_eval_headshot(rpg, PE_RE_WCLASS_HANDGUN, 0, 1, 120, 120, 5, 99, 30, &hs, &decap) == 56 && hs && !decap);
    CHECK(pe_re_tuning_eval_headshot(rpg, PE_RE_WCLASS_SHOTGUN, 0, 1, 80, 120, 5, 10, 30, &hs, &decap) == 80 && hs && decap);
    /* Bosses cap the headshot bonus at 65% and can never be decapitated. */
    CHECK(pe_re_tuning_eval_headshot(rpg, PE_RE_WCLASS_RIFLE, 1, 1, 100, 1000, 5, 0, 100, &hs, &decap) == 181 && hs && !decap);

    /* Survival Hard: 0.8x ammo pickup scaling (min 1) and tighter attack_gap. */
    const PeReCombatTuning *hard = pe_re_tuning_for("re2", PE_RE_TUNING_SURVIVAL_HARD);
    CHECK(pe_re_tuning_ammo_count(hard, 15) == 12 && pe_re_tuning_ammo_count(hard, 1) == 1);
    CHECK(hard->attack_gap_ticks == 30);

    /* one foe attacks as before; each more in the fight slows the lot of them */
    CHECK(pe_re_tuning_attack_gap(classic, 24, 1) == 24 && pe_re_tuning_attack_gap(classic, 24, 0) == 24);
    CHECK(pe_re_tuning_attack_gap(classic, 24, 5) == 24 + 4 * 45 && pe_re_tuning_attack_gap(rpg, 24, 3) == 42 + 2 * 45);
    CHECK(pe_re_tuning_attack_gap(hard, 24, 5) == 30 + 4 * 36 && pe_re_tuning_attack_gap(other, 24, 5) == 24);
    CHECK(pe_re_tuning_attack_gap(NULL, 24, 5) == 24);

    /* Ammo carry cap (inventory doc 5.3): RE2's one case slot (Item_max: 250 handgun bullets, 240 bolts) times
     * the preset, never above PE's 999; a pickup that doesn't fit stays whole. */
    static const struct { int preset, bullets, bolts; } k_caps[] = {
        {PE_RE_TUNING_CLASSIC, 250, 240}, {PE_RE_TUNING_PE_RPG, 500, 480}, {PE_RE_TUNING_SURVIVAL_HARD, 250, 240},
    };
    for (size_t i = 0; i < sizeof k_caps / sizeof *k_caps; i++) {
        pe_re_tuning_set_preset(k_caps[i].preset);
        CHECK(pe_re_ammo_carry_cap("re2", 0x14) == k_caps[i].bullets && pe_re_ammo_carry_cap("re2", 0x1D) == k_caps[i].bolts);
        CHECK(pe_re_ammo_fits("re2", 0x14, k_caps[i].bullets - 15, 15) && !pe_re_ammo_fits("re2", 0x14, k_caps[i].bullets - 14, 15));
        CHECK(!pe_re_ammo_fits("re2", 0x14, k_caps[i].bullets + 1, 0));
    }
    CHECK(pe_re_ammo_carry_cap("re3", 0x14) == PE_RE_AMMO_CEILING);        /* a game that gives no stack size */
    CHECK(pe_re_tuning_ammo_cap(NULL, 250) == PE_RE_AMMO_CEILING && pe_re_tuning_ammo_cap(rpg, 0) == PE_RE_AMMO_CEILING);
    CHECK(pe_re_tuning_ammo_cap(rpg, 900) == PE_RE_AMMO_CEILING);          /* 2 x 900 is past 999 */

    pe_re_tuning_set_preset(saved);
}

int main(void) {
    pe_re_tuning_set_preset(PE_RE_TUNING_CLASSIC);   /* RE2's own distances and numbers, unless a test asks for others */
    test_anchor();
    test_round_trip();
    test_battle_scale();
    test_re2_rules();
    test_begin();
    test_player_distance();
    test_join_and_target();
    test_call_button();
    test_pick();
    test_called_only();
    test_adding();
    test_caught();
    test_quiet_steps();
    test_strikers();
    test_tally();
    test_called_fight();
    test_recovery_and_spacing();
    test_actor_transfer();
    test_field_awareness();
    test_noise_and_rejection();
    test_pursuit_and_grace();
    test_live_bystander_pursuit();
    test_bystanders_move_as_in_the_field();
    test_onlookers();
    test_body_stays();
    test_boss_rules();
    test_boss_keeps();
    test_owed_defeats();
    test_fled_wounds();
    test_boss_riders();
    test_combat_tuning();
    test_assist();
    test_melee_slot();
    test_bp_shop();
    test_level_bag();
    test_level_band();
    test_rare_drop();
    puts("RE battle T1-T4, T6-T11 and combat tuning passed");
    return 0;
}
