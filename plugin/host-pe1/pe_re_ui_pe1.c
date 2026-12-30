/* PE1 GPU overlay renderer for RE-Play Phase C (pe_re_ui_pe1.h).
 *
 * Pure presentation + normalized pad-input layer:
 *   - Consumes read-only PeReUiFrame snapshots emitted by PeReMenu.
 *   - Renders crisp antialiased UI via mods/host/ui/pe_ui.h (works at 320x240 and HD/widescreen).
 *   - Captures PS1 pad input with anti-bleed (PE_HOOK_FRAME / PE_HOOK_TEXTBOXES) and plays native
 *     menu SFX on move/confirm/cancel.
 *   - Renders the non-blocking Field Context Prompt Pill via pe_ui_gpu_show_hud() with dirty-check
 *     caching so idle frames do zero rasterization. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_canvas.h"
#include "pe_re_skin.h"
#include "pe_re_ui_pe1.h"
#include "pe_re_recovery_pe1.h"
#include "pe_re_stage.h"
#include "pe_re_ui_draw.h"
#include "pe_re_layer.h"
#include "pe_re_words_pe1.h"
#include "pe_re_choice.h"
#include "pe_re_game_pack.h"
#include "pe_re_item_rules.h"
#include "pe_re_menu.h"
#include "pe_re_session.h"

#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_host.h"
#include "pe1/aya.h"
#include "pe1/field_movement.h"
#include "pe1/field_sfx.h"
#include "pe1/menu_sound.h"
#include "pe1/pad_state.h"
#include "ui/pe_ui.h"

#define FIELD_LOCK   0xFE
#define FIELD_UNLOCK 0xFF

/* PS1 active-high pad bits (~g_PadPackets[0].buttons). */
#define RAW_SELECT   0x0001u
#define RAW_START    0x0008u
#define RAW_UP       0x0010u
#define RAW_RIGHT    0x0020u
#define RAW_DOWN     0x0040u
#define RAW_LEFT     0x0080u
#define RAW_L1       0x0400u
#define RAW_R1       0x0800u
#define RAW_TRIANGLE 0x1000u
#define RAW_CIRCLE   0x2000u
#define RAW_CROSS    0x4000u

static int s_open;
static int s_locked;
static int s_taken;
static int s_fresh;
static u32 s_saved_bits;
static u16 s_raw_prev;
static int s_rep_dir;
static int s_rep_timer;
static int s_pending_in;
static int s_pending_delta;
static int s_pending_pane;

static PeSurface s_menu_surf;
static PeRePics s_icons;         /* held while a menu is open */
static PeRePics s_docs;          /* an open file: its cover and page */
static PeReMapArt s_map;
static PeRePics s_sheets[PE_RE_SKIN_SHEETS];   /* a skin's own art */
static PeReUiFrame s_whole;      /* the frame up when it has the whole window: what blinks is drawn again */
static int s_is_whole, s_whole_w, s_whole_h;
static unsigned s_beat, s_look;
static PeSurface s_prompt_surf;
static PeReFieldPrompt s_last_prompt;
static PeRePics s_note_sheets[PE_RE_SKIN_SHEETS];                 /* what it is written with in the game's letters */
static int s_prompt_visible;
static PeSurface s_preview_surf;
static PeRePics s_preview_pics;
static int s_preview_visible;
static const char *s_preview_game;
static uint16_t s_preview_item, s_preview_with[2];
static char s_preview_label[64];
static int s_preview_win_w, s_preview_win_h;
static PeSurface s_caption_surf;
static char s_caption[200];                      /* the one drawn, for a window this size */
static int s_caption_win_w, s_caption_win_h;

static void field_event(int value) {
    BattleEntity *aya = pe_player();
    Script_QueueFieldSfx(value, 0, 0, aya ? aya->fieldSfxId : 0, 0);
}

static PeReChoice s_ask;         /* the question up (count 0: none) and its answer until it is read */
static int s_answer = -1;
static int s_linger;             /* frames an answered question stays, so one asked next (a keyboard's) doesn't flicker */
static int s_ask_w, s_ask_h;     /* the window it is drawn for */

static PeReUiDraw pictures(void) {
    return (PeReUiDraw){.store = pe_re_stage_store(), .icons = &s_icons, .docs = &s_docs, .map = &s_map, .sheets = s_sheets,
                        .life = g_AyaSaveState.current_hp, .life_max = g_AyaSaveState.max_hp};
}

