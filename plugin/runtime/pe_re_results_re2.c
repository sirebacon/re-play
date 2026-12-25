/* RE2's results screen (Bio2/prog/ENDING.C: Ending_fade_unk's steps 4 to 10 and 17 to 19, the two fades beside
 * it, Ending_draw_score and Ending_draw_rank). The character's picture comes up, the words 480 frames later (or on
 * START) for 1200 more; then what the run won, when it won something new; then, after scenario B, the notice that
 * another scenario is open. HUNK has lines of his own before his picture. The steps stand still while the screen
 * fades. What RE2 does for its other scenarios (Tofu, Extreme Battle, Brad's key) RE-Play doesn't have. */
#include "pe_re_game_re2.h"
#include "pe_re_results.h"
#include "pe_re_sprite.h"

#include <string.h>

/* Ending_disp_mode_tbl2, the steps by RE2's numbers */
enum { PICTURE = 5, REWARDS = 6, SONG_OUT = 7, OPENED = 8, NOTICE = 9, NOTICE_OUT = 10, HUNK_WAIT = 17, HUNK_LINES = 18, HUNK_PAGE = 19 };
enum { FADING_UP, STEPS, FADING_DOWN, BLACK, OVER, START_UP };     /* Ending_fade_flg_0, then RE-Play's */
enum { NO_WORDS, PAGE, PRIZES, LINES_1, LINES_2 };
enum { SONG_FADE = 0xB4, LETTER_H = 14, LETTERS_X = 768 /* END00.TIM's fourth page (tpage 14) */ };
enum { SHEET_WORDS, SHEET_SMG, SHEET_ROCKET, SHEET_GATLING, SHEET_LINE, SHEET_HUNK };    /* in palettes[]'s order */

/* Ending_glyph_Tbl 0 to 38: u, v and width (all 14 high) of the letters in the order below */
static const char k_letters[] = "ABCDEFGHIKLMNOPRSTUVWXY0123456789.!/:\1 ";
static const uint8_t k_glyphs[][3] = {
    {0x00, 0x00, 13}, {0x0F, 0x00, 13}, {0x1D, 0x00, 13}, {0x2B, 0x00, 13}, {0x3A, 0x00, 11}, {0x47, 0x00, 11},
    {0x54, 0x00, 14}, {0x71, 0x20, 12}, {0x66, 0x00, 6},  {0x70, 0x00, 13}, {0x7F, 0x00, 11}, {0x8C, 0x00, 14},
    {0x9A, 0x00, 13}, {0xA8, 0x00, 14}, {0xB7, 0x00, 11}, {0xC5, 0x00, 13}, {0xD4, 0x00, 10}, {0xE1, 0x00, 12},
    {0xEE, 0x00, 13}, {0x00, 0x0E, 14}, {0x0E, 0x0E, 14}, {0x1C, 0x0E, 14}, {0x2A, 0x0E, 14}, {0x38, 0x0E, 14},
    {0x46, 0x0E, 14}, {0x54, 0x0E, 14}, {0x62, 0x0E, 14}, {0x70, 0x0E, 14}, {0x7E, 0x0E, 14}, {0x8C, 0x0E, 14},
    {0x9A, 0x0E, 14}, {0xA8, 0x0E, 14}, {0xB6, 0x0E, 14}, {0xC4, 0x0E, 10}, {0xD5, 0x0E, 8},  {0xE0, 0x0E, 14},
    {0xF0, 0x0E, 10}, {0x98, 0x20, 10}, {0xF1, 0x20, 8}};

/* Main.C Fade_set and System_trans: the brightness taken off everything, drawn and then moved each frame;
 * past either end the tile is gone (Fade_status). */
static void fade_step(PeReResults *r) {
    r->dark = 0;
    if (r->fade < 0) return;
    r->dark = r->fade >> 7;
    r->fade += r->fade_add;
    if (r->fade > 0x7FFF) r->fade = -1;
}

