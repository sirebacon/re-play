/* PE's first menu page while somebody else is played: from a made-up draw list, Aya's portrait, name, levels and the
 * panels beside them go or become hers, and everything else stays, in its order. */
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "pe1/render_packets.h"
#include "pe1/render_prim.h"
#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_pics.h"
#include "pe_re_stage.h"
#include "pe_re_own_things.h"
#include "pe_re_row_icon.h"
#include "pe_re_status_page.h"
#include "pe_tex_api.h"
#include "re_host.h"

const ReHost *re_host(void) { return 0; }
const char *pe_re_stage_store(void) { return ""; }
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }
Pe1GameState g_GameState;
int g_ActiveDrawSlot;
static PeHookFn s_row;
static int s_asked, s_swaps;
static const struct ItemDataRecord *const HANDS = (const void *)&s_asked, *const GUN = (const void *)&s_swaps;
int pe_re_own_things_is_hands(const void *record) { s_asked++; return record == HANDS; }
int pe_re_row_icon_swap(RenderNativeTag *entry, const PeReRowPic *pic) { (void)entry, (void)pic; return s_swaps++, 1; }
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)priority, (void)mod;
    if (id == PE_HOOK_EQUIP_ROW) s_row = fn;
    return 0;
}
const void *pe_service_get(const char *name, int version) { (void)name, (void)version; return 0; }

/* an HD pack's picture of a sheet is asked for by the palette it is in */
static int hd_sheet(const char *asset, int index, int palette, uint8_t **rgba, unsigned *w, unsigned *h) {
    if (strcmp(asset, "re2:status/st1") || index || palette != 2) return 0;
    *rgba = calloc(1, 4), *w = *h = 1;
    return 1;
}

typedef union { RenderNativeTag tag; RenderSpritePacket sprite; RenderTexturedQuad quad; uint8_t room[96]; } Packet;
static Packet s_p[32];
static RenderNativeTag s_order[2];
static int s_n;

static Packet *add(void) {                       /* at the list's end */
    Packet *p = &s_p[s_n++];
    memset(p, 0, sizeof *p);
    if (s_n > 1) s_p[s_n - 2].tag.address = (uintptr_t)p; else s_order[1].address = (uintptr_t)p;
    return p;
}
static Packet *sprite(int x, int y, int w, int h, int u, int v, int clut) {
    Packet *p = add();
    p->tag.length = 4, p->sprite.color.word = 0x64808080, p->sprite.clut = (u16)clut;
    p->sprite.x = (u16)x, p->sprite.y = (u16)y, p->sprite.width = (u16)w, p->sprite.height = (u16)h, p->sprite.u = (u8)u, p->sprite.v = (u8)v;
    return p;
}
static Packet *glyph(int x, int y, int u, int v) {
    Packet *p = add();
    p->tag.length = 9, p->quad.color.word = 0x2C808080, p->quad.tpage = 5, p->quad.clut = 0x89C;
    p->quad.x0 = p->quad.x2 = (u16)x, p->quad.x1 = p->quad.x3 = (u16)(x + 6), p->quad.y0 = p->quad.y1 = (u16)y, p->quad.y2 = p->quad.y3 = (u16)(y + 12);
    p->quad.u0 = (u8)u, p->quad.v0 = (u8)v;
    return p;
}
static Packet *line(int x, int y) {              /* a bit of a panel's frame */
    Packet *p = add();
    p->tag.length = 4, p->sprite.color.word = 0x22000000;
    const int16_t at[6] = {(int16_t)x, (int16_t)y, (int16_t)(x + 2), (int16_t)y, (int16_t)x, (int16_t)(y + 2)};
    memcpy(&p->sprite.color.word + 1, at, sizeof at);
    return p;
}
static int listed(const void *what) {
    int n = 0;
    for (const RenderNativeTag *t = &s_order[1]; t; t = (const RenderNativeTag *)t->address) n += (const void *)t == what;
    return n;
}
static int count(void) {
    int n = 0;
    for (const RenderNativeTag *t = (const RenderNativeTag *)s_order[1].address; t; t = (const RenderNativeTag *)t->address) assert(++n < 100);
    return n;
}

