/* RE2's menu skin (pe_re_skin.h), in its pack (pe_re_game_re2.c): how a file's page lies in a panel, and the map,
 * the files, the item box and the system pages over the whole window as RE2 draws them, from the disc's own pictures.
 *
 * The map (ST_SUB00.C St_disp_map, St_disp_map_floor) and an open file (ST_SUB04.C St_disp_file) are where and in
 * the colours the game has them. The lists (System, Help, the file and room lists) aren't in RE2: they are put in
 * its file screen's frame (St_disp_frame) on its map screen's wall (St_disp_wall), in its letters. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_pictures.h"
#include "pe_re_canvas.h"
#include "pe_re_card.h"
#include "pe_re_game_re2.h"
#include "pe_re_skin.h"

/* ST_SUB04.C St_disp_file, 320 x 240: the text at (25, 30), 256 wide, the cover at (100, 60) */
enum { TEXT_X = 25, TEXT_Y = 30, COVER_X = 100, COVER_Y = 60 };
static const PeReSkinPage k_page = {.wide = 256, .tall = 176, .cover_x = COVER_X - TEXT_X, .cover_y = COVER_Y - TEXT_Y};

/* ---- the art ---- */

typedef struct {
    PeReTexture frame, wall;         /* ST<n>.TIM's 8-bit picture in CLUT rows 0x1E4 and 0x1E5 */
    PeReTexture words, marks;        /* its 4-bit picture in rows 0x1EA (EXIT) and 0x1EC (the arrows) */
    PeReTexture letters;             /* TEX.TIM: the 8-dot letters above the 14-dot ones, in white */
    PeReTexture second;              /* and in a message's second colour (F9 01: CLUT row 0x1E2), green */
} Art;

enum { GREEN = 2 * 32 / 16 };         /* TEX.TIM's palettes are 32 colours a row, two of the letters' */

static int art_open(Art *a, const PeReSkinArt *from) {
    static const char *const sheets[] = {"re2:status/st0", "re2:status/st1"};   /* one a disc; these parts are the same in both */
    if (!from->sheets) return 0;
    uint32_t size = 0, small = 0;
    const uint8_t *tim = NULL;
    for (int i = 0; i < 2 && !tim; i++) {
        /* the one held first, so the other isn't looked for again and again */
        const char *id = sheets[from->sheets[0].record && !strcmp(from->sheets[0].asset, sheets[1]) ? 1 - i : i];
        tim = pe_re_pics_tim(&from->sheets[0], from->store, id, 0, &size);
    }
    const uint8_t *second = tim ? pe_imp_picture_tim(from->sheets[0].record, 1, &small) : NULL;
    uint32_t letters = 0;
    const uint8_t *tex = pe_re_pics_tim(&from->sheets[1], from->store, "re2:effects/core-palette", 0, &letters);
    return pe_re_texture(&a->frame, tim, size, 0) && pe_re_texture(&a->wall, tim, size, 1) && a->frame.w == 256 && a->frame.h == 256 &&
           pe_re_texture(&a->words, second, small, 0) && pe_re_texture(&a->marks, second, small, 2) && a->marks.w == 256 &&
           pe_re_texture(&a->letters, tex, letters, 0) && a->letters.w >= 256 && a->letters.h >= 256 &&
           (pe_re_texture(&a->second, tex, letters, GREEN) || pe_re_texture(&a->second, tex, letters, 0));
}

/* ---- letters ---- */

enum { Z = PE_RE_CANVAS_ZOOM, TINT = PE_RE_CANVAS_TINT, WIDE = PE_RE_CANVAS_WIDE * Z, TALL = PE_RE_CANVAS_TALL * Z };
enum { SMALL = 8, BIG = 14, BIG_TOP = 0x1C, BIG_ROW = 18 };          /* moji_trans_8 and moji_trans_14's glyphs */
enum { OPENING = 2, CLOSING = 3 };                                     /* RE2's curly quotes while a message is told */
enum { CROSS = '`', CIRCLE = '}' };                                   /* what the 8-dot letters have there */

static int written(const char *s) {                                   /* there's a letter for all of it */
    for (; *s; s++) if (*s != '\n' && (*s < ' ' || *s > 'z' || *s == CROSS)) return 0;
    return 1;
}

static void small_glyph(PeReCanvas *c, const Art *a, char ch, int x, int y, int zoom, int tint) {
    const int i = (unsigned char)ch - ' ';
    if (i > 0 && i < 0x60) pe_re_canvas_sprite(c, &a->letters, (i & 31) * SMALL, (i >> 5) * SMALL, SMALL, SMALL, x, y, zoom, tint, 0);
}

static int small_width(const char *s, int zoom) { return (int)strlen(s) * SMALL * zoom; }

static void small_text(PeReCanvas *c, const Art *a, const char *s, int x, int y, int zoom, int tint) {
    for (; *s; s++, x += SMALL * zoom) small_glyph(c, a, *s, x, y, zoom, tint);
}

/* A letter of the 14-dot font, or of the small one drawn a size up where it has none. Its width. */
static int big_glyph(PeReCanvas *c, const Art *a, char ch, int x, int y, int zoom, int tint) {
    const uint8_t code = ch == OPENING ? 9 : ch == CLOSING ? 10 : pe_re_card_code(ch);
    if (!code && ch != ' ') {
        if (c) small_glyph(c, a, ch, x, y + (BIG * zoom - SMALL * (zoom + 1)) / 2, zoom + 1, tint);
        return SMALL * (zoom + 1);
    }
    int left, advance;
    pe_re_card_space(code, &left, &advance);
    if (c && code) pe_re_canvas_sprite(c, &a->letters, code % BIG_ROW * BIG, code / BIG_ROW * BIG + BIG_TOP, BIG, BIG, x - left * zoom, y, zoom, tint, 0);
    return advance * zoom;
}

static int big_text(PeReCanvas *c, const Art *a, const char *s, int x, int y, int zoom, int tint) {
    const int from = x;
    for (; *s && *s != '\n'; s++) x += big_glyph(c, a, *s, x, y, zoom, tint);
    return x - from;
}

static int big_width(const char *s, int zoom) { return big_text(NULL, NULL, s, 0, 0, zoom, 0); }

/* The button prompts along the bottom, a cross and a circle for [X] and [O]. */
static void hint(PeReCanvas *c, const Art *a, const char *s) {
    char out[96];
    size_t n = 0;
    for (; *s && n + 1 < sizeof out; s++) {
        const int button = !strncmp(s, "[X]", 3) ? CROSS : !strncmp(s, "[O]", 3) ? CIRCLE : 0;
        if (button) s += 2;
        out[n++] = button ? (char)button : *s;
    }
    out[n] = 0;
    small_text(c, a, out, (WIDE - small_width(out, 2)) / 2, 699, 2, TINT);
}

/* ---- what blinks: STATUS's blink_timer0 and blink_sw0, stepped 30 times a second ---- */

enum { MAP_MOST = 0x50, FILE_MOST = 0x32 };                           /* St_menu0_map; St_menu0_file */

/* From the screen's own start: St_menu0_map and St_menu0_file's timer 2, off; St_init_map_rooms's (a scene's map)
 * PE_RE_MAP_HINT_TIMER, on. */
static unsigned blink_from(unsigned steps, int most, int timer, int on) {
    const unsigned round = 2u * (unsigned)((most + 2 - 6) / 2 + 1);   /* from 6 up past `most` and down again */
    for (steps = steps > 1000 ? 1000 + (steps - 1000) % round : steps; steps; steps--) {
        if (on) {
            if (timer < 10) on = 0;
            timer -= 2;
        } else {
            if (timer > most) on = 1;
            timer += 2;
        }
    }
    return (unsigned)timer | (unsigned)on << 8;
}
static unsigned blink(unsigned steps, int most) { return blink_from(steps, most, 2, 0); }

static unsigned box_look(const PeReUiFrame *f, unsigned beat);

static unsigned look(const PeReUiFrame *f, unsigned beat) {
    if (f->box_grid) return box_look(f, beat);
    if (f->screen == PE_RE_SCREEN_CHOICE) return beat % 32 < 24;        /* Branch_disp: Mess_time from 0 down, & 0x18 */
    if (f->doc.on) return blink(beat, FILE_MOST) & 0x100;
    if (!f->map.on) return 0;
    /* St_disp_map_rooms steps the same timer from St_init_map_rooms's start */
    const unsigned now = f->map.hint ? blink_from(beat, MAP_MOST, PE_RE_MAP_HINT_TIMER, 1) : blink(beat, MAP_MOST);
    return f->map.arrow ? now : now & 0x100;                          /* only the player's arrow follows the timer */
}

