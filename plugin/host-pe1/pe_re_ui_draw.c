/* RE-Play's menus drawn into a picture (pe_re_ui_draw.h). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_ui_draw.h"
#include "pe_re_skin.h"
#include "pe_ui_extra.h"
#include "pe_re_item_rules.h"

/* The frame's look (pe_re_skin.h), each part the game's or the plain skin's */
typedef struct {
    const PeReSkinColours *c;
    const PeReSkinWords *words;
    const PeReSkinPage *page;
    const PeReSkinScreen *screen;
} Look;

static Look look_of(const PeReUiFrame *f) {
    return (Look){pe_re_skin_colours(f->skin), pe_re_skin_words(f->skin), pe_re_skin_page(f->skin), pe_re_skin_screen(f->skin, f->screen)};
}

PeColor pe_re_ui_colour(PeReColour c) { return (PeColor){c.r, c.g, c.b, c.a}; }
#define C(name) pe_re_ui_colour(k->c->name)

static unsigned category_of(const PeReUiRow *r) { return r->category < PE_RE_SKIN_CATEGORIES ? r->category : PE_RE_CAT_MISC; }

void pe_re_ui_panel_frame(PeSurface *s, int w, int h, float rad, PeColor bg, PeColor border) {
    pe_ui_fill_round_rect(s, 0.0f, 0.0f, (float)w, (float)h, rad, border);
    pe_ui_fill_round_rect(s, 2.0f, 2.0f, (float)(w - 4), (float)(h - 4), rad > 2.0f ? rad - 2.0f : 0.0f, bg);
}

/* How many icon cells wide a list's icon column is: 2 when an item in it is drawn two slots wide, 0 when
 * its icons aren't imported (the category tag stands in). `pane` -1: every row. */
static int icon_cells(const PeReUiFrame *f, const PeReUiDraw *d, int pane) {
    int cells = 0;
    for (int i = 0; i < f->row_count && cells < 2; i++) {
        const PeReUiRow *r = &f->rows[i];
        if ((pane >= 0 && r->pane != pane) || !pe_re_pics_get(d->icons, d->store, f->icons, r->icon[0], NULL, NULL)) continue;
        cells = r->icon[1] >= 0 ? 2 : 1;
    }
    return cells;
}

/* The row's icon in its column at x, 40 x 30 a cell; 0 when the item has none. */
static int draw_icon(PeSurface *s, const PeReUiFrame *f, const PeReUiRow *r, const PeReUiDraw *d, float x, float y,
                     float cell_w, float cell_h, int cells) {
    unsigned iw = 0, ih = 0;
    const uint8_t *left = pe_re_pics_get(d->icons, d->store, f->icons, r->icon[0], &iw, &ih);
    if (!left) return 0;
    const int wide = r->icon[1] >= 0;
    if (cells == 2 && !wide) x += cell_w;                 /* beside its name, as a wide one ends */
    pe_ui_draw_image(s, x, y, cell_w, cell_h, left, (int)iw, (int)ih);
    const uint8_t *right = wide ? pe_re_pics_get(d->icons, d->store, f->icons, r->icon[1], &iw, &ih) : NULL;
    if (right) pe_ui_draw_image(s, x + cell_w, y, cell_w, cell_h, right, (int)iw, (int)ih);
    return 1;
}

/* `text` in at most `room`: smaller when it is longer than that (a translation may be), and past that cut short. */
static void draw_fitted(PeSurface *s, float x, float base, float em, const char *text, PeColor c, float room) {
    const float wide = pe_ui_text_width(text, em), least = em * 0.75f;
    char cut[PE_RE_MENU_LABEL_MAX + 160];
    if (room <= 0) return;
    if (wide <= room) { pe_ui_draw_text(s, x, base, em, text, c, PE_ALIGN_LEFT); return; }
    em *= room / wide;
    if (em < least) {
        em = least;
        snprintf(cut, sizeof cut - 3, "%s", text);
        for (size_t n = strlen(cut); n; ) {
            do n--; while (n && ((unsigned char)cut[n] & 0xC0) == 0x80);     /* whole letters */
            while (n && cut[n - 1] == ' ') n--;
            memcpy(cut + n, "...", 4);
            if (pe_ui_text_width(cut, em) <= room) break;
        }
        text = cut;
    }
    pe_ui_draw_text(s, x, base, em, text, c, PE_ALIGN_LEFT);
}

static void draw_row(PeSurface *s, const Look *k, const PeReUiFrame *f, const PeReUiRow *r, const PeReUiDraw *d, int cells,
                     float x, float y, float w, float h, float em, int selected, int pane_active, int show_cat) {
    if (selected) {
        PeColor hi = pane_active ? C(select) : C(select_idle);
        pe_ui_fill_round_rect(s, x, y, w, h, 4.0f, hi);
        if (pane_active)
            pe_ui_fill_rect(s, (int)x, (int)(y + 3.0f), 3, (int)(h - 6.0f), C(accent));
    }
    float tx = x + 10.0f;
    const float base = y + h * 0.5f + em * 0.36f;
    const float cell_h = floorf(h - 2.0f), cell_w = floorf(cell_h * 4.0f / 3.0f);
    if (show_cat && cells && draw_icon(s, f, r, d, floorf(tx), floorf(y + 1.0f), cell_w, cell_h, cells)) {
        tx += cell_w * (float)cells + 8.0f;
    } else if (show_cat && r->item != 0) {
        const float bw = em * 2.45f;
        const float bh = em * 1.30f;
        const float by = y + (h - bh) * 0.5f;
        PeColor cc = C(category[category_of(r)]);
        pe_ui_fill_round_rect(s, tx, by, bw, bh, 3.0f, pe_ui_alpha(cc, 0.22f));
        pe_ui_draw_text(s, tx + bw * 0.5f, by + bh * 0.76f, em * 0.68f, k->words->category[category_of(r)], cc, PE_ALIGN_CENTRE);
        tx += (cells ? fmaxf(bw, cell_w * (float)cells) : bw) + 8.0f;
    }
    PeColor tc = !r->enabled ? C(muted) : (selected ? C(select_text) : C(text));
    const char *badge = r->badge == 1 ? k->words->equipped : r->badge == 2 ? k->words->mixes : NULL;
    draw_fitted(s, tx, base, em, r->label, tc, x + w - 6.0f - tx - (badge ? pe_ui_text_width(badge, em * 0.78f) + 12.0f : 0.0f));

    if (r->badge == 1) {
        pe_ui_draw_text(s, x + w - 10.0f, base, em * 0.78f, k->words->equipped, C(equipped), PE_ALIGN_RIGHT);
    } else if (r->badge == 2) {
        pe_ui_draw_text(s, x + w - 10.0f, base, em * 0.78f, k->words->mixes, C(mixes), PE_ALIGN_RIGHT);
    }
}

