/* HD room pictures (host-pe1/pe_re_hd.c) with a made-up pe.hd: a room's quads cut into tiles cover exactly the
 * same texels at the same places, and anything else is drawn as it was. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_hd_host.h"
#include "pe_kit_host.h"
#include "pe_re_hd.h"

enum { W = 320, H = 240, VX = 320, VY = 256 };
static int s_kit = 1, s_ready = 1, s_show = 1, s_has = 1, s_held, s_added, s_logs, s_select_fails;
static char s_is[64];                        /* the handles held */
static char s_asked[64];
static PeHdDecode s_decode;

static int ready(char *why, size_t n) { return s_ready ? 1 : (snprintf(why, n, "made up"), 0); }
static int decode(const uint8_t *data, size_t size, PeImage *out) {
    *out = (PeImage){1, 1, malloc(4)};
    return size == 4 && out->rgba ? (memcpy(out->rgba, data, 4), 0) : (free(out->rgba), -1);
}
static void image_free(PeImage *im) { free(im->rgba); }
static PeHdHandle add(const PeHdPictureRequest *r, char *why, size_t n) {
    (void)why, (void)n;
    assert(r->w == W && r->h == H && r->hd->rgba);
    s_held++, s_is[++s_added] = 1;
    return (PeHdHandle)s_added;
}
static int show(PeHdHandle h) { return s_is[h] && s_show; }
static int select_tile(PeHdHandle h, int tile, unsigned u0, unsigned v0, uint32_t *words) {
    assert(s_is[h] && u0 < 256 && v0 < 256);
    if (s_select_fails && !--s_select_fails) return 0;
    words[0] = (uint32_t)tile, words[1] = u0, words[2] = v0, words[3] = words[4] = 0;
    return PE_HD_SELECT_WORDS;
}
static void release(PeHdHandle h) { assert(s_is[h]), s_is[h] = 0, s_held--; }
static const PeHdKit s_hd_kit = {sizeof s_hd_kit, ready, decode, image_free, add, show, select_tile, release};

const void *pe_service_get(const char *name, int version) {
    return s_kit && !strcmp(name, PE_HD_KIT) && version == PE_HOST_KIT_VERSION ? &s_hd_kit : NULL;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt, s_logs++; }
void pe_hd_host_set_webp(PeHdDecode d) { s_decode = d; }
int pe_hd_host_picture(const char *game, PeHdKind kind, const char *key, PeImage *out) {
    snprintf(s_asked, sizeof s_asked, "%s %d %s", game, (int)kind, key);
    if (!s_has) return 0;
    *out = (PeImage){1, 1, calloc(1, 4)};
    return 1;
}

/* The picture's rectangle at screen (sx, sy), as pe_re_stage.c's picture_quad. */
static RenderTexturedQuad quad(int x0, int y0, int x1, int y1, int sx, int sy) {
    RenderTexturedQuad q;
    memset(&q, 0, sizeof q);
    const int page = x0 < 192 ? 0 : 128;
    q.tag.length = 9;
    q.color.word = 0x2C808080;
    q.tpage = (u16)((VX + page) / 64 | (VY / 256) << 4 | 2 << 7);
    q.x0 = q.x2 = (u16)sx, q.x1 = q.x3 = (u16)(sx + x1 - x0);
    q.y0 = q.y1 = (u16)sy, q.y2 = q.y3 = (u16)(sy + y1 - y0);
    q.u0 = q.u2 = (u8)(x0 - page), q.u1 = q.u3 = (u8)(x1 - page);
    q.v0 = q.v1 = (u8)y0, q.v2 = q.v3 = (u8)y1;
    return q;
}

/* Draws what was linked: each screen place once, with the texel the whole quad has there and its tile. */
static int check(const RenderNativeTag *entry, const RenderTexturedQuad *whole, int px, int py) {
    static unsigned char seen[600][600];
    memset(seen, 0, sizeof seen);
    const int sx = (int16_t)whole->x0, sy = (int16_t)whole->y0, w = whole->u1 - whole->u0, h = whole->v2 - whole->v0;
    const int page_x = (whole->tpage & 15) * 64 - VX;
    int pieces = 0, covered = 0;
    for (uintptr_t at = entry->address; at; at = ((const RenderNativeTag *)at)->address, pieces++) {
        const RenderNativeTag *t = (const RenderNativeTag *)at;
        const uint32_t *words = (const uint32_t *)(t + 1);
        RenderTexturedQuad q;
        assert(t->length == PE_HD_SELECT_WORDS + 9);
        memcpy((uint8_t *)&q + sizeof q.tag, words + PE_HD_SELECT_WORDS, 36);
        assert(q.color.word == whole->color.word && q.tpage == whole->tpage && q.clut == whole->clut);
        assert(q.x2 == q.x0 && q.x3 == q.x1 && q.y1 == q.y0 && q.y3 == q.y2 && q.u2 == q.u0 && q.u3 == q.u1 && q.v1 == q.v0 && q.v3 == q.v2);
        for (int y = (int16_t)q.y0; y < (int16_t)q.y2; y++)
            for (int x = (int16_t)q.x0; x < (int16_t)q.x1; x++) {
                const int u = q.u0 + x - (int16_t)q.x0, v = q.v0 + y - (int16_t)q.y0;
                assert(x >= sx && y >= sy && x < sx + w && y < sy + h && !seen[y - sy][x - sx]++);
                assert(u == whole->u0 + x - sx && v == whole->v0 + y - sy);
                const int ix = px + x - sx, iy = py + y - sy;
                assert(words[0] == (uint32_t)(iy / 16 * (W / 16) + ix / 16));
                assert(words[1] == (uint32_t)(ix / 16 * 16 - page_x) && words[2] == (uint32_t)(iy / 16 * 16));
                covered++;
            }
        assert(q.u1 > q.u0 && q.v2 > q.v0);
    }
    assert(covered == w * h);
    return pieces;
}

