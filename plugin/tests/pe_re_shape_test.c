/* Bodies that change shape: the blending on made-up shapes, RE2's motions for G's forms (EM30.C, EM34.C, EM36.C)
 * and the fight pack that follows them. PE_TEST_RE_STORE=<an import store with Resident Evil 2 in it> also reads
 * the real shapes from its disc and checks that the bodies at rest are the ones the models have. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>

#include "pe_enemy_build.h"
#include "pe_enemy_stump_re2.h"
#include "pe_re_spare.h"
#include "pe_re_shape_re2.h"
#include "pe_re_bend_re2.h"
#include "pe_re_game_re2.h"
#include "pe_re_shapes.h"
#include "pe_re_stage.h"
#include "pe_re_battle_rules.h"
#include "pe_imp_world.h"
#include "re_host.h"
#include "pe_re_session.h"
#include "pe_re_sound_tables.h"
#include "pe_re_tint.h"
#include "common.h"
#include "pe1/render_packets.h"
#include "pe_src_re2.h"

void pe_mod_log(const char *mod_id, const char *fmt, ...) {
    va_list a;
    va_start(a, fmt), printf("%s: ", mod_id), vprintf(fmt, a), printf("\n"), va_end(a);
}

/* Two bones, one shape of three vertices on the first, the second hung on it */
static int16_t s_base[3][3] = {{0, 0, 0}, {100, 0, 0}, {0, 100, 0}};
static int16_t s_frame[6][3] = {{0, 0, 0}, {100, 0, 0}, {0, 100, 0}, {0, 0, 0}, {300, 0, 0}, {0, -200, 0}};
static int16_t s_place[4][3] = {{0, 0, 0}, {0, 100, 0}, {0, 0, 0}, {0, 500, 0}};
static uint16_t s_order[3] = {2, 0, 1};
static const PeReShapes k_made = {.part[0] = {.verts = 3, .blocks = 1, .place = {1}, .base = s_base, .frame = s_frame,
                                              .order = s_order, .ordered = 3},
                                  .bones = 2, .places = 2, .place = s_place};

static void test_blend(void) {
    static const int16_t parent[2] = {-1, 0};
    int16_t v[3][3];
    int32_t rel[2][3] = {{0, 0, 0}, {0, 100, 0}};
    PeReShape s = {0};
    assert(pe_re_shape_verts(&k_made, &s, 0, v) == 3 && !memcmp(v, s_base, sizeof v));     /* off: the model's */
    assert(!pe_re_shape_verts(&k_made, &s, 1, v));
    pe_re_shape_begin(&s);
    s.weight[0][0] = 0x800;
    pe_re_shape_verts(&k_made, &s, 0, v);
    assert(v[1][0] == 100);                                /* its weights wait until it takes them */
    pe_re_shape_move(&s, 0);
    pe_re_shape_verts(&k_made, &s, 0, v);
    assert(v[1][0] == ((0x7FF * 100) >> 12) + ((0x800 * 300) >> 12) && v[2][1] == ((0x7FF * 100) >> 12) + ((0x800 * -200) >> 12));
    pe_re_shape_places(&k_made, &s, parent, 2, rel);       /* what hangs on it goes along */
    assert(rel[1][1] == ((0x7FF * 100) >> 12) + ((0x800 * 500) >> 12));
    s.weight[0][0] = 0;
    pe_re_shape_places(&k_made, &s, parent, 2, rel);
    assert(rel[1][1] == 100);                              /* nothing blended: exactly where it was */
    pe_re_shape_place(&s, 0);
    pe_re_shape_places(&k_made, &s, parent, 2, rel);
    assert(rel[1][1] == (0xFFF * 100) >> 12);              /* placed by weight 0: the game loses the fraction */
    s.weight[0][0] = -0x1000;                              /* past the end */
    pe_re_shape_verts(&k_made, &s, 0, v);
    assert(v[1][0] == ((0x1FFF * 100) >> 12) - 300);
}

/* What a motion asked for */
static struct { int count, rolls; unsigned part[256]; uint32_t bit[256]; } s_blood;
static unsigned roll(void *ctx) { (void)ctx; return (unsigned)(s_blood.rolls++ * 37) & 0xFF; }
static void blood(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]) {
    (void)ctx, (void)dir, (void)ofs;
    assert(s_blood.count < 256);
    s_blood.part[s_blood.count] = part, s_blood.bit[s_blood.count++] = bit;
}
static int s_cries[32];
static void cry(void *ctx, int n) { (void)ctx, assert(n >= 0 && n < 32), s_cries[n]++; }
static const PeReShapeHost k_host = {NULL, roll, blood, NULL};
static const PeReShapeHost k_crying = {NULL, roll, blood, cry};

static void test_g1(void) {
    PeReShape s;
    PeReShapeMotion m;
    memset(&s_blood, 0, sizeof s_blood);
    pe_re2_shape_g1_before(&s, &m);
    assert(s.on && s.root_y == 0xEB8 && s.mesh[6] == 17 && s.weight[1][0] == 0x1000 && s.weight[4][0] == 0x1000);
    assert((s.sized & 0xFFFF) == (0xFFFF & ~0x76u) && s.size[0][0] == 0xC28 && s.size[0][1] == 0xEB8);
    for (int t = 120; t-- > 0;) pe_re2_shape_g1_change(&s, &m, &k_host, 1, 0, 0, t, 0);
    for (int f = 0; f < 0x75; f++) pe_re2_shape_g1_change(&s, &m, &k_host, 2, f, f + 1, 0, 0);
    assert(s.mesh[6] == 17);
    pe_re2_shape_g1_change(&s, &m, &k_host, 2, 0x75, 0x76, 0, 0);
    assert(!s.mesh[6]);                                    /* its own hand now */
    for (int t = 90; t-- > 0;) pe_re2_shape_g1_change(&s, &m, &k_host, 3, 0, 0, t, 0);
    assert(m.t1 == 5 + 40 * 5 && s.root_y == 0xEB8 && !s_blood.count);
    for (int f = 0; f < 80; f++) {
        pe_re2_shape_g1_change(&s, &m, &k_host, 4, f, f + 1 == 80 ? 0 : f + 1, 0, 0);
        assert(s_blood.count == (f >= 15 ? 5 : 0));
    }
    assert(s_blood.part[0] == 2 && s_blood.bit[4] == 0x10830);
    assert(s.root_y == 0x1000 && !s.sized && !s.weight[1][0] && !s.weight[4][0] && s.weight[4][1] == 0x1000 && !s.weight[5][0]);
    for (int t = 90; t-- > 0;) pe_re2_shape_g1_change(&s, &m, &k_host, 5, 0, 0, t, 0);
    assert(!s.weight[4][1] && m.t1 <= 0);                  /* the arm has settled */
}

/* His mouth as he changes (Em30_kuchi_mv): open wide for a while and shut again, twice, by the places' differences */
static void test_g1_mouth(void) {
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g1_before(&s, &m);
    int wide = 0, first = -1;
    for (int f = 0; f < 120; f++) {
        pe_re2_shape_g1_change(&s, &m, &k_host, 4, f, f + 1, 0, 0);
        if (s.slide[1][0] == 95) { assert(s.slide[1][1] == 20); if (first < 0) first = f; wide++; }
        else assert(!s.slide[1][0] || (s.slide[1][0] == 62 && s.slide[1][1] == 20));
    }
    assert(first == 5 + 4 + 2 && wide == 0x40 + 1 && !s.slide[1][0] && !s.slide[1][1]);
    memset(&m.talk, 0, sizeof m.talk);
    wide = 0;
    for (int f = 0; f < 50; f++) {                         /* cut off on its 50th frame, open: he starts again, shut */
        pe_re2_shape_g1_change(&s, &m, &k_host, 6, f, f == 49 ? 0 : f + 1, 0, 0);
        wide += s.slide[1][0] == 95;
    }
    assert(wide == 49 - 11 && m.talk.seq == 1 && !s.slide[1][0] && !s.slide[1][1]);
}

/* Its neck (Em34_kubi) */
static void test_g4_neck(void) {
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g4_beast(&s, &m);
    for (int f = 1; f < 40; f++) {                         /* 16 a frame to no more than 0xE4 */
        pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_FOLLOWS, 0x300, 0);
        assert(s.nod.part == 26 && s.nod.yaw == (f * 16 < 0xE4 ? f * 16 : 0xE4) && !s.nod.pitch);
    }
    for (int f = 0; f < 40; f++) pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_FOLLOWS, 0x1000 - 100, 0);
    assert(m.neck == -100 && s.nod.yaw == -99);            /* (the other way it is one short) */
    pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_STAYS, 0x300, 0);
    assert(s.nod.yaw == -99);
    for (int f = 0; f < 40; f++) pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_FOLLOWS, 60, 40);
    assert(s.nod.yaw == 20);                               /* past the turn its clip has already */
    for (int f = 0; f < 40; f++) pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0x300, 40);
    assert(!s.nod.yaw);
    for (int f = 0; f < 40; f++) pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 383);
    assert(s.nod.yaw == 0xE4 - 383 + 1);                   /* a clip that turns it further is held back (move 11 of its change) */
    PeReShape fights;                                      /* the fight takes it up where the room left it */
    PeReShapeMotion moves;
    memset(&fights, 0, sizeof fights), memset(&moves, 0, sizeof moves);
    pe_re2_shape_g4_beast(&fights, &moves);
    pe_re2_shape_g4_neck_from(&fights, &moves, NULL);
    assert(!moves.neck);
    pe_re2_shape_g4_neck_from(&fights, &moves, &s);
    assert(moves.neck == m.neck && fights.nod.yaw == s.nod.yaw);
    for (int f = 0; f < 40; f++) pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 0);
    s.weight[10][0] = 0x1000;                              /* its jaws part: it drops, no further than 712 */
    pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 0);
    assert(s.nod.pitch == -128);
    for (int b = 1; b < 4; b++) s.weight[10][b] = 0x1000;
    pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 0);
    assert(s.nod.pitch == -712);
    for (int b = 0; b < 4; b++) s.weight[10][b] = -0x1000;
    pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 0);
    assert(!s.nod.pitch);
    pe_re2_shape_g4_upright(&s, &m);
    for (int b = 0; b < 4; b++) s.weight[10][b] = 0x1000;
    pe_re2_shape_g4_neck(&s, &m, PE_RE2_NECK_AHEAD, 0, 0);
    assert(!s.nod.pitch);                                  /* only on all fours */

    int16_t frame[3 + 3 * 3], out[3 + 3 * 3];              /* and the frame it is drawn in */
    for (int i = 0; i < 12; i++) frame[i] = (int16_t)i;
    assert(pe_re_shape_nodded(NULL, frame, 3, out) == frame);
    s.nod.part = 2, s.nod.yaw = 100, s.nod.pitch = -50;
    assert(pe_re_shape_nodded(&s, frame, 2, out) == frame);
    assert(pe_re_shape_nodded(&s, frame, 3, out) == out);
    for (int i = 0; i < 12; i++) assert(out[i] == (i == 10 ? 110 : i == 11 ? -39 : i));
}