/* ---- the map ---- */

typedef struct { PeReCanvas *c; int on; } MapTo;

static int is_lock(const PeReMapPiece *p) { return p->v == 0xF8; }    /* the marks' line of the sheet */

static void put_map(void *to, const PeReMapPiece *p, int x, int y, unsigned colour) {
    const MapTo *m = to;
    pe_re_canvas_put(m->c, x * Z, y * Z, Z, colour, is_lock(p) && !m->on ? 0x50 : TINT, 1);
}

/* What the colours mean, two sentences to a line at the top. */
static void legend(PeReCanvas *c, const Art *a, const char *text) {
    for (int line = 0; line < 2 && *text; line++) {
        char out[96];
        const char *end = strstr(text, ". ");
        const char *second = end ? strstr(end + 2, ". ") : NULL;
        const size_t n = second ? (size_t)(second + 1 - text) : strlen(text);
        snprintf(out, sizeof out, "%.*s", (int)n, text);
        small_text(c, a, out, (WIDE - small_width(out, 2)) / 2, 6 + 20 * line, 2, TINT);
        text += n + (second != NULL);
    }
}

static void key_names(PeReCanvas *c, const Art *a, const PeReUiFrame *f) {
    PeReMapBox used[2 * PE_IMP_EXE_MAP_LOCKS];
    const PeReMapBox screen = {0, 0, WIDE, TALL};
    int n = 0;
    for (int i = 0; i < f->map.count && n < PE_IMP_EXE_MAP_LOCKS; i++)
        if (is_lock(&f->map.piece[i])) used[n++] = (PeReMapBox){(float)(f->map.piece[i].x * Z), (float)(f->map.piece[i].y * Z), 6 * Z, 6 * Z};
    for (int i = 0; i < f->map_keys; i++) {
        PeReMapBox b = {.w = (float)(small_width(f->map_key[i].name, 2) + 8), .h = SMALL * 2 + 6};
        if (!pe_re_map_name_place(screen, used, &n, (float)(f->map_key[i].x * Z), (float)(f->map_key[i].y * Z), 8 * Z, Z, &b)) continue;
        pe_re_canvas_shade(c, (int)b.x, (int)b.y, (int)b.w, (int)b.h, 0, 0, 0);
        pe_re_canvas_shade(c, (int)b.x, (int)b.y, (int)b.w, (int)b.h, 0, 0, 0);
        small_text(c, a, f->map_key[i].name, (int)b.x + 4, (int)b.y + 3, 2, TINT);
    }
}

static int draw_map(PeReCanvas *c, const Art *a, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now) {
    MapTo to = {c, now >> 8 & 1};
    PeReMapView v = f->map;
    for (int i = 0; to.on && i < v.count; i++)             /* St_disp_map_rooms: blink_sw0 on, the story's room */
        if (v.piece[i].blink) v.piece[i].pal = v.piece[i].blink;
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    if (!pe_re_map_pixels(art->map, art->store, &v, put_map, &to)) return 0;
    const int arrows = to.on ? 0x40 : TINT;
    if (f->map.up) pe_re_canvas_sprite(c, &a->marks, 0, 12, 14, 12, 0x98 * Z, 20 * Z, Z, arrows, 1);
    if (f->map.down) pe_re_canvas_sprite(c, &a->marks, 14, 12, 14, 12, 0x98 * Z, 214 * Z, Z, arrows, 1);
    if (f->map.arrow) pe_re_canvas_sprite(c, &a->marks, f->map.heading * 12, 0, 12, 12, f->map.arrow_x * Z, f->map.arrow_y * Z, Z, (int)(now & 0xFF) + 0x28, 1);
    key_names(c, a, f);
    legend(c, a, f->description);
    return 1;
}

/* ---- an open file ---- */

/* The next line of `*text` at most `room` wide (zoom 1: in the small letters), broken at a space where there is one. Its length; `*text` moves past it. */
static size_t next_line(const char **text, char *out, size_t size, int zoom, int room) {
    const char *t = *text;
    size_t n = 0, space = 0;
    for (int w = 0; t[n] && t[n] != '\n' && n + 1 < size; n++) {
        if (t[n] == '{' || t[n] == '}') continue;                     /* a message's colour (pe_re_told.h) */
        w += zoom > 1 ? big_glyph(NULL, NULL, t[n], 0, 0, zoom, 0) : SMALL * 2;
        if (w > room && n) break;
        if (t[n] == ' ') space = n;
    }
    const int whole = !t[n] || t[n] == '\n';
    if (!whole && space && t[n] != ' ') n = space;
    memcpy(out, t, n), out[n] = 0;
    *text = t + n + (t[n] == ' ' || t[n] == '\n');
    return n;
}

/* A page a story pack wrote: where the game's text is, in its letters, a size down when it wouldn't fit, then in the
 * small ones, where the longest page there can be does. */
static void draw_words(PeReCanvas *c, const Art *a, const char *words, int tall) {
    const int room = k_page.wide * Z - 24;
    char line[PE_RE_DOC_WORDS];
    int zoom = Z;
    for (; zoom > 1; zoom--) {
        int lines = 0;
        for (const char *t = words; *t; lines++) next_line(&t, line, sizeof line, zoom, room);
        if (lines * 16 * zoom <= tall - 12) break;
    }
    pe_re_canvas_shade(c, TEXT_X * Z, TEXT_Y * Z, k_page.wide * Z, tall, 0, 0, 0);
    int y = TEXT_Y * Z + 6;
    const int step = zoom > 1 ? 16 * zoom : 20;
    for (const char *t = words; *t && y + step <= TEXT_Y * Z + tall; y += step) {
        next_line(&t, line, sizeof line, zoom, room);
        if (zoom > 1) big_text(c, a, line, TEXT_X * Z + 12, y, zoom, TINT);
        else small_text(c, a, line, TEXT_X * Z + 12, y, 2, TINT);
    }
}

/* The cover's TIM and the text's; a written page has the first one's, whose height says where the cover starts. */
static int file_art(const PeReUiFrame *f, const PeReSkinArt *art, PeReTexture *cover, PeReTexture *text) {
    uint32_t cs = 0, ts = 0;
    if (!art->docs) return 0;
    const uint8_t *front = pe_re_pics_tim(art->docs, art->store, f->doc.asset, f->doc.cover, &cs);
    const uint8_t *page = pe_re_pics_tim(art->docs, art->store, f->doc.asset, f->doc.written ? f->doc.cover + 1 : f->doc.text, &ts);
    return pe_re_texture(cover, front, cs, 0) && pe_re_texture(text, page, ts, 0) && text->h < cover->h;
}

static int draw_file(PeReCanvas *c, const Art *a, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now) {
    PeReTexture cover, text;
    if (!file_art(f, art, &cover, &text)) return 0;
    const int on = now >> 8 & 1, bright = on ? TINT : 0x40;
    pe_re_canvas_sprite(c, &cover, 0, (int)text.h, 0x80, (int)(cover.h - text.h), COVER_X * Z, COVER_Y * Z, Z, TINT, 1);
    if (f->doc.written) draw_words(c, a, f->doc.words, k_page.tall * Z);
    else pe_re_canvas_sprite(c, &text, 0, 0, 256, (int)text.h, TEXT_X * Z, TEXT_Y * Z, Z, TINT, 1);
    if (f->doc.page + 1 >= f->doc.pages) pe_re_canvas_sprite(c, &a->words, 0x38, 0x0C, 0x2A, 0x0E, 0x118 * Z, 0x6E * Z, Z, 0x30, 1);
    else pe_re_canvas_sprite(c, &a->marks, 0x2A, 0x0C, 0x0C, 0x0D, (0x11A + on * 3) * Z, 0x6E * Z, Z, bright, 1);
    if (f->doc.page) pe_re_canvas_sprite(c, &a->marks, 0x1C, 0x0C, 0x0C, 0x0D, (0x0C - on * 3) * Z, 0x6E * Z, Z, bright, 1);
    small_text(c, a, f->description, (WIDE - small_width(f->description, 2)) / 2, 675, 2, 0x60);
    return 1;
}

/* ---- a list ---- */

