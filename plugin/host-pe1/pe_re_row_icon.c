/* See pe_re_row_icon.h. */
#include "pe_re_row_icon.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_game.h"
#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_mod_api.h"
#include "pe_re_item_rules.h"
#include "pe_re_pics.h"
#include "pe_re_stage.h"
#include "pe_tex_api.h"

enum { MENU_ENTRY = 1, SPRITE = 0x64, QUAD = 0x2C, QUAD_WORDS = 9, HELD = 128 };

int pe_re_row_icon_swap(RenderNativeTag *entry, const PeReRowPic *pic) {
    RenderDrawModePacket *mode = entry ? (RenderDrawModePacket *)entry->address : NULL;
    if (!mode || !pic) return 0;
    /* Draw_AllocSprite: the sprite, then its draw mode right behind it, each put before the last in the list */
    RenderSpritePacket *sprite = (RenderSpritePacket *)mode->tag.address;
    if (!sprite || (void *)(sprite + 1) != (void *)mode || sprite->color.bytes.code != SPRITE) return 0;
    if (sizeof(RenderTexturedQuad) > sizeof *sprite + sizeof *mode) return 0;       /* the quad goes where the two were */
    const RenderSpritePacket was = *sprite;
    const int x = (int16_t)was.x + ((int)was.width - pic->w) / 2, y = (int16_t)was.y + ((int)was.height - pic->h) / 2;
    RenderTexturedQuad q;
    memset(&q, 0, sizeof q);
    q.tag.address = was.tag.address, q.tag.length = QUAD_WORDS;
    q.color.word = was.color.word;                                                  /* as bright as PE has the row */
    q.color.bytes.code = QUAD;
    q.x0 = q.x2 = (u16)x, q.x1 = q.x3 = (u16)(x + pic->w);
    q.y0 = q.y1 = (u16)y, q.y2 = q.y3 = (u16)(y + pic->h);
    q.u0 = q.u2 = pic->u, q.u1 = q.u3 = (u8)(pic->u + pic->w);
    q.v0 = q.v1 = pic->v, q.v2 = q.v3 = (u8)(pic->v + pic->h);
    q.tpage = pic->tpage;
    memcpy(sprite, &q, sizeof q);
    entry->address = (uintptr_t)sprite;
    return 1;
}

static struct { uint16_t item; uint8_t used, none; PeTexHold hold; PeReRowPic pic; } s_held[HELD];
static const char *s_game;
static PeRePics s_pics;

/* `from` (w x h RGBA) made to x th: each pixel the average of what it covers, clear when most of that is. */
static void shrink(const uint8_t *from, int w, int h, uint16_t *to, int tw, int th) {
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            const int x0 = x * w / tw, y0 = y * h / th;
            const int x1 = (x + 1) * w / tw > x0 ? (x + 1) * w / tw : x0 + 1, y1 = (y + 1) * h / th > y0 ? (y + 1) * h / th : y0 + 1;
            unsigned c[3] = {0}, seen = 0, all = 0;
            for (int j = y0; j < y1; j++)
                for (int i = x0; i < x1; i++, all++) {
                    const uint8_t *p = from + 4 * ((size_t)j * (size_t)w + (size_t)i);
                    if (p[3] < 128) continue;
                    c[0] += p[0], c[1] += p[1], c[2] += p[2], seen++;
                }
            const unsigned n = seen * 8;                    /* 8 bits to 5; bit 15 keeps black from being clear */
            to[y * tw + x] = seen * 2 < all || !seen ? 0
                : (uint16_t)(0x8000u | (c[0] / n) | (c[1] / n) << 5 | (c[2] / n) << 10);
        }
}

/* Both halves of a picture two slots wide, side by side; NULL without memory. */
static uint8_t *join(const uint8_t *a, const uint8_t *b, unsigned w, unsigned h) {
    uint8_t *out = malloc((size_t)w * h * 8);
    for (unsigned y = 0; out && y < h; y++) {
        memcpy(out + (size_t)y * w * 8, a + (size_t)y * w * 4, (size_t)w * 4);
        memcpy(out + (size_t)y * w * 8 + (size_t)w * 4, b + (size_t)y * w * 4, (size_t)w * 4);
    }
    return out;
}

