/* re2-pc-names <Common/bin/ROOMCUT.BIN> <out.tsv>
 *
 * HD packs for the PC version of Resident Evil 2 (through Classic REbirth) name a background by a CRC-32 of the
 * original, as the game showed it: its left 256 x 240 pixels as 32-bit BGRA (5-bit colours widened by repeating
 * their high bits, alpha 255), then 16 rows of zeros. This reads the player's own ROOMCUT.BIN and writes, for each
 * room and camera, that name: "background <tab> room/<room>/camera-<nn> <tab> <8 hex digits>".
 *
 * ROOMCUT.BIN: a table of 32-bit offsets, 16 cameras a room, 32 rooms a stage; an empty slot has no picture. Each
 * picture is packed (LZ77 and Huffman codes, a 4-byte header first) and holds 16-bit pixels, 256 to a row.
 * Everything read is bounded: a damaged file is refused, not trusted. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 256, ROWS = 240, NEED = WIDTH * ROWS * 2, WINDOW = 0x4000, NODES = 512 * 16 };

typedef struct {
    const uint8_t *data;
    size_t size, at;
    int bit, over;                      /* over: read past the end */
} Bits;

typedef struct {
    int16_t child[NODES][2];
    int root;
} Tree;

static int bit(Bits *b) {
    if (b->at >= b->size) return b->over = 1;           /* 1 ends a run of zeros */
    const int v = b->data[b->at] >> (7 - b->bit) & 1;
    if (++b->bit == 8) b->bit = 0, b->at++;
    return v;
}

static int bits(Bits *b, int n) {
    int v = 0;
    while (n-- > 0) v = v * 2 + bit(b);
    return v;
}

/* a number from 1 up: as many zeros as it has bits after the first, then its bits. 0: too long to be one */
static int number(Bits *b) {
    int zeros = 0, v = 1;
    while (!bit(b)) if (++zeros > 15) return 0;
    while (zeros-- > 0) v = v * 2 + bit(b);
    return v;
}

/* Canonical codes from their lengths (0: symbol not used). 0, or -1: not a set of codes. */
static int build(Tree *t, const int *length, int symbols) {
    int count[17] = {0}, code[17] = {0}, made = symbols + 1;
    for (int s = 0; s < symbols; s++) {
        if (length[s] < 0 || length[s] > 16) return -1;
        if (length[s]) count[length[s]]++;
    }
    for (int l = 2; l <= 16; l++) code[l] = (code[l - 1] + count[l - 1]) << 1;
    memset(t->child, -1, sizeof t->child);
    t->root = symbols;
    for (int s = 0; s < symbols; s++) {
        int at = symbols;
        if (!length[s]) continue;
        const int c = code[length[s]]++;
        for (int i = length[s] - 1; i >= 0; i--) {
            int16_t *next = &t->child[at][c >> i & 1];
            if (!i) {
                if (*next >= 0) return -1;
                *next = (int16_t)s;
            } else {
                if (*next < 0) {
                    if (made >= NODES) return -1;
                    *next = (int16_t)made++;
                }
                if (*next < symbols) return -1;
                at = *next;
            }
        }
    }
    return 0;
}

static int symbol(Bits *b, const Tree *t) {
    int at = t->root;
    do at = t->child[at][bit(b)]; while (at >= t->root && !b->over);
    return b->over ? -1 : at;
}

static int short_tree(Bits *b, Tree *t) {
    int length[16], last = 0;
    for (int i = 0; i < 16; i++) {
        if (bit(b)) last ^= number(b);
        length[i] = last;
    }
    return build(t, length, 16);
}

static int long_tree(Bits *b, const Tree *deltas, Tree *t) {
    int length[512], last = 0;
    int coded = bit(b);
    for (int i = 0; i < 512; coded = !coded) {
        int run = number(b);
        if (!run || run > 512 - i) return -1;
        while (run-- > 0) {
            const int d = coded ? symbol(b, deltas) : 0;
            if (d < 0) return -1;
            length[i++] = last ^= d;
        }
    }
    return build(t, length, 512);
}