/* Which parts a camera's edge cuts off by themselves (JOINT.C Joint_trans2) */
static int beyond(void *ctx, unsigned part) { return part >= *(const unsigned *)ctx; }
static void test_lone_parts(void) {
    for (unsigned kind = 0x22; kind <= 0x24; kind += 2) {  /* Em22_set_cut_ck, Em24_set_cut_ck: once dead */
        assert(!pe_re_lone_parts("re2", kind, PE_RE_LONE_ALIVE));
        assert(pe_re_lone_parts("re2", kind, PE_RE_LONE_DEAD) == 0x3FFFFF);
    }
    assert(pe_re_lone_parts("re2", 0x2E, PE_RE_LONE_ALIVE) == 0x3FFFFFF && pe_re_lone_parts("re2", 0x33, PE_RE_LONE_ALIVE) == 0x1FFFFFFF);
    assert(pe_re_lone_parts("re2", 0x10, PE_RE_LONE_HALVED) == 0xFE && pe_re_lone_parts("re2", 0x1F, PE_RE_LONE_DEAD) == 0x1D8);
    assert(!pe_re_lone_parts("re2", 0x10, PE_RE_LONE_ALIVE) && !pe_re_lone_parts("re9", 0x2E, PE_RE_LONE_ALIVE));
    unsigned edge = 3;
    assert(pe_re_lone_unseen(0xF, 6, 0, beyond, &edge) == 1u << 3);           /* its body in sight: 4 and 5 go with it */
    assert(pe_re_lone_unseen(0xF, 6, 1, beyond, &edge) == 0x38);              /* and out of it */
    assert(pe_re_lone_unseen(0, 6, 1, beyond, &edge) == 0x3F && !pe_re_lone_unseen(0, 6, 0, beyond, &edge));
}

static void test_g4(void) {
    PeReShape s;
    PeReShapeMotion m;
    memset(&s_blood, 0, sizeof s_blood);
    pe_re2_shape_g4_upright(&s, &m);
    for (int p = 0; p < 27; p++) assert(s.weight[p][0] == 0x1000);
    assert(!s.hidden && s.stiff && !m.mouth);
    pe_re2_shape_g4_change(&s, &m, &k_host, 2, 0, 0);
    for (int t = 150; t-- > 0;) {
        pe_re2_shape_g4_change(&s, &m, &k_host, 3, t, 0);
        assert(t >= 79 ? !s_blood.count : s_blood.count > 0);   /* from 80 down, on even frames */
    }
    assert(!s.hidden && s.weight[0][0] == 0x1000);
    int gone = -1;
    for (int f = 0; f < 160; f++) {
        pe_re2_shape_g4_change(&s, &m, &k_host, f ? 5 : 4, 0, f + 1);
        if (gone < 0 && !s.stiff) gone = f;
        pe_re2_shape_g4_mouth(&s, &m, &k_host);
    }
    assert(gone > 0 && !s.hidden && m.mouth);              /* its old head is its neck now, and bends */
    for (int p = 0; p < 26; p++) assert(p == 10 || !s.weight[p][0]);
    pe_re2_shape_g4_change(&s, &m, &k_host, 6, 0, 0);
    pe_re2_shape_g4_rest(&m);
    int most = 0;
    for (int f = 0; f < 2000; f++) {
        pe_re2_shape_g4_mouth(&s, &m, &k_host);
        for (int b = 0; b < 5; b++) if (abs(s.weight[10][b]) > most) most = abs(s.weight[10][b]);
    }
    assert(!m.mode && most >= 1600 && most <= 0x1000);     /* shut, and breathing */
    /* every jaw move ends in another, and none runs away */
    for (int mode = 3; mode <= 6; mode++) {
        pe_re2_shape_g4_beast(&s, &m);
        m.mode = (uint8_t)mode;
        for (int f = 0; f < 3000; f++) {
            pe_re2_shape_g4_mouth(&s, &m, &k_host);
            for (int b = 0; b < 5; b++) assert(abs(s.weight[10][b]) < 0x3000);
        }
        assert(m.mode == (mode == 4 || mode == 6 ? 6 : 0));
    }
}

static void test_g5(void) {
    PeReShape s;
    PeReShapeMotion m;
    int low = 0, high = 0;
    pe_re2_shape_g5(&s, &m);
    for (int f = 0; f < 1000; f++) {
        assert(pe_re2_shape_g5_step(&s, &m, &k_host, 0) == PE_RE2_G5_SWAYS);
        low = s.weight[2][0] < low ? s.weight[2][0] : low, high = s.weight[2][0] > high ? s.weight[2][0] : high;
    }
    assert(high > 8000 && low < -548);                     /* from one side right over to the other */
    pe_re2_shape_g5(&s, &m), pe_re2_shape_g5_bite(&m);
    int spent[5] = {0}, last = PE_RE2_G5_REARS, did;
    while ((did = pe_re2_shape_g5_step(&s, &m, &k_host, 0)) != PE_RE2_G5_SWAYS) {
        assert(did == last || did == last + 1);            /* rears, reaches, shakes, draws back */
        spent[last = did]++;
        assert(spent[did] < 200);
    }
    assert(last == PE_RE2_G5_DRAWS_BACK && spent[PE_RE2_G5_SHAKES] == 16 && !s.weight[2][3]);
    printf("the last form's bite: %d frames back, %d out, %d shaking, %d home\n", spent[1], spent[2], spent[3], spent[4]);
}

/* Its scenes' mouths (K_mv03, K_mv04, K_mv05): the entrance chews on, the chew spits and cries, the dying spits
 * 150 times and ends shut; then the eyes, and the sink that takes its body down and leaves its mouth */
static void test_g5_scenes(void) {
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g5(&s, &m);
    pe_re2_shape_g5_mouth(&m, PE_RE2_G5_MOUTH_ENTERS);
    for (int f = 0; f < 2000; f++) {
        assert(pe_re2_shape_g5_step(&s, &m, &k_crying, 0) == PE_RE2_G5_IN_SCENE);
        for (int b = 0; b < 4; b++) assert(abs(s.weight[2][b]) <= 0x3000);
    }
    assert(m.step == 7);                                   /* into the chew it loops on */

    memset(&s_blood, 0, sizeof s_blood), memset(s_cries, 0, sizeof s_cries);
    pe_re2_shape_g5(&s, &m);
    pe_re2_shape_g5_mouth(&m, PE_RE2_G5_MOUTH_CHEWS);
    for (int f = 0; f < 600; f++) pe_re2_shape_g5_step(&s, &m, &k_crying, 0);
    assert(s_blood.count >= 2 && !(s_blood.count & 1) && s_cries[6] + s_cries[14] == s_blood.count / 2);
    for (int i = 0; i < s_blood.count; i++) assert(s_blood.part[i] == 4 && (s_blood.bit[i] >> 16) == (unsigned)(i & 1));
    printf("the last form chews: %d spits, %d cries in 600 frames\n", s_blood.count, s_cries[6] + s_cries[14]);

    memset(&s_blood, 0, sizeof s_blood);
    pe_re2_shape_g5(&s, &m);
    pe_re2_shape_g5_mouth(&m, PE_RE2_G5_MOUTH_DIES);
    int f = 0, top = 0;
    for (; f < 2000 && m.step != 5; f++) {
        pe_re2_shape_g5_step(&s, &m, &k_host, 0);
        assert(s.weight[2][0] <= 12100 && s.weight[2][0] >= -6000);
        top = s.weight[2][0] > top ? s.weight[2][0] : top;
    }
    assert(m.step == 5 && s.weight[2][0] < 0 && top > 12000 && s_blood.count == 151);   /* odd counts 1 to 301 */
    for (int i = 0; i < s_blood.count; i++) {
        const unsigned kind = s_blood.bit[i] >> 16, size = s_blood.bit[i] & 0xFFFF;
        assert(s_blood.part[i] == 4 && (kind & ~17u) == 0 && size >= 0xFD0 && size < 0x1FA0 + 0x400);
    }
    for (int k = 0; k < 50; k++) pe_re2_shape_g5_step(&s, &m, &k_host, 0);
    assert(m.step == 5);                                   /* and it stays */
    printf("the last form dies: %d frames of mouth, %d spits\n", f, s_blood.count);

    /* its eyes look about within 15 texels, the second a little after the first, and come back when held */
    pe_re2_shape_g5(&s, &m);
    int moved[2] = {0};
    for (unsigned t = 0; t < 400; t++) {
        pe_re2_shape_g5_eyes(&s, &m, &k_host, t);
        for (int e = 0; e < 2; e++) {
            assert(abs(s.slide[e][0]) <= 15 && abs(s.slide[e][1]) <= 15);
            moved[e] |= s.slide[e][0] || s.slide[e][1];
            if (t < 7) assert(!s.slide[1][0] && !s.slide[1][1]);
        }
    }
    assert(moved[0] && moved[1]);
    pe_re2_shape_g5_hold_eyes(&m);
    for (unsigned t = 400; t < 500; t++) pe_re2_shape_g5_eyes(&s, &m, &k_host, t);
    for (int e = 0; e < 2; e++) assert(!s.slide[e][0] && !s.slide[e][1]);

    /* the sink: 16 a frame and less past each quarter, to 0x1000; its mouth held where it was */
    pe_re2_shape_g5(&s, &m);
    int frames = 1;
    while (!pe_re2_shape_g5_sink(&s)) frames++, assert(frames < 1000);
    assert(s.weight[2][2] > 0x1000 && s.lift[2] == -pe_re2_shape_g5_sunk(&s) && pe_re2_shape_g5_sunk(&s) >= 2950);
    assert(frames == 533);                                 /* 16, 12, 8 then 4 a frame */
    assert(pe_re2_shape_g5_rise(4096) == 8830 && pe_re2_shape_g5_rise(-4096) == -8830);
    printf("the last form sinks in %d frames\n", frames);
}

/* A slide moves its faces' picture in a pack, no further than their column of the picture, and back */
/* The lickers' tongue (Em22_tongue_move, Em24_tongue_move): not drawn until it lashes out, 17 frames' wait, its
 * shapes in 2, 4 and 7 frames, then drawn back in one and not drawn again */
static void test_licker_tongue(void) {
    PeReShape s;
    PeReShapeMotion m;
    const unsigned t = PE_RE2_LICKER_TONGUE;
    assert(pe_re2_shape_kind(0x22) && pe_re2_shape_kind(0x24) && !pe_re2_shape_kind(0x20));
    pe_re2_shape_licker(&s, &m);
    assert(s.on && (s.hidden >> t & 1) && !pe_re2_shape_licker_step(&s, &m));   /* nothing until it is sent */
    pe_re2_shape_licker_tongue(&m);
    unsigned frames = 0, shown_at = 0, full[PE_RE_SHAPE_BLOCKS] = {0};
    while (pe_re2_shape_licker_step(&s, &m)) {
        frames++;
        if (frames == 10) pe_re2_shape_licker_tongue(&m);   /* sent again while out: it goes on as it was */
        if (!shown_at && !(s.hidden >> t & 1)) shown_at = frames;
        for (unsigned b = 0; b < PE_RE_SHAPE_BLOCKS; b++)
            if (!full[b] && s.weight[t][b] >= 0x1000) full[b] = frames;
        if (frames == 18) assert(s.weight[t][0] == 2048 && (s.shown >> t & 1));
        if (frames == 22) assert(s.weight[t][1] == 3072);
        if (frames == 30) {                                /* all out: only the last shape left */
            for (unsigned b = 0; b < 8; b++) assert(!s.weight[t][b]);
            assert(s.weight[t][8] == 0x1000 && !(s.hidden >> t & 1));
        }
        assert(frames <= 31);
    }
    assert(frames == 31 && shown_at == 18 && full[0] == 19 && full[1] == 23 && full[2] == 24 && full[8] == 30);
    assert((s.hidden >> t & 1) && s.weight[t][8] == 0 && !pe_re2_shape_licker_step(&s, &m));
    pe_re2_shape_licker_tongue(&m);                        /* and again */
    for (frames = 0; pe_re2_shape_licker_step(&s, &m); frames++) {}
    assert(frames == 31 && (s.hidden >> t & 1));
}

