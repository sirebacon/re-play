/* See pe_re_hd.h. */
#include "pe_re_hd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hd_host.h"
#include "pe_kit_host.h"
#include "pe_mod_api.h"
#include "pe_re_pics.h"

#define TILE 16
#define QUAD_WORDS 9

/* One piece: the words that select the tile, then the native quad's (POLY_FT4). */
typedef struct HdPiecePacket {
    RenderNativeTag tag;
    uint32_t select[PE_HD_SELECT_WORDS];
    uint32_t quad[QUAD_WORDS];
} HdPiecePacket;

/* Pieces come from blocks that are never moved, so packets already linked stay put when more are needed. */
#define BLOCK_PIECES 512
#define BLOCKS_MAX 32
typedef struct Block {
    HdPiecePacket piece[BLOCK_PIECES];
} Block;

/* The last views' pictures stay ready: reading one takes 2 or 3 frames, and a room cuts back and forth between
 * the same few. About 11 MB each; the game holds 8 for all mods. */
#define KEPT 6
typedef struct Kept {
    PeHdHandle picture;              /* 0: free */
    uint64_t view;                   /* the view's name and its original's texels */
    unsigned used;
} Kept;

static struct {
    PeHdHandle picture;              /* the one for the view shown; one of `kept` */
    Kept kept[KEPT];
    unsigned uses;
    /* the room picture shown, with an HD version or not: looked for again when the packs or the switch change */
    char room_id[96];
    int camera, w, h, vram_x, vram_y;
    const uint16_t *pix;             /* the stage's; NULL: none shown */
    int scroll_rows;                 /* VRAM rows shifted down while scrolling */
    PeHdHandle overlay;              /* full-screen overlay picture (PE_HD_PICTURE), separate from room */
    int overlay_on;                  /* 1 while an overlay is active (even if no HD replacement exists) */
    int ov_w, ov_h, ov_vram_x, ov_vram_y;
    Block *blocks[2][BLOCKS_MAX];
    int used[2];                     /* pieces used this frame, per slot */
    int active[2];
    char said[160];                  /* why none shows, last time it was said */
} s_hd;

static const PeHdKit *kit(void) {
    const PeHdKit *k = pe_service_get(PE_HD_KIT, PE_HOST_KIT_VERSION);
    return k && k->struct_size >= sizeof *k ? k : NULL;
}

int pe_re_hd_can_draw(void) { return kit() != NULL; }
int pe_re_hd_ready(void) { return (s_hd.overlay_on ? s_hd.overlay : s_hd.picture) != 0; }
int pe_re_hd_why_not(char *why, size_t n) {
    const PeHdKit *k = kit();
    if (!k) return snprintf(why, n, "this version of the game can't draw them"), 0;
    return k->ready(why, n);
}

/* The game's reader. Its memory is the game's, so the pixels are copied into the plugin's. */
static int decode_webp(const uint8_t *data, size_t size, PeImage *out) {
    const PeHdKit *k = kit();
    PeImage im;
    if (!k || k->decode(data, size, &im)) return -1;
    const size_t bytes = (size_t)im.w * (size_t)im.h * 4;
    *out = (PeImage){im.w, im.h, malloc(bytes)};
    if (out->rgba) memcpy(out->rgba, im.rgba, bytes);
    k->image_free(&im);
    return out->rgba ? 0 : -1;
}

/* HD replacement for decoded menu pictures (item icons, files, UI sheets) via pe_re_pics_set_hd. */
static int hd_menu_pic(const char *asset, int index, int palette, uint8_t **rgba, unsigned *w, unsigned *h) {
    char game[32], key[PE_HD_KEY_MAX];
    const char *colon = asset ? strchr(asset, ':') : NULL;
    if (!colon || colon == asset || (size_t)(colon - asset) >= sizeof game || !colon[1] || index < 0) return 0;
    memcpy(game, asset, (size_t)(colon - asset));
    game[colon - asset] = 0;
    const char *rest = colon + 1;
    const PeHdKind kind = !strncmp(rest, "items/", 6) || strstr(rest, "icon") ? PE_HD_ICON : PE_HD_PICTURE;
    const int n = palette < 0 ? snprintf(key, sizeof key, "%s/%d", rest, index)
                              : snprintf(key, sizeof key, "%s/%d-palette-%d", rest, index, palette);
    if (n <= 0 || (size_t)n >= sizeof key || !pe_hd_key_ok(key)) return 0;
    PeImage im = {0};
    if (!pe_hd_host_picture(game, kind, key, &im) || !im.rgba) return 0;
    *rgba = im.rgba, *w = (unsigned)im.w, *h = (unsigned)im.h;
    return 1;
}

