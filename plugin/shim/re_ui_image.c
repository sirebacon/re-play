/* An image stretched onto a surface (compat/pe_ui_extra.h), which the game's drawing doesn't have. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "pe_ui_extra.h"

/* An RGBA picture stretched onto a surface, blended as PE's own drawing blends (ui/pe_ui_raster.c on
 * RE-Play's old branch of the game): CPU only, so it lives here. */
static void blend(PeSurface *s, int x, int y, PeColor c, float coverage) {
    const float a = c.a * coverage, keep = 1.0f - a;
    if (x < 0 || y < 0 || x >= s->w || y >= s->h - 1 || a <= 0.0f) return;   /* last row: the solid texel */
    uint8_t *p = s->pixels + ((size_t)y * (size_t)s->w + (size_t)x) * 4u;
    p[0] = (uint8_t)(c.r * a * 255.0f + p[0] * keep + 0.5f);
    p[1] = (uint8_t)(c.g * a * 255.0f + p[1] * keep + 0.5f);
    p[2] = (uint8_t)(c.b * a * 255.0f + p[2] * keep + 0.5f);
    p[3] = (uint8_t)(a * 255.0f + p[3] * keep + 0.5f);
}

void pe_ui_draw_image(PeSurface *s, float x, float y, float w, float h, const uint8_t *rgba, int iw, int ih) {
    enum { SUB = 4 };   /* samples a pixel, each way */
    if (!rgba || iw <= 0 || ih <= 0 || !(w > 0.0f) || !(h > 0.0f)) return;
    for (int iy = (int)floorf(y); iy < (int)ceilf(y + h); iy++) {
        for (int ix = (int)floorf(x); ix < (int)ceilf(x + w); ix++) {
            float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
            for (int k = 0; k < SUB * SUB; k++) {
                const float u = ((float)ix + ((float)(k % SUB) + 0.5f) / SUB - x) / w;
                const float v = ((float)iy + ((float)(k / SUB) + 0.5f) / SUB - y) / h;
                if (u < 0.0f || u >= 1.0f || v < 0.0f || v >= 1.0f) continue;
                const uint8_t *p = rgba + 4 * ((size_t)(v * (float)ih) * (size_t)iw + (size_t)(u * (float)iw));
                const float pa = p[3] / 255.0f;
                r += p[0] / 255.0f * pa, g += p[1] / 255.0f * pa, b += p[2] / 255.0f * pa, a += pa;
            }
            if (a > 0.0f) blend(s, ix, iy, (PeColor){r / a, g / a, b / a, 1.0f}, a / (SUB * SUB));
        }
    }
}