static unsigned s_dice;
static unsigned dice(void *ctx) { (void)ctx; return s_dice = s_dice * 1103515245u + 12345u, s_dice >> 16 & 0xFF; }

/* Adult G (EM28.C): its body breathes from the file's own weight, and its eye looks about only as its move sounds */
static void test_adult_g(void) {
    static PeReShapes made;
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    made.part[1].blocks = 1, made.part[1].rest[0] = 1000;
    assert(pe_re2_shape_kind(0x28));
    pe_re2_shape_adult_g(&s, &m);
    int lo = 99999, hi = -99999;
    for (int f = 0; f < 64; f++) {
        pe_re2_shape_adult_g_step(&s, &m, &h, &made, 0);
        if (s.weight[1][0] < lo) lo = s.weight[1][0];
        if (s.weight[1][0] > hi) hi = s.weight[1][0];
        assert(!s.slide[0][0] && !s.slide[0][1]);          /* no sound: its eye stays */
    }
    assert(lo == 1000 - 100 * 5 && hi == 1000 + 35 * 5 && (s.shown >> 1 & 1) && s.placed_by == 2);
    int moved = 0;
    for (int f = 0; f < 400; f++) {
        pe_re2_shape_adult_g_step(&s, &m, &h, &made, f % 30 == 0);
        assert(s.slide[0][0] >= -15 && s.slide[0][0] <= 15 && s.slide[0][1] >= -3 && s.slide[0][1] <= 3);
        moved |= s.slide[0][0] != 0;
    }
    assert(moved);
}

/* G's second form (EM31.C): no breath until its roar fills it out; a hit's blink; dying, its eye flutters */
static void test_g2(void) {
    static PeReShapes made;
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    made.part[1].blocks = 1, made.part[1].rest[0] = 0;
    assert(pe_re2_shape_kind(0x31));
    pe_re2_shape_g2(&s, &m);
    for (int f = 0; f < 40; f++) pe_re2_shape_g2_step(&s, &m, &h);
    assert(!s.weight[1][0] && !s.weight[2][0] && !s.slide[0][0]);   /* still, before its roar */
    int f = 0;
    for (; f < 200 && !m.mouth; f++) pe_re2_shape_g2_roar(&s, &m, &made, f), pe_re2_shape_g2_step(&s, &m, &h);
    /* 64 a frame from frame 21: full on frame 84, and past it (held there) on 85, when it starts breathing */
    /* 64 a frame from frame 21: past full on frame 85, when it starts breathing (its first breath that frame) */
    assert(m.mouth && f == 86 && s.weight[1][0] < 0x1000 && s.weight[1][0] >= 0x1000 - 35 * 16);
    /* the arm swelled from frame 61 to 85, then trembled once */
    assert(s.weight[2][0] == 25 * 128 - 128 && s.weight[2][1] == 25 * 64 + 128);
    const int16_t arm = s.weight[2][0];
    pe_re2_shape_g2_step(&s, &m, &h);
    const int16_t a1 = s.weight[2][0];
    pe_re2_shape_g2_step(&s, &m, &h);
    assert(a1 != arm && s.weight[2][0] == arm && s.weight[1][0] <= 0x1000 + 35 * 16);   /* it trembles back */
    pe_re2_shape_g2_hurt(&m);
    int opened = 0, frames = 0;
    for (; m.mode == 1 && frames < 100; frames++) {
        pe_re2_shape_g2_step(&s, &m, &h);
        if (s.weight[4][0] == 0x1000 && !opened) opened = frames + 1;
    }
    assert(opened == 4 && m.mode == 0 && !s.weight[4][0] && frames > 8);
    pe_re2_shape_g2_dies(&m);
    int lo = 99999, hi = -99999;
    for (frames = 0; frames < 60; frames++) {
        pe_re2_shape_g2_step(&s, &m, &h);
        if (frames > 10) lo = s.weight[4][0] < lo ? s.weight[4][0] : lo, hi = s.weight[4][0] > hi ? s.weight[4][0] : hi;
        assert(s.slide[0][0] >= -17 && s.slide[0][0] <= 20 && s.slide[0][1] >= -17 && s.slide[0][1] <= 20);
    }
    assert(m.mouth && hi == 0xC00 && lo < hi && lo >= 0xC00 - 4 * 500);   /* it flutters, still breathing */
    pe_re2_shape_g2_dead(&m);   /* its death has played: it stops breathing, and its eye is still */
    const int16_t body = s.weight[1][0], lid = s.weight[4][0];
    pe_re2_shape_g2_step(&s, &m, &h), pe_re2_shape_g2_dies(&m), pe_re2_shape_g2_step(&s, &m, &h);
    assert(!m.mouth && m.mode == 0 && s.weight[1][0] == body && s.weight[4][0] == lid);
}

/* G's fourth form's three eyes (Em34_Me): new places every 32 frames, each within its limits; dead, set places */
static void test_g4_eyes(void) {
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g4_beast(&s, &m);
    int moved[3] = {0};
    for (int f = 0; f < 200; f++) {
        pe_re2_shape_g4_eyes(&s, &m, &h, f % 70, 0);
        for (int e = 0; e < 3; e++) {
            const int u = s.slide[e][0], v = s.slide[e][1];
            if (e == 1) assert(u >= -5 && u <= 5 && v >= -5 && v <= 5);
            else assert(u >= -12 && u <= 15 && v >= -17 && v <= 18);
            moved[e] |= u || v;
        }
    }
    assert(moved[0] && moved[1] && moved[2]);
    pe_re2_shape_g4_eyes(&s, &m, &h, 5, 0);
    const int8_t to = m.look[0][0].to;
    for (int f = 6; f < 32; f++) pe_re2_shape_g4_eyes(&s, &m, &h, f, 0);
    assert(m.look[0][0].to == to);   /* no new place between the 32nd frames */
    for (int f = 0; f < 120; f++) pe_re2_shape_g4_eyes(&s, &m, &h, f, 1);
    assert(s.slide[0][1] == 5 && s.slide[0][0] == 0 && s.slide[1][0] == 5 && s.slide[1][1] == 0);
    assert(s.slide[2][1] == 7 && s.slide[2][0] == -8);   /* dead: down 5, across 5, and 7 down 8 back */
}

/* An eye's faces found on a part with no shapes of its own: G4's three, each on its own part */
static void test_slides_unshaped(void) {
    enum { PARTS = 17, TRIS = 191, QUADS = 69, VERTS = 4 };
    const uint32_t base = 12, verts_at = 56 * PARTS, tris_at = verts_at + 8 * VERTS,
                   quads_at = tris_at + 12 * TRIS, size = base + quads_at + 16 * QUADS;
    uint8_t *b = calloc(1, size);
    assert(b);
    #define W32(at, v) (b[(at)] = (uint8_t)(v), b[(at) + 1] = (uint8_t)((v) >> 8), b[(at) + 2] = (uint8_t)((v) >> 16), b[(at) + 3] = (uint8_t)((v) >> 24))
    W32(8, 2 * PARTS);
    for (unsigned v = 0; v < VERTS; v++) b[base + verts_at + 8 * v] = (uint8_t)(v + 1);   /* four places apart */
    for (unsigned part = 0; part < PARTS; part++) {
        const uint32_t o = base + 56 * part;
        W32(o, verts_at), W32(o + 4, VERTS), W32(o + 16, tris_at), W32(o + 20, TRIS);
        W32(o + 28, verts_at), W32(o + 32, VERTS), W32(o + 44, quads_at), W32(o + 48, QUADS);
    }
    for (unsigned t = 0; t < TRIS; t++)
        for (unsigned c = 0; c < 3; c++) b[base + tris_at + 12 * t + 4 * c + 2] = (uint8_t)c;
    for (unsigned q = 0; q < QUADS; q++)
        for (unsigned c = 0; c < 4; c++) b[base + quads_at + 16 * q + 4 * c + 2] = (uint8_t)c;
    #undef W32
    static PeReShapes out;
    memset(&out, 0, sizeof out);
    assert(pe_re2_shape_slides(0x34, b, size, 0, &out) == 3);
    assert(out.slide[0].part == 16 && out.slide[0].faces == 17 && out.slide[0].ordered == 4);
    assert(out.slide[1].part == 5 && out.slide[1].faces == 8 && out.slide[1].ordered == 4);
    assert(out.slide[2].part == 10 && out.slide[2].faces == 17 && out.slide[2].ordered == 4);
    assert(!out.part[16].blocks && out.slide[0].at[3][3] == 3);   /* still no shapes; a quad's fourth corner */
    pe_re_shapes_free(&out);
    memset(&out, 0, sizeof out);
    assert(pe_re2_shape_slides(0x30, b, size, 0, &out) == 2);      /* Birkin's eye, and his mouth on its own page */
    assert(out.slide[0].page == 2 && out.slide[0].row == 2 && out.slide[1].part == 3 && out.slide[1].faces == 6);
    assert(!out.slide[1].page && !out.slide[1].row);
    pe_re_shapes_free(&out);
    memset(&out, 0, sizeof out);
    assert(pe_re2_shape_slides(0x34, b, size - 16, 0, &out) == 0 && !out.slide[2].faces);   /* a face cut short */
    pe_re_shapes_free(&out);
    free(b);
}

/* G's first form in a fight (EM30.C): its eye's lid is block 1; a hit's blink; dying, it flutters on */
static void test_g1_eye(void) {
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g1(&s, &m);
    for (int f = 0; f < 20; f++) pe_re2_shape_g1_step(&s, &m, &h);
    assert(!s.weight[4][1] && !s.slide[0][0] && !s.slide[0][1]);   /* still until something happens */
    pe_re2_shape_g2_hurt(&m);
    int frames = 0, opened = 0;
    for (; m.mode == 1 && frames < 100; frames++) {
        pe_re2_shape_g1_step(&s, &m, &h);
        if (s.weight[4][1] == 0x1000 && !opened) opened = frames + 1;
    }
    assert(opened == 4 && !s.weight[4][1] && !s.weight[4][0]);   /* block 1, not block 0 */
    int lo = 99999, hi = -99999;
    for (frames = 0; frames < 200; frames++) {
        pe_re2_shape_g2_dies(&m);   /* asked every frame while it is dead: it keeps fluttering */
        pe_re2_shape_g1_step(&s, &m, &h);
        if (frames > 10) lo = s.weight[4][1] < lo ? s.weight[4][1] : lo, hi = s.weight[4][1] > hi ? s.weight[4][1] : hi;
    }
    assert(hi == 0xC00 && lo < hi && m.mode == 2);
}

