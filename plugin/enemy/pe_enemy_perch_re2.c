#include "pe_enemy_perch_re2.h"
#include <stddef.h>

/* EM22.C / EM24.C: lickers climb walls and ceilings, hunt by sound, and drop onto Aya. */
static const PePerchProfile k_licker_perch = {
    .surface = PE_SURFACE_CEILING,
    .perch_lift = 2800,
    .climb_speed = 110,
    .drop_grav = 95,
    .perch_frames = 150,
    .rest_frames = 240,
    .climb_chance_pct = 25,
    .patrol_speed_pct = 85,
    .drop_on_hurt = 1,
    .drop_reach = 2200,
    .drop_land_reach = 1500,
    .drop_damage = 15,
    .sound_hunter = 1,
    .close_sense = 1800
};

/* EM25.C: giant spider walks walls and ceilings and drips poison down onto Aya. */
static const PePerchProfile k_spider_perch = {
    .surface = PE_SURFACE_CEILING,
    .perch_lift = 2600,
    .climb_speed = 80,
    .drop_grav = 85,
    .perch_frames = 180,
    .rest_frames = 270,
    .climb_chance_pct = 30,
    .patrol_speed_pct = 75,
    .drop_on_hurt = 1,
    .drip_reach = 2400,
    .drip_every = 60
};

/* EM3A.C: giant moth periodically rests on walls between swoops, detaching when hit or rested. */
static const PePerchProfile k_moth_perch = {
    .surface = PE_SURFACE_WALL,
    .perch_lift = 1800,
    .climb_speed = 70,
    .drop_grav = 60,
    .perch_frames = 120,
    .rest_frames = 210,
    .climb_chance_pct = 25,
    .patrol_speed_pct = 0,
    .drop_on_hurt = 1
};

/* EM34.C (Em34_mv07, Em34_mv10): G fourth form climbs to ledges, leaps between them, and drops for 30. */
static const PePerchProfile k_g4_ledge = {
    .surface = PE_SURFACE_LEDGE,
    .perch_lift = 3600,
    .climb_speed = 150,
    .drop_grav = 120,
    .perch_frames = 90,
    .rest_frames = 210,
    .climb_chance_pct = 35,
    .patrol_speed_pct = 0,
    .drop_on_hurt = 0,
    .ledge_hops = 1,
    .ledge_hop_frames = 24,
    .ledge_hop_speed = 420,
    .drop_reach = 4500,
    .drop_land_reach = 2000,
    .drop_damage = 30
};

/* EM26.C: small spider climbs walls and ceilings and drops onto Aya for 1 damage. */
static const PePerchProfile k_small_spider_perch = {
    .surface = PE_SURFACE_CEILING,
    .perch_lift = 2200,
    .climb_speed = 90,
    .drop_grav = 100,
    .perch_frames = 120,
    .rest_frames = 180,
    .climb_chance_pct = 35,
    .patrol_speed_pct = 80,
    .drop_on_hurt = 1,
    .drop_reach = 1800,
    .drop_land_reach = 1100,
    .drop_damage = 1,
    .swims = 1,
    .swim_sink = 10                        /* EM26.C: Pos_y = Water + 10 */
};

/* EM2E.C: ivy / poison ivy can drop from the ceiling onto Aya for 10 damage. */
static const PePerchProfile k_ivy_perch = {
    .surface = PE_SURFACE_CEILING,
    .perch_lift = 2800,
    .climb_speed = 80,
    .drop_grav = 95,
    .perch_frames = 150,
    .rest_frames = 300,
    .climb_chance_pct = 20,
    .patrol_speed_pct = 0,
    .drop_on_hurt = 1,
    .drop_reach = 2200,
    .drop_land_reach = 1500,
    .drop_damage = 10
};

/* EM2F.C: vine emerges through wall holes / ceiling openings and drops for 5 damage. */
static const PePerchProfile k_vine_wall_perch = {
    .surface = PE_SURFACE_WALL,
    .perch_lift = 1600,
    .climb_speed = 90,
    .drop_grav = 95,
    .perch_frames = 120,
    .rest_frames = 240,
    .climb_chance_pct = 25,
    .patrol_speed_pct = 0,
    .drop_on_hurt = 1,
    .drop_reach = 2000,
    .drop_land_reach = 1400,
    .drop_damage = 5
};

const PePerchProfile *pe_re2_perch_profile(int kind) {
    switch (kind) {
    case 0x22:
    case 0x24:
        return &k_licker_perch;
    case 0x25:
        return &k_spider_perch;
    case 0x26:
        return &k_small_spider_perch;
    case 0x2E:
    case 0x39:
        return &k_ivy_perch;
    case 0x2F:
        return &k_vine_wall_perch;
    case 0x3A:
        return &k_moth_perch;
    case 0x34:
        return &k_g4_ledge;
    default:
        return NULL;
    }
}