void pe_re_hd_start(void) {
    if (kit()) pe_hd_host_set_webp(decode_webp);
    pe_re_pics_set_hd(hd_menu_pic);
}

static void drop(void) {
    for (int i = 0; i < KEPT; i++) {
        if (s_hd.kept[i].picture) kit()->release(s_hd.kept[i].picture);
        s_hd.kept[i].picture = 0;
    }
    if (s_hd.overlay) kit()->release(s_hd.overlay);
    s_hd.overlay = 0;
    s_hd.picture = 0;
    s_hd.active[0] = s_hd.active[1] = 0;
}

void pe_re_hd_clear(void) {
    drop();
    s_hd.pix = NULL;
    s_hd.scroll_rows = 0;
    s_hd.overlay_on = 0;
}

void pe_re_hd_set_scroll(int rows) { s_hd.scroll_rows = rows > 0 ? rows : 0; }

void pe_re_hd_overlay_clear(void) {
    if (s_hd.overlay && kit()) kit()->release(s_hd.overlay);
    s_hd.overlay = 0;
    s_hd.overlay_on = 0;
    s_hd.active[0] = s_hd.active[1] = 0;
}

void pe_re_hd_overlay(const char *game, const char *key, const uint16_t *pix, int w, int h, int vram_x, int vram_y) {
    pe_re_hd_overlay_clear();
    s_hd.overlay_on = 1;
    s_hd.ov_w = w, s_hd.ov_h = h, s_hd.ov_vram_x = vram_x, s_hd.ov_vram_y = vram_y;
    if (!game || !game[0] || !key || !key[0] || !pix || !kit() || !pe_hd_key_ok(key)) return;
    PeImage img = {0};
    char why[160] = "";
    if (!pe_hd_host_picture(game, PE_HD_PICTURE, key, &img)) return;
    const PeHdPictureRequest request = {sizeof request, "pe_re_play", pix, w, h, &img};
    s_hd.overlay = kit()->add(&request, why, sizeof why);
    free(img.rgba);
    if (!s_hd.overlay) pe_mod_log("pe_re_play", "hd packs: %s %s: %s; the original shows", game, key, why);
}

/* "<game>:room/<name>": the game and the room's name. */
static int split_room_id(const char *room_id, char *game, size_t gn, char *room, size_t rn) {
    const char *colon = strchr(room_id, ':'), *slash = colon ? strrchr(colon, '/') : NULL;
    if (!slash || colon == room_id || (size_t)(colon - room_id) >= gn || !slash[1]) return -1;
    memcpy(game, room_id, (size_t)(colon - room_id));
    game[colon - room_id] = 0;
    snprintf(room, rn, "%s", slash + 1);
    return 0;
}

static uint64_t hash(uint64_t h, const void *data, size_t size) {
    for (const uint8_t *p = data; size--; p++) h = (h ^ *p) * 1099511628211u;
    return h;
}

