#ifndef PE_RE_UI_DRAW_H
#define PE_RE_UI_DRAW_H
/* RE-Play's menus drawn into a picture (pe_re_menu.h frames, mods/host/ui): no game state, so a test can
 * draw them without a window. pe_re_ui_pe1.c puts the picture on screen. */
#include "pe_re_battle_pick.h"
#include "pe_re_menu.h"
#include "pe_re_pics.h"
#include "pe_re_skin.h"
#include "ui/pe_ui.h"

typedef struct {
    const char *store;                   /* the import folder; NULL: no pictures */
    PeRePics *icons;                     /* the caller's, cleared when the menu closes */
    PeRePics *docs;                      /* the same for readable files */
    PeReMapArt *map;                     /* the same for the map; NULL: rows only */
    PeRePics *sheets;                    /* the same for a skin's own art, PE_RE_SKIN_SHEETS of them; NULL: panels only */
    unsigned life, life_max;             /* the player's, shown on the status screen; max 0: not */
} PeReUiDraw;

PeColor pe_re_ui_colour(PeReColour c);
void pe_re_ui_panel_frame(PeSurface *s, int w, int h, float rad, PeColor bg, PeColor border);
/* A frame's panel in a 540-line window, by its skin. */
void pe_re_ui_canvas(const PeReUiFrame *f, float *w, float *h);
/* `f` as a pw x ph panel in its skin, sizes scaled by sc (1 at a 540-line window). */
void pe_re_ui_draw(PeSurface *s, const PeReUiFrame *f, int pw, int ph, float sc, const PeReUiDraw *d);

/* 1 when the frame's skin draws it over the whole window: pe_re_ui_draw_window then, not a panel. */
int pe_re_ui_window(const PeReUiFrame *f, const PeReUiDraw *d);
/* What blinks on it `beat` 30ths of a second after it came up: draw it again when this changes. */
unsigned pe_re_ui_look(const PeReUiFrame *f, unsigned beat);
/* The frame as a w x h window. 0 when it couldn't: draw the panel. */
int pe_re_ui_draw_window(PeSurface *s, const PeReUiFrame *f, int w, int h, unsigned look, const PeReUiDraw *d);

/* A subtitle for a window `win_w` wide, wrapped to at most three lines on a dark strip, into `s` (its w and h
 * then say the size). 0 when there is no font or memory. */
int pe_re_ui_draw_caption(PeSurface *s, const char *text, int win_w, float sc);

/* Whom to fight, a card for each of them, for a win_w x win_h window: `s` is no larger than it. Cards that don't fit
 * wait past an arrow; the one the choice is at is always there. 0 when there is no font, memory or room. */
int pe_re_ui_draw_pick(PeSurface *s, const PeRePickView *v, const PeReSkin *skin, int win_w, int win_h);

typedef struct { const uint8_t *rgba; unsigned w, h; } PeRePic;

/* The item picked in Aya's own bag: its picture (`right` too when it is two slots wide) and its whole name, for a
 * win_w x win_h window, where the host's menu has nothing: under the list, left of her health. `s` is as wide as it
 * has to be for the panel to be there when the picture is centred, clear elsewhere, *up pixels above the window's
 * bottom and *h high. 0 when there is no font, memory or room. */
int pe_re_ui_draw_item_note(PeSurface *s, const PeRePic *left, const PeRePic *right, const char *text, int win_w, int win_h,
                            int *h, int *up);
/* What two of them make, in the same place: the one, a plus, the other, an equals sign and the result, `pics` as
 * left and right halves. Its name is in the host's own line above the list. */
int pe_re_ui_draw_recipe_note(PeSurface *s, const PeRePic pics[3][2], int win_w, int win_h, int *h, int *up);

#endif