enum { FRAME_Z = Z + 1, FRAME_X = (WIDE - 211 * FRAME_Z) / 2, FRAME_Y = 72 };   /* the frame a size up: there is no more on the screen */
enum { ROW = 40, ROWS_X = FRAME_X + 12 * FRAME_Z, ROWS_Y = FRAME_Y + 7 * FRAME_Z, ROWS_W = 188 * FRAME_Z, ROWS = 13 };

/* Frame_char_tbl and Frame_pos_tbl; its sheet is the picture's right half. TALL is the file screen's (type 1), LOW the one
 * an item is looked at in (type 0). */
enum { FRAME_LOW = 0x55, FRAME_TALL = 0x91 };
static void frame_of(PeReCanvas *c, const Art *a, int foot, int x, int y, int zoom) {
    const struct { uint8_t u, v, w, h; int16_t x, y; } part[] = {
        {0, 147, 83, 4, 0, 0}, {0, 72, 128, 12, 83, -8}, {0, 151, 83, 4, 0, (int16_t)foot}, {0, 84, 128, 4, 83, (int16_t)foot},
        {123, 92, 5, 82, 0, 4}, {123, 174, 5, 82, 206, 4}, {123, 92, 5, 59, 0, 86}, {123, 174, 5, 59, 206, 86}};
    pe_re_canvas_shade(c, x, y, 0xD2 * zoom, (foot + 2) * zoom, 0x10, 0x40, 0x10);
    for (int i = 0; i < (foot == FRAME_TALL ? 8 : 6); i++)
        pe_re_canvas_sprite(c, &a->frame, 128 + part[i].u, part[i].v, part[i].w, part[i].h,
                            x + part[i].x * zoom, y + part[i].y * zoom, zoom, TINT, 0);
}
static void draw_frame(PeReCanvas *c, const Art *a, int x, int y, int zoom) { frame_of(c, a, FRAME_TALL, x, y, zoom); }

static int draw_list(PeReCanvas *c, const Art *a, const PeReUiFrame *f) {
    const PeReSkinWords *words = pe_re_skin_words(f->skin);
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    draw_frame(c, a, FRAME_X, FRAME_Y, FRAME_Z);
    if (f->screen == PE_RE_SCREEN_STATUS)
        for (int t = f->first_tab, tabs = PE_RE_SKIN_TABS - t; t < PE_RE_SKIN_TABS; t++)
            big_text(c, a, words->tab[t], (2 * (t - f->first_tab) + 1) * WIDE / (2 * tabs) - big_width(words->tab[t], 2) / 2, 8, 2, t == f->active_tab ? TINT : 0x40);
    else big_text(c, a, f->title, (WIDE - big_width(f->title, 2)) / 2, 8, 2, TINT);

    int widest = 0, first = f->cursor - ROWS / 2;
    for (int i = 0; i < f->row_count; i++) {
        const int w = big_width(f->rows[i].label, 2);
        if (w > widest) widest = w;
    }
    if (first > f->row_count - ROWS) first = f->row_count - ROWS;
    if (first < 0) first = 0;
    for (int i = 0; i < ROWS && first + i < f->row_count; i++) {
        const PeReUiRow *r = &f->rows[first + i];
        const int here = first + i == f->cursor, y = ROWS_Y + i * ROW, tint = !r->enabled ? 0x38 : here ? TINT : 0x58;
        if (here) pe_re_canvas_sprite(c, &a->letters, 2 * BIG, BIG_TOP, BIG, BIG, ROWS_X - BIG * 2, y, 2, TINT, 0);   /* Cursor_disp's */
        if (widest <= ROWS_W) big_text(c, a, r->label, ROWS_X, y, 2, tint);
        else small_text(c, a, r->label, ROWS_X, y + 6, 2, tint);
    }
    const int side = FRAME_X + 191 * FRAME_Z;
    if (first > 0) pe_re_canvas_sprite(c, &a->marks, 0, 12, 14, 12, side, ROWS_Y, Z, TINT, 1);
    if (first + ROWS < f->row_count) pe_re_canvas_sprite(c, &a->marks, 14, 12, 14, 12, side, FRAME_Y + 130 * FRAME_Z, Z, TINT, 1);
    small_text(c, a, f->description, (WIDE - small_width(f->description, 2)) / 2, 677, 2, TINT);
    return 1;
}

/* ---- the item box (ST_SUB01.C St_disp_itembox, with ST_SUB04.C's St_disp_itemlist, _equip, _num and _cursol0) ----
 * The box is a reel of five with the chosen thing in the middle, on the left; what she carries is the grid on the
 * right, five lines of it, with the weapon in her hands above. RE2 swaps one for the other. Here a thing goes over
 * by itself, so only one side has the cursor. What RE2 leaves empty below the reel has the thing's picture and name. */

enum { SHEET_BOX = 2, SHEET_PICTURE = 3 };                            /* of PeReSkinArt.sheets */
enum { BOX_X = 7, BOX_Y = 14, REEL = 5, REEL_MID = 2, REEL_STEP = 20, GRID_X = 0xDC, GRID_Y = 0x46, GRID_LINES = 5 };
enum { CELL_W = 40, CELL_H = 30, HELD_Y = GRID_Y - 41, INFO_Y = 170, DIM = 0x40 };
static const char k_box_art[] = "re2:status/itembox", k_pictures[] = "re2:items/pictures";

typedef struct { PeReTexture frame, tiles, cursor; } BoxArt;

static int box_open(BoxArt *b, const PeReSkinArt *from) {             /* once art_open went well */
    uint32_t sheet = 0, small = 0, own = 0;
    PeReTexture last;
    const uint8_t *tim = pe_imp_picture_tim(from->sheets[0].record, 0, &sheet);
    const uint8_t *second = pe_imp_picture_tim(from->sheets[0].record, 1, &small);
    const uint8_t *box = pe_re_pics_tim(&from->sheets[SHEET_BOX], from->store, k_box_art, 0, &own);
    if (!pe_re_texture(&b->frame, box, own, 0) || b->frame.w != 128 || b->frame.h != 256 || b->frame.bits != 8 ||
        !pe_re_texture(&last, tim, sheet, 3) || !pe_re_texture(&b->tiles, tim, sheet, 1) || !pe_re_texture(&b->cursor, second, small, 1)) return 0;
    b->frame.palette = last.palette;                                  /* CLUT row 0x1E7 */
    return 1;
}

/* `text` in letters there are: accents go, and what is still not one of them is a "?". How many of those. */
static int plain(const char *text, char *out, size_t size) {
    static const char k_bare[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";   /* U+00C0 to U+00FF */
    size_t to = 0;
    int none = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s && to + 1 < size; s++) {
        char ch = (char)*s;
        if (*s == 0xC3 && s[1] >= 0x80 && s[1] <= 0xBF) ch = k_bare[*++s - 0x80];
        else if (*s == 0xE2 && s[1] == 0x80 && (s[2] == 0x98 || s[2] == 0x99)) ch = '\'', s += 2;
        else if (*s != '\n' && (*s < ' ' || *s > 'z' || *s == CROSS)) {
            ch = '?', none++;
            while ((s[1] & 0xC0) == 0x80) s++;                        /* the rest of that letter */
        }
        out[to++] = ch;
    }
    out[to] = 0;
    return none;
}

static int box_there(const char *store, const PeReUiFrame *f) {
    static PeRePics sheets[PE_RE_SKIN_SHEETS];
    const PeReSkinArt from = {.store = store, .sheets = sheets};
    char name[PE_RE_MENU_LABEL_MAX];
    Art a;
    BoxArt b;
    if (!store || !store[0]) return 0;
    const int there = art_open(&a, &from) && box_open(&b, &from);
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&sheets[i]);
    for (int i = 0; there && f && i < f->row_count; i++) if (plain(f->rows[i].label, name, sizeof name)) return 0;
    return there;
}

/* In the grid the cursor's brightness (blink_timer0: 3 a step between 0x32 and 0x78), in the box the bars' (Move_x: 2 a step from 0 to 0x3F) */
static unsigned box_look(const PeReUiFrame *f, unsigned beat) {
    if (f->active_pane) {
        const int k = (int)(beat % 64), v = k <= 32 ? 2 * k : 2 * (64 - k);
        return (unsigned)(v > 63 ? 63 : v);
    }
    const int k = (int)((beat + 2) % 54);
    return (unsigned)(k <= 27 ? 44 + 3 * k : 125 - 3 * (k - 27));
}

