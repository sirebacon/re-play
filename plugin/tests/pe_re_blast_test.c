/* The Super Tyrant blown apart (pe_re_blast_re2.c), against EM2B_SUB.C's and MD_SUB.C's own numbers. */
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_blast_re2.h"

static unsigned s_roll;
static unsigned roll(void *ctx) { (void)ctx; s_roll = s_roll * 73 + 41; return s_roll >> 3 & 0xFF; }
/* turned about x, then y, then z, as RotMatrix does it: here by a quarter about z */
static int quarter(void *ctx, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx;
    static const int16_t z90[3][3] = {{0, -4096, 0}, {4096, 0, 0}, {0, 0, 4096}};
    memcpy(m, z90, sizeof z90);
    t[0] = 100 * (int)part, t[1] = -1500, t[2] = 7;
    return 1;
}
static int left_of_zero(void *ctx, int x, int z) { (void)ctx, (void)z; return x < 0; }

int main(void) {
    /* Bomb_tbl: both rows' ends and middles */
    assert(pe_re2_burst_push(0, 0) == 0x1E && pe_re2_burst_push(0, 9) == 0xFF && pe_re2_burst_push(0, 29) == 0x1D1);
    assert(pe_re2_burst_push(1, 0) == 0xB4 && pe_re2_burst_push(1, 14) == 0x816 && pe_re2_burst_push(1, 29) == 0xAE6);
    const PeReBlastHost h = {NULL, roll, quarter};
    const int32_t at[3] = {0, 0, 0};
    PeReBlast b;
    pe_re2_blast_begin(&b, 3, at, 0x400, &h);
    assert(b.on && b.slot == 3 && b.part[0].part == 1 && b.part[0].at[0] == 100 && b.part[0].turn[2] == 1024);
    assert(b.part[14].part == 19 && b.part[15].part == 0 && b.part[20].part == 20);
    assert(pe_re2_blast_smokes(&b.part[0]) && !pe_re2_blast_smokes(&b.part[4]) && !pe_re2_blast_smokes(&b.part[20]));
    unsigned seen = 0;
    for (int i = 0; i < PE_RE_BLAST_PARTS; i++) assert(!(seen >> b.part[i].part & 1)), seen |= 1u << b.part[i].part;
    int rose = 0;
    for (int f = 0; f < 200; f++) {
        pe_re2_blast_step(&b);
        if (f == 1) assert(b.part[20].at[1] == -1510);     /* a frame apart: it drifts up 10 */
        if (f == 16) pe_re2_blast_burst_over(&b);
        for (int i = 0; i < PE_RE_BLAST_FLYING; i++) rose |= b.part[i].at[1] < -1700;
    }
    assert(rose && b.part[20].state == PE_RE_BLAST_GONE);
    for (int i = 0; i < PE_RE_BLAST_FLYING; i++) {         /* all down, on or about the floor, and nearly still */
        const PeReBlastPart *p = &b.part[i];
        assert(p->state == PE_RE_BLAST_FLIES && p->at[1] > -60 && p->at[1] < 60 && abs(p->speed) < 12);
    }
    const int32_t was = b.part[0].at[0];
    pe_re2_blast_rest(&b, 0, 0, 5000, -20, left_of_zero, NULL);
    assert(b.dark && b.part[0].at[0] == was + 5000 && b.part[0].state == PE_RE_BLAST_FLIES);
    pe_re2_blast_rest(&b, 0, 0, -30000, 0, left_of_zero, NULL);
    assert(b.part[0].state == PE_RE_BLAST_GONE);
    return 0;
}
