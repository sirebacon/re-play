/* The host room's script sprites leave the draw list, and only they do. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "common.h"
#include "pe1/render_prim.h"
#include "pe_re_host_sprites.h"

enum { ENTRIES = 8 };
static RenderNativeTag s_list[ENTRIES];

static void clear(void) {
    for (int i = 0; i < ENTRIES; i++) s_list[i] = (RenderNativeTag){i ? (uintptr_t)&s_list[i - 1] : 0, 0};
}
static void add(int entry, RenderTexturedQuad *q, unsigned length, unsigned code, unsigned clut, unsigned page) {
    memset(q, 0, sizeof *q);
    q->tag.length = length, q->color.bytes.code = (u8)code, q->clut = (u16)clut, q->tpage = (u16)page;
    q->tag.address = s_list[entry].address, s_list[entry].address = (uintptr_t)&q->tag;
}
static int listed(const RenderTexturedQuad *q) {
    int n = 0;
    for (const RenderNativeTag *t = &s_list[ENTRIES - 1]; t; t = (const RenderNativeTag *)t->address) n += t == &q->tag;
    return n;
}

int main(void) {
    RenderTexturedQuad light[4], shadow, solid, other_page, longer;
    assert(!pe_re_host_sprites_drop(NULL, 0));
    clear();
    assert(!pe_re_host_sprites_drop(s_list, ENTRIES));
    add(5, &light[0], 9, 0x2E, 0x7713, 0x34);              /* two in a row, one at each end, both kinds */
    add(5, &light[1], 9, 0x2E, 0x7713, 0x34);
    add(5, &shadow, 9, 0x2E, 0x7210, 0xCB);                /* Aya's shadow: the same packet, another picture */
    add(5, &light[2], 9, 0x2E, 0x77D3, 0x34);
    add(1, &light[3], 9, 0x2E, 0x77D3, 0x34);
    add(1, &solid, 9, 0x2C, 0x7713, 0x34);
    add(3, &other_page, 9, 0x2E, 0x7713, 0x35);
    add(3, &longer, 12, 0x2E, 0x7713, 0x34);
    assert(pe_re_host_sprites_drop(s_list, ENTRIES) == 4);
    for (int i = 0; i < 4; i++) assert(!listed(&light[i]));
    assert(listed(&shadow) == 1 && listed(&solid) == 1 && listed(&other_page) == 1 && listed(&longer) == 1);
    int entries = 0;                                       /* every entry is still reached */
    for (const RenderNativeTag *t = &s_list[ENTRIES - 1]; t; t = (const RenderNativeTag *)t->address)
        entries += t >= s_list && t < s_list + ENTRIES;
    assert(entries == ENTRIES);
    assert(!pe_re_host_sprites_drop(s_list, ENTRIES));
    clear();
    s_list[4].address = (uintptr_t)&s_list[5];             /* a broken list ends */
    assert(!pe_re_host_sprites_drop(s_list, ENTRIES));
    puts("re-play host sprites: ok");
    return 0;
}
