/* Unit tests for game-neutral wall/ceiling/ledge combat and sound-hunting (pe_enemy_perch.h) with RE2 profiles. */
#include <assert.h>
#include <stdio.h>
#include "pe_enemy_perch.h"
#include "pe_enemy_perch_re2.h"

static void test_licker_sound_and_ceiling(void) {
    const PePerchProfile *p = pe_re2_perch_profile(0x22);
    assert(p && p->surface == PE_SURFACE_CEILING && p->sound_hunter);
    assert(pe_re2_perch_profile(0x24) == p);

    PePerchState st;
    pe_enemy_perch_init(&st, p);
    PePerchOut out;

    /* Stay quiet and far until sound alert expires: slows to 50% and suppresses leaps. */
    for (int i = 0; i < 100; i++)
        assert(pe_enemy_perch_step(p, &st, 5000, 120, 0, 0, 0, 99, &out) == 0);
    assert(st.heard_frames == 0);
    assert(out.walk_speed_pct == 50 && out.suppress_leap == 1);

    /* Running/gunfire re-alerts immediately, and a low roll starts climbing to the ceiling. */
    st.timer = 0;
    assert(pe_enemy_perch_step(p, &st, 3500, 120, 1, 0, 1, 5, &out) == 1);
    assert((out.events & PE_PERCH_EVT_CLIMBED) && st.phase == PE_PERCH_CLIMB);
    assert(out.walk_speed_pct == 100 && out.suppress_leap == 0);

    /* Climb up to ceiling height, stalk overhead, then drop-pounce onto Aya for 15 damage. */
    int saw_hold = 0, saw_drop_hit = 0, landed = 0;
    for (int i = 0; i < 200; i++) {
        const int dist = st.phase == PE_PERCH_HOLD ? 1200 : 1200;
        pe_enemy_perch_step(p, &st, dist, 120, 1, 0, 0, 50, &out);
        if (st.phase == PE_PERCH_HOLD) saw_hold = 1;
        if (out.events & PE_PERCH_EVT_DROP_HIT) {
            saw_drop_hit = 1;
            assert(out.damage == 15);
        }
        if (out.events & PE_PERCH_EVT_LANDED) {
            landed = 1;
            break;
        }
    }
    assert(saw_hold && saw_drop_hit && landed && st.phase == PE_PERCH_GROUND && st.lift == 0);
}

static void test_spider_ceiling_drip_and_hurt_drop(void) {
    const PePerchProfile *p = pe_re2_perch_profile(0x25);
    assert(p && p->surface == PE_SURFACE_CEILING && p->drip_every > 0);

    PePerchState st;
    pe_enemy_perch_init(&st, p);
    PePerchOut out;
    st.timer = 0;
    assert(pe_enemy_perch_step(p, &st, 2000, 90, 0, 0, 1, 5, &out) == 1);

    int drips = 0, hurt_dropped = 0;
    for (int i = 0; i < 200; i++) {
        const int hurt = (drips >= 1 && st.phase == PE_PERCH_HOLD) ? 1 : 0;
        pe_enemy_perch_step(p, &st, 1500, 90, 0, hurt, 0, 50, &out);
        if (out.events & PE_PERCH_EVT_DRIP) drips++;
        if (hurt && (out.events & PE_PERCH_EVT_DROPPING)) hurt_dropped = 1;
        if (out.events & PE_PERCH_EVT_LANDED) break;
    }
    assert(drips >= 1 && hurt_dropped && st.phase == PE_PERCH_GROUND && st.lift == 0);
}

static void test_moth_wall_rest(void) {
    const PePerchProfile *p = pe_re2_perch_profile(0x3A);
    assert(p && p->surface == PE_SURFACE_WALL && p->patrol_speed_pct == 0);

    PePerchState st;
    pe_enemy_perch_init(&st, p);
    PePerchOut out;
    st.timer = 0;
    assert(pe_enemy_perch_step(p, &st, 2500, 100, 0, 0, 1, 5, &out) == 1);
    while (st.phase == PE_PERCH_CLIMB) pe_enemy_perch_step(p, &st, 2500, 100, 0, 0, 0, 50, &out);
    assert(st.phase == PE_PERCH_HOLD && st.lift == p->perch_lift);
    pe_enemy_perch_step(p, &st, 2500, 100, 0, 0, 0, 50, &out);
    assert(out.move_fwd == 0);
    /* Taking damage knocks it off the wall. */
    pe_enemy_perch_step(p, &st, 2500, 100, 0, 1, 0, 50, &out);
    assert(st.phase == PE_PERCH_DROP && (out.events & PE_PERCH_EVT_DROPPING));
}

