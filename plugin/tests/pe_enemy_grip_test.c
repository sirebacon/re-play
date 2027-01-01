/* Enemies that get onto her (enemy/pe_enemy_grip.c, game-neutral) with RE2's three: how long each takes to
 * reach her, what its bites take and when, what a struggle does, and that each ends. */
#include <stdio.h>
#include <string.h>

#include "pe_enemy_grip_re2.h"

static int s_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), s_fail++;                                    \
    } while (0)

/* the host's side: draws that never vary, or a run of them */
typedef struct { int fixed; unsigned seed; int sounds, shakes, bloods, last_sound; } Seen;
static int draw(void *ctx) {
    Seen *s = ctx;
    if (s->fixed >= 0) return s->fixed;
    s->seed = s->seed * 1103515245u + 12345u;
    return (int)(s->seed >> 16 & 0xFF);
}
static void sound(void *ctx, int se) { ((Seen *)ctx)->sounds++, ((Seen *)ctx)->last_sound = se; }
static void shake(void *ctx, int motor, int frames, int from, int to, int delay) {
    CHECK((motor == 0 || motor == 1) && frames > 0 && from >= 0 && from <= 255 && to >= 0 && to <= 255 && delay >= 0);
    ((Seen *)ctx)->shakes++;
}
static void blood(void *ctx, uint32_t effect, int part, int turn, int spread) {
    (void)turn, (void)spread;
    CHECK(effect && part >= -1 && part < 15);
    ((Seen *)ctx)->bloods++;
}

typedef struct {
    int frames, bites, taken, held_at, bite_at, let_go, over, dies, frees_at;
    double top, end_up, near;
    Seen seen;
    PeGripState st;
} Run;

/* a whole grip: she has `life`, presses on every `press`th frame (0 never); the enemy starts `dist` off */
static Run run(const PeGrip *g, PeGripState keep, int life, int press, int shot, double dist, double up, int fixed,
               int clip_frames) {
    Run r = {.held_at = -1, .bite_at = -1, .frees_at = -1, .near = dist, .seen = {.fixed = fixed, .seed = 7}};
    const PeGripHost h = {&r.seen, draw, sound, shake, blood};
    PeGripIn in = {.life = life, .dist = dist, .up = up};
    int clip = 0;
    r.st = keep;
    CHECK(pe_grip_start(g, &r.st, &in, &h) == PE_GRIP_CLIP && pe_grip_clip(g, r.st.clip));
    for (r.frames = 1; r.frames < 3000; r.frames++) {
        in.press = press && r.frames % press == 0, in.shot = shot;
        in.clip_done = ++clip >= clip_frames;
        const int did = pe_grip_step(g, &r.st, &in, &h);
        in.survived = 0;
        if (did & PE_GRIP_CLIP) {
            clip = 0;
            CHECK(pe_grip_clip(g, r.st.clip));
        }
        if (r.st.place == PE_GRIP_FREE && !r.let_go) in.dist -= r.st.ahead;
        if (in.dist < r.near) r.near = in.dist;
        if (r.st.up > r.top) r.top = r.st.up;
        if (r.st.held && r.held_at < 0) r.held_at = r.frames;
        if (did & PE_GRIP_BITES) {
            if (r.bite_at < 0) r.bite_at = r.frames;
            CHECK(r.st.damage > 0 && r.st.held);
            r.bites++;
            if (r.st.damage >= in.life && r.st.spares && in.life > 1) r.taken += in.life - 1, in.life = 1, in.survived = 1;
            else r.taken += r.st.damage, in.life -= r.st.damage;
            in.killed = in.life <= 0;
        }
        if (did & PE_GRIP_LETS_GO) {
            CHECK(!r.st.held);
            r.let_go++, r.frees_at = r.frames;
        }
        if (did & (PE_GRIP_OVER | PE_GRIP_DIES)) { r.over = !!(did & PE_GRIP_OVER), r.dies = !!(did & PE_GRIP_DIES); break; }
        if (in.killed && g->devour_frames && r.st.frame >= g->devour_frames) break;
    }
    r.end_up = r.st.up;
    return r;
}

