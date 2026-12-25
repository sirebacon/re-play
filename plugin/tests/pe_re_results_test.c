/* RE2's results screen (pe_re_results_re2.c) frame by frame against ENDING.C: when the words come and go,
 * what START does, both fades, the song, and what stands where. Made-up pictures; no disc needed. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_game_re2.h"
#include "pe_re_results.h"

enum { SW = 1024, SH = 256 };
enum { WORDS = 128 + 480 };                                  /* the frame the words begin on */
static const PeReResultsRules *R = &pe_re_results_re2;
static PeReResults v;
static uint8_t behind[320 * 240 * 4], sheets[PE_RE_RESULTS_SHEETS][SW * SH * 4], rgb[320 * 240 * 3];

static void begin(int hunk) {
    memset(&v, 0, sizeof v);
    v.score.timed_only = hunk, v.ranked = 1;
    R->start(&v);
}

static int is(const char *a, const char *b) { return a && !strcmp(a, b); }

/* The frame number at which it is over; `from`: START held from that frame on. */
static int run_out(int from) {
    int frame = 1;
    while (!R->step(&v, from && frame >= from)) assert(++frame < 9000);
    return frame;
}

static const uint8_t *at(int x, int y) { return rgb + 3 * (y * 320 + x); }
static void draw(void) {
    PeReResultsArt art = {v.backdrop ? behind : NULL, {0}, SW, SH};
    for (unsigned i = 0; i < R->npalettes; i++) art.sheet[i] = sheets[i];
    R->draw(&v, &art, rgb);
}

/* Every letter is a block of its own colour: its u over 2 + 1 in red and its v in green. */
static int letter(int x, int y, int u, int row) { return at(x, y)[0] == u / 2 + 1 && at(x, y)[1] == row + 100; }
static int bare(int x, int y) { return at(x, y)[0] == 200 && at(x, y)[2] == 200; }

static void settled(int player, int b, uint32_t ticks, int saves) {
    begin(0);
    v.player = (unsigned)player, v.scenario_b = (uint8_t)b, v.score.ticks = ticks, v.saves = (uint16_t)saves;
    v.score.rank = 2;
    v.part = 1, v.text = 0x80, v.dark = 0;             /* the page, settled */
    draw();
}

/* A story pack's picture in a window: red left, blue right, so what is cut and where the bars are shows. */
static uint8_t *two_colours(unsigned w, unsigned h) {
    uint8_t *p = malloc((size_t)w * h * 4);
    assert(p);
    for (unsigned i = 0; i < w * h; i++) memcpy(p + 4 * i, i % w < w / 2 ? (uint8_t[4]){240, 0, 0, 255} : (uint8_t[4]){0, 0, 200, 255}, 4);
    return p;
}
/* The first and last column and row with a picture in them, on the middle lines. */
static void box(const uint8_t *p, unsigned w, unsigned h, unsigned want_x, unsigned want_y) {
    unsigned x = 0, y = 0, r = w, b = h;
#define LIT(X, Y) (p[4 * ((Y) * w + (X))] || p[4 * ((Y) * w + (X)) + 2])
    while (x < w && !LIT(x, h / 2)) x++;
    while (y < h && !LIT(w / 4, y)) y++;
    while (r && !LIT(r - 1, h / 2)) r--;
    while (b && !LIT(w / 4, b - 1)) b--;
    if (x != want_x || y != want_y || w - r != want_x || h - b != want_y) printf("%u x %u: %u %u %u %u\n", w, h, x, y, w - r, h - b);
    assert(x == want_x && y == want_y && w - r == want_x && h - b == want_y);
    assert(p[4 * (h / 2 * w + x)] == 240 && p[4 * (h / 2 * w + r - 1) + 2] == 200);          /* flat, to the edge */
    assert(!p[4 * (h / 2 * w + w / 2 + w / 50) + 0] && !p[4 * (h / 2 * w + w / 2 - w / 50) + 2]);   /* the middle stays the middle */
    for (unsigned i = 0; i < w * h; i++) assert(p[4 * i + 3] == 255);
}
static void test_window(void) {
    static const struct { unsigned w, h, win_w, win_h, x, y; } k[] = {
        {1920, 1080, 1280, 720, 0, 0},      /* wide in wide: all of the window */
        {1280, 960, 1280, 720, 160, 0},     /* 4:3 in wide: bars beside it */
        {1920, 1080, 640, 480, 0, 0},       /* wide in 4:3: its sides go */
        {320, 240, 1920, 1080, 240, 0},     /* small, stretched */
        {2560, 1080, 1280, 720, 0, 0},      /* wider than the window */
        {600, 600, 1280, 720, 160, 0},      /* square: its middle 4:3 */
        {1280, 960, 600, 800, 0, 175},      /* a window taller than 4:3: bars above and below */
        {1920, 1080, 320, 240, 0, 0}, {1, 1, 320, 240, 0, 0}};
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        uint8_t *from = two_colours(k[i].w, k[i].h), *p = pe_re_results_fit(from, k[i].w, k[i].h, k[i].win_w, k[i].win_h);
        assert(p);
        if (k[i].w > 1) box(p, k[i].win_w, k[i].win_h, k[i].x, k[i].y);
        free(from), free(p);
    }
    uint8_t clear[4] = {200, 200, 200, 0}, *p = pe_re_results_fit(clear, 1, 1, 8, 6);
    assert(p && !p[0] && p[3] == 255);                            /* see-through is black */
    free(p);
    assert(!pe_re_results_fit(clear, 0, 1, 8, 6) && !pe_re_results_fit(NULL, 1, 1, 8, 6) && !pe_re_results_fit(clear, 1, 1, 0, 6));

    /* the words: only where the page isn't the bare picture, in the middle 4:3 */
    static uint8_t bare_px[320 * 240 * 4], page[320 * 240 * 3], win[1280 * 720 * 4];
    memset(bare_px, 50, sizeof bare_px), memset(page, 50, sizeof page), memset(win, 99, sizeof win);
    for (int y = 100; y < 110; y++) memset(page + 3 * (y * 320), 250, 30);             /* a block in the first 10 columns */
    pe_re_results_words(win, 1280, 720, page, bare_px);
