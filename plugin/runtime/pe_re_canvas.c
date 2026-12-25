/* A PlayStation screen for a skin to draw on (pe_re_canvas.h). */
#include "pe_re_canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_bytes.h"
#include "pe_imp_pictures.h"

/* Window pixels to one canvas pixel. */
static double fit(int win_w, int win_h) {
    const double x = win_w / (double)PE_RE_CANVAS_WIDE, y = win_h / (double)PE_RE_CANVAS_TALL;
    return (x < y ? x : y) / PE_RE_CANVAS_ZOOM;
}

static int beside(int win, int screen, double scale) { return (int)ceil((win / scale - screen * PE_RE_CANVAS_ZOOM) * 0.5 - 1e-6); }

int pe_re_canvas_open(PeReCanvas *c, int win_w, int win_h) {
    memset(c, 0, sizeof *c);
    if (win_w <= 0 || win_h <= 0 || win_w > 16 * win_h || win_h > 16 * win_w) return 0;
    const double scale = fit(win_w, win_h);
    c->x0 = beside(win_w, PE_RE_CANVAS_WIDE, scale), c->y0 = beside(win_h, PE_RE_CANVAS_TALL, scale);
    c->w = PE_RE_CANVAS_WIDE * PE_RE_CANVAS_ZOOM + 2 * c->x0, c->h = PE_RE_CANVAS_TALL * PE_RE_CANVAS_ZOOM + 2 * c->y0;
    c->rgb = calloc((size_t)c->w * (size_t)c->h, 3);
    return c->rgb != NULL;
}

void pe_re_canvas_close(PeReCanvas *c) {
    free(c->rgb);
    memset(c, 0, sizeof *c);
}

int pe_re_texture(PeReTexture *t, const uint8_t *tim, uint32_t size, unsigned palette) {
    memset(t, 0, sizeof *t);
    if (!tim || !pe_imp_tim_size(tim, size)) return 0;
    const uint32_t flags = pe_le32(tim + 4), colours = (flags & 3) ? 256 : 16;
    if (!(flags & 8) || (flags & 3) > 1) return 0;
    const uint32_t bytes = pe_le32(tim + 8);
    if ((palette + 1) * colours * 2 > bytes - 12) return 0;
    const uint8_t *image = tim + 8 + bytes;
    t->palette = tim + 20 + 2 * colours * palette, t->pixels = image + 12;
    t->bits = colours == 256 ? 8 : 4;
    t->stride = 2u * pe_le16(image + 8), t->w = t->stride * 8 / t->bits, t->h = pe_le16(image + 10);
    return 1;
}

static unsigned texel(const PeReTexture *t, unsigned u, unsigned v) {
    if (u >= t->w || v >= t->h) return 0;
    const uint8_t *line = t->pixels + (size_t)v * t->stride;
    const unsigned at = t->bits == 8 ? line[u] : line[u / 2] >> (4 * (u & 1)) & 15;
    return pe_le16(t->palette + 2 * at);
}

void pe_re_canvas_put(PeReCanvas *c, int x, int y, int zoom, unsigned colour, int tint, int clear) {
    if (!colour) return;
    int rgb[3];
    for (int k = 0; k < 3; k++) {
        const int five = colour >> (5 * k) & 31, eight = (five << 3 | five >> 2) * tint / PE_RE_CANVAS_TINT;
        rgb[k] = eight > 255 ? 255 : eight;
    }
    const int half = clear && colour & 0x8000;
    for (int cy = y + c->y0; cy < y + c->y0 + zoom; cy++)
        for (int cx = x + c->x0; cx < x + c->x0 + zoom; cx++) {
            if (cx < 0 || cy < 0 || cx >= c->w || cy >= c->h) continue;
            uint8_t *d = c->rgb + 3 * ((size_t)cy * (size_t)c->w + (size_t)cx);
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)(half ? (d[k] + rgb[k]) / 2 : rgb[k]);
        }
}

void pe_re_canvas_sprite(PeReCanvas *c, const PeReTexture *t, int u, int v, int w, int h, int x, int y, int zoom, int tint, int clear) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            pe_re_canvas_put(c, x + i * zoom, y + j * zoom, zoom, texel(t, (unsigned)(u + i), (unsigned)(v + j)), tint, clear);
}

void pe_re_canvas_tiles(PeReCanvas *c, const PeReTexture *t, int u, int v, int w, int h) {
    const int z = PE_RE_CANVAS_ZOOM, wide = w * z, tall = h * z;
    for (int y = -((c->y0 + tall - 1) / tall) * tall; y < c->h - c->y0; y += tall)
        for (int x = -((c->x0 + wide - 1) / wide) * wide; x < c->w - c->x0; x += wide) {
            if (x >= 0 && y >= 0 && (x || y)) continue;               /* copied below from the one at the corner */
            pe_re_canvas_sprite(c, t, u, v, w, h, x, y, z, PE_RE_CANVAS_TINT, 0);
        }
    for (int y = 0; y < c->h - c->y0; y++) {
        uint8_t *to = c->rgb + 3 * ((size_t)(y + c->y0) * (size_t)c->w + (size_t)c->x0);
        const size_t all = (size_t)(c->w - c->x0) * 3, one = (size_t)wide * 3;
        if (y >= tall) memcpy(to, to - (size_t)tall * (size_t)c->w * 3, all);
        else for (size_t at = one; at < all; at += one) memcpy(to + at, to, all - at < one ? all - at : one);
    }
}

