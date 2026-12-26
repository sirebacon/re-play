/* RE2's YOU DIED (DIESPR.C): a 16 x 16 sheet seen from straight below (Camera: eye 240, 1008, 88 looking up), so its
 * place in the scene is its place on screen and its depth its size. pe_re_diedemo_re2.h. */
#include "pe_re_diedemo_re2.h"

#include <stdlib.h>

enum { SIDE = 17, EYE_X = 240, EYE_Y = 1008, EYE_Z = 88 };
enum { DROPS, TREMBLES, RIPPLES, OVER };

typedef struct {
    int step, ctr;                      /* Rno, Free2 */
    int start;                          /* Move_start: the frame the sheet begins to drop */
    int fall, fall_wait;                /* Free4, Free5 */
    int x[SIDE][SIDE], y[SIDE][SIDE], z[SIDE][SIDE], dist[SIDE][SIDE];   /* [column][row] */
    int red[SIDE][SIDE];
    int blood, blood_ctr;               /* Ctr */
    unsigned seed;
} Card;

static int root(int v) {
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

void *pe_re2_die_card_new(int blood) {
    Card *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->fall = 15, c->fall_wait = 1;
    c->start = blood ? 0x34 : 0x16;
    c->blood = blood;
    c->seed = 0x1D1ED;
    for (int col = 0; col < SIDE; col++)
        for (int row = 0; row < SIDE; row++) {
            const int x = col * 30, z = row * 11 + 8;
            c->x[col][row] = x, c->y[col][row] = 0x212, c->z[col][row] = z;
            c->dist[col][row] = root((EYE_X - x) * (EYE_X - x) + (EYE_Z - z) * (EYE_Z - z));
            c->red[col][row] = 0x20;
        }
    return c;
}

static int rnd1(Card *c) {
    c->seed = c->seed * 1103515245u + 12345u;
    return (int)(c->seed >> 16 & 1);
}

static void project(PeReDieQuad *q, int k, int x, int y, int z) {
    int depth = EYE_Y - y;
    if (depth < 1) depth = 1;
    q->x[k] = (int16_t)(160 + (x - EYE_X) * PE_RE_DIE_DISTANCE / depth);
    q->y[k] = (int16_t)(120 + (z - EYE_Z) * PE_RE_DIE_DISTANCE / depth);
}

/* Die_blood_move_main: three splashes, one after another, that run down and thin out over 100 frames */
static void blood(Card *c, PeReDieCard *out) {
    static const struct { int from, frames, square, first, last, dx, dz; } k[3] = {
        {0, 5, 14, 360, 600, 90, 0}, {4, 5, 14, 200, 440, 260, -112}, {9, 3, 10, 160, 320, -270, -84}};
    const int left = 100 - c->blood_ctr;
    if (left < 0) return;
    for (int g = 0; g < 3; g++) {
        const int t = c->blood_ctr - k[g].from;
        if (t <= 0) continue;                               /* (its first frame's red is 0: nothing drawn) */
        int red = t < k[g].frames ? t * 40 : 200;
        const int y = t < k[g].frames ? t * t * k[g].square + k[g].first : k[g].last;
        int blend = -1;
        if (left < 41) blend = left < 20 ? 1 : 0, red = left < 20 ? left * 3 : left * 6;
        for (int row = 0; row < 16; row++)
            for (int col = 0; col < 16; col += 2) {
                PeReDieQuad *q = &out->quad[out->count++];
                int z[4];
                for (int n = 0; n < 4; n++) z[n] = (c->z[col + (n & 1) * 2][row + (n >> 1)] + k[g].dz) * 2;
                if (c->blood_ctr > 20) {
                    int amp = pe_re_die_cos(g * 0x10000 + col * 0x40) + 0x1000 + pe_re_die_cos((g * 7 + col) * 0x100);
                    amp = amp / 320 * (c->blood_ctr - 20);
                    const int way = col >> 1 & 3, a = amp * (row + 1) / 40, b = amp * (row + 2) / 40;
                    const int l = way == 2 ? 3 : 4, r = way == 1 ? 3 : 4;
                    z[0] += a >> l, z[1] += a >> r, z[2] += b >> l, z[3] += b >> r;
                    if (row == 15) z[2] += amp >> 4, z[3] += amp >> 4;
                }
                for (int n = 0; n < 4; n++) {
                    project(q, n, c->x[col + (n & 1) * 2][row + (n >> 1)] + k[g].dx, y, z[n]);
                    q->u[n] = (uint8_t)(col * 16 + (n & 1 ? col == 14 ? 0x1F : 0x20 : 0));
                    q->v[n] = (uint8_t)(0x40 + row * 8 + (n & 2 ? row == 15 ? 7 : 8 : 0));
                    q->rgb[n][0] = (uint8_t)red, q->rgb[n][1] = q->rgb[n][2] = 0;
                }
                q->blend = (int8_t)blend;
            }
    }
    c->blood_ctr++;
}

/* Die_spr_move_main: it drops into place, the red coming up from its middle */
static int drops(Card *c) {
    if (++c->ctr < c->start) return 0;
    for (int col = 0; col < SIDE; col++)
        for (int row = 0; row < SIDE; row++) c->y[col][row] += c->fall;
    if (--c->fall_wait == 0) {
        c->fall_wait = c->fall == 4 ? 3 : c->fall == 3 ? 5 : c->fall == 2 ? 8 : 1;
        if (c->fall) c->fall--;
    }
    for (int col = 0; col < SIDE; col++)
        for (int row = 0; row < SIDE; row++) {
            const int red = c->red[col][row] + (255 - c->dist[col][row]) / 28;
            c->red[col][row] = red > 250 ? 250 : red;
        }
    if (c->ctr > c->start + 48) c->ctr = 0, c->step = TREMBLES;
    return 1;
}

/* Die_spr_move_hold: it trembles and runs downward */
static void trembles(Card *c) {
    for (int col = 1; col < SIDE; col += 2) c->z[col][15] += rnd1(c);
    if (c->ctr & 1)
        for (int col = 0; col < SIDE; col += 2)
            for (int row = 12; row < SIDE; row++) c->z[col][row] += rnd1(c);
}

/* Die_spr_move_erase: rings spread through it from the middle, wider as it goes dark */
static void ripples(Card *c) {
    for (int col = 0; col < SIDE; col++)
        for (int row = 0; row < SIDE; row++) {
            const int d = c->dist[col][row];
            c->y[col][row] = (pe_re_die_sin(d * 0x40 - c->ctr * 0x80) >> 6) * c->ctr / (d * 20 / 255 + 80) + 0x29F;
        }
}

void pe_re2_die_card_step(void *card, PeReDieCard *out) {
    Card *c = card;
    if (!out) return;
    out->count = 0;
    if (!c) return;
    const int step = c->step;
    int shown = 1;
    if (step == DROPS) shown = drops(c);
    else if (step == TREMBLES) trembles(c);
    else if (step == RIPPLES) ripples(c);
    else shown = 0;
    if (c->blood) blood(c, out);                            /* (behind the words: Ot0 + 6) */
    for (int row = 0; shown && row < 16; row++)
        for (int col = 0; col < 16; col++) {
            PeReDieQuad *q = &out->quad[out->count++];
            for (int n = 0; n < 4; n++) {
                const int i = col + (n & 1), j = row + (n >> 1);
                project(q, n, c->x[i][j], c->y[i][j], c->z[i][j]);
                if (step == RIPPLES) {
                    /* each piece keeps its own corners' red: the same everywhere, taken once a frame below */
                    const int red = c->red[i][j] - ((255 - c->dist[i][j]) >> 5);
                    q->rgb[n][0] = (uint8_t)(red < 0 ? 0 : red);
                } else q->rgb[n][0] = (uint8_t)c->red[i][j];
                q->rgb[n][1] = q->rgb[n][2] = 0x20;
                q->u[n] = (uint8_t)(col * 16 + (n & 1 ? col == 15 ? 15 : 16 : 0));
                q->v[n] = (uint8_t)(row * 4 + (n & 2 ? row == 15 ? 3 : 4 : 0));
            }
            q->blend = 1;
        }
    if (step == RIPPLES)
        for (int col = 0; col < SIDE; col++)
            for (int row = 0; row < SIDE; row++) {
                const int red = c->red[col][row] - ((255 - c->dist[col][row]) >> 5);
                c->red[col][row] = red < 0 ? 0 : red & 0xFF;
            }
    if (step == TREMBLES && ++c->ctr >= 61) c->ctr = 0, c->step = RIPPLES;
    if (step == RIPPLES && ++c->ctr > 200) c->ctr = 0, c->step = OVER;
}
