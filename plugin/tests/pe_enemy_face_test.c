/* An enemy's face and scenes (enemy/pe_enemy_face.c, pe_enemy_stage.c) and RE2's G last form on them
 * (pe_enemy_face_re2.c): the swing, the eyes, what is sent (only changes, so a still face costs
 * nothing), the bite, the chew, the dying mouth, and its entrance and death running to their ends. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_face.h"
#include "pe_enemy_face_re2.h"
#include "pe_enemy_stage.h"

static int s_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), s_fail++;                                    \
    } while (0)

static unsigned s_seed = 1;
static int byte_draw(void *user) {
    (void)user;
    s_seed = s_seed * 1103515245u + 12345u;
    return (int)(s_seed >> 16) & 0xFF;
}

/* sends what is due, as the host does; how many went */
static unsigned send(PeFace *f) {
    const unsigned before = f->sends;
    for (int t = 0; t < PE_FACE_TARGETS; t++) pe_face_weight_due(f, t);
    for (int g = 0; g < PE_FACE_GROUPS; g++) pe_face_shift_due(f, g);
    return f->sends - before;
}

static void test_swing(void) {
    const PeSwing s = {{6, 162, 8000}, {8, 192, -548}};
    PeSwingState st;
    pe_swing_begin(&s, &st);
    int w = 0, hi = 0, lo = 0, turns = 0, was = 0;
    for (int i = 0; i < 2000; i++) {
        w = pe_swing_step(&s, &st, w);
        if (w > hi) hi = w;
        if (w < lo) lo = w;
        if (st.down != was) turns++, was = st.down;
    }
    CHECK(hi > 8000 && hi < 8000 + 162 * 30);   /* past its turn, by what it slows over */
    CHECK(lo < -548 && lo > -548 - 192 * 30);
    CHECK(turns >= 4);                          /* it goes on opening and closing */
}

static void test_wander(void) {
    const PeWander w = {-15, 15, 3, 2, 3};
    PeWanderState e;
    memset(&e, 0, sizeof e);
    pe_wander_target(&e, 12, -9);
    int out = 0;
    for (int i = 0; i < 200; i++) {
        pe_wander_step(&w, &e);
        out |= e.at[0] < -15 || e.at[0] > 15 || e.at[1] < -15 || e.at[1] > 15;
    }
    CHECK(!out);
    CHECK(e.at[0] == 12 && e.at[1] == -9);   /* it settles on its place */
    CHECK(e.speed[0] == 0 && e.speed[1] == 0);
}

static void test_sends(void) {
    PeFace f;
    pe_face_reset(&f);
    CHECK(send(&f) == 0);   /* nothing moved: nothing sent */
    f.weight[0] = 100;
    CHECK(send(&f) == 1);
    CHECK(send(&f) == 0);   /* the same again: not sent again */
    f.shift[1][0] = 3;
    CHECK(send(&f) == 1);
    pe_face_resend(&f);
    CHECK(send(&f) == PE_FACE_TARGETS + PE_FACE_GROUPS);
    CHECK(send(&f) == 0);
}

/* G idles: sends are exactly the values that changed, never more than its 4 weights and 2 eyes a
 * frame, and none once its face is still */
