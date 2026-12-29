/* Battle recovery in PE's look (pe_re_recovery_pe1.h). Packets are linked as PE links them, each in front of the
 * ones before it, so what is written first is drawn last. */
#include <stdio.h>
#include <string.h>

#include <psyz/video.h>

#include "pe_re_recovery_pe1.h"
#include "pe_re_menu.h"

#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_host.h"
#include "pe1/battle.h"
#include "pe1/battle_runtime.h"
#include "pe1/game_state.h"
#include "pe1/psyq_gpu.h"
#include "pe1/render_packets.h"
#include "pe1/render_prim.h"

/* PE's widgets: the help bar is 300 x 20 at x 8, a list 252 wide at x 28 right under it, 2 pixels inside its
 * border and 16 a row, 8 rows at most. Both keep PE's places from each other, below the HP bars, which stay up. */
enum {
    BAR_X = 8, BAR_Y = 54, BAR_W = 300, BAR_H = 20,
    LIST_X = 28, LIST_Y = BAR_Y + BAR_H, LIST_W = 252, INSET = 2, ROW_W = LIST_W - 2 * INSET, ROW_H = 16, ROWS = 8
};
enum { PLAIN = 0x808080, DIMMED = 0x404040, EDGE = 0x404040 };
enum { FONT_X = 320, FONT_CELL = 12, FONT_ACROSS = 21, FONT_CLUT = 0x89C, FONT_PAGE = 5 };   /* 4-bit, at (320, 0) */
enum { ART_PAGE = 7, ART_CLUT = 0x391C, ARROW_CLUT = 0x395D, ARROW_UP_U = 192, ARROW_DOWN_U = 184, ARROW_V = 164, ARROW_W = 8, ARROW_H = 5 };

/* The fight's phase while the menu is up: none of PE's (0 the fight running, 1 its item menu, on to 12), so
 * Battle_Update steps nothing. Flag 4 is what PE's menus set to hold the actors still. */
enum { HELD_PHASE = 0x52, ACTORS_HELD = 4 };

static const char k_letters[] = "0123456789+-\1\1% ABCDEFGHIJKLMNOPQRSTUVWXYZ&!?\"'.abcdefghijklmnopqrstuvwxyz:,/";
enum { LETTERS = sizeof k_letters - 1, FONT_ROWS = (LETTERS + FONT_ACROSS - 1) / FONT_ACROSS };

static struct { unsigned char first, width; } s_letter[LETTERS];
static PeReUiFrame s_frame;
static int s_up;
static union { uintptr_t align; unsigned char bytes[96 * 1024]; } s_packets[2];
static size_t s_used;
static int s_slot;
static RenderNativeTag *s_list;

/* A letter's columns, from the font itself: the ink, except that a digit and the space take 6 from the first. */
static int read_letters(void) {
    static uint16_t cells[FONT_ROWS * FONT_CELL][64];
    RECT r = {FONT_X, 0, 64, FONT_ROWS * FONT_CELL};
    int inked = 0;
    DrawSync(0);
    if (StoreImage(&r, (void *)cells) < 0) return 0;
    DrawSync(0);
    for (int i = 0; i < LETTERS; i++) {
        unsigned ink = 0;
        for (int y = 0; y < FONT_CELL; y++)
            for (int x = 0; x < FONT_CELL; x++) {
                const int px = i % FONT_ACROSS * FONT_CELL + x;
                if (cells[i / FONT_ACROSS * FONT_CELL + y][px / 4] >> 4 * (px % 4) & 15) ink |= 1u << x;
            }
        int first = 0, last = FONT_CELL - 1;
        while (ink && !(ink >> first & 1)) first++;
        while (ink && !(ink >> last & 1)) last--;
        inked += ink != 0;
        const int fixed = i < 10 || k_letters[i] == ' ';
        s_letter[i].first = (unsigned char)(fixed ? 0 : first), s_letter[i].width = (unsigned char)(fixed ? 6 : ink ? last - first + 1 : 0);
    }
    return inked > LETTERS / 2;
}

static void *packet(size_t size, unsigned length) {
    if (s_used + size > sizeof s_packets[0].bytes) return NULL;
    RenderNativeTag *p = (RenderNativeTag *)(s_packets[s_slot].bytes + s_used);
    s_used += (size + sizeof(uintptr_t) - 1) / sizeof(uintptr_t) * sizeof(uintptr_t);
    memset(p, 0, size);
    p->length = length;
    p->address = s_list->address;
    s_list->address = (uintptr_t)p;
    return p;
}

