/* See pe_re_hd.h. */
#include "pe_re_hd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hd_host.h"
#include "pe_kit_host.h"
#include "pe_mod_api.h"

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
int pe_re_hd_ready(void) { return s_hd.picture != 0; }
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

void pe_re_hd_start(void) {
    if (kit()) pe_hd_host_set_webp(decode_webp);
}

static void drop(void) {
    for (int i = 0; i < KEPT; i++) {
        if (s_hd.kept[i].picture) kit()->release(s_hd.kept[i].picture);
        s_hd.kept[i].picture = 0;
    }
    s_hd.picture = 0;
    s_hd.active[0] = s_hd.active[1] = 0;
}

void pe_re_hd_clear(void) {
    drop();
    s_hd.pix = NULL;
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
    find_picture();
}

int pe_re_hd_begin(int slot, int allowed) {
    if (slot < 0 || slot > 1) return 0;
    s_hd.used[slot] = 0;
    s_hd.active[slot] = 0;
    if (!allowed || !s_hd.picture) return 0;
    char why[sizeof s_hd.said] = "";
    if (!kit()->ready(why, sizeof why)) {
        if (strcmp(why, s_hd.said)) pe_mod_log("pe_re_play", "hd packs: %s; the originals show", why);
        memcpy(s_hd.said, why, sizeof why);
        return 0;
    }
    s_hd.said[0] = 0;
    return s_hd.active[slot] = kit()->show(s_hd.picture);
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
    /* only an upright, unscaled piece of the picture: corners in order, one screen pixel a texel */
    const int page_x = (quad->tpage & 15) * 64, page_y = ((quad->tpage >> 4) & 1) * 256;
    const int w = (int)quad->u1 - (int)quad->u0, h = (int)quad->v2 - (int)quad->v0;
    const int px = page_x + quad->u0 - s_hd.vram_x, py = page_y + quad->v0 - s_hd.vram_y;   /* in the picture */
    if (w <= 0 || h <= 0 || px < 0 || py < 0 || px + w > s_hd.w || py + h > s_hd.h || quad->u2 != quad->u0 ||
        quad->u3 != quad->u1 || quad->v1 != quad->v0 || quad->v3 != quad->v2 || quad->x2 != quad->x0 || quad->x3 != quad->x1 ||
        quad->y1 != quad->y0 || quad->y3 != quad->y2 || (int16_t)quad->x1 - (int16_t)quad->x0 != w ||
        (int16_t)quad->y2 - (int16_t)quad->y0 != h || (quad->tpage >> 7 & 3) != 2)
        return 0;
    const int first = s_hd.used[slot];
    RenderNativeTag chain = *entry;                    /* joined to the frame once every piece is there */
    for (int y = py; y < py + h; y = (y / TILE + 1) * TILE)
        for (int x = px; x < px + w; x = (x / TILE + 1) * TILE) {
            const int tx = x / TILE, ty = y / TILE;
            const int right = smaller((tx + 1) * TILE, px + w), bottom = smaller((ty + 1) * TILE, py + h);
            HdPiecePacket *p = new_piece(slot);
            if (!p || kit()->select(s_hd.picture, ty * (s_hd.w / TILE) + tx, (unsigned)(tx * TILE + s_hd.vram_x - page_x) & 255u,
                                    (unsigned)(ty * TILE + s_hd.vram_y - page_y) & 255u, p->select) != PE_HD_SELECT_WORDS) {
                s_hd.used[slot] = first;
                return 0;
            }
            RenderTexturedQuad q = *quad;
            q.x0 = q.x2 = (u16)(quad->x0 + (x - px)), q.x1 = q.x3 = (u16)(quad->x0 + (right - px));
            q.y0 = q.y1 = (u16)(quad->y0 + (y - py)), q.y2 = q.y3 = (u16)(quad->y0 + (bottom - py));
            q.u0 = q.u2 = (u8)(quad->u0 + (x - px)), q.u1 = q.u3 = (u8)(quad->u0 + (right - px));
            q.v0 = q.v1 = (u8)(quad->v0 + (y - py)), q.v2 = q.v3 = (u8)(quad->v0 + (bottom - py));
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