enum { BOX_PAD = 16, BOX_GAP = 14, BOX_ROW_LEFT = 6, BOX_ROW_ENDS = 16, BOX_LEAST = 400 };

/* The item box as wide as what is in it, in units of a 540-line window: both columns take the longest row of either, so
 * nothing moves as things go from one to the other. The skin's width is the most; a longer name is drawn smaller. */
static float item_box_width(const Look *k, const PeReUiFrame *f) {
    const PeReSkinScreen *screen = k->screen;
    const float cell = floorf(screen->row_icons - 4.0f) * 4.0f / 3.0f, small = 11.5f;
    float longest = 0, icons = 0;
    char head[48];
    for (int i = 0; i < f->row_count; i++) {
        const PeReUiRow *r = &f->rows[i];
        const char *badge = r->badge == 1 ? k->words->equipped : r->badge == 2 ? k->words->mixes : NULL;
        const float w = pe_ui_text_width(r->label, screen->text) + (badge ? pe_ui_text_width(badge, screen->text * 0.78f) + 12.0f : 0.0f);
        const float lead = r->icon[1] >= 0 ? 2.0f * cell : r->icon[0] >= 0 ? cell : screen->text * 2.45f;
        longest = fmaxf(longest, w), icons = fmaxf(icons, lead);
    }
    float column = (float)(BOX_ROW_LEFT + BOX_ROW_ENDS) + 10.0f + icons + 8.0f + longest + 12.0f;
    snprintf(head, sizeof head, k->words->carried, f->slots_used, f->slots_max);
    column = fmaxf(column, pe_ui_text_width(head, small) + 24.0f);
    snprintf(head, sizeof head, k->words->stored, f->box_used, f->box_max);
    column = fmaxf(column, pe_ui_text_width(head, small) + 24.0f);
    float w = 2.0f * column + (float)(2 * BOX_PAD + BOX_GAP);
    w = fmaxf(w, pe_ui_text_width(f->hint[0] ? f->hint : k->words->hint_box, small * 0.92f) + (float)(2 * BOX_PAD) + 4.0f);
    return fminf(ceilf(fmaxf(w, BOX_LEAST)), screen->w);
}

