#ifndef RE_HD_REBIRTH_NAME_H
#define RE_HD_REBIRTH_NAME_H
/* The file name HD packs made for Classic REbirth's texture replacement give a picture: a CRC-32 of its 32-bit BGRA
 * pixels, in eight hex digits. Colours are the PS1's 5-bit ones, widened by repeating their high bits; alpha is 255,
 * and a see-through texel is four zeros. */
#include <stddef.h>
#include <stdint.h>

static inline uint32_t rebirth_crc(uint32_t c, const uint8_t *p, size_t n) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int j = 0; j < 8; j++) v = v >> 1 ^ (v & 1 ? 0xEDB88320u : 0);
            table[i] = v;
        }
    for (c = ~c; n--; p++) c = c >> 8 ^ table[(c ^ *p) & 255];
    return ~c;
}

/* v: a PS1 colour, red in the low bits */
static inline void rebirth_pixel(uint8_t px[4], unsigned v) {
    for (int i = 0; i < 3; i++) {
        const unsigned c = v >> (10 - 5 * i) & 31;
        px[i] = (uint8_t)(c << 3 | c >> 2);
    }
    px[3] = 255;
}

/* Doors, room objects and held weapons come by another way in that game: low bits all set, a channel at 0 left at 0, and black
 * see-through whichever black it is. */
static inline void rebirth_pixel_loaded(uint8_t px[4], unsigned v) {
    for (int i = 0; i < 3; i++) {
        const unsigned c = v >> (10 - 5 * i) & 31;
        px[i] = (uint8_t)(c ? c << 3 | 7 : 0);
    }
    px[3] = v & 0x7FFF ? 255 : 0;
}

enum { REBIRTH_STRIP_W = 128, REBIRTH_STRIP_H = 256, REBIRTH_STRIP_BYTES = REBIRTH_STRIP_W * REBIRTH_STRIP_H * 4 };

/* A model's texture goes in strips 128 wide, each in the palette row of its own number (the last there is, past
 * that), filled up to 256 rows with nothing. image: 8-bit, `w` to a row; loaded: a door's or a room object's. */
static inline void rebirth_strip(uint8_t out[REBIRTH_STRIP_BYTES], const uint8_t *image, unsigned w, unsigned h,
                                 unsigned strip, const uint16_t pal[256], int loaded) {
    for (unsigned y = 0; y < REBIRTH_STRIP_H; y++)
        for (unsigned x = strip * REBIRTH_STRIP_W, end = x + REBIRTH_STRIP_W; x < end; x++, out += 4) {
            const unsigned v = y < h && x < w ? pal[image[(size_t)y * w + x]] : 0;
            out[0] = out[1] = out[2] = out[3] = 0;
            if (loaded) rebirth_pixel_loaded(out, v);
            else if (v) {
                rebirth_pixel(out, v);
                if (v == 0x8000) out[2] = 1;            /* solid black: its red is 1 */
            }
        }
}
#endif
