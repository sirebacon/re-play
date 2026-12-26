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
    CHECK(!pe_re_floor_climb_start(&fc, 0, 0) && pe_re_floor_climb_start(&fc, 0, 2));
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

    if (!s_failed) puts("player moves: ok");
    return s_failed;
}