static void render_item_box(PeSurface *s, const Look *k, const PeReUiFrame *f, int pw, int ph, float sc, const PeReUiDraw *d) {
    const PeColor bg = C(panel), bdr = C(border);
    const PeColor sub_bg = C(column);
    pe_re_ui_panel_frame(s, pw, ph, 10.0f * sc, bg, bdr);

    const float pad = (float)BOX_PAD * sc;
    const float hdr_h = 38.0f * sc;
    const float ftr_h = 46.0f * sc;
    const float em_title = 17.0f * sc;
    const float em_body = k->screen->text * sc;
    const float em_small = 11.5f * sc;

    /* Header */
    pe_ui_draw_text(s, pad, pad + em_title * 0.9f, em_title, f->title[0] ? f->title : k->words->box_title, C(text), PE_ALIGN_LEFT);
    pe_ui_fill_rect(s, (int)pad, (int)(pad + hdr_h - 4.0f * sc), (int)(pw - 2.0f * pad), 1, pe_ui_alpha(bdr, 0.6f));

    /* Two columns: Left = Carried (pane 0), Right = Item Box (pane 1) */
    const float gap = (float)BOX_GAP * sc;
    const float col_w = ((float)pw - 2.0f * pad - gap) * 0.5f;
    const float col_y = pad + hdr_h + 6.0f * sc;
    const float col_h = (float)ph - col_y - ftr_h - pad;

    for (int pane = 0; pane < 2; pane++) {
        const float cx = pad + (float)pane * (col_w + gap);
        const int active = (f->active_pane == pane);
        PeColor pbdr = active ? C(accent) : pe_ui_alpha(bdr, 0.5f);
        pe_ui_fill_round_rect(s, cx, col_y, col_w, col_h, 6.0f * sc, pbdr);
        pe_ui_fill_round_rect(s, cx + 1.5f, col_y + 1.5f, col_w - 3.0f, col_h - 3.0f, 5.0f * sc, sub_bg);

        char hdr[48];
        if (pane == 0) snprintf(hdr, sizeof hdr, k->words->carried, f->slots_used, f->slots_max);
        else snprintf(hdr, sizeof hdr, k->words->stored, f->box_used, f->box_max);
        pe_ui_draw_text(s, cx + 10.0f * sc, col_y + 20.0f * sc, em_small, hdr,
                        active ? C(accent) : C(muted), PE_ALIGN_LEFT);

        /* Collect rows belonging to this pane. */
        int rows[PE_RE_MENU_ROWS_MAX];
        int count = 0, cur_local = -1;
        for (int i = 0; i < f->row_count; i++) {
            if (f->rows[i].pane == (uint8_t)pane) {
                if (i == f->cursor) cur_local = count;
                rows[count++] = i;
            }
        }
        const float list_y = col_y + 28.0f * sc;
        const float list_h = col_h - 34.0f * sc;
        const int cells = icon_cells(f, d, pane);
        const float row_h = (cells ? k->screen->row_icons : k->screen->row) * sc;
        int visible = (int)(list_h / row_h);
        if (visible < 1) visible = 1;

        if (count == 0) {
            pe_ui_draw_text(s, cx + col_w * 0.5f, list_y + list_h * 0.45f, em_small,
                            pane == 0 ? k->words->carried_none : k->words->stored_none, C(muted), PE_ALIGN_CENTRE);
            continue;
        }
        int scroll = 0;
        if (cur_local >= 0 && count > visible) {
            scroll = cur_local - visible / 2;
            if (scroll < 0) scroll = 0;
            if (scroll > count - visible) scroll = count - visible;
        }
        for (int v = 0; v < visible && scroll + v < count; v++) {
            const int idx = rows[scroll + v];
            draw_row(s, k, f, &f->rows[idx], d, cells, cx + (float)BOX_ROW_LEFT * sc, list_y + (float)v * row_h,
                     col_w - (float)BOX_ROW_ENDS * sc, row_h - 2.0f * sc, em_body,
                     idx == f->cursor, active, 1);
        }
        /* Scrollbar thumb when list overflows */
        if (count > visible) {
            const float sb_x = cx + col_w - 7.0f * sc;
            const float sb_h = list_h;
            const float thumb_h = fmaxf(16.0f * sc, sb_h * ((float)visible / (float)count));
            const float thumb_y = list_y + (sb_h - thumb_h) * ((float)scroll / (float)(count - visible));
            pe_ui_fill_rect(s, (int)sb_x, (int)list_y, (int)(3.0f * sc + 1.0f), (int)sb_h, pe_ui_alpha(bdr, 0.25f));
            pe_ui_fill_round_rect(s, sb_x, thumb_y, 3.5f * sc, thumb_h, 2.0f, active ? C(accent) : C(muted));
        }
    }

    /* Footer: description + control hint */
    const float fy = (float)ph - ftr_h - pad * 0.5f;
    if (f->description[0])
        draw_fitted(s, pad, fy + 16.0f * sc, em_small, f->description, C(text), (float)pw - 2.0f * pad);
    draw_fitted(s, pad, fy + 36.0f * sc, em_small * 0.92f, f->hint[0] ? f->hint : k->words->hint_box, C(muted),
                (float)pw - 2.0f * pad);
}

/* The map as large as fits, in the middle, on black as the game has it, and under it where another floor is. */
typedef PeReMapBox Box;

/* The keys' names beside their doors, each where it covers no other name and no mark if there is such a place. */
static void draw_map_keys(PeSurface *s, const Look *k, const PeReUiFrame *f, const PeReMapArt *art, float ox, float oy, float fit, Box in, float sc) {
    const float em = 9.5f * sc, h = 13.0f * sc, side = 8.0f * fit, gap = 2.0f * sc;
    Box used[2 * PE_IMP_EXE_MAP_LOCKS];
    int n = 0;
    for (int i = 0; i < f->map.count && n < PE_IMP_EXE_MAP_LOCKS; i++)
        if (f->map.piece[i].v == 0xF8)                   /* the marks' line of the sheet */
            used[n++] = (Box){ox + (float)(f->map.piece[i].x - art->x0) * fit, oy + (float)(f->map.piece[i].y - art->y0) * fit, side * 0.75f, side * 0.75f};
    for (int key = 0; key < f->map_keys; key++) {
        const float mx = ox + (float)(f->map_key[key].x - art->x0) * fit, my = oy + (float)(f->map_key[key].y - art->y0) * fit;
        Box b = {.w = pe_ui_text_width(f->map_key[key].name, em) + 6.0f * sc, .h = h};
        if (!pe_re_map_name_place(in, used, &n, mx, my, side, gap, &b)) continue;
        pe_ui_fill_round_rect(s, b.x, b.y, b.w, b.h, 2.0f * sc, (PeColor){0.0f, 0.0f, 0.0f, 0.8f});
        pe_ui_draw_text(s, b.x + 3.0f * sc, b.y + h * 0.75f, em, f->map_key[key].name, C(text), PE_ALIGN_LEFT);
    }
}

static void draw_map(PeSurface *s, const Look *k, const PeReUiFrame *f, const PeReMapArt *art, const uint8_t *map, int mw, int mh, float x, float y,
                     float w, float h, float sc) {
    pe_ui_fill_round_rect(s, x, y, w, h, 5.0f * sc, C(backing));
    const float em = 11.5f * sc, whole = h;
    if (f->map.up || f->map.down) h -= 18.0f * sc;       /* a line under the map for the floors */
    const float fit = fminf((w - 16.0f * sc) / (float)mw, (h - 12.0f * sc) / (float)mh);
    const float dw = floorf((float)mw * fit), dh = floorf((float)mh * fit);
    const float ox = floorf(x + (w - dw) * 0.5f), oy = floorf(y + (h - dh) * 0.5f);
    pe_ui_draw_image(s, ox, oy, dw, dh, map, mw, mh);
    draw_map_keys(s, k, f, art, ox, oy, fit, (Box){x, y, w, h}, sc);
    const float line = y + whole - 7.0f * sc;
    if (f->map.up) pe_ui_draw_text(s, x + 10.0f * sc, line, em, k->words->floor_up, C(accent), PE_ALIGN_LEFT);
    if (f->map.down) pe_ui_draw_text(s, x + w - 10.0f * sc, line, em, k->words->floor_down, C(accent), PE_ALIGN_RIGHT);
}

