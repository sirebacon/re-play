/* G's fourth form on the ledges of its room (EM34.C Em34_pos_set, Em34_mv03_br, Em34_mv10, Em34_mv0b, Em34_mv06) */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "pe_enemy_blows_re2.h"
#include "pe_enemy_g4_re2.h"
#include "pe_enemy_jump_re2.h"

static int s_rnd[16], s_at, s_n;
static int rnd(void) { return s_n ? s_rnd[s_at++ % s_n] : 0; }
static void rnds(int n, const int *v) { for (int i = 0; i < n; i++) s_rnd[i] = v[i]; s_n = n, s_at = 0; }

/* Em34_pos_set: the ledge spots it faces in its half of the room, the other half's from a ledge, and the floor spot
 * nearest her */
static void spots(void) {
    PeG4Spots s;
    int spot[2];
    pe_g4_spots(&s, (int[2]){-13000, -16000}, 0x800, (int[2]){-21000, -16000}, 0, 0);    /* facing the first ledge */
    assert(s.ups == 4 && s.up[0] == 0 && s.up[3] == 3);
    assert(s.down == 1);
    pe_g4_down_spot(s.down, spot);
    assert(spot[0] == -21800 && spot[1] == -16200);
    pe_g4_spots(&s, (int[2]){-13000, -16000}, 0, (int[2]){-21000, -16000}, 0, 0);       /* its back to it */
    assert(s.ups == 0 && s.down == 1);
    pe_g4_spots(&s, (int[2]){-16000, -16000}, 0x800, (int[2]){-21000, -16000}, 0, 1);   /* west of -15000: the first */
    assert(s.ups == 2 && s.up[0] == 1 && s.up[1] == 2 && s.down == 1);
    pe_g4_spots(&s, (int[2]){-13500, -16000}, 0, (int[2]){-6000, -16000}, 0, 1);        /* between: the coin's */
    assert(s.ups == 4 && s.up[0] == 4 && s.down == 13);
    pe_g4_spots(&s, (int[2]){-13500, -16000}, 0, (int[2]){-6000, -16000}, 0, 0);
    assert(s.ups == 0 && s.down == 5);
    pe_g4_spots(&s, (int[2]){-18000, -16000}, 0, (int[2]){-6000, -16000}, 1, 1);        /* up there, the other ledge */
    assert(s.ups == 4 && s.up[0] == 4 && s.down == 5);
    pe_g4_spots(&s, (int[2]){-13500, -12000}, 0x800, (int[2]){0, 0}, 0, 0);             /* only what is in its cone */
    assert(s.ups > 0 && s.ups < 4);
    for (int i = 0; i < s.ups; i++) {
        pe_g4_up_spot(s.up[i], spot);
        const int to = (int)lround(atan2(-(double)(spot[1] + 12000), spot[0] + 13500) * 2048 / acos(-1.0)) & 0xFFF;
        assert(abs(((to - 0x800 + 0x800) & 0xFFF) - 0x800) < PE_G4_UP_CONE);
    }

    /* Em34_mv10's spot: one it faces; Em34_mv0b's: three to five on round from the one nearest her, in her half */
    s = (PeG4Spots){.ups = 3, .up = {1, 2, 3}, .down = 1};
    assert(pe_g4_jump_spot(&s, 7) == 2 && pe_g4_jump_spot(&(PeG4Spots){0}, 7) == -1);
    assert(pe_g4_drop_spot(&s, 0) == 4 && pe_g4_drop_spot(&s, 2) == 6);
    s.down = 14;
    assert(pe_g4_drop_spot(&s, 1) == 8 + ((6 + 4) & 7));
}

/* Em34_mv03_br: up to a ledge, across it, and down or at her */
static void chooses(void) {
    PeG4Ledge l = {0};
    PeG4LedgeView v = {.spots = {.ups = 3}, .off0 = 1, .off1 = 1, .off2 = 1, .dist = 5000, .sees = 1};
    rnds(1, (int[]){1});
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_UP && l.jump_num == 2 && l.etc_timer == 1);
    l = (PeG4Ledge){.rest = 90};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_STAYS);                 /* just down from a jump */
    v.off1 = 0;                                                              /* facing her, far off */
    l = (PeG4Ledge){0};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_POUNCE);
    l.up_cnt = 5;                                                            /* after five jumps at her, up */
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_UP);
    v.spots.ups = 0, v.off1 = 1, l = (PeG4Ledge){.etc_timer = 200};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_POUNCE);                 /* long looking away, at her */
    v.sees = 0, v.dist = 9000, l = (PeG4Ledge){.etc_timer = 200};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_STAYS);
    v.stays_down = 1, v.spots.ups = 4, l = (PeG4Ledge){0};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_STAYS && !l.etc_timer);
    /* its jumps at her: counted off a ledge, not on one */
    l = (PeG4Ledge){.etc_timer = 50};
    pe_g4_ledge_pounced(&l);
    assert(l.up_cnt == 1 && !l.etc_timer);
    l.on_ledge = 1;
    pe_g4_ledge_pounced(&l);
    assert(l.up_cnt == 1);

    /* up there */
    v = (PeG4LedgeView){.spots = {.ups = 4}, .off1 = 1, .dist = 5000, .sees = 1};
    l = (PeG4Ledge){.on_ledge = 1, .jump_num = 2, .etc_timer = 30};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_ACROSS && l.jump_num == 1 && !l.etc_timer);
    v.spots.ups = 0, v.off1 = 0, l.jump_num = 0;
    rnds(1, (int[]){1});
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_POUNCE);                  /* facing her, done with its jumps */
    rnds(1, (int[]){4});
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_DOWN);                    /* one in four, down beside her */
    v.dist = 9000;
    rnds(1, (int[]){1});
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_DOWN);                    /* she is far: always down */
    v.off1 = 1, v.dist = 5000, l = (PeG4Ledge){.on_ledge = 1, .jump_num = 1, .etc_timer = 150};
    assert(pe_g4_ledge_choose(&l, &v, rnd) == PE_G4_POUNCE);                  /* up there long enough */

    pe_g4_ledge_landed(&l, PE_G4_LEDGE);
    assert(l.on_ledge && l.rest == 90);
    pe_g4_ledge_frame(&l);
    assert(l.rest == 89);
    pe_g4_ledge_landed(&l, 0);
    assert(!l.on_ledge);
}

