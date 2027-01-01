/* Kneeling to a pickup and dropping off a ledge (pe_re_player_move.c), with RE2's numbers: PLAYER.C pl_mv06 and 09. */
#include <stdio.h>

#include "pe_re_game_pack.h"
#include "pe_re_player_move.h"

static int s_failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_failed = 1; } } while (0)

int main(void) {
    PeReKneel k = {0};
    unsigned frame = 99;
    int reverse = 9;
    CHECK(!pe_re_kneel_clip(&k, &frame, &reverse) && !pe_re_kneel_start(&k, 0) && !k.step);
    CHECK(pe_re_kneel_start(&k, 25) && !pe_re_kneel_start(&k, 25));
    CHECK(pe_re_kneel_clip(&k, &frame, &reverse) && frame == 0 && !reverse);
    for (int i = 1; i < 25; i++) {
        CHECK(!pe_re_kneel_frame(&k, 0));
        CHECK(pe_re_kneel_clip(&k, &frame, &reverse) && frame == (unsigned)i && !reverse);
    }
    CHECK(pe_re_kneel_frame(&k, 0));                          /* down: once */
    for (int i = 0; i < 40; i++) {
        CHECK(!pe_re_kneel_frame(&k, 1));                     /* she stays down while it is shown */
        CHECK(pe_re_kneel_clip(&k, &frame, &reverse) && frame == 24 && !reverse);
    }
    int up = 0;
    while (up < 100 && (pe_re_kneel_frame(&k, 0), pe_re_kneel_clip(&k, &frame, &reverse))) {
        CHECK(reverse && frame == (unsigned)up);
        up++;
    }
    CHECK(up == 25 && k.step == 0);

    const PeRePlayerMoveRule *r = pe_re_game_pack("re2")->player_move;
    static const int height[] = {700, 880, 1090, 1330, 1600};  /* 550, then 150, 180, 210... */
    for (int i = 0; i < 5; i++) CHECK(pe_re_drop_at(r, i) == height[i]);
    CHECK(pe_re_drop_frames(r, 1800) == 5);                   /* within 300 of the ground */
    CHECK(pe_re_drop_frames(r, 3600) == 10);                  /* 3250 at the ninth, 3600 past 3300 at the tenth */

    /* PLAYER.C pl_mv07: multi-floor climb (up: moves 0, 1, 2; down: moves 3, 4, 5) */
    PeReFloorClimb fc = {0};
    unsigned mv = 99, fr = 99;
    CHECK(!pe_re_floor_climb_start(&fc, 0, -1) && pe_re_floor_climb_start(&fc, 0, 2));
    CHECK(!pe_re_floor_climb_start(&fc, 0, 1));
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 0 && mv == 0 && fr == 0);
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 0 && mv == 0 && fr == 1 && fc.move == 1);
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 0 && mv == 1 && fr == 0);
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 1 && mv == 1 && fr == 1 && fc.move == 1);
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 0 && mv == 1 && fr == 0);
    CHECK(pe_re_floor_climb_step(&fc, 2, &mv, &fr) == 1 && mv == 1 && fr == 1 && fc.move == 2);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 2 && mv == 2 && fr == 0 && !fc.active);

    CHECK(pe_re_floor_climb_start(&fc, 1, 1) && fc.move == 3);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 0 && mv == 3 && fc.move == 4);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 1 && mv == 4 && fc.move == 5);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 2 && mv == 5 && !fc.active);

    /* no repeat: the start, then the finish (Aida_mv07 with two floor levels of stairs) */
    CHECK(pe_re_floor_climb_start(&fc, 0, 0) && fc.move == 0);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 0 && mv == 0 && fc.move == 2);
    CHECK(pe_re_floor_climb_step(&fc, 1, &mv, &fr) == 2 && mv == 2 && !fc.active);

    /* SCA.C Sca_hit_stairs: stairs along x from 1000 to 4000, 1500 wide, two floor levels up to the far end */
    PeReStairs st;
    const PeRe2Collider along_x = {1000, 0, 4000, 1500, 12, (uint16_t)(2u << 6), 1};
    CHECK(r->stairs_shape == 12 && r->stairs_r == 450);
    CHECK(pe_re_stairs_meet(r, &along_x, 800, 750, &st) && st.step == 1 && !st.down && st.rise == 2 && st.facing == 0);
    CHECK(st.x == 550 && st.z == 750 && st.y == 0 && st.to_x == 4450 && st.to_z == 750 && st.to_y == -3600);
    CHECK(pe_re_stairs_meet(r, &along_x, 4600, 750, &st) && st.down && st.facing == 0x800);   /* from the top */
    CHECK(st.x == 4450 && st.y == -3600 && st.to_x == 550 && st.to_y == 0);
    CHECK(!pe_re_stairs_meet(r, &along_x, 800, 100, &st));    /* within 250 of a side */
    CHECK(!pe_re_stairs_meet(r, &along_x, 800, 1400, &st));
    CHECK(!pe_re_stairs_meet(r, &along_x, 340, 750, &st));    /* more than 650 short of the end */
    CHECK(pe_re_stairs_meet(r, &along_x, 350, 750, &st));
    CHECK(!pe_re_stairs_meet(r, &along_x, 4660, 750, &st) && pe_re_stairs_meet(r, &along_x, 4650, 750, &st));
    PeRe2Collider flat = along_x;
    flat.type = 0;                                            /* no rise */
    CHECK(!pe_re_stairs_meet(r, &flat, 800, 750, &st));
    flat = along_x, flat.shape = 11;                          /* a slope isn't stairs */
    CHECK(!pe_re_stairs_meet(r, &flat, 800, 750, &st));
    /* along z (Type bit 5), its top the near end (bit 4), standing on floor 1: three levels up from there */
    const PeRe2Collider along_z = {0, 1000, 1500, 4000, 12, (uint16_t)(3u << 6 | 3u << 4), 2};
    CHECK(pe_re_stairs_meet(r, &along_z, 750, 800, &st) && st.down && st.facing == 0xC00 && st.rise == 2);
    CHECK(st.x == 750 && st.z == 550 && st.y == -5400 && st.to_z == 4450 && st.to_y == -1800);
    CHECK(pe_re_stairs_meet(r, &along_z, 750, 3900, &st) && !st.down && st.facing == 0x400 && st.z == 4450 && st.y == -1800);

    /* Aida_mv07: she turns 0x50 a frame until within 0x28, then the start and the finish play */
    CHECK(pe_re_stairs_meet(r, &along_x, 800, 750, &st));
    int facing = 0x400, turns = 0, res;
    unsigned move;
    frame = 99;
    while ((res = pe_re_stairs_frame(r, &st, &facing, 4, NULL, &move, &frame)) == 1 && st.step == 1) turns++;
    CHECK(res == 1 && st.step == 2 && turns == 12 && facing == 0);   /* 1024: twelve of 80, then the last 64 */
    static const unsigned moves2[] = {0, 0, 0, 0, 2, 2, 2, 2};
    for (int i = 0; i < 8; i++) {
        res = pe_re_stairs_frame(r, &st, &facing, 4, NULL, &move, &frame);
        CHECK(res == (i == 7 ? 3 : 2) && move == moves2[i] && frame == (unsigned)(i % 4));
        if (i == 3) CHECK(st.x == 2500 && st.y == -1800);     /* halfway once the start has played */
    }
    CHECK(!st.step && st.x == 4450 && st.z == 750 && st.y == -3600 && !pe_re_stairs_frame(r, &st, &facing, 4, NULL, NULL, NULL));

    /* three levels: the repeat plays once between; down from the top: moves 3, 4, 5 */
    PeRe2Collider tall = along_x;
    tall.type = (uint16_t)(3u << 6);
    CHECK(pe_re_stairs_meet(r, &tall, 4600, 750, &st) && st.down && st.rise == 3 && st.y == -5400);
    facing = 0x800;
    CHECK(pe_re_stairs_frame(r, &st, &facing, 2, NULL, NULL, NULL) == 1 && st.step == 2);
    static const unsigned moves3[] = {3, 3, 4, 4, 5, 5};
    for (int i = 0; i < 6; i++) {
        res = pe_re_stairs_frame(r, &st, &facing, 2, NULL, &move, &frame);
        CHECK(res == (i == 5 ? 3 : 2) && move == moves3[i]);
    }
    CHECK(st.x == 550 && st.y == 0);

    /* the move's own travel (a running total from its start) carries her, turned by her facing */
    CHECK(pe_re_stairs_meet(r, &along_x, 800, 750, &st));
    facing = 0;
    CHECK(pe_re_stairs_frame(r, &st, &facing, 3, NULL, NULL, NULL) == 1);
    for (int i = 0; i < 6; i++) {
        const int16_t travel[3] = {(int16_t)(500 * (i % 3 + 1)), (int16_t)(-400 * (i % 3 + 1)), 0};
        res = pe_re_stairs_frame(r, &st, &facing, 3, travel, &move, &frame);
        CHECK(res == (i == 5 ? 3 : 2));
    }
    CHECK(st.travelled && st.x == 550 + 3000 && st.z == 750 && st.y == -3600);   /* her place the moves', the floor the end's */
    CHECK(pe_re_stairs_meet(r, &along_x, 4600, 750, &st));
    facing = 0x800;                                           /* facing -x: forward travel goes down x */
    CHECK(pe_re_stairs_frame(r, &st, &facing, 1, NULL, NULL, NULL) == 1);
    const int16_t step[3] = {500, 0, 0};
    CHECK(pe_re_stairs_frame(r, &st, &facing, 1, step, NULL, NULL) == 2 && st.x == 4450 - 500 && st.z == 750);

    if (!s_failed) puts("player moves: ok");
    return s_failed;
}