/* The next line of `*text` at most `room` wide, into out: up to a \n or the last space that fits, or as much of a
 * longer word as does. `*text` moves past it. Its width. */
static float wrap_line(const char **text, char *out, size_t size, float em, float room) {
    const char *t = *text;
    size_t fits = 0, next = 0;
    for (size_t n = 0; t[n] && t[n] != '\n';) {
        const size_t word = n + strcspn(t + n, " \n");
        if (word >= size) break;
        memcpy(out, t, word);
        out[word] = 0;
        if (pe_ui_text_width(out, em) > room) break;
        fits = word, next = n = word + strspn(t + word, " ");
    }
    if (!fits && t[0] && t[0] != '\n' && t[0] != ' ') {      /* a word wider than the line: whole letters of it, at least one */
        for (size_t n = 0; t[n] && t[n] != ' ' && t[n] != '\n';) {
            size_t letter = n + 1;
            while (((unsigned char)t[letter] & 0xC0) == 0x80) letter++;
            if (letter >= size) break;
            memcpy(out, t, letter);
            out[letter] = 0;
            if (fits && pe_ui_text_width(out, em) > room) break;
            fits = n = letter;
        }
        next = fits;
    }
    if (!next && t[0] && t[0] != '\n') next = 1;             /* always on */
    out[fits] = 0;
    *text = t + next + (t[next] == '\n');
    return pe_ui_text_width(out, em);
}

/* A page written by a story pack, w x h: as large as a page of the game's own, or smaller until all of it fits. */
static void draw_words(PeSurface *s, const Look *k, const char *words, float x, float y, float w, float h, float unit) {
    enum { LARGEST = 22, SMALLEST = 8 };                    /* halves of a unit */
    char line[PE_RE_DOC_WORDS];
    float em = 0;
    for (int size = LARGEST; size >= SMALLEST; size--) {
        em = 0.5f * (float)size * unit;
        int lines = 0;
        for (const char *t = words; *t; lines++) wrap_line(&t, line, sizeof line, em, w);
        if ((float)lines * em * 1.35f <= h) break;
    }
    float down = y + em;
    for (const char *t = words; *t && down < y + h; down += em * 1.35f) {
        wrap_line(&t, line, sizeof line, em, w);
        pe_ui_draw_text(s, x + unit, down + unit, em, line, (PeColor){0.0f, 0.0f, 0.0f, 0.9f}, PE_ALIGN_LEFT);
        pe_ui_draw_text(s, x, down, em, line, C(text), PE_ALIGN_LEFT);
    }
}

/* An open file as the skin's page lays it out: the page's text over the cover, which is the part of its picture below the text's height. The text's own shadow keeps it
 * readable. 0 when its pictures aren't there. */
static int draw_document(PeSurface *s, const Look *k, const PeReUiFrame *f, const PeReUiDraw *d, float x, float y, float w, float h, float sc) {
    const float wide = (float)k->page->wide, tall = (float)k->page->tall;
    unsigned tw = 0, th = 0, cw = 0, ch = 0;
    if (!d->docs) return 0;
    /* a written page still measures the first page's picture: the cover starts below that height */
    const int first = f->doc.written ? f->doc.cover + 1 : f->doc.text;
    pe_re_pics_keep(d->docs, f->doc.cover, first);
    const uint8_t *text = pe_re_pics_get(d->docs, d->store, f->doc.asset, first, &tw, &th);
    if (!text && !f->doc.written) return 0;
    const uint8_t *cover = pe_re_pics_get(d->docs, d->store, f->doc.asset, f->doc.cover, &cw, &ch);
    pe_ui_fill_round_rect(s, x, y, w, h, 5.0f * sc, C(backing));
    const float fit = fminf((w - 16.0f * sc) / wide, (h - 12.0f * sc) / tall);
    const float ox = floorf(x + (w - wide * fit) * 0.5f), oy = floorf(y + (h - tall * fit) * 0.5f);
    if (cover && text && ch > th) {
        const float cscale = cw > 0 && (float)cw > wide ? wide / (float)cw : 1.0f;
        const float ch_vis = (float)(ch - th) * cscale;
        pe_ui_draw_image(s, ox + (float)k->page->cover_x * fit, oy + (float)k->page->cover_y * fit,
                         (float)cw * cscale * fit, ch_vis * fit, cover + 4 * (size_t)cw * th, (int)cw, (int)(ch - th));
    }
    if (f->doc.written) {
        pe_ui_fill_rect(s, (int)ox, (int)oy, (int)(wide * fit), (int)(tall * fit), (PeColor){0.0f, 0.0f, 0.0f, 0.35f});
        draw_words(s, k, f->doc.words, ox + 6.0f * fit, oy + 4.0f * fit, (wide - 12) * fit, (tall - 8) * fit, fit);
    } else {
        const float tscale = tw > 0 && (float)tw > wide ? wide / (float)tw : 1.0f;
        pe_ui_draw_image(s, ox, oy, (float)tw * tscale * fit, (float)th * tscale * fit, text, (int)tw, (int)th);
    }
    return 1;
}