static int hold(int at, const char *game, uint16_t item) {
    const PeReItemRules *rules = pe_re_item_rules(game);
    const int half0 = rules && rules->icon ? rules->icon(item, 0) : -1, half1 = half0 >= 0 ? rules->icon(item, 1) : -1;
    char asset[PE_RE_PICS_ID];
    unsigned w = 0, h = 0, w1 = 0, h1 = 0;
    if (half0 < 0) return 0;
    snprintf(asset, sizeof asset, "%s:items/icons", game);
    const uint8_t *left = pe_re_pics_get(&s_pics, pe_re_stage_store(), asset, half0, &w, &h);
    const uint8_t *right = left && half1 >= 0 ? pe_re_pics_get(&s_pics, pe_re_stage_store(), asset, half1, &w1, &h1) : NULL;
    if (!left || !w || !h) return 0;
    uint8_t *both = right && w1 == w && h1 == h ? join(left, right, w, h) : NULL;
    const uint8_t *rgba = both ? both : left;
    if (both) w *= 2;

    PeReRowPic *pic = &s_held[at].pic;
    uint16_t texels[PE_RE_ROW_PIC_W * PE_RE_ROW_PIC_H];
    pic->w = PE_RE_ROW_PIC_W, pic->h = both ? (PE_RE_ROW_PIC_H + 1) / 2 : PE_RE_ROW_PIC_H;
    shrink(rgba, (int)w, (int)h, texels, pic->w, pic->h);
    const PeTexRequest request = {
        .struct_size = sizeof request, .owner = "pe_re_play", .tag = "item icon", .scope = PE_TEX_SCOPE_SESSION,
        .flags = PE_TEX_FLAG_ALLOW_SUBPAGE, .bpp = PE_TEX_15BPP, .tex_w = pic->w, .tex_h = pic->h, .pixels = texels,
    };
    const int ok = pe_tex_hold(&s_held[at].hold, &request);
    if (ok) {
        const PeTexPlacement *to = &s_held[at].hold.at;
        pic->tpage = to->tpage, pic->u = (uint8_t)to->u_offset, pic->v = (uint8_t)to->v_offset;
        /* the picture whole, for internal resolutions above the PlayStation's */
        const PeTexHd hd = {.struct_size = sizeof hd, .w = pic->w, .h = pic->h, .rgba = rgba, .width = (int)w,
                            .height = (int)h, .pitch = (int)w * 4};
        pe_tex_hd(&s_held[at].hold, &hd);
    } else {
        pe_mod_log("pe_re_play", "No texture memory for the picture of item %02X: %s", (unsigned)item, pe_tex_why_not());
    }
    free(both);
    pe_re_pics_keep(&s_pics, -1, -1);
    return ok;
}

int pe_re_row_icon_draw(const char *game, uint16_t item) {
    if (!game || !item || g_ActiveDrawSlot < 0 || g_ActiveDrawSlot > 1) return 0;
    if (!s_game || strcmp(s_game, game)) pe_re_row_icon_forget(), s_game = game;
    int at = 0;
    while (at < HELD && s_held[at].used && s_held[at].item != item) at++;
    if (at == HELD) return 0;
    if (!s_held[at].used || (!s_held[at].none && !pe_tex_held(&s_held[at].hold))) {   /* new, or the host took it back */
        s_held[at].used = 1, s_held[at].item = item;
        s_held[at].none = !hold(at, game, item);                                      /* asked once, not every frame */
    }
    RenderNativeTag *list = g_GameState.render_buffers.ordering[g_ActiveDrawSlot];
    return !s_held[at].none && list && pe_re_row_icon_swap(&list[MENU_ENTRY], &s_held[at].pic);
}

void pe_re_row_icon_forget(void) {
    for (int i = 0; i < HELD; i++) if (s_held[i].used) pe_tex_drop(&s_held[i].hold);
    memset(s_held, 0, sizeof s_held);
    pe_re_pics_clear(&s_pics);
    s_game = NULL;
}