static void test_g5_idle_sends(void) {
    PeG5Face g;
    PeFace f;
    PeG5FaceOut o;
    pe_g5_face_begin(&g);
    pe_face_reset(&f);
    unsigned changes = 0, sent = 0;
    for (unsigned frame = 0; frame < 900; frame++) {
        const PeG5FaceIn in = {.rnd = byte_draw, .frame = frame};
        int was_w[4], was_s[2][2];
        memcpy(was_w, g.w, sizeof was_w);
        for (int e = 0; e < 2; e++) was_s[e][0] = pe_g5_eye_du(&g, e), was_s[e][1] = pe_g5_eye_dv(&g, e);
        pe_g5_face_step(&g, &in, &o, &f);
        for (int t = 0; t < 4; t++) changes += g.w[t] != was_w[t];
        for (int e = 0; e < 2; e++) changes += pe_g5_eye_du(&g, e) != was_s[e][0] || pe_g5_eye_dv(&g, e) != was_s[e][1];
        const unsigned n = send(&f);
        CHECK(n <= 6);
        sent += n;
        CHECK(!o.bit && !o.bite_lands);   /* no bite unless the host says it may */
        CHECK(pe_g5_eye_du(&g, 0) >= -15 && pe_g5_eye_du(&g, 0) <= 15);
    }
    CHECK(sent == changes);
    CHECK(sent < 900 * 6);   /* the eyes rest on their places a good part of the time */
    /* a still face: the dying mouth closed, the eyes held ahead, settled */
    pe_g5_mouth_set(&g, PE_G5_MOUTH_DYING);
    g.eyes_still = 1;
    for (int e = 0; e < 2; e++) pe_wander_target(&g.eye[e], 0, 0);
    for (unsigned frame = 0; frame < 900; frame++) {
        const PeG5FaceIn in = {.rnd = byte_draw, .frame = frame};
        pe_g5_face_step(&g, &in, &o, &f);
        send(&f);
    }
    CHECK(g.step == 5 && g.w[PE_G5_OPEN] < 0);
    const unsigned before = f.sends;
    for (unsigned frame = 0; frame < 300; frame++) {
        const PeG5FaceIn in = {.rnd = byte_draw, .frame = frame};
        pe_g5_face_step(&g, &in, &o, &f);
        send(&f);
    }
    CHECK(f.sends == before);   /* nothing goes to the game for a face that doesn't move */
}

static void test_g5_bite(void) {
    PeG5Face g;
    PeG5FaceOut o;
    pe_g5_face_begin(&g);
    PeG5FaceIn in = {.rnd = byte_draw, .may_bite = 1};
    pe_g5_face_step(&g, &in, &o, NULL);
    CHECK(o.bit && g.mode == PE_G5_MOUTH_BITE);
    in.may_bite = 0, in.aya_at_mouth = 1;
    int lands = 0, forward = 0, top = 0, frames = 0, reach = 0;
    while (g.mode == PE_G5_MOUTH_BITE && frames < 400) {
        in.frame = (unsigned)++frames;
        pe_g5_face_step(&g, &in, &o, NULL);
        lands += o.bite_lands, forward += o.forward;
        if (g.w[PE_G5_REACH] > top) top = g.w[PE_G5_REACH];
        if (g.reach > reach) reach = g.reach;
    }
    CHECK(g.mode == PE_G5_MOUTH_IDLE);
    CHECK(frames < 200);           /* a bite is over in a few seconds */
    CHECK(lands == 1);             /* it lands once */
    CHECK(top > 5572);             /* its mouth shoots out past RE2's mark */
    CHECK(reach == PE_G5_REACH_MAX && g.reach < reach && g.reach >= PE_G5_REACH_MIN);   /* it draws back slowly, as RE2 */
    CHECK(forward > 0);
    CHECK(g.rest == 5);
    in.may_bite = 1;   /* not again until its rest is over */
    pe_g5_face_step(&g, &in, &o, NULL);
    CHECK(!o.bit);
}

static void test_g5_chew_and_enter(void) {
    PeG5Face g;
    PeG5FaceOut o;
    pe_g5_face_begin(&g);
    pe_g5_mouth_set(&g, PE_G5_MOUTH_CHEW);
    int bites = 0, hi = 0;
    for (unsigned frame = 0; frame < 150; frame++) {
        const PeG5FaceIn in = {.rnd = byte_draw, .frame = frame};
        const int was = g.step;
        pe_g5_face_step(&g, &in, &o, NULL);
        bites += was == 2 && g.step == 3;
        if (g.w[PE_G5_OPEN] > hi) hi = g.w[PE_G5_OPEN];
    }
    CHECK(bites >= 2 && hi > 10000);   /* it chews over and over */
    pe_g5_face_begin(&g);
    pe_g5_mouth_set(&g, PE_G5_MOUTH_ENTER);
    int slow = 0;
    for (unsigned frame = 0; frame < 600; frame++) {
        const PeG5FaceIn in = {.rnd = byte_draw, .frame = frame};
        pe_g5_face_step(&g, &in, &o, NULL);
        slow |= g.step == 7;
        CHECK(!o.bit);
    }
    CHECK(slow);   /* once it has closed it goes on with RE2's slow chew */
}

