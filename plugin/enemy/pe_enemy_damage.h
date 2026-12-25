#ifndef PE_ENEMY_DAMAGE_H
#define PE_ENEMY_DAMAGE_H
/* Game-neutral elemental reactions (fire, acid, electricity) and lost body parts for imported enemies.
 * Pure state machine with no host or game dependencies so it runs in standalone unit tests. */
#include <stdint.h>

enum {
    PE_ELEM_NONE = 0,
    PE_ELEM_FIRE = 1,
    PE_ELEM_ACID = 2,
    PE_ELEM_SPARK = 3
};

enum {
    PE_LIMB_HEAD  = 1u << 0,
    PE_LIMB_ARM_R = 1u << 1,
    PE_LIMB_ARM_L = 1u << 2,
    PE_LIMB_LEGS  = 1u << 3,
    PE_LIMB_WINGS = 1u << 4
};

typedef struct PeDamageProfile {
    /* Elemental durations (battle frames at 30 Hz) and DoT per 15-frame tick (% of max HP, 0 = immune). */
    uint16_t burn_frames, acid_frames, spark_frames;
    uint8_t burn_dot_pct, acid_dot_pct;
    /* Bone bitmasks to fold when each limb is severed (0 = cannot lose that limb). */
    uint32_t head_mask, arm_r_mask, arm_l_mask, legs_mask, wings_mask;
    /* HP% thresholds below which a heavy or elemental hit can sever limbs (0 = disabled). */
    uint8_t arm_hp_pct, legs_hp_pct, wings_hp_pct;
    /* Behavioral consequences of losing limbs. */
    uint8_t legs_crawl;         /* losing legs forces crawling (35% speed, ankle bite) */
    uint8_t legs_slow_pct;      /* speed % after losing legs when !legs_crawl (0 = 100%) */
    uint8_t wings_ground;       /* losing wings grounds a flying enemy (lift = 0) */
    uint8_t arms_no_hold;       /* losing both arms disables grabs/holds */
    uint8_t arms_retreat;       /* losing both arms causes enemy to walk backwards away from player */
    uint8_t break_free_arm_pct; /* % chance breaking free from a hold tears off an arm */
} PeDamageProfile;

enum { PE_SEVERED_MAX = 4 };

typedef struct PeSeveredPart {
    uint8_t active;
    uint32_t limb;              /* PE_LIMB_* */
    int32_t x, y, z;            /* room units (y grows downward) */
    int16_t vx, vy, vz;         /* units per 30 Hz frame */
    int16_t rot_x, rot_z;       /* tumble/roll angles (4096 = full turn) */
    int16_t spin_x, spin_z;     /* angular velocity per frame */
    uint8_t bounces;
    uint16_t age;
} PeSeveredPart;

typedef struct PeDamageState {
    uint8_t elem;               /* active PE_ELEM_* */
    uint16_t elem_frames;       /* battle frames left on active element */
    uint8_t elem_tick;          /* frames elapsed in current DoT interval */
    uint32_t limbs;             /* bitmask of PE_LIMB_* lost */
    uint32_t hidden_parts;      /* cumulative bone mask of severed parts */
    uint8_t crawling;           /* 1: legless crawler */
    uint8_t grounded;           /* 1: wingless flyer forced to floor */
    uint8_t no_hold;            /* 1: armless, cannot grab */
    uint8_t retreating;         /* 1: armless enemy walks backwards away from player */
    uint8_t speed_scale_pct;    /* 100 normal, reduced on limb loss or burn */
    PeSeveredPart severed[PE_SEVERED_MAX];
} PeDamageState;

void pe_enemy_damage_init(PeDamageState *st);

/* Process a hit on an enemy: applies fire/acid/spark and checks limb severing.
 * Returns bitmask of newly severed PE_LIMB_* (0 if none), and writes newly hidden bone bits to *out_new_parts. */
uint32_t pe_enemy_damage_hit(const PeDamageProfile *prof, PeDamageState *st, int elem, int heavy, int decap,
                             int hp_after, int hp_max, unsigned roll100, uint32_t *out_new_parts);

/* Breaking free from a hold can tear off an arm on eligible enemies (e.g. zombies). */
uint32_t pe_enemy_damage_break_free(const PeDamageProfile *prof, PeDamageState *st, unsigned roll100,
                                    uint32_t *out_new_parts);

/* Advance one 30 Hz battle frame: ticks active burn/acid/spark.
 * Writes DoT HP loss to *out_dot (0 most frames) and lateral shock jitter in source units to *out_jitter.
 * Returns active PE_ELEM_* (PE_ELEM_NONE when idle). */
int pe_enemy_damage_tick(const PeDamageProfile *prof, PeDamageState *st, int hp_max, int *out_dot, int *out_jitter);

/* Spawn a physical detached limb/head (e.g. rolling head or flying severed arm) from (x,y,z) with initial impulse. */
int pe_enemy_severed_spawn(PeDamageState *st, uint32_t limb, int32_t x, int32_t y, int32_t z,
                           int16_t vx, int16_t vy, int16_t vz);
/* Advance all active detached limbs/heads one 30 Hz frame with gravity, floor bounce, and roll damping.
 * Returns count of active moving/resting detached parts. */
int pe_enemy_severed_step(PeDamageState *st, int32_t floor_y);

#endif