static int native(const RenderNativeTag *entry, const RenderTexturedQuad *q) { return entry->address == (uintptr_t)&q->tag; }

int main(void) {
    static uint16_t pix[W * H];
    char why[64];
    s_kit = 0;
    pe_re_hd_start();
    assert(!pe_re_hd_can_draw() && !pe_re_hd_why_not(why, sizeof why) && why[0] && !s_decode);
    pe_re_hd_picture("re2:room/100", 3, pix, W, H, VX, VY);
    assert(!pe_re_hd_ready() && !pe_re_hd_begin(0, 1));
    pe_re_hd_clear();
    s_kit = 1;
    pe_re_hd_start();
    PeImage im;
    assert(s_decode && !s_decode((const uint8_t *)"abcd", 4, &im) && !memcmp(im.rgba, "abcd", 4));
    free(im.rgba);

    pe_re_hd_picture("re2:room/100", 3, pix, W, H, VX, VY);
    assert(pe_re_hd_ready() && s_held == 1 && !strcmp(s_asked, "re2 0 room/100/camera-03"));

    /* the room's two halves, a mask piece, one across tiles, shaken and partly off the screen */
    static const int k[][6] = {{0, 8, 192, 232, 0, 0}, {192, 8, 320, 232, 192, 0}, {33, 50, 34, 51, 33, 42},
                               {15, 31, 50, 81, 15, 23}, {200, 100, 319, 131, 204, 90}, {0, 8, 192, 232, -5, -3}};
    for (int slot = 0; slot < 2; slot++) {
        assert(pe_re_hd_begin(slot, 1));
        for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
            RenderTexturedQuad q = quad(k[i][0], k[i][1], k[i][2], k[i][3], k[i][4], k[i][5]);
            RenderNativeTag entry = {0};
            pe_re_hd_link(&entry, slot, &q);
            const int pieces = check(&entry, &q, k[i][0], k[i][1]);
            assert(i || pieces == 12 * 15);
        }
    }
    /* what was in the frame's list already stays behind it */
    RenderNativeTag before = {0}, entry = {0};
    entry.address = (uintptr_t)&before;
    RenderTexturedQuad q = quad(0, 8, 40, 40, 0, 0);
    pe_re_hd_link(&entry, 0, &q);
    const RenderNativeTag *t = (const RenderNativeTag *)entry.address;
    while (t->address) t = (const RenderNativeTag *)t->address;
    assert(t == &before);

    /* stretched, mirrored, of another page, or a tile that can't be selected half way: as it was */
    RenderTexturedQuad odd[4] = {q, q, q, q};
    odd[0].x1 = odd[0].x3 = 80;
    odd[1].u0 = odd[1].u2 = 40, odd[1].u1 = odd[1].u3 = 0;
    odd[2].tpage = 2 << 7;
    for (int i = 0; i < 4; i++) {
        memset(&entry, 0, sizeof entry);
        s_select_fails = i == 3 ? 4 : 0;
        pe_re_hd_link(&entry, 0, &odd[i]);
        assert(native(&entry, &odd[i]) && !odd[i].tag.address);
    }

    /* not this frame; the game says no, said once; and yes again */
    memset(&entry, 0, sizeof entry);
    assert(!pe_re_hd_begin(0, 0));
    pe_re_hd_link(&entry, 0, &q);
    assert(native(&entry, &q));
    s_ready = s_logs = 0;
    assert(!pe_re_hd_begin(0, 1) && !pe_re_hd_begin(1, 1) && s_logs == 1);
    s_ready = 1, s_show = 0;
    assert(!pe_re_hd_begin(0, 1));
    s_show = 1;
    assert(pe_re_hd_begin(0, 1));

    /* the switch: off and on again with the same room showing */
    s_has = 0, pe_re_hd_again();
    assert(!s_held && !pe_re_hd_ready());
    memset(&entry, 0, sizeof entry);
    pe_re_hd_link(&entry, 0, &q);
    assert(native(&entry, &q));
    s_has = 1, pe_re_hd_again();
    assert(s_held == 1);
    pe_re_hd_picture("re2:room/100", 4, pix, W, H, VX, VY);      /* another view, and back: nothing is read again */
    assert(s_held == 2 && strstr(s_asked, "camera-04"));
    const int added = s_added;
    pe_re_hd_picture("re2:room/100", 3, pix, W, H, VX, VY);
    assert(s_added == added && pe_re_hd_begin(0, 1));
    pix[5] = 1;                                                  /* the same view with another original: not that one */
    pe_re_hd_picture("re2:room/100", 3, pix, W, H, VX, VY);
    assert(s_added == added + 1);
    for (int camera = 5; camera < 15; camera++) {                /* the oldest go, never the one shown */
        pe_re_hd_picture("re2:room/100", camera, pix, W, H, VX, VY);
        assert(s_held <= 6 && pe_re_hd_begin(0, 1));
    }
    const int all = s_added;
    pe_re_hd_picture("re2:room/100", 9, pix, W, H, VX, VY);
    assert(s_added == all && s_held == 6);
    pe_re_hd_picture("re2:room/100", 8, pix, W, H, VX, VY);
    assert(s_added == all + 1);
    s_has = 0;
    pe_re_hd_picture("re2:room/200", 0, pix, W, H, VX, VY);      /* a view the pack hasn't: the original */
    assert(!pe_re_hd_ready() && !pe_re_hd_begin(0, 1) && s_held == 6);
    s_has = 1;

    /* scrolling room picture: top strip above scroll stays native, lower part tiles with shifted v0 */
    pe_re_hd_picture("re2:room/100", 3, pix, W, H, VX, VY);
    pe_re_hd_set_scroll(40);
    assert(pe_re_hd_begin(0, 1));
    RenderTexturedQuad sq = quad(0, 8, 192, 232, 0, 0);
    memset(&entry, 0, sizeof entry);
    pe_re_hd_link(&entry, 0, &sq);
    int native_top = 0, hd_scroll_pieces = 0;
    for (uintptr_t at = entry.address; at; at = ((const RenderNativeTag *)at)->address) {
        const RenderNativeTag *t = (const RenderNativeTag *)at;
        if (t->length == 9) {
            RenderTexturedQuad top;
            memcpy((uint8_t *)&top + sizeof top.tag, t + 1, 36);
            assert(top.v0 == 8 && top.v2 == 40 && top.y0 == 0 && top.y2 == 32);
            native_top++;
        } else {
            assert(t->length == PE_HD_SELECT_WORDS + 9);
            const uint32_t *words = (const uint32_t *)(t + 1);
            RenderTexturedQuad pq;
            memcpy((uint8_t *)&pq + sizeof pq.tag, words + PE_HD_SELECT_WORDS, 36);
            assert(pq.v0 >= 40 && pq.v2 <= 232);
            const int iy = pq.v0 - 40;
            assert(words[0] == (uint32_t)(iy / 16 * (W / 16) + pq.u0 / 16));
            assert(words[2] == (uint32_t)(iy / 16 * 16 + 40));
            hd_scroll_pieces++;
        }
    }
    assert(native_top == 1 && hd_scroll_pieces == 12 * 12);
    /* a quad entirely inside the scrolled-in strip falls back to native */
    RenderTexturedQuad top_only = quad(0, 8, 64, 32, 0, 0);
    memset(&entry, 0, sizeof entry);
    pe_re_hd_link(&entry, 0, &top_only);
    assert(native(&entry, &top_only));
    pe_re_hd_set_scroll(0);

    /* full-screen overlay picture (PE_HD_PICTURE): separate from room, never leaks room HD when missing */
    const int held_before_ov = s_held;
    pe_re_hd_overlay("re2", "picture/deadbeef00000001", pix, W, H, VX, VY);
    assert(pe_re_hd_ready() && s_held == held_before_ov + 1 && !strcmp(s_asked, "re2 3 picture/deadbeef00000001"));
    assert(pe_re_hd_begin(0, 1));
    memset(&entry, 0, sizeof entry);
    pe_re_hd_link(&entry, 0, &q);
    assert(check(&entry, &q, 0, 8) > 0);
    /* missing HD overlay disables HD rather than drawing the underlying room's HD tiles */
    s_has = 0;
    pe_re_hd_overlay("re2", "picture/missing", pix, W, H, VX, VY);
    assert(!pe_re_hd_ready() && !pe_re_hd_begin(0, 1) && s_held == held_before_ov);
    pe_re_hd_overlay_clear();
    assert(pe_re_hd_ready() && pe_re_hd_begin(0, 1));   /* room HD resumes immediately */
    s_has = 1;

    pe_re_hd_clear();
    pe_re_hd_again();
    assert(!s_held);
    puts("pe_re_hd: ok");
    return 0;
}
