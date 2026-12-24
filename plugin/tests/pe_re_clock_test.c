/* RE2's escape clock (pe_re_clock.h): GAME.C's seconds, digits and end, and RE-Play's battle time. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_clock.h"

static PeReFlags f;
static PeReClock c;
static char text[16];
static int colour;

static void start(int seconds) {
    memset(&f, 0, sizeof f), memset(&c, 0, sizeof c);
    pe_re_flag_set(&f, PE_RE_FG_STATUS, PE_RE_STAT_TIMER, 1);
    f.work[PE_RE_WORK_COUNT_DOWN] = (int16_t)seconds;
}
static int left(void) { return f.work[PE_RE_WORK_COUNT_DOWN]; }
static int run(int frames, int half, int fight) {          /* the last answer, stopping when it runs out */
    int r = PE_RE_CLOCK_ON;
    while (frames-- > 0 && r == PE_RE_CLOCK_ON) r = pe_re_clock_step(&c, &f, half, fight);
    return r;
}
static const char *shown(void) { return pe_re_clock_text(&c, &f, text, &colour) ? text : ""; }

int main(void) {
    /* off: nothing counts, nothing shows */
    start(300);
    pe_re_flag_set(&f, PE_RE_FG_STATUS, PE_RE_STAT_TIMER, 0);
    assert(run(100, 2, 0) == PE_RE_CLOCK_OFF && left() == 300 && !*shown());

    /* the first frame takes a second and shows its last tenth, then 30 frames a second */
    start(300);
    assert(!strcmp(shown(), " 5'00\"00"));
    run(1, 2, 0);
    assert(left() == 299 && !strcmp(shown(), " 4'59\"95") && colour == 1);
    run(29, 2, 0);
    assert(left() == 299);
    run(1, 2, 0);
    assert(left() == 298);
    run(238 * 30, 2, 0);
    assert(left() == 60 && colour == 1);
    run(30, 2, 0);
    shown();
    assert(left() == 59 && colour == 2);                   /* the last minute's colour */

    /* a battle: half as fast, whole, or not at all; a frame that takes none doesn't start it either */
    start(300);
    run(1, 2, 0);
    run(60 * 10, 1, 1);
    assert(left() == 289);
    run(30 * 10, 2, 1);
    assert(left() == 279);
    run(1000, 0, 1);
    assert(left() == 279);
    start(300);
    run(1000, 0, 0);
    assert(left() == 300);

    /* every second from 5:00: it's over 300 s after it began, not a frame earlier or later */
    start(300);
    assert(run(300 * 30, 2, 0) == PE_RE_CLOCK_ON && left() == 0);
    assert(run(1, 2, 0) == PE_RE_CLOCK_OUT);
    assert(!pe_re_flag(&f, PE_RE_FG_STATUS, PE_RE_STAT_TIMER) && pe_re_flag(&f, PE_RE_FG_SYSTEM, PE_RE_SYS_TIMER_EXPIRED));
    assert(run(1, 2, 0) == PE_RE_CLOCK_OFF);

    /* it can't run out in a battle: it waits at zero, then ends on the first frame back in the room */
    for (int half = 1; half <= 2; half++) {
        start(1);
        run(5, 2, 0);
        assert(run(5000, half, 1) == PE_RE_CLOCK_ON && left() == 0 && !strcmp(shown(), " 0'00\"00"));
        assert(run(1, 2, 0) == PE_RE_CLOCK_OUT);
    }
    start(0);                                              /* a save made there, loaded into a battle */
    assert(run(5, 1, 1) == PE_RE_CLOCK_ON && run(1, 2, 0) == PE_RE_CLOCK_OUT);

    /* a script sets it again (300, then 120) and stops it */
    start(300);
    run(100, 2, 0);
    f.work[PE_RE_WORK_COUNT_DOWN] = 120;
    run(30, 2, 0);
    assert(left() == 119);
    pe_re_flag_set(&f, PE_RE_FG_STATUS, PE_RE_STAT_TIMER, 0);
    assert(run(60, 2, 0) == PE_RE_CLOCK_OFF && left() == 119 && !c.was_on);

    /* The 4th Survivor counts up, to 99'59", and not in 1-1C */
    start(0);
    pe_re_flag_set(&f, PE_RE_FG_SYSTEM, PE_RE_SYS_TIMER, 1);
    f.work[PE_RE_WORK_STAGE] = 2;
    run(1 + 30 * 61, 2, 0);
    assert(left() == 62 && !strcmp(shown(), " 1'02\"03") && colour == 0);
    f.work[PE_RE_WORK_STAGE] = 0, f.work[PE_RE_WORK_ROOM] = 0x1C;
    run(300, 2, 0);
    assert(left() == 62);
    f.work[PE_RE_WORK_ROOM] = 1, f.work[PE_RE_WORK_COUNT_DOWN] = 5998;
    run(300, 2, 0);
    assert(left() == 5999 && !strncmp(shown(), "99'59\"9", 7));
    puts("clock ok");
    return 0;
}
