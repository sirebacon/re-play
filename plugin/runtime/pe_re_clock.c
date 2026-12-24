/* RE2's escape clock (pe_re_clock.h). */
#include "pe_re_clock.h"

#include <stdio.h>
#include <string.h>

enum { SECOND = 60, UP_MOST = 5999 };           /* a second in half frames; 99'59" */

static int counts_up(const PeReFlags *f) { return pe_re_flag(f, PE_RE_FG_SYSTEM, PE_RE_SYS_TIMER); }

int pe_re_clock_step(PeReClock *c, PeReFlags *flags, int half_frames, int fight) {
    int16_t *left = &flags->work[PE_RE_WORK_COUNT_DOWN];
    if (!pe_re_flag(flags, PE_RE_FG_STATUS, PE_RE_STAT_TIMER)) {
        memset(c, 0, sizeof *c);
        return PE_RE_CLOCK_OFF;
    }
    if (half_frames <= 0) return PE_RE_CLOCK_ON;
    if (counts_up(flags)) {
        if (!c->was_on || c->half >= SECOND) c->half = 0, ++*left;
        c->was_on = 1;
        /* it stops at 99'59"9, and in 1-1C */
        const int stopped = (*left >= UP_MOST && c->half >= 27 * 2) ||
                            (flags->work[PE_RE_WORK_STAGE] == 0 && flags->work[PE_RE_WORK_ROOM] == 0x1C);
        if (!stopped) c->half += half_frames;
        return PE_RE_CLOCK_ON;
    }
    if (fight && *left <= 0 && (!c->was_on || c->spent || c->half + half_frames >= SECOND)) {
        c->was_on = c->spent = 1;
        return PE_RE_CLOCK_ON;
    }
    if (!c->was_on || c->half >= SECOND || c->spent) c->half = 0, --*left;
    c->was_on = 1;
    c->spent = 0;
    if (*left < 0) {
        pe_re_flag_set(flags, PE_RE_FG_STATUS, PE_RE_STAT_TIMER, 0);
        pe_re_flag_set(flags, PE_RE_FG_SYSTEM, PE_RE_SYS_TIMER_EXPIRED, 1);
        memset(c, 0, sizeof *c);
        return PE_RE_CLOCK_OUT;
    }
    c->half += half_frames;
    return PE_RE_CLOCK_ON;
}

int pe_re_clock_text(const PeReClock *c, const PeReFlags *flags, char out[16], int *colour) {
    static const uint8_t k_up[9] = {0, 3, 6, 1, 4, 7, 2, 5, 8}, k_down[3] = {8, 5, 2};   /* Timer_col_tbl; Col */
    if (!pe_re_flag(flags, PE_RE_FG_STATUS, PE_RE_STAT_TIMER)) return 0;
    int left = flags->work[PE_RE_WORK_COUNT_DOWN], frame = c->half / 2, tenths, last;
    const int whole = c->spent || !c->was_on;       /* on a second: at zero, or not counting yet */
    if (frame > 29) frame = 29;
    if (left < 0) left = 0;
    if (left > UP_MOST) left = UP_MOST;
    if (counts_up(flags)) {
        tenths = frame / 3, last = k_up[frame % 9];
        *colour = 0;
    } else {
        tenths = whole ? 0 : 9 - frame / 3, last = whole ? 0 : k_down[frame % 3];
        *colour = left < 60 ? 2 : 1;
    }
    snprintf(out, 16, "%2d'%d%d\"%d%d", left / 60, left % 60 / 10, left % 60 % 10, tenths, last);
    return 1;
}