/* G's third form (EM33.C): its heart's beat, its eye toward Aya, a hit's blink, a twitch while it holds her */
static void test_g3(void) {
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    assert(pe_re2_shape_kind(0x33));
    pe_re2_shape_g3(&s, &m);
    int filled = 0, lo = 99999, hi = -99999;
    int16_t beat1[60], beat2[60];
    for (int f = 0; f < 60; f++) {
        pe_re2_shape_g3_step(&s, &m, &h, 1, 100);
        if (s.weight[2][1] == 0x1800 && !filled) filled = f;
        beat1[f] = s.weight[2][1], beat2[f] = s.weight[2][2];
        assert(!s.weight[2][1] || !s.weight[2][2]);   /* the beat moves one shape at a time */
        lo = s.slide[0][0] < lo ? s.slide[0][0] : lo, hi = s.slide[0][0] > hi ? s.slide[0][0] : hi;
    }
    assert(filled == 20);   /* full twenty frames in, and back to empty, a beat every 27 frames */
    for (int f = 1; f + 27 < 60; f++) assert(beat1[f] == beat1[f + 27] && beat2[f] == beat2[f + 27]);
    assert(beat2[26] == 0x1000 && beat2[27] == 0x1000 && beat2[28] == 0x1000 - 512);
    assert(hi >= 15 && hi <= 20 && lo >= 0);   /* across, toward Aya's side, aiming 15 (and swinging past it) */
    for (int f = 0; f < 60; f++) pe_re2_shape_g3_step(&s, &m, &h, 1, -100);
    assert(s.slide[0][0] == -15);
    pe_re2_shape_g3_step(&s, &m, &h, 0, -100);
    const int16_t beat = s.weight[2][1];
    pe_re2_shape_g3_step(&s, &m, &h, 0, -100);
    assert(s.weight[2][1] == beat);   /* no beat in its entrance */
    pe_re2_shape_g3_hurt(&m);
    int open = 0, frames = 0;
    for (; m.mode == 2 && frames < 40; frames++) {
        pe_re2_shape_g3_step(&s, &m, &h, 1, 0);
        if (s.weight[11][0] == 0x1000 && !open) open = frames + 1;
    }
    assert(open == 8 && frames == 17 && !s.weight[11][0]);   /* eight frames open, eight shut */
    pe_re2_shape_g3_twitch(&m, 1);
    for (int f = 0; f < 120; f++) {
        pe_re2_shape_g3_step(&s, &m, &h, 1, 0);
        assert(s.slide[0][0] >= -17 && s.slide[0][0] <= 20 && s.slide[0][1] >= -17 && s.slide[0][1] <= 20);
    }
    assert(m.mode == 1);
    pe_re2_shape_g3_twitch(&m, 0);
    assert(m.mode == 0);
}

/* The Super Tyrant's heart (Breast_move): 40 frames a beat, half at 10 and 30, all of it at 20 */
static void test_tyrant(void) {
    PeReShape s;
    PeReShapeMotion m;
    int16_t w[80];
    assert(pe_re2_shape_kind(0x2B));
    pe_re2_shape_tyrant(&s, &m);
    for (int f = 0; f < 80; f++) pe_re2_shape_tyrant_step(&s, &m), w[f] = s.weight[5][0];
    assert(w[0] == 0 && w[1] == 20 && w[9] == 1658 && w[10] == 2438 && w[19] == 4096 && w[20] == 4096);
    assert(w[29] == 2438 && w[30] == 1658 && w[39] == 0 && (s.shown >> 5 & 1));
    for (int f = 0; f < 40; f++) assert(w[f] == w[f + 40] && w[f] >= 0 && w[f] <= 4096);
}

/* A part whose shapes can't be read lies at its joint */
static void test_pack_fold(void) {
    PeEnemyVertex vertex[3] = {{0, 50, 0, 0, 0}, {10, 20, 30, 1, 1}, {-5, 5, 5, 1, 1}};
    PeEnemyPack p = {.bones = 2, .bone = {{-1, 0, 0, 0}, {0, 0, 50, 7}}, .vertices = 3, .vertex = vertex};
    pe_re_shape_pack_fold(&p, 1u << 1);
    assert(vertex[0].y == 50 && vertex[1].x == 0 && vertex[1].y == 50 && vertex[1].z == 7 && vertex[2].y == 50);
}

static void test_slide_pack(void) {
    PeEnemyVertex vertex[4] = {{0, 50, 0, 0, 0}, {0, 0, 0, 0, 0}, {50, 0, 0, 0, 0}, {5, 60, 0, 1, 1}};
    PeEnemyTriangle tri[2] = {{.v = {1, 2, 0}, .u = {130, 140, 135}, .t = {10, 10, 20}},
                              {.v = {0, 1, 3}, .u = {10, 20, 30}, .t = {1, 2, 3}}};
    PeEnemyPack p = {.bones = 2, .bone = {{-1, 0, 0, 0}, {0, 0, 50, 0}}, .vertices = 4, .vertex = vertex,
                     .triangles = 2, .triangle = tri, .source_scale = .5, .tex_w = 256, .tex_h = 64};
    PeReShapes made = k_made;
    made.slides = 1;
    made.slide[0] = (PeReShapeSlide){.part = 0, .faces = 1, .ordered = 3, .face = {0}, .at = {{0, 1, 2, 0xFFFF}}};
    PeReShape s;
    pe_re_shape_begin(&s);
    s.slide[0][0] = 15, s.slide[0][1] = -15;
    pe_re_shape_pack(&p, &made, &s);
    assert(tri[0].u[0] == 145 && tri[0].u[1] == 155 && tri[0].t[0] == 0 && tri[0].t[2] == 10);   /* v stops at 0 */
    assert(tri[1].u[0] == 10 && tri[1].t[0] == 1);         /* another face (on another bone too) as it was */
    s.slide[0][0] = -15;
    pe_re_shape_pack(&p, &made, &s);
    assert(tri[0].u[0] == 128 && tri[0].u[1] == 138);      /* not into the page before */
    pe_re_shape_pack(&p, &made, NULL);
    assert(tri[0].u[0] == 130 && tri[0].u[2] == 135 && tri[0].t[2] == 20);
    pe_re_shapes_clear();
}

static void test_pack(void) {
    PeEnemyVertex vertex[4] = {{0, 50, 0, 0, 0}, {0, 0, 0, 0, 0}, {50, 0, 0, 0, 0}, {5, 60, 0, 1, 1}}, was[4];
    PeEnemyPack p = {.bones = 2, .bone = {{-1, 0, 0, 0}, {0, 0, 50, 0}}, .vertices = 4, .vertex = vertex, .source_scale = .5};
    PeReShape s;
    memcpy(was, vertex, sizeof was);
    pe_re_shape_begin(&s);
    s.weight[0][0] = 0x1000;
    pe_re_shape_move(&s, 0);
    pe_re_shape_pack(&p, &k_made, &s);
    assert(vertex[0].y == -101 && vertex[2].x == 150 && p.bone[1].y == 250);   /* (-1 * 100 >> 12) - 200, halved */
    assert(vertex[3].x == 5 && vertex[3].y == 260);        /* what hangs on it goes along, unchanged */
    s.hidden = 1;
    pe_re_shape_pack(&p, &k_made, &s);
    assert(!vertex[0].y && !vertex[2].x && vertex[3].y == 260);
    pe_re_shape_pack(&p, &k_made, NULL);
    assert(!memcmp(was, vertex, sizeof was) && p.bone[1].y == 50);
}

/* The deaths of the adult G and the fourth form (Em28_die00, Em34_die00), and the last form's blood and colour */
static struct { int all, part[32]; unsigned kind[32]; } s_spray;
static void spray(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]) {
    (void)ctx, (void)ofs;
    assert(part < 32 && dir >= 0 && dir < 4096);
    s_spray.all++, s_spray.part[part]++, s_spray.kind[part] |= 1u << (bit >> 16);
}
static unsigned chance(void *ctx) { return (unsigned)(*(uint32_t *)ctx = *(uint32_t *)ctx * 1103515245u + 12345u) >> 16 & 0xFF; }

static void test_deaths(void) {
    for (uint32_t seed = 1; seed < 40; seed++) {
        uint32_t s0 = seed;
        const PeReShapeHost h = {&s0, chance, spray, NULL};
        PeReShape s;
        PeReShapeMotion m;
        memset(&s_spray, 0, sizeof s_spray);
        pe_re2_shape_adult_g(&s, &m);
        for (int f = 0; f < 90; f++) pe_re2_shape_adult_g_falls(&m, &h, f), pe_re2_shape_adult_g_step(&s, &m, &h, NULL, 0);
        assert(!s.sized && !s.hidden && !s_spray.all);
        int swells = 1;
        while (!pe_re2_shape_adult_g_swells(&s, &m, &h, swells - 1)) {
            if (swells == 100) assert(s.size[0][0] == 0x1000 - 400 && s.size[0][1] == 0x1000 - 700 && s.size[22][2] == 0x1000 - 400);
            if (swells == 100) assert(s.rgb[1][0] == 128 - 34 && s.rgb[1][1] == 0x60 && s.rgb[4][2] == 128 - 34);
            assert(s.sized == 0x7FFFFD && s.level == s.sized && !s.hidden);
            assert(++swells < 2000);
        }
        assert(s.weight[1][1] == 0x1000 && s.size[0][1] == 15 && s.size[0][0] == 0x1000 - 4 * 583);
        assert(s.hidden == 0x7FFFFD && s.tinted == 0x16 && s.rgb[1][0] == 0x40 && s.rgb[1][1] == 0x60);
        assert(s_spray.all == (swells + 2) / 3 && s_spray.part[1] == s_spray.all && s_spray.kind[1] == 1u << 9);
        int rests = 1;
        do {
            pe_re2_shape_adult_g_step(&s, &m, &h, NULL, 1);
            assert(++rests < 200);
        } while (!pe_re2_shape_adult_g_wobbles(&s, &m, &h));
        assert(s.slide[0][0] == 10 && !s.slide[0][1]);     /* its eye looks where it is set to, whatever is heard */
        if (seed == 1) printf("the adult G sinks into itself in %d frames, its eye still after %d\n", swells, rests);

        memset(&s_spray, 0, sizeof s_spray);
        pe_re2_shape_g4_beast(&s, &m);
        for (int f = 0; f < 129; f++) {
            pe_re2_shape_g4_falls(&s, &m, &h, f);
            assert(f < 60 ? !s.weight[10][4] && s.root_y == 0x1000 : s.weight[10][4] == 4 * (f - 59) && s.root_y == 0x1000 - 4 * (f - 59));
            assert(!s.wet == (f < 50));
        }
        assert(s.sized == 0x2EF && s.wet == 1u << 10 && !s.level);
        assert(s_spray.part[10] == 2 * 79 + 2 * 10 && s_spray.kind[10] == 3 && s_spray.kind[26] == 3u << 16);
        assert(s_spray.part[26] == 29 * 2 + 31);
        int grows = 1;
        while (!pe_re2_shape_g4_swells(&s, &m, &h)) {
            assert(s.root_y == 0x1000 && s.weight[10][4] <= 5096 && s.size[0][0] >= 128);
            assert(++grows < 2000);
        }
        assert(s.weight[10][4] > 5096 && s.size[9][1] == (grows < 496 ? 0x1000 - 8 * grows : 128));
        assert(!pe_re2_shape_g4_still(&m));
        for (rests = 0; !pe_re2_shape_g4_still(&m); rests++) pe_re2_shape_g4_eyes(&s, &m, &h, rests, 1), assert(rests < 200);
        assert(s.slide[0][0] == 0 && s.slide[0][1] == 5 && s.slide[1][0] == 5 && s.slide[2][0] == -8 && s.slide[2][1] == 7);
        if (seed == 1) printf("the fourth form's head swells whole in %d frames, its eyes still after %d\n", grows, rests);
    }
    uint32_t s0 = 7;
    const PeReShapeHost h = {&s0, chance, spray, NULL};
    PeReShape s;
    PeReShapeMotion m;
    memset(&s_spray, 0, sizeof s_spray);
    pe_re2_shape_g5(&s, &m);
    for (int f = 0; f < 100; f++) pe_re2_shape_g5_bleeds(&m, &h, f);
    assert(s_spray.all == 7 + 48 + 40 && s_spray.part[2] == 1 + 48 + 40 && s_spray.kind[2] == 3);
    for (int f = 0; f < 200; f++) {
        pe_re2_shape_g5_darkens(&s, &m);
        if (f == 1) assert(s.tinted == 5 && s.rgb[0][0] == 127 && s.rgb[2][2] == 127);
    }
    assert(s.rgb[2][0] == 0x30 && s.rgb[0][1] == 0x30 && s.rgb[2][2] == 0x40);
}

