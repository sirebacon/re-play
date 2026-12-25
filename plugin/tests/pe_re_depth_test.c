/* The shared depth rule (mods/pe_re_play/pe_re_depth.h) against PE1's own: a room's foreground mask and
 * Aya's model, both at known camera depths, land on the right sides of each other in PE1's ordering
 * table, at every room scale, so she passes behind a foreground object and in front of it as the room
 * says. Smaller steps draw later (nearer). */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "pe_re_shadow.h"
#include "pe_re_depth_pe1.h"   /* host-pe1/ here; hosts/pe1/ in the game */

/* Aya's face at camera depth z_re (RE units), as PE1 sees it: host units at each corner, a little apart. */
static int aya_quad_step(double z_re, double re_per_pe) {
    const int z = (int)(z_re / re_per_pe);
    return pe_re_pe1_quad_step(z - 3, z + 1, z + 2, z);
}
static int aya_tri_step(double z_re, double re_per_pe) {
    const int z = (int)(z_re / re_per_pe);
    return pe_re_pe1_tri_step(z - 2, z + 1, z + 1);
}

static void test_mask_against_aya(void) {
    static const double scales[] = {1, 1.5, 3, 7.25, 16, 40};
    for (unsigned s = 0; s < sizeof scales / sizeof *scales; s++) {
        const double k = scales[s];
        const PeReDepth d = pe_re_depth_pe1(k);
        for (unsigned stored = 40; stored < 4000; stored += 37) {
            const int mask = pe_re_depth_mask_step(&d, stored, PE_RE_MASK_UNIT_RE2);
            const double z = (double)stored * PE_RE_MASK_UNIT_RE2;      /* the mask's camera depth */
            if (mask < 0 || mask == d.first) continue;                  /* behind the backdrop, or clamped near */
            /* two steps' worth either side: well behind it, well in front of it */
            const double gap = 2.0 * PE_RE_PE1_Z_PER_STEP * k + 8 * k;
            if (z - gap > 0) {
                assert(aya_quad_step(z - gap, k) < mask);
                assert(aya_tri_step(z - gap, k) < mask);
            }
            if (pe_re_depth_at(&d, z + gap) < PE_RE_PE1_BACKDROP) {
                assert(aya_quad_step(z + gap, k) > mask);
                assert(aya_tri_step(z + gap, k) > mask);
            }
            /* at the same depth they share a step or sit next to each other, never further apart */
            const int same = aya_quad_step(z, k) - mask;
            assert(same >= -1 && same <= 1);
        }
    }
}

static void test_edges(void) {
    const PeReDepth d = pe_re_depth_pe1(3);
    assert(d.first == 8 && d.last == 4094);
    assert(pe_re_depth_mask_step(&d, 0, PE_RE_MASK_UNIT_RE2) == 8);              /* never in the field's top layers */
    assert(pe_re_depth_mask_step(&d, 1, PE_RE_MASK_UNIT_RE2) == 8);
    /* 4094 steps at scale 3: 4094 * 4 * 3 RE units = 1535.25 stored */
    assert(pe_re_depth_mask_step(&d, 1535, PE_RE_MASK_UNIT_RE2) == 4093);
    assert(pe_re_depth_mask_step(&d, 1536, PE_RE_MASK_UNIT_RE2) == -1);         /* the backdrop's step: not drawn */
    assert(pe_re_depth_at(&d, 12.0) == 1.0);
    /* the old rule: stored * 8 / scale */
    for (unsigned stored = 0; stored < 1536; stored++) {
        const int old = (int)(stored * 8 / 3.0);
        assert(pe_re_depth_mask_step(&d, stored, PE_RE_MASK_UNIT_RE2) == (old > 7 ? old : 8));
    }
}

/* RE2's own numbers for a face: gte_avsz3 / avsz4, then its ordering table entry, z >> 3 */
static void test_face_depth(void) {
    const double quad[4] = {4000, 4000, 8000, 8000}, tri[3] = {4000, 4000, 8000}, odd[4] = {-50, 70000, 0, 0};
    assert(pe_re_depth_z(quad, 4) == 1500);          /* 24000 * 256 >> 12: one depth for the whole quad */
    assert(pe_re_depth_z(tri, 3) == 1332);           /* 16000 * 341 >> 12 */
    assert(pe_re_depth_z(odd, 4) == 4095);           /* corners behind the camera and past the far end */
}