void pe_re_canvas_shade(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b) {
    const int rgb[3] = {r, g, b};
    for (int cy = y + c->y0; cy < y + c->y0 + h; cy++)
        for (int cx = x + c->x0; cx < x + c->x0 + w; cx++) {
            if (cx < 0 || cy < 0 || cx >= c->w || cy >= c->h) continue;
            uint8_t *d = c->rgb + 3 * ((size_t)cy * (size_t)c->w + (size_t)cx);
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)((d[k] + rgb[k]) / 2);
        }
}

/* Which canvas pixels a window pixel covers, and how much of it each: shares of 256. */
enum { SHARES = 18 };
typedef struct { int first, count; uint16_t share[SHARES]; } Cover;

static Cover *covers(int win, int canvas, double scale) {
    Cover *all = malloc((size_t)win * sizeof *all);
    for (int i = 0; all && i < win; i++) {
        Cover *o = &all[i];
        const double step = 1 / scale, from = canvas * 0.5 + (i - win * 0.5) * step, to = from + step;
        int first = (int)floor(from + 1e-9), last = (int)ceil(to - 1e-9) - 1, left = 256, most = 0;
        first = first < 0 ? 0 : first >= canvas ? canvas - 1 : first;
        last = last < first ? first : last >= canvas ? canvas - 1 : last;
        if (last - first >= SHARES) last = first + SHARES - 1;
        o->first = first, o->count = last - first + 1;
        for (int k = 0; k < o->count; k++) {
            const double a = fmax(from, first + k), b = fmin(to, first + k + 1);
            o->share[k] = (uint16_t)(b > a ? (b - a) * scale * 256 : 0);
            left -= o->share[k];
            if (o->share[k] > o->share[most]) most = k;
        }
        o->share[most] = (uint16_t)(o->share[most] + left);          /* rounding: they make up the whole */
    }
    return all;
}

int pe_re_canvas_show(const PeReCanvas *c, uint8_t *rgba, int win_w, int win_h) {
    const double scale = fit(win_w, win_h);
    const size_t line = (size_t)win_w * 3;
    Cover *across = covers(win_w, c->w, scale), *down = covers(win_h, c->h, scale);
    uint8_t *wide = malloc((size_t)c->h * line);                      /* the canvas at the window's width */
    int *same = malloc((size_t)c->h * sizeof *same);                  /* the first of the equal lines a line is one of */
    const int ok = across && down && wide && same;
    for (int y = 0; ok && y < c->h; y++) {
        const uint8_t *from = c->rgb + (size_t)y * (size_t)c->w * 3;
        uint8_t *to = wide + (size_t)y * line;
        same[y] = y;
        if (y && !memcmp(from, from - (size_t)c->w * 3, (size_t)c->w * 3)) {
            same[y] = same[y - 1];
            continue;
        }
        for (int x = 0; x < win_w; x++, to += 3) {
            const Cover *o = &across[x];
            const uint8_t *p = from + 3 * (size_t)o->first;
            if (o->count == 1) { memcpy(to, p, 3); continue; }
            unsigned sum[3] = {128, 128, 128};
            for (int k = 0; k < o->count; k++, p += 3)
                for (int j = 0; j < 3; j++) sum[j] += p[j] * o->share[k];
            for (int j = 0; j < 3; j++) to[j] = (uint8_t)(sum[j] >> 8);
        }
    }
    for (int y = 0; ok && y < win_h; y++) {
        const Cover *o = &down[y];
        uint8_t *to = rgba + (size_t)y * (size_t)win_w * 4;
        const uint8_t *from[SHARES];
        for (int k = 0; k < o->count; k++) from[k] = wide + (size_t)same[o->first + k] * line;
        const int one = same[o->first] == same[o->first + o->count - 1];        /* lines all alike */
        if (one && y && same[down[y - 1].first] == same[o->first] && same[down[y - 1].first + down[y - 1].count - 1] == same[o->first]) {
            memcpy(to, to - (size_t)win_w * 4, (size_t)win_w * 4);
            continue;
        }
        for (size_t x = 0; x < line; x += 3, to += 4) {
            for (size_t j = x; j < x + 3; j++) {
                unsigned sum = 128;
                for (int k = 0; !one && k < o->count; k++) sum += from[k][j] * o->share[k];
                to[j - x] = one ? from[0][j] : (uint8_t)(sum >> 8);
            }
            to[3] = 255;
        }
    }
    free(across), free(down), free(wide), free(same);
    return ok;
}
