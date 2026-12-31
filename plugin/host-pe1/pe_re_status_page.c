/* See pe_re_status_page.h. */
#include "pe_re_status_page.h"

#include <stdio.h>
#include <string.h>

#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_canvas.h"
#include "pe_re_own_things.h"
#include "pe_re_pics.h"
#include "pe_re_row_icon.h"
#include "pe_re_stage.h"
#include "pe_tex_api.h"

/* PE_HOOK_MENU_DRAW and its PeHookMenuDraw, which the kit RE-Play is built with doesn't have yet (Parasite Eve PC 0.19;
 * the ids are only ever added to). A game without it refuses the hook, and the page stays Aya's. */
enum { HOOK_MENU_DRAW = PE_HOOK_WEAPON_SHOT + 2 };
typedef struct { void *order; int buffer; } MenuDraw;

enum { SPRITE = 0x64, QUAD = 0x2C, QUAD_WORDS = 9, TRIANGLE = 0x22, MOST = 65536, LETTERS = 12, MENU_ENTRY = 1 };
/* Aya's portrait, glyph 0x47 of PE's menu */
enum { FACE_U = 0, FACE_V = 152, FACE_CLUT = 0x38DC, FACE = 32 };
/* From the portrait's corner: her name, the two rows of levels, and the two panels beside hers */
enum { NAME_X = 40, NAME_Y = 3, OWN_LEFT = -2, OWN_RIGHT = 134, LEVELS_TOP = 19, LEVELS_END = 68,
       PANELS_LEFT = 134, PANELS_RIGHT = 262, PANELS_TOP = -2, PANELS_END = 118 };

typedef struct { int x0, y0, x1, y1; } Box;

/* Where a packet of the kinds the page is made of draws; 0 for any other. */
static int box_of(const RenderNativeTag *tag, Box *b) {
    const RenderSpritePacket *s = (const RenderSpritePacket *)tag;
    const unsigned code = tag->length ? s->color.bytes.code : 0;
    if (code == SPRITE && tag->length == 4) {
        *b = (Box){(int16_t)s->x, (int16_t)s->y, (int16_t)s->x + s->width, (int16_t)s->y + s->height};
        return SPRITE;
    }
    if (code == QUAD && tag->length == QUAD_WORDS) {
        const RenderTexturedQuad *q = (const RenderTexturedQuad *)tag;
        *b = (Box){(int16_t)q->x0, (int16_t)q->y0, (int16_t)q->x3, (int16_t)q->y3};
        return QUAD;
    }
    if (code == TRIANGLE && tag->length == 4) {
        int16_t at[6];
        memcpy(at, &s->color.word + 1, sizeof at);
        *b = (Box){at[0], at[1], at[0], at[1]};
        for (int i = 2; i < 6; i += 2) {
            if (at[i] < b->x0) b->x0 = at[i];
            if (at[i] > b->x1) b->x1 = at[i];
            if (at[i + 1] < b->y0) b->y0 = at[i + 1];
            if (at[i + 1] > b->y1) b->y1 = at[i + 1];
        }
        return TRIANGLE;
    }
    return 0;
}

static int is_face(const RenderNativeTag *tag) {
    const RenderSpritePacket *s = (const RenderSpritePacket *)tag;
    return tag->length == 4 && s->color.bytes.code == SPRITE && s->u == FACE_U && s->v == FACE_V && s->clut == FACE_CLUT &&
           s->width == FACE && s->height == FACE;
}

/* PE's menu letters: 12 x 12 cells, 21 to a row, A at the 17th and a at the 49th. 0: not a letter. */
static int letter(char c, int *u, int *v) {
    static const char narrow[] = "eShrd";                               /* what isn't as wide as the rest */
    static const uint8_t wide[] = {6, 6, 8, 6, 6};
    const int cell = c >= 'A' && c <= 'Z' ? 16 + c - 'A' : c >= 'a' && c <= 'z' ? 48 + c - 'a' : -1;
    if (cell < 0) return 0;
    *u = cell % 21 * 12, *v = cell / 21 * 12;
    const char *at = strchr(narrow, c);
    return at ? wide[at - narrow] : c == 'a' ? 7 : 8;
}

/* `name` where the letters of Aya's began, like one of them, in front of `next`; what the list goes on with. */
static uintptr_t write_name(const char *name, const RenderTexturedQuad *like, int x, int y, int buffer, uintptr_t next) {
    static RenderTexturedQuad s_letters[2][LETTERS];                    /* one buffer may still be drawing */
    for (int i = 0; name[i] && i < LETTERS; i++) {
        int u = 0, v = 0;
        const int w = letter(name[i], &u, &v);
        if (!w) continue;
        RenderTexturedQuad *q = &s_letters[buffer & 1][i];
        *q = *like;
        q->x0 = q->x2 = (u16)x, q->x1 = q->x3 = (u16)(x + w);
        q->y0 = q->y1 = (u16)y, q->y2 = q->y3 = (u16)(y + 12);
        q->u0 = q->u2 = (u8)u, q->u1 = q->u3 = (u8)(u + w);
        q->v0 = q->v1 = (u8)v, q->v2 = q->v3 = (u8)(v + 12);
        q->tag.address = next;
        next = (uintptr_t)q;
        x += w + 1;
    }
    return next;
}

