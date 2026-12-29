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
    const int left = x + c->x0, top = y + c->y0;
    if (left < 0 || top < 0 || left + w * zoom > c->w || top + h * zoom > c->h || u < 0 || v < 0 ||
        (unsigned)(u + w) > t->w || (unsigned)(v + h) > t->h) {                         /* cut off somewhere: with care */
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                pe_re_canvas_put(c, x + i * zoom, y + j * zoom, zoom, texel(t, (unsigned)(u + i), (unsigned)(v + j)), tint, clear);
        return;
    }
    uint8_t lit[256][3], known[256] = {0};                            /* each colour worked out once; known: 1 see-through, 2 solid, 3 half */
    const size_t line = (size_t)c->w * 3;
    for (int j = 0; j < h; j++) {
        const uint8_t *from = t->pixels + (size_t)(v + j) * t->stride;
        uint8_t *to = c->rgb + (size_t)(top + j * zoom) * line + (size_t)left * 3;
        for (int i = 0; i < w; i++, to += 3 * zoom) {
            const unsigned at = (unsigned)(u + i), n = t->bits == 8 ? from[at] : from[at / 2] >> (4 * (at & 1)) & 15;
            if (!known[n]) {
                const unsigned colour = pe_le16(t->palette + 2 * n);
                for (int k = 0; k < 3; k++) {
                    const int five = colour >> (5 * k) & 31, eight = (five << 3 | five >> 2) * tint / PE_RE_CANVAS_TINT;
                    lit[n][k] = (uint8_t)(eight > 255 ? 255 : eight);
                }
                known[n] = !colour ? 1 : clear && colour & 0x8000 ? 3 : 2;
            }
            if (known[n] == 1) continue;
            const uint8_t *rgb = lit[n];
            for (int b = 0; b < zoom; b++) {
                uint8_t *d = to + (size_t)b * line;
                for (int a = 0; a < zoom; a++, d += 3) {
                    if (known[n] == 2) d[0] = rgb[0], d[1] = rgb[1], d[2] = rgb[2];
                    else for (int k = 0; k < 3; k++) d[k] = (uint8_t)((d[k] + rgb[k]) / 2);
                }
            }
        }
    }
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

static void rectangle(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b, int half) {
    const int rgb[3] = {r, g, b};
    for (int cy = y + c->y0; cy < y + c->y0 + h; cy++)
        for (int cx = x + c->x0; cx < x + c->x0 + w; cx++) {
            if (cx < 0 || cy < 0 || cx >= c->w || cy >= c->h) continue;
            uint8_t *d = c->rgb + 3 * ((size_t)cy * (size_t)c->w + (size_t)cx);
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)(half ? (d[k] + rgb[k]) / 2 : rgb[k]);
        }
}

void pe_re_canvas_shade(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b) { rectangle(c, x, y, w, h, r, g, b, 1); }
void pe_re_canvas_fill(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b) { rectangle(c, x, y, w, h, r, g, b, 0); }

/* The mean of a picture's pixels u0..u1, v0..v1 (one at least) over what `d` has. */
static void put_mean(uint8_t *d, const uint8_t *rgba, int sw, int u0, int u1, int v0, int v1, const uint8_t *lit) {
    unsigned sum[3] = {0}, alpha = 0, n = 0;
    for (int v = v0; v == v0 || v < v1; v++)
        for (int u = u0; u == u0 || u < u1; u++, n++) {
            const uint8_t *p = rgba + 4 * ((size_t)v * (size_t)sw + (size_t)u);
            for (int k = 0; k < 3; k++) sum[k] += (unsigned)p[k] * p[3];
            alpha += p[3];
        }
    for (int k = 0; alpha && k < 3; k++) d[k] = (uint8_t)((lit[sum[k] / alpha] * alpha + d[k] * (255 * n - alpha)) / (255 * n));
}