/* The kept frame as the whole window, as it blinks now. */
static int show_whole(int w, int h) {
    const PeReUiDraw d = pictures();
    s_look = pe_re_ui_look(&s_whole, s_beat);
    if (!pe_ui_surface_begin(&s_menu_surf, w, h) || !pe_re_ui_draw_window(&s_menu_surf, &s_whole, w, h, s_look, &d)) return 0;
    pe_ui_surface_finish(&s_menu_surf);
    s_whole_w = w, s_whole_h = h;
    return pe_ui_gpu_show(&s_menu_surf, 0, 0, 0.0f);
}

/* A question starts its arrow over at each move, so it is never the same page. */
static int same_page(const PeReUiFrame *a, const PeReUiFrame *b) {
    return a->screen == b->screen && a->screen != PE_RE_SCREEN_CHOICE && a->map.on == b->map.on && a->map.page == b->map.page && a->doc.on == b->doc.on &&
           a->doc.item == b->doc.item && a->doc.page == b->doc.page;
}

/* 1 when the frame's skin has it over the whole window, and it is up. */
static int present_whole(const PeReUiFrame *frame, int w, int h) {
    const PeReUiDraw d = pictures();
    if (!pe_re_ui_window(frame, &d)) return 0;
    if (!s_is_whole || !same_page(&s_whole, frame)) s_beat = 0;
    s_whole = *frame;
    return show_whole(w, h);
}

/* Once a field frame, 30 a second: what blinks, and a window that changed its size. */
static void step_whole(void) {
    int w = 0, h = 0;
    if (!s_open || !s_is_whole || !pe_ui_gpu_window_size(&w, &h)) return;
    s_beat++;
    if (s_pending_in != PE_RE_UI_IN_NONE) return;                      /* a press: the next frame is drawn anyway, once will do */
    if (w != s_whole_w || h != s_whole_h || pe_re_ui_look(&s_whole, s_beat) != s_look) show_whole(w, h);
}

/* The pad is the menu's, from the next press on */
static void take_pad(void) {
    pe_re_ui_pe1_item_preview(NULL, 0, NULL);
    s_open = 1;
    s_fresh = 1;
    s_rep_dir = 0;
    s_rep_timer = 0;
    s_pending_in = PE_RE_UI_IN_NONE;
}

static int present(const PeReUiFrame *frame) {
    if (!frame || !pe_ui_gpu_ready() || !pe_ui_font_ready()) return 0;
    int win_w = 0, win_h = 0;
    if (!pe_ui_gpu_window_size(&win_w, &win_h) || win_w < 240 || win_h < 180) return 0;

    s_is_whole = present_whole(frame, win_w, win_h);
    float sc = (float)win_h / 540.0f;
    if (sc < 0.62f) sc = 0.62f;
    if (sc > 1.75f) sc = 1.75f;

    float canvas_w, canvas_h;
    pe_re_ui_canvas(frame, &canvas_w, &canvas_h);
    int pw = (int)(canvas_w * sc);
    int ph = (int)(canvas_h * sc);
    if (pw > win_w - 20) pw = win_w - 20;
    if (ph > win_h - 20) ph = win_h - 20;
    if (!s_is_whole) {
        if (pw < 200 || ph < 150 || !pe_ui_surface_begin(&s_menu_surf, pw, ph)) return 0;
        const PeReUiDraw d = pictures();
        pe_re_ui_draw(&s_menu_surf, frame, pw, ph, sc, &d);
        pe_ui_surface_finish(&s_menu_surf);
        if (!pe_ui_gpu_show(&s_menu_surf, (win_w - pw) / 2, (win_h - ph) / 2, 0.56f)) return 0;
    }

    if (!s_open) {
        take_pad();
        if (!s_locked) { field_event(FIELD_LOCK); s_locked = 1; }
    }
    return 1;
}

int pe_re_ui_pe1_present(const PeReUiFrame *frame) {
    if (frame && frame->screen == PE_RE_SCREEN_BATTLE_RECOVERY) {      /* one of PE's battle menus, not the overlay */
        if (!pe_re_recovery_show(frame)) return 0;
        if (!s_open) take_pad();
        return 1;
    }
    if (!present(frame)) return 0;
    s_ask.count = s_linger = 0;                  /* a menu takes the screen from a question */
    return 1;
}