#define WIN(X, Y) win[4 * ((Y) * 1280 + (X))]
    assert(WIN(160 + 15, 315) == 250 && WIN(159, 315) == 99 && WIN(160 + 40, 315) == 99 && WIN(160 + 15, 295) == 99 && WIN(160 + 15, 335) == 99);
    assert(WIN(160 + 30, 315) > 99 && WIN(160 + 30, 315) < 250);                       /* its edge is soft */
}

int main(void) {
    test_window();
    /* The picture comes up two levels a frame from 254; the steps stand still for those 128 frames. */
    begin(0);
    assert(v.dark == 254 && !v.part && v.music == 255 && is(v.backdrop, "results/end10") && is(v.song, "music/main2a"));
    for (int i = 1; i < 128; i++) { assert(!R->step(&v, 0)); assert(v.dark == 254 - 2 * i); }
    /* the words begin on the step's 480th, 0x10 brighter a frame and mixed, and settle at 0x80 on the 15th */
    for (int i = 128; i < WORDS; i++) { R->step(&v, 0); assert(!v.part && !v.dark); }
    for (int i = 1; i < 15; i++) { R->step(&v, 0); assert(v.part && v.text == 0x10 * i && v.text_blend); }
    R->step(&v, 0);
    assert(v.text == 0x80 && !v.text_blend);
    /* 1201 after they began it fades: dark 0, 2 ... 254, then black without the words, till the song is out */
    for (int i = 15; i <= 1201; i++) { assert(v.music == 255 && !v.dark); R->step(&v, 0); }
    assert(v.dark == 0 && v.music == 255 * 124 * 179 / (127 * 180));
    for (int i = 1; i < 128; i++) { R->step(&v, 0); assert(v.dark == 2 * i && v.part && v.backdrop); }
    R->step(&v, 0);
    assert(!v.part && !v.backdrop);
    begin(0);
    assert(run_out(0) == WORDS + 1201 + 180 + 60);
    assert(!v.music && !v.song);
    /* START: nothing while the picture comes up; the words as it is there; then nothing for 300 frames */
    begin(0);
    for (int i = 1; i <= 128; i++) { R->step(&v, 1); assert(!v.part); }
    R->step(&v, 1);
    assert(v.part && v.text == 0x10);
    for (int i = 1; i < 300; i++) { R->step(&v, 1); assert(v.music == 255); }
    R->step(&v, 1);
    assert(v.music < 255);
    begin(0);
    assert(run_out(1) == 129 + 300 + 180 + 60);
    begin(0);
    v.player = 1;
    R->start(&v);
    assert(is(v.backdrop, "results/end11"));

    /* Prizes: the page fades, theirs comes up on black with the song playing on, and stands 900 (START: 300) */
    begin(0);
    v.won.items = PE_RE2_WON_ROCKET;
    for (int i = 1; i <= WORDS + 1201 + 128; i++) R->step(&v, 0);
    assert(!v.part && !v.backdrop && v.music == 255);
    R->step(&v, 0);
    assert(v.part && v.text == 0x80 && !v.text_blend && v.dark == 254 && !v.backdrop);
    for (int i = 1; i <= 128 + 900; i++) { R->step(&v, 0); assert(v.music == 255 && v.part); }
    R->step(&v, 0);
    assert(v.music < 255 && v.part);
    begin(0);
    v.won.items = PE_RE2_WON_ROCKET;
    assert(run_out(0) == WORDS + 1201 + 128 + 1 + 128 + 901 + 180 + 60);
    begin(0);
    v.won.items = PE_RE2_WON_ROCKET;
    assert(run_out(1) == 129 + 300 + 128 + 1 + 128 + 301 + 180 + 60);

    /* The 4th Survivor's notice, only after scenario B and only when it is new */
    begin(0);
    v.scenario_b = 1;
    assert(run_out(0) == WORDS + 1201 + 180 + 1 + 60);
    begin(0);
    v.scenario_b = 1, v.won.unlocked = PE_RE2_OPEN_4TH;
    for (int i = 1; i <= WORDS + 1201 + 180; i++) R->step(&v, 0);
    assert(!v.backdrop && !v.song);
    R->step(&v, 0);
    assert(is(v.backdrop, "results/end12") && is(v.song, "music/sub_33") && v.song_pair && v.music == 255 && v.dark == 254);
    for (int i = 1; i <= 128 + 341; i++) { assert(v.backdrop); R->step(&v, 0); }
    for (int i = 1; i <= 128; i++) R->step(&v, 0);
    assert(!v.backdrop && v.song);
    begin(0);
    v.scenario_b = 1, v.won.unlocked = PE_RE2_OPEN_4TH;
    assert(run_out(0) == WORDS + 1201 + 180 + 1 + 128 + 341 + 128 + 60 + 60);
    begin(0);
    v.scenario_b = 1, v.won.unlocked = PE_RE2_OPEN_4TH;
    assert(run_out(1) == 129 + 300 + 180 + 1 + 128 + 181 + 128 + 60 + 60);

    /* HUNK: the room's song dies away in the dark, his lines, then his picture */
    begin(1);
    assert(!v.backdrop && !v.song && v.room_song && v.music == 255);
    for (int i = 1; i <= 180; i++) { assert(v.room_song); R->step(&v, 0); }
    assert(!v.music);
    R->step(&v, 0);
    assert(is(v.song, "music/main30") && !v.room_song && !v.backdrop && v.music == 255);
    enum { LINES = 180 + 1 + 128 };                         /* the last frame before his lines' first step */
    for (int i = 182; i <= LINES; i++) R->step(&v, 0);
    for (int i = 1; i < 180; i++) { R->step(&v, 0); assert(!v.part); }
    R->step(&v, 0);
    assert(v.part && v.text == 0x10);
    const int first = v.part;
    for (int i = 181; i <= 500 + 127; i++) { R->step(&v, 0); assert(v.part == first); }
    R->step(&v, 0);
    assert(!v.part);
    for (int i = 501; i < 640; i++) { R->step(&v, 0); assert(!v.part); }
    R->step(&v, 0);
    assert(v.part && v.part != first && v.music == 255);
    for (int i = 641; i <= 1060; i++) R->step(&v, 0);
    assert(v.music < 255);
    for (int i = 1; i <= 128; i++) R->step(&v, 0);
    for (int i = 1061; i < 1200; i++) { R->step(&v, 0); assert(!v.part && !v.backdrop); }
    assert(!v.music);
    R->step(&v, 0);
    assert(is(v.backdrop, "results/end15") && is(v.song, "music/main2a") && v.dark == 254);
    enum { HIS = LINES + 1200 + 256 };                      /* the frame his picture starts on */
    begin(1);
    assert(run_out(0) == HIS + WORDS + 1301 + 128 + 60);
    begin(1);                                               /* START: his words, then he leaves without the fade */
    for (int i = 1; i <= HIS + 128; i++) R->step(&v, 1);
    assert(!v.part);
    for (int i = 0; i <= 300; i++) R->step(&v, 1);
    assert(v.part && v.music == 255 && !v.dark);
    for (int i = 1; i < 100; i++) { R->step(&v, 0); assert(v.part && !v.dark); }
    R->step(&v, 0);
    assert(!v.part && !v.backdrop);

    /* the pictures */
    for (int i = 0; i < 320 * 240; i++) memcpy(behind + 4 * i, (uint8_t[4]){200, 0, 200, 255}, 4);
    for (int y = 0; y < SH; y++)
        for (int x = 768; x < SW; x++)
            memcpy(sheets[0] + 4 * (y * SW + x), (uint8_t[4]){(uint8_t)((x - 768) / 2 + 1), (uint8_t)(y + 100), 0, 255}, 4);

    settled(0, 0, 216000u * 3 + 3600 * 25 + 60 * 7 + 59, 42);      /* 03:25:07, 42 saves, rank C */
    assert(letter(60, 25, 0x1D, 0) && letter(73, 25, 0xA8, 0) && bare(59, 25) && bare(60, 24) && bare(60, 39));
    assert(letter(30, 76, 0xC5, 0) && letter(240, 76, 0x1D, 0));
    assert(letter(210, 108, 0x7F, 0) && bare(209, 108));           /* LEON A */
    assert(letter(195, 140, 0x38, 0x0E) && letter(209, 140, 0x62, 0x0E));                   /* 0 3 */
    assert(letter(223, 140, 0xF0, 0x0E) && letter(233, 140, 0x54, 0x0E) && letter(247, 140, 0x7E, 0x0E)); /* : 2 5 */
    assert(letter(261, 140, 0xF0, 0x0E) && letter(271, 140, 0x38, 0x0E) && letter(285, 140, 0x9A, 0x0E)); /* : 0 7 */
    assert(letter(30, 172, 0x9A, 0) && letter(233, 172, 0x70, 0x0E) && letter(247, 172, 0x54, 0x0E));     /* 4 2 */
    settled(1, 1, 216000u * 120 + 3600 * 2, 250);                  /* Claire B, 99:02:00, 99 saves */
    assert(letter(201, 108, 0x1D, 0) && letter(195, 140, 0xB6, 0x0E) && letter(209, 140, 0xB6, 0x0E));
    assert(letter(233, 140, 0x38, 0x0E) && letter(247, 140, 0x54, 0x0E) && letter(233, 172, 0xB6, 0x0E));
    settled(0, 0, 0x28FE205u, 0);                                  /* past the most it shows: 99:59:59 */
    assert(letter(233, 140, 0x7E, 0x0E) && letter(247, 140, 0xB6, 0x0E) && letter(271, 140, 0x7E, 0x0E));

    settled(0, 0, 0, 5);                                           /* not counted from its start: neither is told */
    v.ranked = 0;
    draw();
    assert(bare(30, 76) && bare(240, 76) && bare(30, 140) && bare(195, 140) && letter(30, 108, 0x1D, 0));
    settled(0, 0, 0, 5);                                           /* HUNK: no saves */
    v.score.timed_only = 1;
    draw();
    assert(at(224, 108)[0] == 0x71 / 2 + 1 && at(224, 108)[1] == 0x20 + 100);
    assert(bare(30, 172) && bare(233, 172) && letter(195, 140, 0x38, 0x0E));

    settled(0, 0, 0, 0);                                           /* the fade is taken off words and picture */
    v.dark = 50;
    draw();
    assert(at(0, 0)[0] == 150 && at(0, 0)[1] == 0 && at(195, 140)[1] == 64);

    /* The prizes: each sheet of a colour of its own; three quarters of the size they have there, on black */
    for (int k = 1; k < PE_RE_RESULTS_SHEETS; k++)
        for (int i = 0; i < SW * SH; i++)
            memcpy(sheets[k] + 4 * i, (uint8_t[4]){(uint8_t)(k * 40), (uint8_t)(i / SW), (uint8_t)(i % SW), 255}, 4);
    begin(0);
    v.backdrop = NULL, v.part = 2, v.text = 0x80, v.dark = 0, v.won.items = PE_RE2_WON_ROCKET | PE_RE2_WON_GATLING;
    draw();
    assert(!at(28, 80)[0] && !at(0, 0)[0]);                       /* no sub-machine gun won */
    assert(at(122, 80)[0] == 80 && at(122, 80)[1] == 0x48 && !at(122, 80)[2] && !at(121, 80)[0] && !at(206, 80)[0]);
    assert(at(205, 133)[0] == 80 && at(205, 133)[1] == 0x48 + 53 * 0x48 / 0x36 && at(205, 133)[2] == 83 * 0x70 / 0x54);
    assert(!at(122, 134)[0] && at(216, 80)[0] == 120 && at(216, 80)[1] == 0x90);
    assert(at(32, 150)[0] == 160 && at(32, 150)[1] == 0xC0 && at(285, 181)[0] == 160 && !at(286, 181)[0] && !at(32, 182)[0]);
    assert(at(99, 30)[1] == 0x0E + 100 && at(71, 200)[0] == 0x1D / 2 + 1);         /* YOUR REWARD, CHECK ITEM BOX!! */
    v.part = 3;                                                   /* HUNK's lines */
    draw();
    assert(at(32, 90)[0] == 200 && !at(32, 90)[1] && at(285, 137)[1] == 0x2F && !at(32, 138)[0]);
    v.part = 4;
    draw();
    assert(at(32, 97)[0] == 200 && at(32, 97)[1] == 0x30 && at(285, 128)[1] == 0x4F && !at(32, 129)[0]);
    puts("pe_re_results_test: passed");
    return 0;
}