void pe_re_canvas_image(PeReCanvas *c, const uint8_t *rgba, int sw, int sh, int x, int y, int w, int h, int tint) {
    uint8_t lit[256];
    if (!rgba || sw <= 0 || sh <= 0 || w <= 0 || h <= 0) return;
    int *across = malloc(((size_t)w + 1) * sizeof *across);           /* where each pixel starts in the picture */
    if (!across) return;
    for (int i = 0; i <= w; i++) across[i] = (int)((int64_t)i * sw / w);
    for (int i = 0; i < 256; i++) lit[i] = (uint8_t)(i * tint / PE_RE_CANVAS_TINT > 255 ? 255 : i * tint / PE_RE_CANVAS_TINT);
    for (int j = 0; j < h; j++) {
        const int cy = y + c->y0 + j, v0 = (int)((int64_t)j * sh / h), v1 = (int)((int64_t)(j + 1) * sh / h);
        if (cy < 0 || cy >= c->h) continue;
        for (int i = 0; i < w; i++) {
            const int cx = x + c->x0 + i, u0 = across[i], u1 = across[i + 1];
            if (cx < 0 || cx >= c->w) continue;
            uint8_t *d = c->rgb + 3 * ((size_t)cy * (size_t)c->w + (size_t)cx);
            const uint8_t *p = rgba + 4 * ((size_t)v0 * (size_t)sw + (size_t)u0);
            if (u1 - u0 > 1 || v1 - v0 > 1 || (p[3] && p[3] < 255)) put_mean(d, rgba, sw, u0, u1, v0, v1, lit);
            else if (p[3]) d[0] = lit[p[0]], d[1] = lit[p[1]], d[2] = lit[p[2]];
        }
    }
    free(across);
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

/* The last canvas shown and the window it made: a screen that blinks has only a few lines to make again */
static struct { int w, h, win_w, win_h; uint8_t *rgb, *rgba; } s_last;

void pe_re_canvas_forget(void) {
    free(s_last.rgb), free(s_last.rgba);
    memset(&s_last, 0, sizeof s_last);
}

/* The canvas's lines that aren't as last time, from *first to before the result; all of them for another window */
static int changed_lines(const PeReCanvas *c, int win_w, int win_h, int *first) {
    const size_t line = (size_t)c->w * 3;
    int a = 0, b = c->h;
    if (s_last.w != c->w || s_last.h != c->h || s_last.win_w != win_w || s_last.win_h != win_h) {
        pe_re_canvas_forget();
        s_last.rgb = malloc((size_t)c->h * line), s_last.rgba = malloc((size_t)win_w * (size_t)win_h * 4);
        if (!s_last.rgb || !s_last.rgba) { pe_re_canvas_forget(); return -1; }
        s_last.w = c->w, s_last.h = c->h, s_last.win_w = win_w, s_last.win_h = win_h;
    } else {
        while (a < b && !memcmp(c->rgb + (size_t)a * line, s_last.rgb + (size_t)a * line, line)) a++;
        while (b > a && !memcmp(c->rgb + (size_t)(b - 1) * line, s_last.rgb + (size_t)(b - 1) * line, line)) b--;
    }
    *first = a;
    return b;
}

int pe_re_canvas_show(const PeReCanvas *c, uint8_t *rgba, int win_w, int win_h) {
    const double scale = fit(win_w, win_h);
    const size_t line = (size_t)win_w * 3;
    int first = 0;
    const int end = changed_lines(c, win_w, win_h, &first);
    if (end < 0) return 0;
    Cover *across = covers(win_w, c->w, scale), *down = covers(win_h, c->h, scale);
    uint8_t *wide = malloc((size_t)c->h * line);                      /* the canvas at the window's width */
    int *same = malloc((size_t)c->h * sizeof *same);                  /* the first of the equal lines a line is one of */
    uint8_t *used = calloc((size_t)c->h, 1);                          /* the canvas lines that window lines to make again take */
    const int ok = across && down && wide && same && used;
    for (int y = 0; ok && y < win_h; y++)
        if (down[y].first < end && down[y].first + down[y].count > first) memset(used + down[y].first, 1, (size_t)down[y].count);
    for (int y = 0; ok && y < c->h; y++) {
        if (!used[y]) continue;
        const uint8_t *from = c->rgb + (size_t)y * (size_t)c->w * 3;
        uint8_t *to = wide + (size_t)y * line;
        same[y] = y;
        if (y && used[y - 1] && !memcmp(from, from - (size_t)c->w * 3, (size_t)c->w * 3)) {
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
    for (int y = 0, made = -1; ok && y < win_h; y++) {
        const Cover *o = &down[y];
        if (o->first >= end || o->first + o->count <= first) continue;
        uint8_t *to = s_last.rgba + (size_t)y * (size_t)win_w * 4;
        const uint8_t *from[SHARES];
        for (int k = 0; k < o->count; k++) from[k] = wide + (size_t)same[o->first + k] * line;
        const int one = same[o->first] == same[o->first + o->count - 1];        /* lines all alike */
        const int again = one && y && made == y - 1 && same[down[y - 1].first] == same[o->first] && same[down[y - 1].first + down[y - 1].count - 1] == same[o->first];
        made = y;
        if (again) {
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
    free(across), free(down), free(wide), free(same), free(used);
    if (!ok) { pe_re_canvas_forget(); return 0; }
    if (end > first) memcpy(s_last.rgb + (size_t)first * (size_t)c->w * 3, c->rgb + (size_t)first * (size_t)c->w * 3, (size_t)(end - first) * (size_t)c->w * 3);
    memcpy(rgba, s_last.rgba, (size_t)win_w * (size_t)win_h * 4);
    return 1;
}
