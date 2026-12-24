#ifndef PE_RE_SPRITE_H
#define PE_RE_SPRITE_H
/* A PlayStation sprite's texel on a 320 x 240 RGB24 picture. */
#include <stdint.h>

/* The texel scaled by a colour as the PlayStation does (0x80 leaves it as is); a semi-transparent sprite
 * mixes half and half with what's under it, only where the texel's STP bit is set (alpha 128). */
static inline void pe_re_sprite_put(uint8_t *rgb24, int x, int y, const uint8_t *texel, const int tint[3], int blend) {
    if (x < 0 || y < 0 || x >= 320 || y >= 240 || !texel[3]) return;
    uint8_t *d = rgb24 + 3 * (y * 320 + x);
    for (int k = 0; k < 3; k++) {
        int v = texel[k] * tint[k] / 0x80;
        if (v > 255) v = 255;
        d[k] = (uint8_t)(blend && texel[3] < 255 ? (d[k] + v) / 2 : v);
    }
}

#endif
