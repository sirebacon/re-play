/* RE2's menu skin (pe_re_skin.h), in its pack (pe_re_game_re2.c): how a file's page lies in a panel, and the map,
 * the files and the system pages over the whole window as RE2 draws them, from the disc's own pictures.
 *
 * The map (ST_SUB00.C St_disp_map, St_disp_map_floor) and an open file (ST_SUB04.C St_disp_file) are where and in
 * the colours the game has them. The lists (System, Help, the file and room lists) aren't in RE2: they are put in
 * its file screen's frame (St_disp_frame) on its map screen's wall (St_disp_wall), in its letters. */
#include <stdio.h>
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
} Art;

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
           pe_re_texture(&a->letters, tex, letters, 0) && a->letters.w >= 256 && a->letters.h >= 256;
}

/* ---- letters ---- */

enum { Z = PE_RE_CANVAS_ZOOM, TINT = PE_RE_CANVAS_TINT, WIDE = PE_RE_CANVAS_WIDE * Z, TALL = PE_RE_CANVAS_TALL * Z };
enum { SMALL = 8, BIG = 14, BIG_TOP = 0x1C, BIG_ROW = 18 };          /* moji_trans_8 and moji_trans_14's glyphs */
enum { CROSS = '`', CIRCLE = '}' };                                   /* what the 8-dot letters have there */

static int written(const char *s) {                                   /* there's a letter for all of it */
    for (; *s; s++) if (*s != '\n' && (*s < ' ' || *s > 'z' || *s == CROSS)) return 0;
    return 1;
}

static void small_glyph(PeReCanvas *c, const Art *a, char ch, int x, int y, int zoom, int tint) {
    const int i = ch - ' ';
    if (i > 0) pe_re_canvas_sprite(c, &a->letters, (i & 31) * SMALL, (i >> 5) * SMALL, SMALL, SMALL, x, y, zoom, tint, 0);
}

static int small_width(const char *s, int zoom) { return (int)strlen(s) * SMALL * zoom; }

static void small_text(PeReCanvas *c, const Art *a, const char *s, int x, int y, int zoom, int tint) {
    for (; *s; s++, x += SMALL * zoom) small_glyph(c, a, *s, x, y, zoom, tint);
}

/* A letter of the 14-dot font, or of the small one drawn a size up where it has none. Its width. */
static int big_glyph(PeReCanvas *c, const Art *a, char ch, int x, int y, int zoom, int tint) {
    const uint8_t code = pe_re_card_code(ch);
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

static unsigned blink(unsigned steps, int most) {
    const unsigned round = 2u * (unsigned)((most + 2 - 6) / 2 + 1);   /* from 6 up past `most` and down again */
    int timer = 2, on = 0;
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

static unsigned look(const PeReUiFrame *f, unsigned beat) {
    if (f->doc.on) return blink(beat, FILE_MOST) & 0x100;
    if (!f->map.on) return 0;
    const unsigned now = blink(beat, MAP_MOST);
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
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    if (!pe_re_map_pixels(art->map, art->store, &f->map, put_map, &to)) return 0;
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

static void draw_frame(PeReCanvas *c, const Art *a) {
    /* Frame_char_tbl and Frame_pos_tbl, the file screen's (type 1); its sheet is the picture's right half */
    static const struct { uint8_t u, v, w, h; int16_t x, y; } part[] = {
        {0, 147, 83, 4, 0, 0}, {0, 72, 128, 12, 83, -8}, {0, 151, 83, 4, 0, 0x91}, {0, 84, 128, 4, 83, 0x91},
        {123, 92, 5, 82, 0, 4}, {123, 174, 5, 82, 206, 4}, {123, 92, 5, 59, 0, 86}, {123, 174, 5, 59, 206, 86}};
    pe_re_canvas_shade(c, FRAME_X, FRAME_Y, 0xD2 * FRAME_Z, 0x93 * FRAME_Z, 0x10, 0x40, 0x10);
    for (size_t i = 0; i < sizeof part / sizeof *part; i++)
        pe_re_canvas_sprite(c, &a->frame, 128 + part[i].u, part[i].v, part[i].w, part[i].h,
                            FRAME_X + part[i].x * FRAME_Z, FRAME_Y + part[i].y * FRAME_Z, FRAME_Z, TINT, 0);
}

static int draw_list(PeReCanvas *c, const Art *a, const PeReUiFrame *f) {
    const PeReSkinWords *words = pe_re_skin_words(f->skin);
    pe_re_canvas_tiles(c, &a->wall, 0x50, 0x96, 0x30, 0x30);
    draw_frame(c, a);
    if (f->screen == PE_RE_SCREEN_STATUS)
        for (int t = 0; t < PE_RE_SKIN_TABS; t++)
            big_text(c, a, words->tab[t], (2 * t + 1) * WIDE / (2 * PE_RE_SKIN_TABS) - big_width(words->tab[t], 2) / 2, 8, 2, t == f->active_tab ? TINT : 0x40);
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

/* ---- which, and all of it ---- */

static int is_list(const PeReUiFrame *f) {
    return f->screen == PE_RE_SCREEN_PAUSE || f->screen == PE_RE_SCREEN_HELP || f->screen == PE_RE_SCREEN_MAP ||
           (f->screen == PE_RE_SCREEN_STATUS && f->active_tab);          /* the inventory keeps its panel */
}

static int takes(const PeReUiFrame *f, const PeReSkinArt *art) {
    Art a;
    PeReTexture cover, text;
    int w = 0, h = 0;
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
    int ok = f->doc.on ? draw_file(&c, &a, f, art, now) : f->map.on ? draw_map(&c, &a, f, art, now) : draw_list(&c, &a, f);
    hint(&c, &a, f->hint[0] ? f->hint : pe_re_skin_words(f->skin)->hint);
    ok = ok && pe_re_canvas_show(&c, rgba, w, h);
    pe_re_canvas_close(&c);
    return ok;
}

static const PeReSkinWindow k_window = {.takes = takes, .look = look, .draw = draw};

const PeReSkin pe_re_skin_re2 = {.page = &k_page, .window = &k_window};