/* Ending_fade_out: `backdrop` NULL is a black one */
static void fade_up(PeReResults *r, const char *backdrop) {
    r->turn = FADING_UP;
    r->fade = 0x8000 - 0x100, r->fade_add = -0x100;
    r->backdrop = backdrop;
}

/* Ending_fade_in: at its end the words and the picture go; then `next` (STEPS, or START_UP with new words) */
static void fade_down(PeReResults *r, int next) {
    r->turn = FADING_DOWN, r->chain = next;
    r->fade = 0, r->fade_add = 0x100;
}

/* SND.C Snd_bgm_fade_ON(0xB4, 0x18): the song falls evenly to nothing over 180 frames, and the main volume to
 * 98 hundredths of itself on every one. */
static void song_fades(PeReResults *r) { r->song_left = SONG_FADE; }
static void song_step(PeReResults *r) {
    if (r->song_left <= 0) return;
    r->song_left--;
    r->song_main = r->song_main * 98 / 100;
    r->music = 255 * r->song_main * r->song_left / (127 * SONG_FADE);
}
static void song_starts(PeReResults *r, const char *song, int pair) {
    r->song = song, r->song_pair = pair, r->room_song = 0;
    r->music = 255, r->song_main = 127, r->song_left = 0;
}

static void words_up(PeReResults *r, int part) { r->part = part, r->text = 0, r->text_blend = 1; }

static void black(PeReResults *r) {                         /* Ending_exit: 60 black frames */
    r->turn = BLACK, r->count = 0;
    r->backdrop = NULL, r->part = NO_WORDS;
}

static void re2_start(PeReResults *r) {
    r->music = 255, r->song_main = 127, r->fade = -1;
    if (r->score.timed_only) {                              /* Ending_init: the room's song dies away in the dark */
        r->step = HUNK_WAIT, r->turn = STEPS;
        r->room_song = 1;
        song_fades(r);
        return;
    }
    r->step = PICTURE, r->count = 1;                        /* step 4 */
    fade_up(r, r->player ? "results/end11" : "results/end10");
    song_starts(r, "music/main2a", 0);
    fade_step(r);
}

/* The character's picture and the words, the same for HUNK (steps 5 and 19). */
static void page_step(PeReResults *r, int skip) {
    if (skip) {
        if (!r->sub) r->count = 480;
        else if (r->count >= 300) r->count = 1201;
    }
    if (r->count == 480 && !r->sub) {
        words_up(r, PAGE);
        r->sub = 1, r->count = 0;
    }
}

/* Ending_fade_unk: `count` is Ending_tline_cnt, `sub` Ending_step_f. */
static void timeline(PeReResults *r, int skip) {
    switch (r->step) {
    case PICTURE:
        page_step(r, skip);
        if (r->count < 1201) break;
        if (r->won.items) {
            r->step = REWARDS;
            r->next_part = PRIZES;
            fade_down(r, START_UP);
        } else {
            r->step = SONG_OUT;
            song_fades(r);
            fade_down(r, STEPS);
        }
        r->count = 0;
        break;
    case REWARDS:
        if (r->count >= 301 && skip) r->count = 901;
        if (r->count < 901) break;
        song_fades(r);
        fade_down(r, STEPS);
        r->step = SONG_OUT, r->count = 0;
        break;
    case SONG_OUT:                                          /* then RE2 saves for the other scenario */
        if (r->song_left) break;
        r->song = NULL;
        if (!r->scenario_b) { black(r); break; }
        r->step = OPENED, r->count = 0;
        break;
    case OPENED:
        if (!(r->won.unlocked & PE_RE2_OPEN_4TH)) { black(r); break; }
        fade_up(r, "results/end12");
        song_starts(r, "music/sub_33", 1);
        r->step = NOTICE, r->count = 0;
        break;
    case NOTICE:
        if (skip && r->count >= 181) r->count = 341;
        if (r->count < 341) break;
        fade_down(r, STEPS);
        r->step = NOTICE_OUT, r->count = 0;
        break;
    case NOTICE_OUT:                                        /* and saves for it */
        if (r->count == 60) black(r);
        break;
    case HUNK_WAIT:
        if (r->song_left) break;
        song_starts(r, "music/main30", 0);
        fade_up(r, NULL);
        r->step = HUNK_LINES, r->count = 0;
        break;
    case HUNK_LINES:
        if (r->count == 180) words_up(r, LINES_1);
        if (r->count == 500) fade_down(r, STEPS);
        if (r->count == 640) words_up(r, LINES_2);
        if (r->count == 1060) {
            fade_down(r, STEPS);
            song_fades(r);
        }
        if (r->count != 1200) break;
        fade_up(r, "results/end15");
        song_starts(r, "music/main2a", 0);
        r->step = HUNK_PAGE, r->count = 0, r->sub = 0;
        break;
    case HUNK_PAGE:                                         /* START, past 1200, leaves without the fade */
        page_step(r, skip);
        if (r->count == 1200) {
            song_fades(r);
            fade_down(r, STEPS);
        }
        if (r->count >= 1301) black(r);
        break;
    }
    r->count++;
}

