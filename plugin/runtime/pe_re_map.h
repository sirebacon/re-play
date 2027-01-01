#ifndef PE_RE_MAP_H
#define PE_RE_MAP_H
/* RE2's map screen (ST_SUB00.C St_disp_map): which map page a room is on, the rooms drawn on it and in
 * which of their colours, and the picture put together from the imported pages. The room table is the
 * player's own (PE_IMP_EXE_MAPR), as are the locked doors' marks (PE_IMP_EXE_MAPK), the pages "re2:maps/all" with the status screen's palettes, the player's
 * arrow "re2:maps/marks". Host-free. */
#include <stdint.h>

#include "pe_re_session.h"

#define PE_RE_MAP_PAGES 20
#define PE_RE_MAP_PIECES 32                    /* the most on a page: 18 rooms, two labels, 6 locked doors */
#define PE_RE_MAP_WIDE 320
#define PE_RE_MAP_TALL 240

/* One cut of the page, w x h at (u, v), put at (x, y) of the 320 x 240 screen in palette `pal` of the
 * record's PALS. */
typedef struct { uint8_t u, v, w, h, pal, now, left, key; int16_t x, y; uint8_t blink; } PeReMapPiece;   /* left: items
                                                * were left there; key: a locked door's mark, the item it was found to
                                                * need; blink: the palette it takes while the map's blink is on, 0 none */

typedef struct {
    uint8_t on;                                /* a map to draw */
    uint8_t page, picture;                     /* Map_no; its picture in maps/all */
    uint8_t up, down;                          /* the page a floor up or down, once opened; 0: none */
    uint8_t count, locks;                      /* pieces; how many of them are locked doors' marks */
    uint8_t arrow, heading;                    /* the player is on this page, facing heading (0 right, 2 down) */
    uint8_t hint;                              /* a scene's map (pe_re_map_hint_view): its room blinks, from the start
                                                * of a blink on (PE_RE_MAP_HINT_TIMER), and there's no arrow */
    int16_t arrow_x, arrow_y;                  /* its 12 x 12 arrow's corner */
    PeReMapPiece piece[PE_RE_MAP_PIECES];      /* in drawing order */
} PeReMapView;

/* Check_map_no: the page the player's room is on (it depends on the floor and the story for some). */
int pe_re_map_page(const PeReSession *s);
/* Check_room_no: a room's place in a page's room list, or past its end when it isn't on it. */
unsigned pe_re_map_room(unsigned page, unsigned room);
/* Page `page` as the map screen shows it now (-1: the player's). 0, or -1 (`out` off) when the session's
 * game has no map table or no such page. */
int pe_re_map_view(const PeReSession *s, int page, PeReMapView *out);

/* A scene's map: the page a room script opens for the story's room (RE2's St_map_hint with St_init_map_rooms and
 * St_room_tbl), kept in the game pack (PeReGamePack.hint_maps). `room` is in the game's own numbering of `stage`,
 * where the room's name is looked up. */
typedef struct { uint8_t page, stage, room; } PeReMapHint;
typedef struct PeReMapHints { unsigned count; const PeReMapHint *hint; } PeReMapHints;
enum { PE_RE_MAP_HINT_TIMER = 10 };            /* where the blink's timer starts on a scene's map, the blink on */

/* Hint `hint` of the session's game, 0; -1 when the game has none such. */
int pe_re_map_hint(const PeReSession *s, unsigned hint, PeReMapHint *out);
/* The page hint `hint` opens, as that screen draws it: the story's room always there, blinking between the
 * player's-room colour and the not-visited one, no player's arrow and no other floor. 0, or -1 (`out` off). */
int pe_re_map_hint_view(const PeReSession *s, unsigned hint, PeReMapView *out);

/* The player was told door lock `lock_id` needs `item`: its mark on the map names it from now on. RE-Play's own,
 * kept in the upper half of Key_flg's group (31), 64 bits in the game: four for each mark. Nothing for a
 * lock without a mark, or before the marks are imported. */
void pe_re_map_learn_key(PeReSession *s, unsigned lock_id, unsigned item);

/* The picture of a view, kept until another is asked for: RGBA, cut to what it shows. */
typedef struct {
    int looked;                                /* the records were looked for */
    PeImpRoomLogic *pages;
    uint8_t *marks;                            /* the arrows, 256 wide */
    unsigned marks_w, marks_h;
    PeReMapView view;
    uint8_t *rgba;
    int w, h, x0, y0;                          /* its size, and where its corner is on the 320 x 240 screen */
} PeReMapArt;

int pe_re_map_art_there(const char *store);    /* the map's pictures are imported */
/* NULL when they aren't. */
const uint8_t *pe_re_map_art(PeReMapArt *a, const char *store, const PeReMapView *v, int *w, int *h);
void pe_re_map_art_clear(PeReMapArt *a);
/* Every coloured pixel of a view's pieces, in drawing order, as `put` is given it: PS1 colours (bit 15: the
 * see-through ones), on the 320 x 240 screen; the player's arrow is left to the caller. 0 when they aren't imported. */
int pe_re_map_pixels(PeReMapArt *a, const char *store, const PeReMapView *v,
                     void (*put)(void *to, const PeReMapPiece *p, int x, int y, unsigned colour), void *to);

/* Where the name of a key goes beside its door's mark, `side` wide at (x, y): inside `in`, covering none of the
 * *n places used if there is such a place, which is then used too. 0 when it fits nowhere. */
typedef struct { float x, y, w, h; } PeReMapBox;
int pe_re_map_name_place(PeReMapBox in, PeReMapBox *used, int *n, float x, float y, float side, float gap, PeReMapBox *name);

#endif
