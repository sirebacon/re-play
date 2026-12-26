/* Standalone unit tests for game-neutral electric shocks and lost body parts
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

    uint32_t parts = 0;
    /* Spark shocks and produces alternating lateral jitter. */
    pe_enemy_damage_hit(p, &st, PE_ELEM_SPARK, 0, 0, 160, 200, 99, &parts);
    int j1 = 0, j2 = 0;
    assert(pe_enemy_damage_tick(p, &st, &j1) == PE_ELEM_SPARK && j1 != 0);
    assert(pe_enemy_damage_tick(p, &st, &j2) == PE_ELEM_SPARK && j2 == -j1);
    for (int f = 2; f < p->spark_frames; f++) pe_enemy_damage_tick(p, &st, &j1);
    assert(st.elem == PE_ELEM_NONE && pe_enemy_damage_tick(p, &st, &j1) == PE_ELEM_NONE && !j1);

    /* Generic heavy hits do not sever zombie legs (RE2's near shotgun does, Em10_dm02 in pe_enemy_limbs_re2);
     * explicit pe_enemy_damage_sever still puts zombie into crawl mode (35% speed). */
    assert(!pe_enemy_damage_hit(p, &st, PE_ELEM_NONE, 1, 0, 60, 200, 10, &parts));
    uint32_t legs = pe_enemy_damage_sever(p, &st, PE_LIMB_LEGS, &parts);
    assert((legs & PE_LIMB_LEGS) && st.crawling == 1 && st.speed_scale_pct == 35);
    assert((parts & p->legs_mask) == p->legs_mask);
    assert(p->legs_mask == 0xFC && !(parts & 0x7E00));   /* EM10.C: 2-4 and 5-7 the legs, 9-14 the arms */

    /* A decapitating headshot takes the head. */
    uint32_t head = pe_enemy_damage_hit(p, &st, PE_ELEM_NONE, 1, 1, 0, 200, 50, &parts);
    assert(head == PE_LIMB_HEAD && (parts & p->head_mask) == p->head_mask);
}

static void test_moth_spider_ivy_and_bosses(void) {
    /* Giant moth (0x3A) loses its wings (parts 3 to 6) and drops to ground. */
    const PeDamageProfile *moth = pe_re2_damage_profile(0x3A);
    assert(moth != NULL);
    PeDamageState ms;
    pe_enemy_damage_init(&ms);
    uint32_t parts = 0;
    uint32_t lost = pe_enemy_damage_hit(moth, &ms, PE_ELEM_NONE, 1, 0, 20, 200, 0, &parts);
    assert(!lost);                    /* a heavy round takes none */
    lost = pe_enemy_damage_sever(moth, &ms, PE_LIMB_WINGS, &parts);
    assert((lost & PE_LIMB_WINGS) && ms.grounded == 1 && parts == 0x78);
    assert(!pe_enemy_damage_sever(moth, &ms, PE_LIMB_WINGS, &parts));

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
