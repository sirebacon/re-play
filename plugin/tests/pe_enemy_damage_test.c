/* Standalone unit tests for game-neutral elemental reactions (fire, acid, spark) and lost body parts
 * (plugin/enemy/pe_enemy_damage.c) and RE2's per-kind profiles (pe_enemy_damage_re2.c). */
#include <assert.h>
#include <stdio.h>

#include "pe_enemy_damage.h"
#include "pe_enemy_damage_re2.h"

static void test_zombie_elements_and_limbs(void) {
    const PeDamageProfile *p = pe_re2_damage_profile(0x10);
    assert(p != NULL);
    PeDamageState st;
    pe_enemy_damage_init(&st);
    assert(st.speed_scale_pct == 100);

    /* Fire ignites, slows to 75%, and deals periodic DoT every 15 frames. */
    uint32_t parts = 0;
    pe_enemy_damage_hit(p, &st, PE_ELEM_FIRE, 0, 0, 180, 200, 99, &parts);
    assert(st.elem == PE_ELEM_FIRE && st.elem_frames == p->burn_frames && st.speed_scale_pct == 75);
    int total_dot = 0, jitter = 0;
    for (int f = 0; f < 90; f++) {
        int dot = 0;
        pe_enemy_damage_tick(p, &st, 200, &dot, &jitter);
        assert(jitter == 0);
        total_dot += dot;
    }
    assert(total_dot > 0 && st.elem == PE_ELEM_NONE && st.speed_scale_pct == 100);

    /* Spark shocks and produces alternating lateral jitter. */
    pe_enemy_damage_hit(p, &st, PE_ELEM_SPARK, 0, 0, 160, 200, 99, &parts);
    int dot = 0, j1 = 0, j2 = 0;
    assert(pe_enemy_damage_tick(p, &st, 200, &dot, &j1) == PE_ELEM_SPARK && j1 != 0);
    assert(pe_enemy_damage_tick(p, &st, 200, &dot, &j2) == PE_ELEM_SPARK && j2 == -j1);

    /* Breaking free from a zombie grab can tear off its right arm. */
    uint32_t torn = pe_enemy_damage_break_free(p, &st, 10, &parts);
    assert(torn == PE_LIMB_ARM_R && (parts & p->arm_r_mask) == p->arm_r_mask);

    /* Heavy hit below 45% HP blows off legs and puts zombie into crawl mode (35% speed). */
    uint32_t legs = pe_enemy_damage_hit(p, &st, PE_ELEM_NONE, 1, 0, 60, 200, 10, &parts);
    assert((legs & PE_LIMB_LEGS) && st.crawling == 1 && st.speed_scale_pct == 35);
    assert((parts & p->legs_mask) == p->legs_mask);

    /* Decapitation headshot severs head bone and spawns rolling head physics. */
    uint32_t head = pe_enemy_damage_hit(p, &st, PE_ELEM_NONE, 1, 1, 0, 200, 50, &parts);
    assert(head == PE_LIMB_HEAD && (parts & p->head_mask) == p->head_mask);
    int slot = pe_enemy_severed_spawn(&st, PE_LIMB_HEAD, 0, -1400, 0, 60, -80, 20);
    assert(slot == 0 && st.severed[0].active);
    for (int f = 0; f < 40; f++) assert(pe_enemy_severed_step(&st, 0) == 1);
    assert(st.severed[0].y == 0 && st.severed[0].bounces >= 1 && st.severed[0].x > 200);
}

static void test_moth_spider_ivy_and_bosses(void) {
    /* Giant moth (0x3A) loses wings on fire hit below 55% HP and drops to ground. */
    const PeDamageProfile *moth = pe_re2_damage_profile(0x3A);
    assert(moth != NULL);
    PeDamageState ms;
    pe_enemy_damage_init(&ms);
    uint32_t parts = 0;
    uint32_t lost = pe_enemy_damage_hit(moth, &ms, PE_ELEM_FIRE, 0, 0, 80, 200, 99, &parts);
    assert((lost & PE_LIMB_WINGS) && ms.grounded == 1 && (parts & moth->wings_mask) == moth->wings_mask);

    /* Giant spider (0x25) loses legs below 60% HP and slows to 65%. */
    const PeDamageProfile *spider = pe_re2_damage_profile(0x25);
    assert(spider != NULL);
    PeDamageState ss;
    pe_enemy_damage_init(&ss);
    lost = pe_enemy_damage_hit(spider, &ss, PE_ELEM_NONE, 1, 0, 100, 200, 10, &parts);
    assert((lost & PE_LIMB_LEGS) && !ss.crawling && ss.speed_scale_pct == 65);

    /* Ivy (0x2E) loses both arms on heavy hits below 55% HP and can no longer hold Aya. */
    const PeDamageProfile *ivy = pe_re2_damage_profile(0x2E);
    assert(ivy != NULL);
    PeDamageState is;
    pe_enemy_damage_init(&is);
    assert(pe_enemy_damage_hit(ivy, &is, PE_ELEM_NONE, 1, 0, 90, 200, 10, &parts) == PE_LIMB_ARM_R);
    assert(!is.no_hold && !is.retreating);
    assert(pe_enemy_damage_hit(ivy, &is, PE_ELEM_NONE, 1, 0, 70, 200, 10, &parts) == PE_LIMB_ARM_L);
    assert(is.no_hold == 1 && is.retreating == 1);

    /* Bosses (Mr. X, Super Tyrant, G forms, Alligator) are immune. */
    assert(pe_re2_damage_profile(0x23) == NULL);
    assert(pe_re2_damage_profile(0x2A) == NULL);
    assert(pe_re2_damage_profile(0x30) == NULL);
    assert(pe_re2_damage_profile(0x36) == NULL);
}

int main(void) {
    test_zombie_elements_and_limbs();
    test_moth_spider_ivy_and_bosses();
    puts("enemy damage ok");
    return 0;
}