/* A part with no shapes of its own is sized and hidden too, and put back as it was built; along the room's axes
 * when it is turned */
static void test_sized_pack(void) {
    PeEnemyVertex vertex[4] = {{0, 50, 0, 0, 0}, {0, 0, 0, 0, 0}, {50, 0, 0, 0, 0}, {41, 70, 9, 1, 1}}, was[4];
    PeEnemyTriangle tri[1] = {{.v = {1, 2, 0}, .u = {10, 20, 30}, .t = {1, 2, 3}}};
    PeEnemyPack p = {.bones = 2, .bone = {{-1, 0, 0, 0}, {0, 0, 50, 0}}, .vertices = 4, .vertex = vertex, .source_scale = .5,
                     .triangles = 1, .triangle = tri, .tex_w = 256, .tex_h = 64, .palettes = 3};
    PeReShape s;
    memcpy(was, vertex, sizeof was);
    pe_re_shape_begin(&s);
    s.sized = 3;
    for (int c = 0; c < 3; c++) s.size[0][c] = 0x800, s.size[1][c] = c ? 0x1000 : 0x800;
    for (int again = 0; again < 3; again++) {              /* the same however often */
        pe_re_shape_pack(&p, &k_made, &s);
        assert(vertex[2].x == 25 && vertex[0].y == 25 && vertex[3].x == 21 && vertex[3].y == 70 && vertex[3].z == 9);
    }
    s.level = 2;                                           /* turned a quarter: its own y lies along the room's x */
    const double turn[2][3][3] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    pe_re_shape_pack_turned(&p, &k_made, &s, turn);
    assert(vertex[3].x == 41 && vertex[3].y == 60 && vertex[3].z == 9);
    s.hidden = 2;
    pe_re_shape_pack(&p, &k_made, &s);
    assert(!vertex[3].x && vertex[3].y == 50 && !vertex[3].z);
    pe_re_shape_pack(&p, &k_made, NULL);
    assert(!memcmp(was, vertex, sizeof was));
    /* the page and palette the game gives an eye's faces, whatever the disc's face says */
    PeReShapes made = k_made;
    made.slides = 1;
    made.slide[0] = (PeReShapeSlide){.part = 0, .faces = 1, .ordered = 3, .page = 1, .row = 2, .at = {{0, 1, 2, 0xFFFF}}};
    pe_re_shape_pack(&p, &made, NULL);
    assert(tri[0].palette == 2 && tri[0].u[0] == 138 && tri[0].u[2] == 158);
    pe_re_shapes_clear();
}

/* A dying body's colours, in the draw list where the battle put its triangles */
static void test_tint(void) {
    typedef struct { RenderNativeTag tag; u32 color, xy0, uv0, xy1, uv1, xy2, uv2; } Flat;
    typedef struct { RenderNativeTag tag; u32 c0, xy0, uv0, c1, xy1, uv1, c2, xy2, uv2; } Shaded;
    enum { ENTRIES = 16 };
    RenderNativeTag list[ENTRIES];
    static Flat prims[8], *const prim = prims, *const apart = &prims[6];   /* another of the game's, not next to them */
    PeEnemyVertex vertex[5] = {{.bone = 0}, {.bone = 1}, {.bone = 1}, {.bone = 1}, {.bone = 1}};
    /* a triangle on part 0, one not drawn, and a triangle and a quad on part 1 */
    PeEnemyTriangle tri[5] = {{{0, 0, 0}, {130, 140, 135}, {1, 2, 3}, 0}, {{0, 0, 0}, {1, 2, 3}, {4, 5, 6}, 0},
                              {{1, 2, 3}, {10, 20, 30}, {7, 8, 9}, 0}, {{1, 2, 3}, {40, 50, 60}, {1, 1, 1}, 0},
                              {{2, 4, 3}, {50, 70, 60}, {1, 1, 1}, 0}};
    PeEnemyPack p = {.bones = 2, .vertices = 5, .vertex = vertex, .triangles = 5, .triangle = tri};
    PeReShapes shapes = {.part[1] = {.tris = 1}};
    static const int of[4] = {0, 2, 3, 4};
    for (int i = 0; i < ENTRIES; i++) list[i] = (RenderNativeTag){i ? (uintptr_t)&list[i - 1] : 0, 0};
    for (int i = 0; i < 4; i++) {
        const PeEnemyTriangle *t = &tri[of[i]];
        const unsigned low = t->u[0] / 128 * 128;
        prim[i] = (Flat){.color = 0x24604020, .xy0 = 100 + i, .uv0 = (t->u[0] - low) | t->t[0] << 8 | 7u << 16,
                         .uv1 = (t->u[1] - low) | t->t[1] << 8 | 9u << 16, .uv2 = (t->u[2] - low) | t->t[2] << 8};
        prim[i].tag.length = 7;
        RenderNativeTag *entry = &list[i == 3 ? 5 : 4 + i];   /* two share an entry */
        prim[i].tag.address = entry->address, entry->address = (uintptr_t)&prim[i].tag;
    }
    *apart = (Flat){.color = 0x24808080, .uv0 = 99};
    apart->tag.length = 7, apart->tag.address = list[5].address, list[5].address = (uintptr_t)&apart->tag;
    PeReShape s;
    pe_re_shape_begin(&s);
    assert(!pe_re_tint(list, ENTRIES, 0, &p, &shapes, &s, NULL) && prim[0].color == 0x24604020);
    s.tinted = 1, s.rgb[0][0] = 64, s.rgb[0][1] = 128, s.rgb[0][2] = 0x60;
    const uintptr_t another[2] = {1, 2};                     /* another body's triangles, of the same pack */
    assert(!pe_re_tint(list, ENTRIES, 0, &p, &shapes, &s, another));
    assert(pe_re_tint(list, ENTRIES, 0, &p, &shapes, &s, NULL) == 1);
    assert(prim[0].color == 0x24484010 && prim[1].color == 0x24604020 && apart->color == 0x24808080);
    s.tinted = 0, s.wet = 2;
    assert(pe_re_tint(list, ENTRIES, 1, &p, &shapes, &s, NULL) == 3);
    int seen = 0, flat = 0, steps = 0;
    for (const RenderNativeTag *t = &list[ENTRIES - 1]; t->address; t = (const RenderNativeTag *)t->address) {
        assert(++steps < 100);
        flat += t == &prim[0].tag || t == &apart->tag;
        assert(t != &prim[1].tag && t != &prim[2].tag && t != &prim[3].tag);
        if (t->length != 9) continue;
        const Shaded *w = (const Shaded *)t;
        seen++;
        if (w->xy0 == 101) assert(w->c0 == 0x34604020 && w->c1 == 0x30 && w->c2 == 0x403020 && w->uv1 >> 16 == 9);
        if (w->xy0 == 102) assert(w->c0 == 0x34604020 && w->c1 == 0x302028 && w->c2 == 0x403020);
        if (w->xy0 == 103) assert(w->c0 == 0x34302028 && w->c1 == 0x30 && w->c2 == 0x403020);
    }
    assert(seen == 3 && flat == 2);
}

const ReHost *re_host(void) { return NULL; }
/* Every sound G's scenes in a battle ask for is on the disc */
static void test_scene_sounds(const char *store) {
    static const struct { uint8_t kind, n; } k[] = {{0x28, 12}, {0x36, 0}, {0x36, 6}, {0x36, 7}, {0x36, 9},
                                                    {0x36, 10}, {0x36, 11}, {0x36, 13}, {0x36, 14}};
    assert(!pe_imp_world_types_register() && !pe_imp_add_reader(&g_re2_enemy_sound_ps1));
    PeReSession *s = calloc(1, sizeof *s);
    s->store = store, s->game = pe_re_game_named("re2");
    int silent = 0;
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        char ids[8][48];
        unsigned first = 0;
        const int bank = pe_re_battle_rules("re2")->battle_sounds(k[i].kind, &first);
        const unsigned n = bank < 0 ? 0 : pe_re_session_enemy_sound(s, (unsigned)bank, first + k[i].n, ids, NULL);
        printf("enemy %02x sound %d: %s\n", k[i].kind, k[i].n, n ? ids[0] : "none");
        silent += !n;
    }
    assert(!silent);
    char none[8][48];                                      /* the fourth form's 13, as it dies, is not there */
    assert(!pe_re_session_enemy_sound(s, 24, 13, none, NULL));
    pe_re_enemy_sound_clear();
    free(s);
}

/* No enemy is too big to be drawn whole in a room */
static void test_sizes(const char *store) {
    unsigned most = 0, part_most = 0, read = 0;
    for (unsigned kind = 0x10; kind < 0x60; kind++) {
        char id[40], why[200] = "";
        PeImpModel model;
        snprintf(id, sizeof id, "re2:enemy/em%02x", kind);
        if (pe_imp_catalog_model(store, id, &model, why, sizeof why)) continue;
        unsigned all = 0;
        for (uint32_t p = 0; p < model.parts; p++) {
            const unsigned n = model.part[p].tris + 2 * model.part[p].quads;
            all += n;
            if (kind == 0x2B && n > part_most) part_most = n;   /* the one blown apart whole */
        }
        if (all > most) most = all;
        read++;
        pe_imp_model_free(&model);
    }
    printf("%u enemies, the largest %u triangles, the Super Tyrant's largest part %u\n", read, most, part_most);
    assert(read && most <= PE_RE_STAGE_BODY_TRIANGLES && part_most <= PE_RE_STAGE_PART_TRIANGLES);
}

