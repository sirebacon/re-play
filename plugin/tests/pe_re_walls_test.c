/* A room's walls between two points and around one (pe_re_walls.h), by made-up collision entries. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_walls.h"

enum { SHOT = 0x80, ROUND = 0x2000 };

static PeRe2Collider wall(int x0, int z0, int x1, int z1, int shape, unsigned id, unsigned floors, unsigned steps) {
    return (PeRe2Collider){x0, z0, x1, z1, (uint8_t)shape, (uint16_t)(steps << 11), floors, (uint16_t)(id | shape), 1};
}

/* A step from (x, z) by (dx, dz) among one wall of `shape`, for a body 100 wide: where it ends, to a unit */
static int ends(PeRe2RoomCollision *room, double x, double z, double dx, double dz, double to_x, double to_z) {
    pe_imp_re2_slide_on(room, 0, &x, &z, dx, dz, 100);
    if (fabs(x - to_x) <= 1 && fabs(z - to_z) <= 1) return 1;
    printf("ended at %.1f, %.1f and not %.1f, %.1f\n", x, z, to_x, to_z);
    return 0;
}

/* Each kind of wall pushes a body out its own way, and lets it go on along (SCA.C Sca_ck_hit and its handlers) */
static void test_pushes(void) {
    static PeRe2RoomCollision room;
    PeRe2Collider *c = &room.entries[0];
    enum { HERS = 0x8000 };
    room.count = 1;
    /* a box: out by the side it came from, one unit clear, and on along it (Sca_hit_box) */
    *c = wall(1000, -3000, 2000, 3000, 0, HERS, 1, 0);
    assert(ends(&room, 860, 0, 60, 40, 899, 40) && ends(&room, 899, 40, 60, 40, 899, 80) && ends(&room, 2150, 0, -80, 5, 2101, 5));
    assert(!pe_imp_re2_blocked_on(&room, 0, 899, 0, 100) && pe_imp_re2_blocked_on(&room, 0, 900, 0, 100));
    /* already in it: to the nearer side (Sca_hit_box2, Sca_hosei_box), or nowhere from too deep */
    assert(ends(&room, 950, 0, 10, 0, 899, 0) && ends(&room, 1950, 0, 10, 0, 2101, 0));
    /* ... whose id says it isn't hers, or anybody's */
    c->id = 0x400, assert(ends(&room, 860, 0, 60, 40, 920, 40));
    c->id = HERS | 0x100, assert(ends(&room, 860, 0, 60, 40, 920, 40));
    /* a drop's edge is a wall to her, stairs and the way up a ramp aren't, a ramp's side is (Sca_hit_slope) */
    *c = wall(1000, -3000, 2000, 3000, 10, HERS, 1, 0), assert(ends(&room, 860, 0, 60, 0, 899, 0));
    *c = wall(1000, -3000, 2000, 3000, 12, HERS, 1, 0), assert(ends(&room, 860, 0, 60, 0, 920, 0));
    *c = wall(1000, -3000, 2000, 3000, 11, HERS, 1, 0), assert(ends(&room, 860, 0, 60, 0, 920, 0));
    assert(ends(&room, 1500, 3150, 0, -80, 1500, 3101));
    c->type |= 0x20;                                                             /* it rises along z: the other way round */
    assert(ends(&room, 860, 0, 60, 0, 899, 0) && ends(&room, 1500, 3150, 0, -80, 1500, 3070));
    /* the four slants, each walked straight into: half the step goes into sliding along (Sca_hit_naname_a, Sca_hit_naname_b,
     * Sca_hit_naname_c, Sca_hit_naname_d; Sca_ck_naname_a, Sca_ck_naname_b, Sca_ck_naname_c, Sca_ck_naname_d); the line is the box's own shifted by the body, less than its width off the wall */
    *c = wall(0, 0, 1000, 1000, 1, HERS, 1, 0);
    assert(ends(&room, 440, 440, 40, 0, 470, 430) && ends(&room, 440, 440, 0, 40, 430, 470) && ends(&room, 200, 200, 30, 30, 230, 230));
    *c = wall(0, 0, 1000, 1000, 2, HERS, 1, 0), assert(ends(&room, 560, 440, -40, 0, 530, 430));
    *c = wall(0, 0, 1000, 1000, 3, HERS, 1, 0), assert(ends(&room, 440, 560, 40, 0, 470, 570));
    *c = wall(0, 0, 1000, 1000, 4, HERS, 1, 0), assert(ends(&room, 560, 560, -40, 0, 530, 570));
    /* a diamond's four sides (Sca_hit_hishi, Sca_ck_hishi) */
    *c = wall(0, 0, 1000, 1000, 5, HERS, 1, 0);
    assert(ends(&room, 810, 810, -40, 0, 780, 820) && ends(&room, 190, 810, 40, 0, 220, 820) &&
           ends(&room, 810, 190, -40, 0, 780, 180) && ends(&room, 190, 190, 40, 0, 220, 180));
    /* a pillar: straight out from its middle, with the game's 8 more toward +x +z (Sca_hit_circle, Sca_ck_circle) */
    *c = wall(0, 0, 1000, 1000, 6, HERS, 1, 0);
    assert(ends(&room, -110, 500, 60, 0, -100, 500) && ends(&room, 1110, 500, -60, 0, 1100, 500));
    assert(!pe_imp_re2_blocked_on(&room, 0, 60, 60, 100) && pe_imp_re2_blocked_on(&room, 0, 90, 90, 100));
    /* a counter with round ends: flat between them, not the oval it looks like from its box (Sca_hit_koban_x,
     * Sca_hit_koban_z, Sca_ck_koban_x, Sca_ck_koban_z) */
    *c = wall(0, 0, 4000, 1000, 7, HERS, 1, 0);
    assert(ends(&room, 700, 1140, 0, -80, 700, 1101) && pe_imp_re2_blocked_on(&room, 0, 700, 1090, 100));
    assert(!pe_imp_re2_blocked_on(&room, 0, 60, 60, 100) && !pe_imp_re2_blocked_on(&room, 0, 3940, 60, 100) &&
           pe_imp_re2_blocked_on(&room, 0, 3910, 90, 100));
    *c = wall(0, 0, 1000, 4000, 8, HERS, 1, 0);
    assert(ends(&room, 1140, 700, -80, 0, 1101, 700) && !pe_imp_re2_blocked_on(&room, 0, 60, 60, 100) &&
           !pe_imp_re2_blocked_on(&room, 0, 60, 3940, 100) && pe_imp_re2_blocked_on(&room, 0, 90, 3910, 100));
    /* a corner of two walls holds her, and lets her out again */
    room.count = 2, room.entries[0] = wall(1000, -3000, 2000, 3000, 0, HERS, 1, 0);
    room.entries[1] = wall(-3000, 1000, 3000, 2000, 0, HERS, 1, 0);
    assert(ends(&room, 890, 890, 50, 50, 899, 899) && ends(&room, 899, 899, 50, 50, 899, 899) && ends(&room, 899, 899, -50, -50, 849, 849));
    /* the enemies' walls and hers are not the same ones */
    room.count = 1, room.entries[0].id = 0x400;
    double x = 860, z = 0;
    pe_imp_re2_slide_enemy(&room, 0, &x, &z, 60, 0, 100);
    assert(x == 899 && pe_imp_re2_blocked_enemy(&room, 0, 950, 0, 100) && !pe_imp_re2_blocked_on(&room, 0, 950, 0, 100));
    room.entries[0].id = 0x800, x = 860;
    pe_imp_re2_slide_class(&room, 0, 0x1000, &x, &z, 60, 0, 100), assert(x == 920);
    pe_imp_re2_slide_class(&room, 0, 0x800, &x, &z, 60, 0, 100), assert(x == 899);
    /* what lands on stairs lands on a step, 450 for every 540 (Sca_get_stairs_high) */
    room.entries[0] = wall(0, 0, 2160, 1000, 12, ROUND, 1, 0), room.entries[0].type = 1 << 6;
    assert(pe_re_walls_ground(&room, (int[3]){2100, -3000, 500}, 0, ROUND, NULL) == -1800);
    assert(pe_re_walls_ground(&room, (int[3]){1500, -3000, 500}, 0, ROUND, NULL) == -1350);
    assert(pe_re_walls_ground(&room, (int[3]){1100, -3000, 500}, 0, ROUND, NULL) == -1350);
    assert(pe_re_walls_ground(&room, (int[3]){10, -3000, 500}, 0, ROUND, NULL) == -450);
}

