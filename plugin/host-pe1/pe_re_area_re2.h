#ifndef PE_RE_AREA_RE2_H
#define PE_RE_AREA_RE2_H
/* Who else RE2's weapons hit, and how hard: its own flight, boxes and damage tables (PL_WEP.C, PL_WEP2.C,
 * ESP_R.C). RE2 units, seen from the player: `ahead` along the shot,
 * `side` across it. */
enum { PE_RE_SHOT_EXPLOSIVE, PE_RE_SHOT_FLAME, PE_RE_SHOT_ACID, PE_RE_SHOT_SPARK, PE_RE_SHOT_ROCKET,
       PE_RE_SHOT_BOWGUN, PE_RE_SHOT_SHOTGUN, PE_RE_SHOT_CUSTOM_SHOTGUN, PE_RE_SHOT_CUSTOM_MAGNUM };
/* The damage tables' three columns: a direct or near hit, a burst's or one at middle range, one far off
 * (or the fire a flame round leaves) */
enum { PE_RE_AREA_MISS, PE_RE_AREA_DIRECT, PE_RE_AREA_BLAST, PE_RE_AREA_FAR };

typedef struct {
    int kind;             /* RE2's enemy kind (0x10 a zombie) */
    double ahead, side;   /* its hit body's centre (Atd[0]) */
    double body;          /* ... and that body's half width (At_w), for the guns */
    int hit;              /* out: PE_RE_AREA_* */
    /* Heights above the player's floor: its feet (Pos_y), its hit body's centre and that body's half
     * height (At_h). A half height of 0: not known, and no height test is made. */
    double up, centre, half;
    int walled;           /* a wall the guns' fire stops at stands between the player and it */
    double reach;         /* its Eff_at_r where it isn't its kind's, as a licker's on a wall (0: its kind's) */
} PeReAreaFoe;

typedef struct { double ahead, side, up; } PeReAreaBurst;   /* where a round burst */

/* Whether a round in flight there (ahead, across, up above the player's floor) is inside a wall it bursts
 * in. 1 inside. */
typedef int (*PeReAreaWall)(void *ctx, double ahead, double side, double up);

/* One shot at `aimed` (an index). `random` gives 0..1, for the explosive pellets' lives. `burst` (or NULL)
 * is set for a launcher's round. `wall` (or NULL: none) is asked where each round flies. The aimed foe is
 * the one the host's own shot hit: it is hit whatever stands in the way. */
void pe_re_area_shot(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void), PeReAreaBurst *burst);
void pe_re_area_shot_walls(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void),
                           PeReAreaBurst *burst, PeReAreaWall wall, void *ctx);
/* The height band (feet above the player's floor) in which a gun's level shot at a foe of this kind counts:
 * Weapon_at_ck's middle band (Set_MinMax, the damage row's Tyu_ue and Tyu_ge). 0 and no band for others. */
int pe_re_area_band(int shot, int kind, double *low, double *high);

/* The damage a foe of this kind takes from hit `hit`, where one like `as` does `damage` */
int pe_re_area_damage(int shot, int kind, int hit, int damage, int as);
/* Pos_em_at_ck's box: whether a foe `ahead` and `side` of its middle is within `reach` and its own width */
int pe_re_area_in_box(int kind, double ahead, double side, double reach);
/* The Flamethrower (weapon 0x10, Esp_46): whether a flame meets a foe `ahead` and `side` of it, and how many
 * frames that foe is safe after one does. A unit of fuel lasts PE_RE_FUEL_FRAMES of flames. */
enum { PE_RE_FUEL_FRAMES = 8, PE_RE_FLAME_EVERY = 3 };
int pe_re_area_in_flame(int kind, double ahead, double side);
int pe_re_area_flame_safe(int kind);
/* What each flame does to a foe, so that it takes from the burst what the aimed one does: `damage` a unit of fuel */
int pe_re_area_flame_damage(int kind, int damage);
/* The nozzle in Leon's three firing poses, level first, and how the barrel climbs (its sine, in 4096ths) */
typedef struct { int ahead, side, up, rise; } PeReFlameNozzle;
extern const PeReFlameNozzle pe_re_flame_nozzle[3];
/* Whether such a hit takes at least the most life RE2 gives a zombie of this kind */
int pe_re_area_kills(int shot, int kind, int hit);
#endif