/* The HD version of the view shown, kept from before or read now. */
static void find_picture(void) {
    s_hd.picture = 0;
    s_hd.active[0] = s_hd.active[1] = 0;
    char game[32], room[64], key[PE_HD_KEY_MAX], why[160] = "";
    PeImage img;
    if (!s_hd.pix || !kit() || split_room_id(s_hd.room_id, game, sizeof game, room, sizeof room) ||
        pe_hd_key_room_camera(key, sizeof key, room, s_hd.camera))
        return;
    uint64_t view = hash(14695981039346656037u, game, strlen(game) + 1);
    view = hash(hash(view, key, strlen(key)), s_hd.pix, (size_t)s_hd.w * (size_t)s_hd.h * sizeof *s_hd.pix);
    Kept *k = &s_hd.kept[0];
    for (int i = 0; i < KEPT; i++) {
        Kept *other = &s_hd.kept[i];
        if (other->picture && other->view == view) {
            other->used = ++s_hd.uses;
            s_hd.picture = other->picture;
            return;
        }
        if (k->picture && (!other->picture || other->used < k->used)) k = other;     /* a free one, or the oldest */
    }
    if (!pe_hd_host_picture(game, PE_HD_BACKGROUND, key, &img)) return;
    if (k->picture) kit()->release(k->picture);
    k->picture = 0;
    const PeHdPictureRequest request = {sizeof request, "pe_re_play", s_hd.pix, s_hd.w, s_hd.h, &img};
    s_hd.picture = k->picture = kit()->add(&request, why, sizeof why);
    k->view = view, k->used = ++s_hd.uses;
    free(img.rgba);
    if (!s_hd.picture) pe_mod_log("pe_re_play", "hd packs: %s %s: %s; the original shows", game, key, why);
}

void pe_re_hd_again(void) {
    drop();
    find_picture();
}

void pe_re_hd_picture(const char *room_id, int camera, const uint16_t *pix, int w, int h, int vram_x, int vram_y) {
    snprintf(s_hd.room_id, sizeof s_hd.room_id, "%s", room_id ? room_id : "");
    s_hd.camera = camera, s_hd.pix = pix, s_hd.w = w, s_hd.h = h, s_hd.vram_x = vram_x, s_hd.vram_y = vram_y;
    s_hd.scroll_rows = 0;
    find_picture();
}

int pe_re_hd_begin(int slot, int allowed) {
    if (slot < 0 || slot > 1) return 0;
    s_hd.used[slot] = 0;
    s_hd.active[slot] = 0;
    const PeHdHandle pic = s_hd.overlay_on ? s_hd.overlay : s_hd.picture;
    if (!allowed || !pic) return 0;
    char why[sizeof s_hd.said] = "";
    if (!kit()->ready(why, sizeof why)) {
        if (strcmp(why, s_hd.said)) pe_mod_log("pe_re_play", "hd packs: %s; the originals show", why);
        memcpy(s_hd.said, why, sizeof why);
        return 0;
    }
    s_hd.said[0] = 0;
    return s_hd.active[slot] = kit()->show(pic);
}

static HdPiecePacket *new_piece(int slot) {
    const int i = s_hd.used[slot], b = i / BLOCK_PIECES;
    if (b >= BLOCKS_MAX || (!s_hd.blocks[slot][b] && !(s_hd.blocks[slot][b] = malloc(sizeof(Block))))) return NULL;
    s_hd.used[slot]++;
    return &s_hd.blocks[slot][b]->piece[i % BLOCK_PIECES];
}

static void link_packet(RenderNativeTag *entry, RenderNativeTag *packet) {
    packet->address = entry->address;
    entry->address = (uintptr_t)packet;
}

static int smaller(int a, int b) { return a < b ? a : b; }

