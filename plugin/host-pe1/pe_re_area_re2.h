#ifndef PE_RE_AREA_RE2_H
#define PE_RE_AREA_RE2_H
/* Who else RE2's grenade launcher and Sparkshot hit, and how hard: its own flight, boxes and damage
 * tables (PL_WEP.C, PL_WEP2.C, ESP_R.C). RE2 units, seen from the player: `ahead` along the shot,
 * `side` across it. */
enum { PE_RE_SHOT_EXPLOSIVE, PE_RE_SHOT_FLAME, PE_RE_SHOT_ACID, PE_RE_SHOT_SPARK };
enum { PE_RE_AREA_MISS, PE_RE_AREA_BLAST, PE_RE_AREA_DIRECT };

typedef struct {
    int kind;             /* RE2's enemy kind (0x10 a zombie) */
    double ahead, side;   /* its hit body's centre (Atd[0]) */
    int hit;              /* out: PE_RE_AREA_* */
} PeReAreaFoe;

/* One shot at `aimed` (an index). `random` gives 0..1, for the explosive pellets' lives. */
void pe_re_area_shot(int shot, PeReAreaFoe *foes, int count, int aimed, double (*random)(void));

/* The damage a foe of this kind takes from a hit, where a direct one does `direct` */
int pe_re_area_damage(int shot, int kind, int hit, int direct);
#endif
