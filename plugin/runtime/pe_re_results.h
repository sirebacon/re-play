#ifndef PE_RE_RESULTS_SCREEN_H
#define PE_RE_RESULTS_SCREEN_H
/* The results screen at the end of a scenario. A game supplies its own (PeReGamePack.results): its pictures,
 * how the screen moves on and what is drawn where. Shared code loads the pictures, runs it 60 times a second,
 * shows it over the whole field and plays the game's results song. Without the game's pictures (an import from
 * before they were) the end is told in the host's text box as before. No host code; tested headless. */
#include <stdint.h>

#include "pe_re_rewards.h"
#include "pe_re_run.h"

enum { PE_RE_RESULTS_W = 320, PE_RE_RESULTS_H = 240 };

enum { PE_RE_RESULTS_SHEETS = 6 };              /* the palettes a game may read its sheet in */

typedef struct PeReResults {
    PeReRunScore score;
    unsigned player;                            /* 0 or 1 */
    uint8_t scenario_b, ranked;                 /* ranked 0: the run isn't known from its start */
    uint16_t saves;
    PeReRewards won;                            /* what is new with this run (pe_re_rewards.h) */
    /* what the game asks for, each step: the picture behind (320 x 240, NULL: black) and the song, both without
     * the game's prefix */
    const char *backdrop, *song;
    int song_pair;                              /* the song is a sub bank's two sequences */
    int room_song;                              /* no song yet: the room's own plays on, at `music` */
    int dark, music;                            /* taken off every colour (0-255); the song's volume in 255ths */
    int part;                                   /* the words that are up, the game's own numbers, 0 none */
    int text, text_blend;                       /* their colour (0x80 as drawn) and whether they mix */
    /* the game's own steps */
    int step, turn, sub, count, chain, next_part;
    const char *next_backdrop;
    int fade, fade_add, song_left, song_main;
} PeReResults;

typedef struct PeReResultsArt {
    const uint8_t *backdrop;                    /* RGBA32 as ReHost title_picture gives it, NULL: black */
    const uint8_t *sheet[PE_RE_RESULTS_SHEETS]; /* the same, one for each of the rules' palettes */
    unsigned sheet_w, sheet_h;
} PeReResultsArt;

typedef struct PeReResultsRules {
    const char *sheet;                          /* the letters' picture, "results/ui" */
    uint8_t palettes[PE_RE_RESULTS_SHEETS];
    unsigned npalettes;
    void (*start)(PeReResults *r);
    int (*step)(PeReResults *r, int skip);      /* a 60th of a second, `skip`: the button is held; 1 once it is over */
    void (*draw)(const PeReResults *r, const PeReResultsArt *art, uint8_t rgb24[PE_RE_RESULTS_W * PE_RE_RESULTS_H * 3]);
    /* the backdrops that show who played, which a story pack may replace, ending with NULL */
    const char *const *portraits;
} PeReResultsRules;

/* A story pack's picture, `w` x `h` of any size, for a window `win_w` x `win_h`. As much of it shows as fits: a wide one
 * fills a wide window, a 4:3 one keeps its shape between black bars, and in a narrower window a wide one loses its
 * sides. Never less than its middle 4:3, where the words go. Black where it is see-through. malloc'd RGBA32, or NULL. */
uint8_t *pe_re_results_fit(const uint8_t *rgba, unsigned w, unsigned h, unsigned win_w, unsigned win_h);
/* Where the 320 x 240 screen lies in such a window: the largest 4:3 in its middle. */
void pe_re_results_middle(unsigned win_w, unsigned win_h, unsigned *x, unsigned *y, unsigned *w, unsigned *h);
/* The words over it: what of `page` (320 x 240 RGB, as the rules drew it over `bare`, RGBA) isn't the backdrop. */
void pe_re_results_words(uint8_t *window, unsigned win_w, unsigned win_h, const uint8_t *page, const uint8_t *bare);

#endif