/* The first NEED bytes of a packed picture. 0, or -1. */
static int unpack(const uint8_t *data, size_t size, uint8_t *out) {
    static Tree deltas, tokens, distances;
    Bits b = {data, size, 4, 0, 0};
    size_t n = 0;
    while (n < NEED) {
        int left = bits(&b, 8);
        left |= bits(&b, 8) << 8;
        if (!left || b.over || short_tree(&b, &deltas) || long_tree(&b, &deltas, &tokens) || short_tree(&b, &distances))
            return -1;
        while (left-- > 0 && n < NEED) {
            const int s = symbol(&b, &tokens);
            if (s < 0) return -1;
            if (s < 256) { out[n++] = (uint8_t)s; continue; }
            const int k = symbol(&b, &distances);
            if (k < 0) return -1;
            const size_t back = ((size_t)(k ? bits(&b, k - 1) + (1 << (k - 1)) : 0) & (WINDOW - 1)) + 1;
            for (int run = s - 253; run > 0 && n < NEED; run--, n++) out[n] = n >= back ? out[n - back] : 0;
        }
        if (b.over) return -1;
    }
    return 0;
}

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) {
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

static uint32_t name_of(const uint8_t *raw) {
    static const uint8_t zeros[WIDTH * 4 * 16];
    uint32_t c = 0;
    for (int i = 0; i < WIDTH * ROWS; i++) {
        const unsigned v = raw[2 * i] | (unsigned)raw[2 * i + 1] << 8;
        const unsigned r = v & 31, g = v >> 5 & 31, b = v >> 10 & 31;
        const uint8_t px[4] = {(uint8_t)(b << 3 | b >> 2), (uint8_t)(g << 3 | g >> 2), (uint8_t)(r << 3 | r >> 2), 255};
        c = crc(c, px, 4);
    }
    return crc(c, zeros, sizeof zeros);
}

static uint32_t u32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int main(int argc, char **argv) {
    static uint8_t raw[NEED];
    if (argc != 3) return fprintf(stderr, "usage: re2-pc-names <Common/bin/ROOMCUT.BIN> <out.tsv>\n"), 2;
    FILE *f = fopen(argv[1], "rb");
    long size = -1;
    if (f && !fseek(f, 0, SEEK_END)) size = ftell(f);
    uint8_t *data = size >= 4 && size < 1L << 28 ? malloc((size_t)size) : NULL;
    if (!data || fseek(f, 0, SEEK_SET) || fread(data, 1, (size_t)size, f) != (size_t)size)
        return fprintf(stderr, "can't read %s\n", argv[1]), 1;
    fclose(f);
    const uint32_t slots = u32(data) / 4;
    if (!slots || slots > 16 * 32 * 9 || slots * 4 > (uint32_t)size) return fprintf(stderr, "not a ROOMCUT.BIN\n"), 1;
    FILE *out = fopen(argv[2], "w");
    if (!out) return fprintf(stderr, "can't write %s\n", argv[2]), 1;
    int done = 0, bad = 0;
    fprintf(out, "# kind\tkey\tthe pack's file name\n");
    for (uint32_t i = 0; i < slots; i++) {
        const uint32_t from = u32(data + 4 * i), to = i + 1 < slots ? u32(data + 4 * i + 4) : (uint32_t)size;
        const uint32_t room = i / 16;
        if (from == to) continue;
        if (from > to || to > (uint32_t)size || to - from < 8 || unpack(data + from, to - from, raw)) {
            fprintf(stderr, "room %x%02x camera %u: can't be unpacked\n", room / 32 + 1, room % 32, i % 16);
            bad++;
            continue;
        }
        fprintf(out, "background\troom/%x%02x/camera-%02u\t%08X\n", room / 32 + 1, room % 32, i % 16, name_of(raw));
        done++;
    }
    free(data);
    if (fclose(out)) return fprintf(stderr, "can't write %s\n", argv[2]), 1;
    printf("%d pictures named, %d not readable\n", done, bad);
    return bad ? 1 : 0;
}