int pe_re_ui_pe1_poll(int *out_delta, int *out_pane) {
    const int ev = s_pending_in;
    if (out_delta) *out_delta = s_pending_delta;
    if (out_pane) *out_pane = s_pending_pane;
    s_pending_in = PE_RE_UI_IN_NONE;
    s_pending_delta = 0;
    s_pending_pane = 0;
    return ev;
}

void pe_re_ui_pe1_hide(void) {
    s_ask.count = s_linger = 0;
    if (s_open) {
        if (!pe_re_recovery_up()) pe_ui_gpu_hide();
        s_open = 0;
    }
    pe_re_recovery_hide();
    pe_re_pics_clear(&s_icons);
    pe_re_pics_clear(&s_docs);
    pe_re_map_art_clear(&s_map);
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&s_sheets[i]);
    if (s_is_whole) pe_re_canvas_forget();
    s_is_whole = 0;
    if (s_locked) {
        field_event(FIELD_UNLOCK);
        s_locked = 0;
    }
    s_pending_in = PE_RE_UI_IN_NONE;
    s_rep_dir = 0;
    s_rep_timer = 0;
}

static const PeReSkin *game_skin(void) { return pe_re_ui_pe1_skin(); }
const PeReSkin *pe_re_ui_pe1_skin(void) {
    const PeReGamePack *pack = pe_re_game_pack(pe_re_stage_game());
    if (!pack) pack = pe_re_game_pack_first();
    return pe_re_skin_chosen(pack ? pack->skin : NULL);
}

static int draw_ask(void) {
    static PeReUiFrame frame;
    pe_re_choice_frame(&s_ask, game_skin(), &frame);
    pe_ui_gpu_window_size(&s_ask_w, &s_ask_h);
    return present(&frame);
}

int pe_re_ui_pe1_ask(const char *question, const char *const labels[], int count, int at) {
    s_answer = -1;
    if (pe_re_choice_open(&s_ask, question, labels, count, at) && draw_ask()) {
        s_linger = 0;
        return 1;
    }
    if (s_open) pe_re_ui_pe1_hide();
    s_ask.count = 0;
    return 0;
}

int pe_re_ui_pe1_covers(void) { return s_open && s_ask.count <= 0 && !s_linger && !pe_re_recovery_up(); }

int pe_re_ui_pe1_asking(void) { return s_ask.count > 0; }

int pe_re_ui_pe1_answer(void) {
    const int answer = s_answer;
    s_answer = -1;
    return answer;
}

void pe_re_ui_pe1_ask_forget(void) {
    s_answer = -1;
    if (s_ask.count > 0 || s_linger) pe_re_ui_pe1_hide();
}

/* The question's own pad step, once the field's logic has run, so the Cross that answers it isn't the field's too. */
static void step_ask(void) {
    int delta = 0, pane = 0, w = 0, h = 0;
    const PeReUiInput input = (PeReUiInput)pe_re_ui_pe1_poll(&delta, &pane);
    const int before = s_ask.cursor, answer = pe_re_choice_input(&s_ask, input, delta, pane);
    if (answer != -1) {
        s_ask.count = 0, s_answer = answer, s_linger = 2;
        return;
    }
    if (s_ask.cursor != before || (pe_ui_gpu_window_size(&w, &h) && (w != s_ask_w || h != s_ask_h))) draw_ask();
}

