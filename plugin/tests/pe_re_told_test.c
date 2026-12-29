/* Messages told a letter and a page at a time (pe_re_told.h), and the bottom and top pictures in PE's one layer
 * (pe_re_layer.h), on made-up text and pictures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_layer.h"
#include "pe_re_told.h"
#include "ui/pe_ui.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail = 1; } } while (0)

/* the overlay: what was last shown */
static struct { int up, w, h, from; uint8_t first, last, middle; } s_shown;
int pe_ui_gpu_window_size(int *w, int *h) { *w = 40, *h = 30; return 1; }
int pe_ui_gpu_show_caption(const uint8_t *rgba, int w, int h, int up) {
    s_shown.up = 1, s_shown.w = w, s_shown.h = h, s_shown.from = up;
    const uint8_t *mid = rgba + (size_t)(w / 2) * 4;
    s_shown.first = mid[0], s_shown.last = mid[(size_t)(h - 1) * (size_t)w * 4], s_shown.middle = mid[(size_t)(h / 2) * (size_t)w * 4];
    return 1;
}
void pe_ui_gpu_hide_caption(void) { s_shown.up = 0; }

static void test_told(void) {
    PeReTold t;
    char plain[64];
    CHECK(pe_re_told_open(&t, "\fIt's a\n{red} key.\f\n \fTake care.\f"));             /* blank pages go */
    CHECK(!t.page && t.all == 12 && !t.letters);
    for (int i = 1; i <= 12; i++) CHECK(pe_re_told_step(&t, 1, 1, 0) == PE_RE_TOLD_DRAW && t.letters == i);   /* a press doesn't skip */
    /* the page's mark: Mess_time from 0 down, where it has a bit of 0x18 */
    int up = 0;
    CHECK(!pe_re_told_mark(&t));
    for (int i = 0; i < 64; i++) {
        const int was = pe_re_told_mark(&t), now = pe_re_told_step(&t, 0, 1, 0);           /* cancel doesn't turn it */
        CHECK(now == (pe_re_told_mark(&t) != was ? PE_RE_TOLD_DRAW : PE_RE_TOLD_SAME));
        up += pe_re_told_mark(&t);
    }
    CHECK(up == 48);    /* 3 of 4 */
    CHECK(pe_re_told_step(&t, 1, 0, 0) == PE_RE_TOLD_DRAW && !strcmp(t.text + t.page, "Take care.") && t.all == 9 && !t.letters);
    CHECK(pe_re_told_step(&t, 0, 0, 1) == PE_RE_TOLD_DRAW && t.letters == 4);               /* held: four at a time */
    pe_re_told_step(&t, 0, 0, 1), pe_re_told_step(&t, 0, 0, 1);
    CHECK(t.letters == 9 && !pe_re_told_mark(&t) && pe_re_told_step(&t, 0, 0, 1) == PE_RE_TOLD_SAME);
    PeReTold back = t;
    CHECK(pe_re_told_step(&t, 1, 0, 0) == PE_RE_TOLD_OVER && pe_re_told_step(&back, 0, 1, 0) == PE_RE_TOLD_OVER);
    CHECK(!pe_re_told_open(&t, "") && !pe_re_told_open(&t, NULL) && !pe_re_told_open(&t, " \n\f{}"));
    char lots[2 * PE_RE_TOLD_MAX];
    memset(lots, 'w', sizeof lots), lots[sizeof lots - 1] = 0;
    CHECK(pe_re_told_open(&t, lots) && t.all == PE_RE_TOLD_MAX - 1);
    pe_re_told_plain("\nAn {ink\nribbon}.\f\fTake  it?\n", plain, sizeof plain);
    CHECK(!strcmp(plain, "An ink ribbon. Take it?"));
    pe_re_told_plain("Longer than it", plain, 8);
    CHECK(!strcmp(plain, "Longer"));
}

static void test_layer(void) {
    static uint8_t low[20 * 6 * 4], top[40 * 3 * 4];
    memset(low, 10, sizeof low), memset(top, 20, sizeof top);
    CHECK(pe_re_layer_low(low, 20, 6, 2) && s_shown.up && s_shown.w == 20 && s_shown.h == 6 && s_shown.from == 2);
    CHECK(pe_re_layer_top(top, 40, 3) && s_shown.w == 40 && s_shown.h == 28 && s_shown.from == 2);   /* both in one */
    CHECK(s_shown.first == 20 && s_shown.last == 10 && s_shown.middle == 0);
    CHECK(!pe_re_layer_low(NULL, 0, 0, 0) && s_shown.up && s_shown.h == 3 && s_shown.from == 27);    /* the top one stays */
    CHECK(pe_re_layer_low(low, 20, 6, 0) && s_shown.h == 30);
    CHECK(!pe_re_layer_top(NULL, 0, 0) && s_shown.up && s_shown.h == 6 && !s_shown.from);
    pe_re_layer_low(NULL, 0, 0, 0);
    CHECK(!s_shown.up);
    const PeReLayerPart high = {.rgba = low, .w = 20, .h = 6, .up = 26};
    PeReLayerPart both;
    CHECK(!pe_re_layer_join(&high, &(PeReLayerPart){.rgba = top, .w = 40, .h = 3}, 30, &both));        /* no room for it */
    pe_re_layer_free();
}

int main(void) {
    test_told();
    test_layer();
    puts(s_fail ? "re told FAILED" : "ok: messages told a page at a time, two pictures in one layer");
    return s_fail;
}
