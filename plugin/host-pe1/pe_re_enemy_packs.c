/* See pe_re_enemy_packs.h. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_build.h"
#include "pe_imp.h"
#include "pe_mod_api.h"
#include "pe_re_battle_rules.h"
#include "pe_re_enemy_clips.h"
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

/* The kind `asset` ("re2:enemy/em10", or an archive's own "re2:enemy/em10-cdemd0") is the body of, named
 * without its archive in `base`: its moves are there. -1: none */
static int kind_of(const char *game, const char *asset, char base[PE_IMP_ID_MAX]) {
    for (unsigned kind = 0; kind < 0x40; kind++) {
        if (pe_imp_enemy_kind_asset(game, kind, base, PE_IMP_ID_MAX)) continue;
        const size_t len = strlen(base);
        if (!strncmp(asset, base, len) && (!asset[len] || asset[len] == '-')) return (int)kind;
    }
    return -1;
}

typedef struct { const char *store, *base; } ClipSource;
static int read_clips(void *ctx, const char *set, PeImpAnimation *out, char *why, size_t n) {
    const ClipSource *from = ctx;
    char id[PE_IMP_ID_MAX];
    if (snprintf(id, sizeof id, "%s/%s", from->base, set) >= (int)sizeof id) return -1;
    return pe_imp_catalog_animation(from->store, id, out, why, n);
}

static int build(const PeImpTarget *t, const char *store, const PeImpAsset *a, const char *builder, char *folder,
                 size_t fn, char *log, size_t logn, char *why, size_t n) {
    const PeImpBuild ctx = {store, NULL, NULL};
    if (t->place(a, builder, folder, fn, why, n)) return -1;
    pe_re_enemy_clips_forget(folder);
    return t->build(&ctx, a->id, folder, log, logn, why, n);
}

static int folder_of(const char *asset, char *out, size_t n) {
    char name[64], sub[96];
    return pe_enemy_pack_name(asset, name, sizeof name) ||
           snprintf(sub, sizeof sub, "pe_enemies/%s", name) >= (int)sizeof sub || pe_mod_path(out, n, sub);
}

static int read_room_clip(void *ctx, const char *asset, PeImpAnimation *out, char *why, size_t n) {
    return pe_imp_catalog_animation(ctx, asset, out, why, n);
}

int pe_re_enemy_pack_room(const char *asset, const PeReRoomClip *clips, unsigned count, char *said, size_t n) {
    char folder[1100], store[1100], why[200] = "";
    if (!count || folder_of(asset, folder, sizeof folder) || pe_mod_path(store, sizeof store, "import/store")) return 0;
    const int in = pe_re_enemy_clips_room(folder, clips, count, read_room_clip, store, why, sizeof why);
    if (in < (int)count) snprintf(said, n, "enemy %s: %d of its %u moves in this room are in its pack %s", asset, in < 0 ? 0 : in, count, why);
    return in;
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
    /* and the moves it fights with that the builder leaves out, or the game reads them as each fight starts */
    char base[PE_IMP_ID_MAX];
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    const int kind = kind_of(game, asset, base);
    unsigned clips = 0;
    const PeReBattleClip *clip =
        kind >= 0 && rules && rules->battle_clips ? rules->battle_clips((unsigned)kind, -1, &clips) : NULL;
    if (!clip) clips = 0;

    int made = 0, state = PE_RE_CLIPS_MISSING;
    if (t->current(&a, builder) && !folder_of(asset, folder, sizeof folder))
        state = pe_re_enemy_clips_state(folder, clip, clips);
    else made = 1;
    if (made || state == PE_RE_CLIPS_STALE) {
        if (build(t, store, &a, builder, folder, sizeof folder, log, sizeof log, why, sizeof why)) {
            snprintf(said, n, "enemy %s: left to the game to build (%s)", asset, why);
            return 0;
        }
        snprintf(said, n, "enemy %s built for a fight: %s", asset, log);
        state = PE_RE_CLIPS_MISSING;
    }
    if (clips && state != PE_RE_CLIPS_CURRENT) {
        ClipSource from = {store, base};
        const int in = pe_re_enemy_clips_add(folder, clip, clips, read_clips, &from, why, sizeof why);
        const size_t used = strlen(said);
        if (in < 0) snprintf(said + used, n - used, "%senemy %s: its fight moves are left to the game (%s)", used ? "; " : "", asset, why);
        else snprintf(said + used, n - used, "%senemy %s: %d of %u fight moves put in its pack", used ? "; " : "", asset, in, clips);
    }
    return ready(asset);
}
