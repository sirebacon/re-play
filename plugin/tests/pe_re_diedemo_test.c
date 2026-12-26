/* Tests of a game's death scene (pe_re_diedemo.h) and RE2's rules, cameras and words for it (pe_re_diedemo_re2.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_diedemo.h"
#include "pe_re_diedemo_re2.h"
#include "re_play_api.h"

static int s_bad;
#define CHECK(c) do { if (!(c)) printf("line %d: %s\n", __LINE__, #c), s_bad++; } while (0)

static int cut_of(int state, int kind, unsigned type, int blow, unsigned player, PeReDieCut *cut, int *delay) {
    const PeReDeath d = {state, kind, type, blow, player};
    return pe_re2_death_rules.cut(&d, cut, delay);
}

static void test_cuts(void) {
    enum { FELL = PE_RE_PLAYER_DIED, HELD = PE_RE_PLAYER_DIED_HELD };
    PeReDieCut c;
    int delay;
    CHECK(cut_of(HELD, 0x10, 0, -1, 0, &c, &delay) == 1 && c.radius == 3000 && c.hold_frames == 91 && c.r_obj == 0 && !delay);
    CHECK(cut_of(HELD, 0x1E, 0, -1, 0, &c, &delay) == 1 && c.hold_frames == 91);
    CHECK(cut_of(FELL, 0x10, 0, 5, 0, &c, &delay) == 0 && c.p_rad == 0x10 && c.d_add_pos == 1 && c.hold_frames == 0);
    CHECK(cut_of(FELL, 0x20, 0, 23, 0, &c, &delay) == 1 && delay == 12 && c.r_ptr == 2);
    CHECK(cut_of(FELL, 0x20, 0, 23, 1, &c, &delay) == 1 && delay == 0);
    CHECK(cut_of(FELL, 0x20, 0, 7, 0, &c, &delay) == 0);
    CHECK(cut_of(FELL, 0x24, 0, 32, 0, &c, &delay) == 1 && c.hold_frames == 96);
    CHECK(cut_of(FELL, 0x23, 0, 4, 0, &c, &delay) == 1 && delay == 13 && c.view_y == -2000);
    CHECK(cut_of(FELL, 0x34, 1, 3, 0, &c, &delay) == 1 && c.hold_frames == 81 && c.radius == 3500);
    CHECK(cut_of(FELL, 0x34, 0, 27, 0, &c, &delay) == 1 && c.hold_frames == 86 && c.radius == 3600);   /* G4 upright: G3's */
    CHECK(cut_of(HELD, 0x39, 0, -1, 0, &c, &delay) == 1 && c.hold_frames == 120 && c.r_ptr == 8);
    CHECK(cut_of(FELL, 0x36, 0, 0, 0, &c, &delay) == 1 && c.radius == 8600 && c.r_obj == 1);
    CHECK(cut_of(FELL, 0x29, 0, 1, 0, &c, &delay) == 0 && cut_of(FELL, -1, 0, -1, 0, &c, &delay) == 0);
    CHECK(!strcmp(pe_re2_death_rules.picture(0), "died/00") && !strcmp(pe_re2_death_rules.picture(1), "died/01"));
    CHECK(!strcmp(pe_re2_death_rules.picture(12), "died/0c") && !strcmp(pe_re2_death_rules.picture(4), "died/00"));
    CHECK(pe_re2_death_rules.hides(0x10, 0x4000, 0) && pe_re2_death_rules.hides(0x10, 0, 7201));
    CHECK(!pe_re2_death_rules.hides(0x10, 0, 7200) && !pe_re2_death_rules.hides(0x29, 0, 9000));
}

/* The frames spent in each state, and what must hold on the way */
static void run(int blood, int delay, const PeReDieCut *cut, int frames[8]) {
    static PeReDieDemo d;
    static PeReDieStep s;
    PeReDieWorld w = {.target = {1000, -900, 2000}, .root = {1000, -900, 2000}, .facing = 0, .same_way = 1};
    int n = 0, sounds = 0, cleared = 0, top = 0, moved = 0;
    memset(frames, 0, 8 * sizeof *frames);
    pe_re_diedemo_start(&d, &pe_re2_death_rules, cut, blood, delay);
    do {
        const int was = d.state;
        pe_re_diedemo_tick(&d, &w, &s);
        frames[was]++;
        sounds += s.sound, cleared += s.clear_esp;
        if (s.white > top) top = s.white;
        if (was == PE_DIEDEMO_FADE) moved += !s.stands;
        CHECK(s.white >= 0 && s.white <= 255 && s.dark >= 0 && s.dark <= 255);
        CHECK(s.scene == (s.state >= PE_DIEDEMO_CUT));
        CHECK(!s.card || s.card->count <= PE_RE_DIE_QUADS);
        if (was == PE_DIEDEMO_PAUSE) CHECK(!s.card);
    } while (!s.done && ++n < 2000);
    CHECK(s.done && cleared == 1 && top == 255);
    CHECK(s.dark > 200);                       /* it ends in the dark */
    CHECK(sounds == blood);
    CHECK(moved >= frames[PE_DIEDEMO_FADE] / 3 && moved <= frames[PE_DIEDEMO_FADE] / 3 + 2);
    pe_re_diedemo_end(&d);
    CHECK(d.state == PE_DIEDEMO_IDLE && !d.card);
}