static void render_single_pane(PeSurface *s, const Look *k, const PeReUiFrame *f, int pw, int ph, float sc, const PeReUiDraw *d) {
    const PeColor bg = C(panel), bdr = C(border);
    pe_re_ui_panel_frame(s, pw, ph, 10.0f * sc, bg, bdr);

    const float pad = 16.0f * sc;
    const float hdr_h = 38.0f * sc;
    const float ftr_h = 46.0f * sc;
    const float em_title = 17.0f * sc;
    const float em_body = k->screen->text * sc;
    const float em_small = 11.5f * sc;

    pe_ui_draw_text(s, pad, pad + em_title * 0.9f, em_title, f->title[0] ? f->title : k->words->title, C(text), PE_ALIGN_LEFT);

    /* Right header info: pocket slots + life on Status screen */
    char meta[96] = "";
    if (f->screen == PE_RE_SCREEN_STATUS) {
        if (d->life_max > 0)
            snprintf(meta, sizeof meta, k->words->slots_life,
                     d->life, d->life_max,
                     f->slots_used, f->slots_max);
        else
            snprintf(meta, sizeof meta, k->words->slots, f->slots_used, f->slots_max);
    } else if (f->screen == PE_RE_SCREEN_KEY_PICKER) {
        snprintf(meta, sizeof meta, k->words->slots, f->slots_used, f->slots_max);
    }
    if (meta[0])
        pe_ui_draw_text(s, (float)pw - pad, pad + em_title * 0.85f, em_small, meta, C(muted), PE_ALIGN_RIGHT);

    pe_ui_fill_rect(s, (int)pad, (int)(pad + hdr_h - 4.0f * sc), (int)(pw - 2.0f * pad), 1, pe_ui_alpha(bdr, 0.6f));

    float list_y = pad + hdr_h + 6.0f * sc;
    /* Phase F: Tab bar on Status screen (Inventory | Map | Files | System). */
    if (f->screen == PE_RE_SCREEN_STATUS) {
        const float tab_h = 24.0f * sc;
        const int tabs = 4 - f->first_tab;
        const float tab_w = ((float)pw - 2.0f * pad - 4.0f * (float)(tabs - 1) * sc) / (float)tabs;
        for (int t = f->first_tab; t < 4; t++) {
            const float tx = pad + (float)(t - f->first_tab) * (tab_w + 4.0f * sc);
            const int active = ((f->active_tab & 3) == t);
            pe_ui_fill_round_rect(s, tx, list_y, tab_w, tab_h, 4.0f * sc,
                                  active ? pe_ui_alpha(C(accent), 0.30f) : C(tab));
            pe_ui_draw_text(s, tx + tab_w * 0.5f, list_y + tab_h * 0.70f, em_small, k->words->tab[t],
                            active ? C(accent) : C(muted), PE_ALIGN_CENTRE);
        }
        list_y += tab_h + 8.0f * sc;
    }
    const float list_h = (float)ph - list_y - ftr_h - pad;
    const int show_cat = (f->screen == PE_RE_SCREEN_STATUS || f->screen == PE_RE_SCREEN_COMBINE ||
                          f->screen == PE_RE_SCREEN_KEY_PICKER || f->screen == PE_RE_SCREEN_BATTLE_RECOVERY);
    const int cells = show_cat ? icon_cells(f, d, -1) : 0;
    const float row_h = (cells ? k->screen->row_icons : k->screen->row) * sc;
    int visible = (int)(list_h / row_h);
    if (visible < 1) visible = 1;

    int scroll = 0;
    if (f->row_count > visible) {
        scroll = f->cursor - visible / 2;
        if (scroll < 0) scroll = 0;
        if (scroll > f->row_count - visible) scroll = f->row_count - visible;
    }
    int mw = 0, mh = 0;
    const uint8_t *map = f->map.on && d->map ? pe_re_map_art(d->map, d->store, &f->map, &mw, &mh) : NULL;
    if (map) draw_map(s, k, f, d->map, map, mw, mh, pad, list_y, (float)pw - 2.0f * pad, list_h, sc);
    const int doc = f->doc.on && draw_document(s, k, f, d, pad, list_y, (float)pw - 2.0f * pad, list_h, sc);
    for (int v = 0; !map && !doc && v < visible && scroll + v < f->row_count; v++) {
        const int idx = scroll + v;
        draw_row(s, k, f, &f->rows[idx], d, cells, pad, list_y + (float)v * row_h,
                 (float)pw - 2.0f * pad - (f->row_count > visible ? 10.0f * sc : 0.0f),
                 row_h - 3.0f * sc, em_body, idx == f->cursor, 1, show_cat);
    }

    if (!map && f->row_count > visible) {
        const float sb_x = (float)pw - pad - 5.0f * sc;
        const float thumb_h = fmaxf(16.0f * sc, list_h * ((float)visible / (float)f->row_count));
        const float thumb_y = list_y + (list_h - thumb_h) * ((float)scroll / (float)(f->row_count - visible));
        pe_ui_fill_rect(s, (int)sb_x, (int)list_y, (int)(3.0f * sc + 1.0f), (int)list_h, pe_ui_alpha(bdr, 0.25f));
        pe_ui_fill_round_rect(s, sb_x, thumb_y, 3.5f * sc, thumb_h, 2.0f, C(accent));
    }

    const float fy = (float)ph - ftr_h - pad * 0.5f;
    pe_ui_fill_rect(s, (int)pad, (int)(fy - 4.0f * sc), (int)(pw - 2.0f * pad), 1, pe_ui_alpha(bdr, 0.4f));
    if (f->description[0])
        pe_ui_draw_text(s, pad, fy + 16.0f * sc, em_small, f->description, C(text), PE_ALIGN_LEFT);
    pe_ui_draw_text(s, pad, fy + 36.0f * sc, em_small * 0.92f,
                    f->hint[0] ? f->hint : k->words->hint,
                    C(muted), PE_ALIGN_LEFT);
}

/* A question's sizes, in canvas units */
enum { ASK_PAD = 18, ASK_TEXT = 16, ASK_LINE = 22, ASK_GAP = 12, ASK_HINT = 30, ASK_LINES = 8 };

static int question_lines(const char *text, float em, float room) {
    char line[PE_RE_QUESTION_MAX];
    int n = 0;
    for (; *text && n < ASK_LINES; n++) wrap_line(&text, line, sizeof line, em, room);
    return n;
}

static int answer_lines(const PeReUiFrame *f) {
    const int across = f->columns > 1 ? f->columns : 1;
    return (f->row_count + across - 1) / across;
}

