/* See pe_re_host_sprites.h. */
#include "pe_re_host_sprites.h"

#include "common.h"
#include "pe1/render_prim.h"

/* What every script sprite is drawn with, and nothing else: its texture page, and the palette of each of its two kinds */
enum { WORDS = 9, CODE = 0x2E, PAGE = 0x34, FADING = 0x7713, STRIP = 0x77D3 };

static int is_script_sprite(const RenderNativeTag *tag) {
    const RenderTexturedQuad *q = (const RenderTexturedQuad *)tag;
    return tag->length == WORDS && q->color.bytes.code == CODE && q->tpage == PAGE && (q->clut == FADING || q->clut == STRIP);
}

int pe_re_host_sprites_drop(RenderNativeTag *list, int count) {
    enum { MOST = 65536 };                                 /* packets in a frame: a list that loops ends here */
    int dropped = 0;
    if (!list || count < 1) return 0;
    RenderNativeTag *before = &list[count - 1];
    for (int n = 0; n < MOST + count && before != list; n++) {
        RenderNativeTag *tag = (RenderNativeTag *)before->address;
        if (!tag) break;
        const int entry = tag >= list && tag < list + count;
        if (!entry && is_script_sprite(tag)) before->address = tag->address, dropped++;
        else before = tag;
    }
    return dropped;
}
