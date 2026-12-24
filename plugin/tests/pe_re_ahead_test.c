/* The next room read ahead (host-pe1/pe_re_ahead.c) on a made-up store: what was asked for comes back whole,
 * whether it was ready, being read or not begun; what nobody takes is freed; packs are made once and logged
 * on the main thread. Run it with a thread checker too. */
#undef NDEBUG
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "pe_re_ahead.h"
#include "pe_re_enemy_packs.h"

static SDL_AtomicInt s_reads, s_models, s_released, s_packs, s_slow;
static int s_logs;
static SDL_ThreadID s_main;

/* A model whose part count tells which asset it is; "bad" can't be read. */
static int number(const char *id) { return atoi(id + strcspn(id, "0123456789")); }
int pe_imp_catalog_model(const char *root, const char *id, PeImpModel *m, char *why, size_t n) {
    assert(!strcmp(root, "store"));
    SDL_AddAtomicInt(&s_reads, 1);
    memset(m, 0, sizeof *m);
    SDL_Delay((Uint32)SDL_GetAtomicInt(&s_slow));
    if (strstr(id, "bad")) { snprintf(why, n, "no %s", id); return -1; }
    m->bones = (uint32_t)number(id), m->image = malloc(64);
    SDL_AddAtomicInt(&s_models, 1);
    return 0;
}
int pe_imp_catalog_animation(const char *root, const char *id, PeImpAnimation *a, char *why, size_t n) {
    PeImpModel m;
    memset(a, 0, sizeof *a);
    if (pe_imp_catalog_model(root, id, &m, why, n)) return -1;
    pe_imp_model_free(&m);
    a->bones = (uint32_t)number(id);
    return 0;
}
int pe_imp_catalog_roomlogic(const char *root, const char *id, PeImpRoomLogic **l, char *why, size_t n) {
    PeImpModel m;
    if (pe_imp_catalog_model(root, id, &m, why, n)) return -1;
    pe_imp_model_free(&m);
    *l = calloc(1, sizeof **l + 64);
    return 0;
}
void pe_imp_model_free(PeImpModel *m) {
    if (m->image) SDL_AddAtomicInt(&s_models, -1);
    free(m->image);
    memset(m, 0, sizeof *m);
}
void pe_imp_animation_free(PeImpAnimation *a) { memset(a, 0, sizeof *a); }
void pe_imp_catalog_release(void) { SDL_AddAtomicInt(&s_released, 1); }
int pe_re_enemy_pack_prepare(const char *asset, char *said, size_t n) {
    static SDL_AtomicInt at_once;
    assert(SDL_AddAtomicInt(&at_once, 1) == 0);
    SDL_Delay((Uint32)SDL_GetAtomicInt(&s_slow));
    SDL_AddAtomicInt(&s_packs, 1);
    SDL_AddAtomicInt(&at_once, -1);
    if (strstr(asset, "bad")) return 0;
    snprintf(said, n, "%s built", asset);
    return 1;
}
void pe_mod_log(const char *mod_id, const char *fmt, ...) {
    (void)mod_id, (void)fmt;
    assert(SDL_GetCurrentThreadID() == s_main);
    s_logs++;
}

static void take(const char *id, int good) {
    PeImpModel m = {0};
    char why[80] = "";
    assert(pe_re_ahead_model("store", id, &m, why, sizeof why) == (good ? 0 : -1));
    assert(good ? (int)m.bones == number(id) : why[0] != 0);
    pe_imp_model_free(&m);
}

int main(void) {
    char id[32], why[80];
    s_main = SDL_GetCurrentThreadID();
    take("em1", 1);                                    /* never asked for: read now */
    for (int round = 0; round < 40; round++) {
        SDL_SetAtomicInt(&s_slow, round % 4);
        pe_re_ahead_new_room();                        /* the last room's leftovers go, read or not */
        for (int i = 0; i < 6; i++) {
            snprintf(id, sizeof id, "em%d", i);
            pe_re_ahead_want_model("store", id);
            pe_re_ahead_want_model("store", id);       /* once is enough */
            snprintf(id, sizeof id, "moves%d", i);
            pe_re_ahead_want_moves("store", id);
        }
        pe_re_ahead_want_model("store", "bad7");
        if (round & 1) SDL_Delay((Uint32)(round % 7) * 3);
        for (int i = round % 3; i < 5; i++) {          /* some are never taken */
            snprintf(id, sizeof id, "em%d", i);
            take(id, 1);
            PeImpAnimation a = {0};
            snprintf(id, sizeof id, "moves%d", i);
            assert(!pe_re_ahead_moves("store", id, &a, why, sizeof why) && (int)a.bones == i);
        }
        if (round % 3 == 0) take("bad7", 0);
    }
    /* read ahead: not read again */
    pe_re_ahead_new_room();
    SDL_SetAtomicInt(&s_slow, 1);
    PeImpRoomLogic *table = NULL;
    pe_re_ahead_want_table("store", "enemy07");
    pe_re_ahead_want_table("store", "enemy08");    /* never taken */
    pe_re_ahead_want_model("store", "em9");
    pe_re_ahead_want_pack((const char *[]){"bad", "em3"}, 2);
    pe_re_ahead_packs(1);                              /* packs come after it, so it is read by now */
    const int reads = SDL_GetAtomicInt(&s_reads);
    take("em9", 1);
    assert(!pe_re_ahead_table("store", "enemy07", &table, why, sizeof why) && table);
    free(table), table = NULL;
    assert(SDL_GetAtomicInt(&s_reads) == reads);
    assert(pe_re_ahead_table("store", "bad1", &table, why, sizeof why) == -1 && !table);
    assert(SDL_GetAtomicInt(&s_packs) == 2 && s_logs == 1);   /* the first can't, the second is made and said */
    pe_re_ahead_packs(1);
    assert(s_logs == 1);
    /* more than it can hold is refused, and read when wanted */
    for (int i = 0; i < 80; i++) {
        snprintf(id, sizeof id, "em%d", i);
        pe_re_ahead_want_model("store", id);
    }
    take("em79", 1), take("em0", 1);
    pe_re_ahead_shutdown();                            /* with work left */
    assert(SDL_GetAtomicInt(&s_released) == 1 && SDL_GetAtomicInt(&s_models) == 0);
    pe_re_ahead_want_model("store", "em4");            /* and it can start again */
    take("em4", 1);
    pe_re_ahead_shutdown();
    assert(SDL_GetAtomicInt(&s_models) == 0);
    puts("read ahead: ok");
    return 0;
}