/* A row's name in letters there are, and its count: -1 none, 255 endless */
static int box_name(const PeReUiRow *r, char *out, size_t size) {
    char count[16];
    plain(r->label, out, size);
    size_t n = strlen(out);
    int shown = -1;
    snprintf(count, sizeof count, " x%u", (unsigned)r->count);
    const size_t c = strlen(count), e = strlen(" (endless)");
    if (n > c && !strcmp(out + n - c, count)) out[n - c] = 0, shown = r->count > 254 ? 254 : (int)r->count;
    else if (n > e && !strcmp(out + n - e, " (endless)")) out[n - e] = 0, shown = 255;
    return shown;
}

/* print_num: its digits, 7 apart, two halves of a sign for endless */
static void box_count(PeReCanvas *c, const Art *a, int count, int x, int y, int tint) {
    char digits[8];
    if (count < 0) return;
    if (count == 255) {
        for (int i = 0; i < 2; i++) pe_re_canvas_sprite(c, &a->marks, 0x58 + 8 * i, 0x1A, 8, 9, (x + 7 * i) * Z, y * Z, Z, tint, 0);
        return;
    }
    snprintf(digits, sizeof digits, "%d", count);
    for (int i = 0; digits[i]; i++) pe_re_canvas_sprite(c, &a->marks, (digits[i] - '0') * 8, 0x1A, 8, 9, (x + 7 * i) * Z, y * Z, Z, tint, 0);
}

/* A slot w x h canvas pixels large with this row's icon, or an empty one's; a two-slot thing has the next one as well. */
static void box_icon(PeReCanvas *c, const PeReUiFrame *f, const PeReSkinArt *art, const PeReUiRow *r, int x, int y, int w, int h, int tint) {
    for (int half = 0; half < (r && r->width > 1 ? 2 : 1); half++) {
        unsigned pw = 0, ph = 0;
        const int icon = r ? r->icon[half] : 0;                       /* picture 0 is the empty slot */
        const uint8_t *rgba = icon >= 0 && f->icons[0] ? pe_re_pics_get(art->icons, art->store, f->icons, icon, &pw, &ph) : NULL;
        if (rgba) pe_re_canvas_image(c, rgba, (int)pw, (int)ph, x + half * w, y, w, h, tint);
    }
}

typedef struct { uint8_t u, v, w, h; int16_t x, y; } Part;

static void parts(PeReCanvas *c, const PeReTexture *t, int left, const Part *p, int n, int x, int y) {
    for (int i = 0; i < n; i++)
        pe_re_canvas_sprite(c, t, left + p[i].u, p[i].v, p[i].w, p[i].h, (x + p[i].x) * Z, (y + p[i].y) * Z, Z, TINT, 0);
}

/* A name in the reel, clear of its picture: large, else smaller, else its short form (box_info has all of it), else small
 * in two lines (a translation) */
static void reel_name(PeReCanvas *c, const Art *a, const char *name, int y, int tint) {
    const int room = 136 * Z, x = (BOX_X + 7) * Z;
    const char *brief = big_width(name, 2) > room ? pe_re_item_rules_re2.short_name(name) : NULL;
    if (brief) name = brief;
    const int zoom = big_width(name, Z) <= room ? Z : 2;
    if (big_width(name, zoom) <= room) {
        big_text(c, a, name, x, y * Z + (Z - zoom) * BIG / 2, zoom, tint);
        return;
    }
    for (int i = 0; i < 2 && *name; i++) {
        char line[64];
        next_line(&name, line, sizeof line, 1, room);
        small_text(c, a, line, x, y * Z + 8 + 22 * i, 2, tint);
    }
}

static void box_reel(PeReCanvas *c, const Art *a, const BoxArt *b, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now) {
    /* Ibox_char_tbl and St_ibox_pos_tbl, 0 to 15 */
    static const Part k_frame[] = {
        {0, 248, 128, 4, 3, 0}, {0, 252, 128, 4, 3, 149}, {0, 240, 77, 4, 131, 0}, {0, 244, 77, 4, 131, 149},
        {12, 60, 3, 153, 0, 0}, {15, 60, 3, 153, 208, 0}, {0, 228, 39, 12, 211, 0}, {0, 0, 128, 20, 6, 6},
        {0, 20, 128, 20, 6, 127}, {0, 40, 62, 20, 134, 6}, {62, 40, 62, 20, 134, 127}, {8, 60, 2, 142, 4, 6},
        {10, 60, 2, 142, 196, 6}, {0, 60, 8, 130, 199, 11}, {0, 202, 8, 6, 199, 4}, {0, 214, 8, 6, 199, 142}};
    static const uint8_t k_shade[] = {26, 46, 87, 107};               /* St_ibox_f4_tbl */
    int row[PE_RE_MENU_ROWS_MAX], count = 0, at = 0;
    char name[PE_RE_MENU_LABEL_MAX];
    for (int i = 0; i < f->row_count; i++) {
        if (!f->rows[i].pane) continue;
        row[count++] = i;
    }
    at = f->place[1] < count ? f->place[1] : count > 0 ? count - 1 : 0;
    for (int i = 0; i < REEL; i++) {
        const int slot = at + i - REEL_MID, y = BOX_Y + i * REEL_STEP;
        if (slot < 0 || slot >= f->box_max) continue;
        const PeReUiRow *r = slot < count ? &f->rows[row[slot]] : NULL;
        const int tint = !r || r->enabled ? TINT : DIM;
        box_icon(c, f, art, r, (BOX_X + 0x92) * Z, (y + 0x1B) * Z, 24 * Z, 19 * Z, tint);
        if (!r) continue;
        box_count(c, a, box_name(r, name, sizeof name), BOX_X + 0x92, y + 0x26, tint);
        reel_name(c, a, name, y + 0x1D, tint);
    }
    for (int i = 0; i < 2; i++) {                                     /* the bars over and under the chosen one */
        const int m = (int)now, on = f->active_pane;
        pe_re_canvas_fill(c, (BOX_X + 6) * Z, (BOX_Y + 0x42 + i * REEL_STEP) * Z, (0xC4 - 6) * Z, Z, on ? m + 0x50 : 0x30, on ? m + 0x40 : 0x20, on ? m & 0x1F : 8);
    }
    parts(c, &b->frame, 0, k_frame, (int)(sizeof k_frame / sizeof *k_frame), BOX_X, BOX_Y);
    for (int i = 0; i < REEL; i++) {                                  /* which of the 64 slots are seen */
        const int slot = at + i - REEL_MID;
        if (slot >= 0 && slot < 64) pe_re_canvas_sprite(c, &b->frame, 0, 190, 6, 2, (BOX_X + 200) * Z, (BOX_Y + 12 + 2 * slot) * Z, Z, TINT, 0);
    }
    const int up = f->active_pane && at > 0, down = f->active_pane && at + 1 < count;      /* green: there is more that way */
    pe_re_canvas_sprite(c, &b->frame, 0x12, up ? 0x3C : 0x50, 20, 20, (BOX_X + 94) * Z, (BOX_Y + 5) * Z, Z, TINT, 0);
    pe_re_canvas_sprite(c, &b->frame, 0x12, down ? 0x64 : 0x78, 20, 20, (BOX_X + 94) * Z, (BOX_Y + 127) * Z, Z, TINT, 0);
    for (int i = 0; i < 4; i++) pe_re_canvas_shade(c, (BOX_X + 6) * Z, (BOX_Y + k_shade[i]) * Z, (0xC5 - 6) * Z, REEL_STEP * Z, 48, 48, 48);
    snprintf(name, sizeof name, "%d/%d", f->box_used, f->box_max);
    small_text(c, a, name, (BOX_X + 192) * Z - small_width(name, 2), (BOX_Y + 12) * Z, 2, f->active_pane ? TINT : 0x58);
}

/* The weapon in her hands, over the grid */
static void box_held(PeReCanvas *c, const Art *a, const BoxArt *b, const PeReUiFrame *f, const PeReSkinArt *art) {
    static const Part k_frame[] = {{0, 155, 80, 3, 5, 36}, {0, 158, 80, 6, 5, 0}, {91, 164, 5, 39, 0, 0}, {96, 164, 5, 39, 85, 0}};
    char name[PE_RE_MENU_LABEL_MAX];
    const PeReUiRow *r = NULL;
    for (int i = 0; i < f->row_count && !r; i++) if (!f->rows[i].pane && f->rows[i].badge == 1) r = &f->rows[i];
    pe_re_canvas_sprite(c, &b->tiles, 0, 150, 80, 30, (GRID_X + 5) * Z, (HELD_Y + 6) * Z, Z, TINT, 0);
    const int in = r && r->width > 1 ? 0 : 20;
    if (r) box_icon(c, f, art, r, (GRID_X + 5 + in) * Z, (HELD_Y + 6) * Z, CELL_W * Z, CELL_H * Z, TINT);
    parts(c, &a->frame, 128, k_frame, 4, GRID_X, HELD_Y);
    if (r) box_count(c, a, box_name(r, name, sizeof name), GRID_X + 8 + in, GRID_Y - 15, TINT);
}

