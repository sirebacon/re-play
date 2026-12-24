#ifndef PE_RE_SKIN_H
#define PE_RE_SKIN_H
/* How RE-Play's menus look: colours, sizes, the drawn words and where a file's page lies, per game. The menu
 * logic (pe_re_menu.c) never reads a skin; the drawing (hosts' pe_re_ui_draw.c) never asks which game it is.
 *
 * A game supplies one in its pack (PeReGamePack.skin) and may fill only some of it. Whatever it leaves out, one
 * screen or one table, comes from the plain skin (pe_re_skin_plain.c), so a skin can grow a screen at a time. */
#include <stdint.h>

#include "pe_re_item_rules.h"
#include "pe_re_menu.h"

enum { PE_RE_SKIN_CATEGORIES = PE_RE_CAT_MISC + 1, PE_RE_SKIN_SCREENS = PE_RE_SCREEN_CHOICE + 1, PE_RE_SKIN_TABS = 4 };

typedef struct { float r, g, b, a; } PeReColour;

typedef struct {
    PeReColour panel, border;                    /* the menu's own sheet */
    PeReColour column, tab;                      /* a pane of the item box; a tab not chosen */
    PeReColour select, select_idle, select_text; /* the row under the cursor, in the active pane and in the other */
    PeReColour text, muted, accent;
    PeReColour equipped, mixes;                  /* the badges at a row's end */
    PeReColour backing;                          /* behind a map or a file's page */
    PeReColour prompt, caption;                  /* the button prompt's and the subtitle's strips */
    PeReColour category[PE_RE_SKIN_CATEGORIES];  /* the tag an item without a picture has */
} PeReSkinColours;

typedef struct {
    const char *tab[PE_RE_SKIN_TABS];
    const char *title, *box_title;               /* for a frame without one */
    const char *slots, *slots_box, *slots_life;  /* the header's right: printf, as in the plain skin */
    const char *carried, *stored;                /* the item box's panes: printf, used and all */
    const char *carried_none, *stored_none;
    const char *equipped, *mixes;
    const char *floor_up, *floor_down;
    const char *hint, *hint_box;                 /* for a frame without one */
    const char *hint_choice;
    const char *category[PE_RE_SKIN_CATEGORIES];
} PeReSkinWords;

/* An open file: its text's size, and the cover's corner from the text's, in the game's own pixels. */
typedef struct { int wide, tall, cover_x, cover_y; } PeReSkinPage;

typedef struct {
    float w, h;                                  /* the canvas: its size in a 540-line window; w 0: the plain skin's screen.
                                                  * A choice's h is the most: without `draw` it is as tall as its answers */
    float text;                                  /* a row's letters */
    float row, row_icons;                        /* a row's height, without and with item pictures */
    /* What the tables can't describe: the whole screen into w x h RGBA pixels, `scale` canvas units to one, over an
     * empty (see-through) picture. 1 when it drew; 0, and the plain screen is drawn. NULL: always the plain one. */
    int (*draw)(const PeReUiFrame *f, uint8_t *rgba, int w, int h, float scale);
} PeReSkinScreen;

typedef struct PeReSkin {
    const PeReSkinColours *colours;
    const PeReSkinWords *words;
    const PeReSkinPage *page;
    PeReSkinScreen screen[PE_RE_SKIN_SCREENS];   /* by PeReScreenKind */
} PeReSkin;

extern const PeReSkin pe_re_skin_plain;          /* complete; the look of a game without a skin */

/* A skin's part, or the plain one's. `skin` may be NULL. */
const PeReSkinColours *pe_re_skin_colours(const PeReSkin *skin);
const PeReSkinWords *pe_re_skin_words(const PeReSkin *skin);
const PeReSkinPage *pe_re_skin_page(const PeReSkin *skin);
const PeReSkinScreen *pe_re_skin_screen(const PeReSkin *skin, PeReScreenKind kind);

#endif