/* Same RE2 step: a mask, then the host's own actor, then what RE-Play links. Next step: all behind. */
static void test_face_order(void) {
    static const double scales[] = {1, 2.8, 3, 4.5, 7.25};
    for (unsigned s = 0; s < sizeof scales / sizeof *scales; s++) {
        const double k = scales[s];
        const PeReDepth d = pe_re_depth_pe1(k);
        for (int z = 64; z < 0x1FF8 && pe_re_depth_at(&d, z * 4.0 + 64) < d.last; z += 5) {
            const int at = pe_re_depth_z_step(&d, z), unit = z >> 3;
            if (at == d.first) continue;
            assert(at > pe_re_depth_mask_step(&d, (unsigned)unit, PE_RE_MASK_UNIT_RE2));       /* behind its unit's mask */
            assert(at <= pe_re_depth_mask_step(&d, (unsigned)unit + 1, PE_RE_MASK_UNIT_RE2));  /* not past the next one's */
            assert(at == pe_re_depth_z_step(&d, unit << 3));                                   /* one step a unit */
            assert(at < pe_re_depth_z_step(&d, z + 8));
            for (int in = 0; in < 32; in++)                                                    /* her face anywhere in the unit */
                assert((int)((unit * 32 + in) / k) >> 2 <= at);
        }
    }
    const PeReDepth d = pe_re_depth_pe1(3);
    assert(pe_re_depth_z_step(&d, -1) == d.first && pe_re_depth_z_step(&d, 0x7FFF) == 1024 * 32 / 12);
}

static void test_back_faces(void) {
    const double a[2] = {10, 10}, b[2] = {20, 10}, c[2] = {10, 20};
    assert(!pe_re_face_turned_away(a, b, c) && pe_re_face_turned_away(a, c, b) && !pe_re_face_turned_away(a, a, b));
}

/* However it is cut, a shadow covers the same oval and is as dark at every point */
static void test_shadow_cut(void) {
    static const int halves[][2] = {{500, 600}, {1600, 1600}, {1800, 1500}, {30, 900}, {256, 128}, {1, 1}};
    static PeReShadowCut whole, tiles;
    int most = 0;
    for (unsigned h = 0; h < sizeof halves / sizeof *halves; h++) {
        pe_re_shadow_cut(halves[h][0], halves[h][1], 0, &whole);
        pe_re_shadow_cut(halves[h][0], halves[h][1], 1, &tiles);
        assert(whole.sheets == 1 && whole.pieces == PE_RE_SHADOW_SLICES && tiles.sheets == 9);
        double area[2] = {0, 0}, dark[2] = {0, 0};
        const PeReShadowCut *cuts[2] = {&whole, &tiles};
        for (int n = 0; n < 2; n++)
            for (int i = 0; i < cuts[n]->pieces; i++) {
                const PeReShadowPiece *p = &cuts[n]->piece[i];
                const double t = fabs((p->at[1][0] - p->at[0][0]) * (p->at[2][1] - p->at[0][1]) -
                                      (p->at[1][1] - p->at[0][1]) * (p->at[2][0] - p->at[0][0])) / 2;
                area[n] += t, dark[n] += t * (p->dark[0] + p->dark[1] + p->dark[2]) / 3;
                const double (*sheet)[2] = cuts[n]->sheet[p->sheet];
                for (int k = 0; k < 3; k++)
                    assert(p->at[k][0] >= sheet[0][0] - 1e-6 && p->at[k][0] <= sheet[3][0] + 1e-6 &&
                           p->at[k][1] <= sheet[0][1] + 1e-6 && p->at[k][1] >= sheet[3][1] - 1e-6);
            }
        assert(fabs(area[0] - area[1]) < 1e-3 * area[0] && fabs(dark[0] - dark[1]) < 1e-3 * dark[0]);
        if (tiles.pieces > most) most = tiles.pieces;
    }
    assert(most < PE_RE_SHADOW_PIECES_MAX);
    /* the player's: 500 by 600, so sheets 334 by 400 and the last to its own edge */
    pe_re_shadow_cut(500, 600, 1, &tiles);
    assert(tiles.sheet[0][0][0] == -502 && tiles.sheet[0][3][0] == -168 && tiles.sheet[0][3][1] == 200);
    assert(tiles.sheet[8][0][0] == 166 && tiles.sheet[8][3][0] == 500 && tiles.sheet[8][3][1] == -602);
    printf("most pieces %d\n", most);
}

int main(void) {
    test_face_depth();
    test_face_order();
    test_back_faces();
    test_shadow_cut();
    test_edges();
    test_mask_against_aya();
    puts("re depth passed");
    return 0;
}
