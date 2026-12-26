#ifndef PE_ENEMY_PERCH_H
#define PE_ENEMY_PERCH_H
/* Game-neutral vertical surface combat (walls, ceilings, and ledges) plus sound-hunting for imported enemies.
 * Pure state machine with no host or game dependencies so it runs in standalone unit tests. */
#include <stdint.h>

enum {
    PE_SURFACE_FLOOR = 0,
    PE_SURFACE_WALL = 1,
    PE_SURFACE_CEILING = 2,
    PE_SURFACE_LEDGE = 3
};

enum {
    PE_PERCH_GROUND = 0,
    PE_PERCH_CLIMB = 1,
    PE_PERCH_HOLD = 2,
    PE_PERCH_LEAP_LEDGE = 3,
    PE_PERCH_DROP = 4
};

enum {
    PE_PERCH_EVT_NONE = 0,
    PE_PERCH_EVT_CLIMBED = 1 << 0,     /* started climbing to wall/ceiling/ledge */
    PE_PERCH_EVT_HOPPED = 1 << 1,      /* started leaping between ledges */
    PE_PERCH_EVT_DRIP = 1 << 2,        /* dripped poison from ceiling/wall */
    PE_PERCH_EVT_DROPPING = 1 << 3,    /* began dropping from surface toward floor */
    PE_PERCH_EVT_DROP_HIT = 1 << 4,    /* landed drop-pounce within reach */
    PE_PERCH_EVT_LANDED = 1 << 5       /* touched back down on floor */
};

typedef struct PePerchProfile {
    uint8_t surface;           /* PE_SURFACE_WALL / CEILING / LEDGE */
    int16_t perch_lift;        /* target height above floor in source units */
    int16_t climb_speed;       /* upward source units/frame during CLIMB */
    int16_t drop_grav;         /* downward acceleration in source units/frame^2 during DROP */
    uint16_t perch_frames;     /* max frames spent on wall/ceiling/ledge before dropping */
    uint16_t rest_frames;      /* ground cooldown frames before climbing again */
    uint8_t climb_chance_pct;  /* % chance to climb when ready & cooldown elapsed */
    uint8_t patrol_speed_pct;  /* % of normal speed while patrolling on ceiling/wall (0 = stationary) */
    uint8_t drop_on_hurt;      /* 1: taking damage knocks it off wall/ceiling immediately */
    uint8_t ledge_hops;        /* max lateral hops between ledges before dropping (0 = none) */
    uint16_t ledge_hop_frames; /* duration of one ledge-to-ledge hop */
    int16_t ledge_hop_speed;   /* lateral source units/frame during ledge hop */
    int16_t drop_reach;        /* horizontal source units at which it triggers a drop-pounce (0 = timer only) */
    int16_t drop_land_reach;   /* horizontal source units on landing to deal drop_damage */
    uint8_t drop_damage;       /* share of 200 life dealt on drop-pounce landing (0 = none) */
    int16_t drip_reach;        /* horizontal source units within which it drips poison from above (0 = none) */
    uint16_t drip_every;       /* frames between poison drips while perched */
    uint8_t sound_hunter;      /* 1: hunts by sound (slows & holds leaps when target is quiet and far) */
    uint8_t swims;             /* 1: floats and swims on water surface when entering water */
    uint8_t swim_sink;         /* how far under the surface its feet are, in source units */
    int16_t close_sense;       /* source units within which sound_hunter senses target even if quiet */
} PePerchProfile;

typedef struct PePerchState {
    uint8_t phase;             /* PE_PERCH_* */
    uint8_t surface;           /* current PE_SURFACE_* */
    int16_t lift;              /* current height above floor in source units */
    int16_t vel_y;             /* vertical velocity during DROP */
    uint16_t timer;            /* frames left in current phase or ground cooldown */
    uint16_t drip_timer;       /* frames until next poison drip */
    uint8_t hops_left;         /* remaining ledge-to-ledge hops */
    int8_t hop_dir;            /* +1 or -1 lateral direction for ledge hop */
    uint16_t heard_frames;     /* frames remaining that a sound-hunter is alerted */
    uint8_t swimming;          /* 1: currently swimming on water surface */
} PePerchState;

typedef struct PePerchOut {
    uint32_t events;           /* bitmask of PE_PERCH_EVT_* */
    int16_t lift;              /* current height above floor in source units */
    int16_t move_fwd;          /* forward step in source units (toward target) */
    int16_t move_side;         /* lateral step in source units (ledge hop) */
    uint8_t damage;            /* drop-pounce damage (on PE_PERCH_EVT_DROP_HIT) */
    uint8_t walk_speed_pct;    /* 100 normal, reduced when sound-hunter is unalerted */
    uint8_t suppress_leap;     /* 1 when sound-hunter is unalerted */
} PePerchOut;

void pe_enemy_perch_init(PePerchState *st, const PePerchProfile *prof);

/* Advance one 30 Hz battle frame.
 * dist: horizontal distance to target in source units.
 * base_speed: enemy's normal floor walk speed in source units/frame.
 * loud: 1 if target is running or fired a weapon recently.
 * hurt: 1 if enemy took damage this frame.
 * ready: 1 if enemy's turn is ready on the ground.
 * roll100: pseudo-random 0..99.
 * Returns 1 while the enemy is off the ground (CLIMB/HOLD/LEAP_LEDGE/DROP), 0 on normal ground. */
int pe_enemy_perch_step(const PePerchProfile *prof, PePerchState *st, int dist, int base_speed, int loud, int hurt,
                        int ready, unsigned roll100, PePerchOut *out);

/* Update swimming state when an enemy is over water (`water_y != 0` and above `ground_y`, y grows downward). */
int pe_enemy_perch_water(const PePerchProfile *prof, PePerchState *st, int water_y, int ground_y);

#endif