/* The quad in pieces, each inside one tile: 1, or 0 with nothing linked. */
static int link_pieces(RenderNativeTag *entry, int slot, const RenderTexturedQuad *quad) {
    const PeHdHandle pic = s_hd.overlay_on ? s_hd.overlay : s_hd.picture;
    const int pic_w = s_hd.overlay_on ? s_hd.ov_w : s_hd.w;
    const int pic_h = s_hd.overlay_on ? s_hd.ov_h : s_hd.h;
    const int vram_x = s_hd.overlay_on ? s_hd.ov_vram_x : s_hd.vram_x;
    const int vram_y = s_hd.overlay_on ? s_hd.ov_vram_y : s_hd.vram_y;
    const int scroll = s_hd.overlay_on ? 0 : s_hd.scroll_rows;
    /* only an upright, unscaled piece of the picture: corners in order, one screen pixel a texel */
    const int page_x = (quad->tpage & 15) * 64, page_y = ((quad->tpage >> 4) & 1) * 256;
    const int w = (int)quad->u1 - (int)quad->u0, h = (int)quad->v2 - (int)quad->v0;
    const int px = page_x + quad->u0 - vram_x, py = page_y + quad->v0 - vram_y;   /* in the picture */
    if (!pic || w <= 0 || h <= 0 || px < 0 || py < 0 || px + w > pic_w || py + h > pic_h || quad->u2 != quad->u0 ||
        quad->u3 != quad->u1 || quad->v1 != quad->v0 || quad->v3 != quad->v2 || quad->x2 != quad->x0 || quad->x3 != quad->x1 ||
        quad->y1 != quad->y0 || quad->y3 != quad->y2 || (int16_t)quad->x1 - (int16_t)quad->x0 != w ||
        (int16_t)quad->y2 - (int16_t)quad->y0 != h || (quad->tpage >> 7 & 3) != 2)
        return 0;
    if (scroll >= py + h) return 0;                    /* entirely inside the scrolled-in upper strip */
    const int first = s_hd.used[slot];
    RenderNativeTag chain = *entry;                    /* joined to the frame once every piece is there */
    if (scroll > py) {                                 /* top strip above the scroll seam stays native */
        HdPiecePacket *p = new_piece(slot);
        if (!p) { s_hd.used[slot] = first; return 0; }
        RenderTexturedQuad top = *quad;
        top.y2 = top.y3 = (u16)(quad->y0 + (scroll - py));
        top.v2 = top.v3 = (u8)(quad->v0 + (scroll - py));
        p->tag.length = QUAD_WORDS;
        memcpy((uint8_t *)p + sizeof p->tag, (const uint8_t *)&top + sizeof top.tag, sizeof p->quad);
        link_packet(&chain, &p->tag);
    }
    const int vy_start = py < scroll ? scroll : py;
    const int iy_end = py + h - scroll;
    for (int iy = vy_start - scroll; iy < iy_end; iy = (iy / TILE + 1) * TILE)
        for (int x = px; x < px + w; x = (x / TILE + 1) * TILE) {
            const int tx = x / TILE, ty = iy / TILE;
            const int right = smaller((tx + 1) * TILE, px + w);
            const int bottom_iy = smaller((ty + 1) * TILE, iy_end);
            const int vy0 = iy + scroll, vy1 = bottom_iy + scroll;
            const int tile_v0 = ty * TILE + scroll + vram_y - page_y;
            HdPiecePacket *p = new_piece(slot);
            if (!p || tile_v0 < 0 || tile_v0 >= 256 ||
                kit()->select(pic, ty * (pic_w / TILE) + tx, (unsigned)(tx * TILE + vram_x - page_x) & 255u,
                              (unsigned)tile_v0, p->select) != PE_HD_SELECT_WORDS) {
                s_hd.used[slot] = first;
                return 0;
            }
            RenderTexturedQuad q = *quad;
            q.x0 = q.x2 = (u16)(quad->x0 + (x - px)), q.x1 = q.x3 = (u16)(quad->x0 + (right - px));
            q.y0 = q.y1 = (u16)(quad->y0 + (vy0 - py)), q.y2 = q.y3 = (u16)(quad->y0 + (vy1 - py));
            q.u0 = q.u2 = (u8)(quad->u0 + (x - px)), q.u1 = q.u3 = (u8)(quad->u0 + (right - px));
            q.v0 = q.v1 = (u8)(quad->v0 + (vy0 - py)), q.v2 = q.v3 = (u8)(quad->v0 + (vy1 - py));
            p->tag.length = PE_HD_SELECT_WORDS + QUAD_WORDS;
            memcpy(p->quad, (const uint8_t *)&q + sizeof q.tag, sizeof p->quad);
            link_packet(&chain, &p->tag);
        }
    entry->address = chain.address;
    return 1;
}

void pe_re_hd_link(RenderNativeTag *entry, int slot, RenderTexturedQuad *quad) {
    if (slot < 0 || slot > 1 || !s_hd.active[slot] || !link_pieces(entry, slot, quad)) link_packet(entry, &quad->tag);
}