static int re2_step(PeReResults *r, int skip) {
    switch (r->turn) {
    case FADING_UP:
        if (r->fade < 0) r->turn = STEPS;
        break;
    case FADING_DOWN:
        if (r->fade < 0) r->turn = r->chain, r->part = NO_WORDS, r->backdrop = NULL;
        break;
    case START_UP:                                          /* the prizes are there at once, no ramp of their own */
        fade_up(r, NULL);
        r->part = r->next_part, r->text = 0x80, r->text_blend = 0;
        break;
    case STEPS: timeline(r, skip); break;
    case BLACK:
        if (++r->count > 60) r->turn = OVER;
        break;
    }
    if (r->part && r->text_blend) {                         /* Ending_draw_score: 0x101010 a frame, */
        r->text += 0x10;
        if (r->text >= 0xF0) r->text = 0x80, r->text_blend = 0;    /* past 0xF0F0EF as drawn */
    }
    fade_step(r);
    song_step(r);
    return r->turn == OVER;
}

typedef struct { const PeReResults *r; const PeReResultsArt *art; uint8_t *out; } Page;

/* A piece of the sheet, `w` x `h` on the screen from `uw` x `vh` in it (nearest texel, as the console draws). */
static void piece(const Page *p, int sheet, int x, int y, int u, int v, int uw, int vh, int w, int h) {
    const int tint[3] = {p->r->text, p->r->text, p->r->text};
    const uint8_t *from = p->art->sheet[sheet];
    if (!from) return;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const unsigned su = (unsigned)(u + i * uw / w), sv = (unsigned)(v + j * vh / h);
            if (su < p->art->sheet_w && sv < p->art->sheet_h)
                pe_re_sprite_put(p->out, x + i, y + j, from + 4 * (sv * p->art->sheet_w + su), tint, p->r->text_blend);
        }
}

static void words(const Page *p, int x, int y, const char *text) {
    for (; *text; text++) {
        const char *at = strchr(k_letters, *text);
        if (!at) continue;
        const uint8_t *g = k_glyphs[at - k_letters];
        piece(p, SHEET_WORDS, x, y, LETTERS_X + g[0], g[1], g[2], LETTER_H, g[2], LETTER_H);
        x += g[2];
    }
}

static void two(const Page *p, const int x[2], int y, unsigned value) {
    const char d[2][2] = {{(char)('0' + value / 10 % 10), 0}, {(char)('0' + value % 10), 0}};
    for (int i = 0; i < 2; i++) words(p, x[i], y, d[i]);
}