/* The question, all of it, and under it every answer: a list, or a grid when the frame has columns. */
static void render_choice(PeSurface *s, const Look *k, const PeReUiFrame *f, int pw, int ph, float sc, const PeReUiDraw *d) {
    pe_re_ui_panel_frame(s, pw, ph, 10.0f * sc, C(panel), C(border));
    const float pad = ASK_PAD * sc, em = ASK_TEXT * sc, room = (float)pw - 2.0f * pad;
    char line[PE_RE_QUESTION_MAX];
    float y = pad;
    const char *text = f->question;
    for (int n = 0; *text && n < ASK_LINES; n++, y += ASK_LINE * sc) {
        wrap_line(&text, line, sizeof line, em, room);
        pe_ui_draw_text(s, pad, y + em, em, line, C(text), PE_ALIGN_LEFT);
    }
    if (f->question[0]) {
        pe_ui_fill_rect(s, (int)pad, (int)(y + ASK_GAP * 0.4f * sc), (int)room, 1, pe_ui_alpha(C(border), 0.6f));
        y += ASK_GAP * sc;
    }
    const float bottom = (float)ph - ASK_HINT * sc, row_h = k->screen->row * sc, size = k->screen->text * sc;
    const int across = f->columns > 1 ? f->columns : 1, lines = answer_lines(f);
    int visible = (int)((bottom - y + 1.0f) / row_h);      /* the panel's height was rounded down to a pixel */
    if (visible < 1) visible = 1;
    int first = lines > visible ? f->cursor / across - visible / 2 : 0;
    if (first > lines - visible) first = lines - visible;
    if (first < 0) first = 0;
    const float bar = lines > visible ? 10.0f * sc : 0.0f, cell = (room - bar) / (float)across;
    for (int i = first * across; i < f->row_count && i < (first + visible) * across; i++) {
        const float x = pad + (float)(i % across) * cell, top = y + (float)(i / across - first) * row_h;
        if (across == 1) {
            draw_row(s, k, f, &f->rows[i], d, 0, x, top, cell, row_h - 3.0f * sc, size, i == f->cursor, 1, 0);
            continue;
        }
        const float w = cell - 3.0f * sc, h = row_h - 3.0f * sc;
        pe_ui_fill_round_rect(s, x, top, w, h, 4.0f, i == f->cursor ? C(select) : C(tab));
        pe_ui_draw_text(s, x + w * 0.5f, top + h * 0.5f + size * 0.36f, size, f->rows[i].label,
                        i == f->cursor ? C(select_text) : C(text), PE_ALIGN_CENTRE);
    }
    if (bar > 0) {
        const float all = (float)visible * row_h, thumb = fmaxf(16.0f * sc, all * (float)visible / (float)lines);
        const float x = (float)pw - pad - 5.0f * sc;
        pe_ui_fill_rect(s, (int)x, (int)y, (int)(3.0f * sc + 1.0f), (int)all, pe_ui_alpha(C(border), 0.25f));
        pe_ui_fill_round_rect(s, x, y + (all - thumb) * (float)first / (float)(lines - visible), 3.5f * sc, thumb, 2.0f, C(accent));
    }
    pe_ui_draw_text(s, pad, (float)ph - 12.0f * sc, 10.6f * sc, k->words->hint_choice, C(muted), PE_ALIGN_LEFT);
}

void pe_re_ui_canvas(const PeReUiFrame *f, float *w, float *h) {
    const PeReSkinScreen *screen = pe_re_skin_screen(f->skin, f->screen);
    *w = screen->w, *h = screen->h;
    if (f->screen == PE_RE_SCREEN_ITEM_BOX && pe_ui_font_ready()) {
        const Look look = look_of(f);
        *w = item_box_width(&look, f);
    }
    if (f->screen != PE_RE_SCREEN_CHOICE) return;
    const int asked = question_lines(f->question, ASK_TEXT, screen->w - 2 * ASK_PAD - 4);   /* a little less room: rounding */
    const float tall = (float)(ASK_PAD + asked * ASK_LINE + (asked ? ASK_GAP : 0) + ASK_HINT) + (float)answer_lines(f) * screen->row;
    if (tall < *h) *h = tall;
}

static PeReSkinArt art_of(const PeReUiDraw *d) { return (PeReSkinArt){d->store, d->docs, d->map, d->sheets, d->icons}; }

int pe_re_ui_window(const PeReUiFrame *f, const PeReUiDraw *d) {
    const PeReSkinArt art = art_of(d);
    return f->skin && f->skin->window && d->sheets && f->skin->window->takes(f, &art);
}

unsigned pe_re_ui_look(const PeReUiFrame *f, unsigned beat) {
    return f->skin && f->skin->window ? f->skin->window->look(f, beat) : 0;
}

int pe_re_ui_draw_window(PeSurface *s, const PeReUiFrame *f, int w, int h, unsigned look, const PeReUiDraw *d) {
    const PeReSkinArt art = art_of(d);
    return f->skin->window->draw(f, &art, look, s->pixels, w, h);
}

void pe_re_ui_draw(PeSurface *s, const PeReUiFrame *f, int pw, int ph, float sc, const PeReUiDraw *d) {
    const Look look = look_of(f);
    if (f->screen == PE_RE_SCREEN_CHOICE) render_choice(s, &look, f, pw, ph, sc, d);
    else if (f->screen == PE_RE_SCREEN_ITEM_BOX) render_item_box(s, &look, f, pw, ph, sc, d);
    else render_single_pane(s, &look, f, pw, ph, sc, d);
}

