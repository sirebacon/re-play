/* RE2's floor shadows of its own bodies (pe_re_shadow.h). Each body's work takes one at its start (EM_SUB.C
 * Kage_work_set, Kage_work9_set: the size is Half_x in the low half of the word and Half_z in the high one, the
 * offset Off_x low and Off_z high; a colour of 0 is 0x808080) and GAME.C lays it on the body's ground each frame
 * (Sca_get_ground, MulKage), turned as the body faces. Kage_work9_set's nine tiles are only the same oval cut up
 * for the depth sort (Kage_work9_sort), so they are one here. A room's Kage_set (SCE2.C) still changes one. */
#include "pe_re_game_re2.h"
#include "pe_re_shadow.h"

#include <stddef.h>

#define PLAIN {0x80, 0x80, 0x80}
/* Poly colours as words (r in the low byte): what a death leaves under the body */
#define RED_POOL {0x10, 0xBF, 0xBF}      /* 0xBFBF10: takes green and blue away, red stays */
#define GREEN_POOL {0xBF, 0x10, 0xBF}    /* 0xBF10BF */
#define IVY_POOL {0x6F, 0x3F, 0x3F}     /* 0x3F3F6F */
#define IVY_SPREADS .pool = {.rgb = IVY_POOL, .grow_x = 8, .grow_z = 8, .frames = 90}   /* EM2E.C Em2e_kage_move, as Em2e_Dead has it */
#define MOTH_POOL {0xAF, 0x4F, 0xAF}     /* 0xAF4FAF */

#define FLAT(x, z) {.half_x = (x), .half_z = (z), .rgb = PLAIN}

/* PLAYER.C Pl_init: 500 by 600; Claire (Ids 1, 3, 5, 7, 9) and Ada (14) 0x1A4 by 0x208, Sherry (15) 0x172 by 0x1CC.
 * Pl_dead's pool (0xBFBF10, +8 a frame for 61 frames) is left to the game's own Game Over scene here. */
static const PeReShadowRule k_leon = FLAT(500, 600), k_woman = FLAT(0x1A4, 0x208), k_sherry = FLAT(0x172, 0x1CC);

/* SPL.C Spl_Init: the people's kage_tbl, by Id - 0x40 */
static const int16_t k_people[28][2] = {
    {500, 600}, {420, 520}, {500, 600}, {420, 520}, {500, 600}, {370, 460}, {500, 600}, {420, 520},
    {500, 600}, {420, 520}, {500, 600}, {420, 520}, {500, 600}, {500, 600}, {500, 600}, {370, 460},
    {500, 600}, {420, 520}, {500, 600}, {420, 520}, {500, 600}, {420, 520}, {500, 600}, {420, 520},
    {500, 600}, {420, 520}, {500, 600}, {420, 520},
};
static PeReShadowRule s_people[28];

static const PeReShadowRule k_zombie = FLAT(400, 600);                 /* EM10.C Em10_Init: 0x2580190 */
static const PeReShadowRule k_dog = {                                  /* EM20.C Em20_Init: 0x25804B0 */
    .half_x = 1200, .half_z = 600, .rgb = PLAIN,
    .pool = {.rgb = RED_POOL, .grow_x = 8, .grow_z = 8, .frames = 90},  /* Em20_Blood_move */
};
static const PeReShadowRule k_crow = {                                 /* EM21.C Em21_Init: 0xC800C8, and then */
    .half_x = 200, .half_z = 200, .rgb = PLAIN,                        /* Em21_kage_set each frame it isn't dead: */
    .height = PE_RE_SHADOW_NEAR_FAR, .reach = 0x57E40, .lift = 250, .spread = 0x708, .low = 400,
    .pool = {.rgb = RED_POOL, .grow_x = 10, .grow_z = 10, .frames = 60, .from_x = 400, .from_z = 400},
};                                                                     /* Em21_dead_normal, Em21_dead_instant */
static const PeReShadowRule k_licker = {                               /* EM22.C Em22_Init, EM24.C Em24_Init: */
    .half_x = 0x44C, .half_z = 0x352, .off_x = 250, .rgb = PLAIN,      /* Kage_x, Kage_z, Off_x 250; Shadow_move */
    .height = PE_RE_SHADOW_FADES_UP, .reach = 9000,                    /* (EM22_SUB.C, EM24.C) scales it by */
};                                                                     /* 9000 less its height, over 9000 */
static const PeReShadowRule k_spider = {                               /* EM25.C Em25_Init: 0x3200320 */
    .half_x = 800, .half_z = 800, .rgb = PLAIN,
    .pool = {.rgb = GREEN_POOL, .grow_x = 8, .grow_z = 8, .frames = 90},  /* EM25_S0.C Em25_kage_move */
};
static const PeReShadowRule k_small_spider = FLAT(200, 200);           /* EM26.C Em26_Init: 0xC800C8; Em26_Die00
                                                                        * recolours it and the body goes next frame */
