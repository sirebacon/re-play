/* The moves an enemy fights with, kept in its pack (host-pe1/pe_re_enemy_clips.c), on a made-up pack: they come
 * back as the game's own add_clip makes them, the rest of the pack is as it was, and a changed list is noticed. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_build.h"
#include "pe_file_io.h"
#include "pe_re_enemy_clips.h"

#define BONES 2
#define WORDS (3 + 3 * BONES)
#define DIR "re-enemy-clips"

static int s_reads;

/* Three moves of 2, 3 and 4 frames, each word its own value */
static int read_set(void *ctx, const char *set, PeImpAnimation *out, char *why, size_t n) {
    s_reads++;
    if (ctx) { snprintf(why, n, "no disc"); return -1; }
    memset(out, 0, sizeof *out);
    out->bones = BONES, out->moves = 3;
    out->move = calloc(3, sizeof *out->move);
    for (unsigned m = 0; m < 3; m++) {
        out->move[m].frames = 2 + m;
        out->move[m].data = malloc(out->move[m].frames * WORDS * sizeof(int16_t));
        for (unsigned i = 0; i < out->move[m].frames * WORDS; i++)
            out->move[m].data[i] = (int16_t)(1000 * m + i + (strcmp(set, "own") ? 500 : 0));
    }
    return 0;
}

static void make_pack(void) {
    static PeEnemyVertex vertex[3] = {{1, 2, 3, 0, PE_ENEMY_NO_BONE}, {4, -50, 6, 1, PE_ENEMY_NO_BONE}, {7, 8, 9, 1, 0}};
    static PeEnemyTriangle triangle[1] = {{{0, 1, 2}, {0, 1, 2}, {1, 2, 3}, 0}};
    static uint16_t palette[256] = {1, 2, 3};
    static uint8_t pixels[4 * 256] = {9, 8, 7};
    static int16_t idle[2 * WORDS] = {11, 12, 13, 14}, bite[3 * WORDS] = {21, 22};
    static uint16_t event[3] = {0, PE_ENEMY_EVENT_HIT | 1, 0};
    static int16_t travel[9] = {5, 0, -5}, pcm[4] = {1, -1, 2, -2};
    PeEnemyPack p = {.hp = 80, .exp = 13, .defense = 7, .fps = 30, .yaw = 3072, .speed = 8, .charge = 40, .radius = 250,
                     .stagger = 1, .altitude = 440, .source_scale = 0.172843, .bones = BONES, .vertices = 3, .triangles = 1,
                     .bone = {{-1, 0, 0, 0}, {0, 0, -40, 0}}, .vertex = vertex, .triangle = triangle, .tex_w = 256, .tex_h = 4,
                     .palettes = 1, .palette = palette, .pixels = pixels, .anims = 2, .attacks = 1, .sounds = 2, .hurt_sound = 1};
    snprintf(p.name, sizeof p.name, "MADE \"UP\"");
    snprintf(p.source, sizeof p.source, "game:enemy/em10"), snprintf(p.next_form, sizeof p.next_form, "game:enemy/em11");
    p.anim[0] = (PeEnemyAnim){"idle", 2, idle, NULL, NULL};
    p.anim[1] = (PeEnemyAnim){"bite", 3, bite, event, travel};
    p.attack[0] = (PeEnemyAttack){1, 24, 370, 25, 1, 40};
    p.sound[1] = (PeEnemySound){22050, 4, pcm};
    char why[160] = "";
    if (pe_enemy_write(&p, DIR, why, sizeof why)) { fprintf(stderr, "%s\n", why); abort(); }
}

static void load(PeEnemyPack *p) {
    char why[160] = "";
    if (pe_enemy_pack_load(p, DIR, why, sizeof why)) { fprintf(stderr, "%s\n", why); abort(); }
}