/* `top`: where it starts, GRID_Y in the box */
static void box_grid(PeReCanvas *c, const Art *a, const BoxArt *b, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now, int top) {
    /* Cursol0_char_tbl and Cursol0_pos_tbl: one slot; the two ends of a two-slot thing's */
    int8_t line[PE_RE_MENU_ROWS_MAX], col[PE_RE_MENU_ROWS_MAX];
    char name[PE_RE_MENU_LABEL_MAX];
    int lines = pe_re_menu_box_grid(f, line, col), first = 0, shown = (f->slots_max + 1) / 2;
    const int here = !f->active_pane && f->row_count > 0 && !f->rows[f->cursor].pane ? f->cursor : -1;
    if (shown < lines) shown = lines;
    if (shown > GRID_LINES) shown = GRID_LINES;
    for (int i = 0, place = 0; i < f->row_count && place <= f->place[0]; i++)      /* where she is, or was */
        if (!f->rows[i].pane) first = line[i] - GRID_LINES / 2, place++;
    if (first > lines - shown) first = lines - shown;
    if (first < 0) first = 0;
    for (int i = 0; i < 2 * shown; i++)
        box_icon(c, f, art, NULL, (GRID_X + 5 + (i & 1) * CELL_W) * Z, (top + 3 + i / 2 * CELL_H) * Z, CELL_W * Z, CELL_H * Z, TINT);
    for (int i = 0; i < f->row_count; i++) {
        const int at = line[i] - first, x = GRID_X + 5 + col[i] * CELL_W, y = top + 3 + at * CELL_H;
        if (line[i] < 0 || at < 0 || at >= shown) continue;
        const int tint = f->rows[i].enabled ? TINT : DIM;
        box_icon(c, f, art, &f->rows[i], x * Z, y * Z, CELL_W * Z, CELL_H * Z, tint);
        box_count(c, a, box_name(&f->rows[i], name, sizeof name), x + 1, y + 21, tint);
    }
    const int tall = shown * CELL_H;                                  /* Itemlist_char_tbl and _pos_tbl, 3 to 6 */
    const Part frame[] = {{0, 140, 90, 3, 0, 0}, {0, 143, 90, 4, 0, (int16_t)(tall + 3)}, {113, 92, 5, (uint8_t)tall, 0, 3}, {118, 92, 5, (uint8_t)tall, 85, 3}};
    parts(c, &a->frame, 128, frame, 4, GRID_X, top);
    if (here >= 0) {
        const int two = f->rows[here].width > 1, x = GRID_X + col[here] * CELL_W, y = top + 1 + (line[here] - first) * CELL_H, t = (int)now;
        pe_re_canvas_sprite(c, &b->cursor, 208, 0, 22, 34, (x + 3) * Z, y * Z, Z, t, 0);
        if (two) pe_re_canvas_sprite(c, &b->cursor, 210, 0, 40, 34, (x + 25) * Z, y * Z, Z, t, 0);
        pe_re_canvas_sprite(c, &b->cursor, 230, 0, 22, 34, (x + (two ? 65 : 25)) * Z, y * Z, Z, t, 0);
    }
    if (first > 0) pe_re_canvas_sprite(c, &a->marks, 0, 12, 14, 12, (GRID_X + 38) * Z, (top - 1) * Z, Z, TINT, 1);
    if (first + shown < lines) pe_re_canvas_sprite(c, &a->marks, 14, 12, 14, 12, (GRID_X + 38) * Z, (top + tall - 5) * Z, Z, TINT, 1);
    if (shown < lines) {                                              /* as the reel's: which of the lines are seen */
        const int x = (GRID_X + 92) * Z, y = (top + 3) * Z, all = tall * Z, bar = all * shown / lines;
        pe_re_canvas_fill(c, x, y, 5 * Z, all, 0x58, 0x58, 0x58);
        pe_re_canvas_fill(c, x + 2, y + 2, 5 * Z - 4, all - 4, 0x10, 0x10, 0x10);
        pe_re_canvas_fill(c, x + 4, y + 4 + (all - bar) * first / (lines - shown), 5 * Z - 8, bar - 8, 0xF8, 0xF8, 0x48);
    }
    snprintf(name, sizeof name, "%d/%d", f->slots_used, f->slots_max);      /* right of the box's frame, where RE2 has EXIT */
    small_text(c, a, name, (GRID_X + 88) * Z - small_width(name, 2), (top == GRID_Y ? HELD_Y - 11 : top - 12) * Z, 2, f->active_pane ? 0x58 : TINT);
}

/* Under the reel: the chosen thing's picture as the status screen shows it on Check, its name, and what is said of it */
static void box_info(PeReCanvas *c, const Art *a, const PeReUiFrame *f, const PeReSkinArt *art) {
    const PeReUiRow *r = f->row_count > 0 && f->rows[f->cursor].pane == (f->active_pane ? 1 : 0) ? &f->rows[f->cursor] : NULL;
    char text[sizeof f->description];
    unsigned w = 0, h = 0;
    int x = BOX_X * Z, y = INFO_Y * Z;
    if (!r) return;
    PeRePics *pictures = &art->sheets[SHEET_PICTURE];
    pe_re_pics_keep(pictures, r->item, -1);
    const uint8_t *rgba = pe_re_pics_get(pictures, art->store, k_pictures, r->item, &w, &h);
    if (rgba) pe_re_canvas_image(c, rgba, (int)w, (int)h, x, y, 84 * Z, 54 * Z, TINT), x += 90 * Z;
    const int room = (GRID_X - 4) * Z - x;
    const int count = box_name(r, text, sizeof text);
    const int zoom = big_width(text, 2) <= room ? 2 : 1;
    if (zoom > 1) big_text(c, a, text, x, y, 2, TINT);
    else for (const char *t = text; *t; y += 20) {
        char line[64];
        next_line(&t, line, sizeof line, 1, room);
        small_text(c, a, line, x, y, 2, TINT);
    }
    y += zoom > 1 ? 34 : 6;
    if (count >= 0 && count != 255) {
        snprintf(text, sizeof text, "x%d", count);
        small_text(c, a, text, x, y, 2, 0x60), y += 24;
    }
    plain(f->description, text, sizeof text);
    for (const char *t = text; *t && y + 20 <= 690; y += 20) {
        char line[64];
        next_line(&t, line, sizeof line, 1, room);
        small_text(c, a, line, x, y, 2, 0x60);
    }
}

static int draw_box(PeReCanvas *c, const Art *a, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now) {
    BoxArt b;
    if (!box_open(&b, art)) return 0;
    box_reel(c, a, &b, f, art, now);
    box_held(c, a, &b, f, art);
    box_grid(c, a, &b, f, art, now, GRID_Y);
    box_info(c, a, f, art);
    return 1;
}

/* ---- which item to use: the box's grid, and in the file screen's frame the chosen thing ---- */

enum { USE_Y = 50, USE_W = 211, USE_PICTURE_W = 112, USE_PICTURE_H = 72 };

