/* RE2's elemental reactions (fire, acid, electricity) and lost body parts by enemy kind.
 * Bone masks match RE2 EMD part hierarchies (read for behaviour, no RE2 code copied). */
#include "pe_enemy_damage_re2.h"

#include <stddef.h>

/* EM10..EM1F zombies: head (part 8), right arm (2,3,4), left arm (5,6,7), lower legs (10,11,13,14).
 * Breaking free from a grab has a 25% chance to tear off an arm. Losing legs forces crawling. */
static const PeDamageProfile k_zombie_dmg = {
    .burn_frames = 90, .burn_dot_pct = 4,
    .acid_frames = 60, .acid_dot_pct = 5,
    .spark_frames = 36,
    .head_mask = (1u << 8),
    .arm_r_mask = (1u << 2) | (1u << 3) | (1u << 4),
    .arm_l_mask = (1u << 5) | (1u << 6) | (1u << 7),
    .legs_mask = (1u << 10) | (1u << 11) | (1u << 13) | (1u << 14),
    .arm_hp_pct = 65, .legs_hp_pct = 45,
    .legs_crawl = 1,
    .break_free_arm_pct = 25,
};

/* EM20 dog & EM21 crow: ordinary elemental reactions, no dismemberment. */
static const PeDamageProfile k_beast_dmg = {
    .burn_frames = 75, .burn_dot_pct = 4,
    .acid_frames = 60, .acid_dot_pct = 5,
    .spark_frames = 30,
};

/* EM22 / EM24 lickers: especially vulnerable to acid rounds (higher acid DoT) and spark shock. */
static const PeDamageProfile k_licker_dmg = {
    .burn_frames = 75, .burn_dot_pct = 4,
    .acid_frames = 75, .acid_dot_pct = 7,
    .spark_frames = 36,
};

/* EM25 giant spider: burns well, loses rear legs (parts 10,11,14,15) on heavy hits below 60% HP. */
static const PeDamageProfile k_spider_dmg = {
    .burn_frames = 90, .burn_dot_pct = 5,
    .acid_frames = 60, .acid_dot_pct = 5,
    .spark_frames = 30,
    .legs_mask = (1u << 10) | (1u << 11) | (1u << 14) | (1u << 15),
    .legs_hp_pct = 60,
    .legs_slow_pct = 65,
};

/* EM2E / EM39 ivy: highly vulnerable to fire, loses arms (parts 3..8) below 55% HP and stops grabbing. */
static const PeDamageProfile k_ivy_dmg = {
    .burn_frames = 105, .burn_dot_pct = 6,
    .acid_frames = 60, .acid_dot_pct = 4,
    .spark_frames = 30,
    .arm_r_mask = (1u << 3) | (1u << 4) | (1u << 5),
    .arm_l_mask = (1u << 6) | (1u << 7) | (1u << 8),
    .arm_hp_pct = 55,
    .arms_no_hold = 1,
    .arms_retreat = 1,
};

/* EM3A giant moth: burns well, loses wings (parts 3,4) below 55% HP and drops to fight on the ground. */
static const PeDamageProfile k_moth_dmg = {
    .burn_frames = 90, .burn_dot_pct = 5,
    .acid_frames = 60, .acid_dot_pct = 5,
    .spark_frames = 30,
    .wings_mask = (1u << 3) | (1u << 4),
    .wings_hp_pct = 55,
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
