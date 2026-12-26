#ifndef PE_ENEMY_DAMAGE_H
#define PE_ENEMY_DAMAGE_H
/* Game-neutral electric shock and lost body parts for imported enemies.
 * Pure state machine with no host or game dependencies so it runs in standalone unit tests. */
#include <stdint.h>

enum {
    PE_ELEM_NONE = 0,
    PE_ELEM_SPARK = 1
};

enum {
    PE_LIMB_HEAD  = 1u << 0,
    PE_LIMB_ARM_R = 1u << 1,
    PE_LIMB_ARM_L = 1u << 2,
    PE_LIMB_LEGS  = 1u << 3,
    PE_LIMB_WINGS = 1u << 4
};

typedef struct PeDamageProfile {
    uint16_t spark_frames;      /* how long a shock lasts (battle frames at 30 Hz) */
    /* Bone bitmasks to fold when each limb is severed (0 = cannot lose that limb). */
    uint32_t head_mask, arm_r_mask, arm_l_mask, legs_mask, wings_mask;
    /* HP% thresholds below which a heavy hit can sever limbs (0 = disabled). */
    uint8_t arm_hp_pct, legs_hp_pct;
    /* Behavioral consequences of losing limbs. */
    uint8_t legs_crawl;         /* losing legs forces crawling (35% speed, ankle bite) */
    uint8_t wings_ground;       /* losing wings grounds a flying enemy (lift = 0) */
    uint8_t arms_no_hold;       /* losing both arms disables grabs/holds */
    uint8_t arms_retreat;       /* losing both arms causes enemy to walk backwards away from player */
} PeDamageProfile;

typedef struct PeDamageState {
    uint8_t elem;               /* active PE_ELEM_* */
    uint16_t elem_frames;       /* battle frames left on active element */
    uint32_t limbs;             /* bitmask of PE_LIMB_* lost */
    uint32_t hidden_parts;      /* cumulative bone mask of severed parts */
    uint8_t crawling;           /* 1: legless crawler */
    uint8_t grounded;           /* 1: wingless flyer forced to floor */
    uint8_t no_hold;            /* 1: armless, cannot grab */
    uint8_t retreating;         /* 1: armless enemy walks backwards away from player */
    uint8_t speed_scale_pct;    /* 100 normal, reduced on limb loss */
} PeDamageState;

void pe_enemy_damage_init(PeDamageState *st);

/* Process a hit on an enemy: applies a shock and checks limb severing.
 * Returns bitmask of newly severed PE_LIMB_* (0 if none), and writes newly hidden bone bits to *out_new_parts. */
uint32_t pe_enemy_damage_hit(const PeDamageProfile *prof, PeDamageState *st, int elem, int heavy, int decap,
                             int hp_after, int hp_max, unsigned roll100, uint32_t *out_new_parts);

/* A limb lost by a rule of the enemy's own. The same answers as pe_enemy_damage_hit's. */
uint32_t pe_enemy_damage_sever(const PeDamageProfile *prof, PeDamageState *st, uint32_t limb, uint32_t *out_new_parts);

/* Advance one 30 Hz battle frame of a shock: writes lateral jitter in source units to *out_jitter.
 * Returns active PE_ELEM_* (PE_ELEM_NONE when idle). */
int pe_enemy_damage_tick(const PeDamageProfile *prof, PeDamageState *st, int *out_jitter);

#endif
