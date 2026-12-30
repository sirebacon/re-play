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
#include "pe_re_pics.h"
#include "pe_re_told.h"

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
    const char *slots, *slots_life;  /* the header's right: printf, as in the plain skin */
    const char *carried, *stored;                /* the item box's panes: printf, used and all */
    const char *carried_none, *stored_none;
    const char *equipped, *mixes;
    const char *floor_up, *floor_down;
    const char *hint, *hint_box;                 /* for a frame without one */
    const char *hint_choice;
    const char *pick_title, *pick_full;          /* whom to fight: printf, chosen and of how many; the most a fight takes */
    const char *pick_go, *pick_back, *pick_nearest, *pick_hint;
    const char *add_title, *add_full, *add_go;   /* the same three while a fight is on: whom to bring into it */
    const char *category[PE_RE_SKIN_CATEGORIES];
} PeReSkinWords;

/* An open file: its text's size, and the cover's corner from the text's, in the game's own pixels. */
typedef struct { int wide, tall, cover_x, cover_y; } PeReSkinPage;

typedef struct {
    float w, h;                                  /* the canvas: its size in a 540-line window; w 0: the plain skin's screen.
                                                  * A choice's h is the most: it is as tall as its answers */
    float text;                                  /* a row's letters */
    float row, row_icons;                        /* a row's height, without and with item pictures */
} PeReSkinScreen;

/* What a skin draws a whole window from: the imported pictures, held by the host while its menu is open. */
enum { PE_RE_SKIN_SHEETS = 4 };
typedef struct {
    const char *store;                           /* the import folder; NULL: no pictures */
    PeRePics *docs;                              /* readable files */
    PeReMapArt *map;
    PeRePics *sheets;                            /* PE_RE_SKIN_SHEETS records of the skin's own choice */
    PeRePics *icons;                             /* the frame's item icons */
} PeReSkinArt;

/* Screens the game's own way, over the whole window instead of in a panel (pe_re_canvas.h). */
typedef struct {
    /* 1 when this frame is one of them and all it takes is there: pictures imported, letters for every word.
     * Otherwise the frame gets the panel, so a missing picture never costs more than the look. */
    int (*takes)(const PeReUiFrame *f, const PeReSkinArt *art);
    /* What blinks, `beat` 30ths of a second after the screen came up: another number, another picture. */
    unsigned (*look)(const PeReUiFrame *f, unsigned beat);
    /* The frame with that look as the window, w x h RGBA, premultiplied: a question may leave the room in sight. 0 when it couldn't. */
    int (*draw)(const PeReUiFrame *f, const PeReSkinArt *art, unsigned look, uint8_t *rgba, int w, int h);
    /* 1 when the item box is one of them, laid out as PeReUiFrame.box_grid: what it takes can be read from `store`, and
     * there are letters for every name in `f`. Asked once, as it opens, for its buttons go by it too. NULL: it isn't. */
    int (*box)(const char *store, const PeReUiFrame *f);
    /* The strip that says what a button does here, in the game's letters: RGBA to free(), its size in *w and *h. NULL
     * when it can't be written: the plain one. The host keeps `art`'s sheets for it alone. NULL: always the plain one. */
    uint8_t *(*note)(const char *text, const PeReSkinArt *art, int *w, int *h);
    /* A message's text (pe_re_told.h) broken into the lines and pages it is told in, into out. 0 when there aren't
     * letters or pictures for it: the host's own box. NULL: always that. */
    int (*pages)(const char *text, const PeReSkinArt *art, char *out, size_t size);
    /* The page up of one, on a strip across the window: w x h RGBA, premultiplied, of which only lines *top to *end are
     * drawn (the strip's; the others are left as they fall). 0 when it couldn't. */
    int (*tell)(const PeReTold *told, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end);
    /* Item `item` being looked at, called `name`: its picture, large, over the lines above `bottom`, what is behind them
     * dimmed, and nothing from there down. w x h RGBA, premultiplied. 0 when it couldn't. NULL: only its words. */
    int (*look_at)(uint16_t item, const char *name, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int bottom);
    /* A line for a few seconds, along the window's top edge: the same as `tell`. */
    int (*notice)(const char *text, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end);
    /* What somebody says in a scene, along the window's bottom edge, all of it: the same. NULL: the plain subtitle. */
    int (*caption)(const char *text, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end);
} PeReSkinWindow;

typedef struct PeReSkin {
    const PeReSkinColours *colours;
    const PeReSkinWords *words;
    const PeReSkinPage *page;
    PeReSkinScreen screen[PE_RE_SKIN_SCREENS];   /* by PeReScreenKind */
    const PeReSkinWindow *window;                /* NULL: every screen is a panel */
} PeReSkin;

extern const PeReSkin pe_re_skin_plain;          /* complete; the look of a game without a skin */

/* A skin's part, or the plain one's. `skin` may be NULL. */
const PeReSkinColours *pe_re_skin_colours(const PeReSkin *skin);
const PeReSkinWords *pe_re_skin_words(const PeReSkin *skin);
const PeReSkinPage *pe_re_skin_page(const PeReSkin *skin);
const PeReSkinScreen *pe_re_skin_screen(const PeReSkin *skin, PeReScreenKind kind);

/* The menus' look, the player's setting (F1 > Menu style): each game's own skin, or the plain skin for
 * every game, for a player who finds a game's own lettering hard to read. */
enum { PE_RE_MENU_STYLE_GAME, PE_RE_MENU_STYLE_PLAIN, PE_RE_MENU_STYLES };
extern const char *const pe_re_menu_style_names[PE_RE_MENU_STYLES];
int *pe_re_menu_style(void);                     /* the setting itself, for the menu row; Game's own at first */
/* The skin the menus use for a game whose own is `game` (may be NULL): NULL, the plain skin, under Plain. */
const PeReSkin *pe_re_skin_chosen(const PeReSkin *game);

#endif