/* a scene run as the host does: clips of 30 frames end on their last; returns its frames, or -1 */
static int run(const PeStage *list, int n, int *cues, int *marks, int sink) {
    PeStageRun r;
    PeStageDo d;
    int clip_at = 0, w = 0;
    pe_stage_begin(&r);
    for (int frame = 0; frame < 5000; frame++) {
        if (!pe_stage_step(list, n, &r, clip_at == 29, 0.9, &d)) return frame;
        clip_at = d.start ? 0 : clip_at + 1;
        *cues += d.fired;
        if (d.stage->mark) (*marks)++;
        if (d.stage->mark == sink && sink && pe_g5_sink_step(&w)) pe_stage_next(&r);
    }
    return -1;
}

static void test_scenes(void) {
    int cues = 0, marks = 0;
    const int enter = run(pe_g5_entrance, pe_g5_entrance_stages, &cues, &marks, 0);
    CHECK(enter > 90 + 90 + 110 + 110 + 61);   /* its timed stages, and the clips between */
    CHECK(enter < 1000);
    CHECK(cues >= 20 && marks > 0);
    cues = marks = 0;
    const int death = run(pe_g5_death, pe_g5_death_stages, &cues, &marks, PE_G5_MARK_SINK);
    CHECK(death > 250 && death < 1200);   /* it ends, once it has sunk */
    CHECK(cues >= 4);
    cues = marks = 0;
    const int swallow = run(pe_g5_swallow, pe_g5_swallow_stages, &cues, &marks, 0);
    CHECK(swallow == 30 + PE_G5_CHEW_FRAMES);
    CHECK(swallow < 300);   /* within the game's wait for a finish */
    int w = 0, frames = 0;
    while (!pe_g5_sink_step(&w) && frames < 2000) frames++;
    CHECK(frames > 400 && frames < 600 && w > 4096);
    CHECK(pe_g5_rise_weight(4096) == 8830);
}

/* a clip that ends early in a timed stage plays again, or one time in alt_in the other */
static void test_stage_again(void) {
    static const PeStage list[] = {{.clip = "a", .frames = 100, .again_clip = "b", .alt_clip = "c", .alt_in = 4}};
    PeStageRun r;
    PeStageDo d;
    pe_stage_begin(&r);
    CHECK(pe_stage_step(list, 1, &r, 0, 0.5, &d) && d.start && !strcmp(d.clip, "a"));
    CHECK(pe_stage_step(list, 1, &r, 1, 0.5, &d) && d.start && !strcmp(d.clip, "b"));
    CHECK(pe_stage_step(list, 1, &r, 1, 0.1, &d) && d.start && !strcmp(d.clip, "c"));
    CHECK(pe_stage_step(list, 1, &r, 0, 0.1, &d) && !d.start);
    static const PeStage held[] = {{.role = PE_STAGE_ROLE(1), .hold = 1, .frames = 3}};
    pe_stage_begin(&r);
    CHECK(pe_stage_step(held, 1, &r, 0, 0, &d) && d.start && d.role == 1 && d.hold && !d.clip);
    CHECK(pe_stage_step(held, 1, &r, 1, 0, &d) && !d.start);   /* a held clip doesn't start again */
    CHECK(pe_stage_step(held, 1, &r, 0, 0, &d));
    CHECK(!pe_stage_step(held, 1, &r, 0, 0, &d));
}

int main(void) {
    test_swing();
    test_wander();
    test_sends();
    test_g5_idle_sends();
    test_g5_bite();
    test_g5_chew_and_enter();
    test_scenes();
    test_stage_again();
    if (s_fail) return 1;
    puts("enemy face: ok");
    return 0;
}
