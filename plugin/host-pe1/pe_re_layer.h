#ifndef PE_RE_LAYER_H
#define PE_RE_LAYER_H
/* PE's overlay has one layer that goes where it is told and lies under its menus (pe_ui_gpu_show_caption). RE-Play has
 * two things for it: what is at the bottom (a subtitle, a message, an item's note, whom to fight: one at a time, their
 * callers see to that) and a line along the top. Alone each goes up as it is; together they are one picture. */
#include <stdint.h>

/* w x h RGBA, premultiplied, centred: `up` pixels above the window's bottom. NULL: none. 1 when it is up. */
int pe_re_layer_low(const uint8_t *rgba, int w, int h, int up);
/* The same from the window's top edge down. */
int pe_re_layer_top(const uint8_t *rgba, int w, int h);
void pe_re_layer_free(void);

typedef struct { uint8_t *rgba; int w, h, up; } PeReLayerPart;
/* Both in one picture for a window win_h tall: in out->rgba, to free(). 0 when they can't be. */
int pe_re_layer_join(const PeReLayerPart *low, const PeReLayerPart *top, int win_h, PeReLayerPart *out);

#endif