static int draw_use(PeReCanvas *c, const Art *a, const PeReUiFrame *f, const PeReSkinArt *art, unsigned now) {
    const PeReUiRow *r = f->row_count > 0 ? &f->rows[f->cursor] : NULL;
    const int left = (BOX_X + 10) * Z, room = (USE_W - 20) * Z, mid = left + room / 2;
    char text[sizeof f->description], line[64];
    unsigned w = 0, h = 0;
    BoxArt b;
    if (!box_open(&b, art)) return 0;
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    draw_frame(c, a, BOX_X * Z, (USE_Y + 4) * Z, Z);
    big_text(c, a, f->title, BOX_X * Z, 22 * Z, 2, TINT);
    box_grid(c, a, &b, f, art, now, USE_Y);
    if (!r) return 1;
    int y = (USE_Y + 12) * Z;
    PeRePics *pictures = &art->sheets[SHEET_PICTURE];
    pe_re_pics_keep(pictures, r->item, -1);
    const uint8_t *rgba = pe_re_pics_get(pictures, art->store, k_pictures, r->item, &w, &h);
    if (rgba) pe_re_canvas_image(c, rgba, (int)w, (int)h, mid - USE_PICTURE_W * Z / 2, y, USE_PICTURE_W * Z, USE_PICTURE_H * Z, TINT);
    else box_icon(c, f, art, r, mid - (r->width > 1 ? 2 : 1) * CELL_W * Z, y + 6 * Z, 2 * CELL_W * Z, 2 * CELL_H * Z, TINT);   /* its icon, twice the size */
    y += (USE_PICTURE_H + 6) * Z;
    const int count = box_name(r, text, sizeof text);
    if (count > 1 && count != 255) snprintf(text + strlen(text), sizeof text - strlen(text), " x%d", count);
    if (big_width(text, 2) <= room) big_text(c, a, text, mid - big_width(text, 2) / 2, y, 2, TINT), y += 40;
    else for (const char *t = text; *t; y += 22) {
        next_line(&t, line, sizeof line, 1, room);
        small_text(c, a, line, mid - small_width(line, 2) / 2, y, 2, TINT);
    }
    plain(f->description, text, sizeof text);
    for (const char *t = text; *t && y + 20 <= (USE_Y + 4 + 0x91) * Z; y += 22) {
        next_line(&t, line, sizeof line, 1, room);
        small_text(c, a, line, mid - small_width(line, 2) / 2, y, 2, 0x60);
    }
    return 1;
}

/* ---- a question (MOJIDISP.C Mess_disp, Branch_disp) ----
 * RE2 writes it over the room, the answers in a row under it with the arrow at the chosen one. What RE2 never asks:
 * two or three answers too long for a row stand one under the other; more are a list in the file screen's frame,
 * and a keyboard is a grid there. */

enum { ASK_X = 0x22, ASK_Y = 0xB9, ASK_LAST = ASK_Y + 0x20, ASK_LINE = 16, ASK_ARROW = 14, ASK_ROOM = (PE_RE_CANVAS_WIDE - ASK_X - 8) * Z, ASK_STACK = 3 };
enum { VEIL = 8, VEIL_ALPHA = 0xA8 };                                 /* what is this dark lets the room through */
enum { PAGE_X = FRAME_X + 5 * FRAME_Z, PAGE_W = 200 * FRAME_Z, PAGE_H = 132 * FRAME_Z, KEY_ROW = 56 };

static int wrapped(const char *text, int zoom, int room) {
    char line[PE_RE_QUESTION_MAX];
    int n = 0;
    for (; *text; n++) next_line(&text, line, sizeof line, zoom, room);
    return n;
}

/* The letters' size with the question and its answers over the room, 0 when they don't go there; *lines the question's, *across
 * whether the answers are in a row. */
static int over_room(const PeReUiFrame *f, int *lines, int *across) {
    if (f->columns > 1) return 0;
    for (int zoom = Z; zoom > 1; zoom--) {
        int wide = 0, longest = 0;
        for (int i = 0; i < f->row_count; i++) {
            const int w = big_width(f->rows[i].label, zoom) + ASK_ARROW * zoom;
            wide += w + ASK_ARROW * zoom;
            if (w > longest) longest = w;
        }
        *lines = wrapped(f->question, zoom, ASK_ROOM);
        *across = wide - ASK_ARROW * zoom <= ASK_ROOM;
        if (!*across && (longest > ASK_ROOM || f->row_count > ASK_STACK)) continue;
        if ((*lines + (*across ? 1 : f->row_count)) * zoom <= 5 * Z) return zoom;
    }
    return 0;
}

/* The strip words are written on, lines `top` to `end`: nothing in it darker than the veil, so its letters have no holes. */
static void veil(PeReCanvas *c, int top, int end) {
    uint8_t *p = c->rgb + (size_t)top * (size_t)c->w * 3;
    for (const uint8_t *to = c->rgb + (size_t)end * (size_t)c->w * 3; p < to; p += 3)
        if (p[0] < VEIL && p[1] < VEIL && p[2] < VEIL) p[0] = p[1] = p[2] = VEIL;
}

static void draw_question(PeReCanvas *c, const Art *a, const PeReUiFrame *f, int zoom, int lines, int across, unsigned arrow) {
    const int step = ASK_LINE * zoom, tall = (lines + (across ? 0 : f->row_count - 1)) * step;
    int y = ASK_Y * Z, x = (ASK_X + ASK_ARROW) * Z;
    char line[PE_RE_QUESTION_MAX];
    if (y + tall > ASK_LAST * Z) y = ASK_LAST * Z - tall;
    const int top = c->y0 + y - 6 * Z;
    for (const char *t = f->question; *t; y += step) {
        next_line(&t, line, sizeof line, zoom, ASK_ROOM);
        big_text(c, a, line, ASK_X * Z, y, zoom, TINT);
    }
    for (int i = 0; i < f->row_count; i++) {
        if (i == f->cursor && arrow) pe_re_canvas_sprite(c, &a->letters, 2 * BIG, BIG_TOP, BIG, BIG, x - ASK_ARROW * zoom, y, zoom, TINT, 0);
        const int w = big_text(c, a, f->rows[i].label, x, y, zoom, TINT);
        if (across) x += w + 2 * ASK_ARROW * zoom;
        else y += step;
    }
    veil(c, top, c->h);
}

/* Black lets the whole room through, the veil some of it, what is brighter none. */
static void see_through(uint8_t *rgba, size_t pixels) {
    for (; pixels; pixels--, rgba += 4) {
        const int most = rgba[0] > rgba[1] ? (rgba[0] > rgba[2] ? rgba[0] : rgba[2]) : rgba[1] > rgba[2] ? rgba[1] : rgba[2];
        const int alpha = most <= VEIL ? most * VEIL_ALPHA / VEIL : VEIL_ALPHA + (most - VEIL) * 4;
        rgba[3] = (uint8_t)(alpha > 255 ? 255 : alpha);
    }
}

/* The question's place on the page: 0 lines when it is above the frame, else how many in it, in letters of *zoom (1: the
 * small ones); *rows is how many lines of answers are left. 0 when there is no room for it. */
static int page_fit(const PeReUiFrame *f, int *zoom, int *lines, int *rows) {
    const int row = f->columns > 1 ? KEY_ROW : ROW, all = f->columns > 1 ? (f->row_count + f->columns - 1) / f->columns : f->row_count;
    const int least = f->columns > 1 || all < 4 ? all : 4;             /* a keyboard whole; a list goes by */
    if (f->columns > 1 && all * row > PAGE_H) return 0;
    *zoom = 2, *lines = 0, *rows = PAGE_H / row;
    if (wrapped(f->question, 2, WIDE - 80) <= 1) return 1;
    for (; *zoom; --*zoom) {
        *lines = wrapped(f->question, *zoom, ROWS_W);
        *rows = (PAGE_H - *lines * (*zoom > 1 ? 34 : 20) - 16) / row;
        if (*rows >= least) return 1;
    }
    return 0;
}

