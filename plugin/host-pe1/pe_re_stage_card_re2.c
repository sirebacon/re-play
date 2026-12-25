/* RE2 typewriter memory card save/load screen and TIM picture decoder for the PE1 stage.
 * Split from pe_re_stage.c to keep RE2-specific save-screen art isolated from shared stage rendering. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_stage.h"
#include "pe_re_stage_internal.h"
#include "pe_re_card.h"
#include "pe_re_card_saves.h"
#include "pe_imp.h"
#include "pe_imp_pictures.h"
#include "pe_mod_host.h"
#include "pe1/boot_display.h"
#include "pe1/memcard.h"

#define VRAM_X PE_STAGE_VRAM_X
#define VRAM_Y PE_STAGE_VRAM_Y
#define PIC_W PE_STAGE_PIC_W
#define PIC_H PE_STAGE_PIC_H
#define FIELD_H PE_STAGE_FIELD_H
#define PIC_TOP PE_STAGE_PIC_TOP
#define PIC_SPLIT PE_STAGE_PIC_SPLIT
#define s_store pe_re_stage_store_path()
#define s_original_picture pe_re_stage_orig_picture()
#define picture_upload pe_re_stage_picture_upload
#define picture_give_back pe_re_stage_picture_give_back
#define picture_quad pe_re_stage_picture_quad
#define link_quad pe_re_stage_link_quad

static uint16_t tim_u16(const uint8_t *p) { return (uint16_t)(p[0] | (unsigned)p[1] << 8); }
static uint32_t tim_u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* `palette_row` counts the TIM's CLUT rows; with `vram_y` >= 0 the row is the one the TIM puts at VRAM
 * (256, `vram_y`), where a sprite's CLUT word 0x10 | y << 6 reads it (0 when the TIM has no such row). */
static int decode_picture(const char *asset, unsigned palette_row, int vram_y, uint8_t **out_rgba,
                          unsigned *out_w, unsigned *out_h) {
    if (!asset || !out_rgba || !out_w || !out_h || !s_store[0]) return 0;
    *out_rgba = NULL;
    *out_w = *out_h = 0;
    PeImpRoomLogic *pics = NULL;
    char why[160] = "";
    if (pe_imp_catalog_pictures(s_store, asset, &pics, why, sizeof why) || !pics) return 0;
    uint32_t tim_sz = 0;
    const uint8_t *tim = pe_imp_picture_tim(pics, 0, &tim_sz);
    if (!tim || tim_sz < 20 || tim_u32(tim) != 0x10u) {
        free(pics);
        return 0;
    }
    const uint32_t flags = tim_u32(tim + 4);
    const unsigned bpp = flags & 3u;
    uint32_t off = 8;
    const uint8_t *clut = NULL;
    unsigned cw = 0, ch = 0;
    if (flags & 8u) {
        if (off + 12 > tim_sz) { free(pics); return 0; }
        const uint32_t cbnum = tim_u32(tim + off);
        cw = tim_u16(tim + off + 8);
        ch = tim_u16(tim + off + 10);
        if (off + cbnum > tim_sz || cbnum < 12 + cw * ch * 2u) { free(pics); return 0; }
        if (vram_y >= 0) {
            const int row = vram_y - (int)tim_u16(tim + off + 6);
            if (tim_u16(tim + off + 4) != 256 || row < 0 || row >= (int)ch) { free(pics); return 0; }
            palette_row = (unsigned)row;
        }
        clut = tim + off + 12;
        off += cbnum;
    }
    if (off + 12 > tim_sz) { free(pics); return 0; }
    const uint32_t pbnum = tim_u32(tim + off);
    const unsigned pw = tim_u16(tim + off + 8);
    const unsigned ph = tim_u16(tim + off + 10);
    if (off + pbnum > tim_sz || !pw || !ph) { free(pics); return 0; }
    const unsigned real_w = pw * (bpp == 0 ? 4u : bpp == 1 ? 2u : 1u);
    const uint8_t *pix = tim + off + 12;
    uint8_t *rgba = malloc((size_t)real_w * ph * 4u);
    if (!rgba) { free(pics); return 0; }

    if (bpp == 2) {
        for (unsigned i = 0; i < real_w * ph; ++i) {
            const uint16_t c = tim_u16(pix + i * 2u);
            rgba[i * 4 + 0] = (uint8_t)(((c & 31u) * 255u) / 31u);
            rgba[i * 4 + 1] = (uint8_t)((((c >> 5) & 31u) * 255u) / 31u);
            rgba[i * 4 + 2] = (uint8_t)((((c >> 10) & 31u) * 255u) / 31u);
            rgba[i * 4 + 3] = 255;
        }
    } else if (clut && cw > 0 && ch > 0 && (bpp == 0 || bpp == 1)) {
        const unsigned row = palette_row < ch ? palette_row : 0;
        const uint8_t *pal = clut + (size_t)row * cw * 2u;
        for (unsigned y = 0; y < ph; ++y) {
            for (unsigned x = 0; x < real_w; ++x) {
                unsigned idx = 0;
                if (bpp == 1) {
                    idx = pix[y * real_w + x];
                } else {
                    const uint8_t b = pix[y * (real_w / 2u) + (x / 2u)];
                    idx = (x & 1u) ? (b >> 4) : (b & 15u);
                }
                const uint16_t c = idx < cw ? tim_u16(pal + idx * 2u) : 0;
                uint8_t *dst = rgba + ((size_t)y * real_w + x) * 4u;
                dst[0] = (uint8_t)(((c & 31u) * 255u) / 31u);
                dst[1] = (uint8_t)((((c >> 5) & 31u) * 255u) / 31u);
                dst[2] = (uint8_t)((((c >> 10) & 31u) * 255u) / 31u);
                dst[3] = (c == 0) ? 0 : (c & 0x8000u) ? 128 : 255;   /* 128: the STP bit, see-through when blended */
            }
        }
    } else {
        free(rgba);
        free(pics);
        return 0;
    }
    free(pics);
    *out_rgba = rgba;
    *out_w = real_w;
    *out_h = ph;
    return 1;
}