static const PeReShadowRule k_embryo = FLAT(400, 300);                 /* EM27.C Em27_Init: 0x12C0190 */
static const PeReShadowRule k_adult_g = FLAT(1300, 1300);              /* EM28.C Em28_Init: 0x5140514 */
static const PeReShadowRule k_tyrant = FLAT(550, 750);                 /* EM2A.C Em2a_Init, EM2B.C Em2b_Init: 0x2EE0226 */
static const PeReShadowRule k_2d = FLAT(600, 700);                     /* EM2D.C Em2d_Init: 0x2BC0258 */
/* EM2E.C Em2e_Init, by its Type & 0xFF0F: 0x6004 and 0x6005 keep one unseen (Be_flg 0x400), 6 lies 700 behind it,
 * the rest 400 to its side, on part 10 */
static const PeReShadowRule k_ivy_hidden = {.half_x = 1800, .half_z = 900, .off_x = -500, .rgb = PLAIN, .unseen = 1};
static const PeReShadowRule k_ivy_6 = {.half_x = 900, .half_z = 1800, .off_z = -700, .rgb = PLAIN, IVY_SPREADS};
static const PeReShadowRule k_ivy = {.half_x = 2200, .half_z = 1000, .off_x = -400, .rgb = PLAIN, IVY_SPREADS};
/* EM2F.C Em2f_Init: Type & 0xFF 0 keeps one unseen (Be_flg 0x400), under 0x20 has none, the rest 0x320190 */
static const PeReShadowRule k_tentacle_hidden = {.half_x = 400, .half_z = 50, .rgb = PLAIN, .unseen = 1};
static const PeReShadowRule k_tentacle = FLAT(400, 50);
static const PeReShadowRule k_g1 = FLAT(800, 700);                     /* EM30.C Em30_Init: 0x2BC0320 */
static const PeReShadowRule k_g2 = FLAT(900, 800);                     /* EM31.C Em31_Init: 0x3200384 */
static const PeReShadowRule k_g3 = FLAT(1600, 1600);                   /* EM33.C Em33_Init: 0x6400640 (nine tiles) */
static const PeReShadowRule k_g4 = FLAT(1500, 1800);                   /* EM34.C Em34_Init: 0x70805DC (nine tiles) */
static const PeReShadowRule k_g5 = FLAT(4000, 4000);                   /* EM36.C Em36_Init: 0xFA00FA0 */
static const PeReShadowRule k_moth = {                                 /* EM3A.C Em3a_Init: 0x57807D0 */
    .half_x = 2000, .half_z = 1400, .rgb = PLAIN,
    .pool = {.rgb = MOTH_POOL, .grow_x = 10, .grow_z = 14, .frames = 90},  /* Em3a_kage_move */
};
static const PeReShadowRule k_larva = {                                /* EM3B.C Em3b_Init: 0xC801F4 */
    .half_x = 500, .half_z = 200, .rgb = PLAIN,
    .pool = {.rgb = MOTH_POOL, .grow_x = 16, .grow_z = 32, .frames = 8},   /* Em3b_Die: Timer0 0x1000 down 0x200 */
};

const PeReShadowRule *pe_re2_shadow(unsigned kind, unsigned type) {
    if (kind <= 0x0F) return kind == 15 ? &k_sherry : kind == 14 || (kind & 1 && kind <= 9) ? &k_woman : &k_leon;
    if (kind >= 0x10 && kind <= 0x1F) return &k_zombie;
    if (kind >= 0x40 && kind < 0x40 + 28) {
        PeReShadowRule *r = &s_people[kind - 0x40];
        *r = (PeReShadowRule)FLAT(k_people[kind - 0x40][0], k_people[kind - 0x40][1]);
        return r;
    }
    switch (kind) {
    case 0x20: return &k_dog;
    case 0x21: return &k_crow;
    case 0x22: case 0x24: return &k_licker;
    case 0x25: return &k_spider;
    case 0x26: return &k_small_spider;
    case 0x27: return (type & 0xFFF) <= 1 ? NULL : &k_embryo;         /* Types 0 and 1 draw none (Kage Be_flg 8) */
    case 0x28: return &k_adult_g;
    case 0x2A: case 0x2B: return &k_tyrant;
    case 0x2D: return &k_2d;
    case 0x2E: {
        const unsigned t = type & 0xFF0F;
        return t == 0x6004 || t == 0x6005 ? &k_ivy_hidden : t == 6 ? &k_ivy_6 : &k_ivy;
    }
    case 0x2F: return !(type & 0xFF) ? &k_tentacle_hidden : (type & 0xFF) < 0x20 ? NULL : &k_tentacle;
    case 0x30: return (type & 0xFFF) == 5 ? NULL : &k_g1;             /* Type 5 clears its Be_flg */
    case 0x31: return (type & 0xFFF) == 2 || (type & 0xFFF) == 3 ? NULL : &k_g2;
    case 0x33: return &k_g3;
    case 0x34: return &k_g4;
    case 0x36: return &k_g5;
    case 0x3A: return &k_moth;
    case 0x3B: return &k_larva;
    default: return NULL;                                              /* 0x23, 0x29, 0x2C, 0x37, 0x3E, 0x3F: size 0 */
    }
}
