/* A script's neck turn on the host's skeleton (pe_re_neck_turn.c) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_neck_turn.h"

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static const PeM3 k_one = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
static int same(const PeM3 a, const PeM3 b) {
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) if (fabs(a[r][c] - b[r][c]) > 1e-9) return 0;
    return 1;
}
/* where the face (PE's -Z) points in the model */
static void face(const PeM3 parent, const PeM3 head, double out[3]) {
    const double ahead[3] = {0, 0, -1};
    PeM3 at;
    pe_imp_mm(parent, head, at);
    pe_imp_mv(at, ahead, out);
}

int main(void) {
    const int16_t straight[6] = {0}, bent[6] = {30, -200, 500, 0, 150, 400};
    const int16_t lean[3] = {100, 700, -350}, own[3] = {-60, 90, 210};
    PeM3 neck, head, out;
    double f[3];
    pe_re_stage_source_rotation(lean, neck);
    pe_re_stage_source_rotation(own, head);
    /* no turn: her pose as it was, whatever the clip */
    pe_re_stage_neck_turned(bent, 0, 0, neck, head, out);
    CHECK(same(out, head));
    /* standing: a quarter turn and an eighth of one either way go round, level, and pitch > 0 looks down (Y is down) */
    pe_re_stage_neck_turned(straight, 1024, 0, k_one, k_one, out);
    face(k_one, out, f);
    CHECK(fabs(f[0] + 1) < 1e-9 && fabs(f[1]) < 1e-9 && fabs(f[2]) < 1e-9);
    pe_re_stage_neck_turned(straight, 0, 256, k_one, k_one, out);
    face(k_one, out, f);
    CHECK(fabs(f[0]) < 1e-9 && fabs(f[1] - sin(256 * acos(-1.0) / 2048)) < 1e-9 && f[2] < 0);
    /* her own neck joint's lean doesn't tilt the turn: the same turn in the model */
    PeM3 back, on_neck;
    double g[3];
    pe_imp_transpose(neck, back);
    memcpy(on_neck, back, sizeof back);                     /* a head that stands upright on it */
    pe_re_stage_neck_turned(straight, 300, 120, k_one, k_one, out);
    face(k_one, out, f);
    pe_re_stage_neck_turned(straight, 300, 120, neck, on_neck, out);
    face(neck, out, g);
    for (int k = 0; k < 3; k++) CHECK(fabs(f[k] - g[k]) < 1e-9);
    /* in a clip: the source's head at its angles and the turn */
    const PeM3 basis = {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}};
    const int16_t turned[3] = {bent[3], (int16_t)(bent[4] - 300), (int16_t)(bent[5] + 80)};
    PeM3 root, was, is, want;
    pe_re_stage_source_rotation(bent, root);
    pe_imp_mm(basis, root, root);
    pe_re_stage_source_rotation(bent + 3, was);
    pe_re_stage_source_rotation(turned, is);
    pe_imp_mm(root, is, want);
    pe_re_stage_neck_turned(bent, -300, 80, root, was, out);
    pe_imp_mm(root, out, out);
    CHECK(same(out, want));
    if (!failures) puts("neck turn passed");
    return failures != 0;
}