int pe_re_ui_draw_caption(PeSurface *s, const char *text, int win_w, float sc) {
    const Look plain = {.c = pe_re_skin_colours(NULL)}, *k = &plain;
    enum { LINES = 3 };
    char line[LINES][200];
    int lines = 0;
    const float em = 20.0f * sc, room = (float)win_w * 0.8f;
    float widest = 0;
    if (!text || !*text || !pe_ui_font_ready()) return 0;
    while (*text && lines < LINES) {
        const float w = wrap_line(&text, line[lines++], sizeof line[0], em, room);
        if (w > widest) widest = w;
    }
    int w = (int)(widest + 36.0f * sc), h = (int)((float)lines * em * 1.3f + 16.0f * sc);
    if (w > win_w) w = win_w;
    if (!pe_ui_surface_begin(s, w, h)) return 0;
    pe_ui_fill_round_rect(s, 0, 0, (float)w, (float)h, 6.0f * sc, C(caption));
    for (int i = 0; i < lines; i++)
        pe_ui_draw_text(s, (float)w * 0.5f, 8.0f * sc + em * (1.3f * (float)i + 1.0f), em, line[i], C(text), PE_ALIGN_CENTRE);
    pe_ui_surface_finish(s);
    return 1;
}

int pe_re_ui_draw_pick(PeSurface *s, const PeRePickView *v, const PeReSkin *skin, int win_w, int win_h) {
    const Look look = {.c = pe_re_skin_colours(skin)}, *k = &look;
    const PeReSkinWords *words = pe_re_skin_words(skin);
    if (!v || v->count <= 0 || v->count > PE_RE_ENEMIES_MAX || win_w < 160 || win_h < 120 || !pe_ui_font_ready()) return 0;
    const float tall = (float)win_h / 540.0f, across = (float)win_w / 720.0f, sc = tall < across ? tall : across;
    const float pad = 14.0f * sc, gap = 7.0f * sc, em = 17.0f * sc, small = 13.0f * sc, box = 13.0f * sc, card_h = 44.0f * sc;
    const float arrow = 20.0f * sc, most = (float)win_w * 0.94f - 2.0f * pad;
    char title[64], go[64];
    snprintf(title, sizeof title, v->adding ? words->add_title : words->pick_title, v->chosen, v->count);
    if (v->full) snprintf(go, sizeof go, v->adding ? words->add_full : words->pick_full, v->most);
    else snprintf(go, sizeof go, "%s", v->chosen ? v->adding ? words->add_go : words->pick_go : words->pick_back);

    float card = 96.0f * sc;                                          /* as wide as the longest name */
    for (int i = 0; i < v->count; i++) {
        const float w = pe_ui_text_width(v->card[i].name, em) + box + 30.0f * sc;
        if (w > card) card = w;
    }
    int shown = v->count, first = 0;
    const float even = (most + gap) / (float)shown - gap;                /* a little narrower, if that lets them all in */
    if (card > even && card * 0.75f <= even) card = even;
    if ((float)shown * (card + gap) - gap > most + 1.0f) {
        shown = (int)((most - 2.0f * arrow + gap) / (card + gap));
        if (shown < 1) shown = 1, card = most - 2.0f * arrow;
        first = v->at - shown / 2;
        if (first > v->count - shown) first = v->count - shown;
        if (first < 0) first = 0;
    }
    const float side = shown < v->count ? arrow : 0.0f, cards = (float)shown * (card + gap) - gap;
    float inner = cards + 2.0f * side;
    const float top_w = pe_ui_text_width(title, em) + 30.0f * sc + pe_ui_text_width(go, em), hint_w = pe_ui_text_width(words->pick_hint, small);
    if (top_w > inner) inner = top_w;
    if (hint_w > inner) inner = hint_w;
    if (inner > most) inner = most;
    const int w = (int)(inner + 2.0f * pad), h = (int)(114.0f * sc);
    if (!pe_ui_surface_begin(s, w, h)) return 0;
    pe_re_ui_panel_frame(s, w, h, 8.0f * sc, C(prompt), C(border));
    const float half = inner * 0.5f, line = 25.0f * sc;
    draw_fitted(s, pad, line, em, title, C(text), half);
    const float go_w = pe_ui_text_width(go, em), go_em = go_w > half ? em * half / go_w : em;
    pe_ui_draw_text(s, (float)w - pad, line, go_em, go, v->chosen && !v->full ? C(equipped) : C(accent), PE_ALIGN_RIGHT);

    const float y = 36.0f * sc, thick = 2.0f * sc, x0 = ((float)w - cards) * 0.5f;
    for (int i = 0; i < shown; i++) {
        const PeRePickCard *c = &v->card[first + i];
        const int here = first + i == v->at;
        const float x = x0 + (float)i * (card + gap), bx = x + 10.0f * sc, by = y + (card_h - box) * 0.5f;
        if (here) pe_ui_fill_round_rect(s, x - thick, y - thick, card + 2.0f * thick, card_h + 2.0f * thick, 6.0f * sc, C(equipped));
        PeColor back = C(column);
        back.a = 1.0f;
        pe_ui_fill_round_rect(s, x, y, card, card_h, 5.0f * sc, C(border));
        if (!c->on) pe_ui_fill_round_rect(s, x + sc, y + sc, card - 2.0f * sc, card_h - 2.0f * sc, 4.0f * sc, back);
        if (c->on) pe_ui_fill_round_rect(s, x, y, card, card_h, 5.0f * sc, C(select));
        pe_ui_fill_round_rect(s, bx, by, box, box, 2.0f * sc, c->on ? C(select_text) : C(muted));
        if (!c->on) pe_ui_fill_round_rect(s, bx + thick, by + thick, box - 2.0f * thick, box - 2.0f * thick, sc, back);
        else pe_ui_fill_round_rect(s, bx + 1.5f * thick, by + 1.5f * thick, box - 3.0f * thick, box - 3.0f * thick, sc, C(accent));
        const float tx = bx + box + 8.0f * sc, room = x + card - 6.0f * sc - tx;
        draw_fitted(s, tx, y + (c->nearest ? 20.0f : 28.0f) * sc, em, c->name, c->on ? C(select_text) : C(muted), room);
        if (c->nearest) draw_fitted(s, tx, y + 36.0f * sc, small, words->pick_nearest, c->on ? C(text) : C(muted), room);
    }
    const float mid = y + card_h * 0.5f + em * 0.35f;
    if (first > 0) pe_ui_draw_text(s, x0 - arrow * 0.6f, mid, em, "<", C(text), PE_ALIGN_CENTRE);
    if (first + shown < v->count) pe_ui_draw_text(s, x0 + cards + arrow * 0.6f, mid, em, ">", C(text), PE_ALIGN_CENTRE);
    draw_fitted(s, pad + (hint_w < inner ? (inner - hint_w) * 0.5f : 0.0f), (float)h - 13.0f * sc, small, words->pick_hint, C(muted), inner);
    pe_ui_surface_finish(s);
    return 1;
}