static int draw_page(PeReCanvas *c, const Art *a, const PeReUiFrame *f, unsigned arrow) {
    int zoom, lines, rows, y = FRAME_Y + 7 * FRAME_Z, widest = 0;
    char line[PE_RE_QUESTION_MAX];
    if (!page_fit(f, &zoom, &lines, &rows)) return 0;
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    draw_frame(c, a, FRAME_X, FRAME_Y, FRAME_Z);
    if (!lines) big_text(c, a, f->question, (WIDE - big_width(f->question, 2)) / 2, 8, 2, TINT);
    for (const char *t = f->question; lines && *t; y += zoom > 1 ? 34 : 20) {
        next_line(&t, line, sizeof line, zoom, ROWS_W);
        if (zoom > 1) big_text(c, a, line, ROWS_X, y, 2, TINT);
        else small_text(c, a, line, ROWS_X, y, 2, TINT);
    }
    if (lines) y += 16;
    if (f->columns > 1) {
        const int cell = PAGE_W / f->columns;
        for (int i = 0; i < f->row_count; i++) {
            const char *key = f->rows[i].label;
            const int x = PAGE_X + i % f->columns * cell, top = y + i / f->columns * KEY_ROW, big = big_width(key, 2) <= cell - 12, small = small_width(key, 2) <= cell ? 2 : 1;
            if (i == f->cursor) {                                     /* the box's cursor, as wide as the key */
                pe_re_canvas_fill(c, x, top - 6, cell, KEY_ROW - 8, 0xA0, 0x30, 0x10);
                pe_re_canvas_fill(c, x + 4, top - 2, cell - 8, KEY_ROW - 16, 0x10, 0x20, 0x10);
            }
            if (big) big_text(c, a, key, x + (cell - big_width(key, 2)) / 2, top + 4, 2, i == f->cursor ? TINT : 0x58);
            else small_text(c, a, key, x + (cell - small_width(key, small)) / 2, top + 18 - 4 * small, small, i == f->cursor ? TINT : 0x58);
        }
        return 1;
    }
    for (int i = 0; i < f->row_count; i++) if (big_width(f->rows[i].label, 2) > widest) widest = big_width(f->rows[i].label, 2);
    int first = f->cursor - rows / 2;
    if (first > f->row_count - rows) first = f->row_count - rows;
    if (first < 0) first = 0;
    for (int i = 0; i < rows && first + i < f->row_count; i++) {
        const int here = first + i == f->cursor, top = y + i * ROW, tint = here ? TINT : 0x58;
        if (here && arrow) pe_re_canvas_sprite(c, &a->letters, 2 * BIG, BIG_TOP, BIG, BIG, ROWS_X - BIG * 2, top, 2, TINT, 0);
        if (widest <= ROWS_W) big_text(c, a, f->rows[first + i].label, ROWS_X, top, 2, tint);
        else small_text(c, a, f->rows[first + i].label, ROWS_X, top + 6, 2, tint);
    }
    const int side = FRAME_X + 191 * FRAME_Z;
    if (first > 0) pe_re_canvas_sprite(c, &a->marks, 0, 12, 14, 12, side, y, Z, TINT, 1);
    if (first + rows < f->row_count) pe_re_canvas_sprite(c, &a->marks, 14, 12, 14, 12, side, FRAME_Y + 130 * FRAME_Z, Z, TINT, 1);
    return 1;
}

static int question_there(const PeReUiFrame *f) {
    int a, b, c;   /* not used */
    if (f->row_count <= 0 || !written(f->question)) return 0;
    for (int i = 0; i < f->row_count; i++) if (!written(f->rows[i].label)) return 0;
    return over_room(f, &a, &b) || page_fit(f, &a, &b, &c);
}

/* ---- a message (MOJIDISP.C Mess_disp, mess_trans), where a question is ----
 * The game's own lines and pages; words of RE-Play's break into two lines a page, clear of the next page's mark. */

enum { MARK = 11, MARK_X = 0x99, MARK_Y = ASK_Y + 0x1C };             /* Print14's "/", the arrow down */

static int told_letters(const char *s) {
    for (; *s; s++) if (*s != '\n' && *s != PE_RE_TOLD_PAGE && *s != '{' && *s != '}' && *s != OPENING && *s != CLOSING && (*s < ' ' || *s > 'z' || *s == CROSS)) return 0;
    return 1;
}

/* `text` with a letter a byte: RE2's own curly quotes, and the marks a word processor puts for ' - and ... */
static void own_letters(const char *text, char *out, size_t size) {
    static const struct { const char *is, *own; } k_marks[] = {{"\xE2\x80\x9C", "\x02"}, {"\xE2\x80\x9D", "\x03"},   /* OPENING, CLOSING */
        {"\xE2\x80\x98", "'"}, {"\xE2\x80\x99", "'"}, {"\xE2\x80\x93", "-"}, {"\xE2\x80\x94", "-"}, {"\xE2\x80\xA6", "..."}};
    size_t n = 0;
    while (*text && n + 4 < size) {
        size_t i = 0;
        while (i < sizeof k_marks / sizeof *k_marks && strncmp(text, k_marks[i].is, 3)) i++;
        if (i == sizeof k_marks / sizeof *k_marks) { out[n++] = *text++; continue; }
        for (const char *o = k_marks[i].own; *o; o++) out[n++] = *o;
        text += 3;
    }
    out[n] = 0;
}

static int pages(const char *text, const PeReSkinArt *art, char *out, size_t size) {
    Art a;
    char own[PE_RE_TOLD_MAX];
    size_t n = 0;
    own_letters(text, own, sizeof own), text = own;
    if (!told_letters(text) || !art_open(&a, art)) return 0;
    while (*text) {
        char page[PE_RE_TOLD_MAX], line[PE_RE_TOLD_MAX];
        const size_t whole = strcspn(text, "\f");
        snprintf(page, sizeof page, "%.*s", (int)whole, text);
        text += whole + (text[whole] != 0);
        const char *t = page;
        int lines = 0, words = 0;                                     /* how many, and the last with anything on it */
        while (*t) lines++, words = next_line(&t, line, sizeof line, Z, ASK_ROOM) ? lines : words;
        const int most = words > 3 || (words == 3 && *text) ? 2 : 3;
        t = page;
        for (int i = 0; i < words; i++) {
            const size_t is = next_line(&t, line, sizeof line, Z, ASK_ROOM);
            if (n + is + 2 >= size) return 0;
            if (i) out[n++] = i % most ? '\n' : (char)PE_RE_TOLD_PAGE;
            memcpy(out + n, line, is), n += is;
        }
        if (*text && n + 2 < size) out[n++] = PE_RE_TOLD_PAGE;
    }
    out[n] = 0;
    return n > 0;
}

/* Canvas lines `from` to `to` as a strip of the window, the others left alone: a letter a step has to be quick. */
static int show_strip(PeReCanvas *c, int from, int to, uint8_t *rgba, int w, int h, int *top, int *end) {
    veil(c, from, to);
    const int up = pe_re_canvas_show(c, rgba, w, h);
    *top = (int)((long)from * h / c->h), *end = (int)(((long)to * h + c->h - 1) / c->h);
    if (up) see_through(rgba + (size_t)*top * (size_t)w * 4, (size_t)w * (size_t)(*end - *top));
    pe_re_canvas_close(c);
    return up;
}

static int tell(const PeReTold *told, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end) {
    Art a;
    PeReCanvas c;
    if (!art_open(&a, art) || !pe_re_canvas_open(&c, w, h)) return 0;
    Art other = a;
    other.letters = a.second;
    int x = ASK_X * Z, y = ASK_Y * Z, left = told->letters, second = 0;
    for (int i = 0; i < told->page; i++) second = told->text[i] == '{' || (second && told->text[i] != '}');   /* it lasts over a page */
    for (const char *s = told->text + told->page; *s && *s != PE_RE_TOLD_PAGE && left > 0; s++) {
        if (*s == '{' || *s == '}') { second = *s == '{'; continue; }
        if (*s == '\n') { x = ASK_X * Z, y += ASK_LINE * Z; continue; }
        x += big_glyph(&c, second ? &other : &a, *s, x, y, Z, TINT);
        left -= *s != ' ';
    }
    if (pe_re_told_mark(told))
        pe_re_canvas_sprite(&c, &a.letters, MARK * BIG, BIG_TOP, BIG, BIG, MARK_X * Z, MARK_Y * Z, Z, TINT, 0);
    return show_strip(&c, c.y0 + (ASK_Y - 6) * Z, c.h, rgba, w, h, top, end);
}

/* ---- an item looked at (ST_SUB00.C St_com_inspect) ----
 * ST_SUB04.C St_disp_itp's picture at (50, 10) in the low frame, a size up, over the host's bag. */

enum { AT_Z = Z + 1, AT_X = (WIDE - 0xD2 * AT_Z) / 2, AT_Y = 128, AT_NAME = 72, AT_DIM = 0xD8 };

static int look_at(uint16_t item, const char *name, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int bottom) {
    Art a;
    PeReCanvas c;
    unsigned pw = 0, ph = 0;
    PeRePics *pictures = &art->sheets[SHEET_PICTURE];
    pe_re_pics_keep(pictures, item, -1);
    const uint8_t *picture = pe_re_pics_get(pictures, art->store, k_pictures, item, &pw, &ph);
    if (!picture || !written(name) || !art_open(&a, art) || !pe_re_canvas_open(&c, w, h)) return 0;
    frame_of(&c, &a, FRAME_LOW, AT_X, AT_Y, AT_Z);
    pe_re_canvas_image(&c, picture, (int)pw, (int)ph, AT_X + 50 * AT_Z, AT_Y + 10 * AT_Z, 112 * AT_Z, 72 * AT_Z, TINT);
    big_text(&c, &a, name, (WIDE - big_width(name, 2)) / 2, AT_NAME, 2, TINT);
    const int up = pe_re_canvas_show(&c, rgba, w, h);
    pe_re_canvas_close(&c);
    if (!up || bottom < 0 || bottom > h) return 0;
    uint8_t *p = rgba, *const from = rgba + (size_t)bottom * (size_t)w * 4;
    for (; p < from; p += 4) {
        const int most = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : p[1] > p[2] ? p[1] : p[2];
        p[3] = (uint8_t)(most > VEIL ? 255 : AT_DIM);
    }
    memset(from, 0, (size_t)(h - bottom) * (size_t)w * 4);
    return 1;
}