int pe_re_stage_title_picture(const char *asset, unsigned palette_row, uint8_t **out_rgba,
                              unsigned *out_w, unsigned *out_h) {
    return decode_picture(asset, palette_row, -1, out_rgba, out_w, out_h);
}

/* RE2's typewriter save screen (pe_re_card.h) in place of PE's card dialog: PE's dialog still runs
 * (cards, files, writing, errors and the RE2 save safeguards) with its own boxes hidden
 * (Menu_SetRe2CardArt), and the screen is drawn as one picture in the room picture's VRAM, over the
 * field. Without the imported background or font, PE's dialog shows as before. */
static struct {
    int on;
    PeReCardArt art;
    uint16_t frame[PE_RE_CARD_W * PE_RE_CARD_H];
    uint16_t saved[PIC_W * PIC_H];             /* the room picture under it */
    PeReCardView last;
    int drawn;
    unsigned tick;
    int title;                                 /* on the title screen (pe_re_stage_title_card) */
    int mark;                                  /* Ident_sel: -1 none (loading), 0 Original, 1 Arrange */
    int mark_pulse, mark_step;                 /* Card_blink_head */
    int blink_cnt, cursor_prev;                /* Card_access: Blink_phase = blink_cnt >> 4 */
    int panel;                                 /* Bg_kido */
    RenderTexturedQuad quads[2][2];
} *s_card;


void pe_re_stage_card_close(void) {
    if (!s_card) return;
    if (s_card->on) {
        RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
        DrawSync(0);
        if (s_original_picture || pe_re_stage_is_backdrop_on()) picture_upload(&r, s_card->saved);
        else picture_give_back(&r, s_card->saved);
        DrawSync(0);
    }
    pe_re_card_set_art(0);
    pe_re_card_art_free(&s_card->art);
    free(s_card);
    s_card = NULL;
}

/* RE2's message font in colour `col`: the left 256 columns of COMMON/DATA/TEX.TIM, where MOJIDISP.C's
 * moji_trans reads the letters (VRAM page 28). TEX.TIM carries the common effects too, so it's imported
 * as "effects/core-palette". ST<n>_FONT.TIM isn't it: that is the kanji page beside it. */
/* RE2's save screen is shown only for RE2's rooms (pe_re_stage_card_open), so its pictures are RE2's. */
static const char *card_id(char *out, size_t size, const char *asset) {
    snprintf(out, size, "re2:%s", asset);
    return out;
}