/* Her portrait in the sprite's place. */
static RenderNativeTag *put_face(const RenderSpritePacket *sprite, const PeReFacePic *face, int buffer) {
    static RenderTexturedQuad s_faces[2];
    RenderTexturedQuad *q = &s_faces[buffer & 1];
    memset(q, 0, sizeof *q);
    q->tag.address = sprite->tag.address, q->tag.length = QUAD_WORDS;
    q->color.word = sprite->color.word, q->color.bytes.code = QUAD;
    q->x0 = q->x2 = sprite->x, q->x1 = q->x3 = (u16)(sprite->x + FACE);
    q->y0 = q->y1 = sprite->y, q->y2 = q->y3 = (u16)(sprite->y + FACE);
    q->u0 = q->u2 = face->u, q->u1 = q->u3 = (u8)(face->u + face->w);
    q->v0 = q->v1 = face->v, q->v2 = q->v3 = (u8)(face->v + face->h);
    q->tpage = face->tpage;
    return &q->tag;
}

int pe_re_status_page_change(RenderNativeTag *order, int buffer, const char *name, const PeReFacePic *face) {
    const RenderNativeTag *found = order;
    for (int n = 0; found && !is_face(found); n++) found = n < MOST ? (const RenderNativeTag *)found->address : NULL;
    if (!found || !name) return 0;
    const int x = (int16_t)((const RenderSpritePacket *)found)->x, y = (int16_t)((const RenderSpritePacket *)found)->y;
    int named = 0;
    RenderNativeTag *before = order;
    for (int n = 0; n < MOST && before->address; n++) {
        RenderNativeTag *tag = (RenderNativeTag *)before->address;
        Box b;
        const int kind = box_of(tag, &b);
        if (tag == found) {
            if (face && face->w) before->address = (uintptr_t)put_face((const RenderSpritePacket *)tag, face, buffer), before = (RenderNativeTag *)before->address;
            else before->address = tag->address;
            continue;
        }
        const int beside = kind && b.x0 >= x + PANELS_LEFT && b.x1 <= x + PANELS_RIGHT && b.y0 >= y + PANELS_TOP && b.y1 <= y + PANELS_END;
        const int levels = (kind == SPRITE || kind == QUAD) && b.x0 >= x + OWN_LEFT && b.x1 <= x + OWN_RIGHT &&
                           b.y0 >= y + LEVELS_TOP && b.y1 <= y + LEVELS_END;
        const int hers = kind == QUAD && b.y0 == y + NAME_Y && b.x0 >= x + NAME_X && b.x1 <= x + OWN_RIGHT;
        if (hers && !named) {
            const RenderTexturedQuad like = *(const RenderTexturedQuad *)tag;
            named = 1;
            before->address = write_name(name, &like, x + NAME_X, y + NAME_Y, buffer, tag->address);
            while (before->address != tag->address) before = (RenderNativeTag *)before->address;    /* past what was written */
        } else if (beside || levels || hers) {
            before->address = tag->address;
        } else {
            before = tag;
        }
    }
    return 1;
}

/* ---- who, and her picture ---- */

static char s_name[16], s_picture[PE_RE_PICS_ID];
static uint8_t s_at[5];                                                  /* the palette, u, v, w, h */
/* Two cuts of it, square: the portrait, and her face alone as a small icon */
enum { PORTRAIT, ICON, CUTS, ICON_SIZE = 14, ICON_OFF = 5 };
static struct { PeTexHold hold; PeReFacePic pic; } s_cut[CUTS];
static int s_tried;

static void drop(void) {
    for (int k = 0; k < CUTS; k++) pe_tex_drop(&s_cut[k].hold), memset(&s_cut[k].pic, 0, sizeof s_cut[k].pic);
    s_tried = 0;
}