/* ---- a line along the top ----
 * Above everything on the host's screens (their own top edge is empty for this much), in the size of the prompts'. */

enum { NOTICE_PAD = 4, NOTICE_LINE = 28, NOTICE_ROOM = WIDE - 40, NOTICE_LINES = 3 };

static int notice(const char *text, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end) {
    Art a;
    PeReCanvas c;
    char line[PE_RE_TOLD_MAX];
    if (!written(text) || strlen(text) >= sizeof line || !art_open(&a, art)) return 0;
    const int lines = wrapped(text, 2, NOTICE_ROOM);
    if (!lines || lines > NOTICE_LINES || !pe_re_canvas_open(&c, w, h)) return 0;
    int y = NOTICE_PAD - c.y0;
    for (const char *t = text; *t; y += NOTICE_LINE) {
        next_line(&t, line, sizeof line, 2, NOTICE_ROOM);
        big_text(&c, &a, line, (WIDE - big_width(line, 2)) / 2, y, 2, TINT);
    }
    return show_strip(&c, 0, 2 * NOTICE_PAD + lines * NOTICE_LINE, rgba, w, h, top, end);
}

/* ---- what somebody says in a scene ----
 * RE2 has none on the USA discs: a story pack's, on the strip a message is told on, a size down as a voice doesn't
 * wait for them to be read. As wide as the window, so a long line stays low. */

enum { CAPTION_PAD = 16, CAPTION_SIDE = 40, CAPTION_LINES = 6 };

static int caption(const char *text, const PeReSkinArt *art, uint8_t *rgba, int w, int h, int *top, int *end) {
    Art a;
    PeReCanvas c;
    char own[PE_RE_TOLD_MAX], line[PE_RE_TOLD_MAX];
    own_letters(text, own, sizeof own);
    if (!*own || strpbrk(own, "{}\f") || !told_letters(own) || !art_open(&a, art) || !pe_re_canvas_open(&c, w, h)) return 0;
    const int room = c.w - 2 * CAPTION_SIDE, lines = wrapped(own, 2, room), from = c.h - 2 * CAPTION_PAD - lines * NOTICE_LINE;
    if (lines > CAPTION_LINES) { pe_re_canvas_close(&c); return 0; }
    int y = from + CAPTION_PAD - c.y0;
    for (const char *t = own; *t; y += NOTICE_LINE) {
        next_line(&t, line, sizeof line, 2, room);
        big_text(&c, &a, line, (WIDE - big_width(line, 2)) / 2, y, 2, TINT);
    }
    return show_strip(&c, from, c.h, rgba, w, h, top, end);
}

/* ---- the strip that says what a button does ---- */

enum { NOTE_H = 36, NOTE_PAD = 14 };

/* A cross and a circle in the small letters, a size up, among the big ones. */
static int note_text(PeReCanvas *c, const Art *a, const char *s, int x) {
    const int from = x;
    for (; *s; s++) {
        const int button = !strncmp(s, "[X]", 3) ? CROSS : !strncmp(s, "[O]", 3) ? CIRCLE : 0;
        if (!button) { x += big_glyph(c, a, *s, x, (NOTE_H - BIG) / 2, 1, TINT); continue; }
        if (c) small_glyph(c, a, (char)button, x, (NOTE_H - 2 * SMALL) / 2, 2, TINT);
        x += 2 * SMALL, s += 2;
    }
    return x - from;
}

static uint8_t *note(const char *text, const PeReSkinArt *art, int *w, int *h) {
    Art a;
    if (!written(text) || !art_open(&a, art)) return NULL;
    PeReCanvas c = {.w = note_text(NULL, NULL, text, 0) + 2 * NOTE_PAD, .h = NOTE_H};
    const size_t pixels = (size_t)c.w * NOTE_H;
    uint8_t *rgba = malloc(pixels * 4);
    c.rgb = malloc(pixels * 3);
    if (rgba && c.rgb) {
        pe_re_canvas_fill(&c, 0, 0, c.w, c.h, 0x50, 0x50, 0x50);      /* the frame's grey and what is in it */
        pe_re_canvas_fill(&c, 2, 2, c.w - 4, c.h - 4, 0x08, 0x20, 0x08);
        note_text(&c, &a, text, NOTE_PAD);
        for (size_t i = 0; i < pixels; i++) memcpy(rgba + 4 * i, c.rgb + 3 * i, 3), rgba[4 * i + 3] = 255;
        *w = c.w, *h = c.h;
    } else {
        free(rgba), rgba = NULL;
    }
    free(c.rgb);
    return rgba;
}

/* ---- which, and all of it ---- */

static int is_list(const PeReUiFrame *f) {
    return f->screen == PE_RE_SCREEN_PAUSE || f->screen == PE_RE_SCREEN_HELP || f->screen == PE_RE_SCREEN_MAP ||
           (f->screen == PE_RE_SCREEN_STATUS && f->active_tab);          /* the inventory keeps its panel */
}

static int takes(const PeReUiFrame *f, const PeReSkinArt *art) {
    Art a;
    PeReTexture cover, text;
    int w = 0, h = 0;
    if (f->box_grid) {
        BoxArt b;
        return art->icons && art_open(&a, art) && box_open(&b, art);
    }
    if (f->screen == PE_RE_SCREEN_CHOICE) return question_there(f) && art_open(&a, art);
    if (!f->doc.on && !f->map.on && !is_list(f)) return 0;
    if (!written(f->title) || !written(f->description) || !written(f->hint)) return 0;
    for (int i = 0; i < f->map_keys; i++) if (!written(f->map_key[i].name)) return 0;
    for (int i = 0; !f->map.on && !f->doc.on && i < f->row_count; i++) if (!written(f->rows[i].label)) return 0;
    if (f->doc.on && f->doc.written && !written(f->doc.words)) return 0;
    if (!art_open(&a, art)) return 0;
    if (f->doc.on) return file_art(f, art, &cover, &text);
    return !f->map.on || (art->map && pe_re_map_art(art->map, art->store, &f->map, &w, &h));
}

static int draw(const PeReUiFrame *f, const PeReSkinArt *art, unsigned now, uint8_t *rgba, int w, int h) {
    Art a;
    PeReCanvas c;
    if (!art_open(&a, art) || !pe_re_canvas_open(&c, w, h)) return 0;
    if (f->screen == PE_RE_SCREEN_CHOICE) {
        int lines = 0, across = 0;
        const int zoom = over_room(f, &lines, &across);
        int up = 1;
        if (zoom) draw_question(&c, &a, f, zoom, lines, across, now);
        else if ((up = draw_page(&c, &a, f, now))) hint(&c, &a, pe_re_skin_words(f->skin)->hint_choice);
        up = up && pe_re_canvas_show(&c, rgba, w, h);
        if (up && zoom) see_through(rgba, (size_t)w * (size_t)h);
        pe_re_canvas_close(&c);
        return up;
    }
    int ok = f->screen == PE_RE_SCREEN_KEY_PICKER ? draw_use(&c, &a, f, art, now) : f->box_grid ? draw_box(&c, &a, f, art, now) : f->doc.on ? draw_file(&c, &a, f, art, now) : f->map.on ? draw_map(&c, &a, f, art, now) : draw_list(&c, &a, f);
    hint(&c, &a, f->hint[0] ? f->hint : pe_re_skin_words(f->skin)->hint);
    ok = ok && pe_re_canvas_show(&c, rgba, w, h);
    pe_re_canvas_close(&c);
    return ok;
}

static const PeReSkinWindow k_window = {.takes = takes, .look = look, .draw = draw, .box = box_there, .note = note,
                                         .pages = pages, .tell = tell, .look_at = look_at, .notice = notice, .caption = caption};

const PeReSkin pe_re_skin_re2 = {.page = &k_page, .window = &k_window};