void pe_re_ui_pe1_prompt_show(const PeReFieldPrompt *prompt) {
    if (!prompt || !prompt->active || !pe_ui_gpu_ready() || !pe_ui_font_ready()) {
        if (s_prompt_visible) {
            pe_ui_gpu_hide_hud();
            s_prompt_visible = 0;
            memset(&s_last_prompt, 0, sizeof s_last_prompt);
        }
        return;
    }
    if (s_prompt_visible && memcmp(&s_last_prompt, prompt, sizeof s_last_prompt) == 0) return;

    const PeReSkin *skin = game_skin();
    const float em = 16.0f;
    const float pad_x = 14.0f;
    char full[112];
    if (prompt->kind == PE_RE_PROMPT_ITEMS_LEFT) snprintf(full, sizeof full, "%s", prompt->label);   /* nothing to press */
    else snprintf(full, sizeof full, "%s  %s", prompt->hint[0] ? prompt->hint : "[X]", prompt->label);
    const PeReSkinWindow *own = skin && skin->window ? skin->window : NULL;
    const PeReSkinArt art = {.store = pe_re_stage_store(), .sheets = s_note_sheets};
    int own_w = 0, own_h = 0;
    uint8_t *strip = own && own->note ? own->note(full, &art, &own_w, &own_h) : NULL;
    if (strip) {
        s_prompt_visible = pe_ui_gpu_show_hud(strip, own_w, own_h, (float)own_w / (float)own_h);
        if (s_prompt_visible) s_last_prompt = *prompt;
        free(strip);
        return;
    }
    int pw = (int)ceilf(pe_ui_text_width(full, em) + pad_x * 2.0f + 10.0f);
    int ph = 36;
    if (pw < 120) pw = 120;
    if (pw > 380) pw = 380;

    if (!pe_ui_surface_begin(&s_prompt_surf, pw, ph)) return;
    const PeReSkinColours *look = pe_re_skin_colours(NULL);
    pe_re_ui_panel_frame(&s_prompt_surf, pw, ph, 8.0f, pe_re_ui_colour(look->prompt),
                     pe_ui_alpha(pe_re_ui_colour(look->accent), 0.85f));
    pe_ui_draw_text(&s_prompt_surf, pad_x, (float)ph * 0.68f, em, full, pe_re_ui_colour(look->text), PE_ALIGN_LEFT);
    pe_ui_surface_finish(&s_prompt_surf);

    if (pe_ui_gpu_show_hud(s_prompt_surf.pixels, pw, ph, (float)pw / (float)ph)) {
        s_last_prompt = *prompt;
        s_prompt_visible = 1;
    }
}

static void item_preview_hide(void) {
    if (!s_preview_visible) return;
    if (!s_caption[0] && !pe_re_words_telling()) pe_re_layer_low(NULL, 0, 0, 0);
    s_preview_visible = 0;
    s_preview_game = NULL;
    s_preview_item = 0;
    s_preview_label[0] = 0;
    pe_re_pics_clear(&s_preview_pics);
}

/* An item's one or two pictures; 0 when it has none */
static int preview_pics(const char *game, uint16_t item, PeRePic out[2]) {
    const PeReItemRules *rules = game && *game && item ? pe_re_item_rules(game) : NULL;
    char asset[64];
    snprintf(asset, sizeof asset, "%s:items/icons", game ? game : "");
    for (int half = 0; half < 2; half++) {
        const int icon = rules && rules->icon ? rules->icon(item, half) : -1;
        if (icon < 0) return half;
        out[half].rgba = pe_re_pics_get(&s_preview_pics, pe_re_stage_store(), asset, icon, &out[half].w, &out[half].h);
        if (!out[half].rgba) return half;
    }
    return 1;
}

/* It shares the subtitles' layer, the one that goes where it is told; a subtitle comes first. `with`: the two that
 * make the item, or NULL for the item itself. */
static void preview(const char *game, uint16_t item, const uint16_t *with, const char *text) {
    const PeReItemRules *rules = game && *game && item ? pe_re_item_rules(game) : NULL;
    const uint16_t a = with ? with[0] : 0, b = with ? with[1] : 0;
    int w = 0, h = 0, note_h = 0, up = 0;
    if (!rules || !rules->icon || rules->icon(item, 0) < 0 || s_open || s_caption[0] || pe_re_words_telling() || !pe_ui_gpu_ready() ||
        !pe_ui_gpu_window_size(&w, &h)) {
        item_preview_hide();
        return;
    }
    if (s_preview_visible && s_preview_item == item && s_preview_with[0] == a && s_preview_with[1] == b &&
        !strcmp(s_preview_game, game) && !strcmp(s_preview_label, text) && w == s_preview_win_w && h == s_preview_win_h)
        return;

    PeRePic pics[3][2] = {{{0}}};
    const int drawn = with ? preview_pics(game, a, pics[0]) && preview_pics(game, b, pics[1]) && preview_pics(game, item, pics[2]) &&
                                 pe_re_ui_draw_recipe_note(&s_preview_surf, (const PeRePic (*)[2])pics, w, h, &note_h, &up)
                           : preview_pics(game, item, pics[0]) &&
                                 pe_re_ui_draw_item_note(&s_preview_surf, &pics[0][0], &pics[0][1], text, w, h, &note_h, &up);
    if (!drawn || !pe_re_layer_low(s_preview_surf.pixels, s_preview_surf.w, note_h, up)) {
        item_preview_hide();
        return;
    }
    s_preview_visible = 1;
    s_preview_game = game;
    s_preview_item = item, s_preview_with[0] = a, s_preview_with[1] = b;
    s_preview_win_w = w, s_preview_win_h = h;
    snprintf(s_preview_label, sizeof s_preview_label, "%s", text);
}

