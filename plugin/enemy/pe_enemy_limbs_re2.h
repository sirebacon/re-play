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
/* A level shot from either shotgun, near (EM10.C Em10_dm's rows 6 and 7, Em10_dm02): the zombie that lives through it
 * is cut in half and crawls on. The parts it loses, the hips and both legs, or 0. Its legs alone (Em10_dm05) go only to
 * a shot that strikes low, at any distance, and Aya's are all level. */
uint32_t pe_re2_zombie_cut(int shotgun, int column);

/* A part off its body, with those after it on the same limb */
enum { PE_RE2_LOOSE_NONE, PE_RE2_LOOSE_HELD, PE_RE2_LOOSE_FALLS, PE_RE2_LOOSE_BURSTS, PE_RE2_LOOSE_ROLLS };
typedef struct {
    int state, part, last;        /* PE_RE2_LOOSE_*, its first part and its last */
    int32_t at[3];                /* where it is */
    double m[3][3];               /* and how it is turned */
    int v[3], gravity;            /* a frame */
    int lands, turning;           /* the landings left and the frames it still turns for */
    double to[3][3];              /* the turn it falls into */
    int hold;                     /* HELD, BURSTS: the frames left */
    int heading, speed, slows;    /* BURSTS: the way it goes, how fast, and by how much less a frame */
    int frame;                    /* BURSTS: the frames it has gone */
    uint32_t rgb;                 /* BURSTS: the colour all its faces take (PARTS Poly_rgb, red the low byte; 0x80 as drawn) */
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
void pe_re2_loose_tentacle(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);   /* a tentacle of its (Em2f_dmg_cut) */
void pe_re2_loose_plant(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);   /* one off the plant (Break_parts) */
/* A zombie's head as it bursts (Em10_die02, Em10_die03: PE_RE2_HEAD_*), and an arm blown off whole (Em10_die02) */
enum { PE_RE2_HEAD_DIE02 = 0x101030, PE_RE2_HEAD_DIE03 = 0x101040 };
void pe_re2_loose_head(PeRe2Loose *l, int part, int heading, uint32_t rgb, const double m[3][3], const int32_t at[3]);
void pe_re2_loose_blown(PeRe2Loose *l, int arm, int facing, const double m[3][3], const int32_t at[3]);
/* A crawler's head as it is kicked off (EM10_S0.C Em10_Kubigoro): back over its body, tumbling, until it has met floor
 * or wall three times */
void pe_re2_loose_kicked(PeRe2Loose *l, int part, int facing, const double m[3][3], const int32_t at[3]);
/* A part of a crow blown apart (EM21.C Em21_parts_bobm_set, Em21_parts_fall_set): it flies off along `heading`, or falls */
void pe_re2_loose_crow(PeRe2Loose *l, int part, int bursts, int heading, const double m[3][3], const int32_t at[3], int (*rnd)(void *ctx),
                       void *ctx);
/* A bursting part comes apart as it goes (JOINT.C draws a PARTS_BE_BOMB part with MD_SUB.C Bomb_Parts_SortGT3 and
 * GT4): each face is out along its first corner's normal by this much on each axis, the normal's >> 10 times it
 * (MD_SUB.C Bomb_tbl's first row at the frame), its faces all the one colour `rgb`, unlit. 0 for a part that doesn't. */
int32_t pe_re2_loose_push(const PeRe2Loose *l);
/* A frame of its fall: `floor` below it, `walled` whether a wall is there. 1 it goes on, 2 it also landed (ROLLS: 3 it
 * also met a wall), 0 it is gone */
int pe_re2_loose_fall(PeRe2Loose *l, int32_t floor, int (*walled)(void *ctx, const int32_t at[3]), void *ctx);
#endif
