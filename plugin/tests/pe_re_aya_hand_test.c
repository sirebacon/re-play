/* Her hand with fingers (pe_re_aya_hand.c): the picture, and only the hand's plain faces of the frame being drawn
 * pointed at it, all put back. A made-up model and texture memory. */
#undef NDEBUG
#include <assert.h>
#include <string.h>

#include "pe_game.h"
#include "pe1/psyq_gpu.h"
#include "pe_re_aya_hand.h"
#include "pe_tex_api.h"

enum { SKIN = 0x5B5F, HAND = 1, BANK = 0x0200 };
int g_ActiveDrawSlot;
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }
int DrawSync(int mode) { return mode; }
static int s_reads, s_made, s_live, s_full;
int StoreImage(RECT *r, void *p) {              /* 4-bit texel 160 across, 160 down is colour 1 of palette 7, 5 */
    const uint32_t texels = 0x00010001, colours = (uint32_t)SKIN << 16;
    s_reads++;
    assert(r->w == 2 && r->h == 1);
    if (r->x == 960 + 40) assert(r->y == 256 + 160), memcpy(p, &texels, 4);
    else assert(r->x == 7 * 16 && r->y == 5), memcpy(p, &colours, 4);
    return 0;
}
static PeTexHandle tex_alloc(const PeTexRequest *r, PeTexPlacement *out) {
    assert(r->tex_w == PE_RE_HAND_TEXELS && r->tex_h == PE_RE_HAND_TEXELS && r->bpp == PE_TEX_15BPP);
    if (s_full) return PE_TEX_INVALID;
    s_live = ++s_made;
    *out = (PeTexPlacement){sizeof *out, (PeTexHandle)s_made, BANK | 0x100 | 3, 0, 128, 64};
    return (PeTexHandle)s_made;
}
static int tex_get(PeTexHandle h, PeTexPlacement *out) { (void)out; return (int)h == s_live ? 0 : -1; }
static void tex_release(PeTexHandle h) { if ((int)h == s_live) s_live = 0; }
static void tex_stats(PeTexStats *st) { st->banks = 1; }
static const PeTexApi s_api = {sizeof s_api, tex_alloc, tex_get, tex_release, tex_stats, NULL, NULL};
const void *pe_service_get(const char *name, int version) { (void)version; return strcmp(name, PE_TEX_SERVICE) ? NULL : &s_api; }

/* quads: her arm's, the back of the hand; triangles: a plain one of the hand's, one with a picture */
static struct { RenderPacket34 quad[2][2]; RenderPacket28 tri[2][2]; } s_packets, s_other, s_was;
static RenderVec3s s_at[8] = {{.y = 5}, {.y = 6}, {.x = 1, .y = -7, .z = -20}, {.x = 1, .y = 10, .z = -20}, {.y = -7, .z = -36}, {.y = 10, .z = -36}};
static RenderPrimitiveDescriptor s_faces[4] = {{.lookup_indices = {0, 1, 2, 3}}, {.lookup_indices = {2, 3, 4, 5}},
                                               {.lookup_indices = {2, 3, 4}}, {.lookup_indices = {3, 4, 5}}};
static RenderObjectHeader s_header;
static RenderObjectPart s_parts[2];
static void model(RenderObjectEntity *o) {
    s_header.part_count = 2, s_header.packet34_count = 2, s_header.packet28_count = 2;
    s_parts[0].vertex_count = 2, s_parts[1].vertex_start = 2, s_parts[1].vertex_count = 4;
    for (int i = 0; i < 2; i++)
        for (int slot = 0; slot < 2; slot++) {
            RenderPacket34 *q = &s_packets.quad[i][slot];
            RenderPacket28 *t = &s_packets.tri[i][slot];
            q->u0 = q->u1 = q->u2 = q->u3 = t->u0 = t->u1 = t->u2 = 160, q->v0 = q->v1 = q->v2 = q->v3 = t->v0 = t->v1 = t->v2 = 160;
            q->page_bits = t->page_bits = 0x3F, q->clut = t->clut = 5 << 6 | 7;
            if (i) t->u1 = 190;
        }
    memset(o, 0, sizeof *o);
    o->header = &s_header, o->parts = s_parts, o->vertices = s_at, o->primitive_descriptors = s_faces, o->primitive_buffer = (u8 *)&s_packets;
    s_was = s_packets;
}

