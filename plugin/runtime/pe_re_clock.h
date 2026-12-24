#ifndef PE_RE_CLOCK_H
#define PE_RE_CLOCK_H
/* pe_re_clock.h - RE2's escape clock (Bio2/prog/GAME.C, the main loop's STAT_TIMER part).
 *
 * The rooms' scripts turn it on and off (STAT_TIMER) and give it its seconds (Count_down_timer, script
 * variable 0x23: 300, and 120 for the last stretch); the game counts it, 30 frames a second, and shows it.
 * With SYS_TIMER on (The 4th Survivor) it counts up instead. Past zero RE2 puts STAT_TIMER off and
 * SYS_TIMER_EXPIRED on, and the game is over.
 *
 * RE-Play's own: it counts in half frames, so a fight can take half the time it lasts (the host game's
 * fights are longer than RE2's), and it never runs out in one: it waits at zero for the fight's end. */
#include <stdint.h>

#include "pe_re_scd.h"

#define PE_RE_WORK_COUNT_DOWN 0x23              /* Count_down_timer, after Def_aot_set (MEM_CARD.H) */
#define PE_RE_STAT_TIMER 4                      /* 1 << 27 */
#define PE_RE_SYS_TIMER 28                      /* 1 << 3: counts up */
#define PE_RE_SYS_TIMER_EXPIRED 29              /* 1 << 2 */

typedef struct PeReClock {
    int was_on;                                 /* Status_bak: on as of the last frame */
    int half;                                   /* Time_cnt in half frames */
    int spent;                                  /* waiting at zero for a fight to end */
} PeReClock;

enum { PE_RE_CLOCK_OFF, PE_RE_CLOCK_ON, PE_RE_CLOCK_OUT };

/* One frame that takes `half_frames` of the clock's time: 2 a whole one, 1 half of one, 0 none.
 * PE_RE_CLOCK_OUT once, as it runs out (never with `fight`). */
int pe_re_clock_step(PeReClock *c, PeReFlags *flags, int half_frames, int fight);

/* What RE2 prints, in the message font's characters (4'59"98), and its colour (pe_re_card.h's: 0 counting
 * up, 1, or 2 in the last minute). 0 when the clock is off. */
int pe_re_clock_text(const PeReClock *c, const PeReFlags *flags, char out[16], int *colour);

#endif