static void test_g4_ledges_hop_and_drop(void) {
    const PePerchProfile *p = pe_re2_perch_profile(0x34);
    assert(p && p->surface == PE_SURFACE_LEDGE && p->ledge_hops > 0 && p->drop_damage == 30);

    PePerchState st;
    pe_enemy_perch_init(&st, p);
    PePerchOut out;
    st.timer = 0;
    assert(pe_enemy_perch_step(p, &st, 3500, 150, 0, 0, 1, 5, &out) == 1);

    int hopped = 0, side_moved = 0, drop_hit = 0, landed = 0;
    for (int i = 0; i < 300; i++) {
        /* Keep Aya far during climb/first half of hold so G4 hops ledges first, then bring her under for the drop. */
        const int dist = hopped ? 1200 : 6000;
        pe_enemy_perch_step(p, &st, dist, 150, 0, 0, 0, 50, &out);
        if (out.events & PE_PERCH_EVT_HOPPED) hopped = 1;
        if (st.phase == PE_PERCH_LEAP_LEDGE && !(out.events & PE_PERCH_EVT_HOPPED)) {
            assert(out.move_side != 0);
            side_moved = 1;
        }
        if (out.events & PE_PERCH_EVT_DROP_HIT) {
            drop_hit = 1;
            assert(out.damage == 30);
        }
        if (out.events & PE_PERCH_EVT_LANDED) {
            landed = 1;
            break;
        }
    }
    assert(hopped && side_moved && drop_hit && landed && st.phase == PE_PERCH_GROUND && st.lift == 0);
    assert(pe_re2_perch_profile(0x10) == NULL);
}

static void test_small_spider_and_ivy_ceiling(void) {
    /* Small spider (0x26): climbs ceiling, drops for 1 damage, and swims on sewer water surface. */
    const PePerchProfile *sp = pe_re2_perch_profile(0x26);
    assert(sp && sp->surface == PE_SURFACE_CEILING && sp->drop_damage == 1 && sp->swims == 1);
    PePerchState st;
    PePerchOut out;
    pe_enemy_perch_init(&st, sp);
    assert(pe_enemy_perch_water(sp, &st, -400, 0) == 1 && st.swimming == 1 && st.lift == 390);
    assert(pe_enemy_perch_water(sp, &st, -10, 0) == 0);   /* too shallow to float in */
    assert(pe_enemy_perch_water(sp, &st, -400, 0) == 1);
    assert(pe_enemy_perch_water(sp, &st, 0, 0) == 0 && st.swimming == 0 && st.lift == 0);
    st.timer = 0;
    assert(pe_enemy_perch_step(sp, &st, 1500, 90, 0, 0, 1, 5, &out) == 1);
    int hit = 0;
    for (int i = 0; i < 200; i++) {
        pe_enemy_perch_step(sp, &st, 900, 90, 0, 0, 0, 50, &out);
        if (out.events & PE_PERCH_EVT_DROP_HIT) { hit = 1; assert(out.damage == 1); }
        if (out.events & PE_PERCH_EVT_LANDED) break;
    }
    assert(hit && st.phase == PE_PERCH_GROUND);

    /* Ivy (0x2E) & Poison Ivy (0x39): ceiling drop for 10 damage. */
    const PePerchProfile *ivy = pe_re2_perch_profile(0x2E);
    assert(ivy && ivy == pe_re2_perch_profile(0x39) && ivy->drop_damage == 10);
    pe_enemy_perch_init(&st, ivy);
    st.timer = 0;
    assert(pe_enemy_perch_step(ivy, &st, 1800, 80, 0, 0, 1, 5, &out) == 1);
    hit = 0;
    for (int i = 0; i < 250; i++) {
        pe_enemy_perch_step(ivy, &st, 1200, 80, 0, 0, 0, 50, &out);
        if (out.events & PE_PERCH_EVT_DROP_HIT) { hit = 1; assert(out.damage == 10); }
        if (out.events & PE_PERCH_EVT_LANDED) break;
    }
    assert(hit && st.phase == PE_PERCH_GROUND);

    /* Vine (0x2F): wall-hole emergence & drop for 5 damage. */
    const PePerchProfile *vine = pe_re2_perch_profile(0x2F);
    assert(vine && vine->surface == PE_SURFACE_WALL && vine->drop_damage == 5);
}

int main(void) {
    test_licker_sound_and_ceiling();
    test_spider_ceiling_drip_and_hurt_drop();
    test_moth_wall_rest();
    test_g4_ledges_hop_and_drop();
    test_small_spider_and_ivy_ceiling();
    puts("pe_enemy_perch_test: OK");
    return 0;
}