void pe_re_ui_pe1_item_preview(const char *game, uint16_t item, const char *label) { preview(game, item, NULL, label ? label : ""); }

void pe_re_ui_pe1_recipe_preview(const char *game, uint16_t a, uint16_t b, uint16_t made) {
    preview(game, made, (const uint16_t[2]){a, b}, "");
}

void pe_re_ui_pe1_caption_show(const char *text) {
    int w = 0, h = 0;
    if (pe_re_words_telling()) return;                                /* a message has its place: again once that is read */
    if (!text || !*text || !pe_ui_gpu_window_size(&w, &h)) {
        if (s_caption[0]) pe_re_layer_low(NULL, 0, 0, 0);
        s_caption[0] = 0;
        return;
    }
    if (!strcmp(s_caption, text) && w == s_caption_win_w && h == s_caption_win_h) return;
    item_preview_hide();
    const float sc = (float)h / 540.0f;
    /* drawn once for these words and this window, also where it can't be shown: not again every frame */
    snprintf(s_caption, sizeof s_caption, "%s", text);
    s_caption_win_w = w, s_caption_win_h = h;
    if (pe_re_words_caption(text)) return;                           /* in the game's letters */
    if (!pe_re_ui_draw_caption(&s_caption_surf, text, w, sc) ||
        !pe_re_layer_low(s_caption_surf.pixels, s_caption_surf.w, s_caption_surf.h, (int)(30.0f * sc)))
        pe_re_layer_low(NULL, 0, 0, 0);
}

static PeSurface s_pick_surf;
static PeRePickView s_pick_view;                 /* the one drawn, for a window this size */
static int s_pick_up, s_pick_w, s_pick_h;

int pe_re_ui_pe1_pick_show(const PeRePickView *view) {
    int w = 0, h = 0;
    if (!view || s_open || !pe_ui_gpu_ready() || !pe_ui_gpu_window_size(&w, &h)) {
        if (s_pick_up) pe_re_layer_low(NULL, 0, 0, 0);
        s_pick_up = 0;
        return 0;
    }
    if (s_pick_up && w == s_pick_w && h == s_pick_h && !memcmp(view, &s_pick_view, sizeof *view)) return 1;
    item_preview_hide();
    s_caption[0] = 0;                            /* the layer is this one's now */
    s_pick_view = *view, s_pick_w = w, s_pick_h = h;
    s_pick_up = pe_re_ui_draw_pick(&s_pick_surf, view, game_skin(), w, h) &&
                pe_re_layer_low(s_pick_surf.pixels, s_pick_surf.w, s_pick_surf.h, h / 36);
    if (!s_pick_up) pe_re_layer_low(NULL, 0, 0, 0);
    return s_pick_up;
}

int pe_re_ui_pe1_window_size(unsigned *w, unsigned *h) {
    int ww = 0, wh = 0;
    if (!pe_ui_gpu_ready() || !pe_ui_gpu_window_size(&ww, &wh) || ww <= 0 || wh <= 0) return 0;
    *w = (unsigned)ww, *h = (unsigned)wh;
    return 1;
}

static int s_picture_up;
int pe_re_ui_pe1_show_window(const uint8_t *rgba, unsigned w, unsigned h) {
    if (s_open) return -1;
    if (!rgba) {
        if (s_picture_up) pe_ui_gpu_hide();
        s_picture_up = 0;
        return 0;
    }
    if (!pe_ui_gpu_ready() || !pe_ui_surface_begin(&s_menu_surf, (int)w, (int)h)) return -1;
    memcpy(s_menu_surf.pixels, rgba, (size_t)w * h * 4);
    pe_ui_surface_finish(&s_menu_surf);
    s_picture_up = pe_ui_gpu_show(&s_menu_surf, 0, 0, 0.0f) != 0;
    return s_picture_up ? 0 : -1;
}