static void test_disc(const char *store) {
    assert(!pe_imp_add_reader(&g_re2_emd_ps1));
    static const struct { unsigned kind, parts; } k_kinds[] = {{0x30, 0x60036}, {0x34, 0x7FFFFFF}, {0x36, 4}, {0x28, 2}};
    for (unsigned k = 0; k < sizeof k_kinds / sizeof *k_kinds; k++) {
        char id[40], why[200] = "";
        PeImpModel model;
        PeEnemyPack pack;
        PeReShape rest;
        const PeReShapes *shapes = pe_re_shapes_of(store, "re2", k_kinds[k].kind);
        assert(shapes && shapes == pe_re_shapes_of(store, "re2", k_kinds[k].kind));
        unsigned has = 0;
        for (unsigned p = 0; p < PE_RE_SHAPE_PARTS; p++) if (shapes->part[p].blocks) has |= 1u << p;
        assert(has == k_kinds[k].parts);
        snprintf(id, sizeof id, "re2:enemy/em%02x", k_kinds[k].kind);
        if (pe_imp_catalog_model(store, id, &model, why, sizeof why)) { printf("%s: %s\n", id, why); abort(); }
        for (uint32_t b = 1; b < shapes->bones; b++) for (int c = 0; c < 3; c++) assert(model.rel[b][c] == shapes->place[b][c]);
        /* the fight's pack: the shapes know every one of its vertices, so putting it back changes nothing */
        assert(!pe_enemy_build_model(&pack, &model, NULL, why, sizeof why));
        PeEnemyVertex *was = malloc((size_t)pack.vertices * sizeof *was);
        unsigned count[PE_ENEMY_MAX_BONES] = {0}, drawn = 0;
        memcpy(was, pack.vertex, (size_t)pack.vertices * sizeof *was);
        for (int i = 0; i < pack.vertices; i++) count[pack.vertex[i].bone]++;
        for (int b = 0; b < pack.bones; b++) if (shapes->part[b].blocks) assert(shapes->part[b].ordered == count[b]), drawn++;
        pack.source_scale = 1;
        pe_re_shape_pack(&pack, shapes, NULL);
        assert(!memcmp(was, pack.vertex, (size_t)pack.vertices * sizeof *was));
        /* the field's copy: with nothing blended it is the model, face by face */
        PeReShaped *copy = pe_re_shaped_new(&model, shapes);
        assert(copy);
        pe_re_shape_begin(&rest);
        const PeImpModel *m = pe_re_shaped_model(copy, &rest);
        for (uint32_t p = 0; p < model.parts; p++) {
            assert(m->part[p].tris == model.part[p].tris && m->part[p].quads == model.part[p].quads);
            for (uint32_t i = 0; i < model.part[p].tris; i++) assert(!memcmp(m->part[p].tri[i].v, model.part[p].tri[i].v, 18));
            for (uint32_t i = 0; i < model.part[p].quads; i++) assert(!memcmp(m->part[p].quad[i].v, model.part[p].quad[i].v, 24));
        }
        for (uint32_t b = 0; b < model.bones; b++) assert(!memcmp(m->pos[b], model.pos[b], sizeof *model.pos));
        printf("%s: %u shaped parts in the pack, %u sets of places\n", id, drawn, shapes->places);
        for (int i = 0; k_kinds[k].kind == 0x30 && i < 4; i++) {   /* Birkin's mouth: its first place is where the disc has it */
            static const int k_mouth[4] = {32, 85, 92, 104};
            for (int c = 0; c < 3; c++) {
                const uint8_t *uv = model.part[3].tri[k_mouth[i]].uv[c];
                assert(uv[0] < 32 && uv[1] >= 40 && uv[1] < 80);
            }
        }
        pe_re_shaped_free(copy), free(was), pe_enemy_pack_free(&pack), pe_imp_model_free(&model);
    }
    static const unsigned k_bent[] = {0x41, 0x43, 0x28, 0x2F, 0x36, 0x2A, 0x34};
    for (int k = 0; k < 7; k++) {            /* every corner of a one-mesh skin, of adult G's part 2 and G4's neck, has the parts it hangs on */
        char id[40], why[200] = "";
        PeImpModel model;
        const PeReBend *bend = pe_re_bend_of("re2", k_bent[k]);
        snprintf(id, sizeof id, "re2:enemy/em%02x", k_bent[k]);
        if (pe_imp_catalog_model(store, id, &model, why, sizeof why)) { printf("%s: %s\n", id, why); continue; }
        /* Iv_Jh_init, G5a_Jh_init, Ty_Jh_init, Em34_Jh_init: RE2's own joint places for them (each JH_HEAD's Parts0_off and Parts1_off, which take a point to them: so negated) are the model's at rest */
        static const struct { unsigned kind, part; int at[3]; } k_joint[] = {
            {0x2F, 1, {0, 0x373, 0}}, {0x2F, 2, {0, 0x6E6, 0}}, {0x36, 1, {2146, 807, 0}}, {0x36, 3, {800, 500, 0}},
            {0x2A, 1, {-26, 42, -335}}, {0x2A, 2, {-17, 994, -315}}, {0x2A, 4, {-26, 42, 335}}, {0x2A, 5, {-17, 994, 315}},
            {0x34, 10, {-1160, -127, 0}}};
        for (unsigned j = 0; j < sizeof k_joint / sizeof *k_joint; j++)
            for (int c = 0; k_joint[j].kind == k_bent[k] && c < 3; c++) {
                const int at = (int)(model.pos[k_joint[j].part][c] - model.pos[bend->mesh][c]);
                if (at != k_joint[j].at[c]) printf("%s: part %u axis %d at %d, RE2 %d\n", id, k_joint[j].part, c, at, k_joint[j].at[c]);
                assert(at == k_joint[j].at[c]);
            }
        const uint64_t from = SDL_GetTicks();
        PeReBent *bent = pe_re_bent_new(store, "re2", k_bent[k], &model, bend);
        printf("%s: its skin read in %d ms\n", id, (int)(SDL_GetTicks() - from));
        assert(bent);
        for (int quad = 0; quad < 2; quad++)
            for (uint32_t i = 0; i < (quad ? model.part[bend->mesh].quads : model.part[bend->mesh].tris); i++)
                for (int c = 0; c < 3 + quad; c++) assert(pe_re_bent_point(bent, quad, i, c));
        PeEnemyPack pack;                    /* and the fight's pack finds every vertex of that mesh among the points */
        unsigned mesh = 0;
        assert(!pe_enemy_build_model(&pack, &model, NULL, why, sizeof why));
        pack.source_scale = 1;
        for (int i = 0; i < pack.vertices; i++) mesh += pack.vertex[i].bone == bend->mesh && pack.vertex[i].bone2 == PE_ENEMY_NO_BONE;
        PeRePackBent *fight = pe_re_pack_bent_new(store, "re2", k_bent[k], &pack, bend);
        printf("%s: %u of the fight's %u vertices of its mesh bend\n", id, pe_re_pack_bent_count(fight), mesh);
        assert(fight && pe_re_pack_bent_count(fight) == mesh);
        pe_re_pack_bent_free(fight, &pack), pe_enemy_pack_free(&pack);
        pe_re_bent_free(bent), pe_imp_model_free(&model);
    }
    unsigned zombies = 0;                    /* every zombie on the disc has its torn parts (pe_enemy_stump_re2.h) */
    for (unsigned kind = 0x10; kind < 0x20; kind++) {
        char id[40], why[200] = "";
        PeImpModel model;
        PeEnemyPack pack;
        PeRe2Stumps torn;
        snprintf(id, sizeof id, "re2:enemy/em%02x", kind);
        if (pe_imp_catalog_model(store, id, &model, why, sizeof why)) continue;
        assert(!pe_enemy_build_model(&pack, &model, NULL, why, sizeof why));
        pack.source_scale = 1;
        const int none = pe_re2_stumps_make(&torn, &pack, &model);
        printf("%s: %u bones, %u parts, torn parts %s\n", id, model.bones, model.parts, none ? "NONE" : "found");
        if (!none) zombies++;
        pe_re2_stumps_free(&torn), pe_enemy_pack_free(&pack), pe_imp_model_free(&model);
    }
    assert(zombies);
    assert(!pe_re_shapes_of(store, "re2", 0x10) && !pe_re_shapes_of(store, "re9", 0x30));
    pe_re_shapes_clear();
}

/* Adult G grows in front of the player (EM28.C Em28_mv08): from its back alone to its own size, each part in turn */
static void test_adult_g_grows(void) {
    const PeReShapeHost h = {NULL, dice, NULL, NULL};
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_adult_g_before(&s, &m);
    assert(s.weight[1][0] == 0x1000 && s.size[4][0] == 0x200 && !s.size[9][1] && s.size[16][0] == 0x400 && s.size[22][1] == 0xC00);
    assert(!(s.follows & (1u << 2 | 1u << 9 | 1u << 13 | 1u << 16)) && (s.follows & 0x7E9C18) == 0x7E9C18 - (1u << 16 & 0x7E9C18));
    int head = 0, neck = 0, left = 0, leg = 0, body = 0;
    for (m.t0 = 1; m.t0 < 372; m.t0++) {
        pe_re2_shape_adult_g_grows(&s, &m, &h);
        if (!body && !s.weight[1][0]) body = m.t0;
        if (!head && !(s.sized >> 4 & 1)) head = m.t0;
        if (!neck && !(s.sized >> 2 & 1)) neck = m.t0;
        if (!left && !(s.sized >> 9 & 1)) left = m.t0;
        if (!leg && !(s.sized >> 13 & 1)) leg = m.t0;
        if (m.t0 == 0x3C) assert(!s.size[13][1] && !s.size[9][1]);
        pe_re2_shape_adult_g_grew(&s, &m, &h);
        if (m.t0 < 2) assert(s.weight[1][0] == 0x1000);
    }
    printf("adult G: body %d, leg %d, neck %d, left arm %d, head %d\n", body, leg, neck, left, head);
    assert(body > 100 && leg > 0x3D && leg < 0x3D + 80 && neck > 0xA1 && left > 0x65 && head > 0xE7 && head < 371);
    for (int p = 2; p < 23; p++)
        if (s.tinted >> p & 1) assert(s.rgb[p][0] == 0x80 && s.rgb[p][1] == 0x80 && s.rgb[p][2] == 0x80);
    pe_re2_shape_adult_g_grown(&s, &m);
    assert(!s.sized && !s.follows && !s.weight[1][0]);
}

/* Grown, adult G walks up to the player in the field (Em28_mv01), its body kept 1300 from the walls (Sca_ck_em) */
static int strides(void *ctx, unsigned slot, unsigned bank, unsigned move, unsigned frame, int16_t out[3]) {
    (void)ctx, (void)slot;
    if (bank != PE_RE_CLIP_OWN || move != 1) return 0;
    out[0] = (int16_t)(40 * (frame + 1)), out[1] = out[2] = 0;
    return 1;
}

static void test_adult_g_comes(void) {
    static PeReSession s;
    static PeRe2RoomCollision room;
    const PeReScdHost host = {.clip_speed = strides};
    int16_t *w = s.run.works[2], *pl = s.run.works[0];
    PeReEnemyPlacement e = {.slot = 0, .kind = 0x28, .behaviour = 0x4000};
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x28, pl[PE_RE_MEMBER_POS_X] = 9000, pl[PE_RE_MEMBER_POS_Z] = 6000;
    assert(!pe_re2_field_adult_g(&s, &host, &room, &e));   /* its scene still has it */
    e.behaviour = 0;
    assert(!pe_re2_field_adult_g(&s, &host, &room, &e));   /* not grown yet */
    e.behaviour = 1, w[PE_RE_MEMBER_TYPE] = 1;             /* awake, on a later visit: it comes at once */
    double was = hypot(9000, 6000);
    for (int f = 0; f < 200; f++) assert(pe_re2_field_adult_g(&s, &host, &room, &e));
    assert(hypot(9000 - e.x, 6000 - e.z) < was - 4000 && e.x == w[PE_RE_MEMBER_POS_X] && e.z == w[PE_RE_MEMBER_POS_Z]);
    /* a wall across its way */
    memset(&s.run, 0, sizeof s.run), e.x = e.z = e.dir = 0;
    w[0] = 1, w[PE_RE_MEMBER_ID] = 0x28, w[PE_RE_MEMBER_TYPE] = 1, pl[PE_RE_MEMBER_POS_X] = 9000;
    room.count = 1, room.entries[0] = (PeRe2Collider){.x0 = 4000, .z0 = -9000, .x1 = 5000, .z1 = 9000, .floors = 1, .id = 0xFEFF};
    for (int f = 0; f < 200; f++) pe_re2_field_adult_g(&s, &host, &room, &e);
    printf("adult G comes: stopped at %d by a wall at 4000\n", e.x);
    assert(e.x > 2000 && e.x <= 4000 - 1300 + 1);
}

