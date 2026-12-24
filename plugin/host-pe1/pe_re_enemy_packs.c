/* See pe_re_enemy_packs.h. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_build.h"
#include "pe_imp.h"
#include "pe_mod_api.h"
#include "pe_re_enemy_packs.h"

/* The assets seen to since the start: reading the catalog again to check one takes a tenth of a second */
static SDL_SpinLock s_ready_lock;
static char s_ready[48][PE_IMP_ID_MAX];
static int s_ready_count;

static int ready(const char *asset) {
    SDL_LockSpinlock(&s_ready_lock);
    if (s_ready_count < (int)(sizeof s_ready / sizeof *s_ready))
        snprintf(s_ready[s_ready_count++], sizeof *s_ready, "%s", asset);
    SDL_UnlockSpinlock(&s_ready_lock);
    return 1;
}

static int is_ready(const char *asset) {
    int is = 0;
    SDL_LockSpinlock(&s_ready_lock);
    for (int i = 0; i < s_ready_count && !is; i++) is = !strcmp(s_ready[i], asset);
    SDL_UnlockSpinlock(&s_ready_lock);
    return is;
}

int pe_re_enemy_pack_prepare(const char *asset, char *said, size_t n) {
    const PeImpTarget *t = &g_pe_enemy_target;
    const char *colon = strchr(asset, ':');
    char store[1100], game[16], builder[64], folder[1100], log[160] = "", why[200] = "";
    if (!colon || colon - asset >= (long)sizeof game || !t->accepts(asset) || pe_mod_path(store, sizeof store, "import/store")) return 0;
    if (is_ready(asset)) return 1;
    snprintf(game, sizeof game, "%.*s", (int)(colon - asset), asset);
    PeImpAsset *list = NULL, a;
    const int count = pe_imp_catalog_assets(store, game, &list);
    int found = 0;
    for (int i = 0; i < count && !found; i++)
        if (!strcmp(list[i].id, asset)) a = list[i], found = 1;
    free(list);
    if (!found) return 0;
    snprintf(builder, sizeof builder, "pe_import 1, %s %u", t->module, t->version);   /* the game's own stamp */
    if (t->current(&a, builder)) return ready(asset);
    const PeImpBuild ctx = {store, NULL, NULL};
    if (t->place(&a, builder, folder, sizeof folder, why, sizeof why) ||
        t->build(&ctx, a.id, folder, log, sizeof log, why, sizeof why)) {
        snprintf(said, n, "enemy %s: left to the game to build (%s)", asset, why);
        return 0;
    }
    snprintf(said, n, "enemy %s built for a fight: %s", asset, log);
    return ready(asset);
}
