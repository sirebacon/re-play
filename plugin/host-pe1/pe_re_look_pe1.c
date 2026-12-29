/* See pe_re_look_pe1.h. */
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>

#include "pe_re_look_pe1.h"
#include "pe_re_skin.h"
#include "pe_re_stage.h"
#include "pe_re_ui_pe1.h"
#include "pe_re_words_pe1.h"

#include "pe_game.h"
#include "pe1/pad_state.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "ui/pe_ui.h"

enum { RAW_BACK = 0x1000 | 0x2000, RAW_CROSS = 0x4000, STEP_NS = 1000000000 / 30, STEPS_MOST = 3 };

static PeRePics s_sheets[PE_RE_SKIN_SHEETS];
static int s_up, s_fresh, s_w, s_h, s_top;
static uint16_t s_item;
static char s_name[64];
static u16 s_raw, s_new;
static Uint64 s_at;

static int draw(void) {
    const PeReSkin *skin = pe_re_ui_pe1_skin();
    const PeReSkinArt art = {.store = pe_re_stage_store(), .sheets = s_sheets};
    if (!skin || !skin->window || !skin->window->look_at || !pe_ui_gpu_window_size(&s_w, &s_h) || s_w <= 0 || s_h <= 0) return 0;
    uint8_t *rgba = malloc((size_t)s_w * (size_t)s_h * 4);
    const int ok = rgba && skin->window->look_at(s_item, s_name, &art, rgba, s_w, s_h, s_top) &&
                   !pe_re_ui_pe1_show_window(rgba, (unsigned)s_w, (unsigned)s_h);
    free(rgba);
    return ok;
}

void pe_re_look_close(void) {
    if (!s_up) return;
    s_up = 0;
    pe_re_words_end();
    pe_re_ui_pe1_show_window(NULL, 0, 0);
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&s_sheets[i]);
}

int pe_re_look_open(uint16_t item, const char *name, const char *text) {
    pe_re_look_close();
    if (pe_re_words_telling() || !pe_re_words_tell_over(text, &s_top)) return 0;
    s_up = 1, s_item = item;
    snprintf(s_name, sizeof s_name, "%s", name);
    s_fresh = 1, s_new = 0, s_raw = (u16)~g_PadPackets[0].buttons, s_at = SDL_GetTicksNS();
    if (draw()) return 1;
    pe_re_look_close();
    return 0;
}

int pe_re_look_up(void) { return s_up; }

/* PE's menu takes Cross as it is let go, a frame or two after the pad says so and one button a frame
 * (MenuInput_DispatchQueuedEvents): it has heard them all once it has been silent for a while. */
enum { QUIET_FRAMES = 6, QUIET_MS = 100 };
static int s_quiet;
static Uint64 s_heard;

void pe_re_look_heard(void) { s_quiet = 0, s_heard = SDL_GetTicks(); }

int pe_re_look_held(void) {
    if (s_up || (u16)~g_PadPackets[0].buttons) pe_re_look_heard();
    return ++s_quiet <= QUIET_FRAMES || SDL_GetTicks() - s_heard < QUIET_MS;
}

/* A menu's frames come at any rate; the words go at 30 a second. */
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_up) return 0;
    const u16 raw = (u16)~g_PadPackets[0].buttons;
    if (!raw) s_fresh = 0;                                  /* the Cross that opened it isn't one for it */
    else if (!s_fresh) s_new |= (u16)(raw & ~s_raw);
    s_raw = raw;
    const Uint64 now = SDL_GetTicksNS();
    if (now - s_at > (Uint64)STEPS_MOST * STEP_NS) s_at = now - STEP_NS;
    for (; s_up && now - s_at >= STEP_NS; s_at += STEP_NS) {
        const u16 hit = s_new;
        s_new = 0;
        if (!pe_re_words_step(hit & RAW_CROSS, hit & RAW_BACK, s_fresh ? 0 : raw & (RAW_CROSS | RAW_BACK))) pe_re_look_close();
    }
    int w = 0, h = 0;
    if (s_up && pe_ui_gpu_window_size(&w, &h) && (w != s_w || h != s_h)) {
        s_top = pe_re_words_top();
        if (!draw()) pe_re_look_close();
    }
    return 0;
}

void pe_re_look_init(const char *mod_id) { pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_NORMAL, mod_id); }