static void test_crow(void) {
    const PeGripState none = {0};
    Run r = run(&pe_re2_crow_grip, none, 200, 0, 0, 3000, 2000, 0, 8);
    CHECK(r.over && r.let_go == 1 && r.held_at > 0 && r.near < 650);
    /* 100 frames of her, one peck each 5 frames and two draws of 3 (the draw of 0: 2 + 1) and the next */
    CHECK(r.frees_at - r.held_at == 101 && r.bites == 10 && r.taken == 50);
    CHECK(r.top >= 2880 && r.seen.sounds > r.bites);
    Run p = run(&pe_re2_crow_grip, none, 200, 1, 0, 3000, 2000, 0, 8);
    CHECK(p.over && p.frees_at - p.held_at == 26 && p.bites < r.bites);   /* 4 a frame with a key */
    Run low = run(&pe_re2_crow_grip, none, 8, 0, 0, 3000, 2000, 0, 8);
    CHECK(low.over && low.bites == 2 && low.taken == 7);                  /* never her last life */
    /* she moves out of its way: it gives up, and she was never held */
    PeGripState st = {0};
    Seen seen = {.fixed = 0};
    const PeGripHost h = {&seen, draw, sound, shake, blood};
    PeGripIn in = {.life = 200, .dist = 3000, .up = 2000, .bearing = 0x100};
    pe_grip_start(&pe_re2_crow_grip, &st, &in, &h);
    CHECK(!(pe_grip_step(&pe_re2_crow_grip, &st, &in, &h) & PE_GRIP_OVER));
    in.bearing = 0x121;
    CHECK(pe_grip_step(&pe_re2_crow_grip, &st, &in, &h) == PE_GRIP_OVER && !st.held);
    /* Claire's height */
    in = (PeGripIn){.life = 200, .dist = 600, .up = 2700, .player = 1};
    pe_grip_start(&pe_re2_crow_grip, &st, &in, &h);
    pe_grip_step(&pe_re2_crow_grip, &st, &in, &h);
    CHECK(st.held && st.up == 2700);
}

/* Em27_mv04, Em27_pl_on and Em27_gacha_ch */
static void test_young(void) {
    const PeGripState none = {0};
    Run r = run(&pe_re2_embryo_grip, none, 200, 0, 0, 600, 0, 0, 10);
    CHECK(r.over && !r.dies && r.bites == 1 && r.taken == 10 && r.let_go == 1 && r.held_at > 60 && r.bite_at > r.held_at);
    CHECK(r.end_up == 0 && r.top > 2200 && r.top < 2700 && !r.st.safe);
    CHECK(r.st.born && r.st.life == 0);
    r = run(&pe_re2_embryo_grip, r.st, 200, 0, 0, 600, 0, 0, 10);         /* its second bite is its last */
    CHECK(r.dies && !r.over && r.bites == 1);
    Run p = run(&pe_re2_embryo_grip, none, 200, 1, 0, 600, 0, 0, 10);     /* shaken off before it bites */
    CHECK(p.over && !p.bites && p.let_go == 1 && p.st.life == 1);
    Run s = run(&pe_re2_embryo_grip, none, 200, 1, 1, 600, 0, 0, 10);     /* sooner as she fires */
    CHECK(s.over && !s.bites && s.frames < p.frames);
    Run shot = run(&pe_re2_embryo_grip, none, 200, 0, 1, 600, 0, 0, 10);
    CHECK(shot.over && !shot.bites && shot.frames > s.frames && shot.frames < p.frames);
    CHECK(shot.st.out == 300);
    Run k = run(&pe_re2_embryo_grip, none, 5, 0, 0, 600, 0, 0, 10);       /* its bite kills her: down her throat */
    CHECK(!k.over && !k.dies && !k.let_go && k.st.frame == pe_re2_embryo_grip.devour_frames);
    CHECK(k.st.size == 0 && k.st.out < 250 && k.seen.bloods > 90);
    {   /* revived as it goes down: it is off her, whole again, and lands */
        Seen seen = {.fixed = 0};
        const PeGripHost h = {&seen, draw, sound, shake, blood};
        PeGripIn in = {.life = 200};
        int did = pe_grip_step(&pe_re2_embryo_grip, &k.st, &in, &h), n = 0;
        CHECK((did & PE_GRIP_LETS_GO) && !k.st.held && k.st.size == 4096);
        while (!(did & (PE_GRIP_OVER | PE_GRIP_DIES)) && n++ < 200) did = pe_grip_step(&pe_re2_embryo_grip, &k.st, &in, &h);
        CHECK(n < 200 && k.st.up == 0);
    }
    for (int i = 0; i < 50; i++) {                                         /* whatever it draws, it ends */
        PeGripState seed = {0};
        Run a = run(&pe_re2_embryo_grip, seed, 200, i % 5, 0, 600, 0, i * 5, 10);
        CHECK((a.over || a.dies) && a.let_go == 1);
    }
}

/* PLDAMAGE_EM of EM3A.C: held, drained, let go */
static void test_moth(void) {
    const PeGripState none = {0};
    Run r = run(&pe_re2_moth_grip, none, 200, 0, 0, 1800, 2900, 1, 26);
    CHECK(r.over && r.held_at == 1 && r.let_go == 1 && r.bites == 7 && r.taken == 21);
    CHECK(r.near > 900 && r.near < 1300 && r.end_up == 783 && r.st.rest == 120 && !r.st.safe && r.seen.last_sound == 7);
    Run p = run(&pe_re2_moth_grip, none, 200, 1, 0, 1800, 2900, 1, 26);
    CHECK(p.over && p.bites < r.bites && p.frees_at < r.frees_at);
    Run k = run(&pe_re2_moth_grip, none, 5, 0, 0, 1800, 2900, 1, 26);
    CHECK(k.bites == 2 && k.let_go == 1);
}

int main(void) {
    test_crow();
    test_young();
    test_moth();
    if (!s_fail) puts("enemy grip tests passed");
    return s_fail != 0;
}
