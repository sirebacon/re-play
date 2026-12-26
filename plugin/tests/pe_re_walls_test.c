/* A room's walls between two points and around one (pe_re_walls.h), by made-up collision entries. */
#include <assert.h>
#include <stdio.h>
#include "pe_re_walls.h"

enum { SHOT = 0x80, ROUND = 0x2000 };

static PeRe2Collider wall(int x0, int z0, int x1, int z1, int shape, unsigned id, unsigned floors, unsigned steps) {
    return (PeRe2Collider){x0, z0, x1, z1, (uint8_t)shape, (uint16_t)(steps << 11), floors, (uint16_t)(id | shape), 1};
}

int main(void) {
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
    /* pe_imp_re2_ground: curved trough (shape 13, Sca_get_curve_high: (Low_y - Half) + sqrt(Half^2 - Dz^2)) */
    room.entries[0] = wall(0, 0, 1000, 2000, 13, 0x8000, 1, 0);
    double cy = 1234.0;
    assert(pe_imp_re2_ground(&room, 500, 1000, &cy) && cy > -1.0 && cy < 1.0);   /* center: Low_y - 1000 + 1000 = 0 */
    assert(pe_imp_re2_ground(&room, 500, 0, &cy) && cy > -1001.0 && cy < -999.0); /* rim: -1000 */
    puts("ok");
    return 0;
}
