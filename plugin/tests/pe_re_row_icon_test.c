/* The imported game's pictures in PE's item lists: only the icon just drawn changes, in its own place in the list, and
 * a row without a picture or without room for one keeps PE's icon. Made-up pictures and texture memory. */
#undef NDEBUG
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "pe_game.h"
#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_re_pics.h"
#include "pe_re_row_icon.h"
#include "pe_re_stage.h"
#include "pe_tex_api.h"
#include "re_host.h"

enum { GREEN = 0x26, WIDE = 0x0F, ABSENT = 0x30, A_FILE = 0x64, W = 40, H = 30 };
Pe1GameState g_GameState;
int g_ActiveDrawSlot;
const ReHost *re_host(void) { return NULL; }
const char *pe_re_stage_store(void) { return "store"; }
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }

static uint8_t s_picture[W * H * 4];
static int s_reads;
const uint8_t *pe_re_pics_get(PeRePics *p, const char *store, const char *asset, int index, unsigned *w, unsigned *h) {
    (void)p, (void)store;
    assert(!strcmp(asset, "re2:items/icons"));
    s_reads++;
    if (index == ABSENT) return NULL;
    *w = W, *h = H;
    return s_picture;
}
void pe_re_pics_keep(PeRePics *p, int a, int b) { (void)p, (void)a, (void)b; }
void pe_re_pics_clear(PeRePics *p) { (void)p; }

static int s_live[64], s_made, s_full, s_hd_w;
static uint16_t s_texel;
static PeTexHandle tex_alloc(const PeTexRequest *r, PeTexPlacement *out) {
    assert(r->bpp == PE_TEX_15BPP && r->tex_w == PE_RE_ROW_PIC_W && r->tex_h <= PE_RE_ROW_PIC_H && (r->flags & PE_TEX_FLAG_ALLOW_SUBPAGE));
    if (s_full) return PE_TEX_INVALID;
    s_texel = r->pixels[0];
    s_live[++s_made] = 1;
    *out = (PeTexPlacement){sizeof *out, (PeTexHandle)s_made, 0x0305, 0, 64, 32};
    return (PeTexHandle)s_made;
}
static int tex_get(PeTexHandle h, PeTexPlacement *out) { (void)out; return s_live[h] ? 0 : -1; }
static void tex_release(PeTexHandle h) { s_live[h] = 0; }
static void tex_stats(PeTexStats *st) { st->banks = 1; }
static int tex_hd(PeTexHandle h, const PeTexHd *hd) { (void)h; s_hd_w = hd->width; return 1; }
static const PeTexApi s_api = {sizeof s_api, tex_alloc, tex_get, tex_release, tex_stats, tex_hd, NULL};
const void *pe_service_get(const char *name, int version) { (void)version; return strcmp(name, PE_TEX_SERVICE) ? NULL : &s_api; }

/* PE's packets for one icon, as Draw_AllocSprite makes them */
static struct { RenderSpritePacket sprite; RenderDrawModePacket mode; } s_icon, s_before;
static RenderNativeTag s_list[2][4];
static void put(void *icon, int slot) {
    RenderSpritePacket *s = icon;
    RenderDrawModePacket *m = (RenderDrawModePacket *)(s + 1);
    memset(s, 0, sizeof *s), memset(m, 0, sizeof *m);
    s->tag.length = 4, s->color.word = 0x64404142, s->x = 50, s->y = 80, s->width = 16, s->height = 14;
    s->tag.address = s_list[slot][1].address, m->tag.address = (uintptr_t)s, m->tag.length = 1;
    s_list[slot][1].address = (uintptr_t)m;
}
static void start(int slot) {
    memset(s_list, 0, sizeof s_list);
    for (int i = 0; i < 2; i++) s_list[i][1].address = (uintptr_t)&s_list[i][0], g_GameState.render_buffers.ordering[i] = s_list[i];
    g_ActiveDrawSlot = slot;
    put(&s_before, slot);
    put(&s_icon, slot);
}
static int kept(int slot) {
    return s_list[slot][1].address == (uintptr_t)&s_icon.mode && s_icon.mode.tag.address == (uintptr_t)&s_icon.sprite;
}

int main(void) {
    for (int i = 0; i < W * H; i++) s_picture[4 * i] = 255, s_picture[4 * i + 3] = 255;
    assert(sizeof(RenderTexturedQuad) <= sizeof s_icon);       /* where the two packets were */

    for (int slot = 0; slot < 2; slot++) {
        start(slot);
        assert(pe_re_row_icon_draw("re2", GREEN));
        const RenderTexturedQuad *q = (const RenderTexturedQuad *)s_list[slot][1].address;
        assert((const void *)q == (const void *)&s_icon.sprite && q->tag.length == 9 && q->color.word == 0x2C404142);
        assert(q->tag.address == (uintptr_t)&s_before.mode && s_before.mode.tag.address == (uintptr_t)&s_before.sprite);
        assert(q->tpage == 0x0305 && q->u0 == 64 && q->v0 == 32 && q->u3 == 64 + 17 && q->v3 == 32 + 13);
        assert(q->x0 == 50 && q->x1 == 67 && q->y0 == 80 && q->y2 == 93 && q->x3 == q->x1 && q->y3 == q->y2);
    }
    assert(s_made == 1 && s_reads == 1 && s_hd_w == W && s_texel == 0x801F);   /* made once, for both draw lists */

    s_live[1] = 0;                                              /* a save loaded: the host took it back */
    start(0);
    assert(pe_re_row_icon_draw("re2", GREEN) && s_made == 2);

    start(0);                                                   /* two slots wide: both halves, half as high, centred */
    assert(pe_re_row_icon_draw("re2", WIDE) && s_hd_w == 2 * W);
    const RenderTexturedQuad *q = (const RenderTexturedQuad *)s_list[0][1].address;
    assert(q->x1 - q->x0 == 17 && q->y2 - q->y0 == 7 && q->y0 == 83);

    /* PE's icon stays: no picture imported, none in the game, no room; and it isn't asked for every frame */
    start(0);
    s_reads = 0;
    for (int i = 0; i < 3; i++) assert(!pe_re_row_icon_draw("re2", ABSENT) && kept(0));
    assert(s_reads == 1);
    assert(!pe_re_row_icon_draw("re2", A_FILE) && !pe_re_row_icon_draw("re2", 0) && !pe_re_row_icon_draw(NULL, GREEN) && kept(0));
    s_full = 1;
    assert(!pe_re_row_icon_draw("re2", GREEN + 1) && kept(0));
    s_full = 0;

    /* something else drawn last: left alone */
    const PeReRowPic pic = {1, 0, 0, 17, 13};
    s_icon.sprite.color.bytes.code = 0x2C;
    assert(!pe_re_row_icon_swap(&s_list[0][1], &pic) && kept(0));
    s_list[0][1].address = (uintptr_t)&s_list[0][0];
    assert(!pe_re_row_icon_swap(&s_list[0][1], &pic));
    s_list[0][1].address = 0;
    assert(!pe_re_row_icon_swap(&s_list[0][1], &pic) && !pe_re_row_icon_swap(NULL, &pic));

    pe_re_row_icon_forget();
    for (int i = 0; i < 64; i++) assert(!s_live[i]);
    puts("re row icon passed");
    return 0;
}