/* Capture PS1 pad before field logic while rich UI is open (anti-bleed). */
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    const u16 raw = (u16)~g_PadPackets[0].buttons;
    const u16 edge = (u16)(raw & ~s_raw_prev);
    s_raw_prev = raw;
    if (!s_open) return 0;

    s_saved_bits = g_FieldPadBits;
    g_FieldPadPressed = 0;
    g_FieldPadBits = 0;
    s_taken = 1;

    if (s_fresh) {
        s_fresh = 0;
        return 0;
    }

    if (edge & RAW_CROSS) {
        Menu_PlayConfirmSound();
        s_pending_in = PE_RE_UI_IN_CONFIRM;
        return 0;
    }
    if (edge & (RAW_CIRCLE | RAW_TRIANGLE)) {
        Menu_PlayCancelSound();
        s_pending_in = PE_RE_UI_IN_CANCEL;
        return 0;
    }
    if (edge & (RAW_START | RAW_SELECT) && s_ask.count <= 0) {   /* what opened the menu closes it; a question wants its answer */
        Menu_PlayCancelSound();
        s_pending_in = PE_RE_UI_IN_CLOSE;
        return 0;
    }
    if (s_ask.count > 0 && s_ask.columns > 1) {              /* a grid: held Left and Right repeat as Up and Down do */
        const int side = (raw & RAW_RIGHT) ? 1 : (raw & RAW_LEFT) ? -1 : 0;
        if (side && !(raw & (RAW_UP | RAW_DOWN))) {
            if (side * 2 != s_rep_dir) s_rep_dir = side * 2, s_rep_timer = 14;
            else if (--s_rep_timer > 0) return 0;
            else s_rep_timer = 4;
            Menu_PlayMoveSound();
            s_pending_in = PE_RE_UI_IN_PANE;
            s_pending_pane = side > 0;
            return 0;
        }
    }
    if (edge & RAW_LEFT) {
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_PANE;
        s_pending_pane = 0;
        return 0;
    }
    if (edge & RAW_RIGHT) {
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_PANE;
        s_pending_pane = 1;
        return 0;
    }
    /* Accessible page-up / page-down (L1 / R1 jumps 6 rows). */
    if (edge & RAW_L1) {
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_MOVE;
        s_pending_delta = -6;
        return 0;
    }
    if (edge & RAW_R1) {
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_MOVE;
        s_pending_delta = 6;
        return 0;
    }

    const int dir = (raw & RAW_DOWN) ? 1 : ((raw & RAW_UP) ? -1 : 0);
    if (dir == 0) {
        s_rep_dir = 0;
        s_rep_timer = 0;
    } else if (dir != s_rep_dir) {
        s_rep_dir = dir;
        s_rep_timer = 14;
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_MOVE;
        s_pending_delta = dir;
    } else if (--s_rep_timer <= 0) {
        s_rep_timer = 4;
        Menu_PlayMoveSound();
        s_pending_in = PE_RE_UI_IN_MOVE;
        s_pending_delta = dir;
    }
    return 0;
}

static int on_textboxes(void *ctx, void *user) {
    (void)ctx, (void)user;
    step_whole();
    if (s_ask.count > 0) step_ask();
    else if (s_linger && !--s_linger) pe_re_ui_pe1_hide();
    if (s_taken) {
        g_FieldPadBits = s_saved_bits;
        g_FieldPadPressed = 0;
        s_taken = 0;
    }
    return 0;
}

void pe_re_ui_pe1_init(const char *mod_id) {
    pe_re_recovery_init(mod_id);
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_LATE, mod_id);
    pe_hook_add(PE_HOOK_TEXTBOXES, on_textboxes, NULL, PE_PRIORITY_NORMAL, mod_id);
}

void pe_re_ui_pe1_shutdown(void) {
    pe_re_ui_pe1_hide();
    pe_re_ui_pe1_prompt_show(NULL);
    pe_re_ui_pe1_item_preview(NULL, 0, NULL);
    pe_re_ui_pe1_caption_show(NULL);
    pe_re_ui_pe1_pick_show(NULL);
    pe_re_ui_pe1_show_window(NULL, 0, 0);
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&s_note_sheets[i]);
    pe_re_pics_clear(&s_preview_pics);
    pe_ui_surface_free(&s_preview_surf);
    pe_ui_surface_free(&s_caption_surf);
    pe_ui_surface_free(&s_pick_surf);
    pe_ui_surface_free(&s_menu_surf);
    pe_ui_surface_free(&s_prompt_surf);
}