static void same_pack(const PeEnemyPack *a, const PeEnemyPack *b) {      /* all but the anims b has more of */
    assert(!strcmp(a->name, b->name) && !strcmp(a->source, b->source) && !strcmp(a->next_form, b->next_form));
    assert(a->hp == b->hp && a->exp == b->exp && a->defense == b->defense && a->fps == b->fps && a->yaw == b->yaw);
    assert(a->speed == b->speed && a->charge == b->charge && a->radius == b->radius && a->stagger == b->stagger);
    assert(a->altitude == b->altitude && a->source_scale == b->source_scale && a->source_scale > 0.17);
    assert(a->bones == b->bones && !memcmp(a->bone, b->bone, sizeof a->bone));
    assert(a->vertices == b->vertices && !memcmp(a->vertex, b->vertex, sizeof *a->vertex * (size_t)a->vertices));
    assert(a->triangles == b->triangles && !memcmp(a->triangle, b->triangle, sizeof *a->triangle * (size_t)a->triangles));
    assert(!memcmp(a->palette, b->palette, 512) && !memcmp(a->pixels, b->pixels, 1024));
    assert(a->attacks == b->attacks && !memcmp(a->attack, b->attack, sizeof *a->attack * (size_t)a->attacks));
    assert(a->sounds == b->sounds && a->hurt_sound == b->hurt_sound && a->sound[1].frames == 4);
    assert(!memcmp(a->sound[1].pcm, b->sound[1].pcm, 8) && !memcmp(a->role, b->role, sizeof a->role));
    for (int i = 0; i < a->anims; i++) {
        const PeEnemyAnim *x = &a->anim[i], *y = &b->anim[i];
        assert(!strcmp(x->name, y->name) && x->frames == y->frames);
        assert(!memcmp(x->data, y->data, sizeof(int16_t) * WORDS * (size_t)x->frames));
        assert(!x->event == !y->event && !x->travel == !y->travel);
        assert(!x->event || !memcmp(x->event, y->event, 2 * (size_t)x->frames));
        assert(!x->travel || !memcmp(x->travel, y->travel, 6 * (size_t)x->frames));
    }
}

