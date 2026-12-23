#ifndef PE_UI_EXTRA_H
#define PE_UI_EXTRA_H
/* PE drawing RE-Play's old branch of the game had and its release hasn't: an image stretched onto a
 * surface (plugin/shim/re_plugin_host.c draws it itself) and a subtitle over the game, which the
 * release can't show yet (unavailable, 0). */
#include "ui/pe_ui.h"
void pe_ui_draw_image(PeSurface *s, float x, float y, float w, float h, const uint8_t *rgba, int iw, int ih);
int pe_ui_gpu_show_caption(const uint8_t *rgba, int w, int h, int up);
void pe_ui_gpu_hide_caption(void);
#endif
