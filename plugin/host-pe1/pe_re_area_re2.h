#ifndef PE_RE_AREA_RE2_H
#define PE_RE_AREA_RE2_H
/* Who else RE2's weapons hit, and how hard: its own flight, boxes and damage tables (PL_WEP.C, PL_WEP2.C,
 * ESP_R.C). RE2 units, seen from the player: `ahead` along the shot,
 * `side` across it. */
enum { PE_RE_SHOT_EXPLOSIVE, PE_RE_SHOT_FLAME, PE_RE_SHOT_ACID, PE_RE_SHOT_SPARK, PE_RE_SHOT_ROCKET,
       PE_RE_SHOT_SHOTGUN, PE_RE_SHOT_CUSTOM_SHOTGUN, PE_RE_SHOT_CUSTOM_MAGNUM };
/* The damage tables' three columns: a direct or near hit, a burst's or one at middle range, one far off
 * (or the fire a flame round leaves) */
enum { PE_RE_AREA_MISS, PE_RE_AREA_DIRECT, PE_RE_AREA_BLAST, PE_RE_AREA_FAR };

typedef struct {
    int kind;             /* RE2's enemy kind (0x10 a zombie) */
    double ahead, side;   /* its hit body's centre (Atd[0]) */
    double body;          /* ... and that body's half width (At_w), for the guns */
    int hit;              /* out: PE_RE_AREA_* */
} PeReAreaFoe;

typedef struct { double ahead, side, up; } PeReAreaBurst;   /* where a round burst */

/* One shot at `aimed` (an index). `random` gives 0..1, for the explosive pellets' lives. `burst` (or NULL)
 * is set for a launcher's round. */
void pe_re_area_shot(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void), PeReAreaBurst *burst);

/* The damage a foe of this kind takes from hit `hit`, where one like `as` does `damage` */
int pe_re_area_damage(int shot, int kind, int hit, int damage, int as);
/* Pos_em_at_ck's box: whether a foe `ahead` and `side` of its middle is within `reach` and its own width */
int pe_re_area_in_box(int kind, double ahead, double side, double reach);
/* Whether such a hit takes at least the most life RE2 gives a zombie of this kind */
int pe_re_area_kills(int shot, int kind, int hit);
#endif