int main(void) {
    const PeReFacePic face = {0x0105, 64, 32, 32, 32};
    for (int pass = 0; pass < 2; pass++) {       /* with her portrait, and without one */
        s_n = 0;
        Packet *weapon = glyph(51, 121, 84, 12), *level = sprite(70, 57, 64, 12, 128, 189, 0x391E), *number = glyph(147, 58, 108, 0);
        Packet *next = sprite(37, 83, 64, 12, 192, 189, 0x391E), *equipment = sprite(33, 104, 64, 12, 192, 116, 0x391E);
        Packet *a2 = glyph(88, 37, 72, 24), *y = glyph(79, 37, 108, 36), *a1 = glyph(70, 37, 192, 0);
        Packet *aya = sprite(30, 34, 32, 32, 0, 152, 0x38DC);
        Packet *frame = line(162, 54), *points = sprite(170, 36, 64, 12, 128, 116, 0x391E), *panel = line(290, 150), *stat = glyph(253, 136, 108, 0);
        Packet *header = glyph(233, 18, 48, 36), *icon = sprite(10, 34, 16, 16, 208, 36, 0x39DE), *life = glyph(270, 190, 0, 0);
        const int all = count();
        assert(pe_re_status_page_change(&s_order[1], pass, "Ada", pass ? NULL : &face) == 1);
        const void *const gone[] = {level, number, next, a2, y, a1, aya, points, panel, stat};
        const void *const kept[] = {weapon, equipment, frame, header, icon, life};
        for (size_t i = 0; i < sizeof gone / sizeof *gone; i++) assert(!listed(gone[i]));
        for (size_t i = 0; i < sizeof kept / sizeof *kept; i++) assert(listed(kept[i]) == 1);
        assert(count() == all - 10 + 3 + !pass);
        /* her name from where Aya's began, in the same letters, and her portrait where Aya's was */
        int x = 70 + 8 + 1 + 6 + 1, letters = 0, faces = 0;
        for (const RenderNativeTag *t = &s_order[1]; t; t = (const RenderNativeTag *)t->address) {
            const RenderTexturedQuad *q = (const RenderTexturedQuad *)t;
            if (t->length != 9) continue;
            if (q->y0 == 37 && q->x0 >= 70 && q->x0 < 162) {
                static const int u[] = {72, 108, 192}, v[] = {24, 24, 0}, w[] = {7, 6, 8};       /* a, d, A: the last drawn first */
                assert(q->u0 == u[letters] && q->v0 == v[letters] && q->x0 == x && q->x1 - q->x0 == w[letters] && q->tpage == 5 && q->clut == 0x89C);
                if (++letters < 3) x -= w[letters] + 1;
            }
            if (q->tpage == 0x0105) assert(q->x0 == 30 && q->y0 == 34 && q->x3 == 62 && q->u0 == 64 && q->v3 == 64), faces++;
        }
        assert(letters == 3 && faces == !pass);
    }
    /* another page, without the portrait: nothing changes */
    s_n = 0;
    Packet *stat = glyph(253, 136, 108, 0);
    assert(!pe_re_status_page_change(&s_order[1], 0, "Ada", &face) && listed(stat) == 1);

    /* a row of a list: Aya's aren't looked at, and with no picture of the other's face PE's icon stays */
    static const uint8_t at[5] = {2, 44, 214, 39, 40};
    PeHookEquipRow gun = {GUN, 0}, hands = {HANDS, 0};
    pe_re_status_page_hooks();
    s_row(&hands, 0);
    assert(!s_asked);
    pe_re_status_page_look("Sherry", "re2:status/none", at);
    s_row(&gun, 0), s_row(&hands, 0), s_row(&hands, 0);
    assert(s_asked == 3 && !s_swaps);
    pe_re_status_page_leave();

    uint8_t *rgba = NULL;
    unsigned w = 0, h = 0;
    assert(!pe_re_pics_hd("re2:status/st1", 0, 2, &rgba, &w, &h));
    pe_re_pics_set_hd(hd_sheet);
    assert(!pe_re_pics_hd("re2:status/st1", 0, -1, &rgba, &w, &h) && !rgba);
    assert(pe_re_pics_hd("re2:status/st1", 0, 2, &rgba, &w, &h) && rgba && w == 1);
    free(rgba);
    return 0;
}