#define card_font pe_re_stage_card_font
int pe_re_stage_card_font(int col, uint8_t **out_rgba, unsigned *out_w, unsigned *out_h) {
    enum { FONT_W = 256 };
    char id[PE_IMP_ID_MAX];
    uint8_t *p = NULL;
    unsigned w = 0, h = 0;
    if (!decode_picture(card_id(id, sizeof id, "effects/core-palette"), 0, 0x1E0 + 2 * col, &p, &w, &h)) return 0;
    if (w < FONT_W) {
        free(p);
        return 0;
    }
    for (unsigned y = 1; y < h; y++) memmove(p + (size_t)y * FONT_W * 4, p + (size_t)y * w * 4, FONT_W * 4);
    uint8_t *cut = realloc(p, (size_t)FONT_W * h * 4);
    *out_rgba = cut ? cut : p, *out_w = FONT_W, *out_h = h;
    return 1;
}

/* The pictures and the screen's state; `title`: shown on the title (no room picture to keep); `mark`:
 * Card_blink_head's "Original" (0) or "Arrange" (1), -1 for none. */
static int card_art_open(int title, int mark) {
    pe_re_stage_card_close();
    uint8_t *bg = NULL, *font = NULL;
    unsigned bw = 0, bh = 0, fw = 0, fh = 0;
    char id[PE_IMP_ID_MAX];
    if (!pe_re_stage_title_picture(card_id(id, sizeof id, "card/bg"), 0, &bg, &bw, &bh) ||
        !card_font(0, &font, &fw, &fh) ||
        !(s_card = calloc(1, sizeof *s_card)) ||
        pe_re_card_art_init(&s_card->art, bg, bw, bh, font, fw, fh)) {
        if (s_card) pe_mod_log(NULL, "re play: the RE2 save screen's pictures aren't the ones RE2 uses");
        free(bg);
        free(font);
        free(s_card);
        s_card = NULL;
        return 0;                                                   /* PE's card screen */
    }
    free(bg);
    /* Mess_print's colours: CLUT word ((Attr & 0xF0) << 3) | 0x7810, VRAM row 0x1E0 + 2 x colour. */
    for (int col = 1; col < PE_RE_CARD_COLOURS; col++) {
        uint8_t *rgba = NULL;
        unsigned w = 0, h = 0;
        if (card_font(col, &rgba, &w, &h) && pe_re_card_art_colour(&s_card->art, col, rgba, w, h))
            free(rgba);
    }
    s_card->title = title;
    s_card->mark = mark, s_card->mark_step = 1, s_card->cursor_prev = -1;   /* Cardaccess_init */
    if (!title) {
        RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
        DrawSync(0);
        StoreImage(&r, s_card->saved);
        DrawSync(0);
        s_card->on = 1;
    }
    pe_re_card_set_art(1);
    return 1;
}

int pe_re_stage_card_open(int arrange) {
    pe_re_stage_card_close();
    if (strncmp(pe_re_stage_room_id(), "re2:", 4)) return 0;            /* RE2's screen for RE2's rooms */
    return card_art_open(0, arrange ? 1 : 0);
}

/* One frame of MEM_CARD.C's counters: the cursor's blink (blink_cnt, back to 0 when the cursor moves),
 * the mark's bob (Mark_pulse, turning at 0 and 15) and the file panel's brightness (Bg_kido, 3 a frame
 * to 0x1E while the files show, else 0). */
static void card_step(const PeCardDialogView *native) {
    const int cursor = native->port * 16 + native->cursor;
    if (cursor != s_card->cursor_prev) s_card->blink_cnt = 0;
    s_card->blink_cnt = (s_card->blink_cnt + 1) & 0x1F;
    s_card->cursor_prev = cursor;
    if (native->port >= 0) {
        s_card->mark_pulse += s_card->mark_step;
        if (s_card->mark_pulse == 0x0F || s_card->mark_pulse == 0) s_card->mark_step = -s_card->mark_step;
        s_card->panel = s_card->panel + 3 > 0x1E ? 0x1E : s_card->panel + 3;
    } else {
        s_card->panel = 0;
    }
}