static void test_sequence(void) {
    PeReDieCut c;
    int delay, f[8];
    cut_of(PE_RE_PLAYER_DIED_HELD, 0x10, 0, -1, 0, &c, &delay);
    run(1, 0, &c, f);
    CHECK(f[PE_DIEDEMO_DELAY] == 0 && f[PE_DIEDEMO_CUT] == 1 && f[PE_DIEDEMO_PAUSE] == 92);
    CHECK(f[PE_DIEDEMO_MAIN] == 170 && f[PE_DIEDEMO_OUT] == 163);
    const int fast = f[PE_DIEDEMO_FADE];
    cut_of(PE_RE_PLAYER_DIED, 0x10, 0, 5, 0, &c, &delay);
    run(0, 12, &c, f);
    CHECK(f[PE_DIEDEMO_DELAY] == 12 && f[PE_DIEDEMO_PAUSE] == 0 && f[PE_DIEDEMO_MAIN] == 170);
    CHECK(f[PE_DIEDEMO_FADE] > fast);          /* the plain white comes up slower */
    /* without rules: only the white */
    static PeReDieDemo d;
    PeReDieStep s;
    int n = 0;
    pe_re_diedemo_start(&d, NULL, NULL, 0, 0);
    do pe_re_diedemo_tick(&d, NULL, &s); while (!s.done && !s.scene && ++n < 500);
    CHECK(s.done && !s.scene && s.white == 255);
}

static void test_camera(void) {
    const int32_t at[3] = {500, -1000, -700};
    PeReDieCut c;
    PeReDieCamera cam;
    int delay;
    cut_of(PE_RE_PLAYER_DIED, -1, 0, -1, 0, &c, &delay);
    pe_re_diedemo_spiral_init(&cam, &c, at, 0, 1);          /* she faces +x: the camera is there */
    pe_re_diedemo_spiral_step(&cam, at);
    CHECK(cam.eye[0] == 3500 && cam.eye[2] == -700 && cam.eye[1] == -2008 && cam.look[1] == -1300);
    pe_re_diedemo_spiral_init(&cam, &c, at, 1024, 1);       /* towards -z */
    pe_re_diedemo_spiral_step(&cam, at);
    CHECK(cam.eye[0] == 500 && cam.eye[2] == -3700);
    cut_of(PE_RE_PLAYER_DIED_HELD, 0x10, 0, -1, 0, &c, &delay);
    pe_re_diedemo_spiral_init(&cam, &c, at, 0, 1);
    CHECK(cam.theta == 600 && cam.p_rad == 2);
    pe_re_diedemo_spiral_init(&cam, &c, at, 0, 0);
    CHECK(cam.theta == 1500 && cam.radius == 3000);
    pe_re_diedemo_spiral_step(&cam, at);
    CHECK(cam.radius == 2992);
}

static void test_words(int blood) {
    void *card = pe_re2_die_card_new(blood);
    static PeReDieCard out;
    const int start = blood ? 0x34 : 0x16;
    int words_from = 0, last = 0, solid = 0, half = 0, wide = 0;
    for (int n = 1; n <= 500; n++) {
        pe_re2_die_card_step(card, &out);
        int added = 0, reds = 0;
        for (int i = 0; i < out.count; i++) {
            const PeReDieQuad *q = &out.quad[i];
            CHECK(q->blend >= -1 && q->blend <= 1);
            if (q->rgb[0][1]) added++;
            else reds++;
            solid += q->blend == -1, half += q->blend == 0;
        }
        CHECK(added == 0 || added == 256);
        CHECK(blood || !reds);
        if (added && !words_from) words_from = n;
        if (added) last = n;
        if (n == start + 60) {                              /* in place: 16 pieces across the middle of the screen */
            const PeReDieQuad *q = &out.quad[out.count - 256];
            wide = q[15].x[1] - q[0].x[0];
            CHECK(q[0].u[0] == 0 && q[0].v[0] == 0 && q[255].u[3] == 255 && q[255].v[3] == 63);
            CHECK(q[0].x[0] >= 0 && q[15].x[1] <= 320 && q[0].y[0] < 120 && q[240].y[2] > 120);
        }
    }
    CHECK(words_from == start && wide > 200 && wide <= 320);
    CHECK(last == start + 49 + 61 + 201);
    CHECK(blood ? solid && half : !solid && !half);
    CHECK(!out.count);
    free(card);
    pe_re2_die_card_step(NULL, &out);
    CHECK(!out.count);
}

int main(void) {
    test_cuts();
    test_sequence();
    test_camera();
    test_words(0);
    test_words(1);
    printf(s_bad ? "%d checks failed\n" : "death scenes: ok\n", s_bad);
    return s_bad != 0;
}
