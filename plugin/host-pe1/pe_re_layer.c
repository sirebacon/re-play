/* See pe_re_layer.h. */
#include <stdlib.h>
#include <string.h>

#include "pe_re_layer.h"
#include "ui/pe_ui.h"

static PeReLayerPart s_low, s_top;

static int keep(PeReLayerPart *p, const uint8_t *rgba, int w, int h, int up) {
    if (!rgba || w <= 0 || h <= 0) { free(p->rgba), *p = (PeReLayerPart){0}; return 0; }
    const size_t size = (size_t)w * (size_t)h * 4;
    if (!p->rgba || (size_t)p->w * (size_t)p->h * 4 != size) {
        free(p->rgba);
        p->rgba = malloc(size);
        if (!p->rgba) { *p = (PeReLayerPart){0}; return 0; }
    }
    memcpy(p->rgba, rgba, size);
    p->w = w, p->h = h, p->up = up;
    return 1;
}

static void put(const PeReLayerPart *out, const PeReLayerPart *p, int y) {
    const int left = (out->w - p->w) / 2;
    for (int line = 0; line < p->h && y + line < out->h; line++)
        if (y + line >= 0) memcpy(out->rgba + ((size_t)(y + line) * (size_t)out->w + (size_t)left) * 4, p->rgba + (size_t)line * (size_t)p->w * 4, (size_t)p->w * 4);
}

int pe_re_layer_join(const PeReLayerPart *low, const PeReLayerPart *top, int win_h, PeReLayerPart *out) {
    *out = (PeReLayerPart){.w = low->w > top->w ? low->w : top->w, .h = win_h - low->up, .up = low->up};
    if (out->h < low->h || out->h < top->h) return 0;
    out->rgba = calloc((size_t)out->w * (size_t)out->h, 4);
    if (!out->rgba) return 0;
    put(out, low, out->h - low->h);
    put(out, top, 0);
    return 1;
}

static int show(void) {
    int w = 0, h = 0;
    if (!s_low.rgba && !s_top.rgba) { pe_ui_gpu_hide_caption(); return 0; }
    if (!s_top.rgba) return pe_ui_gpu_show_caption(s_low.rgba, s_low.w, s_low.h, s_low.up);
    if (!pe_ui_gpu_window_size(&w, &h) || s_top.h > h) return 0;
    if (!s_low.rgba) return pe_ui_gpu_show_caption(s_top.rgba, s_top.w, s_top.h, h - s_top.h);
    PeReLayerPart both;
    if (!pe_re_layer_join(&s_low, &s_top, h, &both)) return pe_ui_gpu_show_caption(s_low.rgba, s_low.w, s_low.h, s_low.up);
    const int up = pe_ui_gpu_show_caption(both.rgba, both.w, both.h, both.up);
    free(both.rgba);
    return up;
}

int pe_re_layer_low(const uint8_t *rgba, int w, int h, int up) {
    const int kept = keep(&s_low, rgba, w, h, up);
    return show() && kept;
}

int pe_re_layer_top(const uint8_t *rgba, int w, int h) {
    const int kept = keep(&s_top, rgba, w, h, 0);
    return show() && kept;
}

void pe_re_layer_free(void) {
    keep(&s_low, NULL, 0, 0, 0), keep(&s_top, NULL, 0, 0, 0);
    pe_ui_gpu_hide_caption();
}