static void card_view(const PeCardDialogView *native, PeReCardView *v) {
    memset(v, 0, sizeof *v);
    v->port = native->port, v->cursor = native->cursor, v->top = native->top, v->busy = native->busy;
    v->load = native->load;
    v->blink = (int)(s_card->tick >> 4 & 1);
    v->cursor_blink = s_card->blink_cnt >> 4;
    v->panel = s_card->panel;
    v->mark = native->load ? -1 : s_card->mark;
    v->mark_pulse = s_card->mark_pulse;
    v->full = native->port >= 0;
    for (int i = 0; native->port >= 0 && i < PE_RE_CARD_FILES; i++) {
        PeReCardFile *f = &v->files[i];
        const MemCardSaveSlot *slot = MemCard_GetSlot((unsigned)native->port, i);
        const PeImportedSave *save = pe_re_card_save((unsigned)native->port, i);
        const char *where = save ? save->location : NULL;
        if (!slot || slot->state == MEMCARD_SLOT_EMPTY) {
            v->full = 0;                                            /* a free block */
            continue;
        }
        if (slot->state != MEMCARD_SLOT_OCCUPIED) { f->state = PE_RE_CARD_UNUSABLE; continue; }
        if (!where) { f->state = PE_RE_CARD_OTHER; continue; }
        f->state = PE_RE_CARD_REPLAY;
        f->player = save->fields[RE_CARD_PLAYER] == 1;
        if (!strncmp(where, "RE2 ", 4)) where += 4;
        snprintf(f->place, sizeof f->place, "%s", where);
        if (save->fields[RE_CARD_KNOWN])
            f->known = 1, f->scenario_b = (uint8_t)save->fields[RE_CARD_SCENARIO_B],
            f->area = (uint8_t)save->fields[RE_CARD_AREA], f->count = (unsigned short)save->fields[RE_CARD_COUNT];
        f->easy = (uint8_t)(save->fields[RE_CARD_EASY] == 1);
    }
}

/* The card screen this frame: 1 while it's up (the room isn't drawn), 0 once PE's dialog has closed. */
int pe_re_stage_card_frame(PeHookFieldBackground *b) {
    PeCardDialogView native;
    if (!pe_re_card_dialog(&native)) {
        pe_re_stage_card_close();
        return 0;
    }
    if (b->stage == 0) return 1;
    if (b->slot < 0 || b->slot > 1 || !b->ordering) return 1;
    PeReCardView v;
    s_card->tick++;
    card_step(&native);
    card_view(&native, &v);
    if (!s_card->drawn || memcmp(&v, &s_card->last, sizeof v)) {
        pe_re_card_draw(&s_card->art, &v, s_card->frame);
        RECT r = {VRAM_X, VRAM_Y, PIC_W, PIC_H};
        DrawSync(0);
        picture_upload(&r, s_card->frame);
        DrawSync(0);
        s_card->last = v, s_card->drawn = 1;
    }
    RenderTexturedQuad *q = s_card->quads[b->slot];
    picture_quad(&q[0], 0, PIC_TOP, PIC_SPLIT, PIC_TOP + FIELD_H);
    picture_quad(&q[1], PIC_SPLIT, PIC_TOP, PIC_W, PIC_TOP + FIELD_H);
    link_quad(&((RenderNativeTag *)b->ordering)[0], &q[0]);        /* in front of the whole field */
    link_quad(&((RenderNativeTag *)b->ordering)[0], &q[1]);
    return 1;
}

/* RE2's load screen on the title. The title's card dialog runs over a still picture that PE's menu
 * code uploads every frame (Draw_SetPresentImage: 320 x 204 at screen line 11); RE-Play's picture takes
 * its place. The card picture sits as it does over a room (its line 8 at the top of the screen), so
 * its lines 19 to 222 show, and the screen's top 11 and bottom 9 lines stay black. */
#define TITLE_PIC_LINES 0xCC
#define TITLE_PIC_FIRST (PIC_TOP + 11)
static uint16_t s_title_pic[PIC_W * TITLE_PIC_LINES];

int pe_re_stage_title_card(void) {
    PeCardDialogView native;
    if (!pe_re_card_dialog(&native) || !native.load) {
        if (s_card && s_card->title) pe_re_stage_card_close();
        return 0;
    }
    if (!s_card) {
        if (!card_art_open(1, -1)) return -1;
    } else if (!s_card->title) {
        return 0;
    }
    PeReCardView v;
    s_card->tick++;
    card_step(&native);
    card_view(&native, &v);
    if (!s_card->drawn || memcmp(&v, &s_card->last, sizeof v)) {
        pe_re_card_draw(&s_card->art, &v, s_card->frame);
        memcpy(s_title_pic, &s_card->frame[TITLE_PIC_FIRST * PIC_W], sizeof s_title_pic);
        s_card->last = v, s_card->drawn = 1;
    }
    Draw_SetPresentImage(s_title_pic);
    return 1;
}


int pe_re_stage_card_active(void) { return s_card != NULL; }
int pe_re_stage_card_is_field(void) { return s_card != NULL && !s_card->title; }