int main(void) {
    test_pushes();
    static PeRe2RoomCollision room;
    /* a low wall 1000 high across x = 4000..4500, both kinds of class */
    room.count = 1;
    room.entries[0] = wall(4000, -2000, 4500, 2000, 0, SHOT | ROUND, 1, 10);
    const int a[3] = {0, -500, 0}, b[3] = {8000, -500, 0}, over_a[3] = {0, -1500, 0}, over_b[3] = {8000, -1500, 0};
    assert(pe_re_walls_between(&room, a, b, SHOT, 1));           /* through it */
    assert(!pe_re_walls_between(&room, over_a, over_b, SHOT, 1)); /* over it */
    assert(pe_re_walls_between(&room, over_a, over_b, SHOT, 0));  /* the plan alone */
    assert(!pe_re_walls_between(&room, a, b, 0x400, 1));          /* not a class it has */
    const int beside[3] = {8000, -500, 3000};
    assert(!pe_re_walls_between(&room, (int[3]){0, -500, 3000}, beside, SHOT, 1));
    /* inside: within it and under its top; widened by r */
    assert(pe_re_walls_inside(&room, (int[3]){4200, -500, 0}, 0, ROUND));
    assert(!pe_re_walls_inside(&room, (int[3]){4200, -1500, 0}, 0, ROUND));
    assert(!pe_re_walls_inside(&room, (int[3]){3990, -500, 0}, 0, ROUND));
    assert(pe_re_walls_inside(&room, (int[3]){3990, -500, 0}, 20, ROUND));
    assert(!pe_re_walls_inside(&room, (int[3]){4200, -500, 0}, 0, SHOT & 0));
    /* a wall on the floor above: from y -1800 up */
    room.entries[0] = wall(4000, -2000, 4500, 2000, 0, ROUND, 2, 0);
    room.entries[0].type |= 2 << 6;   /* its top two levels up */
    assert(!pe_re_walls_inside(&room, (int[3]){4200, -500, 0}, 0, ROUND));
    assert(pe_re_walls_inside(&room, (int[3]){4200, -2500, 0}, 0, ROUND));
    /* a pillar: round, so its box's corner is outside */
    room.entries[0] = wall(0, 0, 1000, 1000, 6, ROUND, 1, 30);
    assert(pe_re_walls_inside(&room, (int[3]){500, -100, 500}, 0, ROUND));
    assert(!pe_re_walls_inside(&room, (int[3]){50, -100, 50}, 0, ROUND));
    /* a diagonal solid toward +x +z, and its other half open */
    room.entries[0] = wall(0, 0, 1000, 1000, 1, ROUND, 1, 30);
    assert(pe_re_walls_inside(&room, (int[3]){900, -100, 900}, 0, ROUND));
    assert(!pe_re_walls_inside(&room, (int[3]){100, -100, 100}, 0, ROUND));
    room.entries[0] = wall(0, 0, 1000, 1000, 4, ROUND, 1, 30);   /* toward -x -z */
    assert(pe_re_walls_inside(&room, (int[3]){100, -100, 100}, 0, ROUND));
    /* a diamond: its middle in, its box's corner out */
    room.entries[0] = wall(0, 0, 1000, 1000, 5, ROUND, 1, 30);
    assert(pe_re_walls_inside(&room, (int[3]){500, -100, 500}, 0, ROUND) &&
           !pe_re_walls_inside(&room, (int[3]){60, -100, 60}, 0, ROUND));
    /* a capsule along x: the straight middle in, its end's corner out */
    room.entries[0] = wall(0, 0, 3000, 1000, 7, ROUND, 1, 30);
    assert(pe_re_walls_inside(&room, (int[3]){1500, -100, 950}, 0, ROUND) &&
           !pe_re_walls_inside(&room, (int[3]){30, -100, 30}, 0, ROUND));
    /* slopes and stairs are walked on, drops are never walls */
    for (int shape = 10; shape <= 13; shape++) {
        room.entries[0] = wall(0, 0, 1000, 1000, shape, ROUND, 1, 30);
        assert(!pe_re_walls_inside(&room, (int[3]){500, -100, 500}, 0, ROUND));
    }
    assert(!pe_re_walls_inside(NULL, (int[3]){0, 0, 0}, 0, ROUND) && !pe_re_walls_between(NULL, a, b, SHOT, 1));
    /* pe_imp_re2_blocked_on: diamond (shape 5, Sca_hit_hishi) and Z-capsule (shape 8, Sca_hit_koban_z) */
    room.entries[0] = wall(0, 0, 1000, 1000, 5, 0x8000, 1, 30);
    assert(pe_imp_re2_blocked_on(&room, 0, 500, 500, 0) && !pe_imp_re2_blocked_on(&room, 0, 50, 50, 0));
    room.entries[0] = wall(0, 0, 1000, 3000, 8, 0x8000, 1, 30);
    assert(pe_imp_re2_blocked_on(&room, 0, 500, 1500, 0) && !pe_imp_re2_blocked_on(&room, 0, 50, 50, 0));
    /* pe_imp_re2_ground: curved trough (shape 13, Sca_hit_curve's arc, Sca_get_curve_high: (Low_y - Half) + sqrt(Half^2 - Dz^2)) */
    room.entries[0] = wall(0, 0, 1000, 2000, 13, 0x8000, 1, 0);
    double cy = 1234.0;
    assert(pe_imp_re2_ground(&room, 500, 1000, &cy) && cy > -1.0 && cy < 1.0);   /* center: Low_y - 1000 + 1000 = 0 */
    assert(pe_imp_re2_ground(&room, 500, 0, &cy) && cy > -1001.0 && cy < -999.0); /* rim: -1000 */
    /* and walked in (Sca_hit_curve): up its side as far as she runs faster than she slips, and down again when she stands */
    double tx = 500, ty = 0, tz = 1000;
    int on = 0;
    for (int i = 0; i < 200; i++) pe_imp_re2_slip(&room, tx, &ty, &tz), pe_imp_re2_walk(&room, &on, &tx, &ty, &tz, 0, 60, 100);
    const double up = ty;
    assert(tz > 1500 && tz < 1950 && up < -130 && up > -700 && !on);
    assert(fabs(hypot(tz - 1000, ty + 1000) - 1000) < 12);
    for (int i = 0; i < 400; i++) pe_imp_re2_slip(&room, tx, &ty, &tz);
    assert(ty > up && tz > 1480 && tz < 1560 && ty > -180);
    double ox = 3000, oy = -5, oz = 1000;
    pe_imp_re2_slip(&room, ox, &oy, &oz);
    assert(oy == -5 && oz == 1000);
    /* which side of a wall: by the box's diagonals, on the ground plan and in the plane of each surface */
    PeRe2Collider box = wall(0, 0, 4000, 2000, 0, 0x8200, 1, 20);         /* 2000 high */
    box.slot = 7;
    assert(pe_re_walls_side(&box, (int[3]){5000, 0, 1000}) == PE_RE_SIDE_X_PLUS && pe_re_walls_edge(&box, PE_RE_SIDE_X_PLUS) == 4000);
    assert(pe_re_walls_side(&box, (int[3]){2000, 0, -900}) == PE_RE_SIDE_Z_MINUS && !pe_re_walls_edge(&box, PE_RE_SIDE_Z_MINUS));
    assert(pe_re_walls_side(&box, (int[3]){-900, 0, 1000}) == PE_RE_SIDE_X_MINUS && !pe_re_walls_edge(&box, PE_RE_SIDE_X_MINUS));
    assert(pe_re_walls_side(&box, (int[3]){2000, 0, 2900}) == PE_RE_SIDE_Z_PLUS && pe_re_walls_edge(&box, PE_RE_SIDE_Z_PLUS) == 2000);
    int at[3] = {2000, -900, 2900};
    pe_re_walls_edge_on(&box, at, PE_RE_ON_FLOOR, at);
    assert(at[0] == 2000 && at[1] == -900 && at[2] == 2000);
    /* on a wall across x, over the box's top: z and height are the plane */
    assert(pe_re_walls_side_on(&box, (int[3]){0, -5000, 1000}, PE_RE_ON_WALL_X_MINUS, 0) == PE_RE_SIDE_Z_MINUS);
    assert(pe_re_walls_side_on(&box, (int[3]){0, -5000, 1000}, PE_RE_ON_WALL_X_PLUS, 1) == PE_RE_SIDE_Z_PLUS);   /* seen from behind */
    memcpy(at, (int[3]){0, -5000, 1000}, sizeof at);
    pe_re_walls_edge_on(&box, at, PE_RE_ON_WALL_X_PLUS, at);
    assert(at[0] == 0 && at[1] == -2000 && at[2] == 1000);
    memcpy(at, (int[3]){2000, -5000, 0}, sizeof at);
    pe_re_walls_edge_on(&box, at, PE_RE_ON_WALL_Z_PLUS, at);
    assert(at[0] == 2000 && at[1] == -2000 && at[2] == 0);
    /* the walls of a class, on a floor, and by a place */
    const PeRe2Collider *found[2];
    room.count = 3, room.ceiling = -7200;
    room.entries[0] = box;
    room.entries[1] = wall(10000, 0, 12000, 2000, 0, 0x8400, 1, 20);
    room.entries[2] = wall(20000, 0, 22000, 2000, 0, 0x8200, 2, 20);
    assert(pe_re_walls_of(&room, 0x200, ~0u, found, 2) == 2 && found[0] == &room.entries[0] && found[1] == &room.entries[2]);
    assert(pe_re_walls_of(&room, 0x200, 1, found, 2) == 1 && pe_re_walls_of(&room, 0x600, 1, found, 1) == 2);
    assert(pe_re_walls_at(&room, 4300, 1000, 400, 0x200, 1, found, 2) == 1 && !pe_re_walls_at(&room, 4500, 1000, 400, 0x200, 1, found, 2));
    /* what is over and under a place */
    int height = 1;
    assert(!pe_re_walls_past(&room, (int[3]){-5000, -100, 0}, 0x600, &height));
    assert(pe_re_walls_past(&room, (int[3]){-5000, 100, 0}, 0x600, &height) && !height);
    assert(pe_re_walls_past(&room, (int[3]){-5000, -7300, 0}, 0x600, &height) && height == -7200);
    assert(!pe_re_walls_past(&room, (int[3]){100, -2100, 100}, 0x600, &height));               /* on top of the box */
    assert(pe_re_walls_past(&room, (int[3]){100, -1000, 100}, 0x600, &height) && height == -2000);
    puts("ok");
    return 0;
}