/* G's third form unfolds (EM33.C Em33_Mv_tojo20) */
static void test_g3_unfolds(void) {
    PeReShape s;
    PeReShapeMotion m;
    pe_re2_shape_g3_curled(&s, &m);
    assert(s.whole == 0xD98 && s.weight[18][0] == 0xFFF && s.weight[11][0] == 0xFFF && !s.size[21][1] && s.size[21][0] == 0x1000);
    assert(!pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_STRAINS) && s.weight[10][0] == 0xFFF);
    assert(!pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_STRAINS) && s.weight[10][0] == 0xF00 && s.weight[17][0] == 0xF00);
    m.m0 = 0xFFF;
    for (int f = 0; f < 11; f++) pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_CLAW_OPENS);
    assert(!s.weight[17][0] && s.weight[10][0] >= 0xE00);
    m.m0 = 0xFFF;
    for (int f = 0; f < 16; f++) pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_ARM_OPENS);
    assert(!s.weight[10][0]);
    int n = 1;
    while (!pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_EYE_OPENS)) n++;
    assert(n == 16 && !s.weight[11][0]);
    for (n = 1; !pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_OPENS); n++) {}
    assert(n == 4 && !s.weight[2][0] && !s.weight[19][0] && s.weight[9][0] == 0xFFF - 4 * 0x200);
    for (int f = 0; f < 17; f++) pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_ARMS_OPEN);
    assert(!s.weight[9][0] && !s.weight[6][0] && abs(s.whole - 0xD98) <= 30);
    for (n = 1; !pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_SWELLS); n++) {}
    assert(n == 3 && s.whole == 0x11FF);                   /* past its own size, then back to it */
    for (int f = 0; f < 200; f++) pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_SETTLES);
    assert(s.whole == 0xFFF);
    for (int f = 0; f < 15; f++) pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_TIPS_GROW);
    assert(s.size[20][1] == 0xF00);
    pe_re2_shape_g3_unfolds(&s, &m, PE_RE2_G3_TIPS_GROW);
    assert(s.size[22][1] == 0xFFF);
    pe_re2_shape_g3_unfolded(&s, &m);
    assert(!s.whole && !(s.sized >> 20 & 7));
}

/* A part whose place follows its parent's size (JOINT.C's 0x800) comes in as the parent shrinks */
static void test_follows(void) {
    const int16_t parent[2] = {-1, 0};
    int32_t rel[2][3] = {{0, 0, 0}, {0, 100, -40}};
    PeReShape s;
    pe_re_shape_begin(&s);
    s.size[0][0] = s.size[0][2] = 0x1000, s.size[0][1] = 0x400, s.sized = 1;
    pe_re_shape_places(&k_made, &s, parent, 2, rel);
    const int32_t y = rel[1][1];
    s.follows = 2;
    pe_re_shape_places(&k_made, &s, parent, 2, rel);
    assert(rel[1][1] == y * 0x400 >> 12 && rel[1][2] == -40);
}

/* A skin that bends point by point: the points of a mesh in a made-up file, the row each one goes by, and Ada's
 * table (EM_SUB.C, Aida_Jh_move), which has a row for every one of her 151 points. */
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

static void test_bend_points(void) {
    static const short at[4][3] = {{1, 2, 3}, {-4, 5, -600}, {7, 8, 9}, {7, 8, 9}};
    static const PeReBendPoint row[] = {{0, 0, 1, 4096}, {1, 0, 1, 2048}, {1, 0, 2, 1024}, {3, 1, 2, 0}};
    const PeReBend bend = {.kind = 1, .point = row, .points = 4};
    assert(pe_re_bend_point_at(&bend, at, 4, at[0]) == 0);
    assert(pe_re_bend_point_at(&bend, at, 4, at[1]) == 2);           /* the later of its two rows */
    assert(pe_re_bend_point_at(&bend, at, 4, at[2]) == 3);           /* the first has none, its twin has */
    assert(pe_re_bend_point_at(&bend, at, 3, at[2]) == -1);
    assert(pe_re_bend_point_at(&bend, at, 4, (const short[3]){1, 2, 4}) == -1);

    enum { MESH = 8, BASE = MESH + 12, POINTS = 56 + 4, SIZE = BASE + POINTS + 4 * 8 };
    uint8_t b[SIZE] = {0};
    int16_t (*out)[3] = NULL;
    put32(b + MESH + 8, 2);                                          /* one part: its triangles and its quads */
    put32(b + BASE, POINTS), put32(b + BASE + 4, 4);
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++) {
            b[BASE + POINTS + 8 * i + 2 * k] = (uint8_t)(uint16_t)at[i][k];
            b[BASE + POINTS + 8 * i + 2 * k + 1] = (uint8_t)((uint16_t)at[i][k] >> 8);
        }
    assert(pe_re2_mesh_points(b, SIZE, MESH, 0, &out) == 4 && !memcmp(out, at, sizeof at));
    free(out);
    assert(pe_re2_mesh_points(b, SIZE, MESH, 1, &out) == -1);        /* no such part */
    assert(pe_re2_mesh_points(b, SIZE - 1, MESH, 0, &out) == -1);    /* cut short */
    assert(pe_re2_mesh_points(b, 10, MESH, 0, &out) == -1);
    put32(b + BASE + 4, 0x40000000);
    assert(pe_re2_mesh_points(b, SIZE, MESH, 0, &out) == -1);

    static const unsigned ada[] = {0x41, 0x43};
    for (int i = 0; i < 2; i++) {
        const PeReBend *a = pe_re_bend_of("re2", ada[i]);
        unsigned char has[151] = {0};
        assert(a && a->mesh == 0 && a->points == 155 && !a->rings);
        for (unsigned k = 0; k < a->points; k++) {
            const PeReBendPoint *p = &a->point[k];
            assert(p->number >= 0 && p->number < 151 && p->share >= 0 && p->share <= 4096 && p->part < p->other && p->other < 15);
            has[p->number] = 1;
        }
        for (int k = 0; k < 151; k++) assert(has[k]);
    }
    const PeReBend *g = pe_re_bend_of("re2", 0x28);   /* adult G: part 2's points on parts 2 and 3 (EM_SUB.C Kg_jh0_tbl) */
    unsigned char g_has[52] = {0};
    assert(g && g->mesh == 2 && g->points == 52 && !g->rings);
    for (unsigned k = 0; k < g->points; k++) {
        const PeReBendPoint *p = &g->point[k];
        assert(p->number >= 0 && p->number < 52 && !g_has[p->number] && p->part == 2 && p->other == 3);
        assert(p->share >= 0 && p->share <= 4096 && p->share % 512 == 0);
        g_has[p->number] = 1;
    }
    for (int k = 0; k < 52; k++) assert(g_has[k]);

    /* the nearest point, as a fight's pack has it rounded: its row, the later of two, a twin's, none past `within` */
    assert(pe_re_bend_point_near(&bend, at, 4, (const double[3]){1.4, 2, 2.6}, 1) == 0);
    assert(pe_re_bend_point_near(&bend, at, 4, (const double[3]){-4, 5, -599}, 2) == 2);
    assert(pe_re_bend_point_near(&bend, at, 4, (const double[3]){7, 8.5, 9}, 1) == 3);
    assert(pe_re_bend_point_near(&bend, at, 4, (const double[3]){1, 2, 5}, 1) == -1);
    static const short two[2][3] = {{0, 0, 0}, {10, 0, 0}};
    static const PeReBendPoint far_row[] = {{1, 0, 1, 4096}};
    const PeReBend far_bend = {.kind = 1, .point = far_row, .points = 1};
    assert(pe_re_bend_point_near(&far_bend, two, 2, (const double[3]){2, 0, 0}, 20) == -1);   /* the nearest is stiff */
    assert(pe_re_bend_point_near(&far_bend, two, 2, (const double[3]){8, 0, 0}, 20) == 0);

    /* a point put where two parts take it, for the mesh's part to carry there (EM_SUB.C MulJh) */
    const PeReBendPose still = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}};
    const PeReBendPose turned = {{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}, {10, 20, 30}};
    const double joints[3][3] = {{0, 0, 0}, {0, 0, 0}, {100, 0, 0}}, v[3] = {150, 10, 5};
    double o[3];
    const PeReBendPose at_rest = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {100, 0, 0}};   /* the other part, standing at its joint */
    assert(!pe_re_bend_onto((const PeReBendPose[3]){still, still, at_rest}, joints, 2048, v, o));   /* at rest: as it is */
    assert(fabs(o[0] - v[0]) < 1e-9 && fabs(o[1] - v[1]) < 1e-9 && fabs(o[2] - v[2]) < 1e-9);
    assert(!pe_re_bend_onto((const PeReBendPose[3]){turned, turned, still}, joints, 4096, v, o));   /* its own alone */
    assert(fabs(o[0] - v[0]) < 1e-9 && fabs(o[1] - v[1]) < 1e-9 && fabs(o[2] - v[2]) < 1e-9);
    for (int share = 0; share <= 4096; share += 1024) {
        const PeReBendPose three[3] = {turned, still, turned};
        assert(!pe_re_bend_onto(three, joints, share, v, o));
        for (int r = 0; r < 3; r++) {   /* carried by the mesh's part, it lands between the two */
            double drawn = turned.t[r], one = still.t[r], other = turned.t[r];
            for (int c = 0; c < 3; c++)
                drawn += turned.m[r][c] * (o[c] - joints[0][c]), one += still.m[r][c] * (v[c] - joints[1][c]),
                    other += turned.m[r][c] * (v[c] - joints[2][c]);
            assert(fabs(drawn - (share * one + (4096 - share) * other) / 4096) < 1e-9);
        }
    }
    const PeReBendPose flat = {{{1, 0, 0}, {0, 0, 0}, {0, 0, 1}}, {0, 0, 0}};
    assert(pe_re_bend_onto((const PeReBendPose[3]){flat, still, still}, joints, 0, v, o) == -1);

    /* the light round an elbow: half and half at the joint, its own away from it, and only corners of that limb */
    const PeReBend *a = pe_re_bend_of("re2", 0x43);
    const PeReBendPoint upper = {0, 0, 9, 0}, chest = {0, 0, 9, 2048}, thigh = {0, 1, 2, 0};
    assert(a->joints == 2 && pe_re_bend_joint(a, 0, &upper) == &a->joint[0] && pe_re_bend_joint(a, 13, NULL) == &a->joint[1]);
    assert(!pe_re_bend_joint(a, 0, &chest) && !pe_re_bend_joint(a, 0, &thigh) && !pe_re_bend_joint(a, 0, NULL) && !pe_re_bend_joint(a, 9, NULL));
    const double up[3] = {0.6, -0.8, 0}, end[3] = {0, 1, 0};
    double n[3];
    assert(pe_re_bend_light(1, 0, 200, up, n) == 0.5 && fabs(n[0] - 1) < 1e-9 && fabs(n[1]) < 1e-9);  /* straight out */
    assert(pe_re_bend_light(0, 40, 200, up, n) == 0.5 && pe_re_bend_light(0, -100, 200, up, n) == 0.25);
    assert(pe_re_bend_light(1, 200, 200, up, n) == 0 && n[0] == up[0] && n[1] == up[1]);
    assert(pe_re_bend_light(0, 0, 200, end, n) == 0.5 && n[1] == 1);
    assert(!pe_re_bend_of("re2", 0x45) && !pe_re_bend_of("other", 0x41));
}