/* the ledge x -19000 to -17000 */
static int ground(const double pos[2]) { return pos[0] >= -19000 && pos[0] <= -17000 ? PE_G4_LEDGE : 0; }

/* Em34_mv10: up on frame 19 of its wind-up, closing on the spot over 18 frames, to stand on the ledge */
/* Em34_hand_right, Em34_hand_left: the claw's hand within 1700, or the point 600 out along it within 1500 */
static void claws(void) {
    for (int i = 0; i < 2; i++) {
        const PeBlow *b = &pe_re2_g4_upright_blows[i];
        assert(b->move == 3 + i && b->part == (i ? 13 : 18) && b->near == 1700 && b->near2 == 1500 && b->out_y == 600 && b->marked);
    }
    /* Em34_pl_pos, as Em34_mv05 asks it: it makes for 1500 short of her, a sixteenth of the way a frame, 600 at most */
    const PeJump *j = &pe_re2_g4_jump;
    assert(j->spd_short == 1500 && j->spd_div == 16 && j->spd_high == 600 && j->spd_low == 400 && j->spd_low_coin);
}

static void up(void) {
    PeG4Jump j;
    double pos[2] = {-13000, -16000};
    const int to[2] = {-18000, -14500};
    pe_g4_jump_begin(&j, PE_G4_UP, to, 0);
    int off_at = -1, rises_at = -1, falls_at = -1, lands_at = -1, top = 0;
    for (int f = 1; f < 200 && j.phase != PE_G4_LANDED; f++) {
        const int at[2] = {(int)lround(pos[0]), (int)lround(pos[1])};
        const PeG4JumpStep s = pe_g4_jump_step(&j, at, f == 25, lands_at > 0 && f == lands_at + 10, ground(pos));
        if (s.off) off_at = f;
        if (s.clip == PE_G4_RISES) rises_at = f;
        if (s.clip == PE_G4_FALLS) falls_at = f;
        if (s.clip == PE_G4_LANDS) lands_at = f, assert(s.landed);
        if (lands_at > 0 && f > lands_at) assert(!s.go[0] && !s.go[1]);
        pos[0] += s.go[0], pos[1] += s.go[1];
        if (j.rise > top) top = j.rise;
    }
    assert(off_at == 19 && rises_at == 25 && falls_at > rises_at && lands_at > falls_at && j.phase == PE_G4_LANDED);
    assert(j.rise == PE_G4_LEDGE && top > PE_G4_LEDGE + 1500);
    assert(fabs(pos[0] - to[0]) < 600 && fabs(pos[1] - to[1]) < 600);

    /* across: lower, and over 16 frames */
    PeG4Jump a;
    pe_g4_jump_begin(&a, PE_G4_ACROSS, to, PE_G4_LEDGE);
    for (int f = 1; f <= 19; f++) pe_g4_jump_step(&a, (int[2]){-9000, -14500}, 0, 0, PE_G4_LEDGE);
    assert(a.spd_y == -800 && a.left == 15);
}

/* Em34_mv0b, its fifth way: off on frame 18, at the way to the spot over five a frame, slowing by a fifth once down */
static void down(void) {
    PeG4Jump j;
    double pos[2] = {-18000, -16000};
    const int to[2] = {-13200, -16100};
    pe_g4_jump_begin(&j, PE_G4_DOWN, to, PE_G4_LEDGE);
    int off_at = -1, lands_at = -1, first = 0, still = -1;   /* (still: its way across the room stopped) */
    for (int f = 1; f < 200 && j.phase != PE_G4_LANDED; f++) {
        const int at[2] = {(int)lround(pos[0]), (int)lround(pos[1])};
        const PeG4JumpStep s = pe_g4_jump_step(&j, at, f == 30, lands_at > 0 && f == lands_at + 12, ground(pos));
        assert(s.clip != PE_G4_RISES && s.clip != PE_G4_FALLS);
        if (s.off) {
            off_at = f;
            const double far = hypot(to[0] - at[0], to[1] - at[1]);
            assert(j.spd[0] == (int)((int)(far / 5) * (to[0] - at[0]) / far));
            assert(j.slow[0] == -(j.spd[0] / 5) && j.spd_y == -600);
        }
        if (off_at > 0 && f == off_at + 1) first = s.go[0];
        if (s.landed) lands_at = f;
        if (lands_at > 0 && still < 0 && !s.go[0]) still = f;
        pos[0] += s.go[0], pos[1] += s.go[1];
    }
    assert(off_at == 18 && first > 0 && lands_at > off_at && j.rise == 0 && j.phase == PE_G4_LANDED);
    assert(still > lands_at && still <= lands_at + 6);
}

int main(void) {
    spots();
    chooses();
    claws();
    up();
    down();
    printf("enemy g4: ok\n");
    return 0;
}
