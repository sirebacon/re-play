/* An enemy's scenes (enemy/pe_enemy_stage.c, game-neutral) and RE2's G last form's on them
 * (pe_enemy_scene_re2.c): its entrance, death and taking Aya run to their ends, in time for the game's
 * wait, and a clip that ends early in a timed stage plays again, or the other one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_scene_re2.h"
#include "pe_enemy_stage.h"
#include "pe_re_shape_re2.h"

static int s_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), s_fail++;                                    \
    } while (0)

/* a scene run as the host does: clips of 30 frames end on their last; returns its frames, or -1 */
static int run(const PeStage *list, int n, int *cues, int *marks) {
    PeStageRun r;
    PeStageDo d;
    PeReShape s;
    int clip_at = 0;
    pe_re_shape_begin(&s);
    pe_stage_begin(&r);
    for (int frame = 0; frame < 5000; frame++) {
        if (!pe_stage_step(list, n, &r, clip_at == 29, 0.9, &d)) return frame;
        clip_at = d.start ? 0 : clip_at + 1;
        *cues += d.fired;
        if (d.stage->mark) (*marks)++;
        if (d.start) CHECK(d.clip || d.role == 0);   /* by name, or its idle */
        if (d.stage->mark == PE_G5_MARK_SINK && pe_re2_shape_g5_sink(&s)) pe_stage_next(&r);
    }
    return -1;
}

static void test_scenes(void) {
    int cues = 0, marks = 0;
    const int enter = run(pe_g5_entrance, pe_g5_entrance_stages, &cues, &marks);
    CHECK(enter > 90 + 90 + 110 + 110 + 61);   /* its timed stages, and the clips between */
    CHECK(enter < 1000);
    CHECK(cues >= 20 && marks > 0);
    cues = marks = 0;
    const int death = run(pe_g5_death, pe_g5_death_stages, &cues, &marks);
    CHECK(death > 250 && death < 1200);   /* it ends, once it has sunk */
    CHECK(cues >= 4);
    cues = marks = 0;
    const int swallow = run(pe_g5_swallow, pe_g5_swallow_stages, &cues, &marks);
    CHECK(swallow == 30 + PE_G5_CHEW_FRAMES);
    CHECK(swallow < 300);   /* within the game's wait for a finish */
    /* every clip a scene names is one the battle adds */
    const PeStage *lists[] = {pe_g5_entrance, pe_g5_death, pe_g5_swallow};
    const int counts[] = {pe_g5_entrance_stages, pe_g5_death_stages, pe_g5_swallow_stages};
    for (int l = 0; l < 3; l++)
        for (int i = 0; i < counts[l]; i++) {
            const char *names[] = {lists[l][i].clip, lists[l][i].again_clip, lists[l][i].alt_clip};
            for (int k = 0; k < 3; k++) {
                int found = !names[k];
                for (int c = 0; c < pe_g5_scene_clip_count && !found; c++) found = !strcmp(names[k], pe_g5_scene_clips[c].name);
                CHECK(found);
            }
        }
}

/* the deaths of the adult G and the fourth form run to their ends, on clips the battle adds */
static void test_deaths(void) {
    static const struct { int kind, marks; } k[] = {{0x28, PE_ADULT_MARK_SWELLS}, {0x34, PE_G4_MARK_SWELLS}};
    for (int i = 0; i < 2; i++) {
        const PeStage *list = i ? pe_g4_death : pe_adult_g_death;
        const int n = i ? pe_g4_death_stages : pe_adult_g_death_stages;
        int clips = 0, frame = 0, swells = 0, clip_at = 0;
        const PeG5SceneClip *own = pe_g_scene_clips(k[i].kind, &clips);
        PeStageRun r;
        PeStageDo d;
        pe_stage_begin(&r);
        for (; frame < 5000 && pe_stage_step(list, n, &r, clip_at == 29, 0.9, &d); frame++) {
            clip_at = d.start ? 0 : clip_at + 1;
            int found = !d.clip;
            for (int c = 0; c < clips && !found; c++) found = !strcmp(d.clip, own[c].name);
            CHECK(found && d.stage->mark);
            for (int c = 0; c < d.fired; c++) {
                int shakes = 0;
                if (d.cue[c]->what == PE_CUE_SHAKE) CHECK(pe_g_scene_shakes(d.cue[c]->value, &shakes) && shakes == 1);
            }
            if (d.stage->mark == k[i].marks) swells++;
            if (swells == 400 || (swells > 400 && d.stage->frames < 0 && d.stage->mark != k[i].marks)) pe_stage_next(&r);
        }
        CHECK(swells == 400 && frame == 30 + 400 + 1);
    }
    int n = 0;
    CHECK(pe_g_scene_shakes(PE_G5_SHAKE_DIES, &n) && n == 10);
    CHECK(pe_g_scene_shakes(PE_G5_SHAKE_STILL, &n) && n == 14);
    CHECK(!pe_g_scene_shakes(99, &n) && !n);
    CHECK(!pe_g_scene_clips(0x10, &n) && !n);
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
    test_scenes();
    test_deaths();
    test_stage_again();
    if (s_fail) return 1;
    puts("enemy stage: ok");
    return 0;
}