static void draw_page(int page) {
    RenderDrawModePacket *p = packet(sizeof *p, 1);
    if (p) p->command = 0xE1000000u | (unsigned)page;
}

static void texture_window(unsigned bits) {
    GpuCmdPacket *p = packet(sizeof *p, 2);
    if (p) p->field4 = 0xE2000000u | bits;
}

static void triangle(u32 colour, int x0, int y0, int x1, int y1, int x2, int y2) {
    RenderColorTrianglePacket *p = packet(sizeof *p, 4);
    if (!p) return;
    p->color.word = 0x22000000u | colour;
    p->x0 = (u16)x0, p->y0 = (u16)y0, p->x1 = (u16)x1, p->y1 = (u16)y1, p->x2 = (u16)x2, p->y2 = (u16)y2;
}

/* A border's side from a to b, 2 wide towards `in`, its ends mitred. The upright ones have half the colour. */
static void side(int ax, int ay, int bx, int by, int in) {
    const int level = ay == by;
    const int fax = ax + (level ? 2 : in), fay = ay + (level ? in : 2), fbx = bx + (level ? -2 : in), fby = by + (level ? in : -2);
    const u32 colour = level ? EDGE : EDGE >> 1 & 0x7F7F7F;
    triangle(colour, ax, ay, bx, by, fax, fay);
    triangle(colour, fbx, fby, fax, fay, bx, by);
}

/* PE's bevel: the top and left lightened, the right and bottom darkened. */
static void bevel(int x, int y, int w, int h) {
    side(x, y, x + w, y, 2);
    side(x, y, x, y + h, 2);
    draw_page(1 << 5);
    side(x + w, y, x + w, y + h, -2);
    side(x, y + h, x + w, y + h, -2);
    draw_page(2 << 5);
}

static void picture(int x, int y, int u, int v, int w, int h, int clut) {
    RenderSpritePacket *p = packet(sizeof *p, 4);
    if (!p) return;
    p->color.word = 0x64000000u | PLAIN;
    p->x = (u16)x, p->y = (u16)y, p->u = (u8)u, p->v = (u8)v, p->clut = (u16)clut, p->width = (u16)w, p->height = (u16)h;
}

/* One letter's number, or -1 for one the menus' font lacks. */
static int letter_of(char c) {
    const char *at = c && c != '\1' ? strchr(k_letters, c) : NULL;
    return at ? (int)(at - k_letters) : -1;
}

static int gap(int letter) { return letter < 10 || k_letters[letter] == ' ' ? 2 : 1; }

static int text_width(const char *text) {
    int w = 0;
    for (; *text; text++) {
        const int i = letter_of(*text);
        if (i >= 0) w += s_letter[i].width + gap(i);
    }
    return w;
}

/* Text at the pen, no further than `end`. */
static void draw_text(int x, int y, int end, const char *text, u32 colour) {
    for (; *text; text++) {
        const int i = letter_of(*text);
        if (i < 0) continue;
        const int w = s_letter[i].width, left = x + gap(i) / 2;
        if (left + w > end) return;
        x += w + gap(i);
        if (k_letters[i] == ' ') continue;
        RenderTexturedQuad *p = packet(sizeof *p, 9);
        if (!p) return;
        p->color.word = 0x2C000000u | colour;
        p->x0 = p->x2 = (u16)left, p->x1 = p->x3 = (u16)(left + w);
        p->y0 = p->y1 = (u16)(y + 1), p->y2 = p->y3 = (u16)(y + 1 + FONT_CELL);
        p->u0 = p->u2 = (u8)(i % FONT_ACROSS * FONT_CELL + s_letter[i].first), p->u1 = p->u3 = (u8)(p->u0 + w);
        p->v0 = p->v1 = (u8)(i / FONT_ACROSS * FONT_CELL), p->v2 = p->v3 = (u8)(p->v0 + FONT_CELL);
        p->clut = FONT_CLUT, p->tpage = FONT_PAGE;
    }
}

/* The chosen row: its border, and a light in it that swells and fades over 64 blanks. */
static void cursor(int x, int y) {
    bevel(x, y, ROW_W, ROW_H);
    const int at = Psyz_VideoVSync(-1), glow = at & 0x20 ? (at & 0x1F) << 1 : 0x40 - ((at & 0x1F) << 1);
    RenderFlatTilePacket *p = packet(sizeof *p, 3);
    if (p) {
        p->color.word = 0x62000000u | (u32)glow * 0x010101u;
        p->x0 = (u16)x, p->y0 = (u16)y, p->w = ROW_W, p->h = ROW_H;
    }
    draw_page(1 << 5);
}