/* PE's bag screen in 320ths of its width and 240ths of its height, always 4:3 in the middle of the window: the list
 * and its totals end at 194, the row of pages at 26, and her health starts at 221. */
#define NOTE_LEFT   29.0f
#define NOTE_RIGHT  217.0f
#define NOTE_TOP    197.0f
#define NOTE_HEIGHT 34.0f

/* `count` things, each a cell wide or two, with a sign between them, then the words */
static int draw_note(PeSurface *s, const PeRePic (*pics)[2], int count, const char *text, int win_w, int win_h,
                     int *out_h, int *up) {
    static const char *const k_sign[] = {"+", "="};
    const Look plain = {.c = pe_re_skin_colours(NULL)}, *k = &plain;
    const float view_w = (float)win_w * 3.0f < (float)win_h * 4.0f ? (float)win_w : (float)win_h * 4.0f / 3.0f;
    const float u = view_w / 320.0f, view_x = ((float)win_w - view_w) * 0.5f, view_y = ((float)win_h - 240.0f * u) * 0.5f;
    if (!text || win_w < 160 || win_h < 120 || !pe_ui_font_ready()) return 0;
    int cells = 0;
    for (int i = 0; i < count; i++) {
        if (!pics[i][0].rgba) return 0;
        cells += pics[i][1].rgba ? 2 : 1;
    }
    const float pad = 4.0f * u, most = (NOTE_RIGHT - NOTE_LEFT) * u, sign = 11.0f * u, signs = sign * (float)(count - 1);
    float cell_h = (NOTE_HEIGHT - 8.0f) * u, cell_w = cell_h * 4.0f / 3.0f;
    if (cell_w * (float)cells + signs > most - 2.0f * pad) {              /* a part and two long guns: all a little smaller */
        cell_w = (most - 2.0f * pad - signs) / (float)cells;
        cell_h = cell_w * 0.75f;
    }
    const float icons = cell_w * (float)cells + signs;
    const float gap = text[0] ? 6.0f * u : 0.0f, room = most - 2.0f * pad - icons - gap;
    float em = 10.0f * u, wide = text[0] ? pe_ui_text_width(text, em) : 0.0f;
    if (wide > room) em *= room / wide, wide = room;
    const float x0 = view_x + NOTE_LEFT * u, pw = 2.0f * pad + icons + gap + wide, ph = NOTE_HEIGHT * u;
    /* centred, the picture reaches as far on each side as the panel's farther edge */
    const float mid = (float)win_w * 0.5f, reach = mid - x0 > x0 + pw - mid ? mid - x0 : x0 + pw - mid;
    int w = 2 * (int)ceilf(reach);
    if (w > win_w) w = win_w;
    const int h = (int)ph;
    if (!pe_ui_surface_begin(s, w, h)) return 0;
    const float x = x0 - ((float)win_w - (float)w) * 0.5f, line = u * 0.6f, rad = 3.0f * u;
    pe_ui_fill_round_rect(s, x, 0, pw, (float)h, rad, pe_ui_alpha(C(accent), 0.85f));
    pe_ui_fill_round_rect(s, x + line, line, pw - 2.0f * line, (float)h - 2.0f * line, rad - line, C(prompt));
    float at = x + pad;
    const float y = (ph - cell_h) * 0.5f, big = 13.0f * u;
    for (int i = 0; i < count; i++) {
        if (i) pe_ui_draw_text(s, at + sign * 0.5f, (float)h * 0.5f + big * 0.35f, big, k_sign[i - 1], C(text), PE_ALIGN_CENTRE), at += sign;
        for (int half = 0; half < 2; half++) {
            const PeRePic *p = &pics[i][half];
            if (p->rgba) pe_ui_draw_image(s, at, y, cell_w, cell_h, p->rgba, (int)p->w, (int)p->h), at += cell_w;
        }
    }
    if (text[0]) pe_ui_draw_text(s, at + gap, (float)h * 0.5f + em * 0.35f, em, text, C(text), PE_ALIGN_LEFT);
    pe_ui_surface_finish(s);
    *out_h = h;
    *up = win_h - (int)(view_y + NOTE_TOP * u) - h;
    return 1;
}

int pe_re_ui_draw_item_note(PeSurface *s, const PeRePic *left, const PeRePic *right, const char *text, int win_w, int win_h,
                            int *out_h, int *up) {
    PeRePic pics[1][2] = {{{0}}};
    if (left) pics[0][0] = *left;
    if (right) pics[0][1] = *right;
    return draw_note(s, (const PeRePic (*)[2])pics, 1, text, win_w, win_h, out_h, up);
}

int pe_re_ui_draw_recipe_note(PeSurface *s, const PeRePic pics[3][2], int win_w, int win_h, int *out_h, int *up) {
    return draw_note(s, pics, 3, "", win_w, win_h, out_h, up);
}
