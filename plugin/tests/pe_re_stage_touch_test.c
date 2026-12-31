/* Her face, hands and feet where the source's person has theirs (pe_re_stage_touch.c), on a made-up body */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_stage_touch.h"

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static double apart(const double a[3], const double b[3]) {
    return sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
/* 0 the chest; 1 the head on it; 2, 3, 4 an arm and 5 a finger after its hand */
static int8_t cmds[] = {0, -1, 1, -2, 2, 3, 4, 5};
static PeImpMd body(void) {
    PeImpMd md = {.parts = 6, .ncmds = sizeof cmds, .cmds = cmds};
    md.ptab[1].tz = 40, md.ptab[2].tz = 20, md.ptab[3].tz = 60, md.ptab[4].tz = 50, md.ptab[5].tz = 10;
    return md;
}
static const int k_bent[6][3] = {{100, 200, 0}, {300, -50, 20}, {700, 100, 0}, {500, 0, 40}, {-200, 90, 0}, {60, 0, 0}};

int main(void) {
    const PeImpMd md = body();
    int angle[6][3];
    double root[3] = {5, -100, 7};
    PeReTouchPose was, is;
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch_pose(&md, angle, 6, root, &was);
    CHECK(apart(was.at[0], root) < 1e-9 && fabs(apart(was.at[3], was.at[4]) - 50) < 1e-6);
    CHECK(was.parent[4] == 3 && was.parent[1] == 0);

    /* within reach: the hand is there, turned as it was, and no bone is longer */
    double to[3] = {was.at[2][0] + 30, was.at[2][1] + 50, was.at[2][2] - 40};
    pe_re_touch_pose(&md, angle, 6, root, &is);
    pe_re_touch_limb(&is, 2, 3, 4, to, NULL, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    CHECK(apart(is.at[4], to) < 1);
    CHECK(apart(is.at[2], was.at[2]) < 1e-9 && fabs(apart(is.at[2], is.at[3]) - 60) < 1e-6);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) CHECK(fabs(is.turn[4][r][c] - was.turn[4][r][c]) < 0.01);

    /* told which way to bend: the elbow is on that side, the hand still there and no bone longer */
    const double line[3] = {to[0] - is.at[2][0], to[1] - is.at[2][1], to[2] - is.at[2][2]};
    for (int sign = -1; sign <= 1; sign += 2) {
        const double down[3] = {0, 0, 10.0 * sign}, size = line[0] * line[0] + line[1] * line[1] + line[2] * line[2];
        memcpy(angle, k_bent, sizeof angle);
        pe_re_touch_pose(&md, angle, 6, root, &is);
        pe_re_touch_limb(&is, 2, 3, 4, to, down, angle);
        pe_re_touch_pose(&md, angle, 6, root, &is);
        double elbow[3], along = 0;
        for (int k = 0; k < 3; k++) elbow[k] = is.at[3][k] - is.at[2][k], along += elbow[k] * line[k] / size;
        CHECK((elbow[2] - along * line[2]) * sign > 5);
        CHECK(apart(is.at[4], to) < 1 && fabs(apart(is.at[2], is.at[3]) - 60) < 1e-6);
    }

    /* out of reach: straight at it, as far as the arm goes */
    const double away[3] = {was.at[2][0], was.at[2][1] + 400, was.at[2][2]};
    pe_re_touch_limb(&is, 2, 3, 4, away, NULL, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    CHECK(fabs(is.at[4][1] - is.at[2][1] - 110) < 1 && hypot(is.at[4][0] - is.at[2][0], is.at[4][2] - is.at[2][2]) < 2);

    /* parts that aren't one limb are left alone */
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    pe_re_touch_limb(&is, 1, 3, 4, to, NULL, angle);
    CHECK(!memcmp(angle, k_bent, sizeof angle));

    /* the whole: the nose where it should be, and the hand, though the body moved */
    PeReTouch t = {.head = 1, .face = {0, 30, -10}, .face_to = {20, -150, -30}, .limbs = 1, .limb = {{{2, 3, 4}, {0}}}};
    memcpy(t.limb[0].to, was.at[4], sizeof t.limb[0].to);
    double nose[3];
    pe_re_touch(&t, &md, 6, root, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    pe_imp_mv(is.turn[1], t.face, nose);
    for (int k = 0; k < 3; k++) nose[k] += is.at[1][k];
    CHECK(apart(nose, t.face_to) < 1e-6);
    CHECK(apart(is.at[4], was.at[4]) < 1);

    /* a hand's middle, not its wrist, where the other's is */
    PeReTouch m = t;
    double mid[3];
    memcpy(m.limb[0].mid, (const double[3]){3, -4, 12}, sizeof m.limb[0].mid);
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch(&m, &md, 6, root, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    pe_imp_mv(is.turn[4], m.limb[0].mid, mid);
    for (int k = 0; k < 3; k++) mid[k] += is.at[4][k];
    CHECK(apart(mid, m.limb[0].to) < 1);
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch(&t, &md, 6, root, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);

    /* her left hand turned on purpose: fingers (-z) and palm (-x) where they are told, its middle still in place */
    m.limb[0].turned = pe_re_touch_left_hand((const int[3]){-100, 0, 0}, (const int[3]){30, 100, 0}, m.limb[0].turn);
    CHECK(m.limb[0].turned);
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch(&m, &md, 6, root, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    CHECK(is.turn[4][0][2] > 0.99 && is.turn[4][1][0] < -0.99 && is.turn[4][2][1] < -0.99);
    pe_imp_mv(is.turn[4], m.limb[0].mid, mid);
    for (int k = 0; k < 3; k++) mid[k] += is.at[4][k];
    CHECK(apart(mid, m.limb[0].to) < 1);
    CHECK(!pe_re_touch_left_hand((const int[3]){0}, (const int[3]){0, 1, 0}, m.limb[0].turn));
    CHECK(!pe_re_touch_left_hand((const int[3]){0, 2, 0}, (const int[3]){0, 1, 0}, m.limb[0].turn));
    memcpy(angle, k_bent, sizeof angle);
    pe_re_touch(&t, &md, 6, root, angle);
    pe_re_touch_pose(&md, angle, 6, root, &is);

    /* already there: nothing moves */
    int same[6][3];
    double still[3];
    memcpy(same, angle, sizeof same), memcpy(still, root, sizeof still);
    memcpy(t.limb[0].to, is.at[4], sizeof t.limb[0].to);
    pe_re_touch(&t, &md, 6, root, angle);
    CHECK(apart(still, root) < 1e-6);
    pe_re_touch_pose(&md, angle, 6, root, &was);
    CHECK(apart(is.at[3], was.at[3]) < 0.5);

    /* a shoulder that follows its arm: the arm and what hangs from it point where they did (a leap with an arm thrown out
     * had her forearm by her face) */
    static const int idle[2][3] = {{40, 10, 0}, {300, 0, 0}};
    memcpy(angle, k_bent, sizeof angle);
    memcpy(angle[2], idle[0], sizeof angle[2]);
    angle[3][0] = 1400, angle[3][1] = 500, angle[3][2] = 200;
    pe_re_touch_pose(&md, angle, 6, root, &was);
    pe_re_touch_shoulder(angle[2], idle[0], angle[3], idle[1]);
    pe_re_touch_pose(&md, angle, 6, root, &is);
    CHECK(angle[2][0] == 40 + 1100 / 4);
    for (int part = 3; part < 5; part++)
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) CHECK(fabs(is.turn[part][r][c] - was.turn[part][r][c]) < 0.01);

    /* measured as she stands, whatever a fight has her in; as she is only when she has no such row */
    int stands, flinches;
    void *rows[48] = {[4] = &flinches, [PE_RE_HER_STANDING_ROW] = &stands};
    CHECK(pe_re_her_standing(rows, &flinches) == &stands);
    rows[PE_RE_HER_STANDING_ROW] = NULL;
    CHECK(pe_re_her_standing(rows, &flinches) == &flinches);

    if (!failures) puts("ok");
    return failures != 0;
}