/* A list longer than its panel: the bar on its right, as far down as the rows shown are, and which way there are more. */
static void scroll_bar(int first, int shown, int all) {
    const int x = LIST_X + ROW_W + 2, y = LIST_Y + ROW_H * shown * first / all + 2, h = ROW_H * shown * shown / all;
    bevel(x, y, ARROW_W, h);
    texture_window(0);
    picture(x, y, 0, 0, ARROW_W, h, ART_CLUT);
    texture_window(0x1C << 5 | 0x1C);                 /* the pattern repeats every 32 x 32 */
    draw_page(ART_PAGE);
    if (first > 0) picture(x, y - 6, ARROW_UP_U, ARROW_V, ARROW_W, ARROW_H, ARROW_CLUT);
    if (first + shown < all) picture(x, y + h + 2, ARROW_DOWN_U, ARROW_V, ARROW_W, ARROW_H, ARROW_CLUT);
    draw_page(ART_PAGE);
}

/* "Green Herb (25% HP)": the item, and what it does on the right. The font has no brackets. */
static void row_text(const char *label, int x, int y, u32 colour) {
    char item[PE_RE_MENU_LABEL_MAX], does[PE_RE_MENU_LABEL_MAX] = "";
    snprintf(item, sizeof item, "%s", label);
    char *at = strrchr(item, '(');
    if (at && at > item + 1 && at[-1] == ' ') {
        snprintf(does, sizeof does, "%s", at);
        at[-1] = 0;
    }
    const int right = x + ROW_W - 2 * INSET, from = right - text_width(does);
    draw_text(from, y, right, does, colour);
    draw_text(x, y, from, item, colour);
}

static void draw_menu(void) {
    const int all = s_frame.row_count, shown = all < ROWS ? all : ROWS;
    int first = s_frame.cursor - shown / 2;
    if (first > all - shown) first = all - shown;
    if (first < 0) first = 0;
    char title[sizeof s_frame.title];
    snprintf(title, sizeof title, "%s", s_frame.title);
    char *count = strrchr(title, '(');
    if (count && count > title && count[-1] == ' ') count[-1] = 0;
    draw_text(BAR_X + 6, BAR_Y + 5, BAR_X + BAR_W, title, PLAIN);
    for (int i = 0; i < shown; i++) {
        const PeReUiRow *r = &s_frame.rows[first + i];
        row_text(r->label, LIST_X + 2 * INSET, LIST_Y + 2 * INSET + i * ROW_H, r->enabled ? PLAIN : DIMMED);
    }
    cursor(LIST_X + INSET, LIST_Y + INSET + (s_frame.cursor - first) * ROW_H);
    if (all > shown) scroll_bar(first, shown, all);
    bevel(BAR_X, BAR_Y, BAR_W, BAR_H);
    bevel(LIST_X, LIST_Y, LIST_W, shown * ROW_H + 2 * INSET);
}

/* Before the room's picture is linked, so the menu is in front of all of it. */
static int on_background(void *ctx, void *user) {
    PeHookFieldBackground *b = ctx;
    (void)user;
    if (!s_up || b->stage != 1 || b->slot < 0 || b->slot > 1 || !b->ordering) return 0;
    s_slot = b->slot, s_used = 0, s_list = b->ordering;
    draw_menu();
    return 0;
}

int pe_re_fight_hold(void) {
    if (!pe_in_battle() || g_BattleModeState != 0 || g_GameStateFlags & ACTORS_HELD) return 0;
    g_BattleModeState = HELD_PHASE;
    g_GameStateFlags |= ACTORS_HELD;
    return 1;
}

void pe_re_fight_let_go(void) {
    if (g_BattleModeState != HELD_PHASE) return;      /* the fight was ended meanwhile: its state is PE's again */
    g_BattleModeState = 0;
    g_GameStateFlags &= ~ACTORS_HELD;
}

int pe_re_recovery_show(const PeReUiFrame *frame) {
    if (!frame || frame->row_count <= 0) return 0;
    if (!s_up) {
        if (!pe_in_battle() || g_BattleModeState != 0 || g_GameStateFlags & ACTORS_HELD || !read_letters()) return 0;
        pe_re_fight_hold();
        s_up = 1;
    }
    s_frame = *frame;
    return 1;
}

void pe_re_recovery_hide(void) {
    if (!s_up) return;
    s_up = 0;
    pe_re_fight_let_go();
}

int pe_re_recovery_up(void) { return s_up; }

void pe_re_recovery_init(const char *mod_id) {
    pe_hook_add(PE_HOOK_FIELD_BACKGROUND, on_background, NULL, PE_PRIORITY_NORMAL, mod_id);
}
