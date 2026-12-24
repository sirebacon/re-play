/* See pe_re_ahead.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_mod_api.h"
#include "pe_re_ahead.h"
#include "pe_re_enemy_packs.h"
#include "pe_re_worker.h"

enum { MODEL, MOVES, TABLE, PACK };
enum { WAITING, READING, READY };
#define ITEMS 128                         /* a room of a dozen kinds, and the packs */

typedef struct {
    int what, state, failed;
    int dropped;                          /* nobody wants it any more: the worker frees it */
    const char *store;
    int assets;
    char asset[3][PE_IMP_ID_MAX];
    PeImpModel model;
    PeImpAnimation moves;
    PeImpRoomLogic *table;
    char said[256];
} Item;

static PeReWorker s_worker = {.name = "pe_re_ahead"};
static SDL_Mutex *s_lock;                 /* state and dropped of every item */
static SDL_Condition *s_read;             /* one is READY */
static Item *s_item[ITEMS];               /* the main thread's list */
static int s_items;

static void item_free(Item *i) {
    pe_imp_model_free(&i->model);
    pe_imp_animation_free(&i->moves);
    free(i->table);
    free(i);
}

static void read_item(void *arg) {
    Item *i = arg;
    SDL_LockMutex(s_lock);
    int dropped = i->dropped;
    i->state = READING;
    SDL_UnlockMutex(s_lock);
    if (!dropped) {
        char why[160];
        if (i->what == MODEL) i->failed = pe_imp_catalog_model(i->store, i->asset[0], &i->model, why, sizeof why) != 0;
        else if (i->what == MOVES) i->failed = pe_imp_catalog_animation(i->store, i->asset[0], &i->moves, why, sizeof why) != 0;
        else if (i->what == TABLE) i->failed = pe_imp_catalog_roomlogic(i->store, i->asset[0], &i->table, why, sizeof why) != 0;
        else
            for (int k = 0; k < i->assets; k++)
                if (pe_re_enemy_pack_prepare(i->asset[k], i->said, sizeof i->said)) break;
        SDL_LockMutex(s_lock);
        dropped = i->dropped;
        i->state = READY;
        SDL_BroadcastCondition(s_read);
        SDL_UnlockMutex(s_lock);
    }
    if (dropped) item_free(i);
}

static int want(int what, const char *store, const char *const assets[], int count) {
    if (!s_lock && !(s_lock = SDL_CreateMutex())) return -1;
    if (!s_read && !(s_read = SDL_CreateCondition())) return -1;
    if (s_items == ITEMS || count < 1 || count > 3) return -1;
    for (int k = 0; k < s_items; k++)
        if (s_item[k]->what == what && !strcmp(s_item[k]->asset[0], assets[0])) return 0;
    Item *i = calloc(1, sizeof *i);
    if (!i) return -1;
    i->what = what, i->store = store, i->assets = count;
    for (int k = 0; k < count; k++) snprintf(i->asset[k], sizeof i->asset[k], "%s", assets[k]);
    if (pe_re_worker_add(&s_worker, read_item, i)) { free(i); return -1; }
    s_item[s_items++] = i;
    return 0;
}

static void unlist(int k) { s_item[k] = s_item[--s_items]; }

/* Off the list, and freed: now, or by the worker when it still has it. */
static void drop(int k) {
    Item *i = s_item[k];
    unlist(k);
    SDL_LockMutex(s_lock);
    const int mine = i->state == READY;
    i->dropped = 1;
    SDL_UnlockMutex(s_lock);
    if (mine) item_free(i);
}

/* `asset` read ahead, off the list and the caller's to free, or NULL: it wasn't, or can't be read. */
static Item *take(int what, const char *asset) {
    for (int k = 0; k < s_items; k++) {
        Item *i = s_item[k];
        if (i->what != what || strcmp(i->asset[0], asset)) continue;
        SDL_LockMutex(s_lock);
        while (i->state == READING) SDL_WaitCondition(s_read, s_lock);
        const int ready = i->state == READY;
        SDL_UnlockMutex(s_lock);
        if (ready && !i->failed) { unlist(k); return i; }
        drop(k);
        return NULL;
    }
    return NULL;
}

void pe_re_ahead_new_room(void) {
    for (int k = s_items; k-- > 0;) if (s_item[k]->what != PACK) drop(k);
}
void pe_re_ahead_want_model(const char *store, const char *asset) { want(MODEL, store, &asset, 1); }
void pe_re_ahead_want_moves(const char *store, const char *asset) { want(MOVES, store, &asset, 1); }
void pe_re_ahead_want_table(const char *store, const char *asset) { want(TABLE, store, &asset, 1); }
int pe_re_ahead_want_pack(const char *const assets[], int count) { return want(PACK, NULL, assets, count); }

int pe_re_ahead_model(const char *store, const char *asset, PeImpModel *model, char *why, size_t n) {
    Item *i = take(MODEL, asset);
    if (!i) return pe_imp_catalog_model(store, asset, model, why, n);
    *model = i->model;
    memset(&i->model, 0, sizeof i->model);
    item_free(i);
    return 0;
}

int pe_re_ahead_moves(const char *store, const char *asset, PeImpAnimation *moves, char *why, size_t n) {
    Item *i = take(MOVES, asset);
    if (!i) return pe_imp_catalog_animation(store, asset, moves, why, n);
    *moves = i->moves;
    memset(&i->moves, 0, sizeof i->moves);
    item_free(i);
    return 0;
}

int pe_re_ahead_table(const char *store, const char *asset, PeImpRoomLogic **table, char *why, size_t n) {
    Item *i = take(TABLE, asset);
    if (!i) return pe_imp_catalog_roomlogic(store, asset, table, why, n);
    *table = i->table, i->table = NULL;
    item_free(i);
    return 0;
}

void pe_re_ahead_packs(int wait) {
    for (int k = s_items; k-- > 0;) {
        Item *i = s_item[k];
        if (i->what != PACK) continue;
        SDL_LockMutex(s_lock);
        while (wait && i->state != READY) SDL_WaitCondition(s_read, s_lock);
        const int ready = i->state == READY;
        SDL_UnlockMutex(s_lock);
        if (!ready) continue;
        if (i->said[0]) pe_mod_log("pe_re_play", "%s", i->said);
        drop(k);
    }
}

void pe_re_ahead_shutdown(void) {
    while (s_items) drop(s_items - 1);    /* the worker frees what it still has, without reading it */
    pe_re_worker_stop(&s_worker);
    SDL_DestroyCondition(s_read), s_read = NULL;
    SDL_DestroyMutex(s_lock), s_lock = NULL;
}
