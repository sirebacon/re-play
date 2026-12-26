#ifndef PE_ENEMY_LIMBS_RE2_H
#define PE_ENEMY_LIMBS_RE2_H
/* A zombie's arms (EM10.C Em10_Damage, Em10_ude_down; EM10_S0.C) and how a loose part of it falls (JOINT.C
 * Parts_down). RE2's units and its turn (0 faces +x, 4096 a circle, y down), 30 frames a second. */
#include <stdint.h>

/* Its parts: 0 the chest, 1 the hips, 2-4 and 5-7 the legs, 8 the head, 9-11 and 12-14 the arms */
enum { PE_RE2_ZOMBIE_ARM_L = 9, PE_RE2_ZOMBIE_ARM_R = 12, PE_RE2_ZOMBIE_ARM_LIFE = 13 };

/* What a shot takes from the arms (PL_WEP.C Em10_damage_tbl and Em15_damage_tbl, SubDamage's low nine bits; the
 * same in both). `pistol`: the handguns, the Colt S.A.A. and the knife. `column`: 0 near, 1 middle, 2 far. */
int pe_re2_arm_damage(int pistol, int column);
/* A level gun shot's column by how far the foe is (PL_WEP.C, the *_W tables' second rows) */
int pe_re2_shot_column(double distance);
/* A hit on the middle of a standing zombie that lives through it. `bearing`: where the shooter is off its facing
 * (-2048..2047). The arm it loses (its first part), or 0; one arm at most is ever lost (`lost`: one already is). */
int pe_re2_arm_shot(int *arm_life, int lost, int damage, int bearing);
/* She breaks free of its hold: the arm torn off, or 0. `rnd` gives RE2's Rnd, 0-255. */
int pe_re2_arm_torn(int lost, int (*rnd)(void *ctx), void *ctx);
/* EM10.C Em10_dm05: a near shotgun hit knocks a standing zombie to crawl; Timer3 = Rnd() & 1 blows off
 * parts 3-4 (right lower leg), and a second Rnd() & 1 also blows off parts 5-7 (left leg). Returns 0 if
 * not a near shotgun hit, 1 if knocked to crawl with legs intact, 2 if one leg lost, 3 if both lost. */
int pe_re2_zombie_leg_shot(int shotgun, int column, int (*rnd)(void *ctx), void *ctx, uint32_t *out_hide_mask);

/* A part off its body, with those after it on the same limb */
enum { PE_RE2_LOOSE_NONE, PE_RE2_LOOSE_HELD, PE_RE2_LOOSE_FALLS, PE_RE2_LOOSE_BURSTS };
typedef struct {
    int state, part, last;        /* PE_RE2_LOOSE_*, its first part and its last */
    int32_t at[3];                /* where it is */
    double m[3][3];               /* and how it is turned */
    int v[3], gravity;            /* a frame */
    int lands, turning;           /* the landings left and the frames it still turns for */
    double to[3][3];              /* the turn it falls into */
    int hold;                     /* HELD, BURSTS: the frames left */
    int heading, speed;           /* BURSTS: the way it goes and how fast */
} PeRe2Loose;

/* The forearm a shot takes off (Em10_Damage), or the whole arm she tore off once she drops it (Em10_ude_down) */
void pe_re2_loose_shot(PeRe2Loose *l, int arm, int facing, const double m[3][3], const int32_t at[3]);
void pe_re2_loose_torn(PeRe2Loose *l, int arm, const double m[3][3], const int32_t at[3]);
void pe_re2_loose_drop(PeRe2Loose *l, int her_facing);
/* One part that acid has eaten through (JOINT.C Parts_ryu, once its PE_RE2_MELTS frames are over): straight down, gone as it lands */
enum { PE_RE2_MELTS = 50 };
void pe_re2_loose_melted(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);
/* The lower leg acid takes off the giant spider (Em25_dm_H2SO4), and a part of one a round blows off (Foot_break_set) */
void pe_re2_loose_spider(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);
void pe_re2_loose_burst(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);
/* A frame of its fall: `floor` below it, `walled` whether a wall is there. 1 it goes on, 2 it also landed, 0 it is gone */
int pe_re2_loose_fall(PeRe2Loose *l, int32_t floor, int (*walled)(void *ctx, const int32_t at[3]), void *ctx);
#endif
