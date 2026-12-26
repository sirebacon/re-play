/* RE2's electric shocks and lost body parts by enemy kind; fire and acid are pe_enemy_burn_re2.h's.
 * Bone masks match RE2 EMD part hierarchies (read for behaviour, no RE2 code copied). */
#include "pe_enemy_damage_re2.h"

#include <stddef.h>

/* EM10..EM1F zombies: the head is part 8 and the legs 2 to 7 (EM10.C Em10_dm05). Losing legs forces crawling.
 * Their arms have rules of their own (pe_enemy_limbs_re2.h). */
static const PeDamageProfile k_zombie_dmg = {
    .spark_frames = 36,
    .head_mask = (1u << 8),
    .legs_mask = 0xFCu,
    .legs_hp_pct = 45,
    .legs_crawl = 1,
};

/* EM20 dog & EM21 crow: no dismemberment. */
static const PeDamageProfile k_beast_dmg = {
    .spark_frames = 30,
};

/* EM22 / EM24 lickers. */
static const PeDamageProfile k_licker_dmg = {
    .spark_frames = 36,
};

/* EM25 giant spider: its legs go one at a time (pe_re2_spider_leg). */
static const PeDamageProfile k_spider_dmg = {
    .spark_frames = 30,
};

/* EM2E / EM39 ivy: loses arms (parts 3..8) below 55% HP and stops grabbing. */
static const PeDamageProfile k_ivy_dmg = {
    .spark_frames = 30,
    .arm_r_mask = (1u << 3) | (1u << 4) | (1u << 5),
    .arm_l_mask = (1u << 6) | (1u << 7) | (1u << 8),
    .arm_hp_pct = 55,
    .arms_no_hold = 1,
    .arms_retreat = 1,
};

/* EM3A giant moth: fire takes its wings, parts 3 to 6 (Em3a_dmg_fire20), and it fights on the ground. */
static const PeDamageProfile k_moth_dmg = {
    .spark_frames = 30,
    .wings_mask = 0x78u,
    .wings_ground = 1,
};

const PeDamageProfile *pe_re2_damage_profile(int kind) {
    if (kind >= 0x10 && kind <= 0x1F) return &k_zombie_dmg;
    switch (kind) {
    case 0x20: case 0x21: case 0x26: case 0x2F: return &k_beast_dmg;
    case 0x22: case 0x24: return &k_licker_dmg;
    case 0x25: return &k_spider_dmg;
    case 0x2E: case 0x39: return &k_ivy_dmg;
    case 0x3A: return &k_moth_dmg;
    default: return NULL;
    }
}