int main(void) {
    static const PeReBattleClip clips[] = {{"crawl", 1, "sub0"}, {"fall", 0, "sub0"}, {"lunge", 2, NULL}, {"none", 7, NULL}};
    static const PeReBattleClip moved[] = {{"crawl", 2, "sub0"}, {"fall", 0, "sub0"}, {"lunge", 2, NULL}, {"none", 7, NULL}};
    PeEnemyPack before, after, game;
    char why[160] = "";
    make_pack();
    pe_re_enemy_clips_forget(DIR);
    load(&before);
    assert(before.anims == 2 && before.attack[0].hit == 1 && before.anim[1].travel);
    assert(pe_re_enemy_clips_state(DIR, clips, 4) == PE_RE_CLIPS_MISSING);
    assert(pe_re_enemy_clips_state(DIR, NULL, 0) == PE_RE_CLIPS_CURRENT);        /* a kind that needs none */

    assert(pe_re_enemy_clips_add(DIR, clips, 4, read_set, NULL, why, sizeof why) == 3);   /* there is no move 7 */
    assert(s_reads == 2);                                                        /* each set once */
    load(&after);
    assert(after.anims == 5);
    same_pack(&before, &after);

    /* as the game adds them when a fight starts */
    load(&game);
    for (int i = 0; i < 3; i++) {
        PeImpAnimation set;
        assert(!read_set(NULL, clips[i].set ? clips[i].set : "own", &set, why, sizeof why));
        assert(pe_enemy_add_clip(&game, &set, clips[i].move, clips[i].name, why, sizeof why) >= 0);   /* (there already) */
        pe_imp_animation_free(&set);
        const PeEnemyAnim *x = &game.anim[5 + i], *y = &after.anim[2 + i];
        assert(!strcmp(x->name, y->name) && x->frames == y->frames && !y->travel);
        assert(!memcmp(x->data, y->data, sizeof(int16_t) * WORDS * (size_t)x->frames));
        for (int k = 0; k < y->frames; k++) assert(!y->event[k]);
        assert(y->data[0] == 11 && y->data[2] == 13);                            /* where it stands idle */
    }
    pe_enemy_pack_free(&game), pe_enemy_pack_free(&after);

    assert(pe_re_enemy_clips_state(DIR, clips, 4) == PE_RE_CLIPS_CURRENT);       /* the one left out isn't asked for again */
    assert(pe_re_enemy_clips_state(DIR, moved, 4) == PE_RE_CLIPS_STALE);
    assert(pe_re_enemy_clips_state(DIR, clips, 3) == PE_RE_CLIPS_STALE);

    /* several of its moves in one clip, end to end */
    static const uint8_t k_then[] = {2, 1}, k_gone[] = {2, 9};
    static const PeReBattleClip joined[] = {{"all", 0, NULL, k_then, 2}, {"gone", 0, NULL, k_gone, 2}};
    make_pack(), pe_re_enemy_clips_forget(DIR);
    assert(pe_re_enemy_clips_add(DIR, joined, 2, read_set, NULL, why, sizeof why) == 1);
    load(&after);
    const PeEnemyAnim *all = &after.anim[pe_enemy_pack_anim(&after, "all")];
    assert(all->frames == 2 + 4 + 3 && all->data[2 * WORDS + 1] == 2001 && all->data[6 * WORDS + 1] == 1001);
    pe_enemy_pack_free(&after);
    assert(pe_re_enemy_clips_state(DIR, joined, 2) == PE_RE_CLIPS_CURRENT);
    assert(pe_re_enemy_clips_state(DIR, (PeReBattleClip[]){{"all", 0, NULL, k_then, 1}, joined[1]}, 2) == PE_RE_CLIPS_STALE);
    make_pack(), pe_re_enemy_clips_forget(DIR);
    pe_re_enemy_clips_add(DIR, clips, 4, read_set, NULL, why, sizeof why);

    /* the room's own moves, one room's after another's under the same name */
    static const PeReRoomClip here[] = {{"own", "feeding_2"}, {"game:other", "feeding_3"}}, there[] = {{"game:other", "feeding_2"}};
    assert(pe_re_enemy_clips_room(DIR, here, 2, read_set, NULL, why, sizeof why) == 2);
    load(&after);
    assert(after.anims == 7 && after.anim[5].data[1] == 1 && after.anim[5].data[4] == 4 && after.anim[6].data[4] == 504);
    same_pack(&before, &after);
    pe_enemy_pack_free(&after);
    s_reads = 0;
    assert(pe_re_enemy_clips_room(DIR, here, 2, read_set, NULL, why, sizeof why) == 2 && !s_reads);
    assert(pe_re_enemy_clips_room(DIR, there, 1, read_set, NULL, why, sizeof why) == 1 && s_reads == 1);
    load(&after);
    assert(after.anims == 6 && !strcmp(after.anim[5].name, "feeding_2") && after.anim[5].data[4] == 504);
    same_pack(&before, &after);
    pe_enemy_pack_free(&after);
    assert(pe_re_enemy_clips_state(DIR, clips, 4) == PE_RE_CLIPS_CURRENT);

    make_pack();                                                                 /* the game built the pack anew */
    assert(pe_re_enemy_clips_state(DIR, clips, 4) == PE_RE_CLIPS_MISSING);

    /* no disc: the pack stays whole, its moves the game's to add */
    pe_re_enemy_clips_forget(DIR);
    assert(pe_re_enemy_clips_add(DIR, clips, 4, read_set, "", why, sizeof why) == 0);
    load(&after);
    assert(after.anims == 2);
    same_pack(&before, &after);
    pe_enemy_pack_free(&after), pe_enemy_pack_free(&before);
    assert(pe_re_enemy_clips_add("no-such-pack", clips, 4, read_set, NULL, why, sizeof why) == -1 && why[0]);
    puts("pe_re_enemy_clips_test: OK");
    return 0;
}