/* A fight's pack that bends point by point: found on the disc's points, bent as drawn, put back after */
static void test_pack_bent(void) {
    static const int16_t points[4][3] = {{0, 0, 0}, {150, 0, 0}, {100, 0, 0}, {60, 0, 0}};
    static const PeReBendPoint rows[] = {{0, 0, 1, 4096}, {1, 0, 1, 0}, {2, 0, 1, 2048}};   /* point 3 is stiff */
    const PeReBend bend = {.kind = 1, .mesh = 0, .point = rows, .points = 3};
    static PeEnemyVertex vertex[6];
    static int16_t data[3 + 3 * 2] = {5, -40, 0, 0, 512, 0, 0, 0, 1024};   /* turned about y, the second about z */
    static PeEnemyPack p;
    memset(&p, 0, sizeof p);
    p.bones = 2, p.bone[0] = (PeEnemyBone){-1, 0, 0, 0}, p.bone[1] = (PeEnemyBone){0, 201, 0, 0}, p.source_scale = 2;
    p.vertices = 6, p.vertex = vertex, p.anims = 1, p.anim[0].frames = 1, p.anim[0].data = data;
    const PeEnemyVertex built[6] = {{0, 0, 0, 0, PE_ENEMY_NO_BONE}, {301, 0, 0, 0, PE_ENEMY_NO_BONE},
                                    {200, 1, 0, 0, PE_ENEMY_NO_BONE}, {120, 0, 0, 0, PE_ENEMY_NO_BONE},
                                    {200, 0, 0, 0, 1}, {300, 0, 0, 1, PE_ENEMY_NO_BONE}};
    memcpy(vertex, built, sizeof built);
    assert(!pe_re_pack_bent_of(&p, &bend, points, 0));
    p.source_scale = 0;
    assert(!pe_re_pack_bent_of(&p, &bend, points, 4));
    p.source_scale = 2;
    PeRePackBent *b = pe_re_pack_bent_of(&p, &bend, points, 4);
    assert(b && pe_re_pack_bent_count(b) == 3);          /* not the stiff one, the one on two bones, nor the other part's */
    pe_re_pack_unbend(b, &p);                           /* nothing to put back yet */
    assert(!memcmp(vertex, built, sizeof built));
    pe_re_pack_bend(b, &p, 0, 0);
    static const double share[3] = {1, 0, 0.5};
    for (int i = 0; i < 3; i++) {                        /* drawn by its own part, each lands between the two */
        const double own0[3] = {built[i].x, built[i].y, built[i].z}, own1[3] = {built[i].x - 201.0, built[i].y, built[i].z};
        const double moved[3] = {vertex[i].x, vertex[i].y, vertex[i].z};
        double drawn[3], one[3], two_[3];
        assert(!pe_enemy_bone_point(&p, 0, 0, 0, moved, drawn));
        assert(!pe_enemy_bone_point(&p, 0, 0, 0, own0, one) && !pe_enemy_bone_point(&p, 0, 0, 1, own1, two_));
        for (int r = 0; r < 3; r++) assert(fabs(drawn[r] - (share[i] * one[r] + (1 - share[i]) * two_[r])) < 1);
    }
    assert(vertex[0].x == 0 && vertex[1].x != 301 && !memcmp(&vertex[3], &built[3], 3 * sizeof built[3]));
    pe_re_pack_unbend(b, &p);                           /* back as it was for the rules */
    assert(!memcmp(vertex, built, sizeof built));
    pe_re_pack_bend(b, &p, 0, 0), pe_re_pack_bend(b, &p, 0, 0);   /* drawn twice: bent once */
    pe_re_pack_unbend(b, &p);
    assert(!memcmp(vertex, built, sizeof built));
    pe_re_pack_bend(b, &p, 0, 0);
    vertex[1].x = 305;                                   /* something of its own was written since: that stands */
    pe_re_pack_unbend(b, &p);
    assert(vertex[1].x == 305);
    pe_re_pack_bend(b, &p, 0, 0);                        /* and is where it now bends from */
    pe_re_pack_unbend(b, &p);
    assert(vertex[1].x == 305);
    pe_re_pack_bend(b, &p, 5, 0);                        /* no such move: left as it is */
    assert(vertex[1].x == 305);
    PeEnemyVertex other[6];
    pe_re_pack_bend(b, &p, 0, 0);
    memcpy(other, vertex, sizeof other);
    p.vertex = other;                                    /* another pack's numbers: not its own */
    pe_re_pack_unbend(b, &p);
    assert(!memcmp(other, vertex, sizeof other));
    p.vertex = vertex;
    pe_re_pack_bent_free(b, &p);                         /* put back as it goes */
    assert(vertex[1].x == 305 && !memcmp(&vertex[2], &built[2], 4 * sizeof built[2]));
    pe_re_pack_bent_free(NULL, &p);
}

/* Another hand, a pendant and a ponytail (pe_re_spare.h) */
static void test_spares(void) {
    const PeReSpares *ada = pe_re_spares_of("re2", 0x41), *claire = pe_re_spares_of("re2", 0x51), *sherry = pe_re_spares_of("re2", 0x45);
    assert(ada && claire && sherry && !pe_re_spares_of("re2", 0x50) && !pe_re_spares_of("other", 0x41));
    assert(pe_re_spare_mesh(ada, 0x800, 11) == 15 && pe_re_spare_mesh(ada, 0x400, 11) == 15);      /* Spl_in41, Spl_mv41 */
    assert(pe_re_spare_mesh(ada, 0x300, 11) == 11 && pe_re_spare_mesh(ada, 0x800, 14) == 14 && pe_re_spare_mesh(NULL, 0x800, 11) == 11);
    static const unsigned hands[] = {0x40, 0x42, 0x47, 0x49};                                      /* Spl_in40, Spl_in42, Spl_in47 */
    for (unsigned i = 0; i < 4; i++) {
        const PeReSpares *s = pe_re_spares_of("re2", hands[i]);
        assert(s && pe_re_spare_mesh(s, 0x800, 11) == 15 && pe_re_spare_mesh(s, 0x400, 11) == 11);
        assert(s->parts == (hands[i] == 0x40));                         /* only Irons has a chest past them */
    }
    /* Spl_in40, Spl_in44: Irons's part 16 and Ben's part 15, the root's twins, drawn once a young G comes out of them */
    static const struct { unsigned kind, mesh; } chests[] = {{0x40, 16}, {0x44, 15}, {0x46, 15}};
    for (unsigned i = 0; i < 3; i++) {
        const PeReSpares *s = pe_re_spares_of("re2", chests[i].kind);
        assert(s && s->parts == 1 && s->needs_flag == PE_RE_SPARE_CARRIED && s->part[0].mesh == chests[i].mesh);
        assert(s->part[0].on == 0 && s->part[0].beside && !s->part[0].swing && !s->part[0].at[0] && !s->part[0].at[1]);
    }
    assert(pe_re_spare_mesh(pe_re_spares_of("re2", 0x4A), 0x800, 11) == 0x17);                      /* Spl_in4a */
    assert(pe_re_spare_mesh(sherry, 0x800, 11) == 11 && pe_re_spare_mesh(claire, 0x800, 11) == 11);
    assert(claire->parts == 4 && !claire->needs_flag && sherry->needs_flag && sherry->flag == 0xFF && ada->flag == 0x50);
    assert(sherry->part[0].mesh == 15 && sherry->part[0].at[1] == -0x1AD && sherry->part[0].swing);      /* Spl_in45, Spl_mv45 */
    assert(ada->part[0].mesh == 16 && !ada->part[0].swing);                                         /* Spl_in41: it rides on her */
    assert(claire->part[0].on == 8 && claire->part[3].mesh == 18 && claire->part[3].swing);         /* Spl_in51, Spl_mv51 */
    PeReSwung tail[4] = {0};                                            /* Op_PartsSort05: she runs, and it streams behind her */
    double end[3] = {0};
    for (int k = 0; k < 60; k++) {
        double by[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, to[3] = {200.0 * k, -2500, 0};
        for (unsigned n = 0; n < 4; n++) {
            pe_re_swing_step(&claire->part[n], &tail[n], by, to, 0, 0);
            pe_re_swing_turn(&tail[n], by);
            memcpy(to, tail[n].t, sizeof to);
        }
        memcpy(end, to, sizeof end);
    }
    assert(end[0] < 200 * 59 - 200);
    for (unsigned n = 1; n < claire->parts; n++) assert(claire->part[n].on == claire->part[n - 1].mesh);

    /* Op_PartsSort06, Kami_rot05: at rest it hangs straight; its owner runs along x and it trails behind; stopped, it settles */
    const PeReSparePart *part = &sherry->part[0];
    double flat[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, at[3] = {0, 0, 0}, turn[3][3], most = 0;
    PeReSwung s = {0};
    for (int k = 0; k < 60; k++) pe_re_swing_step(part, &s, flat, at, 0, 0);
    assert(s.on && s.t[0] == 8 && s.t[1] == -0x1AD && abs(s.z) < 8 && abs(s.x) < 8);
    for (int k = 0; k < 30; k++) {
        at[0] += 150;
        pe_re_swing_step(part, &s, flat, at, 0, 0);
        pe_re_swing_turn(&s, turn);
        most = fmin(most, turn[0][1]);                                  /* where its lower end is along x */
        assert(abs(s.z) < 1024);
    }
    assert(most < -.1);
    for (int k = 0; k < 200; k++) pe_re_swing_step(part, &s, flat, at, 0, 0);
    assert(abs(s.z) < 40 && abs(s.x) < 40);
    at[2] += 20;                                                        /* sideways it sways about x */
    pe_re_swing_step(part, &s, flat, at, 0, 0);
    pe_re_swing_turn(&s, turn);
    assert(turn[2][1] < -.05);
    PeReSwung slow = {0}, quick = {0};                                  /* no faster than its game's run */
    double a[3] = {0}, b[3] = {0};
    for (int k = 0; k < 40; k++) {
        a[0] += sherry->runs, b[0] += 3 * sherry->runs;
        pe_re_swing_step(part, &slow, flat, a, 0, 0), pe_re_swing_step(part, &quick, flat, b, 0, sherry->runs);
    }
    assert(sherry->runs == 0x78 && slow.z > 100 && abs(slow.z - quick.z) <= 1 && quick.t[0] == b[0] + 8);
    PeReSparePart stiff = *part;
    stiff.swing = NULL;
    const PeReSwung was = s;
    pe_re_swing_step(&stiff, &s, flat, at, 0, 0);
    assert(!memcmp(&was, &s, sizeof s));
}

int main(void) {
    test_spares();
    test_bend_points();
    test_pack_bent();
    setvbuf(stdout, NULL, _IONBF, 0);
    test_blend();
    test_g1();
    test_g4();
    test_g5();
    test_g5_scenes();
    test_licker_tongue();
    test_adult_g();
    test_adult_g_grows();
    test_adult_g_comes();
    test_g3_unfolds();
    test_follows();
    test_tyrant();
    assert(pe_re2_shape_slide_sets_ok());
    test_slides_unshaped();
    test_g1_mouth();
    test_g4_neck();
    test_lone_parts();
    test_g4_eyes();
    test_g1_eye();
    test_g2();
    test_g3();
    test_deaths();
    test_pack();
    test_sized_pack();
    test_tint();
    test_pack_fold();
    test_slide_pack();
    const char *store = getenv("PE_TEST_RE_STORE");
    if (store && *store) test_disc(store), test_sizes(store), test_scene_sounds(store);
    printf("shapes: ok\n");
    return 0;
}
