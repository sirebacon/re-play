/* Every body's own floor shadow (pe_re_shadow.h), RE2's sizes (pe_re_shadow_re2.c), and the room's shadows with them
 * (pe_re_scd_body_shadows): a script's Kage_set still wins, a beaten body's becomes its pool while it lies there. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_re2.h"
#include "pe_re_scd.h"
#include "pe_re_shadow.h"

/* Rules of its own, no game's */
static void test_shared(void) {
    PeReShadowLook look;
    static const PeReShadowRule flat = {.half_x = 300, .half_z = 200, .rgb = {0x80, 0x80, 0x80}};
    assert(pe_re_shadow_look(&flat, 0, 0, &look) && look.half_x == 300 && look.half_z == 200 && look.rgb[1] == 0x80);
    assert(pe_re_shadow_look(&flat, 5000, 0, &look) && look.half_x == 300);      /* flat: the height changes nothing */
    assert(!pe_re_shadow_look(NULL, 0, 0, &look));                               /* no rule: none */
    static const PeReShadowRule none = {.rgb = {0x80, 0x80, 0x80}};
    assert(!pe_re_shadow_look(&none, 0, 0, &look));                              /* no size: none */
    static const PeReShadowRule unseen = {.half_x = 10, .half_z = 10, .rgb = {0x80, 0x80, 0x80}, .unseen = 1};
    assert(!pe_re_shadow_look(&unseen, 0, 0, &look));

    static const PeReShadowRule fades = {.half_x = 1000, .half_z = 500, .rgb = {0x80, 0x80, 0x80},
                                         .height = PE_RE_SHADOW_FADES_UP, .reach = 4000};
    assert(pe_re_shadow_look(&fades, 0, 0, &look) && look.half_x == 1000 && look.half_z == 500);
    assert(pe_re_shadow_look(&fades, 1000, 0, &look) && look.half_x == 750 && look.half_z == 375);
    assert(pe_re_shadow_look(&fades, -200, 0, &look) && look.half_x == 1000);    /* below its ground: full */
    assert(!pe_re_shadow_look(&fades, 4000, 0, &look));                          /* at its reach: gone */

    static const PeReShadowRule near_far = {.half_x = 50, .half_z = 50, .rgb = {0x80, 0x80, 0x80},
                                            .height = PE_RE_SHADOW_NEAR_FAR, .reach = 100000, .lift = 100, .spread = 400,
                                            .low = 300};
    assert(pe_re_shadow_look(&near_far, 100, 0, &look) && look.half_x == 300 && look.half_z == 300);   /* at its lift */
    assert(pe_re_shadow_look(&near_far, 700, 0, &look) && look.half_x == 100000 / 500);                 /* 600 over */
    assert(pe_re_shadow_look(&near_far, 2100, 0, &look) && look.half_x == 100000 / 1200);               /* smaller */

    static const PeReShadowRule pools = {.half_x = 100, .half_z = 100, .rgb = {0x80, 0x80, 0x80},
                                         .pool = {.rgb = {0x10, 0xBF, 0xBF}, .grow_x = 2, .grow_z = 3, .frames = 10,
                                                  .from_x = 50, .from_z = 60}};
    assert(pe_re_shadow_look(&pools, 0, 0, &look) && look.half_x == 100 && look.rgb[0] == 0x80);      /* alive */
    assert(pe_re_shadow_look(&pools, 0, 1, &look) && look.half_x == 52 && look.half_z == 63 && look.rgb[0] == 0x10 &&
           look.rgb[1] == 0xBF);                                                  /* its first frame dead */
    assert(pe_re_shadow_look(&pools, 0, 500, &look) && look.half_x == 70 && look.half_z == 90);        /* grown out */
    assert(pe_re_shadow_look(&flat, 0, 30, &look) && look.half_x == 300 && look.rgb[0] == 0x80);        /* no pool */
}

