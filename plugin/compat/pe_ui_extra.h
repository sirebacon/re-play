#ifndef PE_UI_EXTRA_H
#define PE_UI_EXTRA_H
/* An image stretched onto a surface, which the game's own drawing (ui/pe_ui.h) hasn't: the plugin draws it
 * itself (shim/re_ui_image.c). */
#include "ui/pe_ui.h"
void pe_ui_draw_image(PeSurface *s, float x, float y, float w, float h, const uint8_t *rgba, int iw, int ih);
#endif
