/* See pe_re_words_pe1.h. */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_re_layer.h"
#include "pe_re_skin.h"
#include "pe_re_stage.h"
#include "pe_re_told.h"
#include "pe_re_ui_pe1.h"
#include "pe_re_words_pe1.h"

#include "pe_hooks.h"
#include "pe_mod_host.h"
#include "ui/pe_ui.h"

enum { OVER_DIM = 0xD8 };                             /* how much of a menu is hidden behind what is told over it */
enum { NOTICE_MS = 4000, TICK_MOST_MS = 100 };       /* as long as PE's pop-ups; a paused game's time isn't counted */

static PeRePics s_sheets[PE_RE_SKIN_SHEETS];         /* what they are written with, while a game is up */
static PeSurface s_surf;                             /* the whole window; only a strip of it is drawn and shown */
static PeReTold s_told;
static int s_telling, s_told_w, s_told_h, s_told_top, s_over;
static char s_notice[256];
static int s_notice_left, s_notice_up, s_notice_w, s_notice_h;
static Uint64 s_notice_at;

static PeReSkinArt art(void) { return (PeReSkinArt){.store = pe_re_stage_store(), .sheets = s_sheets}; }

/* The look the words are written in, NULL when there is none or nowhere to write. */
static const PeReSkinWindow *letters(int *w, int *h) {
    if (!pe_re_stage_game() || !pe_ui_gpu_ready() || !pe_ui_gpu_window_size(w, h) || *w < 160 || *h < 120) return NULL;
    const PeReSkin *skin = pe_re_ui_pe1_skin();
    return skin ? skin->window : NULL;
}

/* ---- a message ---- */

static int draw_told(const PeReSkinWindow *own, int w, int h) {
    const PeReSkinArt with = art();
    int top = 0, end = 0;
    if (!pe_ui_surface_begin(&s_surf, w, h) || !own->tell(&s_told, &with, s_surf.pixels, w, h, &top, &end) || end <= top) return 0;
    s_told_w = w, s_told_h = h, s_told_top = top;
    uint8_t *p = s_surf.pixels + (size_t)top * (size_t)w * 4, *const to = s_surf.pixels + (size_t)end * (size_t)w * 4;
    for (; s_over && p < to; p += 4) p[3] = (uint8_t)(p[3] + (255 - p[3]) * OVER_DIM / 255);
    return pe_re_layer_low(s_surf.pixels + (size_t)top * (size_t)w * 4, w, end - top, h - end);
}

static int begin(const char *text, int over) {
    char paged[PE_RE_TOLD_MAX];
    int w = 0, h = 0;
    const PeReSkinWindow *own = letters(&w, &h);
    const PeReSkinArt with = art();
    if (!own || !own->pages || !own->tell || !own->pages(text, &with, paged, sizeof paged) || !pe_re_told_open(&s_told, paged)) return 0;
    pe_re_ui_pe1_caption_show(NULL);                 /* the place is a message's now */
    pe_re_ui_pe1_item_preview(NULL, 0, NULL);
    s_over = over;
    s_telling = draw_told(own, w, h);
    if (!s_telling) pe_re_layer_low(NULL, 0, 0, 0);
    return s_telling;
}

int pe_re_words_tell(const char *text) { return begin(text, 0); }

int pe_re_words_tell_over(const char *text, int *top) {
    if (!begin(text, 1)) return 0;
    *top = s_told_top;
    return 1;
}

int pe_re_words_top(void) { return s_told_top; }
int pe_re_words_telling(void) { return s_telling; }

void pe_re_words_end(void) {
    if (s_telling) pe_re_layer_low(NULL, 0, 0, 0);
    s_telling = 0;
}

int pe_re_words_step(int confirm, int cancel, int held) {
    int w = 0, h = 0;
    const PeReSkinWindow *own = letters(&w, &h);
    const int now = pe_re_told_step(&s_told, confirm, cancel, held);
    if (!s_telling || now == PE_RE_TOLD_OVER) return 0;
    if (now != PE_RE_TOLD_DRAW && w == s_told_w && h == s_told_h) return 1;
    return own && own->tell && draw_told(own, w, h);
}

/* ---- what somebody says in a scene ---- */

int pe_re_words_caption(const char *text) {
    int w = 0, h = 0, top = 0, end = 0;
    const PeReSkinWindow *own = letters(&w, &h);
    const PeReSkinArt with = art();
    return own && own->caption && pe_ui_surface_begin(&s_surf, w, h) &&
           own->caption(text, &with, s_surf.pixels, w, h, &top, &end) && end > top &&
           pe_re_layer_low(s_surf.pixels + (size_t)top * (size_t)w * 4, w, end - top, h - end);
}

/* ---- a line along the top ---- */

static int draw_notice(void) {
    int w = 0, h = 0, top = 0, end = 0;
    const PeReSkinWindow *own = letters(&w, &h);
    const PeReSkinArt with = art();
    s_notice_w = w, s_notice_h = h;
    return own && own->notice && pe_ui_surface_begin(&s_surf, w, h) &&
           own->notice(s_notice, &with, s_surf.pixels, w, h, &top, &end) && !top && end > 0 &&
           pe_re_layer_top(s_surf.pixels, w, end);
}

static void notice_end(void) {
    if (s_notice_up) pe_re_layer_top(NULL, 0, 0);
    s_notice_up = 0, s_notice_left = 0;
}

int pe_re_words_notice(const char *text) {
    if (!text || !*text || strlen(text) >= sizeof s_notice) return 0;
    snprintf(s_notice, sizeof s_notice, "%s", text);
    s_notice_up = draw_notice();
    if (!s_notice_up) {
        pe_re_layer_top(NULL, 0, 0);
        s_notice_left = 0;
        return 0;
    }
    s_notice_left = NOTICE_MS, s_notice_at = SDL_GetTicks();
    pe_mod_log(NULL, "toast: %s", text);
    return 1;
}

static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_notice_up) return 0;
    const Uint64 now = SDL_GetTicks(), gone = now - s_notice_at;
    int w = 0, h = 0;
    s_notice_at = now;
    if (!pe_re_ui_pe1_covers()) s_notice_left -= gone > TICK_MOST_MS ? TICK_MOST_MS : (int)gone;
    if (s_notice_left <= 0 || !pe_re_stage_game()) notice_end();
    else if (pe_ui_gpu_window_size(&w, &h) && (w != s_notice_w || h != s_notice_h) && !draw_notice()) notice_end();
    return 0;
}

void pe_re_words_init(const char *mod_id) { pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_LATE, mod_id); }

void pe_re_words_shutdown(void) {
    pe_re_words_end();
    notice_end();
    pe_re_layer_free();
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&s_sheets[i]);
    pe_ui_surface_free(&s_surf);
}
