/* The parts of the results screen every game shares (pe_re_results.h). */
#include "pe_re_results.h"

#include <stdlib.h>
#include <string.h>

enum { W = PE_RE_RESULTS_W, H = PE_RE_RESULTS_H, SIDE_MAX = 16384 };

void pe_re_results_middle(unsigned win_w, unsigned win_h, unsigned *x, unsigned *y, unsigned *w, unsigned *h) {
    *w = win_w, *h = win_h;
    if (win_w * 3 > win_h * 4) *w = win_h * 4 / 3; else *h = win_w * 3 / 4;
    *x = (win_w - *w) / 2, *y = (win_h - *h) / 2;
}

/* One way of a resize: `count` pixels made from `size` starting at `from`. Each is the average of what it covers, or a
 * mix of the two nearest where the picture is stretched. */
typedef struct { unsigned first, n; float *weight; } Taps;
static Taps *taps(unsigned from, unsigned size, unsigned count) {
    const float step = (float)size / (float)count, reach = step > 1.0f ? step : 1.0f;
    const unsigned most = (unsigned)(2.0f * reach) + 3;
    Taps *t = malloc(count * (sizeof *t + most * sizeof(float)));
    if (!t) return NULL;
    float *weights = (float *)(t + count);
    for (unsigned i = 0; i < count; i++) {
        const float at = ((float)i + 0.5f) * step - 0.5f;
        int first = (int)(at - reach + 1.0f), last = (int)(at + reach);
        if (first < 0) first = 0;
        if (last > (int)size - 1) last = (int)size - 1;
        if (first > last) first = last;
        t[i] = (Taps){from + (unsigned)first, 0, weights + (size_t)i * most};
        float sum = 0;
        for (int k = first; k <= last && t[i].n < most; k++) {
            const float away = (float)k > at ? (float)k - at : at - (float)k, v = 1.0f - away / reach;
            sum += t[i].weight[t[i].n++] = v > 0 ? v : 0;
        }
        if (sum <= 0) t[i].weight[0] = sum = 1.0f;
        for (unsigned k = 0; k < t[i].n; k++) t[i].weight[k] /= sum;
    }
    return t;
}

uint8_t *pe_re_results_fit(const uint8_t *rgba, unsigned w, unsigned h, unsigned win_w, unsigned win_h) {
    if (!rgba || !w || !h || !win_w || !win_h || w > SIDE_MAX || h > SIDE_MAX || win_w > SIDE_MAX || win_h > SIDE_MAX) return NULL;
    /* the shape shown, sw : sh: the picture's, but no wider than the window and no narrower than 4:3 */
    unsigned sw = w, sh = h;
    if (sw * win_h > win_w * sh) sw = win_w, sh = win_h;
    if (sw * 3 < sh * 4) sw = 4, sh = 3;
    unsigned cw = w, ch = h, dw = win_w, dh = win_h;      /* the piece of the picture, and its place */
    if ((uint64_t)w * sh > (uint64_t)h * sw) cw = (unsigned)((uint64_t)h * sw / sh); else ch = (unsigned)((uint64_t)w * sh / sw);
    if ((uint64_t)win_w * sh > (uint64_t)win_h * sw) dw = (unsigned)((uint64_t)win_h * sw / sh); else dh = (unsigned)((uint64_t)win_w * sh / sw);
    if (!cw) cw = 1;
    if (!ch) ch = 1;
    if (!dw) dw = 1;
    if (!dh) dh = 1;
    Taps *across = taps((w - cw) / 2, cw, dw), *down = taps((h - ch) / 2, ch, dh);
    uint8_t *out = calloc((size_t)win_w * win_h, 4);
    float *rows = malloc((size_t)dw * ch * 3 * sizeof *rows);      /* the piece, its width done */
    if (across && down && out && rows) {
        const unsigned top = (h - ch) / 2, left = (win_w - dw) / 2, above = (win_h - dh) / 2;
        for (size_t i = 3; i < (size_t)win_w * win_h * 4; i += 4) out[i] = 255;
        for (unsigned y = 0; y < ch; y++)
            for (unsigned x = 0; x < dw; x++) {
                float sum[3] = {0};
                const uint8_t *p = rgba + 4 * ((size_t)(top + y) * w + across[x].first);
                for (unsigned k = 0; k < across[x].n; k++, p += 4)
                    for (int c = 0; c < 3; c++) sum[c] += across[x].weight[k] * (float)p[c] * (float)p[3] / 255.0f;
                memcpy(rows + ((size_t)y * dw + x) * 3, sum, sizeof sum);
            }
        for (unsigned y = 0; y < dh; y++)
            for (unsigned x = 0; x < dw; x++) {
                uint8_t *o = out + 4 * ((size_t)(above + y) * win_w + left + x);
                for (int c = 0; c < 3; c++) {
                    float sum = 0.5f;
                    for (unsigned k = 0; k < down[y].n; k++)
                        sum += down[y].weight[k] * rows[((size_t)(down[y].first - top + k) * dw + x) * 3 + (size_t)c];
                    o[c] = sum > 255.0f ? 255 : (uint8_t)sum;
                }
            }
    } else free(out), out = NULL;
    free(across), free(down), free(rows);
    return out;
}

void pe_re_results_words(uint8_t *window, unsigned win_w, unsigned win_h, const uint8_t *page, const uint8_t *bare) {
    unsigned left, top, mw, mh;
    static uint8_t word[H + 1][W + 1];             /* 1: a letter's pixel; the last row and column stay 0 */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) word[y][x] = memcmp(page + 3 * (y * W + x), bare + 4 * (y * W + x), 3) != 0;
    pe_re_results_middle(win_w, win_h, &left, &top, &mw, &mh);
    for (unsigned y = 0; y < mh; y++) {
        float fy = ((float)y + 0.5f) * H / (float)mh - 0.5f;
        if (fy < 0) fy = 0;
        const int y0 = (int)fy;
        for (unsigned x = 0; x < mw; x++) {
            float fx = ((float)x + 0.5f) * W / (float)mw - 0.5f;
            if (fx < 0) fx = 0;
            const int x0 = (int)fx;
            if (!(word[y0][x0] | word[y0][x0 + 1] | word[y0 + 1][x0] | word[y0 + 1][x0 + 1])) continue;
            float all = 0, sum[3] = {0};
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++) {
                    if (!word[y0 + j][x0 + i]) continue;
                    const float v = (i ? fx - (float)x0 : 1 - fx + (float)x0) * (j ? fy - (float)y0 : 1 - fy + (float)y0);
                    const uint8_t *p = page + 3 * ((y0 + j) * W + x0 + i);
                    all += v;
                    for (int c = 0; c < 3; c++) sum[c] += v * (float)p[c];
                }
            uint8_t *o = window + 4 * ((size_t)(top + y) * win_w + left + x);
            for (int c = 0; c < 3; c++) o[c] = (uint8_t)((float)o[c] * (1 - all) + sum[c] + 0.5f);
        }
    }
}