static void test_re2_sizes(void) {
    PeReShadowLook look;
    assert(pe_re_shadow_look(pe_re2_shadow(0, 0), 0, 0, &look) && look.half_x == 500 && look.half_z == 600);  /* Leon */
    assert(pe_re_shadow_look(pe_re2_shadow(1, 0), 0, 0, &look) && look.half_x == 420 && look.half_z == 520);  /* Claire */
    assert(pe_re_shadow_look(pe_re2_shadow(14, 0), 0, 0, &look) && look.half_x == 420);                       /* Ada */
    assert(pe_re_shadow_look(pe_re2_shadow(15, 0), 0, 0, &look) && look.half_x == 370 && look.half_z == 460); /* Sherry */
    assert(pe_re_shadow_look(pe_re2_shadow(12, 0), 0, 0, &look) && look.half_x == 500);                       /* HUNK */
    assert(pe_re_shadow_look(pe_re2_shadow(0x12, 3), 0, 0, &look) && look.half_x == 400 && look.half_z == 600);
    assert(pe_re_shadow_look(pe_re2_shadow(0x41, 0), 0, 0, &look) && look.half_x == 420);    /* kage_tbl, by Id */
    assert(pe_re_shadow_look(pe_re2_shadow(0x45, 0), 0, 0, &look) && look.half_x == 370);
    assert(pe_re_shadow_look(pe_re2_shadow(0x40, 0), 0, 0, &look) && look.half_x == 500);
    /* Kage_work9_set's nine tiles (the player's, G's third and fourth forms) are one oval of its size */
    assert(pe_re_shadow_look(pe_re2_shadow(0x33, 0), 0, 0, &look) && look.half_x == 1600 && look.half_z == 1600);
    assert(pe_re_shadow_look(pe_re2_shadow(0x34, 0), 0, 0, &look) && look.half_x == 1500 && look.half_z == 1800);
    /* the crow: 400 on its ground, smaller as it flies up (Em21_kage_set) */
    assert(pe_re_shadow_look(pe_re2_shadow(0x21, 0), 0, 0, &look) && look.half_x == 400);
    assert(pe_re_shadow_look(pe_re2_shadow(0x21, 0), 1250, 0, &look) && look.half_x == 0x57E40 / ((1000 + 0x708) >> 1));
    /* the licker: gone at 9000 up, half at 4500 */
    assert(pe_re_shadow_look(pe_re2_shadow(0x22, 0), 4500, 0, &look) && look.half_x == 0x44C / 2);
    assert(pe_re2_shadow(0x22, 0)->off_x == 250);
    assert(!pe_re_shadow_look(pe_re2_shadow(0x24, 0), 9000, 0, &look));
    /* a dog's blood under it once it dies */
    assert(pe_re_shadow_look(pe_re2_shadow(0x20, 0), 0, 10, &look) && look.half_x == 1200 + 80 && look.rgb[0] == 0x10);
    /* the ivy's blood under it, wider each of 90 frames (EM2E.C Em2e_kage_move) */
    assert(pe_re_shadow_look(pe_re2_shadow(0x2E, 0), 0, 0, &look) && look.rgb[0] == 0x80);
    const int ivy_x = look.half_x, ivy_z = look.half_z;
    assert(pe_re_shadow_look(pe_re2_shadow(0x2E, 0), 0, 90, &look) && look.half_x == ivy_x + 90 * 8 && look.half_z == ivy_z + 90 * 8);
    assert(look.rgb[0] == 0x6F && look.rgb[1] == 0x3F && look.rgb[2] == 0x3F);
    assert(pe_re_shadow_look(pe_re2_shadow(0x2E, 0), 0, 400, &look) && look.half_x == ivy_x + 90 * 8);
    /* none: Mr. X's kinds, G's first form's Type 5, the tentacle still in its hole, the embryo's first two */
    assert(!pe_re2_shadow(0x23, 0) && !pe_re2_shadow(0x3F, 0));
    assert(!pe_re2_shadow(0x30, 5) && pe_re2_shadow(0x30, 0));
    assert(!pe_re_shadow_look(pe_re2_shadow(0x2F, 0), 0, 0, &look) && !pe_re2_shadow(0x2F, 0x10) &&
           pe_re_shadow_look(pe_re2_shadow(0x2F, 0x20), 0, 0, &look));
    assert(!pe_re2_shadow(0x27, 1) && pe_re2_shadow(0x27, 2));
}

static void test_room(void) {
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    const PeReGamePack *pack = pe_re_game_pack("re2");
    assert(pack && pack->shadow);
    PeReActorShadow sh[PE_RE_LOOK_ACTORS];
    run.works[0][PE_RE_MEMBER_POS_X] = 100;                                       /* the player, Claire */
    run.works[1][0] = 1, run.works[1][PE_RE_MEMBER_ID] = 0x45;                    /* the partner, Sherry's Id */
    int16_t *crow = run.works[2];                                                 /* a crow 1250 over its floor */
    crow[0] = 1, crow[PE_RE_MEMBER_ID] = 0x21, crow[PE_RE2_MEMBER_GROUND] = 0;
    crow[PE_RE_MEMBER_POS_Y] = -1250;
    int16_t *dog = run.works[3];
    dog[0] = 1, dog[PE_RE_MEMBER_ID] = 0x20, dog[PE_RE_MEMBER_POS_X] = 2000;
    int n = pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS);
    assert(n == 4);
    assert(sh[0].work == 0 && sh[0].own && sh[0].half_x == 420 && sh[0].half_z == 520 && sh[0].x == 100.0 && sh[0].r == 0x80);
    assert(sh[1].work == 1 && sh[1].half_x == 370);
    assert(sh[2].work == 2 && sh[2].half_x == 0x57E40 / ((1000 + 0x708) >> 1) && sh[2].y == -1250.0);
    assert(sh[3].work == 3 && sh[3].half_x == 1200);
    assert(pe_re_scd_body_shadows(&run, NULL, 1, sh, PE_RE_LOOK_ACTORS) == 0);                  /* no rules: the scripts' only */

    /* a script's Kage_set wins, and its colour 0 takes the body's shadow away */
    run.looks.shadow[3].set = 1, run.looks.shadow[3].half_x = 50, run.looks.shadow[3].half_z = 60;
    run.looks.shadow[3].rgb[0] = 1, run.looks.shadow[3].rgb[1] = 2, run.looks.shadow[3].rgb[2] = 3;
    n = pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS);
    assert(n == 4 && sh[3].half_x == 50 && sh[3].r == 1 && !sh[3].own);
    run.looks.shadow[3].rgb[0] = run.looks.shadow[3].rgb[1] = run.looks.shadow[3].rgb[2] = 0;
    assert(pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS) == 3);
    memset(&run.looks.shadow[3], 0, sizeof run.looks.shadow[3]);

    /* beaten: gone with its body, or a pool while the room keeps the body lying there */
    run.em_dead[1] = 1, run.em_dead_frames[1] = 9;
    assert(pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS) == 3);
    run.em_prone = 1u << 1;
    n = pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS);
    assert(n == 4 && sh[3].half_x == 1200 + 80 && sh[3].r == 0x10 && sh[3].g == 0xBF);
    /* one out of sight has none, and neither does the player when she is hidden */
    run.em_hidden = 1u << 0;
    run.player_hidden = 1;
    n = pe_re_scd_body_shadows(&run, pack, 1, sh, PE_RE_LOOK_ACTORS);
    assert(n == 2 && sh[0].work == 1 && sh[1].work == 3);
}

int main(void) {
    test_shared();
    test_re2_sizes();
    test_room();
    puts("re-shadow ok");
    return 0;
}