/* The square of `side` at u, v of her sheet, `size` texels wide: each the average of what it covers. */
static void cut(int k, const PeReTexture *sheet, int u, int v, int side, int size) {
    static uint8_t rgba[256 * 256 * 4];
    uint16_t texels[FACE * FACE];
    if (side <= 0 || side > 256 || (unsigned)(u + side) > sheet->w || (unsigned)(v + side) > sheet->h) return;
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            const uint8_t *c = sheet->palette + 2 * sheet->pixels[(size_t)(v + y) * sheet->stride + u + x];
            const unsigned colour = c[0] | c[1] << 8;
            uint8_t *to = rgba + 4 * (size_t)(y * side + x);
            for (int i = 0; i < 3; i++) { const unsigned five = colour >> 5 * i & 31; to[i] = (uint8_t)(five << 3 | five >> 2); }
            to[3] = 255;
        }
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            const int x0 = x * side / size, y0 = y * side / size;
            const int x1 = (x + 1) * side / size > x0 ? (x + 1) * side / size : x0 + 1, y1 = (y + 1) * side / size > y0 ? (y + 1) * side / size : y0 + 1;
            unsigned sum[3] = {0}, n = 0;
            for (int j = y0; j < y1; j++)
                for (int i = x0; i < x1; i++, n++)
                    for (int q = 0; q < 3; q++) sum[q] += rgba[4 * (j * side + i) + q];
            n *= 8;                                                     /* 8 bits to 5 */
            texels[y * size + x] = (uint16_t)(0x8000 | sum[0] / n | sum[1] / n << 5 | sum[2] / n << 10);
        }
    const PeTexRequest request = {
        .struct_size = sizeof request, .owner = "pe_re_play", .tag = k == ICON ? "face icon" : "portrait", .scope = PE_TEX_SCOPE_SESSION,
        .flags = PE_TEX_FLAG_ALLOW_SUBPAGE, .bpp = PE_TEX_15BPP, .tex_w = (uint16_t)size, .tex_h = (uint16_t)size, .pixels = texels,
    };
    if (!pe_tex_hold(&s_cut[k].hold, &request)) return;
    const PeTexPlacement *to = &s_cut[k].hold.at;
    s_cut[k].pic = (PeReFacePic){to->tpage, (uint8_t)to->u_offset, (uint8_t)to->v_offset, (uint8_t)size, (uint8_t)size};
    const PeTexHd hd = {.struct_size = sizeof hd, .w = size, .h = size, .rgba = rgba, .width = side, .height = side, .pitch = side * 4};
    pe_tex_hd(&s_cut[k].hold, &hd);
}

/* The square top of the portrait, in PE's place for one; and that without the hair around it. */
static void hold(void) {
    PeRePics pics = {0};
    PeReTexture sheet;
    uint32_t size = 0;
    const uint8_t *tim = pe_re_pics_tim(&pics, pe_re_stage_store(), s_picture, 0, &size);
    const int side = s_at[3] < s_at[4] ? s_at[3] : s_at[4];
    s_tried = 1;
    if (tim && pe_re_texture(&sheet, tim, size, s_at[0]) && sheet.bits == 8) {
        cut(PORTRAIT, &sheet, s_at[1], s_at[2], side, FACE);
        cut(ICON, &sheet, s_at[1] + ICON_OFF, s_at[2] + ICON_OFF, side - 2 * ICON_OFF, ICON_SIZE);
    }
    if (!s_cut[PORTRAIT].pic.w) pe_mod_log("pe_re_play", "status page: no picture of %s (%s)", s_name, s_picture);
    pe_re_pics_clear(&pics);
}

static void keep(void) {
    for (int k = 0; k < CUTS; k++) if (s_cut[k].pic.w && !pe_tex_held(&s_cut[k].hold)) { drop(); break; }   /* the host took it back */
    if (!s_tried) hold();
}

void pe_re_status_page_look(const char *name, const char *picture, const uint8_t at[5]) {
    if (!name || !picture || !at) {
        if (s_name[0]) pe_re_status_page_leave();
        return;
    }
    if (!strcmp(name, s_name) && !strcmp(picture, s_picture)) return;
    drop();
    snprintf(s_name, sizeof s_name, "%s", name);
    snprintf(s_picture, sizeof s_picture, "%s", picture);
    memcpy(s_at, at, sizeof s_at);
}

void pe_re_status_page_leave(void) { drop(), s_name[0] = s_picture[0] = 0; }

static int on_menu_draw(void *ctx, void *user) {
    const MenuDraw *m = ctx;
    (void)user;
    if (!s_name[0] || !m || !m->order) return 0;
    keep();
    pe_re_status_page_change(m->order, m->buffer, s_name, &s_cut[PORTRAIT].pic);
    return 0;
}

/* PE has drawn a row's icon: what she has in place of a weapon is shown by her own face (pe_re_own_things.h) */
static int on_row(void *ctx, void *user) {
    const PeHookEquipRow *row = ctx;
    (void)user;
    if (!s_name[0] || !row || !row->entry || !pe_re_own_things_is_hands(row->entry) || g_ActiveDrawSlot < 0 || g_ActiveDrawSlot > 1) return 0;
    keep();
    const PeReFacePic *icon = &s_cut[ICON].pic;
    RenderNativeTag *list = g_GameState.render_buffers.ordering[g_ActiveDrawSlot];
    if (icon->w && list) pe_re_row_icon_swap(&list[MENU_ENTRY], &(PeReRowPic){icon->tpage, icon->u, icon->v, icon->w, icon->h});
    return 0;
}

void pe_re_status_page_hooks(void) {
    pe_hook_add((PeHookId)HOOK_MENU_DRAW, on_menu_draw, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIP_ROW, on_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
}