/* Ending_result_rec_tbl's places */
static void results_page(const Page *p) {
    const PeReResults *r = p->r;
    words(p, 60, 25, "CONGRATULATIONS!!");
    if (r->ranked) {
        const char rank[2] = {(char)('A' + r->score.rank), 0};
        words(p, 30, 76, "RANKING");
        words(p, 240, 76, rank);
    }
    words(p, 30, 108, "CLEAR GAME");
    if (r->score.timed_only) words(p, 224, 108, "HUNK");
    else words(p, r->player ? 201 : 210, 108, r->player ? r->scenario_b ? "CLAIRE B" : "CLAIRE A"
                                                         : r->scenario_b ? "LEON B" : "LEON A");
    if (r->ranked) {                                    /* past 99 hours the hours stay 99, past 198:59:57 all is */
        static const int k_x[3][2] = {{195, 209}, {233, 247}, {271, 285}};
        const uint32_t t = r->score.ticks;
        const unsigned hours = t / 216000u, all = t > 0x28FE204u;
        words(p, 30, 140, "TOTAL TIME");
        two(p, k_x[0], 140, all || hours >= 99 ? 99 : hours);
        words(p, 223, 140, ":");
        two(p, k_x[1], 140, all ? 59 : t / 3600u % 60);
        words(p, 261, 140, ":");
        two(p, k_x[2], 140, all ? 59 : t / 60u % 60);
    }
    if (!r->score.timed_only) {
        static const int k_x[2] = {233, 247};
        words(p, 30, 172, "NUMBER OF SAVES");
        two(p, k_x, 172, r->saves >= 99 ? 99 : r->saves);
    }
}

static void prizes_page(const Page *p) {                    /* records 18 to 24, glyphs 54 to 56 and 48 */
    static const struct { uint8_t bit, sheet, x, v; } k_prizes[] = {
        {PE_RE2_WON_SMG, SHEET_SMG, 28, 0}, {PE_RE2_WON_ROCKET, SHEET_ROCKET, 122, 0x48},
        {PE_RE2_WON_GATLING, SHEET_GATLING, 216, 0x90}};
    for (int i = 0; i < 3; i++)
        if (p->r->won.items & k_prizes[i].bit) piece(p, k_prizes[i].sheet, k_prizes[i].x, 80, 0, k_prizes[i].v, 0x70, 0x48, 0x54, 0x36);
    piece(p, SHEET_LINE, 32, 150, 256, 0xC0, 0xFE, 0x20, 0xFE, 0x20);
    words(p, 99, 30, "YOUR REWARD");
    words(p, 71, 200, "CHECK ITEM BOX!!");
}

static void re2_draw(const PeReResults *r, const PeReResultsArt *art, uint8_t *rgb24) {
    const Page p = {r, art, rgb24};
    if (!art->backdrop) memset(rgb24, 0, PE_RE_RESULTS_W * PE_RE_RESULTS_H * 3);
    else for (int i = 0; i < PE_RE_RESULTS_W * PE_RE_RESULTS_H; i++) memcpy(rgb24 + 3 * i, art->backdrop + 4 * i, 3);
    if (r->part == PAGE) results_page(&p);
    if (r->part == PRIZES) prizes_page(&p);
    if (r->part == LINES_1) piece(&p, SHEET_HUNK, 32, 90, 512, 0, 0xFE, 0x30, 0xFE, 0x30);     /* records 0 and 1 */
    if (r->part == LINES_2) piece(&p, SHEET_HUNK, 32, 97, 512, 0x30, 0xFE, 0x20, 0xFE, 0x20);
    if (r->dark <= 0) return;                               /* the fade: a subtracting tile over everything */
    for (int i = 0; i < PE_RE_RESULTS_W * PE_RE_RESULTS_H * 3; i++)
        rgb24[i] = rgb24[i] > r->dark ? (uint8_t)(rgb24[i] - r->dark) : 0;
}

static const char *const k_portraits[] = {"results/end10", "results/end11", "results/end15", NULL};

const PeReResultsRules pe_re_results_re2 = {
    /* END00.TIM and its CLUTs, by row: the letters' 0x7DC0, the prizes' 0x7C00 to 0x7C80, 0x7D40, HUNK's 0x7D80 */
    .sheet = "results/ui", .palettes = {7, 0, 1, 2, 5, 6}, .npalettes = 6,
    .start = re2_start, .step = re2_step, .draw = re2_draw,
    .portraits = k_portraits,
};
