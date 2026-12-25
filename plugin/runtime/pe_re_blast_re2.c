/* The Super Tyrant blown apart, by EM2B_SUB.C's numbers (see the header). */
#include "pe_re_blast_re2.h"

#include <math.h>
#include <string.h>

/* PARTS_FLY as the file has it: part, Spd, whether it smokes. Spd_y starts at -200; the rest at 0. */
static const struct { uint8_t part, smokes; } k_flying[PE_RE_BLAST_FLYING] = {
    {1, 1}, {2, 1}, {4, 1}, {6, 1}, {8, 0}, {9, 0}, {10, 0}, {11, 0}, {12, 1}, {14, 1}, {15, 0}, {16, 0}, {17, 0},
    {18, 0}, {19, 0}};
static const uint8_t k_bursting[PE_RE_BLAST_BURSTING] = {0, 3, 5, 7, 13, 20};
enum { SPEED = 200, RISE = -200 };

int pe_re2_blast_smokes(const PeReBlastPart *p) {
    for (int i = 0; i < PE_RE_BLAST_FLYING; i++)
        if (k_flying[i].part == p->part) return k_flying[i].smokes;
    return 0;
}

int32_t pe_re2_burst_push(int far_row, int frame) {
    const int n = frame < 0 ? 1 : frame > 29 ? 30 : frame + 1;
    return far_row ? 3 * n * (61 - n) : n * (61 - n) / 2;
}

static int16_t angle(double y, double x) { return (int16_t)lround(atan2(y, x) * (2048.0 / acos(-1.0))); }

/* SUB.C Rot_add_matrix: the turns about x, y and z that make rotation `m` */
static void turns_of(int16_t m[3][3], int16_t out[3]) {
    const double x = m[0][2], y = m[1][2], z = m[2][2], size = sqrt(x * x + y * y + z * z);
    if (size <= 0) { out[0] = out[1] = out[2] = 0; return; }
    const double up = x / size, a = atan2(-y, z), b = atan2(up, sqrt(up * up < 1 ? 1 - up * up : 0));
    out[0] = angle(-y, z);
    out[1] = angle(up, sqrt(up * up < 1 ? 1 - up * up : 0));
    /* the first column turned back by those two: what is left is the turn about z */
    const double c0 = m[0][0], c1 = m[1][0], c2 = m[2][0];
    const double sa = sin(a), ca = cos(a), sb = sin(b), cb = cos(b);
    out[2] = angle(ca * c1 + sa * c2, cb * c0 + sb * (sa * c1 - ca * c2));
}

static int upside_down(int turn) { return (turn & 0xFFF) >= 0x400 && (turn & 0xFFF) < 0xC00; }

void pe_re2_blast_begin(PeReBlast *b, unsigned slot, const int32_t at[3], int facing, const PeReBlastHost *h) {
    memset(b, 0, sizeof *b);
    b->on = 1, b->slot = (uint8_t)slot, b->facing = (int16_t)facing;
    for (int i = 0; i < PE_RE_BLAST_PARTS; i++) {
        PeReBlastPart *p = &b->part[i];
        const int flies = i < PE_RE_BLAST_FLYING;
        int16_t m[3][3] = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}};
        p->part = flies ? k_flying[i].part : k_bursting[i - PE_RE_BLAST_FLYING];
        p->state = flies ? PE_RE_BLAST_FLIES : PE_RE_BLAST_BURSTS;
        if (flies) {
            p->heading = (int16_t)(h->rnd(h->ctx) << 4);
            p->speed = (int16_t)(SPEED + (int8_t)h->rnd(h->ctx) / 2);
            p->rise = (int16_t)(RISE + (int8_t)h->rnd(h->ctx));
            p->spin = (int16_t)((int8_t)h->rnd(h->ctx) * 2);
        }
        if (h->matrix && h->matrix(h->ctx, p->part, m, p->at)) turns_of(m, p->turn);
        else memcpy(p->at, at, sizeof p->at), p->turn[1] = (int16_t)facing;
        p->turn[2] &= 0xFFF;
        p->over = (uint8_t)upside_down(p->turn[2]);
    }
}

static void fly(PeReBlastPart *p, int facing) {
    p->timer++;
    const int t = p->timer;
    p->rise = (int16_t)(p->rise + 98 * t * t / 20 - 98 * (t - 1) * (t - 1) / 20);
    if (p->at[1] >= 0) {                       /* on the ground (y grows downward): it bounces, and tips to lie flat */
        p->speed /= 20;
        p->rise /= -28;
        p->at[1] = 0;
        p->timer = 0;
        p->turn[2] &= 0xFFF;
        const int z = p->turn[2];
        p->spin_add = z < 0x400 || (z > 0x800 && z < 0xC00) ? 10 : -10;
    }
    p->turn[2] = (int16_t)(p->turn[2] + p->spin);
    p->spin = (int16_t)(p->spin + p->spin_add);
    p->turn[2] &= 0xFFF;
    const int over = upside_down(p->turn[2]);
    if (!p->spin_add) p->over = (uint8_t)over;
    else if (over != p->over) p->spin /= -20;
    for (int flat = 0x400; flat <= 0xC00; flat += 0x800)
        if (p->spin < 10 && p->turn[2] > flat - 10 && p->turn[2] < flat + 10) p->spin = p->spin_add = 0;
    const double a = (int16_t)(facing + p->heading) * (acos(-1.0) / 2048.0);
    p->at[0] += ((int32_t)lround(cos(a) * 4096) * p->speed) >> 12;
    p->at[1] += p->rise;
    p->at[2] += (-(int32_t)lround(sin(a) * 4096) * p->speed) >> 12;
}

void pe_re2_blast_step(PeReBlast *b) {
    if (!b->on) return;
    for (int i = 0; i < PE_RE_BLAST_PARTS; i++) {
        PeReBlastPart *p = &b->part[i];
        if (p->state == PE_RE_BLAST_FLIES) fly(p, b->facing);
        else if (p->state == PE_RE_BLAST_BURSTS && b->frame) p->at[1] -= 10;   /* Free[1]: it drifts up */
    }
    if (b->frame < 30) b->frame++;
}

void pe_re2_blast_burst_over(PeReBlast *b) {
    for (int i = 0; i < PE_RE_BLAST_PARTS; i++)
        if (b->part[i].state == PE_RE_BLAST_BURSTS) b->part[i].state = PE_RE_BLAST_GONE;
}

void pe_re2_blast_rest(PeReBlast *b, int from_x, int from_z, int to_x, int to_z,
                       int (*blocked)(void *ctx, int x, int z), void *ctx) {
    b->dark = 1;
    for (int i = 0; i < PE_RE_BLAST_PARTS; i++) {
        PeReBlastPart *p = &b->part[i];
        if (p->state != PE_RE_BLAST_FLIES) continue;
        p->at[0] += to_x - from_x, p->at[2] += to_z - from_z;
        if (blocked && blocked(ctx, p->at[0], p->at[2])) p->state = PE_RE_BLAST_GONE;
    }
}