int main(void) {
    static uint16_t p[PE_RE_HAND_TEXELS * PE_RE_HAND_TEXELS];
    pe_re_aya_hand_picture(SKIN, p);
#define TEXEL(y, z) p[(int)((-8 - (z)) * 4) * PE_RE_HAND_TEXELS + (int)(((y) + 17) * 4)]
    assert(TEXEL(0, -12) == (SKIN | 0x8000) && TEXEL(-12, -20) == (SKIN | 0x8000));      /* the back of it, the thumb */
    assert(TEXEL(-4.9, -31) == (SKIN | 0x8000));                                        /* along a finger */
    for (int gap = 1; gap < 4; gap++) assert((TEXEL(-7 + 4.25 * gap, -31) >> 5 & 31) < (SKIN >> 5 & 31) * 3 / 4);
    assert(!TEXEL(-2.75, -39.6) && !TEXEL(9.5, -39) && TEXEL(-0.6, -38));               /* clear past the tips, not on one */
    assert(TEXEL(-7, -31) == (SKIN | 0x8000));                                          /* the hand's side is no gap */

    RenderObjectEntity o;
    model(&o);
    g_ActiveDrawSlot = 1;
    pe_re_aya_hand_on(&o, HAND);
    assert(s_made == 1 && s_reads == 2);
    assert(!memcmp(s_packets.quad[0], s_was.quad[0], sizeof s_was.quad[0]));            /* the arm's */
    assert(!memcmp(&s_packets.quad[1][0], &s_was.quad[1][0], sizeof(RenderPacket34)));  /* the frame already sent */
    assert(!memcmp(s_packets.tri[1], s_was.tri[1], sizeof s_was.tri[1]));               /* painted already */
    const RenderPacket34 *q = &s_packets.quad[1][1];
    assert(q->page_bits == (BANK | 0x100 | 3 | 0x20) && q->u0 == 128 + 40 && q->v0 == 64 + 48 && q->u3 == 128 + 108 && q->v3 == 64 + 112);
    assert(s_packets.tri[0][1].page_bits == q->page_bits && s_packets.tri[0][0].page_bits == 0x3F);

    /* the next frame, and the one after: the same picture, and the faces' own words still known */
    g_ActiveDrawSlot = 0, pe_re_aya_hand_on(&o, HAND);
    g_ActiveDrawSlot = 1, pe_re_aya_hand_on(&o, HAND);
    assert(s_made == 1 && s_packets.quad[1][0].page_bits == q->page_bits);
    pe_re_aya_hand_off(&o);
    assert(!memcmp(&s_packets, &s_was, sizeof s_was));
    pe_re_aya_hand_off(&o);

    /* the room took the picture back: made again */
    s_live = 0;
    pe_re_aya_hand_on(&o, HAND);
    assert(s_made == 2);

    /* her model was read again: the new one isn't written to */
    s_other = s_was;
    o.primitive_buffer = (u8 *)&s_other;
    pe_re_aya_hand_off(&o);
    assert(!memcmp(&s_other, &s_was, sizeof s_was));

    /* no room for it: plain, and not asked again until the next scene */
    model(&o);
    s_live = 0, s_full = 1, s_reads = 0;
    pe_re_aya_hand_on(&o, HAND), pe_re_aya_hand_on(&o, HAND);
    assert(s_reads == 2 && !memcmp(&s_packets, &s_was, sizeof s_was));
    pe_re_aya_hand_off(&o);

    /* a worn skin in the extra memory, which can't be read */
    s_full = 0, s_reads = 0;
    s_packets.quad[1][1].page_bits |= BANK, s_packets.tri[0][1].page_bits |= BANK, s_was = s_packets;
    pe_re_aya_hand_on(&o, HAND);
    assert(!s_reads && !memcmp(&s_packets, &s_was, sizeof s_was));
    pe_re_aya_hand_off(NULL);
    pe_re_aya_hand_on(NULL, HAND), pe_re_aya_hand_on(&o, 7);
    return 0;
}
